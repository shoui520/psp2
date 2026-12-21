#include "sndx_helpers.h"
#include "sndx_system.h"

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

typedef struct SndxEngineVoice {
	void *m_owner;                /* 0x00 */
	uint16_t m_id;                /* 0x04 */
	uint16_t m_reservedIdAlign;   /* 0x06 */
	uint8_t m_headerMeta[8];      /* 0x08 */
	uint32_t m_flags;             /* 0x10 */
	uint8_t m_stateMeta[20];      /* 0x14 */
	uint64_t m_samplePos;         /* 0x28 */
	uint64_t m_totalSamples;      /* 0x30 */
	uint8_t m_dspMeta[48];        /* 0x38 */
	float m_pitch;                /* 0x68 */
	float m_volume;               /* 0x6C */
} SndxEngineVoice;

typedef struct SndxSasVoiceState {
	uint16_t m_flags;             /* 0x00 */
	uint16_t m_flagAlign;         /* 0x02 */
	float m_volume;               /* 0x04 */
	float m_pitch;                /* 0x08 */
	uint32_t m_reservedMeta;      /* 0x0C */
	uint64_t m_samplePos;         /* 0x10 */
	uint64_t m_totalSamples;      /* 0x18 */
} SndxSasVoiceState;

typedef void (*SndxOutputCallbackFn)(int fmt, int sampleRate, int channels, int numGrains,
				     void *buffer, uintptr_t userData);

typedef struct SndxEngineContext {
	uint8_t m_header[0x04];
	int m_numGrains;              /* 0x04 */
	void *m_decoderPool;          /* 0x08 */
	void *m_decoderSlots;         /* 0x0C */
	unsigned int m_maxDecoders;   /* 0x10 */
	void *m_voicePool;            /* 0x14 */
	SndxEngineVoice *m_voices;    /* 0x18 */
	unsigned int m_voiceCount;    /* 0x1C */
	int m_sasCore;                /* 0x20 */
	int m_defaultBuss;            /* 0x24 */
	int m_inputRack;              /* 0x28 */
	void *m_mixerHandle;          /* 0x2C */
	unsigned int m_rackMemUsed;   /* 0x30 */
	uint32_t m_rackAlign;         /* 0x34 */
	uint64_t m_finishedCount;     /* 0x38 */
	SndxOutputCallbackFn m_userCallback;   /* 0x40 */
	uintptr_t m_userCallbackData;          /* 0x44 */
	SndxOutputCallbackFn m_monitorCbA;     /* 0x48 */
	SndxOutputCallbackFn m_monitorCbB;     /* 0x4C */
} SndxEngineContext;

typedef struct SndxVoiceOwner {
	uint8_t m_headerMeta[0x64];
	void *m_ownerKey;             /* 0x64 */
	const void *m_ownerTag;       /* 0x68 */
} SndxVoiceOwner;

typedef struct SndxBussFxEngineHandle {
	void *m_bussRack;             /* 0x00 */
	void **m_fxRacks;             /* 0x04 */
	unsigned int m_fxCount;       /* 0x08 */
	void **m_stageRacks[2];       /* 0x0C */
	unsigned int m_stageCounts[2];/* 0x14 */
} SndxBussFxEngineHandle;

typedef struct SndxBussFxFxDesc {
	unsigned int m_stage;         /* 0x00 */
	const char *m_name;           /* 0x04 */
	const char *m_params;         /* 0x08 */
} SndxBussFxFxDesc;

typedef struct SndxBussFxSetupDesc {
	unsigned int m_bussCount;     /* 0x00 */
	const unsigned int *m_bussIds;/* 0x04 */
	unsigned int m_fxCount;       /* 0x08 */
	const SndxBussFxFxDesc *m_fx; /* 0x0C */
} SndxBussFxSetupDesc;

typedef struct SndxBussFxSendDesc {
	unsigned int m_target;        /* 0x00 */
	float m_level;                /* 0x04 */
} SndxBussFxSendDesc;

typedef struct SndxBussFxPatchItemDesc {
	unsigned int m_reserved;      /* 0x00 */
	unsigned int m_rackIndex;     /* 0x04 */
	unsigned int m_outputBuss;    /* 0x08 */
	const char *m_params;         /* 0x0C */
	unsigned int m_sendCount;     /* 0x10 */
	const SndxBussFxSendDesc *m_sends; /* 0x14 */
} SndxBussFxPatchItemDesc;

typedef struct SndxBussFxPatchDesc {
	unsigned int m_stage;         /* 0x00 */
	uint32_t m_stagePad[4];       /* 0x04..0x14 */
	unsigned int m_itemCount;     /* 0x14 */
	const SndxBussFxPatchItemDesc *m_items; /* 0x18 */
	unsigned int m_mixerOutput;   /* 0x1C */
	const char *m_mixerParams;    /* 0x20 */
} SndxBussFxPatchDesc;

typedef struct SndxRackSendEntry {
	uint8_t m_target;             /* 0x00 */
	uint8_t m_pad[3];
	float m_level;                /* 0x04 */
} SndxRackSendEntry;

typedef struct SndxRackRouteParam {
	uint8_t m_output;             /* 0x00 */
	uint8_t m_pad[3];
	unsigned int m_sendMask;      /* 0x04 */
	SndxRackSendEntry *m_sends;   /* 0x08 */
} SndxRackRouteParam;

SndxEngineContext *g_sndxEngineCtx = NULL;

extern int sndxLogOutput(int channel, int level, int err, const char *file, int line,
			 const char *fmt, va_list args);
extern int sndxSnprintf(char *dst, unsigned int size, const char *fmt, ...);
extern void sndxMemZero(void *dst, unsigned int size);
extern const char *sndxParseToken(const char *src, char *dst, unsigned int size,
				  const char *delims, int flags);
extern int sndxEngineCreateRack(SndxArena *arena, int core, const char *name,
				const char *params, void **outRack);
extern int sndxEngineSetRouting(void *bussRack, void **stage0Racks, unsigned int stage0Count,
				void **stage1Racks, unsigned int stage1Count);
extern int sndxEngineLogLocal(int err, const char *file, int line, const char *fmt, ...);
extern int sndxSasGetRackNeededMem(const char *name, const char *params, unsigned int *outSize);
extern int sndxSasCreateRack(int core, const char *name, const char *params, void *mem,
			     unsigned int memSize, void **outRack);
extern int sndxSasDestroyRack(void *rack, int a, int b);
extern int sndxSasSetBuss(int core, void *bussRack);
extern int sndxSasSetRacks(int core, void **racks, unsigned int count);
extern int sndxSasRackReset(void *rack);
extern int sndxSasRackSetParam(void *rack, const char *key, const char *value);
extern int sndxSasRackLockParams(void *rack, unsigned int id, void **outParam);
extern int sndxSasRackUnlockParams(void *param);
extern int sndxSasGetEngineStates(void *sasSystem, unsigned int paramId,
				  SndxSasVoiceState *outStates);
extern int sndxInstanceGetOwnerId(void *owner);
extern void sndxLogPrintf(int channel, int level, int err, const char *file, int line,
			  const char *fmt, ...);

extern unsigned int g_sndxApiFlags;
int g_sndxLogVoiceState = -1;
extern int sndxSasProcess(void *sasCore, void *buffer, int numGrains);
extern int sndxPerfEnterPhase(int phase);
extern void sndxPerfUpdateA(int phase);
extern void sndxPerfUpdateB(int phase);
extern void sndxPerfRecordLoad(unsigned int sampleRate, unsigned int numGrains, float elapsedSec);
extern void sndxSasUnregisterLog(void *logFn);
extern int sndxEngineWarnLog(int err, const char *file, int line, const char *fmt, ...);
extern void sndxSasRegisterLog(void *logFn);
extern int sndxSasSendCommand(void *rack, unsigned int cmdId);
extern void *sndxVoicePoolCreate(SndxArena *arena, int kind, unsigned int elemSize,
				 unsigned int count, void *releaseFn);
void sndxDecoderSlotRelease(void *slotPtr, int reason);
void sndxVoiceSlotRelease(void *slotPtr, int reason);
void sndxEngineInfoLog(const char *fmt, ...);
void sndxEngineLogPrint(int level, int err, const char *msg);

#define SNDX_ENGINE_SOURCE_FILE "c:/projects/sndx_systems/source/sndx/sndx_engine_sas2_psp2.c"

int sndxEngineLogLocal(int err, const char *file, int line, const char *fmt, ...)
{
	va_list args;

	va_start(args, fmt);
	if ((g_sndxApiFlags & 1u) != 0 || g_sndxLogErrState != 0)
		sndxLogOutput(0, 1, err, file, line, fmt, args);
	va_end(args);
	return err;
}

__attribute__((noinline)) int sndxEngineCreateRack(SndxArena *arena, int core, const char *name,
						 const char *params, void **outRack)
{
	unsigned int needSize = 0;
	int ret;
	void *mem;

	*outRack = NULL;
	ret = sndxSasGetRackNeededMem(name, params, &needSize);
	if (ret < 0) {
		if (ret == -9)
			ret = sndxEngineLogLocal(-11, SNDX_ENGINE_SOURCE_FILE, 155,
						 "Unknown AS system name (%s)\n", name);
		else
			ret = sndxEngineLogLocal(
				-1, SNDX_ENGINE_SOURCE_FILE, 158,
				"Failed to get AS system needed memory (%X,%s,%d)\n", ret, name,
				params);
		sndxSasDestroyRack(*outRack, 0, 0);
		return ret;
	}
	mem = sndxArenaAlloc(arena, needSize, 1);
	if (mem == NULL)
		return 0;
	ret = sndxSasCreateRack(core, name, params, mem, needSize, outRack);
	if (ret < 0) {
		ret = sndxEngineLogLocal(-1, SNDX_ENGINE_SOURCE_FILE, 174,
					 "Failed to create AS system (%X,%s,%d)\n", ret, name,
					 params);
		sndxSasDestroyRack(*outRack, 0, 0);
		return ret;
	}
	g_sndxEngineCtx->m_rackMemUsed += needSize;
	return 0;
}

int sndxEngineSetRouting(void *bussRack, void **stage0Racks, unsigned int stage0Count,
			 void **stage1Racks, unsigned int stage1Count)
{
	SndxEngineContext *ctx = g_sndxEngineCtx;
	void *target = (bussRack != NULL) ? bussRack : (void *)(uintptr_t)ctx->m_defaultBuss;
	void *rackList[128];
	unsigned int count = 1;
	unsigned int i;
	int ret;

	ret = sndxSasSetBuss(ctx->m_sasCore, target);
	if (ret < 0)
		return sndxEngineLogLocal(-1, SNDX_ENGINE_SOURCE_FILE, 257,
					  "Failed to create buss (%X)\n", ret);
	ctx = g_sndxEngineCtx;
	rackList[0] = (void *)(uintptr_t)ctx->m_inputRack;
	for (i = 0; i < stage0Count; i++)
		rackList[count++] = stage0Racks[i];
	for (i = 0; i < stage1Count; i++)
		rackList[count++] = stage1Racks[i];
	rackList[count++] = ctx->m_mixerHandle;
	ret = sndxSasSetRacks(ctx->m_sasCore, rackList, count);
	if (ret < 0)
		return sndxEngineLogLocal(-1, SNDX_ENGINE_SOURCE_FILE, 280,
					  "Failed to set racks (%X)\n", ret);
	return 0;
}

