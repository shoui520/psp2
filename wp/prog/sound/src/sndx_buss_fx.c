#include "sndx_helpers.h"

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

typedef struct SndxFxDesc {
	unsigned int m_stage;
	const char *m_typeName;
	const char *m_params;
} SndxFxDesc;

typedef struct SndxBussFxSetupParam {
	unsigned int m_bussCount;
	const unsigned int *m_bussIds;
	unsigned int m_fxCount;
	const SndxFxDesc *m_fxDescs;
} SndxBussFxSetupParam;

typedef struct SndxBussPatchItem {
	const char *m_name;
	unsigned int m_bussId;
} SndxBussPatchItem;

typedef struct SndxFxPatchItem {
	const char *m_name;
	unsigned int m_fxIndex;
	unsigned int m_mode;
	const char *m_params;
	unsigned int m_sendCount;
	const void *m_sends;
} SndxFxPatchItem;

typedef struct SndxBussFxPatchParam {
	unsigned int m_stage;
	const char *m_name;
	const char *m_description;
	unsigned int m_bussPatchCount;
	const SndxBussPatchItem *m_bussPatches;
	unsigned int m_fxPatchCount;
	const SndxFxPatchItem *m_fxPatches;
	unsigned int m_masterMode;
	const char *m_masterParams;
} SndxBussFxPatchParam;

typedef struct SndxBussFxContext {
	int m_resourceHandle;
	void *m_engineHandle;
	char **m_bussNames;
	unsigned int m_maxBussId;
	unsigned int m_bussCount;
	unsigned int m_patchedBussCount;
	char **m_fxNames[2];
	unsigned int m_fxCount[2];
	unsigned int m_patchedFxCount[2];
	void *m_buffer;
	unsigned int m_bufferSize;
} SndxBussFxContext;

int g_sndxApiCounter = -1;
unsigned int g_sndxApiFlags = 7;
int g_sndxLogErrState = -1;
int g_sndxLogState = -1;

SndxBussFxContext *g_sndxBussFxCtx = NULL;
static const char s_emptyName[] = "";

extern void sndxMemZero(void *dst, unsigned int size);
extern char *sndxStrCopyN(char *dst, int dstSize, const char *src);
extern void sndxLockSystem(void);
extern void sndxUnlockSystem(void);
extern void sndxLogOutput(int level, int kind, int err, const char *file, int line, const char *fmt,
			  va_list args);
extern int wpSndxLog(int mode, const char *func, const char *fmt, int lr, int result, int *args);

extern int sndxEngineBussFxCreate(SndxArena *arena, const SndxBussFxSetupParam *param,
				  void **outHandle);
extern void sndxEngineBussFxDestroy(void *engineHandle);
extern int sndxEngineBussFxUnpatchStage(void *engineHandle, unsigned int stage);
extern int sndxEngineBussFxPatch(void *engineHandle, const SndxBussFxPatchParam *patch);

extern int sndxResourceAcquire(int handle, void **outRes);
extern void sndxResourceLock(void *res);
extern void sndxResourceUnlock(void *res);
extern void sndxResourceRelease(void *res);
extern int sndxResourceGetBussFxSetup(void *res, SndxBussFxSetupParam *outParam,
				      unsigned int *outSize);
extern int sndxResourceFindBussFxPatch(void *res, const char *name);
extern int sndxResourceGetBussFxPatch(void *res, int index, SndxBussFxPatchParam *outPatch,
				      unsigned int *outSize);

static int sndxBussFxLogLocal(int err, const char *file, int line, const char *fmt, ...)
{
	va_list args;

	va_start(args, fmt);
	if ((g_sndxApiFlags & 1u) != 0 || g_sndxLogErrState != 0)
		sndxLogOutput(0, 1, err, file, line, fmt, args);
	va_end(args);
	return err;
}

