#
# Makefile - NBL, the CP's boot loader (stage 2 of nbl.nui, NBL 5.0-GROVER_20100930)
#
#   make CROSS_COMPILE=<prefix> TLP_INFO=<file> [O=<output folder>]
#
# Stage 2 runs at 0xc1f01000 (DRAM 0x31f01000, mapped by its start code). It is Sony's code
# on open-source libraries, each built from its pristine release:
#   NetBSD-current's libkern, libsa and ddb's line editor of 2002-11
#   (contrib/cp/netbsd-current-20021111, with Sony's netbsd-current-20021111-nbl.patch), and
#   glibc 2.7's <arpa/tftp.h> (contrib/cp/glibc-2.7)
#   zlib 1.1.4 (contrib/cp/zlib-1.1.4, with Sony's zlib-1.1.4-nbl.patch): adler32, crc32 and
#   the decompressor
#   OpenSSL 0.9.8k (contrib/cp/openssl-0.9.8k, with Sony's openssl-0.9.8k-nbl.patch): bn, rsa
#
# $(O)/nbl-stage2.bin is the image the miniboot loads (arm/ldscript): the start code, the
# objects in stage 2's order, and the platform's scattered TLP information (TLP_INFO: the
# device family's keys, 4096 bytes no source holds). objs builds the objects only.
#

CROSS_COMPILE ?= arm-sony-linux-gnueabi-dev-
CC := $(CROSS_COMPILE)gcc
O ?= .
R := $(abspath $(CURDIR)/../../..)

# the CP kernel's code generation
CFLAGS := -Os -fno-common -fno-strict-aliasing -fno-omit-frame-pointer -fno-optimize-sibling-calls \
	-mabi=aapcs-linux -mapcs -march=armv6k -mtune=arm1136j-s -marm -mno-sched-prolog \
	-mno-thumb-interwork -msoft-float -Wall
INCLUDES := -nostdinc -isystem $(shell $(CC) -print-file-name=include) -I$(CURDIR)/include

# zlib: the release copied to $(O)/zlib/src and patched
ZLIB := $(R)/contrib/cp/zlib-1.1.4
ZLIB_PATCH := $(CURDIR)/zlib-1.1.4-nbl.patch
ZLIB_O := $(O)/zlib
ZLIB_OBJS := adler32.o crc32.o infblock.o infcodes.o inffast.o inflate.o inftrees.o infutil.o

# OpenSSL: the release copied to $(O)/openssl and patched; its headers where <openssl/...>
# finds them, but NBL's opensslconf.h (include/openssl)
SSL := $(R)/contrib/cp/openssl-0.9.8k
SSL_PATCH := $(CURDIR)/openssl-0.9.8k-nbl.patch
SSL_O := $(O)/openssl
SSL_HEADERS := crypto/crypto.h crypto/opensslv.h crypto/ossl_typ.h crypto/symhacks.h \
	crypto/asn1/asn1.h crypto/bio/bio.h crypto/buffer/buffer.h crypto/err/err.h \
	crypto/lhash/lhash.h crypto/rand/rand.h crypto/stack/stack.h crypto/stack/safestack.h \
	crypto/bn/bn.h crypto/rsa/rsa.h crypto/aes/aes.h e_os2.h
SSL_OBJS := bn_lib.o rsa_lib.o rsa_eng.o rsa_eay.o rsa_none.o rsa_pk1.o bn_ctx.o bn_mont.o \
	bn_exp.o bn_gcd.o bn_add.o bn_mul.o bn_div.o bn_word.o bn_mod.o bn_shift.o bn_sqr.o \
	bn_recp.o bn_asm.o err.o mem_clr.o mem.o aes_cbc.o aes_core.o
SSL_FLAGS := -DNBL -I$(abspath $(SSL_O))/include -I$(abspath $(SSL_O))/crypto -I$(abspath $(SSL_O))

# NetBSD: sys/ copied to $(O)/netbsd and patched; machine/ is evbarm's headers, arm/ arm's
NETBSD := $(R)/contrib/cp/netbsd-current-20021111
NETBSD_PATCH := $(CURDIR)/netbsd-current-20021111-nbl.patch
NB_O := $(O)/netbsd
NB_FLAGS := -nostdinc -D_STANDALONE -I$(NB_O)/include -I$(NB_O)/sys
# libkern, in stage 2's order
KERN_OBJS := bcmp.o bcopy.o bswap16.o bswap32.o ffs.o htonl.o htons.o inet_addr.o intoa.o \
	memchr.o ntohl.o ntohs.o qdivrem.o random.o sha1.o strcasecmp.o strcat.o strchr.o strcmp.o \
	strcpy.o strlen.o strncasecmp.o strncmp.o strncpy.o strrchr.o strtoul.o udivdi3.o umoddi3.o \
	divsi3.o memcpy.o memset.o aeabi_uldivmod.o

