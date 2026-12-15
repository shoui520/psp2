/*
 * ScePower: clock frequencies and rail voltages.
 */

#include "power_private.h"

static inline __attribute__((always_inline)) int raiseClockVoltage(unsigned int rail, uint32_t demand);

static inline __attribute__((always_inline)) void lowerClockVoltage(unsigned int rail, uint32_t demand);

struct PowerClockControl s_powerClockControl;
/*
 * Switch one lane of the bus rail to `selector` at `frequency` MHz.
 * The rail is raised to `demand` first, if needed, and lowered to the
 * smallest demand of the lanes afterwards.
 */
int powerSetBusRailClockRaw(unsigned int lane, int frequency,
			    unsigned int selector, uint32_t demand)
{
	uint32_t minimum;
	int ret;

	if (frequency < 0)
		return SCE_POWER_ERROR_INVALID_VALUE;
	ret = powerLockClockControl();
	if (ret < 0)
		return ret;
	ret = raiseClockVoltage(1, demand);
	if (ret < 0)
		return ret;

	switch (lane) {
	case 0:
		ScePervasiveForDriver_C0F7CC39(selector);
		s_powerClockControl.frequencies.busClockFrequency = frequency;
		s_powerClockControl.frequencies.busSelector = selector;
		s_powerClockControl.voltageDemand[0] = demand;
		break;
	case 1:
		if (frequency)
			ScePervasiveForDriver_A6832B33(selector);
		else
			ScePervasiveForDriver_15237AF8(5);
		s_powerClockControl.frequencies.dmac5ClockFrequency = frequency;
		s_powerClockControl.frequencies.dmac5Selector = selector;
		s_powerClockControl.voltageDemand[1] = demand;
		break;
	case 2:
		if (frequency)
			scePervasiveCameraBusClockSelect(selector);
		else
			scePervasiveCameraBusClockSelect(1);
		s_powerClockControl.frequencies.cameraBusClockFrequency = frequency;
		s_powerClockControl.frequencies.cameraBusSelector = selector;
		s_powerClockControl.voltageDemand[2] = demand;
		break;
	case 3:
		ScePervasiveForDriver_98D8914A(selector);
		s_powerClockControl.frequencies.sysClockFrequency = frequency;
		s_powerClockControl.frequencies.sysSelector = selector;
		s_powerClockControl.voltageDemand[3] = demand;
		break;
	}

	minimum = demand;
	if (s_powerClockControl.voltageDemand[0] < minimum)
		minimum = s_powerClockControl.voltageDemand[0];
	if (s_powerClockControl.voltageDemand[1] < minimum)
		minimum = s_powerClockControl.voltageDemand[1];
	if (s_powerClockControl.voltageDemand[2] < minimum)
		minimum = s_powerClockControl.voltageDemand[2];
	if (s_powerClockControl.voltageDemand[3] < minimum)
		minimum = s_powerClockControl.voltageDemand[3];
	if (s_powerClockControl.voltageDemand[4] < minimum)
		minimum = s_powerClockControl.voltageDemand[4];
	lowerClockVoltage(1, minimum);
	powerUnlockClockControl();
	return 0;
}

int powerInitializeClockControl(void)
{
	SceKernelMutexOptParam option;
	SceUID mutex;

	/* Native initializes the original 240-byte prefix, then process flags. */
	memset(&s_powerClockControl, 0,
	       offsetof(struct PowerClockControl, kernelClockReduced));
	s_powerClockControl.frequencies.gpuClockFrequency[0] = 111;
	option.size = sizeof(option);
	option.ceilingPriority = 32;
	mutex = sceKernelCreateMutex("ScePowerFreq", 6, 0, &option);
	if (mutex < 0)
		return mutex;
	s_powerClockControl.mutex = mutex;
	return 0;
}

int scePowerSetBusClockFrequency(int frequency)
{
	uint32_t demand = s_powerClockControl.busVoltageTable[2];
	unsigned int selector;

	if (frequency <= 0)
		return SCE_POWER_ERROR_INVALID_VALUE;
	if (frequency <= 55) {
		frequency = 55;
		selector = 2;
	} else if (frequency <= 83) {
		frequency = 83;
		selector = 3;
	} else if (frequency <= 111) {
		frequency = 111;
		selector = 4;
	} else if (frequency <= 166) {
		frequency = 166;
		selector = 5;
		demand = s_powerClockControl.busVoltageTable[1];
	} else if (frequency <= 222) {
		frequency = 222;
		selector = 6;
		demand = s_powerClockControl.busVoltageTable[0];
	} else {
		return SCE_POWER_ERROR_INVALID_VALUE;
	}
	return powerSetBusRailClockRaw(0, frequency, selector, demand);
}

