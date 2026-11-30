# libsonyc: Sony CE Linux's C library of the CP's root file system (/lib/libsonyc.so), NetBSD
# 3.1's libc (with some of NetBSD-current's files of 2007) on Linux's system calls. So far its
# headers and start files, for the programs built against it. The headers: NetBSD 3.1's
# (contrib/cp/netbsd-3.1, the files those programs read) with what the library changes for
# Linux (netbsd-3.1-libsonyc.patch: 32-bit file offsets, its struct stat, Linux's open flags,
# ioctl commands, error numbers, signal numbers, fd_set, socket addresses and socket options,
# the plain names of the functions NetBSD links under versioned ones (stat, sigaction), and
# open64),
# installed as NetBSD's own build installs them, with the kernel's headers beside them
# (linux/, asm/, asm-generic/: errno.h and sys/socket.h read Linux's numbers there, and
# programs include them, as i2c does <linux/types.h>).
#
#   headers      $(O)/include
#   startfiles   $(O)/lib/crt1.o, crti.o, crtn.o: what a program is linked between (csu/).
#                crt1.o is _start, which hands the program to the library's ___start(), with
#                the functions that run the program's constructors and destructors, built as
#                the library is (position independent, with frame pointers), and the note
#                naming the kernel; crti.o and crtn.o open and close _init() and _fini().
#
# The library itself is not built yet.

R := $(abspath $(CURDIR)/../../..)
O ?= $(R)/build-cp/libsonyc
NETBSD := $(R)/contrib/cp/netbsd-3.1
LINUX := $(R)/contrib/cp/linux-2.6.23.17/include
SRC := $(O)/src
INC := $(O)/include
LIB := $(O)/lib
CROSS_COMPILE ?= arm-sony-linux-gnueabi-dev-
CC := $(CROSS_COMPILE)gcc
LD := $(CROSS_COMPILE)ld

# <folder of the NetBSD tree>:<folder under include>
INCDIRS := include: include/arpa:arpa sys/sys:sys sys/netinet:netinet sys/netinet6:netinet6 \
	sys/arch/arm/include:arm sys/arch/arm/include/arm32:arm/arm32 \
	sys/arch/evbarm/include:machine
# sys/sys/Makefile's INCSYMLINKS, for the headers there are
INCSYMLINKS := fcntl.h termios.h

headers: $(INC)/.installed

# the pristine files copied over whatever an earlier run patched, then Sony's changes
$(SRC)/.patched: netbsd-3.1-libsonyc.patch
	mkdir -p $(SRC)
	cp -a $(NETBSD)/include $(NETBSD)/sys $(NETBSD)/lib $(SRC)/
	cd $(SRC) && patch -s --strip=1 < $(CURDIR)/netbsd-3.1-libsonyc.patch
	touch $@

$(INC)/.installed: $(SRC)/.patched
	mkdir -p $(INC)
	for d in $(INCDIRS); do \
		mkdir -p $(INC)/$${d#*:} && cp $(SRC)/$${d%%:*}/*.h $(INC)/$${d#*:}/ || exit 1; \
	done
	cp $(SRC)/lib/libpthread/pthread.h $(SRC)/lib/libpthread/pthread_types.h $(INC)/
	mkdir -p $(INC)/linux $(INC)/asm $(INC)/asm-generic
	cp $(LINUX)/linux/*.h $(INC)/linux/
	cp $(LINUX)/asm-arm/*.h $(INC)/asm/
	cp $(LINUX)/asm-generic/*.h $(INC)/asm-generic/
	for h in $(INCSYMLINKS); do ln -sf sys/$$h $(INC)/$$h || exit 1; done
	touch $@

startfiles: $(LIB)/crt1.o $(LIB)/crti.o $(LIB)/crtn.o

$(LIB)/csu/%.o: csu/%.S
	mkdir -p $(@D)
	$(CC) -c $< -o $@

$(LIB)/csu/elf-init.o: csu/elf-init.c
	mkdir -p $(@D)
	$(CC) -O2 -fPIC -fno-omit-frame-pointer -c $< -o $@

$(LIB)/crt1.o: $(LIB)/csu/start.o $(LIB)/csu/elf-init.o $(LIB)/csu/abi-note.o
	$(LD) -r -o $@ $^

$(LIB)/crt%.o: $(LIB)/csu/crt%.o
	cp $< $@

.PHONY: headers startfiles
