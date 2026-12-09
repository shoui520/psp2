/*
 * NGP/kermit/src/lib/libpd/libpdled.c
 *
 * Factory LED control library wrapping ScePdLed and ScePdSyscon LED APIs.
 */

#include "libpd.h"

#define PD_LED_MAX_TABLE_ENTRIES 10

typedef struct LedBlinkArgs {
	int       ledId;
	SceUInt32 intervalUs;
} LedBlinkArgs;

typedef struct LedHwBlinkConfig {
	SceUInt32 onTime;
	SceUInt32 offTime;
	SceUInt32 blinkCount;
	SceInt32  repeatCount;
	SceUInt32 reserved;
} LedHwBlinkConfig;

static SceUID s_blinkThreadId = -1;
static int    s_blinkStopFlag = 0;

static const PdLedEntry s_defaultLedTable[2] = {
	{ "SD", 1 },
	{ "PS", 2 },
};

static PdLedEntry s_customLedTable[PD_LED_MAX_TABLE_ENTRIES];
static int        s_ledTableCount = 2;

static int led_blink_thread(SceSize args, void *argp)
{
	const LedBlinkArgs *cfg = (const LedBlinkArgs *)argp;
	int ret;

	(void)args;

	for (;;) {
		ret = ScePdLed_87530BF0(cfg->ledId, 1, 0);
		if (ret < 0) {
			PD_LOG_ERR("libpdled.c", 63, "nResult = 0x%08x\n", ret);
			return ret;
		}
		sceKernelDelayThread(cfg->intervalUs);

		ret = ScePdLed_87530BF0(cfg->ledId, 0, 0);
		if (ret < 0) {
			PD_LOG_ERR("libpdled.c", 79, "nResult = 0x%08x\n", ret);
			return ret;
		}
		sceKernelDelayThread(cfg->intervalUs);

		if (s_blinkStopFlag == 1)
			return ret;
	}
}

int pdLibLedSetOn(int ledId)
{
	int ret = ScePdLed_87530BF0(ledId, 1, 0);
	if (ret < 0)
		PD_LOG_ERR("libpdled.c", 63, "nResult = 0x%08x\n", ret);
	return ret;
}

int pdLibLedSetOff(int ledId)
{
	int ret = ScePdLed_87530BF0(ledId, 0, 0);
	if (ret < 0)
		PD_LOG_ERR("libpdled.c", 79, "nResult = 0x%08x\n", ret);
	return ret;
}

int pdLibLedSetAllOn(void)
{
	int i;
	for (i = 0; i < 2; ++i) {
		int ret = pdLibLedSetOn((int)s_defaultLedTable[i].ledId);
		if (ret < 0) {
			PD_LOG_ERR("libpdled.c", 99, "[%s]: nResult = 0x%08x\n",
			           s_defaultLedTable[i].name, ret);
			return ret;
		}
	}
	return SCE_OK;
}

int pdLibLedSetAllOff(void)
{
	int i;
	for (i = 0; i < 2; ++i) {
		int ret = pdLibLedSetOff((int)s_defaultLedTable[i].ledId);
		if (ret < 0) {
			PD_LOG_ERR("libpdled.c", 121, "[%s]: nResult = 0x%08x\n",
			           s_defaultLedTable[i].name, ret);
			return ret;
		}
	}
	return SCE_OK;
}

int pdLibLedCtrlGpio(int mode)
{
	int ret;

	if (mode == 0) {
		ret = ScePdLed_998D0253(64, 1);
		if (ret < 0)
			PD_LOG_ERR("libpdled.c", 141, "nResult = 0x%08x\n", ret);
		return ret;
	}
	if (mode == 1) {
		ret = ScePdLed_998D0253(64, 0);
		if (ret < 0)
			PD_LOG_ERR("libpdled.c", 149, "nResult = 0x%08x\n", ret);
		return ret;
	}

	PD_LOG_ERR("libpdled.c", 155, "Parameter Error = 0x%08x\n", SCE_PD_ERROR_INVALID_ARG);
	return SCE_PD_ERROR_INVALID_ARG;
}