uint32_t scePowerGetBusClockFrequency(void)
{
	return s_powerClockControl.frequencies.busClockFrequency;
}

int scePowerSetDmac5ClockFrequency(int frequency)
{
	uint32_t demand = s_powerClockControl.busVoltageTable[2];
	unsigned int selector;

	if (frequency < 0)
		return SCE_POWER_ERROR_INVALID_VALUE;
	if (frequency == 0) {
		selector = 0;
	} else if (frequency <= 41) {
		frequency = 41;
		selector = 1;
	} else if (frequency <= 83) {
		frequency = 83;
		selector = 2;
	} else if (frequency <= 133) {
		frequency = 133;
		selector = 3;
	} else if (frequency <= 166) {
		frequency = 166;
		selector = 4;
		demand = s_powerClockControl.busVoltageTable[0];
	} else {
		return SCE_POWER_ERROR_INVALID_VALUE;
	}
	return powerSetBusRailClockRaw(1, frequency, selector, demand);
}

uint32_t scePowerGetDmac5ClockFrequency(void)
{
	return s_powerClockControl.frequencies.dmac5ClockFrequency;
}

int scePowerSetCameraBusClockFrequency(int frequency)
{
	uint32_t demand = s_powerClockControl.busVoltageTable[2];
	unsigned int selector;

	if (frequency < 0)
		return SCE_POWER_ERROR_INVALID_VALUE;
	if (frequency == 0) {
		selector = 0;
	} else if (frequency <= 41) {
		frequency = 41;
		selector = 1;
	} else if (frequency <= 67) {
		frequency = 67;
		selector = 2;
	} else if (frequency <= 83) {
		frequency = 83;
		selector = 3;
	} else if (frequency <= 133) {
		frequency = 133;
		selector = 4;
	} else if (frequency <= 166) {
		frequency = 166;
		selector = 5;
		demand = s_powerClockControl.busVoltageTable[0];
	} else {
		return SCE_POWER_ERROR_INVALID_VALUE;
	}
	return powerSetBusRailClockRaw(2, frequency, selector, demand);
}

uint32_t scePowerGetCameraBusClockFrequency(void)
{
	return s_powerClockControl.frequencies.cameraBusClockFrequency;
}

/* The system clock keeps the requested frequency; only two selectors exist. */
int scePowerSetSysClockFrequency(int frequency)
{
	uint32_t demand;
	unsigned int selector;

	if (frequency <= 0)
		return SCE_POWER_ERROR_INVALID_VALUE;
	if (frequency <= 190) {
		selector = 1;
		demand = s_powerClockControl.busVoltageTable[2];
	} else if (frequency <= 222) {
		selector = 0;
		demand = s_powerClockControl.busVoltageTable[0];
	} else {
		return SCE_POWER_ERROR_INVALID_VALUE;
	}
	return powerSetBusRailClockRaw(3, frequency, selector, demand);
}

uint32_t scePowerGetSysClockFrequency(void)
{
	return s_powerClockControl.frequencies.sysClockFrequency;
}

/* inlined in this unit; the out-of-line copy serves the others */
inline __attribute__((always_inline)) int powerLockClockControl(void)
{
	int ret;

	if (!s_powerClockControl.lockBypass) {
		ret = sceKernelLockMutex(s_powerClockControl.mutex, 1, NULL);
		if (ret < 0)
			return ret;
	}
	return 0;
}

inline __attribute__((always_inline)) void powerUnlockClockControl(void)
{
	if (!s_powerClockControl.lockBypass)
		sceKernelUnlockMutex(s_powerClockControl.mutex, 1);
}

static inline __attribute__((always_inline)) int raiseClockVoltage(unsigned int rail, uint32_t demand)
{
	int ret;

	if (demand < s_powerClockControl.railVoltage[rail - 1]) {
		ret = SceSysconForDriver_7F198FA2(rail, 138 - demand);
		if (ret < 0) {
			powerUnlockClockControl();
			return ret;
		}
		s_powerClockControl.railVoltage[rail - 1] = demand;
	}
	return 0;
}

