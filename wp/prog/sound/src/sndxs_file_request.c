#include "sndx_system.h"

#include <kernel.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

extern int SceLibKernel_A7819967(void *work, unsigned int lockCount, unsigned int *timeout);
extern int SceLibKernel_499EA781(void *work, unsigned int unlockCount);
#define sceKernelLockLwMutex(w, c, t) SceLibKernel_A7819967((w), (c), (t))
#define sceKernelUnlockLwMutex(w, c) SceLibKernel_499EA781((w), (c))

typedef struct SndxsQueuedRequest {
	void *m_owner;               /* 0x00 */
	uint8_t m_active;            /* 0x04 */
	uint8_t m_pad[3];
	uint64_t m_payload[6];       /* 0x08 (48B) */
	void *m_callback;            /* 0x38 */
	uint32_t m_tailAlign;        /* 0x3C */
} SndxsQueuedRequest;

typedef struct SndxsPriorityQueue {
	SndxsQueuedRequest *m_ring;  /* 0x00 */
	unsigned int m_writeIdx;     /* 0x04 */
	unsigned int m_readIdx;      /* 0x08 */
	unsigned int m_pendingCount; /* 0x0C */
	SceUID m_slotSema;           /* 0x10? offset 0x54 relative to queue = 0x14 */
	SceUID m_spaceSema;          /* 0x14 */
} SndxsPriorityQueue;

typedef struct SndxsThreadCtx {
	SceUID m_threadId;           /* 0x00 */
	int (*m_entry)(void *arg);   /* 0x04 */
	void *m_arg;                 /* 0x08 */
	uint8_t m_stopFlag;          /* 0x0C */
	uint8_t m_align[3];
} SndxsThreadCtx;

typedef struct SndxsRequestQueue {
	SndxsThreadCtx m_thread;     /* 0x00 (16B) */
	uint8_t m_notifyFlag;        /* 0x10 */
	uint8_t m_notifyAlign[3];
	SceUID m_notifySema;         /* 0x14 */
	uint8_t m_mutexCreated;      /* 0x18 */
	uint8_t m_mutexAlign[7];
	SceKernelLwMutexWork m_mutex;/* 0x20 (32B) */
	SndxsPriorityQueue m_prios[3]; /* 0x40 (72B) */
} SndxsRequestQueue;

SndxsRequestQueue *g_sndxsQueues = NULL;
unsigned int g_sndxsQueueCount = 0;
unsigned int g_sndxsQueueDepth = 0;
int g_sndxsRequestSeq = 0;

extern unsigned int g_sndxsApiFlags;
extern void sndxMemZero(void *dst, unsigned int size);
extern int sndxSnprintf(char *dst, unsigned int size, const char *fmt, ...);
extern int sndxParamGetInt(const void *params, const char *key, int defaultVal, int *outVal);
extern int sndxParamGetIntRequired(const void *params, const char *key, int defaultVal, int *outVal);
extern int sndxParamGetString(const void *params, const char *key, const char *defaultVal, char *outBuf, unsigned int outSize);
extern void *sndxArenaBase(void *arena);
extern void *sndxArenaAlloc(void *arena, unsigned int size, unsigned int align);
extern int sndxsRequestExecute(void *payload);
extern int sndxLogOutput(int channel, int level, int err, const char *file, int line,
			 const char *fmt, va_list args);

int sndxsRequestLogLocal(int err, const char *file, int line, const char *fmt, ...)
{
	va_list args;

	va_start(args, fmt);
	if ((g_sndxsApiFlags & 1u) != 0 || g_sndxLogErrState != 0)
		sndxLogOutput(1, 1, err, file, line, fmt, args);
	va_end(args);
	return err;
}

unsigned int sndxsGetQueueCount(void)
{
	return g_sndxsQueueCount;
}