int pdLibLedSetTable(const PdLedEntry *table, int count)
{
	if (table == SCE_NULL) {
		PD_LOG_ERR("libpdled.c", 169, "Parameter Error\n");
		return SCE_PD_ERROR_INVALID_ARG;
	}
	if (count > PD_LED_MAX_TABLE_ENTRIES)
		count = PD_LED_MAX_TABLE_ENTRIES;
	memcpy(s_customLedTable, table, (size_t)count * sizeof(PdLedEntry));
	s_ledTableCount = count;
	return SCE_OK;
}

int pdLibLedRunSequence(int loops)
{
	int count = s_ledTableCount;
	int ret = SCE_OK;

	if (loops < 0 || count <= 0)
		return SCE_PD_ERROR_INVALID_ARG;

	if (loops == 0) {
		int cur = 0;
		for (;;) {
			int prev = (cur == 0) ? (count - 1) : (cur - 1);
			ret = pdLibLedSetOn((int)s_customLedTable[cur].ledId);
			if (ret < 0) {
				PD_LOG_ERR("libpdled.c", 211, "[%s]: nResult = 0x%08x\n",
				           s_customLedTable[cur].name, ret);
				return ret;
			}
			ret = pdLibLedSetOff((int)s_customLedTable[prev].ledId);
			if (ret < 0) {
				PD_LOG_ERR("libpdled.c", 217, "[%s]: nResult = 0x%08x\n",
				           s_customLedTable[prev].name, ret);
				return ret;
			}
			sceKernelDelayThread(200000);
			cur = (cur + 1) % count;
		}
	} else {
		int loopIdx = 0;
		int cur = 0;
		while (loopIdx < loops) {
			int prev = (cur == 0) ? (count - 1) : (cur - 1);
			ret = pdLibLedSetOn((int)s_defaultLedTable[cur % 2].ledId);
			if (ret < 0) {
				PD_LOG_ERR("libpdled.c", 237, "[%s]: nResult = 0x%08x\n",
				           s_defaultLedTable[cur % 2].name, ret);
				return ret;
			}
			ret = pdLibLedSetOff((int)s_defaultLedTable[prev % 2].ledId);
			if (ret < 0) {
				PD_LOG_ERR("libpdled.c", 243, "[%s]: nResult = 0x%08x\n",
				           s_defaultLedTable[prev % 2].name, ret);
				return ret;
			}
			sceKernelDelayThread(200000);
			if (++cur >= count) {
				cur = 0;
				++loopIdx;
			}
		}
	}

	return ret;
}

int pdLibLedStartBlink(int ledId, int intervalMs)
{
	LedBlinkArgs args;
	SceUID th;
	int ret;

	args.ledId = ledId;
	args.intervalUs = (intervalMs != 0) ? (SceUInt32)(intervalMs * 1000) : 1000u;

	if (s_blinkStopFlag == 0 && s_blinkThreadId >= 0)
		pdLibLedStopBlink();

	s_blinkStopFlag = 0;
	th = sceKernelCreateThread("LED BLINK Thread", led_blink_thread,
	                           0x10000100, 0x1000u, 0, 0x70000, SCE_NULL);
	if (th < 0) {
		PD_LOG_ERR("libpdled.c", 293, " Cannot create thread! (0x%08x)\n", th);
		return th;
	}

	s_blinkThreadId = th;
	ret = sceKernelStartThread(th, sizeof(args), &args);
	if (ret < 0) {
		PD_LOG_ERR("libpdled.c", 300, " Cannot start thread! (0x%08x)\n", ret);
		sceKernelDeleteThread(s_blinkThreadId);
		s_blinkThreadId = -1;
	}
	return ret;
}