static inline __attribute__((always_inline)) void lowerClockVoltage(unsigned int rail, uint32_t demand)
{
	if (s_powerClockControl.railVoltage[rail - 1] < demand &&
	    SceSysconForDriver_7F198FA2(rail, 138 - demand) >= 0)
		s_powerClockControl.railVoltage[rail - 1] = demand;
}

int scePowerSetArmClockFrequency(int frequency)
{
	static const unsigned char voltageIndex[16] = {
		0, 5, 0, 5, 5, 4, 3, 2, 1, 0, 2, 0, 4, 2, 1, 0
	};
	unsigned int selector;
	uint32_t demand;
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
	else if (frequency <= 333)
		selector = 7;
	else if (frequency <= 444)
		selector = 14;
	else
		return SCE_POWER_ERROR_INVALID_VALUE;
	demand = s_powerClockControl.armVoltageTable[voltageIndex[selector]];
	ret = powerLockClockControl();
	if (ret < 0)
		return ret;
	ret = raiseClockVoltage(2, demand);
	if (ret < 0)
		return ret;
	ScePervasiveForDriver_E9D95643(selector, 16);
	if (s_powerClockControl.frequencies.armClockFrequency == 444) {
		if (frequency != 444)
			sceKernelSysrootEnableAutoClockDown();
	} else if (frequency == 444) {
		sceKernelSysrootDisableAutoClockDown();
	}
	s_powerClockControl.frequencies.armClockFrequency = frequency;
	s_powerClockControl.frequencies.armSelector = selector;
	lowerClockVoltage(2, demand);
	powerUnlockClockControl();
	return 0;
}

uint32_t scePowerGetArmClockFrequency(void)
{
	return s_powerClockControl.frequencies.armClockFrequency;
}

static inline __attribute__((always_inline)) int setMediaClock(unsigned int lane, int frequency,
						unsigned int selector, uint32_t demand)
{
	uint32_t minimum;
	int ret;

	ret = powerLockClockControl();
	if (ret < 0)
		return ret;
	if (demand < s_powerClockControl.railVoltage[2]) {
		if (!lane && demand == 255)
			demand = s_powerClockControl.mediaVoltageTable[3];
		ret = SceSysconForDriver_7F198FA2(3, 138 - demand);
		if (ret < 0) {
			powerUnlockClockControl();
			return ret;
		}
		s_powerClockControl.railVoltage[2] = demand;
	}
	if (!lane) {
		if (!selector)
			ScePervasiveForDriver_2EEBE9AE();
		else
			ScePervasiveForDriver_725B4F59(selector);
		s_powerClockControl.frequencies.veneziaClockFrequency = frequency;
		s_powerClockControl.frequencies.veneziaSelector = selector;
	} else {
		if (!selector)
			ScePervasiveForDriver_03E1FAA6();
		else
			ScePervasiveForDriver_12D17D47(selector);
		s_powerClockControl.frequencies.vipClockFrequency = frequency;
		s_powerClockControl.frequencies.vipSelector = selector;
	}
	minimum = s_powerClockControl.voltageDemand[6 - lane];
	if (demand < minimum)
		minimum = demand;
	s_powerClockControl.voltageDemand[5 + lane] = demand;
	if (lane && s_powerClockControl.railVoltage[2] < minimum && minimum == 255) {
		minimum = s_powerClockControl.mediaVoltageTable[3];
		if (SceSysconForDriver_7F198FA2(3, 138 - minimum) >= 0)
			s_powerClockControl.railVoltage[2] = minimum;
	} else {
		lowerClockVoltage(3, minimum);
	}
	powerUnlockClockControl();
	return 0;
}

