/*
 * musiccore_engine_pool.cpp: top-level pool owner for MusicCoreEngine, player
 * slot pools (types 0/1/2), and rejection-list pool
 * (3.650.011-CEX: 0x811D5160..0x811D551A, COMDAT: 0x81426204, 0x81426284).
 */
#include <stddef.h>
#include <std/new>
#include "musiccore_engine_pool.h"
#include "musiccore_engine.h"
#include "musiccore_msgqueue.h"

#define MUSICCORE_ERR_INTERNAL	((int)0x8FFF0002)
#define MUSICCORE_ERR_NO_MEM	((int)0x8FFF0004)

#define MUSICCORE_REJLIST_PAYLOAD_SIZE	0x1080u
#define MUSICCORE_REJLIST_CAPACITY	0x1060u
#define MUSICCORE_ENGINE_HEADER_SIZE	7288u	/* 0x1C78u (Sony 0x811D55EE) */

/* 0x811D55CC */
extern "C" __attribute__((noinline)) uint32_t musicCoreEngineCalcMsgQueueSize(void)
{
	uint32_t ctrlSize = MusicCoreMsgQueue::CalcBufferSize(2272u, 8u, 1u);
	return ctrlSize + MusicCoreMsgQueue::CalcBufferSize(2272u, 8u, 16u);
}

/* 0x81426284 */
extern "C" __attribute__((noinline)) uint32_t musicCoreEngineCalcAllocSize(void)
{
	return musicCoreEngineCalcMsgQueueSize() + MUSICCORE_ENGINE_HEADER_SIZE;
}

/* 0x811D5160 */
__attribute__((noinline)) uint32_t MusicCoreEnginePool::CalcPayloadSize(int count0, int count1, int count2)
{
	uint32_t engSize = MusicCorePool::CalcSlotsSize(musicCoreEngineCalcAllocSize(), 1u);
	uint32_t t0Size = MusicCoreSlotPool::CalcBufferSize(0, (uint8_t)count0, 1);
	uint32_t t1Size = MusicCoreSlotPool::CalcBufferSize(1, (uint8_t)count1, 10000);
	uint32_t t2Size = MusicCoreSlotPool::CalcBufferSize(2, (uint8_t)count2, 1);
	uint32_t rejCount = (uint32_t)(2 * (count1 + count0 + count2) + 6);
	uint32_t rejSize = MusicCorePool::CalcSlotsSize(MUSICCORE_REJLIST_PAYLOAD_SIZE, rejCount);
	return engSize + t0Size + t1Size + t2Size + rejSize + 0x48u;
}

/* 0x811D51BC */
uint32_t MusicCoreEnginePool::CalcTotalSize(int count0, int count1, int count2)
{
	return CalcPayloadSize(count0, count1, count2) + 0x18u;
}

/* 0x811D51C6 */
MusicCoreEnginePool::MusicCoreEnginePool(int count0, int count1, int count2,
					 uint32_t bufSize, uint32_t headerSize)
	: m_enginePool(NULL),
	  m_type1Pool(NULL),
	  m_type0Pool(NULL),
	  m_type2Pool(NULL),
	  m_rejListPool(NULL)
{
	if (bufSize < CalcPayloadSize(count0, count1, count2) + 0x18u)
		return;

	uint32_t cursor = ((headerSize - 1u) & ~7u) + 8u;
	if (cursor > bufSize)
		return;

	uint8_t *ptr = reinterpret_cast<uint8_t *>(this) + cursor;
	uint32_t engBufSize = MusicCorePool::CalcSlotsSize(musicCoreEngineCalcAllocSize(), 1u);
	cursor += engBufSize;
	if (cursor > bufSize)
		return;

	uint32_t engRawSize = musicCoreEngineCalcAllocSize();
	MusicCorePool *engPool = NULL;
	if (ptr != NULL)
		engPool = new (ptr) MusicCorePool(engRawSize, 1u, engBufSize, 16u);
	m_enginePool = engPool;
	ptr += engBufSize;

	uint32_t t0BufSize = MusicCoreSlotPool::CalcBufferSize(0, (uint8_t)count0, 1) + 0x18u;
	cursor += t0BufSize;
	if (cursor > bufSize)
		return;

	MusicCoreSlotPool *t0Pool = NULL;
	if (ptr != NULL)
		t0Pool = new (ptr) MusicCoreSlotPool(this, 0, (uint8_t)count0, 1, t0BufSize, 24u);
	m_type0Pool = t0Pool;
	ptr += t0BufSize;

	uint32_t t1BufSize = MusicCoreSlotPool::CalcBufferSize(1, (uint8_t)count1, 10000) + 0x18u;
	cursor += t1BufSize;
	if (cursor > bufSize)
		return;

	MusicCoreSlotPool *t1Pool = NULL;
	if (ptr != NULL)
		t1Pool = new (ptr) MusicCoreSlotPool(this, 1, (uint8_t)count1, 10000, t1BufSize, 24u);
	m_type1Pool = t1Pool;
	ptr += t1BufSize;

	uint32_t t2BufSize = MusicCoreSlotPool::CalcBufferSize(2, (uint8_t)count2, 1) + 0x18u;
	cursor += t2BufSize;
	if (cursor > bufSize)
		return;

	MusicCoreSlotPool *t2Pool = NULL;
	if (ptr != NULL)
		t2Pool = new (ptr) MusicCoreSlotPool(this, 2, (uint8_t)count2, 1, t2BufSize, 24u);
	m_type2Pool = t2Pool;
	ptr += t2BufSize;

	uint32_t rejCount = (uint32_t)(2 * (count1 + count0 + count2) + 6);
	uint32_t rejBufSize = MusicCorePool::CalcSlotsSize(MUSICCORE_REJLIST_PAYLOAD_SIZE, rejCount);
	if (cursor + rejBufSize > bufSize)
		return;

	MusicCorePool *rejPool = NULL;
	if (ptr != NULL)
		rejPool = new (ptr) MusicCorePool(
			MUSICCORE_REJLIST_PAYLOAD_SIZE, rejCount, rejBufSize, 16u);
	m_rejListPool = rejPool;
}

