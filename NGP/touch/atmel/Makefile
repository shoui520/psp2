# Build system for Atmel maXTouch peri2 configurations and .enc frame validator

HOST_CC     ?= cc
HOST_CFLAGS := -O2 -std=gnu99 -Wall -Wextra -Werror -I include

BUILD_DIR   := build
CFG_OUT_DIR := $(BUILD_DIR)/cfg_0x11

MKCFG_BIN   := $(BUILD_DIR)/mkcfg
ENCINFO_BIN := $(BUILD_DIR)/encinfo

CFG_SRCS := \
	cfg/cfg_800a.c \
	cfg/cfg_8227.c \
	cfg/cfg_822b.c \
	cfg/cfg_8234.c \
	cfg/cfg_823a.c

.PHONY: all clean verify

all: $(MKCFG_BIN) $(ENCINFO_BIN)
	@mkdir -p $(CFG_OUT_DIR)
	./$(MKCFG_BIN) $(CFG_OUT_DIR)

$(MKCFG_BIN): tools/mkcfg.c $(CFG_SRCS) include/maxtouch_cfg.h include/cfg_tables.h
	@mkdir -p $(BUILD_DIR)
	$(HOST_CC) $(HOST_CFLAGS) tools/mkcfg.c $(CFG_SRCS) -o $@

$(ENCINFO_BIN): tools/encinfo.c include/maxtouch_cfg.h
	@mkdir -p $(BUILD_DIR)
	$(HOST_CC) $(HOST_CFLAGS) tools/encinfo.c -o $@

verify: all
	@python3 -c 'import glob, os; files = sorted(glob.glob("$(CFG_OUT_DIR)/*.bin")); assert len(files) == 12; assert all(os.path.getsize(f) > 0 and os.path.getsize(f) % 3 == 0 for f in files); print("atmel: verified %d config streams in $(CFG_OUT_DIR)" % len(files))'

clean:
	rm -rf $(BUILD_DIR)
