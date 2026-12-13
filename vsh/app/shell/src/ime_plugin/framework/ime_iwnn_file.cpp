#include <stddef.h>
#include <stdint.h>
#include <kernel/iofilemgr.h>
#include <kernel/threadmgr.h>

extern "C" {
void *sce_paf_memset(void *dst, int c, size_t n);
void *sce_paf_memcpy(void *dst, const void *src, size_t n);
}

namespace {

enum {
	IWNN_CACHE_BLOCK_SIZE = 1024,
	IWNN_MIN_CACHED_FILE_SIZE = 307200
};

struct ImeIwnnCacheBlock {
	void *data;
	ImeIwnnCacheBlock **slotPtr;
	ImeIwnnCacheBlock *prev;
	ImeIwnnCacheBlock *next;
};

struct ImeIwnnCachePool {
	int totalSize;
	uint16_t numBlocks;
	uint16_t pad;
	ImeIwnnCacheBlock *head;
	ImeIwnnCacheBlock *tail;
	ImeIwnnCacheBlock blocks[1];
};

struct ImeIwnnFileHandle {
	SceUID fd;
	int fileSize;
	int pos;
	uint16_t numCacheBlocks;
	uint16_t pad;
	ImeIwnnCacheBlock *blockSlots[1];
};

struct ImeIwnnPrefetchState {
	ImeIwnnFileHandle *file;
	int nextBlockIdx;
	int retryCount;
};

static ImeIwnnCachePool *g_primaryPool = NULL;
static ImeIwnnCachePool *g_secondaryPool = NULL;
static SceKernelLwMutexWork g_iwnnFileMutex;

static inline void DetachPoolBlocks(ImeIwnnCachePool *pool)
{
	uint16_t count = pool->numBlocks;
	for (int i = 0; i < count; ++i) {
		ImeIwnnCacheBlock *blk = &pool->blocks[i];
		if (blk->next != NULL)
			blk->next->prev = blk->prev;
		if (blk->prev != NULL)
			blk->prev->next = blk->next;
		if (blk == g_primaryPool->head) {
			g_primaryPool->head = blk->next;
			if (blk->next != NULL)
				blk->next->prev = NULL;
		}
		if (blk == g_primaryPool->tail) {
			g_primaryPool->tail = (blk->next != NULL) ? blk->next : blk->prev;
		}
		if (blk->slotPtr != NULL) {
			*blk->slotPtr = NULL;
			blk->slotPtr = NULL;
		}
	}
}

static void MoveBlockToHead(ImeIwnnCacheBlock *blk)
{
	if (blk == g_primaryPool->tail) {
		g_primaryPool->tail = (blk->next != NULL) ? blk->next : blk->prev;
	}
	if (blk != g_primaryPool->head) {
		if (blk->next != NULL)
			blk->next->prev = blk->prev;
		if (blk->prev != NULL)
			blk->prev->next = blk->next;
		g_primaryPool->head->prev = blk;
		blk->prev = NULL;
		blk->next = g_primaryPool->head;
		g_primaryPool->head = blk;
	}
}

static inline ImeIwnnCacheBlock *AcquireTailBlockForFile(ImeIwnnFileHandle *fh, int blockIdx)
{
	ImeIwnnCacheBlock *blk = g_primaryPool->tail;
	MoveBlockToHead(blk);
	if (blk->slotPtr != NULL) {
		*blk->slotPtr = NULL;
		blk->slotPtr = NULL;
	}
	fh->blockSlots[blockIdx] = blk;
	blk->slotPtr = &fh->blockSlots[blockIdx];
	return blk;
}

} // namespace

extern "C" {
int ImeIwnnFileGetHandleSize(const char *path);
ImeIwnnFileHandle *ImeIwnnFileOpen(const char *path, int flags, void *mem);
int ImeIwnnFileSeek(ImeIwnnFileHandle *fh, int offset);
int ImeIwnnFileRead(ImeIwnnFileHandle *fh, void *dst, int size);
int ImeIwnnFilePrefetchBlock(ImeIwnnPrefetchState *state);
ImeIwnnFileHandle *ImeIwnnFileClose(ImeIwnnFileHandle *fh);
}

