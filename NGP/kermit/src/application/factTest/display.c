/*
 * NGP/kermit/src/application/factTest/display.c
 *
 * Display framebuffer restoration and solid fill helper routines.
 */

#include "factTest.h"

int displayBringBackNormalDisp(void)
{
	int ret;

	if (g_factFbParam[0].base == SCE_NULL)
		return -1;

	ret = pdLibDispSetFrameBuf(&g_factFbParam[0], sizeof(SceDisplayFrameBuf),
	                           g_factFbParam[0].base, 960, SCE_DISPLAY_PIXELFORMAT_A8B8G8R8);
	if (ret < 0) {
		PD_LOG_ERR("display.c", 32, "pdLibDispSetFrameBuf(), ret=0x%08x\n", ret);
		return ret;
	}

	ret = sceDisplaySetFrameBuf(&g_factFbParam[0], SCE_DISPLAY_SETBUF_NEXTFRAME);
	if (ret < 0) {
		PD_LOG_ERR("display.c", 38, "sceDisplaySetFrameBuf(), ret=0x%08x\n", ret);
		return ret;
	}

	sceDisplayWaitVblankStart();
	return pdTestSetCurrentFrameBuffer(g_factFbParam[0].base);
}

int displayClearScreen(SceUInt32 argb)
{
	void *fb = pdTestGetCurrentFrameBuffer();
	if (fb == SCE_NULL)
		return -1;
	return pdLibDispFillColor(fb, 960, 544, 960, argb);
}