__attribute__((noinline)) static int sndxBussFxReset(void **outBuf, unsigned int *outSize)
{
	unsigned int stage;

	if (outBuf != NULL)
		*outBuf = NULL;
	if (outSize != NULL)
		*outSize = 0;
	if (g_sndxBussFxCtx == NULL)
		return -3;

	sndxLockSystem();
	if (g_sndxBussFxCtx->m_engineHandle != NULL) {
		for (stage = 0; stage < 2; stage++) {
			if (g_sndxBussFxCtx == NULL)
				continue;
			if (stage >= 2) {
				sndxBussFxLogLocal(
					-7, "c:/projects/sndx_systems/source/sndx/sndx_buss_fx.c",
					499, "Invalid Buss/FX stage (%d)\n", stage);
				continue;
			}
			sndxLockSystem();
			if (g_sndxBussFxCtx->m_patchedFxCount[stage] != 0) {
				sndxEngineBussFxUnpatchStage(g_sndxBussFxCtx->m_engineHandle, stage);
				g_sndxBussFxCtx->m_patchedFxCount[stage] = 0;
			}
			sndxUnlockSystem();
		}

		sndxEngineBussFxDestroy(g_sndxBussFxCtx->m_engineHandle);
		if (outBuf != NULL)
			*outBuf = g_sndxBussFxCtx->m_buffer;
		if (outSize != NULL)
			*outSize = g_sndxBussFxCtx->m_bufferSize;

		g_sndxBussFxCtx->m_resourceHandle = -1;
		g_sndxBussFxCtx->m_engineHandle = NULL;
		g_sndxBussFxCtx->m_maxBussId = 0;
		g_sndxBussFxCtx->m_bussCount = 1;
		g_sndxBussFxCtx->m_patchedBussCount = 0;
		g_sndxBussFxCtx->m_fxNames[0] = NULL;
		g_sndxBussFxCtx->m_fxNames[1] = NULL;
		g_sndxBussFxCtx->m_fxCount[0] = 0;
		g_sndxBussFxCtx->m_fxCount[1] = 0;
		g_sndxBussFxCtx->m_patchedFxCount[0] = 0;
		g_sndxBussFxCtx->m_patchedFxCount[1] = 0;
		g_sndxBussFxCtx->m_buffer = NULL;
		g_sndxBussFxCtx->m_bufferSize = 0;
	}
	sndxUnlockSystem();
	return 0;
}

static int sndxBussFxConfigure(SndxArena *arena, const SndxBussFxSetupParam *param, int resHandle)
{
	unsigned int i;
	unsigned int maxBussId = 0;
	unsigned int stageCounts[2];
	char **bussNames;
	char **fxNames[2];
	int ret;

	if (g_sndxBussFxCtx == NULL)
		return -3;
	if (param == NULL || param->m_bussCount == 0 || param->m_bussIds == NULL ||
	    (param->m_fxCount > 1 && param->m_fxDescs == NULL)) {
		return sndxBussFxLogLocal(-7,
					  "c:/projects/sndx_systems/source/sndx/sndx_buss_fx.c",
					  128, "Invalid Buss/FX parameter (%p)\n", param);
	}

	for (i = 0; i < param->m_bussCount; i++) {
		unsigned int id = param->m_bussIds[i];
		unsigned int j;
		for (j = 0; j < i; j++) {
			if (param->m_bussIds[j] == id) {
				return sndxBussFxLogLocal(
					-7, "c:/projects/sndx_systems/source/sndx/sndx_buss_fx.c",
					139, "Invalid Buss/FX parameter (%p)\n", param);
			}
		}
		if (id > maxBussId)
			maxBussId = id;
	}
	if (maxBussId > 0x7Fu) {
		return sndxBussFxLogLocal(-7,
					  "c:/projects/sndx_systems/source/sndx/sndx_buss_fx.c",
					  148, "Overflow buss ID (%d)\n", maxBussId);
	}

	sndxMemZero(stageCounts, sizeof(stageCounts));
	for (i = 0; i < param->m_fxCount; i++) {
		unsigned int stage = param->m_fxDescs[i].m_stage;
		if (stage >= 2u) {
			return sndxBussFxLogLocal(
				-8, "c:/projects/sndx_systems/source/sndx/sndx_buss_fx.c", 159,
				"Invalid Buss/FX stage (%d)\n", stage);
		}
		stageCounts[stage]++;
	}

	sndxBussFxReset(NULL, NULL);

	bussNames = (char **)sndxArenaAllocAligned(arena, (maxBussId + 1) * sizeof(char *), 1u, 0);
	for (i = 0; i < param->m_bussCount; i++) {
		char *name = (char *)sndxArenaAllocAligned(arena, 32, 0, 0);
		if (bussNames != NULL)
			bussNames[param->m_bussIds[i]] = name;
	}

	for (i = 0; i < 2; i++) {
		unsigned int k;
		fxNames[i] =
			(char **)sndxArenaAllocAligned(arena, param->m_fxCount * sizeof(char *), 0, 0);
		for (k = 0; k < stageCounts[i]; k++) {
			char *name = (char *)sndxArenaAllocAligned(arena, 32, 0, 0);
			if (fxNames[i] != NULL)
				fxNames[i][k] = name;
		}
	}

	if (sndxArenaBase(arena) == NULL)
		return sndxEngineBussFxCreate(arena, param, NULL);

	sndxLockSystem();
	if (g_sndxBussFxCtx->m_engineHandle != NULL) {
		ret = sndxBussFxLogLocal(-6, "c:/projects/sndx_systems/source/sndx/sndx_buss_fx.c",
					 202, "Buss/FX is already setup (%p,%d)\n",
					 g_sndxBussFxCtx->m_buffer, g_sndxBussFxCtx->m_bufferSize);
	} else {
		void *engineHandle = NULL;
		ret = sndxEngineBussFxCreate(arena, param, &engineHandle);
		if (ret >= 0) {
			unsigned int stage;
			g_sndxBussFxCtx->m_resourceHandle = resHandle;
			g_sndxBussFxCtx->m_engineHandle = engineHandle;
			g_sndxBussFxCtx->m_bussNames = bussNames;
			g_sndxBussFxCtx->m_maxBussId = maxBussId;
			g_sndxBussFxCtx->m_bussCount = param->m_bussCount;
			g_sndxBussFxCtx->m_patchedBussCount = 0;
			for (stage = 0; stage < 2; stage++) {
				g_sndxBussFxCtx->m_fxNames[stage] = fxNames[stage];
				g_sndxBussFxCtx->m_fxCount[stage] = stageCounts[stage];
				g_sndxBussFxCtx->m_patchedFxCount[stage] = 0;
			}
			g_sndxBussFxCtx->m_buffer = sndxArenaBase(arena);
			g_sndxBussFxCtx->m_bufferSize = sndxArenaTotalSize(arena);
		}
	}
	sndxUnlockSystem();
	return ret;
}

