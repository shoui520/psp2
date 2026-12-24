/* The PREMO client's threads, message queues and packet ring. */
#include <std/string.h>
#include <kernel/error.h>
#include <kernel/threadmgr.h>
#include "sa.h"

#define SA_THREAD_STACK_SIZE	0x8000

#define SA_ALIGN4(value)	((value) & ~3u)

typedef struct SaThreadArg {
	void (*func)(void *arg);
	void *arg;
} SaThreadArg;

static SceInt32 ThreadEntry(SceSize argSize, void *argBlock);

int SaThreadStart(SaThread *thread, const char *name, int priority, void (*func)(void *arg),
		  void *arg)
{
	int ret = 0;
	SaThreadArg threadArg;

	threadArg.func = func;
	threadArg.arg = arg;

	SceUID id = sceKernelCreateThread(name, ThreadEntry, priority, SA_THREAD_STACK_SIZE, 0, 0,
					  NULL);
	thread->id = id;
	if (id < 0) {
		ret = id;
	} else {
		int err = sceKernelStartThread(id, sizeof(threadArg), &threadArg);
		if (err < 0)
			ret = err;
	}
	return ret;
}

void SaThreadExit(void)
{
	sceKernelExitThread(0);
}

int SaThreadJoin(SaThread *thread)
{
	int ret = 0;

	if (thread->id >= 0) {
		int err = sceKernelWaitThreadEnd(thread->id, NULL, NULL);
		if (err < 0)
			ret = err;
		err = sceKernelDeleteThread(thread->id);
		if (err < 0)
			ret = err;
	}
	return ret;
}

int SaThreadSleep(int msec)
{
	return sceKernelDelayThread(1000 * msec);
}

void SaQueueTerm(SaQueue *queue)
{
	if (queue->buf != NULL) {
		SaMemFree(queue->buf);
		queue->buf = NULL;
	}
	if (queue->cond != 0) {
		sceKernelDeleteCond(queue->cond);
		queue->cond = -1;
	}
	if (queue->mutex != 0) {
		sceKernelDeleteMutex(queue->mutex);
		queue->mutex = -1;
	}
}

int SaQueueInit(SaQueue *queue, const char *name, int itemSize, int capacity)
{
	int ret = 0;

	sce_paf_memset(queue, 0, sizeof(*queue));

	queue->mutex = sceKernelCreateMutex(name, 0, 0, NULL);
	if (queue->mutex < 0)
		return queue->mutex;

	queue->cond = sceKernelCreateCond(name, 0, queue->mutex, NULL);
	if (queue->cond < 0) {
		ret = queue->cond;
	} else {
		queue->itemSize = itemSize;
		queue->capacity = capacity;
		queue->count = 0;
		queue->buf = SaMemAlloc(itemSize * capacity);
		if (queue->buf == NULL) {
			ret = PREMO_ERROR_NO_MEMORY;
		} else {
			queue->read = queue->buf;
			queue->write = queue->buf;
			return ret;
		}
	}
	SaQueueTerm(queue);
	return ret;
}

int SaQueuePush(SaQueue *queue, const void *item, int msec)
{
	SceUInt32 timeout = 1000 * msec;

	int ret = sceKernelLockMutex(queue->mutex, 1, NULL);
	if (ret < 0)
		return ret;

	while (queue->count >= queue->capacity && ret == 0)
		ret = sceKernelWaitCond(queue->cond, timeout != 0 ? &timeout : NULL);

	if (ret < 0) {
		ret = PREMO_ERROR_TIMEOUT;
	} else {
		sce_paf_memcpy(queue->write, item, queue->itemSize);
		queue->write += queue->itemSize;
		if (queue->write >= queue->buf + queue->itemSize * queue->capacity)
			queue->write = queue->buf;
		queue->count++;
		sceKernelSignalCondAll(queue->cond);
	}
	sceKernelUnlockMutex(queue->mutex, 1);
	return ret;
}

