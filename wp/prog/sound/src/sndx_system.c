#include "sndx_system.h"

#include "sndx_helpers.h"

#include <stdarg.h>
#include <stdlib.h>

typedef struct SndxGuardNode {
	uint8_t m_tag[8];
	struct SndxGuardNode *m_self;
	struct SndxGuardNode *m_next;
} SndxGuardNode;

extern void sndxMemZero(void *dst, unsigned int size);
extern int sndxMemCmp(const void *a, const void *b, unsigned int size);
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
extern void sndxSystemTermSubsystems(int err);
extern void sndxSystemSetSpeakerConfig(unsigned int index, const void *config, int count);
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

extern const void *g_sndxChannelConfigs[16];
extern void (*g_sndxProfileCallback)(const float *times, int count);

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

void sndxLockSystem(void)
{
	if (g_sndxSystemCtx != NULL)
		sceKernelLockLwMutex(&g_sndxSystemCtx->m_renderMutex.m_work, 1, NULL);
}

void sndxUnlockSystem(void)
{
	if (g_sndxSystemCtx != NULL)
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

int sndxCategoryInit(void)
{
	return 0;
}

int sndxCategoryTerm(void)
{
	return 0;
}
