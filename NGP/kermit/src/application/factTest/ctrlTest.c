/*
 * NGP/kermit/src/application/factTest/ctrlTest.c
 *
 * Interactive button matrix & dual analog stick visual inspection test (cmd 0x0E).
 */

#include "factTest.h"

int pdTestCtrlRun(void)
{
	SceCtrlData pad;
	SceUInt32 seenMask = 0;
	const SceUInt32 requiredMask =
		SCE_CTRL_UP | SCE_CTRL_DOWN | SCE_CTRL_LEFT | SCE_CTRL_RIGHT |
		SCE_CTRL_TRIANGLE | SCE_CTRL_CIRCLE | SCE_CTRL_CROSS | SCE_CTRL_SQUARE |
		SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER | SCE_CTRL_START | SCE_CTRL_SELECT;
	void *fb = pdTestGetCurrentFrameBuffer();
	char line[96];

	PD_LOG_DBG("ctrlTest.c", 40, "pdTestCtrlRun() start\n");
	sceCtrlSetSamplingMode(1); /* SCE_CTRL_MODE_ANALOG */

	for (;;) {
		memset(&pad, 0, sizeof(pad));
		if (sceCtrlPeekBufferPositive(0, &pad, 1) > 0) {
			seenMask |= pad.buttons;

			if (fb != SCE_NULL) {
				pdLibDispFillColor(fb, 960, 544, 960, 0xFF001810u);
				pdLibFontDrawString(fb, 32, 32, 0xFFFFFFFFu, "CONTROLLER TEST (START+SELECT to exit)");
				snprintf(line, sizeof(line), "Buttons: 0x%08x  Tested: 0x%08x",
				         (unsigned)pad.buttons, (unsigned)(seenMask & requiredMask));
				pdLibFontDrawString(fb, 32, 96, 0xFF00FF00u, line);
				snprintf(line, sizeof(line), "LStick: (%3u, %3u)   RStick: (%3u, %3u)",
				         (unsigned)pad.lx, (unsigned)pad.ly,
				         (unsigned)pad.rx, (unsigned)pad.ry);
				pdLibFontDrawString(fb, 32, 144, 0xFFFFFF00u, line);
				sceDisplayWaitVblankStart();
			}

			if ((pad.buttons & (SCE_CTRL_START | SCE_CTRL_SELECT)) ==
			    (SCE_CTRL_START | SCE_CTRL_SELECT)) {
				break;
			}
			if ((seenMask & requiredMask) == requiredMask) {
				pdTestDisplayMessage("CONTROLLER TEST", "ALL BUTTONS PASS!");
				sceKernelDelayThread(500000);
				break;
			}
		}
		sceKernelDelayThread(16000);
	}
	return 0;
}
