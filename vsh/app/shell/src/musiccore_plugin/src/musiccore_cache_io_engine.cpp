/*
 * musiccore_cache_io_engine.cpp: MusicCoreCacheIoEngine fixed + ring-pool
 * read-ahead cache engine (3.650.011-CEX: 0x81203294..0x81206DF0).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/new>
#include <std/string.h>
#include <allocator/heap_allocator.h>
#include "musiccore_cache_io_engine.h"
#include "musiccore_heap.h"
#include "musiccore_bufpool.h"
#include "musiccore_thread.h"
#include "musiccore_thread_mgr.h"
#include "musiccore_util.h"

void *operator new(size_t size, paf::memory::HeapAllocator *heap) throw();
void *operator new[](size_t size, paf::memory::HeapAllocator *heap) throw();

#define CACHEIO_ERR_OPEN_FAIL	((int)0x8000C001u)
#define CACHEIO_ERR_CLOSE_FAIL	((int)0x8000C002u)
#define CACHEIO_ERR_NOT_OPEN	((int)0x8000C005u)
#define CACHEIO_ERR_ALREADY_OPEN ((int)0x8000C006u)
#define CACHEIO_ERR_EOF		((int)0x8000C007u)
#define CACHEIO_ERR_NO_CALLBACK	((int)0x8000C0F1u)
#define CACHEIO_ERR_BAD_PARAM	((int)0x8000C0FFu)
#define CACHEIO_ERR_INTERNAL	((int)0x8000CFFFu)

/* 0x8120305C / 0x81203070 / 0x81206DDC */
static uint8_t *allocZeroBytes(uint32_t count)
{
	return new (musicCoreGetAllocator()) uint8_t[count];
}

static int *allocIntArray(uint32_t count)
{
	return new (musicCoreGetAllocator()) int[count];
}

static __attribute__((noinline)) int64_t *allocInt64Array(uint32_t count)
{
	return new (musicCoreGetAllocator()) int64_t[count];
}

/* 0x8120424C */
uint8_t MusicCoreCacheIoEngine::IsValid() const
{
	return m_valid;
}

/* 0x812043BC */
uint8_t MusicCoreCacheIoEngine::IsOpen() const
{
	return (m_fileHandle != NULL) ? 1 : 0;
}

/* 0x81203294 */
int MusicCoreCacheIoEngine::FreeFixedSlots()
{
	if (m_fixedSizes != NULL && m_fixedRawBufs != NULL && m_fixedBufA != NULL &&
	    m_fixedBufB != NULL && m_fixedOffA != NULL && m_fixedOffB != NULL &&
	    m_fixedLenA != NULL && m_fixedLenB != NULL) {
		for (uint8_t i = 0; i < m_fixedCount; ++i) {
			if (m_fixedRawBufs[i] != NULL) {
				MusicCoreBufPoolMgr::GetInstance()->FreeKind1(m_fixedRawBufs[i]);
			}
		}
	}
	if (m_fixedBufA != NULL) { delete[] m_fixedBufA; m_fixedBufA = NULL; }
	if (m_fixedBufB != NULL) { delete[] m_fixedBufB; m_fixedBufB = NULL; }
	if (m_fixedOffA != NULL) { delete[] m_fixedOffA; m_fixedOffA = NULL; }
	if (m_fixedOffB != NULL) { delete[] m_fixedOffB; m_fixedOffB = NULL; }
	if (m_fixedLenA != NULL) { delete[] m_fixedLenA; m_fixedLenA = NULL; }
	if (m_fixedLenB != NULL) { delete[] m_fixedLenB; m_fixedLenB = NULL; }
	if (m_fixedRawBufs != NULL) { delete[] m_fixedRawBufs; m_fixedRawBufs = NULL; }
	if (m_fixedSizes != NULL) { delete[] m_fixedSizes; m_fixedSizes = NULL; }
	m_fixedInited = 0;
	return 0;
}

/* 0x81203352 */
int MusicCoreCacheIoEngine::FreePoolSlots()
{
	if (m_poolBlockSizes != NULL && m_poolBlockCounts != NULL &&
	    m_poolWinStart != NULL && m_poolWinEnd != NULL &&
	    m_poolLastPtr != NULL && m_poolLastBlock != NULL &&
	    m_poolBufs != NULL && m_poolValidLens != NULL &&
	    m_poolStates != NULL && m_poolOffsets != NULL &&
	    m_poolRefCounts != NULL && m_poolRawBufs != NULL) {
		for (uint8_t i = 0; i < m_poolCount; ++i) {
			if (m_poolBufs[i] != NULL) { delete[] m_poolBufs[i]; m_poolBufs[i] = NULL; }
			if (m_poolValidLens[i] != NULL) { delete[] m_poolValidLens[i]; m_poolValidLens[i] = NULL; }
			if (m_poolStates[i] != NULL) { delete[] m_poolStates[i]; m_poolStates[i] = NULL; }
			if (m_poolOffsets[i] != NULL) { delete[] m_poolOffsets[i]; m_poolOffsets[i] = NULL; }
			if (m_poolRefCounts[i] != NULL) { delete[] m_poolRefCounts[i]; m_poolRefCounts[i] = NULL; }
			if (m_poolRawBufs[i] != NULL) {
				MusicCoreBufPoolMgr::GetInstance()->FreeKind0(m_poolRawBufs[i]);
			}
		}
	}
	if (m_poolBlockSizes != NULL) { delete[] m_poolBlockSizes; m_poolBlockSizes = NULL; }
	if (m_poolBlockCounts != NULL) { delete[] m_poolBlockCounts; m_poolBlockCounts = NULL; }
	if (m_poolWinStart != NULL) { delete[] m_poolWinStart; m_poolWinStart = NULL; }
	if (m_poolWinEnd != NULL) { delete[] m_poolWinEnd; m_poolWinEnd = NULL; }
	if (m_poolLastPtr != NULL) { delete[] m_poolLastPtr; m_poolLastPtr = NULL; }
	if (m_poolLastBlock != NULL) { delete[] m_poolLastBlock; m_poolLastBlock = NULL; }
	if (m_poolBufs != NULL) { delete[] m_poolBufs; m_poolBufs = NULL; }
	if (m_poolValidLens != NULL) { delete[] m_poolValidLens; m_poolValidLens = NULL; }
	if (m_poolStates != NULL) { delete[] m_poolStates; m_poolStates = NULL; }
	if (m_poolOffsets != NULL) { delete[] m_poolOffsets; m_poolOffsets = NULL; }
	if (m_poolRefCounts != NULL) { delete[] m_poolRefCounts; m_poolRefCounts = NULL; }
	if (m_poolRawBufs != NULL) { delete[] m_poolRawBufs; m_poolRawBufs = NULL; }
	if (m_poolSemas != NULL) {
		for (int i = static_cast<int>(m_poolCount) - 1; i >= 0; --i)
			m_poolSemas[i].~MusicCoreSema();
		operator delete[](reinterpret_cast<uint32_t *>(m_poolSemas) - 2);
		m_poolSemas = NULL;
	}
	m_poolInited = 0;
	return 0;
}

