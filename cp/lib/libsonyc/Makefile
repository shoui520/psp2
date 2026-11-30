# libsonyc: Sony CE Linux's C library of the CP's root file system (/lib/libsonyc.so), NetBSD
# 3.1's libc (with some of NetBSD 4.0's and NetBSD-current's files of 2007) on Linux's system
# calls. So far its headers and start files, for the programs built against it, and the objects
# of its NetBSD sources. The headers: NetBSD 3.1's (contrib/cp/netbsd-3.1) with what the
# library changes for Linux (netbsd-3.1-libsonyc.patch: its struct stat, Linux's open flags,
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
#   objects      $(O)/obj/*.o: the library's NetBSD sources (libc.mk), NetBSD 3.1's, 4.0's and
#                NetBSD-current's of 2007 (contrib/cp/netbsd-current-20070720) with Sony's
#                changes (netbsd-3.1-libsonyc.patch, netbsd-4.0-libsonyc.patch,
#                netbsd-current-libsonyc.patch),
#                compiled as the library's are: position independent, with frame pointers, each
#                from its own folder (an assert names its file as "clnt_vc.c") with the
#                definitions NetBSD's Makefile.inc of that folder gives, less the ones the
#                library was built without (the resolver's COMPAT__RES, the locale's
#                WITH_RUNE, the time code's ALL_STATE). rpc/rpcb_prot.h is rpcgen's, from
#                rpcb_prot.x, as in NetBSD's build.
#
#                sonylibc/ holds the library's own sources: so far fts64.c and nftw64.c,
#                NetBSD's fts.c and nftw.c compiled again for struct stat64.
#
#                The allocator is FreeBSD's (contrib/cp/freebsd-current-20081201: malloc.c
#                with rb.h), with Sony's port to the library (freebsd-current-libsonyc.patch).
#
# The library is not linked yet: the rest of Sony's own sources (the Linux system calls and
# what stands in for NetBSD's kernel interfaces) is not written.

R := $(abspath $(CURDIR)/../../..)
O ?= $(R)/build-cp/libsonyc
NETBSD := $(R)/contrib/cp/netbsd-3.1
LINUX := $(R)/contrib/cp/linux-2.6.23.17/include
NETBSD40 := $(R)/contrib/cp/netbsd-4.0
NETBSDCUR := $(R)/contrib/cp/netbsd-current-20070720
FREEBSD := $(R)/contrib/cp/freebsd-current-20081201
SRC := $(O)/src
SRC40 := $(O)/src-4.0
SRCCUR := $(O)/src-current
SRCFREEBSD := $(O)/src-freebsd
OBJ := $(O)/obj
INC := $(O)/include
LIB := $(O)/lib
CROSS_COMPILE ?= arm-sony-linux-gnueabi-dev-
CC := $(CROSS_COMPILE)gcc
LD := $(CROSS_COMPILE)ld

# <folder of the NetBSD tree>:<folder under include>
INCDIRS := include: include/arpa:arpa include/rpc:rpc include/rpcsvc:rpcsvc sys/sys:sys \
	sys/net:net sys/netinet:netinet sys/netinet6:netinet6 sys/altq:altq \
	sys/arch/arm/include:arm sys/arch/arm/include/arm32:arm/arm32 \
	sys/arch/evbarm/include:machine
# sys/sys/Makefile's INCSYMLINKS, for the headers there are
INCSYMLINKS := fcntl.h poll.h stdint.h syslog.h termios.h
# and the machine's headers NetBSD links there
MACHINESYMLINKS := float.h stdarg.h varargs.h
# the headers taken from NetBSD 4.0, which the library's sources of that release and of
# NetBSD-current need
HEADERS40 := include/fts.h:fts.h include/ftw.h:ftw.h include/glob.h:glob.h \
	include/nsswitch.h:nsswitch.h sys/sys/syslog.h:sys/syslog.h
RPCGEN ?= rpcgen

headers: $(INC)/.installed

# the pristine files copied over whatever an earlier run patched, then Sony's changes
$(SRC)/.patched: netbsd-3.1-libsonyc.patch
	mkdir -p $(SRC)
	cp -a $(NETBSD)/include $(NETBSD)/sys $(NETBSD)/lib $(SRC)/
	cd $(SRC) && patch -s --strip=1 < $(CURDIR)/netbsd-3.1-libsonyc.patch
	touch $@

