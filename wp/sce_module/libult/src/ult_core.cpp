#include "wp_ult.h"

#include <new>

namespace wp_ult {

static const int kUltTlsSlot = 67;
static const uint32_t kInvalidThreadId = 0U;

static inline bool isAligned8(const void *addr)
{
	return (((uintptr_t)addr) & 7U) == 0U;
}

static inline void memoryBarrier()
{
	__builtin_dmb();
}

static inline uint32_t atomicLoad32(const volatile uint32_t *target)
{
	uint32_t value = *target;
	memoryBarrier();
	return value;
}

static inline void atomicStore32(volatile uint32_t *target, uint32_t value)
{
	memoryBarrier();
	*target = value;
	memoryBarrier();
}

static inline bool atomicCas32(volatile uint32_t *target, uint32_t expected, uint32_t desired)
{
	memoryBarrier();
	for (;;) {
		uint32_t prev = (uint32_t)__ldrex((volatile int *)target);
		if (prev != expected) {
			__builtin_clrex();
			return false;
		}
		if (__strex((int)desired, (volatile int *)target) == 0) {
			memoryBarrier();
			return true;
		}
	}
}

static inline uint32_t atomicFetchAdd32(volatile uint32_t *target, int32_t delta)
{
	memoryBarrier();
	for (;;) {
		uint32_t prev = (uint32_t)__ldrex((volatile int *)target);
		uint32_t next = (uint32_t)((int32_t)prev + delta);
		if (__strex((int)next, (volatile int *)target) == 0) {
			memoryBarrier();
			return prev;
		}
	}
}

/* Simple spinlock for atomic state transitions within ULT sync primitives */
struct SpinLock {
	volatile uint32_t locked;

	void init()
	{
		locked = 0U;
	}

	void lock()
	{
		while (!atomicCas32(&locked, 0U, 1U)) {
			__builtin_dmb();
		}
	}

	void unlock()
	{
		atomicStore32(&locked, 0U);
	}
};

struct SpinGuard {
	SpinLock &lockRef;
	explicit SpinGuard(SpinLock &lock) : lockRef(lock) { lockRef.lock(); }
	~SpinGuard() { lockRef.unlock(); }
};

/* Forward declarations */
struct UlthreadImpl;
struct UlthreadRuntimeImpl;
struct WorkerThreadImpl;

static inline UlthreadImpl *getCurrentUlthread()
{
	void **slot = (void **)sceKernelGetTLSAddr(kUltTlsSlot);
	if (!slot)
		return NULL;
	return (UlthreadImpl *)(*slot);
}

static inline void setCurrentUlthread(UlthreadImpl *thread)
{
	void **slot = (void **)sceKernelGetTLSAddr(kUltTlsSlot);
	if (slot)
		*slot = (void *)thread;
}

static inline uint32_t getCurrentThreadTag()
{
	UlthreadImpl *ult = getCurrentUlthread();
	uintptr_t raw = (uintptr_t)ult;
	if ((raw & 3U) != 0U) {
		sceClibPrintf("%sAssertion Failed:\t%s\n", "AbstractThread.cpp:39:", "(id & 0x3) == 0");
		sceKernelExitProcess(0);
	}
	if (ult != NULL)
		return (uint32_t)raw;
	SceUID tid = sceKernelGetThreadId();
	if (tid < 0) {
		sceClibPrintf("%sAssertion Failed:\t%s\n", "AbstractThread.cpp:45:", "(tid & 0x80000000)==0");
		sceKernelExitProcess(0);
	}
	return (((uint32_t)tid) << 1) | 1U;
}

static inline bool isKernelThreadTag(uint32_t tag)
{
	return (tag & 1U) != 0U;
}

static inline SceUID kernelThreadIdFromTag(uint32_t tag)
{
	return (SceUID)(tag >> 1);
}

/* 32-byte queue entry matching the 0.996 work area layout */
struct __attribute__((aligned(8))) QueueEntry {
	QueueEntry *next;
	uint32_t tag;
	uint32_t threadTag;
	void *payload;
	uint32_t requestKind;
	uint32_t requestValue;
	uint32_t wakeupFlag;
	uint32_t extraValue;
};

struct WaitQueue {
	QueueEntry *head;
	QueueEntry *tail;

	void init()
	{
		head = NULL;
		tail = NULL;
	}

	bool empty() const
	{
		return head == NULL;
	}

	void pushBack(QueueEntry *entry)
	{
		entry->next = NULL;
		if (!tail) {
			head = entry;
			tail = entry;
		} else {
			tail->next = entry;
			tail = entry;
		}
	}

	QueueEntry *popFront()
	{
		QueueEntry *entry = head;
		if (!entry)
			return NULL;
		head = entry->next;
		if (!head)
			tail = NULL;
		entry->next = NULL;
		return entry;
	}
};

struct WaitingQueueResourcePoolImpl {
	SpinLock poolLock;
	WaitQueue freeEntries;
	WaitQueue reservedQueue;
	void *workArea;
	uint32_t numThreads;
	uint32_t numSyncObjects;
	uint32_t activeObjects;

	void init(uint32_t maxThreads, uint32_t maxSyncObjects, void *area)
	{
		poolLock.init();
		freeEntries.init();
		reservedQueue.init();
		workArea = area;
		numThreads = maxThreads;
		numSyncObjects = maxSyncObjects;
		activeObjects = 0U;

		uint32_t totalEntries = maxThreads + maxSyncObjects;
		QueueEntry *entries = (QueueEntry *)area;
		for (uint32_t i = 0U; i < totalEntries; ++i) {
			QueueEntry *entry = &entries[i + 1U];
			sceClibMemset(entry, 0, sizeof(QueueEntry));
			freeEntries.pushBack(entry);
		}
	}

	QueueEntry *allocateEntry()
	{
		SpinGuard guard(poolLock);
		QueueEntry *entry = freeEntries.popFront();
		if (entry)
			sceClibMemset(entry, 0, sizeof(QueueEntry));
		return entry;
	}

	void releaseEntry(QueueEntry *entry)
	{
		if (!entry)
			return;
		SpinGuard guard(poolLock);
		freeEntries.pushBack(entry);
	}
};

struct QueueDataResourcePoolImpl {
	SpinLock poolLock;
	WaitQueue freeDataEntries;
	WaitingQueueResourcePoolImpl *waitingPool;
	void *workArea;
	uint32_t maxDataEntries;
	uint32_t dataSize;
	uint32_t maxQueues;
	uint32_t activeQueues;
	char name[WP_ULT_MAX_NAME_LENGTH + 1];

	void init(const char *poolName, uint32_t queueDepth, uint32_t itemSize,
		uint32_t queueCount, void *area, WaitingQueueResourcePoolImpl *waitPool)
	{
		poolLock.init();
		freeDataEntries.init();
		waitingPool = waitPool;
		workArea = area;
		maxDataEntries = queueDepth;
		dataSize = itemSize;
		maxQueues = queueCount;
		activeQueues = 0U;
		sceClibStrncpy(name, poolName, WP_ULT_MAX_NAME_LENGTH);
		name[WP_ULT_MAX_NAME_LENGTH] = '\0';

		QueueEntry *entries = (QueueEntry *)area;
		QueueEntry *entryBase = &entries[2];
		uint8_t *dataBase = (uint8_t *)(&entryBase[queueDepth + queueCount]);
		for (uint32_t i = 0U; i < queueDepth; ++i) {
			QueueEntry *entry = &entryBase[i];
			sceClibMemset(entry, 0, sizeof(QueueEntry));
			entry->payload = dataBase + i * itemSize;
			freeDataEntries.pushBack(entry);
		}
	}

