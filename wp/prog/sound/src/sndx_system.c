#include "sndx_system.h"

#include "sndx_helpers.h"

#include <stdarg.h>
#include <stdlib.h>

typedef struct SndxGuardNode {
	char m_tag[4];
	unsigned int m_size;
	struct SndxGuardNode *m_self;
	struct SndxGuardNode *m_next;
} SndxGuardNode;

extern void sndxMemZero(void *dst, unsigned int size);
extern void sndxMemMove(void *dst, const void *src, unsigned int size);
extern int sndxMemCmp(const void *a, const void *b, unsigned int size);
extern void sndxSortArray(void *base, unsigned int count, unsigned int elemSize,
			  int (*cmp)(const void *, const void *));
extern int sndxSpeakerAngleCmp(const void *a, const void *b);
extern int sndxLogOutput(int channel, int level, int err, const char *file, int line,
			 const char *fmt, va_list args);
extern int wpSndxLog(int channel, const char *func, const char *fmt, int lr, int result,
		     void *argsPtr);
extern void sndxEngineFlushState(void);
extern int sndxSystemUpdateInternal(float deltaTime);
extern int sndxSystemInitInternal(const char *params);
extern void sndxSubFlush(float dt);
extern void sndxSubUpdateA(float dt);
extern void sndxSubUpdateB(void);
extern void sndxSubUpdateC(void);
extern void sndxSubUpdateD(void);
extern void sndxSubUpdateE(void);
extern void sndxResourceUpdate(void);
extern int sndxSystemInitSubsystems(SndxArena *arena, void *params, unsigned int *outAlignShift);
static inline void sndxSystemTermSubsystems(int err);
extern int sndxSystemSetSpeakerConfig(unsigned int index, const void *config, int count);
extern int sndxAudioOutStart(void *params);

static const int s_defaultSpeakerLayout[15] = {
	0, 0, 6, 2,
	2, 2, 2, 2,
	2, 3, 3, 3,
	3, 3, 3
};

static const int s_defaultChannelCounts[16] = {
	2, 2, 5, 7,
	4, 6, 4, 2,
	2, 2, 2, 2,
	2, 2, 2, 2
};

typedef struct SndxSpeakerAngleEntry {
	int m_speakerIdx;
	int m_channelIdx;
	float m_angle;
	float m_gain;
} SndxSpeakerAngleEntry;

static const SndxSpeakerAngleEntry s_spk2chWide[2] = {
	{ 0, 0, -90.0f, 1.0f },
	{ 1, 1,  90.0f, 1.0f },
};

static const SndxSpeakerAngleEntry s_spk2chNarrow[2] = {
	{ 0, 0, -30.0f, 1.0f },
	{ 1, 1,  30.0f, 1.0f },
};

static const SndxSpeakerAngleEntry s_spk2chSurround[4] = {
	{ 1, 1, -270.0f, -1.0f },
	{ 0, 0,  -90.0f,  1.0f },
	{ 1, 1,   90.0f,  1.0f },
	{ 0, 0,  270.0f, -1.0f },
};

static const SndxSpeakerAngleEntry s_spk51[5] = {
	{ 0, 0,  -30.0f, 1.0f },
	{ 1, 1,   30.0f, 1.0f },
	{ 2, 2,    0.0f, 1.0f },
	{ 4, 4, -110.0f, 1.0f },
	{ 5, 5,  110.0f, 1.0f },
};

static const SndxSpeakerAngleEntry s_spk71[7] = {
	{ 0, 0,  -30.0f, 1.0f },
	{ 1, 1,   30.0f, 1.0f },
	{ 2, 2,    0.0f, 1.0f },
	{ 4, 4,  -90.0f, 1.0f },
	{ 5, 5,   90.0f, 1.0f },
	{ 6, 6, -135.0f, 1.0f },
	{ 7, 7,  135.0f, 1.0f },
};

static const SndxSpeakerAngleEntry s_spk40[4] = {
	{ 0, 0,  -30.0f, 1.0f },
	{ 1, 1,   30.0f, 1.0f },
	{ 4, 4, -110.0f, 1.0f },
	{ 5, 5,  110.0f, 1.0f },
};

static const SndxSpeakerAngleEntry s_spk60[6] = {
	{ 0, 0,  -30.0f, 1.0f },
	{ 1, 1,   30.0f, 1.0f },
	{ 4, 4,  -90.0f, 1.0f },
	{ 5, 5,   90.0f, 1.0f },
	{ 6, 6, -135.0f, 1.0f },
	{ 7, 7,  135.0f, 1.0f },
};

const void *g_sndxChannelConfigs[16] = {
	s_spk2chWide,
	s_spk2chNarrow,
	s_spk51,
	s_spk71,
	s_spk40,
	s_spk60,
	s_spk2chSurround,
	s_spk2chWide,
	s_spk2chWide,
	s_spk2chWide,
	s_spk2chWide,
	s_spk2chWide,
	s_spk2chWide,
	s_spk2chWide,
	s_spk2chWide,
	s_spk2chWide,
};

void (*g_sndxProfileCallback)(const float *times, int count) = NULL;

void *g_sndxSystemMemBase = NULL;
unsigned int g_sndxSystemMemSize = 0;
void *g_sndxGuardStart = NULL;
void *g_sndxGuardEnd = NULL;
SndxGuardNode *g_sndxGuardHead = NULL;

SndxSystemState *g_sndxSystemCtx = NULL;

static void *sndxDefaultMalloc(size_t size)
{
	return malloc(size);
}

static void sndxDefaultFree(void *ptr)
{
	free(ptr);
}

void *(*g_sndxMalloc)(size_t) = sndxDefaultMalloc;
void (*g_sndxFree)(void *) = sndxDefaultFree;

static int sndxSystemLogLocal(int err, const char *file, int line, const char *fmt, ...)
{
	va_list args;

	va_start(args, fmt);
	if ((g_sndxApiFlags & 1u) != 0 || g_sndxLogErrState != 0)
		sndxLogOutput(0, 1, err, file, line, fmt, args);
	va_end(args);
	return err;
}