/* 0x81203598 */
int MusicCoreCacheIoEngine::StopWorkerThreads()
{
	if (m_evFlags != NULL && m_poolSemas != NULL && m_workerIds != NULL &&
	    m_workerKick != NULL && m_workerStop != NULL && m_workerBusy != NULL) {
		for (uint8_t i = 0; i < m_poolCount; ++i) {
			if (musicCoreIsSuccessStatus(static_cast<uint32_t>(m_workerIds[i]))) {
				m_poolSemas[i].Lock();
				m_workerStop[i] = 1;
				m_evFlags[i].Set(0xFFFFFFFFu);
				m_poolSemas[i].Unlock();
			}
		}
		for (uint8_t i = 0; i < m_poolCount; ++i) {
			if (musicCoreIsSuccessStatus(static_cast<uint32_t>(m_workerIds[i]))) {
				MusicCoreThreadMgr::GetInstance()->JoinWorker(m_workerIds[i]);
			}
		}
	}
	if (m_evFlags != NULL) {
		for (int i = static_cast<int>(m_poolCount) - 1; i >= 0; --i)
			m_evFlags[i].~MusicCoreEventFlag();
		operator delete[](reinterpret_cast<uint32_t *>(m_evFlags) - 2);
		m_evFlags = NULL;
	}
	if (m_workerIds != NULL) { delete[] m_workerIds; m_workerIds = NULL; }
	if (m_workerKick != NULL) { delete[] m_workerKick; m_workerKick = NULL; }
	if (m_workerStop != NULL) { delete[] m_workerStop; m_workerStop = NULL; }
	if (m_workerBusy != NULL) { delete[] m_workerBusy; m_workerBusy = NULL; }
	m_threadsInited = 0;
	return 0;
}

/* 0x812036E8 */
int MusicCoreCacheIoEngine::StartWorkerThreads(const int *poolParams)
{
	if (m_poolCount == 0)
		return 0;
	if (m_poolCount > 127 || poolParams == NULL)
		return CACHEIO_ERR_BAD_PARAM;

	uint32_t *evRaw = static_cast<uint32_t *>(
		operator new[](sizeof(MusicCoreEventFlag) * m_poolCount + 8u, musicCoreGetAllocator()));
	if (evRaw != NULL) {
		evRaw[0] = sizeof(MusicCoreEventFlag);
		evRaw[1] = m_poolCount;
		m_evFlags = reinterpret_cast<MusicCoreEventFlag *>(evRaw + 2);
		for (uint8_t i = 0; i < m_poolCount; ++i)
			new (&m_evFlags[i]) MusicCoreEventFlag("SceShellMusicCoreCommonCond");
	}
	m_workerIds = allocIntArray(m_poolCount);
	m_workerKick = allocZeroBytes(m_poolCount);
	m_workerStop = allocZeroBytes(m_poolCount);
	m_workerBusy = allocZeroBytes(m_poolCount);
	if (m_evFlags == NULL || m_workerIds == NULL || m_workerKick == NULL ||
	    m_workerStop == NULL || m_workerBusy == NULL) {
		StopWorkerThreads();
		return CACHEIO_ERR_INTERNAL;
	}

	for (uint8_t i = 0; i < m_poolCount; ++i) {
		m_workerKick[i] = 0;
		m_workerStop[i] = 0;
		m_workerBusy[i] = 0;
		CacheIoWorkerArg *arg = static_cast<CacheIoWorkerArg *>(
			operator new(sizeof(CacheIoWorkerArg), musicCoreGetAllocator()));
		if (arg != NULL) {
			arg->engine = this;
			arg->poolIdx = static_cast<uint8_t>(i + 1);
		}
		if (MusicCoreThreadMgr::GetInstance()->StartWorker(
			    0, &MusicCoreCacheIoEngine::WorkerThreadEntry,
			    4, arg, &m_workerIds[i]) != 0) {
			if (arg != NULL)
				operator delete(arg);
			m_workerIds[i] = -1;
			return CACHEIO_ERR_INTERNAL;
		}
	}
	m_threadsInited = 1;
	return 0;
}

/* 0x812038D0 */
int MusicCoreCacheIoEngine::InitFixedSlots(const int *fixedSizes)
{
	if (m_fixedCount == 0)
		return 0;
	if (m_fixedCount > 127 || fixedSizes == NULL)
		return CACHEIO_ERR_BAD_PARAM;

	m_fixedSizes = allocIntArray(m_fixedCount);
	m_fixedRawBufs = reinterpret_cast<void **>(allocIntArray(m_fixedCount));
	m_fixedBufA = reinterpret_cast<uint8_t **>(allocIntArray(m_fixedCount));
	m_fixedBufB = reinterpret_cast<uint8_t **>(allocIntArray(m_fixedCount));
	m_fixedOffA = allocInt64Array(m_fixedCount);
	m_fixedOffB = allocInt64Array(m_fixedCount);
	m_fixedLenA = allocIntArray(m_fixedCount);
	m_fixedLenB = allocIntArray(m_fixedCount);

	if (m_fixedSizes == NULL || m_fixedRawBufs == NULL || m_fixedBufA == NULL ||
	    m_fixedBufB == NULL || m_fixedOffA == NULL || m_fixedOffB == NULL ||
	    m_fixedLenA == NULL || m_fixedLenB == NULL) {
		FreeFixedSlots();
		return CACHEIO_ERR_INTERNAL;
	}

	int ret = 0;
	for (uint8_t i = 0; i < m_fixedCount; ++i) {
		m_fixedSizes[i] = fixedSizes[i];
		void *raw = MusicCoreBufPoolMgr::GetInstance()->AllocKind1();
		m_fixedRawBufs[i] = raw;
		if (raw != NULL) {
			uintptr_t aligned = (reinterpret_cast<uintptr_t>(raw) + 63u) & ~static_cast<uintptr_t>(63u);
			m_fixedBufA[i] = reinterpret_cast<uint8_t *>(aligned);
			m_fixedBufB[i] = reinterpret_cast<uint8_t *>(aligned + static_cast<uint32_t>(m_fixedSizes[i]));
			m_fixedOffA[i] = -1;
			m_fixedOffB[i] = -1;
			m_fixedLenA[i] = -1;
			m_fixedLenB[i] = -1;
		} else {
			ret = CACHEIO_ERR_INTERNAL;
		}
	}
	m_fixedInited = 1;
	return ret;
}

