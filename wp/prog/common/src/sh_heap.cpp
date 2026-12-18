#include "sh_heap.h"
#include "sh_log.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define SH_HEAP_ALIGNMENT	32
#define SH_HEAP_SOURCE_FILE	"d:/sce_prj/psp2/wp/prog/common/src/sh_heap.cpp"

static unsigned char sWpHeapLogFlag;
static ShHeap *sMainHeap;

ShHeapEntry g_wpHeaps[6];

ShHeap::ShHeap()
{
}

char *wpHeapAssert(const char *expr, const char *file, int line)
{
	(void)expr;
	(void)file;
	(void)line;

	sWpHeapLogFlag = 1;
	time_t timer;
	timer = time(0);
	struct tm *tmv = localtime(&timer);
	char *timeStr = asctime(tmv);
	size_t len = strlen(timeStr);
	char buf[48];
	memset(buf, 0, sizeof(buf));
	char *result = NULL;
	if (len > 0) {
		result = timeStr;
		char *out = buf;
		for (size_t i = 0; i < len; i++) {
			char c = *result;
			if (c == ':' || c == ' ') {
				*out = '_';
			} else if (c == '\n') {
				return result;
			} else {
				*out = c;
			}
			result++;
			out++;
		}
	}
	return result;
}

char *wpHeapLog(const char *tag, const char *file, int line, const char *fmt, ...)
{
	char msg[256];
	va_list va;
	va_start(va, fmt);
	sWpHeapLogFlag = 1;
	vsnprintf(msg, sizeof(msg), fmt, va);
	va_end(va);
	(void)tag;
	(void)file;
	(void)line;

	time_t timer = time(0);
	struct tm *tmv = localtime(&timer);
	char *timeStr = asctime(tmv);
	size_t len = strlen(timeStr);
	char buf[48];
	memset(buf, 0, sizeof(buf));
	char *result = NULL;
	if (len > 0) {
		result = timeStr;
		char *out = buf;
		for (size_t i = 0; i < len; i++) {
			char c = *result;
			if (c == ':' || c == ' ') {
				*out = '_';
			} else if (c == '\n') {
				return result;
			} else {
				*out = c;
			}
			result++;
			out++;
		}
	}
	return result;
}

void *ShHeap::allocateNoLock(unsigned int size, bool clear)
{
	ShHeapBlock *block = mFirstBlock;
	unsigned int needBlocks = ((size + 31) >> 5) + 1;
	bool found = false;
	while (block != mLastBlock) {
		if ((block->mFlags & 1) == 0 && block->mSize >= needBlocks) {
			found = true;
			break;
		}
		block = block->mNextBlock;
	}
	if (!found) {
		wpHeapLog("0", SH_HEAP_SOURCE_FILE, 590,
			  "%s lack of memory!! size:%d(%d)\n", mName, size, needBlocks);
		return NULL;
	}
	if (block->mSize > needBlocks) {
		ShHeapBlock *nextBlock = block->mNextBlock;
		ShHeapBlock *splitBlock = (ShHeapBlock *)((char *)nextBlock - needBlocks * SH_HEAP_ALIGNMENT);
		block->mSize -= needBlocks;
		block->mNextBlock = splitBlock;
		splitBlock->mRealSize = 0;
		splitBlock->mBlockInfo = 0;
		splitBlock->mInfoShort = 0;
		splitBlock->mMyHeap = NULL;
		splitBlock->mPrevBlock = block;
		splitBlock->mNextBlock = nextBlock;
		splitBlock->mFlags = 0;
		splitBlock->mSize = needBlocks;
		nextBlock->mPrevBlock = splitBlock;
		block = splitBlock;
	}
	block->mRealSize = size;
	block->mFlags = 0;
	block->mFlags = 1;
	block->mMyHeap = this;
	void *ptr = block + 1;
	mUsedSize += size;
	if (clear)
		memset(ptr, 0, size);
	return ptr;
}

void *ShHeap::allocate(unsigned int size, bool clear)
{
	SyncObjLock lock(&mSyncObj);
	return allocateNoLock(size, clear);
}

