# Dual-firmware build system for Abby (PS Vita BIC / TI bq27520, CoolRISC-816)

TOOLS_DIR     := ../../tools
TOOLCHAIN_DIR := ../../toolchains/c816
C816_CC       := bash $(TOOLS_DIR)/c816cc.sh
AS816         := python3 $(TOOLS_DIR)/as816.py
LD816         := python3 $(TOOLS_DIR)/ld816.py
BQFS          := python3 $(TOOLS_DIR)/bqfs.py
HOST_CC       ?= cc

FW_LIST       := 0413 0414 0416
FW            ?= 0414

CFLAGS        := -O2 -std=gnu99 -Wall -Wextra -msoftcall -mnolibsoftcall \
                 -fno-jump-tables -fno-common -I include -DABBY_FW=0x$(FW)
HOST_CFLAGS   := -O2 -std=gnu99 -Wall -Wextra -DABBY_HOST_BUILD -I include
ASFLAGS       := -I $(TOOLCHAIN_DIR)

C_SRCS := \
	src/boot.c \
	src/dataflash.c \
	src/i2c_comm.c \
	src/adc_cal.c \
	src/monitor.c \
	src/gauge.c \
	src/impedance_track.c

LIBGCC_UNITS := \
	cmphi3 cmpsf3 cmpsi3 cmpunshi3 cmpunssi3 \
	divmodqi4 fix_truncsfqi2 fix_truncsfsi2 \
	fixuns_truncsfhi2 fixuns_truncsfqi2 fixuns_truncsfsi2 \
	floatqisf2 ftruncsf2 modqi3 movstrhi \
	udivmodqi4 umodqi3 _bswapsi2 _bswapdi2

BUILD_ROOT    := build
LIBGCC_DIR    := $(BUILD_ROOT)/libgcc
FW_DIR        := $(BUILD_ROOT)/v$(FW)

C_ASMS        := $(patsubst src/%.c,$(FW_DIR)/%.s,$(C_SRCS))
C_OBJS        := $(patsubst src/%.c,$(FW_DIR)/%.o816,$(C_SRCS))
VEC_OBJ       := $(FW_DIR)/vectors.o816
LIBGCC_OBJS   := $(patsubst %,$(LIBGCC_DIR)/%.o816,$(LIBGCC_UNITS))

IF_BIN        := $(FW_DIR)/if.bin
IF_SYMS       := $(FW_DIR)/if.syms
MKDF_BIN      := $(FW_DIR)/mkdf
DF_BIN        := $(FW_DIR)/df.bin
BQFS_OUT      := $(FW_DIR)/abby_v$(FW).bqfs
DFFS_OUT      := $(FW_DIR)/abby_v$(FW).dffs

LD_LIB_FLAGS  := $(foreach u,$(LIBGCC_OBJS),--lib $(u))

.PHONY: all clean verify build-fw verify-fw

all:
	@for fw in $(FW_LIST); do \
		$(MAKE) --no-print-directory build-fw FW=$$fw || exit 1; \
	done

build-fw: $(IF_BIN) $(DF_BIN) $(BQFS_OUT) $(DFFS_OUT)

verify: all
	@for fw in $(FW_LIST); do \
		$(MAKE) --no-print-directory verify-fw FW=$$fw || exit 1; \
	done

verify-fw: build-fw
	@$(BQFS) unpack $(BQFS_OUT)
	@$(BQFS) unpack $(DFFS_OUT)
	@python3 -c '\
import struct; \
data = open("$(IF_BIN)", "rb").read(); \
assert len(data) == 49152, f"unexpected IF size {len(data)}"; \
w16 = struct.unpack("<I", data[0x10*3:0x10*3+3] + b"\x00")[0]; \
exp = 0x3f0000 | int("$(FW)", 16); \
assert w16 == exp, f"header word 0x{w16:06x} != 0x{exp:06x}"; \
df = open("$(DF_BIN)", "rb").read(); \
assert len(df) == 1024, f"unexpected DF size {len(df)}"; \
syms = open("$(IF_SYMS)", "r", encoding="utf-8").read(); \
print(f"v$(FW): IF={len(data)}B hdr=0x{w16:06x} DF={len(df)}B syms={len(syms.splitlines())} lines OK")'

$(LIBGCC_DIR)/%.s: $(TOOLCHAIN_DIR)/lib1funcs.asm
	@mkdir -p $(dir $@)
	$(HOST_CC) -E -P -x assembler-with-cpp -DL$* $< -o $@

$(LIBGCC_DIR)/%.o816: $(LIBGCC_DIR)/%.s
	@mkdir -p $(dir $@)
	$(AS816) $(ASFLAGS) $< -o $@

$(FW_DIR)/%.s: src/%.c
	@mkdir -p $(dir $@)
	$(C816_CC) $(CFLAGS) -S $< -o $@

$(FW_DIR)/%.o816: $(FW_DIR)/%.s
	@mkdir -p $(dir $@)
	$(AS816) $(ASFLAGS) $< -o $@

VEC_HAS_ROM0802 := $(if $(filter 0416,$(FW)),1,0)
VEC_OP_CFG_LO   := $(if $(filter 0416,$(FW)),0x3c,0x14)

$(VEC_OBJ): src/vectors.s
	@mkdir -p $(dir $@)
	$(AS816) $(ASFLAGS) -D ABBY_HDR_FW_WORD=0x3f$(FW) \
		-D ABBY_HAS_ROM_V0802=$(VEC_HAS_ROM0802) \
		-D ABBY_DF_OP_CFG_LO=$(VEC_OP_CFG_LO) $< -o $@

$(IF_BIN): $(VEC_OBJ) $(C_OBJS) $(LIBGCC_OBJS) rom_bq27520.syms
	@mkdir -p $(dir $@)
	$(LD816) \
		--rom-syms rom_bq27520.syms \
		--page0-base 0x0015 --page0-end 0x0090 \
		--data-base 0x0098 --ram-end 0x02a0 \
		--emit-data-init \
		--symtab $(IF_SYMS) \
		$(LD_LIB_FLAGS) \
		-v \
		-o $(IF_BIN) \
		$(VEC_OBJ) $(C_OBJS)

$(MKDF_BIN): src/df_image.c include/config.h include/dataflash.h include/types.h
	@mkdir -p $(dir $@)
	$(HOST_CC) $(HOST_CFLAGS) -DABBY_FW=0x$(FW) $< -o $@

$(DF_BIN): $(MKDF_BIN)
	@mkdir -p $(dir $@)
	./$(MKDF_BIN) $@

$(BQFS_OUT): $(IF_BIN) $(DF_BIN)
	@mkdir -p $(dir $@)
	$(BQFS) pack --if $(IF_BIN) --df $(DF_BIN) --out $@

$(DFFS_OUT): $(IF_BIN) $(DF_BIN)
	@mkdir -p $(dir $@)
	$(BQFS) pack-df --if $(IF_BIN) --df $(DF_BIN) --out $@

clean:
	rm -rf $(BUILD_ROOT)
