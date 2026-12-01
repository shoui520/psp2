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
#                START=<folder> START_CC=<compiler> builds a second set elsewhere.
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
#                sonylibc/ holds the library's own sources: fts64.c and nftw64.c (NetBSD's
#                fts.c and nftw.c compiled again for struct stat64), the directory
#                functions for Linux (opendir.c to telldir.c) and the system calls
#                written in C (brk.c to umount.c), one function to a file.
#
#                The allocator is FreeBSD's (contrib/cp/freebsd-current-20081201: malloc.c
#                with rb.h), with Sony's port to the library (freebsd-current-libsonyc.patch).
#
#                sonylibc/sys holds the system calls: the list the stubs are written from
#                (syscalls.list; the stubs' macros are NetBSD's SYS.h, which the patch turns
#                to Linux, their error routine NetBSD's cerror.S), and the macros the GNU C
#                Library's clone, mmap, syscall, signal restorers and __aeabi_read_tp
#                (contrib/cp/glibc-ports-2.7, glibc-ports-2.7-libsonyc.patch) build with.
#
#   library      $(O)/lib/libsonyc.so: the objects linked as the library's were, exporting
#                the library's names (libsonyc.exports) in its object order
#                (libsonyc.order), against a stand-in for the dynamic linker's library
#                (libsonyld-stub.S): the linker itself is linked from this library's
#                objects (../libsonyld). The name service switch's lexer
#                and parser are made by the build host's lex and yacc (see their rule).

R := $(abspath $(CURDIR)/../../..)
O ?= $(R)/build-cp/libsonyc
NETBSD := $(R)/contrib/cp/netbsd-3.1
LINUX := $(R)/contrib/cp/linux-2.6.23.17/include
NETBSD40 := $(R)/contrib/cp/netbsd-4.0
NETBSDCUR := $(R)/contrib/cp/netbsd-current-20070720
FREEBSD := $(R)/contrib/cp/freebsd-current-20081201
GLIBCPORTS := $(R)/contrib/cp/glibc-ports-2.7
GLIBC := $(R)/contrib/cp/glibc-2.7
SRC := $(O)/src
SRC40 := $(O)/src-4.0
SRCCUR := $(O)/src-current
SRCFREEBSD := $(O)/src-freebsd
SRCGLIBC := $(O)/src-glibc-ports
SRCGLIBC27 := $(O)/src-glibc
SRCSYS := $(O)/src-sys
OBJ := $(O)/obj
INC := $(O)/include
LIB := $(O)/lib
CROSS_COMPILE ?= arm-sony-linux-gnueabi-dev-
CC := $(CROSS_COMPILE)gcc
LD := $(CROSS_COMPILE)ld
STRIP := $(CROSS_COMPILE)strip
# the start files' folder and compiler: the programs' are an earlier build's (cp/Makefile)
START ?= $(LIB)
START_CC ?= $(CC)

# <folder of the NetBSD tree>:<folder under include>
INCDIRS := include: include/arpa:arpa include/rpc:rpc include/rpcsvc:rpcsvc sys/sys:sys \
	sys/net:net sys/netinet:netinet sys/netinet6:netinet6 sys/altq:altq \
	sys/arch/arm/include:arm sys/arch/arm/include/arm32:arm/arm32 \
	sys/arch/evbarm/include:machine
# sys/sys/Makefile's INCSYMLINKS, for the headers there are
INCSYMLINKS := fcntl.h md5.h poll.h stdint.h syslog.h termios.h
# and the machine's headers NetBSD links there
MACHINESYMLINKS := float.h stdarg.h varargs.h
# the headers taken from NetBSD 4.0, which the library's sources of that release and of
# NetBSD-current need
HEADERS40 := include/fts.h:fts.h include/ftw.h:ftw.h include/glob.h:glob.h \
	include/nsswitch.h:nsswitch.h sys/sys/syslog.h:sys/syslog.h
# NetBSD's files the library has again (for 64-bit offsets, and bcopy.c as mempcpy):
# copied, then changed by the patch
COPIES64 := stdio/fopen.c:stdio/fopen64.c stdio/fseeko.c:stdio/fseeko64.c \
	stdio/ftello.c:stdio/ftello64.c gen/scandir.c:gen/scandir64.c \
	string/bcopy.c:string/mempcpy.c
RPCGEN ?= rpcgen

headers: $(INC)/.installed