static void sndxEngineApplyRackParams(void *rack, const char *params)
{
	char pairBuf[64];
	char keyBuf[32];
	char valBuf[32];

	if (params == NULL || params[0] == '\0')
		return;
	for (;;) {
		params = sndxParseToken(params, pairBuf, 64u, "; \t\n", 0);
		if (params[0] == '\0' && pairBuf[0] == '\0')
			break;
		{
			const char *rest = sndxParseToken(pairBuf, keyBuf, 32u, "=", 0);
			int ret;
			sndxParseToken(rest, valBuf, 32u, "", 0);
			ret = sndxSasRackSetParam(rack, keyBuf, valBuf);
			if (ret < 0)
				sndxEngineLogLocal(-7, SNDX_ENGINE_SOURCE_FILE, 227,
						   "Invlaid rack parameter (%X,%s=%s)\n", ret,
						   keyBuf, valBuf);
		}
	}
}

int sndxEngineBussFxCreate(SndxArena *arena, const SndxBussFxSetupDesc *setup,
			   SndxBussFxEngineHandle **outHandle)
{
	char bussIdMap[128];
	char paramBuf[1024];
	unsigned int stageCounts[2];
	void **stageRacks[2];
	void *bussRack = NULL;
	void *rackMeta[3];
	void **fxRacks;
	unsigned int maxBuss = 0;
	unsigned int i;
	int ret;
	SndxBussFxEngineHandle *handle;

	if (outHandle != NULL)
		*outHandle = NULL;
	for (i = 0; i < 128u; i++)
		bussIdMap[i] = '0';
	for (i = 0; i < setup->m_bussCount; i++) {
		unsigned int id = setup->m_bussIds[i];
		bussIdMap[id] = '1';
		if (id > maxBuss)
			maxBuss = id;
	}
	if (bussIdMap[0] == '0')
		bussIdMap[0] = '1';
	bussIdMap[maxBuss + 1] = '\0';

	sndxSnprintf(paramBuf, 1024u, "numGrains=%d numBusses=%d bussIdMap=%s",
		     g_sndxEngineCtx->m_numGrains, maxBuss + 1, bussIdMap);
	ret = sndxEngineCreateRack(arena, g_sndxEngineCtx->m_sasCore, "BUSS", paramBuf, &bussRack);
	if (ret < 0) {
		if (bussRack != NULL)
			sndxSasDestroyRack(bussRack, 0, 0);
		return ret;
	}

	sndxMemZero(stageCounts, sizeof(stageCounts));
	fxRacks = (void **)sndxArenaAlloc(arena, setup->m_fxCount * 4u, 1);
	for (i = 0; i < setup->m_fxCount; i++) {
		const SndxBussFxFxDesc *fx = &setup->m_fx[i];
		ret = sndxEngineCreateRack(arena, g_sndxEngineCtx->m_sasCore, fx->m_name,
					   fx->m_params, &rackMeta[0]);
		if (ret < 0) {
			if (fxRacks != NULL) {
				unsigned int j;
				for (j = 0; j < setup->m_fxCount; j++) {
					if (fxRacks[j] != NULL)
						sndxSasDestroyRack(fxRacks[j], 0, 0);
				}
			}
			if (bussRack != NULL)
				sndxSasDestroyRack(bussRack, 0, 0);
			return ret;
		}
		if (fxRacks != NULL)
			fxRacks[i] = rackMeta[0];
		stageCounts[fx->m_stage]++;
	}

	for (i = 0; i < 2u; i++)
		stageRacks[i] = (void **)sndxArenaAlloc(arena, stageCounts[i] * 4u, 1);

	handle = (SndxBussFxEngineHandle *)sndxArenaAlloc(arena, sizeof(SndxBussFxEngineHandle), 1);
	if (handle != NULL) {
		handle->m_bussRack = bussRack;
		handle->m_fxRacks = fxRacks;
		handle->m_fxCount = setup->m_fxCount;
		handle->m_stageRacks[0] = stageRacks[0];
		handle->m_stageRacks[1] = stageRacks[1];
		handle->m_stageCounts[0] = stageCounts[0];
		handle->m_stageCounts[1] = stageCounts[1];
	}
	if (outHandle != NULL)
		*outHandle = handle;
	return 0;
}

int sndxEngineBussFxDestroy(SndxBussFxEngineHandle *handle)
{
	unsigned int i;

	if (handle == NULL)
		return -7;
	sndxSasRackReset(g_sndxEngineCtx->m_mixerHandle);
	sndxEngineSetRouting(NULL, NULL, 0, NULL, 0);
	if (handle->m_bussRack != NULL)
		sndxSasDestroyRack(handle->m_bussRack, 0, 0);
	for (i = 0; i < handle->m_fxCount; i++) {
		if (handle->m_fxRacks[i] != NULL)
			sndxSasDestroyRack(handle->m_fxRacks[i], 0, 0);
	}
	return 0;
}

int sndxEngineBussFxPatch(SndxBussFxEngineHandle *handle, const SndxBussFxPatchDesc *patch)
{
	unsigned int i;
	SndxRackRouteParam *routeParam;

	if (handle == NULL || patch == NULL || patch->m_stage >= 2u)
		return -7;
	for (i = 0; i < patch->m_itemCount; i++) {
		const SndxBussFxPatchItemDesc *item = &patch->m_items[i];
		void *rack = handle->m_fxRacks[item->m_rackIndex];

		sndxSasRackReset(rack);
		sndxEngineApplyRackParams(rack, item->m_params);
		if (sndxSasRackLockParams(rack, 0x81010000u, (void **)&routeParam) == 0) {
			unsigned int s;
			routeParam->m_output = (uint8_t)item->m_outputBuss;
			routeParam->m_sendMask = 0;
			for (s = 0; s < item->m_sendCount; s++) {
				routeParam->m_sends[s].m_target = (uint8_t)item->m_sends[s].m_target;
				routeParam->m_sends[s].m_level = item->m_sends[s].m_level;
				routeParam->m_sendMask |= 1u << s;
			}
			sndxSasRackUnlockParams(routeParam);
		}
		handle->m_stageRacks[patch->m_stage][i] = rack;
	}
	handle->m_stageCounts[patch->m_stage] = patch->m_itemCount;
	if (patch->m_stage == 1u) {
		uint8_t *mixerParam;
		if (sndxSasRackLockParams(g_sndxEngineCtx->m_mixerHandle, 0x81010000u,
					  (void **)&mixerParam) == 0) {
			*mixerParam = (uint8_t)patch->m_mixerOutput;
			sndxSasRackUnlockParams(mixerParam);
		}
		sndxEngineApplyRackParams(g_sndxEngineCtx->m_mixerHandle, patch->m_mixerParams);
	}
	return sndxEngineSetRouting(handle->m_bussRack, handle->m_stageRacks[0],
				    handle->m_stageCounts[0], handle->m_stageRacks[1],
				    handle->m_stageCounts[1]);
}

int sndxEngineBussFxUnpatchStage(SndxBussFxEngineHandle *handle, unsigned int stage)
{
	if (handle == NULL || stage >= 2u)
		return -7;
	handle->m_stageCounts[stage] = 0;
	if (stage == 1u)
		sndxSasRackReset(g_sndxEngineCtx->m_mixerHandle);
	return sndxEngineSetRouting(handle->m_bussRack, handle->m_stageRacks[0],
				    handle->m_stageCounts[0], handle->m_stageRacks[1],
				    handle->m_stageCounts[1]);
}

int sndxSubUpdateB(void)
{
	return 0;
}

int sndxSubUpdateD(void)
{
	SndxSasVoiceState states[g_sndxEngineCtx->m_voiceCount];
	int err;
	unsigned int i;

	err = sndxSasGetEngineStates((void *)(uintptr_t)g_sndxEngineCtx->m_inputRack,
				     0x20030000u, states);
	if (err < 0)
		return sndxEngineLogLocal(
			-1, "c:/projects/sndx_systems/source/sndx/sndx_engine_sas2_psp2.c",
			518, "Failed to get engine states (%X)\n", err);

	for (i = 0; i < g_sndxEngineCtx->m_voiceCount; i++) {
		SndxEngineVoice *voice = &g_sndxEngineCtx->m_voices[i];
		const SndxSasVoiceState *st = &states[i];
		unsigned int flags = voice->m_flags;

		if ((flags & 1u) == 0 || (flags & 0x100u) != 0)
			continue;

		if ((st->m_flags & 2u) != 0 && (st->m_flags & 0x20u) == 0) {
			flags |= 0x10u;
		} else {
			if ((st->m_flags & 0x20u) != 0 && (flags & 0x10u) != 0)
				g_sndxEngineCtx->m_finishedCount++;
			flags &= ~0x10u;
		}

		if ((st->m_flags & 1u) != 0) {
			voice->m_samplePos = st->m_samplePos;
			voice->m_volume = st->m_volume;
			voice->m_flags = flags;
			voice->m_totalSamples = st->m_totalSamples;
			voice->m_pitch = st->m_pitch;
		} else {
			voice->m_flags = flags | 0x100u;
			if ((g_sndxApiFlags & 0x40000u) != 0 || g_sndxLogVoiceState != 0) {
				const SndxVoiceOwner *owner = (const SndxVoiceOwner *)voice->m_owner;
				int ownerId = (owner != NULL) ?
					sndxInstanceGetOwnerId(owner->m_ownerKey) : 0;
				const void *ownerPtr = (owner != NULL) ?
					owner->m_ownerTag : NULL;
				sndxLogPrintf(0, 0x40000, 0, NULL, 0,
					      "$%x,$%p,%d:VOICE_FINISHED\n", ownerId, ownerPtr,
					      voice->m_id);
			}
		}
	}
	return 0;
}