int sndxsQueuePush(unsigned int queueId, unsigned int priority, const uint64_t *reqPayload,
		   void *owner, void *callback)
{
	SndxsRequestQueue *queue;
	SndxsPriorityQueue *prio;
	SndxsQueuedRequest *slot;
	int cur;
	unsigned int got;
	unsigned int i;

	if (g_sndxsQueueCount <= queueId)
		return sndxsRequestLogLocal(
			-7, "c:/projects/sndx_systems/source/sndxs_file/sndxs_file_request.c",
			564, "Invalid file queue ID (%d)\n", queueId);
	if (priority >= 3u)
		return sndxsRequestLogLocal(
			-7, "c:/projects/sndx_systems/source/sndxs_file/sndxs_file_request.c",
			565, "Invalid file priority (%d)\n", priority);

	do {
		cur = g_sndxsRequestSeq;
		do {
			got = __ldrex((unsigned int *)&g_sndxsRequestSeq);
		} while (got == (unsigned int)cur &&
			 __strex((unsigned int)(cur + 1), (unsigned int *)&g_sndxsRequestSeq) != 0);
	} while (got != (unsigned int)cur);

	queue = &g_sndxsQueues[queueId];
	prio = &queue->m_prios[priority];
	sceKernelWaitSema(prio->m_spaceSema, 1, NULL);
	sceKernelLockLwMutex(&queue->m_mutex, 1u, NULL);

	slot = &prio->m_ring[prio->m_writeIdx];
	slot->m_active = 1;
	for (i = 0; i < 6u; i++)
		slot->m_payload[i] = reqPayload[i];
	slot->m_owner = owner;
	slot->m_callback = callback;
	prio->m_writeIdx = (prio->m_writeIdx + 1u) % g_sndxsQueueDepth;
	prio->m_pendingCount += 1u;

	sceKernelUnlockLwMutex(&queue->m_mutex, 1u);
	sceKernelSignalSema(queue->m_notifySema, 1);
	return 0;
}

static int sndxsRequestThreadEntry(SceSize args, void *argp)
{
	SndxsThreadCtx *ctx = *(SndxsThreadCtx **)argp;
	int ret;

	(void)args;
	ret = ctx->m_entry(ctx);
	sceKernelExitThread(ret);
	return ret;
}

static int sndxsRequestWorker(void *arg)
{
	SndxsThreadCtx *ctx = (SndxsThreadCtx *)arg;
	SndxsRequestQueue *queue = (ctx != NULL) ? (SndxsRequestQueue *)ctx->m_arg : NULL;

	for (;;) {
		SndxsQueuedRequest item;
		int i;

		if (queue != NULL)
			sceKernelWaitSema(queue->m_notifySema, 1, NULL);
		if (ctx != NULL && ctx->m_stopFlag != 0)
			return 0;

		item.m_active = 0;
		if (queue != NULL)
			sceKernelLockLwMutex(&queue->m_mutex, 1u, NULL);
		for (i = 0; i < 3; i++) {
			SndxsPriorityQueue *prio = &queue->m_prios[i];

			if (prio->m_pendingCount != 0) {
				SndxsQueuedRequest *src = &prio->m_ring[prio->m_readIdx];

				item = *src;
				prio->m_readIdx = (prio->m_readIdx + 1u) % g_sndxsQueueDepth;
				prio->m_pendingCount--;
				sceKernelSignalSema(prio->m_spaceSema, 1);
				break;
			}
		}
		if (queue != NULL)
			sceKernelUnlockLwMutex(&queue->m_mutex, 1u);

		if (item.m_active != 0) {
			int res = sndxsRequestExecute(item.m_payload);
			int prev;
			unsigned int got;

			if (item.m_callback != NULL) {
				void (*cb)(void *, void *, int) =
					(void (*)(void *, void *, int))item.m_callback;
				cb(item.m_owner, item.m_payload, res);
			}
			do {
				prev = g_sndxsRequestSeq;
				do {
					got = __ldrex((unsigned int *)&g_sndxsRequestSeq);
				} while (got == (unsigned int)prev &&
					 __strex((unsigned int)(prev - 1),
						 (unsigned int *)&g_sndxsRequestSeq) != 0);
			} while (got != (unsigned int)prev);
		}
	}
}

