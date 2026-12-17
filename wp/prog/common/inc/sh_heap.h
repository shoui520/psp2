#pragma once

#include <stddef.h>
#include <stdint.h>

#include "sh_sync_obj.h"

class ShHeap;

struct ShHeapBlock {
	ShHeapBlock *mPrevBlock;
	ShHeapBlock *mNextBlock;
	unsigned int mSize;
	unsigned int mFlags;
	unsigned int mRealSize;
	unsigned int mBlockInfo;
	unsigned short mInfoShort;
	unsigned short mInfoPad;
	ShHeap *mMyHeap;
};

class ShHeap {
public:
	void *allocate(unsigned int size, bool clear);
	void free(void *&ptr) __attribute__((noinline));
	static ShHeap *getMyHeap(void *ptr);

private:
	friend void *operator new(unsigned int size);
	friend void *operator new[](unsigned int size);
	friend void operator delete(void *ptr);
	friend void operator delete[](void *ptr);
	void *allocateNoLock(unsigned int size, bool clear);

	char mName[24];
	ShHeapBlock *mFirstBlock;
	ShHeapBlock *mLastBlock;
	ShHeapBlock *mCurrentBlock;
	unsigned int mUsedSize;
	unsigned int mTotalSize;
	unsigned int mAllocCount;
	int mHeapId;
	SyncObj mSyncObj;
};

