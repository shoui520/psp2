#include <stddef.h>
#include <stdint.h>
#include <kernel/iofilemgr.h>
#include <kernel/threadmgr.h>

extern "C" {
void *sce_paf_memset(void *dst, int c, size_t n);
void *sce_paf_memcpy(void *dst, const void *src, size_t n);
}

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

ImeIwnnCachePool *g_imeIwnnPrimaryPool = NULL;
ImeIwnnCachePool *g_imeIwnnSecondaryPool = NULL;
static SceKernelLwMutexWork g_iwnnFileMutex;

namespace {

static inline void MoveBlockToHead(ImeIwnnCacheBlock *blk)
{
	if (blk == g_imeIwnnPrimaryPool->tail) {
		if (blk->next != NULL)
			g_imeIwnnPrimaryPool->tail = blk->next;
		else
			g_imeIwnnPrimaryPool->tail = blk->prev;
	}
	if (blk != g_imeIwnnPrimaryPool->head) {
		if (blk->next != NULL)
			blk->next->prev = blk->prev;
		if (blk->prev != NULL)
			blk->prev->next = blk->next;
		g_imeIwnnPrimaryPool->head->prev = blk;
		blk->prev = NULL;
		blk->next = g_imeIwnnPrimaryPool->head;
		g_imeIwnnPrimaryPool->head = blk;
	}
}

static inline void DetachBlock(ImeIwnnCacheBlock *blk)
{
	if (blk->next != NULL)
		blk->next->prev = blk->prev;
	if (blk->prev != NULL)
		blk->prev->next = blk->next;
	if (blk == g_imeIwnnPrimaryPool->head) {
		ImeIwnnCacheBlock *next = blk->next;
		g_imeIwnnPrimaryPool->head = next;
		if (next != NULL)
			next->prev = NULL;
	}
	if (blk == g_imeIwnnPrimaryPool->tail) {
		if (blk->next != NULL)
			g_imeIwnnPrimaryPool->tail = blk->next;
		else
			g_imeIwnnPrimaryPool->tail = blk->prev;
	}
	if (blk->slotPtr != NULL) {
		*blk->slotPtr = NULL;
		blk->slotPtr = NULL;
	}
}

} // namespace

extern "C" {
int ImeIwnnFileGetHandleSize(const char *path);
ImeIwnnFileHandle *ImeIwnnFileOpen(const char *path, const char *mode, void *mem);
int ImeIwnnFileSeek(ImeIwnnFileHandle *fh, int offset, int whence);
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
		static_cast<uintptr_t>(-IWNN_CACHE_BLOCK_SIZE);
	int avail = size - static_cast<int>(alignedData - reinterpret_cast<uintptr_t>(mem));
	uint16_t count = static_cast<uint16_t>(avail / IWNN_CACHE_BLOCK_SIZE);

	pool->totalSize = size;
	pool->numBlocks = count;
	g_imeIwnnPrimaryPool = pool;
	pool->head = &pool->blocks[0];
	g_imeIwnnPrimaryPool->tail = &g_imeIwnnPrimaryPool->blocks[0];

	for (int i = 0; i < count; ++i) {
		g_imeIwnnPrimaryPool->blocks[i].data = reinterpret_cast<void *>(alignedData);
		g_imeIwnnPrimaryPool->blocks[i].slotPtr = NULL;
		g_imeIwnnPrimaryPool->blocks[i].prev = &g_imeIwnnPrimaryPool->blocks[i - 1];
		g_imeIwnnPrimaryPool->blocks[i].next = &g_imeIwnnPrimaryPool->blocks[i + 1];
		alignedData += IWNN_CACHE_BLOCK_SIZE;
	}
	g_imeIwnnPrimaryPool->blocks[0].prev = NULL;
	g_imeIwnnPrimaryPool->blocks[count - 1].next = NULL;

	sceKernelCreateLwMutex(&g_iwnnFileMutex, "SceImeIWnnFile", 0, 0, NULL);
	return count;
}

int ImeIwnnFileAttachSecondaryPool(void *mem, int size)
{
	if (g_imeIwnnPrimaryPool == NULL)
		return -1;

	ImeIwnnCachePool *pool = static_cast<ImeIwnnCachePool *>(mem);
	uintptr_t alignedData =
		(reinterpret_cast<uintptr_t>(mem) +
		 16 * static_cast<uint16_t>(size / IWNN_CACHE_BLOCK_SIZE) + 15 +
		 IWNN_CACHE_BLOCK_SIZE) &
		static_cast<uintptr_t>(-IWNN_CACHE_BLOCK_SIZE);
	int avail = size - static_cast<int>(alignedData - reinterpret_cast<uintptr_t>(mem));
	uint16_t count = static_cast<uint16_t>(avail / IWNN_CACHE_BLOCK_SIZE);

	pool->numBlocks = count;
	g_imeIwnnSecondaryPool = pool;

	for (int i = 0; i < count; ++i) {
		g_imeIwnnSecondaryPool->blocks[i].data = reinterpret_cast<void *>(alignedData);
		g_imeIwnnSecondaryPool->blocks[i].slotPtr = NULL;
		g_imeIwnnSecondaryPool->blocks[i].prev = &g_imeIwnnSecondaryPool->blocks[i - 1];
		g_imeIwnnSecondaryPool->blocks[i].next = &g_imeIwnnSecondaryPool->blocks[i + 1];
		alignedData += IWNN_CACHE_BLOCK_SIZE;
	}
	g_imeIwnnSecondaryPool->blocks[count - 1].next = NULL;

	ImeIwnnCacheBlock *last = g_imeIwnnPrimaryPool->tail;
	while (last->next != NULL)
		last = last->next;
	g_imeIwnnSecondaryPool->blocks[0].prev = last;
	last->next = &g_imeIwnnSecondaryPool->blocks[0];
	return count;
}