static void sndxSystemLogInfo(const char *fmt, ...)
{
	va_list args;

	va_start(args, fmt);
	if ((g_sndxApiFlags & 4u) != 0 || g_sndxLogErrState != 0)
		sndxLogOutput(0, 4, 0, NULL, 0, fmt, args);
	va_end(args);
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

static int sndxMutexCreate(SndxMutex *mutex, const char *name)
{
	int ret;

	if (mutex == NULL)
		return -7;
	ret = sceKernelCreateLwMutex(&mutex->m_work, name, 2u, 0, NULL);
	if (ret >= 0) {
		mutex->m_created = 1;
		return 0;
	}
	return ret;
}

static void sndxMutexDestroy(SndxMutex *mutex)
{
	if (mutex == NULL)
		return;
	if (mutex->m_created != 0)
		sceKernelDeleteLwMutex(&mutex->m_work);
	sndxMemZero(mutex, 40);
}

void *sndxSystemAlloc(unsigned int size, unsigned char zero)
{
	void *ptr = g_sndxMalloc(size);

	if (ptr == NULL) {
		sndxSystemLogLocal(-4, "c:/projects/sndx_systems/source/sndx/sndx_system.c", 72,
				   "Couldn't allocate memory (%d)\n", size);
		return NULL;
	}
	if (zero != 0)
		sndxMemZero(ptr, size);
	return ptr;
}

int sndxSystemGetUpdateThreadId(void)
{
	return g_sndxSystemCtx->m_ownerThreadId;
}

int sndxAudioGetDuckState(void)
{
	return g_sndxSystemCtx->m_outputReady;
}

void sndxSystemFree(void *ptr)
{
	if (ptr != NULL)
		g_sndxFree(ptr);
}

extern int SceLibKernel_A7819967(void *work, unsigned int lockCount, unsigned int *timeout);
extern int SceLibKernel_499EA781(void *work, unsigned int unlockCount);
#define sceKernelLockLwMutex(w, c, t) SceLibKernel_A7819967((w), (c), (t))
#define sceKernelUnlockLwMutex(w, c) SceLibKernel_499EA781((w), (c))

void sndxLockSystem(void)
{
	if (&g_sndxSystemCtx->m_renderMutex != NULL)
		sceKernelLockLwMutex(&g_sndxSystemCtx->m_renderMutex.m_work, 1, NULL);
}

void sndxUnlockSystem(void)
{
	if (&g_sndxSystemCtx->m_renderMutex != NULL)
		sceKernelUnlockLwMutex(&g_sndxSystemCtx->m_renderMutex.m_work, 1);
}

int sndxSystemGetAllocFuncs(void *(**outAlloc)(size_t), void (**outFree)(void *))
{
	if (outAlloc != NULL)
		*outAlloc = g_sndxMalloc;
	if (outFree != NULL)
		*outFree = g_sndxFree;
	return 0;
}

int sceSndxSetOutputMode(int mode)
{
	int args[1];
	int ret;

	args[0] = mode;
	ret = sndxEnterApi();
	if (ret == 0) {
		if (mode < 0 || mode > 1) {
			ret = sndxSystemLogLocal(
				-7, "c:/projects/sndx_systems/source/sndx/sndx_system.c", 2106,
				"Invalid output mode (%d)\n", mode);
		} else {
			g_sndxSystemCtx->m_outputMode = mode;
			ret = 0;
		}
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxSetOutputMode", "U",
			  (int)(uintptr_t)__builtin_return_address(0), ret, args);
	return ret;
}

int sndxSystemReleaseRandomByOwner(uint32_t owner)
{
	unsigned int tries = 0;
	SndxRandomGenNode *nodes;
	uint16_t cur;
	unsigned int locked;

	while (1) {
		do {
			locked = __ldrex(&g_sndxSystemCtx->m_randomListLock);
		} while (locked == 0 && __strex(1u, &g_sndxSystemCtx->m_randomListLock) != 0);
		if (locked == 0)
			break;
		if (tries > 0x80u)
			sceKernelDelayThread(1000);
		else if (tries > 0x40u)
			sceKernelDelayThread(500);
		else if (tries > 0x20u)
			sceKernelDelayThread(199);
		else if (tries > 0x10u)
			sceKernelDelayThread(100);
		tries++;
	}

	nodes = g_sndxSystemCtx->m_randomGens;
	cur = nodes[0].m_prev;
	while (cur != 0) {
		SndxRandomGenNode *node = &nodes[cur];
		uint16_t next = node->m_prev;
		if (node->m_owner == 0)
			break;
		if (node->m_owner == owner) {
			nodes[node->m_next].m_prev = next;
			nodes[next].m_next = node->m_next;
			node->m_owner = 0;
			node->m_next = nodes[0].m_next;
			node->m_prev = 0;
			nodes[node->m_next].m_prev = cur;
			nodes[node->m_prev].m_next = cur;
		}
		cur = next;
	}

	do {
		do {
			locked = __ldrex(&g_sndxSystemCtx->m_randomListLock);
		} while (locked == 1 && __strex(0u, &g_sndxSystemCtx->m_randomListLock) != 0);
	} while (locked != 1);
	return 0;
}

int sceSndxUpdate(float deltaTime)
{
	float args[1];
	int ret;

	args[0] = deltaTime;
	ret = sndxEnterApi();
	if (ret == 0) {
		ret = sndxSystemUpdateInternal(deltaTime);
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxUpdate", "F",
			  (int)(uintptr_t)__builtin_return_address(0), ret, args);
	return ret;
}

int sceSndxInit(const char *params)
{
	const char *args[1];
	int ret;

	args[0] = params;
	ret = sndxSystemInitInternal(params);
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInit", "T",
			  (int)(uintptr_t)__builtin_return_address(0), ret, args);
	return ret;
}

int sceSndxSetRandomSeed(unsigned int seed)
{
	unsigned int args[1];
	int ret;

	args[0] = seed;
	ret = sndxEnterApi();
	if (ret == 0) {
		g_sndxSystemCtx->m_randomSeed = (int)seed;
		ret = 0;
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxSetRandomSeed", "U",
			  (int)(uintptr_t)__builtin_return_address(0), ret, args);
	return ret;
}

int sceSndxSetGlobalVariable(unsigned int index, int value)
{
	unsigned int args[2];
	int ret;

	args[0] = index;
	args[1] = (unsigned int)value;
	ret = sndxEnterApi();
	if (ret == 0) {
		if (index >= 32u) {
			ret = sndxSystemLogLocal(
				-7, "c:/projects/sndx_systems/source/sndx/sndx_system.c", 2237,
				"Invalid global variable index (%d)\n", index);
		} else {
			g_sndxSystemCtx->m_globalVars[index] = value;
			ret = 0;
		}
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxSetGlobalVariable", "U I",
			  (int)(uintptr_t)__builtin_return_address(0), ret, args);
	return ret;
}

int sndxSystemDestroyMutexes(void)
{
	SndxSystemState *ctx = g_sndxSystemCtx;

	if (ctx == NULL)
		return 0;
	sndxMutexDestroy(&ctx->m_renderMutex);
	sndxMutexDestroy(&ctx->m_taskPostMutex);
	sndxMutexDestroy(&ctx->m_taskPrepareMutex);
	sndxMutexDestroy(&ctx->m_updateMutex);
	sndxMutexDestroy(&ctx->m_flushMutex);
	sndxMemZero(g_sndxSystemCtx, sizeof(SndxSystemState));
	g_sndxSystemCtx = NULL;
	return 0;
}

