# Self-contained Makefile for NGP/kermit/src/kernel/diagbridge (SceDiagBridge, FW 2.600.011).
# Zero dependency on sys/ or vsh/. Compiles in Thumb-2 mode via tools/gcc48.sh,
# generates 0x34-format SCE kernel PRX tables via tools/mkprx.py, and links SceDiagBridge.velf.

ROOT     := ../../../../..
KERMIT   := ../../..
O        ?= $(KERMIT)/build/SceDiagBridge

PYTHON   := python3
GCC48    := $(ROOT)/tools/gcc48.sh
MKPRX    := $(PYTHON) $(ROOT)/tools/mkprx.py

MOD_NAME    := SceDiagBridge
MODULE_NID  := 0x19007eb9
EXPORTS_YML := exports.yml
NIDS_YML    := $(KERMIT)/stubs/SceDiagBridge_nids.yml
IMPORTS_MK  := $(KERMIT)/stubs/SceDiagBridge_imports.mk

include $(IMPORTS_MK)

INCLUDES := -I$(KERMIT)/include -I.
CFLAGS   := -mcpu=cortex-a9 -mthumb -mfloat-abi=softfp -mfpu=neon -fno-short-enums \
            -fno-section-anchors -fno-optimize-sibling-calls -funwind-tables \
            -fstack-protector-strong -O2 -ffreestanding -fno-builtin -std=gnu99 \
            -Wall -Wextra -MMD -MP $(INCLUDES)
ASFLAGS  := -mcpu=cortex-a9 -marm -mfloat-abi=softfp -mfpu=neon -I$(O)

# Exact Sony link order from SceDiagBridge.elf:
#   diagbridge.c -> diagbridge_user.c -> scetables.S
OBJS := \
	$(O)/diagbridge.c.o \
	$(O)/diagbridge_user.c.o \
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
		--export-order 0xa6e6d200 0x0 \
		--nid0-var-order 0x936c8a78 0x6c2224ba \
		--import $(SCE_DIAG_BRIDGE_IMPORTS) \
		--import-nids $(SCE_DIAG_BRIDGE_IMPORT_NIDS)

$(O)/scetables.S.o: $(O)/scetables.S
	$(GCC48) $(ASFLAGS) -c $< -o $@

$(O)/%.c.o: %.c
	@mkdir -p $(dir $@)
	$(GCC48) $(CFLAGS) -c $< -o $@

$(O)/$(MOD_NAME).elf: $(OBJS) diagbridge.ld
	$(GCC48) -nostdlib -Wl,-q,-T,diagbridge.ld -o $@ $(OBJS)

$(O)/$(MOD_NAME).velf: $(O)/$(MOD_NAME).elf $(EXPORTS_YML)
	$(MKPRX) elf $< $@ --exports $(EXPORTS_YML)

clean:
	rm -rf $(O)

-include $(O)/diagbridge.c.d $(O)/diagbridge_user.c.d
