#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <kernel.h>

typedef void *SceClibMspace;

extern int SceLibKernel_A7819967(SceKernelLwMutexWork *mutex, int lockCount, unsigned int *pTimeout);
extern int SceLibKernel_499EA781(SceKernelLwMutexWork *mutex, int unlockCount);
extern int sceKernelLockMutex(SceUID mutexid, int lockCount, unsigned int *timeout);
extern int sceKernelUnlockMutex(SceUID mutexid, int unlockCount);
extern int sceKernelCloseMutex(SceUID mutexid);
extern int sceKernelWaitCond(SceUID condId, unsigned int *timeout);
extern int sceKernelSignalCond(SceUID condId);
extern int sceKernelDeleteCond(SceUID condId);
extern uint64_t sceKernelGetProcessTimeWide(void);
extern void sceClibMspaceFree(SceClibMspace mspace, void *ptr);
extern void *sceClibMemset(void *dst, int ch, SceSize len);
extern void *sceClibMemcpy(void *dst, const void *src, SceSize len);

extern void *avPlayerHeapCalloc(int align, SceSize size);
extern void avPlayerHeapFree(void *ptr);
extern int avPlayerLogInfo(int level, const char *fn, int line, const char *fmt, ...);
extern int avPlayerLogError(int level, const char *fn, int line, const char *fmt, ...);

extern void *avPlayerListNodeAtAu(void *head, int idx, int pos);
extern void *avPlayerListNodePrevAu(void *node, void *cur);
extern int64_t avPlayerScaleTime(int64_t val, int64_t num, int den);
extern int avPlayerDecThreadLoop(void *decThread);
extern void *avPlayerOutPoolPeek(void *pool);
extern void *avPlayerOutPoolPop(void *pool, uint32_t wait);

struct AvPoolListNode {
	struct AvPoolListNode *m_prev;
	void *m_value;
	struct AvPoolListNode *m_next;
};

struct AvPoolIter {
	struct AvAuQueue *m_owner;
	struct AvPoolListNode *m_cur;
	uint32_t m_index;
};

struct AvAuQueue {
	struct AvPoolListNode *m_head;          /* 0x00 */
	struct AvPoolListNode *m_tail;          /* 0x04 */
	uint32_t m_count;                       /* 0x08 */
	uint32_t m_bytes;                       /* 0x0C */
	uint32_t m_meta0;                       /* 0x10 */
	struct AvPoolIter *m_iter;              /* 0x14 */
	uint32_t m_meta1;                       /* 0x18 */
	struct AvPoolListNode *m_sentinel;      /* 0x1C */
	SceKernelLwMutexWork m_listMutex;       /* 0x20..0x3F */
	volatile int32_t m_active;              /* 0x40 */
	uint32_t m_activeAlign;                 /* 0x44 */
	SceClibMspace m_auHeap;                 /* 0x48 */
	uint32_t m_heapAlign;                   /* 0x4C */
	SceKernelLwMutexWork m_critical;        /* 0x50..0x6F */
	SceUID m_cond;                          /* 0x70 */
	SceUID m_mutex;                         /* 0x74 */
	int32_t m_dbgLevel;                     /* 0x78 */
};

struct AvAuItem {
	uint32_t m_meta[10];
	void *m_data;                           /* 0x28 */
};

struct AvClock {
	volatile int64_t m_offset;              /* 0x00 */
	volatile int64_t m_pauseTime;           /* 0x08 */
	volatile int64_t m_lastPts;             /* 0x10 */
	volatile int64_t m_baseWall;            /* 0x18 */
	volatile int64_t m_basePts;             /* 0x20 */
	int64_t m_rateBasePts;                  /* 0x28 */
	int64_t m_rateBaseWall;                 /* 0x30 */
	int32_t m_rate;                         /* 0x38 */
	uint32_t m_rateAlign;                   /* 0x3C */
	uint8_t m_buffering;                    /* 0x40 */
};