/* 0x81203A7C */
int MusicCoreCacheIoEngine::InitPoolSlots(const int *poolParams)
{
	if (m_poolCount == 0)
		return 0;
	if (m_poolCount > 127 || poolParams == NULL)
		return CACHEIO_ERR_BAD_PARAM;

	m_poolBlockSizes = allocIntArray(m_poolCount);
	m_poolBlockCounts = allocIntArray(m_poolCount);
	m_poolWinStart = allocInt64Array(m_poolCount);
	m_poolWinEnd = allocInt64Array(m_poolCount);
	m_poolLastPtr = reinterpret_cast<void **>(allocIntArray(m_poolCount));
	m_poolLastBlock = allocIntArray(m_poolCount);
	m_poolBufs = reinterpret_cast<uint8_t ***>(allocIntArray(m_poolCount));
	m_poolValidLens = reinterpret_cast<int **>(allocIntArray(m_poolCount));
	m_poolStates = reinterpret_cast<int **>(allocIntArray(m_poolCount));
	m_poolOffsets = reinterpret_cast<int64_t **>(allocIntArray(m_poolCount));
	m_poolRefCounts = reinterpret_cast<int **>(allocIntArray(m_poolCount));
	m_poolRawBufs = reinterpret_cast<void **>(allocIntArray(m_poolCount));

	uint32_t *semaRaw = static_cast<uint32_t *>(
		operator new[](sizeof(MusicCoreSema) * m_poolCount + 8u, musicCoreGetAllocator()));
	if (semaRaw != NULL) {
		semaRaw[0] = sizeof(MusicCoreSema);
		semaRaw[1] = m_poolCount;
		m_poolSemas = reinterpret_cast<MusicCoreSema *>(semaRaw + 2);
		for (uint8_t i = 0; i < m_poolCount; ++i)
			new (&m_poolSemas[i]) MusicCoreSema("SceShellMusicCoreCommonLock");
	}

	if (m_poolBlockSizes == NULL || m_poolBlockCounts == NULL ||
	    m_poolWinStart == NULL || m_poolWinEnd == NULL ||
	    m_poolLastPtr == NULL || m_poolLastBlock == NULL ||
	    m_poolBufs == NULL || m_poolValidLens == NULL ||
	    m_poolStates == NULL || m_poolOffsets == NULL ||
	    m_poolRefCounts == NULL || m_poolRawBufs == NULL ||
	    m_poolSemas == NULL) {
		FreePoolSlots();
		return CACHEIO_ERR_INTERNAL;
	}

	for (uint8_t i = 0; i < m_poolCount; ++i) {
		int blkSize = poolParams[i * 2];
		int blkCount = poolParams[i * 2 + 1];
		m_poolBlockSizes[i] = blkSize;
		m_poolBlockCounts[i] = blkCount;
		m_poolWinStart[i] = -1;
		m_poolWinEnd[i] = -1;
		m_poolLastPtr[i] = NULL;
		m_poolLastBlock[i] = -1;

		uint32_t allocCount = static_cast<uint32_t>(blkCount + 1);
		m_poolBufs[i] = reinterpret_cast<uint8_t **>(allocIntArray(allocCount));
		m_poolValidLens[i] = allocIntArray(allocCount);
		m_poolStates[i] = allocIntArray(allocCount);
		m_poolOffsets[i] = allocInt64Array(allocCount);
		m_poolRefCounts[i] = allocIntArray(allocCount);
		m_poolRawBufs[i] = MusicCoreBufPoolMgr::GetInstance()->AllocKind0();

		if (m_poolBufs[i] == NULL || m_poolValidLens[i] == NULL ||
		    m_poolStates[i] == NULL || m_poolOffsets[i] == NULL ||
		    m_poolRefCounts[i] == NULL || m_poolRawBufs[i] == NULL) {
			return CACHEIO_ERR_INTERNAL;
		}

		uintptr_t aligned = (reinterpret_cast<uintptr_t>(m_poolRawBufs[i]) + 63u) & ~static_cast<uintptr_t>(63u);
		for (uint32_t j = 0; j < allocCount; ++j) {
			m_poolBufs[i][j] = reinterpret_cast<uint8_t *>(aligned + j * static_cast<uint32_t>(blkSize));
			m_poolValidLens[i][j] = -1;
			m_poolStates[i][j] = 1;
			m_poolOffsets[i][j] = -1;
			m_poolRefCounts[i][j] = 0;
		}
	}
	m_poolInited = 1;
	return 0;
}

/* 0x81203ED0 */
MusicCoreCacheIoEngine::MusicCoreCacheIoEngine(
	uint8_t fixedCount, const int *fixedSizes,
	uint8_t poolCount, const int *poolParams,
	uint8_t cacheFlag, void *notifyCb, void *notifyArg, int extra)
	: m_fixedCount(fixedCount),
	  m_fixedSizes(NULL),
	  m_fixedRawBufs(NULL),
	  m_fixedBufA(NULL),
	  m_fixedBufB(NULL),
	  m_fixedOffA(NULL),
	  m_fixedOffB(NULL),
	  m_fixedLenA(NULL),
	  m_fixedLenB(NULL),
	  m_poolCount(poolCount),
	  m_poolBlockSizes(NULL),
	  m_poolBlockCounts(NULL),
	  m_poolWinStart(NULL),
	  m_poolWinEnd(NULL),
	  m_poolLastPtr(NULL),
	  m_poolLastBlock(NULL),
	  m_poolBufs(NULL),
	  m_poolValidLens(NULL),
	  m_poolStates(NULL),
	  m_poolOffsets(NULL),
	  m_poolRefCounts(NULL),
	  m_poolRawBufs(NULL),
	  m_notifyCb(notifyCb),
	  m_closing(0),
	  m_evFlags(NULL),
	  m_poolSemas(NULL),
	  m_workerIds(NULL),
	  m_workerKick(NULL),
	  m_workerStop(NULL),
	  m_workerBusy(NULL),
	  m_seekLock("SceShellMusicCoreCacheIoFileSeekLock"),
	  m_path(NULL),
	  m_fileHandle(NULL),
	  m_handleAlign(0),
	  m_fileSize(-1),
	  m_readAheadMode(0),
	  m_readAheadParam(0),
	  m_fixedInited(0),
	  m_poolInited(0),
	  m_threadsInited(0),
	  m_valid(0),
	  m_openCb(NULL),
	  m_closeCb(NULL),
	  m_seekCb(NULL),
	  m_readCb(NULL),
	  m_sizeCb(NULL),
	  m_prioCb(NULL),
	  m_hasCallbacks(0),
	  m_errA(-1),
	  m_errB(-1),
	  m_notifyArg(notifyArg),
	  m_extra(extra)
{
	if (InitPoolSlots(poolParams) != 0 || InitFixedSlots(fixedSizes) != 0) {
		FreePoolSlots();
		FreeFixedSlots();
		return;
	}
	if (m_poolCount != 0 && cacheFlag != 0 && StartWorkerThreads(poolParams) != 0) {
		StopWorkerThreads();
		FreePoolSlots();
		FreeFixedSlots();
		return;
	}
	m_valid = 1;
}

/* 0x81204046 / 0x8120407C */
MusicCoreCacheIoEngine::~MusicCoreCacheIoEngine()
{
	StopWorkerThreads();
	FreePoolSlots();
	FreeFixedSlots();
	m_valid = 0;
}

/* 0x812040B6 */
int MusicCoreCacheIoEngine::SetCallbacks(void *openCb, void *closeCb, void *seekCb,
					 void *readCb, void *sizeCb, void *prioCb)
{
	if (openCb == NULL || closeCb == NULL || seekCb == NULL ||
	    readCb == NULL || sizeCb == NULL || prioCb == NULL)
		return CACHEIO_ERR_BAD_PARAM;
	if (m_fileHandle != NULL)
		return CACHEIO_ERR_ALREADY_OPEN;

	if (m_fixedInited != 0) {
		for (uint8_t i = 0; i < m_fixedCount; ++i) {
			m_fixedOffA[i] = -1;
			m_fixedOffB[i] = -1;
			m_fixedLenA[i] = -1;
			m_fixedLenB[i] = -1;
		}
	}
	if (m_poolInited != 0) {
		for (uint8_t i = 0; i < m_poolCount; ++i) {
			m_poolWinStart[i] = -1;
			m_poolWinEnd[i] = -1;
			int n = m_poolBlockCounts[i] + 1;
			for (int j = 0; j < n; ++j) {
				m_poolValidLens[i][j] = -1;
				m_poolStates[i][j] = 1;
				m_poolOffsets[i][j] = -1;
				m_poolRefCounts[i][j] = 0;
			}
		}
	}

	m_openCb = reinterpret_cast<CacheIoOpenFn>(openCb);
	m_closeCb = reinterpret_cast<CacheIoCloseFn>(closeCb);
	m_seekCb = reinterpret_cast<CacheIoSeekFn>(seekCb);
	m_readCb = reinterpret_cast<CacheIoReadFn>(readCb);
	m_sizeCb = reinterpret_cast<CacheIoGetSizeFn>(sizeCb);
	m_prioCb = reinterpret_cast<CacheIoSetPrioFn>(prioCb);
	m_hasCallbacks = 1;
	return 0;
}

/* 0x81204252 */
int MusicCoreCacheIoEngine::Open(void *userArg)
{
	if (m_hasCallbacks == 0)
		return CACHEIO_ERR_NO_CALLBACK;
	int size32 = 0;
	int ret = m_sizeCb(const_cast<char *>(m_path), &size32);
	if (ret < 0) {
		m_fileSize = -1;
		return ret;
	}
	m_fileSize = size32;
	if (m_openCb(const_cast<char *>(m_path), userArg, m_notifyArg, m_extra) != 0)
		return CACHEIO_ERR_OPEN_FAIL;
	m_fileHandle = userArg;
	return 0;
}

