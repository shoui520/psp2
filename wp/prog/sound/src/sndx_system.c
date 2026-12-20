#include "sndx_system.h"

#include "sndx_helpers.h"

#include <stdarg.h>
#include <stdlib.h>

extern void sndxMemZero(void *dst, unsigned int size);
extern int sndxLogOutput(int channel, int level, int err, const char *file, int line,
			 const char *fmt, va_list args);
extern int wpSndxLog(int channel, const char *func, const char *fmt, int lr, int result,
		     void *argsPtr);
extern int sndxSystemUpdateInternal(float deltaTime);
extern int sndxSystemInitInternal(const char *params);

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
			g_sndxSystemCtx->m_listA.m_count = 0;
			g_sndxSystemCtx->m_listA.m_head = &g_sndxSystemCtx->m_listA;
			g_sndxSystemCtx->m_listA.m_tail = &g_sndxSystemCtx->m_listA;
			g_sndxSystemCtx->m_listB.m_head = &g_sndxSystemCtx->m_listB;
			g_sndxSystemCtx->m_listB.m_tail = &g_sndxSystemCtx->m_listB;
			g_sndxSystemCtx->m_listB.m_count = 0;
		}
	}
	return 0;
}
