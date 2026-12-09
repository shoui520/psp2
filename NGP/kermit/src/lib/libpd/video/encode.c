/*
 * NGP/kermit/src/lib/libpd/video/encode.c
 *
 * Hardware AVC video encoder wrapper over SceVideoenc & SceCodecEngine.
 */

#include "libpd.h"

static SceUID s_encMemUid = -1;
static SceUID s_encCeUid  = -1;

int pdVnzVideoEncodeInit(SceUInt32 codecType)
{
	SceUInt32 initParam[4];
	int ret;

	memset(initParam, 0, sizeof(initParam));
	s_encMemUid = sceKernelAllocMemBlock("VnzEncMem",
	                                     SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_NC_RW,
	                                     0x400000u, SCE_NULL);
	if (s_encMemUid >= 0) {
		void *base = SCE_NULL;
		if (sceKernelGetMemBlockBase(s_encMemUid, &base) >= 0)
			s_encCeUid = sceCodecEngineOpenUnmapMemBlock(base, 0x400000u);
	}

	ret = sceVideoencInitLibraryWithUnmapMem(codecType, initParam);
	if (ret < 0)
		PD_LOG_ERR("video/encode.c", 120, "sceVideoencInitLibraryWithUnmapMem() ret=0x%08x\n", ret);
	return ret;
}

int pdVnzVideoEncodeTerm(SceUInt32 codecType)
{
	int ret = sceVideoencTermLibrary(codecType);
	if (s_encCeUid >= 0)  { sceCodecEngineCloseUnmapMemBlock(s_encCeUid); s_encCeUid = -1; }
	if (s_encMemUid >= 0) { sceKernelFreeMemBlock(s_encMemUid); s_encMemUid = -1; }
	return ret;
}
