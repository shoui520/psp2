/*
 * Welcome Park aligned memory heap manager (wp/prog/common/src/sh_heap.cpp).
 */
#include "sh_heap.h"

#include <cstring>

namespace wp {

static const uint32_t kShHeapMagic = 0x53484850U; /* 'SHHP' */

static ShHeap sMainHeap;
static ShHeap sGpuMainHeap;
static ShHeap sGpuCdramHeap;

static uintptr_t alignUpAddr(uintptr_t addr, size_t align)
{
	if (align < ShHeap::kHeapAlignment)
		align = ShHeap::kHeapAlignment;
	return (addr + align - 1U) & ~(align - 1U);
}

ShHeap::ShHeap()
	: mBase(NULL), mTotalSize(0U), mUsedSize(0U), mHead(NULL)
{
	std::memset(mName, 0, sizeof(mName));
	std::memset(&mLock, 0, sizeof(mLock));
}

ShHeap::~ShHeap()
{
	finalize();
}

bool ShHeap::initialize(const char *name, void *baseAddr, size_t totalSize)
{
	if (!baseAddr || totalSize < sizeof(BlockHeader) + 64U)
		return false;

	std::memset(mName, 0, sizeof(mName));
	if (name) {
		size_t len = std::strlen(name);
		if (len >= kNameSize) len = kNameSize - 1U;
		std::memcpy(mName, name, len);
	}

	uintptr_t aligned = alignUpAddr((uintptr_t)baseAddr, kHeapAlignment);
	size_t skew = (size_t)(aligned - (uintptr_t)baseAddr);
	if (skew >= totalSize)
		return false;

	mBase = (uint8_t *)aligned;
	mTotalSize = (totalSize - skew) & ~(kHeapAlignment - 1U);
	mUsedSize = 0U;

	mHead = (BlockHeader *)mBase;
	mHead->magic = kShHeapMagic;
	mHead->ownerHeap = this;
	mHead->blockSize = mTotalSize;
	mHead->payloadOffset = alignUpAddr(sizeof(BlockHeader), kHeapAlignment);
	mHead->isFree = 1;
	mHead->next = NULL;
	mHead->prev = NULL;

	WpKernelLwMutexOptParam opt;
	opt.size = sizeof(opt);
	sceKernelCreateLwMutex(&mLock, mName[0] ? mName : "ShHeap", 2U, 0, &opt);
	return true;
}

void ShHeap::finalize()
{
	if (mBase) {
		sceKernelDeleteLwMutex(&mLock);
		mBase = NULL;
		mHead = NULL;
		mTotalSize = 0U;
		mUsedSize = 0U;
	}
}

void *ShHeap::allocate(size_t size, size_t alignment)
{
	if (!mBase || size == 0U)
		return NULL;
	if (alignment < kHeapAlignment)
		alignment = kHeapAlignment;
	if ((alignment & (alignment - 1U)) != 0U) {
		size_t p2 = kHeapAlignment;
		while (p2 < alignment) p2 <<= 1;
		alignment = p2;
	}

	wpLockLwMutex(&mLock);
	void *allocPtr = NULL;
	BlockHeader *cur = mHead;
	while (cur) {
		if (cur->isFree) {
			uintptr_t blkStart = (uintptr_t)cur;
			uintptr_t minPayload = blkStart + sizeof(BlockHeader) + sizeof(uintptr_t);
			uintptr_t alignedPayload = alignUpAddr(minPayload, alignment);
			size_t headerSpan = (size_t)(alignedPayload - blkStart);
			size_t totalNeeded = alignUpAddr(headerSpan + size, kHeapAlignment);

			if (cur->blockSize >= totalNeeded) {
				size_t remainder = cur->blockSize - totalNeeded;
				if (remainder >= sizeof(BlockHeader) + 32U) {
					BlockHeader *split = (BlockHeader *)(blkStart + totalNeeded);
					split->magic = kShHeapMagic;
					split->ownerHeap = this;
					split->blockSize = remainder;
					split->payloadOffset = alignUpAddr(sizeof(BlockHeader), kHeapAlignment);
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
				uintptr_t *backLink = ((uintptr_t *)alignedPayload) - 1;
				*backLink = blkStart;
				mUsedSize += cur->blockSize;
				allocPtr = (void *)alignedPayload;
				break;
			}
		}
		cur = cur->next;
	}
	wpUnlockLwMutex(&mLock);
	return allocPtr;
}

bool ShHeap::deallocate(void *ptr)
{
	if (!mBase || !ptr)
		return false;

	wpLockLwMutex(&mLock);
	uintptr_t *backLink = ((uintptr_t *)ptr) - 1;
	BlockHeader *blk = (BlockHeader *)(*backLink);
	if (!blk || blk->magic != kShHeapMagic || blk->ownerHeap != this || blk->isFree) {
		wpUnlockLwMutex(&mLock);
		return false;
	}

	blk->isFree = 1;
	if (mUsedSize >= blk->blockSize)
		mUsedSize -= blk->blockSize;
	else
		mUsedSize = 0U;

	if (blk->next && blk->next->isFree) {
		BlockHeader *nxt = blk->next;
		blk->blockSize += nxt->blockSize;
		blk->next = nxt->next;
		if (nxt->next)
			nxt->next->prev = blk;
	}
	if (blk->prev && blk->prev->isFree) {
		BlockHeader *prv = blk->prev;
		prv->blockSize += blk->blockSize;
		prv->next = blk->next;
		if (blk->next)
			blk->next->prev = prv;
	}

	wpUnlockLwMutex(&mLock);
	return true;
}

bool ShHeap::freeBlock(void *ptr)
{
	if (!ptr)
		return false;
	uintptr_t *backLink = ((uintptr_t *)ptr) - 1;
	BlockHeader *blk = (BlockHeader *)(*backLink);
	if (!blk || blk->magic != kShHeapMagic || !blk->ownerHeap)
		return false;
	return blk->ownerHeap->deallocate(ptr);
}

ShHeap &getMainHeap() { return sMainHeap; }
ShHeap &getGpuMainHeap() { return sGpuMainHeap; }
ShHeap &getGpuCdramHeap() { return sGpuCdramHeap; }

} /* namespace wp */