int sndxEngineRenderAudio(void *buffer, int numGrains)
{
	SndxEngineContext *ctx;
	uint64_t startTime;
	uint64_t endTime;
	int phase;

	if (numGrains == 0)
		return 0;

	phase = sndxPerfEnterPhase(1);
	sndxPerfUpdateA(phase);
	sndxPerfEnterPhase(2);
	startTime = sceKernelGetProcessTimeWide();
	if (sndxSasProcess((void *)(uintptr_t)g_sndxEngineCtx->m_sasCore, buffer, numGrains) < 0)
		return -1;
	endTime = sceKernelGetProcessTimeWide();
	sndxPerfRecordLoad(48000, (unsigned int)numGrains,
			   (float)(double)(endTime - startTime) * 1e-6f);

	ctx = g_sndxEngineCtx;
	if (ctx->m_userCallback != NULL) {
		sndxPerfEnterPhase(4);
		ctx->m_userCallback(4, 48000, 2, numGrains, buffer,
				    g_sndxEngineCtx->m_userCallbackData);
		ctx = g_sndxEngineCtx;
	}
	if (ctx->m_monitorCbA != NULL) {
		sndxPerfEnterPhase(4);
		ctx->m_monitorCbA(4, 48000, 2, numGrains, buffer, (uintptr_t)(numGrains * 4));
		ctx = g_sndxEngineCtx;
	}
	if (ctx->m_monitorCbB != NULL) {
		sndxPerfEnterPhase(4);
		ctx->m_monitorCbB(4, 48000, 2, numGrains, buffer, (uintptr_t)(numGrains * 4));
	}

	phase = sndxPerfEnterPhase(3);
	sndxPerfUpdateB(phase);
	sndxPerfEnterPhase(0);
	return 0;
}

int sndxEngineSubsystemInit(SndxArena *arena, void *params)
{
	void *coreRack = NULL;
	void *bussRack = NULL;
	void *synthRack = NULL;
	void *finalRack = NULL;
	unsigned int numGrains;
	unsigned int maxDecoders;
	unsigned int maxVoices;
	SndxEngineContext *ctx;
	void **decPool;
	void **voicePool;
	char coreParams[256];
	char bussParams[256];
	char synthParams[256];
	int ret;

	sndxParamGetInt(params, "numGrains", 256, (int *)&numGrains);
	sndxParamGetInt(params, "numSynthGrains", (int)numGrains, (int *)&numGrains);
	sndxParamGetInt(params, "numGranularity", (int)numGrains, (int *)&numGrains);
	if (numGrains < 64u)
		numGrains = 64u;
	else if (numGrains > 2048u)
		numGrains = 2048u;

	sndxParamGetInt(params, "maxAtrac9Decoders", 8, (int *)&maxDecoders);
	if (maxDecoders > 8u)
		maxDecoders = 8u;

	sndxParamGetInt(params, "maxVoiceChannels", 64, (int *)&maxVoices);
	if (maxVoices == 0u)
		maxVoices = 1u;
	else if (maxVoices > 256u)
		maxVoices = 256u;

	ctx = (SndxEngineContext *)sndxArenaAlloc(arena, sizeof(*ctx), 1);
	if (ctx != NULL)
		g_sndxEngineCtx = ctx;
	if (sndxArenaBase(arena) != NULL)
		sndxSasRegisterLog((void *)sndxEngineLogPrint);

	decPool = (void **)sndxVoicePoolCreate(arena, 0, 112, maxDecoders,
					       (void *)sndxDecoderSlotRelease);
	voicePool = (void **)sndxVoicePoolCreate(arena, 1, 112, maxVoices,
						 (void *)sndxVoiceSlotRelease);
	if (decPool != NULL && voicePool != NULL) {
		ctx = g_sndxEngineCtx;
		ctx->m_decoderPool = decPool;
		ctx->m_decoderSlots = decPool[1];
		ctx->m_maxDecoders = maxDecoders;
		ctx->m_voicePool = voicePool;
		ctx->m_voices = (SndxEngineVoice *)voicePool[1];
		ctx->m_voiceCount = maxVoices;
	}

	sndxSnprintf(coreParams, sizeof(coreParams), "numGrains=%d", numGrains);
	sndxSnprintf(bussParams, sizeof(bussParams), "numGrains=%d numBusses=1", numGrains);
	sndxSnprintf(synthParams, sizeof(synthParams),
		     "numGrains=%d numVoices=%d numVoiceEnvelopes=4", numGrains, maxVoices);

	ret = sndxEngineCreateRack(arena, 0, "CORE", coreParams, &coreRack);
	if (ret >= 0) {
		ret = sndxEngineCreateRack(arena, (int)(uintptr_t)coreRack, "BUSS",
					   bussParams, &bussRack);
		if (ret >= 0) {
			ret = sndxEngineCreateRack(arena, (int)(uintptr_t)coreRack, "SYNTH",
						   synthParams, &synthRack);
			if (ret >= 0) {
				ret = sndxEngineCreateRack(arena, (int)(uintptr_t)coreRack, "FINAL",
							   "", &finalRack);
				if (ret >= 0) {
					if (sndxArenaBase(arena) != NULL) {
						ctx = g_sndxEngineCtx;
						ctx->m_numGrains = (int)numGrains;
						ctx->m_sasCore = (int)(uintptr_t)coreRack;
						ctx->m_defaultBuss = (int)(uintptr_t)bussRack;
						ctx->m_inputRack = (int)(uintptr_t)synthRack;
						ctx->m_mixerHandle = finalRack;
					}
					if (sndxArenaBase(arena) == NULL)
						return 0;
					ret = sndxEngineSetRouting(NULL, NULL, 0, NULL, 0);
					if (ret >= 0) {
						ctx = g_sndxEngineCtx;
						sndxEngineInfoLog(
							" Low level sound systems are initialized (%d[decoders],%d[channels],%d[samples],%d[byte])\n",
							ctx->m_maxDecoders, ctx->m_voiceCount,
							ctx->m_numGrains, ctx->m_rackMemUsed);
						return 0;
					}
				}
			}
		}
	}

	if (finalRack != NULL)
		sndxSasDestroyRack(finalRack, 0, 0);
	if (synthRack != NULL)
		sndxSasDestroyRack(synthRack, 0, 0);
	if (bussRack != NULL)
		sndxSasDestroyRack(bussRack, 0, 0);
	if (coreRack != NULL)
		sndxSasDestroyRack(coreRack, 0, 0);
	return ret;
}

int sndxEngineSubsystemTerm(void)
{
	SndxEngineContext *ctx = g_sndxEngineCtx;

	if (ctx->m_mixerHandle != NULL) {
		sndxSasDestroyRack(ctx->m_mixerHandle, 0, 0);
		ctx = g_sndxEngineCtx;
	}
	if (ctx->m_inputRack != 0) {
		sndxSasDestroyRack((void *)(uintptr_t)ctx->m_inputRack, 0, 0);
		ctx = g_sndxEngineCtx;
	}
	if (ctx->m_defaultBuss != 0) {
		sndxSasDestroyRack((void *)(uintptr_t)ctx->m_defaultBuss, 0, 0);
		ctx = g_sndxEngineCtx;
	}
	if (ctx->m_sasCore != 0)
		sndxSasDestroyRack((void *)(uintptr_t)ctx->m_sasCore, 0, 0);
	sndxSasUnregisterLog((void *)sndxEngineLogPrint);
	sndxEngineInfoLog(" Low level systems are shutdown\n");
	sndxMemZero(g_sndxEngineCtx, 80);
	g_sndxEngineCtx = NULL;
	return 0;
}

void sndxEngineInfoLog(const char *fmt, ...)
{
	va_list args;

	va_start(args, fmt);
	if ((g_sndxApiFlags & 4u) != 0 || g_sndxLogErrState != 0)
		sndxLogOutput(0, 4, 0, NULL, 0, fmt, args);
	va_end(args);
}

int sndxEngineWarnLog(int err, const char *file, int line, const char *fmt, ...)
{
	va_list args;

	va_start(args, fmt);
	if ((g_sndxApiFlags & 2u) != 0 || g_sndxLogErrState != 0)
		sndxLogOutput(0, 2, err, file, line, fmt, args);
	va_end(args);
	return err;
}

void sndxEngineLogPrint(int level, int err, const char *msg)
{
	if (level == 0) {
		sndxEngineLogLocal(-1, SNDX_ENGINE_SOURCE_FILE, 329, "as(%X):%s", err, msg);
	} else if (level == 1) {
		sndxEngineWarnLog(-1, SNDX_ENGINE_SOURCE_FILE, 332, "as(%X):%s", err, msg);
	} else if (level == 2) {
		sndxEngineInfoLog("as: %s", msg);
	}
}

void sndxDecoderSlotRelease(void *slotPtr, int reason)
{
	SndxEngineVoice *slot = (SndxEngineVoice *)slotPtr;

	if ((g_sndxApiFlags & 0x40000u) != 0 || g_sndxLogVoiceState != 0) {
		const SndxVoiceOwner *owner = (const SndxVoiceOwner *)slot->m_owner;
		int ownerId = sndxInstanceGetOwnerId(owner->m_ownerKey);
		sndxLogPrintf(0, 0x40000, 0, NULL, 0,
			      "$%x,$%p,%d:VOICE_FREE_DECODER %d\n",
			      ownerId, owner->m_ownerTag, slot->m_id, reason);
	}
}

void sndxVoiceSlotRelease(void *slotPtr, int reason)
{
	SndxEngineVoice *slot = (SndxEngineVoice *)slotPtr;
	int err;

	err = sndxSasSendCommand((void *)(uintptr_t)g_sndxEngineCtx->m_inputRack,
				 0x10030000u | (unsigned int)slot->m_id);
	if (err < 0)
		sndxEngineLogLocal(-1, SNDX_ENGINE_SOURCE_FILE, 311,
				   "Failed to set stop evnet (%X)\n", err);
	if ((g_sndxApiFlags & 0x40000u) != 0 || g_sndxLogVoiceState != 0) {
		const SndxVoiceOwner *owner = (const SndxVoiceOwner *)slot->m_owner;
		int ownerId = sndxInstanceGetOwnerId(owner->m_ownerKey);
		sndxLogPrintf(0, 0x40000, 0, NULL, 0,
			      "$%x,$%p,%d:VOICE_FREE_CHANNEL %d\n",
			      ownerId, owner->m_ownerTag, slot->m_id, reason);
	}
}

typedef struct SndxEngineVoiceHandle {
	SndxEngineVoice *m_decoders[8]; /* 0x00 */
	SndxEngineVoice *m_channels[8]; /* 0x20 */
	uint8_t m_groupMeta[0x60 - 0x40];
	uint8_t m_decoderCount;         /* 0x60 */
	uint8_t m_channelCount;         /* 0x61 */
	uint8_t m_countAlign[2];        /* 0x62 */
	void *m_ownerKey;               /* 0x64 */
	const void *m_ownerTag;         /* 0x68 */
} SndxEngineVoiceHandle;

/* 0x8109eb10 */
unsigned int sndxEngineVoiceGetStatus(void *voicePtr)
{
	SndxEngineVoiceHandle *voice = (SndxEngineVoiceHandle *)voicePtr;
	unsigned int count = voice->m_channelCount;
	unsigned int status = 0;
	unsigned int active = 0;
	unsigned int i;

	for (i = 0; i < count; ++i) {
		SndxEngineVoice *ch = voice->m_channels[i];
		if (ch != NULL) {
			unsigned int flags = ch->m_flags;
			status |= flags;
			if ((flags & 0x100u) == 0)
				active = 1;
		}
	}
	return active ? (status & ~0x100u) : (status | 0x100u);
}

