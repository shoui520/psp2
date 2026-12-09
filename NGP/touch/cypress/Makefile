# Self-contained build for Cypress TrueTouch Gen5 rear touch controller firmware
# Target: PSoC 4 / CY8CTMA4xx (ARM Cortex-M0 Thumb-1, Silicon ID 0x0B06119B Rev 0x11)
# Firmware: touch_0x4428_rear_v0208 (peri2 fw_0x10)
# Zero dependency on sys/, vsh/, sys661/, or NGP/kermit/.

ROOT     := ../../..
GCC48    ?= $(ROOT)/tools/gcc48.sh
ARM_CC   ?= $(GCC48)
OBJCOPY  ?= GCC48_DRIVER=objcopy $(GCC48)
SIZE     ?= GCC48_DRIVER=size $(GCC48)
HOST_CC  ?= cc

BUILD    := build
ELF      := $(BUILD)/touch_0x4428_rear_v0208.elf
BIN      := $(BUILD)/touch_0x4428_rear_v0208_app.bin
CYACD    := $(BUILD)/touch_0x4428_rear_v0208.cyacd
MKCYACD  := $(BUILD)/mkcyacd

CFLAGS   := -mcpu=cortex-m0 -mthumb -Os -std=gnu99 \
            -ffreestanding -fno-builtin -ffunction-sections -fdata-sections \
            -Wall -Wextra -Werror -Iinclude
ASFLAGS  := -mcpu=cortex-m0 -mthumb
LDFLAGS  := -mcpu=cortex-m0 -mthumb -Os -nostartfiles -nodefaultlibs \
            -Wl,--gc-sections -T linker.ld
HOST_CFLAGS := -O2 -std=c99 -Wall -Wextra -Werror

C_SRCS := \
	src/aeabi_rt.c \
	src/config_data.c \
	src/psoc4_hal.c \
	src/i2c_comm.c \
	src/pip_cmd.c \
	src/csd_hw.c \
	src/scan_baseline.c \
	src/touch_detect.c \
	src/touch_track.c

S_SRCS := \
	src/startup.S

OBJS := \
	$(patsubst src/%.S,$(BUILD)/%.o,$(S_SRCS)) \
	$(patsubst src/%.c,$(BUILD)/%.o,$(C_SRCS))

HDRS := \
	include/psoc4_regs.h \
	include/pip_protocol.h \
	include/firmware.h \
	include/touch_dsp.h

CFG_SHA256 := 7dffc3e31e08b3adf24a53016916f9f6122144b18e9848808ec04f5e879aaa66

.PHONY: all verify clean

all: $(CYACD)

$(BUILD):
	@mkdir -p $(BUILD)

$(BUILD)/%.o: src/%.S | $(BUILD)
	$(ARM_CC) $(ASFLAGS) -c $< -o $@

$(BUILD)/%.o: src/%.c $(HDRS) | $(BUILD)
	$(ARM_CC) $(CFLAGS) -c $< -o $@

$(ELF): $(OBJS) linker.ld
	$(ARM_CC) $(LDFLAGS) $(OBJS) -o $@
	$(SIZE) -A $@

$(BIN): $(ELF)
	$(OBJCOPY) -O binary --gap-fill 0x00 $< $@

$(MKCYACD): tools/mkcyacd.c | $(BUILD)
	$(HOST_CC) $(HOST_CFLAGS) -o $@ $<

$(CYACD): $(BIN) $(MKCYACD)
	./$(MKCYACD) $(BIN) $@

verify: $(CYACD) $(BIN) $(MKCYACD)
	./$(MKCYACD) --verify $(CYACD)
	@python3 -c 'import hashlib, sys; d = open("$(BIN)", "rb").read(); cfg = d[0xF100 - 0x1900 : 0xF600 - 0x1900]; h = hashlib.sha256(cfg).hexdigest(); assert len(cfg) == 1280 and h == "$(CFG_SHA256)", f"Config SHA256 mismatch: {h}"; print("OK config 0xF100..0xF5FF (1280 B) SHA-256 exact:", h)'

clean:
	rm -rf $(BUILD)
