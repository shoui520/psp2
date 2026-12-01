# libsonypthread: the thread library of the CP's root file system (/lib/libsonypthread.so),
# Sony's own: a thread is a clone()d process that shares everything with the others, and
# every lock is one word kept with the kernel's compare-and-exchange helper and futex()
# (pthread_private.h). The cancellable calls of the C library (read(), write(), ...) are
# defined here again around libsonyc's slibc_ forms.
# Compiled as libsonyc is (../libsonyc/Makefile). The files written so far are compiled,
# in the library's order; the library is linked once all of them are (the conditions,
# keys, mutexes, pthread_once(), the read-write locks, the semaphores and the signals are
# to come).
#
#   make -C cp/lib/libsonypthread CROSS_COMPILE=<prefix> [O=<output>] [LIBC=<libsonyc's output>]
#
# LIBC is ../libsonyc's output folder, built first (headers).

R := $(abspath $(CURDIR)/../../..)
O ?= $(R)/build-cp/libsonypthread
LIBC ?= $(R)/build-cp/libsonyc
OBJ := $(O)/obj

CC := $(CROSS_COMPILE)gcc

# the C library's flags
CFLAGS := -O2 -fPIC -fno-omit-frame-pointer -ffunction-sections -nostdinc \
	-isystem $(LIBC)/include \
	-isystem $(shell $(CC) -print-file-name=include) \
	-D_LIBC -DLIBC_SCCS -D_REENTRANT -DINET6 -Wwrite-strings \
	-I$(LIBC)/src/lib/libc/include -I$(CURDIR)

# the library's object order
OBJECTS := $(addprefix $(OBJ)/,arch.o atfork.o attr.o barrier.o barrierattr.o cancel.o \
	condattr.o mutexattr.o pthread.o rwlockattr.o spin.o sysdep.o)

all: $(OBJECTS)

$(OBJ)/%.o: %.c pthread_private.h
	mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(OBJ)

.PHONY: all clean