void *ImeIwnnFileDestroyPool()
{
	sceKernelDeleteLwMutex(&g_iwnnFileMutex);
	if (g_imeIwnnPrimaryPool != NULL && g_imeIwnnSecondaryPool == NULL) {
		for (int i = 0; i < g_imeIwnnPrimaryPool->numBlocks; ++i)
			DetachBlock(&g_imeIwnnPrimaryPool->blocks[i]);
		ImeIwnnCachePool *pool = g_imeIwnnPrimaryPool;
		g_imeIwnnPrimaryPool = NULL;
		return pool;
	}
	return NULL;
}

void *ImeIwnnFileDetachSecondaryPool()
{
	sceKernelLockLwMutex(&g_iwnnFileMutex, 1, NULL);
	if (g_imeIwnnSecondaryPool != NULL) {
		for (int i = 0; i < g_imeIwnnSecondaryPool->numBlocks; ++i)
			DetachBlock(&g_imeIwnnSecondaryPool->blocks[i]);
		ImeIwnnCachePool *pool = g_imeIwnnSecondaryPool;
		g_imeIwnnSecondaryPool = NULL;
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
	if (g_imeIwnnSecondaryPool == NULL) {
		sceKernelUnlockLwMutex(&g_iwnnFileMutex, 1);
		--state->retryCount;
		sceKernelDelayThread(1000);
		return state->retryCount;
	}

	ImeIwnnCacheBlock *tail = g_imeIwnnPrimaryPool->tail;
	ImeIwnnCacheBlock *tailNext = tail->next;
	if (tailNext != NULL) {
		int idx = state->nextBlockIdx;
		int count = fh->numCacheBlocks;
		while (idx < count && fh->blockSlots[idx] != NULL)
			++idx;
		if (idx < count) {
			g_imeIwnnPrimaryPool->tail = tailNext;
			if (tail != g_imeIwnnPrimaryPool->head) {
				if (tail->next != NULL)
					tail->next->prev = tail->prev;
				if (tail->prev != NULL)
					tail->prev->next = tail->next;
				g_imeIwnnPrimaryPool->head->prev = tail;
				tail->prev = NULL;
				tail->next = g_imeIwnnPrimaryPool->head;
				g_imeIwnnPrimaryPool->head = tail;
			}
			if (tail->slotPtr != NULL) {
				*tail->slotPtr = NULL;
				tail->slotPtr = NULL;
			}
			fh->blockSlots[idx] = tail;
			tail->slotPtr = &fh->blockSlots[idx];
			ret = sceIoPread(fh->fd, tail->data, IWNN_CACHE_BLOCK_SIZE,
					 static_cast<SceOff>(idx * IWNN_CACHE_BLOCK_SIZE));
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
	    g_imeIwnnPrimaryPool != NULL)
		return 4 * (static_cast<int32_t>(st.st_size) / IWNN_CACHE_BLOCK_SIZE) + 20;

	return 16;
}

ImeIwnnFileHandle *ImeIwnnFileOpen(const char *path, const char *mode, void *mem)
{
	if (mem == NULL)
		return NULL;
	(void)mode;

	ImeIwnnFileHandle *fh = static_cast<ImeIwnnFileHandle *>(mem);
	sce_paf_memset(fh, 0, 16);

	fh->fd = sceIoOpen(path, SCE_O_RDONLY, 0);
	if (fh->fd >= 0) {
		fh->fileSize = sceIoLseek32(fh->fd, 0, SCE_SEEK_END);
		sceIoLseek32(fh->fd, 0, SCE_SEEK_SET);
		if (fh->fileSize >= 0) {
			if (fh->fileSize > IWNN_MIN_CACHED_FILE_SIZE && g_imeIwnnPrimaryPool != NULL)
				fh->numCacheBlocks =
					static_cast<uint16_t>(fh->fileSize / IWNN_CACHE_BLOCK_SIZE + 1);
			else
				fh->numCacheBlocks = 0;
			sce_paf_memset(fh->blockSlots, 0, 4 * static_cast<size_t>(fh->numCacheBlocks));

			if (g_imeIwnnPrimaryPool == NULL)
				return fh;

			uint32_t ioctlParam[8];
			sce_paf_memset(ioctlParam, 0, sizeof(ioctlParam));
			ioctlParam[3] = IWNN_CACHE_BLOCK_SIZE;
			ioctlParam[5] = 8;
			if (sceIoIoctl(fh->fd, 0x1001u, ioctlParam, sizeof(ioctlParam), NULL, 0) >= 0)
				return fh;
		}
	}

	sceIoClose(fh->fd);
	return NULL;
}

int ImeIwnnFileSeek(ImeIwnnFileHandle *fh, int offset, int whence)
{
	(void)whence;
	if (offset > fh->fileSize)
		return -1;
	fh->pos = offset;
	return 0;
}

static __attribute__((noinline)) int ReadAlignedBlock(ImeIwnnFileHandle *fh, void *dst, SceSize size)
{
	int blockIdx = fh->pos / IWNN_CACHE_BLOCK_SIZE;
	ImeIwnnCacheBlock *blk = g_imeIwnnPrimaryPool->tail;
	if (blk->next != NULL)
		g_imeIwnnPrimaryPool->tail = blk->next;
	else
		g_imeIwnnPrimaryPool->tail = blk->prev;
	if (blk != g_imeIwnnPrimaryPool->head) {
		if (blk->next != NULL)
			blk->next->prev = blk->prev;
		if (blk->prev != NULL)
			blk->prev->next = blk->next;
		g_imeIwnnPrimaryPool->head->prev = blk;
		blk->prev = NULL;
		blk->next = g_imeIwnnPrimaryPool->head;
		g_imeIwnnPrimaryPool->head = blk;
	}
	if (blk->slotPtr != NULL) {
		*blk->slotPtr = NULL;
		blk->slotPtr = NULL;
	}
	fh->blockSlots[blockIdx] = blk;
	blk->slotPtr = &fh->blockSlots[blockIdx];

	ImeIwnnCacheBlock *slot = fh->blockSlots[blockIdx];
	SceSize toRead = IWNN_CACHE_BLOCK_SIZE;
	if (fh->pos + IWNN_CACHE_BLOCK_SIZE >= fh->fileSize)
		toRead = static_cast<SceSize>(fh->fileSize - fh->pos);

	int nread = sceIoPread(fh->fd, slot->data, toRead, static_cast<SceOff>(fh->pos));
	sce_paf_memcpy(dst, slot->data, size);
	fh->pos += static_cast<int>(toRead);
	return nread;
}

static __attribute__((noinline)) int ReadUncachedSpan(ImeIwnnFileHandle *fh, char *dst, SceSize size)
{
	int origPos = fh->pos;
	uint8_t tmp[IWNN_CACHE_BLOCK_SIZE];
	int ret;
	if (origPos % IWNN_CACHE_BLOCK_SIZE != 0) {
		fh->pos = (origPos / IWNN_CACHE_BLOCK_SIZE) * IWNN_CACHE_BLOCK_SIZE;
		ret = ReadAlignedBlock(fh, tmp, IWNN_CACHE_BLOCK_SIZE);
		int mod = origPos % IWNN_CACHE_BLOCK_SIZE;
		if (mod + static_cast<int>(size) > IWNN_CACHE_BLOCK_SIZE) {
			sce_paf_memcpy(dst, &tmp[mod], IWNN_CACHE_BLOCK_SIZE - mod);
			ret = ReadAlignedBlock(fh, tmp, IWNN_CACHE_BLOCK_SIZE);
			sce_paf_memcpy(dst + (IWNN_CACHE_BLOCK_SIZE - mod), tmp,
				       mod + size - IWNN_CACHE_BLOCK_SIZE);
		} else {
			sce_paf_memcpy(dst, &tmp[mod], size);
		}
		fh->pos = origPos + static_cast<int>(size);
	} else {
		ret = ReadAlignedBlock(fh, dst, size);
	}
	return ret;
}

int ImeIwnnFileRead(ImeIwnnFileHandle *fh, void *dst, int size)
{
	char *out = static_cast<char *>(dst);
	int result = size;

	sceKernelLockLwMutex(&g_iwnnFileMutex, 1, NULL);
	int curPos = fh->pos;
	if (g_imeIwnnPrimaryPool == NULL || size > IWNN_CACHE_BLOCK_SIZE || fh->numCacheBlocks == 0) {
		int nread = sceIoPread(fh->fd, out, static_cast<SceSize>(size),
				       static_cast<SceOff>(curPos));
		if (nread > 0)
			fh->pos += size;
		result = nread;
	} else {
		bool handled = false;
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
					handled = true;
				} else {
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
						handled = true;
					}
				}
			}
		}
		if (!handled)
			result = ReadUncachedSpan(fh, out, static_cast<SceSize>(size));
	}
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
		if (blk != g_imeIwnnPrimaryPool->tail) {
			if (blk->next != NULL)
				blk->next->prev = blk->prev;
			if (blk->prev != NULL)
				blk->prev->next = blk->next;
			else
				g_imeIwnnPrimaryPool->head = blk->next;
			blk->prev = g_imeIwnnPrimaryPool->tail;
			blk->next = g_imeIwnnPrimaryPool->tail->next;
			g_imeIwnnPrimaryPool->tail->next = blk;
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
