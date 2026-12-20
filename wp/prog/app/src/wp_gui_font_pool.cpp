#include "wp_gui_font_pool.h"

#include <string.h>
#include <ult.h>

extern void *wpFontEngineInit(void *mem, const void *params);

WpGuiFontProxyBase *g_ultAlloc;
static void *g_ultPoolWorkArea;
static SceUltWaitingQueueResourcePool g_ultPool;

int wpUltPoolInit(WpGuiFontProxyBase *alloc)
{
	WpGuiFontProxyBase *cur = g_ultAlloc;
	if (alloc != NULL) {
		g_ultAlloc = alloc;
		cur = alloc;
	}
	uint32_t workAreaSize = sceUltWaitingQueueResourcePoolGetWorkAreaSize(8, 3);
	void *workArea = cur->alloc(workAreaSize);
	g_ultPoolWorkArea = workArea;
	memset(&g_ultPool, 0, sizeof(g_ultPool));
	return sceUltWaitingQueueResourcePoolCreate(&g_ultPool, "resource pool", 8, 3,
						    workArea, NULL);
}

void wpUltPoolTerm()
{
	sceUltWaitingQueueResourcePoolDestroy(&g_ultPool);
	g_ultAlloc->free(g_ultPoolWorkArea);
}

void *wpUltCreateFontEngine(const void *params)
{
	void *mem = wpUltAllocA(0x340);
	if (mem != NULL)
		return wpFontEngineInit(mem, params);
	return NULL;
}

__attribute__((noinline)) void wpUltFreeA(void *ptr)
{
	g_ultAlloc->free(ptr);
}

__attribute__((noinline)) void *wpUltAllocA(size_t size)
{
	return g_ultAlloc->alloc(size);
}

void *wpUltAllocB(size_t size)
{
	return g_ultAlloc->alloc(size);
}

void wpUltFreeB(void *ptr)
{
	g_ultAlloc->free(ptr);
}

int *wpUltResetHandle(int *handle)
{
	*handle = 0;
	return handle;
}

struct BxVFontObjectBase {
	virtual ~BxVFontObjectBase() {}
	static void operator delete(void *ptr) { wpUltFreeA(ptr); }
};

struct BxVFontRwLock {
	SceUltReaderWriterLock m_lock;

	BxVFontRwLock(SceUltWaitingQueueResourcePool *pool);
	~BxVFontRwLock();
	void lockWrite();
	void unlockWrite();
};

BxVFontRwLock::BxVFontRwLock(SceUltWaitingQueueResourcePool *pool)
{
	memset(&m_lock, 0, sizeof(m_lock));
	sceUltReaderWriterLockCreate(&m_lock, "ReadWriteLock", pool, NULL);
}

BxVFontRwLock::~BxVFontRwLock()
{
	sceUltReaderWriterLockLockWrite(&m_lock);
	sceUltReaderWriterLockUnlockWrite(&m_lock);
	sceUltReaderWriterLockDestroy(&m_lock);
}

void BxVFontRwLock::lockWrite()
{
	sceUltReaderWriterLockLockWrite(&m_lock);
}

void BxVFontRwLock::unlockWrite()
{
	sceUltReaderWriterLockUnlockWrite(&m_lock);
}

struct BxVFontEventQueue : public BxVFontObjectBase {
	SceUltQueueDataResourcePool m_pool;
	void *m_workArea;
	SceUltQueue m_queue;

	BxVFontEventQueue(SceUltWaitingQueueResourcePool *pool);
	virtual ~BxVFontEventQueue();
	static void operator delete(void *ptr) { g_ultAlloc->free(ptr); }
};

BxVFontEventQueue::BxVFontEventQueue(SceUltWaitingQueueResourcePool *pool)
{
	uint32_t workAreaSize = sceUltQueueDataResourcePoolGetWorkAreaSize(16, 12, 1);
	m_workArea = g_ultAlloc->alloc(workAreaSize);
	sceUltQueueDataResourcePoolCreate(&m_pool, "bxVFont::EventQueueData", 16, 12, 1,
					  pool, m_workArea, NULL);
	sceUltQueueCreate(&m_queue, "bxVFont::EventQueue", 12, &m_pool, pool, NULL);
}

BxVFontEventQueue::~BxVFontEventQueue()
{
	sceUltQueueDestroy(&m_queue);
	sceUltQueueDataResourcePoolDestroy(&m_pool);
	g_ultAlloc->free(m_workArea);
}
