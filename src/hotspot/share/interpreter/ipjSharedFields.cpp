#include "interpreter/ipjSharedFields.hpp"

#include <string.h>

#include "memory/allocation.inline.hpp"
#include "oops/fieldInfo.hpp"
#include "oops/instanceKlass.hpp"
#include "oops/oop.inline.hpp"
#include "oops/resolvedFieldEntry.hpp"
#include "oops/symbol.hpp"
#include "runtime/atomicAccess.hpp"
#include "utilities/accessFlags.hpp"

#define INVALID_OFFSET UINT32_MAX
#define SHARED_CLASS_NAME "ipj/Shared"

struct SharedFieldTable {
  char* name;
  uint32_t* offsets;
  int length;
  int handle_offset;
  SharedFieldTable* next;
};

static intptr_t _tables_head = 0;

static SharedFieldTable* find_table(const char* name) {
  intptr_t head = AtomicAccess::load_acquire(&_tables_head);
  for (SharedFieldTable* table = reinterpret_cast<SharedFieldTable*>(head);
       table != nullptr;
       table = table->next) {
    if (strcmp(table->name, name) == 0) {
      return table;
    }
  }
  return nullptr;
}

static int find_handle_offset(InstanceKlass* shared) {
  for (int i = 0; i < shared->java_fields_count(); i++) {
    AccessFlags flags(shared->field_access_flags(i));
    if (flags.is_static()) {
      continue;
    }
    Symbol* name = shared->field_name(i);
    Symbol* signature = shared->field_signature(i);
    if (name->equals("handle") && signature->equals("J")) {
      return shared->field_offset(i);
    }
  }
  return -1;
}

static int supported_field_size(InstanceKlass* klass, int index) {
  AccessFlags flags(klass->field_access_flags(index));
  if (flags.is_static() || flags.is_volatile()) {
    return 0;
  }

  Symbol* signature = klass->field_signature(index);
  if (signature->utf8_length() != 1) {
    return 0;
  }

  switch (signature->char_at(0)) {
    case 'B': return 1;
    case 'S': return 2;
    case 'I': return 4;
    case 'J': return 8;
    default:  return 0;
  }
}

static SharedFieldTable* build_table(InstanceKlass* klass, const char* name, int name_length) {
  InstanceKlass* shared = klass->super();
  if (shared == nullptr) {
    return nullptr;
  }

  int handle_offset = find_handle_offset(shared);
  if (handle_offset < 0) {
    return nullptr;
  }

  int length = klass->java_fields_count();
  SharedFieldTable* table = NEW_C_HEAP_OBJ(SharedFieldTable, mtInternal);
  table->name = NEW_C_HEAP_ARRAY(char, name_length + 1, mtInternal);
  memcpy(table->name, name, name_length);
  table->name[name_length] = '\0';
  table->length = length;
  table->handle_offset = handle_offset;
  table->offsets = nullptr;
  table->next = nullptr;

  if (length > 0) {
    table->offsets = NEW_C_HEAP_ARRAY(uint32_t, length, mtInternal);
  }

  uint32_t offset = 0;
  for (int i = 0; i < length; i++) {
    int size = supported_field_size(klass, i);
    if (size == 0) {
      table->offsets[i] = INVALID_OFFSET;
      continue;
    }
    offset = (offset + (uint32_t)size - 1) & ~((uint32_t)size - 1);
    table->offsets[i] = offset;
    offset += (uint32_t)size;
  }
  return table;
}

static SharedFieldTable* get_table(InstanceKlass* klass, const char* name, int name_length) {
  SharedFieldTable* table = find_table(name);
  if (table != nullptr) {
    return table;
  }

  SharedFieldTable* candidate = build_table(klass, name, name_length);
  if (candidate == nullptr) {
    return nullptr;
  }

  for (;;) {
    intptr_t old_head = AtomicAccess::load_acquire(&_tables_head);
    candidate->next = reinterpret_cast<SharedFieldTable*>(old_head);
    if (AtomicAccess::cmpxchg(&_tables_head, old_head, (intptr_t)candidate) == old_head) {
      break;
    }
  }

  return find_table(name);
}

