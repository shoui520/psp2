/*
 * SceSblFirstImageWriter embedded power subsystem: ScePowerFreq clock/voltage
 * rail initialization and ScePowerMain SGI 10 multi-core shutdown controller.
 */

#include "fiw_private.h"

static SceFiwPowerClockControl g_fiwPowerClock;
static volatile SceUInt32 g_fiwShutdownPhase;
static volatile SceUInt32 g_fiwShutdownAckMask;

/* ARM clock selector -> armVoltageTable index (from 0x81004e70) */
static const SceUInt8 g_fiwArmSelectorToVoltageIndex[16] = {
	0, 5, 0, 5, 5, 4, 3, 2, 1, 0, 2, 0, 4, 2, 1, 0
};

int fiwPowerWaitVblankStub(void)
{
	return 0;
}

static inline int fiwPowerLockClock(void)
{
	int ret;

	if (g_fiwPowerClock.lockBypass != 0)
		return 0;
	ret = sceKernelLockMutex(g_fiwPowerClock.mutex, 1, SCE_NULL);
	return (ret < 0) ? ret : 0;
}

static inline void fiwPowerUnlockClock(void)
{
	if (g_fiwPowerClock.lockBypass == 0)
		sceKernelUnlockMutex(g_fiwPowerClock.mutex, 1);
}

static inline int fiwPowerRaiseRailVoltage(int rail, SceUInt32 demand)
{
	int ret;

	if (demand >= g_fiwPowerClock.railVoltage[rail - 1])
		return 0;
	ret = sceSysconSetRailVoltage(rail, 138u - demand);
	if (ret < 0) {
		fiwPowerUnlockClock();
		return ret;
	}
	g_fiwPowerClock.railVoltage[rail - 1] = demand;
	return 0;
}

static inline void fiwPowerLowerRailVoltage(int rail, SceUInt32 demand)
{
	if (demand > g_fiwPowerClock.railVoltage[rail - 1] &&
	    sceSysconSetRailVoltage(rail, 138u - demand) >= 0) {
		g_fiwPowerClock.railVoltage[rail - 1] = demand;
	}
}

int fiwPowerSetBusRailClockRaw(SceUInt32 lane, int frequency,
				      SceUInt32 selector, SceUInt32 demand)
{
	SceUInt32 minimum;
	int ret;

	if (frequency < 0)
		return SCE_POWER_ERROR_INVALID_VALUE;
	ret = fiwPowerLockClock();
	if (ret < 0)
		return ret;
	ret = fiwPowerRaiseRailVoltage(1, demand);
	if (ret < 0)
		return ret;

	switch (lane) {
	case 0:
		scePervasiveBusClockSelect(selector);
		g_fiwPowerClock.frequencies.busClockFrequency = (SceUInt32)frequency;
		g_fiwPowerClock.frequencies.busSelector = selector;
		g_fiwPowerClock.voltageDemand[0] = demand;
		break;
	case 1:
		if (frequency != 0)
			scePervasiveDmac5ClockSelect(selector);
		else
			scePervasiveDmac5ClockDisable(5);
		g_fiwPowerClock.frequencies.dmac5ClockFrequency = (SceUInt32)frequency;
		g_fiwPowerClock.frequencies.dmac5Selector = selector;
		g_fiwPowerClock.voltageDemand[1] = demand;
		break;
	case 2:
		if (frequency != 0)
			scePervasiveCameraBusClockSelect(selector);
		else
			scePervasiveCameraBusClockSelect(1);
		g_fiwPowerClock.frequencies.cameraBusClockFrequency = (SceUInt32)frequency;
		g_fiwPowerClock.frequencies.cameraBusSelector = selector;
		g_fiwPowerClock.voltageDemand[2] = demand;
		break;
	case 3:
		scePervasiveSysClockSelect(selector);
		g_fiwPowerClock.frequencies.sysClockFrequency = (SceUInt32)frequency;
		g_fiwPowerClock.frequencies.sysSelector = selector;
		g_fiwPowerClock.voltageDemand[3] = demand;
		break;
	default:
		break;
	}

	minimum = demand;
	if (g_fiwPowerClock.voltageDemand[4] < minimum)
		minimum = g_fiwPowerClock.voltageDemand[4];
	if (g_fiwPowerClock.voltageDemand[0] < minimum)
		minimum = g_fiwPowerClock.voltageDemand[0];
	if (g_fiwPowerClock.voltageDemand[1] < minimum)
		minimum = g_fiwPowerClock.voltageDemand[1];
	if (g_fiwPowerClock.voltageDemand[2] < minimum)
		minimum = g_fiwPowerClock.voltageDemand[2];
	if (g_fiwPowerClock.voltageDemand[3] < minimum)
		minimum = g_fiwPowerClock.voltageDemand[3];

	fiwPowerLowerRailVoltage(1, minimum);
	fiwPowerUnlockClock();
	return 0;
}

