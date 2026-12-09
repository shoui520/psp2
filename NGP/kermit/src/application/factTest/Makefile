# Self-contained Makefile for NGP/kermit/src/application/factTest
# Supports both SDK 4.000.000 (FW=4.00, default) and SDK 3.650.011 (FW=3.65).
# Zero dependency on sys/ or vsh/. Compiles C/C++ with tools/gcc48.sh (ARM mode),
# compiles all GXP shaders from .vp/.fp Cg sources via tools/cgc.py (psp2cgc.exe),
# generates SCE import/export tables via tools/mkprx.py, and links factTest.velf.

FW       ?= 4.00

ROOT     := ../../../../..
KERMIT   := ../../..
LIBPD    := ../../lib/libpd

ifeq ($(FW),3.65)
  FACTTEST_NID     := 0x85a4e3b5
  FACTTEST_SDK_VER := 0x03650011
  FW_DEFS          := -DKERMIT_FW_365=1 -DKERMIT_SDK_VERSION=0x03650011u
  O                ?= $(KERMIT)/build/factTest_365
else ifeq ($(FW),4.00)
  FACTTEST_NID     := 0x6d1af97f
  FACTTEST_SDK_VER := 0x04000000
  FW_DEFS          := -DKERMIT_FW_400=1 -DKERMIT_SDK_VERSION=0x04000000u
  O                ?= $(KERMIT)/build/factTest
else
  $(error Unsupported FW=$(FW); expected 4.00 or 3.65)
endif

PYTHON   := python3
GCC48    := $(ROOT)/tools/gcc48.sh
CGC      := $(PYTHON) $(ROOT)/tools/cgc.py
MKPRX    := $(PYTHON) $(ROOT)/tools/mkprx.py
HOST     := $(PYTHON) $(ROOT)/tools/host.py

include $(KERMIT)/stubs/factTest_imports.mk

INCLUDES := -I$(KERMIT)/include -I$(LIBPD) -I.
TARGET   := -mcpu=cortex-a9 -marm -mfloat-abi=softfp -mfpu=neon -fno-short-enums \
            -fno-section-anchors -fno-optimize-sibling-calls -MMD -MP
CFLAGS   := $(TARGET) -O2 -ffreestanding -fno-builtin -std=gnu99 -Wall -Wno-unused-function \
            -Wno-unused-variable -Wno-format $(FW_DEFS) $(INCLUDES)
CXXFLAGS := $(TARGET) -O2 -ffreestanding -fno-builtin -fno-exceptions -fno-rtti \
            -fno-threadsafe-statics -fno-use-cxa-atexit -Wall -Wno-unused-function \
            -Wno-unused-variable -Wno-format $(FW_DEFS) $(INCLUDES)
ASFLAGS  := -mcpu=cortex-a9 -marm -mfloat-abi=softfp -mfpu=neon -I$(O)

# 22 unique Cg shaders (covering all 30 embedded GXP slots in factTest_3.50_sdk400_base.elf)
FACTTEST_SHADERS := \
	shaders/clear_v.vp \
	shaders/clear_f.fp \
	shaders/clear_2d_v.vp \
	shaders/clear_black_f.fp \
	shaders/basic_v.vp \
	shaders/basic_wvp_v.vp \
	shaders/basic_f.fp \
	shaders/oriduru_v.vp \
	shaders/oriduru_f.fp \
	shaders/quad2d_v.vp \
	shaders/quad2d_f.fp

GPUTEST_SHADERS := \
	$(LIBPD)/gpuTest/shaders/albedo_0_f.fp \
	$(LIBPD)/gpuTest/shaders/albedo_0_rand_f.fp \
	$(LIBPD)/gpuTest/shaders/albedo_1_f.fp \
	$(LIBPD)/gpuTest/shaders/albedo_1_rand_f.fp \
	$(LIBPD)/gpuTest/shaders/albedo_2_rand_f.fp \
	$(LIBPD)/gpuTest/shaders/displace_0_v.vp \
	$(LIBPD)/gpuTest/shaders/displace_0_rand_v.vp \
	$(LIBPD)/gpuTest/shaders/displace_1_v.vp \
	$(LIBPD)/gpuTest/shaders/displace_1_rand_v.vp \
	$(LIBPD)/gpuTest/shaders/displace_2_v.vp \
	$(LIBPD)/gpuTest/shaders/displace_2_rand_v.vp

GXP_BINS := \
	$(patsubst shaders/%,$(O)/shaders/%.gxp,$(basename $(FACTTEST_SHADERS))) \
	$(patsubst $(LIBPD)/gpuTest/shaders/%,$(O)/shaders/%.gxp,$(basename $(GPUTEST_SHADERS)))

