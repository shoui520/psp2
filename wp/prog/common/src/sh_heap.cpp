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