int sndxSystemInitCore(SndxArena *arena, const SndxParamList *params)
{
	int maxRandom = 256;
	SndxSystemState *ctx;
	int ret;

	sndxParamGetInt(params, "maxRandomGenerators", 256, &maxRandom);
	if (maxRandom < 2)
		maxRandom = 2;
	else if (maxRandom > 0xFFFF)
		maxRandom = 0xFFFF;

	ctx = (SndxSystemState *)sndxArenaAlloc(arena, sizeof(SndxSystemState), 1);
	if (sndxArenaBase(arena) != NULL) {
		g_sndxSystemCtx = ctx;
		ctx->m_ownerThreadId = -1;
		ctx->m_outputReady = 0;

		ret = sndxMutexCreate(&ctx->m_flushMutex, "sce_sndx_flush");
		if (ret >= 0)
			ret = sndxMutexCreate(&g_sndxSystemCtx->m_updateMutex, "sce_sndx_update");
		if (ret >= 0)
			ret = sndxMutexCreate(&g_sndxSystemCtx->m_taskPrepareMutex,
					      "sce_sndx_task_prepare");
		if (ret >= 0)
			ret = sndxMutexCreate(&g_sndxSystemCtx->m_taskPostMutex,
					      "sce_sndx_task_post");
		if (ret >= 0)
			ret = sndxMutexCreate(&g_sndxSystemCtx->m_renderMutex, "sce_sndx_render");
		if (ret < 0) {
			sndxSystemLogLocal(ret, "c:/projects/sndx_systems/source/sndx/sndx_system.c",
					   205, "Failed to create mutexes\n");
			if (sndxArenaBase(arena) != NULL)
				sndxSystemDestroyMutexes();
			return ret;
		}
	}

	{
		SndxRandomGenNode *nodes =
			(SndxRandomGenNode *)sndxArenaAlloc(arena, (unsigned int)maxRandom * 32u, 1);
		if (nodes != NULL) {
			int i;
			g_sndxSystemCtx->m_randomGens = nodes;
			g_sndxSystemCtx->m_randomListLock = 0;
			g_sndxSystemCtx->m_randomGenCount = (unsigned int)maxRandom;
			for (i = 1; i < maxRandom; i++) {
				SndxRandomGenNode *cur = &nodes[i];
				cur->m_next = nodes[0].m_next;
				cur->m_prev = 0;
				nodes[cur->m_next].m_prev = (uint16_t)i;
				nodes[0].m_next = (uint16_t)i;
			}
		}
		if (g_sndxSystemCtx != NULL) {
			g_sndxSystemCtx->m_taskLists[0].m_count = 0;
			g_sndxSystemCtx->m_taskLists[0].m_head = &g_sndxSystemCtx->m_taskLists[0];
			g_sndxSystemCtx->m_taskLists[0].m_tail = &g_sndxSystemCtx->m_taskLists[0];
			g_sndxSystemCtx->m_taskLists[1].m_head = &g_sndxSystemCtx->m_taskLists[1];
			g_sndxSystemCtx->m_taskLists[1].m_tail = &g_sndxSystemCtx->m_taskLists[1];
			g_sndxSystemCtx->m_taskLists[1].m_count = 0;
		}
	}
	return 0;
}

static int sndxCheckSystemBuffer(int line)
{
	SndxGuardNode *node;

	if (sndxMemCmp(g_sndxGuardStart, "SNDHSNDF", 4u) != 0 ||
	    sndxMemCmp(g_sndxGuardEnd, "SNDF", 4u) != 0)
		return sndxSystemLogLocal(-12, "c:/projects/sndx_systems/source/sndx/sndx_system.c",
					  line, "System buffer has broken\n");
	node = g_sndxGuardHead;
	while (node != NULL) {
		if ((uintptr_t)node < (uintptr_t)g_sndxGuardStart ||
		    (uintptr_t)node > (uintptr_t)g_sndxGuardEnd || node->m_self != node)
			return sndxSystemLogLocal(
				-12, "c:/projects/sndx_systems/source/sndx/sndx_system.c", line,
				"System buffer has broken\n");
		node = node->m_next;
	}
	return 0;
}

int sndxSystemUpdateInternal(float deltaTime)
{
	unsigned long long startTime;
	unsigned long long workStart;
	unsigned long long endTime;
	float dt = deltaTime;
	float totalSec;
	float prepSec;
	float procSec;
	int err;

	g_sndxSystemCtx->m_updatePhase = 1;
	startTime = sceKernelGetProcessTimeWide();
	if (dt < 0.0f)
		dt = 0.0f;
	else if (dt > 1.0f)
		dt = 1.0f;

	err = sndxCheckSystemBuffer(773);
	if (err < 0)
		return err;

	if (g_sndxSystemCtx != NULL)
		sceKernelLockLwMutex(&g_sndxSystemCtx->m_updateMutex.m_work, 1u, NULL);
	g_sndxSystemCtx->m_ownerThreadId = sceKernelGetThreadId();
	g_sndxSystemCtx->m_updatePhase = 2;
	sceKernelLockLwMutex(&g_sndxSystemCtx->m_flushMutex.m_work, 1u, NULL);
	sndxSubFlush(dt);
	sceKernelUnlockLwMutex(&g_sndxSystemCtx->m_flushMutex.m_work, 1u);

	workStart = sceKernelGetProcessTimeWide();
	g_sndxSystemCtx->m_updatePhase = 3;
	sndxSubUpdateA(dt);
	g_sndxSystemCtx->m_updatePhase = 4;
	sndxSubUpdateB();
	g_sndxSystemCtx->m_updatePhase = 5;
	sndxSubUpdateC();
	g_sndxSystemCtx->m_updatePhase = 6;
	sndxSubUpdateD();
	g_sndxSystemCtx->m_updatePhase = 7;
	sndxSubUpdateE();
	g_sndxSystemCtx->m_updatePhase = 8;
	sndxResourceUpdate();

	g_sndxSystemCtx->m_ownerThreadId = -1;
	if (g_sndxSystemCtx != NULL)
		sceKernelUnlockLwMutex(&g_sndxSystemCtx->m_updateMutex.m_work, 1u);

	err = sndxCheckSystemBuffer(839);
	if (err < 0)
		return err;

	endTime = sceKernelGetProcessTimeWide();
	totalSec = (float)(endTime - startTime) * 1e-6f;
	prepSec = (float)(workStart - startTime) * 1e-6f;
	procSec = (float)(endTime - workStart) * 1e-6f;
	g_sndxSystemCtx->m_totalTime = totalSec;
	g_sndxSystemCtx->m_prepareTime = prepSec;
	g_sndxSystemCtx->m_processTime = procSec;
	g_sndxSystemCtx->m_updatePhase = 0;
	g_sndxSystemCtx->m_frameCount += 1;

	if (g_sndxProfileCallback != NULL) {
		float frames[3];
		frames[0] = totalSec * 60.0f;
		frames[1] = prepSec * 60.0f;
		frames[2] = procSec * 60.0f;
		g_sndxProfileCallback(frames, 3);
	}
	return 0;
}