int fiwPowerClockFini(void)
{
	sceKernelDeleteMutex(g_fiwPowerClock.mutex);
	return 0;
}

int fiwPowerSetArmClockFrequency(int frequency)
{
	SceUInt32 selector;
	SceUInt32 demand;
	int ret;

	if (frequency <= 0)
		return SCE_POWER_ERROR_INVALID_VALUE;
	if (frequency <= 41)
		selector = 1;
	else if (frequency <= 83)
		selector = 3;
	else if (frequency <= 111)
		selector = 4;
	else if (frequency <= 166)
		selector = 5;
	else if (frequency <= 222)
		selector = 6;
	else if (frequency < 334)
		selector = 7;
	else if (frequency <= 444)
		selector = 14;
	else
		return SCE_POWER_ERROR_INVALID_VALUE;

	demand = g_fiwPowerClock.armVoltageTable[g_fiwArmSelectorToVoltageIndex[selector]];
	ret = fiwPowerLockClock();
	if (ret < 0)
		return ret;
	ret = fiwPowerRaiseRailVoltage(2, demand);
	if (ret < 0)
		return ret;

	scePervasiveArmClockSelect(selector, 16);
	g_fiwPowerClock.frequencies.armClockFrequency = (SceUInt32)frequency;
	g_fiwPowerClock.frequencies.armSelector = selector;

	fiwPowerLowerRailVoltage(2, demand);
	fiwPowerUnlockClock();
	return 0;
}

int fiwPowerSetGpuXbarClockFrequency(int frequency)
{
	SceUInt32 selector;
	SceUInt32 demand;
	SceUInt32 minimum;
	int ret;

	if (frequency <= 0)
		return SCE_POWER_ERROR_INVALID_VALUE;
	if (frequency <= 83) {
		selector = 1;
		demand = g_fiwPowerClock.gpuVoltageTable[0];
	} else if (frequency <= 111) {
		selector = 2;
		demand = g_fiwPowerClock.gpuVoltageTable[0];
	} else if (frequency <= 166) {
		selector = 0;
		demand = g_fiwPowerClock.gpuVoltageTable[1];
	} else {
		return SCE_POWER_ERROR_INVALID_VALUE;
	}

	ret = fiwPowerLockClock();
	if (ret < 0)
		return ret;
	ret = fiwPowerRaiseRailVoltage(4, demand);
	if (ret < 0)
		return ret;

	if (g_fiwPowerClock.frequencies.compatClockFrequency == 0) {
		fiwPowerWaitVblankStub();
		scePervasiveGpuXbarClockSelect(selector);
	}

	g_fiwPowerClock.voltageDemand[7] = demand;
	g_fiwPowerClock.frequencies.gpuXbarClockFrequency = (SceUInt32)frequency;
	g_fiwPowerClock.frequencies.gpuXbarSelector = selector;

	minimum = g_fiwPowerClock.voltageDemand[8];
	if (g_fiwPowerClock.voltageDemand[9] < minimum)
		minimum = g_fiwPowerClock.voltageDemand[9];
	if (demand < minimum)
		minimum = demand;

	fiwPowerLowerRailVoltage(4, minimum);
	fiwPowerUnlockClock();
	return 0;
}