# libsa, in stage 2's order (NetBSD's files; Sony's own are in their own folder), built in its
# folder as Sony's was (write.c's messages name the file): cread wraps open, close, read and
# lseek; panic() does not close the files. tftp.c reads the C library's <arpa/tftp.h> (glibc's,
# contrib/cp/glibc-2.7)
SA_OBJS := arp.o bzero.o closeall.o cread.o dev.o errno.o ether.o format_bytes.o files.o fstat.o \
	globals.o in_cksum.o loadfile.o loadfile_elf32.o lseek.o memcmp.o net.o netif.o panic.o printf.o \
	read.o snprintf.o sprintf.o strerror.o subr_prf.o tftp.o twiddle.o udp.o write.o
GLIBC := $(R)/contrib/cp/glibc-2.7
SA_FLAGS := -D__INTERNAL_LIBSA_CREAD -DLIBSA_NO_CLOSE -I. -I$(abspath $(NB_O))/sys/lib/libz \
	-nostdinc -D_STANDALONE -I$(abspath $(NB_O))/include -I$(abspath $(NB_O))/sys -I$(GLIBC)/inet

# The library after libsa, in stage 2's order: NetBSD's libsa files Sony changed (built in
# libsa's folder of the patched tree, with sys/dev's clock_subr.c, usr.bin/ftp's complete.c and
# libc's qsort.c) and Sony's own (libsa/), built without automatic inlining and with BOOTP and
# DHCP; alloc.c, cons.c, env.c, load_srec.c, mbr.c and passwd.c in source order (without
# unit-at-a-time)
SB_NETBSD := alloc.o bootp.o close.o dev_net.o ioctl.o open.o
SB_DEV := clock_subr.o
SB_FTP := complete.o
SB_LIBC := qsort.o
SB_SONY := atoi.o basename.o chmod.o chown.o closedir.o conf.o cons.o dev_mmc.o devopen.o env.o \
	fileparse.o fsck.o getsecs.o globals.o link.o load.o load_srec.o load_trf.o mbr.o mkdir.o \
	mkfs.o mknod.o mpool.o \
	opendir.o passwd.o ping.o popcount.o readdir.o rename.o rmdir.o statfs.o \
	stringlist.o syslogfs.o sysmem.o unlink.o update.o update_sdm.o utimes.o
SB_OBJS := alloc.o atoi.o basename.o bootp.o chmod.o chown.o clock_subr.o close.o closedir.o \
	complete.o conf.o cons.o dev_mmc.o dev_net.o devopen.o env.o fileparse.o fsck.o getsecs.o \
	globals.o ioctl.o \
	link.o load.o load_srec.o load_trf.o mbr.o mkdir.o mkfs.o mknod.o mpool.o open.o opendir.o \
	passwd.o ping.o popcount.o qsort.o readdir.o rename.o rmdir.o statfs.o stringlist.o \
	syslogfs.o sysmem.o unlink.o update.o update_sdm.o utimes.o
SB_FLAGS := -fno-inline-functions -DSUPPORT_BOOTP -DSUPPORT_DHCP
$(NB_O)/sb/alloc.o $(NB_O)/sb/cons.o $(NB_O)/sb/dev_mmc.o $(NB_O)/sb/env.o $(NB_O)/sb/load_srec.o $(NB_O)/sb/mbr.o \
	$(NB_O)/sb/passwd.o: SB_FLAGS += -fno-unit-at-a-time

# UVFAT, Sony's FAT library, and NBL's file system on it (uvfat.c), after OpenSSL
UVFAT_O := $(O)/uvfat
UVFAT_OBJS := uvfat.o uvfat_if.o uvfat_port.o uvfat_rawio.o uvfat_util.o

# ddb's line editor and output code, the shell's, after UVFAT: built in the patched tree's sys/ddb
# with a history of 1024 bytes and no pager
DDB_OBJS := db_input.o db_output.o
DDB_FLAGS := -DDDB_HISTORY_SIZE=1024 -DDB_MAX_LINE=0 -I$(abspath $(NB_O))/sys/lib/libsa \
	-I$(CURDIR)/libsa

