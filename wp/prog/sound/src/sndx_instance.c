#include "sndx_system.h"
#include "sndx_helpers.h"

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

typedef struct SndxInstanceObject {
	int m_handle;              /* 0x000 */
	uint8_t m_headPad[0x0C - 0x04];
	int m_lockWord;            /* 0x00C */
	uint8_t m_metaA[0x24 - 0x10];
	int m_errorState;          /* 0x024 */
	uint8_t m_metaB[0x88 - 0x28];
	uint16_t m_statusFlags;    /* 0x088 */
	uint8_t m_metaC[0x8E - 0x8A];
	uint8_t m_isPaused;        /* 0x08E */
	uint8_t m_isMuted;         /* 0x08F */
	uint8_t m_metaFlag[0x92 - 0x90];
	uint8_t m_isDuckable;      /* 0x092 */
	uint8_t m_metaLock[0x9C - 0x93];
	unsigned int m_paramLock;  /* 0x09C */
	uint8_t m_voiceParams[0x170 - 0xA0];
	unsigned int m_categoryMask; /* 0x170 */
	uint16_t m_baseVolumeQ14;  /* 0x174 */
	uint16_t m_fadeVolumeQ14;  /* 0x176 */
	uint8_t m_metaD[0x190 - 0x178];
	uint8_t m_releaseFlag;     /* 0x190 */
	uint8_t m_metaGain;        /* 0x191 */
	int16_t m_gainQ14;         /* 0x192 */
	uint8_t m_metaVol[0x198 - 0x194];
	float m_currentVolume;     /* 0x198 */
	float m_targetVolume;      /* 0x19C */
	uint8_t m_tail[0x280 - 0x1A0];
} SndxInstanceObject;

typedef struct SndxCategoryEntry {
	int16_t m_volumeQ14;
	uint8_t m_catMeta[14];
} SndxCategoryEntry;

typedef struct SndxInstanceState {
	uint8_t m_header[0x1C];
	SndxInstanceObject *m_instances; /* 0x1C */
	unsigned int m_maxInstances;     /* 0x20 */
	unsigned int m_handleMin;        /* 0x24 */
	unsigned int m_handleMax;        /* 0x28 */
	unsigned int m_handleMask;       /* 0x2C */
	unsigned int m_stateFlags;       /* 0x30 */
	int16_t m_masterVolumeQ14;       /* 0x34 */
	int16_t m_categoryVolQ14[32];    /* 0x36 */
	uint8_t m_categoryState[0x10C - 0x76];
	SndxCategoryEntry m_categories[31]; /* 0x10C */
	uint8_t m_duckAlign[0x308 - (0x10C + 31 * 16)];
	int m_duckOverride;              /* 0x308 */
} SndxInstanceState;

typedef struct SndxInstancePlayParam {
	unsigned int m_size;
	int m_resourceHandle;
	int m_parentHandle;
	uint8_t m_groupId;
	uint8_t m_priority;
	uint16_t m_flags;
	unsigned int m_userData;
	unsigned int m_index;
} SndxInstancePlayParam;

SndxInstanceState *g_sndxInstanceCtx = NULL;

extern int sndxLogOutput(int channel, int level, int err, const char *file, int line,
			 const char *fmt, va_list args);
extern int wpSndxLog(int channel, const char *func, const char *fmt, int lr, int result,
		     void *argsPtr);
extern void sndxEngineFlushState(void);
extern unsigned int sndxInstanceCollectFiltered(SndxInstanceObject **outList,
						unsigned int maxCount, const int *filter,
						unsigned int filterCount, int flag);
extern int sndxAudioGetDuckState(void);
extern void sndxVoiceSetParam(void *voiceParams, int paramId, int value);
extern int sndxInstanceStart(const SndxInstancePlayParam *param, int a, int b, int c,
			     unsigned int flags);
extern int sndxInstanceCommand(int handle, int cmd, const float *args, int argCount,
			       const char *cmdName);