void ShHeap::free(void *&ptr)
{
	SyncObjLock lock(&mSyncObj);
	void *p = ptr;
	if (p != NULL) {
		ShHeapBlock *block = (ShHeapBlock *)p - 1;
		block->mMyHeap = NULL;
		unsigned int realSize = block->mRealSize;
		block->mFlags = block->mFlags & 0xFFFF8000u;
		mUsedSize -= realSize;
		ShHeapBlock *nextBlock = block->mNextBlock;
		if (nextBlock != mLastBlock && (nextBlock->mFlags & 1) == 0) {
			ShHeapBlock *afterNext = nextBlock->mNextBlock;
			block->mNextBlock = afterNext;
			block->mSize += nextBlock->mSize;
			afterNext->mPrevBlock = block;
		}
		ShHeapBlock *prevBlock = block->mPrevBlock;
		if (block != mFirstBlock && (prevBlock->mFlags & 1) == 0) {
			prevBlock->mNextBlock = block->mNextBlock;
			prevBlock->mSize += block->mSize;
			block->mNextBlock->mPrevBlock = prevBlock;
		}
		ptr = NULL;
	}
}

ShHeap *ShHeap::getMyHeap(void *ptr)
{
	if (ptr == NULL)
		wpHeapAssert("inPtr != NULL", SH_HEAP_SOURCE_FILE, 1288);
	ShHeap *heap = ((ShHeapBlock *)ptr - 1)->mMyHeap;
	if (heap == NULL) {
		wpHeapAssert("header->mMyHeap != NULL", SH_HEAP_SOURCE_FILE, 1291);
		return ((ShHeapBlock *)ptr - 1)->mMyHeap;
	}
	return heap;
}

void *operator new(unsigned int size)
{
	ShHeap *heap = sMainHeap;
	if (heap == NULL)
		return memalign(16, size);
	SyncObjLock lock(&heap->mSyncObj);
	return heap->allocateNoLock(size, false);
}

void *operator new[](unsigned int size)
{
	ShHeap *heap = sMainHeap;
	if (heap == NULL)
		return memalign(16, size);
	SyncObjLock lock(&heap->mSyncObj);
	return heap->allocateNoLock(size, false);
}

void operator delete(void *ptr)
{
	void *p = ptr;
	if (p != NULL) {
		ShHeap *heap = ((ShHeapBlock *)p - 1)->mMyHeap;
		if (heap == NULL) {
			wpHeapAssert("header->mMyHeap != NULL", SH_HEAP_SOURCE_FILE, 1291);
			heap = ((ShHeapBlock *)p - 1)->mMyHeap;
		}
		heap->free(p);
	}
}

void operator delete[](void *ptr)
{
	void *p = ptr;
	if (p != NULL) {
		ShHeap *heap = ((ShHeapBlock *)p - 1)->mMyHeap;
		if (heap == NULL) {
			wpHeapAssert("header->mMyHeap != NULL", SH_HEAP_SOURCE_FILE, 1291);
			heap = ((ShHeapBlock *)p - 1)->mMyHeap;
		}
		heap->free(p);
	}
}

bool ShHeapBlock::split(int inOffsetSize)
{
	ShHeapBlock *prevBlock = mPrevBlock;
	ShHeapBlock *nextBlock = mNextBlock;
	unsigned int size = mSize;
	unsigned int flags = mFlags;
	unsigned int realSize = mRealSize;
	unsigned int blockInfo = mBlockInfo;
	unsigned int infoPad = (unsigned int)mInfoShort | ((unsigned int)mInfoPad << 16);
	ShHeap *myHeap = mMyHeap;

	ShHeapBlock *newBlock = (ShHeapBlock *)((char *)this + inOffsetSize);
	newBlock->mPrevBlock = NULL;
	newBlock->mNextBlock = NULL;
	newBlock->mRealSize = 0;
	newBlock->mBlockInfo = 0;
	newBlock->mInfoShort = 0;
	newBlock->mFlags = 0;
	newBlock->mMyHeap = NULL;
	if (inOffsetSize % SH_HEAP_ALIGNMENT != 0)
		wpHeapAssert("inOffsetSize%cHEAP_ALIGNMENT == 0", SH_HEAP_SOURCE_FILE, 226);
	prevBlock->mSize += (unsigned int)(inOffsetSize / SH_HEAP_ALIGNMENT);
	if ((prevBlock->mFlags & 1) != 0)
		prevBlock->mRealSize += (unsigned int)inOffsetSize;
	prevBlock->mNextBlock = newBlock;
	nextBlock->mPrevBlock = newBlock;
	if (inOffsetSize % SH_HEAP_ALIGNMENT != 0)
		wpHeapAssert("inOffsetSize%cHEAP_ALIGNMENT == 0", SH_HEAP_SOURCE_FILE, 226);
	if ((flags & 1) != 0)
		realSize -= (unsigned int)inOffsetSize;
	newBlock->mPrevBlock = prevBlock;
	newBlock->mNextBlock = nextBlock;
	newBlock->mSize = size - (unsigned int)(inOffsetSize / SH_HEAP_ALIGNMENT);
	newBlock->mFlags = flags;
	newBlock->mRealSize = realSize;
	newBlock->mBlockInfo = blockInfo;
	newBlock->mInfoShort = (unsigned short)(infoPad & 0xFFFF);
	newBlock->mInfoPad = (unsigned short)(infoPad >> 16);
	newBlock->mMyHeap = myHeap;
	return true;
}