static inline void sndxsRequestCleanupQueues(SndxsRequestQueue *queues, unsigned int count)
{
	unsigned int i;

	if (queues == NULL)
		return;
	for (i = 0; i < count; i++) {
		SndxsRequestQueue *q = &queues[i];
		int j;

		if (q->m_thread.m_threadId >= 0) {
			q->m_thread.m_stopFlag = 1;
			sceKernelWaitThreadEnd(q->m_thread.m_threadId, NULL, NULL);
			sceKernelDeleteThread(q->m_thread.m_threadId);
		}
		sndxMemZero(&q->m_thread, sizeof(q->m_thread));
		if (q->m_notifySema >= 0) {
			sceKernelDeleteSema(q->m_notifySema);
			q->m_notifySema = -1;
		}
		q->m_notifyFlag = 0;
		if (q->m_mutexCreated != 0)
			sceKernelDeleteLwMutex(&q->m_mutex);
		q->m_mutexCreated = 0;
		sndxMemZero(&q->m_mutex, sizeof(q->m_mutex));
		for (j = 0; j < 3; j++) {
			if (q->m_prios[j].m_spaceSema >= 0) {
				sceKernelDeleteSema(q->m_prios[j].m_spaceSema);
				q->m_prios[j].m_spaceSema = -1;
			}
			q->m_prios[j].m_slotSema = 0;
		}
	}
}

