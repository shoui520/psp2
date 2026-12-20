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

	bool split(int inOffsetSize) __attribute__((noinline));
};

class ShHeap {
public:
	ShHeap();
	~ShHeap() {}
	int initialize(void *memStart, void *memEnd, const char *name, bool clear);
	void *allocate(unsigned int size, bool clear);
	void *allocateAligned(unsigned int inAlign, unsigned int size);
	void *reallocate(void *&ptr, unsigned int size, bool copy);
	void *resize(void *&ptr, int alcSize);
	void free(void *&ptr);
	unsigned int getUsedSize();
	static ShHeap *getMyHeap(void *ptr);
	void resetState()
	{
		mName[0] = '\0';
		mCurrentBlock = NULL;
		mLastBlock = NULL;
		mFirstBlock = NULL;
		mUsedSize = 0;
		mTotalSize = 0;
		mAllocCount = 0;
		mHeapId = -1;
	}

private:
	friend void *operator new(unsigned int size);
	friend void *operator new[](unsigned int size);
	friend void operator delete(void *ptr);
	friend void operator delete[](void *ptr);
	friend ShHeap **wpSetMainHeap(ShHeap *heap);
	void *allocateNoLock(unsigned int size, bool clear);
	void *reallocateNoLock(void *&ptr, unsigned int size, bool copy);
	void *resizeNoLock(void *&ptr, int alcSize);

	char mName[24];
	ShHeapBlock *mFirstBlock;
	ShHeapBlock *mLastBlock;
	ShHeapBlock *mCurrentBlock;
	unsigned int mUsedSize;
	unsigned int mTotalSize;
	unsigned int mAllocCount;
	int mHeapId;
	SyncObj mSyncObj;
	unsigned int mCounter56;
	unsigned int mCounter60;
	unsigned int mPeakUsedSize;
};

struct ShHeapEntry {
	void *mMemStart;
	void *mMemEnd;
	bool mInitialized;
	ShHeap mHeap;
};

struct ShHeapDesc {
	void *mBase;
	unsigned int mTotalSize;
	unsigned int mSize1;
	unsigned int mSize2;
	char mName[8];
};

template <typename T>
struct WpStaticSingleton {
	static T &instance() { return s_instance; }
	static T s_instance;
};

template <typename T>
T WpStaticSingleton<T>::s_instance;

extern ShHeapEntry g_wpHeaps[6];

ShHeap **wpSetMainHeap(ShHeap *heap) __attribute__((noinline));
ShHeap **wpInitHeaps(ShHeapEntry *entries, const ShHeapDesc *descs);

