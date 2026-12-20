#include "sndx_system.h"

#include <kernel.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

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

typedef struct SndxsRequestQueue {
	uint8_t m_header[0x10];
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