int sndxsRequestInit(void *arena, const void *params)
{
	int maxQueues = 0;
	int maxRequests = 0;
	int defPriority = 0;
	int reqPriority = 0;
	int defStackSize = 0;
	int reqStackSize = 0;
	char defCpu[4];
	char reqCpu[4];
	char keyBuf[256];
	char nameBuf[64];
	char deqNameBuf[64];
	char lockNameBuf[64];
	unsigned int cpuMask = 0;
	SndxsRequestQueue *queues;
	int i;
	int j;
	int ret;

	if (sndxArenaBase(arena) != NULL) {
		g_sndxsQueues = NULL;
		g_sndxsQueueCount = 0;
		g_sndxsQueueDepth = 0;
		g_sndxsRequestSeq = 0;
	}

	sndxParamGetInt(params, "maxFileQueues", 1, &maxQueues);
	if (maxQueues < 1)
		maxQueues = 1;
	else if (maxQueues > 256)
		maxQueues = 256;

	sndxParamGetInt(params, "maxFileRequests", 256, &maxRequests);
	if (maxRequests < 1)
		maxRequests = 1;

	sndxParamGetIntRequired(params, "priority", 130, &defPriority);
	sndxSnprintf(keyBuf, sizeof(keyBuf), "%sPriority", "request");
	sndxParamGetIntRequired(params, keyBuf, defPriority, &reqPriority);

	sndxParamGetIntRequired(params, "stackSize", 0x8000, &defStackSize);
	sndxSnprintf(keyBuf, sizeof(keyBuf), "%sStackSize", "request");
	sndxParamGetIntRequired(params, keyBuf, defStackSize, &reqStackSize);

	sndxParamGetString(params, "cpuEnableFlags", "111", defCpu, sizeof(defCpu));
	sndxSnprintf(keyBuf, sizeof(keyBuf), "%sCpuEnableFlags", "request");
	sndxParamGetString(params, keyBuf, defCpu, reqCpu, sizeof(reqCpu));

	for (i = 0; i < 3 && reqCpu[i] != '\0'; i++) {
		if (reqCpu[i] != '0')
			cpuMask |= 1u << (unsigned int)i;
	}
	for (; i < 3; i++)
		cpuMask |= 1u << (unsigned int)i;

	queues = (SndxsRequestQueue *)sndxArenaAlloc(
		arena, (unsigned int)maxQueues * sizeof(SndxsRequestQueue), 1u);
	for (i = 0; i < maxQueues; i++) {
		SndxsRequestQueue *q = (queues != NULL) ? &queues[i] : NULL;

		for (j = 0; j < 3; j++) {
			SndxsPriorityQueue *prio = (q != NULL) ? &q->m_prios[j] : NULL;
			SndxsQueuedRequest *ring = (SndxsQueuedRequest *)sndxArenaAlloc(
				arena, (unsigned int)maxRequests * sizeof(SndxsQueuedRequest), 1u);

			if (prio != NULL) {
				prio->m_ring = ring;
				sndxSnprintf(nameBuf, sizeof(nameBuf), "sndx_file_enqueue_%d_%d", i, j);
				prio->m_spaceSema = sceKernelCreateSema_16XX(nameBuf, 0, maxRequests, maxRequests, NULL);
				if (prio->m_spaceSema < 0) {
					ret = sndxsRequestLogLocal(
						prio->m_spaceSema,
						"c:/projects/sndx_systems/source/sndxs_file/sndxs_file_request.c",
						129, "Failed to create file synchronize object\n");
					sndxsRequestCleanupQueues(queues, (unsigned int)maxQueues);
					return ret;
				}
				prio->m_slotSema = 1;
			}
		}

		if (q != NULL) {
			int affinity = 0;
			SndxsThreadCtx *argp;

			sndxSnprintf(nameBuf, sizeof(nameBuf), "sndx_file_queue_%d", i);
			sndxSnprintf(deqNameBuf, sizeof(deqNameBuf), "sndx_file_dequeue_%d", i);
			sndxSnprintf(lockNameBuf, sizeof(lockNameBuf), "sndx_file_lock_%d_%d", i, 3);

			q->m_notifySema = sceKernelCreateSema_16XX(deqNameBuf, 0, 0, maxRequests * 3, NULL);
			if (q->m_notifySema < 0) {
				ret = sndxsRequestLogLocal(
					q->m_notifySema,
					"c:/projects/sndx_systems/source/sndxs_file/sndxs_file_request.c",
					146, "Failed to create file synchronize object\n");
				sndxsRequestCleanupQueues(queues, (unsigned int)maxQueues);
				return ret;
			}
			q->m_notifyFlag = 1;

			ret = sceKernelCreateLwMutex(&q->m_mutex, lockNameBuf, 2u, 0, NULL);
			if (ret < 0) {
				ret = sndxsRequestLogLocal(
					ret,
					"c:/projects/sndx_systems/source/sndxs_file/sndxs_file_request.c",
					146, "Failed to create file synchronize object\n");
				sndxsRequestCleanupQueues(queues, (unsigned int)maxQueues);
				return ret;
			}
			q->m_mutexCreated = 1;

			argp = &q->m_thread;
			sndxMemZero(argp, sizeof(*argp));
			argp->m_threadId = -1;
			argp->m_entry = sndxsRequestWorker;
			argp->m_arg = q;
			argp->m_stopFlag = 0;

			if ((cpuMask & 1u) != 0)
				affinity |= 0x10000;
			if ((cpuMask & 2u) != 0)
				affinity |= 0x20000;
			if ((cpuMask & 4u) != 0)
				affinity |= 0x40000;

			argp->m_threadId = sceKernelCreateThread(
				nameBuf, sndxsRequestThreadEntry, reqPriority,
				(SceSize)reqStackSize, 0, affinity, NULL);
			if (argp->m_threadId < 0 ||
			    (ret = sceKernelStartThread(argp->m_threadId, sizeof(argp), &argp)) < 0) {
				if (argp->m_threadId >= 0) {
					sceKernelDeleteThread(argp->m_threadId);
				} else {
					ret = argp->m_threadId;
				}
				ret = sndxsRequestLogLocal(
					ret,
					"c:/projects/sndx_systems/source/sndxs_file/sndxs_file_request.c",
					157, "Failed to create file queue thread\n");
				sndxsRequestCleanupQueues(queues, (unsigned int)maxQueues);
				return ret;
			}
		}
	}

	if (queues != NULL) {
		g_sndxsQueues = queues;
		g_sndxsQueueCount = (unsigned int)maxQueues;
		g_sndxsQueueDepth = (unsigned int)maxRequests;
	}
	return 0;
}

extern int sndxsIoDispatch(const void *rawCmd);
extern void *sndxsFileDataAlloc(int size);
extern void sndxsFileDataFree(void *ptr);