int sndxSystemInitInternal(const char *params)
{
	void *mem = NULL;
	unsigned int memSize = 0;
	unsigned int paramBufSize = 0;
	void *paramCtx = NULL;
	unsigned int alignShift = 0;
	unsigned int alignUnit = 16;
	SndxArena arena;
	int prev;
	int ret;
	int flag = 0;
	unsigned int i;

	do {
		prev = (int)__ldrex((unsigned int *)&g_sndxApiCounter);
	} while (prev == -1 &&
		 __strex((unsigned int)-2, (unsigned int *)&g_sndxApiCounter) != 0);
	if (prev != -1) {
		if (prev > -3) {
			if (prev <= -2)
				return sndxSystemLogLocal(
					-6, "c:/projects/sndx_systems/source/sndx/sndx_system.c",
					477, "System is already starting now\n");
		} else if (prev > -4) {
			return sndxSystemLogLocal(
				-6, "c:/projects/sndx_systems/source/sndx/sndx_system.c", 479,
				"System is shutting down now\n");
		}
		if (prev < 0)
			return -1;
		return sndxSystemLogLocal(-2, "c:/projects/sndx_systems/source/sndx/sndx_system.c",
					  483, "System is already started\n");
	}

	sndxSystemLogInfo("=== sndx system initialize ... ===\n");
	sndxSystemLogInfo(" Built at %s %s\n", "Jul 29 2011", "11:23:30");
	ret = sndxMeasureParamsSize(params, &paramBufSize);
	if (ret < 0)
		return ret;

	{
		unsigned int alignedSize = (paramBufSize + 7u) & ~7u;
		uint8_t paramBuf[alignedSize];
		sndxParseParamsIntoBuffer(params, paramBuf, paramBufSize, &paramCtx);
	}

	sndxArenaInit(&arena, NULL);
	ret = sndxSystemInitSubsystems(&arena, paramCtx, &alignShift);
	if (ret < 0) {
		sndxSystemTermSubsystems(ret);
		g_sndxApiCounter = -1;
		return ret;
	}

	memSize = sndxArenaTotalSize(&arena);
	mem = g_sndxMalloc(memSize);
	if (mem != NULL) {
		sndxMemZero(mem, memSize);
	} else {
		sndxSystemLogLocal(-4, "c:/projects/sndx_systems/source/sndx/sndx_system.c", 72,
				   "Couldn't allocate memory (%d)\n", memSize);
		sndxSystemTermSubsystems(-4);
		g_sndxApiCounter = -1;
		return -4;
	}

	for (i = 1; i < 32u; i++) {
		if (((alignUnit - 1u) & ((1u << i) - 1u)) == (alignUnit - 1u))
			break;
	}
	alignShift = i;
	sndxArenaInit(&arena, mem);
	ret = sndxSystemInitSubsystems(&arena, paramCtx, &alignShift);
	if (ret < 0) {
		sndxSystemTermSubsystems(ret);
		g_sndxFree(mem);
		g_sndxApiCounter = -1;
		return ret;
	}

	g_sndxSystemMemBase = mem;
	g_sndxSystemMemSize = memSize;
	sndxSystemLogInfo(" Initialized sub systems\n");

	for (i = 0; i < 15u; i++) {
		int layout = s_defaultSpeakerLayout[i];
		if (layout >= 0 && layout < 16) {
			g_sndxSystemCtx->m_speakerLayout[i] = layout;
			sndxEngineFlushState();
		} else {
			sndxSystemLogLocal(-7, "c:/projects/sndx_systems/source/sndx/sndx_system.c",
					   1052,
					   "Invalid output speaker layout parameter (%d,%d)\n", i,
					   layout);
		}
	}

	for (i = 0; i < 16u; i++)
		sndxSystemSetSpeakerConfig(i, g_sndxChannelConfigs[i], s_defaultChannelCounts[i]);

	sndxParamGetInt(paramCtx, "isSkipSetOutputMode", 0, &flag);
	if (flag != 0) {
		sndxSystemLogInfo(" Skipped : set output mode\n");
	} else {
		sceSndxSetOutputMode(1);
		sndxSystemLogInfo(" Set output mode (%d)\n", g_sndxSystemCtx->m_outputMode);
	}

	sndxParamGetInt(paramCtx, "isSkipStartAudioOut", 0, &flag);
	if (flag != 0) {
		sndxSystemLogInfo(" Skipped : start audio out service\n");
	} else {
		ret = sndxAudioOutStart(paramCtx);
		if (ret < 0) {
			sndxSystemTermSubsystems(ret);
			g_sndxFree(mem);
			g_sndxApiCounter = -1;
			return ret;
		}
		sndxSystemLogInfo(" Started audio out service\n");
	}

	ret = sndxParamCheckUnknown(paramCtx);
	if (ret < 0)
		return ret;

	sndxSystemLogInfo(" Allocated system memory %p-%p(%d[byte])\n", g_sndxSystemMemBase,
			  (void *)((uintptr_t)g_sndxSystemMemBase + g_sndxSystemMemSize - 1u),
			  g_sndxSystemMemSize);
	sndxSystemLogInfo("=== ... sndx system initialize ===\n");
	g_sndxApiCounter = 0;
	return 0;
}

extern void sndxPerfDispatch(int kind);

int sndxPerfEnterPhase(int phase)
{
	g_sndxSystemCtx->m_renderPhase = phase;
	return phase;
}

void sndxPerfUpdateA(int phase)
{
	(void)phase;
	sndxPerfDispatch(0);
	if (&g_sndxSystemCtx->m_renderMutex != NULL)
		sceKernelLockLwMutex(&g_sndxSystemCtx->m_renderMutex.m_work, 1, NULL);
}

void sndxPerfUpdateB(int phase)
{
	(void)phase;
	if (&g_sndxSystemCtx->m_renderMutex != NULL)
		sceKernelUnlockLwMutex(&g_sndxSystemCtx->m_renderMutex.m_work, 1);
	sndxPerfDispatch(1);
}

void sndxPerfRecordLoad(unsigned int sampleRate, unsigned int numGrains, float elapsedSec)
{
	SndxSystemState *ctx = g_sndxSystemCtx;

	ctx->m_renderFrameCount++;
	ctx->m_renderLoadTime = elapsedSec;
	if (g_sndxProfileCallback != NULL) {
		float ratio = elapsedSec / ((float)numGrains / (float)sampleRate);
		g_sndxProfileCallback(&ratio, 1);
	}
}