int ImeIwnnFileInitPool(void *mem, int size)
{
	ImeIwnnCachePool *pool = static_cast<ImeIwnnCachePool *>(mem);
	uintptr_t alignedData =
		(reinterpret_cast<uintptr_t>(mem) +
		 16 * static_cast<uint16_t>(size / IWNN_CACHE_BLOCK_SIZE) + 15 +
		 IWNN_CACHE_BLOCK_SIZE) &
		~0x3FFu;
	int avail = size - static_cast<int>(alignedData - reinterpret_cast<uintptr_t>(mem));
	uint16_t count = static_cast<uint16_t>(avail / IWNN_CACHE_BLOCK_SIZE);

	pool->totalSize = size;
	pool->numBlocks = count;
	g_primaryPool = pool;
	pool->head = &pool->blocks[0];
	pool->tail = &pool->blocks[0];

	for (int i = 0; i < count; ++i) {
		ImeIwnnCacheBlock *blk = &pool->blocks[i];
		blk->data = reinterpret_cast<void *>(alignedData);
		blk->slotPtr = NULL;
		blk->prev = (i > 0) ? &pool->blocks[i - 1] : NULL;
		blk->next = &pool->blocks[i + 1];
		alignedData += IWNN_CACHE_BLOCK_SIZE;
	}
	if (count > 0)
		pool->blocks[count - 1].next = NULL;

	sceKernelCreateLwMutex(&g_iwnnFileMutex, "SceImeIWnnFile", 0, 0, NULL);
	return count;
}

int ImeIwnnFileAttachSecondaryPool(void *mem, int size)
{
	if (g_primaryPool == NULL)
		return -1;

	ImeIwnnCachePool *pool = static_cast<ImeIwnnCachePool *>(mem);
	uintptr_t alignedData =
		(reinterpret_cast<uintptr_t>(mem) +
		 16 * static_cast<uint16_t>(size / IWNN_CACHE_BLOCK_SIZE) + 15 +
		 IWNN_CACHE_BLOCK_SIZE) &
		~0x3FFu;
	int avail = size - static_cast<int>(alignedData - reinterpret_cast<uintptr_t>(mem));
	uint16_t count = static_cast<uint16_t>(avail / IWNN_CACHE_BLOCK_SIZE);

	pool->numBlocks = count;
	g_secondaryPool = pool;

	for (int i = 0; i < count; ++i) {
		ImeIwnnCacheBlock *blk = &pool->blocks[i];
		blk->data = reinterpret_cast<void *>(alignedData);
		blk->slotPtr = NULL;
		blk->prev = &pool->blocks[i - 1];
		blk->next = &pool->blocks[i + 1];
		alignedData += IWNN_CACHE_BLOCK_SIZE;
	}
	if (count > 0)
		pool->blocks[count - 1].next = NULL;

	ImeIwnnCacheBlock *last = g_primaryPool->tail;
	while (last->next != NULL)
		last = last->next;
	pool->blocks[0].prev = last;
	last->next = &pool->blocks[0];
	return count;
}

void *ImeIwnnFileDestroyPool()
{
	sceKernelDeleteLwMutex(&g_iwnnFileMutex);
	ImeIwnnCachePool *pool = g_primaryPool;
	if (pool != NULL && g_secondaryPool == NULL) {
		DetachPoolBlocks(pool);
		g_primaryPool = NULL;
		return pool;
	}
	return NULL;
}

void *ImeIwnnFileDetachSecondaryPool()
{
	sceKernelLockLwMutex(&g_iwnnFileMutex, 1, NULL);
	ImeIwnnCachePool *pool = g_secondaryPool;
	if (pool != NULL) {
		DetachPoolBlocks(pool);
		g_secondaryPool = NULL;
		sceKernelUnlockLwMutex(&g_iwnnFileMutex, 1);
		return pool;
	}
	sceKernelUnlockLwMutex(&g_iwnnFileMutex, 1);
	return NULL;
}

int ImeIwnnFilePrefetchBlock(ImeIwnnPrefetchState *state)
{
	ImeIwnnFileHandle *fh = state->file;
	int ret = 0;

	sceKernelLockLwMutex(&g_iwnnFileMutex, 1, NULL);
	if (g_secondaryPool == NULL) {
		sceKernelUnlockLwMutex(&g_iwnnFileMutex, 1);
		--state->retryCount;
		sceKernelDelayThread(1000);
		return state->retryCount;
	}

	ImeIwnnCacheBlock *tail = g_primaryPool->tail;
	ImeIwnnCacheBlock *tailNext = tail->next;
	if (tailNext != NULL) {
		int idx = state->nextBlockIdx;
		int count = fh->numCacheBlocks;
		while (idx < count && fh->blockSlots[idx] != NULL)
			++idx;
		if (idx < count) {
			g_primaryPool->tail = tailNext;
			MoveBlockToHead(tail);
			if (tail->slotPtr != NULL) {
				*tail->slotPtr = NULL;
				tail->slotPtr = NULL;
			}
			fh->blockSlots[idx] = tail;
			tail->slotPtr = &fh->blockSlots[idx];
			ret = sceIoPread(fh->fd, tail->data, IWNN_CACHE_BLOCK_SIZE,
					 static_cast<SceOff>(idx) << 10);
			state->nextBlockIdx = idx + 1;
		}
	}
	sceKernelUnlockLwMutex(&g_iwnnFileMutex, 1);
	return ret;
}

