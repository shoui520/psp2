/*
 * NGP/kermit/src/application/factTest/display.c
 *
 * Normal framebuffer restoration and test-pattern display helpers for Sony's
 * SDK 4.00 PlayStation Vita factory test application.
 */

#include "factTest.h"

int displayBringBackNormalDisp(void)
{
	SceDisplayFrameBuf fb;
	int ret;

	fb.size = sizeof(fb);
	fb.base = g_factFbParam[0].base;
	fb.pitch = 960;
	fb.pixelformat = 0;
	fb.width = 960;
	fb.height = 544;

	ret = sceDisplaySetFrameBuf(&fb, SCE_DISPLAY_SETBUF_NEXTFRAME);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "display.c", 123, ret);
	return ret;
}

int displayShowPatternFb(void)
{
	PdDrawSurface surf;
	SceDisplayFrameBuf fb;
	int ret;

	surf.fb = g_factFbParam[1].base;
	surf.height = 544;
	surf.width = 960;
	surf.pitch = 960;

	ret = pdLibDrawTestPattern(&surf);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "display.c", 160, ret);
		return ret;
	}

	fb.size = sizeof(fb);
	fb.base = g_factFbParam[1].base;
	fb.pitch = 960;
	fb.pixelformat = 0;
	fb.width = 960;
	fb.height = 544;

	ret = sceDisplaySetFrameBuf(&fb, SCE_DISPLAY_SETBUF_NEXTFRAME);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "display.c", 173, ret);
	return ret;
}

int displayClearScreen(SceUInt32 argb)
{
	(void)argb;
	return 0;
}