/* 0x8109eb56 */
unsigned long long sndxEngineVoiceGetSamples(void *voicePtr)
{
	SndxEngineVoiceHandle *voice = (SndxEngineVoiceHandle *)voicePtr;

	if (voice->m_channelCount != 0)
		return voice->m_channels[0]->m_totalSamples;
	return 0;
}

/* 0x8109eb72 */
float sndxEngineVoiceGetLevel(void *voicePtr)
{
	SndxEngineVoiceHandle *voice = (SndxEngineVoiceHandle *)voicePtr;
	unsigned int count = voice->m_channelCount;
	float maxVal = 0.0f;
	unsigned int i;

	for (i = 0; i < count; ++i) {
		SndxEngineVoice *ch = voice->m_channels[i];
		if (ch != NULL && ch->m_pitch > maxVal)
			maxVal = ch->m_pitch;
	}
	return maxVal;
}

extern int sndxSasSendCommands(void *rack, const unsigned int *cmds, int count);

/* 0x81087e5a */
int sndxEngineVoiceEvent(void *voicePtr, int eventType)
{
	SndxEngineVoiceHandle *voice = (SndxEngineVoiceHandle *)voicePtr;
	unsigned int cmds[8];
	int cmdCount = 0;
	int err = 0;
	unsigned int i;

	for (i = 0; i < voice->m_channelCount; ++i) {
		SndxEngineVoice *ch = voice->m_channels[i];
		if (ch == NULL)
			continue;
		switch (eventType) {
		case 0:
			if ((g_sndxApiFlags & 0x40000u) != 0 || g_sndxLogVoiceState != 0) {
				int ownerId = sndxInstanceGetOwnerId(voice->m_ownerKey);
				sndxLogPrintf(0, 0x40000, 0, NULL, 0,
					      "$%x,$%p,%d:VOICE_PLAY %d/%d\n",
					      ownerId, voice->m_ownerTag, ch->m_id,
					      i, voice->m_channelCount);
			}
			cmds[cmdCount++] = (unsigned int)ch->m_id | 0x10010000u;
			ch->m_flags = (ch->m_flags & ~0xB0u) | 2u;
			break;
		case 1:
			if ((g_sndxApiFlags & 0x40000u) != 0 || g_sndxLogVoiceState != 0) {
				int ownerId = sndxInstanceGetOwnerId(voice->m_ownerKey);
				sndxLogPrintf(0, 0x40000, 0, NULL, 0,
					      "$%x,$%p,%d:VOICE_PAUSE %d/%d\n",
					      ownerId, voice->m_ownerTag, ch->m_id,
					      i, voice->m_channelCount);
			}
			cmds[cmdCount++] = (unsigned int)ch->m_id | 0x10040000u;
			ch->m_flags |= 0x20u;
			break;
		case 2:
			if ((g_sndxApiFlags & 0x40000u) != 0 || g_sndxLogVoiceState != 0) {
				int ownerId = sndxInstanceGetOwnerId(voice->m_ownerKey);
				sndxLogPrintf(0, 0x40000, 0, NULL, 0,
					      "$%x,$%p,%d:VOICE_RESUME %d/%d\n",
					      ownerId, voice->m_ownerTag, ch->m_id,
					      i, voice->m_channelCount);
			}
			cmds[cmdCount++] = (unsigned int)ch->m_id | 0x10050000u;
			ch->m_flags = (ch->m_flags & ~0x20u) | ((unsigned int)err & 0x20u);
			break;
		case 3:
			if ((g_sndxApiFlags & 0x40000u) != 0 || g_sndxLogVoiceState != 0) {
				int ownerId = sndxInstanceGetOwnerId(voice->m_ownerKey);
				sndxLogPrintf(0, 0x40000, 0, NULL, 0,
					      "$%x,$%p,%d:VOICE_RELEASE %d/%d\n",
					      ownerId, voice->m_ownerTag, ch->m_id,
					      i, voice->m_channelCount);
			}
			cmds[cmdCount++] = (unsigned int)ch->m_id | 0x10020000u;
			ch->m_flags |= 0x80u;
			break;
		case 4:
			break;
		case 6:
			if ((g_sndxApiFlags & 0x40000u) != 0 || g_sndxLogVoiceState != 0) {
				int ownerId = sndxInstanceGetOwnerId(voice->m_ownerKey);
				sndxLogPrintf(0, 0x40000, 0, NULL, 0,
					      "$%x,$%p,%d:VOICE_STOP %d/%d\n",
					      ownerId, voice->m_ownerTag, ch->m_id,
					      i, voice->m_channelCount);
			}
			cmds[cmdCount++] = (unsigned int)ch->m_id | 0x10030000u;
			break;
		case 7:
			if ((g_sndxApiFlags & 0x40000u) != 0 || g_sndxLogVoiceState != 0) {
				int ownerId = sndxInstanceGetOwnerId(voice->m_ownerKey);
				sndxLogPrintf(0, 0x40000, 0, NULL, 0,
					      "$%x,$%p,%d:VOICE_PEAK %d/%d\n",
					      ownerId, voice->m_ownerTag, ch->m_id,
					      i, voice->m_channelCount);
			}
			cmds[cmdCount++] = (unsigned int)ch->m_id | 0x10080000u;
			break;
		default:
			sndxEngineLogLocal(-7, SNDX_ENGINE_SOURCE_FILE, 772,
					   "Unknown synthesizer event type (%d)\n",
					   eventType);
			break;
		}
	}
	err = sndxSasSendCommands((void *)(uintptr_t)g_sndxEngineCtx->m_inputRack,
				  cmds, cmdCount);
	if (err < 0)
		return sndxEngineLogLocal(-1, SNDX_ENGINE_SOURCE_FILE, 782,
					  "Failed to set play evnet (%X)\n", err);
	return 0;
}

typedef struct SndxEngineVoicePoolOps {
	uint32_t m_reserved[5];
	void (*m_onRelease)(SndxEngineVoice *slot, int reason); /* 0x14 */
} SndxEngineVoicePoolOps;

typedef struct SndxEngineVoiceSlot {
	void *m_owner;                /* 0x00 */
	uint16_t m_id;                /* 0x04 */
	uint16_t m_reservedIdAlign;   /* 0x06 */
	const SndxEngineVoicePoolOps *m_ops; /* 0x08 */
	uint32_t m_poolMeta;          /* 0x0C */
	uint32_t m_flags;             /* 0x10 */
	uint8_t m_state;              /* 0x14 */
	uint8_t m_stateAlign[3];      /* 0x15 */
} SndxEngineVoiceSlot;

/* 0x8109e33a */
int sndxEngineVoiceReset(void *voicePtr, int reason)
{
	SndxEngineVoiceHandle *voice = (SndxEngineVoiceHandle *)voicePtr;
	unsigned int decCount = voice->m_decoderCount;
	unsigned int chCount = voice->m_channelCount;
	unsigned int i;

	for (i = 0; i < decCount; ++i) {
		SndxEngineVoiceSlot *slot = (SndxEngineVoiceSlot *)voice->m_decoders[i];
		if ((slot->m_flags & 2u) != 0)
			slot->m_ops->m_onRelease((SndxEngineVoice *)slot, reason);
		slot->m_state = 0;
		slot->m_flags = 0;
		slot->m_owner = NULL;
	}
	for (i = 0; i < chCount; ++i) {
		SndxEngineVoiceSlot *slot = (SndxEngineVoiceSlot *)voice->m_channels[i];
		if ((slot->m_flags & 2u) != 0)
			slot->m_ops->m_onRelease((SndxEngineVoice *)slot, reason);
		slot->m_state = 0;
		slot->m_flags = 0;
		slot->m_owner = NULL;
	}
	voice->m_channelCount = 0;
	voice->m_decoderCount = 0;
	return 0;
}

/* 0x810881f8 */
int sndxEngineVoiceRelease(void *voicePtr)
{
	SndxEngineVoiceHandle *voice = (SndxEngineVoiceHandle *)voicePtr;

	if (voice->m_decoderCount == 0 && voice->m_channelCount == 0)
		return 0;
	sndxEngineVoiceEvent(voice, 6);
	return sndxEngineVoiceReset(voice, 0);
}

typedef struct SndxEngineVoiceAllocDesc {
	int m_waveType;        /* 0x00 */
	uint32_t m_flags;      /* 0x04 */
	uint32_t m_sampleRate; /* 0x08 */
	unsigned int m_channels; /* 0x0C */
	uint32_t m_reserved[5];  /* 0x10..0x23 */
	void *m_ownerKey;      /* 0x24 */
} SndxEngineVoiceAllocDesc;

typedef struct SndxEngineVoiceAllocCtx {
	SndxEngineVoiceHandle *m_voice;       /* 0x00 */
	void *m_stolen[24];                   /* 0x04..0x63 */
	unsigned int m_stolenCount;           /* 0x64 */
	const SndxEngineVoiceAllocDesc *m_desc; /* 0x68 */
} SndxEngineVoiceAllocCtx;

/* 0x8109e3ce */
int sndxEngineVoiceAllocBegin(SndxEngineVoiceAllocCtx *ctx, SndxEngineVoiceHandle *voice,
			      const SndxEngineVoiceAllocDesc *desc)
{
	if (voice->m_decoderCount != 0 || voice->m_channelCount != 0)
		sndxEngineVoiceReset(voice, 0);
	ctx->m_voice = voice;
	ctx->m_desc = desc;
	ctx->m_stolenCount = 0;
	voice->m_ownerKey = desc->m_ownerKey;
	return 0;
}

typedef struct SndxEngineVoiceSlotFull {
	void *m_owner;                /* 0x00 */
	uint16_t m_id;                /* 0x04 */
	uint16_t m_reservedIdAlign;   /* 0x06 */
	const SndxEngineVoicePoolOps *m_ops; /* 0x08 */
	uint32_t m_poolMeta;          /* 0x0C */
	uint32_t m_flags;             /* 0x10 */
	uint8_t m_state;              /* 0x14 */
	uint8_t m_priority;           /* 0x15 */
	uint8_t m_channelIdx;         /* 0x16 */
	uint8_t m_stateAlign;         /* 0x17 */
	uint16_t m_activePort;        /* 0x18 */
	uint16_t m_cfgPort;           /* 0x1A */
	uint32_t m_activeCtx;         /* 0x1C */
	uint32_t m_cfgCtx;            /* 0x20 */
	uint32_t m_posLo;             /* 0x24 */
	uint64_t m_samplePos;         /* 0x28 */
	uint64_t m_totalSamples;      /* 0x30 */
	uint8_t m_dspMeta[48];        /* 0x38 */
	float m_pitch;                /* 0x68 */
	float m_volume;               /* 0x6C */
} SndxEngineVoiceSlotFull;

