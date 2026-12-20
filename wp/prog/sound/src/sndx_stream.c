#include "sndx_system.h"
#include "sndx_helpers.h"

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

typedef void (*SndxStreamCloseFn)(void *userArg, void *fileHandle, int flagsA, int flagsB);

typedef struct SndxStreamHandlers {
	void *m_open;
	SndxStreamCloseFn m_close;
	void *m_read;
	void *m_userData;
} SndxStreamHandlers;

typedef struct SndxStreamListNode {
	struct SndxStreamListNode *m_next;
	struct SndxStreamListNode *m_prev;
} SndxStreamListNode;

typedef struct SndxStreamBuffer {
	int m_handle;                   /* 0x00 */
	int m_generation;               /* 0x04 */
	unsigned int m_index;           /* 0x08 */
	int m_state;                    /* 0x0C */
	SndxStreamListNode m_node;      /* 0x10 */
	uint8_t m_nodePad[0x1C - 0x18];
	unsigned int m_streamSlot;      /* 0x1C */
	void *m_memory;                 /* 0x20 */
	unsigned int m_totalSize;       /* 0x24 */
	unsigned int m_unitSize;        /* 0x28 */
	unsigned int m_unitCount;       /* 0x2C */
	unsigned int m_flags;           /* 0x30 */
	uint8_t m_runtime[0x10];        /* 0x34 */
} SndxStreamBuffer;

typedef struct SndxStreamBufferPool {
	uint8_t m_poolPad[0x08];
	SndxStreamBuffer *m_freeHead;   /* 0x08 */
} SndxStreamBufferPool;

typedef struct SndxStreamState {
	unsigned int m_lock;            /* 0x00 */
	SndxStreamListNode m_active;    /* 0x04 */
	uint8_t m_activeMeta[0x14 - 0x0C];
	SndxStreamBufferPool *m_pool;   /* 0x14 */
	uint8_t m_poolMeta[0x24 - 0x18];
	unsigned int m_handleBase;      /* 0x24 */
	uint8_t m_handleMeta[0x30 - 0x28];
	unsigned int m_handleShift;     /* 0x30 */
	unsigned int m_listLock;        /* 0x34 */
	uint8_t m_freeListMeta[0x44 - 0x38];
	SndxStreamListNode m_freeList;  /* 0x44 */
	uint8_t m_schedMeta[0x58 - 0x4C];
	int m_schedState;               /* 0x58 */
	uint8_t m_eventCreated;         /* 0x5C */
	uint8_t m_eventAlign[3];
	SceUID m_eventFlag;             /* 0x60 */
	int m_threadPriority;           /* 0x64 */
	int m_threadStackSize;          /* 0x68 */
	int m_threadAffinity;           /* 0x6C */
	SceUID m_threadId;              /* 0x70 */
	void *m_threadFunc;             /* 0x74 */
	void *m_threadArg;              /* 0x78 */
	uint8_t m_threadStop;           /* 0x7C */
	uint8_t m_threadAlign[0x88 - 0x7D];
	unsigned int m_stats[3];        /* 0x88 */
	unsigned int m_instLock;        /* 0x94 */
	unsigned int m_instMeta98;      /* 0x98 */
	SndxStreamListNode m_instActive;/* 0x9C */
	uint8_t m_instMetaA4[0xAC - 0xA4];
	SndxStreamBufferPool *m_instPool; /* 0xAC */
	uint8_t m_handlerMeta[0xC4 - 0xB0];
	SndxStreamHandlers m_handlers;  /* 0xC4 */
} SndxStreamState;

SndxStreamState *g_sndxStreamCtx = NULL;

extern void sndxMemZero(void *dst, unsigned int size);
extern int sndxLogOutput(int channel, int level, int err, const char *file, int line,
			 const char *fmt, va_list args);
extern int wpSndxLog(int channel, const char *func, const char *fmt, int lr, int result,
		     void *argsPtr);
unsigned int sndxStreamScheduleThread(SceSize args, void *argp);
int sndxStreamThreadNotify(void *argp);

static int sndxStreamLogLocal(int err, const char *file, int line, const char *fmt, ...)
{
	va_list args;

	va_start(args, fmt);
	if ((g_sndxApiFlags & 1u) != 0 || g_sndxLogErrState != 0)
		sndxLogOutput(0, 1, err, file, line, fmt, args);
	va_end(args);
	return err;
}

static void sndxStreamSpinLock(void)
{
	SndxStreamState *ctx = g_sndxStreamCtx;
	unsigned int tries = 0;
	unsigned int got;

	for (;;) {
		do {
			got = __ldrex(&ctx->m_lock);
		} while (got == 0 && __strex(1u, &ctx->m_lock) != 0);
		if (got == 0)
			break;
		if (tries > 0x80u)
			sceKernelDelayThread(1000);
		else if (tries > 0x40u)
			sceKernelDelayThread(500);
		else if (tries > 0x20u)
			sceKernelDelayThread(199);
		else if (tries > 0x10u)
			sceKernelDelayThread(100);
		++tries;
	}
}

static void sndxStreamSpinUnlock(void)
{
	SndxStreamState *ctx = g_sndxStreamCtx;
	unsigned int got;

	do {
		do {
			got = __ldrex(&ctx->m_lock);
		} while (got == 1u && __strex(0u, &ctx->m_lock) != 0);
	} while (got != 1u);
}

int sndxStreamEnsureReady(void)
{
	SndxStreamState *ctx = g_sndxStreamCtx;
	int prev;
	unsigned int cur;

	do {
		prev = (int)__ldrex((unsigned int *)&ctx->m_schedState);
	} while (prev == 0 &&
		 __strex((unsigned int)-3, (unsigned int *)&ctx->m_schedState) != 0);
	if (prev != 0) {
		if (prev > -3) {
			if (prev <= -2)
				return sndxStreamLogLocal(
					-6, "c:/projects/sndx_systems/source/sndx/sndx_stream.c",
					1025, "Stream schedular is already starting now\n");
			if (prev < 0)
				return 0;
		} else if (prev > -4) {
			return sndxStreamLogLocal(
				-6, "c:/projects/sndx_systems/source/sndx/sndx_stream.c", 1027,
				"Stream schedular is already shutting down now\n");
		}
		return -1;
	}

	ctx->m_threadStop = 1;
	sceKernelSetEventFlag(ctx->m_eventFlag, 1u);
	ctx = g_sndxStreamCtx;
	if (ctx->m_threadId >= 0) {
		ctx->m_threadStop = 1;
		sceKernelWaitThreadEnd(ctx->m_threadId, NULL, NULL);
		sceKernelDeleteThread(ctx->m_threadId);
	}
	sndxMemZero(&ctx->m_threadId, 16);
	ctx = g_sndxStreamCtx;
	if (ctx->m_eventCreated != 0) {
		sceKernelDeleteEventFlag(ctx->m_eventFlag);
		ctx->m_eventFlag = -1;
		ctx = g_sndxStreamCtx;
	}
	ctx->m_eventCreated = 0;
	do {
		cur = __ldrex((unsigned int *)&ctx->m_schedState);
	} while (cur == (unsigned int)-3 &&
		 __strex((unsigned int)-1, (unsigned int *)&ctx->m_schedState) != 0);
	return 0;
}

static void sndxStreamTeardownObjects(void)
{
	SndxStreamState *ctx = g_sndxStreamCtx;

	if (ctx->m_eventCreated != 0) {
		sceKernelDeleteEventFlag(ctx->m_eventFlag);
		ctx->m_eventFlag = -1;
		ctx = g_sndxStreamCtx;
	}
	ctx->m_eventCreated = 0;
	if (ctx->m_threadId >= 0) {
		ctx->m_threadStop = 1;
		sceKernelWaitThreadEnd(ctx->m_threadId, NULL, NULL);
		sceKernelDeleteThread(ctx->m_threadId);
	}
	sndxMemZero(&ctx->m_threadId, 16);
}

int sndxStreamStartThread(void)
{
	SndxStreamState *ctx;
	int prev;
	int ret;
	int affinity;
	void *argp;
	unsigned int cur;

	sndxStreamEnsureReady();
	ctx = g_sndxStreamCtx;
	do {
		prev = (int)__ldrex((unsigned int *)&ctx->m_schedState);
	} while (prev == -1 &&
		 __strex((unsigned int)-2, (unsigned int *)&ctx->m_schedState) != 0);
	if (prev != -1) {
		if (prev > -3) {
			if (prev <= -2)
				return sndxStreamLogLocal(
					-6, "c:/projects/sndx_systems/source/sndx/sndx_stream.c",
					952, "Stream schedular is already starting now\n");
		} else if (prev > -4) {
			return sndxStreamLogLocal(
				-6, "c:/projects/sndx_systems/source/sndx/sndx_stream.c", 954,
				"Stream schedular is shutting down now\n");
		}
		if (prev < 0)
			return -1;
		return sndxStreamLogLocal(
			-2, "c:/projects/sndx_systems/source/sndx/sndx_stream.c", 958,
			"Stream schedular is already started\n");
	}

	ctx->m_stats[0] = 0;
	ctx->m_stats[1] = 0;
	ctx->m_stats[2] = 0;
	ret = sceKernelCreateEventFlag("sndx_stream_schedular_notify", 0x1000u, 0, NULL);
	ctx->m_eventFlag = ret;
	if (ret < 0) {
		sndxStreamLogLocal(ret, "c:/projects/sndx_systems/source/sndx/sndx_stream.c", 976,
				   "Failed to create stream schedular event flag (%X)\n", ret);
		sndxStreamTeardownObjects();
		return ret;
	}
	ctx->m_eventCreated = 1;

	ctx = g_sndxStreamCtx;
	argp = &ctx->m_threadId;
	sndxMemZero(argp, 16);
	ctx->m_threadId = -1;
	ctx->m_threadFunc = (void *)sndxStreamThreadNotify;
	ctx->m_threadArg = NULL;
	ctx->m_threadStop = 0;
	affinity = 0;
	if ((ctx->m_threadAffinity & 1) != 0)
		affinity |= 0x10000;
	if ((ctx->m_threadAffinity & 2) != 0)
		affinity |= 0x20000;
	if ((ctx->m_threadAffinity & 4) != 0)
		affinity |= 0x40000;
	ret = sceKernelCreateThread("sndx_stream_schedule_thread",
				    (SceKernelThreadEntry)sndxStreamScheduleThread,
				    ctx->m_threadPriority, (SceSize)ctx->m_threadStackSize, 0u,
				    affinity, NULL);
	ctx->m_threadId = ret;
	if (ret < 0 || (ret = sceKernelStartThread(ctx->m_threadId, 4u, &argp)) < 0) {
		if (ctx->m_threadId >= 0)
			sceKernelDeleteThread(ctx->m_threadId);
		sndxStreamLogLocal(ret, "c:/projects/sndx_systems/source/sndx/sndx_stream.c", 989,
				   "Failed to create stream schedular thread (%X)\n", ret);
		sndxStreamTeardownObjects();
		return ret;
	}

	do {
		cur = __ldrex((unsigned int *)&ctx->m_schedState);
	} while (cur == (unsigned int)-2 &&
		 __strex(0u, (unsigned int *)&ctx->m_schedState) != 0);
	return 0;
}