int fiwPowerSetCompatClockFrequency(int frequency)
{
	SceUInt32 selector;
	SceUInt32 demand;
	SceUInt32 minimum;
	int ret;

	if (frequency == 0) {
		selector = g_fiwPowerClock.frequencies.gpuXbarSelector;
		demand = 255;
	} else if (frequency == 222) {
		selector = 2;
		demand = g_fiwPowerClock.compatVoltageTable[1];
	} else if (frequency < 334) {
		selector = 0;
		demand = g_fiwPowerClock.compatVoltageTable[0];
	} else {
		return SCE_POWER_ERROR_INVALID_VALUE;
	}

	ret = fiwPowerLockClock();
	if (ret < 0)
		return ret;
	ret = fiwPowerRaiseRailVoltage(4, demand);
	if (ret < 0)
		return ret;

	fiwPowerWaitVblankStub();
	scePervasiveGpuXbarClockSelect(selector);

	g_fiwPowerClock.voltageDemand[8] = demand;
	g_fiwPowerClock.frequencies.compatClockFrequency = (SceUInt32)frequency;
	g_fiwPowerClock.frequencies.compatSelector = selector;

	minimum = g_fiwPowerClock.voltageDemand[9];
	if (g_fiwPowerClock.voltageDemand[7] < minimum)
		minimum = g_fiwPowerClock.voltageDemand[7];
	if (demand < minimum)
		minimum = demand;

	fiwPowerLowerRailVoltage(4, minimum);
	fiwPowerUnlockClock();
	return 0;
}

int fiwPowerSetGpuClockFrequencyInternal(int first, int second)
{
	SceUInt32 firstRate, secondRate;
	SceUInt32 firstSel, secondSel;
	SceUInt32 demand, minimum;
	int ret;

	if (first < 0 || second < 0)
		return SCE_POWER_ERROR_INVALID_VALUE;

	if (first == 0 && second == 0) {
		firstRate = 0;
		secondRate = 0;
		firstSel = 0;
		secondSel = 0;
		demand = 255;
	} else {
		if (first <= 41) {
			firstRate = 41;
			firstSel = 0;
		} else if (first <= 55) {
			firstRate = 55;
			firstSel = 1;
		} else if (first <= 83) {
			firstRate = 83;
			firstSel = 2;
		} else if (first <= 111) {
			firstRate = 111;
			firstSel = 3;
		} else if (first <= 166) {
			firstRate = 166;
			firstSel = 5;
		} else if (first <= 222) {
			firstRate = 222;
			firstSel = 7;
		} else {
			return SCE_POWER_ERROR_INVALID_VALUE;
		}

		if (second <= 41) {
			secondRate = 41;
			secondSel = 0;
		} else if (second <= 55) {
			secondRate = 55;
			secondSel = 1;
		} else if (second <= 83) {
			secondRate = 83;
			secondSel = 2;
		} else if (second <= 111) {
			secondRate = 111;
			secondSel = 3;
		} else if (second <= 166) {
			secondRate = 166;
			secondSel = 5;
		} else if (second <= 222) {
			secondRate = 222;
			secondSel = 7;
		} else {
			return SCE_POWER_ERROR_INVALID_VALUE;
		}

		if (firstRate > secondRate)
			return SCE_POWER_ERROR_INVALID_VALUE;

		if (secondRate <= 111u)
			demand = g_fiwPowerClock.gpuVoltageTable[0];
		else if (firstRate > 166u)
			demand = g_fiwPowerClock.compatVoltageTable[0];
		else
			demand = g_fiwPowerClock.gpuVoltageTable[1];
	}

	ret = fiwPowerLockClock();
	if (ret < 0)
		return ret;
	ret = fiwPowerRaiseRailVoltage(4, demand);
	if (ret < 0)
		return ret;

	if (g_fiwPowerClock.lockBypass == 0 && g_fiwPowerClock.beforeGpuClockChange != SCE_NULL) {
		g_fiwPowerClock.beforeGpuClockChange(firstRate, secondRate, 0,
						     g_fiwPowerClock.beforeGpuClockArgument);
	}

	if (firstRate == 0 && secondRate == 0) {
		scePervasiveGpuClockDisable(0x000f000fu);
	} else {
		int irqState = sceKernelCpuSuspendIntr();
		SceUInt32 start;

		sceGrabSetGpuClockGate(0xf00u, 0u);
		start = sceKernelGetSystemTimeLowForDriver();
		while ((SceUInt32)(sceKernelGetSystemTimeLowForDriver() - start) <= 2u)
			;
		scePervasiveGpuClockSelect(firstSel, secondSel);
		sceGrabSetGpuClockGate(0xf00u, 1u);
		sceKernelCpuResumeIntr(irqState);
	}

	g_fiwPowerClock.gpuSelector[0] = firstSel;
	g_fiwPowerClock.gpuSelector[1] = secondSel;
	g_fiwPowerClock.voltageDemand[9] = demand;
	g_fiwPowerClock.frequencies.gpuClockFrequency[0] = firstRate;
	g_fiwPowerClock.frequencies.gpuClockFrequency[1] = secondRate;

	if (g_fiwPowerClock.lockBypass == 0 && g_fiwPowerClock.afterGpuClockChange != SCE_NULL) {
		g_fiwPowerClock.afterGpuClockChange(firstRate, secondRate, 0,
						    g_fiwPowerClock.afterGpuClockArgument);
		demand = g_fiwPowerClock.voltageDemand[9];
	}

	minimum = g_fiwPowerClock.voltageDemand[8];
	if (g_fiwPowerClock.voltageDemand[7] < minimum)
		minimum = g_fiwPowerClock.voltageDemand[7];
	if (demand < minimum)
		minimum = demand;

	fiwPowerLowerRailVoltage(4, minimum);
	fiwPowerUnlockClock();
	return 0;
}

