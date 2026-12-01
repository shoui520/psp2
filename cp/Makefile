# devkit_cp: the Communication Processor update (PUP package type 0xb, TOOL/DEBUGGER PUPs).
# The CP is the devkit's GCP board, "grover" (NEC EMMA Mobile1, mach-mp200, ARM1176), running
# Sony CE Linux 5.0; it bridges the host PC (USB) and the Vita (SDIO). CP 1.3.0.1, the same
# package in every TOOL/DEBUGGER firmware that carries one.
#
# Package (CpUp: header, AES-128-CBC encrypted tar.gz, RSA key blob; package/spec):
#   nbl.nui        miniboot/ + nbl/: Sony's boot loader (NBL 5.0-GROVER_20100930)
#   vmlinux.trf    Linux 2.6.23.17-alp_nl-grover: linux-2.6.23.17 (contrib/cp) with Sony CE
#                  Linux's changes (build/secure/linux/5_0_GROVER/kernel26/*.patch)
#   fsimage0.trf   rootfs/ (AXFS): BusyBox 1.4.2, Sony's C library and toolchain runtime,
#                  OpenSSL 0.9.8g, zlib 1.2.3, Sony's /sbin/init
#   fsimage1.trf   confidential/ (AXFS, encrypted), mounted at /confidential: Sony's programs,
#                  the SDM driver (build/secure/linux/5_0_GROVER/drivers26/snsc/sdm/sdmdrv),
#                  and SCE's DECI drivers (sys/internal/deci/driver)
#   normal0.txt normal1.txt pre.sh post.sh spec   package/, verbatim
#
# Builds on Linux (python3 tools/host.py linux -- make -C cp ...), with Sony CE Linux's
# compilers (toolchains/build-cp-gcc.sh, both builds, and toolchains/build-cp-make.sh):
#   kernel    $(OUT)/kernel26/arch/arm/boot/Image (vmlinux.trf's payload)
#   modules   $(OUT)/modules/sce_gpio.ko, sce_sdio.ko, sce_usb.ko
# OUT must be on a case-sensitive file system. A module's own messages carry its source
# path (__FILE__): Sony built sce_sdio in DECI_SD=/mnt/hgfs/share/ngp/svn/sys/trunk/internal/
# deci/driver and sce_usb in DECI_USB=/home/xmokuno/PSP2/CP/SR/sys/trunk/internal/deci/driver;
# the drivers are copied to those folders (default: under OUT) before they are built.
#
#   sdmdrv    $(OUT)/modules/sdmdrv.ko: the SDM driver, with OpenSSL 0.9.8g's AES (contrib/cp)
#             copied in; Sony built it in SDM=/home/build/work/src/ngp/cp/trunk/build/secure/
#             linux/5_0_GROVER/drivers26 (default: under OUT)
#   miniboot  $(OUT)/miniboot/miniboot.bin: the boot loader's first stage
#   nbl       $(OUT)/nbl/nbl-stage2.bin: the boot loader's stage 2 (nbl/Makefile); it ends with
#             the platform's scattered TLP information, the device family's keys, which no
#             source holds: TLP_INFO names its file (4096 bytes, the end of Sony's stage 2)
#   nbl.nui   $(OUT)/nbl.nui: tools/mknui.py packs the two stages, with Sony's salt, iv and
#             key (NBL_SALT, NBL_IV, NBL_KEY) and grover's board id (NBL_SEED)
#
#   programs  $(OUT)/confidential/sony/bin/<program>/*.o: Sony's programs of /confidential
#             (confidential/Makefile), compiled against libsonyc's headers (lib/libsonyc),
#             OpenSSL 0.9.8g's and zlib 1.2.3's (contrib/cp); bootprof, nblconfig, nblenv,
#             all linked: against libsonyc.so, nblupdate with libz, cuiutil with libcrypto,
#             dfcpm with the thread, C++ and math libraries
#   libsonyc  $(OUT)/libsonyc/lib/libsonyc.so: the C library (lib/libsonyc/Makefile), NetBSD's,
#             FreeBSD's and glibc's sources with Sony's changes and Sony's own, linked as the
#             original was; the name service switch's lexer and parser are not in it yet
#   libsonycrypt  $(OUT)/libsonycrypt/lib/libsonycrypt.so: crypt(), NetBSD 3.1's libcrypt
#             with Sony's change (lib/libsonycrypt/Makefile), linked against libsonyc.so
#   libsonydl  $(OUT)/libsonydl/lib/libsonydl.so: dlopen() and the rest of <dlfcn.h> over the
#             dynamic linker's functions (lib/libsonydl/Makefile), dlerror.c glibc 2.7's
#             with Sony's changes
#   libsonym  $(OUT)/libsonym/lib/libsonym.so: the math library, NetBSD 3.1's libm with the
#             error mode fixed (lib/libsonym/Makefile)
#   libsonyrt  $(OUT)/libsonyrt/lib/libsonyrt.so: <aio.h>'s functions, Sony's own, over
#             threads (lib/libsonyrt/Makefile)
#   libsonypthread  $(OUT)/libsonypthread/lib/libsonypthread.so: the thread library,
#             Sony's own (lib/libsonypthread/Makefile)
#   libsonythread_db  $(OUT)/libsonythread_db/lib/libsonythread_db.so: what a debugger
#             loads to see the threads (lib/libsonythread_db/Makefile)
#   libsonyld  $(OUT)/libsonyld/lib/sonyld.so: the dynamic linker, NetBSD's ld.elf_so with
#             Sony's changes, linked against libsonyc's objects (lib/libsonyld/Makefile)
#   rootfs    $(OUT)/rootfs: the root file system's other parts (rootfs/Makefile):
#             /usr/lib/libz.so.1.2.3, zlib 1.2.3 (contrib/cp)
#   openssl   $(OUT)/rootfs/usr/lib/libcrypto.so.0.9.8, libssl.so.0.9.8, ssl/engines, with
#             pkgconfig, ssl/misc and /etc/ssl/openssl.cnf: OpenSSL 0.9.8g as Debian packaged
#             it, with Sony's changes (rootfs/Makefile; after libsonydl and gcclibs)
#   eeprom, etc  $(OUT)/rootfs/etc: the USB hub's EEPROM program and image, /etc's text files
#   busybox   $(OUT)/rootfs/bin/busybox: BusyBox 1.4.2 with Sony's changes and configuration
#             (rootfs/Makefile; built by BusyBox's makefiles with the make of its day)
#   gcclibs   $(OUT)/gcclibs/lib/libsonygcc_s.so.1, libsonystdc++.so.6.0.8 and
#             libsonysupc++.so.6.0.8: the compiler's runtime libraries, from GCC built again
#             against libsonyc (toolchains/build-cp-gcc-libs.sh, after build-cp-gcc.sh)
#
# Still skeletons: SCEI's programs, the file system images and the package.