int sndxStreamRegisterBufferInternal(unsigned int streamId, void *buffer, unsigned int size,
				     unsigned int count, unsigned int flags)
{
	unsigned int unitSize;
	SndxStreamState *ctx;
	SndxStreamBuffer *buf = NULL;
	SndxStreamListNode *node;
	unsigned int handle;

	if (streamId >= 0x40u || buffer == NULL || count == 0)
		return sndxStreamLogLocal(
			-7, "c:/projects/sndx_systems/source/sndx/sndx_stream.c", 553,
			"Invalid stream buffer parameter (%d,%p,%d,%d,%X)\n", streamId, buffer, size,
			count, flags);

	unitSize = (size / count + 15u) & ~15u;
	if (unitSize == 0)
		return sndxStreamLogLocal(
			-7, "c:/projects/sndx_systems/source/sndx/sndx_stream.c", 568,
			"Too small stream unit buffer size (%d=%d/%d)\n", 0, size, count);

	sndxStreamSpinLock();
	ctx = g_sndxStreamCtx;
	if (ctx->m_pool->m_freeHead != NULL) {
		buf = ctx->m_pool->m_freeHead;
		node = &buf->m_node;
		if (node->m_next != node) {
			node->m_next->m_prev = node->m_prev;
			node->m_prev->m_next = node->m_next;
			node->m_prev = node;
			node->m_next = node;
		}
	}
	sndxStreamSpinUnlock();

	if (buf == NULL)
		return sndxStreamLogLocal(
			-4, "c:/projects/sndx_systems/source/sndx/sndx_stream.c", 589,
			"Empty buffer pool\n");

	buf->m_streamSlot = streamId;
	buf->m_memory = buffer;
	buf->m_totalSize = size;
	buf->m_unitSize = unitSize;
	buf->m_unitCount = count;
	buf->m_flags = 0;
	sndxMemZero(buf->m_runtime, sizeof(buf->m_runtime));

	ctx = g_sndxStreamCtx;
	buf->m_generation += 1;
	buf->m_state = 0;
	handle = (buf->m_index + ctx->m_handleBase) |
		 (((unsigned int)buf->m_generation << ctx->m_handleShift) >> 1);
	buf->m_handle = (int)handle;

	sndxStreamSpinLock();
	ctx = g_sndxStreamCtx;
	node = &buf->m_node;
	if (node->m_next != node) {
		node->m_next->m_prev = node->m_prev;
		node->m_prev->m_next = node->m_next;
		node->m_prev = node;
		node->m_next = node;
	}
	node->m_next = ctx->m_active.m_next;
	node->m_prev = &ctx->m_active;
	ctx->m_active.m_next->m_prev = node;
	ctx->m_active.m_next = node;
	sndxStreamSpinUnlock();

	return (int)handle;
}

static int sndxEnterApi(void)
{
	int value;
	unsigned int cur;

	do {
		value = g_sndxApiCounter;
		if (value < 0)
			return -3;
		do {
			cur = __ldrex((unsigned int *)&g_sndxApiCounter);
		} while (cur == (unsigned int)value &&
			 __strex(value + 1, (unsigned int *)&g_sndxApiCounter) != 0);
	} while (cur != (unsigned int)value);
	return 0;
}

static int sndxLeaveApi(void)
{
	int value;
	unsigned int cur;

	do {
		value = g_sndxApiCounter;
		if (value < 0)
			return -3;
		do {
			cur = __ldrex((unsigned int *)&g_sndxApiCounter);
		} while (cur == (unsigned int)value &&
			 __strex(value - 1, (unsigned int *)&g_sndxApiCounter) != 0);
	} while (cur != (unsigned int)value);
	return 0;
}

int sceSndxStreamSetHandlers(const SndxStreamHandlers *handlers)
{
	const SndxStreamHandlers *args[1];
	int ret;

	args[0] = handlers;
	ret = sndxEnterApi();
	if (ret == 0) {
		if (args[0] == NULL) {
			ret = sndxStreamEnsureReady();
			if (ret >= 0) {
				sndxMemZero(&g_sndxStreamCtx->m_handlers,
					    sizeof(SndxStreamHandlers));
				ret = 0;
			}
		} else if (args[0]->m_read == NULL) {
			ret = -7;
		} else {
			ret = sndxStreamEnsureReady();
			if (ret >= 0) {
				if (g_sndxStreamCtx->m_handlers.m_userData == NULL)
					ret = sndxStreamStartThread();
				if (ret >= 0) {
					g_sndxStreamCtx->m_handlers = *args[0];
					ret = 0;
				}
			}
		}
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxStreamSetHandlers", "P",
			  (int)(uintptr_t)__builtin_return_address(0), ret, args);
	return ret;
}

int sceSndxStreamBufferRegister(unsigned int streamId, void *buffer, unsigned int size,
				unsigned int count, unsigned int flags)
{
	struct {
		unsigned int streamId;
		void *buffer;
		unsigned int size;
		unsigned int count;
		unsigned int flags;
	} args;
	int ret;

	args.streamId = streamId;
	args.buffer = buffer;
	args.size = size;
	args.count = count;
	args.flags = flags;
	ret = sndxEnterApi();
	if (ret == 0) {
		ret = sndxStreamRegisterBufferInternal(args.streamId, buffer, size, count, flags);
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxStreamBufferRegister", "U P S U X",
			  (int)(uintptr_t)__builtin_return_address(0), ret, &args);
	return ret;
}

int sndxStreamReleaseHandle(void *streamPtr)
{
	typedef struct SndxStreamHandleNode {
		struct SndxStreamHandleNode *m_next;
		struct SndxStreamHandleNode *m_prev;
		uint8_t m_nodeMeta[8];
		void *m_userArg;       /* 0x10 */
		void *m_resource;      /* 0x14 */
		uint8_t m_stateByte;   /* 0x18 */
		uint8_t m_closing;     /* 0x19 */
		uint8_t m_streamMeta[0x38 - 0x1A];
		uint8_t *m_bufs;       /* 0x38 */
		uint8_t m_bufCount;    /* 0x3C */
		uint8_t m_bufMeta[0x50 - 0x3D];
		uint32_t m_readPos;    /* 0x50 */
		uint32_t m_writePos;   /* 0x54 */
		uint8_t m_ioMeta[0x78 - 0x58];
		int m_busy;            /* 0x78 */
		void *m_fileHandle;    /* 0x7C */
		uint32_t m_flags;      /* 0x80 */
	} SndxStreamHandleNode;

	extern int sndxStreamPoll(void *stream);
	extern int sndxStreamFreeBuf(void *buf);

	SndxStreamHandleNode *stream = (SndxStreamHandleNode *)streamPtr;
	SndxStreamState *ctx = g_sndxStreamCtx;
	const SndxStreamHandlers *handlers;

	if (stream == NULL)
		return -7;

	handlers = (ctx->m_handlers.m_userData != NULL) ? &ctx->m_handlers : NULL;
	stream->m_closing = 1;
	while (1) {
		sndxStreamPoll(stream);
		if (stream->m_fileHandle == NULL || stream->m_busy == 0 ||
		    sndxStreamPoll(stream) < 0)
			break;
		sceKernelDelayThread(1000);
	}
	if (stream->m_fileHandle != NULL && handlers != NULL && handlers->m_close != NULL)
		handlers->m_close(stream->m_userArg, stream->m_fileHandle,
				  (int)stream->m_flags, (int)stream->m_flags);
	if (stream->m_resource != NULL) {
		sndxResourceRelease(stream->m_resource);
		stream->m_resource = NULL;
	}
	{
		unsigned int i;
		for (i = 0; i < stream->m_bufCount; i++)
			sndxStreamFreeBuf(stream->m_bufs + i * 16);
		stream->m_bufCount = 0;
		stream->m_writePos = 0;
		stream->m_readPos = 0;
	}
	{
		SndxStreamListNode *node = (SndxStreamListNode *)stream;
		SndxStreamListNode *freeHead = &ctx->m_freeList;
		sndxSpinLockU32(&ctx->m_listLock);
		if (node->m_next != node) {
			node->m_next->m_prev = node->m_prev;
			node->m_prev->m_next = node->m_next;
		}
		node->m_next = freeHead->m_next;
		node->m_prev = freeHead;
		freeHead->m_next->m_prev = node;
		freeHead->m_next = node;
		sndxSpinUnlockU32(&ctx->m_listLock);
	}
	return 0;
}

typedef struct SndxStreamInitState {
	unsigned int m_bufLock;         /* 0x00 */
	SndxStreamListNode m_bufUsed;   /* 0x04 */
	uint32_t m_bufUsedCount;        /* 0x0C */
	SndxStreamListNode m_bufFree;   /* 0x10 */
	uint32_t m_bufFreeCount;        /* 0x18 */
	void *m_bufArray;               /* 0x1C */
	uint32_t m_bufCount;            /* 0x20 */
	uint32_t m_bufHandleBase;       /* 0x24 */
	uint32_t m_bufHandleEnd;        /* 0x28 */
	uint32_t m_bufHandleMask;       /* 0x2C */
	uint32_t m_bufHandleShift;      /* 0x30 */
	unsigned int m_listLock;        /* 0x34 */
	SndxStreamListNode m_active;    /* 0x38 */
	uint32_t m_activeCount;         /* 0x40 */
	SndxStreamListNode m_freeList;  /* 0x44 */
	uint32_t m_freeCount;           /* 0x4C */
	void *m_streamArray;            /* 0x50 */
	uint32_t m_streamCount;         /* 0x54 */
	int m_schedState;               /* 0x58 */
	uint8_t m_eventCreated;         /* 0x5C */
	uint8_t m_eventAlign[3];
	SceUID m_eventFlag;             /* 0x60 */
	int m_threadPriority;           /* 0x64 */
	int m_threadStackSize;          /* 0x68 */
	uint32_t m_threadAffinity;      /* 0x6C */
	uint8_t m_threadBlock[0x10];    /* 0x70 */
	void *m_jobArray;               /* 0x80 */
	uint32_t m_jobCount;            /* 0x84 */
	uint32_t m_jobWrite;            /* 0x88 */
	uint32_t m_jobRead;             /* 0x8C */
	uint32_t m_jobUsed;             /* 0x90 */
	unsigned int m_taskLock;        /* 0x94 */
	void *m_taskArray;              /* 0x98 */
	SndxStreamListNode m_taskUsed;  /* 0x9C */
	uint32_t m_taskUsedCount;       /* 0xA4 */
	SndxStreamListNode m_taskFree;  /* 0xA8 */
	uint32_t m_taskFreeCount;       /* 0xB0 */
	uint32_t m_taskCount;           /* 0xB4 */
	uint32_t m_numBlocks;           /* 0xB8 */
	uint32_t m_numRegions;          /* 0xBC */
	uint32_t m_numSections;         /* 0xC0 */
	uint32_t m_handlerWords[4];     /* 0xC4 */
} SndxStreamInitState;

typedef struct SndxStreamInitHandlePool {
	uint32_t m_indexBits;
	uint32_t m_nextBase;
} SndxStreamInitHandlePool;

typedef struct SndxStreamBufferEntry {
	int m_handle;                   /* 0x00 */
	uint32_t m_generation;          /* 0x04 */
	uint32_t m_index;               /* 0x08 */
	uint32_t m_state;               /* 0x0C */
	SndxStreamListNode m_node;      /* 0x10 */
	struct SndxStreamBufferEntry *m_self; /* 0x18 */
	uint8_t m_body[0x44 - 0x1C];
} SndxStreamBufferEntry;

