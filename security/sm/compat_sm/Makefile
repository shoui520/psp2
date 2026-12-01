MODULE := compat_sm
SOURCES := \
	compat_sm.cpp \
	../sm_runtime.c \
	../sm_syscall.c \
	bigmac.c \
	../aimgr.c \
	../string.c \
	../muldiv.c

include ../sm.mk

CFLAGS += -I$(OBJ)
CXXFLAGS += -I$(OBJ)

PSP_PREFIX ?= $(if $(filter /%,$(GCC)),$(abspath $(dir $(GCC))../..)/pspdev-v20261001/bin/psp-,psp-)
BOOTROM_DIR := $(SM)../../sys661/bootrom

$(OBJ)/bootrom.inc: $(wildcard $(BOOTROM_DIR)/* $(SM)../../sys661/ipl/sysreg.c)
	$(MAKE) -C $(BOOTROM_DIR) O=$(abspath $(OBJ)) FW=$(FW) PSP_PREFIX=$(PSP_PREFIX) $(abspath $@)

$(OBJ)/compat_sm.o: $(OBJ)/bootrom.inc
