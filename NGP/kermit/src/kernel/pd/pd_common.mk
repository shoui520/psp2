# Shared self-contained build rules for 3.65 NGP/kermit kernel PRX modules
# (deci4p_testp, deci4p_stestp, and all 21 scePd* factory diagnostic modules).
# Zero dependency on sys/, vsh/, or sys661/.

ROOT       := ../../../../../..
KERMIT     := ../../../..
PD_COMMON  := $(KERMIT)/src/kernel/pd
O          ?= $(KERMIT)/build/$(MOD_NAME)

PYTHON     := python3
GCC48      := $(ROOT)/tools/gcc48.sh
MKPRX      := $(PYTHON) $(ROOT)/tools/mkprx.py

EXPORTS_YML ?= exports.yml
NIDS_YML    ?= $(KERMIT)/stubs/$(MOD_NAME)_nids.yml
IMPORTS_MK  ?= $(KERMIT)/stubs/$(MOD_NAME)_imports.mk
SDK_VERSION ?= 0x03650011
IMPORT_FMT  ?= 0x24
LD_SCRIPT   ?= $(PD_COMMON)/pd_kernel.ld

include $(IMPORTS_MK)

FLOAT_ABI  ?= softfp

INCLUDES := -I$(KERMIT)/include -I$(PD_COMMON) -I.
CFLAGS   := -mcpu=cortex-a9 -mthumb -mfloat-abi=$(FLOAT_ABI) -mfpu=neon -fno-short-enums \
            -fno-section-anchors -fno-optimize-sibling-calls -funwind-tables \
            -O2 -ffreestanding -fno-builtin -std=gnu99 \
            -Wall -Wextra -Wno-unused-parameter -MMD -MP $(INCLUDES) $(EXTRA_CFLAGS)
ASFLAGS  := -mcpu=cortex-a9 -marm -mfloat-abi=$(FLOAT_ABI) -mfpu=neon -I$(O) $(EXTRA_ASFLAGS)

C_OBJS   := $(patsubst %.c,$(O)/%.c.o,$(SRCS))
ASM_OBJS := $(patsubst %.S,$(O)/%.S.o,$(ASM_SRCS))
OBJS     := $(C_OBJS) $(ASM_OBJS) $(EXTRA_OBJS) $(O)/scetables.S.o

MKPRX_FLAGS := --exports $(EXPORTS_YML) \
               --nids $(NIDS_YML) \
               --nid $(MODULE_NID) \
               --import-format $(IMPORT_FMT) \
               --sdk-version $(SDK_VERSION) \
               --nid0-var-order 0x936c8a78 0x6c2224ba

ifdef EXPORT_ORDER
MKPRX_FLAGS += --export-order $(EXPORT_ORDER)
endif
ifdef IMPORTS
MKPRX_FLAGS += --import $(IMPORTS)
endif
ifdef IMPORT_NIDS
MKPRX_FLAGS += --import-nids $(IMPORT_NIDS)
endif

.PHONY: all clean

all: $(O)/$(MOD_NAME).velf

$(O)/scetables.S: $(EXPORTS_YML) $(NIDS_YML) $(IMPORTS_MK)
	@mkdir -p $(dir $@)
	$(MKPRX) tables -o $@ $(MKPRX_FLAGS)

$(O)/scetables.S.o: $(O)/scetables.S
	$(GCC48) $(ASFLAGS) -c $< -o $@

$(O)/%.c.o: %.c
	@mkdir -p $(dir $@)
	$(GCC48) $(CFLAGS) -c $< -o $@

$(O)/%.S.o: %.S
	@mkdir -p $(dir $@)
	$(GCC48) $(ASFLAGS) -c $< -o $@

$(O)/$(MOD_NAME).elf: $(OBJS) $(LD_SCRIPT)
	$(GCC48) -nostdlib -Wl,-q,-T,$(LD_SCRIPT) -o $@ $(OBJS)

$(O)/$(MOD_NAME).velf: $(O)/$(MOD_NAME).elf $(EXPORTS_YML)
	$(MKPRX) elf $< $@ --exports $(EXPORTS_YML)

clean:
	rm -rf $(O)

-include $(patsubst %.c,$(O)/%.c.d,$(SRCS))