typedef struct SndxStreamTaskEntry {
	SndxStreamListNode m_node;      /* 0x00 */
	struct SndxStreamTaskEntry *m_self; /* 0x08 */
	uint8_t m_body[0x1C - 0x0C];
} SndxStreamTaskEntry;

typedef struct SndxStreamEntry {
	SndxStreamListNode m_node;      /* 0x00 */
	struct SndxStreamEntry *m_self; /* 0x08 */
	uint32_t m_entryMeta[11];       /* 0x0C..0x38 */
	void *m_blocks;                 /* 0x38 */
	uint32_t m_blockMeta[7];        /* 0x3C..0x58 */
	void *m_sections;               /* 0x58 */
	uint32_t m_sectionMeta[2];      /* 0x5C..0x64 */
	void *m_regions;                /* 0x64 */
	uint8_t m_tail[0x88 - 0x68];
} SndxStreamEntry;

extern int sndxSnprintf(char *dst, unsigned int size, const char *fmt, ...);

static void sndxStreamLinkInit(SndxStreamListNode *node)
{
	node->m_next = node;
	node->m_prev = node;
}

static void sndxStreamLinkPush(SndxStreamListNode *head, SndxStreamListNode *node)
{
	SndxStreamListNode *oldNext = head->m_next;
	node->m_next = oldNext;
	node->m_prev = head;
	oldNext->m_prev = node;
	head->m_next = node;
}

static int sndxStreamClampCount(int val, int maxVal)
{
	if (val == 0)
		return 1;
	return (val > maxVal) ? maxVal : val;
}

/* 0x81099454 */
int sndxStreamSubsystemInit(SndxArena *arena, const SndxParamList *params,
			    SndxStreamInitHandlePool *handlePool)
{
	int numBuffers = 0;
	int numStreams = 0;
	int numBlocks = 0;
	int numRegions = 0;
	int numSections = 0;
	int numJobs = 0;
	int numTasks = 0;
	SndxStreamInitState *ctx;
	uint8_t *bufMem;
	void *jobMem;
	SndxStreamTaskEntry *taskMem;
	SndxStreamEntry *streamMem;
	uint8_t *blockMem;
	uint8_t *regionMem;
	uint8_t *sectionMem;

	sndxParamGetInt(params, "numBuffers", 32, &numBuffers);
	numBuffers = sndxStreamClampCount(numBuffers, 1024);
	sndxParamGetInt(params, "numStreams", 96, &numStreams);
	numStreams = sndxStreamClampCount(numStreams, 1024);
	sndxParamGetInt(params, "numStreamBlocks", 16, &numBlocks);
	numBlocks = sndxStreamClampCount(numBlocks, 127);
	sndxParamGetInt(params, "numStreamRegions", 8, &numRegions);
	numRegions = sndxStreamClampCount(numRegions, 127);
	sndxParamGetInt(params, "numStreamSections", numRegions, &numSections);
	numSections = sndxStreamClampCount(numSections, 127);
	sndxParamGetInt(params, "numStreamJobs", numRegions, &numJobs);
	numSections = sndxStreamClampCount(numSections, 127);
	sndxParamGetInt(params, "numStreamTasks", numRegions, &numTasks);
	numSections = sndxStreamClampCount(numSections, 127);

	ctx = (SndxStreamInitState *)sndxArenaAlloc(arena, 212u, 1);
	if (ctx != NULL)
		g_sndxStreamCtx = (SndxStreamState *)ctx;

	bufMem = (uint8_t *)sndxArenaAlloc(arena, (unsigned int)numBuffers * 68u, 1);
	if (bufMem != NULL) {
		SndxStreamInitState *st = (SndxStreamInitState *)g_sndxStreamCtx;
		int i;

		st->m_bufLock = 0;
		sndxStreamLinkInit(&st->m_bufUsed);
		st->m_bufUsedCount = 0;
		sndxStreamLinkInit(&st->m_bufFree);
		st->m_bufFreeCount = 0;
		st->m_bufHandleBase = handlePool->m_nextBase;
		st->m_bufHandleEnd = handlePool->m_nextBase + (unsigned int)numBuffers;
		st->m_bufHandleMask = (1u << handlePool->m_indexBits) - 1u;
		st->m_bufHandleShift = handlePool->m_indexBits + 1u;
		for (i = 0; i < numBuffers; i++) {
			SndxStreamBufferEntry *b = (SndxStreamBufferEntry *)(bufMem + i * 68);
			b->m_handle = -1;
			b->m_generation = 0;
			b->m_index = (unsigned int)i;
			b->m_state = 0x80000000u;
			b->m_self = b;
			sndxStreamLinkInit(&b->m_node);
			sndxStreamLinkPush(&st->m_bufFree, &b->m_node);
		}
		st->m_bufArray = bufMem;
		st->m_bufCount = (uint32_t)numBuffers;
	}
	handlePool->m_nextBase += (unsigned int)numBuffers;

	jobMem = sndxArenaAlloc(arena, (unsigned int)numJobs * 24u, 1);
	taskMem = (SndxStreamTaskEntry *)sndxArenaAlloc(arena, (unsigned int)numTasks * 28u, 1);
	if (jobMem != NULL && taskMem != NULL) {
		SndxStreamInitState *st = (SndxStreamInitState *)g_sndxStreamCtx;
		char keyBuf[256];
		char defFlags[4];
		char flags[4];
		int defPrio = 0;
		int defStack = 0;
		uint32_t affinity = 0;
		int i;

		st->m_schedState = -1;
		sndxParamGetIntRequired(params, "priority", 128, &defPrio);
		sndxSnprintf(keyBuf, sizeof(keyBuf), "%sPriority", "audioOut");
		sndxParamGetIntRequired(params, keyBuf, defPrio, &st->m_threadPriority);
		sndxParamGetIntRequired(params, "stackSize", 0x10000, &defStack);
		sndxSnprintf(keyBuf, sizeof(keyBuf), "%sStackSize", "audioOut");
		sndxParamGetIntRequired(params, keyBuf, defStack, &st->m_threadStackSize);
		sndxParamGetString(params, "cpuEnableFlags", "111", defFlags, 4);
		sndxSnprintf(keyBuf, sizeof(keyBuf), "%sCpuEnableFlags", "audioOut");
		sndxParamGetString(params, keyBuf, defFlags, flags, 4);

		for (i = 0; i < 3 && flags[i] != '\0'; i++) {
			if (flags[i] != '0')
				affinity |= (1u << i);
		}
		while (i < 3) {
			affinity |= (1u << i);
			i++;
		}
		st->m_threadAffinity = affinity;
		st->m_jobArray = jobMem;
		st->m_jobCount = (uint32_t)numJobs;
		st->m_taskLock = 0;
		sndxStreamLinkInit(&st->m_taskUsed);
		st->m_taskUsedCount = 0;
		sndxStreamLinkInit(&st->m_taskFree);
		st->m_taskFreeCount = 0;
		for (i = 0; i < numTasks; i++) {
			SndxStreamTaskEntry *t = &taskMem[i];
			t->m_self = t;
			sndxStreamLinkInit(&t->m_node);
			sndxStreamLinkPush(&st->m_taskFree, &t->m_node);
		}
		st->m_taskArray = taskMem;
		st->m_taskCount = (uint32_t)numTasks;
	}

	streamMem =
		(SndxStreamEntry *)sndxArenaAlloc(arena, (unsigned int)numStreams * 136u, 1);
	blockMem = (uint8_t *)sndxArenaAlloc(arena,
					     (unsigned int)(numStreams * numBlocks) * 16u, 1);
	regionMem = (uint8_t *)sndxArenaAlloc(arena,
					      (unsigned int)(numStreams * numRegions) * 40u, 1);
	sectionMem = (uint8_t *)sndxArenaAlloc(arena,
					       (unsigned int)(numStreams * numSections) * 16u, 1);
	if (streamMem != NULL) {
		SndxStreamInitState *st = (SndxStreamInitState *)g_sndxStreamCtx;
		int i;

		st->m_listLock = 0;
		sndxStreamLinkInit(&st->m_active);
		st->m_activeCount = 0;
		sndxStreamLinkInit(&st->m_freeList);
		st->m_freeCount = 0;
		for (i = 0; i < numStreams; i++) {
			SndxStreamEntry *e = &streamMem[i];
			e->m_self = e;
			sndxStreamLinkInit(&e->m_node);
			sndxStreamLinkPush(&st->m_freeList, &e->m_node);
			e->m_blocks = blockMem + (i * numBlocks) * 16;
			e->m_regions = regionMem + (i * numRegions) * 40;
			e->m_sections = sectionMem + (i * numSections) * 16;
		}
		st->m_streamArray = streamMem;
		st->m_streamCount = (uint32_t)numStreams;
		st->m_numBlocks = (uint32_t)numBlocks;
		st->m_numRegions = (uint32_t)numRegions;
		st->m_numSections = (uint32_t)numSections;
	}
	return 0;
}

int sndxStreamSubsystemTerm(void)
{
	if (g_sndxStreamCtx != NULL) {
		sndxStreamEnsureReady();
		sndxMemZero(g_sndxStreamCtx, 4);
		g_sndxStreamCtx = NULL;
	}
	return 0;
}

typedef struct SndxStreamPollNode {
	unsigned int m_head[3];
	unsigned int m_lock;
} SndxStreamPollNode;

typedef struct SndxStreamBufPoolMeta {
	unsigned int m_words[11];
	unsigned int m_capacity;    /* 0x2C */
	unsigned int m_usedCount;   /* 0x30 */
	unsigned int m_usedBits[4]; /* 0x34 */
} SndxStreamBufPoolMeta;

typedef struct SndxStreamBufRef {
	SndxStreamBufPoolMeta *m_pool; /* 0x00 */
	unsigned int m_slotIndex;      /* 0x04 */
	unsigned int m_dataPtr;        /* 0x08 */
	unsigned int m_dataSize;       /* 0x0C */
} SndxStreamBufRef;

typedef struct SndxStreamSegment {
	uint32_t m_curOffset;           /* 0x00 */
	uint32_t m_curSize;             /* 0x04 */
	uint32_t m_offset;              /* 0x08 */
	uint32_t m_size;                /* 0x0C */
} SndxStreamSegment;

typedef struct SndxStreamHandle {
	SndxStreamListNode m_node;      /* 0x00 */
	uint32_t m_handleMeta;          /* 0x08 */
	int m_lastErr;                  /* 0x0C */
	int m_resHandle;                /* 0x10 */
	void *m_resource;               /* 0x14 */
	uint8_t m_stateA;               /* 0x18 */
	uint8_t m_stateB;               /* 0x19 */
	uint8_t m_stateC;               /* 0x1A */
	uint8_t m_statePad;             /* 0x1B */
	uint32_t m_flags;               /* 0x1C */
	uint32_t m_align;               /* 0x20 */
	uint32_t m_unitSize;            /* 0x24 */
	uint64_t m_offset;              /* 0x28 */
	uint32_t m_curPos;              /* 0x30 */
	uint32_t m_endPos;              /* 0x34 */
	SndxStreamSegment *m_segs;      /* 0x38 */
	uint8_t m_segCount;             /* 0x3C */
	uint8_t m_segIdx;               /* 0x3D */
	uint8_t m_segFlag;              /* 0x3E */
	uint8_t m_segPad;               /* 0x3F */
	uint32_t m_segWords[4];         /* 0x40 */
	uint32_t m_halfTotal;           /* 0x50 */
	uint32_t m_totalSize;           /* 0x54 */
	uint32_t m_extraWords[12];      /* 0x58..0x88 */
} SndxStreamHandle;

