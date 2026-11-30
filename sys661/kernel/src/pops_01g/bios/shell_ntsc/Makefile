# Build PlayStation 1 System ROM NTSC Shell + LZSS compressed ROM image.
# Requires pops-bios-gcc-3.2.3 and pops-bios-binutils under PSP2_TOOLCHAINS,
# and extracted binary assets under PSP2_FW_DIR/3.65/payload/pops_01g_bios/.

PSP2_TOOLCHAINS ?= ../../../../../../toolchains/install
ASSETS_DIR      ?= $(PSP2_FW_DIR)/3.65/payload/pops_01g_bios
TOOLS_DIR       ?= ../../../../../../tools

GCC     := $(PSP2_TOOLCHAINS)/pops-bios-gcc-3.2.3/bin/pops-gcc323
AS      := $(PSP2_TOOLCHAINS)/pops-bios-binutils/bin/mipsel-unknown-elf-as
LD      := $(PSP2_TOOLCHAINS)/pops-bios-binutils/bin/mipsel-unknown-elf-ld
OBJCOPY := $(PSP2_TOOLCHAINS)/pops-bios-binutils/bin/mipsel-unknown-elf-objcopy

BASE_FLAGS := -msoft-float -G 0 -march=r3000 -mgas -msplit-addresses
CFLAGS_O3  := -O3 $(BASE_FLAGS)
CFLAGS_O2R := -O2 -frename-registers $(BASE_FLAGS)
ASFLAGS    := -EL -G 0 -march=r3000 -I$(ASSETS_DIR)

OUT_DIR ?= build

OBJS := \
	$(OUT_DIR)/logo_main.o \
	$(OUT_DIR)/logo_3d.o \
	$(OUT_DIR)/logo_cd.o \
	$(OUT_DIR)/logo_snd.o \
	$(OUT_DIR)/krom2tim.o \
	$(OUT_DIR)/cd_low.o \
	$(OUT_DIR)/snd_vol.o \
	$(OUT_DIR)/snd_vm.o \
	$(OUT_DIR)/snd_mvol.o \
	$(OUT_DIR)/snd_attr.o \
	$(OUT_DIR)/spu_core.o \
	$(OUT_DIR)/spu_init.o \
	$(OUT_DIR)/spu_malloc.o \
	$(OUT_DIR)/spu_trans.o \
	$(OUT_DIR)/spu_reverb.o \
	$(OUT_DIR)/libgte_a.o \
	$(OUT_DIR)/gte_fog.o \
	$(OUT_DIR)/libgte_b.o \
	$(OUT_DIR)/gpu_sys.o \
	$(OUT_DIR)/gpu_ext.o \
	$(OUT_DIR)/gpu_tim.o \
	$(OUT_DIR)/gpu_prim.o \
	$(OUT_DIR)/gpu_sjis.o \
	$(OUT_DIR)/gpu_ascii.o \
	$(OUT_DIR)/etc_intr.o \
	$(OUT_DIR)/etc_vsync.o \
	$(OUT_DIR)/etc_vmode.o \
	$(OUT_DIR)/etc_intr_vb.o \
	$(OUT_DIR)/etc_intr_dma.o \
	$(OUT_DIR)/libapi.o \
	$(OUT_DIR)/shell_assets.o

.PHONY: all clean

all: $(OUT_DIR)/shell_ntsc.bin $(OUT_DIR)/lzss_stub.bin $(OUT_DIR)/shell_ntsc.lzss

$(OUT_DIR):
	mkdir -p $(OUT_DIR)

# Per-TU compilation rules matching Sony's SDK flags
$(OUT_DIR)/logo_main.o: logo_main.c psx_shell.h | $(OUT_DIR)
	$(GCC) $(CFLAGS_O3) -c -o $@ $<
$(OUT_DIR)/logo_3d.o: logo_3d.c psx_shell.h | $(OUT_DIR)
	$(GCC) $(CFLAGS_O3) -c -o $@ $<
$(OUT_DIR)/logo_cd.o: logo_cd.c psx_shell.h | $(OUT_DIR)
	$(GCC) $(CFLAGS_O3) -c -o $@ $<
$(OUT_DIR)/logo_snd.o: logo_snd.c psx_shell.h | $(OUT_DIR)
	$(GCC) $(CFLAGS_O3) -c -o $@ $<
$(OUT_DIR)/krom2tim.o: krom2tim.c psx_shell.h | $(OUT_DIR)
	$(GCC) $(CFLAGS_O3) -c -o $@ $<
$(OUT_DIR)/cd_low.o: cd_low.c psx_shell.h | $(OUT_DIR)
	$(GCC) $(CFLAGS_O2R) -c -o $@ $<
$(OUT_DIR)/snd_vol.o: snd_vol.c psx_shell.h | $(OUT_DIR)
	$(GCC) $(CFLAGS_O2R) -c -o $@ $<
$(OUT_DIR)/snd_vm.o: snd_vm.c psx_shell.h | $(OUT_DIR)
	$(GCC) $(CFLAGS_O2R) -c -o $@ $<
$(OUT_DIR)/snd_mvol.o: snd_mvol.c psx_shell.h | $(OUT_DIR)
	$(GCC) $(CFLAGS_O2R) -c -o $@ $<
