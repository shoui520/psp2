/*
 * SceNpMatching2: the library's heap. Init takes one memory block of the pool size the title asked
 * for and runs a mspace over it; every allocation of the library, operator new included, comes
 * from it.
 */

#include <kernel/libkernel.h>
#include <kernel/sysmem/memblock.h>
#include <libkernel/libkernel.h>
#include "np_matching2_internal.h"

/* sceClibMspaceMallocStats writes four words past the ones it is known for */
struct NpMatching2MspaceStats {
	struct MspaceStats stats;
	SceUInt32 reserved[4];
};

static SceUID s_memBlockId = -1;
static void *s_mspace = NULL;
static bool s_initialized = false;

static int createPool(SceSize poolSize)
{
	SceUID memBlockId;
	void *base;
	void *mspace;
	int ret;

	memBlockId = sceKernelAllocMemBlock("SceNpMatching2", NP_MATCHING2_MEMBLOCK_TYPE, poolSize,
		NULL);
	if (memBlockId == -1) {
		ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
		goto error;
	}
	if (memBlockId < 0) {
		ret = memBlockId;
		goto error;
	}
	ret = sceKernelGetMemBlockBase(memBlockId, &base);
	if (ret < 0)
		goto error;
	mspace = sceClibMspaceCreate(base, poolSize);
	if (mspace == NULL) {
		ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
		goto error;
	}
	s_memBlockId = memBlockId;
	s_mspace = mspace;
	return 0;

error:
	if (memBlockId != -1)
		sceKernelFreeMemBlock(memBlockId);
	return ret;
}

int npMatching2MemoryInit(SceSize poolSize)
{
	int ret;

	if (s_initialized == true)
		return NP_MATCHING2_ERROR_BAD_STATE;
	if (poolSize == 0)
		return NP_MATCHING2_ERROR_BAD_STATE;
	ret = createPool(poolSize);
	if (ret < 0)
		return ret;
	s_initialized = true;
	return 0;
}

static void destroyPool(void)
{
	if (s_mspace != NULL) {
		if (!sceClibMspaceIsHeapEmpty(s_mspace)) {
			/* leaked: the use is read for the debug build's report */
			SceNpMatching2MemoryInfo memInfo = { 0 };

			npMatching2MemoryGetInfo(&memInfo);
		}
		sceClibMspaceDestroy(s_mspace);
		s_mspace = NULL;
	}
	if (s_memBlockId != -1) {
		sceKernelFreeMemBlock(s_memBlockId);
		s_memBlockId = -1;
	}
}

int npMatching2MemoryTerm(void)
{
	if (!s_initialized)
		return NP_MATCHING2_ERROR_BAD_STATE;
	s_initialized = false;
	destroyPool();
	return 0;
}

void *npMatching2Malloc(SceSize size)
{
	if (!s_initialized)
		return NULL;
	return sceClibMspaceMalloc(s_mspace, size);
}

void npMatching2Free(void *ptr)
{
	if (s_initialized)
		sceClibMspaceFree(s_mspace, ptr);
}

int npMatching2MemoryGetInfo(SceNpMatching2MemoryInfo *memInfo)
{
	struct NpMatching2MspaceStats mspaceStats;
	int ret;

	if (memInfo == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	ret = sceClibMspaceMallocStats(s_mspace, &mspaceStats.stats);
	if (ret < 0)
		return ret;
	memInfo->maxMemUsage = mspaceStats.stats.peakInUse;
	memInfo->totalMemSize = mspaceStats.stats.capacity;
	memInfo->curMemUsage = mspaceStats.stats.currentInUse;
	return 0;
}

void *npMatching2Realloc(void *ptr, SceSize size)
{
	return sceClibMspaceRealloc(s_mspace, ptr, size);
}

int npMatching2AllocZero(SceSize size, void **ptr)
{
	if (ptr == NULL)
		return NP_MATCHING2_ERROR_NULL_OUTPUT;
	*ptr = sceClibMspaceMalloc(s_mspace, size);
	if (*ptr == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	sceClibMemset(*ptr, 0, size);
	return 0;
}

void *operator new(size_t size)
{
	return npMatching2Malloc(size);
}

void operator delete(void *ptr)
{
	if (ptr != NULL)
		npMatching2Free(ptr);
}