# the shell's commands, after ddb, one file each, in alphabetical order
CMD_O := $(O)/commands
CMD_OBJS := aboot.o boot.o bootprof_cmds.o cat.o chmod.o chown.o cksum.o clearenv.o \
	cp.o dump.o echo.o exec.o fdisk.o fill.o fsck.o functab.o go.o help.o ifconfig.o ln.o load.o \
	log.o ls.o memcmp.o mkdir.o mkfs.o mknod.o mv.o nblargs.o nblconfig.o nsh.o \
	passwd.o ping.o printenv.o repeat.o reset.o rm.o rmdir.o save.o sdmlog_cmds.o \
	setenv.o sleep.o stat.o time.o update.o version.o

# diag's commands (the diag command and the hardware tests it runs), after the commands, in
# alphabetical order
DIAG_O := $(O)/diag
DIAG_OBJS := diag.o ethernet.o macaddr.o memtest.o mii.o mmc.o

# NBL's own files, after the drivers, in alphabetical order; bootprof.c is the boot profile
# code the bootprof program has too, its header in sdmdrv's bootprof/. Among them the
# files of sdmdrv that NBL builds as well, from their folders there
MAIN_O := $(O)/main
MAIN_OBJS := boot_time.o bootprof.o bootprof_auth.o bootprof_sdmwl.o bootprof_sdmwl_nbl.o \
	bootsel.o fsimage.o initrd.o log.o main.o nbl_exec.o nbl_mach.o nbl_sdmwl.o nblargs.o \
	nblcfg_sdmwl.o nblver_nblargs.o rtt.o sdm.o sdm_file.o sdm_flash.o sdm_nblargs.o sdmlog.o \
	sdmreg.o sdmwl.o shell.o
MAIN_BOOTPROF := bootprof_sdmwl.o
MAIN_SDMDRV := nblcfg_sdmwl.o sdm.o sdmlog.o sdmreg.o sdmwl.o
SDMDRV := $(R)/NGP/grover/build/secure/linux/5_0_GROVER/drivers26/snsc/sdm/sdmdrv
BOOTPROF := $(SDMDRV)/bootprof

# the drivers, after NBL's own files: dev/ (the UART and the LAN9118), with NetBSD's
# mii_bitbang.c (sys/dev/mii, built in the patched tree)
DEV_O := $(O)/dev
DEV_OBJS := 16550.o if_lan9118.o mii_bitbang.o csi.o mmc.o mmcif.o
DEV_NETBSD := mii_bitbang.o

# the CPU's files, after the drivers: the BIOS and the exception reports, NetBSD 4.0's cache and
# TLB code (contrib/cp/netbsd-4.0, unchanged, assembled for the ARM1136), the cache setup,
# Linux's boot
ARM_O := $(O)/arm
ARM_OBJS := bios.o cpufunc_asm.o cpufunc_asm_arm11.o cpufunc_asm_armv5.o cpufunc_cp15.o linux.o \
	locore.o mmu.o target.o target_fdisk.o target_update.o
ARM_ASM := locore.o start.o
ARM_NETBSD := cpufunc_asm.o cpufunc_asm_arm11.o cpufunc_asm_armv5.o
NETBSD4 := $(R)/contrib/cp/netbsd-4.0
NB4_O := $(O)/netbsd-4.0
# Grover's platform, after the CPU's: its console and nbl_mach
GROVER_O := $(O)/grover
GROVER_OBJS := console.o platform.o macaddr.o startup.o fatal.o
# the EMMA Mobile 1's drivers, after the platform's: its clocks, DMA controller and SD interfaces
EM1_O := $(O)/em1
EM1_OBJS := clock.o dmac.o sdi.o
# in stage 2's order: the board's ethernet address after the SoC's DMA controller
PLATFORM_OBJS := $(GROVER_O)/console.o $(GROVER_O)/platform.o $(EM1_O)/clock.o $(EM1_O)/dmac.o \
	$(GROVER_O)/macaddr.o $(EM1_O)/sdi.o
# the CPU's and the platform's C files in source order (without unit-at-a-time)
$(addprefix $(ARM_O)/,$(filter-out $(ARM_NETBSD) $(ARM_ASM),$(ARM_OBJS))) \
	$(addprefix $(GROVER_O)/,$(GROVER_OBJS)): CFLAGS += -fno-unit-at-a-time