	QueueEntry *allocateData()
	{
		SpinGuard guard(poolLock);
		return freeDataEntries.popFront();
	}

	void releaseData(QueueEntry *entry)
	{
		if (!entry)
			return;
		SpinGuard guard(poolLock);
		freeDataEntries.pushBack(entry);
	}
};

/* Thread suspend/resume hooks supporting both kernel threads and ULT fiber threads */
enum UlthreadState {
	kUlthreadReady = 0,
	kUlthreadRunning = 1,
	kUlthreadWaiting = 2,
	kUlthreadExited = 3
};

struct UlthreadImpl {
	char name[WP_ULT_MAX_NAME_LENGTH + 1];
	WpFiber fiber;
	UlthreadRuntimeImpl *runtime;
	WorkerThreadImpl *activeWorker;
	WpUltUlthreadEntry entry;
	uint32_t entryArg;
	int32_t exitCode;
	volatile uint32_t state;
	volatile uint32_t joinWaiterTag;
	volatile uint32_t wakeupPending;
	uint32_t stackSize;
	QueueEntry readyNode;
};

struct WorkerThreadImpl {
	UlthreadRuntimeImpl *runtime;
	SceUID kernelThreadId;
	uint32_t workerIndex;
	volatile uint32_t shouldStop;
	UlthreadImpl *currentThread;
};

struct UlthreadRuntimeImpl {
	char name[WP_ULT_MAX_NAME_LENGTH + 1];
	SpinLock schedLock;
	WaitQueue readyQueue;
	WorkerThreadImpl *workers;
	uint32_t numWorkers;
	uint32_t maxUlthreads;
	uint32_t activeUlthreads;
	volatile uint32_t shuttingDown;
	uint32_t workerStackSize;
	int32_t workerPriority;
	int32_t workerAffinity;
	uint32_t workerAttr;
	void *workArea;
};

static void wakeUlthread(UlthreadImpl *thread);

static void suspendCurrentThread(volatile uint32_t *wakeupFlag)
{
	UlthreadImpl *ult = getCurrentUlthread();
	if (ult != NULL && ult->runtime != NULL) {
		while (atomicLoad32(wakeupFlag) == 0U) {
			atomicStore32(&ult->state, kUlthreadWaiting);
			uint32_t returnArg = 0U;
			sceFiberReturnToThread(kUlthreadWaiting, &returnArg);
		}
		return;
	}
	while (atomicLoad32(wakeupFlag) == 0U) {
		sceKernelWaitSignal(0U, 0U, NULL);
	}
}

static void wakeThreadByTag(uint32_t threadTag, volatile uint32_t *wakeupFlag)
{
	atomicStore32(wakeupFlag, 1U);
	if (isKernelThreadTag(threadTag)) {
		sceKernelSendSignal(kernelThreadIdFromTag(threadTag));
	} else if (threadTag != kInvalidThreadId) {
		wakeUlthread((UlthreadImpl *)(uintptr_t)threadTag);
	}
}

static void wakeUlthread(UlthreadImpl *thread)
{
	if (!thread || !thread->runtime)
		return;
	UlthreadRuntimeImpl *rt = thread->runtime;
	{
		SpinGuard guard(rt->schedLock);
		if (thread->state == kUlthreadWaiting) {
			thread->state = kUlthreadReady;
			rt->readyQueue.pushBack(&thread->readyNode);
		} else {
			thread->wakeupPending = 1U;
		}
	}
	for (uint32_t i = 0U; i < rt->numWorkers; ++i) {
		if (rt->workers[i].kernelThreadId >= 0)
			sceKernelSendSignal(rt->workers[i].kernelThreadId);
	}
}

static void ulthreadFiberTrampoline(uint32_t argOnInit, uint32_t argOnRun)
{
	(void)argOnRun;
	UlthreadImpl *self = (UlthreadImpl *)(uintptr_t)argOnInit;
	setCurrentUlthread(self);
	int32_t exitStatus = 0;
	if (self->entry)
		exitStatus = self->entry(self->entryArg);
	self->exitCode = exitStatus;
	atomicStore32(&self->state, kUlthreadExited);

	uint32_t waiter = atomicLoad32(&self->joinWaiterTag);
	if (waiter != kInvalidThreadId) {
		volatile uint32_t doneFlag = 1U;
		wakeThreadByTag(waiter, &doneFlag);
	}
	setCurrentUlthread(NULL);
	uint32_t returnValue = 0U;
	sceFiberReturnToThread(kUlthreadExited, &returnValue);
}

static int workerThreadMain(SceSize args, void *argp)
{
	(void)args;
	WorkerThreadImpl *worker = *(WorkerThreadImpl **)argp;
	UlthreadRuntimeImpl *rt = worker->runtime;

	while (atomicLoad32(&rt->shuttingDown) == 0U && atomicLoad32(&worker->shouldStop) == 0U) {
		UlthreadImpl *nextThread = NULL;
		{
			SpinGuard guard(rt->schedLock);
			QueueEntry *node = rt->readyQueue.popFront();
			if (node) {
				nextThread = (UlthreadImpl *)node->payload;
				if (nextThread)
					nextThread->state = kUlthreadRunning;
			}
		}

		if (!nextThread) {
			uint32_t timeout = 1000U;
			sceKernelWaitSignal(0U, 0U, &timeout);
			continue;
		}

		worker->currentThread = nextThread;
		nextThread->activeWorker = worker;
		setCurrentUlthread(nextThread);

		uint32_t yieldReason = 0U;
		sceFiberRun(&nextThread->fiber, 0U, &yieldReason);

		setCurrentUlthread(NULL);
		nextThread->activeWorker = NULL;
		worker->currentThread = NULL;

		SpinGuard guard(rt->schedLock);
		if (yieldReason == kUlthreadReady || (yieldReason == kUlthreadWaiting && nextThread->wakeupPending != 0U)) {
			nextThread->wakeupPending = 0U;
			nextThread->state = kUlthreadReady;
			rt->readyQueue.pushBack(&nextThread->readyNode);
		}
	}

	return sceKernelExitThread(0);
}

/* Queue3 implementation (<= 256 bytes) */
struct QueueImpl {
	char name[WP_ULT_MAX_NAME_LENGTH + 1];
	SpinLock queueLock;
	uint32_t dataSize;
	WaitingQueueResourcePoolImpl *waitingPool;
	QueueDataResourcePoolImpl *dataPool;
	WaitQueue dataQueue;
	WaitQueue pushWaiters;
	WaitQueue popWaiters;
	uint32_t destroyed;

