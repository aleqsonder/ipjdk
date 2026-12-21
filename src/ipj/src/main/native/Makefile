FIND?=/usr/bin/find
CFLAGS+=-std=c11 -Wall -Wpedantic -Iinclude -Iinclude-private

LIBNAME:=ipjshmem

OS?=$(shell uname -s)
ifeq ($(OS),Windows_NT)
	LIB:=$(LIBNAME).dll
	PLATFORM:=win32
	JNI_PLATFORM:=win32
else ifeq ($(OS),Darwin)
	LIB:=lib$(LIBNAME).dylib
	PLATFORM:=darwin
	JNI_PLATFORM:=darwin
else
	LIB:=lib$(LIBNAME).so
	PLATFORM:=posix
	JNI_PLATFORM:=linux
endif

ifneq ($(OS),Windows_NT)
	CFLAGS+=-fPIC
endif

JNI_CFLAGS:=-D_REENTRANT -I"$(JAVA_HOME)"/include -I"$(JAVA_HOME)"/include/$(JNI_PLATFORM)

clean:
	$(FIND) . \( -name "*.o" -or -name "*.exe" \) -delete

$(LIB): $(patsubst %.c,%.o,$(wildcard src/share/*.c)) src/$(PLATFORM)/shmmap.o
$(LIB):
	$(CC) $(CFLAGS) -shared -o $@ $(LDLIBS) $^

src/share/ipj-jni.o: CFLAGS+=$(JNI_CFLAGS)

test/%: CFLAGS+=-g $(shell pkg-config --cflags check)
test/%: LDLIBS+=$(shell pkg-config --libs check)
test/allocator: src/share/allocator.o
test/strset: $(addprefix src/share/,strset.o allocator.o)
test/shmmap: src/$(PLATFORM)/shmmap.o
test/shared-allocator: $(addprefix src/share/,strset.o allocator.o shared-allocator.o) src/$(PLATFORM)/shmmap.o
