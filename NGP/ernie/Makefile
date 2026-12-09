# Ernie: the PS Vita's system controller (syscon), an NEC 78K0R (the IRT boards) or a
# Renesas RL78 microcontroller.
# Two programs share its flash:
#   app/      boot cluster 0 (vectors at 0x0000, config block "ConfZZ" at 0x800) and the
#             code 0xc000-0x353ff: the firmware version that updates replace
#   updater/  boot cluster 1 (vectors at 0x1000), code to 0xbfff and 0x35400-0x3ffff: the resident
#             updater ("Ernie Downloader"), never rewritten by an update
#
#   make HW=<hardware ID> FW=<version> [PROGRAM=app|updater]
#     e.g. make HW=0x00415000 FW=0x01000306 PROGRAM=updater   (DEM-3000L, logging build)
# targets.list lists every board/version with an update patch; hw/<id>.mk describes the
# boards. Originals: ${PSP2_FW_DIR}/ernie/<hw>/<version>/ (dump.bin, patch.bin).
#
# Compiler: Renesas CA78K0R (cc78k0r, ra78k0r) for the 78K0R boards, through
# tools/ca78k0r.py, which places every segment itself (the free edition's linker stops
# at 64 KiB); CHIP, the device option, comes from hw/<id>.mk. Windows programs, run like
# psp2snc.exe (tools/host.py). tools/lk78k0r.py links a program by its link file
# (<program>/<program>.lk) into Intel HEX and a map, in $(O) (default build/<hw>/<version>/).
# Both programs build (PROGRAM=app, PROGRAM=updater), and the configuration package alone
# (PROGRAM=config: ConfZZ, an update's type 0x14 segment).

HW ?= 0x00415000
FW ?= 0x01000306
PROGRAM ?= app

include hw/$(HW).mk
# the board whose code it runs (hw/<id>.mk sets BOARD, or BOARD_<version> for one version, where
# it is another board's)
BOARD ?= $(or $(BOARD_$(FW)),$(HW))
# the board whose kernel it runs (hw/<id>.mk sets KERNEL where it is not the code's board's)
KERNEL ?= $(BOARD)

CFLAGS := -DERNIE_HW=$(HW) -DERNIE_BOARD=$(BOARD) -DERNIE_KERNEL=$(KERNEL) -DERNIE_FW=$(FW) -Iinclude
# the updater's build: the headers' declarations of what it has in a form of its own
ifeq ($(PROGRAM),updater)
CFLAGS += -DERNIE_UPDATER
endif
# the configuration package's build: its defaults where they are the application's own
ifeq ($(PROGRAM),config)
CFLAGS += -DERNIE_CONFIG
endif
# cc78k0r's options beside the chip: the large model (-ml: Sony passes pointers to locals as
# far pointers) and -qx2, its standard optimization. Sony's void functions mostly end in an
# explicit return, which keeps the last call a call (only a call the function falls off
# after becomes a branch)
CAFLAGS := -qx2 -ml

PYTHON ?= python3
O ?= build/$(HW)/$(FW)
# the link file: hw/<id>.mk's LINKFILE_<program> for a board linked its own way, else the program's
LINKFILE := $(or $(LINKFILE_$(PROGRAM)),$(PROGRAM)/$(PROGRAM).lk)

all: $(O)/$(PROGRAM).hex

# relinked every time: the link compiles every object itself and keeps no dependencies
$(O)/$(PROGRAM).hex: FORCE
	@mkdir -p $(O)/$(PROGRAM)
	$(PYTHON) ../../tools/lk78k0r.py $(LINKFILE) -c $(CHIP) -o $@ --map $(O)/$(PROGRAM).map \
		--work $(O)/$(PROGRAM) $(CFLAGS) --flags "$(CAFLAGS)"

clean:
	rm -rf $(O)/$(PROGRAM) $(O)/$(PROGRAM).hex $(O)/$(PROGRAM).map

FORCE:
.PHONY: all clean FORCE
