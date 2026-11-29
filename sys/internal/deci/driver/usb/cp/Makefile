#
# Makefile
#
SCE_MODULE_NAME = sce_usb
DEBUG = n
TARGET_ROOT_DIR = /usr/local/arm-sony-linux-gnueabi/target
TARGET_KERNEL_VER = 2.6.23.17-alp_nl-grover

# debug option
# ------------
ifeq ($(DEBUG),y)
  DEBFLAGS = -O -g -DSCE_DECI_DEBUG
else
  DEBFLAGS = -O2
endif

EXTRA_CFLAGS += $(DEBFLAGS) -Wall -Wunused -DDECI_DRIVER_CP_LINUX -DSCE_DECI_DRIVER_NAME="\"sce_usb\"" \
	-I$(PWD)/../common/linux -I$(PWD)/../include
C_SRCS =
# C_SRCS += composite.c
# C_SRCS += config.c
# C_SRCS += epautoconf.c
# C_SRCS += usbstring.c
# C_SRCS += f_sourcesink.c
#C_SRCS += g_deci.c
#C_SRCS += node_usb_gadget.c
#C_SRCS += ../common/linux/node_cdev.c
#C_SRCS += ../common/linux/deci_mpool.c
#C_SRCS += ../common/linux/deci_node.c
#C_SRCS += ../common/linux/deci_node_list.c
#C_SRCS += ../common/linux/deci_ntf.c
C_SRCS += deci_mgr_gadget.c
OBJS := $(C_SRCS:.c=.o)


ifeq ($(KERNELRELEASE),)

    KERNELDIR ?= $(TARGET_ROOT_DIR)/lib/modules/$(TARGET_KERNEL_VER)/build
    PWD := $(shell pwd)

modules:
	$(MAKE) -C $(KERNELDIR) M=$(PWD) modules

modules_install:
	$(MAKE) -C $(KERNELDIR) M=$(PWD) modules_install

.PHONY: modules modules_install clean

else

	$(SCE_MODULE_NAME)-objs := $(OBJS)
	obj-m := $(SCE_MODULE_NAME).o

endif

# utilities
# ---------

clean:
	rm -rf *.o *~ core .depend .*.cmd *.ko *.mod.c .tmp_versions \
	../common/linux/*.o ../common/linux/.*.cmd \
	Module.markers Module.symvers
