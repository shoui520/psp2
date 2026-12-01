/*
 * np_ranking_memory.cpp: SceNpScoreGame mspace memory pool.
 */
#include "np_ranking_internal.h"

void *g_scoreMspace = NULL;
static SceUID s_scoreMemBlockId = -1;

int scoreMemInit(SceSize size)
{
	void *base;
	SceUID blockId = sceKernelAllocMemBlock("SceNpScoreGame", NP_SCORE_MEM_BLOCK_TYPE, size,
						NULL);
	int ret;

	if (blockId >= 0) {
		ret = sceKernelGetMemBlockBase(blockId, &base);
		if (ret >= 0) {
			void *mspace = sceClibMspaceCreate(base, size);
			if (mspace != NULL) {
				s_scoreMemBlockId = blockId;
				g_scoreMspace = mspace;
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

int scoreMemTerm(void)
{
	int ret = 0;

	if (g_scoreMspace != NULL) {
		sceClibMspaceIsHeapEmpty(g_scoreMspace);
		ret = sceClibMspaceDestroy(g_scoreMspace);
		if (ret < 0)
			return ret;
		g_scoreMspace = NULL;
	}
	if (s_scoreMemBlockId != -1) {
		sceKernelFreeMemBlock(s_scoreMemBlockId);
		s_scoreMemBlockId = -1;
	}
	return 0;
}

void *scoreMemAlloc(SceSize size)
{
	return sceClibMspaceMalloc(g_scoreMspace, size);
}

void scoreMemFree(void *ptr)
{
	sceClibMspaceFree(g_scoreMspace, ptr);
}
