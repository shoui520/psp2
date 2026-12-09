/*
 * NGP/kermit/src/lib/libpd/video/m4v_decode.c
 *
 * Hardware MPEG-4 Part 2 video decoder wrapper over SceVideodec.
 */

#include "libpd.h"

#define SCE_VIDEODEC_TYPE_MPEG4 0x1002u

int pdVnzM4vDecodeInit(void)
{
	SceUInt32 initInfo[4];
	int ret;

	memset(initInfo, 0, sizeof(initInfo));
	initInfo[0] = sizeof(initInfo);
	ret = sceVideodecInitLibraryInternal(SCE_VIDEODEC_TYPE_MPEG4, initInfo);
	if (ret < 0)
		PD_LOG_ERR("video/m4v_decode.c", 60, "sceVideodecInitLibraryInternal() ret=0x%08x\n", ret);
	return ret;
}

int pdVnzM4vDecodeTerm(void)
{
	return sceVideodecTermLibrary(SCE_VIDEODEC_TYPE_MPEG4);
}
