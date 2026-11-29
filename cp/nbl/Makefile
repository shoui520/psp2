#
# Makefile - NBL, the CP's boot loader (stage 2 of nbl.nui, NBL 5.0-GROVER_20100930)
#
#   make CROSS_COMPILE=<prefix> [O=<output folder>]
#
# Stage 2 runs at 0xc1f01000 (DRAM 0x31f01000, mapped by its start code). It is Sony's code
# on open-source libraries, each built from its pristine release:
#   zlib 1.1.4 (contrib/cp/zlib-1.1.4): adler32 and the decompressor
#
# Not linked yet: Sony's files are being written (objs builds what there is).
#

CROSS_COMPILE ?= arm-sony-linux-gnueabi-dev-
CC := $(CROSS_COMPILE)gcc
O ?= .
R := $(abspath $(CURDIR)/../..)

# the CP kernel's code generation
CFLAGS := -Os -fno-common -fno-strict-aliasing -fno-omit-frame-pointer -fno-optimize-sibling-calls \
	-mabi=aapcs-linux -mapcs -march=armv6k -mtune=arm1136j-s -marm -mno-sched-prolog \
	-mno-thumb-interwork -msoft-float -Wall
INCLUDES := -nostdinc -isystem $(shell $(CC) -print-file-name=include) -I$(CURDIR)/include

ZLIB := $(R)/contrib/cp/zlib-1.1.4
ZLIB_OBJS := adler32.o infblock.o infcodes.o inffast.o inflate.o inftrees.o infutil.o

OBJS := $(addprefix $(O)/zlib/,$(ZLIB_OBJS))

all: objs

objs: $(OBJS)

$(O)/zlib/%.o: $(ZLIB)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

clean:
	rm -f $(OBJS)

.PHONY: all objs clean
