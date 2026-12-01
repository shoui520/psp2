/*
 * np_tus_memory.cpp: SceNpTusGame mspace memory pool and per-request allocation tracker.
 */
#include "np_tus_internal.h"

void *g_tusMspace = NULL;
static SceUID s_tusMemBlockId = -1;

int tusMemInit(SceSize size)
{
	void *base;
	SceUID blockId = sceKernelAllocMemBlock("SceNpTusGame", NP_TUS_MEM_BLOCK_TYPE, size, NULL);
	int ret;

	if (blockId >= 0) {
		ret = sceKernelGetMemBlockBase(blockId, &base);
		if (ret >= 0) {
			void *mspace = sceClibMspaceCreate(base, size);
			if (mspace != NULL) {
				s_tusMemBlockId = blockId;
				g_tusMspace = mspace;
				return 0;
			}
			ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		}
	} else {
		ret = blockId;
	}

	if (blockId != -1)
		sceKernelFreeMemBlock(blockId);
	return ret;
}

int tusMemTerm(void)
{
	int ret = 0;

	if (g_tusMspace != NULL) {
		sceClibMspaceIsHeapEmpty(g_tusMspace);
		ret = sceClibMspaceDestroy(g_tusMspace);
		if (ret < 0)
			return ret;
		g_tusMspace = NULL;
	}
	if (s_tusMemBlockId != -1) {
		sceKernelFreeMemBlock(s_tusMemBlockId);
		s_tusMemBlockId = -1;
	}
	return 0;
}

void *tusMemAlloc(SceSize size)
{
	return sceClibMspaceMalloc(g_tusMspace, size);
}

void tusMemFree(void *ptr)
{
	sceClibMspaceFree(g_tusMspace, ptr);
}

int tusTrackAlloc(NpTusRequestCtx *req, void *ptr)
{
	NpTusAllocNode *node;
	int ret;

	if (ptr == NULL)
		return 0;

	node = (NpTusAllocNode *)sceClibMspaceMalloc(g_tusMspace, sizeof(NpTusAllocNode));
	if (node != NULL) {
		ret = sceKernelLockLwMutex(&g_tusListMutex, 1, NULL);
		if (ret >= 0) {
			node->ptr = ptr;
			node->next = req->allocList;
			req->allocList = node;
			sceKernelUnlockLwMutex(&g_tusListMutex, 1);
			return 0;
		}
	} else {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
	}

	if (node != NULL)
		sceClibMspaceFree(g_tusMspace, node);
	return ret;
}
