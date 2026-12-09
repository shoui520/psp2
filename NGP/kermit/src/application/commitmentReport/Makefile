# Self-contained Makefile for NGP/kermit/src/application/commitmentReport (NPXS10960)
# Matches Sony's SDK 3.300.010 commitmentReport (eboot.bin):
#   - App code + ../factTest/pupUpdate.c + libpd compiled with GCC 4.8 ARM mode (-marm -O2)
#   - Static SDK support libs (crt0, dbgfont, fs_util, net, updater) in Thumb-2 mode
#   - Zero dependency on sys/, vsh/, or sys661/.

ROOT     := ../../../../..
KERMIT   := ../../..
LIBPD    := ../../lib/libpd
FACTTEST := ../factTest
O        ?= $(KERMIT)/build/commitmentReport

COMMIT_NID     := 0x30e1c7b8
COMMIT_SDK_VER := 0x03300010

PYTHON   := python3
GCC48    := $(ROOT)/tools/gcc48.sh
MKPRX    := $(PYTHON) $(ROOT)/tools/mkprx.py

include $(KERMIT)/stubs/commitmentReport_imports.mk

INCLUDES  := -I$(KERMIT)/include -I$(LIBPD) -I.
APP_DEFS  := -DKERMIT_APP_COMMITMENT_REPORT=1 -DKERMIT_SDK_VERSION=0x03300010u

TARGET_ARM   := -mcpu=cortex-a9 -marm -mfloat-abi=softfp -mfpu=neon -fno-short-enums \
                -fno-section-anchors -fno-optimize-sibling-calls -MMD -MP
TARGET_THUMB := -mcpu=cortex-a9 -mthumb -mfloat-abi=softfp -mfpu=neon -fno-short-enums \
                -fno-section-anchors -fno-optimize-sibling-calls -MMD -MP

CFLAGS_ARM   := $(TARGET_ARM) -O2 -ffreestanding -fno-builtin -ffunction-sections -fdata-sections -std=gnu99 -Wall \
                -Wno-unused-function -Wno-unused-variable -Wno-format $(APP_DEFS) $(INCLUDES)
CFLAGS_THUMB := $(TARGET_THUMB) -O2 -ffreestanding -fno-builtin -ffunction-sections -fdata-sections -std=gnu99 -Wall \
                -Wno-unused-function -Wno-unused-variable -Wno-format $(APP_DEFS) $(INCLUDES)
ASFLAGS      := -mcpu=cortex-a9 -marm -mfloat-abi=softfp -mfpu=neon

# Application C sources (Sony link order: app TUs + ../factTest/pupUpdate.c + pupUpdate stubs)
APP_LOCAL_SRCS := \
	commitmentReport.c \
	display.c \
	config.c \
	preCheck.c \
	jigCmdTable.c \
	pupUpdateStubs.c

APP_OBJS := \
	$(patsubst %,$(O)/app/%.o,$(APP_LOCAL_SRCS)) \
	$(O)/app/pupUpdate.c.o

# Exact libpd C subset linked into commitmentReport (48 files matching Sony's libpd.a)
LIBPD_NAMES := \
	commu.c \
	dbgprint.c \
	design.c \
	ether.c \
	gps.c \
	http_get.c \
	id.c \
	if.c \
	internal_common.c \
	jigCommand.c \
	jigPacket.c \
	leaf0118.c \
	leaf011a.c \
	leaf011b.c \
	leaf011c.c \
	libpdaudio.c \
	libpdaudiodev.c \
	libpdbluetooth.c \
	libpdcom.c \
	libpdcommonutil.c \
	libpdctrl.c \
	libpdctrldev.c \
	libpdhdmidev.c \
	libpdidstorage.c \
	libpdjigcmd.c \
	libpdled.c \
	libpdmmcdev.c \
	libpdnet.c \
	libpdpupupdate.c \
	libpdsddev.c \
	libpdsdifdev.c \
	libpdserial.c \
	libpdtouchdev.c \
	ping.c \
	process.c \
	prodCom.c \
	prodEther.c \
	prodHdmi.c \
	prodMsif.c \
	prodPower.c \
	prodSdif.c \
	prodUpdate.c \
	prodUsb.c \
	prodWlanBt.c \
	resolver.c \
	uart.c \
	udcd.c \
	updater_disp.c \
	vshnet.c \
	wlan.c