/* 0x812042EA */
int MusicCoreCacheIoEngine::Close()
{
	if (m_hasCallbacks == 0)
		return CACHEIO_ERR_NO_CALLBACK;
	if (m_threadsInited != 0) {
		for (uint8_t i = 0; i < m_poolCount; ++i) {
			m_poolSemas[i].Lock();
			m_closing = 1;
			while (m_workerBusy[i] != 0) {
				m_evFlags[i].Set(1u);
				m_evFlags[i].WaitWithLock(&m_poolSemas[i], 0x10u, NULL);
			}
		}
	}
	int ret = -1;
	if (m_fileHandle != NULL)
		ret = m_closeCb(m_fileHandle, m_notifyArg, m_extra);
	if (m_threadsInited != 0) {
		m_closing = 0;
		for (uint8_t i = 0; i < m_poolCount; ++i)
			m_poolSemas[i].Unlock();
	}
	if (ret < 0)
		return CACHEIO_ERR_CLOSE_FAIL;
	m_fileHandle = NULL;
	return 0;
}

/* 0x812043C8 */
int MusicCoreCacheIoEngine::GetSize(int64_t *outSize) const
{
	*outSize = m_fileSize;
	return 0;
}

/* 0x812043D4 */
int MusicCoreCacheIoEngine::ResetError(int *outPath) const
{
	*outPath = static_cast<int>(reinterpret_cast<uintptr_t>(m_path));
	return 0;
}

/* 0x812043DE */
int MusicCoreCacheIoEngine::SetPath(const char *path)
{
	if (m_fileHandle != NULL)
		return CACHEIO_ERR_ALREADY_OPEN;
	if (m_fixedInited != 0) {
		for (uint8_t i = 0; i < m_fixedCount; ++i) {
			m_fixedOffA[i] = -1;
			m_fixedOffB[i] = -1;
			m_fixedLenA[i] = -1;
			m_fixedLenB[i] = -1;
		}
	}
	if (m_poolInited != 0) {
		for (uint8_t i = 0; i < m_poolCount; ++i) {
			m_poolWinStart[i] = -1;
			m_poolWinEnd[i] = -1;
			int n = m_poolBlockCounts[i] + 1;
			for (int j = 0; j < n; ++j) {
				m_poolValidLens[i][j] = -1;
				m_poolStates[i][j] = 1;
				m_poolOffsets[i][j] = -1;
				m_poolRefCounts[i][j] = 0;
			}
		}
	}
	m_path = path;
	return 0;
}

/* 0x81204518 */
int MusicCoreCacheIoEngine::SetReadAhead(int mode, int param)
{
	if (mode >= 3)
		return CACHEIO_ERR_BAD_PARAM;
	m_readAheadMode = mode;
	m_readAheadParam = param;
	return 0;
}

/* 0x81204534 */
int MusicCoreCacheIoEngine::ReadSync(uint8_t slot, int64_t offset, uint32_t size,
				     void **outPtr, uint8_t *outIoDidRead,
				     uint32_t *outPartial)
{
	if (m_hasCallbacks == 0)
		return CACHEIO_ERR_NO_CALLBACK;
	if (slot == 0)
		return CACHEIO_ERR_BAD_PARAM;
	if (slot > m_fixedCount) {
		*outPtr = NULL;
		return CACHEIO_ERR_BAD_PARAM;
	}
	if (m_fixedInited == 0) {
		*outPtr = NULL;
		return CACHEIO_ERR_INTERNAL;
	}

	uint8_t idx = static_cast<uint8_t>(slot - 1);
	uint32_t blkSize = static_cast<uint32_t>(m_fixedSizes[idx]);
	*outIoDidRead = 0;
	if (size > blkSize) {
		*outPtr = NULL;
		return CACHEIO_ERR_BAD_PARAM;
	}
	if (m_fileHandle == NULL) {
		*outPtr = NULL;
		return CACHEIO_ERR_NOT_OPEN;
	}
	if (offset < 0 || (m_fileSize > 0 && offset > m_fileSize)) {
		*outPtr = NULL;
		return CACHEIO_ERR_EOF;
	}

	int64_t blkBase = offset & ~static_cast<int64_t>(blkSize - 1u);
	int64_t nextBase = blkBase + static_cast<int64_t>(blkSize);
	int64_t endOff = offset + static_cast<int64_t>(size);
	uint32_t spill = (endOff > nextBase) ? static_cast<uint32_t>(endOff - nextBase) : 0u;

	if (spill == 0) {
		if (m_fixedOffA[idx] == blkBase) {
			if (endOff <= m_fixedOffA[idx] + m_fixedLenA[idx]) {
				*outPtr = m_fixedBufA[idx] + (offset - blkBase);
				return 0;
			}
			*outPtr = NULL;
			if (outPartial != NULL)
				*outPartial = static_cast<uint32_t>(m_fixedOffA[idx] + m_fixedLenA[idx] - offset);
			return CACHEIO_ERR_EOF;
		}
		if (m_fixedOffB[idx] == blkBase) {
			if (endOff <= m_fixedOffB[idx] + m_fixedLenB[idx]) {
				*outPtr = m_fixedBufB[idx] + (offset - blkBase);
				return 0;
			}
			*outPtr = NULL;
			if (outPartial != NULL)
				*outPartial = static_cast<uint32_t>(m_fixedOffB[idx] + m_fixedLenB[idx] - offset);
			return CACHEIO_ERR_EOF;
		}
	} else {
		if (m_fixedOffA[idx] == blkBase && m_fixedOffB[idx] == nextBase) {
			if (m_fixedLenA[idx] != static_cast<int>(blkSize)) {
				*outPtr = NULL;
				return -1;
			}
			if (static_cast<uint32_t>(m_fixedLenB[idx]) >= spill) {
				*outPtr = m_fixedBufA[idx] + (offset - blkBase);
				return 0;
			}
			*outPtr = NULL;
			if (outPartial != NULL)
				*outPartial = size - (spill - static_cast<uint32_t>(m_fixedLenB[idx]));
			return CACHEIO_ERR_EOF;
		}
	}

	/* Load first block into BufA */
	if (m_fixedOffA[idx] != blkBase) {
		m_seekLock.Lock();
		int64_t seekRet = m_seekCb(m_fileHandle, blkBase, m_notifyArg, m_extra);
		if (seekRet < 0) {
			m_seekLock.Unlock();
			*outPtr = NULL;
			if (outPartial != NULL)
				*outPartial = 0;
			return static_cast<int>(seekRet);
		}
		*outIoDidRead = 1;
		int readRet = m_readCb(m_fileHandle, m_fixedBufA[idx], static_cast<int>(blkSize),
				       1, m_notifyArg, m_extra);
		m_seekLock.Unlock();
		if (readRet < 0) {
			m_fixedOffA[idx] = -1;
			m_fixedLenA[idx] = -1;
			*outPtr = NULL;
			return readRet;
		}
		m_fixedOffA[idx] = blkBase;
		m_fixedLenA[idx] = readRet;
	}

	if (spill == 0) {
		if (endOff > m_fixedOffA[idx] + m_fixedLenA[idx]) {
			*outPtr = NULL;
			if (outPartial != NULL)
				*outPartial = static_cast<uint32_t>(m_fixedOffA[idx] + m_fixedLenA[idx] - offset);
			return CACHEIO_ERR_EOF;
		}
		*outPtr = m_fixedBufA[idx] + (offset - blkBase);
		return 0;
	}

	if (m_fixedLenA[idx] < static_cast<int>(blkSize)) {
		*outPtr = NULL;
		if (outPartial != NULL)
			*outPartial = static_cast<uint32_t>(m_fixedOffA[idx] + m_fixedLenA[idx] - offset);
		return CACHEIO_ERR_EOF;
	}

	if (m_fixedOffB[idx] != nextBase) {
		m_seekLock.Lock();
		int64_t seekRet = m_seekCb(m_fileHandle, nextBase, m_notifyArg, m_extra);
		if (seekRet < 0) {
			m_seekLock.Unlock();
			*outPtr = NULL;
			if (outPartial != NULL)
				*outPartial = 0;
			return static_cast<int>(seekRet);
		}
		*outIoDidRead = 1;
		int readRet = m_readCb(m_fileHandle, m_fixedBufB[idx], static_cast<int>(blkSize),
				       1, m_notifyArg, m_extra);
		m_seekLock.Unlock();
		if (readRet < 0) {
			m_fixedOffB[idx] = -1;
			m_fixedLenB[idx] = -1;
			*outPtr = NULL;
			return readRet;
		}
		m_fixedOffB[idx] = nextBase;
		m_fixedLenB[idx] = readRet;
	}

	if (static_cast<uint32_t>(m_fixedLenB[idx]) < spill) {
		*outPtr = NULL;
		if (outPartial != NULL)
			*outPartial = static_cast<uint32_t>(nextBase + m_fixedLenB[idx] - offset);
		return CACHEIO_ERR_EOF;
	}

	*outPtr = m_fixedBufA[idx] + (offset - blkBase);
	return 0;
}

