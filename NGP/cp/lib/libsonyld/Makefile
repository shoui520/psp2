# libsonyld: the dynamic linker of the CP's root file system (/lib/sonyld.so, its soname
# libsonyld.so), NetBSD's ld.elf_so with Sony's changes. Its files by the revisions the
# original's .ident section lists:
#
#   NetBSD 4.0 (contrib/cp/netbsd-4.0/libexec/ld.elf_so): debug.c, headers.c, load.c,
#       map_object.c, paths.c, reloc.c, rtld.c, search.c, the ARM's mdreloc.c and
#       rtld_start.S, with rtld.h, rtldenv.h and debug.h
#   NetBSD 3.1 (contrib/cp/netbsd-3.1/libexec/ld.elf_so): xprintf.c
#   NetBSD-current of 2007 (contrib/cp/netbsd-current-20070720): symbol.c
#   NetBSD's matt-armv6 branch (contrib/cp/netbsd-matt-armv6-20071106): xmalloc.c, the
#       linker's own allocator
#
# Sony's changes to them are the two patches (netbsd-4.0-libsonyld.patch,
# netbsd-current-libsonyld.patch): Linux's auxiliary vector and system calls, GNU hash
# tables, prelinked objects, the init, fini and preinit arrays, thread-local storage, a
# lock that the thread library shares, the thread's cancel type put off while a function
# is bound, ldd's list, and the entry points under the names libsonydl and libsonyc
# call. What Sony added as code of its own is in sony_rtld.c and sony_tls.c (the names
# of the two files are ours: the original names no file of them, and they lie between
# search.c and symbol.c).
#
# Linked as the original was: the linker's objects in name order against libsonyc's own
# objects (an archive of them in the library's order) and the compiler's runtime; the
# assembly objects of libsonyc that the original has before the linker's C (the string
# functions and the system call stubs) are named in that order. The 12 exported names
# are libsonyld.exports.
#
#   make -C cp/lib/libsonyld CROSS_COMPILE=<prefix> [O=<output>] [LIBC=<libsonyc's output>]
#
# LIBC is ../libsonyc's output folder, built first (headers, objects, startfiles).

R := $(abspath $(CURDIR)/../../../..)
O ?= $(R)/build-cp/libsonyld
LIBC ?= $(R)/build-cp/libsonyc
NETBSD40 := $(R)/contrib/cp/netbsd-4.0/libexec/ld.elf_so
NETBSD31 := $(R)/contrib/cp/netbsd-3.1/libexec/ld.elf_so
NETBSDCUR := $(R)/contrib/cp/netbsd-current-20070720/libexec/ld.elf_so
NETBSDARMV6 := $(R)/contrib/cp/netbsd-matt-armv6-20071106/libexec/ld.elf_so
SRC := $(O)/src
LDSRC := $(SRC)/libexec/ld.elf_so
OBJ := $(O)/obj
LIB := $(O)/lib

CC := $(CROSS_COMPILE)gcc
AR := $(CROSS_COMPILE)ar
STRIP := $(CROSS_COMPILE)strip

# the C library's flags, and the dynamic linker's own defines
CFLAGS := -O2 -fPIC -fno-omit-frame-pointer -ffunction-sections \
	-nostdinc \
	-isystem $(LIBC)/include \
	-isystem $(shell $(CC) -print-file-name=include) \
	-D_LIBC -DLIBC_SCCS -D_REENTRANT -DINET6 -Wwrite-strings \
	-I$(LIBC)/src/lib/libc/include \
	-DLIBDIR=\"/lib\" -D_PATH_RTLD=\"/lib/sonyld.so\" -DRTLD_LOADER -D_RTLD_SOURCE \
	-DELFSIZE=32 -I$(LDSRC) -I$(LDSRC)/arch/arm -I$(CURDIR)/../libsonypthread

# the linker's objects in the original's order
OBJECTS := $(addprefix $(OBJ)/,debug.o headers.o load.o map_object.o mdreloc.o paths.o \
	reloc.o rtld.o search.o sony_rtld.o sony_tls.o symbol.o xmalloc.o xprintf.o)
# libsonyc's assembly objects, which lie before them
LIBC_FIRST := $(addprefix $(LIBC)/obj/,memcmp.o memcpy.o memset.o strlen.o strcmp.o \
	strncmp.o sys/_exit.o sys/cerror.o sys/close.o sys/futex.o sys/getegid.o \
	sys/geteuid.o sys/getgid.o sys/getpid.o sys/getuid.o sys/kill.o sys/mprotect.o \
	sys/munmap.o sys/open.o sys/set_tls.o sys/mmap.o sys/write.o sys/aeabi_read_tp.o \
	sys/lseek.o sys/madvise.o sys/read.o sys/readlink.o sys/ioctl.o sys/sigrestorer.o \
	sys/ugetrlimit.o)
LIBC_ORDER := $(shell cat $(CURDIR)/../libsonyc/libsonyc.order)

all: $(LIB)/sonyld.so

# the pristine files copied over whatever an earlier run patched, then Sony's changes
$(SRC)/.patched: netbsd-4.0-libsonyld.patch netbsd-current-libsonyld.patch
	mkdir -p $(LDSRC)
	cp -a $(NETBSD40)/. $(LDSRC)/
	cp $(NETBSD31)/xprintf.c $(NETBSDCUR)/symbol.c $(NETBSDARMV6)/xmalloc.c $(LDSRC)/
	cd $(SRC) && patch -s --strip=1 < $(CURDIR)/netbsd-4.0-libsonyld.patch
	cd $(SRC) && patch -s --strip=1 < $(CURDIR)/netbsd-current-libsonyld.patch
	touch $@

$(OBJ)/rtld_start.o: $(SRC)/.patched
	mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -c $(LDSRC)/arch/arm/rtld_start.S -o $@

$(OBJ)/mdreloc.o: $(SRC)/.patched ../libsonypthread/pthread_private.h
	mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -c $(LDSRC)/arch/arm/mdreloc.c -o $@

$(OBJ)/sony_%.o: sony_%.c $(SRC)/.patched ../libsonypthread/pthread_private.h
	mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -c $< -o $@

$(OBJ)/%.o: $(SRC)/.patched
	mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -c $(LDSRC)/$*.c -o $@

$(O)/libsonyc_pic.a: $(addprefix $(LIBC)/obj/,$(LIBC_ORDER))
	rm -f $@
	$(AR) rc $@ $^

$(O)/libsonyld.map: libsonyld.exports
	mkdir -p $(O)
	(echo '{ global:'; sed -e 's/$$/;/' $<; echo 'local: *; };') > $@

# __ehdr_start: where the linker itself is loaded, the start of its file
$(LIB)/sonyld.so: $(OBJ)/rtld_start.o $(OBJECTS) $(O)/libsonyc_pic.a $(O)/libsonyld.map
	mkdir -p $(LIB)
	$(CC) -shared -nostdlib -o $@ -Wl,-soname,libsonyld.so -Wl,--hash-style=gnu \
		-Wl,-e,_rtld_start -Wl,--version-script=$(O)/libsonyld.map \
		-Wl,--defsym,__ehdr_start=0 \
		$(LIBC)/lib/crti.o $(shell $(CC) -print-file-name=crtbeginS.o) \
		$(OBJ)/rtld_start.o $(LIBC_FIRST) $(OBJECTS) $(O)/libsonyc_pic.a \
		$(shell $(CC) -print-libgcc-file-name) \
		$(shell $(CC) -print-file-name=crtendS.o) $(LIBC)/lib/crtn.o
	$(STRIP) $@

clean:
	rm -rf $(O)

.PHONY: all clean
