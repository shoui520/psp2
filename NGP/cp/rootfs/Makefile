# The root file system (fsimage0): what is not Sony's own libraries (../lib).
#
#   libz   $(O)/usr/lib/libz.so.1.2.3: zlib 1.2.3 (contrib/cp/zlib-1.2.3), as its configure
#          builds the shared library for Linux, at -O2 with a section for each function,
#          and with _REENTRANT and USE_MMAP defined. Sony's is a build of the earlier
#          compiler (5.0.2.2), start files included. Built in a copy of the sources
#          ($(O)/src/zlib) with zconf.h made of zconf.in.h as configure makes it where
#          <unistd.h> exists; zlib.h and that zconf.h go to $(O)/usr/include, for the
#          programs that use the library.
#          $(O)/usr/lib/optinfo/zlib: the library's objects with zlib's two example
#          programs', an index of their names (tools/cpoptinfo.py), the library's path
#          and the script that links a library of them again (usr/lib/optinfo/zlib/build,
#          Sony's text): the root file system carries them, and they are what the flags
#          above are read from (the objects are Sony's byte for byte but three functions).
#
#   openssl  $(O)/usr/lib/libcrypto.so.0.9.8, libssl.so.0.9.8 and ssl/engines/*.so: OpenSSL
#          0.9.8g (contrib/cp/openssl-0.9.8g) as Debian packaged it, revision 0.9.8g-1
#          (contrib/cp/openssl-0.9.8g-debian: its `debian-arm` target, the version script
#          that gives every symbol the version OPENSSL_0.9.8), with the security fixes
#          Sony added from later 0.9.8 releases and -lsonydl in place of -ldl
#          (openssl-0.9.8g-sce.patch). Built by OpenSSL's own Configure and makefiles in a
#          copy of the sources ($(O)/src/openssl), as Debian's rules configure it, without
#          zlib and without ec, ecdh, ecdsa and md2; the compiler is tools/cpcc.py under
#          the name the libraries record (arm-sony-linux-gnueabi-gcc), by the later
#          compiler (5.0.2.8, CROSS_5028), and `date` gives the day of Sony's build, which
#          the library records too. With them /usr/lib/pkgconfig's three files,
#          /usr/lib/ssl/misc's scripts and /etc/ssl/openssl.cnf, as OpenSSL's install
#          places them. GCCLIBS: the compiler's runtime built against libsonyc (gcclibs),
#          DL: libsonydl's output.
#
#   eeprom   $(O)/etc/eeprom/eeprom: the eepromer program of lm-sensors and i2c-tools
#          (contrib/cp/i2c-tools-3.0.0), which reads and writes the USB hub's
#          configuration EEPROM over /dev/i2c-0, with Sony's two changes
#          (etc/eeprom/i2c-tools-3.0.0-eeprom-sce.patch: the wait for the write cycle, the
#          -v option). Compiled by the later compiler at -O2 with the user-space
#          <linux/i2c-dev.h> SCEI's i2c program has (sys/internal/deci/driver/i2c/cp),
#          linked as Sony's programs are, between the earlier compiler's start files.
#          $(O)/etc/eeprom/usb-hub-config.img: the image it writes, the SMSC USB2512's
#          configuration registers (etc/eeprom/usb-hub-config.c, compiled; the image is
#          the object's data).
#
#   busybox  $(O)/bin/busybox: BusyBox 1.4.2 (contrib/cp/busybox-1.4.2) with Sony's
#          configuration (bin/busybox.config) and Sony's changes (bin/busybox-1.4.2-sce.patch:
#          commands that return and free what they allocated where BusyBox exits, mount,
#          route, ifconfig, the shell's "$(cat FILE)", tail's truncated file, numeric
#          addresses, and what libsonyc needs in place of glibc), the sed applet of BusyBox
#          1.5.1 (contrib/cp/busybox-1.5.1), util-linux 2.12r's sfdisk as an applet
#          (contrib/cp/util-linux-2.12r, bin/util-linux-2.12r-sfdisk-sce.patch), and the
#          program's own copies of NetBSD's strptime and strtoull. Built by BusyBox's own
#          makefiles in a copy of the sources ($(O)/src/busybox), by the earlier compiler
#          (5.0.2.2) through tools/cpcc.py; the build time BusyBox prints is set to the day
#          of Sony's build. Of the program's 851 functions 827 are the original's bytes,
#          the rest the same behaviour. Ours, not Sony's: scripts/trylink run by bash, and
#          no -Werror. CRYPT, M: libsonycrypt's and libsonym's outputs; CP_MAKE: the make
#          BusyBox's makefiles need (3.81).
#   etc      $(O)/etc/group, hosts, nsswitch.conf, passwd: Sony's text files (etc/).
#
# CROSS_COMPILE: Sony CE Linux's GCC 4.1.2, the 5.0.2.2 build. LIBC: libsonyc's output
# (../lib/libsonyc), START: its start files built by this compiler.