LIBPD_OBJS := $(patsubst %,$(O)/libpd/%.o,$(LIBPD_NAMES))

SUPPORT_C_SRCS := \
	../../lib/crt0/crt0.c \
	../../lib/crt0/aeabi.c \
	../../lib/crt0/libc_shims.c \
	../../lib/dbgfont/dbgfont.c \
	../../lib/dbgfont/vsh_wrappers.c \
	../../lib/fs_util/exfat_format.c \
	../../lib/fs_util/fs_util.c \
	../../lib/fs_util/mbr.c \
	../../lib/net/libnet.c \
	../../lib/net/netconfig.c \
	../../lib/updater/updater_core.c

SUPPORT_S_SRCS := \
	../../lib/crt0/aeabi_divmod.S

SUPPORT_OBJS := \
	$(patsubst ../../lib/%,$(O)/support/%.o,$(SUPPORT_C_SRCS)) \
	$(patsubst ../../lib/%,$(O)/support/%.o,$(SUPPORT_S_SRCS))

STUB_OBJ := $(O)/scetables.S.o

ALL_OBJS := $(APP_OBJS) $(LIBPD_OBJS) $(SUPPORT_OBJS) $(STUB_OBJ)

.PHONY: all clean

all: $(O)/commitmentReport.velf

$(O)/scetables.S: exports.yml $(KERMIT)/stubs/commitmentReport_nids.yml $(KERMIT)/stubs/commitmentReport_imports.mk
	@mkdir -p $(dir $@)
	$(MKPRX) tables -o $@ \
		--exports exports.yml \
		--nids $(KERMIT)/stubs/commitmentReport_nids.yml \
		--nid $(COMMIT_NID) \
		--sdk-version $(COMMIT_SDK_VER) \
		--nid0 0x70fba1e7:sceProcessParam \
		--nid0-var-order 0x70fba1e7 0x936c8a78 0x6c2224ba \
		--import $(COMMITMENT_REPORT_IMPORTS) \
		--import-nids $(COMMITMENT_REPORT_IMPORT_NIDS)

$(STUB_OBJ): $(O)/scetables.S
	$(GCC48) $(ASFLAGS) -c $< -o $@

$(O)/app/%.c.o: %.c
	@mkdir -p $(dir $@)
	$(GCC48) $(CFLAGS_ARM) -c $< -o $@

$(O)/app/pupUpdate.c.o: $(FACTTEST)/pupUpdate.c
	@mkdir -p $(dir $@)
	$(GCC48) $(CFLAGS_ARM) -c $< -o $@

$(O)/libpd/%.c.o: $(LIBPD)/%.c
	@mkdir -p $(dir $@)
	$(GCC48) $(CFLAGS_ARM) -c $< -o $@

$(O)/support/%.c.o: ../../lib/%.c
	@mkdir -p $(dir $@)
	$(GCC48) $(CFLAGS_THUMB) -c $< -o $@

$(O)/support/%.S.o: ../../lib/%.S
	@mkdir -p $(dir $@)
	$(GCC48) $(ASFLAGS) -c $< -o $@

$(O)/commitmentReport.elf: $(ALL_OBJS) commitmentReport.ld
	$(GCC48) -nostdlib -Wl,-q,--gc-sections,-u,module_start,-u,sceProcessParam,-T,commitmentReport.ld -o $@ $(ALL_OBJS)

$(O)/commitmentReport.velf: $(O)/commitmentReport.elf exports.yml
	$(MKPRX) elf $< $@ --exports exports.yml

clean:
	rm -rf $(O)

-include $(APP_OBJS:.o=.d) $(LIBPD_OBJS:.o=.d) $(SUPPORT_OBJS:.o=.d)
