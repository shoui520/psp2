# libsonyrt: <aio.h>'s functions of the CP's root file system (/lib/libsonyrt.so), Sony's
# own: each control block handed to the library becomes a request on a list
# (aio_request.c), and detached threads (handle_aio_requests()) carry the requests out
# with pread(), pwrite(), fsync() and fdatasync(), then wake the waiters and send the
# notification asked for. /etc/sslibc_aio.conf holds the time an idle thread waits before
# it exits, in microseconds. The 64 forms take a control block whose offset is 64 bits
# wide (the same block: both offsets are in it).
# Compiled and linked as libsonyc is (../libsonyc/Makefile), with libsonyc's private
# reentrant.h for the lock and the thread functions; the 17 objects in the library's
# order, exporting the 16 names (libsonyrt.exports).
#
#   make -C cp/lib/libsonyrt CROSS_COMPILE=<prefix> [O=<output>] [LIBC=<libsonyc's output>]
#
# LIBC is ../libsonyc's output folder, built first (headers, startfiles, library).

R := $(abspath $(CURDIR)/../../..)
O ?= $(R)/build-cp/libsonyrt
LIBC ?= $(R)/build-cp/libsonyc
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
OBJECTS := $(addprefix $(OBJ)/,aio_cancel.o aio_cancel64.o aio_error.o aio_error64.o \
	aio_fsync.o aio_fsync64.o aio_read.o aio_read64.o aio_return.o aio_return64.o \
	aio_request.o aio_suspend.o aio_suspend64.o aio_write.o aio_write64.o lio_listio.o \
	lio_listio64.o)

all: $(LIB)/libsonyrt.so

$(OBJ)/%.o: %.c aio.h aio_request.h
	mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -c $< -o $@

$(O)/libsonyrt_pic.o: $(OBJECTS)
	$(LD) -r -o $@ $(OBJECTS)

$(O)/libsonyrt.map: libsonyrt.exports
	mkdir -p $(O)
	(echo '{ global:'; sed -e 's/$$/;/' $<; echo 'local: *; };') > $@

# the thread library is not built yet: an empty library of its name stands in for it, and
# the link lets its functions be undefined
$(O)/stand-in/libsonypthread.so:
	mkdir -p $(O)/stand-in
	$(CC) -shared -nostdlib -Wl,-soname,libsonypthread.so -x c /dev/null -o $@

$(LIB)/libsonyrt.so: $(O)/libsonyrt_pic.o $(O)/libsonyrt.map $(O)/stand-in/libsonypthread.so
	mkdir -p $(LIB)
	$(CC) -shared -nostdlib -o $@ -Wl,-soname,libsonyrt.so -Wl,--hash-style=gnu \
		-Wl,-O1 -Wl,--version-script=$(O)/libsonyrt.map -Wl,--allow-shlib-undefined \
		$(LIBC)/lib/crti.o $(shell $(CC) -print-file-name=crtbeginS.o) \
		$(O)/libsonyrt_pic.o -L$(LIBC)/lib -L$(O)/stand-in -lsonyld -lsonypthread \
		-lsonyc \
		$(shell $(CC) -print-libgcc-file-name) \
		$(shell $(CC) -print-file-name=crtendS.o) $(LIBC)/lib/crtn.o
	$(STRIP) $@

clean:
	rm -rf $(OBJ) $(LIB) $(O)/stand-in $(O)/libsonyrt_pic.o $(O)/libsonyrt.map

.PHONY: all clean