	int32_t pushInternal(const void *srcData, bool blocking)
	{
		for (;;) {
			QueueEntry *waiter = NULL;
			{
				SpinGuard guard(queueLock);
				if (destroyed)
					return WP_ULT_ERROR_STATE;

				/* Hand off directly to a waiting popper if one exists */
				QueueEntry *popper = popWaiters.popFront();
				if (popper) {
					sceClibMemcpy(popper->payload, srcData, dataSize);
					uint32_t targetTag = popper->threadTag;
					volatile uint32_t *flag = &popper->wakeupFlag;
					wakeThreadByTag(targetTag, flag);
					return 0;
				}

				QueueEntry *item = dataPool->allocateData();
				if (item) {
					sceClibMemcpy(item->payload, srcData, dataSize);
					dataQueue.pushBack(item);
					return 0;
				}

				if (!blocking)
					return WP_ULT_ERROR_BUSY;

				waiter = waitingPool->allocateEntry();
				if (!waiter)
					return WP_ULT_ERROR_AGAIN;
				waiter->threadTag = getCurrentThreadTag();
				waiter->payload = (void *)srcData;
				waiter->wakeupFlag = 0U;
				pushWaiters.pushBack(waiter);
			}

			suspendCurrentThread(&waiter->wakeupFlag);
			bool delivered = (waiter->requestValue != 0U);
			waitingPool->releaseEntry(waiter);
			if (delivered)
				return 0;
		}
	}

	int32_t popInternal(void *dstData, bool blocking)
	{
		for (;;) {
			QueueEntry *waiter = NULL;
			{
				SpinGuard guard(queueLock);
				if (destroyed)
					return WP_ULT_ERROR_STATE;

				QueueEntry *item = dataQueue.popFront();
				if (item) {
					sceClibMemcpy(dstData, item->payload, dataSize);
					QueueEntry *pusher = pushWaiters.popFront();
					if (pusher) {
						sceClibMemcpy(item->payload, pusher->payload, dataSize);
						dataQueue.pushBack(item);
						pusher->requestValue = 1U;
						wakeThreadByTag(pusher->threadTag, &pusher->wakeupFlag);
					} else {
						dataPool->releaseData(item);
					}
					return 0;
				}

				QueueEntry *pusher = pushWaiters.popFront();
				if (pusher) {
					sceClibMemcpy(dstData, pusher->payload, dataSize);
					pusher->requestValue = 1U;
					wakeThreadByTag(pusher->threadTag, &pusher->wakeupFlag);
					return 0;
				}

				if (!blocking)
					return WP_ULT_ERROR_BUSY;

				waiter = waitingPool->allocateEntry();
				if (!waiter)
					return WP_ULT_ERROR_AGAIN;
				waiter->threadTag = getCurrentThreadTag();
				waiter->payload = dstData;
				waiter->wakeupFlag = 0U;
				popWaiters.pushBack(waiter);
			}

			suspendCurrentThread(&waiter->wakeupFlag);
			waitingPool->releaseEntry(waiter);
			return 0;
		}
	}
};

/* Rwlock3 implementation (<= 256 bytes) */
struct RwlockImpl {
	char name[WP_ULT_MAX_NAME_LENGTH + 1];
	SpinLock rwLock;
	WaitingQueueResourcePoolImpl *waitingPool;
	WaitQueue waitQueue;
	uint32_t activeReaders;
	uint32_t writerOwnerTag;
	uint32_t pendingWriters;

	int32_t lockRead(bool blocking)
	{
		QueueEntry *waiter = NULL;
		{
			SpinGuard guard(rwLock);
			if (writerOwnerTag == kInvalidThreadId && pendingWriters == 0U) {
				++activeReaders;
				return 0;
			}
			if (!blocking)
				return WP_ULT_ERROR_BUSY;
			if (!waitingPool)
				return WP_ULT_ERROR_AGAIN;
			waiter = waitingPool->allocateEntry();
			if (!waiter)
				return WP_ULT_ERROR_AGAIN;
			waiter->threadTag = getCurrentThreadTag();
			waiter->requestKind = 1U; /* reader */
			waiter->wakeupFlag = 0U;
			waitQueue.pushBack(waiter);
		}
		suspendCurrentThread(&waiter->wakeupFlag);
		waitingPool->releaseEntry(waiter);
		return 0;
	}

	int32_t unlockRead()
	{
		SpinGuard guard(rwLock);
		if (activeReaders == 0U)
			return WP_ULT_ERROR_STATE;
		--activeReaders;
		if (activeReaders == 0U)
			wakeNextWaitersLocked();
		return 0;
	}

	int32_t lockWrite(bool blocking)
	{
		uint32_t selfTag = getCurrentThreadTag();
		QueueEntry *waiter = NULL;
		{
			SpinGuard guard(rwLock);
			if (writerOwnerTag == kInvalidThreadId && activeReaders == 0U) {
				writerOwnerTag = selfTag;
				return 0;
			}
			if (!blocking)
				return WP_ULT_ERROR_BUSY;
			if (!waitingPool)
				return WP_ULT_ERROR_AGAIN;
			waiter = waitingPool->allocateEntry();
			if (!waiter)
				return WP_ULT_ERROR_AGAIN;
			waiter->threadTag = selfTag;
			waiter->requestKind = 2U; /* writer */
			waiter->wakeupFlag = 0U;
			++pendingWriters;
			waitQueue.pushBack(waiter);
		}
		suspendCurrentThread(&waiter->wakeupFlag);
		waitingPool->releaseEntry(waiter);
		return 0;
	}

	int32_t unlockWrite()
	{
		SpinGuard guard(rwLock);
		if (writerOwnerTag == kInvalidThreadId)
			return WP_ULT_ERROR_STATE;
		writerOwnerTag = kInvalidThreadId;
		wakeNextWaitersLocked();
		return 0;
	}

	void wakeNextWaitersLocked()
	{
		if (waitQueue.empty())
			return;
		if (waitQueue.head->requestKind == 2U) {
			QueueEntry *writer = waitQueue.popFront();
			--pendingWriters;
			writerOwnerTag = writer->threadTag;
			wakeThreadByTag(writer->threadTag, &writer->wakeupFlag);
			return;
		}
		while (waitQueue.head && waitQueue.head->requestKind == 1U) {
			QueueEntry *reader = waitQueue.popFront();
			++activeReaders;
			wakeThreadByTag(reader->threadTag, &reader->wakeupFlag);
		}
	}
};

/* Semaphore3 implementation (<= 256 bytes) */
struct SemaphoreImpl {
	char name[WP_ULT_MAX_NAME_LENGTH + 1];
	SpinLock semLock;
	WaitingQueueResourcePoolImpl *waitingPool;
	WaitQueue waitQueue;
	int32_t currentCount;

	int32_t acquire(int32_t numResources, bool blocking)
	{
		if (numResources <= 0)
			return WP_ULT_ERROR_INVALID;
		QueueEntry *waiter = NULL;
		{
			SpinGuard guard(semLock);
			if (waitQueue.empty() && currentCount >= numResources) {
				currentCount -= numResources;
				return 0;
			}
			if (!blocking)
				return WP_ULT_ERROR_BUSY;
			waiter = waitingPool->allocateEntry();
			if (!waiter)
				return WP_ULT_ERROR_AGAIN;
			waiter->threadTag = getCurrentThreadTag();
			waiter->requestValue = (uint32_t)numResources;
			waiter->wakeupFlag = 0U;
			waitQueue.pushBack(waiter);
		}
		suspendCurrentThread(&waiter->wakeupFlag);
		waitingPool->releaseEntry(waiter);
		return 0;
	}

