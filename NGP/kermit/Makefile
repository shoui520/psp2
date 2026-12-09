# Self-contained top-level Makefile for NGP/kermit/
# Builds factTest (including psp2cgc-compiled GXP shaders, libpd, and SCE PRX/SELF)
# for either SDK 4.000.000 (FW=4.00, default) or SDK 3.650.011 (FW=3.65)
# with zero dependency on sys/ or vsh/.

FW ?= 4.00

.PHONY: all all-fw shaders factTest factTest_400 factTest_365 clean

all: factTest

all-fw: factTest_400 factTest_365

shaders:
	$(MAKE) -C src/application/factTest FW=$(FW) shaders

factTest:
	$(MAKE) -C src/application/factTest FW=$(FW)

factTest_400:
	$(MAKE) -C src/application/factTest FW=4.00

factTest_365:
	$(MAKE) -C src/application/factTest FW=3.65

clean:
	$(MAKE) -C src/application/factTest FW=4.00 clean
	$(MAKE) -C src/application/factTest FW=3.65 clean
