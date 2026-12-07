/*
 * SceSulpha lock-free fixed-size pool and coalescing heap allocator.
 */

#include "sulpha_internal.h"

SceInt32 sulphaPoolGetNeededMemory(SceInt32 count, SceUInt32 elemSize,
				   SceUInt32 align, SceUInt32 *outSize)
{
	SceUInt32 stride = (elemSize + align + 3U) & ~(align - 1U);
	*outSize = (SceUInt32)count * stride;
	return 0;
}

SceInt32 sulphaPoolInit(SulphaFixedPool *pool, void *buf, SceInt32 count,
			SceUInt32 elemSize, SceUInt32 align)
{
	SceUInt32 stride = (elemSize + align + 3U) & ~(align - 1U);

	pool->head.ptr = NULL;
	pool->head.tag = 0;
	pool->base = buf;
	pool->capacity = count;
	pool->stride = stride;
	pool->align = align;
	pool->usedCount = 0;

	if (buf != NULL && count > 0) {
		SceUInt8 *slot = (SceUInt8 *)buf;
		for (SceInt32 i = 0; i < count; i++) {
			*(void **)slot = pool->head.ptr;
			pool->head.ptr = slot;
			slot += stride;
		}
	}
	return 0;
}

SceInt32 sulphaPoolShutdown(SulphaFixedPool *pool)
{
	pool->base = NULL;
	return 0;
}

SceInt32 sulphaPoolIsValid(const SulphaFixedPool *pool)
{
	return (pool->base != NULL) ? 0 : SULPHA_ERROR_INTERNAL;
}

void *sulphaPoolAlloc(SulphaFixedPool *pool)
{
	void *headPtr;
	SceUInt32 tag;
	SceUInt64 observed;

	do {
		headPtr = pool->head.ptr;
		tag = pool->head.tag;
		if (headPtr == NULL)
			return headPtr;

		void *nextPtr = *(void **)headPtr;
		observed = sulphaAtomicCompareSwap64(&pool->head, sulphaPackTaggedPtr(headPtr, tag),
						     sulphaPackTaggedPtr(nextPtr, tag + 1));
	} while (observed != sulphaPackTaggedPtr(headPtr, tag));

	sulphaAtomicInc32(&pool->usedCount);
	return (SceUInt8 *)headPtr + pool->align;
}

static inline SceBool sulphaPoolOwnsSlot(const SulphaFixedPool *pool, const void *slot)
{
	const SceUInt8 *base = (const SceUInt8 *)pool->base;
	const SceUInt8 *end = base + (SceUInt32)pool->capacity * pool->stride;

	if ((const SceUInt8 *)slot < base)
		return SCE_FALSE;
	return (const SceUInt8 *)slot < end;
}

void sulphaPoolFree(SulphaFixedPool *pool, void *ptr)
{
	void *volatile oldHead;
	void **volatile slot = (void **)((SceUInt8 *)ptr - pool->align);
	if (!sulphaPoolOwnsSlot(pool, slot))
		return;

	void *observed;
	do {
		oldHead = pool->head.ptr;
		*slot = oldHead;
		observed = sulphaAtomicCompareSwap32(&pool->head.ptr, oldHead, slot);
	} while (oldHead != observed);

	sulphaAtomicDec32(&pool->usedCount);
}

SceUInt32 sulphaHeapGetNeededMemory(SceUInt32 size, SceUInt32 *outSize)
{
	SceUInt32 aligned = (size + 15U) & ~15U;
	*outSize = aligned + 16U;
	return size + 15U;
}

void sulphaHeapInit(SulphaHeap *heap, void *buf, SceUInt32 size)
{
	SceUInt32 totalBlocks = (size + 15U) >> 4;
	SulphaHeapBlock *blocks = (SulphaHeapBlock *)buf;
	SceUInt32 sizeLog2 = 0;

	heap->base = blocks;
	heap->totalBlocks = totalBlocks;
	if (size > 1) {
		do
			sizeLog2++;
		while (size > (1U << sizeLog2));
	}
	heap->freeHead = NULL;
	heap->sizeLog2 = sizeLog2;
	heap->allocCount = 0;
	heap->pad = 0;

	if (blocks != NULL) {
		heap->freeHead = (SulphaHeapBlock *)((SceUInt8 *)blocks + (totalBlocks << 4));
		blocks->next = NULL;

		SulphaHeapBlock *first = heap->base, *end = heap->freeHead;

		blocks->blockCount = totalBlocks;
		end->blockCount = 0;
		end->next = first;
	}
}

void *sulphaHeapAlloc(SulphaHeap *heap, SceUInt32 size)
{
	SceUInt32 needBlocks = (size + 19U) >> 4;
	SulphaHeapBlock *prev = heap->freeHead;
	SulphaHeapBlock *cur = prev->next;

	while (cur != NULL && needBlocks > cur->blockCount) {
		prev = cur;
		cur = cur->next;
	}
	if (cur == NULL)
		return NULL;

	if (needBlocks < cur->blockCount) {
		SulphaHeapBlock *rem = (SulphaHeapBlock *)((SceUInt8 *)cur + (needBlocks << 4));
		rem->blockCount = cur->blockCount - needBlocks;
		rem->next = cur->next;
		cur->blockCount = needBlocks;
		cur->next = rem;
	}

	heap->allocCount++;
	prev->next = cur->next;
	return (SceUInt32 *)cur + 1;
}

void sulphaHeapFree(SulphaHeap *heap, void *ptr)
{
	if (ptr == NULL)
		return;

	SulphaHeapBlock *block = (SulphaHeapBlock *)((SceUInt32 *)ptr - 1);
	SulphaHeapBlock *prev = heap->freeHead;
	SulphaHeapBlock *next = prev->next;
	if (block == NULL)
		return;

	while (next != NULL && block > next) {
		prev = next;
		next = next->next;
	}

	if (next != NULL) {
		SulphaHeapBlock *blockEnd = (SulphaHeapBlock *)((SceUInt8 *)block + (block->blockCount << 4));
		if (blockEnd == next) {
			block->blockCount += next->blockCount;
			next = next->next;
		}
	}

	SceUInt32 prevCount = prev->blockCount;

	block->next = next;
	if ((SulphaHeapBlock *)((SceUInt8 *)prev + (prevCount << 4)) == block) {
		prev->blockCount = prevCount + block->blockCount;
		prev->next = next;
	} else {
		prev->next = block;
	}

	heap->allocCount--;
}