# the secure boot code, after the platform's files: sdmdrv's TLP files, built from their
# folder there (tlp.c with the SDM registry's headers, platform.c and platform_crypt.c with
# the C library's and OpenSSL's)
TLP_O := $(O)/tlp
TLP_SDMDRV := tlp.o
TLP_PLATFORM := platform.o platform_crypt.o
TLP_SSL := tlp_rsa.o
TLP_NBL := tlp_key.o tlp_exec.o platform_nbl.o tlp_sha1.o hmac.o tlp_digest.o tlp_malloc.o
TLP_OBJS := tlp_if.o $(TLP_SDMDRV) $(TLP_SSL) $(TLP_PLATFORM) $(TLP_NBL)
# NBL's files built one function at a time, in source order
$(addprefix $(TLP_O)/,tlp_if.o tlp_rsa.o $(TLP_NBL)): CFLAGS += -fno-unit-at-a-time

# the secure boot code in stage 2's order: the TLP library's and OpenSSL's objects as Sony's
# link took them from their archives, each where the objects before it first need it
SECURE_OBJS := $(addprefix $(TLP_O)/,tlp_if.o tlp.o tlp_rsa.o platform.o tlp_key.o tlp_exec.o \
	platform_nbl.o tlp_sha1.o) $(addprefix $(SSL_O)/obj/,bn_lib.o rsa_lib.o rsa_eng.o) \
	$(addprefix $(TLP_O)/,hmac.o platform_crypt.o tlp_digest.o) \
	$(addprefix $(SSL_O)/obj/,err.o mem_clr.o mem.o rsa_eay.o rsa_none.o rsa_pk1.o aes_cbc.o \
	aes_core.o) $(TLP_O)/tlp_malloc.o \
	$(addprefix $(SSL_O)/obj/,bn_ctx.o bn_mont.o bn_exp.o bn_gcd.o bn_add.o bn_mul.o bn_div.o \
	bn_word.o bn_mod.o bn_shift.o bn_sqr.o bn_recp.o bn_asm.o)

OBJS := $(addprefix $(NB_O)/obj/,$(KERN_OBJS)) $(addprefix $(NB_O)/sa/,$(SA_OBJS)) \
	$(addprefix $(NB_O)/sb/,$(SB_OBJS)) $(addprefix $(ZLIB_O)/,$(ZLIB_OBJS)) \
	$(addprefix $(UVFAT_O)/,$(UVFAT_OBJS)) \
	$(addprefix $(NB_O)/ddb/,$(DDB_OBJS)) $(addprefix $(CMD_O)/,$(CMD_OBJS)) \
	$(addprefix $(DIAG_O)/,$(DIAG_OBJS)) $(addprefix $(MAIN_O)/,$(MAIN_OBJS)) \
	$(addprefix $(DEV_O)/,$(DEV_OBJS)) $(addprefix $(ARM_O)/,$(ARM_OBJS)) \
	$(PLATFORM_OBJS) $(SECURE_OBJS)

# the start code, linked where the miniboot loads the image (arm/ldscript)
START_OBJS := $(ARM_O)/start.o $(GROVER_O)/startup.o $(GROVER_O)/fatal.o $(ARM_O)/mmu.o

# the platform's scattered TLP information, the image's last 4096 bytes: the device family's
# keys, which no source holds (TLP_INFO names the file)
TLP_INFO_O := $(TLP_O)/scattered_tlp_info.o

all: $(O)/nbl-stage2.bin

objs: $(START_OBJS) $(OBJS)

$(TLP_INFO_O): $(TLP_INFO)
	@test -n "$(TLP_INFO)" || { echo "TLP_INFO: the scattered TLP information's file" >&2; exit 1; }
	@mkdir -p $(dir $@)
	cp $(TLP_INFO) $(TLP_O)/scattered_tlp_info
	cd $(TLP_O) && $(CROSS_COMPILE)objcopy -I binary -O elf32-littlearm -B arm \
		--rename-section .data=.tlpinfo,alloc,load,data,contents \
		--redefine-sym _binary_scattered_tlp_info_start=platform_scattered_tlp_info \
		scattered_tlp_info $@

$(O)/nbl-stage2.elf: arm/ldscript $(START_OBJS) $(OBJS) $(TLP_INFO_O)
	$(CROSS_COMPILE)ld -T arm/ldscript -Map $(O)/nbl-stage2.map -o $@ \
		$(START_OBJS) $(filter-out $(START_OBJS),$(OBJS)) $(TLP_INFO_O)

$(O)/nbl-stage2.bin: $(O)/nbl-stage2.elf
	$(CROSS_COMPILE)objcopy -O binary $< $@