/* 0x8109e3fc */
int sndxEngineVoiceAllocEnd(SndxEngineVoiceAllocCtx *ctx)
{
	SndxEngineVoiceHandle *voice = ctx->m_voice;
	unsigned int i;

	for (i = 0; i < ctx->m_stolenCount; ++i) {
		void **ownerPtr = (void **)ctx->m_stolen[i];
		if (*ownerPtr != NULL)
			sndxEngineVoiceReset(*ownerPtr, 2);
	}
	{
		unsigned int decCount = voice->m_decoderCount;
		for (i = 0; i < decCount; ++i) {
			SndxEngineVoiceSlotFull *slot = (SndxEngineVoiceSlotFull *)voice->m_decoders[i];
			if (slot->m_owner != NULL)
				sndxEngineVoiceReset(slot->m_owner, 1);
			slot->m_owner = voice;
			slot->m_flags = 1u;
			slot->m_state = 0;
			slot->m_priority = slot->m_channelIdx;
			slot->m_activePort = slot->m_cfgPort;
			slot->m_activeCtx = slot->m_cfgCtx;
			slot->m_posLo = 0;
			slot->m_samplePos = 0;
			slot->m_totalSamples = 0;
			slot->m_pitch = 0.0f;
			slot->m_volume = 0.0f;
		}
	}
	{
		unsigned int chCount = voice->m_channelCount;
		for (i = 0; i < chCount; ++i) {
			SndxEngineVoiceSlotFull *slot = (SndxEngineVoiceSlotFull *)voice->m_channels[i];
			if (slot->m_owner != NULL)
				sndxEngineVoiceReset(slot->m_owner, 1);
			slot->m_owner = voice;
			slot->m_flags = 1u;
			slot->m_state = 0;
			slot->m_priority = slot->m_channelIdx;
			slot->m_activePort = slot->m_cfgPort;
			slot->m_activeCtx = slot->m_cfgCtx;
			slot->m_posLo = 0;
			slot->m_samplePos = 0;
			slot->m_totalSamples = 0;
			slot->m_pitch = 0.0f;
			slot->m_volume = 0.0f;
		}
	}
	return 0;
}

typedef struct SndxVoicePoolDesc {
	int m_kind;                /* 0x00 */
	uint8_t *m_slots;          /* 0x04 */
	unsigned int m_elemSize;   /* 0x08 */
	unsigned int m_count;      /* 0x0C */
	unsigned int m_cursor;     /* 0x10 */
	uint32_t m_reserved;       /* 0x14 */
	uint32_t m_poolMeta;       /* 0x18 */
	uint32_t m_flagMask;       /* 0x1C */
} SndxVoicePoolDesc;

typedef struct SndxVoiceAllocParam {
	uint32_t m_reserved[4];    /* 0x00..0x0F */
	int m_priority;            /* 0x10 */
	uint32_t m_groupId;        /* 0x14 */
	int m_groupMode;           /* 0x18 */
	unsigned int m_groupLimit; /* 0x1C */
	uint32_t m_flagMask;       /* 0x20 */
} SndxVoiceAllocParam;

extern int sndxRandInt(void);

static int sndxVoiceLogError(int err, const char *file, int line, const char *fmt, ...)
{
	va_list args;

	va_start(args, fmt);
	if ((g_sndxApiFlags & 1u) != 0 || g_sndxLogErrState != 0)
		sndxLogOutput(0, 1, err, file, line, fmt, args);
	va_end(args);
	return err;
}

static int sndxVoiceMatchesMask(const SndxVoicePoolDesc *pool,
				const SndxVoiceAllocParam *param,
				const SndxEngineVoiceSlotFull *slot)
{
	uint32_t reqMask = param->m_flagMask;
	uint32_t slotMask = slot->m_poolMeta;

	if (reqMask != 0 && (pool->m_flagMask & reqMask) != 0)
		return (slotMask & reqMask) != 0;
	return slotMask == 0;
}

/* 0x8109e4dc */
int sndxVoiceAllocAbort(SndxEngineVoiceAllocCtx *ctx)
{
	SndxEngineVoiceHandle *voice = ctx->m_voice;
	unsigned int i;

	for (i = 0; i < ctx->m_stolenCount; ++i) {
		SndxEngineVoiceSlotFull *slot = (SndxEngineVoiceSlotFull *)ctx->m_stolen[i];
		slot->m_state = 0;
	}
	ctx->m_stolenCount = 0;
	for (i = 0; i < voice->m_decoderCount; ++i) {
		SndxEngineVoiceSlotFull *slot = (SndxEngineVoiceSlotFull *)voice->m_decoders[i];
		slot->m_state = 0;
	}
	for (i = 0; i < voice->m_channelCount; ++i) {
		SndxEngineVoiceSlotFull *slot = (SndxEngineVoiceSlotFull *)voice->m_channels[i];
		slot->m_state = 0;
	}
	voice->m_channelCount = 0;
	voice->m_decoderCount = 0;
	return 0;
}

/* 0x8109e530 */
static SndxEngineVoiceSlotFull *sndxVoicePoolFindFree(const SndxVoicePoolDesc *pool,
						      unsigned int start, unsigned int end,
						      const SndxVoiceAllocParam *param)
{
	unsigned int cursor = pool->m_cursor;
	unsigned int span = end - start + 1u;
	unsigned int tried = 0;
	SndxEngineVoiceSlotFull *best = NULL;
	int bestPrio = 0x7FFFFFFF;
	uint32_t bestPos = 0;
	unsigned int i;

	while (tried < span) {
		SndxEngineVoiceSlotFull *slot =
			(SndxEngineVoiceSlotFull *)(pool->m_slots + cursor * pool->m_elemSize);
		if (slot->m_state == 0 && slot->m_flags == 0 &&
		    sndxVoiceMatchesMask(pool, param, slot))
			return slot;
		if (++cursor > end)
			cursor = start;
		++tried;
	}
	for (i = start; i < end; ++i) {
		SndxEngineVoiceSlotFull *slot =
			(SndxEngineVoiceSlotFull *)(pool->m_slots + i * pool->m_elemSize);
		if (slot->m_state != 2) {
			int prio = (int)(int16_t)slot->m_activePort;
			if (prio >= 0 && prio >= param->m_priority &&
			    sndxVoiceMatchesMask(pool, param, slot) &&
			    (prio < bestPrio || (prio == bestPrio && bestPos < slot->m_posLo))) {
				bestPrio = prio;
				best = slot;
				bestPos = slot->m_posLo;
			}
		}
	}
	return best;
}

/* 0x8109e6be */
static SndxEngineVoiceSlotFull *sndxVoicePoolFindGroup(const SndxVoicePoolDesc *pool,
						       unsigned int start, unsigned int end,
						       const SndxVoiceAllocParam *param)
{
	unsigned int limit = (param->m_groupLimit > 1u) ? param->m_groupLimit : 1u;
	int mode = param->m_groupMode;
	int prioReq = param->m_priority;
	uint32_t groupId = param->m_groupId;
	SndxEngineVoiceSlotFull *best = NULL;
	int bestPrio = 0x7FFFFFFF;
	uint32_t bestPos = 0;
	unsigned int matched = 0;
	unsigned int eligible = 0;
	unsigned int i;

	if (mode == 0 || mode == 1) {
		for (i = start; i <= end; ++i) {
			SndxEngineVoiceSlotFull *slot =
				(SndxEngineVoiceSlotFull *)(pool->m_slots + i * pool->m_elemSize);
			if (slot->m_state != 1 && slot->m_flags != 0 &&
			    slot->m_activeCtx == groupId &&
			    sndxVoiceMatchesMask(pool, param, slot)) {
				if (slot->m_state != 2) {
					int prio = (int)(int16_t)slot->m_activePort;
					int ok = (mode == 0) ? (prioReq <= prio) : (prioReq < prio);
					if (ok && (prio < bestPrio ||
						   (prio == bestPrio && bestPos < slot->m_posLo))) {
						bestPos = slot->m_posLo;
						bestPrio = prio;
						best = slot;
					}
				}
				++matched;
			}
		}
		if (limit <= matched)
			return best;
		return sndxVoicePoolFindFree(pool, start, end, param);
	}
	if (mode == 2) {
		unsigned int pick;
		unsigned int seen = 0;
		for (i = start; i <= end; ++i) {
			SndxEngineVoiceSlotFull *slot =
				(SndxEngineVoiceSlotFull *)(pool->m_slots + i * pool->m_elemSize);
			if (slot->m_state != 1 && slot->m_flags != 0 &&
			    slot->m_activeCtx == groupId &&
			    sndxVoiceMatchesMask(pool, param, slot)) {
				if (slot->m_state != 2 && prioReq <= (int)(int16_t)slot->m_activePort)
					++eligible;
				++matched;
			}
		}
		if (limit > matched)
			return sndxVoicePoolFindFree(pool, start, end, param);
		if (eligible == 0)
			return NULL;
		pick = (unsigned int)sndxRandInt() % eligible;
		for (i = start; i <= end; ++i) {
			SndxEngineVoiceSlotFull *slot =
				(SndxEngineVoiceSlotFull *)(pool->m_slots + i * pool->m_elemSize);
			if (slot->m_state == 0 && slot->m_flags != 0 &&
			    slot->m_activeCtx == groupId &&
			    (int)(int16_t)slot->m_activePort >= prioReq &&
			    sndxVoiceMatchesMask(pool, param, slot)) {
				if (seen == pick)
					return slot;
				++seen;
			}
		}
		sndxVoiceLogError(-1, "c:/projects/sndx_systems/source/sndx/sndx_voice.c",
				  529, "Random limit ID internal error (%d,%d,%d,%d)\n",
				  matched, eligible, seen, pick);
		return NULL;
	}
	sndxVoiceLogError(-7, "c:/projects/sndx_systems/source/sndx/sndx_voice.c",
			  539, "Unknown group mode (%d)\n", mode);
	return NULL;
}

/* 0x8109e9e4 */
int sndxVoicePoolAlloc(SndxEngineVoiceAllocCtx *ctx, uint8_t channelIdx,
		       SndxVoicePoolDesc *pool, unsigned int start, unsigned int end)
{
	const SndxVoiceAllocParam *param = (const SndxVoiceAllocParam *)ctx->m_desc;
	SndxEngineVoiceHandle *voice = ctx->m_voice;
	SndxEngineVoiceSlotFull *slot;

	if (pool->m_kind == 0) {
		if (voice->m_decoderCount >= 8u)
			return -4;
	} else if (pool->m_kind == 1) {
		if (voice->m_channelCount >= 16u)
			return -4;
	} else {
		return -7;
	}

	if (param->m_groupId != 0)
		slot = sndxVoicePoolFindGroup(pool, start, end, param);
	else
		slot = sndxVoicePoolFindFree(pool, start, end, param);
	if (slot == NULL) {
		sndxVoiceAllocAbort(ctx);
		return -4;
	}
	if (param->m_groupId != 0 && slot->m_flags != 0) {
		SndxEngineVoiceSlotFull *alt = sndxVoicePoolFindFree(pool, start, end, param);
		if (alt != NULL) {
			slot->m_state = 1;
			ctx->m_stolen[ctx->m_stolenCount++] = slot;
			slot = alt;
		}
	}
	pool->m_cursor = ((unsigned int)slot->m_id < pool->m_count - 1u)
		? ((unsigned int)slot->m_id + 1u) : 0u;
	slot->m_state = 2;
	slot->m_channelIdx = channelIdx;
	slot->m_cfgPort = (uint16_t)ctx->m_desc->m_waveType;
	slot->m_cfgCtx = param->m_groupId;
	if (pool->m_kind == 0)
		voice->m_decoders[voice->m_decoderCount++] = (SndxEngineVoice *)slot;
	else
		voice->m_channels[voice->m_channelCount++] = (SndxEngineVoice *)slot;
	return 0;
}