struct AvOutPool {
	struct AvPoolListNode *m_head;          /* 0x00 */
	struct AvPoolListNode *m_tail;          /* 0x04 */
	uint32_t m_count;                       /* 0x08 */
	uint32_t m_bytes;                       /* 0x0C */
	uint32_t m_meta[3];                     /* 0x10..0x1B */
	struct AvPoolListNode *m_sentinel;      /* 0x1C */
	SceKernelLwMutexWork m_listMutex;       /* 0x20..0x3F */
	uint32_t m_poolMeta[16];                /* 0x40..0x7F */
	uint8_t *m_baseMem;                     /* 0x80 */
	uint32_t m_capacity;                    /* 0x84 */
	uint32_t m_slotAlign;                   /* 0x88 */
	volatile uint32_t m_writeIdx;           /* 0x8C */
	volatile int32_t m_filledCount;         /* 0x90 */
	uint32_t m_slotSize;                    /* 0x94 */
	volatile int32_t m_active;              /* 0x98 */
	uint32_t m_userArg;                     /* 0x9C */
	SceKernelLwMutexWork m_critical;        /* 0xA0..0xBF */
	SceUID m_cond;                          /* 0xC0 */
	SceUID m_mutex;                         /* 0xC4 */
};

struct AvCropState {
	int32_t m_height;                       /* 0x00 */
	uint32_t m_cropMeta[5];                 /* 0x04..0x17 */
	int32_t m_width;                        /* 0x18 */
	int32_t m_stride;                       /* 0x1C */
	uint32_t m_lockMeta[2];                 /* 0x20..0x27 */
	SceUID m_mutex;                         /* 0x28 */
};

struct AvCodecVtbl {
	void *m_dtor;
	void *m_destroy;
	int (*m_init)(void *self);
	void *m_decode;
	int (*m_shutdown)(void *self);
};

struct AvCodecObj {
	const struct AvCodecVtbl *m_vtable;
	void *m_allocArg;
	int32_t m_dbgLevel;
};

struct AvDecThreadCtx {
	struct AvCodecObj *m_codec;             /* 0x00 */
	volatile int32_t m_stopFlag;            /* 0x04 */
	uint32_t m_meta[5];                     /* 0x08..0x1B */
	struct AvOutPool *m_outPool;            /* 0x1C */
	SceUID m_threadId;                      /* 0x20 */
	uint32_t m_threadMeta[2];               /* 0x24..0x2B */
	int32_t m_dbgLevel;                     /* 0x2C */
};

static struct AvDecThreadCtx *g_avAudioDecThread = NULL;
static struct AvDecThreadCtx *g_avVideoDecThread = NULL;

static void avPoolAtomicSet(volatile int32_t *dst, int32_t val)
{
	do {
		__ldrex((volatile unsigned int *)dst);
	} while (__strex((unsigned int)val, (volatile unsigned int *)dst) != 0);
}

static void avPoolAtomicSetU32(volatile uint32_t *dst, uint32_t val)
{
	do {
		__ldrex((volatile unsigned int *)dst);
	} while (__strex(val, (volatile unsigned int *)dst) != 0);
}

static void avPoolAtomicInc(volatile int32_t *dst)
{
	int32_t val;
	do {
		val = (int32_t)__ldrex((volatile unsigned int *)dst);
	} while (__strex((unsigned int)(val + 1), (volatile unsigned int *)dst) != 0);
}

static void avPoolAtomicSetI64(volatile int64_t *dst, int64_t val)
{
	do {
		__ldrexd((volatile unsigned long long *)dst);
	} while (__strexd((unsigned long long)val, (volatile unsigned long long *)dst) != 0);
}

/* 0x810bb730 */
void *avPlayerAuFifoPeek(struct AvAuQueue *fifo)
{
	void *item = NULL;
	if (fifo->m_active == 0 || fifo->m_count == 0)
		return NULL;
	if (SceLibKernel_A7819967(&fifo->m_critical, 1, NULL) < 0)
		return NULL;
	if (fifo->m_count != 0)
		item = *(void **)avPlayerListNodeAtAu(fifo->m_head, 0, 0);
	if (SceLibKernel_499EA781(&fifo->m_critical, 1) < 0)
		return NULL;
	return item;
}