int wpSndxBussFxProcess(int handle, void *buffer, unsigned int size, unsigned int *outSize)
{
	void *res = NULL;
	unsigned int paramSize = 0;
	SndxBussFxSetupParam *param;
	SndxArena arena;
	unsigned int needed;
	int ret;

	if (outSize != NULL)
		*outSize = 0;
	ret = sndxResourceAcquire(handle, &res);
	if (ret < 0)
		return ret;

	sndxResourceLock(res);
	ret = sndxResourceGetBussFxSetup(res, NULL, &paramSize);
	if (ret >= 0) {
		param = (SndxBussFxSetupParam *)alloca((paramSize + 7u) & ~7u);
		sndxResourceGetBussFxSetup(res, param, NULL);
		sndxArenaInit(&arena, NULL);
		ret = sndxBussFxConfigure(&arena, param, handle);
		if (ret >= 0) {
			needed = sndxArenaTotalSize(&arena);
			if (outSize != NULL)
				*outSize = needed;
			if (buffer != NULL) {
				if (size < needed) {
					ret = sndxBussFxLogLocal(
						-4,
						"c:/projects/sndx_systems/source/sndx/sndx_buss_fx.c",
						280, "Specified Buss/FX needs more buffer (%d<%d)\n",
						size, needed);
				} else {
					sndxArenaInit(&arena, buffer);
					ret = sndxBussFxConfigure(&arena, param, handle);
				}
			}
		}
	}
	sndxResourceUnlock(res);
	sndxResourceRelease(res);
	return ret;
}

static int sndxBussFxApplyPatch(const SndxBussFxPatchParam *patch)
{
	uint8_t *seen;
	unsigned int i;
	int ret;

	if (g_sndxBussFxCtx == NULL)
		return -3;
	if (patch->m_stage >= 2u || g_sndxBussFxCtx->m_bussCount < patch->m_bussPatchCount ||
	    g_sndxBussFxCtx->m_fxCount[patch->m_stage] < patch->m_fxPatchCount) {
		return sndxBussFxLogLocal(-8,
					  "c:/projects/sndx_systems/source/sndx/sndx_buss_fx.c",
					  375, "Invalid patch format (%p)\n", patch);
	}

	seen = (uint8_t *)alloca((g_sndxBussFxCtx->m_maxBussId + 8u) & ~7u);
	sndxMemZero(seen, g_sndxBussFxCtx->m_maxBussId + 1);
	for (i = 0; i < patch->m_bussPatchCount; i++) {
		unsigned int id = patch->m_bussPatches[i].m_bussId;
		if (g_sndxBussFxCtx->m_maxBussId < id || g_sndxBussFxCtx->m_bussNames[id] == NULL) {
			return sndxBussFxLogLocal(
				-8, "c:/projects/sndx_systems/source/sndx/sndx_buss_fx.c", 388,
				"Invalid patch format (%p)\n", patch);
		}
		seen[id] = 1;
	}

	sndxLockSystem();
	if (g_sndxBussFxCtx->m_engineHandle == NULL) {
		ret = sndxBussFxLogLocal(-14,
					 "c:/projects/sndx_systems/source/sndx/sndx_buss_fx.c",
					 435, "Needed setup Buss/FX before patching\n");
	} else {
		ret = sndxEngineBussFxPatch(g_sndxBussFxCtx->m_engineHandle, patch);
		if (ret >= 0) {
			for (i = 0; i < patch->m_bussPatchCount; i++) {
				const SndxBussPatchItem *item = &patch->m_bussPatches[i];
				const char *name = item->m_name != NULL ? item->m_name : s_emptyName;
				sndxStrCopyN(g_sndxBussFxCtx->m_bussNames[item->m_bussId], 32, name);
			}
			g_sndxBussFxCtx->m_patchedBussCount = patch->m_bussPatchCount;

			for (i = 0; i < patch->m_fxPatchCount; i++) {
				const SndxFxPatchItem *item = &patch->m_fxPatches[i];
				const char *name = item->m_name != NULL ? item->m_name : s_emptyName;
				sndxStrCopyN(g_sndxBussFxCtx->m_fxNames[patch->m_stage][i], 32, name);
			}
			g_sndxBussFxCtx->m_patchedFxCount[patch->m_stage] = patch->m_fxPatchCount;
		}
	}
	sndxUnlockSystem();
	return ret;
}

