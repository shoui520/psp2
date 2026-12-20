#include "sndx_helpers.h"

#include <arm_neon.h>
#include <stddef.h>
#include <stdint.h>

extern int sndxSasLogError(int code, const char *fmt, ...);
extern void sndxSasZeroMem(void *dst, unsigned int size);
extern void *sndxSasArenaAllocAligned(void *ctx, unsigned int size,
				      unsigned int align, unsigned int zero);
extern void *sndxSasQueryAlloc(void *ctx, unsigned int size, unsigned int zero);
extern int sndxSasParseGetInt(void *query, const char *name, int defVal, int *out);
extern int sndxSasQueryRegister(void *ctx, const void *obj);
extern void sndxSasSetStage(void *stage, void *params);
extern int sndxSynthTermSub(void *sub, int *outMem, int *outSize);
extern float sndxCalcDbToLinear(float db, float minDb);
extern float sndxCalcLogFast(float x);
extern float sndxSasSinf(float x);
extern float sndxSasCosf(float x);
extern float sndxSasSqrtf(float x);
int sndxEqProcess(void *dspObj, void *execArg);
int sndxGainProcess(void *dspObj, void *execArg);
int sndxCompProcess(void *dspObj, void *execArg);
int sndxDelayProcess(void *dspObj, void *execArg);
int sndxChorusProcess(void *dspObj, void *execArg);
int sndxDistProcess(void *dspObj, void *execArg);
int sndxDecimProcess(void *dspObj, void *execArg);
int sndxThruProcess(void *dspObj, void *execArg);
int sndxMatrixProcess(void *dspObj, void *execArg);
int sndxLimiterProcess(void *dspObj, void *execArg);

typedef struct SndxFxSendParam {
	uint8_t m_enabled;
	uint8_t m_align[3];
	float m_levelDb;
} SndxFxSendParam;

typedef struct SndxFxCommonCtrl {
	void *m_owner;
	unsigned int m_portId;
	uint8_t m_bypass;
	uint8_t m_align[2];
	uint8_t m_numSends;
	unsigned int m_sendMask;
	SndxFxSendParam *m_sends;
} SndxFxCommonCtrl;

typedef struct SndxFxCommonParamObj {
	uint8_t m_bypass;
	uint8_t m_numSends;
	uint16_t m_sendMask;
	uint8_t *m_sendEnabled;
	int16_t *m_sendGainQ12;
	uint16_t m_enabledRelOff;
	uint16_t m_gainRelOff;
} SndxFxCommonParamObj;

typedef struct SndxFxCommonDspObj {
	uint8_t m_flags;
	uint8_t m_align[3];
	int16_t *m_sendLevels;
	uint16_t m_levelsRelOff;
	uint16_t m_tailAlign;
} SndxFxCommonDspObj;

typedef struct SndxAt9InitParam {
	unsigned int m_size;
	unsigned int m_totalCh;
} SndxAt9InitParam;

typedef struct SndxAt9DecoderCtrl {
	unsigned int m_size;
	uint32_t m_reservedA[7];
	unsigned int m_bsiSize;
	void *m_bsiPtr;
	unsigned int m_infoSize;
	uint32_t m_reservedB[7];
	uint8_t m_stateFlag;
	uint8_t m_created;
	uint8_t m_align[2];
	uint32_t m_reservedC[2];
	void *m_workBuf;
	uint32_t m_tail;
} SndxAt9DecoderCtrl;

typedef struct SndxAt9Context {
	unsigned int m_baseAddr;
	unsigned int m_totalSize;
	SndxAt9DecoderCtrl *m_ctrls;
	unsigned int m_numCh;
} SndxAt9Context;

extern int sceAudiodecInitLibrary(unsigned int codecType, const SndxAt9InitParam *param);
extern int sceAudiodecDeleteDecoder(SndxAt9DecoderCtrl *ctrl);
extern int sceAudiodecTermLibrary(unsigned int codecType);

int sndxFxCommonInit(void *ctx, void *params, void *state, int offset);
int sndxFxParamObjInit(void *ctx, void *params, void *obj, int offset);
int sndxFxDspObjInit(void *ctx, void *params, void *obj, int offset);
int sndxFxCommonReset(void *ctrlPtr, void *paramPtr, void *dspPtr);
int sndxFxCommonPrepare(void *ctrlPtr, void *paramPtr);

