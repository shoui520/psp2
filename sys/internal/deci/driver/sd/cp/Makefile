# 
#       Copyright (C) 2010 Sony Computer Entertainment Inc.
#                         All Rights Reserved.
# 

SCE_SDIO_MODULE_NAME = sce_sdio
DEBUG = y
TARGET_BUILD_ROOT_DIR = /usr/local/arm-sony-linux-gnueabi/target
TARGET_KERNEL_VER = 2.6.23.17-alp_nl-grover

# debug option
# ------------
ifeq ($(DEBUG),y)
  DEBFLAGS = -O -g -DSDIO_DEBUG
else
  DEBFLAGS = -O2
endif

EXTRA_CFLAGS += $(DEBFLAGS) -Wall -Wunused

C_SRCS =
C_SRCS += sdio.c
OBJS := $(C_SRCS:.c=.o)

ifeq ($(KERNELRELEASE),)

    KERNELDIR ?= $(TARGET_BUILD_ROOT_DIR)/lib/modules/$(TARGET_KERNEL_VER)/build
    PWD := $(shell pwd)

modules:
	$(MAKE) -C $(KERNELDIR) M=$(PWD) modules

modules_install:
	$(MAKE) -C $(KERNELDIR) M=$(PWD) modules_install

.PHONY: modules modules_install clean

else

	$(SCE_SDIO_MODULE_NAME)-objs := $(OBJS)
	obj-m := $(SCE_SDIO_MODULE_NAME).o

endif

# utilities
# ---------

clean:
	rm -rf *.o *~ core .depend .*.cmd *.ko *.mod.c .tmp_versions \
	../common/linux/*.o ../common/linux/.*.cmd \
	Module.markers Module.symvers

# Local variables:
# coding: utf-8
# End:
#
# vi: set tabstop=4: set shiftwidth=4