/* 0x812052C2 */
__attribute__((noinline)) int MusicCoreCacheIoEngine::FindBlock(int64_t targetOffset, int stateMask, int blockCount,
				      int direction, const int64_t *offsets, const int *states,
				      int startIdx, int *outErr)
{
	if (offsets == NULL || states == NULL || blockCount <= 0 || startIdx >= blockCount) {
		*outErr = CACHEIO_ERR_BAD_PARAM;
		return -1;
	}
	int cur = startIdx;
	for (int i = 0; i < blockCount; ++i) {
		if ((targetOffset == -1 || offsets[cur] == targetOffset) &&
		    (states[cur] & stateMask) != 0) {
			return cur;
		}
		if (direction == 2) {
			if (--cur <= 0)
				cur = blockCount - 1;
		} else {
			if (++cur >= blockCount)
				cur = 0;
		}
	}
	return -1;
}

/* 0x81205384 */
int MusicCoreCacheIoEngine::PrepareBlock(int blockIdx, int64_t targetOffset,
					 int blockSize, int totalBlocks,
					 int readAheadMode, uint8_t **bufs,
					 int64_t *offsets, int *states,
					 int *refCounts, int *validLens,
					 int pinA, int pinB,
					 uint8_t syncFlag, uint8_t *outNeedsRead)
{
	(void)blockSize;
	(void)bufs;
	if (blockIdx == -1 || totalBlocks <= blockIdx)
		return 0;
	int st = states[blockIdx];
	if (st <= 0 || st > 8)
		return 0;
	if (st == 4 || st == 8) {
		if (offsets[blockIdx] == targetOffset)
			return 0;
		return -1;
	}
	if (st == 2) {
		if (offsets[blockIdx] == targetOffset)
			return 0;
		if (refCounts[blockIdx] != 0 || blockIdx == pinA || blockIdx == pinB)
			return -1;
	}
	int err = 0;
	int dup = FindBlock(targetOffset, 2, totalBlocks, readAheadMode, offsets, states, 0, &err);
	if (dup == -1) {
		*outNeedsRead = 1;
		validLens[blockIdx] = -1;
		offsets[blockIdx] = targetOffset;
		refCounts[blockIdx] = 0;
		states[blockIdx] = (syncFlag == 1u) ? 4 : 8;
	}
	return 0;
}

/* 0x8120550C */
int64_t MusicCoreCacheIoEngine::ScoreBlock(int blockIdx, int64_t targetOffset,
					   uint8_t spansTwo, int readAheadMode,
					   int lastBlock, uint32_t blockSize,
					   int blockCount, int64_t *offsets,
					   const int *states, const int *refCounts,
					   int pinA, int pinB,
					   int contigStart, int contigLen,
					   int64_t winStart, int64_t winEnd)
{
	if (blockIdx < 0 || blockCount <= 0 || blockCount <= blockIdx ||
	    offsets == NULL || states == NULL || refCounts == NULL)
		return 0;

	int64_t nextTarget = (spansTwo == 1u) ? (targetOffset + static_cast<int64_t>(blockSize)) : -1;
	int nextIdx = (spansTwo == 1u) ? (blockIdx + 1) : -1;
	int contigEnd = (contigLen > 0) ? (contigStart + contigLen - 1) : contigStart;

	int64_t curOff = offsets[blockIdx];
	int64_t scoreA = 0;
	if (curOff == targetOffset) {
		switch (states[blockIdx]) {
		case 1:
			offsets[blockIdx] = -1;
			scoreA = 0x200000000000000ll;
			break;
		case 2:
			scoreA = 0x400000000000000ll;
			break;
		case 4:
		case 8:
			scoreA = 0x300000000000000ll;
			break;
		default:
			return 0;
		}
	} else if (states[blockIdx] == 2) {
		if (refCounts[blockIdx] != 0 || pinA == blockIdx || pinB == blockIdx)
			return 0;
		scoreA = 0x100000000000000ll;
	} else if (states[blockIdx] == 1) {
		scoreA = 0x200000000000000ll;
	} else {
		return 0;
	}

	int64_t scoreB = 0;
	if (spansTwo == 1u) {
		switch (states[nextIdx]) {
		case 1:
			scoreB = 0x2000000000000ll;
			break;
		case 2:
			if (offsets[nextIdx] == nextTarget) {
				scoreB = 0x5000000000000ll;
			} else if (refCounts[nextIdx] == 0 && nextIdx != pinA && nextIdx != pinB) {
				scoreB = 0x1000000000000ll;
			} else {
				return 0;
			}
			break;
		case 4:
		case 8:
			if (offsets[nextIdx] != nextTarget)
				return 0;
			scoreB = 0x3000000000000ll;
			break;
		default:
			return 0;
		}
	} else {
		scoreB = 0x4000000000000ll;
	}

	int64_t winScore = 0;
	if (curOff == -1) {
		winScore = 0x300000000ll;
	} else if (readAheadMode == 2) {
		if (curOff < winStart)
			winScore = 0x100000000ll;
		else if (curOff > winEnd)
			winScore = 0x200000000ll;
	} else {
		if (curOff < winStart)
			winScore = 0x200000000ll;
		else if (curOff > winEnd)
			winScore = 0x100000000ll;
	}

	int64_t contigScore = 0;
	if (contigStart == -1) {
		contigScore = 0x10000000000ll;
	} else if (contigStart > blockIdx || contigEnd < blockIdx) {
		if (contigStart <= blockIdx) {
			int64_t expected = offsets[contigEnd] +
					   static_cast<int64_t>(blockIdx - contigEnd) * static_cast<int64_t>(blockSize);
			if (expected < m_fileSize && targetOffset == expected)
				contigScore = 0x20000000000ll;
			else
				contigScore = 0x10000000000ll;
		} else {
			int64_t delta = static_cast<int64_t>(contigStart - blockIdx) * static_cast<int64_t>(blockSize);
			if (delta <= offsets[contigStart] && targetOffset == offsets[contigStart] - delta)
				contigScore = 0x20000000000ll;
			else
				contigScore = 0x10000000000ll;
		}
	}

	int64_t distScore = 0;
	uint32_t dist = 0;
	if (lastBlock != -1 && lastBlock != blockIdx) {
		if (readAheadMode == 2) {
			if (lastBlock < blockIdx) {
				distScore = 0x2000000ll;
				dist = static_cast<uint32_t>(blockIdx - lastBlock);
			} else {
				distScore = 0x1000000ll;
				dist = static_cast<uint32_t>(lastBlock - blockIdx);
			}
		} else {
			if (lastBlock > blockIdx) {
				distScore = 0x2000000ll;
				dist = static_cast<uint32_t>(lastBlock - blockIdx);
			} else {
				distScore = 0x1000000ll;
				dist = static_cast<uint32_t>(blockIdx - lastBlock);
			}
		}
		if (dist >= 256u)
			dist = 255u;
	}

	return scoreA + scoreB + winScore + contigScore + distScore +
	       (static_cast<int64_t>(dist) << 16) + 0xFFFFll;
}