typedef struct SndxStreamRegion {
	uint8_t m_flags;                /* 0x00 */
	uint8_t m_reserved[3];          /* 0x01 */
	uint32_t m_size;                /* 0x04 */
	uint32_t m_paramA;              /* 0x08 */
	uint32_t m_paramB;              /* 0x0C */
} SndxStreamRegion;

typedef struct SndxStreamSection {
	uint8_t m_kind;                 /* 0x00 */
	uint8_t m_loopCount;            /* 0x01 */
	uint8_t m_reserved[6];          /* 0x02 */
	const char *m_path;             /* 0x08 */
	uint32_t m_meta;                /* 0x0C */
	uint64_t m_offset;              /* 0x10 */
	uint32_t m_size;                /* 0x18 */
	uint32_t m_paramA;              /* 0x1C */
	uint32_t m_paramB;              /* 0x20 */
	uint32_t m_tail;                /* 0x24 */
} SndxStreamSection;

typedef struct SndxStreamAdvObject {
	SndxStreamListNode m_node;      /* 0x00 */
	uint32_t m_handleMeta;          /* 0x08 */
	int m_lastResult;               /* 0x0C */
	int m_resHandle;                /* 0x10 */
	void *m_resource;               /* 0x14 */
	uint8_t m_started;              /* 0x18 */
	uint8_t m_paused;               /* 0x19 */
	uint8_t m_closing;              /* 0x1A */
	uint8_t m_statePad;             /* 0x1B */
	int m_error;                    /* 0x1C */
	uint32_t m_align;               /* 0x20 */
	uint32_t m_unitSize;            /* 0x24 */
	uint64_t m_baseOffset;          /* 0x28 */
	void *m_preloadPtr;             /* 0x30 */
	uint32_t m_preloadSize;         /* 0x34 */
	SndxStreamSegment *m_blocks;    /* 0x38 */
	uint8_t m_blockCount;           /* 0x3C */
	uint8_t m_blockWriteIdx;        /* 0x3D */
	uint8_t m_blockPad[2];          /* 0x3E */
	uint32_t m_blockWriteOff;       /* 0x40 */
	uint32_t m_blockReadMeta;       /* 0x44 */
	uint32_t m_filledBytes;         /* 0x48 */
	uint32_t m_totalWritten;        /* 0x4C */
	uint32_t m_halfTotal;           /* 0x50 */
	uint32_t m_totalSize;           /* 0x54 */
	SndxStreamRegion *m_regions;    /* 0x58 */
	uint8_t m_regionCount;          /* 0x5C */
	uint8_t m_regionReadIdx;        /* 0x5D */
	uint8_t m_regionWriteIdx;       /* 0x5E */
	uint8_t m_regionPad;            /* 0x5F */
	uint32_t m_regionMeta;          /* 0x60 */
	SndxStreamSection *m_sections;  /* 0x64 */
	uint8_t m_sectionCount;         /* 0x68 */
	uint8_t m_sectionLoopIdx;       /* 0x69 */
	uint8_t m_sectionPad;           /* 0x6A */
	uint8_t m_sectionReadIdx;       /* 0x6B */
	uint32_t m_sectionAlign;        /* 0x6C */
	uint64_t m_sectionPos;          /* 0x70 */
	int m_ioState;                  /* 0x78 */
	const char *m_curPath;          /* 0x7C */
	int m_fileHandle;               /* 0x80 */
	uint32_t m_pendingBytes;        /* 0x84 */
} SndxStreamAdvObject;

typedef struct SndxStreamIoOps {
	int (*m_open)(int resHandle, const char *path, int *outHandle);
	int (*m_close)(int resHandle, const char *path, int fileHandle);
	int (*m_read)(int resHandle, const char *path, int fileHandle);
	int (*m_poll)(int resHandle, const char *path, int fileHandle);
	int m_registered;
} SndxStreamIoOps;

typedef struct SndxStreamAdvCtx {
	uint8_t m_head[0x58];
	uint32_t m_activeTasks;         /* 0x58 */
	uint8_t m_mid[0x94 - 0x5C];
	unsigned int m_taskLock;        /* 0x94 */
	uint8_t m_taskMeta[0xA8 - 0x98];
	SndxStreamListNode m_taskFree;  /* 0xA8 */
	uint8_t m_tail[0xBC - 0xB0];
	uint32_t m_maxSections;         /* 0xBC */
	uint32_t m_maxRegions;          /* 0xC0 */
	SndxStreamIoOps m_ioOps;        /* 0xC4 */
} SndxStreamAdvCtx;

static const SndxStreamIoOps s_sndxNullIoOps = { NULL, NULL, NULL, NULL, 0 };

extern int sndxStrCmp(const char *a, const char *b);
extern void sndxMemMove(void *dst, const void *src, unsigned int size);

/* 0x8109a3c2 */
__attribute__((noinline)) unsigned int sndxStreamConsumeRing(SndxStreamAdvObject *stream,
							     unsigned int size)
{
	unsigned int filled;
	unsigned int avail;
	unsigned int written;
	unsigned int pos;

	if (size == 0)
		return 0;
	filled = stream->m_filledBytes;
	avail = stream->m_totalSize - filled;
	stream->m_started = 1;
	written = stream->m_totalWritten;
	if (avail > size)
		avail = size;
	pos = 0;
	while (pos < avail) {
		SndxStreamSegment *seg = &stream->m_blocks[stream->m_blockWriteIdx];
		unsigned int curOff = stream->m_blockWriteOff;
		unsigned int chunk = seg->m_size - curOff;
		if (chunk > avail - pos)
			chunk = avail - pos;
		stream->m_blockWriteOff = curOff + chunk;
		if (seg->m_size <= curOff + chunk) {
			stream->m_blockWriteIdx = (uint8_t)(((int)stream->m_blockWriteIdx + 1) %
							    (int)stream->m_blockCount);
			stream->m_blockWriteOff = 0;
		}
		pos += chunk;
	}
	stream->m_totalWritten = written + avail;
	stream->m_filledBytes = filled + avail;
	return avail;
}

/* 0x8109a446 */
__attribute__((noinline)) int sndxStreamPushRegion(SndxStreamAdvObject *stream, uint32_t size,
						   uint32_t paramA, uint32_t paramB)
{
	SndxStreamAdvCtx *ctx = (SndxStreamAdvCtx *)g_sndxStreamCtx;
	unsigned int count = stream->m_regionCount;
	unsigned int maxRegions = ctx->m_maxRegions;

	if (count != 0) {
		unsigned int prevIdx =
			((unsigned int)stream->m_regionWriteIdx + maxRegions - 1u) % maxRegions;
		SndxStreamRegion *prev = &stream->m_regions[prevIdx];
		if (prev->m_size == size && prev->m_paramA == paramA && prev->m_paramB == paramB) {
			prev->m_flags++;
			return 0;
		}
	}
	if (maxRegions <= count)
		return -4;
	{
		unsigned int idx = stream->m_regionWriteIdx;
		SndxStreamRegion *reg = &stream->m_regions[idx];
		reg->m_flags = 1;
		reg->m_size = size;
		reg->m_paramA = paramA;
		reg->m_paramB = paramB;
		stream->m_regionWriteIdx = (uint8_t)((idx + 1u) % maxRegions);
		stream->m_regionCount = (uint8_t)(count + 1u);
	}
	return 0;
}

/* 0x8109a4f2 */
__attribute__((noinline)) unsigned int sndxStreamWriteRing(SndxStreamAdvObject *stream,
							   const uint8_t *src, unsigned int size)
{
	unsigned int written = 0;

	while (written < size) {
		SndxStreamSegment *seg = &stream->m_blocks[stream->m_blockWriteIdx];
		unsigned int space = stream->m_totalSize - stream->m_filledBytes;
		unsigned int segSpace = seg->m_size - stream->m_blockWriteOff;
		unsigned int unit = stream->m_unitSize;
		unsigned int maxChunk;
		unsigned int chunk;

		if (segSpace < space)
			space = segSpace;
		maxChunk = (space / unit) * unit;
		chunk = size - written;
		if (chunk > maxChunk)
			chunk = maxChunk;
		if (chunk == 0)
			break;
		sndxMemMove((uint8_t *)(uintptr_t)seg->m_offset + stream->m_blockWriteOff,
			    src + written, chunk);
		sndxStreamConsumeRing(stream, chunk);
		written += chunk;
	}
	return written;
}

static int sndxStreamHandleError(SndxStreamAdvObject *stream, int err)
{
	if (err == -67)
		return 0;
	stream->m_error = err;
	stream->m_ioState = 0;
	if (err == -64)
		return sndxStreamLogLocal(-64, "c:/projects/sndx_systems/source/sndx/sndx_stream.c",
					  1998, "Unregistered stream handlers\n");
	if (err == -66)
		return sndxStreamLogLocal(-66, "c:/projects/sndx_systems/source/sndx/sndx_stream.c",
					  2000, "Stream file not found (%s)\n",
					  (stream->m_curPath != NULL) ? stream->m_curPath : "");
	return sndxStreamLogLocal(err, "c:/projects/sndx_systems/source/sndx/sndx_stream.c",
				  2003, "Failed to stream process (%X)\n", err);
}

