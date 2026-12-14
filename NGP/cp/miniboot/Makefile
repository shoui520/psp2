#
# Makefile - the miniboot, the CP's first stage (4 KiB, run from the SRAM)
#
#   make CROSS_COMPILE=<prefix> [O=<output folder>]
#
# miniboot.bin is its image without the parameter block's contents (zero): tools/mknui.py
# fills them in when it packs nbl.nui.
#

CROSS_COMPILE ?= arm-sony-linux-gnueabi-dev-
CC := $(CROSS_COMPILE)gcc
LD := $(CROSS_COMPILE)ld
OBJCOPY := $(CROSS_COMPILE)objcopy
O ?= .

# the CP kernel's code generation
CFLAGS := -Os -fno-unit-at-a-time -nostdinc -fno-common -fno-strict-aliasing -fno-omit-frame-pointer \
	-fno-optimize-sibling-calls -mabi=aapcs-linux -mapcs -march=armv6k -mtune=arm1136j-s \
	-marm -mno-sched-prolog -mno-thumb-interwork -msoft-float -Wall
ASFLAGS := -D__ASSEMBLY__ -nostdinc -mabi=aapcs-linux -march=armv6k -marm

OBJS := start.o miniboot.o uart.o board.o memc_param.o

all: $(O)/miniboot.bin

$(O)/%.o: %.c mp200.h miniboot.h
	$(CC) $(CFLAGS) -c $< -o $@

$(O)/%.o: %.S mp200.h miniboot.h
	$(CC) $(ASFLAGS) -c $< -o $@

$(O)/miniboot.elf: $(addprefix $(O)/,$(OBJS)) miniboot.lds
	cd $(O) && $(LD) -T $(CURDIR)/miniboot.lds -o miniboot.elf $(OBJS)

$(O)/miniboot.bin: $(O)/miniboot.elf
	$(OBJCOPY) -O binary $< $@

clean:
	rm -f $(addprefix $(O)/,$(OBJS) miniboot.elf miniboot.bin)

.PHONY: all clean