/* 0x81087c4a */
int sndxEngineVoiceStart(void *voicePtr, const void *descPtr, unsigned int channels)
{
	SndxEngineVoiceHandle *voice = (SndxEngineVoiceHandle *)voicePtr;
	const SndxEngineVoiceAllocDesc *desc = (const SndxEngineVoiceAllocDesc *)descPtr;
	SndxEngineVoiceAllocCtx ctx;
	int err;
	int waveType;
	unsigned int i;

	(void)channels;
	err = sndxEngineVoiceAllocBegin(&ctx, voice, desc);
	if (err < 0)
		return sndxEngineLogLocal(err, SNDX_ENGINE_SOURCE_FILE, 606,
					  "Failed to allocate begin\n");
	waveType = desc->m_waveType;
	if (waveType == 65 || waveType == 66) {
		SndxVoicePoolDesc *decPool = (SndxVoicePoolDesc *)g_sndxEngineCtx->m_decoderPool;
		for (i = 0; i < desc->m_channels; ++i) {
			err = sndxVoicePoolAlloc(&ctx, (uint8_t)i, decPool, 0, decPool->m_count - 1u);
			if (err < 0)
				return err;
			if ((g_sndxApiFlags & 0x40000u) != 0 || g_sndxLogVoiceState != 0) {
				int ownerId = sndxInstanceGetOwnerId(voice->m_ownerKey);
				sndxLogPrintf(0, 0x40000, 0, NULL, 0,
					      "$%x,$%p,%d:VOICE_ALLOC_AT9 %d/%d\n",
					      ownerId, voice->m_ownerTag,
					      voice->m_decoders[i]->m_id, i, desc->m_channels);
			}
		}
	} else if (!((waveType >= 0 && waveType <= 17 &&
		       ((1u << waveType) & 0x33333u) != 0) ||
		     (waveType >= 32 && waveType <= 34) ||
		     waveType == 40 ||
		     (waveType >= 48 && waveType <= 53))) {
		sndxEngineLogLocal(-8, SNDX_ENGINE_SOURCE_FILE, 678,
				   "Unsupported waveform type (%d)\n", waveType);
		err = sndxEngineVoiceAllocEnd(&ctx);
		if (err < 0)
			return sndxEngineLogLocal(err, SNDX_ENGINE_SOURCE_FILE, 686,
						  "Failed to allocate end\n");
		return err;
	}
	{
		SndxVoicePoolDesc *chPool = (SndxVoicePoolDesc *)g_sndxEngineCtx->m_voicePool;
		for (i = 0; i < desc->m_channels; ++i) {
			err = sndxVoicePoolAlloc(&ctx, (uint8_t)i, chPool, 0, chPool->m_count - 1u);
			if (err < 0)
				return err;
			if ((g_sndxApiFlags & 0x40000u) != 0 || g_sndxLogVoiceState != 0) {
				int ownerId = sndxInstanceGetOwnerId(voice->m_ownerKey);
				sndxLogPrintf(0, 0x40000, 0, NULL, 0,
					      "$%x,$%p,%d:VOICE_ALLOC_CHANNEL %d/%d\n",
					      ownerId, voice->m_ownerTag,
					      voice->m_channels[i]->m_id, i, desc->m_channels);
			}
		}
	}
	err = sndxEngineVoiceAllocEnd(&ctx);
	if (err < 0)
		return sndxEngineLogLocal(err, SNDX_ENGINE_SOURCE_FILE, 686,
					  "Failed to allocate end\n");
	return err;
}

typedef struct SndxVoiceCmdSegment {
	int m_waveType;               /* 0x00 */
	uint32_t m_sampleRate;        /* 0x04 */
	uint32_t m_sampleRateAlign;   /* 0x08 */
	uint32_t m_dataAddr;          /* 0x0C */
	uint32_t m_dataSize;          /* 0x10 */
	uint8_t m_flagAlign;          /* 0x14 */
	uint8_t m_segmentFlags;       /* 0x15 */
	uint16_t m_loopOffset;        /* 0x16 */
	uint32_t m_sampleCount;       /* 0x18 */
} SndxVoiceCmdSegment;

typedef struct SndxVoiceCmdWave {
	int m_mode;                   /* 0x00 */
	SndxVoiceCmdSegment m_segs[8];/* 0x04..0xE4 */
	int m_segCount;               /* 0xE4 */
} SndxVoiceCmdWave;

typedef struct SndxVoiceCmdVolume {
	int m_channel;                /* 0x00 */
	float m_left;                 /* 0x04 */
	float m_right;                /* 0x08 */
	uint32_t m_reserved[6];       /* 0x0C..0x24 */
	uint32_t m_extra[3];          /* 0x24..0x30 */
} SndxVoiceCmdVolume;

typedef struct SndxVoiceCmdFilter {
	int m_type;                   /* 0x00 */
	int m_order;                  /* 0x04 */
	float m_freq;                 /* 0x08 */
	float m_q;                    /* 0x0C */
	float m_gain;                 /* 0x10 */
} SndxVoiceCmdFilter;

typedef struct SndxVoiceCmdSend {
	int m_target;                 /* 0x00 */
	float m_level;                /* 0x04 */
} SndxVoiceCmdSend;

typedef struct SndxVoiceCmdAdsr {
	int m_mode;                   /* 0x00 */
	int m_count;                  /* 0x04 */
	uint32_t m_values[4];         /* 0x08..0x18 */
} SndxVoiceCmdAdsr;

typedef struct SndxSasSegEntry {
	uint8_t m_next;               /* 0x00 */
	uint8_t m_flags;              /* 0x01 */
	uint16_t m_loopOffset;        /* 0x02 */
	uint32_t m_sampleCount;       /* 0x04 */
	uint32_t m_addr;              /* 0x08 */
	uint32_t m_size;              /* 0x0C */
} SndxSasSegEntry;

typedef struct SndxSasWaveParam {
	uint8_t m_headerFlags;        /* 0x00 */
	uint8_t m_groupIdx;           /* 0x01 */
	uint8_t m_format;             /* 0x02 */
	uint8_t m_channelCount;       /* 0x03 */
	uint8_t m_channelIdx;         /* 0x04 */
	uint8_t m_decoderId;          /* 0x05 */
	uint8_t m_pairDecoderId;      /* 0x06 */
	uint8_t m_decoderAlign;       /* 0x07 */
	uint32_t m_sampleRate;        /* 0x08 */
	SndxSasSegEntry *m_segs;      /* 0x0C */
} SndxSasWaveParam;

typedef struct SndxSasVolPair {
	float m_left;                 /* 0x00 */
	float m_right;                /* 0x04 */
} SndxSasVolPair;

typedef struct SndxSasVolParam {
	uint32_t m_reserved;          /* 0x00 */
	SndxSasVolPair *m_pair;       /* 0x04 */
} SndxSasVolParam;

typedef struct SndxSasAdsrParam {
	uint8_t m_enabled;            /* 0x00 */
	uint8_t m_pad[3];             /* 0x01..0x04 */
	uint8_t m_attackMode;         /* 0x04 */
	uint8_t m_sustainMode;        /* 0x05 */
	uint8_t m_decayMode;          /* 0x06 */
	uint8_t m_releaseMode;        /* 0x07 */
	uint32_t m_attackRate;        /* 0x08 */
	uint32_t m_sustainLevel;      /* 0x0C */
	uint32_t m_sustainRate;       /* 0x10 */
	uint32_t m_decayRate;         /* 0x14 */
	uint32_t m_releaseRate;       /* 0x18 */
} SndxSasAdsrParam;

typedef struct SndxSasEnvStage {
	int m_type;                   /* 0x00 */
	float m_level;                /* 0x04 */
	uint32_t m_rate;              /* 0x08 */
} SndxSasEnvStage;

typedef struct SndxSasEnvParam {
	uint8_t m_attackCount;        /* 0x00 */
	uint8_t m_releaseCount;       /* 0x01 */
	uint8_t m_pad[2];             /* 0x02..0x04 */
	SndxSasEnvStage *m_stages;    /* 0x04 */
} SndxSasEnvParam;

typedef struct SndxSasFilterEntry {
	uint8_t m_type;               /* 0x00 */
	uint8_t m_order;              /* 0x01 */
	uint8_t m_pad[2];             /* 0x02..0x04 */
	float m_freq;                 /* 0x04 */
	float m_q;                    /* 0x08 */
	float m_gain;                 /* 0x0C */
	uint32_t m_reserved[2];       /* 0x10..0x18 */
} SndxSasFilterEntry;

typedef struct SndxSasFilterParam {
	unsigned int m_mask;          /* 0x00 */
	uint32_t m_reserved[2];       /* 0x04..0x0C */
	SndxSasFilterEntry *m_entries;/* 0x0C */
} SndxSasFilterParam;

typedef struct SndxSasSendParam {
	unsigned int m_mask;          /* 0x00 */
	uint32_t m_reserved;          /* 0x04 */
	SndxRackSendEntry *m_entries; /* 0x08 */
} SndxSasSendParam;

typedef struct SndxVoiceSlotRuntime {
	void *m_owner;                /* 0x00 */
	uint16_t m_id;                /* 0x04 */
	uint8_t m_meta[0x32];         /* 0x06..0x38 */
	float m_left;                 /* 0x38 */
	float m_right;                /* 0x3C */
	uint8_t m_meta40[0x18];       /* 0x40..0x58 */
	uint32_t m_extra[3];          /* 0x58..0x64 */
	float m_pitch;                /* 0x64 */
} SndxVoiceSlotRuntime;

typedef struct SndxVoiceCmdState {
	SndxVoiceSlotRuntime *m_decoders[8]; /* 0x00..0x20 */
	SndxVoiceSlotRuntime *m_channels[8]; /* 0x20..0x40 */
	uint8_t m_meta40[0x20];              /* 0x40..0x60 */
	uint8_t m_decoderCount;              /* 0x60 */
	uint8_t m_channelCount;              /* 0x61 */
	uint8_t m_segCursor;                 /* 0x62 */
	uint8_t m_cursorAlign;               /* 0x63 */
	void *m_ownerKey;                    /* 0x64 */
	const void *m_ownerTag;              /* 0x68 */
} SndxVoiceCmdState;