$(OUT_DIR)/snd_attr.o: snd_attr.c psx_shell.h | $(OUT_DIR)
	$(GCC) $(CFLAGS_O2R) -falign-functions=16 -c -o $@ $<
$(OUT_DIR)/spu_core.o: spu_core.c psx_shell.h | $(OUT_DIR)
	$(GCC) $(CFLAGS_O2R) -fno-common -c -o $@ $<
$(OUT_DIR)/spu_init.o: spu_init.c psx_shell.h | $(OUT_DIR)
	$(GCC) $(CFLAGS_O2R) -fno-common -c -o $@ $<
$(OUT_DIR)/spu_malloc.o: spu_malloc.c psx_shell.h | $(OUT_DIR)
	$(GCC) $(CFLAGS_O2R) -fno-common -c -o $@ $<
$(OUT_DIR)/spu_trans.o: spu_trans.c psx_shell.h | $(OUT_DIR)
	$(GCC) $(CFLAGS_O2R) -falign-functions=16 -c -o $@ $<
$(OUT_DIR)/spu_reverb.o: spu_reverb.c psx_shell.h | $(OUT_DIR)
	$(GCC) $(CFLAGS_O2R) -c -o $@ $<
$(OUT_DIR)/gte_fog.o: gte_fog.c psx_shell.h | $(OUT_DIR)
	$(GCC) $(CFLAGS_O3) -c -o $@ $<
$(OUT_DIR)/gpu_sys.o: gpu_sys.c psx_shell.h | $(OUT_DIR)
	$(GCC) $(CFLAGS_O2R) -c -o $@ $<
$(OUT_DIR)/gpu_ext.o: gpu_ext.c psx_shell.h | $(OUT_DIR)
	$(GCC) $(CFLAGS_O3) -falign-functions=16 -c -o $@ $<
$(OUT_DIR)/gpu_tim.o: gpu_tim.c psx_shell.h | $(OUT_DIR)
	$(GCC) $(CFLAGS_O3) -c -o $@ $<
$(OUT_DIR)/gpu_prim.o: gpu_prim.c psx_shell.h | $(OUT_DIR)
	$(GCC) $(CFLAGS_O3) -falign-functions=16 -c -o $@ $<
$(OUT_DIR)/gpu_sjis.o: gpu_sjis.c psx_shell.h | $(OUT_DIR)
	$(GCC) $(CFLAGS_O3) -c -o $@ $<
$(OUT_DIR)/gpu_ascii.o: gpu_ascii.c psx_shell.h | $(OUT_DIR)
	$(GCC) $(CFLAGS_O3) -c -o $@ $<
$(OUT_DIR)/etc_intr.o: etc_intr.c psx_shell.h | $(OUT_DIR)
	$(GCC) $(CFLAGS_O3) -c -o $@ $<
$(OUT_DIR)/etc_vsync.o: etc_vsync.c psx_shell.h | $(OUT_DIR)
	$(GCC) $(CFLAGS_O3) -c -o $@ $<
$(OUT_DIR)/etc_vmode.o: etc_vmode.c psx_shell.h | $(OUT_DIR)
	$(GCC) $(CFLAGS_O3) -c -o $@ $<
$(OUT_DIR)/etc_intr_vb.o: etc_intr_vb.c psx_shell.h | $(OUT_DIR)
	$(GCC) $(CFLAGS_O3) -c -o $@ $<
$(OUT_DIR)/etc_intr_dma.o: etc_intr_dma.c psx_shell.h | $(OUT_DIR)
	$(GCC) $(CFLAGS_O3) -c -o $@ $<

$(OUT_DIR)/%.o: %.S | $(OUT_DIR)
	$(AS) $(ASFLAGS) -o $@ $<

$(OUT_DIR)/shell_ntsc.elf: $(OBJS) shell_ntsc.ld
	$(LD) -EL -G 0 -L$(OUT_DIR) -T shell_ntsc.ld -o $@ $(OBJS)

$(OUT_DIR)/shell_ntsc.bin: $(OUT_DIR)/shell_ntsc.elf
	$(OBJCOPY) -O binary $< $@

$(OUT_DIR)/lzss_stub.o: lzss_stub.S | $(OUT_DIR)
	$(AS) $(ASFLAGS) -o $@ $<

$(OUT_DIR)/lzss_stub.bin: $(OUT_DIR)/lzss_stub.o $(OUT_DIR)/shell_ntsc.lzss
	$(LD) -EL -G 0 -Ttext=0x80030000 \
		--defsym _lzss_payload_size=_lzss_payload+$$(expr $$(wc -c < $(OUT_DIR)/shell_ntsc.lzss) - 4) \
		-o $(OUT_DIR)/lzss_stub.elf $(OUT_DIR)/lzss_stub.o
	$(OBJCOPY) -j .text -O binary $(OUT_DIR)/lzss_stub.elf $@

$(OUT_DIR)/shell_ntsc.lzss: $(OUT_DIR)/shell_ntsc.bin
	python3 $(TOOLS_DIR)/psx_lzss.py --trailer $< $@

clean:
	rm -rf $(OUT_DIR)
