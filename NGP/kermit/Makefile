# Self-contained top-level Makefile for NGP/kermit/
# Builds factory applications (factTest for SDK 4.00/3.65, battCheck for SDK 3.65,
# manu_updater_peri1 for FW 2.00, manu_updater_peri2 for FW 2.60, and
# manu_updater_w_proc_id for FW 2.60) and kernel modules (SceDiagBridge,
# SceSblFirstImageWriter for FW 2.60, and SceCompatDiagTest + psp2config +
# ePSP MIPS light.prx for FW 1.00) with zero dependency on sys/ or vsh/.

FW ?= 4.00

.PHONY: all all-fw shaders factTest factTest_400 factTest_365 battCheck \
        manu_updater_peri1 manu_updater_peri2 manu_updater_w_proc_id \
        SceDiagBridge SceSblFirstImageWriter SceCompatDiagTest clean

all: factTest battCheck manu_updater_peri1 manu_updater_peri2 manu_updater_w_proc_id \
     SceDiagBridge SceSblFirstImageWriter SceCompatDiagTest

all-fw: factTest_400 factTest_365 battCheck manu_updater_peri1 manu_updater_peri2 manu_updater_w_proc_id \
        SceDiagBridge SceSblFirstImageWriter SceCompatDiagTest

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
	$(MAKE) -C src/application/manufacturing_updater VARIANT=peri1

manu_updater_peri2:
	$(MAKE) -C src/application/manufacturing_updater VARIANT=peri2

manu_updater_w_proc_id:
	$(MAKE) -C src/application/manufacturing_updater VARIANT=w_proc_id

SceDiagBridge:
	$(MAKE) -C src/kernel/diagbridge

SceSblFirstImageWriter:
	$(MAKE) -C src/kernel/first_image_writer

SceCompatDiagTest:
	$(MAKE) -C src/kernel/compat_diag

clean:
	$(MAKE) -C src/application/factTest FW=4.00 clean
	$(MAKE) -C src/application/factTest FW=3.65 clean
	$(MAKE) -C src/application/battCheck clean
	$(MAKE) -C src/application/manufacturing_updater VARIANT=peri1 clean
	$(MAKE) -C src/application/manufacturing_updater VARIANT=peri2 clean
	$(MAKE) -C src/application/manufacturing_updater VARIANT=w_proc_id clean
	$(MAKE) -C src/kernel/diagbridge clean
	$(MAKE) -C src/kernel/first_image_writer clean
	$(MAKE) -C src/kernel/compat_diag clean
