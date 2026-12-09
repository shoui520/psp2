# libsonythread_db: the thread debugging library of the CP's root file system
# (/lib/libsonythread_db.so), Sony's own: the interface of <thread_db.h> a debugger such
# as gdbserver loads, over libsonypthread's structures (../libsonypthread/pthread_private.h),
# which it reads out of the debugged process with the debugger's ps_*() functions. It finds
# the thread library's objects by name (xxx_create_event, xxx_death_event, event_msg,
# x_pthread_entries, _main_thread), walks x_pthread_entries' thread list, and gives each
# thread's process to the debugger for its registers.
# Compiled as libsonyc is (../libsonyc/Makefile); 13 objects in the library's order, one
# function each but for the four register functions (td_thr_regs.c); linked without an
# export list, as the original's linker symbols show. It names no library it needs: malloc(), memset() and
# memcpy() come from the debugger's.
#
#   make -C cp/lib/libsonythread_db CROSS_COMPILE=<prefix> [O=<output>]
#       [LIBC=<libsonyc's output>]
#
# LIBC is ../libsonyc's output folder, built first (headers, startfiles).

R := $(abspath $(CURDIR)/../../../..)
O ?= $(R)/build-cp/libsonythread_db
LIBC ?= $(R)/build-cp/libsonyc
OBJ := $(O)/obj
LIB := $(O)/lib

CC := $(CROSS_COMPILE)gcc
STRIP := $(CROSS_COMPILE)strip

# the C library's flags
CFLAGS := -O2 -fPIC -fno-omit-frame-pointer -ffunction-sections -nostdinc \
	-isystem $(LIBC)/include \
	-isystem $(shell $(CC) -print-file-name=include) \
	-D_LIBC -DLIBC_SCCS -D_REENTRANT -DINET6 -Wwrite-strings \
	-I$(LIBC)/src/lib/libc/include -I$(CURDIR)

# the library's object order
OBJECTS := $(addprefix $(OBJ)/,td_init.o td_symbol_list.o td_ta_event_addr.o \
	td_ta_event_getmsg.o td_ta_map_id2thr.o td_ta_map_lwp2thr.o td_ta_new.o \
	td_ta_set_event.o td_ta_thr_iter.o td_thr_event_enable.o td_thr_get_info.o \
	td_thr_regs.o td_thr_validate.o)

all: $(LIB)/libsonythread_db.so

$(OBJ)/%.o: %.c thread_db.h proc_service.h ../libsonypthread/pthread_private.h
	mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -c $< -o $@

$(LIB)/libsonythread_db.so: $(OBJECTS)
	mkdir -p $(LIB)
	$(CC) -shared -nostdlib -o $@ -Wl,-soname,libsonythread_db.so -Wl,--hash-style=gnu \
		$(LIBC)/lib/crti.o $(shell $(CC) -print-file-name=crtbeginS.o) \
		$(OBJECTS) \
		$(shell $(CC) -print-file-name=crtendS.o) $(LIBC)/lib/crtn.o
	$(STRIP) $@

clean:
	rm -rf $(OBJ) $(LIB)

.PHONY: all clean