void *ShHeap::reallocateNoLock(void *&ptr, unsigned int size, bool copy)
{
	unsigned int copySize = size;
	if (copySize > ((ShHeapBlock *)ptr - 1)->mRealSize)
		copySize = ((ShHeapBlock *)ptr - 1)->mRealSize;
	void *newPtr = allocateNoLock(size, false);
	if (newPtr != NULL) {
		void *oldPtr = ptr;
		if (copy) {
			memmove(newPtr, oldPtr, copySize);
			oldPtr = ptr;
		}
		if (oldPtr != NULL) {
			ShHeapBlock *block = (ShHeapBlock *)oldPtr - 1;
			block->mMyHeap = NULL;
			unsigned int realSize = block->mRealSize;
			block->mFlags = block->mFlags & 0xFFFF8000u;
			mUsedSize -= realSize;
			ShHeapBlock *nextBlock = block->mNextBlock;
			if (nextBlock != mLastBlock && (nextBlock->mFlags & 1) == 0) {
				ShHeapBlock *afterNext = nextBlock->mNextBlock;
				block->mNextBlock = afterNext;
				block->mSize += nextBlock->mSize;
				afterNext->mPrevBlock = block;
			}
			ShHeapBlock *prevBlock = block->mPrevBlock;
			if (block != mFirstBlock && (prevBlock->mFlags & 1) == 0) {
				prevBlock->mNextBlock = block->mNextBlock;
				prevBlock->mSize += block->mSize;
				block->mNextBlock->mPrevBlock = prevBlock;
			}
			ptr = NULL;
		}
	}
	return newPtr;
}

void *ShHeap::reallocate(void *&ptr, unsigned int size, bool copy)
{
	SyncObjLock lock(&mSyncObj);
	return reallocateNoLock(ptr, size, copy);
}

void *ShHeap::resizeNoLock(void *&ptr, int alcSize)
{
	void *p = ptr;
	ShHeapBlock *block = (ShHeapBlock *)p - 1;
	unsigned int realSize = block->mRealSize;
	if (realSize < (unsigned int)alcSize) {
		wpHeapAssert("now_h->mRealSize >= static_cast<unsigned int>(alc_size)",
			     SH_HEAP_SOURCE_FILE, 657);
		realSize = block->mRealSize;
	}
	if (((realSize - (unsigned int)alcSize) >> 5) < 3)
		return p;
	mUsedSize -= realSize;
	unsigned int offset = (unsigned int)(SH_HEAP_ALIGNMENT * (alcSize / SH_HEAP_ALIGNMENT + 1));
	ShHeapBlock *tailBlock = (ShHeapBlock *)((char *)block + offset);
	tailBlock->mPrevBlock = NULL;
	tailBlock->mNextBlock = NULL;
	tailBlock->mRealSize = 0;
	tailBlock->mFlags = 0;
	tailBlock->mBlockInfo = 0;
	tailBlock->mInfoShort = 0;
	tailBlock->mMyHeap = NULL;
	tailBlock->mNextBlock = block->mNextBlock;
	unsigned int tailBlocks = (unsigned int)(alcSize / SH_HEAP_ALIGNMENT + 2);
	block->mNextBlock = tailBlock;
	tailBlock->mNextBlock->mPrevBlock = tailBlock;
	block->mRealSize = (unsigned int)alcSize;
	unsigned int restBlocks = block->mSize - tailBlocks;
	mUsedSize += (unsigned int)alcSize;
	block->mSize = tailBlocks;
	tailBlock->mSize = restBlocks;
	return p;
}

void *ShHeap::resize(void *&ptr, int alcSize)
{
	SyncObjLock lock(&mSyncObj);
	return resizeNoLock(ptr, alcSize);
}

