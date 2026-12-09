/*
 * NGP/kermit/src/application/factTest/receivingTest.c
 *
 * LCD Incoming Quality Control (IQC) self-test & visual screen cycle (cmd 0x16).
 */

#include "factTest.h"

int pdTestReceivingRun(void)
{
	void *fb = pdTestGetCurrentFrameBuffer();
	int i;

	PD_LOG_DBG("receivingTest.c", 42, "SelfTest OK\n");
	if (fb != SCE_NULL) {
		pdLibDispFillColor(fb, 960, 544, 960, 0xFF002000u);
		pdLibFontDrawString(fb, 48, 64,  0xFFFFFFFFu, "LCD IQC");
		pdLibFontDrawString(fb, 48, 128, 0xFF00FF00u, "SelfTest OK");
		pdLibFontDrawString(fb, 48, 200, 0xFFFFFF00u, "o button : next screen ");
		sceDisplayWaitVblankStart();
	}

	if (pdTestWaitKeyCtrlNum(SCE_CTRL_CIRCLE, 1) < 0) {
		PD_LOG_ERR("receivingTest.c", 60, "pdLibCtrlDevWaitInputKey = 0x%08x\n", -1);
		return -1;
	}

	for (i = 0; i < 6; i++) {
		pdTestDisplayPattern(i);
		pdTestWaitKeyCtrlNum(SCE_CTRL_CIRCLE, 1);
	}
	return 0;
}
