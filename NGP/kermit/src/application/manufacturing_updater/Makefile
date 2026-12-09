# Self-contained Makefile for NGP/kermit/src/application/manufacturing_updater (manu_updater_peri1, FW 2.000.081).
# Zero dependency on sys/ or vsh/. Compiles all C/C++ in Thumb-2 mode (matching Sony's
# manu_updater_peri1.elf) via tools/gcc48.sh, generates 0x34-format SCE import/export tables
# via tools/mkprx.py, and links manu_updater_peri1.velf.

ROOT     := ../../../../..
KERMIT   := ../../..
O        ?= $(KERMIT)/build/manu_updater_peri1

MODULE_NID := 0x5c2ebd59

PYTHON   := python3
GCC48    := $(ROOT)/tools/gcc48.sh
MKPRX    := $(PYTHON) $(ROOT)/tools/mkprx.py

include $(KERMIT)/stubs/manu_updater_peri1_imports.mk

SDK200   := $(KERMIT)/sdk/2.00

INCLUDES     := -I$(SDK200)/include -I$(KERMIT)/include -I$(SDK200)/lib/updater_core -I$(SDK200)/lib/fs_util -I.
TARGET       := -mcpu=cortex-a9 -mthumb -mfloat-abi=softfp -mfpu=neon -fno-short-enums \
                -fno-section-anchors -fno-optimize-sibling-calls -funwind-tables \
                -fstack-protector -MMD -MP
CFLAGS       := $(TARGET) -O2 -ffreestanding -fno-builtin -std=gnu99 -Wall \
                -Wno-unused-function -Wno-unused-variable -Wno-format $(INCLUDES)
CXXFLAGS     := $(TARGET) -O2 -ffreestanding -fno-builtin -fno-exceptions -fno-rtti \
                -fno-threadsafe-statics -fno-use-cxa-atexit -Wall \
                -Wno-unused-function -Wno-unused-variable -Wno-format $(INCLUDES)
ASFLAGS      := -mcpu=cortex-a9 -marm -mfloat-abi=softfp -mfpu=neon -I$(O)

# Exact Sony link order from manu_updater_peri1.elf:
#   zlib -> manufacturing_updater -> sbl_libc_stub -> updater_core -> fs_util -> sbl_us_wrapper -> dbgfont -> stubs
ZLIB_OBJS := \
	$(O)/sdk200/zlib/sce_zlib.c.o

APP_OBJS := \
	$(O)/app/main.c.o \
	$(O)/app/format.c.o \
	$(O)/app/update.c.o \
	$(O)/app/display.c.o

LIBC_STUB_OBJS := \
	$(O)/sdk200/sbl_libc_stub/sbl_libc_stub.c.o

UPDATER_CORE_OBJS := \
	$(O)/sdk200/updater_core/updater_core.cpp.o \
	$(O)/sdk200/updater_core/update_manager.cpp.o \
	$(O)/sdk200/updater_core/pointer_list.cpp.o \
	$(O)/sdk200/updater_core/producer_consumer_channel.cpp.o \
	$(O)/sdk200/updater_core/parallel_operation_base.cpp.o \
	$(O)/sdk200/updater_core/spkg_group_base.cpp.o \
	$(O)/sdk200/updater_core/spkg_group_fs.cpp.o \
	$(O)/sdk200/updater_core/spkg_group_direct.cpp.o \
	$(O)/sdk200/updater_core/tar_archive.cpp.o \
	$(O)/sdk200/updater_core/memory_fs.cpp.o

FS_UTIL_OBJS := \
	$(O)/sdk200/fs_util/fs_util.c.o \
	$(O)/sdk200/fs_util/exfat_upcase.c.o \
	$(O)/sdk200/fs_util/mbr.c.o

SBL_WRAPPER_OBJS := \
	$(O)/sdk200/updater_core/sbl_us_wrapper.c.o

AEABI_OBJS := \
	$(O)/lib/crt0/aeabi.c.o \
	$(O)/lib/crt0/aeabi_divmod.S.o

DBGFONT_OBJS := \
	$(O)/lib/dbgfont/dbgfont.c.o

STUB_OBJ := $(O)/scetables.S.o

ALL_OBJS := $(AEABI_OBJS) $(ZLIB_OBJS) $(APP_OBJS) $(LIBC_STUB_OBJS) $(UPDATER_CORE_OBJS) \
            $(FS_UTIL_OBJS) $(SBL_WRAPPER_OBJS) $(DBGFONT_OBJS) $(STUB_OBJ)

.PHONY: all clean

all: $(O)/manu_updater_peri1.velf

$(O)/scetables.S: exports.yml $(KERMIT)/stubs/manu_updater_peri1_nids.yml $(KERMIT)/stubs/manu_updater_peri1_imports.mk
	@mkdir -p $(dir $@)
	$(MKPRX) tables -o $@ \
		--exports exports.yml \
		--nids $(KERMIT)/stubs/manu_updater_peri1_nids.yml \
		--nid $(MODULE_NID) \
		--import-format 0x34 \
		--nid0 0x70fba1e7:sceProcessParam \
		--nid0-var-order 0x6c2224ba 0x70fba1e7 \
		--import $(MANU_UPDATER_PERI1_IMPORTS) \
		--import-nids $(MANU_UPDATER_PERI1_IMPORT_NIDS)

$(STUB_OBJ): $(O)/scetables.S
	$(GCC48) $(ASFLAGS) -c $< -o $@

$(O)/app/%.c.o: %.c
	@mkdir -p $(dir $@)
	$(GCC48) $(CFLAGS) -c $< -o $@

$(O)/sdk200/%.c.o: $(SDK200)/lib/%.c
	@mkdir -p $(dir $@)
	$(GCC48) $(CFLAGS) -c $< -o $@

$(O)/sdk200/%.cpp.o: $(SDK200)/lib/%.cpp
	@mkdir -p $(dir $@)
	GCC48_DRIVER=g++ $(GCC48) $(CXXFLAGS) -c $< -o $@

$(O)/lib/%.c.o: ../../lib/%.c
	@mkdir -p $(dir $@)
	$(GCC48) $(CFLAGS) -c $< -o $@

$(O)/lib/%.S.o: ../../lib/%.S
	@mkdir -p $(dir $@)
	$(GCC48) $(ASFLAGS) -c $< -o $@

$(O)/manu_updater_peri1.elf: $(ALL_OBJS) manu_updater_peri1.ld
	$(GCC48) -nostdlib -Wl,-q,-T,manu_updater_peri1.ld -o $@ $(ALL_OBJS)

$(O)/manu_updater_peri1.velf: $(O)/manu_updater_peri1.elf exports.yml
	$(MKPRX) elf $< $@ --exports exports.yml

clean:
	rm -rf $(O)

-include $(patsubst %.o,%.d,$(ZLIB_OBJS) $(APP_OBJS) $(LIBC_STUB_OBJS) $(UPDATER_CORE_OBJS) $(FS_UTIL_OBJS) $(SBL_WRAPPER_OBJS) $(DBGFONT_OBJS))