static const uint8_t s_sndxAdsrAttackMode[2] = { 1, 2 };
static const uint8_t s_sndxAdsrDecayMode[4] = { 1, 0, 2, 3 };
static const uint8_t s_sndxAdsrReleaseMode[2] = { 0, 3 };

static inline uint8_t sndxMapWaveFormat(int waveType)
{
	switch (waveType) {
	case 0: return 32;
	case 1: return 33;
	case 4: return 34;
	case 5: return 35;
	case 8: return 36;
	case 9: return 37;
	case 12: return 38;
	case 13: return 39;
	case 16: return 40;
	case 17: return 41;
	case 32:
	case 33: return 48;
	case 34: return 49;
	case 40: return 22;
	case 48: return 16;
	case 49: return 17;
	case 50: return 18;
	case 51: return 19;
	case 52: return 20;
	case 53: return 21;
	case 66: return 66;
	default:
		sndxEngineLogLocal(-8, SNDX_ENGINE_SOURCE_FILE, 857,
				   "Unsupported waveform type (%d)\n", waveType);
		return 0;
	}
}

/* 0x81088222 */
int sndxEngineVoiceCommand(void *voicePtr, int cmdId, const void *data)
{
	SndxVoiceCmdState *voice = (SndxVoiceCmdState *)voicePtr;
	void *sasRack = (void *)(uintptr_t)g_sndxEngineCtx->m_inputRack;
	int ret = 0;

	switch (cmdId) {
	case 0: {
		const SndxVoiceCmdWave *wave = (const SndxVoiceCmdWave *)data;
		int mode = wave->m_mode;
		int endNext;
		int startCursor = 0;
		int sendPlay = 0;
		uint8_t decoderId = 0;
		unsigned int cmdBuf[8];
		int cmdCount = 0;
		unsigned int ch;

		if (voice->m_channelCount == 0 || voice->m_channels[0] == NULL)
			return -1;
		if (mode <= 1) {
			if (mode < 0) {
				return sndxEngineLogLocal(-1, SNDX_ENGINE_SOURCE_FILE, 936,
							  "Unknown segment type (%d)\n", mode);
			}
			endNext = (mode <= 0) ? -1 : -2;
		} else if (mode <= 2) {
			uint32_t stateBuf[4];
			int stateErr = sndxSasGetEngineStates(
				sasRack,
				(unsigned int)voice->m_channels[0]->m_id | 0x20000000u,
				stateBuf);
			int freeSlots;
			if (stateErr < 0)
				return -1;
			freeSlots = (((int)voice->m_segCursor - (int)stateBuf[1] + 8) & 7) - 2;
			if (freeSlots < 0)
				freeSlots = 0;
			if (wave->m_segCount <= freeSlots)
				return -4;
			endNext = -2;
			startCursor = voice->m_segCursor;
			sendPlay = 1;
		} else if (mode == 3) {
			endNext = -1;
			startCursor = voice->m_segCursor;
			sendPlay = 1;
		} else {
			return sndxEngineLogLocal(-1, SNDX_ENGINE_SOURCE_FILE, 936,
						  "Unknown segment type (%d)\n", mode);
		}
		if (voice->m_decoderCount != 0)
			decoderId = (uint8_t)voice->m_decoders[0]->m_id;

		for (ch = 0; ch < voice->m_channelCount; ++ch) {
			SndxVoiceSlotRuntime *slot = voice->m_channels[ch];
			SndxVoiceSlotRuntime *dec = (ch < voice->m_decoderCount)
				? voice->m_decoders[ch] : NULL;
			SndxSasWaveParam *param = NULL;
			int cursor = startCursor;
			int i;

			if (slot == NULL)
				continue;
			if (sndxSasRackLockParams(sasRack, slot->m_id, (void **)&param) != 0)
				continue;
			for (i = 0; i < wave->m_segCount; ++i) {
				const SndxVoiceCmdSegment *seg = &wave->m_segs[i];
				uint8_t fmt = sndxMapWaveFormat(seg->m_waveType);
				SndxSasSegEntry *dst;

				if (mode == 2) {
					SndxSasSegEntry *prev = &param->m_segs[cursor];
					if (param->m_format == fmt &&
					    prev->m_addr + prev->m_size == seg->m_dataAddr &&
					    seg->m_loopOffset == 0) {
						prev->m_size += seg->m_dataSize;
						prev->m_sampleCount += seg->m_sampleCount;
						if ((g_sndxApiFlags & 0x40000u) != 0 ||
						    g_sndxLogVoiceState != 0) {
							int ownerId = sndxInstanceGetOwnerId(
								voice->m_ownerKey);
							sndxLogPrintf(
								0, 0x40000, 0, NULL, 0,
								"$%x,$%p,%d:VOICE_ADD_SEGMENT %d/%d,%d,%d,%d,%d\n",
								ownerId, voice->m_ownerTag,
								slot->m_id, ch, voice->m_channelCount,
								cursor, wave->m_segCount,
								seg->m_sampleCount, prev->m_sampleCount);
						}
						continue;
					}
					prev->m_next = (uint8_t)((cursor + 1) & 7);
					cursor = (cursor + 1) & 7;
				}
				param->m_groupIdx = 0;
				param->m_format = fmt;
				param->m_channelCount = voice->m_channelCount;
				param->m_channelIdx = (uint8_t)ch;
				param->m_decoderId = decoderId;
				param->m_pairDecoderId = (dec != NULL) ? (uint8_t)dec->m_id : 0;
				param->m_sampleRate = seg->m_sampleRate;
				dst = &param->m_segs[cursor];
				dst->m_next = (i < wave->m_segCount - 1)
					? (uint8_t)((cursor + 1) & 7) : (uint8_t)endNext;
				dst->m_flags = seg->m_segmentFlags;
				dst->m_sampleCount = seg->m_sampleCount;
				dst->m_loopOffset = seg->m_loopOffset;
				if (seg->m_waveType == 40) {
					dst->m_addr = seg->m_sampleRate;
				} else {
					dst->m_addr = seg->m_dataAddr;
					dst->m_size = seg->m_dataSize;
				}
				if ((g_sndxApiFlags & 0x40000u) != 0 || g_sndxLogVoiceState != 0) {
					int ownerId = sndxInstanceGetOwnerId(voice->m_ownerKey);
					sndxLogPrintf(
						0, 0x40000, 0, NULL, 0,
						"$%x,$%p,%d:VOICE_SEGMENT %d/%d,%d,%d,%d,%d/%d,$%p,%d,%d,%d\n",
						ownerId, voice->m_ownerTag, slot->m_id,
						ch, voice->m_channelCount, mode, fmt,
						seg->m_segmentFlags, cursor, wave->m_segCount,
						(const void *)(uintptr_t)seg->m_dataAddr,
						seg->m_loopOffset,
						seg->m_loopOffset + seg->m_sampleCount,
						seg->m_sampleCount);
				}
				if (mode == 0 || mode == 1)
					cursor = (cursor + 1) & 7;
			}
			if (mode == 3)
				param->m_segs[cursor].m_next = (uint8_t)endNext;
			sndxSasRackUnlockParams(param);
			voice->m_segCursor = (uint8_t)cursor;
			if (sendPlay)
				cmdBuf[cmdCount++] = (unsigned int)slot->m_id | 0x10060000u;
		}
		if (cmdCount != 0) {
			int sendErr = sndxSasSendCommands(sasRack, cmdBuf, cmdCount);
			if (sendErr < 0)
				sndxEngineLogLocal(-1, SNDX_ENGINE_SOURCE_FILE, 1074,
						   "Failed to set play evnet (%X)\n", sendErr);
		}
		return ret;
	}
	case 1: {
		const SndxVoiceCmdVolume *vol = (const SndxVoiceCmdVolume *)data;
		unsigned int ch;

		for (ch = 0; ch < voice->m_channelCount; ++ch) {
			SndxVoiceSlotRuntime *slot = voice->m_channels[ch];
			if (slot == NULL || (int)ch != vol->m_channel)
				continue;
			{
				SndxSasVolParam *param = NULL;
				if (sndxSasRackLockParams(sasRack, (unsigned int)slot->m_id | 0x70000u,
							  (void **)&param) == 0) {
					param->m_pair->m_left = vol->m_left;
					param->m_pair->m_right = vol->m_right;
					sndxSasRackUnlockParams(param);
				}
			}
			slot->m_left = vol->m_left;
			slot->m_right = vol->m_right;
			slot->m_extra[0] = vol->m_extra[0];
			slot->m_extra[1] = vol->m_extra[1];
			slot->m_extra[2] = vol->m_extra[2];
			if ((g_sndxApiFlags & 0x40000u) != 0 || g_sndxLogVoiceState != 0) {
				int ownerId = sndxInstanceGetOwnerId(voice->m_ownerKey);
				sndxLogPrintf(0, 0x40000, 0, NULL, 0,
					      "$%x,$%p,%d:VOICE_VOLUME %d/%d,%f,%f\n",
					      ownerId, voice->m_ownerTag, slot->m_id,
					      ch, voice->m_channelCount,
					      (double)vol->m_left, (double)vol->m_right);
			}
		}
		return ret;
	}
	case 2: {
		const float *pitch = (const float *)data;
		unsigned int ch;

		for (ch = 0; ch < voice->m_channelCount; ++ch) {
			SndxVoiceSlotRuntime *slot = voice->m_channels[ch];
			if (slot == NULL)
				continue;
			{
				float *param = NULL;
				if (sndxSasRackLockParams(sasRack, (unsigned int)slot->m_id | 0x10000u,
							  (void **)&param) == 0) {
					*param = *pitch;
					sndxSasRackUnlockParams(param);
				}
			}
			slot->m_pitch = *pitch;
			if ((g_sndxApiFlags & 0x40000u) != 0 || g_sndxLogVoiceState != 0) {
				int ownerId = sndxInstanceGetOwnerId(voice->m_ownerKey);
				sndxLogPrintf(0, 0x40000, 0, NULL, 0,
					      "$%x,$%p,%d:VOICE_PITCH %d/%d,%f\n",
					      ownerId, voice->m_ownerTag, slot->m_id,
					      ch, voice->m_channelCount, (double)*pitch);
			}
		}
		return ret;
	}
	case 3: {
		const SndxVoiceCmdAdsr *adsr = (const SndxVoiceCmdAdsr *)data;
		unsigned int ch;

		for (ch = 0; ch < voice->m_channelCount; ++ch) {
			SndxVoiceSlotRuntime *slot = voice->m_channels[ch];
			SndxSasAdsrParam *param = NULL;
			SndxSasEnvParam *envParam = NULL;

			if (slot == NULL)
				continue;
			if (sndxSasRackLockParams(sasRack, (unsigned int)slot->m_id | 0x30000u,
						  (void **)&param) == 0) {
				if (adsr->m_mode == 1 && adsr->m_values[0] != 0) {
					uint32_t raw = adsr->m_values[0];
					uint8_t atkMode = s_sndxAdsrAttackMode[raw >> 31];
					uint8_t decMode = s_sndxAdsrDecayMode[(raw >> 14) & 3u];
					uint8_t relMode = s_sndxAdsrReleaseMode[(raw & 0x20u) != 0];
					unsigned int relShift = raw & 0x1Fu;
					uint32_t rate;

					param->m_enabled = 1;
					param->m_attackMode = atkMode;
					param->m_sustainMode = 3;
					param->m_decayMode = decMode;
					param->m_releaseMode = relMode;
					rate = 0;
					if (((raw >> 24) & 0x7Fu) != 0x7Fu) {
						unsigned int v = (7u - ((raw >> 24) & 3u)) << 26;
						v >>= (raw >> 26) & 0x1Fu;
						rate = (v > 1u) ? v : 1u;
					}
					param->m_attackRate = rate;
					param->m_sustainLevel = 0x80000000u >> ((raw >> 20) & 0xFu);
					rate = 0;
					if (((raw >> 6) & 0x7Fu) != 0x7Fu) {
						unsigned int exp = (raw >> 8) & 0x1Fu;
						unsigned int base = 7u - ((raw >> 6) & 3u);
						unsigned int v = (decMode == 3)
							? ((base << 24) >> exp)
							: ((base << 26) >> exp);
						rate = (v > 1u) ? v : 1u;
					}
					param->m_decayRate = rate;
					rate = 0;
					if (relShift < 0x1Fu) {
						unsigned int v = relMode
							? (0x80000000u >> relShift)
							: (0x40000000u >> (relShift + 2u));
						rate = (v > 1u) ? v : 1u;
					}
					param->m_releaseRate = rate;
					param->m_sustainRate = (((raw >> 16) & 0xFu) + 1u) << 26;
				} else {
					param->m_enabled = 0;
				}
				sndxSasRackUnlockParams(param);
			}
			if (sndxSasRackLockParams(sasRack, (unsigned int)slot->m_id | 0x20000u,
						  (void **)&envParam) == 0) {
				envParam->m_attackCount = 0;
				envParam->m_releaseCount = 0;
				if (adsr->m_mode == 2) {
					int i;
					for (i = 0; i < adsr->m_count; ++i) {
						uint32_t raw = adsr->m_values[i];
						uint32_t kind = (raw >> 24) & 0x7Fu;
						SndxSasEnvStage *st = &envParam->m_stages[i];
						int type = 0;
						if (kind != 0) {
							if (kind <= 1u)
								type = 1;
							else if (kind <= 2u)
								type = 2;
							else if (kind <= 3u)
								type = 3;
							else if (kind <= 4u)
								type = 4;
						}
						st->m_type = type;
						st->m_level = (float)((raw >> 16) & 0xFFu) * 0.0078125f;
						st->m_rate = (raw & 0xFFFu) << ((raw >> 12) & 0xFu);
						if ((raw & 0x80000000u) != 0)
							++envParam->m_releaseCount;
						else
							++envParam->m_attackCount;
					}
				}
				sndxSasRackUnlockParams(envParam);
			}
			if ((g_sndxApiFlags & 0x40000u) != 0 || g_sndxLogVoiceState != 0) {
				int ownerId = sndxInstanceGetOwnerId(voice->m_ownerKey);
				sndxLogPrintf(0, 0x40000, 0, NULL, 0,
					      "$%x,$%p,%d:VOICE_ADSR %d/%d,%d,$%x,$%x,$%x,$%x\n",
					      ownerId, voice->m_ownerTag, slot->m_id,
					      ch, voice->m_channelCount, adsr->m_mode,
					      adsr->m_values[0], adsr->m_values[1],
					      adsr->m_values[2], adsr->m_values[3]);
			}
		}
		return ret;
	}
	case 5: {
		const float *io = (const float *)data;
		unsigned int ch;

		for (ch = 0; ch < voice->m_channelCount; ++ch) {
			SndxVoiceSlotRuntime *slot = voice->m_channels[ch];
			if (slot == NULL)
				continue;
			{
				float *param = NULL;
				if (sndxSasRackLockParams(sasRack, (unsigned int)slot->m_id | 0x50000u,
							  (void **)&param) == 0) {
					param[0] = io[0];
					param[1] = io[1];
					sndxSasRackUnlockParams(param);
				}
			}
			if ((g_sndxApiFlags & 0x40000u) != 0 || g_sndxLogVoiceState != 0) {
				int ownerId = sndxInstanceGetOwnerId(voice->m_ownerKey);
				sndxLogPrintf(0, 0x40000, 0, NULL, 0,
					      "$%x,$%p,%d:VOICE_FILTER_IO %d/%d,%f,%f\n",
					      ownerId, voice->m_ownerTag, slot->m_id,
					      ch, voice->m_channelCount,
					      (double)io[0], (double)io[1]);
			}
		}
		return ret;
	}
	case 6: {
		unsigned int ch;

		for (ch = 0; ch < voice->m_channelCount; ++ch) {
			SndxVoiceSlotRuntime *slot = voice->m_channels[ch];
			if (slot == NULL)
				continue;
			{
				unsigned int *param = NULL;
				if (sndxSasRackLockParams(sasRack, (unsigned int)slot->m_id | 0x60000u,
							  (void **)&param) == 0) {
					*param = 0;
					sndxSasRackUnlockParams(param);
				}
			}
			if ((g_sndxApiFlags & 0x40000u) != 0 || g_sndxLogVoiceState != 0) {
				int ownerId = sndxInstanceGetOwnerId(voice->m_ownerKey);
				sndxLogPrintf(0, 0x40000, 0, NULL, 0,
					      "$%x,$%p,%d:VOICE_FILTER_RESET %d/%d\n",
					      ownerId, voice->m_ownerTag, slot->m_id,
					      ch, voice->m_channelCount);
			}
		}
		return ret;
	}
	case 7:
	case 8:
	case 9:
	case 10: {
		const SndxVoiceCmdFilter *flt = (const SndxVoiceCmdFilter *)data;
		int idx = cmdId - 7;
		unsigned int bit = 1u << idx;
		unsigned int ch;

		for (ch = 0; ch < voice->m_channelCount; ++ch) {
			SndxVoiceSlotRuntime *slot = voice->m_channels[ch];
			SndxSasFilterParam *param = NULL;

			if (slot == NULL)
				continue;
			if (sndxSasRackLockParams(sasRack, (unsigned int)slot->m_id | 0x60000u,
						  (void **)&param) == 0) {
				static const uint8_t s_typeMap[9] = { 0, 1, 2, 4, 5, 3, 8, 6, 7 };
				SndxSasFilterEntry *entry = &param->m_entries[idx];
				if (flt->m_type >= 1 && flt->m_type <= 8 &&
				    flt->m_order >= 0 && flt->m_order <= 4) {
					entry->m_type = s_typeMap[flt->m_type];
					entry->m_order = (uint8_t)flt->m_order;
					entry->m_freq = flt->m_freq;
					entry->m_q = flt->m_q;
					entry->m_gain = flt->m_gain;
					param->m_mask |= bit;
				} else {
					param->m_mask &= ~bit;
				}
				sndxSasRackUnlockParams(param);
			}
			if ((g_sndxApiFlags & 0x40000u) != 0 || g_sndxLogVoiceState != 0) {
				int ownerId = sndxInstanceGetOwnerId(voice->m_ownerKey);
				sndxLogPrintf(0, 0x40000, 0, NULL, 0,
					      "$%x,$%p,%d:VOICE_FILTER %d/%d,%d,%d,%d,%f,%f,%f\n",
					      ownerId, voice->m_ownerTag, slot->m_id,
					      ch, voice->m_channelCount, idx,
					      flt->m_type, flt->m_order,
					      (double)flt->m_freq, (double)flt->m_q,
					      (double)flt->m_gain);
			}
		}
		return ret;
	}
	case 12: {
		unsigned int ch;

		for (ch = 0; ch < voice->m_channelCount; ++ch) {
			SndxVoiceSlotRuntime *slot = voice->m_channels[ch];
			SndxSasSendParam *param = NULL;

			if (slot == NULL)
				continue;
			if (sndxSasRackLockParams(sasRack, (unsigned int)slot->m_id | 0x80000u,
						  (void **)&param) == 0) {
				param->m_mask = 1u;
				param->m_entries[0].m_target = 0;
				param->m_entries[0].m_level = 1.0f;
				sndxSasRackUnlockParams(param);
			}
			if ((g_sndxApiFlags & 0x40000u) != 0 || g_sndxLogVoiceState != 0) {
				int ownerId = sndxInstanceGetOwnerId(voice->m_ownerKey);
				sndxLogPrintf(0, 0x40000, 0, NULL, 0,
					      "$%x,$%p,%d:VOICE_SEND_RESET %d/%d\n",
					      ownerId, voice->m_ownerTag, slot->m_id,
					      ch, voice->m_channelCount);
			}
		}
		return ret;
	}
	case 13:
	case 14:
	case 15:
	case 16: {
		const SndxVoiceCmdSend *snd = (const SndxVoiceCmdSend *)data;
		int idx = cmdId - 13;
		unsigned int bit = 1u << idx;
		unsigned int ch;

		for (ch = 0; ch < voice->m_channelCount; ++ch) {
			SndxVoiceSlotRuntime *slot = voice->m_channels[ch];
			SndxSasSendParam *param = NULL;

			if (slot == NULL)
				continue;
			if (sndxSasRackLockParams(sasRack, (unsigned int)slot->m_id | 0x80000u,
						  (void **)&param) == 0) {
				if (snd->m_target < 0) {
					param->m_mask &= ~bit;
				} else {
					param->m_mask |= bit;
					param->m_entries[idx].m_target = (uint8_t)snd->m_target;
					param->m_entries[idx].m_level = snd->m_level;
				}
				sndxSasRackUnlockParams(param);
			}
			if ((g_sndxApiFlags & 0x40000u) != 0 || g_sndxLogVoiceState != 0) {
				int ownerId = sndxInstanceGetOwnerId(voice->m_ownerKey);
				sndxLogPrintf(0, 0x40000, 0, NULL, 0,
					      "$%x,$%p,%d:VOICE_SEND %d/%d,%d,%d,%f\n",
					      ownerId, voice->m_ownerTag, slot->m_id,
					      ch, voice->m_channelCount, idx,
					      snd->m_target, (double)snd->m_level);
			}
		}
		return ret;
	}
	default:
		sndxEngineLogLocal(-7, SNDX_ENGINE_SOURCE_FILE, 1577,
				   "Unknown parameter (%d)\n", cmdId);
		return 0;
	}
}