/* 0x810bb78c */
int avPlayerAuFifoPopFree(struct AvAuQueue *fifo, struct AvAuItem *item)
{
	if (fifo->m_active == 0)
		return 0;
	if (fifo->m_mutex == 0 || item->m_data == NULL || fifo->m_count == 0)
		return -1;
	if (SceLibKernel_A7819967(&fifo->m_critical, 1, NULL) < 0)
		return -1;
	if (fifo->m_active == 0)
		return (SceLibKernel_499EA781(&fifo->m_critical, 1) < 0) ? -1 : 0;

	if (item->m_data != NULL)
		sceClibMspaceFree(fifo->m_auHeap, item->m_data);

	struct AvPoolIter *iter = fifo->m_iter;
	if (iter == NULL) {
		iter = (struct AvPoolIter *)avPlayerHeapCalloc(8, sizeof(*iter));
		if (iter != NULL) {
			iter->m_owner = NULL;
			iter->m_cur = NULL;
			iter->m_index = 0;
		}
		fifo->m_iter = iter;
	}
	iter->m_owner = fifo;
	iter->m_cur = fifo->m_head;
	iter->m_index = 0;

	SceLibKernel_A7819967(&fifo->m_listMutex, 1, NULL);
	struct AvAuQueue *owner = iter->m_owner;
	void *pos = (owner != NULL && iter->m_index < owner->m_count)
		? avPlayerListNodeAtAu(owner->m_head, 0, (int)iter->m_index)
		: avPlayerListNodeAtAu(owner->m_sentinel, 0, 0);

	if (fifo->m_count != 0 && fifo->m_head != NULL) {
		struct AvPoolListNode *removed =
			(struct AvPoolListNode *)avPlayerListNodePrevAu(fifo->m_head, pos);
		struct AvPoolListNode *next = removed->m_next;
		if (next != NULL) {
			if (removed == fifo->m_head)
				fifo->m_head = next;
			else
				fifo->m_head->m_next = next;
		} else {
			fifo->m_head = NULL;
			fifo->m_tail = NULL;
		}
		if (removed != NULL)
			avPlayerHeapFree(removed);
		fifo->m_bytes -= sizeof(*removed);
		fifo->m_count--;
	}
	SceLibKernel_499EA781(&fifo->m_listMutex, 1);

	if (SceLibKernel_499EA781(&fifo->m_critical, 1) < 0)
		return -1;
	if (sceKernelLockMutex(fifo->m_mutex, 1, NULL) < 0)
		return -1;
	if (sceKernelSignalCond(fifo->m_cond) < 0 ||
	    sceKernelUnlockMutex(fifo->m_mutex, 1) < 0)
		return -1;
	return 0;
}

/* 0x810bb91e */
int avPlayerAuFifoCount(struct AvAuQueue *fifo)
{
	if (fifo->m_active == 0)
		return 0;
	int count = (int)fifo->m_count;
	if (count != 0)
		return count;
	if (sceKernelLockMutex(fifo->m_mutex, 1, NULL) < 0)
		return -1;
	if (sceKernelSignalCond(fifo->m_cond) < 0 ||
	    sceKernelUnlockMutex(fifo->m_mutex, 1) < 0)
		return -1;
	return count;
}

/* 0x810bb970 */
int avPlayerAuFifoDestroy(struct AvAuQueue *fifo)
{
	int dbgLevel = fifo->m_dbgLevel;
	avPoolAtomicSet(&fifo->m_active, 0);
	if (sceKernelDeleteLwMutex(&fifo->m_critical) < 0) {
		avPlayerLogError(dbgLevel, "Finalize", 208, " Cannot Destroy AU Critical");
		return -1;
	}
	if (sceKernelDeleteCond(fifo->m_cond) < 0) {
		avPlayerLogError(dbgLevel, "Finalize", 214, " Cannot Destroy AU Condition");
		return -1;
	}
	if (sceKernelCloseMutex(fifo->m_mutex) < 0) {
		avPlayerLogError(dbgLevel, "Finalize", 220, " Cannot Destroy AU Mutex");
		return -1;
	}
	return 0;
}

