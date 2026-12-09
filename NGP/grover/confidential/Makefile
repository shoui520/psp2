# The programs of /confidential (fsimage1): Sony's NBL and SDM tools, and SCEI's.
#
#   sony/bin/bootprof    the boot profiles (NBL's bootprof.c, the SDM driver's /dev/bootprof)
#   sony/bin/cuiutil     CP update images looked at and decrypted (OpenSSL 0.9.8g)
#   sony/bin/nblconfig   the boot config (/dev/nblcfg)
#   sony/bin/nblenv      NBL's environment, the SDM registry (/dev/sdmreg)
#   sony/bin/nblupdate   an NBL update image written (NBL's update.c, /dev/nblupdate, zlib)
#   scei/bin/battery_command   the battery gauge's registers the CP's I2C slave port answers
#                        with (the kernel's /proc/sce_i2c_slave_w and _r)
#   scei/bin/dfcpm       the DECI bridge between the host and the Vita; C++
#   scei/bin/i2c         an I2C device read and written (/dev/i2c-0): SCEI's released source,
#                        sys/internal/deci/driver/i2c/cp
#
# Built with Sony CE Linux's GCC 4.1.2 (5.0.2.8), -O2, against libsonyc's headers (INCLUDE,
# from ../lib/libsonyc), OpenSSL's (SSL_INCLUDE: a folder with openssl/) and zlib's. Each file
# is compiled in its folder, so that the messages made of __FILE__ carry its name alone.
# The programs that need the C library alone are linked (LINKED), as Sony's compiler links a
# program by itself: between the library's and the compiler's start files, with the dynamic
# linker /lib/libsonyld.so, against libsonyc.so (LIB, from ../lib/libsonyc) and the
# compiler's runtime, then stripped; nblupdate with zlib before the C library (LIBZ:
# libz.so.1.2.3, from ../rootfs), cuiutil with OpenSSL's library (LIBCRYPTO:
# libcrypto.so.0.9.8, from ../rootfs). cuiutil's three objects, like its start files, carry
# the earlier compiler's string: it is compiled and linked by that one (CROSS_5022).
# The start files (START) are an earlier build's of the library: Sony's programs carry the
# strings of the 5.0.2.2 compiler for crt1.o, crti.o and crtn.o. Sony's compiler names its
# shared runtime as-needed before the C library (GCC_S: libsonygcc_s.so.1, from
# toolchains/build-cp-gcc-libs.sh; the C programs do not need it, its name only orders
# their dynamic strings). dfcpm is linked as the C++ compiler links a program with
# -lpthread, when the libraries it needs are there (GCC_S, STDCXX: libsonystdc++.so.6.0.8,
# PTHREAD and MATH: libsonypthread.so's and libsonym.so's folders). libsonyc.so takes two
# names from the dynamic linker at run time, so the link lets a library's symbols be
# undefined.

R := $(abspath $(CURDIR)/../../..)
O ?= $(R)/build-cp/confidential
CROSS_COMPILE ?= arm-sony-linux-gnueabi-dev-
CC := $(CROSS_COMPILE)gcc
INCLUDE ?= $(R)/build-cp/libsonyc/include
SSL_INCLUDE ?= $(R)/build-cp/openssl/include
# zlib.h and zconf.h: the installed ones (../rootfs), else the release's
ZLIB ?= $(R)/contrib/cp/zlib-1.2.3
SDMDRV := $(R)/NGP/grover/build/secure/linux/5_0_GROVER/drivers26/snsc/sdm/sdmdrv
NBL := $(R)/NGP/grover/nbl

LIB ?= $(R)/build-cp/libsonyc/lib
STRIP := $(CROSS_COMPILE)strip
START ?= $(LIB)
GCC_S ?=
comma := ,
# the static libgcc: the one built with the shared runtime, when it is there
LIBGCC_A ?= $(shell $(CC) -print-libgcc-file-name)
LIBGCC := $(LIBGCC_A) \
	$(if $(GCC_S),-Wl$(comma)--as-needed $(GCC_S) -Wl$(comma)--no-as-needed)
