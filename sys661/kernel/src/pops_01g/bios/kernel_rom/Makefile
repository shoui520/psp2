# Build PlayStation 1 System ROM Kernel ROM (0xBFC00000..0xBFC0E630)
# Compiled with Sony NEWS-OS 4.2.1R MIPS RISCompiler cc2.11 (-EL -O2 -G 0)
# and assembled/linked with patched pops-bios binutils.

ROOT_DIR     ?= ../../../../../..
PSP2_TOOLCHAINS ?= $(ROOT_DIR)/toolchains/install

CC211        ?= $(PSP2_TOOLCHAINS)/pops-bios-cc211/bin/cc211
BINUTILS_DIR ?= $(PSP2_TOOLCHAINS)/pops-bios-binutils/bin
AS           := $(BINUTILS_DIR)/mipsel-unknown-elf-as
LD           := $(BINUTILS_DIR)/mipsel-unknown-elf-ld
OBJCOPY      := $(BINUTILS_DIR)/mipsel-unknown-elf-objcopy
ECOFF2ELF    := $(ROOT_DIR)/tools/ecoff2elf.py

CC211_FLAGS  := -EL -O2 -G 0
AS_FLAGS     := -EL -march=r3000 -mips1 -G 0

BUILD_DIR    ?= build

# Exact link order matching 0xBFC00000..0xBFC0E630
OBJS := \
	$(BUILD_DIR)/boot.o \
	$(BUILD_DIR)/colorbar.o \
	$(BUILD_DIR)/sysconf.o \
	$(BUILD_DIR)/doprnt.o \
	$(BUILD_DIR)/printf.o \
	$(BUILD_DIR)/cache.o \
	$(BUILD_DIR)/post.o \
	$(BUILD_DIR)/bcopy.o \
	$(BUILD_DIR)/malloc.o \
	$(BUILD_DIR)/rand.o \
	$(BUILD_DIR)/setjmp.o \
	$(BUILD_DIR)/strtol.o \
	$(BUILD_DIR)/memory.o \
	$(BUILD_DIR)/search.o \
	$(BUILD_DIR)/ctype.o \
	$(BUILD_DIR)/qsort.o \
	$(BUILD_DIR)/string.o \
	$(BUILD_DIR)/vblank.o \
	$(BUILD_DIR)/cop0.o \
	$(BUILD_DIR)/wbflush.o \
	$(BUILD_DIR)/exec.o \
	$(BUILD_DIR)/exec_asm.o \
	$(BUILD_DIR)/gpu.o \
	$(BUILD_DIR)/vectors.o \
	$(BUILD_DIR)/kconfig.o \
	$(BUILD_DIR)/cd_low.o \
	$(BUILD_DIR)/bootstrap.o \
	$(BUILD_DIR)/cd_fs.o \
	$(BUILD_DIR)/nullcon.o \
	$(BUILD_DIR)/dipsw.o \
	$(BUILD_DIR)/bu_fs.o \
	$(BUILD_DIR)/pad_test.o \
	$(BUILD_DIR)/reset_io.o \
	$(BUILD_DIR)/duart_tty.o \
	$(BUILD_DIR)/sysinfo.o \
	$(BUILD_DIR)/exec_cd.o \
	$(BUILD_DIR)/clear_ram.o \
	$(BUILD_DIR)/syscalls.o

.PHONY: all clean

all: $(BUILD_DIR)/kernel_rom.bin

$(BUILD_DIR):
	mkdir -p $@

$(BUILD_DIR)/%.o: %.S | $(BUILD_DIR)
	$(AS) $(AS_FLAGS) -o $@ $<

$(BUILD_DIR)/%.o: %.c | $(BUILD_DIR)
	$(CC211) $(CC211_FLAGS) -c -o $(BUILD_DIR)/$*.ecoff $<
	python3 $(ECOFF2ELF) $(BUILD_DIR)/$*.ecoff $@

$(BUILD_DIR)/kernel_rom.elf: $(OBJS) kernel_rom.ld
	$(LD) -EL -G 0 -T kernel_rom.ld -Map=$(BUILD_DIR)/kernel_rom.map -o $@ $(OBJS)

$(BUILD_DIR)/kernel_rom.bin: $(BUILD_DIR)/kernel_rom.elf
	$(OBJCOPY) -O binary $< $@

clean:
	rm -rf $(BUILD_DIR)