/* 0x810bba04 */
int avPlayerClockMarkPause(struct AvClock *clock, int unused, int64_t pts)
{
	(void)unused;
	clock->m_pauseTime = avPlayerScaleTime((int64_t)sceKernelGetProcessTimeWide(), 100, 0);
	clock->m_lastPts = avPlayerScaleTime(pts, 9, 0);
	return 0;
}

/* 0x810bba30 */
int avPlayerClockReset(struct AvClock *clock, int unused, int64_t pts)
{
	(void)unused;
	int64_t wall = avPlayerScaleTime((int64_t)sceKernelGetProcessTimeWide(), 100, 0);
	int64_t scaled = avPlayerScaleTime(pts, 9, 0);
	avPoolAtomicSetI64(&clock->m_baseWall, wall);
	avPoolAtomicSetI64(&clock->m_basePts, scaled);
	avPoolAtomicSetI64(&clock->m_offset, wall - scaled);
	return 0;
}

/* 0x810bba94 */
int avPlayerClockCheckSync(struct AvClock *clock)
{
	if (clock->m_offset == -1 || clock->m_lastPts == -1)
		return 4;
	int64_t now = avPlayerScaleTime((int64_t)sceKernelGetProcessTimeWide(), 100, 0);
	int64_t pts = clock->m_lastPts;
	if (clock->m_rate != 100) {
		int64_t diff = (now - clock->m_rateBaseWall) -
			(pts - clock->m_rateBasePts) / (clock->m_rate / 100LL);
		if (diff > 2800)
			return 3;
		if (diff < -6900)
			return 1;
		return (diff < 200) ? 1 : 0;
	}
	int64_t diff = now - (pts - (now - clock->m_pauseTime) + clock->m_offset);
	if (clock->m_buffering != 0) {
		if (diff < -6900)
			return 1;
		clock->m_buffering = 0;
	}
	if (diff > 2800)
		return 3;
	if (diff < -6900)
		return 2;
	return (diff >= 0 && diff < 200) ? 1 : 0;
}

/* 0x810bbbfa */
int avPlayerClockSyncResume(struct AvClock *clock)
{
	int64_t wall = avPlayerScaleTime((int64_t)sceKernelGetProcessTimeWide(), 100, 0);
	uint64_t raw = sceKernelGetProcessTimeWide();
	avPoolAtomicSetI64(&clock->m_baseWall, wall);
	avPoolAtomicSetI64(&clock->m_offset, wall - clock->m_basePts);
	avPoolAtomicSetI64(&clock->m_pauseTime, avPlayerScaleTime((int64_t)raw, 100, 0));
	return 0;
}

/* 0x810bbc68 */
int avPlayerOutPoolInit(struct AvOutPool *pool, int totalSize, int slotSize,
			uint32_t userArg, uint8_t *baseMem, const char *name)
{
	SceKernelLwMutexOptParam opt;
	sceClibMemset(&opt, 0, sizeof(opt));
	opt.size = sizeof(opt);
	if (sceKernelCreateLwMutex(&pool->m_critical, name, 0, 0, &opt) < 0)
		return -1;
	pool->m_baseMem = baseMem;
	pool->m_slotSize = (uint32_t)slotSize;
	pool->m_capacity = (uint32_t)(totalSize / slotSize);
	pool->m_userArg = userArg;
	pool->m_mutex = sceKernelCreateMutex(name, 0x2000u, 0, NULL);
	if (pool->m_mutex < 0)
		return -1;
	pool->m_cond = sceKernelCreateCond(name, 0x2000u, pool->m_mutex, NULL);
	if (pool->m_cond < 0)
		return -1;
	avPoolAtomicSet(&pool->m_active, 1);
	return 0;
}