# <output> <objects> <libraries> <compiler, where it is not CC>
link = $(or $(4),$(CC)) -nostdlib -o $(1) -Wl,-dynamic-linker,/lib/libsonyld.so \
	-Wl,--hash-style=gnu -Wl,-rpath-link,$(LIB) -Wl,--allow-shlib-undefined \
	$(START)/crt1.o $(START)/crti.o \
	$(shell $(or $(4),$(CC)) -print-file-name=crtbegin.o) $(2) $(3) $(LIBGCC) -L$(LIB) \
	-lsonyc $(LIBGCC) $(shell $(or $(4),$(CC)) -print-file-name=crtend.o) \
	$(START)/crtn.o && $(STRIP) $(1)

CFLAGS := -O2 -Wall -nostdinc -isystem $(shell $(CC) -print-file-name=include) \
	-I$(INCLUDE) -I$(SSL_INCLUDE) -I$(ZLIB) -I$(SDMDRV) -I$(SDMDRV)/bootprof -I$(NBL)/libsa

# each program's files, in link order; a path is a file of NBL's that the program builds too
bootprof := $(NBL)/bootprof.c bootprof_main.c bootprof_ioctl.c
cuiutil := cuiutil.c cuiutil_info.c cuiutil_decrypt.c
nblconfig := nblconfig.c nblconfig_version.c nblconfig_lib.c nblconfig_linux.c
nblenv := nblenv.c sdmregdev.c
nblupdate := nblupdate.c $(NBL)/libsa/update.c
# cuiutil is the earlier compiler's (5.0.2.2) throughout, where it is given
CROSS_5022 ?=
cuiutil_CC := $(if $(CROSS_5022),$(CROSS_5022)gcc)
PROGRAMS := bootprof cuiutil nblconfig nblenv nblupdate

DECI := $(R)/sys/internal/deci/driver

objects = $(addprefix $(O)/sony/bin/$(1)/,$(notdir $($(1):.c=.o)))

# dfcpm's files, in link order
dfcpm := main.cpp nblenv.cpp spi0.cpp hw_info.cpp rtc.cpp cpupdate.cpp gpio.cpp power.cpp sensor.cpp battery.cpp syscon.cpp handlers.cpp deci_settings.cpp bootparam.cpp settings_cache.cpp event_log.cpp text.cpp protocol.cpp cpup.cpp powerp.cpp ttyp.cpp logp.cpp tsmp.cpp tsmp_message.cpp \
	stsmp.cpp dcmp.cpp sdcmp.cpp route.cpp store.cpp transport.cpp tcp.cpp usb.cpp sdio.cpp serial.cpp print.cpp datetime.cpp logbuf.cpp os.cpp
SCEI := $(O)/scei/bin/battery_command/battery_command.o $(O)/scei/bin/i2c/i2c.o \
	$(addprefix $(O)/scei/bin/dfcpm/,$(dfcpm:.cpp=.o))

# the programs linked: the ones libsonyc.so is all of what they need
LINKED := $(foreach p,bootprof nblconfig nblenv,$(O)/sony/bin/$(p)/$(p)) \
	$(O)/scei/bin/battery_command/battery_command $(O)/scei/bin/i2c/i2c

