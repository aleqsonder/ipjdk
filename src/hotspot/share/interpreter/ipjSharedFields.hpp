#ifndef SHARE_INTERPRETER_IPJSHAREDFIELDS_HPP
#define SHARE_INTERPRETER_IPJSHAREDFIELDS_HPP

#include "memory/allStatic.hpp"
#include "utilities/globalDefinitions.hpp"

class ResolvedFieldEntry;
class oop;

class IpJSharedFields : public AllStatic {
public:
  enum Status {
    NOT_REDIRECTED = 0,
    REDIRECTED = 1,
    NULL_HANDLE = 2
  };

  static Status load_byte(oop obj, ResolvedFieldEntry* entry, jint* value);
  static Status load_short(oop obj, ResolvedFieldEntry* entry, jint* value);
  static Status load_int(oop obj, ResolvedFieldEntry* entry, jint* value);
  static Status load_long(oop obj, ResolvedFieldEntry* entry, jlong* value);

  static Status store_byte(oop obj, ResolvedFieldEntry* entry, jint value);
  static Status store_short(oop obj, ResolvedFieldEntry* entry, jint value);
  static Status store_int(oop obj, ResolvedFieldEntry* entry, jint value);
  static Status store_long(oop obj, ResolvedFieldEntry* entry, jlong value);
};

#endif