extern int sndxInstanceCommandList(const unsigned int *target, int cmd, const void *arg,
				   int argCount, int flags);
extern int sndxResourceFindToneByName(int resourceHandle, const char *name, int *outHandle);

int sndxInstanceLogError(int err, const char *file, int line, const char *fmt, ...)
{
	va_list args;

	va_start(args, fmt);
	if ((g_sndxApiFlags & 1u) != 0 || g_sndxLogErrState != 0)
		sndxLogOutput(0, 1, err, file, line, fmt, args);
	va_end(args);
	return err;
}

static void sndxInstanceReleaseLock(SndxInstanceObject *inst)
{
	unsigned int *lockPtr = (unsigned int *)&inst->m_lockWord;
	int cur;
	unsigned int got;

	do {
		cur = inst->m_lockWord;
		do {
			got = __ldrex(lockPtr);
		} while (got == (unsigned int)cur &&
			 __strex(((unsigned int)cur & 0x80000000u) |
				 (((unsigned int)cur & 0x7FFFFFFFu) - 1u),
				 lockPtr) != 0);
	} while (got != (unsigned int)cur);
}

int sndxInstanceAcquire(int handle, unsigned char requireActive, const char *funcName,
			void **outInstance)
{
	SndxInstanceState *ctx = g_sndxInstanceCtx;
	unsigned int masked;
	unsigned int index;
	SndxInstanceObject *inst;
	unsigned int *lockPtr;
	int cur;
	unsigned int got;

	*outInstance = NULL;
	masked = (unsigned int)handle & ctx->m_handleMask;
	if (ctx->m_handleMin > masked || masked > ctx->m_handleMax) {
		if (funcName != NULL)
			sndxInstanceLogError(
				-9, "c:/projects/sndx_systems/source/sndx/sndx_instance.c", 332,
				"sceSndxInstance%s() unknown handle (%d)\n", funcName, handle);
		return -9;
	}
	index = masked - ctx->m_handleMin;
	if ((int)index < 0) {
		if (funcName != NULL)
			sndxInstanceLogError(
				-9, "c:/projects/sndx_systems/source/sndx/sndx_instance.c", 332,
				"sceSndxInstance%s() unknown handle (%d)\n", funcName, handle);
		return -9;
	}
	inst = &ctx->m_instances[index];
	lockPtr = (unsigned int *)&inst->m_lockWord;
	do {
		cur = inst->m_lockWord;
		if (cur < 0)
			return -9;
		do {
			got = __ldrex(lockPtr);
		} while (got == (unsigned int)cur && __strex(cur + 1, lockPtr) != 0);
	} while (got != (unsigned int)cur);
	if (inst->m_handle != handle) {
		sndxInstanceReleaseLock(inst);
		return -9;
	}
	if ((inst->m_statusFlags & 1u) == 0 ||
	    (requireActive != 0 &&
	     ((inst->m_voiceParams[0xB8 - 0xA0] & 0x40u) != 0 || inst->m_releaseFlag != 0))) {
		sndxInstanceReleaseLock(inst);
		return -9;
	}
	*outInstance = inst;
	return 0;
}

int sndxSystemRebindAlias(int handle)
{
	unsigned int target[2];
	unsigned char buf[32];

	target[0] = 2;
	target[1] = (unsigned int)handle;
	return sndxInstanceCommandList(target, 8, buf, 0, 0);
}

int sndxSystemStopResource(int handle)
{
	unsigned int target[2];
	unsigned int arg[8];

	target[0] = 2;
	target[1] = (unsigned int)handle;
	arg[0] = 0;
	return sndxInstanceCommandList(target, 1, arg, 0, 0);
}