/* 0x81205926 */
int MusicCoreCacheIoEngine::FindContiguousRun(int totalBlocks, const int64_t *offsets,
					      int blockSize, int64_t winStart,
					      int64_t winEnd, int *outLen)
{
	if (winStart == -1 || winEnd == -1 || totalBlocks <= 0 ||
	    offsets == NULL || blockSize == 0) {
		*outLen = 0;
		return -1;
	}

	int bestLen = 0;
	int bestStart = -1;
	int curStart = -1;
	int curLen = 0;
	int64_t expect = offsets[0];

	for (int i = 0; i < totalBlocks; ++i) {
		int64_t off = offsets[i];
		if (expect == -1 || expect < winStart || expect > winEnd || expect != off) {
			if (curLen > bestLen) {
				bestLen = curLen;
				bestStart = curStart;
			}
			if (off == -1 || off < winStart || off > winEnd) {
				curStart = -1;
				curLen = 0;
				expect = (i + 1 < totalBlocks) ? offsets[i + 1] : -1;
			} else {
				curStart = i;
				curLen = 1;
				expect = off + static_cast<int64_t>(blockSize);
			}
		} else {
			if (curStart == -1)
				curStart = i;
			++curLen;
			expect += static_cast<int64_t>(blockSize);
		}
	}
	if (curLen > bestLen) {
		bestLen = curLen;
		bestStart = curStart;
	}
	if (bestStart != -1)
		*outLen = bestLen;
	else
		*outLen = 0;
	return bestStart;
}