typedef struct SndxPerfNode {
	struct SndxPerfNode *m_next;
	struct SndxPerfNode *m_prev;
	struct SndxPerfNode *m_owner;
	uint32_t m_nodeMeta;
	void (*m_callback)(void *arg);
	void *m_arg;
} SndxPerfNode;

void sndxPerfDispatch(int kind)
{
	SndxSystemState *ctx = g_sndxSystemCtx;
	SndxMutex *mtx = (kind == 0) ? &ctx->m_taskPrepareMutex : &ctx->m_taskPostMutex;
	SndxPerfNode *head = (SndxPerfNode *)ctx->m_taskLists[kind].m_tail;
	SndxPerfNode *node;

	if (mtx != NULL)
		sceKernelLockLwMutex(&mtx->m_work, 1, NULL);

	node = head->m_owner;
	while (node != NULL) {
		node->m_callback(node->m_arg);
		node = node->m_prev->m_owner;
	}

	if (mtx != NULL)
		sceKernelUnlockLwMutex(&mtx->m_work, 1);
}

int sndxCategoryInit(SndxArena *arena, void *params, unsigned int *outAlignShift)
{
	(void)arena;
	(void)params;
	(void)outAlignShift;
	return 0;
}

int sndxCategoryTerm(void)
{
	return 0;
}

typedef struct SndxSubsystemEntry {
	char m_tag[4];
	int (*m_init)(SndxArena *arena, void *params, unsigned int *outAlignShift);
	int (*m_term)(void);
} SndxSubsystemEntry;

extern int sndxEngineSubsystemInit(SndxArena *arena, void *params, unsigned int *outAlignShift);
extern int sndxEngineSubsystemTerm(void);
extern int sndxBussFxInit(SndxArena *arena, void *params, unsigned int *outAlignShift);
extern int sndxBussFxTerm(void);
extern int sndxStreamSubsystemInit(SndxArena *arena, void *params, unsigned int *outAlignShift);
extern int sndxStreamSubsystemTerm(void);
extern int sndxResourceInit(SndxArena *arena, void *params, unsigned int *outAlignShift);
extern int sndxResourceTerm(void);
extern int sndxCategoryInit(SndxArena *arena, void *params, unsigned int *outAlignShift);
extern int sndxCategoryTerm(void);
extern int sndxInstanceSubsystemInit(SndxArena *arena, void *params, unsigned int *outAlignShift);
extern int sndxInstanceSubsystemTerm(void);
extern int sndxPlayerSubsystemInit(SndxArena *arena, void *params, unsigned int *outAlignShift);
extern int sndxPlayerSubsystemTerm(void);

static const SndxSubsystemEntry s_sndxSubsystems[] = {
	{ { 'C', 'O', 'R', 'E' }, sndxSystemInitCore, sndxSystemDestroyMutexes },
	{ { 'E', 'N', 'G', 'N' }, sndxEngineSubsystemInit, sndxEngineSubsystemTerm },
	{ { 'B', 'S', 'F', 'X' }, sndxBussFxInit, sndxBussFxTerm },
	{ { 'S', 'T', 'R', 'M' }, sndxStreamSubsystemInit, sndxStreamSubsystemTerm },
	{ { 'R', 'E', 'S', 'O' }, sndxResourceInit, sndxResourceTerm },
	{ { 'C', 'A', 'T', 'E' }, sndxCategoryInit, sndxCategoryTerm },
	{ { 'I', 'N', 'S', 'T' }, sndxInstanceSubsystemInit, sndxInstanceSubsystemTerm },
	{ { 'P', 'L', 'Y', 'R' }, sndxPlayerSubsystemInit, sndxPlayerSubsystemTerm },
	{ { 0, 0, 0, 0 }, NULL, NULL }
};

int sndxSystemInitSubsystems(SndxArena *arena, void *params, unsigned int *outAlignShift)
{
	void *headTag;
	void *tailTag;
	int i;

	headTag = sndxArenaAlloc(arena, 4, 0);
	if (headTag != NULL) {
		sndxMemMove(headTag, "SNDHSNDF", 4);
		g_sndxGuardStart = headTag;
	}

	for (i = 0; s_sndxSubsystems[i].m_init != NULL; i++) {
		SndxGuardNode *node = (SndxGuardNode *)sndxArenaAllocAligned(arena, 16, 16, 1);
		int ret = s_sndxSubsystems[i].m_init(arena, params, outAlignShift);
		if (ret < 0) {
			if (sndxArenaBase(arena) != NULL) {
				while (i > 0) {
					i--;
					s_sndxSubsystems[i].m_term();
				}
			}
			return ret;
		}
		if (node != NULL) {
			sndxMemMove(node->m_tag, s_sndxSubsystems[i].m_tag, 4);
			node->m_self = node;
			node->m_size = sndxArenaAlignedDiff(arena, node);
			node->m_next = g_sndxGuardHead;
			g_sndxGuardHead = node;
		}
	}

	tailTag = sndxArenaAlloc(arena, 4, 0);
	if (tailTag != NULL) {
		sndxMemMove(tailTag, "SNDF", 4);
		g_sndxGuardEnd = tailTag;
	}
	return 0;
}

static inline void sndxSystemTermSubsystems(int err)
{
	int count = 0;

	(void)err;
	while (s_sndxSubsystems[count].m_term != NULL)
		count++;
	while (count > 0) {
		count--;
		s_sndxSubsystems[count].m_term();
	}
	g_sndxGuardHead = NULL;
	g_sndxGuardStart = NULL;
	g_sndxGuardEnd = NULL;
}

typedef struct SndxSpeakerConfigInput {
	unsigned int m_speakerId;
	int m_channelId;
	float m_angle;
	float m_gain;
} SndxSpeakerConfigInput;

typedef struct SndxSortedSpeakerEntry {
	uint8_t m_speakerId;
	uint8_t m_channelId;
	int8_t m_sign;
	uint8_t m_reserved;
	int16_t m_angleQ12;
	uint16_t m_gainQ14;
} SndxSortedSpeakerEntry;

static const uint8_t s_defaultSpeakerHeader[4] = { 0xAB, 0xFE, 0x55, 0x01 };