$(ZLIB_O)/.patched: $(ZLIB_PATCH)
	rm -rf $(ZLIB_O)/src && mkdir -p $(ZLIB_O)/src
	cp -a $(ZLIB)/. $(ZLIB_O)/src/
	cd $(ZLIB_O)/src && patch -s --strip=1 < $(ZLIB_PATCH)
	touch $@

$(ZLIB_O)/%.o: $(ZLIB_O)/.patched
	$(CC) $(CFLAGS) $(INCLUDES) -c $(ZLIB_O)/src/$*.c -o $@

$(NB_O)/.patched: $(NETBSD_PATCH)
	rm -rf $(NB_O) && mkdir -p $(NB_O)/include
	cp -a $(NETBSD)/. $(NB_O)/
	cd $(NB_O) && patch -s --strip=1 < $(NETBSD_PATCH)
	ln -s ../sys/arch/evbarm/include $(NB_O)/include/machine
	ln -s ../sys/arch/arm/include $(NB_O)/include/arm
	touch $@

$(NB_O)/obj/%.o: $(NB_O)/.patched
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(NB_FLAGS) -c $(NB_O)/sys/lib/libkern/$*.c -o $@

$(addprefix $(NB_O)/obj/,divsi3.o memcpy.o memset.o aeabi_uldivmod.o): $(NB_O)/obj/%.o: \
		$(NB_O)/.patched
	@mkdir -p $(dir $@)
	$(CC) $(NB_FLAGS) -D_LOCORE -D_KERNEL -mabi=aapcs-linux -march=armv6k -marm \
		-c $(NB_O)/sys/lib/libkern/arch/arm/$*.S -o $@

$(NB_O)/sa/%.o: $(NB_O)/.patched
	@mkdir -p $(dir $@)
	cd $(NB_O)/sys/lib/libsa && $(CC) $(CFLAGS) $(SA_FLAGS) -c $*.c -o $(abspath $@)

$(addprefix $(NB_O)/sb/,$(SB_NETBSD)): $(NB_O)/sb/%.o: $(NB_O)/.patched
	@mkdir -p $(dir $@)
	cd $(NB_O)/sys/lib/libsa && $(CC) $(CFLAGS) $(SB_FLAGS) $(SA_FLAGS) -c $*.c -o $(abspath $@)

$(addprefix $(NB_O)/sb/,$(SB_DEV)): $(NB_O)/sb/%.o: $(NB_O)/.patched
	@mkdir -p $(dir $@)
	cd $(NB_O)/sys/lib/libsa && $(CC) $(CFLAGS) $(SB_FLAGS) $(SA_FLAGS) -c ../../dev/$*.c -o $(abspath $@)

$(addprefix $(NB_O)/sb/,$(SB_FTP)): $(NB_O)/sb/%.o: $(NB_O)/.patched
	@mkdir -p $(dir $@)
	cd $(NB_O)/usr.bin/ftp && $(CC) $(CFLAGS) $(SB_FLAGS) $(SA_FLAGS) \
		-I$(abspath $(NB_O))/sys/lib/libsa -I$(CURDIR)/libsa -c $*.c -o $(abspath $@)

$(addprefix $(NB_O)/sb/,$(SB_LIBC)): $(NB_O)/sb/%.o: $(NB_O)/.patched
	@mkdir -p $(dir $@)
	cd $(NB_O)/lib/libc/stdlib && $(CC) $(CFLAGS) $(SB_FLAGS) $(SA_FLAGS) \
		-I$(abspath $(NB_O))/sys/lib/libsa -c $*.c -o $(abspath $@)

$(addprefix $(NB_O)/sb/,$(SB_SONY)): $(NB_O)/sb/%.o: libsa/%.c $(NB_O)/.patched
	@mkdir -p $(dir $@)
	cd libsa && $(CC) $(CFLAGS) $(SB_FLAGS) $(SA_FLAGS) -I$(abspath $(NB_O))/sys/lib/libsa \
		-I$(SDMDRV) -I$(CURDIR) -c $*.c -o $(abspath $@)

$(addprefix $(UVFAT_O)/,$(UVFAT_OBJS)): $(UVFAT_O)/%.o: uvfat/%.c $(NB_O)/.patched
	@mkdir -p $(dir $@)
	cd uvfat && $(CC) $(CFLAGS) $(SA_FLAGS) -I$(abspath $(NB_O))/sys/lib/libsa -I$(CURDIR)/libsa \
		-c $*.c -o $(abspath $@)

