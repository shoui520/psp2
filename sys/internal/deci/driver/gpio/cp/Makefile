#
# Makefile
#

SCE_MODULE_NAME = sce_gpio
DEBUG = y
TARGET_ROOT_DIR = /usr/local/arm-sony-linux-gnueabi/target
TARGET_KERNEL_VER = 2.6.23.17-alp_nl-grover

# debug option
# ------------
ifeq ($(DEBUG),y)
  DEBFLAGS = -O -g -DGPIO_DEBUG
else
  DEBFLAGS = -O2
endif

EXTRA_CFLAGS += $(DEBFLAGS) -Wall -Wunused

SVN_REVISION ?=$(shell LANG=C svn info . | grep Revision | sed -e 's@Revision:\ @@')

CFLAGS += -DENABLE_CHG_DRIVE
CFLAGS += -DSVN_REVISION=$(SVN_REVISION)
#CFLAGS += -DSET_SD0_DRIVE_4MA
#CFLAGS += -DSHOW_GPIO_PINSEL_VALUE
#CFLAGS += -DF0017_F0019
#CFLAGS += -DSPI_STATE_LOG
#CFLAGS += -DSPI_READ_LOG
#CFLAGS += -DSPI_WRITE_LOG
#CFLAGS += -DSHOW_REGISTERS
#CFLAGS += -DF0025_F0026_IRQ

C_SRCS =
C_SRCS += gpio_grover.c
C_SRCS += gpio_read_handler.c
C_SRCS += gpio_write_handler.c
OBJS := $(C_SRCS:.c=.o)


ifeq ($(KERNELRELEASE),)

    KERNELDIR ?= $(TARGET_ROOT_DIR)/lib/modules/$(TARGET_KERNEL_VER)/build
    PWD := $(shell pwd)

modules:
	$(MAKE) -C $(KERNELDIR) M=$(PWD) SVN_REVISION=$(SVN_REVISION) modules

modules_install:
	$(MAKE) -C $(KERNELDIR) M=$(PWD) SVN_REVISION=$(SVN_REVISION) modules_install

.PHONY: modules modules_install clean

else

	$(SCE_MODULE_NAME)-objs := $(OBJS)
	obj-m := $(SCE_MODULE_NAME).o

endif

test: gpio_test rtc_test

gpio_test: gpio_test.c
	arm-sony-linux-gnueabi-gcc -o gpio_test gpio_test.c

rtc_test: rtc_test.c
	arm-sony-linux-gnueabi-gcc -o rtc_test rtc_test.c

# utilities
# ---------

clean:
	rm -rf *.o *~ core .depend .*.cmd *.ko *.mod.c .tmp_versions \
	../common/linux/*.o ../common/linux/.*.cmd \
	Module.markers Module.symvers gpio_test

# Local variables:
# coding: utf-8
# End:
#
# vi: set tabstop=8: set shiftwidth=4