static IpJSharedFields::Status resolve_address(oop obj, ResolvedFieldEntry* entry, char** address) {
  Klass* object_klass = obj->klass();
  if (entry->field_holder() != object_klass) {
    return IpJSharedFields::NOT_REDIRECTED;
  }
  if (!object_klass->is_instance_klass()) {
    return IpJSharedFields::NOT_REDIRECTED;
  }

  InstanceKlass* klass = InstanceKlass::cast(object_klass);
  Klass* super = klass->super();
  if (super == nullptr || !super->name()->equals(SHARED_CLASS_NAME)) {
    return IpJSharedFields::NOT_REDIRECTED;
  }

  Symbol* klass_name = klass->name();
  int name_length = klass_name->utf8_length();
  char stack_name[256];
  char* name = stack_name;
  bool heap_name = name_length >= (int)sizeof(stack_name);
  if (heap_name) {
    name = NEW_C_HEAP_ARRAY(char, name_length + 1, mtInternal);
  }
  memcpy(name, klass_name->base(), name_length);
  name[name_length] = '\0';

  SharedFieldTable* table = get_table(klass, name, name_length);
  if (heap_name) {
    FREE_C_HEAP_ARRAY(name);
  }
  if (table == nullptr) {
    return IpJSharedFields::NOT_REDIRECTED;
  }

  int index = entry->field_index();
  if (index < 0 || index >= table->length) {
    return IpJSharedFields::NOT_REDIRECTED;
  }

  uint32_t offset = table->offsets[index];
  if (offset == INVALID_OFFSET) {
    return IpJSharedFields::NOT_REDIRECTED;
  }

  jlong handle = obj->long_field(table->handle_offset);
  uint64_t magnitude = handle < 0
    ? (~((uint64_t)handle) + 1)
    : (uint64_t)handle;
  if (magnitude == 0) {
    return IpJSharedFields::NULL_HANDLE;
  }

  *address = reinterpret_cast<char*>(static_cast<uintptr_t>(magnitude)) + offset;
  return IpJSharedFields::REDIRECTED;
}

template <typename T>
static IpJSharedFields::Status load_value(oop obj, ResolvedFieldEntry* entry, T* value) {
  char* address = nullptr;
  IpJSharedFields::Status status = resolve_address(obj, entry, &address);
  if (status != IpJSharedFields::REDIRECTED) {
    return status;
  }
  T* pointer = reinterpret_cast<T*>(address);
  assert((reinterpret_cast<uintptr_t>(pointer) & (sizeof(T) - 1)) == 0, "misaligned shared field");
  *value = *pointer;
  return IpJSharedFields::REDIRECTED;
}

template <typename T>
static IpJSharedFields::Status store_value(oop obj, ResolvedFieldEntry* entry, T value) {
  char* address = nullptr;
  IpJSharedFields::Status status = resolve_address(obj, entry, &address);
  if (status != IpJSharedFields::REDIRECTED) {
    return status;
  }
  T* pointer = reinterpret_cast<T*>(address);
  assert((reinterpret_cast<uintptr_t>(pointer) & (sizeof(T) - 1)) == 0, "misaligned shared field");
  *pointer = value;
  return IpJSharedFields::REDIRECTED;
}

IpJSharedFields::Status IpJSharedFields::load_byte(oop obj, ResolvedFieldEntry* entry, jint* value) {
  jbyte result = 0;
  Status status = load_value(obj, entry, &result);
  if (status == REDIRECTED) {
    *value = result;
  }
  return status;
}

IpJSharedFields::Status IpJSharedFields::load_short(oop obj, ResolvedFieldEntry* entry, jint* value) {
  jshort result = 0;
  Status status = load_value(obj, entry, &result);
  if (status == REDIRECTED) {
    *value = result;
  }
  return status;
}

IpJSharedFields::Status IpJSharedFields::load_int(oop obj, ResolvedFieldEntry* entry, jint* value) {
  jint result = 0;
  Status status = load_value(obj, entry, &result);
  if (status == REDIRECTED) {
    *value = result;
  }
  return status;
}

IpJSharedFields::Status IpJSharedFields::load_long(oop obj, ResolvedFieldEntry* entry, jlong* value) {
  jlong result = 0;
  Status status = load_value(obj, entry, &result);
  if (status == REDIRECTED) {
    *value = result;
  }
  return status;
}

IpJSharedFields::Status IpJSharedFields::store_byte(oop obj, ResolvedFieldEntry* entry, jint value) {
  return store_value(obj, entry, (jbyte)value);
}

IpJSharedFields::Status IpJSharedFields::store_short(oop obj, ResolvedFieldEntry* entry, jint value) {
  return store_value(obj, entry, (jshort)value);
}

IpJSharedFields::Status IpJSharedFields::store_int(oop obj, ResolvedFieldEntry* entry, jint value) {
  return store_value(obj, entry, value);
}

IpJSharedFields::Status IpJSharedFields::store_long(oop obj, ResolvedFieldEntry* entry, jlong value) {
  return store_value(obj, entry, value);
}
