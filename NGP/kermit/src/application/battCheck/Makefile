# Self-contained Makefile for NGP/kermit/src/application/battCheck (SDK 3.650.011).
# Zero dependency on sys/ or vsh/. Compiles main.c in ARM mode and crt0/dbgfont
# in Thumb-2 mode (matching Sony's battCheck_3.650.011.elf) via tools/gcc48.sh,
# generates SCE import/export tables via tools/mkprx.py, and links battCheck.velf.

ROOT     := ../../../../..
KERMIT   := ../../..
O        ?= $(KERMIT)/build/battCheck

BATTCHECK_NID     := 0x6224ed9a
BATTCHECK_SDK_VER := 0x03650011

PYTHON   := python3
GCC48    := $(ROOT)/tools/gcc48.sh
MKPRX    := $(PYTHON) $(ROOT)/tools/mkprx.py

include $(KERMIT)/stubs/battCheck_imports.mk

INCLUDES     := -I$(KERMIT)/include -I.
COMMON_FLAGS := -mcpu=cortex-a9 -mfloat-abi=softfp -mfpu=neon -fno-short-enums \
                -fno-section-anchors -fno-optimize-sibling-calls -funwind-tables -MMD -MP \
                -O2 -ffreestanding -fno-builtin -std=gnu99 -Wall \
                -Wno-unused-function -Wno-unused-variable -Wno-format $(INCLUDES)
CFLAGS_ARM   := -marm $(COMMON_FLAGS)
CFLAGS_THUMB := -mthumb $(COMMON_FLAGS)
ASFLAGS      := -mcpu=cortex-a9 -marm -mfloat-abi=softfp -mfpu=neon -I$(O)

CRT0_OBJ    := $(O)/support/crt0/crt0.c.o
APP_OBJ     := $(O)/app/main.c.o
DBGFONT_OBJ := $(O)/support/dbgfont/dbgfont.c.o
STUB_OBJ    := $(O)/scetables.S.o

# Link order matches Sony's battCheck_3.650.011.elf: crt0 -> main.c -> dbgfont -> stubs
ALL_OBJS := $(CRT0_OBJ) $(APP_OBJ) $(DBGFONT_OBJ) $(STUB_OBJ)

.PHONY: all clean

all: $(O)/battCheck.velf

$(O)/scetables.S: exports.yml $(KERMIT)/stubs/battCheck_nids.yml $(KERMIT)/stubs/battCheck_imports.mk
	@mkdir -p $(dir $@)
	$(MKPRX) tables -o $@ \
		--exports exports.yml \
		--nids $(KERMIT)/stubs/battCheck_nids.yml \
		--nid $(BATTCHECK_NID) \
		--sdk-version $(BATTCHECK_SDK_VER) \
		--nid0 0x70fba1e7:sceProcessParam \
		--import $(BATTCHECK_IMPORTS) \
		--import-nids $(BATTCHECK_IMPORT_NIDS)

$(STUB_OBJ): $(O)/scetables.S
	$(GCC48) $(ASFLAGS) -c $< -o $@

$(CRT0_OBJ): ../../lib/crt0/crt0.c
	@mkdir -p $(dir $@)
	$(GCC48) $(CFLAGS_THUMB) -c $< -o $@

$(APP_OBJ): main.c
	@mkdir -p $(dir $@)
	$(GCC48) $(CFLAGS_ARM) -c $< -o $@

$(DBGFONT_OBJ): ../../lib/dbgfont/dbgfont.c
	@mkdir -p $(dir $@)
	$(GCC48) $(CFLAGS_THUMB) -c $< -o $@

$(O)/battCheck.elf: $(ALL_OBJS) battCheck.ld
	$(GCC48) -nostdlib -Wl,-q,-T,battCheck.ld -o $@ $(ALL_OBJS)

$(O)/battCheck.velf: $(O)/battCheck.elf exports.yml
	$(MKPRX) elf $< $@ --exports exports.yml

clean:
	rm -rf $(O)

-include $(CRT0_OBJ:.o=.d) $(APP_OBJ:.o=.d) $(DBGFONT_OBJ:.o=.d)