R := $(abspath $(CURDIR)/../../..)
O ?= $(R)/build-cp/rootfs
CROSS_COMPILE ?= arm-sony-linux-gnueabi-dev-
CC := $(CROSS_COMPILE)gcc
STRIP := $(CROSS_COMPILE)strip
LIBC ?= $(R)/build-cp/libsonyc
START ?= $(LIBC)/lib
INCLUDES := -nostdinc -isystem $(shell $(CC) -print-file-name=include) -I$(LIBC)/include
LIBGCC := $(shell $(CC) -print-libgcc-file-name)
# <output> <soname> <objects>: a shared library, linked as the compiler links one
shared = $(CC) -shared -nostdlib -Wl,-soname,$(2) -Wl,--hash-style=gnu -o $(1) \
	$(START)/crti.o $(shell $(CC) -print-file-name=crtbeginS.o) $(3) $(LIBGCC) \
	-L$(LIBC)/lib -lsonyc $(LIBGCC) $(shell $(CC) -print-file-name=crtendS.o) \
	$(START)/crtn.o && $(STRIP) $(1)

ZLIB := $(R)/contrib/cp/zlib-1.2.3
# in the order of zlib's Makefile.in
ZLIB_NAMES := adler32.o compress.o crc32.o gzio.o uncompr.o deflate.o trees.o zutil.o \
	inflate.o infback.o inftrees.o inffast.o
OPTINFO := $(O)/usr/lib/optinfo/zlib
ZLIB_OBJS := $(addprefix $(OPTINFO)/,$(ZLIB_NAMES))
ZLIB_TESTS := $(OPTINFO)/example.o $(OPTINFO)/minigzip.o