int scePowerSetVeneziaClockFrequency(int frequency)
{
	uint32_t demand = s_powerClockControl.mediaVoltageTable[3];
	unsigned int selector;

	if (frequency < 0)
		return SCE_POWER_ERROR_INVALID_VALUE;
	if (frequency == 0) {
		selector = 0;
		demand = 255;
	} else if (frequency <= 41) {
		selector = 1;
	} else if (frequency <= 55) {
		selector = 2;
	} else if (frequency <= 83) {
		selector = 3;
	} else if (frequency <= 111) {
		selector = 4;
	} else if (frequency <= 166) {
		selector = 5;
		demand = s_powerClockControl.mediaVoltageTable[2];
	} else if (frequency <= 222) {
		selector = 6;
		demand = s_powerClockControl.mediaVoltageTable[1];
	} else if (frequency <= 333) {
		selector = 7;
		demand = s_powerClockControl.mediaVoltageTable[0];
	} else {
		return SCE_POWER_ERROR_INVALID_VALUE;
	}
	return setMediaClock(0, frequency, selector, demand);
}

uint32_t scePowerGetVeneziaClockFrequency(void)
{
	return s_powerClockControl.frequencies.veneziaClockFrequency;
}

int scePowerSetVipClockFrequency(int frequency)
{
	uint32_t demand = s_powerClockControl.mediaVoltageTable[2];
	unsigned int selector;

	if (frequency < 0)
		return SCE_POWER_ERROR_INVALID_VALUE;
	if (frequency == 0) {
		selector = 0;
		demand = 255;
	} else if (frequency <= 41) {
		selector = 1;
	} else if (frequency <= 55) {
		selector = 2;
	} else if (frequency <= 83) {
		selector = 3;
	} else if (frequency <= 111) {
		selector = 4;
	} else if (frequency <= 166) {
		selector = 5;
		demand = s_powerClockControl.mediaVoltageTable[1];
	} else if (frequency <= 222) {
		selector = 6;
		demand = s_powerClockControl.mediaVoltageTable[0];
	} else {
		return SCE_POWER_ERROR_INVALID_VALUE;
	}
	return setMediaClock(1, frequency, selector, demand);
}

uint32_t scePowerGetVipClockFrequency(void)
{
	return s_powerClockControl.frequencies.vipClockFrequency;
}

static inline __attribute__((always_inline)) int setXbarClock(int frequency, int compat,
					       unsigned int selector, uint32_t demand)
{
	uint32_t minimum;
	unsigned int i;
	int ret;

	ret = powerLockClockControl();
	if (ret < 0)
		return ret;
	ret = raiseClockVoltage(4, demand);
	if (ret < 0)
		return ret;
	if (compat || !s_powerClockControl.frequencies.compatClockFrequency) {
		sceDisplayWaitVblankStart();
		ScePervasiveForDriver_7D02215D(selector);
	}
	minimum = demand;
	for (i = 7; i < 10; i++)
		if (i != (unsigned int)(7 + compat) &&
		    s_powerClockControl.voltageDemand[i] < minimum)
			minimum = s_powerClockControl.voltageDemand[i];
	s_powerClockControl.voltageDemand[7 + compat] = demand;
	if (compat) {
		s_powerClockControl.frequencies.compatClockFrequency = frequency;
		s_powerClockControl.frequencies.compatSelector = selector;
	} else {
		s_powerClockControl.frequencies.gpuXbarClockFrequency = frequency;
		s_powerClockControl.frequencies.gpuXbarSelector = selector;
	}
	lowerClockVoltage(4, minimum);
	powerUnlockClockControl();
	return 0;
}

int scePowerSetGpuXbarClockFrequency(int frequency)
{
	uint32_t demand = s_powerClockControl.gpuVoltageTable[0];
	unsigned int selector;

	if (frequency <= 0)
		return SCE_POWER_ERROR_INVALID_VALUE;
	if (frequency <= 83) {
		selector = 1;
	} else if (frequency <= 111) {
		selector = 2;
	} else if (frequency <= 166) {
		selector = 0;
		demand = s_powerClockControl.gpuVoltageTable[1];
	} else {
		return SCE_POWER_ERROR_INVALID_VALUE;
	}
	return setXbarClock(frequency, 0, selector, demand);
}

uint32_t scePowerGetGpuXbarClockFrequency(void)
{
	return s_powerClockControl.frequencies.gpuXbarClockFrequency;
}

int scePowerSetCompatClockFrequency(int frequency)
{
	uint32_t demand;
	unsigned int selector;

	if (frequency == 0) {
		demand = 255;
		selector = s_powerClockControl.frequencies.gpuXbarSelector;
	} else if (frequency == 222) {
		selector = 2;
		demand = s_powerClockControl.compatVoltageTable[1];
	} else if (frequency > 333) {
		return SCE_POWER_ERROR_INVALID_VALUE;
	} else {
		selector = 0;
		demand = s_powerClockControl.compatVoltageTable[0];
	}
	return setXbarClock(frequency, 1, selector, demand);
}