int sndxSystemSetSpeakerConfig(unsigned int layoutId, const void *configPtr, int count)
{
	const SndxSpeakerConfigInput *entries = (const SndxSpeakerConfigInput *)configPtr;
	SndxSortedSpeakerEntry sorted[18];
	SndxSortedSpeakerEntry *table;
	unsigned int sortedCount = 0;
	int i;

	if (layoutId >= 16u)
		return sndxSystemLogLocal(-7, "c:/projects/sndx_systems/source/sndx/sndx_system.c",
					  1100, "Unknown speaker layout ID (%d)\n", layoutId);
	if ((unsigned int)count >= 9u)
		return sndxSystemLogLocal(-7, "c:/projects/sndx_systems/source/sndx/sndx_system.c",
					  1107, "Out of range number of speakers (%d)\n", count);

	sndxMemMove(g_sndxSystemCtx->m_speakerAngles[layoutId], s_defaultSpeakerHeader, 4);

	for (i = 0; i < count; i++) {
		unsigned int speakerId = entries[i].m_speakerId;
		int channelId = entries[i].m_channelId;
		float angle = entries[i].m_angle;
		float gain = entries[i].m_gain;
		float clamped;
		float absGain;
		int8_t sign;

		if (speakerId > 8u || channelId < -1 || channelId > 7 || speakerId == 3u)
			return sndxSystemLogLocal(
				-7, "c:/projects/sndx_systems/source/sndx/sndx_system.c", 1130,
				"Invalid speaker ID (%d)\n", speakerId);
		if (angle < -360.0f || angle > 360.0f)
			return sndxSystemLogLocal(
				-7, "c:/projects/sndx_systems/source/sndx/sndx_system.c", 1137,
				"Out of range speaker angle (%f)\n", (double)angle);

		if (channelId >= 0) {
			clamped = (gain < -1.0f) ? -1.0f : ((gain > 1.0f) ? 1.0f : gain);
			absGain = (clamped < 0.0f) ? -clamped : clamped;
			sign = (gain > 0.0f) ? 1 : -1;

			sorted[sortedCount].m_speakerId = (uint8_t)speakerId;
			sorted[sortedCount].m_channelId = (uint8_t)channelId;
			sorted[sortedCount].m_sign = sign;
			sorted[sortedCount].m_reserved = 0;
			sorted[sortedCount].m_angleQ12 =
				(int16_t)((int)((angle / 360.0f) * 4096.0f) & 0x1FFF);
			sorted[sortedCount].m_gainQ14 = (uint16_t)(int)(absGain * 16384.0f);
			sortedCount++;

			if (angle >= 0.0f) {
				int j;
				int found = 0;
				for (j = 0; j < count; j++) {
					if (entries[j].m_angle == angle - 360.0f) {
						found = 1;
						break;
					}
				}
				if (!found) {
					sorted[sortedCount].m_speakerId = (uint8_t)speakerId;
					sorted[sortedCount].m_channelId = (uint8_t)channelId;
					sorted[sortedCount].m_sign = sign;
					sorted[sortedCount].m_reserved = 0;
					sorted[sortedCount].m_angleQ12 =
						(int16_t)((int)(((angle + 360.0f) / 360.0f) * 4096.0f) & 0x1FFF);
					sorted[sortedCount].m_gainQ14 =
						(uint16_t)(int)(absGain * 16384.0f);
					sortedCount++;
				}
			} else {
				int j;
				int found = 0;
				for (j = 0; j < count; j++) {
					if (entries[j].m_angle == angle + 360.0f) {
						found = 1;
						break;
					}
				}
				if (!found) {
					sorted[sortedCount].m_speakerId = (uint8_t)speakerId;
					sorted[sortedCount].m_channelId = (uint8_t)channelId;
					sorted[sortedCount].m_sign = sign;
					sorted[sortedCount].m_reserved = 0;
					sorted[sortedCount].m_angleQ12 =
						(int16_t)((int)(((angle + 360.0f) / 360.0f) * 4096.0f) & 0x1FFF);
					sorted[sortedCount].m_gainQ14 =
						(uint16_t)(int)(absGain * 16384.0f);
					sortedCount++;
				}
			}
		}

		g_sndxSystemCtx->m_speakerAngles[layoutId][speakerId] =
			(int16_t)(int)((angle / 360.0f) * 4096.0f);
	}

	sndxSortArray(sorted, sortedCount, sizeof(sorted[0]), sndxSpeakerAngleCmp);
	table = (SndxSortedSpeakerEntry *)g_sndxSystemCtx->m_sortedSpeakers[layoutId];
	table[0] = sorted[sortedCount - 1u];
	table[0].m_angleQ12 = (int16_t)(table[0].m_angleQ12 - 0x2000);
	for (i = 0; i < (int)sortedCount; i++)
		table[i + 1] = sorted[i];
	table[sortedCount + 1] = sorted[0];
	table[sortedCount + 1].m_angleQ12 = (int16_t)(table[sortedCount + 1].m_angleQ12 + 0x2000);
	g_sndxSystemCtx->m_speakerCounts[layoutId] = sortedCount + 2u;
	return 0;
}

int sndxSpeakerAngleCmp(const void *a, const void *b)
{
	const SndxSortedSpeakerEntry *lhs = (const SndxSortedSpeakerEntry *)a;
	const SndxSortedSpeakerEntry *rhs = (const SndxSortedSpeakerEntry *)b;

	return (int)lhs->m_angleQ12 - (int)rhs->m_angleQ12;
}

typedef struct SndxVoicePool {
	int m_kind;                 /* 0x00 */
	void *m_slots;              /* 0x04 */
	unsigned int m_elemSize;    /* 0x08 */
	unsigned int m_count;       /* 0x0C */
	unsigned int m_unusedMeta;  /* 0x10 */
	int m_mode;                 /* 0x14 */
	unsigned int m_usedCount;   /* 0x18 */
	unsigned int m_allocCursor; /* 0x1C */
	uint16_t m_groupHead[32];   /* 0x20 (64B) */
	uint16_t m_groupLimit[32];  /* 0x60 (64B) */
} SndxVoicePool;

typedef struct SndxVoicePoolSlot {
	uint32_t m_slotMeta;        /* 0x00 */
	uint16_t m_index;           /* 0x04 */
	uint16_t m_slotAlign;       /* 0x06 */
	SndxVoicePool *m_pool;      /* 0x08 */
} SndxVoicePoolSlot;

void *sndxVoicePoolCreate(SndxArena *arena, int kind, unsigned int elemSize,
			  unsigned int count, int mode)
{
	SndxVoicePool *pool = (SndxVoicePool *)sndxArenaAlloc(arena, sizeof(*pool), 1);
	uint8_t *slots = (uint8_t *)sndxArenaAlloc(arena, count * elemSize, 1);
	unsigned int i;

	if (slots != NULL) {
		for (i = 0; i < count; i++) {
			SndxVoicePoolSlot *slot = (SndxVoicePoolSlot *)(slots + i * 112);
			slot->m_pool = pool;
			slot->m_index = (uint16_t)(uint8_t)i;
		}
	}
	if (pool != NULL) {
		pool->m_kind = kind;
		pool->m_slots = slots;
		pool->m_elemSize = elemSize;
		pool->m_count = count;
		pool->m_mode = mode;
		pool->m_allocCursor = 0;
		for (i = 0; i < 32u; i++) {
			pool->m_groupHead[i] = 0;
			pool->m_groupLimit[i] = (uint16_t)(count - 1u);
		}
		pool->m_usedCount = 0;
	}
	return pool;
}