/* 0x8109a56c */
int sndxStreamAdvance(void *streamPtr)
{
	SndxStreamAdvObject *stream = (SndxStreamAdvObject *)streamPtr;
	SndxStreamAdvCtx *ctx = (SndxStreamAdvCtx *)g_sndxStreamCtx;
	const SndxStreamIoOps *ops;
	int err;

	if (stream->m_error < 0)
		return stream->m_error;

	ops = (ctx->m_ioOps.m_registered != 0) ? &ctx->m_ioOps : &s_sndxNullIoOps;
	while (stream->m_sectionCount != 0) {
		unsigned int secIdx = stream->m_sectionReadIdx;
		SndxStreamSection *sec = &stream->m_sections[secIdx];
		uint64_t pos = stream->m_sectionPos;

		if (sec->m_size <= pos) {
			stream->m_sectionPos = 0;
			if (sec->m_loopCount != 0) {
				stream->m_sectionLoopIdx++;
				if (sec->m_loopCount <= stream->m_sectionLoopIdx) {
					stream->m_sectionReadIdx =
						(uint8_t)((secIdx + 1u) % ctx->m_maxSections);
					stream->m_sectionCount--;
				}
			}
			continue;
		}

		if (stream->m_ioState != 0) {
			if (ops->m_poll != NULL) {
				err = ops->m_poll(stream->m_resHandle, stream->m_curPath,
						  stream->m_fileHandle);
				if (err < 0)
					return sndxStreamHandleError(stream, err);
				if (err == 1)
					return 0;
			}
			if (stream->m_ioState == 3) {
				sndxStreamConsumeRing(stream, stream->m_pendingBytes);
				stream->m_sectionPos += stream->m_pendingBytes;
				stream->m_pendingBytes = 0;
			}
			stream->m_ioState = 0;
			continue;
		}

		if (stream->m_paused != 0)
			return 0;
		if (stream->m_halfTotal < stream->m_filledBytes)
			return 0;

		if (sec->m_kind == 0) {
			SndxStreamSegment *seg = &stream->m_blocks[stream->m_blockWriteIdx];
			unsigned int space = stream->m_totalSize - stream->m_filledBytes;
			unsigned int segSpace = seg->m_size - stream->m_blockWriteOff;
			unsigned int maxChunk;
			unsigned int remain;
			const uint8_t *src;

			if (segSpace < space)
				space = segSpace;
			maxChunk = (space / stream->m_unitSize) * stream->m_unitSize;
			remain = sec->m_size - (unsigned int)pos;
			if (remain > maxChunk)
				remain = maxChunk;
			if (remain == 0)
				return 0;
			if (pos == 0)
				sndxStreamPushRegion(stream, sec->m_size, sec->m_paramA,
						     sec->m_paramB);
			src = (const uint8_t *)(uintptr_t)(seg->m_offset + stream->m_blockWriteOff);
			sndxStreamWriteRing(stream, src, remain);
			stream->m_sectionPos += remain;
			continue;
		}

		if (sec->m_kind > 1u)
			continue;

		if (stream->m_curPath != NULL &&
		    (stream->m_curPath == sec->m_path ||
		     sndxStrCmp(stream->m_curPath, sec->m_path) == 0)) {
			SndxStreamSegment *seg = &stream->m_blocks[stream->m_blockWriteIdx];
			unsigned int space = stream->m_totalSize - stream->m_filledBytes;
			unsigned int segSpace = seg->m_size - stream->m_blockWriteOff;
			unsigned int maxChunk;
			unsigned int remain;

			if (pos == 0 && stream->m_preloadPtr != NULL &&
			    stream->m_preloadSize != 0 &&
			    stream->m_baseOffset == sec->m_offset) {
				unsigned int copyLen =
					(segSpace < space) ? segSpace : space;
				unsigned int aligned =
					(copyLen / stream->m_unitSize) * stream->m_unitSize;
				if (aligned > sec->m_size)
					aligned = sec->m_size;
				if (aligned > stream->m_preloadSize)
					aligned = stream->m_preloadSize;
				sndxMemMove((uint8_t *)(uintptr_t)(seg->m_offset +
								   stream->m_blockWriteOff),
					    stream->m_preloadPtr, aligned);
				sndxStreamConsumeRing(stream, aligned);
				stream->m_sectionPos += aligned;
				sndxStreamPushRegion(stream, sec->m_size, sec->m_paramA,
						     sec->m_paramB);
				pos = stream->m_sectionPos;
				space = stream->m_totalSize - stream->m_filledBytes;
				seg = &stream->m_blocks[stream->m_blockWriteIdx];
				segSpace = seg->m_size - stream->m_blockWriteOff;
			}

			if (segSpace < space)
				space = segSpace;
			maxChunk = (space / stream->m_unitSize) * stream->m_unitSize;
			remain = sec->m_size - (unsigned int)pos;
			if (remain > maxChunk)
				remain = maxChunk;
			if (remain == 0)
				return 0;
			if (ops->m_read == NULL)
				return sndxStreamHandleError(stream, -64);
			err = ops->m_read(stream->m_resHandle, stream->m_curPath,
					  stream->m_fileHandle);
			if (err < 0)
				return sndxStreamHandleError(stream, err);
			stream->m_pendingBytes = remain;
			stream->m_ioState = 3;
			if (pos == 0)
				sndxStreamPushRegion(stream, sec->m_size, sec->m_paramA,
						     sec->m_paramB);
			continue;
		}

		if (stream->m_curPath != NULL && ops->m_close != NULL) {
			err = ops->m_close(stream->m_resHandle, stream->m_curPath,
					   stream->m_fileHandle);
			if (err < 0)
				return sndxStreamHandleError(stream, err);
			stream->m_curPath = NULL;
			stream->m_fileHandle = 0;
			stream->m_ioState = 2;
		} else {
			if (ops->m_open != NULL) {
				err = ops->m_open(stream->m_resHandle, sec->m_path,
						  &stream->m_fileHandle);
				if (err < 0)
					return sndxStreamHandleError(stream, err);
			}
			stream->m_curPath = sec->m_path;
			stream->m_ioState = 1;
		}
	}
	return 0;
}

/* 0x8109bdd8 */
int sndxStreamNotifyComplete(SndxStreamHandle *stream)
{
	SndxStreamAdvCtx *ctx = (SndxStreamAdvCtx *)g_sndxStreamCtx;
	SndxStreamListNode *node = &stream->m_node;
	SndxStreamListNode *freeHead;
	int oldVal;
	unsigned int got;

	if (stream->m_resHandle != 0)
		sndxResourceRelease((void *)(uintptr_t)stream->m_resHandle);

	sndxSpinLockU32(&ctx->m_taskLock);
	if (node->m_next != node) {
		node->m_next->m_prev = node->m_prev;
		node->m_prev->m_next = node->m_next;
		node->m_prev = node;
		node->m_next = node;
	}
	freeHead = &ctx->m_taskFree;
	node->m_next = freeHead->m_next;
	node->m_prev = freeHead;
	freeHead->m_next->m_prev = node;
	freeHead->m_next = node;
	sndxSpinUnlockU32(&ctx->m_taskLock);

	do {
		oldVal = (int)ctx->m_activeTasks;
		do {
			got = __ldrex(&ctx->m_activeTasks);
		} while (got == (unsigned int)oldVal &&
			 __strex((unsigned int)(oldVal - 1), &ctx->m_activeTasks) != 0);
	} while (got != (unsigned int)oldVal);
	return 0;
}



/* 0x8109a9da */
int sndxStreamPoll(void *streamPtr)
{
	SndxStreamPollNode *stream = (SndxStreamPollNode *)streamPtr;
	int ret;

	if (stream == NULL)
		return -7;
	sndxSpinLockU32(&stream->m_lock);
	ret = sndxStreamAdvance(stream);
	sndxSpinUnlockU32(&stream->m_lock);
	return ret;
}

typedef struct SndxStreamSchedEntry {
	SndxStreamHandle *m_stream;     /* 0x00 */
	int m_cmd;                      /* 0x04 */
	uint64_t m_offset;              /* 0x08 */
	uint32_t m_size;                /* 0x10 */
	uint32_t m_arg;                 /* 0x14 */
} SndxStreamSchedEntry;

typedef struct SndxStreamSchedCtx {
	uint8_t m_hdr[0x5C];
	uint8_t m_eventCreated;         /* 0x5C */
	uint8_t m_eventPad[3];
	SceUID m_eventFlag;             /* 0x60 */
	uint8_t m_threadMeta[0x80 - 0x64];
	SndxStreamSchedEntry *m_queue;  /* 0x80 */
	unsigned int m_queueCap;        /* 0x84 */
	uint32_t m_queueWrite;          /* 0x88 */
	unsigned int m_queueRead;       /* 0x8C */
	int m_queueCount;               /* 0x90 */
	uint8_t m_cbMeta[0xC4 - 0x94];
	int (*m_open)(int resHandle, void *resPtr, uint32_t *outArg); /* 0xC4 */
	void (*m_close)(int resHandle, void *resPtr, uint32_t arg);   /* 0xC8 */
	int (*m_read)(int resHandle, void *resPtr, uint32_t arg,
		      uint64_t offset, uint32_t size, uint32_t extra);/* 0xCC */
} SndxStreamSchedCtx;

typedef struct SndxStreamThreadBlock {
	SceUID m_threadId;              /* 0x00 */
	int (*m_entry)(struct SndxStreamThreadBlock *tb); /* 0x04 */
	void *m_arg;                    /* 0x08 */
	uint8_t m_stop;                 /* 0x0C */
} SndxStreamThreadBlock;

typedef struct SndxStreamAcquireCtx {
	uint8_t m_head[0x34];
	unsigned int m_listLock;        /* 0x34 */
	SndxStreamListNode m_active;    /* 0x38 */
	uint8_t m_mid[0x44 - 0x40];
	SndxStreamListNode m_freeList;  /* 0x44 */
} SndxStreamAcquireCtx;

extern int sndxResourceAcquire(int handle, void **outRes);
extern int sndxResourceGetHandle(int handle);
extern int sceKernelWaitEventFlag(SceUID evid, unsigned int bits, unsigned int wait,
				  unsigned int *outBits, SceUInt *timeout);

static void sndxStreamReturnFree(SndxStreamAcquireCtx *actx, SndxStreamHandle *stream)
{
	SndxStreamListNode *node = &stream->m_node;
	SndxStreamListNode *freeHead = &actx->m_freeList;

	sndxSpinLockU32(&actx->m_listLock);
	if (node->m_next != node) {
		node->m_next->m_prev = node->m_prev;
		node->m_prev->m_next = node->m_next;
		node->m_prev = node;
		node->m_next = node;
	}
	node->m_next = freeHead->m_next;
	node->m_prev = freeHead;
	freeHead->m_next->m_prev = node;
	freeHead->m_next = node;
	sndxSpinUnlockU32(&actx->m_listLock);
}

/* 0x8109a042 */
int sndxStreamAcquireHandle(int resHandle, uint32_t segOffset, uint32_t segSize,
			    SndxStreamHandle **outStream)
{
	SndxStreamAcquireCtx *actx = (SndxStreamAcquireCtx *)g_sndxStreamCtx;
	SndxStreamHandle *stream = NULL;
	void *res = NULL;
	int err = 0;

	sndxSpinLockU32(&actx->m_listLock);
	stream = (SndxStreamHandle *)g_sndxStreamCtx->m_pool->m_freeHead;
	if (stream != NULL) {
		SndxStreamListNode *node = &stream->m_node;
		if (node->m_next != node) {
			node->m_next->m_prev = node->m_prev;
			node->m_prev->m_next = node->m_next;
			node->m_prev = node;
			node->m_next = node;
		}
	}
	sndxSpinUnlockU32(&actx->m_listLock);

	if (stream == NULL)
		return -4;

	if (resHandle >= 0) {
		err = sndxResourceAcquire(resHandle, &res);
		if (err < 0) {
			sndxStreamReturnFree(actx, stream);
			if (res != NULL)
				sndxResourceRelease(res);
			return err;
		}
	}

	stream->m_resHandle = resHandle;
	stream->m_resource = res;
	stream->m_stateA = 0;
	stream->m_stateB = 0;
	stream->m_stateC = 0;
	stream->m_flags = 0;
	stream->m_align = 16;
	stream->m_unitSize = 1;
	stream->m_offset = 0;
	stream->m_curPos = 0;
	stream->m_endPos = 0;

	if (segOffset != 0 && segSize != 0) {
		stream->m_segs[0].m_offset = segOffset;
		stream->m_segs[0].m_size = segSize;
		stream->m_segs[0].m_curOffset = 0;
		stream->m_segs[0].m_curSize = 0;
		stream->m_segCount = 1;
	} else {
		stream->m_segCount = 0;
	}
	stream->m_segIdx = 0;
	stream->m_segFlag = 0;
	stream->m_totalSize = 0;
	stream->m_halfTotal = 0;
	sndxMemZero(stream->m_segWords, sizeof(stream->m_segWords));
	sndxMemZero(stream->m_extraWords, sizeof(stream->m_extraWords));

	{
		uint32_t total = 0;
		uint32_t i;
		for (i = 0; i < (uint32_t)stream->m_segCount; i++) {
			SndxStreamSegment *seg = &stream->m_segs[i];
			uint32_t align = stream->m_align;
			uint32_t unit = stream->m_unitSize;
			uint32_t alignedOff = ((seg->m_offset + align - 1u) / align) * align;
			uint32_t alignedSize =
				((seg->m_offset + seg->m_size - alignedOff) / unit) * unit;
			seg->m_offset = alignedOff;
			seg->m_size = alignedSize;
			total += alignedSize;
		}
		stream->m_totalSize = total;
		stream->m_halfTotal = total >> 1;
	}

	sndxSpinLockU32(&actx->m_listLock);
	{
		SndxStreamListNode *node = &stream->m_node;
		SndxStreamListNode *activeHead = &actx->m_active;
		if (node->m_next != node) {
			node->m_next->m_prev = node->m_prev;
			node->m_prev->m_next = node->m_next;
			node->m_prev = node;
			node->m_next = node;
		}
		node->m_next = activeHead->m_next;
		node->m_prev = activeHead;
		activeHead->m_next->m_prev = node;
		activeHead->m_next = node;
	}
	sndxSpinUnlockU32(&actx->m_listLock);

	if (outStream != NULL)
		*outStream = stream;
	return 0;
}