int SaQueuePop(SaQueue *queue, void *item, int msec)
{
	SceUInt32 timeout = 1000 * msec;

	int ret = sceKernelLockMutex(queue->mutex, 1, NULL);
	if (ret < 0)
		return ret;

	while (queue->count <= 0 && ret == 0)
		ret = sceKernelWaitCond(queue->cond, timeout != 0 ? &timeout : NULL);

	if (ret < 0) {
		if (ret == SCE_KERNEL_ERROR_WAIT_TIMEOUT)
			ret = PREMO_ERROR_TIMEOUT;
	} else {
		sce_paf_memcpy(item, queue->read, queue->itemSize);
		queue->read += queue->itemSize;
		if (queue->read >= queue->buf + queue->itemSize * queue->capacity)
			queue->read = queue->buf;
		queue->count--;
		sceKernelSignalCondAll(queue->cond);
	}
	sceKernelUnlockMutex(queue->mutex, 1);
	return ret;
}

int SaQueueGetCount(SaQueue *queue)
{
	return queue->count;
}

void SaRingTerm(SaRing *ring)
{
	if (ring->buf != NULL)
		SaMemFree(ring->buf);
}

int SaRingInitAligned(SaRing *ring, unsigned int size, unsigned int offset, int align)
{
	int ret = 0;

	sce_paf_memset(ring, 0, sizeof(*ring));
	ring->size = size;
	ring->offset = offset;
	ring->mask = align - 1;
	ring->buf = SaMemAlloc((int)size);
	if (ring->buf == NULL) {
		ret = PREMO_ERROR_NO_MEMORY;
	} else {
		ring->read = ring->buf;
		ring->write = ring->buf;
	}
	return ret;
}

int SaRingInit(SaRing *ring, unsigned int size)
{
	int ret = 0;

	sce_paf_memset(ring, 0, sizeof(*ring));
	ring->size = size;
	ring->offset = 0;
	ring->mask = 0;
	ring->buf = SaMemAlloc((int)size);
	if (ring->buf == NULL) {
		ret = PREMO_ERROR_NO_MEMORY;
	} else {
		ring->read = ring->buf;
		ring->write = ring->buf;
	}
	return ret;
}

/* where the packet whose size is at POS starts: OFFSET bytes in, it is aligned */
static inline char *RingData(const SaRing *ring, char *pos)
{
	return (char *)((((unsigned int)pos + ring->offset + ring->mask + sizeof(int)) &
			 ~ring->mask) - ring->offset);
}

static inline char *RingNext(const SaRing *ring, char *pos, int size)
{
	return pos + SA_ALIGN4(RingData(ring, pos) - pos + size + 3 + sizeof(int));
}

void *SaRingReserve(SaRing *ring, int size)
{
	char *write = ring->write;
	char *next = RingNext(ring, write, size);

	if (next >= ring->buf + ring->size) {
		if (RingNext(ring, ring->buf, size) >= ring->read)
			return NULL;
		ring->end = write;
		write = ring->buf;
		ring->write = write;
	} else if (write < ring->read && next > ring->read) {
		return NULL;
	}
	return RingData(ring, write);
}

void SaRingCommit(SaRing *ring, int size)
{
	*(int *)ring->write = size;
	ring->write = RingNext(ring, ring->write, size);
	if (ring->end < ring->write)
		ring->end = ring->write;
	ring->count++;
}

void *SaRingPeek(SaRing *ring, int *size)
{
	if (ring->count == 0)
		return NULL;
	if (ring->read >= ring->end)
		ring->read = ring->buf;
	*size = *(int *)ring->read;
	return RingData(ring, ring->read);
}

void SaRingPop(SaRing *ring)
{
	ring->read = RingNext(ring, ring->read, *(int *)ring->read);
	ring->count--;
}

int SaRingGetCount(SaRing *ring)
{
	return ring->count;
}

static SceInt32 ThreadEntry(SceSize argSize, void *argBlock)
{
	SaThreadArg *threadArg = argBlock;

	threadArg->func(threadArg->arg);
	return 0;
}