extern int sndxRandNext(unsigned int *state);

/* 0x8109cc1c */
int sndxRandInt(void)
{
	return sndxRandNext((unsigned int *)&g_sndxSystemCtx->m_randomSeed);
}

typedef struct SndxWaveTimer {
	struct SndxWaveTimer *m_next;
	struct SndxWaveTimer *m_prev;
	struct SndxWaveTimer *m_self;
	unsigned int m_bucket;
	int (*m_callback)(void *);
	void *m_arg;
} SndxWaveTimer;

typedef struct SndxTimerBucket {
	uint8_t m_pad[0x58];
	uint32_t m_hasSema;    /* 0x58 */
	uint32_t m_unused;     /* 0x5C */
	SceUID m_semaId;       /* 0x60 */
} SndxTimerBucket;

/* 0x8109cc30 */
int sndxWaveTimerInit(SndxWaveTimer *timer, unsigned int bucket,
		      int (*cb)(void *), void *arg)
{
	timer->m_next = timer;
	timer->m_prev = timer;
	timer->m_self = timer;
	timer->m_bucket = bucket;
	timer->m_callback = cb;
	timer->m_arg = arg;
	return 0;
}

/* 0x8109cc44 */
int sndxWaveTimerStart(SndxWaveTimer *timer)
{
	unsigned int bucket = timer->m_bucket;
	uint8_t *sys;
	SndxTimerBucket *tb;
	SndxWaveTimer *head;

	if (bucket >= 2u)
		return -7;
	sys = (uint8_t *)g_sndxSystemCtx;
	tb = (SndxTimerBucket *)(sys + bucket * 40u);
	if (tb != (SndxTimerBucket *)(intptr_t)-88) {
		SceLibKernel_A7819967(&tb->m_semaId, 1, NULL);
		bucket = timer->m_bucket;
		sys = (uint8_t *)g_sndxSystemCtx;
	}
	head = (SndxWaveTimer *)(sys + bucket * 12u + 0xD0u);
	if (timer->m_next != timer) {
		timer->m_next->m_prev = timer->m_prev;
		timer->m_prev->m_next = timer->m_next;
	}
	timer->m_next = head->m_next;
	timer->m_prev = head;
	timer->m_next->m_prev = timer;
	timer->m_prev->m_next = timer;
	tb = (SndxTimerBucket *)(sys + bucket * 40u);
	if (tb != (SndxTimerBucket *)(intptr_t)-88)
		SceLibKernel_499EA781(&tb->m_semaId, 1);
	return 0;
}

/* 0x8109ccd0 */
int sndxWaveTimerStop(SndxWaveTimer *timer)
{
	unsigned int bucket = timer->m_bucket;
	uint8_t *sys;
	SndxTimerBucket *tb;

	if (bucket >= 2u)
		return -7;
	sys = (uint8_t *)g_sndxSystemCtx;
	tb = (SndxTimerBucket *)(sys + bucket * 40u);
	if (tb != (SndxTimerBucket *)(intptr_t)-88) {
		SceLibKernel_A7819967(&tb->m_semaId, 1, NULL);
		bucket = timer->m_bucket;
		sys = (uint8_t *)g_sndxSystemCtx;
	}
	if (timer->m_next != timer) {
		timer->m_next->m_prev = timer->m_prev;
		timer->m_prev->m_next = timer->m_next;
		timer->m_prev = timer;
		timer->m_next = timer;
	}
	tb = (SndxTimerBucket *)(sys + bucket * 40u);
	if (tb != (SndxTimerBucket *)(intptr_t)-88)
		SceLibKernel_499EA781(&tb->m_semaId, 1);
	return 0;
}

typedef struct SndxSeqRandEntry {
	uint16_t m_prev;
	uint16_t m_next;
	uint32_t m_keyA;
	uint32_t m_keyB;
	uint8_t m_mode;
	uint8_t m_remaining;
	uint16_t m_lastVal;
	uint8_t m_usedBits[14];
	uint8_t m_pad[2];
} SndxSeqRandEntry;

/* 0x8109d226 */
unsigned int sndxSeqCalcRandom(uint32_t keyA, uint32_t keyB, int mode, unsigned int range)
{
	SndxSystemState *sys;
	unsigned int *lock;
	SndxSeqRandEntry *table;
	SndxSeqRandEntry *entry = NULL;
	uint16_t idx;
	unsigned int result = 0;

	if (range <= 1u)
		return 0;
	sys = g_sndxSystemCtx;
	if (mode == 0)
		return (unsigned int)sndxRandNext((unsigned int *)&sys->m_randomSeed) % range;

	lock = &sys->m_randomListLock;
	sndxSpinLockU32(lock);
	if (mode == 1 && range > 0x70u)
		mode = 2;
	table = (SndxSeqRandEntry *)sys->m_randomGens;
	idx = table[0].m_next;
	while (idx != 0) {
		entry = &table[idx];
		if (entry->m_keyA == 0) {
			idx = 0;
			break;
		}
		if (entry->m_keyA == keyA && entry->m_keyB == keyB)
			break;
		idx = entry->m_next;
	}
	if (idx == 0) {
		idx = table[0].m_prev;
		entry = &table[idx];
	}
	if (entry->m_keyA != keyA || entry->m_mode != (uint8_t)mode) {
		uint16_t initVal = 0;
		entry->m_keyA = keyA;
		entry->m_keyB = keyB;
		entry->m_mode = (uint8_t)mode;
		entry->m_remaining = 0;
		if (mode != 3)
			initVal = (uint16_t)((unsigned int)sndxRandNext((unsigned int *)&sys->m_randomSeed) % range);
		entry->m_lastVal = initVal;
	}
	if (entry->m_mode == 1) {
		if (entry->m_remaining != 0) {
			int pick = sndxRandNext((unsigned int *)&sys->m_randomSeed) % (int)entry->m_remaining;
			unsigned int byteIdx;
			unsigned int bitIdx;
			int picked = 0;
			for (byteIdx = 0; byteIdx < 14u && !picked; ++byteIdx) {
				for (bitIdx = 0; bitIdx < 8u; ++bitIdx) {
					uint8_t mask = (uint8_t)(1u << bitIdx);
					if ((entry->m_usedBits[byteIdx] & mask) == 0 && pick-- == 0) {
						entry->m_usedBits[byteIdx] |= mask;
						result = (byteIdx << 3) | bitIdx;
						entry->m_lastVal = (uint16_t)result;
						--entry->m_remaining;
						picked = 1;
						break;
					}
				}
			}
		} else {
			unsigned int nextVal = (entry->m_lastVal +
				((unsigned int)sndxRandNext((unsigned int *)&sys->m_randomSeed) % (range - 1u)) + 1u) % range;
			entry->m_remaining = (uint8_t)(range - 1u);
			entry->m_lastVal = (uint16_t)nextVal;
			sndxMemZero(entry->m_usedBits, 14);
			entry->m_usedBits[nextVal >> 3] |= (uint8_t)(1u << (nextVal & 7u));
			result = nextVal;
		}
	} else if (entry->m_mode == 2) {
		result = (entry->m_lastVal +
			((unsigned int)sndxRandNext((unsigned int *)&sys->m_randomSeed) % (range - 1u)) + 1u) % range;
		entry->m_lastVal = (uint16_t)result;
	} else if (entry->m_mode == 3) {
		result = (entry->m_lastVal + 1u) % range;
		entry->m_lastVal = (uint16_t)result;
	}
	table[entry->m_prev].m_next = entry->m_next;
	table[entry->m_next].m_prev = entry->m_prev;
	entry->m_prev = 0;
	entry->m_next = table[0].m_next;
	table[0].m_next = idx;
	table[entry->m_next].m_prev = idx;
	sndxSpinUnlockU32(lock);
	return result;
}

