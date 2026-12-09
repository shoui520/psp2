# Self-contained Allegrex MIPS PRX Makefile for SceCompatDiagTest's embedded
# ePSP 3D Dolphin lighting test (module "light" v1.1 / DATA.PSP).
# Compiles clean C via pspdev psp-gcc + psp-prxgen through tools/host.py.

ROOT             := ../../../../../../..
KERMIT           := ../../../../..
O                ?= $(KERMIT)/build/SceCompatDiagTest/psp

PYTHON           := python3
HOST_LINUX       := $(PYTHON) $(ROOT)/tools/host.py linux --
PSP2_TOOLCHAINS  ?= $(ROOT)/toolchains/install
PSPDEV           ?= $(PSP2_TOOLCHAINS)/pspdev-v20261001
PSPSDK           := $(PSPDEV)/psp/sdk

PSP_CC           := $(HOST_LINUX) $(PSPDEV)/bin/psp-gcc
PSP_PRXGEN       := $(HOST_LINUX) $(PSPDEV)/bin/psp-prxgen

TARGET           := light

INCLUDES         := -I../include -I. -I$(PSPSDK)/include
CFLAGS           := -O2 -G0 -Wall -Wextra -Wno-unused-parameter \
                    -D_PSP_FW_VERSION=660 $(INCLUDES)
LDFLAGS          := -L$(PSPDEV)/psp/lib -L$(PSPSDK)/lib \
                    -specs=$(PSPSDK)/lib/prxspecs \
                    -Wl,-q,-T$(PSPSDK)/lib/linkfile.prx
LIBS             := -lpspgum -lpspgu -lm -lpspctrl -lpspdisplay -lpspge \
                    -lpspdebug -lpspuser -lc

SRCS := \
	main.c \
	direction.c \
	point.c \
	spot.c \
	dolphin_s.c \
	shell_s.c \
	dolphin_p.c \
	shell_p.c \
	texture.c \
	gu_dbgprint.c

OBJS := $(patsubst %.c,$(O)/%.o,$(SRCS))

.PHONY: all clean

all: $(O)/$(TARGET).prx

$(O)/%.o: %.c main.h
	@mkdir -p $(dir $@)
	$(PSP_CC) $(CFLAGS) -c $< -o $@

$(O)/$(TARGET).elf: $(OBJS)
	$(PSP_CC) $(OBJS) $(LDFLAGS) $(LIBS) -o $@

$(O)/$(TARGET).prx: $(O)/$(TARGET).elf
	$(PSP_PRXGEN) $< $@

clean:
	rm -rf $(O)