static void sndxSpinLockU32(unsigned int *lockPtr)
{
	unsigned int tries = 0;
	unsigned int got;

	for (;;) {
		do {
			got = __ldrex(lockPtr);
		} while (got == 0 && __strex(1u, lockPtr) != 0);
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

static void sndxSpinUnlockU32(unsigned int *lockPtr)
{
	unsigned int got;

	do {
		do {
			got = __ldrex(lockPtr);
		} while (got == 1u && __strex(0u, lockPtr) != 0);
	} while (got != 1u);
}

void sndxEngineFlushState(void)
{
	SndxInstanceState *ctx = g_sndxInstanceCtx;
	int filter[1];
	SndxInstanceObject *list[ctx->m_maxInstances];
	unsigned int count;
	unsigned int i;

	filter[0] = 1;
	count = sndxInstanceCollectFiltered(list, ctx->m_maxInstances, filter, 1u, 1);
	for (i = 0; i < count; i++) {
		SndxInstanceObject *inst = list[i];
		int vol = 0;
		int ducked = 0;

		sndxSpinLockU32(&inst->m_paramLock);
		if (inst->m_isDuckable != 0) {
			int duckState = sndxAudioGetDuckState();
			if (duckState > 0 && duckState <= 1)
				ducked = 1;
			else if (duckState == 0 && g_sndxInstanceCtx->m_duckOverride == 0)
				ducked = 1;
		}
		if (ducked == 0) {
			SndxInstanceState *st = g_sndxInstanceCtx;
			unsigned int mask = inst->m_categoryMask;
			int idx = 0;
			vol = (((int)inst->m_baseVolumeQ14 * (int)inst->m_fadeVolumeQ14) >> 14) *
				      (int)st->m_masterVolumeQ14 >>
			      14;
			while (mask != 0) {
				if ((mask & 1u) != 0) {
					vol = (vol * (int)st->m_categoryVolQ14[idx]) >> 14;
					vol = (vol * (int)st->m_categories[idx].m_volumeQ14) >> 14;
				}
				mask >>= 1;
				++idx;
			}
			vol = ((int)inst->m_gainQ14 * vol) >> 14;
		}
		sndxVoiceSetParam(inst->m_voiceParams, 3, vol);
		sndxSpinUnlockU32(&inst->m_paramLock);
	}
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

int sceSndxInstanceSetMasterVolume(float volume)
{
	float args[1];
	int ret;

	args[0] = volume;
	ret = sndxEnterApi();
	if (ret == 0) {
		float clamped = args[0];
		if (clamped < 0.0f)
			clamped = 0.0f;
		else if (clamped > 1.0f)
			clamped = 1.0f;
		args[0] = clamped;
		g_sndxInstanceCtx->m_masterVolumeQ14 = (int16_t)(int)(clamped * 16384.0f);
		sndxEngineFlushState();
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInstanceSetMasterVolume", "F",
			  (int)(uintptr_t)__builtin_return_address(0), ret, args);
	return ret;
}

int sceSndxInstancePlay(int resourceHandle, unsigned int index, unsigned int flags)
{
	struct {
		int resourceHandle;
		unsigned int index;
		unsigned int flags;
	} args;
	int ret;

	args.resourceHandle = resourceHandle;
	args.index = index;
	args.flags = flags;
	ret = sndxEnterApi();
	if (ret == 0) {
		SndxInstancePlayParam param;
		param.m_size = 24;
		param.m_resourceHandle = args.resourceHandle;
		param.m_parentHandle = -1;
		param.m_groupId = 0xFFu;
		param.m_priority = 0x80u;
		param.m_flags = (uint16_t)flags;
		param.m_userData = 0;
		param.m_index = index;
		ret = sndxInstanceStart(&param, 0, 0, 0, flags);
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInstancePlay", "H U X",
			  (int)(uintptr_t)__builtin_return_address(0), ret, &args);
	return ret;
}

int sceSndxInstancePlayByName(int resourceHandle, const char *name, unsigned int flags)
{
	struct {
		int resourceHandle;
		const char *name;
		unsigned int flags;
	} args;
	int ret;

	args.resourceHandle = resourceHandle;
	args.name = name;
	args.flags = flags;
	ret = sndxEnterApi();
	if (ret == 0) {
		int resolvedHandle = 0;
		int findRet = sndxResourceFindToneByName(args.resourceHandle, name, &resolvedHandle);
		if (findRet >= 0) {
			SndxInstancePlayParam param;
			param.m_size = 24;
			param.m_resourceHandle = resolvedHandle;
			param.m_parentHandle = -1;
			param.m_groupId = 0xFFu;
			param.m_priority = 0x80u;
			param.m_flags = (uint16_t)flags;
			param.m_userData = 0;
			param.m_index = (unsigned int)findRet;
			ret = sndxInstanceStart(&param, 0, 0, 0, flags);
		} else {
			ret = sndxInstanceLogError(
				findRet, "c:/projects/sndx_systems/source/sndx/sndx_instance.c",
				2246, "Unknown sound name (%s)\n", name);
		}
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInstancePlayByName", "H T X",
			  (int)(uintptr_t)__builtin_return_address(0), ret, &args);
	return ret;
}

int sceSndxInstanceDoFade(int handle, float targetVolume, float duration)
{
	struct {
		int handle;
		float targetVolume;
		float duration;
	} args;
	int ret;

	args.handle = handle;
	args.targetVolume = targetVolume;
	args.duration = duration;
	ret = sndxEnterApi();
	if (ret == 0) {
		float cmdArgs[3];
		cmdArgs[0] = 0.0f;
		cmdArgs[1] = targetVolume;
		cmdArgs[2] = duration;
		ret = sndxInstanceCommand(args.handle, 5, cmdArgs, 1, "Fade");
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInstanceDoFade", "H F F",
			  (int)(uintptr_t)__builtin_return_address(0), ret, &args);
	return ret;
}

int sceSndxInstanceSetVolume(int handle, float volume)
{
	struct {
		int handle;
		float volume;
	} args;
	int ret;

	args.handle = handle;
	args.volume = volume;
	ret = sndxEnterApi();
	if (ret == 0) {
		float cmdArgs[1];
		cmdArgs[0] = volume;
		ret = sndxInstanceCommand(args.handle, 10, cmdArgs, 1, "SetVolume");
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInstanceSetVolume", "H F",
			  (int)(uintptr_t)__builtin_return_address(0), ret, &args);
	return ret;
}

int wpSndxStopSound(int handle, float fadeTime)
{
	struct {
		int handle;
		float fadeTime;
	} args;
	int ret;

	args.handle = handle;
	args.fadeTime = fadeTime;
	ret = sndxEnterApi();
	if (ret == 0) {
		float cmdArgs[1];
		cmdArgs[0] = fadeTime;
		ret = sndxInstanceCommand(args.handle, 1, cmdArgs, 0, "Stop");
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInstanceStop", "H F",
			  (int)(uintptr_t)__builtin_return_address(0), ret, &args);
	return ret;
}

int wpSndxGetStatus(int handle)
{
	void *rawInst = NULL;
	int ret;

	ret = sndxEnterApi();
	if (ret != 0)
		return ret;

	if (sndxInstanceAcquire(handle, 1, NULL, &rawInst) >= 0) {
		SndxInstanceObject *inst = (SndxInstanceObject *)rawInst;
		int lockWord;
		unsigned int cur;

		ret = (int)inst->m_statusFlags;
		if (inst->m_currentVolume < inst->m_targetVolume)
			ret |= 0x40;
		if (inst->m_isPaused != 0)
			ret |= 0x08;
		if (inst->m_isMuted != 0)
			ret |= 0x10;
		if (inst->m_errorState < 0)
			ret |= 0x200;

		do {
			lockWord = inst->m_lockWord;
			do {
				cur = __ldrex((unsigned int *)&inst->m_lockWord);
			} while (cur == (unsigned int)lockWord &&
				 __strex(((unsigned int)lockWord & 0x80000000u) |
						 (((unsigned int)lockWord & 0x7FFFFFFFu) - 1u),
					 (unsigned int *)&inst->m_lockWord) != 0);
		} while (cur != (unsigned int)lockWord);
	} else {
		ret = 0;
	}

	if (sndxLeaveApi() != 0)
		return -3;
	return ret;
}