# dfcpm: the thread library, the C++ library and the math library, then the compiler's
# runtime as in a C program (the divisions from the static library; the shared one is
# needed here, for the unwinder's personality routine) and the C library
STDCXX ?=
PTHREAD ?=
MATH ?=
LIBZ ?=
ifneq ($(LIBZ),)
nblupdate_LIBS := $(LIBZ)
LINKED += $(O)/sony/bin/nblupdate/nblupdate
endif
LIBCRYPTO ?=
ifneq ($(LIBCRYPTO),)
cuiutil_LIBS := $(LIBCRYPTO)
LINKED += $(O)/sony/bin/cuiutil/cuiutil
endif
.DEFAULT_GOAL := all
ifneq ($(and $(GCC_S),$(STDCXX),$(PTHREAD),$(MATH)),)
LINKED += $(O)/scei/bin/dfcpm/dfcpm
$(O)/scei/bin/dfcpm/dfcpm: $(addprefix $(O)/scei/bin/dfcpm/,$(dfcpm:.cpp=.o))
	$(CC) -nostdlib -o $@ -Wl,-dynamic-linker,/lib/libsonyld.so -Wl,--hash-style=gnu \
		-Wl,-rpath-link,$(LIB) -Wl,--allow-shlib-undefined $(START)/crt1.o \
		$(START)/crti.o $(shell $(CC) -print-file-name=crtbegin.o) $^ \
		-L$(PTHREAD) -lsonypthread $(STDCXX) -L$(MATH) -lsonym $(LIBGCC) \
		-L$(LIB) -lsonyc $(LIBGCC) $(shell $(CC) -print-file-name=crtend.o) \
		$(START)/crtn.o && $(STRIP) $@
endif

all: $(foreach p,$(PROGRAMS),$(call objects,$(p))) $(SCEI) $(LINKED)

$(O)/scei/bin/battery_command/battery_command: $(O)/scei/bin/battery_command/battery_command.o
	$(call link,$@,$^)

$(O)/scei/bin/i2c/i2c: $(O)/scei/bin/i2c/i2c.o
	$(call link,$@,$^)

# SCEI's programs, as i2c's own Makefile builds it: -O2 alone
SCEI_CC := $(CC) -O2 -nostdinc -isystem $(shell $(CC) -print-file-name=include) -I$(INCLUDE)

$(O)/scei/bin/battery_command/%.o: scei/bin/battery_command/%.c
	mkdir -p $(@D)
	cd $(<D) && $(SCEI_CC) -c $(<F) -o $(abspath $@)

# dfcpm: -O3 (its loops are unswitched and its small functions inlined), no exception tables,
# VFP instructions for its floating point (the battery's voltage);
# the C library's headers as system headers (C++ takes their wchar_t only so)
# the USB driver's notification records (dev_notify_defs.h) from its own tree
$(O)/scei/bin/dfcpm/%.o: scei/bin/dfcpm/%.cpp
	mkdir -p $(@D)
	cd $(<D) && $(CROSS_COMPILE)g++ -O3 -Wall -fno-exceptions -mfpu=vfp \
		-mfloat-abi=softfp -nostdinc \
		-isystem $(shell $(CC) -print-file-name=include) -isystem $(INCLUDE) \
		-I$(DECI)/usb/include -c $(<F) -o $(abspath $@)

$(O)/scei/bin/i2c/i2c.o: $(DECI)/i2c/cp/i2c.c $(DECI)/i2c/cp/i2c-dev.h
	mkdir -p $(@D)
	cd $(<D) && $(SCEI_CC) -c $(<F) -o $(abspath $@)

define program	# <name>
$(O)/sony/bin/$(1)/%.o: sony/bin/$(1)/%.c
	mkdir -p $$(@D)
	cd $$(<D) && $$(or $$($(1)_CC),$(CC)) $(CFLAGS) -I$(CURDIR)/sony/bin/$(1) -c $$(<F) -o $$(abspath $$@)
$(O)/sony/bin/$(1)/%.o: $(NBL)/%.c
	mkdir -p $$(@D)
	cd $$(<D) && $$(or $$($(1)_CC),$(CC)) $(CFLAGS) -I$(CURDIR)/sony/bin/$(1) -c $$(<F) -o $$(abspath $$@)
$(O)/sony/bin/$(1)/%.o: $(NBL)/libsa/%.c
	mkdir -p $$(@D)
	cd $$(<D) && $$(or $$($(1)_CC),$(CC)) $(CFLAGS) -I$(CURDIR)/sony/bin/$(1) -c $$(<F) -o $$(abspath $$@)
$(O)/sony/bin/$(1)/$(1): $(call objects,$(1))
	$$(call link,$$@,$$^,$$($(1)_LIBS),$$($(1)_CC))
endef
$(foreach p,$(PROGRAMS),$(eval $(call program,$(p))))

.PHONY: all
