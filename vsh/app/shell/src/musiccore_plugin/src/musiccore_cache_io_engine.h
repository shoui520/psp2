/*
 * musiccore_cache_io_engine.h: MusicCoreCacheIoEngine fixed + ring-pool
 * read-ahead cache engine (3.650.011-CEX: 0x81203294..0x81206DF0, sizeof 0xD0).
 */
#ifndef VSH_APP_SHELL_MUSICCORE_CACHE_IO_ENGINE_H
#define VSH_APP_SHELL_MUSICCORE_CACHE_IO_ENGINE_H

#include <stddef.h>
#include <stdint.h>
#include "musiccore_sema.h"
#include "musiccore_evflag.h"

typedef int (*CacheIoOpenFn)(void *path, void *userArg, void *notifyArg, int extra);
typedef int (*CacheIoCloseFn)(void *fileHandle, void *notifyArg, int extra);
typedef int64_t (*CacheIoSeekFn)(void *fileHandle, int64_t offset, void *notifyArg, int extra);
typedef int (*CacheIoReadFn)(void *fileHandle, void *buf, int size, int syncFlag,
			     void *notifyArg, int extra);
typedef int (*CacheIoGetSizeFn)(void *path, int *outSize);
typedef int (*CacheIoSetPrioFn)(void *fileHandle, int prio);

struct CacheIoWorkerArg {
	void *engine;
	uint8_t poolIdx;
};

struct CacheIoPinToken {
	int blockA;
	int blockB;
};

class MusicCoreCacheIoEngine {
public:
	MusicCoreCacheIoEngine(uint8_t fixedCount, const int *fixedSizes,
			       uint8_t poolCount, const int *poolParams,
			       uint8_t cacheFlag, void *notifyCb,
			       void *notifyArg, int extra);
	virtual ~MusicCoreCacheIoEngine();

	int FreeFixedSlots();
	int FreePoolSlots();
	int StopWorkerThreads();
	int StartWorkerThreads(const int *poolParams);
	int InitFixedSlots(const int *fixedSizes);
	int InitPoolSlots(const int *poolParams);

	int SetCallbacks(void *openCb, void *closeCb, void *seekCb,
			 void *readCb, void *sizeCb, void *prioCb);
	uint8_t IsValid() const;
	int Open(void *userArg);
	int Close();
	uint8_t IsOpen() const;
	int GetSize(int64_t *outSize) const;
	int ResetError(int *outPath) const;
	int SetPath(const char *path);
	int SetReadAhead(int mode, int param);

	__attribute__((noinline)) int ReadSync(uint8_t slot, int64_t offset, uint32_t size,
					       void **outPtr, uint8_t *outIoDidRead,
					       uint32_t *outPartial);
	__attribute__((noinline)) int ReadAsync(uint8_t slot, int64_t offset, uint32_t size,
						uint8_t pinFlag, void **outPtr,
						CacheIoPinToken **outPin,
						uint8_t *outIoDidRead,
						uint32_t *outPartial);
	int ReleasePin(uint8_t slot, CacheIoPinToken **ioPin);

	int FindBlock(int64_t targetOffset, int stateMask, int blockCount, int direction,
		      const int64_t *offsets, const int *states, int startIdx, int *outErr);
	int PrepareBlock(int blockIdx, int64_t targetOffset, int blockSize, int totalBlocks,
			 int readAheadMode, uint8_t **bufs, int64_t *offsets, int *states,
			 int *refCounts, int *validLens, int pinA, int pinB,
			 uint8_t syncFlag, uint8_t *outNeedsRead);
	int64_t ScoreBlock(int blockIdx, int64_t targetOffset, uint8_t spansTwo,
			   int readAheadMode, int lastBlock, uint32_t blockSize,
			   int blockCount, int64_t *offsets, const int *states,
			   const int *refCounts, int pinA, int pinB,
			   int contigStart, int contigLen,
			   int64_t winStart, int64_t winEnd);
	int FindContiguousRun(int totalBlocks, const int64_t *offsets, int blockSize,
			      int64_t winStart, int64_t winEnd, int *outLen);
	int LoadPoolRange(uint8_t slot, int64_t offset, uint32_t size, uint8_t pinFlag,
			  void **outPtr, CacheIoPinToken **outPin,
			  uint8_t *outIoDidRead, int *outErr);
	void FillPendingBlocks(uint8_t poolIdx);
	void WorkerLoop(uint8_t poolIdx);
	static int WorkerThreadEntry(uint32_t args, void *argp);

