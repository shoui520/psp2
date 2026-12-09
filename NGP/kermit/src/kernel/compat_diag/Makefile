# Self-contained Makefile for NGP/kermit/src/kernel/compat_diag:
#   1. ePSP Allegrex MIPS 3D Dolphin test (light.prx / DATA.PSP)
#   2. Vita ARMv7 kernel PRX SceCompatDiagTest (compat_diag.skprx, FW 1.000.000)
#   3. Accompanying boot config PRX SceKernelPsp2Config (psp2config.skprx, FW 1.000.000)
# Zero dependency on sys/, vsh/, or sys661/.

ROOT     := ../../../../..
KERMIT   := ../../..
O        ?= $(KERMIT)/build/SceCompatDiagTest

PYTHON   := python3
GCC48    := $(ROOT)/tools/gcc48.sh
MKPRX    := $(PYTHON) $(ROOT)/tools/mkprx.py

MOD_NAME    := SceCompatDiagTest
MODULE_NID  := 0x2e2c50df
EXPORTS_YML := exports.yml
NIDS_YML    := $(KERMIT)/stubs/SceCompatDiagTest_nids.yml
IMPORTS_MK  := $(KERMIT)/stubs/SceCompatDiagTest_imports.mk

CFG_NAME    := SceKernelPsp2Config
CFG_NID     := 0xeea339da
CFG_DIR     := psp2config
CFG_EXPORTS := $(CFG_DIR)/exports.yml

include $(IMPORTS_MK)

INCLUDES := -I$(KERMIT)/include -I.
CFLAGS   := -mcpu=cortex-a9 -mthumb -mfloat-abi=softfp -mfpu=neon -fno-short-enums \
            -fno-section-anchors -fno-optimize-sibling-calls -funwind-tables \
            -O2 -ffreestanding -fno-builtin -std=gnu99 \
            -Wall -Wextra -MMD -MP $(INCLUDES)
ASFLAGS  := -mcpu=cortex-a9 -marm -mfloat-abi=softfp -mfpu=neon -I$(O)

# Exact Sony link order from compat_diag.elf:
#   compat_diag.c -> compat_sm.c -> dbgfont_kernel.c -> payloads.S -> scetables.S
OBJS := \
	$(O)/compat_diag.c.o \
	$(O)/compat_sm.c.o \
	$(O)/dbgfont_kernel.c.o \
	$(O)/payloads.S.o \
	$(O)/scetables.S.o

CFG_OBJS := \
	$(O)/psp2config/config.S.o \
	$(O)/psp2config/scetables.S.o

LIGHT_PRX := $(O)/psp/light.prx

PAYLOAD_DEFS := -DCOMPAT_LIGHT_PRX=\"$(abspath $(LIGHT_PRX))\"
ifdef FLASH0_BIN
PAYLOAD_DEFS += -DCOMPAT_FLASH0_BIN=\"$(abspath $(FLASH0_BIN))\"
endif

.PHONY: all mips config clean

all: $(LIGHT_PRX) $(O)/$(MOD_NAME).velf $(O)/$(CFG_NAME).velf

mips: $(LIGHT_PRX)

config: $(O)/$(CFG_NAME).velf

$(LIGHT_PRX):
	$(MAKE) -C psp/light O=$(abspath $(O)/psp)

$(O)/scetables.S: $(EXPORTS_YML) $(NIDS_YML) $(IMPORTS_MK)
	@mkdir -p $(dir $@)
	$(MKPRX) tables -o $@ \
		--exports $(EXPORTS_YML) \
		--nids $(NIDS_YML) \
		--nid $(MODULE_NID) \
		--import-format 0x34 \
		--import $(SCE_COMPAT_DIAG_IMPORTS) \
		--import-nids $(SCE_COMPAT_DIAG_IMPORT_NIDS)

$(O)/scetables.S.o: $(O)/scetables.S
	$(GCC48) $(ASFLAGS) -c $< -o $@

$(O)/payloads.S.o: payloads.S $(LIGHT_PRX)
	@mkdir -p $(dir $@)
	$(GCC48) $(ASFLAGS) $(PAYLOAD_DEFS) -x assembler-with-cpp -c $< -o $@

$(O)/%.c.o: %.c
	@mkdir -p $(dir $@)
	$(GCC48) $(CFLAGS) -c $< -o $@

$(O)/$(MOD_NAME).elf: $(OBJS) compat_diag.ld
	$(GCC48) -nostdlib -Wl,-q,-T,compat_diag.ld -o $@ $(OBJS)

$(O)/$(MOD_NAME).velf: $(O)/$(MOD_NAME).elf $(EXPORTS_YML)
	$(MKPRX) elf $< $@ --exports $(EXPORTS_YML)

# Accompanying SceKernelPsp2Config (psp2config_1.00_compat_diag.elf)
$(O)/psp2config/scetables.S: $(CFG_EXPORTS) $(NIDS_YML)
	@mkdir -p $(dir $@)
	$(MKPRX) tables -o $@ \
		--exports $(CFG_EXPORTS) \
		--nids $(NIDS_YML) \
		--nid $(CFG_NID) \
		--export-order 0x0 0x3198f2c4

$(O)/psp2config/scetables.S.o: $(O)/psp2config/scetables.S
	$(GCC48) $(ASFLAGS) -c $< -o $@

$(O)/psp2config/config.S.o: $(CFG_DIR)/config.S $(CFG_DIR)/psp2config.txt
	@mkdir -p $(dir $@)
	$(GCC48) $(ASFLAGS) -I$(CFG_DIR) -c $< -o $@

$(O)/$(CFG_NAME).elf: $(CFG_OBJS) $(CFG_DIR)/psp2config.ld
	$(GCC48) -nostdlib -Wl,-q,-T,$(CFG_DIR)/psp2config.ld -o $@ $(CFG_OBJS)

$(O)/$(CFG_NAME).velf: $(O)/$(CFG_NAME).elf $(CFG_EXPORTS)
	$(MKPRX) elf $< $@ --exports $(CFG_EXPORTS)

clean:
	rm -rf $(O)

-include $(O)/compat_diag.c.d $(O)/compat_sm.c.d $(O)/dbgfont_kernel.c.d