/* 0x81205A82 */
int MusicCoreCacheIoEngine::LoadPoolRange(uint8_t slot, int64_t offset, uint32_t size,
					  uint8_t pinFlag, void **outPtr,
					  CacheIoPinToken **outPin,
					  uint8_t *outIoDidRead, int *outErr)
{
	if (slot > m_poolCount || outPtr == NULL || (pinFlag == 1 && outPin == NULL)) {
		*outErr = CACHEIO_ERR_BAD_PARAM;
		return -1;
	}
	uint8_t idx = static_cast<uint8_t>(slot - 1);
	m_poolSemas[idx].Lock();

	uint32_t blkSize = static_cast<uint32_t>(m_poolBlockSizes[idx]);
	int blkCount = m_poolBlockCounts[idx];
	int64_t blkBase = offset & ~static_cast<int64_t>(blkSize - 1u);
	int64_t nextBase = blkBase + static_cast<int64_t>(blkSize);
	uint8_t spansTwo = 0;
	uint32_t secondBytes = 0;
	if (nextBase < offset + static_cast<int64_t>(size)) {
		secondBytes = size - (blkSize - static_cast<uint32_t>(offset - blkBase));
		spansTwo = 1;
	}

	uint8_t *workerKick = NULL;
	MusicCoreEventFlag *workerEvf = NULL;
	if (m_threadsInited != 0) {
		workerKick = &m_workerKick[idx];
		workerEvf = &m_evFlags[idx];
	}

	int useAsync = (m_readAheadMode != 0 && workerKick != NULL && workerEvf != NULL) ? 1 : 0;
	if (useAsync == 0) {
		int cur = 0;
		while (cur < blkCount + 1) {
			int err = 0;
			int found = FindBlock(-1, 2, blkCount + 1, 0,
					      m_poolOffsets[idx], m_poolStates[idx], cur, &err);
			if (found < 0)
				break;
			m_poolOffsets[idx][cur] = -1;
			m_poolStates[idx][cur] = 1;
			cur = found + 1;
		}
	}

	uint8_t asyncNeedsRead = 0;
	uint8_t syncNeedsRead = 0;
	uint8_t syncFlag = (useAsync == 0 || m_poolLastBlock[idx] == -1) ? 1u : 0u;
	uint8_t *needsReadPtr = (syncFlag == 1u) ? &syncNeedsRead : &asyncNeedsRead;
	int winChanged = 0;

	if (useAsync == 1) {
		uint32_t winBlocks = (static_cast<uint32_t>(blkCount) * 2u) / (syncFlag == 1u ? 6u : 3u);
		if (m_readAheadMode == 2) {
			int64_t curEnd = m_poolWinEnd[idx];
			int64_t thresh = (curEnd == -1 || curEnd < static_cast<int64_t>((winBlocks >> 1) * blkSize))
						? blkBase
						: (curEnd - static_cast<int64_t>((winBlocks >> 1) * blkSize));
			if (m_poolWinStart[idx] == -1 || curEnd == -1 ||
			    blkBase < m_poolWinStart[idx] || blkBase > curEnd || blkBase <= thresh) {
				int64_t newEnd = (blkBase + static_cast<int64_t>(3u * blkSize) < m_fileSize)
							? (blkBase + static_cast<int64_t>(3u * blkSize))
							: (m_fileSize & ~static_cast<int64_t>(blkSize - 1u));
				int64_t newStart = (blkBase > static_cast<int64_t>(winBlocks * blkSize))
							? (blkBase - static_cast<int64_t>(winBlocks * blkSize))
							: 0;
				if (newStart != m_poolWinStart[idx] || newEnd != m_poolWinEnd[idx]) {
					m_poolWinStart[idx] = newStart;
					m_poolWinEnd[idx] = newEnd;
					winChanged = 1;
				}
			}
		} else {
			int64_t pivot = (spansTwo == 1) ? nextBase : blkBase;
			int64_t curStart = m_poolWinStart[idx];
			int64_t thresh = (curStart == -1)
						? pivot
						: (curStart + static_cast<int64_t>((winBlocks >> 1) * blkSize));
			if (curStart == -1 || m_poolWinEnd[idx] == -1 ||
			    pivot < curStart || pivot > m_poolWinEnd[idx] || pivot >= thresh) {
				int64_t newStart = (pivot > static_cast<int64_t>(3u * blkSize))
							? (pivot - static_cast<int64_t>(3u * blkSize))
							: 0;
				int64_t newEnd = (pivot + static_cast<int64_t>(winBlocks * blkSize) < m_fileSize)
							? (pivot + static_cast<int64_t>(winBlocks * blkSize))
							: (m_fileSize & ~static_cast<int64_t>(blkSize - 1u));
				if (newStart != m_poolWinStart[idx] || newEnd != m_poolWinEnd[idx]) {
					m_poolWinStart[idx] = newStart;
					m_poolWinEnd[idx] = newEnd;
					winChanged = 1;
				}
			}
		}
	} else {
		m_poolWinStart[idx] = -1;
		m_poolWinEnd[idx] = -1;
	}

	int contigLen = 0;
	int contigStart = FindContiguousRun(blkCount + 1, m_poolOffsets[idx],
					    static_cast<int>(blkSize),
					    m_poolWinStart[idx], m_poolWinEnd[idx],
					    &contigLen);

	int startIdx = (m_poolLastBlock[idx] == -1) ? 0 : m_poolLastBlock[idx];
	int stepDir = (m_readAheadMode == 2) ? -1 : 1;
	int bestBlock = -1;
	int64_t bestScore = 0;
	int curIdx = startIdx;
	for (int i = 0; i < blkCount; ++i) {
		int64_t sc = ScoreBlock(curIdx, blkBase, spansTwo, m_readAheadMode,
					m_poolLastBlock[idx], blkSize, blkCount,
					m_poolOffsets[idx], m_poolStates[idx],
					m_poolRefCounts[idx], -1, -1,
					contigStart, contigLen,
					m_poolWinStart[idx], m_poolWinEnd[idx]);
		if (sc != 0 && bestScore < sc) {
			bestScore = sc;
			bestBlock = curIdx;
			if ((sc >> 32) >= 0x4030000ll)
				break;
		}
		if (stepDir > 0)
			curIdx = (curIdx < blkCount - 1) ? (curIdx + 1) : 0;
		else
			curIdx = (curIdx > 0) ? (curIdx - 1) : (blkCount - 1);
	}

	int secondBlock = (spansTwo == 1 && bestBlock != -1) ? (bestBlock + 1) : -1;
	int prepErr = PrepareBlock(bestBlock, blkBase, static_cast<int>(blkSize), blkCount + 1,
				   m_readAheadMode, m_poolBufs[idx], m_poolOffsets[idx],
				   m_poolStates[idx], m_poolRefCounts[idx], m_poolValidLens[idx],
				   -1, secondBlock, syncFlag, needsReadPtr);
	if (prepErr == 0 && spansTwo == 1) {
		prepErr = PrepareBlock(secondBlock, nextBase, static_cast<int>(blkSize), blkCount + 1,
				       m_readAheadMode, m_poolBufs[idx], m_poolOffsets[idx],
				       m_poolStates[idx], m_poolRefCounts[idx], m_poolValidLens[idx],
				       bestBlock, -1, syncFlag, needsReadPtr);
	}
	if (prepErr != 0) {
		*outErr = prepErr;
		m_poolSemas[idx].Unlock();
		return -1;
	}

	if (useAsync == 1 && m_poolWinStart[idx] != -1 && winChanged == 1) {
		if (m_readAheadMode == 2) {
			int tail = (contigStart != -1) ? contigStart : bestBlock;
			int64_t preOff = -1;
			if (tail >= 0 && tail < blkCount + 1 && m_poolOffsets[idx][tail] >= static_cast<int64_t>(blkSize))
				preOff = m_poolOffsets[idx][bestBlock] - static_cast<int64_t>(blkSize);
			int preBlk = (tail > 0) ? (tail - 1) : (blkCount - 1);
			for (int k = 0; k < blkCount && preOff >= m_poolWinStart[idx]; ++k) {
				if (PrepareBlock(preBlk, preOff, static_cast<int>(blkSize), blkCount + 1,
						 m_readAheadMode, m_poolBufs[idx], m_poolOffsets[idx],
						 m_poolStates[idx], m_poolRefCounts[idx], m_poolValidLens[idx],
						 bestBlock, secondBlock, syncFlag, needsReadPtr) != 0)
					break;
				preOff = (preOff >= static_cast<int64_t>(blkSize))
						? (preOff - static_cast<int64_t>(blkSize)) : -1;
				preBlk = (preBlk > 0) ? (preBlk - 1) : (blkCount - 1);
			}
		} else {
			int tail = (contigStart != -1) ? (contigStart + contigLen - 1) : bestBlock;
			int64_t preOff = -1;
			int preBlk = -1;
			if (tail >= 0 && tail < blkCount + 1 && m_poolOffsets[idx][tail] != -1) {
				preOff = m_poolOffsets[idx][tail] + static_cast<int64_t>(blkSize);
				preBlk = (tail < blkCount - 1) ? (tail + 1) : 0;
			}
			for (int k = 0; k < blkCount && preOff != -1 && preOff <= m_poolWinEnd[idx]; ++k) {
				if (PrepareBlock(preBlk, preOff, static_cast<int>(blkSize), blkCount + 1,
						 m_readAheadMode, m_poolBufs[idx], m_poolOffsets[idx],
						 m_poolStates[idx], m_poolRefCounts[idx], m_poolValidLens[idx],
						 bestBlock, secondBlock, syncFlag, needsReadPtr) != 0)
					break;
				preOff += static_cast<int64_t>(blkSize);
				if (preOff >= m_fileSize)
					preOff = -1;
				preBlk = (preBlk < blkCount - 1) ? (preBlk + 1) : 0;
			}
		}
	}

	m_poolSemas[idx].Unlock();

	if (syncNeedsRead == 1u) {
		m_seekLock.Lock();
		for (int bi = 0; bi < blkCount + 1; ++bi) {
			if (m_poolStates[idx][bi] != 4)
				continue;
			int64_t seekRet = m_seekCb(m_fileHandle, m_poolOffsets[idx][bi], m_notifyArg, m_extra);
			if (seekRet >= 0) {
				int readRet = m_readCb(m_fileHandle, m_poolBufs[idx][bi],
						       static_cast<int>(blkSize), 0,
						       m_notifyArg, m_extra);
				if (readRet < 0)
					*outErr = readRet;
				if (readRet > 0) {
					m_poolStates[idx][bi] = 2;
					m_poolValidLens[idx][bi] = readRet;
					m_poolRefCounts[idx][bi] = 0;
					continue;
				}
			} else {
				*outErr = static_cast<int>(seekRet);
			}
			m_poolStates[idx][bi] = 1;
			m_poolValidLens[idx][bi] = -1;
			m_poolOffsets[idx][bi] = -1;
			m_poolRefCounts[idx][bi] = 0;
		}
		m_seekLock.Unlock();
	}

	if ((asyncNeedsRead == 1u || m_readAheadParam != 0) && useAsync == 1) {
		*workerKick = 1;
		workerEvf->Set(1u);
		if (outIoDidRead != NULL)
			*outIoDidRead = 1;
	}

	if (bestBlock < 0 || bestBlock >= blkCount + 1) {
		*outErr = -1;
		return -1;
	}

	int64_t waitUs = 0;
	while (m_poolStates[idx][bestBlock] == 8) {
		waitUs += 50000ll;
		sceKernelDelayThread(50000);
		if (waitUs >= 10000000ll) {
			*outErr = -1;
			return -1;
		}
	}
	if (m_poolStates[idx][bestBlock] != 2) {
		*outErr = (m_poolStates[idx][bestBlock] == 1) ? CACHEIO_ERR_EOF : -1;
		return -1;
	}

	int validA = m_poolValidLens[idx][bestBlock];
	int64_t offA = m_poolOffsets[idx][bestBlock];
	int validB = -1;
	if (spansTwo == 1 && validA == static_cast<int>(blkSize)) {
		if (secondBlock < 0 || secondBlock >= blkCount + 1) {
			*outErr = -1;
			return 0;
		}
		waitUs = 0;
		while (m_poolStates[idx][secondBlock] == 8) {
			waitUs += 50000ll;
			sceKernelDelayThread(50000);
			if (waitUs >= 10000000ll) {
				*outErr = -1;
				return -1;
			}
		}
		if (m_poolStates[idx][secondBlock] != 2) {
			*outErr = (size > 0u) ? CACHEIO_ERR_EOF : -1;
			return 0;
		}
		validB = m_poolValidLens[idx][secondBlock];
	}

	if (useAsync == 1)
		m_poolLastBlock[idx] = bestBlock;
	if (offA > offset || static_cast<uint32_t>(offset - offA) >= blkSize) {
		*outErr = -1;
		return -1;
	}

	uint32_t offInBlk = static_cast<uint32_t>(offset - offA);
	uint32_t usable = static_cast<uint32_t>(validA) - offInBlk;
	*outPtr = m_poolBufs[idx][bestBlock] + offInBlk;
	*outErr = 0;
	if (spansTwo == 1 && validB > 0)
		usable += (secondBytes <= static_cast<uint32_t>(validB)) ? secondBytes : static_cast<uint32_t>(validB);

	if (pinFlag != 0) {
		CacheIoPinToken *tok = static_cast<CacheIoPinToken *>(
			operator new(sizeof(CacheIoPinToken), musicCoreGetAllocator()));
		if (tok != NULL) {
			tok->blockA = bestBlock;
			tok->blockB = (spansTwo == 1 && validB > 0) ? secondBlock : -1;
			++m_poolRefCounts[idx][bestBlock];
			if (tok->blockB >= 0)
				++m_poolRefCounts[idx][secondBlock];
		}
		*outPin = tok;
	}
	if (size > usable)
		*outErr = CACHEIO_ERR_EOF;
	return static_cast<int>(usable);
}