int ImeIwnnFileGetHandleSize(const char *path)
{
	SceIoStat st;
	if (sceIoGetstat(path, &st) < 0)
		return static_cast<int>(0x80AF0025u);

	if (static_cast<int32_t>(st.st_size) > IWNN_MIN_CACHED_FILE_SIZE &&
	    g_primaryPool != NULL)
		return 4 * (static_cast<int32_t>(st.st_size) / IWNN_CACHE_BLOCK_SIZE) + 20;

	return 16;
}

ImeIwnnFileHandle *ImeIwnnFileOpen(const char *path, int flags, void *mem)
{
	if (mem == NULL)
		return NULL;
	(void)flags;

	ImeIwnnFileHandle *fh = static_cast<ImeIwnnFileHandle *>(mem);
	sce_paf_memset(fh, 0, 16);

	SceUID fd = sceIoOpen(path, SCE_O_RDONLY, 0);
	fh->fd = fd;
	if (fd < 0) {
		sceIoClose(fd);
		return NULL;
	}

	int size = sceIoLseek32(fd, 0, SCE_SEEK_END);
	fh->fileSize = size;
	sceIoLseek32(fh->fd, 0, SCE_SEEK_SET);
	if (size < 0) {
		sceIoClose(fh->fd);
		return NULL;
	}

	uint16_t numSlots = 0;
	if (size > IWNN_MIN_CACHED_FILE_SIZE && g_primaryPool != NULL)
		numSlots = static_cast<uint16_t>(size / IWNN_CACHE_BLOCK_SIZE + 1);
	fh->numCacheBlocks = numSlots;
	sce_paf_memset(fh->blockSlots, 0, 4 * static_cast<size_t>(numSlots));

	if (g_primaryPool != NULL) {
		uint32_t ioctlParam[8];
		sce_paf_memset(ioctlParam, 0, sizeof(ioctlParam));
		ioctlParam[3] = IWNN_CACHE_BLOCK_SIZE;
		ioctlParam[5] = 8;
		if (sceIoIoctl(fh->fd, 0x1001u, ioctlParam, sizeof(ioctlParam), NULL, 0) < 0) {
			sceIoClose(fh->fd);
			return NULL;
		}
	}
	return fh;
}

int ImeIwnnFileSeek(ImeIwnnFileHandle *fh, int offset)
{
	if (offset > fh->fileSize)
		return -1;
	fh->pos = offset;
	return 0;
}

static __attribute__((noinline)) int ReadAlignedBlock(ImeIwnnFileHandle *fh, void *dst, SceSize size)
{
	int blockIdx = fh->pos / IWNN_CACHE_BLOCK_SIZE;
	ImeIwnnCacheBlock *blk = AcquireTailBlockForFile(fh, blockIdx);
	SceSize toRead = IWNN_CACHE_BLOCK_SIZE;
	if (fh->pos + IWNN_CACHE_BLOCK_SIZE >= fh->fileSize)
		toRead = static_cast<SceSize>(fh->fileSize - fh->pos);

	int nread = sceIoPread(fh->fd, blk->data, toRead, static_cast<SceOff>(fh->pos));
	sce_paf_memcpy(dst, blk->data, size);
	fh->pos += static_cast<int>(toRead);
	return nread;
}

