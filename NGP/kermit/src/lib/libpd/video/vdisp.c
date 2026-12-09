/*
 * NGP/kermit/src/lib/libpd/video/vdisp.c
 *
 * Decoded video frame presentation helper over SceDisplay.
 */

#include "libpd.h"

int pdVnzVideoDisplayFrame(void *fbBase, SceUInt32 width, SceUInt32 height, SceUInt32 pitch)
{
	SceDisplayFrameBuf fb;

	if (fbBase == SCE_NULL)
		return SCE_PD_ERROR_INVALID_ARG;

	memset(&fb, 0, sizeof(fb));
	fb.size        = sizeof(fb);
	fb.base        = fbBase;
	fb.pitch       = pitch;
	fb.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
	fb.width       = width;
	fb.height      = height;

	int ret = sceDisplaySetFrameBuf(&fb, SCE_DISPLAY_SETBUF_NEXTFRAME);
	if (ret < 0)
		PD_LOG_ERR("video/vdisp.c", 72, "sceDisplaySetFrameBuf() ret=0x%08x\n", ret);
	return ret;
}