/* 0x810bbd26 */
void *avPlayerOutPoolAcquire(struct AvOutPool *pool)
{
	if (pool->m_active == 0)
		return NULL;
	if (SceLibKernel_A7819967(&pool->m_critical, 1, NULL) < 0)
		return NULL;
	uint32_t count = pool->m_count;
	if (SceLibKernel_499EA781(&pool->m_critical, 1) < 0)
		return NULL;
	if (count >= pool->m_capacity) {
		if (sceKernelLockMutex(pool->m_mutex, 1, NULL) < 0)
			return NULL;
		if (sceKernelWaitCond(pool->m_cond, NULL) < 0)
			return NULL;
		if (sceKernelUnlockMutex(pool->m_mutex, 1) < 0)
			return NULL;
	}
	return pool->m_baseMem + pool->m_writeIdx * pool->m_slotSize;
}

/* 0x810bbd9c */
int avPlayerOutPoolPush(struct AvOutPool *pool, void *item)
{
	if (pool->m_active == 0)
		return 0;
	if (SceLibKernel_A7819967(&pool->m_critical, 1, NULL) < 0)
		return -1;
	SceLibKernel_A7819967(&pool->m_listMutex, 1, NULL);
	struct AvPoolListNode *node =
		(struct AvPoolListNode *)avPlayerHeapCalloc(8, sizeof(*node));
	if (node != NULL) {
		node->m_prev = NULL;
		node->m_next = NULL;
		sceClibMemcpy(&node->m_value, &item, sizeof(item));
	}
	if (pool->m_tail != NULL) {
		pool->m_tail->m_next = node;
		node->m_prev = pool->m_tail;
	} else {
		pool->m_head = node;
	}
	pool->m_tail = node;
	pool->m_count++;
	pool->m_bytes += sizeof(*node);
	SceLibKernel_499EA781(&pool->m_listMutex, 1);
	if (SceLibKernel_499EA781(&pool->m_critical, 1) < 0)
		return -1;
	avPoolAtomicSetU32(&pool->m_writeIdx, (pool->m_writeIdx + 1u) % pool->m_capacity);
	avPoolAtomicInc(&pool->m_filledCount);
	return 0;
}

/* 0x810bc214 */
int avPlayerOutPoolIsLow(struct AvOutPool *pool)
{
	return (pool->m_active == 0 || pool->m_filledCount < 2) ? 1 : 0;
}

/* 0x810bc22e */
int avPlayerOutPoolCount(struct AvOutPool *pool)
{
	return (pool->m_active != 0) ? pool->m_filledCount : -1;
}

/* 0x810bc242 */
int avPlayerOutPoolDestroy(struct AvOutPool *pool)
{
	avPoolAtomicSet(&pool->m_active, 0);
	if (sceKernelDeleteLwMutex(&pool->m_critical) < 0)
		return -1;
	if (sceKernelDeleteCond(pool->m_cond) < 0)
		return -1;
	pool->m_cond = 0;
	if (sceKernelCloseMutex(pool->m_mutex) < 0)
		return -1;
	pool->m_mutex = 0;
	return 0;
}

/* 0x810bc434 */
static int avPlayerAudioDecThreadEntry(SceSize args, void *argp)
{
	(void)args;
	(void)argp;
	return avPlayerDecThreadLoop(g_avAudioDecThread);
}

/* 0x810bc446 */
static int avPlayerVideoDecThreadEntry(SceSize args, void *argp)
{
	(void)args;
	(void)argp;
	return avPlayerDecThreadLoop(g_avVideoDecThread);
}

/* 0x810bc458 */
void avPlayerCropUpdate(struct AvCropState *crop, int width, int height, int stride)
{
	if (crop->m_width != width || crop->m_height != height || crop->m_stride != stride) {
		sceKernelLockMutex(crop->m_mutex, 1, NULL);
		crop->m_width = width;
		crop->m_height = height;
		crop->m_stride = stride;
		sceKernelUnlockMutex(crop->m_mutex, 1);
	}
}

