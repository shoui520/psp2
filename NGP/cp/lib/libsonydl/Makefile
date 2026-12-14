# libsonydl: <dlfcn.h>'s functions of the CP's root file system (/lib/libsonydl.so: dladdr,
# dlclose, dlerror, dlopen, dlsym). Each takes the library's lock, calls the dynamic
# linker's function of its name (sonyld's __dlopen, __dlclose, __dlsym with the caller's
# return address, __dladdr), and hands the linker's error text (rtld_dlerror) to dlerror.c,
# which keeps a copy for the calling thread: the GNU C Library 2.7's dlfcn/dlerror.c
# (contrib/cp/glibc-2.7) with Sony's changes (glibc-2.7-libsonydl.patch: libsonyc's thread
# functions, the error taken as text from the linker, in _dlerror_record(), where glibc
# runs the operation under its own error catcher, in _dlerror_run()).
# Compiled and linked as libsonyc is (../libsonyc/Makefile), with libsonyc's private
# reentrant.h for the lock and the thread functions; the five objects in the library's
# order, exporting the five names (libsonydl.exports).
#
#   make -C cp/lib/libsonydl CROSS_COMPILE=<prefix> [O=<output>] [LIBC=<libsonyc's output>]
#
# LIBC is ../libsonyc's output folder, built first (headers, startfiles, library).

R := $(abspath $(CURDIR)/../../../..)
O ?= $(R)/build-cp/libsonydl
LIBC ?= $(R)/build-cp/libsonyc
GLIBC := $(R)/contrib/cp/glibc-2.7
SRC := $(O)/src
OBJ := $(O)/obj
LIB := $(O)/lib

CC := $(CROSS_COMPILE)gcc
LD := $(CROSS_COMPILE)ld
STRIP := $(CROSS_COMPILE)strip

# the C library's flags
CFLAGS := -O2 -fPIC -fno-omit-frame-pointer -ffunction-sections -nostdinc \
	-isystem $(LIBC)/include \
	-isystem $(shell $(CC) -print-file-name=include) \
	-D_LIBC -DLIBC_SCCS -D_REENTRANT -DINET6 -Wwrite-strings \
	-I$(LIBC)/src/lib/libc/include -I$(CURDIR)

# the library's object order
OBJECTS := $(addprefix $(OBJ)/,dladdr.o dlclose.o dlerror.o dlopen.o dlsym.o)

all: $(LIB)/libsonydl.so

# the pristine file copied over whatever an earlier run patched, then Sony's changes
$(SRC)/.patched: glibc-2.7-libsonydl.patch
	mkdir -p $(SRC)/dlfcn
	cp $(GLIBC)/dlfcn/dlerror.c $(SRC)/dlfcn/
	cd $(SRC) && patch -s --strip=1 < $(CURDIR)/glibc-2.7-libsonydl.patch
	touch $@

$(OBJ)/dlerror.o: $(SRC)/.patched libsonydl.h
	mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -c $(SRC)/dlfcn/dlerror.c -o $@

$(OBJ)/%.o: %.c libsonydl.h
	mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -c $< -o $@

$(O)/libsonydl_pic.o: $(OBJECTS)
	$(LD) -r -o $@ $(OBJECTS)

$(O)/libsonydl.map: libsonydl.exports
	mkdir -p $(O)
	(echo '{ global:'; sed -e 's/$$/;/' $<; echo 'local: *; };') > $@

# the dynamic linker's functions are not in its stand-in library (../libsonyc's
# libsonyld.so) yet: the link lets them be undefined until sonyld is built
$(LIB)/libsonydl.so: $(O)/libsonydl_pic.o $(O)/libsonydl.map
	mkdir -p $(LIB)
	$(CC) -shared -nostdlib -o $@ -Wl,-soname,libsonydl.so -Wl,--hash-style=gnu \
		-Wl,-O1 -Wl,--version-script=$(O)/libsonydl.map -Wl,--allow-shlib-undefined \
		$(LIBC)/lib/crti.o $(shell $(CC) -print-file-name=crtbeginS.o) \
		$(O)/libsonydl_pic.o -L$(LIBC)/lib -lsonyld -lsonyc \
		$(shell $(CC) -print-libgcc-file-name) \
		$(shell $(CC) -print-file-name=crtendS.o) $(LIBC)/lib/crtn.o
	$(STRIP) $@

clean:
	rm -rf $(SRC) $(OBJ) $(LIB) $(O)/libsonydl_pic.o $(O)/libsonydl.map

.PHONY: all clean