$(INC)/.installed: $(SRC)/.patched $(SRC40)/.patched
	mkdir -p $(INC)
	for d in $(INCDIRS); do \
		mkdir -p $(INC)/$${d#*:} && cp $(SRC)/$${d%%:*}/*.h $(INC)/$${d#*:}/ || exit 1; \
	done
	for h in $(HEADERS40); do cp $(SRC40)/$${h%%:*} $(INC)/$${h#*:} || exit 1; done
	cp $(SRC)/lib/libpthread/pthread.h $(SRC)/lib/libpthread/pthread_types.h $(INC)/
	mkdir -p $(INC)/linux $(INC)/asm $(INC)/asm-generic
	cp $(LINUX)/linux/*.h $(INC)/linux/
	cp $(LINUX)/asm-arm/*.h $(INC)/asm/
	cp $(LINUX)/asm-generic/*.h $(INC)/asm-generic/
	for h in $(INCSYMLINKS); do ln -sf sys/$$h $(INC)/$$h || exit 1; done
	for h in $(MACHINESYMLINKS); do ln -sf machine/$$h $(INC)/$$h || exit 1; done
	rm -f $(INC)/rpc/rpcb_prot.h
	$(RPCGEN) -C -h -o $(INC)/rpc/rpcb_prot.h $(SRC)/include/rpc/rpcb_prot.x
	touch $@

# the library's NetBSD sources
include libc.mk

$(SRC40)/.patched: netbsd-4.0-libsonyc.patch
	mkdir -p $(SRC40)
	cp -a $(NETBSD40)/lib $(NETBSD40)/include $(SRC40)/
	mkdir -p $(SRC40)/sys/sys && cp $(NETBSD40)/sys/sys/syslog.h $(SRC40)/sys/sys/
	cd $(SRC40) && patch -s --strip=1 < $(CURDIR)/netbsd-4.0-libsonyc.patch
	touch $@

$(SRCCUR)/.patched: netbsd-current-libsonyc.patch
	mkdir -p $(SRCCUR)
	cp -a $(NETBSDCUR)/lib $(SRCCUR)/
	cd $(SRCCUR) && patch -s --strip=1 < $(CURDIR)/netbsd-current-libsonyc.patch
	touch $@

LIBC_CFLAGS := -O2 -fPIC -fno-omit-frame-pointer -nostdinc -isystem $(INC) \
	-isystem $(shell $(CC) -print-file-name=include) \
	-D_LIBC -DLIBC_SCCS -D_REENTRANT -DINET6 -Wwrite-strings
# what a source finds its private headers by, in a tree's lib/libc
libc_includes = $(foreach d,include stdio gen net locale arch/arm,-I$(1)/lib/libc/$(d)) -I. \
	-I$(1)/lib/libc -I$(1)/lib/libc/resolv
LIBC_INCLUDES_31 := $(call libc_includes,$(SRC))
LIBC_INCLUDES_40 := $(call libc_includes,$(SRC40)) $(LIBC_INCLUDES_31)
# NetBSD's Makefile.inc of the folder
LIBC_DEFS_stdio := -DFLOATING_POINT
LIBC_DEFS_time := -DUSG_COMPAT
LIBC_DEFS_rpc := -DPORTMAP
LIBC_DEFS_regex := -DPOSIX_MISTAKE
LIBC_DEFS_db := -D__DBINTERFACE_PRIVATE
LIBC_DEFS_gdtoa := -DNO_FENV_H -I$(SRC40)/lib/libc/arch/arm/gdtoa

# $(1) the tree, $(2) its includes, $(3) the source under lib/libc
define LIBC_RULE
$(OBJ)/$(basename $(notdir $(3))).o: $(1)/.patched $(INC)/.installed
	@mkdir -p $(OBJ)
	cd $(1)/lib/libc/$(dir $(3)) && $(CC) $(LIBC_CFLAGS) $(2) \
		$(LIBC_DEFS_$(notdir $(patsubst %/,%,$(dir $(3))))) -c $(notdir $(3)) -o $$@
LIBC_OBJS += $(OBJ)/$(basename $(notdir $(3))).o
endef
$(foreach s,$(LIBC31),$(eval $(call LIBC_RULE,$(SRC),$(LIBC_INCLUDES_31),$(s))))
$(foreach s,$(LIBC40),$(eval $(call LIBC_RULE,$(SRC40),$(LIBC_INCLUDES_40),$(s))))

# a source of NetBSD-current: the private headers of its folder that the tree lacks are the
# releases'
define LIBCCUR_RULE
$(OBJ)/$(basename $(notdir $(1))).o: $(SRCCUR)/.patched $(SRC40)/.patched $(SRC)/.patched \
		$(INC)/.installed
	@mkdir -p $(OBJ)
	cd $(SRCCUR)/lib/libc/$(dir $(1)) && $(CC) $(LIBC_CFLAGS) \
		$(call libc_includes,$(SRCCUR)) $(LIBC_INCLUDES_40) \
		-I$(SRC40)/lib/libc/$(dir $(1)) -I$(SRC)/lib/libc/$(dir $(1)) \
		$(LIBC_DEFS_$(notdir $(patsubst %/,%,$(dir $(1))))) -c $(notdir $(1)) -o $$@
LIBC_OBJS += $(OBJ)/$(basename $(notdir $(1))).o
endef
$(foreach s,$(LIBCCUR),$(eval $(call LIBCCUR_RULE,$(s))))

# FreeBSD's allocator, built as FreeBSD builds its shared library's (PIC: with thread-local
# storage), with NetBSD's private headers
$(SRCFREEBSD)/.patched: freebsd-current-libsonyc.patch
	mkdir -p $(SRCFREEBSD)
	cp -a $(FREEBSD)/lib $(SRCFREEBSD)/
	cd $(SRCFREEBSD) && patch -s --strip=1 < $(CURDIR)/freebsd-current-libsonyc.patch
	touch $@

$(OBJ)/malloc.o: $(SRCFREEBSD)/.patched $(SRC)/.patched $(SRC40)/.patched $(INC)/.installed
	@mkdir -p $(OBJ)
	cd $(SRCFREEBSD)/lib/libc/stdlib && $(CC) $(LIBC_CFLAGS) -DPIC $(LIBC_INCLUDES_40) \
		-c malloc.c -o $@
LIBC_OBJS += $(OBJ)/malloc.o

# the library's own sources, with NetBSD 4.0's private headers before 3.1's
SONYLIBC := fts64.c nftw64.c
define SONYLIBC_RULE
$(OBJ)/$(basename $(1)).o: sonylibc/$(1) $(wildcard sonylibc/*.h) $(SRC)/.patched \
		$(SRC40)/.patched $(INC)/.installed
	@mkdir -p $(OBJ)
	cd sonylibc && $(CC) $(LIBC_CFLAGS) $(LIBC_INCLUDES_40) -c $(1) -o $$@
LIBC_OBJS += $(OBJ)/$(basename $(1)).o
endef
$(foreach s,$(SONYLIBC),$(eval $(call SONYLIBC_RULE,$(s))))

objects: $(LIBC_OBJS)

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

.PHONY: headers startfiles objects
