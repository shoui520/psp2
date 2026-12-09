# Self-contained top-level Makefile for NGP/kermit/
# Builds factory applications (factTest for SDK 4.00/3.65, battCheck for SDK 3.65,
# and manu_updater_peri1 for FW 2.00) with zero dependency on sys/ or vsh/.

FW ?= 4.00

.PHONY: all all-fw shaders factTest factTest_400 factTest_365 battCheck manu_updater_peri1 clean

all: factTest battCheck manu_updater_peri1

all-fw: factTest_400 factTest_365 battCheck manu_updater_peri1

shaders:
	$(MAKE) -C src/application/factTest FW=$(FW) shaders

factTest:
	$(MAKE) -C src/application/factTest FW=$(FW)

factTest_400:
	$(MAKE) -C src/application/factTest FW=4.00

factTest_365:
	$(MAKE) -C src/application/factTest FW=3.65

battCheck:
	$(MAKE) -C src/application/battCheck

manu_updater_peri1:
	$(MAKE) -C src/application/manufacturing_updater

clean:
	$(MAKE) -C src/application/factTest FW=4.00 clean
	$(MAKE) -C src/application/factTest FW=3.65 clean
	$(MAKE) -C src/application/battCheck clean
	$(MAKE) -C src/application/manufacturing_updater clean