	uint8_t m_fixedCount;			/* +0x04 */
	uint8_t m_fixedPad[3];			/* +0x05..+0x07 */
	int *m_fixedSizes;			/* +0x08 */
	void **m_fixedRawBufs;			/* +0x0C */
	uint8_t **m_fixedBufA;			/* +0x10 */
	uint8_t **m_fixedBufB;			/* +0x14 */
	int64_t *m_fixedOffA;			/* +0x18 */
	int64_t *m_fixedOffB;			/* +0x1C */
	int *m_fixedLenA;			/* +0x20 */
	int *m_fixedLenB;			/* +0x24 */
	uint8_t m_poolCount;			/* +0x28 */
	uint8_t m_poolPad[3];			/* +0x29..+0x2B */
	int *m_poolBlockSizes;			/* +0x2C */
	int *m_poolBlockCounts;			/* +0x30 */
	int64_t *m_poolWinStart;		/* +0x34 */
	int64_t *m_poolWinEnd;			/* +0x38 */
	void **m_poolLastPtr;			/* +0x3C */
	int *m_poolLastBlock;			/* +0x40 */
	uint8_t ***m_poolBufs;			/* +0x44 */
	int **m_poolValidLens;			/* +0x48 */
	int **m_poolStates;			/* +0x4C */
	int64_t **m_poolOffsets;		/* +0x50 */
	int **m_poolRefCounts;			/* +0x54 */
	void **m_poolRawBufs;			/* +0x58 */
	void *m_notifyCb;			/* +0x5C */
	uint8_t m_closing;			/* +0x60 */
	uint8_t m_closingPad[3];		/* +0x61..+0x63 */
	MusicCoreEventFlag *m_evFlags;		/* +0x64 */
	MusicCoreSema *m_poolSemas;		/* +0x68 */
	int *m_workerIds;			/* +0x6C */
	uint8_t *m_workerKick;			/* +0x70 */
	uint8_t *m_workerStop;			/* +0x74 */
	uint8_t *m_workerBusy;			/* +0x78 */
	MusicCoreSema m_seekLock;		/* +0x7C..+0x83 */
	const char *m_path;			/* +0x84 */
	void *m_fileHandle;			/* +0x88 */
	int m_handleAlign;			/* +0x8C */
	int64_t m_fileSize;			/* +0x90..+0x97 */
	int m_readAheadMode;			/* +0x98 */
	int m_readAheadParam;			/* +0x9C */
	uint8_t m_fixedInited;			/* +0xA0 */
	uint8_t m_poolInited;			/* +0xA1 */
	uint8_t m_threadsInited;		/* +0xA2 */
	uint8_t m_valid;			/* +0xA3 */
	CacheIoOpenFn m_openCb;			/* +0xA4 */
	CacheIoCloseFn m_closeCb;		/* +0xA8 */
	CacheIoSeekFn m_seekCb;			/* +0xAC */
	CacheIoReadFn m_readCb;			/* +0xB0 */
	CacheIoGetSizeFn m_sizeCb;		/* +0xB4 */
	CacheIoSetPrioFn m_prioCb;		/* +0xB8 */
	uint8_t m_hasCallbacks;			/* +0xBC */
	uint8_t m_cbPad[3];			/* +0xBD..+0xBF */
	int m_errA;				/* +0xC0 */
	int m_errB;				/* +0xC4 */
	void *m_notifyArg;			/* +0xC8 */
	int m_extra;				/* +0xCC */
};

#endif /* VSH_APP_SHELL_MUSICCORE_CACHE_IO_ENGINE_H */