/* 0x8109bb56 */
unsigned int sndxStreamScheduleThread(SceSize args, void *argp)
{
	SndxStreamThreadBlock *tb = *(SndxStreamThreadBlock **)argp;
	int ret;

	(void)args;
	ret = tb->m_entry(tb);
	sceKernelExitThread(ret);
	return (unsigned int)ret;
}

/* 0x8109beea */
int sndxStreamThreadNotify(void *argp)
{
	SndxStreamThreadBlock *tb = (SndxStreamThreadBlock *)argp;

	for (;;) {
		SndxStreamSchedCtx *sctx;
		if (tb != NULL && tb->m_stop != 0)
			break;
		sctx = (SndxStreamSchedCtx *)g_sndxStreamCtx;
		sceKernelWaitEventFlag(sctx->m_eventFlag, 1u, 2u, NULL, NULL);
		sctx = (SndxStreamSchedCtx *)g_sndxStreamCtx;
		while (sctx->m_queueCount != 0) {
			SndxStreamSchedEntry *entry = &sctx->m_queue[sctx->m_queueRead];
			SndxStreamHandle *stream = entry->m_stream;
			int cmd = entry->m_cmd;

			if (cmd == 0) {
				if (sctx->m_open != NULL) {
					int h = sndxResourceGetHandle(stream->m_resHandle);
					stream->m_lastErr = sctx->m_open(h, stream->m_resource,
									 &stream->m_segWords[0]);
				} else {
					stream->m_lastErr = 0;
				}
			} else if (cmd == 1) {
				if (sctx->m_close != NULL) {
					int h = sndxResourceGetHandle(stream->m_resHandle);
					sctx->m_close(h, stream->m_resource, stream->m_segWords[0]);
				}
				sndxStreamNotifyComplete(stream);
			} else if (cmd == 2) {
				if (sctx->m_read != NULL) {
					int h = sndxResourceGetHandle(stream->m_resHandle);
					stream->m_lastErr = sctx->m_read(
						h, stream->m_resource, stream->m_segWords[0],
						entry->m_offset, entry->m_size, entry->m_arg);
				} else {
					stream->m_lastErr = -65;
				}
			}

			sctx = (SndxStreamSchedCtx *)g_sndxStreamCtx;
			sctx->m_queueRead = (sctx->m_queueRead + 1u) % sctx->m_queueCap;
			{
				int oldCount;
				unsigned int got;
				do {
					oldCount = sctx->m_queueCount;
					do {
						got = __ldrex((unsigned int *)&sctx->m_queueCount);
					} while (got == (unsigned int)oldCount &&
						 __strex((unsigned int)(oldCount - 1),
							 (unsigned int *)&sctx->m_queueCount) != 0);
				} while (got != (unsigned int)oldCount);
			}
		}
	}
	return 0;
}

/* 0x8109c05c */
__attribute__((noinline)) int sndxStreamSchedulePush(SndxStreamHandle *stream, int cmd,
						     uint64_t offset, uint32_t size, uint32_t arg)
{
	SndxStreamSchedCtx *sctx = (SndxStreamSchedCtx *)g_sndxStreamCtx;
	unsigned int cap = sctx->m_queueCap;
	unsigned int writeIdx;
	SndxStreamSchedEntry *entry;
	int oldCount;
	unsigned int got;

	if (cap <= (unsigned int)sctx->m_queueCount)
		return -67;
	writeIdx = sctx->m_queueWrite;
	entry = &sctx->m_queue[writeIdx];
	entry->m_stream = stream;
	entry->m_cmd = cmd;
	entry->m_offset = offset;
	entry->m_size = size;
	entry->m_arg = arg;
	stream->m_lastErr = 1;
	sctx->m_queueWrite = (writeIdx + 1u) % cap;
	do {
		oldCount = sctx->m_queueCount;
		do {
			got = __ldrex((unsigned int *)&sctx->m_queueCount);
		} while (got == (unsigned int)oldCount &&
			 __strex((unsigned int)(oldCount + 1),
				 (unsigned int *)&sctx->m_queueCount) != 0);
	} while (got != (unsigned int)oldCount);
	sceKernelSetEventFlag(sctx->m_eventFlag, 1u);
	return 0;
}

/* 0x8109c168 */
int sndxStreamScheduleClose(int unusedA, int unusedB, SndxStreamHandle *stream)
{
	(void)unusedA;
	(void)unusedB;
	return sndxStreamSchedulePush(stream, 1, 0, 0, 0);
}

/* 0x81099f58 */
int sndxStreamFreeBuf(void *bufRefPtr)
{
	SndxStreamBufRef *ref = (SndxStreamBufRef *)bufRefPtr;
	SndxStreamBufPoolMeta *pool;
	unsigned int slot;
	unsigned int bitMask;

	if (ref == NULL || ref->m_pool == NULL)
		return 0;
	pool = ref->m_pool;
	slot = ref->m_slotIndex;
	if (pool->m_capacity <= slot)
		return -7;
	sndxSpinLockU32(&g_sndxStreamCtx->m_lock);
	bitMask = 1u << (slot & 31u);
	if ((pool->m_usedBits[slot >> 5] & bitMask) != 0) {
		pool->m_usedBits[slot >> 5] &= ~bitMask;
		--pool->m_usedCount;
		ref->m_pool = NULL;
		ref->m_slotIndex = 0;
		ref->m_dataPtr = 0;
		ref->m_dataSize = 0;
	}
	sndxSpinUnlockU32(&g_sndxStreamCtx->m_lock);
	return 0;
}

typedef struct SndxStreamPoolNode {
	unsigned int m_words[5];
	SndxStreamListNode *m_link;   /* 0x14 */
	unsigned int m_reservedPool;  /* 0x18 */
	unsigned int m_poolId;        /* 0x1C */
	unsigned int m_baseAddr;      /* 0x20 */
	unsigned int m_totalBytes;    /* 0x24 */
	unsigned int m_slotSize;      /* 0x28 */
	unsigned int m_capacity;      /* 0x2C */
	int m_usedCount;              /* 0x30 */
	unsigned int m_usedBits[4];   /* 0x34 */
} SndxStreamPoolNode;

typedef struct SndxStreamChunkInfo {
	uint8_t m_eofReadable;        /* 0x00 */
	uint8_t m_eofTotal;           /* 0x01 */
	uint8_t m_pad[2];             /* 0x02 */
	uint32_t m_addr;              /* 0x04 */
	uint32_t m_remaining;         /* 0x08 */
	uint32_t m_avail;             /* 0x0C */
	uint32_t m_regionOff;         /* 0x10 */
	uint32_t m_regionSize;        /* 0x14 */
	uint32_t m_regionParamA;      /* 0x18 */
	uint32_t m_regionParamB;      /* 0x1C */
} SndxStreamChunkInfo;

typedef struct SndxStreamHandleExt {
	uint32_t m_head[3];           /* 0x00..0x0B */
	unsigned int m_lock;          /* 0x0C */
	uint32_t m_meta[2];           /* 0x10..0x17 */
	uint8_t m_ready;              /* 0x18 */
	uint8_t m_done;               /* 0x19 */
	uint8_t m_eof;                /* 0x1A */
	uint8_t m_stateReserved;      /* 0x1B */
	int m_lastErr;                /* 0x1C */
	uint32_t m_align;             /* 0x20 */
	uint32_t m_unitSize;          /* 0x24 */
	uint32_t m_meta28[4];         /* 0x28..0x37 */
	SndxStreamSegment *m_segs;    /* 0x38 */
	uint8_t m_segCount;           /* 0x3C */
	uint8_t m_segWriteIdx;        /* 0x3D */
	uint8_t m_segReadIdx;         /* 0x3E */
	uint8_t m_segPad;             /* 0x3F */
	uint32_t m_segWriteOff;       /* 0x40 */
	uint32_t m_segReadOff;        /* 0x44 */
	uint32_t m_filledBytes;       /* 0x48 */
	uint32_t m_totalWritten;      /* 0x4C */
	uint32_t m_halfTotal;         /* 0x50 */
	uint32_t m_totalSize;         /* 0x54 */
	SndxStreamRegion *m_regions;  /* 0x58 */
	uint8_t m_regionCount;        /* 0x5C */
	uint8_t m_regionSubIdx;       /* 0x5D */
	uint8_t m_regionWriteIdx;     /* 0x5E */
	uint8_t m_regionReadIdx;      /* 0x5F */
	uint32_t m_regionOff;         /* 0x60 */
	void *m_sections;             /* 0x64 */
	uint8_t m_sectionCount;       /* 0x68 */
	uint8_t m_sectionReadIdx;     /* 0x69 */
	uint8_t m_sectionWriteIdx;    /* 0x6A */
	uint8_t m_sectionPad[0x78 - 0x6B];
	int m_ioState;                /* 0x78 */
	const char *m_curPath;        /* 0x7C */
} SndxStreamHandleExt;