R := $(abspath $(CURDIR)/..)
TC ?= $(or $(PSP2_TOOLCHAINS),$(R)/toolchains/install)
OUT ?= $(R)/build-cp
CC_5028 := $(TC)/cp-gcc-4.1.2/bin
CC_5022 := $(TC)/cp-gcc-4.1.2-5.0.2.2/bin
CP_MAKE := $(CC_5028)/make
# the programs' start files, built by the earlier compiler, and the compiler's shared
# runtime their links name when gcclibs has built it
START_5022 := $(OUT)/libsonyc/start-5.0.2.2
GCC_S := $(OUT)/gcclibs/lib/libsonygcc_s.so.1
KBUILD := CP_MAKE=$(CP_MAKE) $(R)/tools/cpkbuild.sh

KERNEL := $(OUT)/kernel26
KERNEL_SRC := $(R)/contrib/cp/linux-2.6.23.17
KERNEL_PATCH := $(CURDIR)/build/secure/linux/5_0_GROVER/kernel26/linux-2.6.23.17-sce.patch

DECI := $(R)/sys/internal/deci/driver
SDM_SRC := $(CURDIR)/build/secure/linux/5_0_GROVER/drivers26
SDM ?= $(OUT)/sdm/drivers26
SSL := $(R)/contrib/cp/openssl-0.9.8g
DECI_GPIO ?= $(OUT)/deci-gpio/driver
DECI_SD ?= $(OUT)/deci-sd/driver
DECI_USB ?= $(OUT)/deci-usb/driver
# sce_gpio prints the revision Sony's build was made from
GPIO_SVN_REVISION := 79662
MINIBOOT := $(OUT)/miniboot
NBL := $(OUT)/nbl/nbl-stage2.bin
# nbl.nui's parameter block, as Sony's: the chain's first word, stage 2's iv and key, and the
# board id its keys come from (grover's strapping pins)
NBL_SALT := 0xcd56c506
NBL_IV := 0x3d0e58a3
NBL_KEY := 0xded7c26c
NBL_SEED := 0x5a

