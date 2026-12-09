/*
 * NGP/kermit/src/application/factTest/displayTest.c
 *
 * LCD / OLED inspection patterns, solid color checks, sweep2 aging pattern,
 * brightness/color-space controls, and LED blink test thread.
 */

#include "factTest.h"

static SceUID s_ledBlinkTid = -1;
static volatile int s_ledBlinkActive = 0;

static int _pdTestLedBlinkThread(SceSize args, void *argp)
{
	(void)args;
	(void)argp;
	PD_LOG_DBG("displayTest.c", 48, "_pdTestLedBlink Thread Start\n");

	while (s_ledBlinkActive) {
		pdLibLedSetAllOn();
		sceKernelDelayThread(300000);
		pdLibLedSetAllOff();
		sceKernelDelayThread(300000);
	}
	return 0;
}

int pdTestLedBlinkStart(void)
{
	if (s_ledBlinkTid >= 0)
		return 0;
	s_ledBlinkActive = 1;
	s_ledBlinkTid = sceKernelCreateThread("_pdTestLedBlink", _pdTestLedBlinkThread,
	                                      0x70, 0x4000, 0, 0, SCE_NULL);
	if (s_ledBlinkTid < 0)
		return s_ledBlinkTid;
	return sceKernelStartThread(s_ledBlinkTid, 0, SCE_NULL);
}

int pdTestLedBlinkStop(void)
{
	if (s_ledBlinkTid < 0)
		return 0;
	s_ledBlinkActive = 0;
	sceKernelWaitThreadEnd(s_ledBlinkTid, SCE_NULL, SCE_NULL);
	sceKernelDeleteThread(s_ledBlinkTid);
	s_ledBlinkTid = -1;
	return pdLibLedSetAllOff();
}

int pdTestDisplayBlack(void)
{
	void *fb = pdTestGetCurrentFrameBuffer();
	int ret;

	if (fb == SCE_NULL)
		return -1;
	ret = pdLibDispFillColor(fb, 960, 544, 960, 0xFF000000u);
	sceDisplayWaitVblankStart();
	PD_LOG_DBG("displayTest.c", 110, "Finish drawing Black Screen : 0x%08x\n", ret);
	return ret;
}

int pdTestDisplaySweep2(void)
{
	void *fb = pdTestGetCurrentFrameBuffer();
	int ret;

	if (fb == SCE_NULL)
		return -1;
	ret = pdLibPatternDraw(fb, 4, 0);
	sceDisplayWaitVblankStart();
	PD_LOG_DBG("displayTest.c", 128, "Finish drawing Sweep2 : 0x%08x\n", ret);
	return ret;
}

int pdTestDisplayPattern(int patternId)
{
	void *fb = pdTestGetCurrentFrameBuffer();
	int ret;

	if (fb == SCE_NULL)
		return -1;
	ret = pdLibPatternDraw(fb, patternId, 0);
	sceDisplayWaitVblankStart();
	return ret;
}

int pdTestDisplayColorCheck(void)
{
	static const SceUInt32 colors[] = {
		0xFF0000FFu, /* Red (ABGR) */
		0xFF00FF00u, /* Green */
		0xFFFF0000u, /* Blue */
		0xFFFFFFFFu, /* White */
		0xFF000000u  /* Black */
	};
	void *fb = pdTestGetCurrentFrameBuffer();
	int i;

	if (fb == SCE_NULL)
		return -1;

	for (i = 0; i < 5; i++) {
		pdLibDispFillColor(fb, 960, 544, 960, colors[i]);
		sceDisplayWaitVblankStart();
		pdTestWaitKeyCtrlNum(SCE_CTRL_CIRCLE, 1);
	}
	return 0;
}

int pdTestDisplayJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                        SceUInt8 *outBuf, SceSize *outLen)
{
	int ret = 0;

	(void)outBuf;
	if (outLen != SCE_NULL)
		*outLen = 0;

	switch (cmd & 0xFFu) {
	case 0x01:
		ret = pdTestDisplayBlack();
		break;
	case 0x02:
		ret = pdTestDisplaySweep2();
		break;
	case 0x03:
		ret = pdTestDisplayPattern((inBuf != SCE_NULL && inLen >= 1) ? inBuf[0] : 0);
		break;
	case 0x04:
		if (inBuf != SCE_NULL && inLen >= 1)
			ret = pdLibDispSetBrightness(inBuf[0]);
		break;
	case 0x05:
		if (inBuf != SCE_NULL && inLen >= 1)
			ret = pdLibDispSetColorSpace(inBuf[0]);
		break;
	case 0x06:
		ret = pdTestLedBlinkStart();
		break;
	case 0x07:
		ret = pdTestLedBlinkStop();
		break;
	default:
		ret = -1;
		break;
	}
	return ret;
}