	int32_t release(int32_t numResources)
	{
		if (numResources <= 0)
			return WP_ULT_ERROR_INVALID;
		SpinGuard guard(semLock);
		currentCount += numResources;
		while (waitQueue.head && currentCount >= (int32_t)waitQueue.head->requestValue) {
			QueueEntry *waiter = waitQueue.popFront();
			currentCount -= (int32_t)waiter->requestValue;
			wakeThreadByTag(waiter->threadTag, &waiter->wakeupFlag);
		}
		return 0;
	}
};

/* Mutex2 implementation (<= 256 bytes) */
struct MutexImpl {
	char name[WP_ULT_MAX_NAME_LENGTH + 1];
	SpinLock mutexLock;
	WaitingQueueResourcePoolImpl *waitingPool;
	WaitQueue waitQueue;
	uint32_t ownerTag;
	uint32_t lockCount;
	uint32_t attribute;

	int32_t lock(bool blocking)
	{
		uint32_t selfTag = getCurrentThreadTag();
		QueueEntry *waiter = NULL;
		{
			SpinGuard guard(mutexLock);
			if (ownerTag == kInvalidThreadId) {
				ownerTag = selfTag;
				lockCount = 1U;
				return 0;
			}
			if (ownerTag == selfTag && (attribute & WP_ULT_MUTEX_ATTR_RECURSIVE) != 0U) {
				++lockCount;
				return 0;
			}
			if (!blocking)
				return WP_ULT_ERROR_BUSY;
			waiter = waitingPool->allocateEntry();
			if (!waiter)
				return WP_ULT_ERROR_AGAIN;
			waiter->threadTag = selfTag;
			waiter->wakeupFlag = 0U;
			waitQueue.pushBack(waiter);
		}
		suspendCurrentThread(&waiter->wakeupFlag);
		waitingPool->releaseEntry(waiter);
		return 0;
	}

	int32_t unlock()
	{
		uint32_t selfTag = getCurrentThreadTag();
		SpinGuard guard(mutexLock);
		if (ownerTag != selfTag || lockCount == 0U)
			return WP_ULT_ERROR_PERMISSION;
		--lockCount;
		if (lockCount > 0U)
			return 0;
		QueueEntry *next = waitQueue.popFront();
		if (next) {
			ownerTag = next->threadTag;
			lockCount = 1U;
			wakeThreadByTag(next->threadTag, &next->wakeupFlag);
		} else {
			ownerTag = kInvalidThreadId;
		}
		return 0;
	}
};

/* ConditionVariable2 implementation (<= 256 bytes) */
struct ConditionVariableImpl {
	char name[WP_ULT_MAX_NAME_LENGTH + 1];
	SpinLock condLock;
	MutexImpl *boundMutex;
	WaitQueue waitQueue;

	int32_t wait()
	{
		if (!boundMutex || !boundMutex->waitingPool)
			return WP_ULT_ERROR_STATE;
		QueueEntry *waiter = boundMutex->waitingPool->allocateEntry();
		if (!waiter)
			return WP_ULT_ERROR_AGAIN;
		waiter->threadTag = getCurrentThreadTag();
		waiter->wakeupFlag = 0U;
		{
			SpinGuard guard(condLock);
			waitQueue.pushBack(waiter);
		}
		int32_t unlockRes = boundMutex->unlock();
		if (unlockRes != 0) {
			boundMutex->waitingPool->releaseEntry(waiter);
			return unlockRes;
		}
		suspendCurrentThread(&waiter->wakeupFlag);
		boundMutex->waitingPool->releaseEntry(waiter);
		return boundMutex->lock(true);
	}

	int32_t signalOne()
	{
		SpinGuard guard(condLock);
		QueueEntry *waiter = waitQueue.popFront();
		if (waiter)
			wakeThreadByTag(waiter->threadTag, &waiter->wakeupFlag);
		return 0;
	}

	int32_t signalAll()
	{
		SpinGuard guard(condLock);
		while (QueueEntry *waiter = waitQueue.popFront())
			wakeThreadByTag(waiter->threadTag, &waiter->wakeupFlag);
		return 0;
	}
};

/* Validation helpers matching 0.996.070 libult */
static int32_t initOptParamHeader(WpUltOptParamHeader *header, uint32_t buildVersion)
{
	header->magicA = WP_ULT_MAGIC_WORD_A;
	header->magicB = WP_ULT_MAGIC_WORD_B;
	header->magicC = WP_ULT_MAGIC_WORD_C;
	header->buildVersion = buildVersion;
	return 0;
}

static int32_t validateOptParamHeader(const WpUltOptParamHeader *header)
{
	if (header->magicA == WP_ULT_MAGIC_WORD_A &&
	    header->magicB == WP_ULT_MAGIC_WORD_B &&
	    header->magicC == WP_ULT_MAGIC_WORD_C) {
		return 0;
	}
	return WP_ULT_ERROR_INVALID;
}

static int32_t validateGenericOptParam(const WpUltGenericOptParam *optParam)
{
	if (!optParam)
		return 0;
	if (!isAligned8(optParam))
		return WP_ULT_ERROR_ALIGNMENT;
	int32_t res = validateOptParamHeader(&optParam->header);
	if (res != 0)
		return res;
	for (size_t i = 0; i < 14; ++i) {
		if (optParam->reservedWords[i] != 0ULL)
			return WP_ULT_ERROR_INVALID;
	}
	return 0;
}

static void assertMinBuildVersion(uint32_t buildVersion)
{
	if (buildVersion < WP_ULT_MIN_BUILD_VERSION) {
		sceClibPrintf("%sAssertion Failed:\t%s\n", "Cinterface.cpp:449:", "buildVersion >= 0x00910000");
		sceKernelExitProcess(0);
	}
}

/* Compile-time size checks matching Cinterface.cpp assertions */
typedef char checkWaitingPoolSize[(sizeof(WaitingQueueResourcePoolImpl) <= sizeof(WpUltWaitingQueueResourcePool)) ? 1 : -1];
typedef char checkDataPoolSize[(sizeof(QueueDataResourcePoolImpl) <= sizeof(WpUltQueueDataResourcePool)) ? 1 : -1];
typedef char checkQueueSize[(sizeof(QueueImpl) <= sizeof(WpUltQueue)) ? 1 : -1];
typedef char checkRwlockSize[(sizeof(RwlockImpl) <= sizeof(WpUltReaderWriterLock)) ? 1 : -1];
typedef char checkSemaphoreSize[(sizeof(SemaphoreImpl) <= sizeof(WpUltSemaphore)) ? 1 : -1];
typedef char checkMutexSize[(sizeof(MutexImpl) <= sizeof(WpUltMutex)) ? 1 : -1];
typedef char checkCondVarSize[(sizeof(ConditionVariableImpl) <= sizeof(WpUltConditionVariable)) ? 1 : -1];
typedef char checkRuntimeSize[(sizeof(UlthreadRuntimeImpl) <= sizeof(WpUltUlthreadRuntime)) ? 1 : -1];
typedef char checkUlthreadSize[(sizeof(UlthreadImpl) <= sizeof(WpUltUlthread)) ? 1 : -1];

} /* namespace wp_ult */

using namespace wp_ult;