ZLIB_SRC := $(O)/src/zlib
ZLIB_FILES := $(wildcard $(ZLIB)/*.c $(ZLIB)/*.h)

all: libz

libz: $(O)/usr/lib/libz.so.1.2.3 $(OPTINFO)/index $(OPTINFO)/path $(OPTINFO)/build \
	$(O)/usr/include/zlib.h

# configure's one change to the sources: zconf.h includes <unistd.h>
$(ZLIB_SRC)/.configured: $(ZLIB_FILES)
	mkdir -p $(@D)
	cp $(ZLIB_FILES) $(@D)/
	sed '/HAVE_UNISTD_H/s%0%1%' $(ZLIB)/zconf.in.h > $(@D)/zconf.h
	touch $@

$(O)/usr/include/zlib.h: $(ZLIB_SRC)/.configured
	mkdir -p $(@D)
	cp $(ZLIB_SRC)/zconf.h $(@D)/zconf.h
	cp $(ZLIB_SRC)/zlib.h $@

$(OPTINFO)/%.o: $(ZLIB_SRC)/.configured
	mkdir -p $(@D)
	$(CC) -fPIC -O2 -D_REENTRANT -DUSE_MMAP -ffunction-sections $(INCLUDES) \
		-c $(ZLIB_SRC)/$*.c -o $@

$(O)/usr/lib/libz.so.1.2.3: $(ZLIB_OBJS) $(START)/crti.o $(START)/crtn.o
	mkdir -p $(@D)
	$(call shared,$@,libz.so.1,$(ZLIB_OBJS))
	ln -sf libz.so.1.2.3 $(@D)/libz.so.1
	ln -sf libz.so.1 $(@D)/libz.so

$(OPTINFO)/index: $(O)/usr/lib/libz.so.1.2.3 $(ZLIB_OBJS) $(ZLIB_TESTS)
	python3 $(R)/tools/cpoptinfo.py $(CROSS_COMPILE)nm $< $(ZLIB_OBJS) $(ZLIB_TESTS) > $@

$(OPTINFO)/path:
	mkdir -p $(@D)
	echo /usr/lib/libz.so.1.2.3 > $@

$(OPTINFO)/build: usr/lib/optinfo/zlib/build
	mkdir -p $(@D)
	cp $< $@

OPENSSL := $(R)/contrib/cp/openssl-0.9.8g
OPENSSL_DEBIAN := $(R)/contrib/cp/openssl-0.9.8g-debian/openssl_0.9.8g-1.diff
OPENSSL_SRC := $(O)/src/openssl
OPENSSL_BIN := $(O)/src/openssl-bin
OPENSSL_DATE := Fri Feb  8 21:46:49 JST 2013
CROSS_5028 ?= $(CROSS_COMPILE)
GCCLIBS ?= $(R)/build-cp/gcclibs
DL ?= $(R)/build-cp/libsonydl
OPENSSL_ENV := PATH=$(OPENSSL_BIN):$$PATH CP_CC=$(CROSS_5028)gcc CP_LIBC=$(LIBC) \
	CP_LIBGCC=$(GCCLIBS)/lib/libgcc.a CP_GCC_S=$(GCCLIBS)/lib/libsonygcc_s.so.1 \
	CP_DL=$(DL)/lib/libsonydl.so
OPENSSL_MAKE := $(OPENSSL_ENV) $(MAKE) -C $(OPENSSL_SRC) CC=arm-sony-linux-gnueabi-gcc \
	AR="arm-sony-linux-gnueabi-ar r" RANLIB=arm-sony-linux-gnueabi-ranlib
ENGINES := 4758cca aep atalla chil cswift gmp nuron sureware ubsec

openssl: $(O)/usr/lib/libcrypto.so.0.9.8

# the release's files, Debian's packaging diff, Sony's changes
$(OPENSSL_SRC)/.patched: $(OPENSSL_DEBIAN) openssl-0.9.8g-sce.patch
	rm -rf $(@D)
	mkdir -p $(@D)
	cp -R $(OPENSSL)/. $(@D)/
	cd $(@D) && patch -s -p1 < $(OPENSSL_DEBIAN)
	cd $(@D) && patch -s -p1 < $(CURDIR)/openssl-0.9.8g-sce.patch
	touch $@

# the commands OpenSSL's build runs, under the names Sony's build had them
$(OPENSSL_BIN)/.installed: $(R)/tools/cpcc.py
	mkdir -p $(@D)
	printf '#!/bin/sh\nexec python3 $(R)/tools/cpcc.py "$$@"\n' \
		> $(@D)/arm-sony-linux-gnueabi-gcc
	printf '#!/bin/sh\necho "$(OPENSSL_DATE)"\n' > $(@D)/date
	printf '#!/bin/sh\nexec $(CROSS_5028)ar "$$@"\n' > $(@D)/arm-sony-linux-gnueabi-ar
	printf '#!/bin/sh\nexec $(CROSS_5028)ranlib "$$@"\n' \
		> $(@D)/arm-sony-linux-gnueabi-ranlib
	chmod +x $(@D)/arm-sony-linux-gnueabi-gcc $(@D)/date $(@D)/arm-sony-linux-gnueabi-ar \
		$(@D)/arm-sony-linux-gnueabi-ranlib
	touch $@

$(OPENSSL_SRC)/.configured: $(OPENSSL_SRC)/.patched $(OPENSSL_BIN)/.installed
	cd $(OPENSSL_SRC) && $(OPENSSL_ENV) perl ./Configure shared --prefix=/usr \
		--openssldir=/usr/lib/ssl no-idea no-mdc2 no-rc5 no-ec no-ecdh no-ecdsa no-md2 \
		debian-arm > configure.log 2>&1
	# the release's archive holds include/openssl's links for every part; Configure
	# makes them again without the parts left out, which the makefiles still name
	for part in ec ecdh ecdsa idea md2; do ln -sf ../../crypto/$$part/$$part.h \
		$(OPENSSL_SRC)/include/openssl/$$part.h || exit 1; done
	touch $@

$(O)/usr/lib/libcrypto.so.0.9.8: $(OPENSSL_SRC)/.configured
	+$(OPENSSL_MAKE) build_libs libcrypto.pc libssl.pc openssl.pc > $(OPENSSL_SRC)/make.log 2>&1
	mkdir -p $(@D)/ssl/engines $(@D)/ssl/misc $(@D)/pkgconfig $(O)/etc/ssl
	$(CROSS_5028)strip -o $(@D)/libssl.so.0.9.8 $(OPENSSL_SRC)/libssl.so.0.9.8
	for name in $(ENGINES); do $(CROSS_5028)strip -o $(@D)/ssl/engines/lib$$name.so \
		$(OPENSSL_SRC)/engines/lib$$name.so || exit 1; done
	cp $(OPENSSL_SRC)/libcrypto.pc $(OPENSSL_SRC)/libssl.pc $(OPENSSL_SRC)/openssl.pc \
		$(@D)/pkgconfig/
	cp $(OPENSSL_SRC)/apps/CA.sh \
		$(addprefix $(OPENSSL_SRC)/tools/,c_hash c_info c_issuer c_name) $(@D)/ssl/misc/
	# Configure writes the build host's perl into CA.pl: Sony's had it in /usr/local/bin
	sed '1s%.*%#!/usr/local/bin/perl%' $(OPENSSL_SRC)/apps/CA.pl > $(@D)/ssl/misc/CA.pl
	cp $(OPENSSL_SRC)/apps/openssl.cnf $(O)/etc/ssl/openssl.cnf
	for lib in crypto ssl; do ln -sf lib$$lib.so.0.9.8 $(@D)/lib$$lib.so.0 && \
		ln -sf lib$$lib.so.0.9.8 $(@D)/lib$$lib.so || exit 1; done
	$(CROSS_5028)strip -o $@ $(OPENSSL_SRC)/libcrypto.so.0.9.8

EEPROM_SRC := $(O)/src/eeprom
I2C_DEV := $(R)/sys/internal/deci/driver/i2c/cp/i2c-dev.h
CC_5028 := $(CROSS_5028)gcc

eeprom: $(O)/etc/eeprom/eeprom

$(EEPROM_SRC)/eeprom.c: $(R)/contrib/cp/i2c-tools-3.0.0/eepromer/eeprom.c \
		etc/eeprom/i2c-tools-3.0.0-eeprom-sce.patch $(I2C_DEV)
	mkdir -p $(@D)/linux
	cp $(I2C_DEV) $(@D)/linux/i2c-dev.h
	cp $< $@
	patch -s $@ < etc/eeprom/i2c-tools-3.0.0-eeprom-sce.patch

$(O)/etc/eeprom/eeprom: $(EEPROM_SRC)/eeprom.c
	mkdir -p $(@D)
	$(CC_5028) -O2 -nostdinc -isystem $(shell $(CC_5028) -print-file-name=include) \
		-I$(EEPROM_SRC) -I$(LIBC)/include -c $< -o $(EEPROM_SRC)/eeprom.o
	$(CC_5028) -nostdlib -o $@ -Wl,-dynamic-linker,/lib/libsonyld.so \
		-Wl,--hash-style=gnu -Wl,-rpath-link,$(LIBC)/lib -Wl,--allow-shlib-undefined \
		$(START)/crt1.o $(START)/crti.o \
		$(shell $(CC_5028) -print-file-name=crtbegin.o) $(EEPROM_SRC)/eeprom.o \
		$(shell $(CC_5028) -print-libgcc-file-name) -L$(LIBC)/lib -lsonyc \
		$(shell $(CC_5028) -print-libgcc-file-name) \
		$(shell $(CC_5028) -print-file-name=crtend.o) $(START)/crtn.o
	$(CROSS_5028)strip $@

# the hub's configuration: the object's data section
$(O)/etc/eeprom/usb-hub-config.img: etc/eeprom/usb-hub-config.c
	mkdir -p $(@D) $(EEPROM_SRC)
	$(CC_5028) -nostdinc -isystem $(shell $(CC_5028) -print-file-name=include) \
		-I$(LIBC)/include -c $< -o $(EEPROM_SRC)/usb-hub-config.o
	$(CROSS_5028)objcopy -O binary -j .data $(EEPROM_SRC)/usb-hub-config.o $@

eeprom: $(O)/etc/eeprom/usb-hub-config.img

# /etc's text files
ETC := group hosts nsswitch.conf passwd

etc: $(addprefix $(O)/etc/,$(ETC))

$(O)/etc/%: etc/%
	mkdir -p $(@D)
	cp $< $@

BUSYBOX := $(R)/contrib/cp/busybox-1.4.2
BUSYBOX_SRC := $(O)/src/busybox
BUSYBOX_BIN := $(O)/src/busybox-bin
BUSYBOX_DATE := 2009-03-17 21:45:22 JST
BUSYBOX_TOOLS := ar nm strip objcopy objdump as ld ranlib
CP_MAKE ?= $(MAKE)
CRYPT ?= $(R)/build-cp/libsonycrypt
M ?= $(R)/build-cp/libsonym
BUSYBOX_ENV := PATH=$(BUSYBOX_BIN):$$PATH CP_CC=$(CC) CP_LIBC=$(LIBC) CP_START=$(START) \
	CP_LIBGCC=$(GCCLIBS)/lib/libgcc.a CP_GCC_S=$(GCCLIBS)/lib/libsonygcc_s.so.1 \
	CP_DL=$(DL)/lib/libsonydl.so CP_CRYPT=$(CRYPT)/lib/libsonycrypt.so \
	CP_M=$(M)/lib/libsonym.so
# without this build's own variables (O is Kbuild's output folder too)
BUSYBOX_MAKE := env -u MAKEFLAGS -u MFLAGS -u MAKEOVERRIDES $(BUSYBOX_ENV) $(CP_MAKE) \
	-C $(BUSYBOX_SRC) CROSS_COMPILE=arm-sony-linux-gnueabi- \
	LDFLAGS=-Wl,--allow-shlib-undefined

busybox: $(O)/bin/busybox

# the release's files with Sony's changes, sed.c of BusyBox 1.5.1, the two functions of
# NetBSD's libc the program has copies of its own of (built as libc builds them, with its
# namespace.h), and util-linux's sfdisk as an applet
$(BUSYBOX_SRC)/.patched: bin/busybox-1.4.2-sce.patch bin/util-linux-2.12r-sfdisk-sce.patch
	rm -rf $(@D)
	mkdir -p $(@D)/fdisk
	cp -R $(BUSYBOX)/. $(@D)/
	cd $(@D) && patch -s -p1 < $(CURDIR)/bin/busybox-1.4.2-sce.patch
	cp $(R)/contrib/cp/busybox-1.5.1/editors/sed.c $(@D)/editors/sed.c
	cp $(R)/contrib/cp/netbsd-current-20001220/lib/libc/time/strptime.c \
		$(R)/contrib/cp/netbsd-3.1/lib/libc/stdlib/strtoull.c \
		$(LIBC)/src/lib/libc/include/namespace.h $(@D)/libbb/
	cp $(addprefix $(R)/contrib/cp/util-linux-2.12r/fdisk/,sfdisk.c common.h partname.c \
		disksize.c) $(@D)/fdisk/
	cd $(@D) && patch -s -p1 < $(CURDIR)/bin/util-linux-2.12r-sfdisk-sce.patch
	mv $(@D)/fdisk/sfdisk.c $(@D)/fdisk/common.h $(@D)/fdisk/partname.c \
		$(@D)/fdisk/disksize.c $(@D)/util-linux/
	rmdir $(@D)/fdisk
	# scripts/trylink is a bash script (its `function`)
	sed '1s|^#!/bin/sh|#!/bin/bash|' $(BUSYBOX)/scripts/trylink > $(@D)/scripts/trylink
	touch $@

# the commands BusyBox's build runs, under the names of its CROSS_COMPILE
$(BUSYBOX_BIN)/.installed: $(R)/tools/cpcc.py
	mkdir -p $(@D)
	printf '#!/bin/sh\nexec python3 $(R)/tools/cpcc.py "$$@"\n' \
		> $(@D)/arm-sony-linux-gnueabi-gcc
	chmod +x $(@D)/arm-sony-linux-gnueabi-gcc
	for tool in $(BUSYBOX_TOOLS); do printf '#!/bin/sh\nexec $(CROSS_COMPILE)%s "$$@"\n' \
		$$tool > $(@D)/arm-sony-linux-gnueabi-$$tool && \
		chmod +x $(@D)/arm-sony-linux-gnueabi-$$tool || exit 1; done
	touch $@

# Sony's configuration; the configuration program writes the time into autoconf.h, which
# BusyBox prints as its build's: the day of Sony's build
$(BUSYBOX_SRC)/.configured: $(BUSYBOX_SRC)/.patched $(BUSYBOX_BIN)/.installed \
		bin/busybox.config
	cp bin/busybox.config $(BUSYBOX_SRC)/.config
	yes "" | $(BUSYBOX_MAKE) oldconfig > $(BUSYBOX_SRC)/oldconfig.log 2>&1
	$(BUSYBOX_MAKE) include/autoconf.h > $(BUSYBOX_SRC)/autoconf.log 2>&1
	sed -i 's|^#define AUTOCONF_TIMESTAMP .*|#define AUTOCONF_TIMESTAMP "$(BUSYBOX_DATE)"|' \
		$(BUSYBOX_SRC)/include/autoconf.h
	touch $@

$(O)/bin/busybox: $(BUSYBOX_SRC)/.configured
	$(BUSYBOX_MAKE) V=1 > $(BUSYBOX_SRC)/make.log 2>&1
	mkdir -p $(@D)
	cp $(BUSYBOX_SRC)/busybox $@

.PHONY: all libz openssl eeprom etc busybox