PROGRAMS := confidential/scei/bin/dfcpm confidential/scei/bin/i2c \
	confidential/scei/bin/battery_command confidential/sony/bin/bootprof \
	confidential/sony/bin/cuiutil confidential/sony/bin/nblconfig \
	confidential/sony/bin/nblenv confidential/sony/bin/nblupdate

all: kernel modules sdmdrv miniboot

# the kernel: pristine Linux, Sony's patch, Sony's .config (in the patch)
$(KERNEL)/.patched: $(KERNEL_PATCH)
	rm -rf $(KERNEL) && mkdir -p $(KERNEL)
	cp -a $(KERNEL_SRC)/. $(KERNEL)/
	cd $(KERNEL) && patch -s --strip=1 < $(KERNEL_PATCH)
	touch $@

# built once: every relink of vmlinux counts up the build number in its banner (#1)
$(KERNEL)/arch/arm/boot/Image: $(KERNEL)/.patched
	$(KBUILD) $(CC_5028) $(KERNEL) Image modules

kernel: $(KERNEL)/arch/arm/boot/Image

# SCE's DECI drivers, against the kernel's tree (Module.symvers, headers)
define deci_module	# <name> <dir in the driver tree> <copy of the tree> <compiler> [make args]
	rm -rf $(3) && mkdir -p $(3) && cp -a $(DECI)/. $(3)/
	$(KBUILD) $(4) $(3)/$(2) KERNELDIR=$(KERNEL) $(5) modules
	mkdir -p $(OUT)/modules
	$(4)/arm-sony-linux-gnueabi-dev-strip --strip-unneeded -o $(OUT)/modules/$(1).ko $(3)/$(2)/$(1).ko
endef

modules: $(KERNEL)/arch/arm/boot/Image
	$(call deci_module,sce_gpio,gpio/cp,$(DECI_GPIO),$(CC_5028),SVN_REVISION=$(GPIO_SVN_REVISION))
	$(call deci_module,sce_sdio,sd/cp,$(DECI_SD),$(CC_5028))
	$(call deci_module,sce_usb,usb/cp,$(DECI_USB),$(CC_5022))