extern "C" {

int32_t wpUltInitializeRuntimeModule(void)
{
	return 0;
}

int32_t wpUltFinalizeRuntimeModule(void)
{
	return 0;
}

/* OptParam Initializers */

int32_t _sceUltWaitingQueueResourcePoolOptParamInitialize(WpUltGenericOptParam *optParam, uint32_t buildVersion)
{
	if (!optParam) return WP_ULT_ERROR_NULL;
	if (!isAligned8(optParam)) return WP_ULT_ERROR_ALIGNMENT;
	sceClibMemset(optParam, 0, WP_ULT_OPT_PARAM_SIZE);
	return initOptParamHeader(&optParam->header, buildVersion);
}

int32_t _sceUltQueueDataResourcePoolOptParamInitialize(WpUltGenericOptParam *optParam, uint32_t buildVersion)
{
	if (!optParam) return WP_ULT_ERROR_NULL;
	if (!isAligned8(optParam)) return WP_ULT_ERROR_ALIGNMENT;
	sceClibMemset(optParam, 0, WP_ULT_OPT_PARAM_SIZE);
	return initOptParamHeader(&optParam->header, buildVersion);
}

int32_t _sceUltConditionVariableOptParamInitialize(WpUltGenericOptParam *optParam, uint32_t buildVersion)
{
	if (!optParam) return WP_ULT_ERROR_NULL;
	if (!isAligned8(optParam)) return WP_ULT_ERROR_ALIGNMENT;
	sceClibMemset(optParam, 0, WP_ULT_OPT_PARAM_SIZE);
	return initOptParamHeader(&optParam->header, buildVersion);
}

int32_t _sceUltMutexOptParamInitialize(WpUltMutexOptParam *optParam, uint32_t buildVersion)
{
	if (!optParam) return WP_ULT_ERROR_NULL;
	if (!isAligned8(optParam)) return WP_ULT_ERROR_ALIGNMENT;
	sceClibMemset(optParam, 0, WP_ULT_OPT_PARAM_SIZE);
	int32_t res = initOptParamHeader(&optParam->header, buildVersion);
	if (res == 0)
		optParam->attribute = 0U;
	return res;
}

int32_t _sceUltQueueOptParamInitialize(WpUltGenericOptParam *optParam, uint32_t buildVersion)
{
	if (!optParam) return WP_ULT_ERROR_NULL;
	if (!isAligned8(optParam)) return WP_ULT_ERROR_ALIGNMENT;
	sceClibMemset(optParam, 0, WP_ULT_OPT_PARAM_SIZE);
	return initOptParamHeader(&optParam->header, buildVersion);
}

int32_t _sceUltReaderWriterLockOptParamInitialize(WpUltGenericOptParam *optParam, uint32_t buildVersion)
{
	if (!optParam) return WP_ULT_ERROR_NULL;
	if (!isAligned8(optParam)) return WP_ULT_ERROR_ALIGNMENT;
	sceClibMemset(optParam, 0, WP_ULT_OPT_PARAM_SIZE);
	return initOptParamHeader(&optParam->header, buildVersion);
}

int32_t _sceUltSemaphoreOptParamInitialize(WpUltGenericOptParam *optParam, uint32_t buildVersion)
{
	if (!optParam) return WP_ULT_ERROR_NULL;
	if (!isAligned8(optParam)) return WP_ULT_ERROR_ALIGNMENT;
	sceClibMemset(optParam, 0, WP_ULT_OPT_PARAM_SIZE);
	return initOptParamHeader(&optParam->header, buildVersion);
}

int32_t _sceUltUlthreadRuntimeOptParamInitialize(WpUltUlthreadRuntimeOptParam *optParam, uint32_t buildVersion)
{
	if (!optParam) return WP_ULT_ERROR_NULL;
	if (!isAligned8(optParam)) return WP_ULT_ERROR_ALIGNMENT;
	sceClibMemset(optParam, 0, WP_ULT_OPT_PARAM_SIZE);
	int32_t res = initOptParamHeader(&optParam->header, buildVersion);
	if (res == 0) {
		optParam->oneShotThreadStackSize = 4096U;
		optParam->workerThreadPriority = 0x10000100U;
		optParam->workerThreadCpuAffinityMask = 0x00070000U;
		optParam->workerThreadAttr = 0U;
		optParam->workerThreadOptParam = NULL;
	}
	return res;
}

int32_t _sceUltUlthreadOptParamInitialize(WpUltGenericOptParam *optParam, uint32_t buildVersion)
{
	if (!optParam) return WP_ULT_ERROR_NULL;
	if (!isAligned8(optParam)) return WP_ULT_ERROR_ALIGNMENT;
	sceClibMemset(optParam, 0, WP_ULT_OPT_PARAM_SIZE);
	return initOptParamHeader(&optParam->header, buildVersion);
}

/* WaitingQueueResourcePool */

uint32_t sceUltWaitingQueueResourcePoolGetWorkAreaSize(uint32_t numThreads, uint32_t numSyncObjects)
{
	return 32U * (numSyncObjects + numThreads) + 64U;
}

int32_t _sceUltWaitingQueueResourcePoolCreate(WpUltWaitingQueueResourcePool *pool, const char *name,
	uint32_t numThreads, uint32_t numSyncObjects, void *workArea,
	const WpUltGenericOptParam *optParam, uint32_t buildVersion)
{
	(void)name;
	if (!pool || !workArea) return WP_ULT_ERROR_NULL;
	if (!isAligned8(pool) || !isAligned8(workArea)) return WP_ULT_ERROR_ALIGNMENT;
	if (numThreads == 0U || numSyncObjects == 0U) return WP_ULT_ERROR_INVALID;
	assertMinBuildVersion(buildVersion);
	int32_t res = validateGenericOptParam(optParam);
	if (res != 0) return res;

	WaitingQueueResourcePoolImpl *impl = (WaitingQueueResourcePoolImpl *)pool;
	impl->init(numThreads, numSyncObjects, workArea);
	return 0;
}

int32_t sceUltWaitingQueueResourcePoolDestroy(WpUltWaitingQueueResourcePool *pool)
{
	if (!pool) return WP_ULT_ERROR_NULL;
	return 0;
}

/* QueueDataResourcePool */

uint32_t sceUltQueueDataResourcePoolGetWorkAreaSize(uint32_t numData, uint32_t dataSize, uint32_t numQueues)
{
	return 32U * (numData + numQueues) + dataSize * numData + 64U;
}

int32_t _sceUltQueueDataResourcePoolCreate(WpUltQueueDataResourcePool *pool, const char *name,
	uint32_t numData, uint32_t dataSize, uint32_t numQueues, void *workArea,
	WpUltWaitingQueueResourcePool *waitingQueueResourcePool,
	const WpUltGenericOptParam *optParam, uint32_t buildVersion)
{
	if (!pool || !name || !workArea || !waitingQueueResourcePool) return WP_ULT_ERROR_NULL;
	if (!isAligned8(pool) || !isAligned8(workArea) || !isAligned8(waitingQueueResourcePool))
		return WP_ULT_ERROR_ALIGNMENT;
	if (numData == 0U || dataSize == 0U || numQueues == 0U) return WP_ULT_ERROR_INVALID;
	assertMinBuildVersion(buildVersion);
	int32_t res = validateGenericOptParam(optParam);
	if (res != 0) return res;

	QueueDataResourcePoolImpl *impl = (QueueDataResourcePoolImpl *)pool;
	impl->init(name, numData, dataSize, numQueues, workArea,
		(WaitingQueueResourcePoolImpl *)waitingQueueResourcePool);
	return 0;
}

int32_t sceUltQueueDataResourcePoolDestroy(WpUltQueueDataResourcePool *pool)
{
	if (!pool) return WP_ULT_ERROR_NULL;
	if (!isAligned8(pool)) return WP_ULT_ERROR_ALIGNMENT;
	return 0;
}

/* Queue */

int32_t _sceUltQueueCreate(WpUltQueue *queue, const char *name, uint32_t dataSize,
	WpUltWaitingQueueResourcePool *waitingQueueResourcePool,
	WpUltQueueDataResourcePool *queueDataResourcePool,
	const WpUltGenericOptParam *optParam, uint32_t buildVersion)
{
	if (!queue || !name || !queueDataResourcePool) return WP_ULT_ERROR_NULL;
	if (!isAligned8(queue) || !isAligned8(waitingQueueResourcePool) || !isAligned8(queueDataResourcePool))
		return WP_ULT_ERROR_ALIGNMENT;

	QueueDataResourcePoolImpl *dataPool = (QueueDataResourcePoolImpl *)queueDataResourcePool;
	if (dataSize == 0U || dataSize > dataPool->dataSize)
		return WP_ULT_ERROR_INVALID;
	assertMinBuildVersion(buildVersion);
	int32_t res = validateGenericOptParam(optParam);
	if (res != 0) return res;

	QueueImpl *impl = (QueueImpl *)queue;
	sceClibMemset(impl, 0, sizeof(QueueImpl));
	sceClibStrncpy(impl->name, name, WP_ULT_MAX_NAME_LENGTH);
	impl->name[WP_ULT_MAX_NAME_LENGTH] = '\0';
	impl->queueLock.init();
	impl->dataSize = dataSize;
	impl->waitingPool = waitingQueueResourcePool
		? (WaitingQueueResourcePoolImpl *)waitingQueueResourcePool
		: dataPool->waitingPool;
	impl->dataPool = dataPool;
	impl->dataQueue.init();
	impl->pushWaiters.init();
	impl->popWaiters.init();
	impl->destroyed = 0U;
	atomicFetchAdd32(&dataPool->activeQueues, 1);
	return 0;
}

int32_t sceUltQueuePush(WpUltQueue *queue, const void *data)
{
	if (!queue || !data) return WP_ULT_ERROR_NULL;
	return ((QueueImpl *)queue)->pushInternal(data, true);
}

int32_t sceUltQueueTryPush(WpUltQueue *queue, const void *data)
{
	if (!queue || !data) return WP_ULT_ERROR_NULL;
	return ((QueueImpl *)queue)->pushInternal(data, false);
}

int32_t sceUltQueuePop(WpUltQueue *queue, void *data)
{
	if (!queue || !data) return WP_ULT_ERROR_NULL;
	return ((QueueImpl *)queue)->popInternal(data, true);
}

int32_t sceUltQueueTryPop(WpUltQueue *queue, void *data)
{
	if (!queue || !data) return WP_ULT_ERROR_NULL;
	return ((QueueImpl *)queue)->popInternal(data, false);
}

int32_t sceUltQueueDestroy(WpUltQueue *queue)
{
	if (!queue) return WP_ULT_ERROR_NULL;
	if (!isAligned8(queue)) return WP_ULT_ERROR_ALIGNMENT;
	QueueImpl *impl = (QueueImpl *)queue;
	SpinGuard guard(impl->queueLock);
	impl->destroyed = 1U;
	while (QueueEntry *item = impl->dataQueue.popFront())
		impl->dataPool->releaseData(item);
	if (impl->dataPool && impl->dataPool->activeQueues > 0U)
		atomicFetchAdd32(&impl->dataPool->activeQueues, -1);
	return 0;
}

/* ReaderWriterLock */

int32_t _sceUltReaderWriterLockCreate(WpUltReaderWriterLock *rwlock, const char *name,
	WpUltWaitingQueueResourcePool *waitingQueueResourcePool,
	const WpUltGenericOptParam *optParam, uint32_t buildVersion)
{
	if (!rwlock || !name) return WP_ULT_ERROR_NULL;
	if (!isAligned8(rwlock) || !isAligned8(waitingQueueResourcePool)) return WP_ULT_ERROR_ALIGNMENT;
	assertMinBuildVersion(buildVersion);
	int32_t res = validateGenericOptParam(optParam);
	if (res != 0) return res;

	RwlockImpl *impl = (RwlockImpl *)rwlock;
	sceClibMemset(impl, 0, sizeof(RwlockImpl));
	sceClibStrncpy(impl->name, name, WP_ULT_MAX_NAME_LENGTH);
	impl->name[WP_ULT_MAX_NAME_LENGTH] = '\0';
	impl->rwLock.init();
	impl->waitingPool = (WaitingQueueResourcePoolImpl *)waitingQueueResourcePool;
	impl->waitQueue.init();
	impl->activeReaders = 0U;
	impl->writerOwnerTag = kInvalidThreadId;
	impl->pendingWriters = 0U;
	return 0;
}

int32_t sceUltReaderWriterLockLockRead(WpUltReaderWriterLock *rwlock)
{
	if (!rwlock) return WP_ULT_ERROR_NULL;
	return ((RwlockImpl *)rwlock)->lockRead(true);
}

int32_t sceUltReaderWriterLockTryLockRead(WpUltReaderWriterLock *rwlock)
{
	if (!rwlock) return WP_ULT_ERROR_NULL;
	return ((RwlockImpl *)rwlock)->lockRead(false);
}

int32_t sceUltReaderWriterLockUnlockRead(WpUltReaderWriterLock *rwlock)
{
	if (!rwlock) return WP_ULT_ERROR_NULL;
	return ((RwlockImpl *)rwlock)->unlockRead();
}

int32_t sceUltReaderWriterLockLockWrite(WpUltReaderWriterLock *rwlock)
{
	if (!rwlock) return WP_ULT_ERROR_NULL;
	return ((RwlockImpl *)rwlock)->lockWrite(true);
}

int32_t sceUltReaderWriterLockTryLockWrite(WpUltReaderWriterLock *rwlock)
{
	if (!rwlock) return WP_ULT_ERROR_NULL;
	return ((RwlockImpl *)rwlock)->lockWrite(false);
}

int32_t sceUltReaderWriterLockUnlockWrite(WpUltReaderWriterLock *rwlock)
{
	if (!rwlock) return WP_ULT_ERROR_NULL;
	return ((RwlockImpl *)rwlock)->unlockWrite();
}

int32_t sceUltReaderWriterLockDestroy(WpUltReaderWriterLock *rwlock)
{
	if (!rwlock) return WP_ULT_ERROR_NULL;
	if (!isAligned8(rwlock)) return WP_ULT_ERROR_ALIGNMENT;
	return 0;
}

/* Semaphore */

int32_t _sceUltSemaphoreCreate(WpUltSemaphore *semaphore, const char *name,
	int32_t numInitialResource, WpUltWaitingQueueResourcePool *waitingQueueResourcePool,
	const WpUltGenericOptParam *optParam, uint32_t buildVersion)
{
	if (!semaphore || !name || !waitingQueueResourcePool) return WP_ULT_ERROR_NULL;
	if (!isAligned8(semaphore) || !isAligned8(waitingQueueResourcePool)) return WP_ULT_ERROR_ALIGNMENT;
	if (numInitialResource < 0) return WP_ULT_ERROR_INVALID;
	assertMinBuildVersion(buildVersion);
	int32_t res = validateGenericOptParam(optParam);
	if (res != 0) return res;

	SemaphoreImpl *impl = (SemaphoreImpl *)semaphore;
	sceClibMemset(impl, 0, sizeof(SemaphoreImpl));
	sceClibStrncpy(impl->name, name, WP_ULT_MAX_NAME_LENGTH);
	impl->name[WP_ULT_MAX_NAME_LENGTH] = '\0';
	impl->semLock.init();
	impl->waitingPool = (WaitingQueueResourcePoolImpl *)waitingQueueResourcePool;
	impl->waitQueue.init();
	impl->currentCount = numInitialResource;
	return 0;
}

int32_t sceUltSemaphoreAcquire(WpUltSemaphore *semaphore, int32_t numResource)
{
	if (!semaphore) return WP_ULT_ERROR_NULL;
	return ((SemaphoreImpl *)semaphore)->acquire(numResource, true);
}

int32_t sceUltSemaphoreTryAcquire(WpUltSemaphore *semaphore, int32_t numResource)
{
	if (!semaphore) return WP_ULT_ERROR_NULL;
	return ((SemaphoreImpl *)semaphore)->acquire(numResource, false);
}

int32_t sceUltSemaphoreRelease(WpUltSemaphore *semaphore, int32_t numResource)
{
	if (!semaphore) return WP_ULT_ERROR_NULL;
	return ((SemaphoreImpl *)semaphore)->release(numResource);
}

int32_t sceUltSemaphoreDestroy(WpUltSemaphore *semaphore)
{
	if (!semaphore) return WP_ULT_ERROR_NULL;
	if (!isAligned8(semaphore)) return WP_ULT_ERROR_ALIGNMENT;
	return 0;
}

/* Mutex */

int32_t _sceUltMutexCreate(WpUltMutex *mutex, const char *name,
	WpUltWaitingQueueResourcePool *waitingQueueResourcePool,
	const WpUltMutexOptParam *optParam, uint32_t buildVersion)
{
	if (!mutex || !name || !waitingQueueResourcePool) return WP_ULT_ERROR_NULL;
	if (!isAligned8(mutex) || !isAligned8(waitingQueueResourcePool)) return WP_ULT_ERROR_ALIGNMENT;
	assertMinBuildVersion(buildVersion);

	uint32_t attr = 0U;
	if (optParam) {
		if (!isAligned8(optParam)) return WP_ULT_ERROR_ALIGNMENT;
		int32_t res = validateOptParamHeader(&optParam->header);
		if (res != 0) return res;
		attr = optParam->attribute;
	}

	MutexImpl *impl = (MutexImpl *)mutex;
	sceClibMemset(impl, 0, sizeof(MutexImpl));
	sceClibStrncpy(impl->name, name, WP_ULT_MAX_NAME_LENGTH);
	impl->name[WP_ULT_MAX_NAME_LENGTH] = '\0';
	impl->mutexLock.init();
	impl->waitingPool = (WaitingQueueResourcePoolImpl *)waitingQueueResourcePool;
	impl->waitQueue.init();
	impl->ownerTag = kInvalidThreadId;
	impl->lockCount = 0U;
	impl->attribute = attr;
	return 0;
}

int32_t sceUltMutexLock(WpUltMutex *mutex)
{
	if (!mutex) return WP_ULT_ERROR_NULL;
	return ((MutexImpl *)mutex)->lock(true);
}

int32_t sceUltMutexTryLock(WpUltMutex *mutex)
{
	if (!mutex) return WP_ULT_ERROR_NULL;
	return ((MutexImpl *)mutex)->lock(false);
}

int32_t sceUltMutexUnlock(WpUltMutex *mutex)
{
	if (!mutex) return WP_ULT_ERROR_NULL;
	return ((MutexImpl *)mutex)->unlock();
}

int32_t sceUltMutexDestroy(WpUltMutex *mutex)
{
	if (!mutex) return WP_ULT_ERROR_NULL;
	if (!isAligned8(mutex)) return WP_ULT_ERROR_ALIGNMENT;
	return 0;
}

/* ConditionVariable */

int32_t _sceUltConditionVariableCreate(WpUltConditionVariable *condVar, const char *name,
	WpUltMutex *mutex, const WpUltGenericOptParam *optParam, uint32_t buildVersion)
{
	if (!condVar || !name || !mutex) return WP_ULT_ERROR_NULL;
	if (!isAligned8(condVar) || !isAligned8(mutex)) return WP_ULT_ERROR_ALIGNMENT;
	assertMinBuildVersion(buildVersion);
	int32_t res = validateGenericOptParam(optParam);
	if (res != 0) return res;

	ConditionVariableImpl *impl = (ConditionVariableImpl *)condVar;
	sceClibMemset(impl, 0, sizeof(ConditionVariableImpl));
	sceClibStrncpy(impl->name, name, WP_ULT_MAX_NAME_LENGTH);
	impl->name[WP_ULT_MAX_NAME_LENGTH] = '\0';
	impl->condLock.init();
	impl->boundMutex = (MutexImpl *)mutex;
	impl->waitQueue.init();
	return 0;
}

int32_t sceUltConditionVariableSignal(WpUltConditionVariable *condVar)
{
	if (!condVar) return WP_ULT_ERROR_NULL;
	return ((ConditionVariableImpl *)condVar)->signalOne();
}

int32_t sceUltConditionVariableSignalAll(WpUltConditionVariable *condVar)
{
	if (!condVar) return WP_ULT_ERROR_NULL;
	return ((ConditionVariableImpl *)condVar)->signalAll();
}

int32_t sceUltConditionVariableWait(WpUltConditionVariable *condVar)
{
	if (!condVar) return WP_ULT_ERROR_NULL;
	return ((ConditionVariableImpl *)condVar)->wait();
}

int32_t sceUltConditionVariableDestroy(WpUltConditionVariable *condVar)
{
	if (!condVar) return WP_ULT_ERROR_NULL;
	if (!isAligned8(condVar)) return WP_ULT_ERROR_ALIGNMENT;
	return 0;
}

/* UlthreadRuntime & Ulthread */

uint32_t sceUltUlthreadRuntimeGetWorkAreaSize(uint32_t numMaxUlthread, uint32_t numWorkerThread)
{
	return ((32U * (numWorkerThread + 2U) + 71U) & ~7U)
		+ (numWorkerThread << 8)
		+ ((32U * (numMaxUlthread + numWorkerThread + 1U) + 4U * (numMaxUlthread + numWorkerThread) + 71U) & ~7U)
		+ ((32U * (numMaxUlthread + 1U) + 4U * numMaxUlthread + 71U) & ~7U)
		+ 4U * numMaxUlthread;
}

int32_t _sceUltUlthreadRuntimeCreate(WpUltUlthreadRuntime *runtime, const char *name,
	uint32_t numMaxUlthread, uint32_t numWorkerThread, void *workArea,
	const WpUltUlthreadRuntimeOptParam *optParam, uint32_t buildVersion)
{
	if (!runtime || !name || !workArea) return WP_ULT_ERROR_NULL;
	if (!isAligned8(runtime) || !isAligned8(workArea)) return WP_ULT_ERROR_ALIGNMENT;
	if (numMaxUlthread == 0U || numWorkerThread == 0U) return WP_ULT_ERROR_INVALID;
	assertMinBuildVersion(buildVersion);

	WpUltUlthreadRuntimeOptParam defaults;
	if (!optParam) {
		_sceUltUlthreadRuntimeOptParamInitialize(&defaults, WP_ULT_SDK_VERSION_0996);
		optParam = &defaults;
	} else {
		if (!isAligned8(optParam)) return WP_ULT_ERROR_ALIGNMENT;
		int32_t res = validateOptParamHeader(&optParam->header);
		if (res != 0) return res;
	}

	UlthreadRuntimeImpl *impl = (UlthreadRuntimeImpl *)runtime;
	sceClibMemset(impl, 0, sizeof(UlthreadRuntimeImpl));
	sceClibStrncpy(impl->name, name, WP_ULT_MAX_NAME_LENGTH);
	impl->name[WP_ULT_MAX_NAME_LENGTH] = '\0';
	impl->schedLock.init();
	impl->readyQueue.init();
	impl->numWorkers = numWorkerThread;
	impl->maxUlthreads = numMaxUlthread;
	impl->activeUlthreads = 0U;
	impl->shuttingDown = 0U;
	impl->workerStackSize = optParam->oneShotThreadStackSize ? optParam->oneShotThreadStackSize : 4096U;
	impl->workerPriority = (int32_t)optParam->workerThreadPriority;
	impl->workerAffinity = (int32_t)optParam->workerThreadCpuAffinityMask;
	impl->workerAttr = optParam->workerThreadAttr;
	impl->workArea = workArea;
	impl->workers = (WorkerThreadImpl *)workArea;

	for (uint32_t i = 0U; i < numWorkerThread; ++i) {
		WorkerThreadImpl *worker = &impl->workers[i];
		worker->runtime = impl;
		worker->workerIndex = i;
		worker->shouldStop = 0U;
		worker->currentThread = NULL;
		worker->kernelThreadId = sceKernelCreateThread(
			impl->name,
			workerThreadMain,
			impl->workerPriority,
			(int)impl->workerStackSize,
			impl->workerAttr,
			impl->workerAffinity,
			optParam->workerThreadOptParam);
		if (worker->kernelThreadId < 0)
			return worker->kernelThreadId;
		int32_t startRes = sceKernelStartThread(worker->kernelThreadId, sizeof(worker), &worker);
		if (startRes < 0)
			return startRes;
	}
	return 0;
}

int32_t sceUltUlthreadRuntimeDestroy(WpUltUlthreadRuntime *runtime)
{
	if (!runtime) return WP_ULT_ERROR_NULL;
	UlthreadRuntimeImpl *impl = (UlthreadRuntimeImpl *)runtime;
	atomicStore32(&impl->shuttingDown, 1U);
	for (uint32_t i = 0U; i < impl->numWorkers; ++i) {
		atomicStore32(&impl->workers[i].shouldStop, 1U);
		if (impl->workers[i].kernelThreadId >= 0) {
			sceKernelSendSignal(impl->workers[i].kernelThreadId);
			sceKernelWaitThreadEnd(impl->workers[i].kernelThreadId, NULL, NULL);
			sceKernelDeleteThread(impl->workers[i].kernelThreadId);
			impl->workers[i].kernelThreadId = -1;
		}
	}
	return 0;
}

int32_t _sceUltUlthreadCreate(WpUltUlthread *ulthread, const char *name,
	WpUltUlthreadEntry entry, uint32_t arg, void *context, uint32_t sizeContext,
	WpUltUlthreadRuntime *runtime, const WpUltGenericOptParam *optParam, uint32_t buildVersion)
{
	if (!ulthread || !name || !entry || !runtime) return WP_ULT_ERROR_NULL;
	if (!isAligned8(ulthread) || !isAligned8(runtime)) return WP_ULT_ERROR_ALIGNMENT;
	assertMinBuildVersion(buildVersion);
	int32_t res = validateGenericOptParam(optParam);
	if (res != 0) return res;

	UlthreadImpl *impl = (UlthreadImpl *)ulthread;
	sceClibMemset(impl, 0, sizeof(UlthreadImpl));
	sceClibStrncpy(impl->name, name, WP_ULT_MAX_NAME_LENGTH);
	impl->name[WP_ULT_MAX_NAME_LENGTH] = '\0';
	impl->runtime = (UlthreadRuntimeImpl *)runtime;
	impl->entry = entry;
	impl->entryArg = arg;
	impl->exitCode = 0;
	impl->state = kUlthreadReady;
	impl->joinWaiterTag = kInvalidThreadId;
	impl->wakeupPending = 0U;
	impl->stackSize = sizeContext;
	impl->readyNode.payload = impl;

	int32_t fiberRes = _sceFiberInitializeImpl(&impl->fiber, impl->name,
		ulthreadFiberTrampoline, (uint32_t)(uintptr_t)impl,
		context, sizeContext, NULL, WP_ULT_SDK_VERSION_0996);
	if (fiberRes < 0)
		return fiberRes;

	UlthreadRuntimeImpl *rt = impl->runtime;
	{
		SpinGuard guard(rt->schedLock);
		++rt->activeUlthreads;
		rt->readyQueue.pushBack(&impl->readyNode);
	}
	for (uint32_t i = 0U; i < rt->numWorkers; ++i) {
		if (rt->workers[i].kernelThreadId >= 0)
			sceKernelSendSignal(rt->workers[i].kernelThreadId);
	}
	return 0;
}

int32_t sceUltUlthreadJoin(WpUltUlthread *ulthread, int32_t *status)
{
	if (!ulthread) return WP_ULT_ERROR_NULL;
	UlthreadImpl *impl = (UlthreadImpl *)ulthread;
	while (atomicLoad32(&impl->state) != kUlthreadExited) {
		atomicStore32(&impl->joinWaiterTag, getCurrentThreadTag());
		if (atomicLoad32(&impl->state) == kUlthreadExited)
			break;
		volatile uint32_t waitFlag = 0U;
		suspendCurrentThread(&waitFlag);
	}
	if (status)
		*status = impl->exitCode;
	sceFiberFinalize(&impl->fiber);
	return 0;
}

int32_t sceUltUlthreadTryJoin(WpUltUlthread *ulthread, int32_t *status)
{
	if (!ulthread) return WP_ULT_ERROR_NULL;
	UlthreadImpl *impl = (UlthreadImpl *)ulthread;
	if (atomicLoad32(&impl->state) != kUlthreadExited)
		return WP_ULT_ERROR_BUSY;
	if (status)
		*status = impl->exitCode;
	sceFiberFinalize(&impl->fiber);
	return 0;
}

int32_t sceUltUlthreadYield(void)
{
	UlthreadImpl *self = getCurrentUlthread();
	if (!self || !self->runtime)
		return WP_ULT_ERROR_PERMISSION;
	uint32_t returnArg = 0U;
	sceFiberReturnToThread(kUlthreadReady, &returnArg);
	return 0;
}

int32_t sceUltUlthreadExit(int32_t status)
{
	UlthreadImpl *self = getCurrentUlthread();
	if (!self)
		return WP_ULT_ERROR_PERMISSION;
	self->exitCode = status;
	atomicStore32(&self->state, kUlthreadExited);
	uint32_t waiter = atomicLoad32(&self->joinWaiterTag);
	if (waiter != kInvalidThreadId) {
		volatile uint32_t doneFlag = 1U;
		wakeThreadByTag(waiter, &doneFlag);
	}
	setCurrentUlthread(NULL);
	uint32_t returnArg = 0U;
	sceFiberReturnToThread(kUlthreadExited, &returnArg);
	return 0;
}

int32_t sceUltUlthreadGetSelf(WpUltUlthread **ulthread)
{
	if (!ulthread) return WP_ULT_ERROR_NULL;
	*ulthread = (WpUltUlthread *)getCurrentUlthread();
	return 0;
}

} /* extern "C" */