int wpSndxBussFxPatch(int index, const char *name)
{
	void *res = NULL;
	unsigned int patchSize = 0;
	SndxBussFxPatchParam *patch;
	int ret;

	if (g_sndxBussFxCtx == NULL)
		return -3;
	ret = sndxResourceAcquire(g_sndxBussFxCtx->m_resourceHandle, &res);
	if (ret < 0)
		return ret;

	sndxResourceLock(res);
	if (name != NULL) {
		index = sndxResourceFindBussFxPatch(res, name);
		if (index < 0) {
			ret = sndxBussFxLogLocal(
				index, "c:/projects/sndx_systems/source/sndx/sndx_buss_fx.c", 464,
				"Unknown Buss/FX patch name (%s)\n", name);
			sndxResourceUnlock(res);
			sndxResourceRelease(res);
			return ret;
		}
	}

	ret = sndxResourceGetBussFxPatch(res, index, NULL, &patchSize);
	if (ret >= 0) {
		patch = (SndxBussFxPatchParam *)alloca((patchSize + 7u) & ~7u);
		sndxResourceGetBussFxPatch(res, index, patch, NULL);
		ret = sndxBussFxApplyPatch(patch);
	}

	sndxResourceUnlock(res);
	sndxResourceRelease(res);
	return ret;
}

int sndxBussFxInit(SndxArena *arena)
{
	SndxBussFxContext *ctx = (SndxBussFxContext *)sndxArenaAlloc(arena, sizeof(*ctx), 1);

	if (ctx != NULL) {
		g_sndxBussFxCtx = ctx;
		ctx->m_resourceHandle = -1;
	}
	return 0;
}

int sndxBussFxTerm(void)
{
	SndxBussFxContext *ctx = g_sndxBussFxCtx;

	if (ctx == NULL)
		return 0;
	if (ctx->m_engineHandle != NULL) {
		sndxEngineBussFxDestroy(ctx->m_engineHandle);
		ctx = g_sndxBussFxCtx;
	}
	sndxMemZero(ctx, sizeof(*ctx));
	g_sndxBussFxCtx = NULL;
	return 0;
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

int sceSndxBussFxGetNeededBufferSize(int handle, unsigned int *size)
{
	int result = sndxEnterApi();
	if (result != 0)
		return result;
	result = wpSndxBussFxProcess(handle, NULL, 0, size);
	if (sndxLeaveApi() != 0)
		return -3;
	return result;
}

int sceSndxBussFxSetup(int handle, void *buffer, unsigned int size)
{
	int args[3];
	args[0] = handle;
	args[1] = (int)(uintptr_t)buffer;
	args[2] = (int)size;
	int result = sndxEnterApi();
	if (result == 0) {
		result = wpSndxBussFxProcess(handle, buffer, size, NULL);
		if (sndxLeaveApi() != 0)
			result = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxBussFxSetup", "H P S",
			  (int)(uintptr_t)__builtin_return_address(0), result, args);
	return result;
}

int sceSndxBussFxPatchByName(const char *name)
{
	int args[1];
	args[0] = (int)(uintptr_t)name;
	int result = sndxEnterApi();
	if (result == 0) {
		result = wpSndxBussFxPatch(-1, name);
		if (sndxLeaveApi() != 0)
			result = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxBussFxPatchByName", "T",
			  (int)(uintptr_t)__builtin_return_address(0), result, args);
	return result;
}
