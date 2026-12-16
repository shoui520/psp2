/*
 * SceStoreCheckoutPlugin: static libSceNpCommon heap wrappers
 * (0x81075724..0x81075750) used by statically linked np_utility/memory.c.
 */
#include <stddef.h>
#include <scetypes.h>

extern void *sceClibMspaceMalloc(void *mspace, SceSize size);
extern void sceClibMspaceFree(void *mspace, void *ptr);
extern int _vshSblAimgrGetPscode(void *outPscode);

void *g_npCommonHeap = (void *)-1;

void *sceNpCommonMallocNpServerName(SceSize size)
{
	return sceClibMspaceMalloc(g_npCommonHeap, size);
}

void sceNpCommonFreeNpServerName(void *ptr)
{
	sceClibMspaceFree(g_npCommonHeap, ptr);
}

int vshSblAimgrGetPscode(void *outPscode)
{
	return _vshSblAimgrGetPscode(outPscode);
}