int fiwPowerClockApplyInitial(void)
{
	ScePervasiveVidRegisters *vid;
	SceUInt32 socRev;
	SceUInt32 mediaDemand;
	int gpuFreq;

	g_fiwPowerClock.hardwareInfo = sceSysconGetHardwareInfo();
	vid = scePervasiveGetVidRegisters();

	g_fiwPowerClock.busVoltageTable[0] = vid->regs[41];
	g_fiwPowerClock.busVoltageTable[1] = vid->regs[42];
	g_fiwPowerClock.busVoltageTable[2] = vid->regs[43];

	g_fiwPowerClock.armVoltageTable[0] = vid->regs[1];
	g_fiwPowerClock.armVoltageTable[1] = vid->regs[2];
	g_fiwPowerClock.armVoltageTable[2] = vid->regs[3];
	g_fiwPowerClock.armVoltageTable[3] = vid->regs[4];
	g_fiwPowerClock.armVoltageTable[4] = vid->regs[5];

	g_fiwPowerClock.mediaVoltageTable[0] = vid->regs[24];
	g_fiwPowerClock.mediaVoltageTable[1] = vid->regs[25];
	g_fiwPowerClock.mediaVoltageTable[2] = vid->regs[26];
	g_fiwPowerClock.mediaVoltageTable[3] = vid->regs[27];

	g_fiwPowerClock.compatVoltageTable[0] = vid->regs[16];
	g_fiwPowerClock.compatVoltageTable[1] = vid->regs[17];
	g_fiwPowerClock.gpuVoltageTable[0] = vid->regs[18];

	socRev = scePervasiveGetSocRevision();
	if ((socRev & 0x1ff00u) != 0 || (SceUInt8)socRev > 0x41u) {
		SceUInt32 alt = vid->regs[19];
		g_fiwPowerClock.gpuVoltageTable[1] = (alt != 0) ? alt : vid->regs[17];
	} else {
		g_fiwPowerClock.gpuVoltageTable[1] = vid->regs[17];
	}

	if (g_fiwPowerClock.lockBypass == 0)
		sceKernelLockMutex(g_fiwPowerClock.mutex, 1, SCE_NULL);

	sceSysconSetRailVoltage(1, 138u - g_fiwPowerClock.busVoltageTable[0]);
	g_fiwPowerClock.railVoltage[0] = g_fiwPowerClock.busVoltageTable[0];
	g_fiwPowerClock.voltageDemand[4] = (sceKernelCheckDipsw(159) != 0)
		? g_fiwPowerClock.busVoltageTable[0]
		: g_fiwPowerClock.busVoltageTable[2];

	sceSysconSetRailVoltage(2, 138u - g_fiwPowerClock.armVoltageTable[1]);
	g_fiwPowerClock.railVoltage[1] = g_fiwPowerClock.armVoltageTable[1];

	g_fiwPowerClock.voltageDemand[5] = g_fiwPowerClock.mediaVoltageTable[2];
	g_fiwPowerClock.voltageDemand[6] = 255u;
	mediaDemand = (g_fiwPowerClock.mediaVoltageTable[2] >= 255u)
		? 255u
		: g_fiwPowerClock.mediaVoltageTable[2];
	sceSysconSetRailVoltage(3, 138u - mediaDemand);
	g_fiwPowerClock.railVoltage[2] = mediaDemand;

	g_fiwPowerClock.voltageDemand[7] = g_fiwPowerClock.gpuVoltageTable[0];
	g_fiwPowerClock.voltageDemand[8] = g_fiwPowerClock.gpuVoltageTable[0];
	g_fiwPowerClock.voltageDemand[9] = g_fiwPowerClock.gpuVoltageTable[0];
	sceSysconSetRailVoltage(4, 138u - g_fiwPowerClock.gpuVoltageTable[0]);
	g_fiwPowerClock.railVoltage[3] = g_fiwPowerClock.gpuVoltageTable[0];

	fiwPowerSetBusRailClockRaw(0, 222, 6, g_fiwPowerClock.busVoltageTable[0]);
	fiwPowerSetBusRailClockRaw(1, 166, 4, g_fiwPowerClock.busVoltageTable[0]);
	fiwPowerSetBusRailClockRaw(2, 0, 0, g_fiwPowerClock.busVoltageTable[2]);
	fiwPowerSetBusRailClockRaw(3, 190, 1, g_fiwPowerClock.busVoltageTable[2]);

	fiwPowerSetArmClockFrequency(333);

	gpuFreq = (sceKernelCheckDipsw(159) != 0 && sceKernelCheckDipsw(236) != 0) ? 166 : 111;
	fiwPowerSetGpuXbarClockFrequency(gpuFreq);
	fiwPowerSetGpuClockFrequencyInternal(gpuFreq, gpuFreq);
	fiwPowerSetCompatClockFrequency(0);

	if (g_fiwPowerClock.lockBypass == 0)
		sceKernelUnlockMutex(g_fiwPowerClock.mutex, 1);

	return 0;
}