typedef struct SndxsRequestPacket {
	unsigned char m_op;          /* 0x00 */
	unsigned char m_ioMode;      /* 0x01 */
	unsigned char m_align[2];
	const char *m_path;          /* 0x04 */
	unsigned int m_openFlags;    /* 0x08 */
	unsigned int m_rwFlags;      /* 0x0C */
	int *m_fdOut;                /* 0x10 */
	unsigned long long *m_sizeOut; /* 0x14 */
	unsigned long long m_offset; /* 0x18 */
	void *m_buf;                 /* 0x20 */
	unsigned int m_size;         /* 0x24 */
	unsigned int m_extraA;       /* 0x28 */
	unsigned int m_extraB;       /* 0x2C */
} SndxsRequestPacket;

static int sndxsRequestLogTrace(int err, const char *fmt, ...)
{
	va_list args;

	va_start(args, fmt);
	if ((g_sndxsApiFlags & 0x10000u) != 0 || g_sndxLogErrState != 0)
		sndxLogOutput(1, 0x10000, err, NULL, 0, fmt, args);
	va_end(args);
	return err;
}

int sndxsRequestExecute(void *payload)
{
	SndxsRequestPacket *pkt = (SndxsRequestPacket *)payload;
	int ret;

	switch (pkt->m_op) {
	case 0:
		sndxsRequestLogTrace(0, "Open - %s(%X)\n", pkt->m_path, pkt->m_openFlags);
		ret = sndxsIoDispatch(pkt);
		if (ret < 0)
			sndxsRequestLogTrace(ret, "Open - Error (%X)\n", ret);
		return ret;
	case 1:
		sndxsRequestLogTrace(0, "Close - %s(%X,%X), handle:%X\n",
				     pkt->m_path, pkt->m_openFlags, pkt->m_rwFlags, *pkt->m_fdOut);
		ret = sndxsIoDispatch(pkt);
		if (ret < 0)
			sndxsRequestLogTrace(ret, "Close - Error (%X)\n", ret);
		return ret;
	case 2:
	case 3: {
		unsigned int readSize = ((pkt->m_rwFlags & 0x1000u) != 0)
			? (unsigned int)(*pkt->m_sizeOut)
			: pkt->m_size;
		void *allocBuf = NULL;
		void *targetBuf;
		SndxsRequestPacket localPkt;

		if ((pkt->m_rwFlags & 0x800u) != 0) {
			allocBuf = sndxsFileDataAlloc((int)readSize);
			if (allocBuf == NULL)
				return sndxsRequestLogLocal(
					-4, "c:/projects/sndx_systems/source/sndxs_file/sndxs_file_request.c",
					303, "Couldn't allocate read buffer (%d)\n", readSize);
			targetBuf = allocBuf;
		} else {
			targetBuf = pkt->m_buf;
		}
		sndxsRequestLogTrace(0, "Read - %s(%X,%X), handle:%X, offset:%lld, data:%p, size:%d\n",
				     pkt->m_path, pkt->m_openFlags, pkt->m_rwFlags,
				     *pkt->m_fdOut, pkt->m_offset, targetBuf, readSize);
		localPkt = *pkt;
		localPkt.m_buf = targetBuf;
		localPkt.m_size = readSize;
		ret = sndxsIoDispatch(&localPkt);
		if (ret >= 0) {
			if ((pkt->m_rwFlags & 0x800u) != 0)
				*(void **)pkt->m_buf = targetBuf;
		} else {
			sndxsRequestLogTrace(ret, "Read - Error (%X)\n", ret);
			sndxsFileDataFree(allocBuf);
		}
		return ret;
	}
	case 4:
		sndxsRequestLogTrace(0, "Write - %s(%X,%X), handle:%X, offset:%lld, data:%p, size:%d\n",
				     pkt->m_path, pkt->m_openFlags, pkt->m_rwFlags,
				     *pkt->m_fdOut, pkt->m_offset, pkt->m_buf, pkt->m_size);
		ret = sndxsIoDispatch(pkt);
		if (ret < 0)
			sndxsRequestLogTrace(ret, "Write - Error (%X)\n", ret);
		return ret;
	case 5:
		sndxsRequestLogTrace(0, "Get size - %s(%X,%X), handle:%X, data:%p, size:%d\n",
				     pkt->m_path, pkt->m_openFlags, pkt->m_rwFlags,
				     *pkt->m_fdOut, pkt->m_buf, pkt->m_size);
		if ((pkt->m_openFlags & 8u) != 0) {
			if (pkt->m_buf != NULL) {
				if (pkt->m_size == 4u)
					*(unsigned int *)pkt->m_buf = (unsigned int)*pkt->m_sizeOut;
				else if (pkt->m_size == 8u)
					*(unsigned long long *)pkt->m_buf = *pkt->m_sizeOut;
			}
			return 0;
		}
		ret = sndxsIoDispatch(pkt);
		if (ret < 0)
			sndxsRequestLogTrace(ret, "Get info - Error (%X)\n", ret);
		return ret;
	case 6:
		sndxsRequestLogTrace(0, "Get info - %s(%X,%X), handle:%X, data:%p\n",
				     pkt->m_path, pkt->m_openFlags, pkt->m_rwFlags,
				     *pkt->m_fdOut, pkt->m_buf);
		ret = sndxsIoDispatch(pkt);
		if (ret < 0)
			sndxsRequestLogTrace(ret, "Get info - Error (%X)\n", ret);
		return ret;
	case 7:
		sndxsRequestLogTrace(0, "Open dir - %s(%X)\n", pkt->m_path, pkt->m_openFlags);
		ret = sndxsIoDispatch(pkt);
		if (ret < 0)
			sndxsRequestLogTrace(ret, "Open dir - Error (%X)\n", ret);
		return ret;
	case 8:
		sndxsRequestLogTrace(0, "Close dir - %s(%X,%X), handle:%X\n",
				     pkt->m_path, pkt->m_openFlags, pkt->m_rwFlags, *pkt->m_fdOut);
		ret = sndxsIoDispatch(pkt);
		if (ret < 0)
			sndxsRequestLogTrace(ret, "Close dir - Error (%X)\n", ret);
		return ret;
	case 9:
		sndxsRequestLogTrace(0, "Get dir info - %s(%X,%X), handle:%X, aInfo:%p, maxInfo:%d\n",
				     pkt->m_path, pkt->m_openFlags, pkt->m_rwFlags,
				     *pkt->m_fdOut, pkt->m_buf, pkt->m_size);
		ret = sndxsIoDispatch(pkt);
		if (ret < 0)
			sndxsRequestLogTrace(ret, "Enum info - Error (%X)\n", ret);
		return ret;
	default:
		return sndxsRequestLogLocal(
			-1, "c:/projects/sndx_systems/source/sndxs_file/sndxs_file_request.c",
			484, "Unknown request type %d\n", pkt->m_op);
	}
}

