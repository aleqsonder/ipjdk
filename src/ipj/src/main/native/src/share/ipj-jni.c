#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <jni.h>

#include "shared-allocator.h"

#define SHARED_ALLOCATOR_DEFAULT_NAME "ipj-default"
#define SHARED_ALLOCATOR_DEFAULT_NAMED_UNIT_COUNT 1024
#define SHARED_ALLOCATOR_DEFAULT_ARENA_SIZE_BYTES (4 * 1024 * 1024) // 1 MiB


// <jni_management>

struct ipj_shared_allocator shalloc;

jint JNI_OnLoad(JavaVM *vm, void *reserved) {
	return ipj_shared_allocator_open(
		&shalloc,
		SHARED_ALLOCATOR_DEFAULT_NAME,
		SHARED_ALLOCATOR_DEFAULT_NAMED_UNIT_COUNT,
		SHARED_ALLOCATOR_DEFAULT_ARENA_SIZE_BYTES
	) ? JNI_ERR : JNI_VERSION_1_1;
}

void JNI_OnUnload(JavaVM *vm, void *reserved) {
	ipj_shared_allocator_close(&shalloc);
}

// </jni_management>


// <Shared>

JNIEXPORT jlong JNICALL Java_ipj_Shared_provide(
	JNIEnv *jenv, jclass jcls, jstring name, jint size
) {
	assert(jenv);
	assert(name);

	const char *const name_utf = (*jenv)->GetStringUTFChars(jenv, name, NULL);

	size_t local_size = (size_t)size;
	bool is_new = false;
	void *const ptr = ipj_shared_provide(&shalloc, name_utf, &local_size, &is_new);

	(*jenv)->ReleaseStringUTFChars(jenv, name, name_utf);

	if (ptr == NULL)
		return 0;

	return is_new ? -(jlong)(uintptr_t)ptr : (jlong)(uintptr_t)ptr;
}

JNIEXPORT jlong JNICALL Java_ipj_Shared_alloc(
	JNIEnv *jenv, jclass jcls, jint size
) { return (jlong)(uintptr_t)ipj_shared_alloc(&shalloc, (size_t)size); }

JNIEXPORT void JNICALL Java_ipj_Shared_release(
	JNIEnv *jenv, jclass jcls, jlong handle
) { ipj_shared_release(&shalloc, (void *)(uintptr_t)handle); }


// <SharedPointer>

JNIEXPORT jlong JNICALL Java_ipj_memory_SharedPointer_provide(
	JNIEnv *jenv, jclass jcls, jstring id, jlong size
) {
	assert(jenv);
	assert(id);

	const char *const id_utf = (*jenv)->GetStringUTFChars(jenv, id, NULL);

	size_t local_size = size;
	bool isNew = false;
	void *const ptr = ipj_shared_provide(&shalloc, id_utf, &local_size, &isNew);

	(*jenv)->ReleaseStringUTFChars(jenv, id, id_utf);

	if (ptr == NULL)
		return 0;

	return isNew ? -(jlong)ptr : (jlong)ptr;
}

JNIEXPORT jlong JNICALL Java_ipj_memory_SharedPointer_alloc(
	JNIEnv *jenv, jclass jcls, jlong size
) { return (jlong)ipj_shared_alloc(&shalloc, size); }

JNIEXPORT void JNICALL Java_ipj_memory_SharedPointer_addref(
	JNIEnv *jenv, jclass jcls, jlong handle
) { ipj_shared_addref(&shalloc, (void *)handle); }

JNIEXPORT void JNICALL Java_ipj_memory_SharedPointer_release(
	JNIEnv *jenv, jclass jcls, jlong handle
) { ipj_shared_release(&shalloc, (void *)handle); }


#define DEF_MEMORY_BLOCK_SET(BIT_COUNT, JTYPE) \
	JNIEXPORT void JNICALL Java_ipj_memory_SharedPointer_set##BIT_COUNT( \
		JNIEnv *jenv, jclass jcls, \
		jlong handle, jlong offsetBytes, JTYPE value \
	) { \
		if (handle != 0) { /* FIXME: Throw an exception on NULL */ \
			const JTYPE stored = (value); \
			memcpy((uint8_t *)(uintptr_t)handle + offsetBytes, \
				&stored, sizeof(stored)); \
		} \
	}

DEF_MEMORY_BLOCK_SET(8, jbyte)
DEF_MEMORY_BLOCK_SET(16, jshort)
DEF_MEMORY_BLOCK_SET(32, jint)
DEF_MEMORY_BLOCK_SET(64, jlong)

#undef DEF_MEMORY_BLOCK_SET


#define DEF_MEMORY_BLOCK_GET(BIT_COUNT, JTYPE) \
	JNIEXPORT JTYPE JNICALL Java_ipj_memory_SharedPointer_get##BIT_COUNT( \
		JNIEnv *jenv, jclass jcls, \
		jlong handle, jlong offsetBytes \
	) { \
		if (handle != 0) { /* FIXME: Throw an exception on NULL */ \
			JTYPE loaded; \
			memcpy(&loaded, \
				(uint8_t *)(uintptr_t)handle + offsetBytes, \
				sizeof(loaded)); \
			return loaded; \
		} \
		return 0; \
	}

DEF_MEMORY_BLOCK_GET(8, jbyte)
DEF_MEMORY_BLOCK_GET(16, jshort)
DEF_MEMORY_BLOCK_GET(32, jint)
DEF_MEMORY_BLOCK_GET(64, jlong)

#undef DEF_MEMORY_BLOCK_GET

// </SharedPointer>
