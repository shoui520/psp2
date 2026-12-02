#include "wp_libc_internal.h"

#include <stddef.h>
#include <stdint.h>

extern void *memcpy(void *dst, const void *src, size_t n);
extern void *memset(void *dst, int c, size_t n);

#define WP_HEAP_MEMBLOCK_RW   0x0C20D060U
#define WP_DEFAULT_HEAP_SIZE  (32U * 1024U * 1024U)
#define WP_MIN_ALIGN          16U

typedef struct WpHeapBlock {
	size_t blockSize;
	size_t payloadOffset;
	int isFree;
	struct WpHeapBlock *next;
	struct WpHeapBlock *prev;
} WpHeapBlock;

typedef struct WpMspace {
	WpKernelLwMutexWork lock;
	uint8_t *base;
	size_t capacity;
	size_t currentInUse;
	size_t maxInUse;
	WpHeapBlock *head;
	int ownsMemBlock;
	SceUID memBlockUid;
} WpMspace;

static WpMspace sGlobalMspace;
static int sGlobalHeapReady = 0;

static size_t alignUp(size_t value, size_t align)
{
	return (value + align - 1U) & ~(align - 1U);
}

static void initMspaceInBuffer(WpMspace *ms, void *base, size_t capacity, int ownsMemBlock, SceUID uid)
{
	sceKernelCreateLwMutex(&ms->lock, "SceLibcHeap", 2U, 0, NULL);
	ms->base = (uint8_t *)base;
	ms->capacity = capacity;
	ms->currentInUse = 0U;
	ms->maxInUse = 0U;
	ms->ownsMemBlock = ownsMemBlock;
	ms->memBlockUid = uid;

	WpHeapBlock *initial = (WpHeapBlock *)ms->base;
	initial->blockSize = capacity;
	initial->payloadOffset = alignUp(sizeof(WpHeapBlock), WP_MIN_ALIGN);
	initial->isFree = 1;
	initial->next = NULL;
	initial->prev = NULL;
	ms->head = initial;
}

void wpLibcHeapInit(const WpLibcParam *param)
{
	if (sGlobalHeapReady)
		return;
	size_t heapSize = WP_DEFAULT_HEAP_SIZE;
	if (param && param->heapSizePtr && *param->heapSizePtr >= 0x10000U) {
		heapSize = *param->heapSizePtr;
		if (heapSize > 128U * 1024U * 1024U)
			heapSize = 128U * 1024U * 1024U;
	}
	heapSize = alignUp(heapSize, 4096U);
	SceUID uid = sceKernelAllocMemBlock("SceLibcHeap", WP_HEAP_MEMBLOCK_RW, (int)heapSize, NULL);
	if (uid < 0)
		return;
	void *base = NULL;
	if (sceKernelGetMemBlockBase(uid, &base) < 0 || !base) {
		sceKernelFreeMemBlock(uid);
		return;
	}
	initMspaceInBuffer(&sGlobalMspace, base, heapSize, 1, uid);
	sGlobalHeapReady = 1;
}

static void ensureGlobalHeap(void)
{
	if (!sGlobalHeapReady)
		wpLibcHeapInit(NULL);
}

static WpHeapBlock *blockFromPayload(void *ptr)
{
	if (!ptr)
		return NULL;
	uintptr_t *backPtr = ((uintptr_t *)ptr) - 1;
	return (WpHeapBlock *)(*backPtr);
}

void *mspace_create(void *base, size_t capacity)
{
	if (!base || capacity <= sizeof(WpMspace) + sizeof(WpHeapBlock) + 64U)
		return NULL;
	WpMspace *ms = (WpMspace *)base;
	size_t hdrBytes = alignUp(sizeof(WpMspace), WP_MIN_ALIGN);
	initMspaceInBuffer(ms, ((uint8_t *)base) + hdrBytes, capacity - hdrBytes, 0, -1);
	return ms;
}

int mspace_destroy(void *mspace)
{
	WpMspace *ms = (WpMspace *)mspace;
	if (!ms)
		return -1;
	sceKernelDeleteLwMutex(&ms->lock);
	if (ms->ownsMemBlock && ms->memBlockUid >= 0)
		sceKernelFreeMemBlock(ms->memBlockUid);
	return 0;
}

void *mspace_memalign(void *mspace, size_t boundary, size_t size)
{
	WpMspace *ms = (WpMspace *)mspace;
	if (!ms)
		return NULL;
	if (boundary < WP_MIN_ALIGN)
		boundary = WP_MIN_ALIGN;
	if ((boundary & (boundary - 1U)) != 0U)
		return NULL;
	if (size == 0U)
		size = 1U;

	sceKernelLockLwMutex(&ms->lock, 1, NULL);
	WpHeapBlock *cur = ms->head;
	void *allocPtr = NULL;

	while (cur) {
		if (cur->isFree) {
			uintptr_t blockStart = (uintptr_t)cur;
			uintptr_t minPayload = blockStart + sizeof(WpHeapBlock) + sizeof(uintptr_t);
			uintptr_t alignedPayload = alignUp(minPayload, boundary);
			size_t headerSpan = alignedPayload - blockStart;
			size_t totalNeeded = alignUp(headerSpan + size, WP_MIN_ALIGN);

			if (cur->blockSize >= totalNeeded) {
				size_t remainder = cur->blockSize - totalNeeded;
				if (remainder >= sizeof(WpHeapBlock) + 32U) {
					WpHeapBlock *split = (WpHeapBlock *)(blockStart + totalNeeded);
					split->blockSize = remainder;
					split->payloadOffset = alignUp(sizeof(WpHeapBlock), WP_MIN_ALIGN);
					split->isFree = 1;
					split->next = cur->next;
					split->prev = cur;
					if (cur->next)
						cur->next->prev = split;
					cur->next = split;
					cur->blockSize = totalNeeded;
				}
				cur->isFree = 0;
				cur->payloadOffset = headerSpan;
				uintptr_t *backPtr = ((uintptr_t *)alignedPayload) - 1;
				*backPtr = blockStart;
				ms->currentInUse += cur->blockSize;
				if (ms->currentInUse > ms->maxInUse)
					ms->maxInUse = ms->currentInUse;
				allocPtr = (void *)alignedPayload;
				break;
			}
		}
		cur = cur->next;
	}

	sceKernelUnlockLwMutex(&ms->lock, 1);
	return allocPtr;
}