/* 0x812068D2 */
int MusicCoreCacheIoEngine::ReadAsync(uint8_t slot, int64_t offset, uint32_t size,
				      uint8_t pinFlag, void **outPtr,
				      CacheIoPinToken **outPin,
				      uint8_t *outIoDidRead, uint32_t *outPartial)
{
	if (m_hasCallbacks == 0)
		return CACHEIO_ERR_NO_CALLBACK;
	if (slot == 0 || slot > m_poolCount || offset < 0)
		return CACHEIO_ERR_BAD_PARAM;
	if (m_fileHandle == NULL) {
		*outPtr = NULL;
		return CACHEIO_ERR_NOT_OPEN;
	}
	if (m_fileSize > 0 && offset > m_fileSize) {
		*outPtr = NULL;
		return CACHEIO_ERR_EOF;
	}
	if (m_poolInited == 0) {
		*outPtr = NULL;
		return CACHEIO_ERR_INTERNAL;
	}
	if (pinFlag != 0 && outPin == NULL) {
		*outPtr = NULL;
		return CACHEIO_ERR_BAD_PARAM;
	}
	uint8_t idx = static_cast<uint8_t>(slot - 1);
	if (size > static_cast<uint32_t>(m_poolBlockSizes[idx])) {
		*outPtr = NULL;
		return CACHEIO_ERR_BAD_PARAM;
	}

	int err = -1;
	int got = LoadPoolRange(slot, offset, size, pinFlag,
				&m_poolLastPtr[idx], outPin, outIoDidRead, &err);
	if (err != 0) {
		*outPtr = NULL;
		if (outPartial != NULL)
			*outPartial = 0;
		return err;
	}
	if (static_cast<uint32_t>(got) < size) {
		*outPtr = NULL;
		if (outPartial != NULL)
			*outPartial = static_cast<uint32_t>(got);
		return CACHEIO_ERR_EOF;
	}
	*outPtr = m_poolLastPtr[idx];
	return 0;
}

/* 0x81206A84 */
int MusicCoreCacheIoEngine::ReleasePin(uint8_t slot, CacheIoPinToken **ioPin)
{
	if (slot == 0 || slot > m_poolCount || ioPin == NULL || *ioPin == NULL)
		return CACHEIO_ERR_BAD_PARAM;
	if (m_poolInited == 0)
		return CACHEIO_ERR_INTERNAL;

	uint8_t idx = static_cast<uint8_t>(slot - 1);
	CacheIoPinToken *tok = *ioPin;
	if ((tok->blockA >= 0 && m_poolRefCounts[idx][tok->blockA] <= 0) ||
	    (tok->blockB >= 0 && m_poolRefCounts[idx][tok->blockB] <= 0)) {
		return CACHEIO_ERR_BAD_PARAM;
	}
	if (tok->blockA >= 0)
		--m_poolRefCounts[idx][tok->blockA];
	if (tok->blockB >= 0)
		--m_poolRefCounts[idx][tok->blockB];
	operator delete(tok);
	*ioPin = NULL;
	return 0;
}

/* 0x81206B3A */
void MusicCoreCacheIoEngine::FillPendingBlocks(uint8_t poolIdx)
{
	if (m_readAheadMode == 0)
		return;

	uint8_t idx = static_cast<uint8_t>(poolIdx - 1);
	m_poolSemas[idx].Lock();
	m_workerKick[idx] = 0;
	int cur = m_poolLastBlock[idx];
	int blkCount = m_poolBlockCounts[idx];
	int blkSize = m_poolBlockSizes[idx];
	m_poolSemas[idx].Unlock();

	if (cur < 0 || cur >= blkCount + 1)
		cur = 0;
	int total = blkCount + 1;
	for (int i = 0; i < total; ++i) {
		if (m_closing != 0 || m_fileHandle == NULL)
			break;
		if (m_poolStates[idx][cur] == 8) {
			int readRet = -1;
			m_seekLock.Lock();
			int64_t seekRet = m_seekCb(m_fileHandle, m_poolOffsets[idx][cur],
						   m_notifyArg, m_extra);
			if (seekRet >= 0) {
				readRet = m_readCb(m_fileHandle, m_poolBufs[idx][cur],
						   blkSize, 0, m_notifyArg, m_extra);
			}
			m_seekLock.Unlock();

			if (readRet < 0) {
				m_poolSemas[idx].Lock();
				m_poolOffsets[idx][cur] = -1;
				m_poolStates[idx][cur] = 1;
				m_poolSemas[idx].Unlock();
			} else {
				m_poolValidLens[idx][cur] = readRet;
				m_poolStates[idx][cur] = 2;
			}
		}
		if (m_readAheadMode == 2) {
			cur = (cur <= 0) ? blkCount : (cur - 1);
		} else {
			cur = (cur < blkCount) ? (cur + 1) : 0;
		}
	}
}

/* 0x81206CEE */
void MusicCoreCacheIoEngine::WorkerLoop(uint8_t poolIdx)
{
	if (m_poolSemas == NULL || m_evFlags == NULL || m_workerKick == NULL ||
	    m_workerStop == NULL || m_workerBusy == NULL)
		return;

	uint8_t idx = static_cast<uint8_t>(poolIdx - 1);
	while (true) {
		m_poolSemas[idx].Lock();
		m_workerBusy[idx] = 0;
		if (m_workerStop[idx] != 0) {
			m_evFlags[idx].Set(0x10u);
			m_poolSemas[idx].Unlock();
			return;
		}
		if (m_closing == 0 && m_workerKick[idx] != 0) {
			m_workerBusy[idx] = 1;
			m_poolSemas[idx].Unlock();
			FillPendingBlocks(poolIdx);
		} else {
			m_evFlags[idx].Set(0x10u);
			m_evFlags[idx].WaitWithLock(&m_poolSemas[idx], 1u, NULL);
			m_poolSemas[idx].Unlock();
		}
	}
}

/* 0x81206DA4 */
int MusicCoreCacheIoEngine::WorkerThreadEntry(uint32_t args, void *argp)
{
	(void)args;
	CacheIoWorkerArg *arg = static_cast<CacheIoWorkerArg *>(argp);
	if (arg == NULL)
		return 0;
	MusicCoreCacheIoEngine *self = static_cast<MusicCoreCacheIoEngine *>(arg->engine);
	uint8_t poolIdx = arg->poolIdx;
	operator delete(arg);
	if (self == NULL || poolIdx == 0 || poolIdx > self->m_poolCount)
		return 0;
	self->WorkerLoop(poolIdx);
	musicCoreExitThread();
	return 1;
}