static __attribute__((noinline)) int ReadUncachedSpan(ImeIwnnFileHandle *fh, char *dst, SceSize size)
{
	int origPos = fh->pos;
	int mod = origPos % IWNN_CACHE_BLOCK_SIZE;
	if (mod == 0)
		return ReadAlignedBlock(fh, dst, size);

	uint8_t tmp[IWNN_CACHE_BLOCK_SIZE];
	fh->pos = origPos & ~0x3FF;
	int ret = ReadAlignedBlock(fh, tmp, IWNN_CACHE_BLOCK_SIZE);
	if (mod + static_cast<int>(size) > IWNN_CACHE_BLOCK_SIZE) {
		int firstPart = IWNN_CACHE_BLOCK_SIZE - mod;
		sce_paf_memcpy(dst, &tmp[mod], firstPart);
		ret = ReadAlignedBlock(fh, tmp, IWNN_CACHE_BLOCK_SIZE);
		sce_paf_memcpy(dst + firstPart, tmp, mod + size - IWNN_CACHE_BLOCK_SIZE);
	} else {
		sce_paf_memcpy(dst, &tmp[mod], size);
	}
	fh->pos = origPos + static_cast<int>(size);
	return ret;
}

int ImeIwnnFileRead(ImeIwnnFileHandle *fh, void *dst, int size)
{
	char *out = static_cast<char *>(dst);
	int result = size;

	sceKernelLockLwMutex(&g_iwnnFileMutex, 1, NULL);
	int curPos = fh->pos;
	if (g_primaryPool == NULL || size > IWNN_CACHE_BLOCK_SIZE || fh->numCacheBlocks == 0) {
		int nread = sceIoPread(fh->fd, out, static_cast<SceSize>(size),
				       static_cast<SceOff>(curPos));
		if (nread > 0)
			fh->pos += size;
		sceKernelUnlockLwMutex(&g_iwnnFileMutex, 1);
		return nread;
	}

	int blockIdx = curPos / IWNN_CACHE_BLOCK_SIZE;
	if (blockIdx < fh->numCacheBlocks) {
		ImeIwnnCacheBlock *blk = fh->blockSlots[blockIdx];
		if (blk != NULL) {
			int mod = curPos % IWNN_CACHE_BLOCK_SIZE;
			const char *src = static_cast<const char *>(blk->data) + mod;
			if (mod + size <= IWNN_CACHE_BLOCK_SIZE) {
				sce_paf_memcpy(out, src, static_cast<SceSize>(size));
				fh->pos += size;
				MoveBlockToHead(blk);
				sceKernelUnlockLwMutex(&g_iwnnFileMutex, 1);
				return result;
			}

			int firstPart = IWNN_CACHE_BLOCK_SIZE - mod;
			sce_paf_memcpy(out, src, static_cast<SceSize>(firstPart));
			MoveBlockToHead(blk);

			if (blockIdx + 1 < fh->numCacheBlocks) {
				char *nextOut = out + firstPart;
				ImeIwnnCacheBlock *nextBlk = fh->blockSlots[blockIdx + 1];
				SceSize rem = static_cast<SceSize>(mod + size - IWNN_CACHE_BLOCK_SIZE);
				if (nextBlk != NULL) {
					sce_paf_memcpy(nextOut, nextBlk->data, rem);
					fh->pos += size;
					MoveBlockToHead(nextBlk);
				} else {
					int nextPos = fh->pos - mod + IWNN_CACHE_BLOCK_SIZE;
					if (nextPos <= fh->fileSize)
						fh->pos = nextPos;
					ReadAlignedBlock(fh, nextOut, rem);
				}
				sceKernelUnlockLwMutex(&g_iwnnFileMutex, 1);
				return result;
			}
		}
	}

	result = ReadUncachedSpan(fh, out, static_cast<SceSize>(size));
	sceKernelUnlockLwMutex(&g_iwnnFileMutex, 1);
	return result;
}

ImeIwnnFileHandle *ImeIwnnFileClose(ImeIwnnFileHandle *fh)
{
	sceKernelLockLwMutex(&g_iwnnFileMutex, 1, NULL);
	sceIoClose(fh->fd);
	for (int i = 0; i < fh->numCacheBlocks; ++i) {
		ImeIwnnCacheBlock *blk = fh->blockSlots[i];
		if (blk == NULL)
			continue;
		if (blk != g_primaryPool->tail) {
			if (blk->next != NULL)
				blk->next->prev = blk->prev;
			if (blk->prev != NULL)
				blk->prev->next = blk->next;
			else
				g_primaryPool->head = blk->next;
			blk->prev = g_primaryPool->tail;
			blk->next = g_primaryPool->tail->next;
			g_primaryPool->tail->next = blk;
			if (blk->next != NULL)
				blk->next->prev = blk;
		}
		if (blk->slotPtr != NULL) {
			*blk->slotPtr = NULL;
			blk->slotPtr = NULL;
		}
	}
	sceKernelUnlockLwMutex(&g_iwnnFileMutex, 1);
	return fh;
}
