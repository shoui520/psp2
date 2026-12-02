#ifndef WP_PROG_COMMON_SH_HEAP_H
#define WP_PROG_COMMON_SH_HEAP_H

#include "wp_sdk.h"
#include <stddef.h>
#include <stdint.h>

namespace wp {

class ShHeap {
public:
	static const size_t kHeapAlignment = 16U;
	static const size_t kNameSize = 32U;

	ShHeap();
	~ShHeap();

	bool initialize(const char *name, void *baseAddr, size_t totalSize);
	void finalize();

	void *allocate(size_t size, size_t alignment = kHeapAlignment);
	bool deallocate(void *ptr);
	static bool freeBlock(void *ptr);

	size_t totalSize() const { return mTotalSize; }
	size_t usedSize() const { return mUsedSize; }
	size_t freeSize() const { return mTotalSize > mUsedSize ? mTotalSize - mUsedSize : 0U; }
	const char *name() const { return mName; }
	bool isInitialized() const { return mBase != NULL; }

private:
	struct BlockHeader {
		uint32_t magic;
		ShHeap *ownerHeap;
		size_t blockSize;
		size_t payloadOffset;
		int isFree;
		BlockHeader *next;
		BlockHeader *prev;
	};

	char mName[kNameSize];
	uint8_t *mBase;
	size_t mTotalSize;
	size_t mUsedSize;
	BlockHeader *mHead;
	WpKernelLwMutexWork mLock;
};

ShHeap &getMainHeap();
ShHeap &getGpuMainHeap();
ShHeap &getGpuCdramHeap();

} /* namespace wp */

#endif
