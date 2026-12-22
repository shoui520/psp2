# ePSP IPL (Allegrex), the payload of os0:kd/pcbc.skprx (the driver: sys/internal/driver/src/pcbc).
#
#   make [O=<build dir>] [FW=<firmware>]
#
# Builds ipl.elf and a flat ipl.bin at 0x88600000.
# Needs the PSP toolchain ($PSPDEV/bin/psp-gcc).

PSPDEV	?= $(if $(PSP2_TOOLCHAINS),$(PSP2_TOOLCHAINS)/pspdev-v20261001,../../toolchains/install/pspdev-v20261001)
CROSS	:= $(PSPDEV)/bin/psp-
CC	:= $(CROSS)gcc
OBJCOPY	:= $(CROSS)objcopy
FW	?= 4.000.000-DEBUG
O	?= $(if $(MEP_OUT),$(MEP_OUT)/ipl/$(FW),build/$(FW))

FW_VERSION_4.000.000-DEBUG := 0x04000000
FW_VERSION_3.650.011-TOOL := 0x03650011
FW_VERSION_3.650.011-CEX := 0x03650011

# the 4.000.000-DEBUG build (TOOL + DEBUG): selected by FW_DEBUG, never by comparing FW_VERSION
FW_TYPE_4.000.000-DEBUG := TOOL
FW_TYPE_3.650.011-TOOL := TOOL
FW_TYPE_3.650.011-CEX := CEX
FW_DEBUG_4.000.000-DEBUG := 1
FW_DEBUG_3.650.011-TOOL := 0
FW_DEBUG_3.650.011-CEX := 0

DATA_BASE_4.000.000-DEBUG := 0x8860508c
DATA_BASE_3.650.011-TOOL := 0x8860508c
DATA_BASE_3.650.011-CEX := 0x8860508c

CFLAGS	:= -O2 -G0 -march=allegrex -ffreestanding -fno-builtin -fno-common \
	   -fno-pic -mno-abicalls -Wall -Wno-unused-parameter -Iinclude \
	   -I$(PSPDEV)/psp/sdk/include \
	   -DFW_ID=\"$(FW)\" -DFW_VERSION=$(FW_VERSION_$(FW)) -DFW_TYPE_$(FW_TYPE_$(FW))=1 -DFW_DEBUG=$(FW_DEBUG_$(FW))
ASFLAGS	:= -G0 -march=allegrex -Iinclude -DFW_VERSION=$(FW_VERSION_$(FW)) -DFW_TYPE_$(FW_TYPE_$(FW))=1 -DFW_DEBUG=$(FW_DEBUG_$(FW))
SCRAMBLE_SEED_4.000.000-DEBUG := scramble_seed_debug.inc
SCRAMBLE_SEED_3.650.011-TOOL := scramble_seed_365.inc
SCRAMBLE_SEED_3.650.011-CEX := scramble_seed_365.inc
LDFLAGS	:= -nostdlib -Wl,-T,ipl.ld -Wl,--defsym,DATA_BASE=$(DATA_BASE_$(FW)) -Wl,--gc-sections -Wl,-Map,$(O)/ipl.map

SRCS	:= start.S halt.c data.S cache.S memlmd.c sysreg.c kl4e.c boot.c boot_services.c boot_handoff.S boot_main.c boot_config.c loadelf_boot.c libc.c
# PSP's loadcore, from the sys661 tree beside this one, by the path Sony's build gives it
# (the payload's records name ../../sys661/kernel/src/loadcore/loadelf_boot.c)
vpath loadelf_boot.c ../../sys661/kernel/src/loadcore
OBJS	:= $(addprefix $(O)/,$(addsuffix .o,$(basename $(SRCS))))

all: $(O)/ipl.bin

$(O)/data.o: ASFLAGS += -DIPL_SCRAMBLE_SEED_FILE=\"data/$(SCRAMBLE_SEED_$(FW))\"
$(O)/data.o: $(wildcard data/*.inc)

$(O)/%.o: %.c $(wildcard include/*.h) | $(O)
	$(CC) $(CFLAGS) -c $< -o $@

$(O)/%.o: %.S $(wildcard include/*.h) | $(O)
	$(CC) $(ASFLAGS) -c $< -o $@

$(O)/ipl.elf: $(OBJS) ipl.ld
	$(CC) $(CFLAGS) $(LDFLAGS) $(OBJS) -o $@ -lgcc

$(O)/ipl.bin: $(O)/ipl.elf
	$(OBJCOPY) -O binary -j .text -j .rodata -j .data $< $@

$(O):
	mkdir -p $@

clean:
	rm -rf $(O)

.PHONY: all clean
