#
# Makefile - the SDM driver (sdmdrv.ko)
#
# The objects in the original's link order (its address ranges). Sony's messages name
# sdmdrv_module.c, bootprof/bootprof_linux.c, bootprof/bootprof_sdmwl.c,
# bootprof/bootprof_sdmwl_linux.c, nblupdate/nblupdate_linux.c and nblupdate/update_sdm.c;
# the boot loader's name sdm.c, sdm_file.c, sdm_nblargs.c, nblcfg_sdmwl.c and platform.c; the
# rest are named by their functions' prefix. AES is OpenSSL 0.9.8g's (aes_core.c,
# aes_cbc.c), unchanged: the build copies them from contrib/cp/openssl-0.9.8g into this
# folder, its crypto/aes/aes.h and e_os2.h into include/openssl/, where include/ has the
# few C library headers they include.
#

SDMDRV_MODULE_NAME = sdmdrv

SDMDRV_OBJS =
SDMDRV_OBJS += sdmdrv_module.o
SDMDRV_OBJS += sdm.o
SDMDRV_OBJS += sdm_linux.o
SDMDRV_OBJS += sdmwl.o
SDMDRV_OBJS += sdm_sdmwl.o
SDMDRV_OBJS += sdm_nblargs.o
SDMDRV_OBJS += sdm_file.o
SDMDRV_OBJS += nblupdate/nblupdate_linux.o
SDMDRV_OBJS += nblupdate/update_sdm.o
SDMDRV_OBJS += nblcfg_sdmwl.o
SDMDRV_OBJS += bootprof/bootprof_linux.o
SDMDRV_OBJS += bootprof/bootprof_sdmwl.o
SDMDRV_OBJS += bootprof/bootprof_sdmwl_linux.o
SDMDRV_OBJS += sdmreg.o
SDMDRV_OBJS += sdmregdrv.o
SDMDRV_OBJS += sdmlog.o
SDMDRV_OBJS += sdmlog_proc.o
SDMDRV_OBJS += tlp.o
SDMDRV_OBJS += platform.o
SDMDRV_OBJS += platform_linux.o
SDMDRV_OBJS += platform_crypt.o
SDMDRV_OBJS += aes_cbc.o
SDMDRV_OBJS += aes_core.o

ifeq ($(KERNELRELEASE),)

    KERNELDIR ?= /lib/modules/$(shell uname -r)/build
    PWD := $(shell pwd)

modules:
	$(MAKE) -C $(KERNELDIR) M=$(PWD) modules

clean:
	rm -rf *.o */*.o .*.cmd */.*.cmd *.ko *.mod.c .tmp_versions Module.symvers

.PHONY: modules clean

else

	$(SDMDRV_MODULE_NAME)-objs := $(SDMDRV_OBJS)
	obj-m := $(SDMDRV_MODULE_NAME).o

	# the boot loader's storage manager, built one function at a time and without
	# inlining: its functions are in source order, and only its inline functions are
	# inlined (sdm_defaultcapflags() stays a call)
	CFLAGS_sdm.o := -fno-unit-at-a-time -fno-inline
	# also built one function at a time: its functions are in source order
	CFLAGS_sdm_nblargs.o := -fno-unit-at-a-time
	CFLAGS_sdm_file.o := -fno-unit-at-a-time
	# OpenSSL's AES and its user, with the few C library headers they include
	CFLAGS_platform.o := -I$(src)/include
	CFLAGS_platform_crypt.o := -I$(src)/include
	CFLAGS_aes_cbc.o := -I$(src)/include
	CFLAGS_aes_core.o := -I$(src)/include

endif