static inline void sndxBitLockU32(unsigned int *lockPtr, unsigned int mask)
{
	unsigned int tries = 0;
	unsigned int cur;
	unsigned int got;

	do {
		for (cur = *lockPtr; (cur & mask) != 0; cur = *lockPtr) {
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
		do {
			got = __ldrex(lockPtr);
		} while (got == cur && __strex(cur | mask, lockPtr) != 0);
	} while (got != cur);
}

static inline void sndxBitOrU32(unsigned int *wordPtr, unsigned int mask)
{
	unsigned int cur;
	unsigned int got;

	do {
		cur = *wordPtr;
		do {
			got = __ldrex(wordPtr);
		} while (got == cur && __strex(cur | mask, wordPtr) != 0);
	} while (got != cur);
}

static inline int sndxBitUnlockU32Checked(unsigned int *lockPtr, unsigned int mask)
{
	unsigned int cur;
	unsigned int got;

	do {
		cur = *lockPtr;
		if ((cur & mask) == 0)
			return -7;
		do {
			got = __ldrex(lockPtr);
		} while (got == cur && __strex(cur & ~mask, lockPtr) != 0);
	} while (got != cur);
	return 0;
}

static inline void sndxBitUnlockU32(unsigned int *lockPtr, unsigned int mask)
{
	unsigned int cur;
	unsigned int got;

	do {
		cur = *lockPtr;
		if ((cur & mask) == 0)
			break;
		do {
			got = __ldrex(lockPtr);
		} while (got == cur && __strex(cur & ~mask, lockPtr) != 0);
	} while (got != cur);
}

typedef struct SndxSynthVoice {
	unsigned int m_lock;
	unsigned int m_dirty;
	uint16_t m_cmdFlags;
	uint16_t m_cmdAlign;
	uint16_t m_keyId;
	uint16_t m_keyAlign;
	uint32_t m_voiceHdr[2];
	uint32_t m_oscParams[6];
	uint32_t m_pitchParams[3];
	uint32_t m_envParams[9];
	uint32_t m_filterParams[4];
	uint32_t m_lfoParams[5];
	uint32_t m_modParams[4];
	uint32_t m_ampParams[4];
	uint32_t m_sendParams[6];
	uint32_t m_auxParams[3];
} SndxSynthVoice;

typedef struct SndxSynthVoiceState {
	uint16_t m_status;
	uint16_t m_keyId;
	uint16_t m_pitch;
	uint16_t m_pitchAlign;
	uint32_t m_frameTag;
	uint8_t m_envStage;
	uint8_t m_stageAlign;
	uint16_t m_envLevel;
	uint64_t m_phaseInfo;
	uint64_t m_samplePos;
} SndxSynthVoiceState;

typedef struct SndxSynthStateOut {
	uint16_t m_status;
	uint16_t m_envStage;
	float m_envLevel;
	float m_pitch;
	uint32_t m_outAlign;
	uint64_t m_phaseInfo;
	uint64_t m_samplePos;
} SndxSynthStateOut;

typedef struct SndxSynthRuntime {
	uint32_t m_header[5];
	SndxSynthVoiceState *m_activeVoices;
	void *m_subHandle;
} SndxSynthRuntime;

typedef struct SndxSynthRack {
	uint32_t m_header[24];
	uint16_t m_numVoices;
	uint16_t m_numVoicesAlign;
	SndxSynthVoice *m_voices;
	uint32_t m_meta[2];
	SndxSynthVoiceState *m_stateBufs[2];
	unsigned int m_frontBuf;
	SndxSynthRuntime *m_runtime;
	unsigned int m_cmdLock;
	unsigned int m_stateLock;
	uint32_t m_stageParams[4];
} SndxSynthRack;

/* 0x810a8142 */
int sndxSynthLockClear(SndxSynthRack *rack)
{
	if (rack != NULL && rack->m_runtime != NULL && rack->m_runtime->m_subHandle != NULL)
		sndxSynthTermSub(rack->m_runtime->m_subHandle, 0, 0);
	return 0;
}

/* 0x810a8160 */
int sndxSynthParamLock(SndxSynthRack *rack, unsigned int paramId, void **outPtr)
{
	unsigned int voiceIdx = paramId & 0xFFFFu;
	if (rack->m_numVoices <= voiceIdx)
		return -4;
	SndxSynthVoice *voice = &rack->m_voices[voiceIdx];
	unsigned int mask;
	switch (paramId >> 16) {
	case 0u:
		*outPtr = voice->m_oscParams;
		mask = 2u;
		break;
	case 1u:
		*outPtr = voice->m_pitchParams;
		mask = 4u;
		break;
	case 2u:
		*outPtr = voice->m_filterParams;
		mask = 16u;
		break;
	case 3u:
		*outPtr = voice->m_envParams;
		mask = 8u;
		break;
	case 4u:
		*outPtr = voice->m_lfoParams;
		mask = 32u;
		break;
	case 5u:
		*outPtr = voice->m_ampParams;
		mask = 64u;
		break;
	case 6u:
		*outPtr = voice->m_sendParams;
		mask = 128u;
		break;
	case 7u:
		*outPtr = voice->m_modParams;
		mask = 256u;
		break;
	case 8u:
		*outPtr = voice->m_auxParams;
		mask = 512u;
		break;
	default:
		return -4;
	}
	sndxBitLockU32(&voice->m_lock, mask);
	return 0;
}

/* 0x810a8284 */
int sndxSynthParamCommit(SndxSynthRack *rack, unsigned int paramId)
{
	unsigned int voiceIdx = paramId & 0xFFFFu;
	if (rack->m_numVoices <= voiceIdx)
		return -4;
	SndxSynthVoice *voice = &rack->m_voices[voiceIdx];
	unsigned int mask;
	switch (paramId >> 16) {
	case 0u: mask = 2u; break;
	case 1u: mask = 4u; break;
	case 2u: mask = 16u; break;
	case 3u: mask = 8u; break;
	case 4u: mask = 32u; break;
	case 5u: mask = 64u; break;
	case 6u: mask = 128u; break;
	case 7u: mask = 256u; break;
	case 8u: mask = 512u; break;
	default: return -4;
	}
	sndxBitOrU32(&voice->m_dirty, mask);
	return sndxBitUnlockU32Checked(&voice->m_lock, mask);
}

/* 0x810a8362 */
int sndxSynthSendCommands(SndxSynthRack *rack, const unsigned int *cmds, unsigned int count)
{
	sndxBitLockU32(&rack->m_cmdLock, 1u);
	for (unsigned int i = 0; i < count; ++i) {
		unsigned int cmd = cmds[i];
		unsigned int voiceIdx = cmd & 0xFFFFu;
		if (rack->m_numVoices > voiceIdx) {
			SndxSynthVoice *voice = &rack->m_voices[voiceIdx];
			sndxBitLockU32(&voice->m_lock, 1u);
			switch (cmd >> 16) {
			case 0x1001u:
				voice->m_cmdFlags = 2u;
				voice->m_keyId = (uint16_t)(voice->m_keyId + 1u);
				break;
			case 0x1002u:
				voice->m_cmdFlags |= 4u;
				break;
			case 0x1003u:
				voice->m_cmdFlags |= 8u;
				break;
			case 0x1004u:
				voice->m_cmdFlags = (uint16_t)((voice->m_cmdFlags & 0xFFCFu) | 0x10u);
				break;
			case 0x1005u:
				voice->m_cmdFlags = (uint16_t)((voice->m_cmdFlags & 0xFFCFu) | 0x20u);
				break;
			case 0x1006u:
				voice->m_cmdFlags |= 0x40u;
				break;
			case 0x1007u:
				voice->m_cmdFlags |= 0x80u;
				break;
			case 0x1008u:
				voice->m_cmdFlags |= 0x100u;
				break;
			default:
				break;
			}
			sndxBitOrU32(&voice->m_dirty, 1u);
			sndxBitUnlockU32(&voice->m_lock, 1u);
		}
	}
	sndxBitUnlockU32(&rack->m_cmdLock, 1u);
	return 0;
}

/* 0x810a85e0 */
int sndxSynthGetState(SndxSynthRack *rack, unsigned int stateId, void *outBuf)
{
	unsigned int kind = stateId >> 16;
	unsigned int startVoice;
	unsigned int voiceCount;

	if (kind > 0x2001u) {
		if (kind > 0x2003u)
			return sndxSasLogError(-4, "Unknown synth state ID (%p,%08X)\n", rack, stateId);
		startVoice = 0;
		voiceCount = rack->m_numVoices;
	} else if (kind > 0x1FFFu) {
		startVoice = stateId & 0xFFFFu;
		voiceCount = 1u;
	} else {
		return sndxSasLogError(-4, "Unknown synth state ID (%p,%08X)\n", rack, stateId);
	}

	sndxBitLockU32(&rack->m_stateLock, 1u);
	const SndxSynthVoiceState *states = rack->m_stateBufs[rack->m_frontBuf];
	if (kind == 0x2000u || kind == 0x2002u) {
		uint16_t *out = (uint16_t *)outBuf;
		for (unsigned int i = 0; i < voiceCount; ++i) {
			const SndxSynthVoiceState *st = &states[startVoice + i];
			if (rack->m_voices[startVoice + i].m_keyId == st->m_keyId) {
				if (st->m_status != 0) {
					out[0] = st->m_status;
					out[1] = st->m_envStage;
				} else {
					out[0] = 0;
					out[1] = 0;
				}
			} else {
				out[0] = 1;
				out[1] = 0;
			}
			out += 2;
		}
	} else {
		SndxSynthStateOut *out = (SndxSynthStateOut *)outBuf;
		for (unsigned int i = 0; i < voiceCount; ++i) {
			const SndxSynthVoiceState *st = &states[startVoice + i];
			if (rack->m_voices[startVoice + i].m_keyId == st->m_keyId) {
				if (st->m_status != 0) {
					out->m_status = st->m_status;
					out->m_envStage = st->m_envStage;
					out->m_envLevel = (float)st->m_envLevel * 0.000061035156f;
					out->m_pitch = (float)st->m_pitch * 0.000030517578f;
					out->m_phaseInfo = st->m_phaseInfo;
					out->m_samplePos = st->m_samplePos;
				} else {
					out->m_status = 0;
					out->m_envStage = 0;
				}
			} else {
				out->m_status = 1;
				out->m_envStage = 0;
				out->m_envLevel = 0.0f;
				out->m_pitch = 0.0f;
				out->m_phaseInfo = 0;
				out->m_samplePos = 0;
			}
			++out;
		}
	}
	sndxBitUnlockU32(&rack->m_stateLock, 1u);
	return 0;
}

/* 0x810a91c0 */
int sndxSynthBeginFrame(SndxSynthRack *rack, void *unused, void *stage)
{
	(void)unused;
	rack->m_runtime->m_activeVoices = rack->m_stateBufs[rack->m_frontBuf ^ 1u];
	sndxSasSetStage(stage, rack->m_stageParams);
	return 0;
}

/* 0x810a91e2 */
int sndxSynthEndFrame(SndxSynthRack *rack)
{
	sndxBitLockU32(&rack->m_stateLock, 1u);
	rack->m_frontBuf ^= 1u;
	sndxBitUnlockU32(&rack->m_stateLock, 1u);
	return 0;
}

typedef struct SndxReverbDelayObj {
	uint32_t m_header[3];
	void *m_buffer;
	unsigned int m_numSamples;
	uint32_t m_body[32];
} SndxReverbDelayObj;

typedef struct SndxReverbPort {
	void *m_owner;
	unsigned int m_portId;
} SndxReverbPort;

typedef struct SndxReverbState {
	uint32_t m_header[22];
	unsigned int m_numSamples;
	unsigned int m_bufBytes;
	unsigned int m_lock;
	unsigned int m_dirty;
	uint32_t m_meta[2];
	uint32_t m_inputCtrl[3];
	SndxReverbPort m_inPort;
	uint32_t m_mode;
	uint32_t m_preset;
	SndxReverbPort m_outPortA;
	uint32_t m_flags;
	SndxReverbPort m_outPortB;
	float m_wetLevel;
	float m_dryLevel;
	float m_damping;
	uint8_t m_enableEarly[4];
	float m_earlyTaps[8];
	uint32_t m_lateMode;
	uint8_t m_enableLate[8];
	float m_lateTaps[10];
	uint8_t m_enableDiff[4];
	float m_diffTaps[4];
	uint32_t m_tailMode;
	uint32_t m_subMeta[5];
	void *m_inputObj;
	SndxReverbDelayObj *m_delayObj;
	uint32_t m_initSlotId;
	void *m_initSlotCb;
	uint32_t m_inputSlotId;
	void *m_inputSlotObj;
	int m_inputSlotHandle;
	uint32_t m_delaySlotId;
	void *m_delaySlotObj;
	int m_delaySlotHandle;
	uint32_t m_tail[20];
} SndxReverbState;

/* 0x810aa5bc */
int sndxReverbNoop(void)
{
	return 0;
}

/* 0x810aa5c0 */
int sndxReverbParamCommit(SndxReverbState *rev, unsigned int paramId)
{
	unsigned int mask;
	switch (paramId >> 16) {
	case 0x8101u: mask = 1u; break;
	case 1u: mask = 2u; break;
	case 2u: mask = 4u; break;
	case 3u: mask = 8u; break;
	default: return -4;
	}
	sndxBitOrU32(&rev->m_dirty, mask);
	return sndxBitUnlockU32Checked(&rev->m_lock, mask);
}

static inline int sndxReverbResetInline(SndxReverbState *rev)
{
	rev->m_flags = 1u;
	rev->m_mode = 0u;
	rev->m_preset = 0u;
	rev->m_wetLevel = 20.0f;
	rev->m_dryLevel = 0.0f;
	rev->m_damping = -30.0f;
	rev->m_enableEarly[0] = 1;
	rev->m_enableEarly[1] = 1;
	rev->m_enableEarly[2] = 1;
	rev->m_enableEarly[3] = 1;
	rev->m_earlyTaps[0] = 6.0f;
	rev->m_earlyTaps[1] = 17.0f;
	rev->m_earlyTaps[2] = 29.0f;
	rev->m_earlyTaps[3] = 41.0f;
	rev->m_earlyTaps[4] = 70.0f;
	rev->m_earlyTaps[5] = 40.0f;
	rev->m_earlyTaps[6] = 15.0f;
	rev->m_earlyTaps[7] = 10.0f;
	rev->m_lateMode = 0u;
	rev->m_enableLate[0] = 1;
	rev->m_enableLate[1] = 1;
	rev->m_enableLate[2] = 1;
	rev->m_enableLate[3] = 1;
	rev->m_enableLate[4] = 1;
	rev->m_enableLate[5] = 1;
	rev->m_enableLate[6] = 1;
	rev->m_enableLate[7] = 1;
	rev->m_lateTaps[0] = 23.25f;
	rev->m_lateTaps[1] = 24.75f;
	rev->m_lateTaps[2] = 26.6f;
	rev->m_lateTaps[3] = 28.25f;
	rev->m_lateTaps[4] = 29.63f;
	rev->m_lateTaps[5] = 31.06f;
	rev->m_lateTaps[6] = 32.44f;
	rev->m_lateTaps[7] = 33.69f;
	rev->m_lateTaps[8] = 95.0f;
	rev->m_lateTaps[9] = 80.0f;
	rev->m_enableDiff[0] = 1;
	rev->m_enableDiff[1] = 1;
	rev->m_enableDiff[2] = 1;
	rev->m_enableDiff[3] = 1;
	rev->m_diffTaps[0] = 11.58f;
	rev->m_diffTaps[1] = 9.19f;
	rev->m_diffTaps[2] = 7.1f;
	rev->m_diffTaps[3] = 4.69f;
	rev->m_tailMode = 0u;
	sndxSasZeroMem(rev->m_delayObj->m_buffer, rev->m_bufBytes);
	rev->m_dirty = 0xFFFFFFFFu;
	return 0;
}

/* 0x810aa66c */
int sndxReverbReset(SndxReverbState *rev)
{
	return sndxReverbResetInline(rev);
}

/* 0x810aa7f0 */
int sndxReverbParamLock(SndxReverbState *rev, unsigned int paramId, void **outPtr)
{
	unsigned int mask;
	switch (paramId >> 16) {
	case 0x8101u:
		*outPtr = &rev->m_inputCtrl[0];
		mask = 1u;
		break;
	case 1u:
		*outPtr = &rev->m_mode;
		mask = 2u;
		break;
	case 2u:
		*outPtr = &rev->m_flags;
		mask = 4u;
		break;
	case 3u:
		*outPtr = &rev->m_wetLevel;
		mask = 8u;
		break;
	default:
		return -4;
	}
	sndxBitLockU32(&rev->m_lock, mask);
	return 0;
}

/* 0x810aa308 */
int sndxReverbCreate(void *ctx, void *params, SndxReverbState **outState)
{
	int numSamples = 0;
	sndxSasParseGetInt(params, "numBufferSamples", 18000, &numSamples);
	if ((unsigned int)numSamples > 0xFFFFu)
		numSamples = 0xFFFF;
	unsigned int bufBytes = (unsigned int)numSamples * 2u;
	SndxReverbState *rev = (SndxReverbState *)sndxSasArenaAllocAligned(ctx, 420u, 16u, 1u);
	sndxFxCommonInit(ctx, params, rev, 104);
	if (rev != NULL) {
		rev->m_inPort.m_owner = rev;
		rev->m_inPort.m_portId = 0x10000u;
		rev->m_outPortA.m_owner = rev;
		rev->m_outPortA.m_portId = 0x20000u;
		rev->m_outPortB.m_owner = rev;
		rev->m_outPortB.m_portId = 0x30000u;
		rev->m_numSamples = (unsigned int)numSamples;
		rev->m_bufBytes = bufBytes;
		rev->m_initSlotId = 0u;
		rev->m_initSlotCb = (void *)sndxReverbNoop;
	}
	void *inputObj = sndxSasQueryAlloc(ctx, 116u, 1u);
	sndxFxParamObjInit(ctx, params, inputObj, 0);
	if (rev != NULL) {
		rev->m_inputObj = inputObj;
		rev->m_inputSlotId = 0u;
		rev->m_inputSlotObj = inputObj;
		rev->m_inputSlotHandle = sndxSasQueryRegister(ctx, inputObj);
	}
	SndxReverbDelayObj *delayObj = (SndxReverbDelayObj *)sndxSasQueryAlloc(ctx, 148u, 1u);
	void *delayBuf = sndxSasArenaAllocAligned(ctx, bufBytes, 16u, 1u);
	sndxFxDspObjInit(ctx, params, delayObj, 0);
	if (rev != NULL) {
		delayObj->m_buffer = delayBuf;
		delayObj->m_numSamples = (unsigned int)numSamples;
		rev->m_delayObj = delayObj;
		rev->m_delaySlotId = 2u;
		rev->m_delaySlotObj = delayObj;
		rev->m_delaySlotHandle = sndxSasQueryRegister(ctx, delayObj);
		sndxReverbResetInline(rev);
	}
	if (outState != NULL)
		*outState = rev;
	return 0;
}

int sndxEqProcess(void *dspObj, void *execArg);
int sndxGainProcess(void *dspObj, void *execArg);
int sndxCompProcess(void *dspObj, void *execArg);
int sndxDelayProcess(void *dspObj, void *execArg);
int sndxChorusProcess(void *dspObj, void *execArg);
int sndxDistProcess(void *dspObj, void *execArg);
int sndxDecimProcess(void *dspObj, void *execArg);
int sndxThruProcess(void *dspObj, void *execArg);
int sndxMatrixProcess(void *dspObj, void *execArg);
int sndxLimiterProcess(void *dspObj, void *execArg);

static inline void sndxMaskLockAllU32(unsigned int *lockPtr)
{
	unsigned int tries = 0;
	unsigned int cur;
	unsigned int got;

	do {
		for (cur = *lockPtr; cur != 0; cur = *lockPtr) {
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
		do {
			got = __ldrex(lockPtr);
		} while (got == cur && __strex(0xFFFFFFFFu, lockPtr) != 0);
	} while (got != cur);
}

static inline unsigned int sndxAtomicTakeZeroU32(unsigned int *wordPtr)
{
	unsigned int cur;
	unsigned int got;

	do {
		cur = *wordPtr;
		do {
			got = __ldrex(wordPtr);
		} while (got == cur && __strex(0u, wordPtr) != 0);
	} while (got != cur);
	return cur;
}

static inline void sndxMaskUnlockAllU32(unsigned int *lockPtr)
{
	unsigned int cur;
	unsigned int got;

	do {
		cur = *lockPtr;
		if (cur == 0)
			break;
		do {
			got = __ldrex(lockPtr);
		} while (got == cur && __strex(0u, lockPtr) != 0);
	} while (got != cur);
}

/* EQ / Multi-band Filter rack plugin (0x810ac400..0x810acf9c) */
typedef struct SndxEqParamObj {
	uint32_t m_header[4];
	uint8_t m_numFilters;
	uint8_t m_hdrAlign[7];
	void *m_bands;
	uint16_t m_bandsRelOff;
	uint16_t m_tailAlign;
} SndxEqParamObj;

typedef struct SndxEqDspObj {
	uint32_t m_header[4];
	void *m_history;
	uint16_t m_historyRelOff;
	uint16_t m_tailAlign;
} SndxEqDspObj;

typedef struct SndxEqBandState {
	uint32_t m_freq;
	uint32_t m_q;
	uint32_t m_gain;
	uint32_t m_type;
} SndxEqBandState;

typedef struct SndxEqState {
	uint32_t m_header[22];
	unsigned int m_lock;
	unsigned int m_dirty;
	unsigned int m_numChannels;
	uint32_t m_ctrl[5];
	void *m_inOwner;
	unsigned int m_inPortId;
	uint8_t m_ctrlMeta[3];
	uint8_t m_numFilters;
	SndxEqBandState *m_bands;
	void *m_outOwner;
	unsigned int m_outPortId;
	uint32_t m_mode;
	uint32_t m_preset;
	uint8_t *m_filterFlags;
	SndxEqParamObj *m_paramObj;
	SndxEqDspObj *m_dspObj;
	uint32_t m_stageSlotId;
	void *m_processCb;
	uint32_t m_paramSlotId;
	void *m_paramSlotObj;
	int m_paramSlotHandle;
	uint32_t m_dspSlotId;
	void *m_dspSlotObj;
	int m_dspSlotHandle;
	uint32_t m_tail[18];
	uint32_t m_version;
} SndxEqState;

/* 0x810ac590 */
int sndxEqNoop(void)
{
	return 0;
}

/* 0x810ac594 */
int sndxEqReset(SndxEqState *eq)
{
	sndxFxCommonReset(eq->m_ctrl, eq->m_paramObj, eq->m_dspObj);
	for (unsigned int i = 0; i < eq->m_numFilters; ++i) {
		eq->m_bands[i].m_freq = 0u;
		eq->m_bands[i].m_q = 0u;
		eq->m_bands[i].m_gain = 0u;
		eq->m_bands[i].m_type = 0u;
	}
	eq->m_mode = 0u;
	eq->m_preset = 0u;
	eq->m_dirty = 0xFFFFFFFFu;
	return 0;
}

/* 0x810ac5de */
int sndxEqParamLock(SndxEqState *eq, unsigned int paramId, void **outPtr)
{
	unsigned int kind = paramId >> 16;
	unsigned int mask;
	if (kind > 1u) {
		if (kind != 0x8101u)
			return -4;
		*outPtr = &eq->m_ctrl[2];
		mask = 1u;
	} else if (kind != 0u) {
		*outPtr = &eq->m_mode;
		mask = 4u;
	} else {
		*outPtr = &eq->m_ctrlMeta[0];
		mask = 2u;
	}
	sndxBitLockU32(&eq->m_lock, mask);
	return 0;
}

/* 0x810ac6be */
int sndxEqParamCommit(SndxEqState *eq, unsigned int paramId)
{
	unsigned int kind = paramId >> 16;
	unsigned int mask;
	if (kind > 1u) {
		if (kind != 0x8101u)
			return -4;
		mask = 1u;
	} else if (kind != 0u) {
		mask = 4u;
	} else {
		mask = 2u;
	}
	sndxBitOrU32(&eq->m_dirty, mask);
	return sndxBitUnlockU32Checked(&eq->m_lock, mask);
}

/* 0x810acf88 */
int sndxEqBeginFrame(SndxEqState *eq, void *unused, void *stage)
{
	(void)unused;
	sndxSasSetStage(stage, &eq->m_stageSlotId);
	return 0;
}

/* 0x810acf98 */
int sndxEqEndFrame(void)
{
	return 0;
}

/* 0x810ac400 */
int sndxEqCreate(void *ctx, void *params, SndxEqState **outState)
{
	int numChannels = 0;
	int numFilters = 0;
	sndxSasParseGetInt(params, "numChannels", 2, &numChannels);
	if ((unsigned int)numChannels < 1u)
		numChannels = 1;
	else if ((unsigned int)numChannels > 8u)
		numChannels = 8;

	sndxSasParseGetInt(params, "numFilters", 4, &numFilters);
	if ((unsigned int)numFilters < 1u)
		numFilters = 1;
	else if ((unsigned int)numFilters > 16u)
		numFilters = 16;

	SndxEqState *eq = (SndxEqState *)sndxSasArenaAllocAligned(ctx, 272u, 16u, 1u);
	if (eq != NULL) {
		eq->m_numChannels = (unsigned int)numChannels;
		eq->m_stageSlotId = 0u;
		eq->m_processCb = (void *)sndxEqProcess;
		eq->m_version = 2u;
	}
	SndxEqBandState *bands = (SndxEqBandState *)sndxSasQueryAlloc(
		ctx, (unsigned int)numFilters * 16u, 1u);
	uint8_t *flags = (uint8_t *)sndxSasQueryAlloc(ctx, (unsigned int)numFilters, 1u);
	sndxFxCommonInit(ctx, params, eq, 100);
	if (eq != NULL) {
		eq->m_filterFlags = flags;
		eq->m_inOwner = eq;
		eq->m_inPortId = 0u;
		eq->m_numFilters = (uint8_t)numFilters;
		eq->m_bands = bands;
		eq->m_outOwner = eq;
		eq->m_outPortId = 0x10000u;
	}
	SndxEqParamObj *paramObj = (SndxEqParamObj *)sndxSasQueryAlloc(ctx, 32u, 1u);
	void *paramData = sndxSasQueryAlloc(ctx, (unsigned int)numFilters * 10u, 1u);
	sndxFxParamObjInit(ctx, params, paramObj, 0);
	if (eq != NULL) {
		paramObj->m_bands = paramData;
		paramObj->m_numFilters = (uint8_t)numFilters;
		paramObj->m_bandsRelOff = (uint16_t)(
			(uintptr_t)paramData - (uintptr_t)&paramObj->m_bandsRelOff);
		eq->m_paramObj = paramObj;
		eq->m_paramSlotId = 0u;
		eq->m_paramSlotObj = paramObj;
		eq->m_paramSlotHandle = sndxSasQueryRegister(ctx, paramObj);
	}
	SndxEqDspObj *dspObj = (SndxEqDspObj *)sndxSasQueryAlloc(ctx, 24u, 1u);
	void *history = sndxSasQueryAlloc(
		ctx, (unsigned int)numChannels * (unsigned int)numFilters * 16u, 1u);
	sndxFxDspObjInit(ctx, params, dspObj, 0);
	if (eq != NULL) {
		dspObj->m_history = history;
		dspObj->m_historyRelOff = (uint16_t)(
			(uintptr_t)history - (uintptr_t)&dspObj->m_historyRelOff);
		eq->m_dspObj = dspObj;
		eq->m_dspSlotId = 2u;
		eq->m_dspSlotObj = dspObj;
		eq->m_dspSlotHandle = sndxSasQueryRegister(ctx, dspObj);
	}
	if (outState != NULL)
		*outState = eq;
	return 0;
}

/* Gain rack plugin (0x810ad4d8..0x810ad900) */
typedef struct SndxGainParamObj {
	uint32_t m_header[4];
	int16_t m_gainQ12;
	uint16_t m_tailAlign;
} SndxGainParamObj;

typedef struct SndxGainState {
	uint32_t m_header[22];
	unsigned int m_lock;
	unsigned int m_dirty;
	uint32_t m_meta;
	uint32_t m_ctrl[5];
	void *m_owner;
	unsigned int m_portId;
	float m_gainDb;
	SndxGainParamObj *m_paramObj;
	void *m_dspObj;
	uint32_t m_stageSlotId;
	void *m_processCb;
	uint32_t m_paramSlotId;
	void *m_paramSlotObj;
	int m_paramSlotHandle;
	uint32_t m_dspSlotId;
	void *m_dspSlotObj;
	int m_dspSlotHandle;
	uint32_t m_tail[18];
	uint32_t m_version;
} SndxGainState;

/* 0x810ad59e */
int sndxGainNoop(void)
{
	return 0;
}

/* 0x810ad5a2 */
int sndxGainReset(SndxGainState *gain)
{
	sndxFxCommonReset(gain->m_ctrl, gain->m_paramObj, gain->m_dspObj);
	gain->m_gainDb = 0.0f;
	gain->m_dirty = 0xFFFFFFFFu;
	return 0;
}

/* 0x810ad5c4 */
int sndxGainParamLock(SndxGainState *gain, unsigned int paramId, void **outPtr)
{
	unsigned int kind = paramId >> 16;
	unsigned int mask;
	if (kind == 0u) {
		*outPtr = &gain->m_gainDb;
		mask = 2u;
	} else if (kind == 0x8101u) {
		*outPtr = &gain->m_ctrl[2];
		mask = 1u;
	} else {
		return -4;
	}
	sndxBitLockU32(&gain->m_lock, mask);
	return 0;
}

/* 0x810ad682 */
int sndxGainParamCommit(SndxGainState *gain, unsigned int paramId)
{
	unsigned int kind = paramId >> 16;
	unsigned int mask;
	if (kind == 0u)
		mask = 2u;
	else if (kind == 0x8101u)
		mask = 1u;
	else
		return -4;
	sndxBitOrU32(&gain->m_dirty, mask);
	return sndxBitUnlockU32Checked(&gain->m_lock, mask);
}

/* 0x810ad722 */
int sndxGainPrepare(SndxGainState *gain)
{
	SndxGainParamObj *paramObj = gain->m_paramObj;
	if (gain->m_dirty != 0u) {
		sndxMaskLockAllU32(&gain->m_lock);
		unsigned int dirty = gain->m_dirty;
		sndxAtomicTakeZeroU32(&gain->m_dirty);
		if ((dirty & 1u) != 0u)
			sndxFxCommonPrepare(gain->m_ctrl, paramObj);
		if ((dirty & 2u) != 0u) {
			float db = gain->m_gainDb;
			if (db < -96.0f)
				db = -96.0f;
			else if (db > 18.0f)
				db = 18.0f;
			float scaled = sndxCalcDbToLinear(db, -96.0f) * 4096.0f;
			if (scaled < -32768.0f)
				scaled = -32768.0f;
			else if (scaled > 32767.0f)
				scaled = 32767.0f;
			paramObj->m_gainQ12 = (int16_t)(int)scaled;
		}
		sndxMaskUnlockAllU32(&gain->m_lock);
	}
	return 0;
}

/* 0x810ad8ea */
int sndxGainBeginFrame(SndxGainState *gain, void *unused, void *stage)
{
	(void)unused;
	sndxSasSetStage(stage, &gain->m_stageSlotId);
	return 0;
}

/* 0x810ad8fa */
int sndxGainEndFrame(void)
{
	return 0;
}

/* 0x810ad4d8 */
int sndxGainCreate(void *ctx, void *params, SndxGainState **outState)
{
	SndxGainState *gain = (SndxGainState *)sndxSasArenaAllocAligned(ctx, 248u, 16u, 1u);
	if (gain != NULL) {
		gain->m_stageSlotId = 0u;
		gain->m_processCb = (void *)sndxGainProcess;
		gain->m_version = 2u;
	}
	sndxFxCommonInit(ctx, params, gain, 100);
	if (gain != NULL) {
		gain->m_owner = gain;
		gain->m_portId = 0u;
	}
	void *paramObj = sndxSasQueryAlloc(ctx, 20u, 1u);
	sndxFxParamObjInit(ctx, params, paramObj, 0);
	if (gain != NULL) {
		gain->m_paramObj = (SndxGainParamObj *)paramObj;
		gain->m_paramSlotId = 0u;
		gain->m_paramSlotObj = paramObj;
		gain->m_paramSlotHandle = sndxSasQueryRegister(ctx, paramObj);
	}
	void *dspObj = sndxSasQueryAlloc(ctx, 16u, 1u);
	sndxFxDspObjInit(ctx, params, dspObj, 0);
	if (gain != NULL) {
		gain->m_dspObj = dspObj;
		gain->m_dspSlotId = 2u;
		gain->m_dspSlotObj = dspObj;
		gain->m_dspSlotHandle = sndxSasQueryRegister(ctx, dspObj);
	}
	if (outState != NULL)
		*outState = gain;
	return 0;
}

/* Compressor / Limiter rack plugin (0x810adc18..0x810ae13c) */
typedef struct SndxCompParamObj {
	uint32_t m_header[4];
	int m_attackStep;
	int m_releaseStep;
	int16_t m_threshQ15;
	int16_t m_ratioQ14;
	int16_t m_makeupQ14;
	int16_t m_mode;
} SndxCompParamObj;

typedef struct SndxCompState {
	uint32_t m_header[22];
	unsigned int m_lock;
	unsigned int m_dirty;
	uint32_t m_meta;
	uint32_t m_ctrl[5];
	void *m_owner;
	unsigned int m_portId;
	uint32_t m_mode;
	float m_attackMs;
	float m_releaseMs;
	float m_ratio;
	float m_thresholdDb;
	float m_makeupDb;
	SndxCompParamObj *m_paramObj;
	void *m_dspObj;
	uint32_t m_stageSlotId;
	void *m_processCb;
	uint32_t m_paramSlotId;
	void *m_paramSlotObj;
	int m_paramSlotHandle;
	uint32_t m_dspSlotId;
	void *m_dspSlotObj;
	int m_dspSlotHandle;
	uint32_t m_tail[18];
	uint32_t m_version;
} SndxCompState;

/* 0x810adce0 */
int sndxCompNoop(void)
{
	return 0;
}

/* 0x810adce4 */
int sndxCompReset(SndxCompState *comp)
{
	sndxFxCommonReset(comp->m_ctrl, comp->m_paramObj, comp->m_dspObj);
	comp->m_mode = 0u;
	comp->m_attackMs = 10.0f;
	comp->m_releaseMs = 100.0f;
	comp->m_ratio = 50.0f;
	comp->m_thresholdDb = -6.0f;
	comp->m_makeupDb = 6.0f;
	comp->m_dirty = 0xFFFFFFFFu;
	return 0;
}

/* 0x810add38 */
int sndxCompParamLock(SndxCompState *comp, unsigned int paramId, void **outPtr)
{
	unsigned int kind = paramId >> 16;
	unsigned int mask;
	if (kind == 0u) {
		*outPtr = &comp->m_mode;
		mask = 2u;
	} else if (kind == 0x8101u) {
		*outPtr = &comp->m_ctrl[2];
		mask = 1u;
	} else {
		return -4;
	}
	sndxBitLockU32(&comp->m_lock, mask);
	return 0;
}

/* 0x810addf6 */
int sndxCompParamCommit(SndxCompState *comp, unsigned int paramId)
{
	unsigned int kind = paramId >> 16;
	unsigned int mask;
	if (kind == 0u)
		mask = 2u;
	else if (kind == 0x8101u)
		mask = 1u;
	else
		return -4;
	sndxBitOrU32(&comp->m_dirty, mask);
	return sndxBitUnlockU32Checked(&comp->m_lock, mask);
}

/* 0x810ade96 */
int sndxCompPrepare(SndxCompState *comp, const unsigned int *sampleRatePtr)
{
	SndxCompParamObj *paramObj = comp->m_paramObj;
	if (comp->m_dirty != 0u) {
		sndxMaskLockAllU32(&comp->m_lock);
		unsigned int dirty = comp->m_dirty;
		sndxAtomicTakeZeroU32(&comp->m_dirty);
		if ((dirty & 1u) != 0u)
			sndxFxCommonPrepare(comp->m_ctrl, paramObj);
		if ((dirty & 2u) != 0u) {
			float sampleRate = (float)(*sampleRatePtr);
			float attackSamples = (comp->m_attackMs * 0.001f) * sampleRate;
			if (attackSamples <= 1.0f)
				attackSamples = 1.0f;
			float releaseSamples = (comp->m_releaseMs * 0.001f) * sampleRate;
			if (releaseSamples <= 1.0f)
				releaseSamples = 1.0f;
			float attackLog = sndxCalcLogFast(9.313226e-10f);
			float releaseLog = sndxCalcLogFast(9.313226e-10f);
			paramObj->m_attackStep = (int)((attackLog / attackSamples) * 1073741824.0f);
			paramObj->m_releaseStep = (int)((releaseLog / releaseSamples) * 1073741824.0f);
			paramObj->m_threshQ15 = (int16_t)(int)(
				sndxCalcDbToLinear(comp->m_thresholdDb, -96.0f) * 32768.0f);
			float ratio = comp->m_ratio;
			if (ratio <= 0.0f)
				paramObj->m_ratioQ14 = 0x4000;
			else if (ratio >= 50.0f)
				paramObj->m_ratioQ14 = 0;
			else
				paramObj->m_ratioQ14 = (int16_t)(unsigned int)(16384.0f / ratio);
			paramObj->m_makeupQ14 = (int16_t)(int)(
				sndxCalcDbToLinear(comp->m_makeupDb, -96.0f) * 16384.0f);
			paramObj->m_mode = (int16_t)comp->m_mode;
		}
		sndxMaskUnlockAllU32(&comp->m_lock);
	}
	return 0;
}

/* 0x810ae126 */
int sndxCompBeginFrame(SndxCompState *comp, void *unused, void *stage)
{
	(void)unused;
	sndxSasSetStage(stage, &comp->m_stageSlotId);
	return 0;
}

/* 0x810ae136 */
int sndxCompEndFrame(void)
{
	return 0;
}

/* 0x810adc18 */
int sndxCompCreate(void *ctx, void *params, SndxCompState **outState)
{
	SndxCompState *comp = (SndxCompState *)sndxSasArenaAllocAligned(ctx, 268u, 16u, 1u);
	if (comp != NULL) {
		comp->m_stageSlotId = 0u;
		comp->m_processCb = (void *)sndxCompProcess;
		comp->m_version = 2u;
	}
	sndxFxCommonInit(ctx, params, comp, 100);
	if (comp != NULL) {
		comp->m_owner = comp;
		comp->m_portId = 0u;
	}
	void *paramObj = sndxSasQueryAlloc(ctx, 32u, 1u);
	sndxFxParamObjInit(ctx, params, paramObj, 0);
	if (comp != NULL) {
		comp->m_paramObj = (SndxCompParamObj *)paramObj;
		comp->m_paramSlotId = 0u;
		comp->m_paramSlotObj = paramObj;
		comp->m_paramSlotHandle = sndxSasQueryRegister(ctx, paramObj);
	}
	void *dspObj = sndxSasQueryAlloc(ctx, 16u, 1u);
	sndxFxDspObjInit(ctx, params, dspObj, 0);
	if (comp != NULL) {
		comp->m_dspObj = dspObj;
		comp->m_dspSlotId = 2u;
		comp->m_dspSlotObj = dspObj;
		comp->m_dspSlotHandle = sndxSasQueryRegister(ctx, dspObj);
	}
	if (outState != NULL)
		*outState = comp;
	return 0;
}

/* Delay rack plugin (0x810ae5d8..0x810aee50) */
static const float g_sndxDelayTimeScale[3] = { 0.001f, 0.0005f, 0.00025f };

typedef struct SndxDelayTap {
	float m_delayMs;
	float m_gainPct;
} SndxDelayTap;

typedef struct SndxDelayTapParam {
	unsigned int m_delaySamples;
	int16_t m_gainQ12;
	int16_t m_align;
} SndxDelayTapParam;

typedef struct SndxDelayParamObj {
	uint32_t m_header[4];
	int16_t m_dryGainQ12;
	int16_t m_wetGainQ12;
	int16_t m_feedbackQ12;
	uint16_t m_align;
	uint8_t m_mode;
	uint8_t m_numTaps;
	int16_t m_normGainQ12;
	SndxDelayTapParam *m_taps;
	uint16_t m_tapsRelOff;
	uint16_t m_tailAlign;
} SndxDelayParamObj;

typedef struct SndxDelayDspObj {
	uint32_t m_header[4];
	unsigned int m_numBufferSamples;
	void *m_buffer;
	void *m_work;
	uint16_t m_bufferRelOff;
	uint16_t m_workRelOff;
} SndxDelayDspObj;

typedef struct SndxDelayState {
	uint32_t m_header[22];
	unsigned int m_lock;
	unsigned int m_dirty;
	unsigned int m_numChannels;
	unsigned int m_numBufferSamples;
	unsigned int m_bufferBytes;
	uint32_t m_ctrl[5];
	void *m_inOwner;
	unsigned int m_inPortId;
	float m_dryDb;
	float m_wetDb;
	void *m_outOwner;
	unsigned int m_outPortId;
	uint8_t m_mode;
	uint8_t m_modeAlign[2];
	uint8_t m_numTaps;
	SndxDelayTap *m_taps;
	float m_feedbackPct;
	SndxDelayParamObj *m_paramObj;
	SndxDelayDspObj *m_dspObj;
	uint32_t m_stageSlotId;
	void *m_processCb;
	uint32_t m_paramSlotId;
	void *m_paramSlotObj;
	int m_paramSlotHandle;
	uint32_t m_dspSlotId;
	void *m_dspSlotObj;
	int m_dspSlotHandle;
	uint32_t m_tail[18];
	uint32_t m_version;
} SndxDelayState;

static inline int16_t sndxFxFloatToQ12(float value)
{
	float scaled = value * 4096.0f;
	if (scaled < -2147483648.0f)
		scaled = -2147483648.0f;
	else if (scaled > 2147483648.0f)
		scaled = 2147483648.0f;
	return (int16_t)(int)scaled;
}

static inline int16_t sndxFxDbToQ12Clamped(float db, float minDb, float maxDb)
{
	if (db < minDb)
		db = minDb;
	else if (db > maxDb)
		db = maxDb;
	return sndxFxFloatToQ12(sndxCalcDbToLinear(db, minDb));
}

static inline int16_t sndxFxPctToQ12(float pct)
{
	if (pct < 0.0f)
		pct = 0.0f;
	else if (pct > 100.0f)
		pct = 100.0f;
	float norm = (pct == 100.0f) ? 1.0f : (pct * 0.01f);
	return sndxFxFloatToQ12(norm);
}

/* 0x810ae7c8 */
int sndxDelayNoop(void)
{
	return 0;
}

/* 0x810ae7cc */
int sndxDelayReset(SndxDelayState *delay)
{
	sndxFxCommonReset(delay->m_ctrl, delay->m_paramObj, delay->m_dspObj);
	delay->m_dryDb = 0.0f;
	delay->m_mode = 0u;
	delay->m_wetDb = 0.0f;
	void *buffer = delay->m_dspObj->m_buffer;
	for (unsigned int i = 0; i < delay->m_numTaps; ++i) {
		if (i == 0u) {
			delay->m_taps[i].m_delayMs = 500.0f;
			delay->m_taps[i].m_gainPct = 50.0f;
		} else {
			delay->m_taps[i].m_delayMs = 0.0f;
			delay->m_taps[i].m_gainPct = 0.0f;
		}
	}
	delay->m_feedbackPct = 50.0f;
	sndxSasZeroMem(buffer, delay->m_bufferBytes);
	delay->m_dirty = 0xFFFFFFFFu;
	return 0;
}

/* 0x810ae854 */
int sndxDelayParamLock(SndxDelayState *delay, unsigned int paramId, void **outPtr)
{
	unsigned int kind = paramId >> 16;
	unsigned int mask;
	if (kind > 1u) {
		if (kind != 0x8101u)
			return -4;
		*outPtr = &delay->m_ctrl[2];
		mask = 1u;
	} else if (kind != 0u) {
		*outPtr = &delay->m_mode;
		mask = 4u;
	} else {
		*outPtr = &delay->m_dryDb;
		mask = 2u;
	}
	sndxBitLockU32(&delay->m_lock, mask);
	return 0;
}

/* 0x810ae934 */
int sndxDelayParamCommit(SndxDelayState *delay, unsigned int paramId)
{
	unsigned int kind = paramId >> 16;
	unsigned int mask;
	if (kind > 1u) {
		if (kind != 0x8101u)
			return -4;
		mask = 1u;
	} else if (kind != 0u) {
		mask = 4u;
	} else {
		mask = 2u;
	}
	sndxBitOrU32(&delay->m_dirty, mask);
	return sndxBitUnlockU32Checked(&delay->m_lock, mask);
}

/* 0x810ae9ea */
int sndxDelayPrepare(SndxDelayState *delay)
{
	SndxDelayParamObj *paramObj = delay->m_paramObj;
	if (delay->m_dirty != 0u) {
		sndxMaskLockAllU32(&delay->m_lock);
		unsigned int dirty = delay->m_dirty;
		sndxAtomicTakeZeroU32(&delay->m_dirty);
		if ((dirty & 1u) != 0u)
			sndxFxCommonPrepare(delay->m_ctrl, paramObj);
		if ((dirty & 2u) != 0u) {
			paramObj->m_dryGainQ12 = sndxFxDbToQ12Clamped(delay->m_dryDb, -96.0f, 0.0f);
			paramObj->m_wetGainQ12 = sndxFxDbToQ12Clamped(delay->m_wetDb, -96.0f, 0.0f);
		}
		if ((dirty & 4u) != 0u) {
			uint8_t mode = delay->m_mode;
			if (mode >= 2u)
				mode = 2u;
			paramObj->m_mode = mode;
			int absSum = 0;
			if (delay->m_numTaps != 0u) {
				float scale = g_sndxDelayTimeScale[mode];
				for (unsigned int i = 0; i < delay->m_numTaps; ++i) {
					unsigned int maxSamples = delay->m_numBufferSamples;
					unsigned int tapSamples = (unsigned int)(
						(delay->m_taps[i].m_delayMs * (float)maxSamples) * scale);
					if (tapSamples < maxSamples)
						maxSamples = tapSamples;
					paramObj->m_taps[i].m_delaySamples = maxSamples;

					float gainPct = delay->m_taps[i].m_gainPct;
					if (gainPct < -100.0f)
						gainPct = -100.0f;
					else if (gainPct > 100.0f)
						gainPct = 100.0f;
					float norm = (gainPct == 100.0f) ? 1.0f : (gainPct * 0.01f);
					int16_t gainQ12 = sndxFxFloatToQ12(norm);
					paramObj->m_taps[i].m_gainQ12 = gainQ12;
					int mag = gainQ12;
					if (mag < 0)
						mag = -mag;
					absSum += mag;
				}
			}
			int normGain = 4096;
			if (absSum != 0)
				normGain = (int)(0x1000000u / (unsigned int)absSum);
			if (normGain < -32768)
				normGain = -32768;
			else if (normGain > 32767)
				normGain = 32767;
			paramObj->m_normGainQ12 = (int16_t)normGain;
			paramObj->m_feedbackQ12 = sndxFxPctToQ12(delay->m_feedbackPct);
		}
		sndxMaskUnlockAllU32(&delay->m_lock);
	}
	return 0;
}

/* 0x810aee3a */
int sndxDelayBeginFrame(SndxDelayState *delay, void *unused, void *stage)
{
	(void)unused;
	sndxSasSetStage(stage, &delay->m_stageSlotId);
	return 0;
}

/* 0x810aee4a */
int sndxDelayEndFrame(void)
{
	return 0;
}

/* 0x810ae5d8 */
int sndxDelayCreate(void *ctx, void *params, SndxDelayState **outState)
{
	int numChannels = 0;
	int numBufferSamples = 0;
	int numTaps = 0;
	sndxSasParseGetInt(params, "numChannels", 2, &numChannels);
	if ((unsigned int)numChannels < 1u)
		numChannels = 1;
	else if ((unsigned int)numChannels > 8u)
		numChannels = 8;

	sndxSasParseGetInt(params, "numBufferSamples", 48000, &numBufferSamples);
	if ((unsigned int)numBufferSamples < 4096u)
		numBufferSamples = 4096;
	else if ((unsigned int)numBufferSamples > 2880000u)
		numBufferSamples = 2880000;
	unsigned int bufferBytes = (unsigned int)numChannels * ((unsigned int)numBufferSamples * 2u);

	sndxSasParseGetInt(params, "numTaps", 4, &numTaps);
	if ((unsigned int)numTaps < 1u)
		numTaps = 1;
	else if ((unsigned int)numTaps > 8u)
		numTaps = 8;

	SndxDelayState *delay = (SndxDelayState *)sndxSasArenaAllocAligned(ctx, 280u, 16u, 1u);
	if (delay != NULL) {
		delay->m_numChannels = (unsigned int)numChannels;
		delay->m_numBufferSamples = (unsigned int)numBufferSamples;
		delay->m_bufferBytes = bufferBytes;
		delay->m_stageSlotId = 0u;
		delay->m_processCb = (void *)sndxDelayProcess;
		delay->m_version = 2u;
	}
	SndxDelayTap *taps = (SndxDelayTap *)sndxSasQueryAlloc(ctx, (unsigned int)numTaps * 8u, 1u);
	sndxFxCommonInit(ctx, params, delay, 108);
	if (delay != NULL) {
		delay->m_inOwner = delay;
		delay->m_inPortId = 0u;
		delay->m_outOwner = delay;
		delay->m_outPortId = 0x10000u;
		delay->m_numTaps = (uint8_t)numTaps;
		delay->m_taps = taps;
	}
	SndxDelayParamObj *paramObj = (SndxDelayParamObj *)sndxSasQueryAlloc(ctx, 36u, 1u);
	SndxDelayTapParam *tapParams = (SndxDelayTapParam *)sndxSasQueryAlloc(
		ctx, (unsigned int)numTaps * 8u, 1u);
	sndxFxParamObjInit(ctx, params, paramObj, 0);
	if (delay != NULL) {
		paramObj->m_numTaps = (uint8_t)numTaps;
		paramObj->m_taps = tapParams;
		paramObj->m_tapsRelOff = (uint16_t)(
			(uintptr_t)tapParams - (uintptr_t)&paramObj->m_tapsRelOff);
		delay->m_paramObj = paramObj;
		delay->m_paramSlotId = 0u;
		delay->m_paramSlotObj = paramObj;
		delay->m_paramSlotHandle = sndxSasQueryRegister(ctx, paramObj);
	}
	SndxDelayDspObj *dspObj = (SndxDelayDspObj *)sndxSasQueryAlloc(ctx, 32u, 1u);
	void *buffer = sndxSasArenaAllocAligned(ctx, bufferBytes, 16u, 1u);
	void *work = sndxSasArenaAllocAligned(ctx, (unsigned int)numChannels * 6u, 16u, 1u);
	sndxFxDspObjInit(ctx, params, dspObj, 0);
	if (delay != NULL) {
		dspObj->m_numBufferSamples = (unsigned int)numBufferSamples;
		dspObj->m_buffer = buffer;
		dspObj->m_work = work;
		dspObj->m_bufferRelOff = (uint16_t)(
			(uintptr_t)buffer - (uintptr_t)&dspObj->m_bufferRelOff);
		dspObj->m_workRelOff = (uint16_t)(
			(uintptr_t)work - (uintptr_t)&dspObj->m_workRelOff);
		delay->m_dspObj = dspObj;
		delay->m_dspSlotId = 2u;
		delay->m_dspSlotObj = dspObj;
		delay->m_dspSlotHandle = sndxSasQueryRegister(ctx, dspObj);
	}
	if (outState != NULL)
		*outState = delay;
	return 0;
}

/* Chorus / Modulation rack plugin (0x810af610..0x810afdbc) */
typedef struct SndxChorusParamObj {
	uint32_t m_header[4];
	int16_t m_dryGainQ12;
	int16_t m_wetGainQ12;
	unsigned int m_lfoInc;
	int16_t m_depthQ12;
	int16_t m_feedbackQ12;
	uint16_t m_delaySamples;
	uint8_t m_voices;
	uint8_t m_tailAlign;
} SndxChorusParamObj;

typedef struct SndxChorusDspObj {
	uint32_t m_header[4];
	uint32_t m_reserved;
	void *m_buffer;
	uint16_t m_bufferRelOff;
	uint16_t m_tailAlign;
} SndxChorusDspObj;

typedef struct SndxChorusState {
	uint32_t m_header[22];
	unsigned int m_lock;
	unsigned int m_dirty;
	unsigned int m_numChannels;
	unsigned int m_bufferBytes;
	uint32_t m_ctrl[5];
	void *m_inOwner;
	unsigned int m_inPortId;
	float m_dryDb;
	float m_wetDb;
	void *m_outOwner;
	unsigned int m_outPortId;
	float m_delayMs;
	float m_rateHz;
	float m_depthPct;
	float m_feedbackPct;
	unsigned int m_voices;
	SndxChorusParamObj *m_paramObj;
	SndxChorusDspObj *m_dspObj;
	uint32_t m_stageSlotId;
	void *m_processCb;
	uint32_t m_paramSlotId;
	void *m_paramSlotObj;
	int m_paramSlotHandle;
	uint32_t m_dspSlotId;
	void *m_dspSlotObj;
	int m_dspSlotHandle;
	uint32_t m_tail[18];
	uint32_t m_version;
} SndxChorusState;

/* 0x810af73a */
int sndxChorusNoop(void)
{
	return 0;
}

/* 0x810af73e */
int sndxChorusReset(SndxChorusState *chorus)
{
	sndxFxCommonReset(chorus->m_ctrl, chorus->m_paramObj, chorus->m_dspObj);
	chorus->m_dryDb = 0.0f;
	chorus->m_wetDb = 0.0f;
	chorus->m_delayMs = 1.0f;
	chorus->m_rateHz = 1.0f;
	chorus->m_depthPct = 10.0f;
	chorus->m_feedbackPct = 0.0f;
	chorus->m_voices = 1u;
	sndxSasZeroMem(chorus->m_dspObj->m_buffer, chorus->m_bufferBytes);
	chorus->m_dirty = 0xFFFFFFFFu;
	return 0;
}

/* 0x810af792 */
int sndxChorusParamLock(SndxChorusState *chorus, unsigned int paramId, void **outPtr)
{
	unsigned int kind = paramId >> 16;
	unsigned int mask;
	if (kind > 1u) {
		if (kind != 0x8101u)
			return -4;
		*outPtr = &chorus->m_ctrl[2];
		mask = 1u;
	} else if (kind != 0u) {
		*outPtr = &chorus->m_delayMs;
		mask = 4u;
	} else {
		*outPtr = &chorus->m_dryDb;
		mask = 2u;
	}
	sndxBitLockU32(&chorus->m_lock, mask);
	return 0;
}

/* 0x810af872 */
int sndxChorusParamCommit(SndxChorusState *chorus, unsigned int paramId)
{
	unsigned int kind = paramId >> 16;
	unsigned int mask;
	if (kind > 1u) {
		if (kind != 0x8101u)
			return -4;
		mask = 1u;
	} else if (kind != 0u) {
		mask = 4u;
	} else {
		mask = 2u;
	}
	sndxBitOrU32(&chorus->m_dirty, mask);
	return sndxBitUnlockU32Checked(&chorus->m_lock, mask);
}

/* 0x810af928 */
int sndxChorusPrepare(SndxChorusState *chorus, const unsigned int *sampleRatePtr)
{
	SndxChorusParamObj *paramObj = chorus->m_paramObj;
	if (chorus->m_dirty != 0u) {
		sndxMaskLockAllU32(&chorus->m_lock);
		unsigned int dirty = chorus->m_dirty;
		sndxAtomicTakeZeroU32(&chorus->m_dirty);
		if ((dirty & 1u) != 0u)
			sndxFxCommonPrepare(chorus->m_ctrl, paramObj);
		if ((dirty & 2u) != 0u) {
			paramObj->m_dryGainQ12 = sndxFxDbToQ12Clamped(chorus->m_dryDb, -96.0f, 0.0f);
			paramObj->m_wetGainQ12 = sndxFxDbToQ12Clamped(chorus->m_wetDb, -96.0f, 0.0f);
		}
		if ((dirty & 4u) != 0u) {
			unsigned int voices = chorus->m_voices;
			if (voices < 1u)
				voices = 1u;
			else if (voices > 4u)
				voices = 4u;

			float rateHz = chorus->m_rateHz;
			if (rateHz < 0.001f)
				rateHz = 0.001f;
			else if (rateHz > 20.0f)
				rateHz = 20.0f;
			float sampleRate = (float)(*sampleRatePtr);
			paramObj->m_lfoInc = (unsigned int)((rateHz * 4294967296.0f) / sampleRate);
			paramObj->m_depthQ12 = sndxFxPctToQ12(chorus->m_depthPct);
			paramObj->m_feedbackQ12 = sndxFxPctToQ12(chorus->m_feedbackPct);

			float delayMs = chorus->m_delayMs;
			if (delayMs < 0.1f)
				delayMs = 0.1f;
			else if (delayMs > 40.0f)
				delayMs = 40.0f;
			paramObj->m_delaySamples = (uint16_t)(unsigned int)((delayMs * 0.001f) * sampleRate);
			if (paramObj->m_voices != (uint8_t)voices) {
				sndxSasZeroMem(chorus->m_dspObj->m_buffer, chorus->m_bufferBytes);
				paramObj->m_voices = (uint8_t)voices;
			}
		}
		sndxMaskUnlockAllU32(&chorus->m_lock);
	}
	return 0;
}

/* 0x810afda6 */
int sndxChorusBeginFrame(SndxChorusState *chorus, void *unused, void *stage)
{
	(void)unused;
	sndxSasSetStage(stage, &chorus->m_stageSlotId);
	return 0;
}

/* 0x810afdb6 */
int sndxChorusEndFrame(void)
{
	return 0;
}

/* 0x810af610 */
int sndxChorusCreate(void *ctx, void *params, SndxChorusState **outState)
{
	int numChannels = 0;
	sndxSasParseGetInt(params, "numChannels", 2, &numChannels);
	if ((unsigned int)numChannels < 1u)
		numChannels = 1;
	else if ((unsigned int)numChannels > 8u)
		numChannels = 8;

	SndxChorusState *chorus = (SndxChorusState *)sndxSasArenaAllocAligned(ctx, 284u, 16u, 1u);
	unsigned int bufferBytes = (unsigned int)numChannels << 15;
	if (chorus != NULL) {
		chorus->m_numChannels = (unsigned int)numChannels;
		chorus->m_bufferBytes = bufferBytes;
		chorus->m_stageSlotId = 0u;
		chorus->m_processCb = (void *)sndxChorusProcess;
		chorus->m_version = 2u;
	}
	sndxFxCommonInit(ctx, params, chorus, 104);
	if (chorus != NULL) {
		chorus->m_inOwner = chorus;
		chorus->m_inPortId = 0u;
		chorus->m_outOwner = chorus;
		chorus->m_outPortId = 0x10000u;
	}
	SndxChorusParamObj *paramObj = (SndxChorusParamObj *)sndxSasQueryAlloc(ctx, 32u, 1u);
	sndxFxParamObjInit(ctx, params, paramObj, 0);
	if (chorus != NULL) {
		chorus->m_paramObj = paramObj;
		chorus->m_paramSlotId = 0u;
		chorus->m_paramSlotObj = paramObj;
		chorus->m_paramSlotHandle = sndxSasQueryRegister(ctx, paramObj);
	}
	SndxChorusDspObj *dspObj = (SndxChorusDspObj *)sndxSasQueryAlloc(ctx, 28u, 1u);
	void *buffer = sndxSasArenaAllocAligned(ctx, bufferBytes, 16u, 1u);
	sndxFxDspObjInit(ctx, params, dspObj, 0);
	if (chorus != NULL) {
		dspObj->m_buffer = buffer;
		dspObj->m_bufferRelOff = (uint16_t)(
			(uintptr_t)buffer - (uintptr_t)&dspObj->m_bufferRelOff);
		chorus->m_dspObj = dspObj;
		chorus->m_dspSlotId = 2u;
		chorus->m_dspSlotObj = dspObj;
		chorus->m_dspSlotHandle = sndxSasQueryRegister(ctx, dspObj);
	}
	if (outState != NULL)
		*outState = chorus;
	return 0;
}

/* Distortion rack plugin (0x810b07f0..0x810b0cc0) */
typedef struct SndxDistParamObj {
	uint32_t m_header[4];
	int16_t m_driveQ10;
	int16_t m_outputQ10;
} SndxDistParamObj;

typedef struct SndxDistState {
	uint32_t m_header[22];
	unsigned int m_lock;
	unsigned int m_dirty;
	uint32_t m_meta;
	uint32_t m_ctrl[5];
	void *m_inOwner;
	unsigned int m_inPortId;
	float m_driveDb;
	float m_outputDb;
	SndxDistParamObj *m_paramObj;
	void *m_dspObj;
	uint32_t m_stageSlotId;
	void *m_processCb;
	uint32_t m_paramSlotId;
	void *m_paramSlotObj;
	int m_paramSlotHandle;
	uint32_t m_dspSlotId;
	void *m_dspSlotObj;
	int m_dspSlotHandle;
	uint32_t m_tail[18];
	uint32_t m_version;
} SndxDistState;

static inline int16_t sndxFxDbToQ10Clamped(float db, float minDb, float maxDb)
{
	if (db < minDb)
		db = minDb;
	else if (db > maxDb)
		db = maxDb;
	float scaled = sndxCalcDbToLinear(db, minDb) * 1024.0f;
	if (scaled < -32768.0f)
		scaled = -32768.0f;
	else if (scaled > 32767.0f)
		scaled = 32767.0f;
	return (int16_t)(int)scaled;
}

/* 0x810b08b6 */
int sndxDistNoop(void)
{
	return 0;
}

/* 0x810b08ba */
int sndxDistReset(SndxDistState *dist)
{
	sndxFxCommonReset(dist->m_ctrl, dist->m_paramObj, dist->m_dspObj);
	dist->m_driveDb = 0.0f;
	dist->m_outputDb = 0.0f;
	dist->m_dirty = 0xFFFFFFFFu;
	return 0;
}

/* 0x810b08e0 */
int sndxDistParamLock(SndxDistState *dist, unsigned int paramId, void **outPtr)
{
	unsigned int kind = paramId >> 16;
	unsigned int mask;
	if (kind == 0u) {
		*outPtr = &dist->m_driveDb;
		mask = 2u;
	} else if (kind == 0x8101u) {
		*outPtr = &dist->m_ctrl[2];
		mask = 1u;
	} else {
		return -4;
	}
	sndxBitLockU32(&dist->m_lock, mask);
	return 0;
}

/* 0x810b099e */
int sndxDistParamCommit(SndxDistState *dist, unsigned int paramId)
{
	unsigned int kind = paramId >> 16;
	unsigned int mask;
	if (kind == 0u)
		mask = 2u;
	else if (kind == 0x8101u)
		mask = 1u;
	else
		return -4;
	sndxBitOrU32(&dist->m_dirty, mask);
	return sndxBitUnlockU32Checked(&dist->m_lock, mask);
}

/* 0x810b0a3e */
int sndxDistPrepare(SndxDistState *dist)
{
	SndxDistParamObj *paramObj = dist->m_paramObj;
	if (dist->m_dirty != 0u) {
		sndxMaskLockAllU32(&dist->m_lock);
		unsigned int dirty = dist->m_dirty;
		sndxAtomicTakeZeroU32(&dist->m_dirty);
		if ((dirty & 1u) != 0u)
			sndxFxCommonPrepare(dist->m_ctrl, paramObj);
		if ((dirty & 2u) != 0u) {
			paramObj->m_driveQ10 = sndxFxDbToQ10Clamped(dist->m_driveDb, -96.0f, 30.0f);
			paramObj->m_outputQ10 = sndxFxDbToQ10Clamped(dist->m_outputDb, -96.0f, 30.0f);
		}
		sndxMaskUnlockAllU32(&dist->m_lock);
	}
	return 0;
}

/* 0x810b0caa */
int sndxDistBeginFrame(SndxDistState *dist, void *unused, void *stage)
{
	(void)unused;
	sndxSasSetStage(stage, &dist->m_stageSlotId);
	return 0;
}

/* 0x810b0cba */
int sndxDistEndFrame(void)
{
	return 0;
}

/* 0x810b07f0 */
int sndxDistCreate(void *ctx, void *params, SndxDistState **outState)
{
	SndxDistState *dist = (SndxDistState *)sndxSasArenaAllocAligned(ctx, 252u, 16u, 1u);
	if (dist != NULL) {
		dist->m_stageSlotId = 0u;
		dist->m_processCb = (void *)sndxDistProcess;
		dist->m_version = 2u;
	}
	sndxFxCommonInit(ctx, params, dist, 100);
	if (dist != NULL) {
		dist->m_inOwner = dist;
		dist->m_inPortId = 0u;
	}
	SndxDistParamObj *paramObj = (SndxDistParamObj *)sndxSasQueryAlloc(ctx, 20u, 1u);
	sndxFxParamObjInit(ctx, params, paramObj, 0);
	if (dist != NULL) {
		dist->m_paramObj = paramObj;
		dist->m_paramSlotId = 0u;
		dist->m_paramSlotObj = paramObj;
		dist->m_paramSlotHandle = sndxSasQueryRegister(ctx, paramObj);
	}
	void *dspObj = sndxSasQueryAlloc(ctx, 12u, 1u);
	sndxFxDspObjInit(ctx, params, dspObj, 0);
	if (dist != NULL) {
		dist->m_dspObj = dspObj;
		dist->m_dspSlotId = 2u;
		dist->m_dspSlotObj = dspObj;
		dist->m_dspSlotHandle = sndxSasQueryRegister(ctx, dspObj);
	}
	if (outState != NULL)
		*outState = dist;
	return 0;
}

/* Decimator / Lo-Fi rack plugin (0x810b0f54..0x810b1360) */
typedef struct SndxDecimParamObj {
	uint32_t m_header[4];
	uint16_t m_bitDepth;
	uint16_t m_sampleRate;
} SndxDecimParamObj;

typedef struct SndxDecimState {
	uint32_t m_header[22];
	unsigned int m_lock;
	unsigned int m_dirty;
	uint32_t m_meta;
	uint32_t m_ctrl[5];
	void *m_inOwner;
	unsigned int m_inPortId;
	unsigned int m_bitDepth;
	void *m_outOwner;
	unsigned int m_outPortId;
	unsigned int m_sampleRate;
	SndxDecimParamObj *m_paramObj;
	void *m_dspObj;
	uint32_t m_stageSlotId;
	void *m_processCb;
	uint32_t m_paramSlotId;
	void *m_paramSlotObj;
	int m_paramSlotHandle;
	uint32_t m_dspSlotId;
	void *m_dspSlotObj;
	int m_dspSlotHandle;
	uint32_t m_tail[18];
	uint32_t m_version;
} SndxDecimState;

/* 0x810b1028 */
int sndxDecimNoop(void)
{
	return 0;
}

/* 0x810b102c */
int sndxDecimReset(SndxDecimState *decim)
{
	sndxFxCommonReset(decim->m_ctrl, decim->m_paramObj, decim->m_dspObj);
	decim->m_bitDepth = 4u;
	decim->m_sampleRate = 12000u;
	decim->m_dirty = 0xFFFFFFFFu;
	return 0;
}

/* 0x810b1058 */
int sndxDecimParamLock(SndxDecimState *decim, unsigned int paramId, void **outPtr)
{
	unsigned int kind = paramId >> 16;
	unsigned int mask;
	if (kind > 1u) {
		if (kind != 0x8101u)
			return -4;
		*outPtr = &decim->m_ctrl[2];
		mask = 1u;
	} else if (kind != 0u) {
		*outPtr = &decim->m_sampleRate;
		mask = 4u;
	} else {
		*outPtr = &decim->m_bitDepth;
		mask = 2u;
	}
	sndxBitLockU32(&decim->m_lock, mask);
	return 0;
}

/* 0x810b1138 */
int sndxDecimParamCommit(SndxDecimState *decim, unsigned int paramId)
{
	unsigned int kind = paramId >> 16;
	unsigned int mask;
	if (kind > 1u) {
		if (kind != 0x8101u)
			return -4;
		mask = 1u;
	} else if (kind != 0u) {
		mask = 4u;
	} else {
		mask = 2u;
	}
	sndxBitOrU32(&decim->m_dirty, mask);
	return sndxBitUnlockU32Checked(&decim->m_lock, mask);
}

/* 0x810b11ee */
int sndxDecimPrepare(SndxDecimState *decim, const unsigned int *sampleRatePtr)
{
	SndxDecimParamObj *paramObj = decim->m_paramObj;
	if (decim->m_dirty != 0u) {
		sndxMaskLockAllU32(&decim->m_lock);
		unsigned int dirty = decim->m_dirty;
		sndxAtomicTakeZeroU32(&decim->m_dirty);
		if ((dirty & 1u) != 0u)
			sndxFxCommonPrepare(decim->m_ctrl, paramObj);
		if ((dirty & 2u) != 0u) {
			unsigned int bits = decim->m_bitDepth;
			if (bits < 2u)
				bits = 2u;
			else if (bits > 16u)
				bits = 16u;
			paramObj->m_bitDepth = (uint16_t)bits;
		}
		if ((dirty & 4u) != 0u) {
			unsigned int rate = decim->m_sampleRate;
			unsigned int maxRate = *sampleRatePtr;
			if (rate < 1u)
				rate = 1u;
			else if (rate > maxRate)
				rate = maxRate;
			paramObj->m_sampleRate = (uint16_t)rate;
		}
		sndxMaskUnlockAllU32(&decim->m_lock);
	}
	return 0;
}

/* 0x810b134a */
int sndxDecimBeginFrame(SndxDecimState *decim, void *unused, void *stage)
{
	(void)unused;
	sndxSasSetStage(stage, &decim->m_stageSlotId);
	return 0;
}

/* 0x810b135a */
int sndxDecimEndFrame(void)
{
	return 0;
}

/* 0x810b0f54 */
int sndxDecimCreate(void *ctx, void *params, SndxDecimState **outState)
{
	SndxDecimState *decim = (SndxDecimState *)sndxSasArenaAllocAligned(ctx, 260u, 16u, 1u);
	if (decim != NULL) {
		decim->m_stageSlotId = 0u;
		decim->m_processCb = (void *)sndxDecimProcess;
		decim->m_version = 2u;
	}
	sndxFxCommonInit(ctx, params, decim, 100);
	if (decim != NULL) {
		decim->m_inOwner = decim;
		decim->m_inPortId = 0u;
		decim->m_outOwner = decim;
		decim->m_outPortId = 0x10000u;
	}
	SndxDecimParamObj *paramObj = (SndxDecimParamObj *)sndxSasQueryAlloc(ctx, 20u, 1u);
	sndxFxParamObjInit(ctx, params, paramObj, 0);
	if (decim != NULL) {
		decim->m_paramObj = paramObj;
		decim->m_paramSlotId = 0u;
		decim->m_paramSlotObj = paramObj;
		decim->m_paramSlotHandle = sndxSasQueryRegister(ctx, paramObj);
	}
	void *dspObj = sndxSasQueryAlloc(ctx, 12u, 1u);
	sndxFxDspObjInit(ctx, params, dspObj, 0);
	if (decim != NULL) {
		decim->m_dspObj = dspObj;
		decim->m_dspSlotId = 2u;
		decim->m_dspSlotObj = dspObj;
		decim->m_dspSlotHandle = sndxSasQueryRegister(ctx, dspObj);
	}
	if (outState != NULL)
		*outState = decim;
	return 0;
}

/* Thru / Passthrough rack plugin (0x810b1600..0x810b1954) */
typedef struct SndxThruState {
	uint32_t m_header[22];
	unsigned int m_lock;
	unsigned int m_dirty;
	uint32_t m_ctrl[5];
	void *m_paramObj;
	void *m_dspObj;
	uint32_t m_stageSlotId;
	void *m_processCb;
	uint32_t m_paramSlotId;
	void *m_paramSlotObj;
	int m_paramSlotHandle;
	uint32_t m_dspSlotId;
	void *m_dspSlotObj;
	int m_dspSlotHandle;
	uint32_t m_tail[18];
	uint32_t m_version;
} SndxThruState;

/* 0x810b16b6 */
int sndxThruNoop(void)
{
	return 0;
}

/* 0x810b16ba */
int sndxThruReset(SndxThruState *thru)
{
	sndxFxCommonReset(thru->m_ctrl, thru->m_paramObj, thru->m_dspObj);
	thru->m_dirty = 0xFFFFFFFFu;
	return 0;
}

/* 0x810b16d4 */
int sndxThruParamLock(SndxThruState *thru, unsigned int paramId, void **outPtr)
{
	if ((paramId >> 16) != 0x8101u)
		return -4;
	*outPtr = &thru->m_ctrl[2];
	sndxBitLockU32(&thru->m_lock, 1u);
	return 0;
}

/* 0x810b1780 */
int sndxThruParamCommit(SndxThruState *thru, unsigned int paramId)
{
	if ((paramId >> 16) != 0x8101u)
		return -4;
	sndxBitOrU32(&thru->m_dirty, 1u);
	return sndxBitUnlockU32Checked(&thru->m_lock, 1u);
}

/* 0x810b181a */
int sndxThruPrepare(SndxThruState *thru)
{
	void *paramObj = thru->m_paramObj;
	if (thru->m_dirty != 0u) {
		sndxMaskLockAllU32(&thru->m_lock);
		unsigned int dirty = thru->m_dirty;
		sndxAtomicTakeZeroU32(&thru->m_dirty);
		if ((dirty & 1u) != 0u)
			sndxFxCommonPrepare(thru->m_ctrl, paramObj);
		sndxMaskUnlockAllU32(&thru->m_lock);
	}
	return 0;
}

/* 0x810b193e */
int sndxThruBeginFrame(SndxThruState *thru, void *unused, void *stage)
{
	(void)unused;
	sndxSasSetStage(stage, &thru->m_stageSlotId);
	return 0;
}

/* 0x810b194e */
int sndxThruEndFrame(void)
{
	return 0;
}

/* 0x810b1600 */
int sndxThruCreate(void *ctx, void *params, SndxThruState **outState)
{
	SndxThruState *thru = (SndxThruState *)sndxSasArenaAllocAligned(ctx, 232u, 16u, 1u);
	if (thru != NULL) {
		thru->m_stageSlotId = 0u;
		thru->m_processCb = (void *)sndxThruProcess;
		thru->m_version = 2u;
	}
	sndxFxCommonInit(ctx, params, thru, 96);
	void *paramObj = sndxSasQueryAlloc(ctx, 16u, 1u);
	sndxFxParamObjInit(ctx, params, paramObj, 0);
	if (thru != NULL) {
		thru->m_paramObj = paramObj;
		thru->m_paramSlotId = 0u;
		thru->m_paramSlotObj = paramObj;
		thru->m_paramSlotHandle = sndxSasQueryRegister(ctx, paramObj);
	}
	void *dspObj = sndxSasQueryAlloc(ctx, 12u, 1u);
	sndxFxDspObjInit(ctx, params, dspObj, 0);
	if (thru != NULL) {
		thru->m_dspObj = dspObj;
		thru->m_dspSlotId = 2u;
		thru->m_dspSlotObj = dspObj;
		thru->m_dspSlotHandle = sndxSasQueryRegister(ctx, dspObj);
	}
	if (outState != NULL)
		*outState = thru;
	return 0;
}

/* Matrix Mixer rack plugin (0x810b1b24..0x810b204c) */
typedef struct SndxMatrixParamObj {
	uint32_t m_header[4];
	int16_t *m_gainsQ12;
	uint16_t m_gainsRelOff;
	uint16_t m_tailAlign;
} SndxMatrixParamObj;

typedef struct SndxMatrixDspObj {
	uint32_t m_header[3];
	void *m_work;
	uint16_t m_workRelOff;
	uint16_t m_tailAlign;
} SndxMatrixDspObj;

typedef struct SndxMatrixState {
	uint32_t m_header[22];
	unsigned int m_lock;
	unsigned int m_dirty;
	unsigned int m_numChannels;
	uint32_t m_ctrl[5];
	void *m_inOwner;
	unsigned int m_inPortId;
	uint8_t m_portAlign[2];
	uint8_t m_rows;
	uint8_t m_matrixCount;
	float *m_gains;
	SndxMatrixParamObj *m_paramObj;
	SndxMatrixDspObj *m_dspObj;
	uint32_t m_stageSlotId;
	void *m_processCb;
	uint32_t m_paramSlotId;
	void *m_paramSlotObj;
	int m_paramSlotHandle;
	uint32_t m_dspSlotId;
	void *m_dspSlotObj;
	int m_dspSlotHandle;
	uint32_t m_tail[18];
	uint32_t m_version;
} SndxMatrixState;

/* 0x810b1c7a */
int sndxMatrixNoop(void)
{
	return 0;
}

/* 0x810b1c7e */
int sndxMatrixReset(SndxMatrixState *matrix)
{
	sndxFxCommonReset(matrix->m_ctrl, matrix->m_paramObj, matrix->m_dspObj);
	unsigned int rows = matrix->m_rows;
	for (unsigned int r = 0; r < rows; ++r) {
		for (unsigned int c = 0; c < rows; ++c) {
			float gain = (c == 0u) ? 100.0f : 0.0f;
			matrix->m_gains[c + r * rows] = gain;
			rows = matrix->m_rows;
		}
	}
	matrix->m_dirty = 0xFFFFFFFFu;
	return 0;
}

/* 0x810b1cea */
int sndxMatrixParamLock(SndxMatrixState *matrix, unsigned int paramId, void **outPtr)
{
	unsigned int kind = paramId >> 16;
	unsigned int mask;
	if (kind == 0u) {
		*outPtr = &matrix->m_portAlign[0];
		mask = 2u;
	} else if (kind == 0x8101u) {
		*outPtr = &matrix->m_ctrl[2];
		mask = 1u;
	} else {
		return -4;
	}
	sndxBitLockU32(&matrix->m_lock, mask);
	return 0;
}

/* 0x810b1da8 */
int sndxMatrixParamCommit(SndxMatrixState *matrix, unsigned int paramId)
{
	unsigned int kind = paramId >> 16;
	unsigned int mask;
	if (kind == 0u)
		mask = 2u;
	else if (kind == 0x8101u)
		mask = 1u;
	else
		return -4;
	sndxBitOrU32(&matrix->m_dirty, mask);
	return sndxBitUnlockU32Checked(&matrix->m_lock, mask);
}

/* 0x810b1e48 */
int sndxMatrixPrepare(SndxMatrixState *matrix)
{
	SndxMatrixParamObj *paramObj = matrix->m_paramObj;
	if (matrix->m_dirty != 0u) {
		sndxMaskLockAllU32(&matrix->m_lock);
		unsigned int dirty = matrix->m_dirty;
		sndxAtomicTakeZeroU32(&matrix->m_dirty);
		if ((dirty & 1u) != 0u)
			sndxFxCommonPrepare(matrix->m_ctrl, paramObj);
		if ((dirty & 2u) != 0u) {
			unsigned int count = matrix->m_numChannels * matrix->m_numChannels;
			const float *src = matrix->m_gains;
			int16_t *dst = paramObj->m_gainsQ12;
			for (unsigned int i = 0; i < count; ++i) {
				float pct = *src++;
				if (pct < -400.0f)
					pct = -400.0f;
				else if (pct > 400.0f)
					pct = 400.0f;
				float norm = (pct == 100.0f) ? 1.0f : (pct * 0.01f);
				float scaled = norm * 4096.0f;
				if (scaled < -32768.0f)
					scaled = -32768.0f;
				else if (scaled > 32767.0f)
					scaled = 32767.0f;
				*dst++ = (int16_t)(int)scaled;
			}
		}
		sndxMaskUnlockAllU32(&matrix->m_lock);
	}
	return 0;
}

/* 0x810b2038 */
int sndxMatrixBeginFrame(SndxMatrixState *matrix, void *unused, void *stage)
{
	(void)unused;
	sndxSasSetStage(stage, &matrix->m_stageSlotId);
	return 0;
}

/* 0x810b2048 */
int sndxMatrixEndFrame(void)
{
	return 0;
}

/* 0x810b1b24 */
int sndxMatrixCreate(void *ctx, void *params, SndxMatrixState **outState)
{
	int numChannels = 0;
	sndxSasParseGetInt(params, "numChannels", 2, &numChannels);
	if ((unsigned int)numChannels < 1u)
		numChannels = 1;
	else if ((unsigned int)numChannels > 8u)
		numChannels = 8;

	unsigned int count = (unsigned int)numChannels * (unsigned int)numChannels;
	SndxMatrixState *matrix = (SndxMatrixState *)sndxSasArenaAllocAligned(ctx, 252u, 16u, 1u);
	unsigned int q12Bytes = count * 2u;
	if (matrix != NULL) {
		matrix->m_numChannels = (unsigned int)numChannels;
		matrix->m_stageSlotId = 0u;
		matrix->m_processCb = (void *)sndxMatrixProcess;
		matrix->m_version = 2u;
	}
	float *gains = (float *)sndxSasQueryAlloc(ctx, count * 4u, 1u);
	sndxFxCommonInit(ctx, params, matrix, 100);
	if (matrix != NULL) {
		matrix->m_inOwner = matrix;
		matrix->m_inPortId = 0u;
		matrix->m_rows = (uint8_t)numChannels;
		matrix->m_matrixCount = (uint8_t)count;
		matrix->m_gains = gains;
	}
	SndxMatrixParamObj *paramObj = (SndxMatrixParamObj *)sndxSasQueryAlloc(ctx, 24u, 1u);
	int16_t *gainsQ12 = (int16_t *)sndxSasQueryAlloc(ctx, q12Bytes, 1u);
	sndxFxParamObjInit(ctx, params, paramObj, 0);
	if (matrix != NULL) {
		paramObj->m_gainsQ12 = gainsQ12;
		paramObj->m_gainsRelOff = (uint16_t)(
			(uintptr_t)gainsQ12 - (uintptr_t)&paramObj->m_gainsRelOff);
		matrix->m_paramObj = paramObj;
		matrix->m_paramSlotId = 0u;
		matrix->m_paramSlotObj = paramObj;
		matrix->m_paramSlotHandle = sndxSasQueryRegister(ctx, paramObj);
	}
	SndxMatrixDspObj *dspObj = (SndxMatrixDspObj *)sndxSasQueryAlloc(ctx, 20u, 1u);
	void *work = sndxSasQueryAlloc(ctx, q12Bytes, 1u);
	sndxFxDspObjInit(ctx, params, dspObj, 0);
	if (matrix != NULL) {
		dspObj->m_work = work;
		dspObj->m_workRelOff = (uint16_t)(
			(uintptr_t)work - (uintptr_t)&dspObj->m_workRelOff);
		matrix->m_dspObj = dspObj;
		matrix->m_dspSlotId = 2u;
		matrix->m_dspSlotObj = dspObj;
		matrix->m_dspSlotHandle = sndxSasQueryRegister(ctx, dspObj);
	}
	if (outState != NULL)
		*outState = matrix;
	return 0;
}

/* Limiter / Dynamics rack plugin (0x810b25de..0x810b2af8) */
typedef struct SndxLimiterParamObj {
	uint32_t m_header[4];
	uint8_t m_enable;
	uint8_t m_align[3];
	int m_kneeGainQ14;
	int m_attackStep;
	int m_releaseStep;
	int m_threshQ15;
	int m_ratioQ14;
	int m_makeupQ14;
} SndxLimiterParamObj;

typedef struct SndxLimiterState {
	uint32_t m_header[22];
	unsigned int m_lock;
	unsigned int m_dirty;
	uint32_t m_ctrl[5];
	void *m_inOwner;
	unsigned int m_inPortId;
	uint8_t m_enable;
	uint8_t m_enableAlign[3];
	float m_attackMs;
	float m_releaseMs;
	float m_thresholdDb;
	float m_ratio;
	float m_kneeGainDb;
	void *m_outOwner;
	unsigned int m_outPortId;
	float m_makeupDb;
	SndxLimiterParamObj *m_paramObj;
	void *m_dspObj;
	uint32_t m_stageSlotId;
	void *m_processCb;
	uint32_t m_paramSlotId;
	void *m_paramSlotObj;
	int m_paramSlotHandle;
	uint32_t m_dspSlotId;
	void *m_dspSlotObj;
	int m_dspSlotHandle;
	uint32_t m_tail[18];
	uint32_t m_version;
} SndxLimiterState;

/* 0x810b26b8 */
int sndxLimiterNoop(void)
{
	return 0;
}

/* 0x810b26bc */
int sndxLimiterReset(SndxLimiterState *lim)
{
	sndxFxCommonReset(lim->m_ctrl, lim->m_paramObj, lim->m_dspObj);
	lim->m_enable = 1u;
	lim->m_attackMs = 1.0f;
	lim->m_releaseMs = 100.0f;
	lim->m_ratio = 50.0f;
	lim->m_kneeGainDb = 0.0f;
	lim->m_thresholdDb = 0.0f;
	lim->m_makeupDb = 0.0f;
	lim->m_dirty = 0xFFFFFFFFu;
	return 0;
}

/* 0x810b2708 */
int sndxLimiterParamLock(SndxLimiterState *lim, unsigned int paramId, void **outPtr)
{
	unsigned int kind = paramId >> 16;
	unsigned int mask;
	if (kind > 1u) {
		if (kind != 0x8101u)
			return -4;
		*outPtr = &lim->m_ctrl[2];
		mask = 1u;
	} else if (kind != 0u) {
		*outPtr = &lim->m_makeupDb;
		mask = 4u;
	} else {
		*outPtr = &lim->m_enable;
		mask = 2u;
	}
	sndxBitLockU32(&lim->m_lock, mask);
	return 0;
}

/* 0x810b27e8 */
int sndxLimiterPrepare(SndxLimiterState *lim, const unsigned int *sampleRatePtr)
{
	SndxLimiterParamObj *paramObj = lim->m_paramObj;
	if (lim->m_dirty != 0u) {
		sndxMaskLockAllU32(&lim->m_lock);
		unsigned int dirty = lim->m_dirty;
		sndxAtomicTakeZeroU32(&lim->m_dirty);
		if ((dirty & 1u) != 0u)
			sndxFxCommonPrepare(lim->m_ctrl, paramObj);
		if ((dirty & 2u) != 0u) {
			float ratio = lim->m_ratio;
			float ratioQ14;
			if (ratio <= 0.0f)
				ratioQ14 = 16384.0f;
			else if (ratio < 50.0f)
				ratioQ14 = 16384.0f / ratio;
			else
				ratioQ14 = 0.0f;

			float sampleRate = (float)(*sampleRatePtr);
			float attackSamples = (lim->m_attackMs * 0.001f) * sampleRate;
			if (attackSamples <= 1.0f)
				attackSamples = 1.0f;
			float releaseSamples = (lim->m_releaseMs * 0.001f) * sampleRate;
			if (releaseSamples <= 1.0f)
				releaseSamples = 1.0f;

			float attackLog = sndxCalcLogFast(9.313226e-10f) / attackSamples;
			float releaseLog = sndxCalcLogFast(9.313226e-10f) / releaseSamples;
			paramObj->m_enable = lim->m_enable;
			paramObj->m_kneeGainQ14 = (int)(sndxCalcDbToLinear(lim->m_kneeGainDb, -96.0f) * 16384.0f);
			paramObj->m_attackStep = (int)(attackLog * 1073741824.0f);
			paramObj->m_releaseStep = (int)(releaseLog * 1073741824.0f);
			paramObj->m_threshQ15 = (int)(sndxCalcDbToLinear(lim->m_thresholdDb, -96.0f) * 32768.0f);
			paramObj->m_ratioQ14 = (int)ratioQ14;
		}
		if ((dirty & 4u) != 0u) {
			float scaled = sndxCalcDbToLinear(lim->m_makeupDb, -96.0f) * 16384.0f;
			if (scaled < -2147483648.0f)
				scaled = -2147483648.0f;
			else if (scaled > 2147483648.0f)
				scaled = 2147483648.0f;
			paramObj->m_makeupQ14 = (int)scaled;
		}
		sndxMaskUnlockAllU32(&lim->m_lock);
	}
	return 0;
}

/* 0x810b2ae2 */
int sndxLimiterBeginFrame(SndxLimiterState *lim, void *unused, void *stage)
{
	(void)unused;
	sndxSasSetStage(stage, &lim->m_stageSlotId);
	return 0;
}

/* 0x810b2af2 */
int sndxLimiterEndFrame(void)
{
	return 0;
}

/* 0x810b25de */
int sndxLimiterCreate(void *ctx, void *params, SndxLimiterState **outState)
{
	SndxLimiterState *lim = (SndxLimiterState *)sndxSasArenaAllocAligned(ctx, 276u, 16u, 1u);
	if (lim != NULL) {
		lim->m_stageSlotId = 0u;
		lim->m_processCb = (void *)sndxLimiterProcess;
		lim->m_version = 2u;
	}
	sndxFxCommonInit(ctx, params, lim, 96);
	if (lim != NULL) {
		lim->m_inOwner = lim;
		lim->m_inPortId = 0u;
		lim->m_outOwner = lim;
		lim->m_outPortId = 0x10000u;
	}
	SndxLimiterParamObj *paramObj = (SndxLimiterParamObj *)sndxSasQueryAlloc(ctx, 44u, 1u);
	sndxFxParamObjInit(ctx, params, paramObj, 0);
	if (lim != NULL) {
		paramObj->m_makeupQ14 = 0x4000;
		lim->m_paramObj = paramObj;
		lim->m_paramSlotId = 0u;
		lim->m_paramSlotObj = paramObj;
		lim->m_paramSlotHandle = sndxSasQueryRegister(ctx, paramObj);
	}
	void *dspObj = sndxSasQueryAlloc(ctx, 16u, 1u);
	sndxFxDspObjInit(ctx, params, dspObj, 0);
	if (lim != NULL) {
		lim->m_dspObj = dspObj;
		lim->m_dspSlotId = 1u;
		lim->m_dspSlotObj = dspObj;
		lim->m_dspSlotHandle = sndxSasQueryRegister(ctx, dspObj);
	}
	if (outState != NULL)
		*outState = lim;
	return 0;
}

/* 0x810b2ff0 */
__attribute__((noinline)) int sndxFxCommonInit(void *ctx, void *params, void *state, int offset)
{
	int bussId = 0;
	int numSends = 0;
	sndxSasParseGetInt(params, "bussId", 0, &bussId);
	if ((unsigned int)bussId > 0x7Fu)
		bussId = 0x7F;
	sndxSasParseGetInt(params, "numSends", 8, &numSends);
	if ((unsigned int)numSends < 1u)
		numSends = 1;
	else if ((unsigned int)numSends > 16u)
		numSends = 16;

	SndxFxSendParam *sends = (SndxFxSendParam *)sndxSasQueryAlloc(
		ctx, (unsigned int)numSends * 8u, 1u);
	if (state != NULL) {
		SndxFxCommonCtrl *ctrl = (SndxFxCommonCtrl *)((uint8_t *)state + offset);
		ctrl->m_owner = state;
		ctrl->m_portId = 0x81010000u;
		ctrl->m_numSends = (uint8_t)numSends;
		ctrl->m_sends = sends;
	}
	return 0;
}

/* 0x810b306a */
__attribute__((noinline)) int sndxFxParamObjInit(void *ctx, void *params, void *obj, int offset)
{
	int numSends = 0;
	sndxSasParseGetInt(params, "numSends", 8, &numSends);
	if ((unsigned int)numSends < 1u)
		numSends = 1;
	else if ((unsigned int)numSends > 16u)
		numSends = 16;

	uint8_t *sendEnabled = (uint8_t *)sndxSasQueryAlloc(ctx, (unsigned int)numSends, 1u);
	int16_t *sendGainQ12 = (int16_t *)sndxSasQueryAlloc(
		ctx, (unsigned int)numSends * 2u, 1u);
	if (obj != NULL) {
		SndxFxCommonParamObj *paramObj = (SndxFxCommonParamObj *)((uint8_t *)obj + offset);
		paramObj->m_numSends = (uint8_t)numSends;
		paramObj->m_sendEnabled = sendEnabled;
		paramObj->m_sendGainQ12 = sendGainQ12;
		paramObj->m_enabledRelOff = (uint16_t)(
			(uintptr_t)sendEnabled - (uintptr_t)&paramObj->m_enabledRelOff);
		paramObj->m_gainRelOff = (uint16_t)(
			(uintptr_t)sendGainQ12 - (uintptr_t)&paramObj->m_gainRelOff);
	}
	return 0;
}

/* 0x810b30da */
__attribute__((noinline)) int sndxFxDspObjInit(void *ctx, void *params, void *obj, int offset)
{
	int numSends = 0;
	sndxSasParseGetInt(params, "numSends", 8, &numSends);
	if ((unsigned int)numSends < 1u)
		numSends = 1;
	else if ((unsigned int)numSends > 16u)
		numSends = 16;

	int16_t *levels = (int16_t *)sndxSasQueryAlloc(
		ctx, (unsigned int)numSends * 2u, 1u);
	if (obj != NULL) {
		SndxFxCommonDspObj *dspObj = (SndxFxCommonDspObj *)((uint8_t *)obj + offset);
		dspObj->m_sendLevels = levels;
		dspObj->m_levelsRelOff = (uint16_t)(
			(uintptr_t)levels - (uintptr_t)&dspObj->m_levelsRelOff);
	}
	return 0;
}

/* 0x810b312e */
__attribute__((noinline)) int sndxFxCommonReset(void *ctrlPtr, void *paramPtr, void *dspPtr)
{
	SndxFxCommonCtrl *ctrl = (SndxFxCommonCtrl *)ctrlPtr;
	SndxFxCommonParamObj *paramObj = (SndxFxCommonParamObj *)paramPtr;
	SndxFxCommonDspObj *dspObj = (SndxFxCommonDspObj *)dspPtr;

	ctrl->m_bypass = 0;
	ctrl->m_sendMask = 0u;
	paramObj->m_sendMask = 0u;
	dspObj->m_flags = 0;
	for (unsigned int i = 0; i < ctrl->m_numSends; ++i) {
		ctrl->m_sends[i].m_enabled = 0;
		ctrl->m_sends[i].m_levelDb = 0.0f;
		paramObj->m_sendEnabled[i] = 0;
		paramObj->m_sendGainQ12[i] = 0;
		dspObj->m_sendLevels[i] = 0;
	}
	return 0;
}

/* 0x810b3174 */
int sndxFxCommonPrepare(void *ctrlPtr, void *paramPtr)
{
	SndxFxCommonCtrl *ctrl = (SndxFxCommonCtrl *)ctrlPtr;
	SndxFxCommonParamObj *paramObj = (SndxFxCommonParamObj *)paramPtr;

	paramObj->m_bypass = ctrl->m_bypass;
	unsigned int mask = ctrl->m_sendMask;
	paramObj->m_sendMask = (uint16_t)mask;
	unsigned int bits = mask & 0xFFFFu;
	SndxFxSendParam *send = ctrl->m_sends;
	unsigned int idx = 0;
	while (bits != 0u) {
		if ((bits & 1u) != 0u) {
			paramObj->m_sendEnabled[idx] = send->m_enabled;
			float scaled = sndxCalcDbToLinear(send->m_levelDb, -96.0f) * 4096.0f;
			if (scaled < -32768.0f)
				scaled = -32768.0f;
			else if (scaled > 32767.0f)
				scaled = 32767.0f;
			paramObj->m_sendGainQ12[idx] = (int16_t)(int)scaled;
		}
		bits >>= 1;
		++idx;
		++send;
	}
	return 0;
}

/* 0x810b322c */
int sndxAt9InitInternal(unsigned int numCh, unsigned int memBase, unsigned int memSize,
			SndxAt9Context **outCtx, unsigned int *outSize)
{
	(void)memSize;
	if (outCtx != NULL)
		*outCtx = NULL;
	if (outSize != NULL)
		*outSize = 0u;
	if (numCh == 0u || numCh > 16u)
		return -4;

	unsigned int cursor = memBase;
	SndxAt9Context *ctx = NULL;
	if (cursor != 0u) {
		cursor = (cursor + 15u) & ~15u;
		uint8_t *clearPtr = (uint8_t *)cursor;
		for (unsigned int i = 0; i < 16u; ++i)
			clearPtr[i] = 0;
		ctx = (SndxAt9Context *)cursor;
		cursor += 16u;
		SndxAt9InitParam initParam;
		initParam.m_size = 8u;
		initParam.m_totalCh = numCh;
		int err = sceAudiodecInitLibrary(0x1003u, &initParam);
		if (err < 0)
			return err;
	}

	unsigned int ctrlBytes = numCh * sizeof(SndxAt9DecoderCtrl);
	SndxAt9DecoderCtrl *ctrls = NULL;
	if (cursor != 0u) {
		cursor = (cursor + 15u) & ~15u;
		uint8_t *clearPtr = (uint8_t *)cursor;
		for (unsigned int i = 0; i < ctrlBytes; ++i)
			clearPtr[i] = 0;
		ctrls = (SndxAt9DecoderCtrl *)cursor;
		cursor += ctrlBytes;
	}

	unsigned int totalSize = ctrlBytes + 48u;
	for (unsigned int i = 0; i < numCh; ++i) {
		SndxAt9DecoderCtrl *ctrl = (ctrls != NULL) ? &ctrls[i] : NULL;
		void *workBuf = NULL;
		if (cursor != 0u) {
			cursor = (cursor + 255u) & ~255u;
			uint8_t *clearPtr = (uint8_t *)cursor;
			for (unsigned int j = 0; j < 1040u; ++j)
				clearPtr[j] = 0;
			workBuf = (void *)cursor;
			cursor += 1040u;
		}
		totalSize += 1296u;
		if (ctrl != NULL) {
			ctrl->m_size = 40u;
			ctrl->m_bsiSize = 16u;
			ctrl->m_bsiPtr = &ctrl->m_infoSize;
			ctrl->m_infoSize = 28u;
			ctrl->m_workBuf = workBuf;
		}
	}

	if (ctx != NULL) {
		ctx->m_baseAddr = memBase;
		ctx->m_totalSize = totalSize;
		ctx->m_ctrls = ctrls;
		ctx->m_numCh = numCh;
	}
	if (outCtx != NULL)
		*outCtx = ctx;
	if (outSize != NULL)
		*outSize = totalSize;
	return 0;
}

/* 0x810b33b0 */
int sndxAt9QuerySize(unsigned int numCh, unsigned int *outSize)
{
	return sndxAt9InitInternal(numCh, 0u, 0u, NULL, outSize);
}

/* 0x810b33c4 */
int sndxAt9Init(unsigned int numCh, unsigned int memBase, unsigned int memSize,
		SndxAt9Context **outCtx)
{
	return sndxAt9InitInternal(numCh, memBase, memSize, outCtx, NULL);
}

/* 0x810b33d8 */
__attribute__((noinline)) int sndxSynthTermSub(void *sub, int *outMem, int *outSize)
{
	SndxAt9Context *ctx = (SndxAt9Context *)sub;
	if (ctx == NULL)
		return -4;
	if (outMem != NULL)
		*outMem = (int)ctx->m_baseAddr;
	if (outSize != NULL)
		*outSize = (int)ctx->m_totalSize;
	for (unsigned int i = 0; i < ctx->m_numCh; ++i) {
		if (ctx->m_ctrls[i].m_created != 0)
			sceAudiodecDeleteDecoder(&ctx->m_ctrls[i]);
	}
	sceAudiodecTermLibrary(0x1003u);
	return 0;
}

typedef struct SndxFxDspCommon {
	uint32_t m_sampleRate;
	uint32_t m_numSamples;
	uint8_t m_numCh;
	uint8_t m_numBuses;
	uint8_t m_countAlign[2];
	int32_t **m_busPtrs;
} SndxFxDspCommon;

typedef struct SndxFxExecParam {
	uint8_t m_inputBus;
	uint8_t m_busAlign;
	uint16_t m_sendMask;
	const uint8_t *m_sendBus;
	const uint16_t *m_sendGain;
	uint32_t m_paramMeta;
	uint16_t m_primaryParam;
	uint16_t m_secondaryParam;
	uint8_t m_modeAlign[4];
	uint8_t m_interpOrder;
} SndxFxExecParam;

typedef struct SndxFxSendHistory {
	uint8_t m_initialized;
	uint8_t m_initAlign[3];
	uint16_t *m_prevGain;
	uint32_t m_histMeta;
	uint16_t m_prevInputGain;
} SndxFxSendHistory;

typedef struct SndxFxExecArg {
	uint32_t m_execFlags;
	const SndxFxExecParam *m_param;
	uint32_t m_execMeta;
	uint32_t m_execState;
	SndxFxSendHistory *m_hist;
} SndxFxExecArg;

static inline int32_t sndxFxSaturate16(int32_t val)
{
	if (val > 32767)
		return 32767;
	if (val < -32768)
		return -32768;
	return val;
}

static inline void sndxFxMixSends(SndxFxDspCommon *dsp, const SndxFxExecParam *param,
				  SndxFxSendHistory *hist, int32_t **srcBus)
{
	uint16_t sendMask = param->m_sendMask;
	uint32_t sendIdx = 0;

	while (sendMask != 0u) {
		if ((sendMask & 1u) != 0u) {
			uint8_t dstBusIdx = param->m_sendBus[sendIdx];
			if (dstBusIdx < dsp->m_numBuses) {
				uint16_t targetGain = param->m_sendGain[sendIdx];
				uint16_t prevGain = (hist->m_initialized != 0u)
							? hist->m_prevGain[sendIdx]
							: targetGain;
				uint8_t numCh = dsp->m_numCh;
				for (uint32_t ch = 0; ch < numCh; ++ch) {
					int32_t *src = srcBus[ch];
					int32_t *dst = dsp->m_busPtrs[dstBusIdx * numCh + ch];
					uint32_t count = dsp->m_numSamples;
					if (src == NULL || dst == NULL)
						continue;
					if (prevGain == targetGain) {
						if (targetGain == 0u)
							continue;
						if (targetGain == 4096u) {
							if (dst != src) {
								for (uint32_t i = 0; i < count; ++i)
									dst[i] += src[i];
							}
						} else {
							uint64_t gain64 = targetGain;
							for (uint32_t i = 0; i < count; ++i)
								dst[i] += (int32_t)((src[i] * (int64_t)gain64) >> 12);
						}
					} else {
						int32_t curGain = (int32_t)prevGain << 16;
						int32_t step = (((int32_t)targetGain << 16) - curGain) / (int32_t)count;
						for (uint32_t i = 0; i < count; ++i) {
							dst[i] += (int32_t)(((int64_t)src[i] * (int64_t)(curGain >> 16)) >> 12);
							curGain += step;
						}
					}
				}
				hist->m_prevGain[sendIdx] = targetGain;
			}
		}
		sendMask >>= 1;
		++sendIdx;
	}
	hist->m_initialized = 1u;
}

typedef struct SndxReverbTankParam {
	int16_t m_inGainA;
	int16_t m_inGainB;
	uint32_t m_tapMask;
	uint16_t m_tapDelay[4];
	int16_t m_tapGain[4];
	uint16_t m_lateDelay;
	int16_t m_lateGain;
} SndxReverbTankParam;

typedef struct SndxReverbTankState {
	uint32_t m_header[6];
	uint32_t m_bufLen;
	const SndxReverbTankParam *m_param;
	uint16_t m_writePos[4];
} SndxReverbTankState;

static const uint16_t kSndxReverbTapOffset[10] = {
	4u, 0u, 0u, 4u, 4u, 0u, 0u, 4u, 0u, 0u
};

/* 0x810ab4b4 */
int sndxReverbBeginFrame(SndxReverbState *rev, void *unused, void *stage)
{
	(void)unused;
	sndxSasSetStage(stage, &rev->m_initSlotId);
	return 0;
}

/* 0x810ab4c4 */
int sndxReverbEndFrame(void)
{
	return 0;
}

/* 0x810ab4c8 */
int16_t *sndxReverbProcessTankChannel(uint32_t numSamples, SndxReverbTankState *tank,
				      uint32_t chIdx, const int32_t *inA, const int32_t *inB,
				      int16_t *tankBuf, int16_t *outEarly, int16_t *outLate)
{
	const SndxReverbTankParam *param = tank->m_param;
	uint32_t bufLen = tank->m_bufLen;
	uint32_t startWritePos = tank->m_writePos[chIdx];
	uint32_t writePos = startWritePos;
	uint32_t written = 0;

	while (written < numSamples) {
		uint32_t chunk = bufLen - writePos;
		uint32_t rem = numSamples - written;
		if (chunk > rem)
			chunk = rem;

		int16x4_t gainA = vdup_n_s16(param->m_inGainA);
		int16x4_t gainB = vdup_n_s16(param->m_inGainB);
		uint32_t vecCount = chunk >> 2;
		int16_t *dst = tankBuf + writePos;
		const int32_t *pA = inA;
		const int32_t *pB = inB;
		while (vecCount != 0u) {
			int16x4_t vecInALo = vmovn_s32(vld1q_s32(pA));
			int16x4_t vecInAHi = vmovn_s32(vld1q_s32(pA + 4));
			int16x4_t vecInBLo = vmovn_s32(vld1q_s32(pB));
			int16x4_t vecInBHi = vmovn_s32(vld1q_s32(pB + 4));
			int16x4_t mask = vreinterpret_s16_u32(vdup_n_u32(0x0000FFFFu));
			int16x4_t sumA = vpadd_s16(vand_s16(vecInALo, mask), vand_s16(vecInAHi, mask));
			int16x4_t sumB = vpadd_s16(vand_s16(vecInBLo, mask), vand_s16(vecInBHi, mask));
			int32x4_t acc = vaddq_s32(vmull_s16(sumA, gainA), vmull_s16(sumB, gainB));
			vst1_s16(dst, vshrn_n_s32(acc, 14));
			pA += 8;
			pB += 8;
			dst += 4;
			--vecCount;
		}
		inA = pA;
		inB = pB;
		writePos += chunk;
		if (writePos >= bufLen)
			writePos = 0;
		written += chunk;
	}
	tank->m_writePos[chIdx] = (uint16_t)writePos;

	int earlyAccum = 0;
	for (uint32_t tap = 0; tap < 5u; ++tap) {
		int16_t *outPtr;
		uint32_t delay;
		int16_t gain;
		if (tap < 4u) {
			if ((param->m_tapMask & (1u << tap)) == 0u)
				continue;
			outPtr = outEarly;
			delay = param->m_tapDelay[tap];
			gain = param->m_tapGain[tap];
		} else {
			outPtr = outLate;
			delay = param->m_lateDelay;
			gain = param->m_lateGain;
		}
		if (gain > 0) {
			uint32_t tapOff = kSndxReverbTapOffset[tap * 2u + chIdx];
			uint32_t readPos = (bufLen + startWritePos - delay - tapOff) % bufLen;
			uint32_t done = 0;
			int16x4_t gainVec = vdup_n_s16(gain);
			while (done < numSamples) {
				uint32_t chunk = bufLen - readPos;
				uint32_t rem = numSamples - done;
				if (chunk > rem)
					chunk = rem;
				int16_t *src = tankBuf + readPos;
				uint32_t vecCount = chunk >> 2;
				if (earlyAccum != 0 && tap < 4u) {
					while (vecCount != 0u) {
						int16x4_t cur = vld1_s16(outPtr);
						int16x4_t sample = vld1_s16(src);
						int32x4_t acc = vmlal_s16(vmovl_s16(cur), sample, gainVec);
						vst1_s16(outPtr, vqshrn_n_s32(acc, 14));
						outPtr += 4;
						src += 4;
						--vecCount;
					}
				} else {
					while (vecCount != 0u) {
						int16x4_t sample = vld1_s16(src);
						vst1_s16(outPtr, vshrn_n_s32(vmull_s16(sample, gainVec), 14));
						outPtr += 4;
						src += 4;
						--vecCount;
					}
				}
				readPos += chunk;
				if (readPos >= bufLen)
					readPos = 0;
				done += chunk;
			}
			earlyAccum = 1;
		}
	}

	if ((param->m_tapMask & 7u) == 0u)
		sndxSasZeroMem(outEarly, numSamples * 2u);
	if (param->m_lateGain <= 0)
		sndxSasZeroMem(outLate, numSamples * 2u);
	return tankBuf + bufLen;
}

/* 0x810ab768 */
int sndxReverbApplyComb4(uint32_t numSamples, const int16_t *coeffs, int16_t *state,
			 int16_t *samples)
{
	int32_t coeffB0 = coeffs[0];
	int32_t coeffB1 = coeffs[1];
	int32_t coeffB2 = coeffs[2];
	int32_t coeffA1 = coeffs[3];
	int32_t coeffA2 = coeffs[4];
	int32_t inPrev1 = state[0];
	int32_t inPrev2 = state[1];
	int32_t outPrev1 = state[2];
	int32_t outPrev2 = state[3];
	uint32_t blocks = numSamples >> 2;

	while (blocks != 0u) {
		int32_t samp0 = samples[0];
		int32_t samp1 = samples[1];
		int32_t out0 = sndxFxSaturate16((samp0 * coeffB0 + inPrev1 * coeffB1 + inPrev2 * coeffB2 + outPrev1 * coeffA1 + outPrev2 * coeffA2) / 4096);
		int32_t out1 = sndxFxSaturate16((samp1 * coeffB0 + samp0 * coeffB1 + inPrev1 * coeffB2 + out0 * coeffA1 + outPrev1 * coeffA2) / 4096);
		int32_t samp2 = samples[2];
		int32_t samp3 = samples[3];
		int32_t out2 = sndxFxSaturate16((samp2 * coeffB0 + samp1 * coeffB1 + samp0 * coeffB2 + out1 * coeffA1 + out0 * coeffA2) / 4096);
		int32_t out3 = sndxFxSaturate16((samp3 * coeffB0 + samp2 * coeffB1 + samp1 * coeffB2 + out2 * coeffA1 + out1 * coeffA2) / 4096);
		samples[0] = (int16_t)out0;
		samples[1] = (int16_t)out1;
		samples[2] = (int16_t)out2;
		samples[3] = (int16_t)out3;
		samples += 4;
		inPrev1 = samp3;
		inPrev2 = samp2;
		outPrev1 = out3;
		outPrev2 = out2;
		--blocks;
	}
	state[0] = (int16_t)inPrev1;
	state[1] = (int16_t)inPrev2;
	state[2] = (int16_t)outPrev1;
	state[3] = (int16_t)outPrev2;
	return inPrev2;
}

void sndxEqUpdateBand(const uint32_t *sampleRatePtr, const float *bandCfg, int16_t *outCoeffs);

typedef struct SndxEqBandCfg {
	uint32_t m_enabled;
	uint32_t m_bandParams[3];
} SndxEqBandCfg;

typedef struct SndxEqRuntime {
	uint8_t m_header[0x11];
	uint8_t m_changedMask;
	uint8_t m_activeMask;
	uint8_t m_maskAlign;
	int16_t m_gainInQ10;
	int16_t m_gainOutQ10;
	uint8_t *m_bandCoeffs;
} SndxEqRuntime;

typedef struct SndxEqCommitState {
	uint32_t m_header[22];
	uint32_t m_lock;
	uint32_t m_dirty;
	uint32_t m_ctrlAlign;
	uint8_t m_commonCtrl[0x1F];
	uint8_t m_numBands;
	SndxEqBandCfg *m_bandCfg;
	uint32_t m_portCfg[2];
	float m_gainInDb;
	float m_gainOutDb;
	uint8_t *m_prevEnabled;
	SndxEqRuntime *m_runtime;
} SndxEqCommitState;

/* 0x810acc80 */
int sndxEqCommit(SndxEqCommitState *eq, void *ctx)
{
	SndxEqRuntime *rt = eq->m_runtime;
	rt->m_changedMask = 0u;

	if (eq->m_dirty != 0u) {
		sndxBitLockU32(&eq->m_lock, 0xFFFFFFFFu);
		uint32_t dirty = eq->m_dirty;
		{
			uint32_t oldVal;
			uint32_t got;
			do {
				oldVal = eq->m_dirty;
				do {
					got = __ldrex(&eq->m_dirty);
				} while (got == oldVal && __strex(0u, &eq->m_dirty) != 0);
			} while (got != oldVal);
		}
		if ((dirty & 1u) != 0u)
			sndxFxCommonPrepare(eq->m_commonCtrl, rt);
		if ((dirty & 2u) != 0u) {
			rt->m_activeMask = 0u;
			for (uint32_t i = 0; i < eq->m_numBands; ++i) {
				sndxEqUpdateBand(ctx, &eq->m_bandCfg[i], rt->m_bandCoeffs + i * 10u);
				if (eq->m_bandCfg[i].m_enabled != eq->m_prevEnabled[i]) {
					rt->m_changedMask |= (uint8_t)(1u << i);
					eq->m_prevEnabled[i] = (uint8_t)eq->m_bandCfg[i].m_enabled;
				}
				if (eq->m_bandCfg[i].m_enabled != 0u)
					rt->m_activeMask |= (uint8_t)(1u << i);
			}
		}
		if ((dirty & 4u) != 0u) {
			float inDb = eq->m_gainInDb;
			if (inDb < -96.0f) inDb = -96.0f;
			else if (inDb > 18.0f) inDb = 18.0f;
			float inLin = sndxCalcDbToLinear(inDb, -96.0f) * 1024.0f;
			if (inLin < -32768.0f) inLin = -32768.0f;
			else if (inLin > 32767.0f) inLin = 32767.0f;
			rt->m_gainInQ10 = (int16_t)(int32_t)inLin;

			float outDb = eq->m_gainOutDb;
			if (outDb < -96.0f) outDb = -96.0f;
			else if (outDb > 18.0f) outDb = 18.0f;
			float outLin = sndxCalcDbToLinear(outDb, -96.0f) * 1024.0f;
			if (outLin < -32768.0f) outLin = -32768.0f;
			else if (outLin > 32767.0f) outLin = 32767.0f;
			rt->m_gainOutQ10 = (int16_t)(int32_t)outLin;
		}
		sndxBitUnlockU32(&eq->m_lock, 0xFFFFFFFFu);
	}
	return 0;
}

/* 0x810ad900 */
int sndxGainProcess(void *dspObj, void *execArg)
{
	SndxFxDspCommon *dsp = (SndxFxDspCommon *)dspObj;
	SndxFxExecArg *arg = (SndxFxExecArg *)execArg;
	const SndxFxExecParam *param = arg->m_param;
	SndxFxSendHistory *hist = arg->m_hist;

	if (param->m_inputBus >= dsp->m_numBuses)
		return 0;
	int32_t **srcBus = &dsp->m_busPtrs[param->m_inputBus * dsp->m_numCh];
	if (srcBus[0] == NULL)
		return 0;

	int16_t targetGain = (int16_t)param->m_primaryParam;
	int16_t prevGain = (int16_t)hist->m_prevInputGain;
	uint8_t numCh = dsp->m_numCh;
	uint32_t count = dsp->m_numSamples;

	for (uint32_t ch = 0; ch < numCh; ++ch) {
		int32_t *buf = srcBus[ch];
		if (prevGain == targetGain) {
			if (targetGain == 0) {
				for (uint32_t i = 0; i < count; ++i)
					buf[i] = 0;
			} else if (targetGain != 4096) {
				int64_t gain64 = targetGain;
				for (uint32_t i = 0; i < count; ++i)
					buf[i] = (int32_t)((gain64 * (int64_t)buf[i]) >> 12);
			}
		} else {
			int32_t cur = prevGain << 16;
			int32_t step = ((targetGain << 16) - cur) / (int32_t)count;
			for (uint32_t i = 0; i < count; ++i) {
				buf[i] = (int32_t)(((int64_t)buf[i] * (int64_t)(cur >> 16)) >> 12);
				cur += step;
			}
		}
	}
	hist->m_prevInputGain = (uint16_t)targetGain;
	sndxFxMixSends(dsp, param, hist, srcBus);
	return 0;
}

static const int16_t kSndxChorusInterpKernel[16] = {
	0, 16384, 0, 0,
	-707, 15830, 1336, -10,
	-911, 14222, 3363, -78,
	-82, 3436, 14157, -911,
};

/* 0x810aee50 */
void sndxChorusInterpMix(SndxFxDspCommon *dsp, const SndxFxExecParam *param,
			 int16_t *delayHist, const int16_t *wetIn, int32_t *dstOut)
{
	int32_t dryGain = (int32_t)param->m_primaryParam;
	int32_t wetGain = (int32_t)param->m_secondaryParam;
	uint8_t order = param->m_interpOrder;

	if (order == 0u) {
		uint32_t count = dsp->m_numSamples;
		for (uint32_t i = 0; i < count; ++i)
			dstOut[i] = sndxFxSaturate16((wetGain * wetIn[i] + dryGain * sndxFxSaturate16(dstOut[i])) >> 12);
	} else if (order == 1u) {
		uint32_t pairs = dsp->m_numSamples >> 1;
		for (uint32_t i = 0; i < pairs; ++i) {
			int32_t wet = wetGain * wetIn[i];
			dstOut[0] = sndxFxSaturate16((wet + dryGain * sndxFxSaturate16(dstOut[0])) >> 12);
			dstOut[1] = sndxFxSaturate16((wet + dryGain * sndxFxSaturate16(dstOut[1])) >> 12);
			dstOut += 2;
		}
	} else if (order == 2u) {
		int32_t hist0 = delayHist[0];
		int32_t hist1 = delayHist[1];
		int32_t hist2 = delayHist[2];
		uint32_t quads = dsp->m_numSamples >> 2;
		const int16_t *kernel = kSndxChorusInterpKernel;
		for (uint32_t i = 0; i < quads; ++i) {
			int32_t sampleNew = (wetIn[i] * wetGain) >> 12;
			int32_t interp0 = kernel[0] * hist2 + kernel[1] * hist1 + kernel[2] * hist0 + kernel[3] * sampleNew;
			int32_t interp1 = kernel[4] * hist2 + kernel[5] * hist1 + kernel[6] * hist0 + kernel[7] * sampleNew;
			int32_t interp2 = kernel[8] * hist2 + kernel[9] * hist1 + kernel[10] * hist0 + kernel[11] * sampleNew;
			int32_t interp3 = kernel[12] * hist2 + kernel[13] * hist1 + kernel[14] * hist0 + kernel[15] * sampleNew;
			dstOut[0] = sndxFxSaturate16(((dryGain * sndxFxSaturate16(dstOut[0])) >> 12) + (interp0 >> 14));
			dstOut[1] = sndxFxSaturate16(((dryGain * sndxFxSaturate16(dstOut[1])) >> 12) + (interp1 >> 14));
			dstOut[2] = sndxFxSaturate16(((dryGain * sndxFxSaturate16(dstOut[2])) >> 12) + (interp2 >> 14));
			dstOut[3] = sndxFxSaturate16(((dryGain * sndxFxSaturate16(dstOut[3])) >> 12) + (interp3 >> 14));
			dstOut += 4;
			hist2 = hist1;
			hist1 = hist0;
			hist0 = sampleNew;
		}
		delayHist[0] = (int16_t)hist0;
		delayHist[1] = (int16_t)hist1;
		delayHist[2] = (int16_t)hist2;
	}
}

extern void sndxChorusProcessCore(SndxFxDspCommon *dsp, const SndxFxExecParam *param,
				  SndxFxSendHistory *hist, int32_t **srcBus);

/* 0x810b0604 */
int sndxChorusProcess(void *dspObj, void *execArg)
{
	SndxFxDspCommon *dsp = (SndxFxDspCommon *)dspObj;
	SndxFxExecArg *arg = (SndxFxExecArg *)execArg;
	const SndxFxExecParam *param = arg->m_param;
	SndxFxSendHistory *hist = arg->m_hist;

	if (param->m_inputBus >= dsp->m_numBuses)
		return 0;
	int32_t **srcBus = &dsp->m_busPtrs[param->m_inputBus * dsp->m_numCh];
	if (srcBus[0] == NULL)
		return 0;
	sndxChorusProcessCore(dsp, param, hist, srcBus);
	sndxFxMixSends(dsp, param, hist, srcBus);
	return 0;
}

/* 0x810b0cc0 */
int sndxDistProcess(void *dspObj, void *execArg)
{
	SndxFxDspCommon *dsp = (SndxFxDspCommon *)dspObj;
	SndxFxExecArg *arg = (SndxFxExecArg *)execArg;
	const SndxFxExecParam *param = arg->m_param;
	SndxFxSendHistory *hist = arg->m_hist;

	if (param->m_inputBus >= dsp->m_numBuses)
		return 0;
	int32_t **srcBus = &dsp->m_busPtrs[param->m_inputBus * dsp->m_numCh];
	if (srcBus[0] == NULL)
		return 0;

	uint32_t drive = param->m_primaryParam;
	uint32_t level = param->m_secondaryParam;
	uint8_t numCh = dsp->m_numCh;
	uint32_t count = dsp->m_numSamples;

	for (uint32_t ch = 0; ch < numCh; ++ch) {
		int32_t *buf = srcBus[ch];
		for (uint32_t i = 0; i < count; ++i) {
			int32_t driven = (sndxFxSaturate16(buf[i]) * (int32_t)drive) >> 10;
			int32_t absDriven = (driven < 0) ? -driven : driven;
			int32_t shaped;
			if (absDriven < 10922) {
				shaped = driven * 2;
			} else if (absDriven < 21845) {
				int32_t term = 65536 - 3 * absDriven;
				shaped = 32768 - ((5461 * ((term * term) >> 16)) >> 14);
				if (driven < 0)
					shaped = -shaped;
			} else {
				shaped = (driven < 0) ? -32768 : 32767;
			}
			buf[i] = sndxFxSaturate16(((int32_t)level * shaped) >> 10);
		}
	}
	sndxFxMixSends(dsp, param, hist, srcBus);
	return 0;
}

/* 0x810b1360 */
int sndxDecimProcess(void *dspObj, void *execArg)
{
	SndxFxDspCommon *dsp = (SndxFxDspCommon *)dspObj;
	SndxFxExecArg *arg = (SndxFxExecArg *)execArg;
	const SndxFxExecParam *param = arg->m_param;
	SndxFxSendHistory *hist = arg->m_hist;

	if (param->m_inputBus >= dsp->m_numBuses)
		return 0;
	int32_t **srcBus = &dsp->m_busPtrs[param->m_inputBus * dsp->m_numCh];
	if (srcBus[0] == NULL)
		return 0;

	uint32_t bits = param->m_primaryParam;
	uint32_t targetRate = param->m_secondaryParam;
	uint32_t shift = 16u - bits;
	int32_t roundBias = (bits != 16u) ? ((1 << shift) - 1) : 0;
	uint8_t numCh = dsp->m_numCh;
	uint32_t count = dsp->m_numSamples;
	float sampleRate = (float)dsp->m_sampleRate;
	float downRatio = (float)targetRate / sampleRate;
	float upRatio = sampleRate / (float)targetRate;

	for (uint32_t ch = 0; ch < numCh; ++ch) {
		int32_t *buf = srcBus[ch];
		for (uint32_t i = 0; i < count; ++i)
			buf[i] = ((buf[i] + roundBias) >> shift) << shift;
		for (int32_t i = (int32_t)count - 1; i >= 0; --i) {
			uint32_t quantIdx = (uint32_t)((float)i * downRatio);
			uint32_t srcIdx = (uint32_t)((float)quantIdx * upRatio);
			buf[i] = buf[srcIdx];
		}
	}
	sndxFxMixSends(dsp, param, hist, srcBus);
	return 0;
}

/* 0x810b1954 */
int sndxThruProcess(void *dspObj, void *execArg)
{
	SndxFxDspCommon *dsp = (SndxFxDspCommon *)dspObj;
	SndxFxExecArg *arg = (SndxFxExecArg *)execArg;
	const SndxFxExecParam *param = arg->m_param;
	SndxFxSendHistory *hist = arg->m_hist;

	if (param->m_inputBus >= dsp->m_numBuses)
		return 0;
	int32_t **srcBus = &dsp->m_busPtrs[param->m_inputBus * dsp->m_numCh];
	if (srcBus[0] == NULL)
		return 0;
	sndxFxMixSends(dsp, param, hist, srcBus);
	return 0;
}

/* 0x810b2528 */
int sndxLimiterSetParam(SndxLimiterState *lim, unsigned int paramId)
{
	uint32_t hi = paramId >> 16;
	uint32_t mask;
	if (hi == 0x8101u)
		mask = 1u;
	else if (hi == 0u)
		mask = 2u;
	else if (hi == 1u)
		mask = 4u;
	else
		return -4;

	sndxBitOrU32(&lim->m_dirty, mask);
	return sndxBitUnlockU32Checked(&lim->m_lock, mask);
}

/* 0x810b3baa */
int sndxAt9DummyReset(void)
{
	return 0;
}

static inline int16_t sndxClampFloatToS16(float val)
{
	if (val < -32768.0f)
		val = -32768.0f;
	else if (val > 32767.0f)
		val = 32767.0f;
	return (int16_t)(int32_t)val;
}

/* 0x810aa8c8 */
int sndxReverbCalcShelfCoeffs(int shelfType, int16_t *outCoeffs,
			      float normFreq, float resonance, float gainLin)
{
	if (normFreq < 0.0005f)
		normFreq = 0.0005f;
	else if (normFreq > 0.4995f)
		normFreq = 0.4995f;

	float invRes = 1.0f - resonance;
	if (invRes <= 0.0001f)
		invRes = 0.0001f;
	float qFactor = 0.5f / invRes;

	float omega = normFreq * 6.2831855f;
	float sinW = sndxSasSinf(omega);
	float cosW = sndxSasCosf(omega);

	float clampedGain = (gainLin > 0.0001f) ? gainLin : 0.0001f;
	float ampSqrt = sndxSasSqrtf(clampedGain);
	float alpha = (sndxSasSqrtf(ampSqrt) / qFactor) * sinW;

	float ampMinus = ampSqrt - 1.0f;
	float ampPlus = ampSqrt + 1.0f;
	float tMinusCos = ampMinus * cosW;
	float tPlusCos = ampPlus * cosW;

	float loA0 = (ampPlus - tMinusCos) + alpha;
	float loA2 = (ampPlus - tMinusCos) - alpha;
	float hiA0 = (ampPlus + tMinusCos) + alpha;
	float hiA2 = (ampPlus + tMinusCos) - alpha;
	float loB1 = ampMinus - tPlusCos;
	float hiB1 = ampMinus + tPlusCos;

	float coeffB0Num;
	float coeffB1Num;
	float coeffB2Num;
	float coeffA0Den;
	float coeffA1Num;
	float coeffA2Num;
	float signB1;
	float signA1;

	if (shelfType == 1) {
		coeffB0Num = hiA0;
		coeffB1Num = loB1;
		coeffB2Num = hiA2;
		coeffA0Den = loA0;
		coeffA1Num = hiB1;
		coeffA2Num = loA2;
		signB1 = -2.0f;
		signA1 = 2.0f;
	} else {
		coeffB0Num = loA0;
		coeffB1Num = hiB1;
		coeffB2Num = loA2;
		coeffA0Den = hiA0;
		coeffA1Num = loB1;
		coeffA2Num = hiA2;
		signB1 = 2.0f;
		signA1 = -2.0f;
	}

	float invA0 = 1.0f / coeffA0Den;
	outCoeffs[0] = sndxClampFloatToS16((invA0 * (ampSqrt * coeffB0Num)) * 4096.0f);
	outCoeffs[1] = sndxClampFloatToS16((invA0 * ((ampSqrt * signB1) * coeffB1Num)) * 4096.0f);
	outCoeffs[2] = sndxClampFloatToS16((invA0 * (ampSqrt * coeffB2Num)) * 4096.0f);
	outCoeffs[3] = sndxClampFloatToS16(-(invA0 * (coeffA1Num * signA1)) * 4096.0f);
	outCoeffs[4] = sndxClampFloatToS16(-(invA0 * coeffA2Num) * 4096.0f);
	return (int)outCoeffs[4];
}

/* 0x810ac774 */
void sndxEqUpdateBand(const uint32_t *sampleRatePtr, const float *bandCfg, int16_t *outCoeffs)
{
	float normFreq = bandCfg[1] / (float)(*sampleRatePtr);
	if (normFreq < 0.005f)
		normFreq = 0.005f;
	else if (normFreq > 0.4995f)
		normFreq = 0.4995f;

	float invRes = 1.0f - bandCfg[2];
	if (invRes <= 0.0001f)
		invRes = 0.0001f;
	float qFactor = 0.5f / invRes;

	float gainDb = bandCfg[3];
	if (gainDb < -96.0f)
		gainDb = -96.0f;
	else if (gainDb > 18.0f)
		gainDb = 18.0f;
	float gainLin = sndxCalcDbToLinear(gainDb, -96.0f);
	if (gainLin <= 0.0001f)
		gainLin = 0.0001f;
	float ampSqrt = sndxSasSqrtf(gainLin);

	float omega = normFreq * 6.2831855f;
	float sinW = sndxSasSinf(omega);
	float cosW = sndxSasCosf(omega);
	float alpha = sinW / (qFactor * 2.0f);

	int filterType = *(const int *)bandCfg;
	float shelfBeta = 0.0f;
	if (filterType == 6 || filterType == 7 || filterType == 8)
		shelfBeta = sndxSasSqrtf(ampSqrt) / qFactor;

	float numB0 = 1.0f;
	float numB1 = 0.0f;
	float numB2 = 0.0f;
	float denA0 = 1.0f;
	float denA1 = 0.0f;
	float denA2 = 0.0f;

	switch (filterType) {
	case 1:
		denA1 = cosW * -2.0f;
		numB1 = 1.0f - cosW;
		denA0 = alpha + 1.0f;
		denA2 = 1.0f - alpha;
		numB0 = numB1 * 0.5f;
		numB2 = numB1 * 0.5f;
		break;
	case 2: {
		float tmp = cosW + 1.0f;
		denA1 = cosW * -2.0f;
		denA0 = alpha + 1.0f;
		denA2 = 1.0f - alpha;
		numB0 = tmp * 0.5f;
		numB1 = -tmp;
		numB2 = tmp * 0.5f;
		break;
	}
	case 3:
		numB0 = 1.0f;
		numB2 = 1.0f;
		numB1 = cosW * -2.0f;
		denA1 = cosW * -2.0f;
		denA0 = alpha + 1.0f;
		denA2 = 1.0f - alpha;
		break;
	case 4:
		denA1 = cosW * -2.0f;
		numB1 = 0.0f;
		numB0 = sinW * 0.5f;
		numB2 = sinW * -0.5f;
		denA0 = alpha + 1.0f;
		denA2 = 1.0f - alpha;
		break;
	case 5:
		numB0 = alpha;
		numB1 = 0.0f;
		numB2 = -alpha;
		denA1 = cosW * -2.0f;
		denA0 = alpha + 1.0f;
		denA2 = 1.0f - alpha;
		break;
	case 6: {
		float ampMinus = ampSqrt - 1.0f;
		float ampPlus = ampSqrt + 1.0f;
		float tMinusCos = ampMinus * cosW;
		float tPlusCos = ampPlus * cosW;
		float lhs = ampPlus - tMinusCos;
		float rhs = ampPlus + tMinusCos;
		float mid = shelfBeta * sinW;
		denA0 = rhs + mid;
		denA2 = rhs - mid;
		numB1 = (ampSqrt * 2.0f) * (ampMinus - tPlusCos);
		denA1 = (ampMinus + tPlusCos) * -2.0f;
		numB0 = ampSqrt * (lhs + mid);
		numB2 = ampSqrt * (lhs - mid);
		break;
	}
	case 7: {
		float ampMinus = ampSqrt - 1.0f;
		float ampPlus = ampSqrt + 1.0f;
		float tMinusCos = ampMinus * cosW;
		float tPlusCos = ampPlus * cosW;
		float lhs = ampPlus + tMinusCos;
		float rhs = ampPlus - tMinusCos;
		float mid = shelfBeta * sinW;
		denA0 = rhs + mid;
		denA2 = rhs - mid;
		numB1 = (ampSqrt * -2.0f) * (ampMinus + tPlusCos);
		denA1 = (ampMinus - tPlusCos) * 2.0f;
		numB0 = ampSqrt * (lhs + mid);
		numB2 = ampSqrt * (lhs - mid);
		break;
	}
	case 8: {
		float mulA = alpha * ampSqrt;
		float divA = alpha / ampSqrt;
		denA1 = cosW * -2.0f;
		numB1 = cosW * -2.0f;
		numB0 = mulA + 1.0f;
		numB2 = 1.0f - mulA;
		denA0 = divA + 1.0f;
		denA2 = 1.0f - divA;
		break;
	}
	default:
		break;
	}

	float invA0 = 1.0f / denA0;
	outCoeffs[0] = sndxClampFloatToS16((invA0 * numB0) * 1024.0f);
	outCoeffs[1] = sndxClampFloatToS16((invA0 * numB1) * 1024.0f);
	outCoeffs[2] = sndxClampFloatToS16((invA0 * numB2) * 1024.0f);
	outCoeffs[3] = sndxClampFloatToS16(-(invA0 * denA1) * 1024.0f);
	outCoeffs[4] = sndxClampFloatToS16(-(invA0 * denA2) * 1024.0f);
}

typedef struct SndxCompExecParam {
	uint8_t m_inputBus;
	uint8_t m_busAlign;
	uint16_t m_sendMask;
	const uint8_t *m_sendBus;
	const uint16_t *m_sendGain;
	uint32_t m_paramMeta;
	int32_t m_attackCoeff;
	int32_t m_releaseCoeff;
	uint16_t m_threshold;
	uint16_t m_ratioQ14;
	uint16_t m_makeupQ14;
	uint16_t m_rmsMode;
} SndxCompExecParam;

typedef struct SndxCompExecHist {
	uint8_t m_initialized;
	uint8_t m_initAlign[3];
	uint16_t *m_prevGain;
	uint32_t m_histMeta;
	int32_t m_envGainQ24;
} SndxCompExecHist;

/* 0x810ae13c */
int sndxCompProcess(void *dspObj, void *execArg)
{
	SndxFxDspCommon *dsp = (SndxFxDspCommon *)dspObj;
	SndxFxExecArg *arg = (SndxFxExecArg *)execArg;
	const SndxCompExecParam *param = (const SndxCompExecParam *)arg->m_param;
	SndxCompExecHist *hist = (SndxCompExecHist *)arg->m_hist;

	if (param->m_inputBus >= dsp->m_numBuses)
		return 0;
	int32_t **srcBus = &dsp->m_busPtrs[param->m_inputBus * dsp->m_numCh];
	if (srcBus[0] == NULL)
		return 0;

	uint32_t numSamples = dsp->m_numSamples;
	uint8_t numCh = dsp->m_numCh;
	uint32_t makeup = param->m_makeupQ14;
	uint32_t pos = 0;

	while (pos < numSamples) {
		uint32_t chunk = numSamples - pos;
		if (chunk > 32u)
			chunk = 32u;

		int32_t level = 0;
		if (param->m_rmsMode != 0u) {
			float chunkF = (float)chunk;
			for (uint32_t ch = 0; ch < numCh; ++ch) {
				int32_t *buf = srcBus[ch] + pos;
				int64_t sumSq = 0;
				for (uint32_t i = 0; i < chunk; ++i) {
					int64_t samp = buf[i];
					sumSq += (samp * samp) >> 5;
				}
				float rms = sndxSasSqrtf(((float)sumSq * 32.0f) / chunkF);
				if ((int32_t)rms > level)
					level = (int32_t)rms;
			}
		} else {
			int32_t minVal = 0;
			int32_t maxVal = 0;
			for (uint32_t ch = 0; ch < numCh; ++ch) {
				int32_t *buf = srcBus[ch] + pos;
				for (uint32_t i = 0; i < chunk; ++i) {
					int32_t samp = buf[i];
					if (samp < minVal) minVal = samp;
					if (samp > maxVal) maxVal = samp;
				}
			}
			level = (-minVal >= maxVal) ? -minVal : maxVal;
		}

		int32_t envGain = hist->m_envGainQ24;
		int32_t targetGain = 0x1000000;
		int32_t thresh = param->m_threshold;
		if (thresh < level) {
			int32_t over = thresh + (((int32_t)param->m_ratioQ14 * (level - thresh)) >> 14);
			targetGain = (int32_t)(((int64_t)over << 24) / level);
		}
		int32_t coeff = (envGain <= targetGain) ? param->m_releaseCoeff : param->m_attackCoeff;

		for (uint32_t ch = 0; ch < numCh; ++ch) {
			int32_t *buf = srcBus[ch] + pos;
			envGain = hist->m_envGainQ24;
			for (uint32_t i = 0; i < chunk; ++i) {
				envGain += (int32_t)(((int64_t)coeff * (int64_t)(targetGain - envGain)) >> 30);
				int64_t scaled = ((int64_t)buf[i] * (int64_t)envGain) >> 24;
				buf[i] = (int32_t)((scaled * (int64_t)makeup) >> 14);
			}
		}
		hist->m_envGainQ24 = envGain;
		pos += chunk;
	}
	sndxFxMixSends(dsp, (const SndxFxExecParam *)param, (SndxFxSendHistory *)hist, srcBus);
	return 0;
}

typedef struct SndxAt9SoftClipState {
	uint32_t m_header[12];
	int16_t m_drive;
	int16_t m_level;
} SndxAt9SoftClipState;

/* 0x810b3f78 */
int32_t sndxAt9SoftClip(const SndxFxDspCommon *dsp, const SndxAt9SoftClipState *state,
			void *unused, int16_t *samples)
{
	(void)unused;
	uint32_t count = dsp->m_numSamples;
	int32_t drive = state->m_drive;
	int32_t level = state->m_level;
	int32_t last = 0;

	while (count != 0u) {
		int32_t driven = (samples[0] * drive) >> 10;
		int32_t absDriven = (driven < 0) ? -driven : driven;
		int32_t shaped;
		if (absDriven < 10922) {
			shaped = driven * 2;
		} else if (absDriven < 21845) {
			int32_t term = 65536 - 3 * absDriven;
			shaped = 98304 - ((5461 * ((term * term) >> 16)) >> 14);
			if (driven < 0)
				shaped = -shaped;
		} else {
			shaped = (driven < 0) ? -32768 : 32767;
		}
		last = sndxFxSaturate16((level * shaped) >> 12);
		*samples++ = (int16_t)last;
		--count;
	}
	return last;
}

static inline int32_t sndxFxSaturate19(int32_t val)
{
	if (val > 262143)
		return 262143;
	if (val < -262144)
		return -262144;
	return val;
}

typedef struct SndxEqExecParam {
	uint8_t m_inputBus;
	uint8_t m_busAlign;
	uint16_t m_sendMask;
	const uint8_t *m_sendBus;
	const uint16_t *m_sendGain;
	uint32_t m_paramMeta;
	uint8_t m_numBands;
	uint8_t m_changedMask;
	uint8_t m_activeMask;
	uint8_t m_maskAlign;
	int16_t m_gainInQ10;
	int16_t m_gainOutQ10;
	const int16_t *m_bandCoeffs;
} SndxEqExecParam;

typedef struct SndxEqExecHist {
	uint8_t m_initialized;
	uint8_t m_initAlign[3];
	uint16_t *m_prevGain;
	uint32_t m_histMeta;
	int16_t m_prevGainIn;
	int16_t m_prevGainOut;
	int32_t *m_filterState;
} SndxEqExecHist;

/* 0x810acf9c */
int sndxEqProcess(void *dspObj, void *execArg)
{
	SndxFxDspCommon *dsp = (SndxFxDspCommon *)dspObj;
	SndxFxExecArg *arg = (SndxFxExecArg *)execArg;
	const SndxEqExecParam *param = (const SndxEqExecParam *)arg->m_param;
	SndxEqExecHist *hist = (SndxEqExecHist *)arg->m_hist;

	if (param->m_inputBus >= dsp->m_numBuses)
		return 0;
	int32_t **srcBus = &dsp->m_busPtrs[param->m_inputBus * dsp->m_numCh];
	if (srcBus[0] == NULL)
		return 0;

	uint8_t numCh = dsp->m_numCh;
	uint32_t numSamples = dsp->m_numSamples;
	int32_t gainIn = param->m_gainInQ10;
	int32_t prevIn = hist->m_prevGainIn;

	for (uint32_t ch = 0; ch < numCh; ++ch) {
		int32_t *buf = srcBus[ch];
		if (gainIn == prevIn) {
			if (gainIn == 1024) {
				for (uint32_t i = 0; i < numSamples; ++i)
					buf[i] = sndxFxSaturate19(buf[i]);
			} else {
				for (uint32_t i = 0; i < numSamples; ++i)
					buf[i] = sndxFxSaturate19((gainIn * sndxFxSaturate19(buf[i])) >> 10);
			}
		} else {
			int32_t cur = prevIn << 16;
			int32_t step = ((gainIn - prevIn) << 16) / (int32_t)numSamples;
			for (uint32_t i = 0; i < numSamples; ++i) {
				buf[i] = sndxFxSaturate19(((cur >> 16) * sndxFxSaturate19(buf[i])) >> 10);
				cur += step;
			}
		}
	}
	hist->m_prevGainIn = (int16_t)gainIn;

	for (uint32_t band = 0; band < param->m_numBands; ++band) {
		if ((param->m_changedMask & (1u << band)) != 0u) {
			for (uint32_t ch = 0; ch < numCh; ++ch)
				sndxSasZeroMem(hist->m_filterState + (band * numCh + ch) * 4u, 16u);
		}
		if ((param->m_activeMask & (1u << band)) != 0u) {
			const int16_t *coeffs = param->m_bandCoeffs + band * 5u;
			int32_t coeffB0 = coeffs[0];
			int32_t coeffB1 = coeffs[1];
			int32_t coeffB2 = coeffs[2];
			int32_t coeffA1 = coeffs[3];
			int32_t coeffA2 = coeffs[4];
			int32_t *stBase = hist->m_filterState + band * numCh * 4u;
			uint32_t blocks = numSamples >> 2;
			for (uint32_t ch = 0; ch < numCh; ++ch) {
				int32_t *buf = srcBus[ch];
				int32_t inPrev1 = stBase[0];
				int32_t inPrev2 = stBase[1];
				int32_t outPrev1 = stBase[2];
				int32_t outPrev2 = stBase[3];
				for (uint32_t i = 0; i < blocks; ++i) {
					int32_t samp0 = buf[0];
					int32_t samp1 = buf[1];
					int32_t out0 = sndxFxSaturate19((inPrev1 * coeffB1 + samp0 * coeffB0 + inPrev2 * coeffB2 + outPrev1 * coeffA1 + outPrev2 * coeffA2) / 1024);
					int32_t out1 = sndxFxSaturate19((samp0 * coeffB1 + samp1 * coeffB0 + inPrev1 * coeffB2 + out0 * coeffA1 + outPrev1 * coeffA2) / 1024);
					int32_t samp2 = buf[2];
					int32_t samp3 = buf[3];
					int32_t out2 = sndxFxSaturate19((samp1 * coeffB1 + samp2 * coeffB0 + samp0 * coeffB2 + out1 * coeffA1 + out0 * coeffA2) / 1024);
					int32_t out3 = sndxFxSaturate19((samp2 * coeffB1 + samp3 * coeffB0 + samp1 * coeffB2 + out2 * coeffA1 + out1 * coeffA2) / 1024);
					buf[0] = out0;
					buf[1] = out1;
					buf[2] = out2;
					buf[3] = out3;
					buf += 4;
					inPrev1 = samp3;
					inPrev2 = samp2;
					outPrev1 = out3;
					outPrev2 = out2;
				}
				stBase[0] = inPrev1;
				stBase[1] = inPrev2;
				stBase[2] = outPrev1;
				stBase[3] = outPrev2;
				stBase += 4;
			}
		}
	}

	int32_t gainOut = param->m_gainOutQ10;
	int32_t prevOut = hist->m_prevGainOut;
	for (uint32_t ch = 0; ch < numCh; ++ch) {
		int32_t *buf = srcBus[ch];
		if (gainOut == prevOut) {
			if (gainOut != 1024) {
				for (uint32_t i = 0; i < numSamples; ++i)
					buf[i] = sndxFxSaturate19((gainOut * buf[i]) >> 10);
			}
		} else {
			int32_t cur = prevOut << 16;
			int32_t step = ((gainOut - prevOut) << 16) / (int32_t)numSamples;
			for (uint32_t i = 0; i < numSamples; ++i) {
				buf[i] = sndxFxSaturate19(((cur >> 16) * buf[i]) >> 10);
				cur += step;
			}
		}
	}
	hist->m_prevGainOut = (int16_t)gainOut;
	sndxFxMixSends(dsp, (const SndxFxExecParam *)param, (SndxFxSendHistory *)hist, srcBus);
	return 0;
}

typedef struct SndxDelayExecTap {
	uint32_t m_delaySamples;
	int16_t m_gainQ12;
	uint16_t m_tapAlign;
} SndxDelayExecTap;

typedef struct SndxDelayExecParam {
	uint8_t m_inputBus;
	uint8_t m_busAlign;
	uint16_t m_sendMask;
	const uint8_t *m_sendBus;
	const uint16_t *m_sendGain;
	uint32_t m_paramMeta;
	uint16_t m_dryGain;
	uint16_t m_wetGain;
	uint16_t m_masterGain;
	uint16_t m_feedbackGain;
	uint8_t m_downshift;
	uint8_t m_numTaps;
	uint8_t m_tapAlign[2];
	const SndxDelayExecTap *m_taps;
} SndxDelayExecParam;

typedef struct SndxDelayExecHist {
	uint8_t m_initialized;
	uint8_t m_initAlign[3];
	uint16_t *m_prevGain;
	uint32_t m_histMeta;
	uint32_t m_writePos;
	uint32_t m_bufLen;
	int16_t *m_ringBuf;
	int16_t *m_interpHist;
} SndxDelayExecHist;

/* 0x810af0f6 */
int sndxDelayProcess(void *dspObj, void *execArg)
{
	SndxFxDspCommon *dsp = (SndxFxDspCommon *)dspObj;
	SndxFxExecArg *arg = (SndxFxExecArg *)execArg;
	const SndxDelayExecParam *param = (const SndxDelayExecParam *)arg->m_param;
	SndxDelayExecHist *hist = (SndxDelayExecHist *)arg->m_hist;

	if (param->m_inputBus >= dsp->m_numBuses)
		return 0;
	int32_t **srcBus = &dsp->m_busPtrs[param->m_inputBus * dsp->m_numCh];
	if (srcBus[0] == NULL)
		return 0;

	uint32_t downLen = dsp->m_numSamples >> param->m_downshift;
	int16_t wetBuf[256];
	int16_t dryBuf[256];
	uint32_t nextWritePos = 0;

	for (uint32_t ch = 0; ch < dsp->m_numCh; ++ch) {
		int16_t *chRing = hist->m_ringBuf + ch * hist->m_bufLen;
		sndxSasZeroMem(wetBuf, downLen * 2u);
		const int32_t *src = srcBus[ch];
		if (param->m_downshift == 0u) {
			for (uint32_t i = 0; i < dsp->m_numSamples; ++i)
				dryBuf[i] = (int16_t)src[i];
		} else if (param->m_downshift == 1u) {
			uint32_t pairs = dsp->m_numSamples >> 1;
			for (uint32_t i = 0; i < pairs; ++i)
				dryBuf[i] = (int16_t)src[i * 2u];
		} else if (param->m_downshift == 2u) {
			uint32_t quads = dsp->m_numSamples >> 2;
			for (uint32_t i = 0; i < quads; ++i)
				dryBuf[i] = (int16_t)src[i * 4u];
		}

		uint32_t ringLen = hist->m_bufLen;
		uint32_t writePos = hist->m_writePos;
		for (uint32_t tap = 0; tap < param->m_numTaps; ++tap) {
			int32_t tapGain = param->m_taps[tap].m_gainQ12;
			uint32_t tapDelay = param->m_taps[tap].m_delaySamples;
			if (tapGain == 0 || tapDelay < downLen)
				continue;
			uint32_t readPos = (writePos + ringLen - tapDelay) % ringLen;
			uint32_t done = 0;
			while (done < downLen) {
				uint32_t chunk = ringLen - readPos;
				if (chunk > downLen - done)
					chunk = downLen - done;
				for (uint32_t i = 0; i < chunk; ++i)
					wetBuf[done + i] = (int16_t)sndxFxSaturate16(
						wetBuf[done + i] + (tapGain * chRing[readPos + i]) / 4096);
				readPos += chunk;
				if (readPos >= ringLen)
					readPos = 0;
				done += chunk;
			}
		}

		int32_t fbGain = (param->m_masterGain * param->m_feedbackGain) >> 12;
		uint32_t done = 0;
		while (done < downLen) {
			uint32_t chunk = ringLen - writePos;
			if (chunk > downLen - done)
				chunk = downLen - done;
			for (uint32_t i = 0; i < chunk; ++i)
				chRing[writePos + i] = (int16_t)sndxFxSaturate16(
					dryBuf[done + i] + (fbGain * wetBuf[done + i]) / 4096);
			writePos += chunk;
			if (writePos >= ringLen)
				writePos = 0;
			done += chunk;
		}
		nextWritePos = writePos;
		sndxChorusInterpMix(dsp, (const SndxFxExecParam *)param,
				    hist->m_interpHist + ch * 3u, wetBuf, srcBus[ch]);
	}
	hist->m_writePos = nextWritePos;
	sndxFxMixSends(dsp, (const SndxFxExecParam *)param, (SndxFxSendHistory *)hist, srcBus);
	return 0;
}

typedef struct SndxMatrixExecParam {
	uint8_t m_inputBus;
	uint8_t m_busAlign;
	uint16_t m_sendMask;
	const uint8_t *m_sendBus;
	const uint16_t *m_sendGain;
	uint32_t m_paramMeta;
	const int16_t *m_gains;
} SndxMatrixExecParam;

typedef struct SndxMatrixExecHist {
	uint8_t m_initialized;
	uint8_t m_initAlign[3];
	uint16_t *m_prevGain;
	uint32_t m_histMeta;
	int16_t *m_prevMatrixGains;
} SndxMatrixExecHist;

/* 0x810b204c */
int sndxMatrixProcess(void *dspObj, void *execArg)
{
	SndxFxDspCommon *dsp = (SndxFxDspCommon *)dspObj;
	SndxFxExecArg *arg = (SndxFxExecArg *)execArg;
	const SndxMatrixExecParam *param = (const SndxMatrixExecParam *)arg->m_param;
	SndxMatrixExecHist *hist = (SndxMatrixExecHist *)arg->m_hist;

	if (param->m_inputBus >= dsp->m_numBuses)
		return 0;
	int32_t **srcBus = &dsp->m_busPtrs[param->m_inputBus * dsp->m_numCh];
	if (srcBus[0] == NULL)
		return 0;

	uint8_t numCh = dsp->m_numCh;
	uint32_t numSamples = dsp->m_numSamples;
	int32_t tempBuf[8][256];
	for (uint32_t ch = 0; ch < numCh; ++ch)
		sndxSasCopyMem(tempBuf[ch], srcBus[ch], numSamples * 4u);

	uint32_t idx = 0;
	for (uint32_t outCh = 0; outCh < numCh; ++outCh) {
		int32_t *dst = srcBus[outCh];
		for (uint32_t inCh = 0; inCh < numCh; ++inCh) {
			int16_t targetGain = param->m_gains[idx];
			int16_t prevGain = hist->m_prevMatrixGains[idx];
			const int32_t *src = tempBuf[inCh];
			if (inCh == 0u) {
				if (prevGain == targetGain) {
					if (targetGain == 0) {
						for (uint32_t i = 0; i < numSamples; ++i)
							dst[i] = 0;
					} else if (targetGain == 4096) {
						if (dst != src) {
							for (uint32_t i = 0; i < numSamples; ++i)
								dst[i] = src[i];
						}
					} else {
						int64_t gain64 = targetGain;
						for (uint32_t i = 0; i < numSamples; ++i)
							dst[i] = (int32_t)((src[i] * gain64) >> 12);
					}
				} else {
					int32_t cur = prevGain << 16;
					int32_t step = ((targetGain << 16) - cur) / (int32_t)numSamples;
					for (uint32_t i = 0; i < numSamples; ++i) {
						dst[i] = (int32_t)(((int64_t)src[i] * (int64_t)(cur >> 16)) >> 12);
						cur += step;
					}
				}
			} else {
				if (prevGain == targetGain) {
					if (targetGain == 4096) {
						for (uint32_t i = 0; i < numSamples; ++i)
							dst[i] += src[i];
					} else if (targetGain != 0) {
						int64_t gain64 = targetGain;
						for (uint32_t i = 0; i < numSamples; ++i)
							dst[i] += (int32_t)((src[i] * gain64) >> 12);
					}
				} else {
					int32_t cur = prevGain << 16;
					int32_t step = ((targetGain << 16) - cur) / (int32_t)numSamples;
					for (uint32_t i = 0; i < numSamples; ++i) {
						dst[i] += (int32_t)(((int64_t)src[i] * (int64_t)(cur >> 16)) >> 12);
						cur += step;
					}
				}
			}
			hist->m_prevMatrixGains[idx] = targetGain;
			++idx;
		}
	}
	sndxFxMixSends(dsp, (const SndxFxExecParam *)param, (SndxFxSendHistory *)hist, srcBus);
	return 0;
}

typedef struct SndxLimiterDsp {
	uint32_t m_sampleRate;
	uint32_t m_numSamples;
	uint8_t m_numCh;
	uint8_t m_numBuses;
	uint8_t m_countAlign[2];
	int32_t **m_busPtrs;
	int16_t *m_outInterleaved;
} SndxLimiterDsp;

typedef struct SndxLimiterExecParam {
	uint8_t m_inputBus;
	uint8_t m_busAlign;
	uint16_t m_sendMask;
	const uint8_t *m_sendBus;
	const uint16_t *m_sendGain;
	uint32_t m_paramMeta;
	uint8_t m_enabled;
	uint8_t m_enableAlign[3];
	int64_t m_makeupQ14;
	int32_t m_attackCoeff;
	int32_t m_releaseCoeff;
	int32_t m_threshold;
	int32_t m_ratioQ14;
	int32_t m_outputGainQ14;
} SndxLimiterExecParam;

typedef struct SndxLimiterExecHist {
	uint8_t m_initialized;
	uint8_t m_initAlign[3];
	uint16_t *m_prevGain;
	uint32_t m_histMeta;
	int32_t m_envGainQ24;
} SndxLimiterExecHist;

/* 0x810b2af8 */
int sndxLimiterProcess(void *dspObj, void *execArg)
{
	SndxLimiterDsp *dsp = (SndxLimiterDsp *)dspObj;
	SndxFxExecArg *arg = (SndxFxExecArg *)execArg;
	const SndxLimiterExecParam *param = (const SndxLimiterExecParam *)arg->m_param;
	SndxLimiterExecHist *hist = (SndxLimiterExecHist *)arg->m_hist;

	if (param->m_inputBus >= dsp->m_numBuses)
		return 0;
	int32_t **srcBus = &dsp->m_busPtrs[param->m_inputBus * dsp->m_numCh];
	if (srcBus[0] == NULL)
		return 0;

	uint8_t numCh = dsp->m_numCh;
	uint32_t numSamples = dsp->m_numSamples;

	if (param->m_enabled != 0u) {
		uint32_t pos = 0;
		while (pos < numSamples) {
			uint32_t chunk = numSamples - pos;
			if (chunk > 32u)
				chunk = 32u;

			int32x4_t maxVec = vdupq_n_s32(0);
			int32x4_t minVec = vdupq_n_s32(0);
			for (uint32_t ch = 0; ch < numCh; ++ch) {
				const int32_t *buf = srcBus[ch] + pos;
				uint32_t vecChunks = chunk >> 4;
				for (uint32_t v = 0; v < vecChunks; ++v) {
					int32x4_t sampVec0 = vld1q_s32(buf);
					int32x4_t sampVec1 = vld1q_s32(buf + 4);
					int32x4_t sampVec2 = vld1q_s32(buf + 8);
					int32x4_t sampVec3 = vld1q_s32(buf + 12);
					maxVec = vmaxq_s32(vmaxq_s32(vmaxq_s32(vmaxq_s32(maxVec, sampVec0), sampVec1), sampVec2), sampVec3);
					minVec = vminq_s32(vminq_s32(vminq_s32(vminq_s32(minVec, sampVec0), sampVec1), sampVec2), sampVec3);
					buf += 16;
				}
			}
			int32x4_t absMax = vmaxq_s32(maxVec, vabsq_s32(minVec));
			int32_t peak0 = (vgetq_lane_s32(absMax, 0) < vgetq_lane_s32(absMax, 2))
						? vgetq_lane_s32(absMax, 2)
						: vgetq_lane_s32(absMax, 0);
			int32_t peak1 = (vgetq_lane_s32(absMax, 1) < vgetq_lane_s32(absMax, 3))
						? vgetq_lane_s32(absMax, 3)
						: vgetq_lane_s32(absMax, 1);
			int32_t peak = (peak0 < peak1) ? peak1 : peak0;

			int32_t envGain = hist->m_envGainQ24;
			int32_t targetGain = 0x1000000;
			int32_t thresh = param->m_threshold;
			if (thresh < peak) {
				int32_t over = thresh + (((peak - thresh) * param->m_ratioQ14) >> 14);
				targetGain = (int32_t)(((int64_t)over << 24) / peak);
			}
			int32_t coeff = (envGain <= targetGain) ? param->m_releaseCoeff : param->m_attackCoeff;

			if (targetGain != 0x1000000 || envGain != 0x1000000) {
				for (uint32_t ch = 0; ch < numCh; ++ch) {
					int32_t *buf = srcBus[ch] + pos;
					envGain = hist->m_envGainQ24;
					for (uint32_t i = 0; i < chunk; ++i) {
						int64_t diff = (int64_t)coeff * (int64_t)(targetGain - envGain);
						envGain += (int32_t)((diff + 0x3FFFFFFF) >> 30);
						int64_t scaled = ((int64_t)buf[i] * (int64_t)envGain) >> 24;
						buf[i] = (int32_t)((scaled * param->m_makeupQ14) >> 14);
					}
				}
			}
			hist->m_envGainQ24 = envGain;
			pos += chunk;
		}
	} else {
		hist->m_envGainQ24 = 0x1000000;
	}

	int32_t outGain = param->m_outputGainQ14;
	if (outGain != 0x4000) {
		for (uint32_t ch = 0; ch < numCh; ++ch) {
			int32_t *buf = srcBus[ch];
			for (uint32_t i = 0; i < numSamples; ++i)
				buf[i] = sndxFxSaturate16((int32_t)(((int64_t)outGain * buf[i]) >> 14));
		}
	}

	if (numCh == 2u) {
		const int32_t *left = srcBus[0];
		const int32_t *right = srcBus[1];
		int16_t *out = dsp->m_outInterleaved;
		for (uint32_t i = 0; i < numSamples; ++i) {
			out[0] = (int16_t)sndxFxSaturate16(left[i]);
			out[1] = (int16_t)sndxFxSaturate16(right[i]);
			out += 2;
		}
	} else {
		for (uint32_t ch = 0; ch < numCh; ++ch) {
			const int32_t *src = srcBus[ch];
			int16_t *out = dsp->m_outInterleaved + ch;
			for (uint32_t i = 0; i < numSamples; ++i) {
				*out = (int16_t)sndxFxSaturate16(src[i]);
				out += numCh;
			}
		}
	}
	return 0;
}