uint32_t scePowerGetCompatClockFrequency(void)
{
	return s_powerClockControl.frequencies.compatClockFrequency;
}

int ScePowerForDriver_711C68DF(void (*before)(uint32_t, uint32_t, int, void *),
			     void *beforeArgument,
			     void (*after)(uint32_t, uint32_t, int, void *),
			     void *afterArgument)
{
	s_powerClockControl.beforeGpuClockChange = before;
	s_powerClockControl.beforeGpuClockArgument = beforeArgument;
	s_powerClockControl.afterGpuClockChange = after;
	s_powerClockControl.afterGpuClockArgument = afterArgument;
	return 0;
}

int scePowerSetGpuClockFrequencyInternal(int first, int second)
{
	uint32_t firstRate, secondRate, firstSelector, secondSelector;
	uint32_t demand, minimum, irqState, start;
	int ret;

	if (first < 0 || second < 0)
		return SCE_POWER_ERROR_INVALID_VALUE;
	if (!first && !second) {
		firstRate = secondRate = firstSelector = secondSelector = 0;
		demand = 255;
	} else {
		if (first <= 41) {
			firstRate = 41;
			firstSelector = 0;
		} else if (first <= 55) {
			firstRate = 55;
			firstSelector = 1;
		} else if (first <= 83) {
			firstRate = 83;
			firstSelector = 2;
		} else if (first <= 111) {
			firstRate = 111;
			firstSelector = 3;
		} else if (first <= 166) {
			firstRate = 166;
			firstSelector = 5;
		} else if (first <= 222) {
			firstRate = 222;
			firstSelector = 7;
		} else {
			return SCE_POWER_ERROR_INVALID_VALUE;
		}
		if (second <= 41) {
			secondRate = 41;
			secondSelector = 0;
		} else if (second <= 55) {
			secondRate = 55;
			secondSelector = 1;
		} else if (second <= 83) {
			secondRate = 83;
			secondSelector = 2;
		} else if (second <= 111) {
			secondRate = 111;
			secondSelector = 3;
		} else if (second <= 166) {
			secondRate = 166;
			secondSelector = 5;
		} else if (second <= 222) {
			secondRate = 222;
			secondSelector = 7;
		} else {
			return SCE_POWER_ERROR_INVALID_VALUE;
		}
		if (firstRate > secondRate)
			return SCE_POWER_ERROR_INVALID_VALUE;
		if (secondRate <= 111)
			demand = s_powerClockControl.gpuVoltageTable[0];
		else if (firstRate == 222)
			demand = s_powerClockControl.compatVoltageTable[0];
		else
			demand = s_powerClockControl.gpuVoltageTable[1];
	}
	ret = powerLockClockControl();
	if (ret < 0)
		return ret;
	ret = raiseClockVoltage(4, demand);
	if (ret < 0)
		return ret;
	if (!s_powerClockControl.lockBypass && s_powerClockControl.beforeGpuClockChange)
		s_powerClockControl.beforeGpuClockChange(firstRate, secondRate, 0,
						       s_powerClockControl.beforeGpuClockArgument);
	if (!firstRate && !secondRate) {
		ScePervasiveForDriver_CA0ACFC5(0xf000f);
	} else {
		irqState = sceKernelCpuSuspendIntr();
		SceGrabForDriver_B22EE8BC(0xf00, 0);
		start = SceThreadmgrForDriver_47F6DE49();
		while ((uint32_t)(SceThreadmgrForDriver_47F6DE49() - start) < 3)
			;
		ScePervasiveForDriver_6AF0196F(firstSelector, secondSelector);
		SceGrabForDriver_B22EE8BC(0xf00, 1);
		sceKernelCpuResumeIntr(irqState);
	}
	s_powerClockControl.voltageDemand[9] = demand;
	s_powerClockControl.frequencies.gpuClockFrequency[0] = firstRate;
	s_powerClockControl.frequencies.gpuClockFrequency[1] = secondRate;
	s_powerClockControl.gpuSelector[0] = firstSelector;
	s_powerClockControl.gpuSelector[1] = secondSelector;
	if (!s_powerClockControl.lockBypass && s_powerClockControl.afterGpuClockChange)
		s_powerClockControl.afterGpuClockChange(firstRate, secondRate, 0,
						      s_powerClockControl.afterGpuClockArgument);
	minimum = s_powerClockControl.voltageDemand[8];
	if (s_powerClockControl.voltageDemand[7] < minimum)
		minimum = s_powerClockControl.voltageDemand[7];
	if (s_powerClockControl.voltageDemand[9] < minimum)
		minimum = s_powerClockControl.voltageDemand[9];
	lowerClockVoltage(4, minimum);
	powerUnlockClockControl();
	return 0;
}

