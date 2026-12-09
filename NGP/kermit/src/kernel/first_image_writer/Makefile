# Self-contained Makefile for NGP/kermit/src/kernel/first_image_writer
# (SceSblFirstImageWriter, FW 2.600.011).
# Compiles in Thumb-2 mode via tools/gcc48.sh, generates 0x34-format SCE kernel PRX
# tables via tools/mkprx.py, and links SceSblFirstImageWriter.velf.

ROOT     := ../../../../..
KERMIT   := ../../..
O        ?= $(KERMIT)/build/SceSblFirstImageWriter

PYTHON   := python3
GCC48    := $(ROOT)/tools/gcc48.sh
MKPRX    := $(PYTHON) $(ROOT)/tools/mkprx.py

MOD_NAME    := SceSblFirstImageWriter
MODULE_NID  := 0xfa0dc71d
EXPORTS_YML := exports.yml
NIDS_YML    := $(KERMIT)/stubs/SceSblFirstImageWriter_nids.yml
IMPORTS_MK  := $(KERMIT)/stubs/SceSblFirstImageWriter_imports.mk

include $(IMPORTS_MK)

INCLUDES := -I$(KERMIT)/include -I.
CFLAGS   := -mcpu=cortex-a9 -mthumb -mfloat-abi=softfp -mfpu=neon -fno-short-enums \
            -fno-section-anchors -fno-optimize-sibling-calls -funwind-tables \
            -fstack-protector-strong -O2 -ffreestanding -fno-builtin -std=gnu99 \
            -Wall -Wextra -MMD -MP $(INCLUDES)
ASFLAGS  := -mcpu=cortex-a9 -marm -mfloat-abi=softfp -mfpu=neon -I$(O)

# Exact Sony link order from SceSblFirstImageWriter.elf:
#   fiw_smc.S -> fiw_entry.c -> fiw_core.c -> fiw_emmc.c -> fiw_power.c -> scetables.S
OBJS := \
	$(O)/fiw_smc.S.o \
	$(O)/fiw_entry.c.o \
	$(O)/fiw_core.c.o \
	$(O)/fiw_emmc.c.o \
	$(O)/fiw_power.c.o \
	$(O)/scetables.S.o

.PHONY: all clean

all: $(O)/$(MOD_NAME).velf

$(O)/scetables.S: $(EXPORTS_YML) $(NIDS_YML) $(IMPORTS_MK)
	@mkdir -p $(dir $@)
	$(MKPRX) tables -o $@ \
		--exports $(EXPORTS_YML) \
		--nids $(NIDS_YML) \
		--nid $(MODULE_NID) \
		--import-format 0x34 \
		--sdk-version 0x02600011 \
		--export-order 0x9825638c 0xbdc4bdd4 0x0 \
		--nid0-var-order 0x936c8a78 0x6c2224ba \
		--import $(SCE_SBL_FIW_IMPORTS) \
		--import-nids $(SCE_SBL_FIW_IMPORT_NIDS)

$(O)/scetables.S.o: $(O)/scetables.S
	$(GCC48) $(ASFLAGS) -c $< -o $@

$(O)/%.S.o: %.S
	@mkdir -p $(dir $@)
	$(GCC48) $(ASFLAGS) -c $< -o $@

$(O)/%.c.o: %.c
	@mkdir -p $(dir $@)
	$(GCC48) $(CFLAGS) -c $< -o $@

$(O)/$(MOD_NAME).elf: $(OBJS) first_image_writer.ld
	$(GCC48) -nostdlib -Wl,-q,-T,first_image_writer.ld -o $@ $(OBJS)

$(O)/$(MOD_NAME).velf: $(O)/$(MOD_NAME).elf $(EXPORTS_YML)
	$(MKPRX) elf $< $@ --exports $(EXPORTS_YML)

clean:
	rm -rf $(O)

-include $(O)/fiw_entry.c.d $(O)/fiw_core.c.d $(O)/fiw_emmc.c.d $(O)/fiw_power.c.d