/* 0x810bc494 */
int avPlayerDecInitCodec(struct AvDecThreadCtx *ctx, int unused, void *allocArg, int dbgLevel)
{
	(void)unused;
	struct AvCodecObj *codec = ctx->m_codec;
	codec->m_dbgLevel = dbgLevel;
	codec->m_allocArg = allocArg;
	ctx->m_dbgLevel = dbgLevel;
	return codec->m_vtable->m_init(codec);
}

/* 0x810bc4b0 */
int avPlayerDecStartVideo(struct AvDecThreadCtx *ctx, int initPriority, const char *name)
{
	if (ctx->m_codec == NULL)
		return -1;
	g_avVideoDecThread = ctx;
	SceUID thid = sceKernelCreateThread(name, avPlayerVideoDecThreadEntry,
					    initPriority, 0x4000u, 0, 0, NULL);
	if (thid >= 0) {
		ctx->m_threadId = thid;
		if (sceKernelStartThread(thid, 8u, ctx) >= 0)
			return 0;
	}
	avPlayerLogError(ctx->m_dbgLevel, "StartV", 194,
			 " Failed to start Video Decoder Thread");
	return -1;
}

/* 0x810bc52c */
int avPlayerDecStartAudio(struct AvDecThreadCtx *ctx, int initPriority, const char *name)
{
	if (ctx->m_codec == NULL)
		return -1;
	g_avAudioDecThread = ctx;
	SceUID thid = sceKernelCreateThread(name, avPlayerAudioDecThreadEntry,
					    initPriority, 0x4000u, 0, 0, NULL);
	if (thid >= 0) {
		ctx->m_threadId = thid;
		if (sceKernelStartThread(thid, 8u, ctx) >= 0)
			return 0;
	}
	avPlayerLogError(ctx->m_dbgLevel, "StartA", 213,
			 " Failed to start Audio Decoder Thread");
	return -1;
}

/* 0x810bc5a8 */
int avPlayerDecStop(struct AvDecThreadCtx *ctx)
{
	avPoolAtomicSet(&ctx->m_stopFlag, 1);
	avPlayerLogInfo(ctx->m_dbgLevel, "Stop", 283, " Decoder Stop called ");
	return 0;
}

/* 0x810bc5d8 */
int avPlayerDecShutdown(struct AvDecThreadCtx *ctx)
{
	if (ctx->m_codec == NULL)
		return -1;
	avPoolAtomicSet(&ctx->m_stopFlag, 1);
	avPlayerLogInfo(ctx->m_dbgLevel, "Stop", 283, " Decoder Stop called ");

	while (avPlayerOutPoolCount(ctx->m_outPool) > 0) {
		avPlayerOutPoolPeek(ctx->m_outPool);
		void *item = avPlayerOutPoolPop(ctx->m_outPool, 1u);
		if (item != NULL)
			avPlayerHeapFree(item);
	}
	for (;;) {
		void *item = avPlayerOutPoolPop(ctx->m_outPool, 1u);
		if (item == NULL)
			break;
		avPlayerHeapFree(item);
	}
	if (ctx->m_threadId < 0 ||
	    sceKernelWaitThreadEnd(ctx->m_threadId, NULL, NULL) < 0 ||
	    sceKernelDeleteThread(ctx->m_threadId) < 0) {
		avPlayerLogError(ctx->m_dbgLevel, "Shutdown", 323, " Cannot Join Thread ");
	}
	if (ctx->m_codec->m_vtable->m_shutdown(ctx->m_codec) < 0)
		avPlayerLogError(ctx->m_dbgLevel, "Shutdown", 329, " Cannot ShutDown decoder ");
	if (avPlayerOutPoolDestroy(ctx->m_outPool) < 0)
		avPlayerLogError(ctx->m_dbgLevel, "Shutdown", 334,
				 " Failed to Finalize Target(Output) buffers ");
	return 0;
}