void *ShHeap::allocateAligned(unsigned int inAlign, unsigned int size)
{
	SyncObjLock lock(&mSyncObj);
	char *ptr = (char *)allocateNoLock(size + inAlign - 1, false);
	char *aligned = NULL;
	if (ptr != NULL) {
		aligned = (char *)((uintptr_t)&ptr[inAlign - 1] & -(intptr_t)inAlign);
		unsigned int offset = (unsigned int)(aligned - ptr);
		if (offset != 0) {
			if (((ShHeapBlock *)ptr - 1)->split((int)offset) != true)
				wpHeapLog("res == true", SH_HEAP_SOURCE_FILE, 721,
					  "first block align:%s\n", mName);
			mUsedSize -= offset;
		}
		if ((int)(uintptr_t)aligned % (int)inAlign != 0)
			wpHeapAssert("int(align_addr)%int(inAlign) == 0", SH_HEAP_SOURCE_FILE, 728);
	}
	return aligned;
}

unsigned int ShHeap::getUsedSize()
{
	SyncObjLock lock(&mSyncObj);
	unsigned int usedBlocks = 0;
	for (ShHeapBlock *block = mFirstBlock; block != mLastBlock; block = block->mNextBlock) {
		if ((block->mFlags & 1) != 0)
			usedBlocks += block->mSize;
	}
	return usedBlocks;
}

ShHeap **wpSetMainHeap(ShHeap *heap)
{
	if (heap->mFirstBlock == NULL)
		wpHeapAssert("p != NULL", SH_HEAP_SOURCE_FILE, 1279);
	sMainHeap = heap;
	return &sMainHeap;
}

int ShHeap::initialize(void *memStart, void *memEnd, const char *name, bool clear)
{
	mName[0] = 0;
	mCurrentBlock = NULL;
	mLastBlock = NULL;
	mFirstBlock = NULL;
	mUsedSize = 0;
	mTotalSize = 0;
	mAllocCount = 0;
	mHeapId = -1;
	if (clear)
		memset(memStart, 0, (size_t)((char *)memEnd - (char *)memStart));
	if (strlen(name) >= 24)
		wpHeapAssert("len < eNameSize", SH_HEAP_SOURCE_FILE, 420);
	strcpy(mName, name);
	mFirstBlock = (ShHeapBlock *)memStart;
	ShHeapBlock *firstBlock = mFirstBlock;
	unsigned int firstFlags = firstBlock->mFlags & 0xFFFFFFFEu;
	firstBlock->mPrevBlock = NULL;
	firstBlock->mNextBlock = NULL;
	firstBlock->mRealSize = 0;
	firstBlock->mSize = 0;
	firstBlock->mBlockInfo = 0;
	firstBlock->mInfoShort = 0;
	firstBlock->mMyHeap = NULL;
	firstBlock->mFlags = firstFlags & 1;
	firstBlock->mSize = (unsigned int)(((uintptr_t)memEnd - SH_HEAP_ALIGNMENT - (uintptr_t)memStart) >> 5);
	firstBlock->mPrevBlock = firstBlock;
	firstBlock->mNextBlock = (ShHeapBlock *)((char *)memEnd - SH_HEAP_ALIGNMENT);
	mLastBlock = firstBlock->mNextBlock;
	ShHeapBlock *lastBlock = mLastBlock;
	unsigned int lastFlags = lastBlock->mFlags & 0xFFFFFFFEu;
	lastBlock->mPrevBlock = NULL;
	lastBlock->mNextBlock = NULL;
	lastBlock->mRealSize = 0;
	lastBlock->mSize = 0;
	lastBlock->mFlags = lastFlags & 1;
	lastBlock->mBlockInfo = 0;
	lastBlock->mInfoShort = 0;
	lastBlock->mMyHeap = NULL;
	lastBlock->mPrevBlock = firstBlock;
	lastBlock->mNextBlock = lastBlock;
	mUsedSize = 0;
	mCurrentBlock = firstBlock;
	mTotalSize = firstBlock->mSize;
	mPeakUsedSize = 0;
	return 0;
}

ShHeap **wpInitHeaps(ShHeapEntry *entries, const ShHeapDesc *descs)
{
	ShHeapEntry *entry = entries;
	const ShHeapDesc *desc = descs;
	for (int i = 0; i < 3; i++, desc++) {
		char *mem = (char *)desc->mBase;
		for (int j = 0; j < 2; j++, entry++) {
			char name[16];
			strcpy(name, desc->mName);
			unsigned int size = (j == 0) ? desc->mSize1 : desc->mSize2;
			if (size != 0)
				entry->mHeap.initialize(mem, mem + size, name, true);
			entry->mMemStart = mem;
			entry->mInitialized = true;
			entry->mMemEnd = mem + size;
			mem += size;
		}
	}
	return wpSetMainHeap(&entries[4].mHeap);
}
