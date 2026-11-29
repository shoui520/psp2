# Build PlayStation 1 System ROM Kernel RAM (0x00000500..0x00007460)
# Compiled with Sony NEWS-OS 4.2.1R MIPS RISCompiler cc2.11 (-EL -O2 -G 0)
# and assembled/linked with patched pops-bios binutils.

ROOT_DIR        ?= ../../../../../..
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

# Exact link order matching ROM 0x10000..0x16F60 (VMA 0x00000500..0x00007460)
OBJS := \
	$(BUILD_DIR)/vectors.o \
	$(BUILD_DIR)/excp.o \
	$(BUILD_DIR)/kheap.o \
	$(BUILD_DIR)/kernel.o \
	$(BUILD_DIR)/io_fs.o \
	$(BUILD_DIR)/dcb_table.o \
	$(BUILD_DIR)/stdio.o \
	$(BUILD_DIR)/vblank_wait.o \
	$(BUILD_DIR)/pad_card.o \
	$(BUILD_DIR)/card_fast_irq.o \
	$(BUILD_DIR)/krom.o \
	$(BUILD_DIR)/ctype.o \
	$(BUILD_DIR)/syscalls.o

.PHONY: all clean

all: $(BUILD_DIR)/kernel_ram.bin

$(BUILD_DIR):
	mkdir -p $@

$(BUILD_DIR)/%.o: %.S | $(BUILD_DIR)
	$(AS) $(AS_FLAGS) -o $@ $<

$(BUILD_DIR)/%.o: %.c | $(BUILD_DIR)
	$(CC211) $(CC211_FLAGS) -c -o $(BUILD_DIR)/$*.ecoff $<
	python3 $(ECOFF2ELF) $(BUILD_DIR)/$*.ecoff $@

$(BUILD_DIR)/kernel_ram.elf: $(OBJS) kernel_ram.ld
	$(LD) -EL -G 0 -T kernel_ram.ld -Map=$(BUILD_DIR)/kernel_ram.map -o $@ $(OBJS)

$(BUILD_DIR)/kernel_ram.bin: $(BUILD_DIR)/kernel_ram.elf
	$(OBJCOPY) -O binary $< $@

clean:
	rm -rf $(BUILD_DIR)