# Application C/C++ sources (Sony link order from factTest_3.50_sdk400_base.elf)
APP_SRCS := $(wildcard *.c *.cpp)
LIBPD_SRCS := $(wildcard $(LIBPD)/*.c $(LIBPD)/*.cpp \
                         $(LIBPD)/gpuTest/*.cpp \
                         $(LIBPD)/cameraImgTest/*.cpp \
                         $(LIBPD)/video/*.c \
                         $(LIBPD)/audio/*.c)
SUPPORT_SRCS := $(wildcard ../../lib/crt0/*.c ../../lib/crt0/*.cpp ../../lib/crt0/*.S \
                           ../../lib/dbgfont/*.c \
                           ../../lib/fs_util/*.c \
                           ../../lib/net/*.c \
                           ../../lib/usbd/*.c \
                           ../../lib/updater/*.c)

APP_OBJS     := $(patsubst %,$(O)/app/%.o,$(APP_SRCS))
LIBPD_OBJS   := $(patsubst $(LIBPD)/%,$(O)/libpd/%.o,$(LIBPD_SRCS))
SUPPORT_OBJS := $(patsubst ../../lib/%,$(O)/support/%.o,$(SUPPORT_SRCS))
STUB_OBJ     := $(O)/scetables.S.o
SHADER_OBJ   := $(O)/shaders_embed.S.o

ALL_OBJS   := $(APP_OBJS) $(LIBPD_OBJS) $(SUPPORT_OBJS) $(SHADER_OBJ) $(STUB_OBJ)

.PHONY: all shaders clean

all: $(O)/factTest.velf

shaders: $(GXP_BINS)

$(O)/shaders/%.gxp: shaders/%.vp
	@mkdir -p $(dir $@)
	$(CGC) $< $@

$(O)/shaders/%.gxp: shaders/%.fp
	@mkdir -p $(dir $@)
	$(CGC) $< $@

$(O)/shaders/%.gxp: $(LIBPD)/gpuTest/shaders/%.vp
	@mkdir -p $(dir $@)
	$(CGC) $< $@

$(O)/shaders/%.gxp: $(LIBPD)/gpuTest/shaders/%.fp
	@mkdir -p $(dir $@)
	$(CGC) $< $@

$(SHADER_OBJ): shaders/shaders_embed.S $(GXP_BINS)
	@mkdir -p $(dir $@)
	$(GCC48) $(ASFLAGS) -c $< -o $@

$(O)/scetables.S: exports.yml $(KERMIT)/stubs/factTest_nids.yml $(KERMIT)/stubs/factTest_imports.mk
	@mkdir -p $(dir $@)
	$(MKPRX) tables -o $@ \
		--exports exports.yml \
		--nids $(KERMIT)/stubs/factTest_nids.yml \
		--nid $(FACTTEST_NID) \
		--sdk-version $(FACTTEST_SDK_VER) \
		--import $(FACTTEST_IMPORTS) \
		--import-nids $(FACTTEST_IMPORT_NIDS)

$(STUB_OBJ): $(O)/scetables.S
	$(GCC48) $(ASFLAGS) -c $< -o $@

$(O)/app/%.c.o: %.c
	@mkdir -p $(dir $@)
	$(GCC48) $(CFLAGS) -c $< -o $@

$(O)/app/%.cpp.o: %.cpp
	@mkdir -p $(dir $@)
	GCC48_DRIVER=g++ $(GCC48) $(CXXFLAGS) -c $< -o $@

$(O)/libpd/%.c.o: $(LIBPD)/%.c
	@mkdir -p $(dir $@)
	$(GCC48) $(CFLAGS) -c $< -o $@

$(O)/libpd/%.cpp.o: $(LIBPD)/%.cpp
	@mkdir -p $(dir $@)
	GCC48_DRIVER=g++ $(GCC48) $(CXXFLAGS) -c $< -o $@

$(O)/support/%.c.o: ../../lib/%.c
	@mkdir -p $(dir $@)
	$(GCC48) $(CFLAGS) -c $< -o $@

$(O)/support/%.cpp.o: ../../lib/%.cpp
	@mkdir -p $(dir $@)
	GCC48_DRIVER=g++ $(GCC48) $(CXXFLAGS) -c $< -o $@

$(O)/support/%.S.o: ../../lib/%.S
	@mkdir -p $(dir $@)
	$(GCC48) $(ASFLAGS) -c $< -o $@

$(O)/factTest.elf: $(ALL_OBJS) factTest.ld
	$(GCC48) -nostdlib -Wl,-q,-T,factTest.ld -o $@ $(ALL_OBJS)

$(O)/factTest.velf: $(O)/factTest.elf exports.yml
	$(MKPRX) elf $< $@ --exports exports.yml

clean:
	rm -rf $(O)

-include $(APP_OBJS:.o=.d) $(LIBPD_OBJS:.o=.d) $(SUPPORT_OBJS:.o=.d)
