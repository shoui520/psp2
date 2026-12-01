# The root file system (fsimage0): what is not Sony's own libraries (../lib).
#
#   libz   $(O)/usr/lib/libz.so.1.2.3: zlib 1.2.3 (contrib/cp/zlib-1.2.3), as its configure
#          builds the shared library for Linux, at -O2 with a section for each function,
#          and with _REENTRANT and USE_MMAP defined. Sony's is a build of the earlier
#          compiler (5.0.2.2), start files included. Built in a copy of the sources
#          ($(O)/src/zlib) with zconf.h made of zconf.in.h as configure makes it where
#          <unistd.h> exists; zlib.h and that zconf.h go to $(O)/usr/include, for the
#          programs that use the library.
#          $(O)/usr/lib/optinfo/zlib: the library's objects with zlib's two example
#          programs', an index of their names (tools/cpoptinfo.py), the library's path
#          and the script that links a library of them again (usr/lib/optinfo/zlib/build,
#          Sony's text): the root file system carries them, and they are what the flags
#          above are read from (the objects are Sony's byte for byte but three functions).
#
# CROSS_COMPILE: Sony CE Linux's GCC 4.1.2, the 5.0.2.2 build. LIBC: libsonyc's output
# (../lib/libsonyc), START: its start files built by this compiler.

R := $(abspath $(CURDIR)/../..)
O ?= $(R)/build-cp/rootfs
CROSS_COMPILE ?= arm-sony-linux-gnueabi-dev-
CC := $(CROSS_COMPILE)gcc
STRIP := $(CROSS_COMPILE)strip
LIBC ?= $(R)/build-cp/libsonyc
START ?= $(LIBC)/lib
INCLUDES := -nostdinc -isystem $(shell $(CC) -print-file-name=include) -I$(LIBC)/include
LIBGCC := $(shell $(CC) -print-libgcc-file-name)
# <output> <soname> <objects>: a shared library, linked as the compiler links one
shared = $(CC) -shared -nostdlib -Wl,-soname,$(2) -Wl,--hash-style=gnu -o $(1) \
	$(START)/crti.o $(shell $(CC) -print-file-name=crtbeginS.o) $(3) $(LIBGCC) \
	-L$(LIBC)/lib -lsonyc $(LIBGCC) $(shell $(CC) -print-file-name=crtendS.o) \
	$(START)/crtn.o && $(STRIP) $(1)

ZLIB := $(R)/contrib/cp/zlib-1.2.3
# in the order of zlib's Makefile.in
ZLIB_NAMES := adler32.o compress.o crc32.o gzio.o uncompr.o deflate.o trees.o zutil.o \
	inflate.o infback.o inftrees.o inffast.o
OPTINFO := $(O)/usr/lib/optinfo/zlib
ZLIB_OBJS := $(addprefix $(OPTINFO)/,$(ZLIB_NAMES))
ZLIB_TESTS := $(OPTINFO)/example.o $(OPTINFO)/minigzip.o

ZLIB_SRC := $(O)/src/zlib
ZLIB_FILES := $(wildcard $(ZLIB)/*.c $(ZLIB)/*.h)

all: libz

libz: $(O)/usr/lib/libz.so.1.2.3 $(OPTINFO)/index $(OPTINFO)/path $(OPTINFO)/build \
	$(O)/usr/include/zlib.h

# configure's one change to the sources: zconf.h includes <unistd.h>
$(ZLIB_SRC)/.configured: $(ZLIB_FILES)
	mkdir -p $(@D)
	cp $(ZLIB_FILES) $(@D)/
	sed '/HAVE_UNISTD_H/s%0%1%' $(ZLIB)/zconf.in.h > $(@D)/zconf.h
	touch $@

$(O)/usr/include/zlib.h: $(ZLIB_SRC)/.configured
	mkdir -p $(@D)
	cp $(ZLIB_SRC)/zconf.h $(@D)/zconf.h
	cp $(ZLIB_SRC)/zlib.h $@

$(OPTINFO)/%.o: $(ZLIB_SRC)/.configured
	mkdir -p $(@D)
	$(CC) -fPIC -O2 -D_REENTRANT -DUSE_MMAP -ffunction-sections $(INCLUDES) \
		-c $(ZLIB_SRC)/$*.c -o $@

$(O)/usr/lib/libz.so.1.2.3: $(ZLIB_OBJS) $(START)/crti.o $(START)/crtn.o
	mkdir -p $(@D)
	$(call shared,$@,libz.so.1,$(ZLIB_OBJS))
	ln -sf libz.so.1.2.3 $(@D)/libz.so.1
	ln -sf libz.so.1 $(@D)/libz.so

$(OPTINFO)/index: $(O)/usr/lib/libz.so.1.2.3 $(ZLIB_OBJS) $(ZLIB_TESTS)
	python3 $(R)/tools/cpoptinfo.py $(CROSS_COMPILE)nm $< $(ZLIB_OBJS) $(ZLIB_TESTS) > $@

$(OPTINFO)/path:
	mkdir -p $(@D)
	echo /usr/lib/libz.so.1.2.3 > $@

$(OPTINFO)/build: usr/lib/optinfo/zlib/build
	mkdir -p $(@D)
	cp $< $@

.PHONY: all libz