$(addprefix $(NB_O)/ddb/,$(DDB_OBJS)): $(NB_O)/ddb/%.o: $(NB_O)/.patched
	@mkdir -p $(dir $@)
	cd $(NB_O)/sys/ddb && $(CC) $(CFLAGS) $(SA_FLAGS) $(DDB_FLAGS) -c $*.c -o $(abspath $@)

$(addprefix $(CMD_O)/,$(CMD_OBJS)): $(CMD_O)/%.o: commands/%.c $(NB_O)/.patched
	@mkdir -p $(dir $@)
	cd commands && $(CC) $(CFLAGS) $(SA_FLAGS) -I$(abspath $(NB_O))/sys/lib/libsa -I$(CURDIR)/libsa \
		-I$(CURDIR) -I$(BOOTPROF) -I$(SDMDRV) -c $*.c -o $(abspath $@)

$(addprefix $(DIAG_O)/,$(DIAG_OBJS)): $(DIAG_O)/%.o: diag/%.c $(NB_O)/.patched
	@mkdir -p $(dir $@)
	cd diag && $(CC) $(CFLAGS) $(SA_FLAGS) -I$(abspath $(NB_O))/sys/lib/libsa -I$(CURDIR)/libsa \
		-I$(CURDIR) -I$(CURDIR)/commands -c $*.c -o $(abspath $@)

$(addprefix $(MAIN_O)/,$(filter-out $(MAIN_BOOTPROF) $(MAIN_SDMDRV),$(MAIN_OBJS))): $(MAIN_O)/%.o: %.c \
		$(NB_O)/.patched
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(SA_FLAGS) -I$(abspath $(NB_O))/sys/lib/libsa -I$(CURDIR)/libsa \
		-I$(BOOTPROF) -I$(SDMDRV) -c $*.c -o $(abspath $@)

$(addprefix $(DEV_O)/,$(filter-out $(DEV_NETBSD),$(DEV_OBJS))): $(DEV_O)/%.o: dev/%.c \
		$(NB_O)/.patched
	@mkdir -p $(dir $@)
	cd dev && $(CC) $(CFLAGS) $(SA_FLAGS) -I$(abspath $(NB_O))/sys/lib/libsa -I$(CURDIR)/libsa \
		-I$(CURDIR) -c $*.c -o $(abspath $@)

$(addprefix $(DEV_O)/,$(DEV_NETBSD)): $(DEV_O)/%.o: $(NB_O)/.patched
	@mkdir -p $(dir $@)
	cd $(NB_O)/sys/dev/mii && $(CC) $(CFLAGS) $(SA_FLAGS) -I$(abspath $(NB_O))/sys/lib/libsa \
		-I$(CURDIR)/libsa -c $*.c -o $(abspath $@)

$(addprefix $(ARM_O)/,$(filter-out $(ARM_NETBSD) $(ARM_ASM),$(ARM_OBJS))): $(ARM_O)/%.o: arm/%.c \
		$(NB_O)/.patched
	@mkdir -p $(dir $@)
	cd arm && $(CC) $(CFLAGS) $(SA_FLAGS) -I$(abspath $(NB_O))/sys/lib/libsa -I$(CURDIR)/libsa \
		-I$(CURDIR) -I$(BOOTPROF) -c $*.c -o $(abspath $@)
$(addprefix $(GROVER_O)/,$(GROVER_OBJS)): $(GROVER_O)/%.o: grover/%.c $(NB_O)/.patched
	@mkdir -p $(dir $@)
	cd grover && $(CC) $(CFLAGS) $(SA_FLAGS) -I$(abspath $(NB_O))/sys/lib/libsa \
		-I$(CURDIR)/libsa -I$(CURDIR) -c $*.c -o $(abspath $@)
$(addprefix $(EM1_O)/,$(EM1_OBJS)): $(EM1_O)/%.o: em1/%.c $(NB_O)/.patched
	@mkdir -p $(dir $@)
	cd em1 && $(CC) $(CFLAGS) $(SA_FLAGS) -I$(abspath $(NB_O))/sys/lib/libsa \
		-I$(CURDIR)/libsa -I$(CURDIR) -c $*.c -o $(abspath $@)
$(addprefix $(ARM_O)/,$(ARM_ASM)): $(ARM_O)/%.o: arm/%.S
	@mkdir -p $(dir $@)
	$(CC) -mabi=aapcs-linux -march=armv6k -marm -c $< -o $@