/* 0x811D534A */
MusicCoreEnginePool::~MusicCoreEnginePool()
{
	if (m_rejListPool != NULL) {
		m_rejListPool->~MusicCorePool();
		m_rejListPool = NULL;
	}
	if (m_type0Pool != NULL) {
		m_type0Pool->~MusicCoreSlotPool();
		m_type0Pool = NULL;
	}
	if (m_type1Pool != NULL) {
		m_type1Pool->~MusicCoreSlotPool();
		m_type1Pool = NULL;
	}
	if (m_type2Pool != NULL) {
		m_type2Pool->~MusicCoreSlotPool();
		m_type2Pool = NULL;
	}
	if (m_enginePool != NULL) {
		m_enginePool->~MusicCorePool();
		m_enginePool = NULL;
	}
}

/* 0x81426204 */
uint32_t MusicCoreEnginePool::GetTotalSize() const
{
	return CalcPayloadSize(0, 0, 0);
}

/* 0x811D53B4 */
int MusicCoreEnginePool::CreateEngine(MusicCoreEngine **outEngine)
{
	*outEngine = NULL;
	if (m_enginePool == NULL)
		return MUSICCORE_ERR_NO_MEM;

	int err = 0;
	void *mem = m_enginePool->Alloc();
	if (mem == NULL)
		return MUSICCORE_ERR_NO_MEM;

	uint32_t slotSize = m_enginePool->GetFirstPayloadSize();
	MusicCoreEngine *engine = new (mem) MusicCoreEngine(this, &err, slotSize);
	*outEngine = engine;
	if (engine == NULL) {
		err = MUSICCORE_ERR_INTERNAL;
		m_enginePool->Free(mem);
	} else {
		m_enginePool->SetActive(mem, 1);
	}
	return err;
}

/* 0x811D543E */
int MusicCoreEnginePool::DestroyEngine(MusicCoreEngine *engine)
{
	if (engine == NULL)
		return 0;
	if (m_enginePool == NULL)
		return MUSICCORE_ERR_INTERNAL;

	if (m_enginePool->IsActive(engine) == 1) {
		reinterpret_cast<MusicCoreSlotBase *>(engine)->~MusicCoreSlotBase();
		m_enginePool->SetActive(engine, 0);
	}
	m_enginePool->Free(engine);
	return 0;
}

/* 0x811D547E */
int MusicCoreEnginePool::AllocRejList(MusicCoreRejList **outList)
{
	*outList = NULL;
	if (m_rejListPool == NULL)
		return MUSICCORE_ERR_NO_MEM;

	void *mem = m_rejListPool->Alloc();
	if (mem == NULL)
		return MUSICCORE_ERR_NO_MEM;

	uint32_t slotSize = m_rejListPool->GetFirstPayloadSize();
	MusicCoreRejList *list = new (mem) MusicCoreRejList(MUSICCORE_REJLIST_CAPACITY, slotSize);
	*outList = list;
	if (list == NULL) {
		m_rejListPool->Free(mem);
		return MUSICCORE_ERR_INTERNAL;
	}
	m_rejListPool->SetActive(mem, 1);
	return 0;
}

/* 0x811D54DA */
int MusicCoreEnginePool::FreeRejList(MusicCoreRejList *list)
{
	if (list == NULL)
		return 0;
	if (m_rejListPool == NULL)
		return MUSICCORE_ERR_INTERNAL;

	if (m_rejListPool->IsActive(list) == 1) {
		list->~MusicCoreRejList();
		m_rejListPool->SetActive(list, 0);
	}
	m_rejListPool->Free(list);
	return 0;
}

/* 0x811D551A */
int MusicCoreEnginePool::GetSlotPool(int8_t type, MusicCoreSlotPool **outPool)
{
	*outPool = NULL;
	MusicCoreSlotPool *pool = NULL;
	if (type == 0)
		pool = m_type0Pool;
	else if (type == 1)
		pool = m_type1Pool;
	else if (type == 2)
		pool = m_type2Pool;
	else
		return (int)0x8FFF0005u;
	*outPool = pool;
	return (pool == NULL) ? MUSICCORE_ERR_INTERNAL : 0;
}
