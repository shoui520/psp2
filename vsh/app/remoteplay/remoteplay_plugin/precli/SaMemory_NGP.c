/* The PREMO client's memory: a heap in a block of its own and physically contiguous blocks. */
#include <std/string.h>
#include <kernel/sysmem.h>
#include <libkernel/libkernel.h>
#include "sa.h"

#define SA_MEM_ALIGN	0x100000

static int s_refCount;
static SceUID s_heapBlock = -1;
static void *s_heap;

void SaMemFreeBlock(SceUID block)
{
	sceKernelFreeMemBlock(block);
}

void *SaMemAllocBlock(const char *name, SceSize *size, int physical, int arg, SceUID *block)
{
	SceSize blockSize = *size;
	void *base = NULL;
	SceKernelMemBlockType type = SCE_KERNEL_MEMBLOCK_TYPE_USER_RW;
	SceKernelAllocMemBlockOpt opt;

	if (physical == 1) {
		type = SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_NC_RW;
		blockSize = (blockSize + SA_MEM_ALIGN - 1) & -SA_MEM_ALIGN;
	}

	sce_paf_memset(&opt, 0, sizeof(opt));
	opt.size = sizeof(opt);

	SceUID id = sceKernelAllocMemBlock(name, type, blockSize, &opt);
	if (id >= 0) {
		*block = id;
		*size = blockSize;
		if (sceKernelGetMemBlockBase(*block, &base) < 0) {
			sceKernelFreeMemBlock(*block);
			base = NULL;
		}
	}
	return base;
}

void SaMemTerm(void)
{
	if (--s_refCount == 0) {
		if (s_heap != NULL) {
			sceClibMspaceDestroy(s_heap);
			s_heap = NULL;
		}
		if (s_heapBlock != -1) {
			sceKernelFreeMemBlock(s_heapBlock);
			s_heapBlock = -1;
		}
	}
}

static inline void *AllocHeapBlock(SceSize size)
{
	void *base = NULL;
	SceKernelAllocMemBlockOpt opt;

	sce_paf_memset(&opt, 0, sizeof(opt));
	opt.size = sizeof(opt);

	SceUID id = sceKernelAllocMemBlock("SceRemotePlaySaMem", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW,
					   size, &opt);
	if (id >= 0) {
		s_heapBlock = id;
		if (sceKernelGetMemBlockBase(id, &base) < 0) {
			sceKernelFreeMemBlock(s_heapBlock);
			base = NULL;
		}
	}
	return base;
}

int SaMemInit(SceSize size)
{
	int ret = 0;

	if (s_refCount++ == 0) {
		void *base = AllocHeapBlock(size);

		if (base == NULL) {
			ret = PREMO_ERROR_NO_MEMORY;
			SaMemTerm();
		} else {
			s_heap = sceClibMspaceCreate(base, size);
			if (s_heap == NULL) {
				ret = PREMO_ERROR_NO_MEMORY;
				SaMemTerm();
			}
		}
	}
	return ret;
}

static inline void GetHeapStats(struct MspaceStats *stats)
{
	if (s_heap != NULL)
		sceClibMspaceMallocStatsFast(s_heap, stats);
}

void *SaMemAlloc(int64_t size)
{
	struct MspaceStats stats;

	if (s_heap == NULL)
		return NULL;

	void *ptr = sceClibMspaceMalloc(s_heap, size);
	GetHeapStats(&stats);
	if (ptr == NULL) {
		struct MspaceStats failStats;

		GetHeapStats(&failStats);
	}
	return ptr;
}

void SaMemFree(void *ptr)
{
	if (s_heap != NULL)
		sceClibMspaceFree(s_heap, ptr);
}
