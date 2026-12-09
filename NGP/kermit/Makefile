# Self-contained top-level Makefile for NGP/kermit/
# Builds factory applications (factTest for SDK 4.00/3.65, battCheck for SDK 3.65,
# commitmentReport for SDK 3.30, manu_updater_peri1 for FW 2.00,
# manu_updater_peri2 for FW 2.60, and manu_updater_w_proc_id for FW 2.60) and
# kernel modules (SceDiagBridge, SceSblFirstImageWriter for FW 2.60,
# SceCompatDiagTest + psp2config + ePSP MIPS light.prx for FW 1.00, and 3.65
# reset image deci4p_testp/stestp + all 21 scePd* modules) with zero dependency
# on sys/ or vsh/.

FW ?= 4.00

DECI4P_TEST_365_DIRS := \
	src/kernel/deci4p/testp \
	src/kernel/deci4p/stestp

SCEPD_365_DIRS := \
	src/kernel/pd/scePdAudio \
	src/kernel/pd/scePdCamera \
	src/kernel/pd/scePdCtrl \
	src/kernel/pd/scePdDisplay \
	src/kernel/pd/scePdDisplayLcd \
	src/kernel/pd/scePdDisplayOled \
	src/kernel/pd/scePdDs3UsbOnly \
	src/kernel/pd/scePdEther \
	src/kernel/pd/scePdHdmi \
	src/kernel/pd/scePdIdStorage \
	src/kernel/pd/scePdLed \
	src/kernel/pd/scePdMotion \
	src/kernel/pd/scePdMsif \
	src/kernel/pd/scePdPower \
	src/kernel/pd/scePdSdif \
	src/kernel/pd/scePdSyscon \
	src/kernel/pd/scePdTouch \
	src/kernel/pd/scePdUart \
	src/kernel/pd/scePdUdcdEval \
	src/kernel/pd/scePdUdcdMotion \
	src/kernel/pd/scePdWlanBtLab

.PHONY: all all-fw shaders factTest factTest_400 factTest_365 battCheck commitmentReport \
        manu_updater_peri1 manu_updater_peri2 manu_updater_w_proc_id \
        SceDiagBridge SceSblFirstImageWriter SceCompatDiagTest \
        deci4p_test_365 scePd_365 clean

all: factTest battCheck commitmentReport manu_updater_peri1 manu_updater_peri2 manu_updater_w_proc_id \
     SceDiagBridge SceSblFirstImageWriter SceCompatDiagTest \
     deci4p_test_365 scePd_365

all-fw: factTest_400 factTest_365 battCheck commitmentReport manu_updater_peri1 manu_updater_peri2 manu_updater_w_proc_id \
        SceDiagBridge SceSblFirstImageWriter SceCompatDiagTest \
        deci4p_test_365 scePd_365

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

commitmentReport:
	$(MAKE) -C src/application/commitmentReport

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

deci4p_test_365:
	@for d in $(DECI4P_TEST_365_DIRS); do \
		$(MAKE) -C $$d || exit 1; \
	done

scePd_365:
	@for d in $(SCEPD_365_DIRS); do \
		$(MAKE) -C $$d || exit 1; \
	done

clean:
	$(MAKE) -C src/application/factTest FW=4.00 clean
	$(MAKE) -C src/application/factTest FW=3.65 clean
	$(MAKE) -C src/application/battCheck clean
	$(MAKE) -C src/application/commitmentReport clean
	$(MAKE) -C src/application/manufacturing_updater VARIANT=peri1 clean
	$(MAKE) -C src/application/manufacturing_updater VARIANT=peri2 clean
	$(MAKE) -C src/application/manufacturing_updater VARIANT=w_proc_id clean
	$(MAKE) -C src/kernel/diagbridge clean
	$(MAKE) -C src/kernel/first_image_writer clean
	$(MAKE) -C src/kernel/compat_diag clean
	@for d in $(DECI4P_TEST_365_DIRS) $(SCEPD_365_DIRS); do \
		$(MAKE) -C $$d clean || exit 1; \
	done
