# libsonypthread: the thread library of the CP's root file system (/lib/libsonypthread.so),
# Sony's own: a thread is a clone()d process that shares everything with the others, and
# every lock is one word kept with the kernel's compare-and-exchange helper and futex()
# (pthread_private.h). The cancellable calls of the C library (read(), write(), ...) are
# defined here again around libsonyc's slibc_ forms.
# Compiled and linked as libsonyc is (../libsonyc/Makefile), but one function at a time
# (-fno-unit-at-a-time): the library has each object's functions in an order that is a
# source's order only then (attributes from init to the setters, sem_getvalue() to
# sem_timedwait(), a cleanup routine after the function that registers it), and the
# code is the same either way. The 19 objects in the library's order, exporting the 169
# names (libsonypthread.exports).
#
#   make -C cp/lib/libsonypthread CROSS_COMPILE=<prefix> [O=<output>] [LIBC=<libsonyc's output>]
#
# LIBC is ../libsonyc's output folder, built first (headers, startfiles, library).

R := $(abspath $(CURDIR)/../../../..)
O ?= $(R)/build-cp/libsonypthread
LIBC ?= $(R)/build-cp/libsonyc
OBJ := $(O)/obj
LIB := $(O)/lib

CC := $(CROSS_COMPILE)gcc
LD := $(CROSS_COMPILE)ld
STRIP := $(CROSS_COMPILE)strip

# the C library's flags, and each function compiled as it is read
CFLAGS := -O2 -fno-unit-at-a-time -fPIC -fno-omit-frame-pointer -ffunction-sections \
	-nostdinc \
	-isystem $(LIBC)/include \
	-isystem $(shell $(CC) -print-file-name=include) \
	-D_LIBC -DLIBC_SCCS -D_REENTRANT -DINET6 -Wwrite-strings \
	-I$(LIBC)/src/lib/libc/include -I$(CURDIR)
# the functions under their own names, not the C library's names for them
CFLAGS += -D__LIBPTHREAD_SOURCE__

# the library's object order
OBJECTS := $(addprefix $(OBJ)/,arch.o atfork.o attr.o barrier.o barrierattr.o cancel.o \
	condattr.o condvar.o key.o mutex.o mutexattr.o once.o pthread.o rwlock.o \
	rwlockattr.o sem.o signal.o spin.o sysdep.o)

all: $(LIB)/libsonypthread.so

$(OBJ)/%.o: %.c pthread_private.h
	mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -c $< -o $@

$(O)/libsonypthread_pic.o: $(OBJECTS)
	$(LD) -r -o $@ $(OBJECTS)

$(O)/libsonypthread.map: libsonypthread.exports
	mkdir -p $(O)
	(echo '{ global:'; sed -e 's/$$/;/' $<; echo 'local: *; };') > $@

$(LIB)/libsonypthread.so: $(O)/libsonypthread_pic.o $(O)/libsonypthread.map
	mkdir -p $(LIB)
	$(CC) -shared -nostdlib -o $@ -Wl,-soname,libsonypthread.so -Wl,--hash-style=gnu \
		-Wl,-O1 -Wl,--version-script=$(O)/libsonypthread.map \
		$(LIBC)/lib/crti.o $(shell $(CC) -print-file-name=crtbeginS.o) \
		$(O)/libsonypthread_pic.o -L$(LIBC)/lib -lsonyld -lsonyc \
		$(shell $(CC) -print-libgcc-file-name) \
		$(shell $(CC) -print-file-name=crtendS.o) $(LIBC)/lib/crtn.o
	$(STRIP) $@

clean:
	rm -rf $(OBJ) $(LIB) $(O)/libsonypthread_pic.o $(O)/libsonypthread.map

.PHONY: all clean