# the SDM driver, against the kernel's tree; OpenSSL's AES as its Makefile says
sdmdrv: $(KERNEL)/arch/arm/boot/Image
	rm -rf $(SDM) && mkdir -p $(SDM) && cp -a $(SDM_SRC)/. $(SDM)/
	cp $(SSL)/crypto/aes/aes_core.c $(SSL)/crypto/aes/aes_cbc.c $(SSL)/crypto/aes/aes_locl.h \
		$(SDM)/snsc/sdm/sdmdrv/
	cp $(SSL)/crypto/aes/aes.h $(SSL)/e_os2.h $(SDM)/snsc/sdm/sdmdrv/include/openssl/
	$(KBUILD) $(CC_5028) $(SDM)/snsc/sdm/sdmdrv KERNELDIR=$(KERNEL) modules
	mkdir -p $(OUT)/modules
	$(CC_5028)/arm-sony-linux-gnueabi-dev-strip --strip-unneeded -o $(OUT)/modules/sdmdrv.ko \
		$(SDM)/snsc/sdm/sdmdrv/sdmdrv.ko

# the boot loader's two stages and their package
miniboot:
	mkdir -p $(MINIBOOT)
	$(MAKE) -C miniboot CROSS_COMPILE=$(CC_5028)/arm-sony-linux-gnueabi-dev- O=$(MINIBOOT)

nbl:
	mkdir -p $(OUT)/nbl
	$(MAKE) -C nbl CROSS_COMPILE=$(CC_5028)/arm-sony-linux-gnueabi-dev- O=$(OUT)/nbl \
		TLP_INFO=$(TLP_INFO)

nbl.nui: $(OUT)/nbl.nui

$(OUT)/nbl.nui: miniboot nbl
	python3 $(R)/tools/mknui.py --miniboot $(MINIBOOT)/miniboot.bin --nbl $(NBL) -o $@ \
		--salt $(NBL_SALT) --iv $(NBL_IV) --key $(NBL_KEY) --seed $(NBL_SEED)

# Sony's programs, against the C library's headers and OpenSSL's as its build installs them
SSL_INCLUDE := $(OUT)/openssl/include

$(SSL_INCLUDE)/.installed:
	mkdir -p $(SSL_INCLUDE)/openssl
	cp $(SSL)/e_os2.h $(SSL)/crypto/*.h $(SSL)/crypto/*/*.h $(SSL_INCLUDE)/openssl/
	touch $@

programs: $(SSL_INCLUDE)/.installed libsonym libsonypthread startfiles-5022 rootfs
	$(MAKE) -C confidential CROSS_COMPILE=$(CC_5028)/arm-sony-linux-gnueabi-dev- \
		O=$(OUT)/confidential INCLUDE=$(OUT)/libsonyc/include SSL_INCLUDE=$(SSL_INCLUDE) \
		LIB=$(OUT)/libsonyc/lib START=$(START_5022) GCC_S=$(wildcard $(GCC_S)) \
		STDCXX=$(wildcard $(OUT)/gcclibs/lib/libsonystdc++.so.6.0.8) \
		PTHREAD=$(OUT)/libsonypthread/lib MATH=$(OUT)/libsonym/lib \
		$(addprefix LIBGCC_A=,$(wildcard $(OUT)/gcclibs/lib/libgcc.a)) \
		LIBZ=$(OUT)/rootfs/usr/lib/libz.so.1.2.3 ZLIB=$(OUT)/rootfs/usr/include \
		LIBCRYPTO=$(wildcard $(OUT)/rootfs/usr/lib/libcrypto.so.0.9.8) \
		CROSS_5022=$(CC_5022)/arm-sony-linux-gnueabi-dev-

libsonyc:
	$(MAKE) -C lib/libsonyc CROSS_COMPILE=$(CC_5028)/arm-sony-linux-gnueabi-dev- \
		O=$(OUT)/libsonyc headers startfiles objects library

libsonycrypt: libsonyc
	$(MAKE) -C lib/libsonycrypt CROSS_COMPILE=$(CC_5028)/arm-sony-linux-gnueabi-dev- \
		O=$(OUT)/libsonycrypt LIBC=$(OUT)/libsonyc

libsonydl: libsonyc
	$(MAKE) -C lib/libsonydl CROSS_COMPILE=$(CC_5028)/arm-sony-linux-gnueabi-dev- \
		O=$(OUT)/libsonydl LIBC=$(OUT)/libsonyc