void *mspace_malloc(void *mspace, size_t size)
{
	return mspace_memalign(mspace, WP_MIN_ALIGN, size);
}

void *mspace_calloc(void *mspace, size_t nelem, size_t size)
{
	size_t total = nelem * size;
	if (nelem != 0U && total / nelem != size)
		return NULL;
	void *ptr = mspace_malloc(mspace, total);
	if (ptr)
		memset(ptr, 0, total);
	return ptr;
}

void mspace_free(void *mspace, void *ptr)
{
	WpMspace *ms = (WpMspace *)mspace;
	if (!ms || !ptr)
		return;
	sceKernelLockLwMutex(&ms->lock, 1, NULL);
	WpHeapBlock *blk = blockFromPayload(ptr);
	if (blk && !blk->isFree) {
		blk->isFree = 1;
		if (ms->currentInUse >= blk->blockSize)
			ms->currentInUse -= blk->blockSize;
		else
			ms->currentInUse = 0U;

		if (blk->next && blk->next->isFree) {
			WpHeapBlock *nextBlk = blk->next;
			blk->blockSize += nextBlk->blockSize;
			blk->next = nextBlk->next;
			if (nextBlk->next)
				nextBlk->next->prev = blk;
		}
		if (blk->prev && blk->prev->isFree) {
			WpHeapBlock *prevBlk = blk->prev;
			prevBlk->blockSize += blk->blockSize;
			prevBlk->next = blk->next;
			if (blk->next)
				blk->next->prev = prevBlk;
		}
	}
	sceKernelUnlockLwMutex(&ms->lock, 1);
}

size_t mspace_malloc_usable_size(void *ptr)
{
	if (!ptr)
		return 0U;
	WpHeapBlock *blk = blockFromPayload(ptr);
	if (!blk || blk->blockSize <= blk->payloadOffset)
		return 0U;
	return blk->blockSize - blk->payloadOffset;
}

void *mspace_reallocalign(void *mspace, void *ptr, size_t size, size_t boundary)
{
	if (!ptr)
		return mspace_memalign(mspace, boundary, size);
	if (size == 0U) {
		mspace_free(mspace, ptr);
		return NULL;
	}
	size_t oldUsable = mspace_malloc_usable_size(ptr);
	void *fresh = mspace_memalign(mspace, boundary, size);
	if (!fresh)
		return NULL;
	size_t copyLen = oldUsable < size ? oldUsable : size;
	memcpy(fresh, ptr, copyLen);
	mspace_free(mspace, ptr);
	return fresh;
}

void *mspace_realloc(void *mspace, void *ptr, size_t size)
{
	return mspace_reallocalign(mspace, ptr, size, WP_MIN_ALIGN);
}

int mspace_malloc_stats(void *mspace, WpMallocManagedSize *mmsize)
{
	WpMspace *ms = (WpMspace *)mspace;
	if (!ms || !mmsize)
		return -1;
	sceKernelLockLwMutex(&ms->lock, 1, NULL);
	mmsize->currentSystemSize = ms->capacity;
	mmsize->maxSystemSize = ms->capacity;
	mmsize->currentInuseSize = ms->currentInUse;
	mmsize->maxInuseSize = ms->maxInUse;
	sceKernelUnlockLwMutex(&ms->lock, 1);
	return 0;
}

int mspace_malloc_stats_fast(void *mspace, WpMallocManagedSize *mmsize)
{
	return mspace_malloc_stats(mspace, mmsize);
}

int mspace_is_heap_empty(void *mspace)
{
	WpMspace *ms = (WpMspace *)mspace;
	if (!ms)
		return 1;
	return ms->currentInUse == 0U ? 1 : 0;
}

void *malloc(size_t size)
{
	ensureGlobalHeap();
	return mspace_malloc(&sGlobalMspace, size);
}

void *calloc(size_t nelem, size_t size)
{
	ensureGlobalHeap();
	return mspace_calloc(&sGlobalMspace, nelem, size);
}

void *realloc(void *ptr, size_t size)
{
	ensureGlobalHeap();
	return mspace_realloc(&sGlobalMspace, ptr, size);
}

void *memalign(size_t boundary, size_t size)
{
	ensureGlobalHeap();
	return mspace_memalign(&sGlobalMspace, boundary, size);
}

void *reallocalign(void *ptr, size_t size, size_t boundary)
{
	ensureGlobalHeap();
	return mspace_reallocalign(&sGlobalMspace, ptr, size, boundary);
}

void free(void *ptr)
{
	if (!sGlobalHeapReady || !ptr)
		return;
	mspace_free(&sGlobalMspace, ptr);
}

size_t malloc_usable_size(void *ptr)
{
	return mspace_malloc_usable_size(ptr);
}

int malloc_stats(WpMallocManagedSize *mmsize)
{
	ensureGlobalHeap();
	return mspace_malloc_stats(&sGlobalMspace, mmsize);
}

int malloc_stats_fast(WpMallocManagedSize *mmsize)
{
	ensureGlobalHeap();
	return mspace_malloc_stats_fast(&sGlobalMspace, mmsize);
}