extern float sndxCalcSineQ14(unsigned int angle);

typedef struct SndxChannelVolQuery {
	int m_mode;                    /* 0x00 */
	unsigned int m_channelCount;   /* 0x04 */
	float m_gain;                  /* 0x08 */
	float m_lfeScale;              /* 0x0C */
	float m_lfeBase;               /* 0x10 */
	int m_baseAngle;               /* 0x14 */
	int m_spread;                  /* 0x18 */
	uint32_t m_reserved;           /* 0x1C */
	const SndxSortedSpeakerEntry *m_overrideEntries; /* 0x20 */
	unsigned int m_overrideCount;  /* 0x24 */
} SndxChannelVolQuery;

/* 0x8109ced4 */
static void sndxCalcChannelVolumeEntry(const SndxSortedSpeakerEntry *entries,
				       unsigned int count, int16_t rawAngle,
				       float *outVols, float gain, float *outWeights)
{
	const SndxSortedSpeakerEntry *lo = entries;
	const SndxSortedSpeakerEntry *hi = entries + 1;
	int16_t loAngle = lo->m_angleQ12;
	int wrapped = (int)(rawAngle & 0x1FFF);
	unsigned int limit = count - 1u;
	unsigned int i;
	int interpQ14;
	float loGain, hiGain;
	float loVol, hiVol;

	for (i = 0; i < limit; ++i) {
		if (loAngle <= wrapped && wrapped <= hi->m_angleQ12)
			break;
		loAngle = hi->m_angleQ12;
		++lo;
		++hi;
	}
	interpQ14 = ((wrapped - loAngle) << 14) / (hi->m_angleQ12 - loAngle);
	loGain = sndxCalcSineQ14((unsigned int)(0x4000 - interpQ14)) *
		 ((float)(int16_t)lo->m_gainQ14 * (1.0f / 16384.0f));
	hiGain = sndxCalcSineQ14((unsigned int)interpQ14) *
		 ((float)(int16_t)hi->m_gainQ14 * (1.0f / 16384.0f));
	loVol = outVols[(int8_t)lo->m_channelId] + loGain * gain;
	outVols[(int8_t)lo->m_channelId] = (loVol < 1.0f) ? loVol : 1.0f;
	hiVol = outVols[(int8_t)hi->m_channelId] + hiGain * gain;
	outVols[(int8_t)hi->m_channelId] = (hiVol < 1.0f) ? hiVol : 1.0f;
	if (outWeights != NULL) {
		outWeights[(int8_t)lo->m_channelId] *= (float)lo->m_sign;
		outWeights[(int8_t)hi->m_channelId] *= (float)hi->m_sign;
	}
}

/* 0x8109d012 */
void sndxCalcChannelVolumes(const void *queryPtr, unsigned int channelIdx, float *outVols)
{
	const SndxChannelVolQuery *query = (const SndxChannelVolQuery *)queryPtr;
	SndxSystemState *sys = g_sndxSystemCtx;
	int mode = query->m_mode;
	const SndxSortedSpeakerEntry *table;
	unsigned int tableCount;
	unsigned int spkCount;
	const SndxSortedSpeakerEntry *sorted;
	float weights[8];
	unsigned int i;

	if (mode < 0)
		mode = sys->m_speakerLayout[sys->m_outputMode];
	spkCount = sys->m_speakerCounts[mode];
	sorted = (const SndxSortedSpeakerEntry *)sys->m_sortedSpeakers[mode];
	sndxMemZero(outVols, 32);
	outVols[3] = query->m_lfeBase;
	for (i = 0; i < 8u; ++i)
		weights[i] = 1.0f;
	if (query->m_overrideEntries != NULL) {
		table = query->m_overrideEntries;
		tableCount = query->m_overrideCount;
	} else {
		table = (const SndxSortedSpeakerEntry *)g_sndxChannelConfigs[query->m_channelCount];
		tableCount = query->m_channelCount;
	}
	for (i = 0; i < tableCount; ++i) {
		const SndxSortedSpeakerEntry *entry = &table[i];
		if ((unsigned int)entry->m_speakerId == channelIdx) {
			if (entry->m_channelId == 3u) {
				float val = outVols[3] + query->m_lfeScale *
					    ((float)(int16_t)entry->m_gainQ14 * (1.0f / 16384.0f));
				outVols[3] += (val < 1.0f) ? val : 1.0f;
			} else {
				int angle = query->m_baseAngle +
					    sys->m_speakerAngles[mode][entry->m_channelId] +
					    entry->m_angleQ12;
				int spread = query->m_spread;
				if (spread == 0x4000) {
					sndxCalcChannelVolumeEntry(sorted, spkCount, (int16_t)angle,
								   outVols, query->m_gain, weights);
				} else if (spread == -0x4000) {
					sndxCalcChannelVolumeEntry(sorted, spkCount,
								   (int16_t)(angle + 0x800),
								   outVols, query->m_gain, weights);
				} else {
					int half = (0x4000 - spread) >> 1;
					float gA = query->m_gain *
						   sndxCalcSineQ14((unsigned int)(0x4000 - half));
					float gB = query->m_gain *
						   sndxCalcSineQ14((unsigned int)half);
					float *wA = (spread >= 0) ? weights : NULL;
					float *wB = (spread >= 0) ? NULL : weights;
					sndxCalcChannelVolumeEntry(sorted, spkCount, (int16_t)angle,
								   outVols, gA, wA);
					sndxCalcChannelVolumeEntry(sorted, spkCount,
								   (int16_t)(angle + 0x800),
								   outVols, gB, wB);
				}
			}
		}
	}
	for (i = 0; i < 8u; i += 2u) {
		outVols[i] *= weights[i];
		outVols[i + 1u] *= weights[i + 1u];
	}
}