/* 0x810a188a */
int sndxsRequestTerm(void)
{
	unsigned int i;

	for (i = 0; i < g_sndxsQueueCount; i++) {
		SndxsRequestQueue *q = &g_sndxsQueues[i];
		int j;

		q->m_thread.m_stopFlag = 1;
		sceKernelSignalSema(q->m_notifySema, 1);
		if (q->m_thread.m_threadId >= 0) {
			q->m_thread.m_stopFlag = 1;
			sceKernelWaitThreadEnd(q->m_thread.m_threadId, NULL, NULL);
			sceKernelDeleteThread(q->m_thread.m_threadId);
		}
		sndxMemZero(&q->m_thread, sizeof(q->m_thread));
		if (q->m_notifySema >= 0) {
			sceKernelDeleteSema(q->m_notifySema);
			q->m_notifySema = -1;
		}
		q->m_notifyFlag = 0;
		if (q->m_mutexCreated != 0)
			sceKernelDeleteLwMutex(&q->m_mutex);
		q->m_mutexCreated = 0;
		sndxMemZero(&q->m_mutex, sizeof(q->m_mutex));
		for (j = 0; j < 3; j++) {
			if (q->m_prios[j].m_spaceSema >= 0) {
				sceKernelDeleteSema(q->m_prios[j].m_spaceSema);
				q->m_prios[j].m_spaceSema = -1;
			}
			q->m_prios[j].m_slotSema = 0;
		}
	}
	sndxMemZero(&g_sndxsQueues, 16);
	return 0;
}