# linux.c: Linux's <asm/setup.h>, the boot parameters' tags (contrib/cp/linux-2.6.23.17)
LINUX := $(R)/contrib/cp/linux-2.6.23.17
$(ARM_O)/linux.o: CFLAGS += -I$(abspath $(O))/linux/arm/include
$(ARM_O)/linux.o: $(O)/linux/arm/include/asm
$(O)/linux/arm/include/asm:
	@mkdir -p $(dir $@)
	ln -sfn $(LINUX)/include/asm-arm $@
$(NB4_O)/include/.links:
	@mkdir -p $(dir $@)
	ln -sfn $(NETBSD4)/sys/arch/evbarm/include $(NB4_O)/include/machine
	ln -sfn $(NETBSD4)/sys/arch/arm/include $(NB4_O)/include/arm
	touch $@
$(addprefix $(ARM_O)/,$(ARM_NETBSD)): $(ARM_O)/%.o: $(NETBSD4)/sys/arch/arm/arm/%.S \
		$(NB4_O)/include/.links
	@mkdir -p $(dir $@)
	$(CC) -nostdinc -D_STANDALONE -D_LOCORE -mabi=aapcs-linux -mcpu=arm1136j-s -marm \
		-I$(NB4_O)/include -c $< -o $@
$(addprefix $(MAIN_O)/,$(MAIN_BOOTPROF)): $(MAIN_O)/%.o: $(BOOTPROF)/%.c $(NB_O)/.patched
	@mkdir -p $(dir $@)
	cd $(BOOTPROF) && $(CC) $(CFLAGS) $(SA_FLAGS) \
		-isystem $(shell $(CC) -print-file-name=include) -I$(abspath $(NB_O))/sys/lib/libsa \
		-I$(CURDIR)/libsa -c $*.c -o $(abspath $@)

# Sony's <linux/nblver_nblargs.h>, which NBL shares with the kernel (with NBL defined), from
# Linux's changes
LINUX_PATCH := $(R)/NGP/grover/build/secure/linux/5_0_GROVER/kernel26/linux-2.6.23.17-sce.patch
LINUX_INC := $(O)/linux/include
$(MAIN_O)/nblver_nblargs.o: CFLAGS += -DNBL -I$(abspath $(LINUX_INC))
$(MAIN_O)/nblver_nblargs.o: $(LINUX_INC)/linux/nblver_nblargs.h
# a file Linux's changes add, $(1) (in the patch's tree), as the kernel's includes see it
PATCH_FILE = awk -v p='+++ b/$(1)' 'index($$0, p) == 1 { f = 1; next } \
	f && /^(diff|@@)/ { if ($$1 == "diff") exit; next } f { print substr($$0, 2) }' $(LINUX_PATCH)
$(LINUX_INC)/linux/nblver_nblargs.h: $(LINUX_PATCH)
	@mkdir -p $(dir $@)
	$(call PATCH_FILE,include/linux/nblver_nblargs.h) > $@
# target.c: Grover's <asm/arch/grover/board.h>, its pins and board types
$(ARM_O)/target.o: CFLAGS += -I$(abspath $(LINUX_INC))
$(ARM_O)/target.o: $(LINUX_INC)/asm/arch/grover/board.h
$(LINUX_INC)/asm/arch/grover/board.h: $(LINUX_PATCH)
	@mkdir -p $(dir $@)
	$(call PATCH_FILE,include/asm-arm/arch-mp200/grover/board.h) > $@
# platform.c: Grover's board.h, Linux's <asm/setup.h> (linux.h) and sdmdrv's nblcfg.h
$(GROVER_O)/platform.o: CFLAGS += -I$(abspath $(LINUX_INC)) -I$(abspath $(O))/linux/arm/include \
	-I$(SDMDRV)
$(GROVER_O)/platform.o: $(LINUX_INC)/asm/arch/grover/board.h $(O)/linux/arm/include/asm

# mmcif.c: built without automatic inlining (mmc_get_handle() calls
# mmc_bus_get_mode())
$(DEV_O)/mmcif.o: CFLAGS += -fno-inline-functions

# sdm.c: only its inline functions are inlined (sdm_defaultcapflags() stays a call), as in the
# kernel's build of it
$(MAIN_O)/sdm.o: CFLAGS += -fno-inline-functions
$(addprefix $(MAIN_O)/,$(MAIN_SDMDRV)): $(MAIN_O)/%.o: $(SDMDRV)/%.c $(NB_O)/.patched
	@mkdir -p $(dir $@)
	cd $(SDMDRV) && $(CC) $(CFLAGS) $(SA_FLAGS) \
		-isystem $(shell $(CC) -print-file-name=include) -I$(abspath $(NB_O))/sys/lib/libsa \
		-I$(CURDIR)/libsa -I$(CURDIR) -c $*.c -o $(abspath $@)