int pdLibLedStopBlink(void)
{
	int ret;

	if (s_blinkThreadId < 0)
		return SCE_OK;

	s_blinkStopFlag = 1;
	ret = sceKernelWaitThreadEnd(s_blinkThreadId, SCE_NULL, SCE_NULL);
	if (ret < 0) {
		PD_LOG_ERR("libpdled.c", 371, "sceKernelWaitThreadEnd() ret=0x%x\n", ret);
		return ret;
	}

	ret = sceKernelDeleteThread(s_blinkThreadId);
	if (ret < 0)
		PD_LOG_ERR("libpdled.c", 377, "sceKernelDeleteThread() ret=0x%x\n", ret);
	else
		s_blinkThreadId = -1;
	return ret;
}

int pdLibLedSetBlinkHardware(int ledId)
{
	LedHwBlinkConfig cfg;
	int ret;

	cfg.onTime = 20;
	cfg.offTime = 2;
	cfg.blinkCount = 3;
	cfg.repeatCount = -1;
	cfg.reserved = 0;

	ret = ScePdLed_87530BF0(ledId, 2, &cfg);
	if (ret < 0)
		PD_LOG_ERR("libpdled.c", 405, "scePdLedSetMode = 0x%08x\n", ret);
	return ret;
}

int pdLibLedSetPwmBlink(SceUInt32 pattern)
{
	int ret;

	if (pattern == 0) {
		ret = pdLibLedSetOff(2);
		if (ret < 0) {
			PD_LOG_ERR("libpdled.c", 423, "pdLibLedSetOff(), ret=0x%08x\n", ret);
			return ret;
		}
	} else if (pattern <= 3) {
		ret = pdLibLedSetOn(2);
		if (ret < 0) {
			PD_LOG_ERR("libpdled.c", 433, "pdLibLedSetOn(), ret=0x%08x\n", ret);
			return ret;
		}
	} else {
		PD_LOG_ERR("libpdled.c", 438, "Param Error, pattern=%d\n", pattern);
		return SCE_PD_ERROR_INVALID_ARG;
	}

	ret = ScePdLed_8C4ECB19(64, pattern);
	if (ret < 0)
		PD_LOG_ERR("libpdled.c", 446, "scePdLedCtrlLedPwmBlink(), ret=0x%08x\n", ret);
	return ret;
}

int pdLibLedGetStatus(void)
{
	return ScePdLed_F29A00AC();
}

int pdLibLedAllOn(void)
{
	return pdLibLedSetAllOn();
}

int pdLibLedAllOff(void)
{
	return pdLibLedSetAllOff();
}

int pdLibLedSetPsOnOff(int on)
{
	return on ? pdLibLedSetOn(2) : pdLibLedSetOff(2);
}

int pdLibLedSetPowerLedBlink(int mode, int onTime, int offTime)
{
	(void)onTime;
	(void)offTime;
	return pdLibLedSetPwmBlink((SceUInt32)mode);
}

int pdLibSysconCtrlLed(int ledId, int on, int opt)
{
	(void)opt;
	return on ? pdLibLedSetOn(ledId) : pdLibLedSetOff(ledId);
}

int pdLibLedReset(void)
{
	return ScePdLed_AB33FFDA();
}

int pdLibLedCtrlBlinkType2(int mode, int onTime, int offTime)
{
	int enable, subMode;
	int ret;

	switch (mode) {
	case 0:
		ret = ScePdSyscon_38961951(1, 0, 0, 0xFFFF);
		if (ret < 0)
			PD_LOG_ERR("libpdled.c", 514, "scePdSysconCtrlLedBlinkType2() : 0x%08x\n", ret);
		return ret;
	case 1:
		enable = 1; subMode = 0; break;
	case 2:
		enable = 1; subMode = 1; break;
	case 3:
		PD_LOG_DBG("libpdled.c", 500, "DBG\n");
		enable = 1; subMode = 2; break;
	case 4:
		enable = 0; subMode = 0; break;
	default:
		PD_LOG_ERR("libpdled.c", 506, "Parameter Error : %d\n", mode);
		return SCE_PD_ERROR_INVALID_ARG;
	}

	ret = ScePdSyscon_38961951(enable, subMode, onTime, offTime);
	if (ret < 0)
		PD_LOG_ERR("libpdled.c", 514, "scePdSysconCtrlLedBlinkType2() : 0x%08x\n", ret);
	return ret;
}