int fiwPowerClockInit(void)
{
	SceKernelMutexOptParam opt;
	SceUID mutex;

	memset(&g_fiwPowerClock, 0, sizeof(g_fiwPowerClock));
	g_fiwPowerClock.frequencies.gpuClockFrequency[0] = 111;
	opt.size = sizeof(opt);
	opt.ceilingPriority = 32;
	mutex = sceKernelCreateMutex("ScePowerFreq", 6, 0, &opt);
	if (mutex < 0)
		return mutex;
	g_fiwPowerClock.mutex = mutex;
	fiwPowerClockApplyInitial();
	return 0;
}

/* ===== ScePowerMain SGI 10 Shutdown Handler ===== */

static void fiwPowerSgiShutdownHandler(void)
{
	SceUInt32 cpuMask;

	sceKernelCpuSuspendIntr();
	cpuMask = 1u << sceKernelCpuId();
	sceKernelAtomicOrAndGet32(&g_fiwShutdownAckMask, cpuMask);
	fiwDsb();
	fiwSev();

	while ((g_fiwShutdownPhase & 1u) != 0)
		fiwWfe();

	sceKernelSuspendCpuContext(0);
	fiwSmcSuspendSecondary();
	sceKernelAtomicOrAndGet32(&g_fiwShutdownAckMask, cpuMask);
	fiwDsb();
	fiwSev();

	for (;;)
		;
}

int fiwPowerShutdownInit(void)
{
	g_fiwShutdownPhase = 0;
	g_fiwShutdownAckMask = 0;
	sceKernelRegisterIntrHandler(10, "ScePowerMain", 0, fiwPowerSgiShutdownHandler,
				     SCE_NULL, 80, 15, SCE_NULL);
	return 0;
}

int fiwPowerShutdownCores(void)
{
	SceUInt32 otherMask;
	ScePervasiveMiscRegisters *misc;

	sceKernelCpuSuspendIntr();
	otherMask = (1u << sceKernelCpuId()) ^ 0xfu;
	g_fiwShutdownPhase = 1;
	fiwDsb();
	sceKernelGenerateSoftIntr(10, 0, otherMask);

	g_fiwShutdownPhase = 2;
	g_fiwShutdownAckMask = 0;
	fiwDsb();
	fiwSev();

	sceKernelSuspendCpuContext(0);
	while (g_fiwShutdownAckMask != otherMask)
		;

	scePervasiveShutdownSubsystem(0);
	scePervasiveShutdownSubsystem(1);
	scePervasiveShutdownSubsystem(2);
	scePervasiveShutdownSubsystem(3);
	scePervasiveShutdownSubsystem(4);
	scePervasiveShutdownSubsystem(5);

	misc = scePervasiveGetMiscRegisters();
	misc->regs[8] = 0x80000000u;
	fiwDmb();

	sceGpioPortClear(0, 0);
	sceGpioPortClear(0, 15);
	sceGpioPortClear(1, 3);
	return 0;
}
