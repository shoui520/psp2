/*
 * NGP/kermit/src/lib/libpd/video/decode.c
 *
 * Hardware AVC video decoder wrapper over SceVideodec.
 */

#include "libpd.h"

int pdVnzVideoDecodeInit(SceUInt32 codecType)
{
	SceUInt32 initInfo[4];
	int ret;

	memset(initInfo, 0, sizeof(initInfo));
	initInfo[0] = sizeof(initInfo);
	ret = sceVideodecInitLibraryInternal(codecType, initInfo);
	if (ret < 0)
		PD_LOG_ERR("video/decode.c", 85, "sceVideodecInitLibraryInternal() ret=0x%08x\n", ret);
	return ret;
}

int pdVnzVideoDecodeTerm(SceUInt32 codecType)
{
	return sceVideodecTermLibrary(codecType);
}