int powerInitializeClockRuntime(void)
{
	const ScePervasiveVidRegisters *vid;
	uint32_t revision;
	uint32_t mediaVoltage;
	uint32_t gpuFrequency;

	s_powerClockControl.hardwareInfo = SceSysconForDriver_CBD6D8BC();

	vid = ScePervasiveForDriver_47708C03();
	s_powerClockControl.busVoltageTable[0] = vid->busVoltage[0];
	s_powerClockControl.busVoltageTable[1] = vid->busVoltage[1];
	s_powerClockControl.busVoltageTable[2] = vid->busVoltage[2];
	s_powerClockControl.armVoltageTable[1] = vid->armVoltage[0];
	s_powerClockControl.armVoltageTable[2] = vid->armVoltage[1];
	s_powerClockControl.armVoltageTable[3] = vid->armVoltage[2];
	s_powerClockControl.armVoltageTable[4] = vid->armVoltage[3];
	s_powerClockControl.armVoltageTable[5] = vid->armVoltage[4];
	s_powerClockControl.mediaVoltageTable[0] = vid->mediaVoltage[0];
	s_powerClockControl.mediaVoltageTable[1] = vid->mediaVoltage[1];
	s_powerClockControl.mediaVoltageTable[2] = vid->mediaVoltage[2];
	s_powerClockControl.mediaVoltageTable[3] = vid->mediaVoltage[3];
	s_powerClockControl.compatVoltageTable[0] = vid->compatVoltage[0];
	s_powerClockControl.compatVoltageTable[1] = vid->compatVoltage[1];
	s_powerClockControl.gpuVoltageTable[0] = vid->gpuVoltage[0];

	/* Later SoC revisions carry their own second GPU voltage. */
	revision = ScePervasiveForDriver_714EEFB7();
	if ((revision & 0x1ff00) != 0 || (revision & 0xff) > 0x41) {
		s_powerClockControl.gpuVoltageTable[1] = vid->gpuVoltage[1];
		if (s_powerClockControl.gpuVoltageTable[1] == 0)
			s_powerClockControl.gpuVoltageTable[1] =
				s_powerClockControl.compatVoltageTable[1];
	} else {
		s_powerClockControl.gpuVoltageTable[1] =
			s_powerClockControl.compatVoltageTable[1];
	}

	if (!s_powerClockControl.lockBypass)
		sceKernelLockMutex(s_powerClockControl.mutex, 1, NULL);

	SceSysconForDriver_7F198FA2(1, 0x8a - s_powerClockControl.busVoltageTable[0]);
	s_powerClockControl.railVoltage[0] = s_powerClockControl.busVoltageTable[0];
	if (sceKernelCheckDipsw(DIPSW_DEVELOPMENT_MODE))
		s_powerClockControl.voltageDemand[4] =
			s_powerClockControl.busVoltageTable[0];
	else
		s_powerClockControl.voltageDemand[4] =
			s_powerClockControl.busVoltageTable[2];

	SceSysconForDriver_7F198FA2(2, 0x8a - s_powerClockControl.armVoltageTable[2]);
	s_powerClockControl.voltageDemand[6] = 0xff;
	s_powerClockControl.railVoltage[1] = s_powerClockControl.armVoltageTable[2];

	mediaVoltage = s_powerClockControl.mediaVoltageTable[2];
	if (mediaVoltage > 0xff)
		mediaVoltage = 0xff;
	s_powerClockControl.voltageDemand[5] =
		s_powerClockControl.mediaVoltageTable[2];
	SceSysconForDriver_7F198FA2(3, 0x8a - mediaVoltage);
	s_powerClockControl.railVoltage[2] = mediaVoltage;

	s_powerClockControl.voltageDemand[7] = s_powerClockControl.gpuVoltageTable[0];
	s_powerClockControl.voltageDemand[8] = s_powerClockControl.gpuVoltageTable[0];
	s_powerClockControl.voltageDemand[9] = s_powerClockControl.gpuVoltageTable[0];
	SceSysconForDriver_7F198FA2(4, 0x8a - s_powerClockControl.gpuVoltageTable[0]);
	s_powerClockControl.railVoltage[3] = s_powerClockControl.gpuVoltageTable[0];

	powerSetBusRailClockRaw(0, 222, 6, s_powerClockControl.busVoltageTable[0]);
	powerSetBusRailClockRaw(1, 166, 4, s_powerClockControl.busVoltageTable[0]);
	powerSetBusRailClockRaw(2, 0, 0, s_powerClockControl.busVoltageTable[2]);
	powerSetBusRailClockRaw(3, 190, 1, s_powerClockControl.busVoltageTable[2]);
	scePowerSetArmClockFrequency(333);

	if (sceKernelCheckDipsw(DIPSW_DEVELOPMENT_MODE) && sceKernelCheckDipsw(DIPSW_GPU_OVERCLOCK))
		gpuFrequency = 166;
	else
		gpuFrequency = 111;
	scePowerSetGpuXbarClockFrequency(gpuFrequency);
	scePowerSetGpuClockFrequencyInternal(gpuFrequency, gpuFrequency);
	scePowerSetCompatClockFrequency(0);

	if (!s_powerClockControl.lockBypass)
		sceKernelUnlockMutex(s_powerClockControl.mutex, 1);
	return 0;
}