libsonym: libsonyc
	$(MAKE) -C lib/libsonym CROSS_COMPILE=$(CC_5028)/arm-sony-linux-gnueabi-dev- \
		O=$(OUT)/libsonym LIBC=$(OUT)/libsonyc

libsonyrt: libsonyc libsonypthread
	$(MAKE) -C lib/libsonyrt CROSS_COMPILE=$(CC_5028)/arm-sony-linux-gnueabi-dev- \
		O=$(OUT)/libsonyrt LIBC=$(OUT)/libsonyc PTHREAD=$(OUT)/libsonypthread

libsonythread_db: libsonyc
	$(MAKE) -C lib/libsonythread_db CROSS_COMPILE=$(CC_5028)/arm-sony-linux-gnueabi-dev- \
		O=$(OUT)/libsonythread_db LIBC=$(OUT)/libsonyc

libsonyld: libsonyc
	$(MAKE) -C lib/libsonyld CROSS_COMPILE=$(CC_5028)/arm-sony-linux-gnueabi-dev- \
		O=$(OUT)/libsonyld LIBC=$(OUT)/libsonyc

libsonypthread: libsonyc
	$(MAKE) -C lib/libsonypthread CROSS_COMPILE=$(CC_5028)/arm-sony-linux-gnueabi-dev- \
		O=$(OUT)/libsonypthread LIBC=$(OUT)/libsonyc

# the 5.0.2.2 compiler's start files, which the programs and the root file system's other
# libraries are linked between
startfiles-5022: libsonyc
	$(MAKE) -C lib/libsonyc CROSS_COMPILE=$(CC_5028)/arm-sony-linux-gnueabi-dev- \
		O=$(OUT)/libsonyc START=$(START_5022) \
		START_CC=$(CC_5022)/arm-sony-linux-gnueabi-dev-gcc startfiles

rootfs: startfiles-5022
	$(MAKE) -C rootfs CROSS_COMPILE=$(CC_5022)/arm-sony-linux-gnueabi-dev- \
		O=$(OUT)/rootfs LIBC=$(OUT)/libsonyc START=$(START_5022)

# OpenSSL links the compiler's runtime, so gcclibs has to be built first
openssl eeprom etc: libsonydl startfiles-5022
	$(MAKE) -C rootfs $@ CROSS_COMPILE=$(CC_5022)/arm-sony-linux-gnueabi-dev- \
		CROSS_5028=$(CC_5028)/arm-sony-linux-gnueabi-dev- O=$(OUT)/rootfs \
		LIBC=$(OUT)/libsonyc START=$(START_5022) GCCLIBS=$(OUT)/gcclibs DL=$(OUT)/libsonydl

# BusyBox's own makefiles need the make of their day (CP_MAKE)
busybox: libsonydl libsonycrypt libsonym gcclibs startfiles-5022
	$(MAKE) -C rootfs $@ CROSS_COMPILE=$(CC_5022)/arm-sony-linux-gnueabi-dev- \
		O=$(OUT)/rootfs LIBC=$(OUT)/libsonyc START=$(START_5022) GCCLIBS=$(OUT)/gcclibs \
		DL=$(OUT)/libsonydl CRYPT=$(OUT)/libsonycrypt M=$(OUT)/libsonym CP_MAKE=$(CP_MAKE)

gcclibs: libsonyc libsonym libsonypthread
	CP_OUT=$(OUT) PSP2_TOOLCHAINS=$(TC) bash $(R)/toolchains/build-cp-gcc-libs.sh

clean:
	rm -rf $(OUT)

.PHONY: all kernel modules sdmdrv miniboot nbl nbl.nui programs libsonyc libsonycrypt libsonydl libsonym libsonyrt libsonypthread libsonythread_db libsonyld gcclibs startfiles-5022 rootfs openssl eeprom etc busybox clean
