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
	uint8_t m_handlerMeta[0xC4 - 0x94];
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

extern int sndxStreamAdvance(void *stream);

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
	struct SndxStreamSegment *m_segs; /* 0x38 */
	uint8_t m_segCount;             /* 0x3C */
	uint8_t m_segIdx;               /* 0x3D */
	uint8_t m_segFlag;              /* 0x3E */
	uint8_t m_segPad;               /* 0x3F */
	uint32_t m_segWords[4];         /* 0x40 */
	uint32_t m_halfTotal;           /* 0x50 */
	uint32_t m_totalSize;           /* 0x54 */
	uint32_t m_extraWords[12];      /* 0x58..0x88 */
} SndxStreamHandle;

typedef struct SndxStreamSegment {
	uint32_t m_curOffset;           /* 0x00 */
	uint32_t m_curSize;             /* 0x04 */
	uint32_t m_offset;              /* 0x08 */
	uint32_t m_size;                /* 0x0C */
} SndxStreamSegment;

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
extern void sndxStreamNotifyComplete(SndxStreamHandle *stream);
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