/* 0x81099d66 */
static int sndxStreamAllocBuf(unsigned int poolId, SndxStreamBufRef *outRef)
{
	SndxStreamState *ctx = g_sndxStreamCtx;
	SndxStreamPoolNode *head;
	SndxStreamPoolNode *node;
	unsigned int found = 0;

	outRef->m_pool = NULL;
	outRef->m_slotIndex = 0;
	sndxSpinLockU32(&ctx->m_lock);
	head = (SndxStreamPoolNode *)g_sndxStreamCtx->m_active.m_prev;
	node = head;
	while (node != NULL) {
		if (node->m_poolId == poolId) {
			++found;
			if (node->m_usedCount >= 0 && node->m_capacity != 0) {
				unsigned int j;
				for (j = 0; j < node->m_capacity; ++j) {
					unsigned int bit = 1u << (j & 31u);
					unsigned int word = node->m_usedBits[j >> 5];
					if ((word & bit) == 0) {
						unsigned int slotSize = node->m_slotSize;
						unsigned int start = node->m_baseAddr + slotSize * j;
						unsigned int end = start + slotSize;
						SndxStreamPoolNode *other = head;
						int overlap = 0;

						while (other != NULL) {
							unsigned int oBase = other->m_baseAddr;
							unsigned int oEnd = oBase + other->m_totalBytes;
							if ((start >= oBase && oEnd > start) ||
							    (start <= oBase && end > oBase)) {
								unsigned int oCap = other->m_capacity;
								unsigned int k;
								for (k = 0; k < oCap; ++k) {
									if ((other->m_usedBits[k >> 5] & (1u << (k & 31u))) != 0) {
										unsigned int kSize = other->m_slotSize;
										unsigned int kStart = oBase + k * kSize;
										unsigned int kEnd = kStart + kSize;
										if ((start >= kStart && kEnd > start) ||
										    (start <= kStart && end > kStart)) {
											overlap = 1;
											break;
										}
									}
								}
								if (overlap)
									break;
							}
							other = (SndxStreamPoolNode *)other->m_link->m_next;
						}
						if (!overlap) {
							node->m_usedBits[j >> 5] = word | bit;
							++node->m_usedCount;
							outRef->m_pool = (SndxStreamBufPoolMeta *)node;
							outRef->m_slotIndex = j;
							outRef->m_dataSize = node->m_slotSize;
							outRef->m_dataPtr = node->m_baseAddr + j * node->m_slotSize;
							sndxSpinUnlockU32(&g_sndxStreamCtx->m_lock);
							return 0;
						}
					}
				}
			}
		}
		node = (SndxStreamPoolNode *)node->m_link->m_next;
	}
	sndxSpinUnlockU32(&g_sndxStreamCtx->m_lock);
	if (found == 0)
		return -11;
	return -4;
}

/* 0x8109af7a */
static int sndxStreamPeekRange(SndxStreamHandleExt *stream, unsigned int offset,
			       SndxStreamChunkInfo *outInfo)
{
	uint32_t totalWritten;
	uint32_t addr = 0;
	uint32_t avail = 0;
	uint32_t regionOff = 0;
	uint32_t regionSize = 0;
	uint32_t paramA = 0;
	uint32_t paramB = 0;

	if (outInfo != NULL)
		sndxMemZero(outInfo, sizeof(*outInfo));
	totalWritten = stream->m_totalWritten;
	if (offset < totalWritten) {
		unsigned int idx = stream->m_segReadIdx;
		unsigned int skipped = 0;
		SndxStreamSegment *segs = stream->m_segs;
		unsigned int segOff = stream->m_segReadOff;
		SndxStreamSegment *seg = &segs[idx];
		unsigned int segSize = seg->m_curSize;

		while (offset > skipped) {
			unsigned int step = segSize - segOff;
			if (step > offset - skipped)
				step = offset - skipped;
			segOff += step;
			if (segSize <= segOff) {
				idx = (idx + 1u) % stream->m_segCount;
				seg = &segs[idx];
				segSize = seg->m_curSize;
				segOff = 0;
			}
			skipped += step;
		}
		avail = segSize - segOff;
		addr = seg->m_offset + segOff;
		if (totalWritten - offset < avail)
			avail = totalWritten - offset;
		if (stream->m_regionCount != 0) {
			SndxStreamRegion *reg = &stream->m_regions[stream->m_regionReadIdx];
			uint32_t regLeft = reg->m_size - stream->m_regionOff;
			regionSize = reg->m_size;
			paramA = reg->m_paramA;
			paramB = reg->m_paramB;
			if (regLeft < avail)
				avail = regLeft;
			regionOff = stream->m_regionOff;
		}
	}
	if (outInfo != NULL) {
		uint32_t filled = stream->m_filledBytes;
		outInfo->m_eofReadable = (filled == 0 && stream->m_sectionCount == 0 && stream->m_eof != 0) ? 1 : 0;
		outInfo->m_eofTotal = (totalWritten == 0 && stream->m_sectionCount == 0 && stream->m_eof != 0) ? 1 : 0;
		outInfo->m_addr = addr;
		outInfo->m_remaining = filled - offset;
		outInfo->m_avail = avail;
		outInfo->m_regionOff = regionOff;
		outInfo->m_regionSize = regionSize;
		outInfo->m_regionParamA = paramA;
		outInfo->m_regionParamB = paramB;
	}
	if (stream->m_sectionCount != 0)
		sndxStreamAdvance(stream);
	return 0;
}

/* 0x8109b236 */
static unsigned int sndxStreamConsumeRange(SndxStreamHandleExt *stream, unsigned int bytes)
{
	unsigned int totalWritten = stream->m_totalWritten;
	unsigned int toConsume = (totalWritten > bytes) ? bytes : totalWritten;
	unsigned int done = 0;
	unsigned int segIdx = stream->m_segReadIdx;
	unsigned int segOff = stream->m_segReadOff;
	SndxStreamSegment *segs = stream->m_segs;
	unsigned int segCount = stream->m_segCount;

	while (toConsume > done) {
		unsigned int segSize = segs[segIdx].m_curSize;
		unsigned int step = segSize - segOff;
		if (step > toConsume - done)
			step = toConsume - done;
		segOff += step;
		stream->m_segReadOff = segOff;
		if (segSize <= segOff) {
			segOff = 0;
			stream->m_segReadOff = 0;
			segIdx = (unsigned int)(((int)segIdx + 1) % (int)segCount);
			stream->m_segReadIdx = (uint8_t)segIdx;
		}
		done += step;
	}
	stream->m_totalWritten = totalWritten - toConsume;
	if (stream->m_regionCount != 0 && toConsume != 0) {
		SndxStreamAdvCtx *actx = (SndxStreamAdvCtx *)g_sndxStreamCtx;
		unsigned int regDone = 0;
		while (toConsume > regDone && stream->m_regionCount != 0) {
			SndxStreamRegion *reg = &stream->m_regions[stream->m_regionReadIdx];
			unsigned int regLeft = reg->m_size - stream->m_regionOff;
			unsigned int step = (regLeft > toConsume - regDone) ? (toConsume - regDone) : regLeft;
			stream->m_regionOff += step;
			if (reg->m_size <= stream->m_regionOff) {
				stream->m_regionOff = 0;
				stream->m_regionSubIdx = (uint8_t)(stream->m_regionSubIdx + 1);
				if (reg->m_flags <= stream->m_regionSubIdx) {
					stream->m_regionSubIdx = 0;
					stream->m_regionReadIdx =
						(uint8_t)(((unsigned int)stream->m_regionReadIdx + 1u) %
							  actx->m_maxRegions);
					stream->m_regionCount = (uint8_t)(stream->m_regionCount - 1);
				}
			}
			regDone += step;
		}
	}
	return toConsume;
}

/* 0x8109aa76 */
int sndxStreamHasPending(void *streamPtr)
{
	SndxStreamHandleExt *stream = (SndxStreamHandleExt *)streamPtr;

	if (stream == NULL)
		return 0;
	sndxStreamPoll(stream);
	return (stream->m_curPath != NULL && stream->m_ioState != 0) ? 1 : 0;
}

/* 0x8109aa9c */
int sndxStreamIsDone(void *streamPtr)
{
	SndxStreamHandleExt *stream = (SndxStreamHandleExt *)streamPtr;

	if (stream == NULL)
		return -7;
	stream->m_done = 1;
	return 0;
}

/* 0x8109ac1e */
int sndxStreamResetState(void *streamPtr)
{
	SndxStreamHandleExt *stream = (SndxStreamHandleExt *)streamPtr;

	return (stream != NULL && stream->m_ready != 0) ? 1 : 0;
}

/* 0x8109ac30 */
int sndxStreamGetError(void *streamPtr)
{
	SndxStreamHandleExt *stream = (SndxStreamHandleExt *)streamPtr;

	return (stream != NULL) ? stream->m_lastErr : 0;
}

/* 0x8109ace2 */
int sndxStreamBindPool(void *streamPtr, unsigned int poolId, unsigned int count)
{
	SndxStreamHandleExt *stream = (SndxStreamHandleExt *)streamPtr;
	unsigned int i;
	uint32_t totalSize = 0;

	if (stream == NULL)
		return -7;
	if (stream->m_segCount != 0)
		return -6;
	for (i = 0; i < count; ++i) {
		int err = sndxStreamAllocBuf(poolId, (SndxStreamBufRef *)&stream->m_segs[i]);
		if (err < 0) {
			while (i > 0) {
				sndxStreamFreeBuf(&stream->m_segs[i]);
				--i;
			}
			sndxStreamFreeBuf(&stream->m_segs[0]);
			return err;
		}
	}
	stream->m_segCount = (uint8_t)count;
	for (i = 0; i < count; ++i) {
		SndxStreamSegment *seg = &stream->m_segs[i];
		uint32_t align = stream->m_align;
		uint32_t unit = stream->m_unitSize;
		uint32_t rawOff = seg->m_offset;
		uint32_t alignedOff = ((rawOff + align - 1u) / align) * align;
		uint32_t alignedSize = (((seg->m_curSize + rawOff) - alignedOff) / unit) * unit;
		seg->m_offset = alignedOff;
		seg->m_curSize = alignedSize;
		totalSize += alignedSize;
	}
	stream->m_totalSize = totalSize;
	stream->m_halfTotal = totalSize >> 1;
	return 0;
}

/* 0x8109adc8 */
int sndxStreamHasPool(void *streamPtr)
{
	SndxStreamHandleExt *stream = (SndxStreamHandleExt *)streamPtr;

	return (stream != NULL && stream->m_segCount != 0) ? 1 : 0;
}

/* 0x8109b0d2 */
int sndxStreamPeekRegion(void *streamPtr, uint32_t *outAddr, uint32_t *outSize, uint32_t *outAvail)
{
	SndxStreamHandleExt *stream = (SndxStreamHandleExt *)streamPtr;
	SndxStreamChunkInfo info;
	int err;

	if (stream == NULL)
		return -7;
	sndxSpinLockU32(&stream->m_lock);
	err = sndxStreamPeekRange(stream, 0, &info);
	sndxSpinUnlockU32(&stream->m_lock);
	if (outAddr != NULL)
		*outAddr = info.m_addr;
	if (outSize != NULL)
		*outSize = info.m_avail;
	if (outAvail != NULL)
		*outAvail = info.m_remaining;
	return err;
}

/* 0x8109b194 */
int sndxStreamPeekChunk(void *streamPtr, void *outInfo)
{
	SndxStreamHandleExt *stream = (SndxStreamHandleExt *)streamPtr;
	int err;

	if (stream == NULL)
		return -7;
	sndxSpinLockU32(&stream->m_lock);
	err = sndxStreamPeekRange(stream, 0, (SndxStreamChunkInfo *)outInfo);
	sndxSpinUnlockU32(&stream->m_lock);
	return err;
}

/* 0x8109b350 */
int sndxStreamConsumeChunk(void *streamPtr, unsigned int bytes)
{
	SndxStreamHandleExt *stream = (SndxStreamHandleExt *)streamPtr;
	int consumed;

	if (stream == NULL)
		return -7;
	sndxSpinLockU32(&stream->m_lock);
	consumed = (int)sndxStreamConsumeRange(stream, bytes);
	sndxSpinUnlockU32(&stream->m_lock);
	return consumed;
}

