# Build PlayStation 1 System ROM PAL Shell (overlay 0x16120 B + shared ROM tail 0xA9B0 B).
# Reuses shared PS-X SDK C/ASM sources from ../shell_ntsc/, compiled with
# pops-bios-gcc-2.7.2 (boot app, krom2tim, libgpu, libetc) and pops-bios-cc211 (libcd, libsnd, libspu).

PSP2_TOOLCHAINS ?= ../../../../../../toolchains/install
ASSETS_DIR      ?= $(PSP2_FW_DIR)/3.65/payload/pops_01g_bios
TOOLS_DIR       ?= ../../../../../../tools
NTSC_DIR        := ../shell_ntsc

GCC272  := $(PSP2_TOOLCHAINS)/pops-bios-gcc-2.7.2/bin/pops-gcc272
CC211   := $(PSP2_TOOLCHAINS)/pops-bios-cc211/bin/cc211
AS      := $(PSP2_TOOLCHAINS)/pops-bios-binutils/bin/mipsel-unknown-elf-as
LD      := $(PSP2_TOOLCHAINS)/pops-bios-binutils/bin/mipsel-unknown-elf-ld
OBJCOPY := $(PSP2_TOOLCHAINS)/pops-bios-binutils/bin/mipsel-unknown-elf-objcopy

CFLAGS_272 := -O2 -G 0 -mcpu=r3000 -I. -I$(NTSC_DIR)
CFLAGS_211 := -EL -O2 -G 0 -I. -I$(NTSC_DIR)
ASFLAGS    := -EL -G 0 -march=r3000 -I$(ASSETS_DIR)

OUT_DIR ?= build

OBJS := \
	$(OUT_DIR)/pal_main.o \
	$(OUT_DIR)/pal_3d.o \
	$(OUT_DIR)/pal_cd.o \
	$(OUT_DIR)/pal_snd.o \
	$(OUT_DIR)/pal_license.o \
	$(OUT_DIR)/krom2tim.o \
	$(OUT_DIR)/cd_low.o \
	$(OUT_DIR)/snd_vm.o \
	$(OUT_DIR)/snd_mvol.o \
	$(OUT_DIR)/snd_vol.o \
	$(OUT_DIR)/snd_attr.o \
	$(OUT_DIR)/spu_init.o \
	$(OUT_DIR)/spu_core.o \
	$(OUT_DIR)/spu_reverb.o \
	$(OUT_DIR)/spu_trans.o \
	$(OUT_DIR)/spu_malloc.o \
	$(OUT_DIR)/libgte_a.o \
	$(OUT_DIR)/gte_fog.o \
	$(OUT_DIR)/libgte_b.o \
	$(OUT_DIR)/gpu_sys.o \
	$(OUT_DIR)/gpu_ext.o \
	$(OUT_DIR)/gpu_tim.o \
	$(OUT_DIR)/gpu_prim.o \
	$(OUT_DIR)/gpu_ascii.o \
	$(OUT_DIR)/gpu_sjis.o \
	$(OUT_DIR)/etc_intr.o \
	$(OUT_DIR)/etc_vmode.o \
	$(OUT_DIR)/etc_vsync.o \
	$(OUT_DIR)/etc_intr_vb.o \
	$(OUT_DIR)/etc_intr_dma.o \
	$(OUT_DIR)/pal_libapi.o \
	$(OUT_DIR)/pal_assets.o

.PHONY: all clean

all: $(OUT_DIR)/shell_pal.bin $(OUT_DIR)/psx_shell_pal.bin $(OUT_DIR)/pal_tail.bin

$(OUT_DIR):
	mkdir -p $(OUT_DIR)

# PAL Boot App (GCC 2.7.2)
$(OUT_DIR)/pal_%.o: pal_%.c pal_shell.h $(NTSC_DIR)/psx_shell.h | $(OUT_DIR)
	$(GCC272) $(CFLAGS_272) -c -o $@ $<

# Shared SDK sources compiled with GCC 2.7.2
$(OUT_DIR)/krom2tim.o: $(NTSC_DIR)/krom2tim.c $(NTSC_DIR)/psx_shell.h | $(OUT_DIR)
	$(GCC272) $(CFLAGS_272) -c -o $@ $<
$(OUT_DIR)/gte_fog.o: $(NTSC_DIR)/gte_fog.c $(NTSC_DIR)/psx_shell.h | $(OUT_DIR)
	$(GCC272) $(CFLAGS_272) -c -o $@ $<
$(OUT_DIR)/gpu_%.o: $(NTSC_DIR)/gpu_%.c $(NTSC_DIR)/psx_shell.h | $(OUT_DIR)
	$(GCC272) $(CFLAGS_272) -c -o $@ $<
$(OUT_DIR)/etc_%.o: $(NTSC_DIR)/etc_%.c $(NTSC_DIR)/psx_shell.h | $(OUT_DIR)
	$(GCC272) $(CFLAGS_272) -c -o $@ $<

# Shared SDK sources compiled with MIPS cc2.11 -> ECOFF-to-ELF
$(OUT_DIR)/cd_low.o: $(NTSC_DIR)/cd_low.c $(NTSC_DIR)/psx_shell.h | $(OUT_DIR)
	$(CC211) $(CFLAGS_211) -c -o $(OUT_DIR)/cd_low.ecoff $<
	python3 $(TOOLS_DIR)/ecoff2elf.py $(OUT_DIR)/cd_low.ecoff $@
$(OUT_DIR)/snd_%.o: $(NTSC_DIR)/snd_%.c $(NTSC_DIR)/psx_shell.h | $(OUT_DIR)
	$(CC211) $(CFLAGS_211) -c -o $(OUT_DIR)/snd_$*.ecoff $<
	python3 $(TOOLS_DIR)/ecoff2elf.py $(OUT_DIR)/snd_$*.ecoff $@
$(OUT_DIR)/spu_%.o: $(NTSC_DIR)/spu_%.c $(NTSC_DIR)/psx_shell.h | $(OUT_DIR)
	$(CC211) $(CFLAGS_211) -c -o $(OUT_DIR)/spu_$*.ecoff $<
	python3 $(TOOLS_DIR)/ecoff2elf.py $(OUT_DIR)/spu_$*.ecoff $@

# Assembly sources
$(OUT_DIR)/libgte_%.o: $(NTSC_DIR)/libgte_%.S | $(OUT_DIR)
	$(AS) $(ASFLAGS) -o $@ $<
$(OUT_DIR)/pal_%.o: pal_%.S | $(OUT_DIR)
	$(AS) $(ASFLAGS) -o $@ $<

$(OUT_DIR)/shell_pal.elf: $(OBJS) shell_pal.ld
	$(LD) -EL -G 0 -L$(OUT_DIR) -T shell_pal.ld -o $@ $(OBJS)

$(OUT_DIR)/shell_pal.bin: $(OUT_DIR)/shell_pal.elf
	$(OBJCOPY) -O binary $< $@

# Overlay split: first 0x16120 (90400) bytes -> PAL overlay, remainder -> shared ROM tail
$(OUT_DIR)/psx_shell_pal.bin: $(OUT_DIR)/shell_pal.bin
	dd if=$< of=$@ bs=1 count=90400 status=none

$(OUT_DIR)/pal_tail.bin: $(OUT_DIR)/shell_pal.bin
	dd if=$< of=$@ bs=1 skip=90400 status=none

clean:
	rm -rf $(OUT_DIR)
