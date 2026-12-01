# The root file system (fsimage0): what is not Sony's own libraries (../lib).
#
#   libz   $(O)/usr/lib/libz.so.1.2.3: zlib 1.2.3 (contrib/cp/zlib-1.2.3), as its configure
#          builds the shared library for Linux, at -O2 and with _REENTRANT defined (the
#          original calls ferror() and clearerr(), which libsonyc's <stdio.h> has as macros
#          otherwise). Sony's is a build of the earlier compiler (5.0.2.2), start files
#          included.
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
ZLIB_OBJS := $(addprefix $(O)/obj/zlib/,adler32.o compress.o crc32.o gzio.o uncompr.o \
	deflate.o trees.o zutil.o inflate.o infback.o inftrees.o inffast.o)

all: libz

libz: $(O)/usr/lib/libz.so.1.2.3

$(O)/obj/zlib/%.o: $(ZLIB)/%.c
	mkdir -p $(@D)
	$(CC) -fPIC -O2 -D_REENTRANT $(INCLUDES) -c $< -o $@

$(O)/usr/lib/libz.so.1.2.3: $(ZLIB_OBJS) $(START)/crti.o $(START)/crtn.o
	mkdir -p $(@D)
	$(call shared,$@,libz.so.1,$(ZLIB_OBJS))
	ln -sf libz.so.1.2.3 $(@D)/libz.so.1
	ln -sf libz.so.1 $(@D)/libz.so

.PHONY: all libz