/* 0x8109b3f0 */
int sndxStreamAdvancePos(void *streamPtr, unsigned int bytes)
{
	SndxStreamHandleExt *stream = (SndxStreamHandleExt *)streamPtr;
	unsigned int consumed;
	unsigned int remain;

	if (stream == NULL)
		return -7;
	sndxSpinLockU32(&stream->m_lock);
	consumed = stream->m_filledBytes;
	if (consumed > bytes)
		consumed = bytes;
	remain = stream->m_filledBytes - consumed;
	stream->m_filledBytes = remain;
	if (remain < stream->m_totalWritten)
		sndxStreamConsumeRange(stream, stream->m_totalWritten - remain);
	if (stream->m_sectionCount != 0)
		sndxStreamAdvance(stream);
	sndxSpinUnlockU32(&stream->m_lock);
	return (int)consumed;
}

/* 0x8109b68e */
int sndxStreamIsClosing(void *streamPtr)
{
	SndxStreamHandleExt *stream = (SndxStreamHandleExt *)streamPtr;

	if (stream == NULL)
		return -7;
	if (stream->m_filledBytes == 0 && stream->m_sectionCount == 0 && stream->m_eof != 0)
		return 1;
	return 0;
}

extern void sndxMemMove(void *dst, const void *src, unsigned int size);

/* 0x8109b4b6 */
int sndxStreamMidiRead(void *streamPtr, void *dstPtr, unsigned int size)
{
	SndxStreamHandleExt *stream = (SndxStreamHandleExt *)streamPtr;
	uint8_t *dst = (uint8_t *)dstPtr;
	unsigned int total = 0;

	if (stream == NULL)
		return -7;
	sndxSpinLockU32(&stream->m_lock);
	while (total < size) {
		SndxStreamChunkInfo info;
		unsigned int step;
		unsigned int consumed;
		unsigned int remain;

		sndxStreamPeekRange(stream, total, &info);
		step = size - total;
		if (info.m_avail < step)
			step = info.m_avail;
		if (step == 0)
			break;
		sndxMemMove(dst + total, (const void *)(uintptr_t)info.m_addr, step);
		consumed = stream->m_filledBytes;
		if (consumed > step)
			consumed = step;
		remain = stream->m_filledBytes - consumed;
		stream->m_filledBytes = remain;
		if (remain < stream->m_totalWritten)
			sndxStreamConsumeRange(stream, stream->m_totalWritten - remain);
		if (stream->m_sectionCount != 0)
			sndxStreamAdvance(stream);
		total += step;
	}
	sndxSpinUnlockU32(&stream->m_lock);
	return (int)total;
}

/* 0x8109b5ba */
int sndxStreamMidiPeek(void *streamPtr, void *dstPtr, unsigned int size)
{
	SndxStreamHandleExt *stream = (SndxStreamHandleExt *)streamPtr;
	uint8_t *dst = (uint8_t *)dstPtr;
	unsigned int total = 0;

	if (stream == NULL)
		return -7;
	sndxSpinLockU32(&stream->m_lock);
	while (total < size) {
		SndxStreamChunkInfo info;
		unsigned int step;

		sndxStreamPeekRange(stream, total, &info);
		step = size - total;
		if (info.m_avail < step)
			step = info.m_avail;
		if (step == 0)
			break;
		sndxMemMove(dst + total, (const void *)(uintptr_t)info.m_addr, step);
		total += step;
	}
	sndxSpinUnlockU32(&stream->m_lock);
	return (int)total;
}

/* 0x8109ac3c */
int sndxStreamConfigure(void *streamPtr, unsigned int align, unsigned int unitSize)
{
	SndxStreamHandleExt *stream = (SndxStreamHandleExt *)streamPtr;
	unsigned int i;
	uint32_t totalSize = 0;

	if (stream == NULL)
		return -7;
	stream->m_align = align;
	stream->m_unitSize = unitSize;
	for (i = 0; i < stream->m_segCount; ++i) {
		SndxStreamSegment *seg = &stream->m_segs[i];
		uint32_t rawOff = seg->m_offset;
		uint32_t alignedOff = ((rawOff + align - 1u) / align) * align;
		uint32_t alignedSize = (((seg->m_curSize + rawOff) - alignedOff) / unitSize) * unitSize;
		seg->m_offset = alignedOff;
		seg->m_curSize = alignedSize;
		totalSize += alignedSize;
	}
	stream->m_totalSize = totalSize;
	stream->m_halfTotal = totalSize >> 1;
	return 0;
}

/* 0x8109acb6 */
int sndxStreamSetCrypto(void *streamPtr, uint32_t unused, uint64_t key, uint32_t paramA,
			uint32_t paramB)
{
	SndxStreamHandleExt *stream = (SndxStreamHandleExt *)streamPtr;

	(void)unused;
	if (stream == NULL)
		return -7;
	stream->m_meta28[0] = (uint32_t)key;
	stream->m_meta28[1] = (uint32_t)(key >> 32);
	stream->m_meta28[2] = paramA;
	stream->m_meta28[3] = paramB;
	return 0;
}

/* 0x8109addc */
__attribute__((noinline))
static int sndxStreamPushSection(SndxStreamHandleExt *stream, const SndxStreamSection *req)
{
	uint8_t count = stream->m_sectionCount;
	uint32_t maxSections = ((SndxStreamAdvCtx *)g_sndxStreamCtx)->m_maxSections;
	SndxStreamSection *dst;

	if (maxSections <= count)
		return -4;
	if (req->m_size == 0)
		return 0;
	dst = (SndxStreamSection *)stream->m_sections + stream->m_sectionWriteIdx;
	dst->m_kind = req->m_kind;
	dst->m_loopCount = req->m_loopCount;
	if (req->m_kind == 0) {
		dst->m_path = req->m_path;
	} else if (req->m_kind == 1) {
		dst->m_path = req->m_path;
		dst->m_offset = req->m_offset;
	} else {
		return -7;
	}
	dst->m_size = req->m_size;
	dst->m_paramA = req->m_paramA;
	dst->m_paramB = req->m_paramB;
	stream->m_sectionWriteIdx = (uint8_t)((stream->m_sectionWriteIdx + 1u) % maxSections);
	stream->m_sectionCount = (uint8_t)(count + 1u);
	sndxStreamAdvance(stream);
	return 0;
}

/* 0x8109ae9a */
int sndxStreamPushFileSection(void *streamPtr, const char *path, uint64_t fileOff,
			      uint32_t fileSize, uint8_t flag, uint32_t sampleOff,
			      uint32_t sampleCount)
{
	SndxStreamHandleExt *stream = (SndxStreamHandleExt *)streamPtr;
	SndxStreamSection req;
	int ret;

	if (stream == NULL)
		return -7;
	req.m_kind = 1;
	req.m_loopCount = flag;
	req.m_path = path;
	req.m_offset = fileOff;
	req.m_size = fileSize;
	req.m_paramA = sampleOff;
	req.m_paramB = sampleCount;
	sndxSpinLockU32(&stream->m_lock);
	ret = sndxStreamPushSection(stream, &req);
	sndxSpinUnlockU32(&stream->m_lock);
	return ret;
}

/* 0x8109af68 */
int sndxStreamMarkReady(void *streamPtr)
{
	SndxStreamHandleExt *stream = (SndxStreamHandleExt *)streamPtr;

	if (stream == NULL)
		return -7;
	stream->m_eof = 1;
	return 0;
}

/* 0x8109bb6a */
int sndxStreamAllocInstance(int resourceHandle, int dataArg, SndxStreamHandle **outStream)
{
	SndxStreamState *sys = g_sndxStreamCtx;
	void *res = NULL;
	SndxStreamHandle *node = NULL;
	int ret;

	{
		int ref;
		unsigned int cur;
		do {
			ref = sys->m_schedState;
			if (ref < 0)
				return -3;
			do {
				cur = __ldrex((unsigned int *)&sys->m_schedState);
			} while (cur == (unsigned int)ref &&
				 __strex((unsigned int)(ref + 1),
					 (unsigned int *)&sys->m_schedState) != 0);
		} while (cur != (unsigned int)ref);
	}

	sndxSpinLockU32(&sys->m_instLock);
	{
		SndxStreamBufferPool *pool = sys->m_instPool;
		if (pool != NULL && pool->m_freeHead != NULL) {
			node = (SndxStreamHandle *)pool->m_freeHead;
			if (node->m_node.m_next != &node->m_node) {
				SndxStreamListNode *prev = node->m_node.m_prev;
				node->m_node.m_next->m_prev = prev;
				prev->m_next = node->m_node.m_next;
				node->m_node.m_prev = &node->m_node;
				node->m_node.m_next = &node->m_node;
			}
		}
	}
	sndxSpinUnlockU32(&sys->m_instLock);

	if (node == NULL) {
		ret = -4;
	} else if (resourceHandle >= 0 && (ret = sndxResourceAcquire(resourceHandle, &res)) < 0) {
		/* fail */
	} else {
		node->m_lastErr = 0;
		node->m_resHandle = (int)(uintptr_t)res;
		node->m_resource = (void *)(uintptr_t)dataArg;
		node->m_stateA = 0xFFu;
		node->m_stateB = 0xFFu;
		node->m_stateC = 0xFFu;
		node->m_statePad = 0xFFu;

		sndxSpinLockU32(&sys->m_instLock);
		if (node->m_node.m_next != &node->m_node) {
			SndxStreamListNode *prev = node->m_node.m_prev;
			node->m_node.m_next->m_prev = prev;
			prev->m_next = node->m_node.m_next;
			node->m_node.m_prev = &node->m_node;
			node->m_node.m_next = &node->m_node;
		}
		node->m_node.m_next = sys->m_instActive.m_next;
		node->m_node.m_prev = &sys->m_instActive;
		sys->m_instActive.m_next->m_prev = &node->m_node;
		sys->m_instActive.m_next = &node->m_node;
		sndxSpinUnlockU32(&sys->m_instLock);
		*outStream = node;
		return 0;
	}

	if (res != NULL)
		sndxResourceRelease(res);
	{
		int ref;
		unsigned int cur;
		do {
			ref = sys->m_schedState;
			do {
				cur = __ldrex((unsigned int *)&sys->m_schedState);
			} while (cur == (unsigned int)ref &&
				 __strex((unsigned int)(ref - 1),
					 (unsigned int *)&sys->m_schedState) != 0);
		} while (cur != (unsigned int)ref);
	}
	return ret;
}

/* 0x8109c11c */
int sndxStreamOpenFile(int resourceHandle, int dataArg, SndxStreamHandle **outStream)
{
	SndxStreamHandle *stream = NULL;
	int ret;

	*outStream = (SndxStreamHandle *)(uintptr_t)-1;
	ret = sndxStreamAllocInstance(resourceHandle, dataArg, &stream);
	if (ret >= 0) {
		ret = sndxStreamSchedulePush(stream, 0, 0u, 0u, 0u);
		if (ret >= 0) {
			*outStream = stream;
			return 0;
		}
	}
	if (stream != NULL)
		sndxStreamNotifyComplete(stream);
	return ret;
}

/* 0x8109c186 */
int sndxStreamReadFile(int unused0, int unused1, SndxStreamHandle *stream, int unused3,
		       uint64_t offset, uint32_t size, uint32_t arg)
{
	(void)unused0;
	(void)unused1;
	(void)unused3;
	return sndxStreamSchedulePush(stream, 2, offset, size, arg);
}

/* 0x8109c1b2 */
int sndxStreamGetFileSize(int unused0, int unused1, const SndxStreamHandle *stream)
{
	(void)unused0;
	(void)unused1;
	return stream->m_lastErr;
}