# the pristine files copied over whatever an earlier run patched, then Sony's changes
$(SRC)/.patched: netbsd-3.1-libsonyc.patch
	mkdir -p $(SRC)
	cp -a $(NETBSD)/include $(NETBSD)/sys $(NETBSD)/lib $(NETBSD)/libexec $(SRC)/
	for c in $(COPIES64); do \
		cp $(SRC)/lib/libc/$${c%%:*} $(SRC)/lib/libc/$${c#*:} || exit 1; \
	done
	cd $(SRC) && patch -s --strip=1 < $(CURDIR)/netbsd-3.1-libsonyc.patch
	touch $@

$(INC)/.installed: $(SRC)/.patched $(SRC40)/.patched $(wildcard include/*.h include/*/*.h)
	mkdir -p $(INC)
	for d in $(INCDIRS); do \
		mkdir -p $(INC)/$${d#*:} && cp $(SRC)/$${d%%:*}/*.h $(INC)/$${d#*:}/ || exit 1; \
	done
	for h in $(HEADERS40); do cp $(SRC40)/$${h%%:*} $(INC)/$${h#*:} || exit 1; done
	cp $(SRC)/lib/libpthread/pthread.h $(SRC)/lib/libpthread/pthread_types.h $(INC)/
	cp -R include/. $(INC)/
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

# A function to a section, as the library's objects were built: its link puts the sections
# of one name together (see "The library" below).
LIBC_CFLAGS := -O2 -fPIC -fno-omit-frame-pointer -ffunction-sections -nostdinc \
	-isystem $(INC) \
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
# a file's own: getcwd() makes the kernel's call in line (<sysdep.h>)
LIBC_FILE_getcwd := -I$(CURDIR)/sonylibc/sys/glibc -I$(SRCGLIBC)/sysdeps/unix/sysv/linux
$(OBJ)/getcwd.o: $(SRCGLIBC)/.patched

# $(1) the tree, $(2) its includes, $(3) the source under lib/libc
define LIBC_RULE
$(OBJ)/$(basename $(notdir $(3))).o: $(1)/.patched $(INC)/.installed
	@mkdir -p $(OBJ)
	cd $(1)/lib/libc/$(dir $(3)) && $(CC) $(LIBC_CFLAGS) $(2) \
		$(LIBC_DEFS_$(notdir $(patsubst %/,%,$(dir $(3))))) \
		$(LIBC_FILE_$(basename $(notdir $(3)))) -c $(notdir $(3)) -o $$@
LIBC_OBJS += $(OBJ)/$(basename $(notdir $(3))).o
endef
$(foreach s,$(LIBC31),$(eval $(call LIBC_RULE,$(SRC),$(LIBC_INCLUDES_31),$(s))))
$(foreach s,$(LIBC40),$(eval $(call LIBC_RULE,$(SRC40),$(LIBC_INCLUDES_40),$(s))))

# The name service switch's lexer and parser: NetBSD's nslexer.l and nsparser.y, made C as
# NetBSD's makefile makes them (the prefix _nsyy, the parser's header for the lexer) by the
# build host's lex and yacc (LEX, YACC). The library's were made by NetBSD 3.1's own lex
# and yacc; another generator's skeleton and tables are not theirs, so these two objects
# are the same grammar and actions, not the library's bytes. namespace.h goes ahead of
# the generator's own includes, as it is ahead of every header in the lexer's source.
LEX ?= lex
YACC ?= yacc
NS := $(SRC)/lib/libc/net

$(NS)/nsparser.c: $(SRC)/.patched
	cd $(NS) && $(YACC) -d -p_nsyy -o nsparser.c nsparser.y

$(NS)/nslexer.c: $(NS)/nsparser.c
	cd $(NS) && $(LEX) -P_nsyy -onslexer.c nslexer.l

$(OBJ)/nslexer.o $(OBJ)/nsparser.o: $(OBJ)/%.o: $(NS)/%.c $(NS)/nsparser.c \
		$(INC)/.installed
	@mkdir -p $(OBJ)
	cd $(NS) && $(CC) $(LIBC_CFLAGS) $(LIBC_INCLUDES_31) -include namespace.h \
		-c $(<F) -o $@
LIBC_OBJS += $(OBJ)/nslexer.o $(OBJ)/nsparser.o

# ___start(): NetBSD's start code, which the library has itself. Compiled a function at a
# time: the library has the file's functions in the source's order and _strrchr() called.
$(OBJ)/crt0.o: $(SRC)/.patched $(INC)/.installed
	@mkdir -p $(OBJ)
	cd $(SRC)/lib/csu/arm_elf && $(CC) $(LIBC_CFLAGS) -fno-unit-at-a-time -DDYNAMIC \
		-DELFSIZE=32 -I../common_elf -I$(SRC)/libexec/ld.elf_so $(LIBC_INCLUDES_31) \
		-c crt0.c -o $@
LIBC_OBJS += $(OBJ)/crt0.o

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

# the library's own sources, with NetBSD 4.0's private headers before 3.1's, and glibc's
# <sysdep.h> for the calls they make in line (sonylibc/sys/glibc, over glibc's ARM headers)
SONYLIBC := allocrtsig.c brk.c clock.c clock_nanosleep.c closedir.c dprintf.c endpwent.c \
	endspent.c error.c execve.c fcntl.c fgetgrent_r.c fgetpwent_r.c fgetspent_r.c \
	fpathconf.c fpgetround.c fstat.c fstat64.c ftruncate64.c fts64.c getdents.c \
	getdents64.c getdomainname.c gethostbyname2_r.c gethostname.c getpagesize.c \
	getpriority.c getproto_r.c getpwnam.c getpwuid.c getrpcbynumber_r.c getserv_r.c \
	getspnam.c innetgr.c ioctl.c itoa_digits.c keyctl.c lseek64.c lstat.c lstat64.c \
	mkfifo.c mknod.c mmap64.c mntent.c mq_close.c mq_getattr.c mq_open.c mq_unlink.c \
	msgctl.c msgrcv.c msgsnd.c nftw64.c open64.c opendir.c pathconf.c phys_pages.c prctl.c \
	pread.c pread64.c profile_func.c pty.c putgrent.c putpwent.c putspent.c pwrite.c \
	pwrite64.c readdir.c readdir64.c readdir_r.c readv.c reboot.c rewinddir.c sbrk.c \
	seekdir.c semctl.c setegid.c seteuid.c shmctl.c sigpending.c sigprocmask.c sigqueue.c \
	sigqueue_aio.c sigsetmask.c sigsuspend.c sigtimedwait.c sigwait.c sigwaitinfo.c \
	sleep.c sseek64.c stat.c stat64.c statfs64.c stime.c stpcpy.c strchrnul.c strlen.S \
	strndup.c strnlen.c sysconf.c telldir.c termios.c tls_get_addr.c ttyname.c umount.c usleep.c \
	utmp_lock.c
define SONYLIBC_RULE
$(OBJ)/$(basename $(1)).o: sonylibc/$(1) $(wildcard sonylibc/*.h sonylibc/sys/*.h sonylibc/sys/glibc/*.h) \
		$(SRC)/.patched $(SRC40)/.patched $(SRCGLIBC)/.patched $(INC)/.installed
	@mkdir -p $(OBJ)
	cd sonylibc && $(CC) $(LIBC_CFLAGS) $(LIBC_INCLUDES_40) -I$(CURDIR)/sonylibc/sys/glibc \
		-I$(SRCGLIBC)/sysdeps/unix/sysv/linux -c $(1) -o $$@
LIBC_OBJS += $(OBJ)/$(basename $(1)).o
endef
$(foreach s,$(SONYLIBC),$(eval $(call SONYLIBC_RULE,$(s))))

# glibc's own C sources in the library (the ARM EABI's helpers, the unwinder's table
# search), with glibc's symbol macros read first as its build does (libc-symbols.h)
GLIBC_EABI := aeabi_assert.c aeabi_errno_addr.c aeabi_lcsts.c aeabi_localeconv.c \
	aeabi_math.c aeabi_mb_cur_max.c aeabi_memclr.c aeabi_memcpy.c aeabi_memmove.c \
	aeabi_memset.c aeabi_sighandlers.S find_exidx.c
define GLIBC_EABI_RULE
$(OBJ)/$(basename $(1)).o: $(SRCGLIBC)/.patched $(SRC)/.patched $(SRC40)/.patched \
		$(INC)/.installed $(wildcard sonylibc/sys/glibc/*.h)
	@mkdir -p $(OBJ)
	$(CC) $(LIBC_CFLAGS) $(LIBC_INCLUDES_40) -I$(CURDIR)/sonylibc/sys/glibc \
		-include libc-symbols.h -c $(SRCGLIBC)/sysdeps/arm/eabi/$(1) -o $$@
LIBC_OBJS += $(OBJ)/$(basename $(1)).o
endef
$(foreach s,$(GLIBC_EABI),$(eval $(call GLIBC_EABI_RULE,$(s))))

# glibc's sigaction() for ARM, over the kernel's structure as glibc 2.7 declares it
$(OBJ)/sigaction.o: $(SRCGLIBC)/.patched $(SRC)/.patched $(SRC40)/.patched \
		$(INC)/.installed $(wildcard sonylibc/sys/glibc/*.h sonylibc/sys/glibc/sys/*.h)
	@mkdir -p $(OBJ)
	$(CC) $(LIBC_CFLAGS) -I$(CURDIR)/sonylibc/sys/glibc -include libc-symbols.h \
		$(LIBC_INCLUDES_40) -I$(SRCGLIBC)/sysdeps/unix/sysv/linux \
		-I$(GLIBC)/sysdeps/unix/sysv/linux \
		-c $(SRCGLIBC)/sysdeps/unix/sysv/linux/arm/sigaction.c -o $@
LIBC_OBJS += $(OBJ)/sigaction.o

# glibc 2.7's getlogin(), password file lock, getifaddrs() and interface name functions
# (over netlink), host2netname(), rexec_af(), siglongjmp() and the signal mask's half of
# sigsetjmp(), and the C locale's character tables behind __ctype_b, __ctype_tolower and
# __ctype_toupper, with the library's changes
GLIBC27_OBJS := $(addprefix $(OBJ)/,C-ctype.o ctype-info.o getlogin.o if_index.o \
	ifaddrs.o lckpwdf.o longjmp.o netname.o rexec_af.o sigjmp.o)
$(OBJ)/C-ctype.o: GLIBC27_SRC := locale/C-ctype.c
$(OBJ)/ctype-info.o: GLIBC27_SRC := ctype/ctype-info.c
$(OBJ)/rexec_af.o: GLIBC27_SRC := inet/rexec.c
$(OBJ)/longjmp.o: GLIBC27_SRC := setjmp/longjmp.c
$(OBJ)/sigjmp.o: GLIBC27_SRC := setjmp/sigjmp.c
$(OBJ)/lckpwdf.o: GLIBC27_SRC := shadow/lckpwdf.c
$(OBJ)/netname.o: GLIBC27_SRC := sunrpc/netname.c
$(OBJ)/getlogin.o: GLIBC27_SRC := sysdeps/unix/getlogin.c
$(OBJ)/if_index.o: GLIBC27_SRC := sysdeps/unix/sysv/linux/if_index.c
$(OBJ)/ifaddrs.o: GLIBC27_SRC := sysdeps/unix/sysv/linux/ifaddrs.c
$(GLIBC27_OBJS): $(SRCGLIBC27)/.patched $(SRC)/.patched $(SRC40)/.patched \
		$(INC)/.installed $(wildcard sonylibc/sys/glibc/*.h)
	@mkdir -p $(OBJ)
	$(CC) $(LIBC_CFLAGS) -I$(CURDIR)/sonylibc/sys/glibc -include libc-symbols.h \
		$(LIBC_INCLUDES_40) -c $(SRCGLIBC27)/$(GLIBC27_SRC) -o $@
LIBC_OBJS += $(GLIBC27_OBJS)

# The system calls. A stub's source is one line of SYS.h's macros, as NetBSD's
# lib/libc/sys/Makefile.inc writes them, from its line of sonylibc/sys/syscalls.list.
SYSLIST := sonylibc/sys/syscalls.list
SYSCALLS := $(shell sed -e '/^\#/d' $(SYSLIST) | cut -d' ' -f1)
SYS_CFLAGS := $(LIBC_CFLAGS) -DPIC $(LIBC_INCLUDES_31)

$(SRCSYS)/.generated: $(SYSLIST)
	mkdir -p $(SRCSYS)
	awk '!/^#/ && NF { \
		macro = $$3 == 5 ? "PSEUDO_FIVE" : $$3 == 6 ? "PSEUDO_SIX" : "PSEUDO"; \
		file = "$(SRCSYS)/" $$1 ".S"; \
		print "#include \"SYS.h\"" > file; \
		if ($$4 != "-") print macro "(" $$4 "," $$2 ")" > file; \
		if ($$4 != "-" && $$5 != "-") print "WSYSCALL(" $$5 "," $$4 ")" > file; \
		if ($$4 == "-") print macro "(" $$5 "," $$2 ")\n\t.weak\t" $$5 > file; \
		if ($$6 == "hidden") print "\t.hidden\t" $$4 > file; \
		close(file) }' $(SYSLIST)
	touch $@

$(patsubst %,$(OBJ)/sys/%.o,$(SYSCALLS)): $(OBJ)/sys/%.o: $(SRCSYS)/.generated $(SRC)/.patched \
		$(INC)/.installed
	@mkdir -p $(OBJ)/sys
	$(CC) $(SYS_CFLAGS) -c $(SRCSYS)/$*.S -o $@

# the stubs' error routine, NetBSD's
$(OBJ)/sys/cerror.o: $(SRC)/.patched $(INC)/.installed
	@mkdir -p $(OBJ)/sys
	$(CC) $(SYS_CFLAGS) -c $(SRC)/lib/libc/arch/arm/sys/cerror.S -o $@

# The calls that are not such stubs are the GNU C Library's, built with the library's macros
# for glibc's (sonylibc/sys/glibc).
$(SRCGLIBC27)/.patched: glibc-2.7-libsonyc.patch \
		$(shell find $(GLIBC)/ctype $(GLIBC)/inet/rexec.c $(GLIBC)/locale \
			$(GLIBC)/setjmp $(GLIBC)/shadow $(GLIBC)/sunrpc $(GLIBC)/sysdeps -type f)
	mkdir -p $(SRCGLIBC27)/inet
	cp -a $(GLIBC)/inet/rexec.c $(SRCGLIBC27)/inet/
	cp -a $(GLIBC)/ctype $(GLIBC)/locale $(GLIBC)/setjmp $(GLIBC)/shadow $(GLIBC)/sunrpc \
		$(GLIBC)/sysdeps $(SRCGLIBC27)/
	cd $(SRCGLIBC27) && patch -s --strip=1 < $(CURDIR)/glibc-2.7-libsonyc.patch
	touch $@

$(SRCGLIBC)/.patched: glibc-ports-2.7-libsonyc.patch $(shell find $(GLIBCPORTS) -type f)
	mkdir -p $(SRCGLIBC)
	cp -a $(GLIBCPORTS)/sysdeps $(SRCGLIBC)/
	cd $(SRCGLIBC) && patch -s --strip=1 < $(CURDIR)/glibc-ports-2.7-libsonyc.patch
	touch $@

GLIBC_ARM := $(SRCGLIBC)/sysdeps/unix/sysv/linux/arm
GLIBC_SYS := clone.S mmap.S eabi/sigrestorer.S eabi/syscall.S aeabi_read_tp.S
define GLIBC_RULE
$(OBJ)/sys/$(basename $(notdir $(1))).o: $(SRCGLIBC)/.patched $(SRC)/.patched \
		$(INC)/.installed $(wildcard sonylibc/sys/glibc/*.h)
	@mkdir -p $(OBJ)/sys
	$(CC) $(SYS_CFLAGS) -DHAVE_TLS_SUPPORT -I$(CURDIR)/sonylibc/sys/glibc \
		-c $(GLIBC_ARM)/$(1) -o $$@
endef
$(foreach s,$(GLIBC_SYS),$(eval $(call GLIBC_RULE,$(s))))

# glibc's setjmp() and longjmp() for ARM, the ones that keep no coprocessor's registers;
# the C halves (sigjmp.c, longjmp.c) are among glibc's sources above
GLIBC_SETJMP := bsd-_setjmp.S __longjmp.S bsd-setjmp.S setjmp.S
define GLIBC_SETJMP_RULE
$(OBJ)/$(basename $(1)).o: $(SRCGLIBC)/.patched $(SRC)/.patched \
		$(INC)/.installed $(wildcard sonylibc/sys/glibc/*.h)
	@mkdir -p $(OBJ)
	$(CC) $(SYS_CFLAGS) -I$(CURDIR)/sonylibc/sys/glibc -I$(SRCGLIBC)/sysdeps/arm/eabi \
		-c $(SRCGLIBC)/sysdeps/arm/$(1) -o $$@
LIBC_OBJS += $(OBJ)/$(basename $(1)).o
endef
$(foreach s,$(GLIBC_SETJMP),$(eval $(call GLIBC_SETJMP_RULE,$(s))))

# In the library's order: the stubs sorted by their objects' names, the error routine among
# them, glibc's four between sigaltstack and socket, and the thread pointer's last.
SYS_ORDER := $(shell sed -e '/^\#/d' $(SYSLIST) | cut -d' ' -f1 | sed -e 's/^capset$$/& cerror/' \
	-e 's/^sigaltstack$$/& clone mmap sigrestorer syscall/') aeabi_read_tp
SYS_OBJS := $(patsubst %,$(OBJ)/sys/%.o,$(SYS_ORDER))
LIBC_OBJS += $(SYS_OBJS)

objects: $(LIBC_OBJS)

# The library. Its objects are first made one (a relocatable link, which puts sections of
# one name together: all the assembly's code first, static functions of one name from
# different files side by side), in the order the library has them (libsonyc.order: folder
# by folder, mostly by name; the objects without code where their data is in the library).
# That one object is then linked between the compiler's and the library's own start files
# with the dynamic linker's library and the compiler's runtime, exporting the names in
# libsonyc.exports alone, and stripped.
LINK_ORDER := $(shell cat libsonyc.order)
ifneq ($(sort $(LINK_ORDER)),$(sort $(patsubst $(OBJ)/%,%,$(LIBC_OBJS))))
$(error libsonyc.order does not list the library's objects: \
	$(filter-out $(LINK_ORDER),$(patsubst $(OBJ)/%,%,$(LIBC_OBJS))) \
	$(filter-out $(patsubst $(OBJ)/%,%,$(LIBC_OBJS)),$(LINK_ORDER)))
endif

library: $(LIB)/libsonyc.so

$(O)/libsonyc.map: libsonyc.exports
	mkdir -p $(@D)
	{ echo '{'; echo 'global:'; sed -e 's/.*/	&;/' $<; echo 'local:'; echo '	*;'; echo '};'; } > $@

# its functions alone: a program linked with it would otherwise export the names the
# linker itself defines (_end, __bss_start), which a library without an export list has
$(LIB)/libsonyld.so: libsonyld-stub.S
	mkdir -p $(@D)
	echo '{ global: _sony_rtld_exidx; sony_rtld_pagesz; __rtld_getmutexaddr;' \
		'_rtld_set_cancel_val; _rtld_tls_set_pthread_parms;' \
		'_rtld_tls_setup_image_of_obj_pth; _rtld_tls_setup_image_pth;' \
		'local: *; };' > $(O)/libsonyld.map
	$(CC) -shared -nostdlib -Wl,-soname,libsonyld.so \
		-Wl,--version-script=$(O)/libsonyld.map -o $@ $<

$(O)/libsonyc_pic.o: $(LIBC_OBJS) libsonyc.order
	$(LD) -r -o $@ $(addprefix $(OBJ)/,$(LINK_ORDER))

$(LIB)/libsonyc.so: $(O)/libsonyc_pic.o $(O)/libsonyc.map $(LIB)/libsonyld.so \
		$(LIB)/crti.o $(LIB)/crtn.o
	$(CC) -shared -nostdlib -o $@ -Wl,-soname,libsonyc.so -Wl,--hash-style=gnu -Wl,-O1 \
		-Wl,--version-script=$(O)/libsonyc.map $(LIB)/crti.o \
		$(shell $(CC) -print-file-name=crtbeginS.o) $(O)/libsonyc_pic.o \
		-L$(LIB) -lsonyld $(shell $(CC) -print-libgcc-file-name) \
		$(shell $(CC) -print-file-name=crtendS.o) $(LIB)/crtn.o
	$(STRIP) $@

startfiles: $(START)/crt1.o $(START)/crti.o $(START)/crtn.o

$(START)/csu/%.o: csu/%.S
	mkdir -p $(@D)
	$(START_CC) -c $< -o $@

$(START)/csu/elf-init.o: csu/elf-init.c
	mkdir -p $(@D)
	$(START_CC) -O2 -fPIC -fno-omit-frame-pointer -c $< -o $@

$(START)/crt1.o: $(START)/csu/start.o $(START)/csu/elf-init.o $(START)/csu/abi-note.o
	$(LD) -r -o $@ $^

$(START)/crt%.o: csu/crt%.c
	mkdir -p $(@D)
	$(START_CC) -O2 -c $< -o $@

.PHONY: headers startfiles objects library