$(addprefix $(TLP_O)/,$(filter-out $(TLP_SDMDRV) $(TLP_PLATFORM) $(TLP_SSL),$(TLP_OBJS))): \
		$(TLP_O)/%.o: tlp/%.c $(NB_O)/.patched
	@mkdir -p $(dir $@)
	cd tlp && $(CC) $(CFLAGS) $(SA_FLAGS) -I$(abspath $(NB_O))/sys/lib/libsa -I$(CURDIR)/libsa \
		-I$(CURDIR) -I$(SDMDRV) -c $*.c -o $(abspath $@)
$(addprefix $(TLP_O)/,$(TLP_SSL)): $(TLP_O)/%.o: tlp/%.c $(SSL_O)/.patched
	@mkdir -p $(dir $@)
	cd tlp && $(CC) $(CFLAGS) $(INCLUDES) $(SSL_FLAGS) -c $*.c -o $(abspath $@)
$(addprefix $(TLP_O)/,$(TLP_SDMDRV)): $(TLP_O)/%.o: $(SDMDRV)/%.c $(NB_O)/.patched
	@mkdir -p $(dir $@)
	cd $(SDMDRV) && $(CC) $(CFLAGS) $(SA_FLAGS) \
		-isystem $(shell $(CC) -print-file-name=include) -I$(abspath $(NB_O))/sys/lib/libsa \
		-I$(CURDIR)/libsa -I$(CURDIR) -c $*.c -o $(abspath $@)
$(addprefix $(TLP_O)/,$(TLP_PLATFORM)): $(TLP_O)/%.o: $(SDMDRV)/%.c $(SSL_O)/.patched
	@mkdir -p $(dir $@)
	cd $(SDMDRV) && $(CC) $(CFLAGS) $(INCLUDES) -I$(SSL_O)/include -c $*.c -o $(abspath $@)

$(SSL_O)/.patched: $(SSL_PATCH)
	rm -rf $(SSL_O) && mkdir -p $(SSL_O)/include/openssl
	cp -a $(SSL)/. $(SSL_O)/
	cd $(SSL_O) && patch -s --strip=1 < $(SSL_PATCH)
	cp $(addprefix $(SSL_O)/,$(SSL_HEADERS)) $(SSL_O)/include/openssl/
	touch $@

$(SSL_O)/obj/bn_%.o: $(SSL_O)/.patched
	@mkdir -p $(dir $@)
	cd $(SSL_O)/crypto/bn && $(CC) $(CFLAGS) $(INCLUDES) $(SSL_FLAGS) -c bn_$*.c -o $(abspath $@)

$(SSL_O)/obj/aes_%.o: $(SSL_O)/.patched
	@mkdir -p $(dir $@)
	cd $(SSL_O)/crypto/aes && $(CC) $(CFLAGS) $(INCLUDES) $(SSL_FLAGS) -c aes_$*.c -o $(abspath $@)

$(SSL_O)/obj/mem_clr.o $(SSL_O)/obj/mem.o: $(SSL_O)/obj/%.o: $(SSL_O)/.patched
	@mkdir -p $(dir $@)
	cd $(SSL_O)/crypto && $(CC) $(CFLAGS) $(INCLUDES) $(SSL_FLAGS) -c $*.c -o $(abspath $@)

$(SSL_O)/obj/err.o: $(SSL_O)/.patched
	@mkdir -p $(dir $@)
	cd $(SSL_O)/crypto/err && $(CC) $(CFLAGS) $(INCLUDES) $(SSL_FLAGS) -c err.c -o $(abspath $@)

$(SSL_O)/obj/rsa_%.o: $(SSL_O)/.patched
	@mkdir -p $(dir $@)
	cd $(SSL_O)/crypto/rsa && $(CC) $(CFLAGS) $(INCLUDES) $(SSL_FLAGS) -c rsa_$*.c -o $(abspath $@)

clean:
	rm -rf $(START_OBJS) $(OBJS) $(SSL_O) $(NB_O) $(ZLIB_O) $(UVFAT_O) $(CMD_O) $(MAIN_O) $(DEV_O) \
		$(TLP_O) $(O)/nbl-stage2.elf $(O)/nbl-stage2.map $(O)/nbl-stage2.bin

.PHONY: all objs clean
