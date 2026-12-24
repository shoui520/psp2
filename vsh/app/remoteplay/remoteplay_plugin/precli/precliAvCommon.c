/* The memory the decoders share. */
#include <codecengine.h>
#include "precli.h"

#define AV_MEMORY_SIZE	0x500000

static SceUID s_memBlock = -1;
SceUID g_precliCodecBlock = -1;

void precliAvTerm(void)
{
	if (g_precliCodecBlock != -1) {
		sceCodecEngineCloseUnmapMemBlock(g_precliCodecBlock);
		g_precliCodecBlock = -1;
	}
	if (s_memBlock != -1) {
		SaMemFreeBlock(s_memBlock);
		s_memBlock = -1;
	}
}

int precliAvInit(void)
{
	SceSize size = AV_MEMORY_SIZE;
	int ret;

	void *memory = SaMemAllocBlock("SceRemotePlayAvCommon", &size, 1, 0, &s_memBlock);
	if (memory == NULL)
		return PREMO_ERROR_NO_MEMORY;

	ret = sceCodecEngineOpenUnmapMemBlock(memory, size);
	if (ret < 0)
		precliAvTerm();
	else
		g_precliCodecBlock = ret;
	return ret;
}

void precliAvTrace(void)
{
}