/* Resume: put the rails and every clock back where they were at suspend. */
void powerRestoreClockRuntime(void)
{
	uint32_t gpuVoltage;

	s_powerClockControl.lockBypass = 1;
	s_powerClockControl.railVoltage[0] = s_powerClockControl.busVoltageTable[0];
	s_powerClockControl.railVoltage[1] = s_powerClockControl.armVoltageTable[2];
	SceSysconForDriver_7F198FA2(3, 0x8a - s_powerClockControl.railVoltage[2]);

	gpuVoltage = s_powerClockControl.voltageDemand[7];
	if (s_powerClockControl.voltageDemand[8] <= gpuVoltage)
		gpuVoltage = s_powerClockControl.voltageDemand[8];
	if (s_powerClockControl.voltageDemand[9] <= gpuVoltage)
		gpuVoltage = s_powerClockControl.voltageDemand[9];
	SceSysconForDriver_7F198FA2(4, 0x8a - gpuVoltage);
	s_powerClockControl.railVoltage[3] = gpuVoltage;

	scePowerSetBusClockFrequency(s_powerClockControl.frequencies.busClockFrequency);
	scePowerSetDmac5ClockFrequency(s_powerClockControl.frequencies.dmac5ClockFrequency);
	scePowerSetCameraBusClockFrequency(s_powerClockControl.frequencies.cameraBusClockFrequency);
	scePowerSetSysClockFrequency(s_powerClockControl.frequencies.sysClockFrequency);
	scePowerSetArmClockFrequency(s_powerClockControl.frequencies.armClockFrequency);
	scePowerSetVeneziaClockFrequency(s_powerClockControl.frequencies.veneziaClockFrequency);
	scePowerSetVipClockFrequency(s_powerClockControl.frequencies.vipClockFrequency);
	scePowerSetGpuXbarClockFrequency(s_powerClockControl.frequencies.gpuXbarClockFrequency);
	scePowerSetGpuClockFrequencyInternal(s_powerClockControl.frequencies.gpuClockFrequency[0],
					      s_powerClockControl.frequencies.gpuClockFrequency[1]);
	scePowerSetCompatClockFrequency(0);
	s_powerClockControl.lockBypass = 0;
}

int scePowerGetGpuClockFrequencyInternal(uint32_t *first, uint32_t *second)
{
	if (first)
		*first = s_powerClockControl.frequencies.gpuClockFrequency[0];
	if (second)
		*second = s_powerClockControl.frequencies.gpuClockFrequency[1];
	return 0;
}

/* name unknown: the clock unit's part of system event 0x4009 (nothing to do) */
int powerClockSysEventHook(void)
{
	return 0;
}
