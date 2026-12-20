#include "sndx_helpers.h"

#include <arm_neon.h>
#include <stddef.h>
#include <stdint.h>

extern int sndxSasLogError(int code, const char *fmt, ...);
extern void sndxSasZeroMem(void *dst, unsigned int size);
extern void sndxSasCopyMem(void *dst, const void *src, unsigned int size);
extern void *sndxSasArenaAllocAligned(void *ctx, unsigned int size,
				      unsigned int align, unsigned int zero);
extern void *sndxSasQueryAlloc(void *ctx, unsigned int size, unsigned int zero);
extern int sndxSasParseGetInt(void *query, const char *name, int defVal, int *out);
extern int sndxSasQueryRegister(void *ctx, const void *obj);
extern void sndxSasSetStage(void *stage, void *params);
extern int sndxSynthTermSub(void *sub, int *outMem, int *outSize);
extern float sndxCalcDbToLinear(float db, float minDb);
extern float sndxSasExpf(float x);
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
	uint32_t m_ctrlWord;
	const void *m_bsPtr;
	unsigned int m_bsUsed;
	uint32_t m_bsMeta;
	void *m_pcmPtr;
	uint32_t m_pcmMeta[2];
	unsigned int m_bsiSize;
	void *m_bsiPtr;
	unsigned int m_infoSize;
	uint8_t m_configBytes[4];
	uint32_t m_infoTail[5];
	int32_t m_lastErr;
	uint8_t m_channels;
	uint8_t m_created;
	int16_t m_pcmAvail;
	uint16_t m_resamplePhase;
	uint16_t m_ctrlAlign;
	uint8_t m_savedConfig[4];
	void *m_workBuf;
	int16_t *m_pcmCursor;
} SndxAt9DecoderCtrl;

typedef struct SndxAt9Context {
	unsigned int m_baseAddr;
	unsigned int m_totalSize;
	SndxAt9DecoderCtrl *m_ctrls;
	unsigned int m_numCh;
} SndxAt9Context;

extern int sceAudiodecInitLibrary(unsigned int codecType, const SndxAt9InitParam *param);
extern int sceAudiodecCreateDecoder(SndxAt9DecoderCtrl *ctrl, unsigned int codecType);
extern int sceAudiodecClearContext(SndxAt9DecoderCtrl *ctrl);
extern int sceAudiodecDecode(SndxAt9DecoderCtrl *ctrl);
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

static inline void sndxFxAcquireLock(volatile unsigned int *lockPtr)
{
	sndxBitLockU32((unsigned int *)lockPtr, 1u);
}

static inline void sndxFxReleaseLock(volatile unsigned int *lockPtr)
{
	unsigned int got;
	do {
		got = __ldrex((unsigned int *)lockPtr);
	} while (__strex(got & ~1u, (unsigned int *)lockPtr) != 0);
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
			float attackLog = sndxSasExpf(9.313226e-10f);
			float releaseLog = sndxSasExpf(9.313226e-10f);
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

			float attackLog = sndxSasExpf(9.313226e-10f) / attackSamples;
			float releaseLog = sndxSasExpf(9.313226e-10f) / releaseSamples;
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

void sndxChorusProcessCore(SndxFxDspCommon *dsp, const SndxFxExecParam *param,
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

static const uint32_t kSndxAt9ChannelMap[4] = { 1u, 2u, 2u, 2u };

static const int16_t kSndxHevagFilterTable[64] = {
	0, 0, 0, 0, 7680, 0, 0, 0,
	14720, -6656, 0, 0, 12544, -7040, 0, 0,
	15616, -7680, 0, 0, 3840, 0, 0, 0,
	7360, -3328, 0, 0, 6272, -3520, 0, 0,
	7808, -3840, 0, 0, 1920, 0, 0, 0,
	3680, -1664, 0, 0, 3136, -1760, 0, 0,
	3904, -1920, 0, 0, 4096, -7680, 0, 0,
	1920, -7680, 0, 0, 896, -7680, 0, 0
};

static const int16_t kSndxAdpcm4FilterTable[512] = {
	0, 0, 0, 0, 7680, 0, 0, 0,
	14720, -6656, 0, 0, 12544, -7040, 0, 0,
	15616, -7680, 0, 0, 14731, -7059, 0, 0,
	14507, -7366, 0, 0, 13920, -7522, 0, 0,
	13133, -7680, 0, 0, 12028, -7680, 0, 0,
	10764, -7680, 0, 0, 9359, -7680, 0, 0,
	7832, -7680, 0, 0, 6201, -7680, 0, 0,
	4488, -7680, 0, 0, 2717, -7680, 0, 0,
	910, -7680, 0, 0, -910, -7680, 0, 0,
	-2717, -7680, 0, 0, -4488, -7680, 0, 0,
	-6201, -7680, 0, 0, -7832, -7680, 0, 0,
	-9359, -7680, 0, 0, -10764, -7680, 0, 0,
	-12028, -7680, 0, 0, -13133, -7680, 0, 0,
	-13920, -7522, 0, 0, -14507, -7366, 0, 0,
	-14731, -7059, 0, 0, 5376, -9216, 3328, -3072,
	-6400, -7168, -3328, -2304, -10496, -7424, -3584, -1024,
	-167, -2722, -494, -541, -7430, -2221, -2298, 424,
	-8001, -3166, -2814, 289, 6018, -4750, 2649, -1298,
	3798, -6946, 3875, -1216, -8237, -2596, -2071, 227,
	9199, 1982, -1382, -2316, 13021, -3044, -3792, 1267,
	13112, -4487, -2250, 1665, -1668, -3744, -6456, 840,
	7819, -4328, 2111, -506, 9571, -1336, -757, 487,
	10032, -2562, 300, 199, -4745, -4122, -5486, -1493,
	-5896, 2378, -4787, -6947, -1193, -9117, -1237, -3114,
	2783, -7108, -1575, -1447, -7334, -2062, -2212, 446,
	6127, -2577, -315, -18, 9457, -1858, 102, 258,
	7876, -4483, 2126, -538, -7172, -1795, -2069, 482,
	-7358, -2102, -2233, 440, -9170, -3509, -2674, -391,
	-2638, -2647, -1929, -1637, 1873, 9183, 1860, -5746,
	9214, 1859, -1124, -2427, 13204, -3012, -4139, 1370,
	12437, -4792, -256, 622, -2653, -1144, -3182, -6878,
	9331, -1048, -828, 507, 1642, -620, -946, -4229,
	4246, -7585, -533, -2259, -8988, -3891, -2807, 44,
	-2562, -2735, -1730, -1899, 3182, -483, -714, -1421,
	7937, -3844, 2821, -1019, 10069, -2609, 314, 195,
	8400, -3297, 1551, -155, -8529, -2775, -2432, -336,
	9477, -1882, 108, 256, 75, -2241, -298, -6937,
	-9143, -4160, -2963, 5, -7270, -1958, -2156, 460,
	-2740, 3745, 5936, -1089, 8993, 1948, -683, -2704,
	13101, -2835, -3854, 1055, 9543, -1961, 130, 250,
	5272, -4270, 3124, -3157, -7696, -3383, -2907, -456,
	7309, 2523, 434, -2461, 10275, -2867, 391, 172,
	10940, -3721, 665, 97, 24, -310, -1262, 320,
	-8122, -2411, -2311, -271, -8511, -3067, -2337, 163,
	326, -3846, 419, -933, 8895, 2194, -541, -2880,
	12073, -1876, -2017, -601, 8729, -3423, 1674, -169,
	12950, -3847, -3007, 1946, 10038, -2570, 302, 198,
	9385, -2757, 1008, 41, -4720, -5006, -2852, -1161,
	7869, -4326, 2135, -501, 2450, -8597, 1299, -2780,
	10192, -2763, 360, 181, 11313, -4213, 833, 53,
	10154, -2716, 345, 185, 9638, -1417, -737, 482,
	3854, -4554, 2843, -3397, 6699, -5659, 2249, -1074,
	11082, -3908, 728, 80, -1026, -9810, -805, -3462,
	10396, -3746, 1367, -96, 10287, 988, -1915, -1437,
	7953, 3878, -764, -3263, 12689, -3375, -3354, 2079,
	6641, 3166, 231, -2089, -2348, -7354, -1944, -4122,
	9290, -4039, 1885, -246, 4633, -6403, 1748, -1619,
	11247, -4125, 802, 61, 9807, -2284, 219, 222,
	9736, -1536, -706, 473, 8440, -3436, 1562, -176,
	9307, -1021, -835, 509, 1698, -9025, 688, -3037,
	10214, -2791, 368, 179, 8390, 3248, -758, -2989,
	7201, 3316, 46, -2614, -88, -7809, -538, -4571,
	6193, -5189, 2760, -1245, 12325, -1290, -3284, 253,
	13064, -4075, -2824, 1877, 5333, 2999, 775, -1132
};

static const int16_t kSndxEnvSineTable[257] = {
	0, 201, 402, 603, 804, 1005, 1206, 1406,
	1607, 1808, 2009, 2209, 2410, 2610, 2811, 3011,
	3211, 3411, 3611, 3811, 4011, 4210, 4409, 4608,
	4807, 5006, 5205, 5403, 5601, 5799, 5997, 6195,
	6392, 6589, 6786, 6982, 7179, 7375, 7571, 7766,
	7961, 8156, 8351, 8545, 8739, 8932, 9126, 9319,
	9511, 9703, 9895, 10087, 10278, 10469, 10659, 10849,
	11038, 11227, 11416, 11604, 11792, 11980, 12166, 12353,
	12539, 12724, 12909, 13094, 13278, 13462, 13645, 13827,
	14009, 14191, 14372, 14552, 14732, 14911, 15090, 15268,
	15446, 15623, 15799, 15975, 16150, 16325, 16499, 16672,
	16845, 17017, 17189, 17360, 17530, 17699, 17868, 18036,
	18204, 18371, 18537, 18702, 18867, 19031, 19194, 19357,
	19519, 19680, 19840, 20000, 20159, 20317, 20474, 20631,
	20787, 20942, 21096, 21249, 21402, 21554, 21705, 21855,
	22004, 22153, 22301, 22448, 22594, 22739, 22883, 23027,
	23169, 23311, 23452, 23592, 23731, 23869, 24006, 24143,
	24278, 24413, 24546, 24679, 24811, 24942, 25072, 25201,
	25329, 25456, 25582, 25707, 25831, 25954, 26077, 26198,
	26318, 26437, 26556, 26673, 26789, 26905, 27019, 27132,
	27244, 27355, 27466, 27575, 27683, 27790, 27896, 28001,
	28105, 28208, 28309, 28410, 28510, 28608, 28706, 28802,
	28897, 28992, 29085, 29177, 29268, 29358, 29446, 29534,
	29621, 29706, 29790, 29873, 29955, 30036, 30116, 30195,
	30272, 30349, 30424, 30498, 30571, 30643, 30713, 30783,
	30851, 30918, 30984, 31049, 31113, 31175, 31236, 31297,
	31356, 31413, 31470, 31525, 31580, 31633, 31684, 31735,
	31785, 31833, 31880, 31926, 31970, 32014, 32056, 32097,
	32137, 32176, 32213, 32249, 32284, 32318, 32350, 32382,
	32412, 32441, 32468, 32495, 32520, 32544, 32567, 32588,
	32609, 32628, 32646, 32662, 32678, 32692, 32705, 32717,
	32727, 32736, 32744, 32751, 32757, 32761, 32764, 32766,
	32767
};

static const int16_t kSndxEnvCurve1Table[257] = {
	0, 1, 4, 11, 19, 30, 44, 60,
	78, 99, 123, 149, 177, 208, 241, 276,
	314, 355, 398, 443, 491, 541, 593, 648,
	705, 765, 826, 891, 957, 1026, 1097, 1171,
	1247, 1325, 1405, 1488, 1573, 1660, 1749, 1840,
	1934, 2030, 2128, 2228, 2330, 2435, 2541, 2650,
	2761, 2873, 2988, 3105, 3224, 3345, 3467, 3592,
	3718, 3847, 3977, 4110, 4244, 4380, 4517, 4657,
	4798, 4941, 5086, 5233, 5381, 5530, 5682, 5835,
	5990, 6146, 6304, 6463, 6624, 6786, 6949, 7115,
	7281, 7449, 7618, 7789, 7960, 8134, 8308, 8483,
	8660, 8838, 9017, 9197, 9378, 9561, 9744, 9928,
	10114, 10300, 10487, 10675, 10864, 11054, 11244, 11435,
	11627, 11820, 12014, 12208, 12403, 12598, 12794, 12990,
	13187, 13385, 13582, 13781, 13979, 14179, 14378, 14578,
	14778, 14978, 15178, 15379, 15580, 15780, 15981, 16182,
	16384, 16585, 16786, 16987, 17187, 17388, 17589, 17789,
	17989, 18189, 18389, 18588, 18788, 18986, 19185, 19382,
	19580, 19777, 19973, 20169, 20364, 20559, 20753, 20947,
	21140, 21332, 21523, 21713, 21903, 22092, 22280, 22467,
	22653, 22839, 23023, 23206, 23389, 23570, 23750, 23929,
	24107, 24284, 24459, 24633, 24807, 24978, 25149, 25318,
	25486, 25652, 25818, 25981, 26143, 26304, 26463, 26621,
	26777, 26932, 27085, 27237, 27386, 27534, 27681, 27826,
	27969, 28110, 28250, 28387, 28523, 28657, 28790, 28920,
	29049, 29175, 29300, 29422, 29543, 29662, 29779, 29894,
	30006, 30117, 30226, 30332, 30437, 30539, 30639, 30737,
	30833, 30927, 31018, 31107, 31194, 31279, 31362, 31442,
	31520, 31596, 31670, 31741, 31810, 31876, 31941, 32002,
	32062, 32119, 32174, 32226, 32276, 32324, 32369, 32412,
	32453, 32491, 32526, 32559, 32590, 32618, 32644, 32668,
	32689, 32707, 32723, 32737, 32748, 32756, 32763, 32766,
	32767
};

static const int16_t kSndxEnvCurve2Table[257] = {
	0, 32, 66, 99, 133, 167, 201, 236,
	271, 306, 342, 378, 414, 451, 488, 525,
	563, 601, 639, 678, 717, 756, 796, 836,
	877, 918, 959, 1000, 1042, 1085, 1127, 1170,
	1214, 1258, 1302, 1347, 1392, 1437, 1483, 1529,
	1576, 1623, 1671, 1719, 1767, 1816, 1865, 1915,
	1965, 2016, 2067, 2119, 2171, 2223, 2276, 2330,
	2384, 2438, 2493, 2548, 2604, 2661, 2718, 2775,
	2833, 2892, 2951, 3010, 3070, 3131, 3192, 3254,
	3316, 3379, 3442, 3506, 3571, 3636, 3702, 3768,
	3835, 3903, 3971, 4040, 4109, 4179, 4250, 4321,
	4393, 4466, 4539, 4613, 4687, 4763, 4839, 4915,
	4993, 5071, 5149, 5229, 5309, 5390, 5471, 5554,
	5637, 5721, 5805, 5890, 5977, 6063, 6151, 6240,
	6329, 6419, 6510, 6602, 6694, 6788, 6882, 6977,
	7073, 7170, 7267, 7366, 7465, 7566, 7667, 7769,
	7872, 7976, 8081, 8187, 8294, 8402, 8511, 8620,
	8731, 8843, 8956, 9070, 9184, 9300, 9417, 9535,
	9654, 9774, 9896, 10018, 10141, 10266, 10391, 10518,
	10646, 10775, 10905, 11037, 11170, 11303, 11438, 11575,
	11712, 11851, 11991, 12132, 12275, 12418, 12563, 12710,
	12858, 13007, 13157, 13309, 13462, 13617, 13772, 13930,
	14089, 14249, 14410, 14573, 14738, 14904, 15072, 15241,
	15411, 15583, 15757, 15932, 16109, 16288, 16468, 16650,
	16833, 17018, 17204, 17393, 17583, 17775, 17968, 18163,
	18360, 18559, 18760, 18962, 19166, 19372, 19580, 19790,
	20002, 20215, 20431, 20649, 20868, 21089, 21313, 21538,
	21766, 21995, 22227, 22461, 22697, 22935, 23175, 23417,
	23661, 23908, 24157, 24408, 24662, 24917, 25175, 25436,
	25698, 25964, 26231, 26501, 26773, 27048, 27325, 27605,
	27887, 28172, 28460, 28750, 29042, 29338, 29636, 29936,
	30240, 30546, 30855, 31166, 31481, 31798, 32118, 32441,
	32767
};

static const int16_t kSndxEnvCurve3Table[257] = {
	0, 491, 967, 1426, 1872, 2304, 2723, 3131,
	3526, 3912, 4287, 4652, 5008, 5356, 5695, 6027,
	6351, 6667, 6977, 7280, 7577, 7868, 8153, 8432,
	8706, 8975, 9239, 9498, 9752, 10002, 10248, 10489,
	10726, 10960, 11190, 11416, 11638, 11857, 12073, 12286,
	12495, 12702, 12905, 13106, 13304, 13499, 13691, 13881,
	14068, 14253, 14436, 14616, 14794, 14970, 15144, 15315,
	15485, 15652, 15818, 15982, 16143, 16303, 16462, 16618,
	16773, 16926, 17077, 17227, 17376, 17523, 17668, 17812,
	17954, 18095, 18235, 18373, 18510, 18645, 18780, 18913,
	19045, 19175, 19305, 19433, 19560, 19686, 19811, 19935,
	20057, 20179, 20300, 20419, 20538, 20656, 20772, 20888,
	21003, 21117, 21230, 21342, 21453, 21564, 21673, 21782,
	21890, 21997, 22103, 22208, 22313, 22417, 22520, 22623,
	22724, 22825, 22926, 23025, 23124, 23222, 23320, 23417,
	23513, 23608, 23703, 23797, 23891, 23984, 24077, 24168,
	24260, 24350, 24440, 24530, 24619, 24707, 24795, 24883,
	24969, 25056, 25141, 25227, 25311, 25396, 25479, 25563,
	25645, 25728, 25810, 25891, 25972, 26052, 26132, 26212,
	26291, 26369, 26448, 26525, 26603, 26680, 26756, 26832,
	26908, 26983, 27058, 27133, 27207, 27281, 27354, 27427,
	27500, 27572, 27644, 27715, 27787, 27857, 27928, 27998,
	28068, 28137, 28206, 28275, 28344, 28412, 28479, 28547,
	28614, 28681, 28747, 28814, 28880, 28945, 29010, 29075,
	29140, 29205, 29269, 29332, 29396, 29459, 29522, 29585,
	29647, 29710, 29771, 29833, 29894, 29956, 30016, 30077,
	30137, 30197, 30257, 30317, 30376, 30435, 30494, 30552,
	30611, 30669, 30727, 30784, 30842, 30899, 30956, 31013,
	31069, 31125, 31181, 31237, 31293, 31348, 31403, 31458,
	31513, 31568, 31622, 31676, 31730, 31784, 31837, 31891,
	31944, 31997, 32049, 32102, 32154, 32206, 32258, 32310,
	32362, 32413, 32464, 32515, 32566, 32617, 32667, 32717,
	32767
};

static const int16_t kSndxResampleKernel[2048] = {
	0, 16384, 0, 0, -16, 16384, 16, 0,
	-32, 16383, 32, 0, -47, 16383, 49, 0,
	-63, 16382, 65, 0, -78, 16380, 82, 0,
	-93, 16379, 99, 0, -108, 16377, 116, 0,
	-123, 16375, 133, 0, -138, 16373, 151, 0,
	-152, 16370, 168, 0, -166, 16367, 186, 0,
	-181, 16364, 204, 0, -195, 16360, 222, 0,
	-208, 16356, 240, 0, -222, 16352, 258, 0,
	-236, 16348, 277, 0, -249, 16343, 295, 0,
	-262, 16338, 314, 0, -275, 16333, 333, 0,
	-288, 16328, 353, 0, -301, 16322, 372, 0,
	-314, 16316, 391, 0, -326, 16309, 411, 0,
	-339, 16303, 431, -1, -351, 16296, 451, -1,
	-363, 16289, 471, -1, -375, 16281, 492, -1,
	-386, 16273, 512, -1, -398, 16265, 533, -1,
	-409, 16257, 554, -1, -421, 16249, 575, -1,
	-432, 16240, 596, -1, -443, 16231, 617, -1,
	-454, 16221, 639, -2, -464, 16212, 660, -2,
	-475, 16202, 682, -2, -485, 16191, 704, -2,
	-496, 16181, 727, -2, -506, 16170, 749, -2,
	-516, 16159, 771, -2, -526, 16148, 794, -3,
	-535, 16136, 817, -3, -545, 16124, 840, -3,
	-554, 16112, 863, -3, -564, 16100, 887, -4,
	-573, 16087, 910, -4, -582, 16074, 934, -4,
	-591, 16061, 958, -4, -599, 16047, 982, -5,
	-608, 16033, 1006, -5, -616, 16019, 1030, -5,
	-625, 16005, 1055, -5, -633, 15991, 1080, -6,
	-641, 15976, 1105, -6, -649, 15961, 1130, -6,
	-656, 15945, 1155, -7, -664, 15930, 1180, -7,
	-672, 15914, 1206, -8, -679, 15898, 1232, -8,
	-686, 15881, 1258, -8, -693, 15864, 1284, -9,
	-700, 15847, 1310, -9, -707, 15830, 1336, -10,
	-714, 15813, 1363, -10, -721, 15795, 1390, -11,
	-727, 15777, 1417, -11, -733, 15759, 1444, -12,
	-740, 15740, 1471, -12, -746, 15721, 1498, -13,
	-752, 15702, 1526, -13, -758, 15683, 1554, -14,
	-763, 15664, 1582, -15, -769, 15644, 1610, -15,
	-774, 15624, 1638, -16, -780, 15603, 1666, -16,
	-785, 15583, 1695, -17, -790, 15562, 1724, -18,
	-795, 15541, 1753, -19, -800, 15520, 1782, -19,
	-805, 15498, 1811, -20, -809, 15476, 1840, -21,
	-814, 15454, 1870, -22, -818, 15432, 1900, -22,
	-823, 15409, 1929, -23, -827, 15387, 1959, -24,
	-831, 15364, 1990, -25, -835, 15340, 2020, -26,
	-839, 15317, 2051, -27, -843, 15293, 2081, -27,
	-846, 15269, 2112, -28, -850, 15245, 2143, -29,
	-853, 15220, 2174, -30, -857, 15196, 2206, -31,
	-860, 15171, 2237, -32, -863, 15146, 2269, -33,
	-866, 15120, 2301, -34, -869, 15094, 2333, -35,
	-872, 15069, 2365, -37, -874, 15042, 2397, -38,
	-877, 15016, 2429, -39, -879, 14990, 2462, -40,
	-882, 14963, 2495, -41, -884, 14936, 2528, -42,
	-886, 14908, 2561, -44, -888, 14881, 2594, -45,
	-890, 14853, 2627, -46, -892, 14825, 2661, -47,
	-894, 14797, 2695, -49, -896, 14769, 2728, -50,
	-897, 14740, 2762, -51, -899, 14711, 2796, -53,
	-900, 14682, 2831, -54, -901, 14653, 2865, -56,
	-903, 14624, 2900, -57, -904, 14594, 2935, -59,
	-905, 14564, 2969, -60, -906, 14534, 3004, -62,
	-907, 14504, 3040, -63, -907, 14473, 3075, -65,
	-908, 14443, 3110, -66, -909, 14412, 3146, -68,
	-909, 14380, 3182, -70, -910, 14349, 3218, -71,
	-910, 14318, 3254, -73, -910, 14286, 3290, -75,
	-910, 14254, 3326, -77, -911, 14222, 3363, -78,
	-911, 14189, 3399, -80, -911, 14157, 3436, -82,
	-910, 14124, 3473, -84, -910, 14091, 3510, -86,
	-910, 14058, 3547, -88, -910, 14025, 3584, -90,
	-909, 13991, 3622, -92, -909, 13957, 3659, -94,
	-908, 13924, 3697, -96, -907, 13889, 3735, -98,
	-907, 13855, 3773, -100, -906, 13821, 3811, -102,
	-905, 13786, 3849, -104, -904, 13751, 3888, -106,
	-903, 13716, 3926, -108, -902, 13681, 3965, -110,
	-901, 13646, 4004, -113, -899, 13610, 4042, -115,
	-898, 13575, 4081, -117, -897, 13539, 4121, -119,
	-895, 13503, 4160, -122, -894, 13466, 4199, -124,
	-892, 13430, 4239, -126, -891, 13393, 4278, -129,
	-889, 13357, 4318, -131, -887, 13320, 4358, -134,
	-885, 13283, 4398, -136, -883, 13245, 4438, -139,
	-882, 13208, 4478, -141, -880, 13170, 4519, -144,
	-877, 13133, 4559, -146, -875, 13095, 4600, -149,
	-873, 13057, 4640, -152, -871, 13019, 4681, -154,
	-869, 12980, 4722, -157, -866, 12942, 4763, -160,
	-864, 12903, 4804, -163, -862, 12864, 4845, -165,
	-859, 12825, 4887, -168, -857, 12786, 4928, -171,
	-854, 12747, 4970, -174, -851, 12708, 5011, -177,
	-849, 12668, 5053, -180, -846, 12629, 5095, -183,
	-843, 12589, 5137, -185, -840, 12549, 5179, -188,
	-837, 12509, 5221, -191, -835, 12469, 5263, -194,
	-832, 12428, 5306, -198, -829, 12388, 5348, -201,
	-826, 12347, 5391, -204, -822, 12306, 5434, -207,
	-819, 12266, 5476, -210, -816, 12225, 5519, -213,
	-813, 12183, 5562, -216, -810, 12142, 5605, -220,
	-806, 12101, 5648, -223, -803, 12059, 5691, -226,
	-800, 12018, 5735, -230, -796, 11976, 5778, -233,
	-793, 11934, 5821, -236, -789, 11892, 5865, -240,
	-786, 11850, 5909, -243, -782, 11808, 5952, -246,
	-779, 11766, 5996, -250, -775, 11723, 6040, -253,
	-771, 11681, 6084, -257, -768, 11638, 6128, -260,
	-764, 11596, 6172, -264, -760, 11553, 6216, -267,
	-757, 11510, 6260, -271, -753, 11467, 6305, -275,
	-749, 11424, 6349, -278, -745, 11381, 6393, -282,
	-741, 11337, 6438, -286, -737, 11294, 6482, -289,
	-733, 11251, 6527, -293, -729, 11207, 6572, -297,
	-725, 11163, 6616, -301, -721, 11120, 6661, -304,
	-717, 11076, 6706, -308, -713, 11032, 6751, -312,
	-709, 10988, 6796, -316, -705, 10944, 6841, -320,
	-701, 10900, 6886, -324, -697, 10856, 6931, -327,
	-693, 10811, 6977, -331, -689, 10767, 7022, -335,
	-684, 10722, 7067, -339, -680, 10678, 7112, -343,
	-676, 10633, 7158, -347, -672, 10589, 7203, -351,
	-668, 10544, 7249, -355, -663, 10499, 7294, -359,
	-659, 10454, 7340, -363, -655, 10409, 7385, -367,
	-650, 10364, 7431, -372, -646, 10319, 7477, -376,
	-642, 10274, 7522, -380, -637, 10229, 7568, -384,
	-633, 10184, 7614, -388, -629, 10139, 7660, -392,
	-624, 10093, 7706, -396, -620, 10048, 7751, -401,
	-616, 10003, 7797, -405, -611, 9957, 7843, -409,
	-607, 9912, 7889, -413, -602, 9866, 7935, -418,
	-598, 9821, 7981, -422, -594, 9775, 8027, -426,
	-589, 9729, 8073, -430, -585, 9684, 8119, -435,
	-580, 9638, 8165, -439, -576, 9592, 8211, -443,
	-571, 9547, 8257, -448, -567, 9501, 8303, -452,
	-563, 9455, 8350, -456, -558, 9409, 8396, -461,
	-554, 9363, 8442, -465, -549, 9317, 8488, -469,
	-545, 9271, 8534, -474, -540, 9225, 8580, -478,
	-536, 9179, 8626, -483, -531, 9133, 8672, -487,
	-527, 9087, 8718, -491, -522, 9041, 8765, -496,
	-518, 8995, 8811, -500, -514, 8949, 8857, -505,
	-509, 8903, 8903, -509, -505, 8857, 8949, -514,
	-500, 8811, 8995, -518, -496, 8765, 9041, -522,
	-491, 8718, 9087, -527, -487, 8672, 9133, -531,
	-483, 8626, 9179, -536, -478, 8580, 9225, -540,
	-474, 8534, 9271, -545, -469, 8488, 9317, -549,
	-465, 8442, 9363, -554, -461, 8396, 9409, -558,
	-456, 8350, 9455, -563, -452, 8303, 9501, -567,
	-448, 8257, 9547, -571, -443, 8211, 9592, -576,
	-439, 8165, 9638, -580, -435, 8119, 9684, -585,
	-430, 8073, 9729, -589, -426, 8027, 9775, -594,
	-422, 7981, 9821, -598, -418, 7935, 9866, -602,
	-413, 7889, 9912, -607, -409, 7843, 9957, -611,
	-405, 7797, 10003, -616, -401, 7751, 10048, -620,
	-396, 7706, 10093, -624, -392, 7660, 10139, -629,
	-388, 7614, 10184, -633, -384, 7568, 10229, -637,
	-380, 7522, 10274, -642, -376, 7477, 10319, -646,
	-372, 7431, 10364, -650, -367, 7385, 10409, -655,
	-363, 7340, 10454, -659, -359, 7294, 10499, -663,
	-355, 7249, 10544, -668, -351, 7203, 10589, -672,
	-347, 7158, 10633, -676, -343, 7112, 10678, -680,
	-339, 7067, 10722, -684, -335, 7022, 10767, -689,
	-331, 6977, 10811, -693, -327, 6931, 10856, -697,
	-324, 6886, 10900, -701, -320, 6841, 10944, -705,
	-316, 6796, 10988, -709, -312, 6751, 11032, -713,
	-308, 6706, 11076, -717, -304, 6661, 11120, -721,
	-301, 6616, 11163, -725, -297, 6572, 11207, -729,
	-293, 6527, 11251, -733, -289, 6482, 11294, -737,
	-286, 6438, 11337, -741, -282, 6393, 11381, -745,
	-278, 6349, 11424, -749, -275, 6305, 11467, -753,
	-271, 6260, 11510, -757, -267, 6216, 11553, -760,
	-264, 6172, 11596, -764, -260, 6128, 11638, -768,
	-257, 6084, 11681, -771, -253, 6040, 11723, -775,
	-250, 5996, 11766, -779, -246, 5952, 11808, -782,
	-243, 5909, 11850, -786, -240, 5865, 11892, -789,
	-236, 5821, 11934, -793, -233, 5778, 11976, -796,
	-230, 5735, 12018, -800, -226, 5691, 12059, -803,
	-223, 5648, 12101, -806, -220, 5605, 12142, -810,
	-216, 5562, 12183, -813, -213, 5519, 12225, -816,
	-210, 5476, 12266, -819, -207, 5434, 12306, -822,
	-204, 5391, 12347, -826, -201, 5348, 12388, -829,
	-198, 5306, 12428, -832, -194, 5263, 12469, -835,
	-191, 5221, 12509, -837, -188, 5179, 12549, -840,
	-185, 5137, 12589, -843, -183, 5095, 12629, -846,
	-180, 5053, 12668, -849, -177, 5011, 12708, -851,
	-174, 4970, 12747, -854, -171, 4928, 12786, -857,
	-168, 4887, 12825, -859, -165, 4845, 12864, -862,
	-163, 4804, 12903, -864, -160, 4763, 12942, -866,
	-157, 4722, 12980, -869, -154, 4681, 13019, -871,
	-152, 4640, 13057, -873, -149, 4600, 13095, -875,
	-146, 4559, 13133, -877, -144, 4519, 13170, -880,
	-141, 4478, 13208, -882, -139, 4438, 13245, -883,
	-136, 4398, 13283, -885, -134, 4358, 13320, -887,
	-131, 4318, 13357, -889, -129, 4278, 13393, -891,
	-126, 4239, 13430, -892, -124, 4199, 13466, -894,
	-122, 4160, 13503, -895, -119, 4121, 13539, -897,
	-117, 4081, 13575, -898, -115, 4042, 13610, -899,
	-113, 4004, 13646, -901, -110, 3965, 13681, -902,
	-108, 3926, 13716, -903, -106, 3888, 13751, -904,
	-104, 3849, 13786, -905, -102, 3811, 13821, -906,
	-100, 3773, 13855, -907, -98, 3735, 13889, -907,
	-96, 3697, 13924, -908, -94, 3659, 13957, -909,
	-92, 3622, 13991, -909, -90, 3584, 14025, -910,
	-88, 3547, 14058, -910, -86, 3510, 14091, -910,
	-84, 3473, 14124, -910, -82, 3436, 14157, -911,
	-80, 3399, 14189, -911, -78, 3363, 14222, -911,
	-77, 3326, 14254, -910, -75, 3290, 14286, -910,
	-73, 3254, 14318, -910, -71, 3218, 14349, -910,
	-70, 3182, 14380, -909, -68, 3146, 14412, -909,
	-66, 3110, 14443, -908, -65, 3075, 14473, -907,
	-63, 3040, 14504, -907, -62, 3004, 14534, -906,
	-60, 2969, 14564, -905, -59, 2935, 14594, -904,
	-57, 2900, 14624, -903, -56, 2865, 14653, -901,
	-54, 2831, 14682, -900, -53, 2796, 14711, -899,
	-51, 2762, 14740, -897, -50, 2728, 14769, -896,
	-49, 2695, 14797, -894, -47, 2661, 14825, -892,
	-46, 2627, 14853, -890, -45, 2594, 14881, -888,
	-44, 2561, 14908, -886, -42, 2528, 14936, -884,
	-41, 2495, 14963, -882, -40, 2462, 14990, -879,
	-39, 2429, 15016, -877, -38, 2397, 15042, -874,
	-37, 2365, 15069, -872, -35, 2333, 15094, -869,
	-34, 2301, 15120, -866, -33, 2269, 15146, -863,
	-32, 2237, 15171, -860, -31, 2206, 15196, -857,
	-30, 2174, 15220, -853, -29, 2143, 15245, -850,
	-28, 2112, 15269, -846, -27, 2081, 15293, -843,
	-27, 2051, 15317, -839, -26, 2020, 15340, -835,
	-25, 1990, 15364, -831, -24, 1959, 15387, -827,
	-23, 1929, 15409, -823, -22, 1900, 15432, -818,
	-22, 1870, 15454, -814, -21, 1840, 15476, -809,
	-20, 1811, 15498, -805, -19, 1782, 15520, -800,
	-19, 1753, 15541, -795, -18, 1724, 15562, -790,
	-17, 1695, 15583, -785, -16, 1666, 15603, -780,
	-16, 1638, 15624, -774, -15, 1610, 15644, -769,
	-15, 1582, 15664, -763, -14, 1554, 15683, -758,
	-13, 1526, 15702, -752, -13, 1498, 15721, -746,
	-12, 1471, 15740, -740, -12, 1444, 15759, -733,
	-11, 1417, 15777, -727, -11, 1390, 15795, -721,
	-10, 1363, 15813, -714, -10, 1336, 15830, -707,
	-9, 1310, 15847, -700, -9, 1284, 15864, -693,
	-8, 1258, 15881, -686, -8, 1232, 15898, -679,
	-8, 1206, 15914, -672, -7, 1180, 15930, -664,
	-7, 1155, 15945, -656, -6, 1130, 15961, -649,
	-6, 1105, 15976, -641, -6, 1080, 15991, -633,
	-5, 1055, 16005, -625, -5, 1030, 16019, -616,
	-5, 1006, 16033, -608, -5, 982, 16047, -599,
	-4, 958, 16061, -591, -4, 934, 16074, -582,
	-4, 910, 16087, -573, -4, 887, 16100, -564,
	-3, 863, 16112, -554, -3, 840, 16124, -545,
	-3, 817, 16136, -535, -3, 794, 16148, -526,
	-2, 771, 16159, -516, -2, 749, 16170, -506,
	-2, 727, 16181, -496, -2, 704, 16191, -485,
	-2, 682, 16202, -475, -2, 660, 16212, -464,
	-2, 639, 16221, -454, -1, 617, 16231, -443,
	-1, 596, 16240, -432, -1, 575, 16249, -421,
	-1, 554, 16257, -409, -1, 533, 16265, -398,
	-1, 512, 16273, -386, -1, 492, 16281, -375,
	-1, 471, 16289, -363, -1, 451, 16296, -351,
	-1, 431, 16303, -339, 0, 411, 16309, -326,
	0, 391, 16316, -314, 0, 372, 16322, -301,
	0, 353, 16328, -288, 0, 333, 16333, -275,
	0, 314, 16338, -262, 0, 295, 16343, -249,
	0, 277, 16348, -236, 0, 258, 16352, -222,
	0, 240, 16356, -208, 0, 222, 16360, -195,
	0, 204, 16364, -181, 0, 186, 16367, -166,
	0, 168, 16370, -152, 0, 151, 16373, -138,
	0, 133, 16375, -123, 0, 116, 16377, -108,
	0, 99, 16379, -93, 0, 82, 16380, -78,
	0, 65, 16382, -63, 0, 49, 16383, -47,
	0, 32, 16383, -32, 0, 16, 16384, -16
};

/* ------------------------------------------------------------------------- */
/* Voice decoding, resampling, ATRAC9 batching, envelope, LFO & biquad       */
/* ------------------------------------------------------------------------- */

typedef struct SndxVoiceFrame {
	uint32_t m_sampleRate;
	uint32_t m_numSamples;
	uint32_t m_frameFlags;
	uint32_t m_rateWord;
	uint32_t m_pitchStepQ14;
} SndxVoiceFrame;

typedef struct SndxWaveSeg {
	int8_t m_nextSeg;
	uint8_t m_loopCount;
	uint16_t m_skipSamples;
	uint32_t m_numSamples;
	const uint8_t *m_data;
	uint32_t m_dataBytes;
} SndxWaveSeg;

typedef struct SndxWaveDesc {
	uint32_t m_headerWord;
	uint8_t m_waveFlags;
	uint8_t m_format;
	uint8_t m_chIndex;
	uint8_t m_numCh;
	uint8_t m_groupId;
	uint8_t m_outSlot;
	uint16_t m_waveAlign;
	uint32_t m_configWord;
	uint32_t m_pitchStepQ14;
	uint32_t m_waveTail[11];
	const SndxWaveSeg *m_segs;
} SndxWaveDesc;

typedef struct SndxVoiceBank {
	uint8_t m_bankTag;
	uint8_t m_numSegs;
	uint16_t m_bankAlign;
	uint32_t m_bankWords[6];
	int16_t **m_outBuffers;
	uint32_t m_bankTail[7];
	const SndxWaveDesc *m_waves;
	const SndxWaveSeg *m_segTable;
} SndxVoiceBank;

typedef struct SndxAt9Segment {
	uint8_t m_clearCtx;
	uint8_t m_deleteEnd;
	uint16_t m_segAlign;
	const uint8_t *m_srcPtr;
	uint32_t m_srcSize;
	uint32_t m_skipSamples;
	uint32_t m_playSamples;
} SndxAt9Segment;

typedef struct SndxAt9Job {
	uint8_t m_codecType;
	uint8_t m_decIdx;
	uint8_t m_reset;
	uint8_t m_deleteAfter;
	uint32_t m_configWord;
	SndxAt9Segment m_segs[8];
	uint32_t m_numSegs;
	int16_t *m_outCh[2];
	uint32_t m_outCount;
	uint32_t m_stepQ14;
	int32_t m_status;
	uint32_t m_bytesConsumed;
	uint32_t m_samplesDecoded;
	uint32_t m_samplesEmitted;
	uint32_t m_samplesRemain;
} SndxAt9Job;

typedef struct SndxVoiceState {
	uint16_t m_stateTag;
	uint16_t m_flags;
	uint16_t m_ctrlFlags;
	int16_t m_errorCode;
	int16_t m_carryPcm[28];
	uint8_t m_carryCount;
	uint8_t m_stateAlign;
	uint8_t m_segIdx;
	uint8_t m_loopIter;
	uint32_t m_segSamplePos;
	uint32_t m_segBytePos;
	uint32_t m_oscOrLfsr;
	int16_t m_histWord0;
	int16_t m_histWord1;
	int16_t m_histWord2;
	int16_t m_histWord3;
	uint64_t m_totalSamples;
	uint64_t m_totalBytes;
	uint32_t m_voiceExtra[4];
	uint16_t m_voiceTailAlign;
	uint16_t m_resamplePhase;
	int16_t m_resampleCarry[4];
	int32_t m_envLevel;
	uint8_t m_envStage;
	uint8_t m_lfoSegIdx;
	uint8_t m_lfoPrevVal;
	uint8_t m_lfoAlign;
	uint32_t m_lfoPos;
	uint16_t m_lfoLevel;
	uint16_t m_envGainQ14;
	uint32_t m_filterMask;
	int16_t *m_filterCoeffs;
	int16_t *m_filterHist;
} SndxVoiceState;

typedef struct SndxVoiceJobState {
	uint16_t m_stateTag;
	uint16_t m_flags;
	uint16_t m_ctrlFlags;
	int16_t m_errorCode;
	uint32_t m_jobWords[14];
	uint8_t m_jobAlign[2];
	uint8_t m_segIdx;
	uint8_t m_loopIter;
	uint32_t m_segSamplePos;
	uint32_t m_segBytePos;
	uint16_t m_at9Started;
	uint16_t m_at9Ended;
	SndxAt9Job *m_at9Job;
	uint32_t m_jobTail;
	uint64_t m_totalSamples;
	uint64_t m_totalBytes;
} SndxVoiceJobState;

typedef struct SndxVoiceParam {
	uint16_t m_paramFlags;
	uint16_t m_paramMode;
	uint32_t m_paramWords[4];
	int32_t m_envRate[4];
	int32_t m_sustainLevel;
	uint8_t m_envCurve[4];
	uint8_t m_paramAlign;
	uint8_t m_lfoStartIdx;
	uint8_t m_lfoCount;
	uint8_t m_lfoTail;
	uint32_t m_lfoWords[2];
	uint32_t m_filterMask;
	uint32_t m_paramExtra[3];
	const uint8_t *m_lfoCurves;
	const uint8_t *m_lfoTargets;
	const int32_t *m_lfoDurations;
	const uint8_t *m_filterMeta;
	const int16_t *m_filterSpecs;
} SndxVoiceParam;

static uint32_t sndxAt9Resample(int16_t *const outPair[2], int outOffset,
				const int16_t *src, int numCh,
				uint32_t outCount, uint32_t stepQ14,
				uint32_t phaseQ14)
{
	int16_t *outL = (outPair[0] != NULL) ? (outPair[0] + outOffset) : NULL;
	int16_t *outR = (outPair[1] != NULL) ? (outPair[1] + outOffset) : NULL;
	uint32_t phase = phaseQ14;
	uint32_t i;

	if (stepQ14 == 0x4000u && phase == 0u) {
		const int16_t *inPtr = src + numCh;
		if (numCh == 1) {
			for (i = 0; i < outCount; ++i) {
				if (outL != NULL)
					outL[i] = inPtr[i];
			}
		} else if (numCh == 2) {
			for (i = 0; i < outCount; ++i) {
				if (outL != NULL)
					outL[i] = inPtr[0];
				if (outR != NULL)
					outR[i] = inPtr[1];
				inPtr += 2;
			}
		}
		return phase;
	}

	if (numCh == 1) {
		for (i = 0; i < outCount; ++i) {
			const int16_t *k = &kSndxResampleKernel[(phase >> 5) * 4];
			int32_t acc = k[0] * src[0] + k[1] * src[1] +
				      k[2] * src[2] + k[3] * src[3];
			phase += stepQ14;
			src += (phase >> 14);
			phase &= 0x3FFFu;
			if (outL != NULL)
				outL[i] = (int16_t)sndxFxSaturate16(acc >> 14);
		}
	} else if (numCh == 2) {
		for (i = 0; i < outCount; ++i) {
			const int16_t *k = &kSndxResampleKernel[(phase >> 5) * 4];
			int32_t accL = k[0] * src[0] + k[1] * src[2] +
				       k[2] * src[4] + k[3] * src[6];
			int32_t accR = k[0] * src[1] + k[1] * src[3] +
				       k[2] * src[5] + k[3] * src[7];
			phase += stepQ14;
			src += (phase >> 14) * 2;
			phase &= 0x3FFFu;
			if (outL != NULL)
				outL[i] = (int16_t)sndxFxSaturate16(accL >> 14);
			if (outR != NULL)
				outR[i] = (int16_t)sndxFxSaturate16(accR >> 14);
		}
	}
	return phase;
}

int sndxAt9DecodeBatch(SndxAt9Context *ctx, SndxAt9Job *jobs, uint32_t numJobs)
{
	uint32_t j;
	int16_t savedSamples[64];

	for (j = 0; j < numJobs; ++j) {
		SndxAt9Job *job = &jobs[j];
		SndxAt9DecoderCtrl *ctrl = NULL;
		uint32_t outPos = 0;
		int32_t err = 0;
		int failed = 0;

		job->m_status = 0;
		job->m_bytesConsumed = 0;
		job->m_samplesDecoded = 0;
		job->m_samplesEmitted = 0;
		job->m_samplesRemain = 0;

		if (ctx->m_numCh < job->m_decIdx) {
			err = -6;
			job->m_status = err;
			failed = 1;
		} else {
			ctrl = &ctx->m_ctrls[job->m_decIdx];

			if (job->m_reset != 0) {
				ctrl->m_pcmCursor = (int16_t *)ctrl->m_workBuf;
				ctrl->m_pcmAvail = 0;
				ctrl->m_resamplePhase = 0;
				ctrl->m_lastErr = 0;
				ctrl->m_channels = 0;
				if (job->m_numSegs != 0) {
					uint32_t cfg = job->m_configWord;
					uint32_t k;
					ctrl->m_savedConfig[3] = (uint8_t)cfg;
					ctrl->m_savedConfig[0] = (uint8_t)(cfg >> 24);
					ctrl->m_savedConfig[1] = (uint8_t)(cfg >> 16);
					ctrl->m_savedConfig[2] = (uint8_t)(cfg >> 8);
					ctrl->m_channels = (uint8_t)kSndxAt9ChannelMap[(cfg >> 17) & 3u];
					if (ctrl->m_created != 0 && sceAudiodecDeleteDecoder(ctrl) >= 0)
						ctrl->m_created = 0;
					ctrl->m_configBytes[0] = ctrl->m_savedConfig[0];
					ctrl->m_configBytes[1] = ctrl->m_savedConfig[1];
					ctrl->m_configBytes[2] = ctrl->m_savedConfig[2];
					ctrl->m_configBytes[3] = ctrl->m_savedConfig[3];
					err = sceAudiodecCreateDecoder(ctrl, 0x1003u);
					if (err >= 0) {
						ctrl->m_created = 1;
						err = 0;
					}
					if (err < 0) {
						job->m_status = err;
						ctrl->m_lastErr = err;
						failed = 1;
					} else {
						for (k = 0; k < (uint32_t)ctrl->m_channels * 4u; ++k)
							((int16_t *)ctrl->m_workBuf)[k] = 0;
					}
				}
			}

			if (!failed) {
				err = ctrl->m_lastErr;
				if (err < 0) {
					job->m_status = err;
					ctrl->m_lastErr = err;
					failed = 1;
				}
			}
		}

		if (!failed) {
			uint32_t segIdx = 0;
			uint32_t segBytePos = 0;
			uint32_t segSamplePos = 0;
			uint32_t needClear = 1;
			SndxAt9Segment *seg = &job->m_segs[0];

			while (outPos < job->m_outCount) {
				uint32_t emitted = 0;
				if (ctrl->m_pcmAvail <= 0) {
					uint32_t carrySamples;
					uint32_t skipNow = 0;
					uint32_t playNow;
					uint32_t consumed = 0;
					uint32_t k;
					int16_t *workBase;

					if (segIdx >= job->m_numSegs)
						break;
					if (needClear != 0 && seg->m_clearCtx != 0) {
						err = sceAudiodecClearContext(ctrl);
						if (err < 0) {
							job->m_status = err;
							ctrl->m_lastErr = err;
							failed = 1;
							break;
						}
						needClear = 0;
					}
					carrySamples = (uint32_t)ctrl->m_channels * (uint32_t)(ctrl->m_pcmAvail + 4);
					workBase = (int16_t *)ctrl->m_workBuf;
					for (k = 0; k < carrySamples; ++k)
						savedSamples[k] = ctrl->m_pcmCursor[k];

					if (segSamplePos < seg->m_skipSamples) {
						uint32_t remSkip = seg->m_skipSamples - segSamplePos;
						skipNow = (remSkip < 256u) ? remSkip : 256u;
					}
					playNow = seg->m_playSamples;
					if (256u - skipNow < playNow)
						playNow = 256u - skipNow;

					ctrl->m_bsPtr = seg->m_srcPtr + segBytePos;
					ctrl->m_pcmPtr = workBase + (uint32_t)ctrl->m_channels * 4u;
					err = sceAudiodecDecode(ctrl);
					if (err < 0) {
						job->m_status = err;
						ctrl->m_lastErr = err;
						failed = 1;
						break;
					}
					consumed = ctrl->m_bsUsed;
					segBytePos += consumed;
					segSamplePos += skipNow + playNow;
					ctrl->m_pcmCursor = workBase + (int32_t)ctrl->m_channels *
							    ((int32_t)skipNow - (int32_t)ctrl->m_pcmAvail);
					ctrl->m_pcmAvail = (int16_t)(ctrl->m_pcmAvail + (int32_t)playNow);
					for (k = 0; k < carrySamples; ++k)
						ctrl->m_pcmCursor[k] = savedSamples[k];

					job->m_bytesConsumed += consumed;
					job->m_samplesDecoded += skipNow + playNow;
					if (seg->m_skipSamples + seg->m_playSamples <= segSamplePos) {
						job->m_bytesConsumed += seg->m_srcSize - segBytePos;
						if (seg->m_deleteEnd != 0 && ctrl->m_created != 0 &&
						    sceAudiodecDeleteDecoder(ctrl) >= 0) {
							ctrl->m_created = 0;
						}
						++segIdx;
						++seg;
						segBytePos = 0;
						segSamplePos = 0;
						needClear = 1;
					}
				}

				if (ctrl->m_pcmAvail > 0) {
					uint32_t step = job->m_stepQ14;
					uint32_t phase = ctrl->m_resamplePhase;
					uint32_t maxOut = 0xFFFFFFFFu;
					uint32_t count;
					uint32_t nextPhase;
					uint32_t advance;

					if (step != 0u) {
						maxOut = (((uint32_t)ctrl->m_pcmAvail << 14) - phase - 1u) / step + 1u;
					}
					count = job->m_outCount - outPos;
					if (count > maxOut)
						count = maxOut;
					nextPhase = phase + count * step;
					advance = nextPhase >> 14;
					ctrl->m_resamplePhase = (uint16_t)sndxAt9Resample(
						job->m_outCh, (int)outPos, ctrl->m_pcmCursor,
						ctrl->m_channels, count, step, phase);
					ctrl->m_pcmAvail = (int16_t)(ctrl->m_pcmAvail - (int32_t)advance);
					ctrl->m_pcmCursor += advance * ctrl->m_channels;
					job->m_samplesEmitted += count;
					emitted = count;
				}
				outPos += emitted;
			}
			if (!failed) {
				job->m_samplesRemain = (ctrl->m_pcmAvail >= 0) ? (uint32_t)ctrl->m_pcmAvail : 0u;
				job->m_status = 0;
			}
		}

		if (ctrl != NULL && outPos < job->m_outCount) {
			uint32_t rem = job->m_outCount - outPos;
			uint32_t numCh = (ctrl->m_channels < 2u) ? ctrl->m_channels : 2u;
			uint32_t k;
			if (numCh == 1u && job->m_outCh[0] != NULL) {
				for (k = 0; k < rem; ++k)
					job->m_outCh[0][outPos + k] = 0;
			} else if (numCh == 2u) {
				for (k = 0; k < rem; ++k) {
					if (job->m_outCh[0] != NULL)
						job->m_outCh[0][outPos + k] = 0;
					if (job->m_outCh[1] != NULL)
						job->m_outCh[1][outPos + k] = 0;
				}
			}
		}

		if (ctrl != NULL && job->m_deleteAfter != 0 && ctrl->m_created != 0 &&
		    sceAudiodecDeleteDecoder(ctrl) >= 0) {
			ctrl->m_created = 0;
		}
	}
	return 0;
}

uint32_t sndxAt9BuildJob(const SndxVoiceFrame *frame, const SndxVoiceBank *bank,
			 const SndxWaveDesc *wave, SndxVoiceJobState *voice,
			 SndxAt9Job *jobs, uint32_t numJobs)
{
	uint32_t i;
	uint32_t outCount = numJobs;

	for (i = 0; i < numJobs; ++i) {
		if (jobs[i].m_decIdx == wave->m_groupId) {
			voice->m_at9Job = &jobs[i];
			jobs[i].m_outCh[wave->m_chIndex] = bank->m_outBuffers[wave->m_outSlot];
			if ((voice->m_flags & 4u) == 0u)
				voice->m_at9Started = 1u;
			return outCount;
		}
	}

	{
		SndxAt9Job *job = &jobs[numJobs];
		const SndxWaveSeg *segBase = wave->m_segs;
		const SndxWaveSeg *seg = &segBase[voice->m_segIdx];
		uint32_t samplePos = voice->m_segSamplePos;
		uint32_t bytePos = voice->m_segBytePos;
		uint8_t loopIter = voice->m_loopIter;
		uint32_t segCount = 0;
		uint32_t step;

		voice->m_at9Job = job;
		job->m_codecType = wave->m_format;
		job->m_decIdx = wave->m_groupId;
		outCount = numJobs + 1u;
		job->m_reset = (voice->m_at9Started == 0u) ? 1u : 0u;
		job->m_deleteAfter = ((voice->m_ctrlFlags & 8u) != 0u) ? 1u : 0u;
		job->m_configWord = wave->m_configWord;
		job->m_outCh[0] = NULL;
		job->m_outCh[1] = NULL;
		job->m_outCh[wave->m_chIndex] = bank->m_outBuffers[wave->m_outSlot];
		job->m_outCount = frame->m_numSamples;
		job->m_stepQ14 = wave->m_pitchStepQ14;

		for (step = 0; step < 8u; ++step) {
			if (seg->m_dataBytes != bytePos) {
				SndxAt9Segment *dst = &job->m_segs[segCount++];
				uint32_t skip = (samplePos < seg->m_skipSamples)
						? (seg->m_skipSamples - samplePos) : 0u;
				uint32_t play = seg->m_numSamples;
				if (samplePos >= seg->m_skipSamples)
					play -= (samplePos - seg->m_skipSamples);
				dst->m_clearCtx = (bytePos == 0u && seg->m_skipSamples != 0u) ? 1u : 0u;
				dst->m_deleteEnd = (seg->m_nextSeg == -1 && seg->m_loopCount != 0u &&
						    (uint32_t)(loopIter + 1u) >= seg->m_loopCount) ? 1u : 0u;
				dst->m_srcPtr = seg->m_data + bytePos;
				dst->m_srcSize = seg->m_dataBytes - bytePos;
				dst->m_skipSamples = skip;
				dst->m_playSamples = play;
			}
			samplePos = 0u;
			bytePos = 0u;
			if (seg->m_loopCount != 0u) {
				if ((uint32_t)(++loopIter) >= seg->m_loopCount) {
					if (seg->m_nextSeg < 0 || seg->m_nextSeg >= (int)bank->m_numSegs)
						break;
					loopIter = 0u;
					seg = &segBase[(uint8_t)seg->m_nextSeg];
				}
			}
		}
		job->m_numSegs = segCount;
	}

	if ((voice->m_flags & 4u) == 0u)
		voice->m_at9Started = 1u;
	return outCount;
}

int16_t *sndxAt9FinishJob(const SndxVoiceFrame *frame, const SndxVoiceBank *bank,
			  const SndxWaveDesc *wave, SndxVoiceJobState *voice)
{
	SndxAt9Job *job = voice->m_at9Job;
	(void)frame;

	if (voice->m_at9Ended != 0u) {
		if (job->m_samplesDecoded == 0u)
			voice->m_flags = 0u;
		return job->m_outCh[wave->m_chIndex];
	}

	{
		const SndxWaveSeg *segBase = wave->m_segs;
		const SndxWaveSeg *seg = &segBase[voice->m_segIdx];
		uint32_t bytesRem = job->m_bytesConsumed;
		uint32_t samplesRem = job->m_samplesDecoded;
		uint32_t bytesDone = 0u;
		uint32_t samplesDone = 0u;

		voice->m_flags = (uint16_t)((voice->m_flags & 0xFFDDu) | 2u);

		while (samplesDone < samplesRem) {
			uint32_t segBytes = seg->m_dataBytes;
			uint32_t takeBytes = segBytes - voice->m_segBytePos;
			uint32_t segSamples = (uint32_t)seg->m_skipSamples + seg->m_numSamples;
			uint32_t takeSamples;

			if (takeBytes > bytesRem - bytesDone)
				takeBytes = bytesRem - bytesDone;
			voice->m_segBytePos += takeBytes;
			voice->m_totalBytes += takeBytes;

			takeSamples = segSamples - voice->m_segSamplePos;
			if (takeSamples > samplesRem - samplesDone)
				takeSamples = samplesRem - samplesDone;
			voice->m_segSamplePos += takeSamples;
			voice->m_totalSamples += takeSamples;

			if (voice->m_segSamplePos >= segSamples) {
				uint32_t tailBytes = segBytes - voice->m_segBytePos;
				uint8_t nextIter = voice->m_loopIter;
				voice->m_totalBytes += tailBytes;
				takeBytes += tailBytes;
				if ((uint32_t)nextIter + 1u < seg->m_loopCount)
					++nextIter;
				else
					nextIter = seg->m_loopCount;
				voice->m_loopIter = nextIter;

				if (seg->m_loopCount != 0u && nextIter >= seg->m_loopCount) {
					if (seg->m_nextSeg == -2) {
						voice->m_flags = (uint16_t)((voice->m_flags & 0xFFDFu) | 0x22u);
						return job->m_outCh[wave->m_chIndex];
					}
					if (seg->m_nextSeg == -1) {
						voice->m_at9Ended = 1u;
						return job->m_outCh[wave->m_chIndex];
					}
					if (seg->m_nextSeg < 0 || seg->m_nextSeg >= (int)bank->m_numSegs) {
						voice->m_flags = (uint16_t)((voice->m_flags & 0xFFBDu) | 0x40u);
						voice->m_errorCode = -5;
						return job->m_outCh[wave->m_chIndex];
					}
					voice->m_segIdx = (uint8_t)seg->m_nextSeg;
					voice->m_loopIter = 0u;
					voice->m_segSamplePos = 0u;
					voice->m_segBytePos = 0u;
					seg = &segBase[(uint8_t)seg->m_nextSeg];
				} else {
					voice->m_segSamplePos = 0u;
					voice->m_segBytePos = 0u;
				}
			}
			samplesDone += takeSamples;
			bytesDone += takeBytes;
		}
	}
	return job->m_outCh[wave->m_chIndex];
}

int32_t sndxVoiceEnvelopeProcess(const SndxVoiceFrame *frame, const SndxVoiceParam *param,
				 SndxVoiceState *voice, int16_t *samples)
{
	int32_t rem = (int32_t)frame->m_numSamples;
	int32_t level = voice->m_envLevel;
	int aborted = 0;

	if ((param->m_paramFlags & 4u) != 0u && voice->m_envStage < 4u)
		voice->m_envStage = 4u;

	while (rem > 0 && !aborted) {
		int32_t rate;
		int32_t target;
		uint8_t curve;
		uint8_t nextStage;

		switch (voice->m_envStage) {
		case 0:
			curve = param->m_envCurve[0];
			rate = param->m_envRate[0];
			target = 0x40000000;
			nextStage = 1u;
			if (curve != 1u && curve != 2u && curve != 4u && curve != 5u) {
				voice->m_errorCode = -4;
				aborted = 1;
				continue;
			}
			break;
		case 1:
			curve = param->m_envCurve[1];
			rate = param->m_envRate[1];
			target = param->m_sustainLevel;
			nextStage = 2u;
			if (curve != 0u && curve != 3u && curve != 5u) {
				voice->m_errorCode = -4;
				aborted = 1;
				continue;
			}
			break;
		case 2:
			curve = param->m_envCurve[2];
			rate = param->m_envRate[2];
			if (curve != 0u && curve != 3u) {
				target = 0x40000000;
				nextStage = 3u;
			} else {
				target = 0;
				nextStage = 5u;
			}
			break;
		case 3:
			rate = 0;
			curve = 5u;
			target = 0x40000000;
			nextStage = 3u;
			break;
		case 4:
			curve = param->m_envCurve[3];
			rate = param->m_envRate[3];
			target = 0;
			nextStage = 5u;
			if (curve != 0u && curve != 3u && curve != 5u) {
				voice->m_errorCode = -4;
				aborted = 1;
				continue;
			}
			break;
		default:
			aborted = 1;
			continue;
		}

		if (rate == 0 || curve == 5u) {
			if (level == 0x40000000) {
				rem = 0;
			} else {
				int32_t gain = target >> 16;
				level = target;
				while (rem > 0) {
					*samples = (int16_t)((gain * *samples) >> 14);
					++samples;
					--rem;
				}
			}
			continue;
		}

		switch (curve) {
		case 0:
			while (rem > 0) {
				level -= rate;
				if (level <= target) {
					level = target;
					break;
				}
				*samples = (int16_t)(((level >> 16) * *samples) >> 14);
				++samples;
				--rem;
			}
			break;
		case 1:
			while (rem > 0) {
				level += rate;
				if (level >= target) {
					level = target;
					break;
				}
				*samples = (int16_t)(((level >> 16) * *samples) >> 14);
				++samples;
				--rem;
			}
			break;
		case 2:
			while (rem > 0) {
				uint32_t shift = (uint32_t)((0x30000000 - level) >> 31) & 2u;
				level += rate >> shift;
				if (level >= target) {
					if (level > 0x40000000)
						level = 0x40000000;
					break;
				}
				*samples = (int16_t)(((level >> 16) * *samples) >> 14);
				++samples;
				--rem;
			}
			break;
		case 3:
			while (rem > 0) {
				uint32_t mult = (uint32_t)(-rate);
				level = (int32_t)(((uint64_t)(uint32_t)level * mult) >> 32);
				if (level <= target) {
					level = target;
					break;
				}
				*samples = (int16_t)(((level >> 16) * *samples) >> 14);
				++samples;
				--rem;
			}
			break;
		case 4:
			while (rem > 0) {
				int64_t step = (int64_t)(0x40000000 - level) * (int64_t)rate;
				level += (int32_t)((uint64_t)step >> 32) + 0x4000;
				if (level <= target) {
					if (level > target)
						level = target;
					break;
				}
				*samples = (int16_t)(((level >> 16) * *samples) >> 14);
				++samples;
				--rem;
			}
			break;
		default:
			voice->m_errorCode = -5;
			aborted = 1;
			break;
		}

		if (aborted)
			break;

		if (rem > 0) {
			if (nextStage == 5u) {
				aborted = 1;
				break;
			}
			voice->m_envStage = nextStage;
		}
	}

	if (!aborted) {
		voice->m_envLevel = level;
		voice->m_envGainQ14 = (uint16_t)(level >> 16);
		return level;
	}

	while (rem > 0) {
		*samples++ = 0;
		--rem;
	}
	voice->m_envLevel = 0;
	voice->m_envGainQ14 = 0u;
	voice->m_flags = 0u;
	return 0;
}

SndxVoiceState *sndxVoiceLfoProcess(const SndxVoiceFrame *frame, const SndxVoiceParam *param,
				    SndxVoiceState *voice, int16_t *samples)
{
	uint16_t curGain = voice->m_lfoLevel;
	uint8_t releaseMode = 0u;
	uint32_t endIdx = param->m_lfoStartIdx;
	uint32_t pos = voice->m_lfoPos;
	uint32_t done = 0u;
	uint32_t total = frame->m_numSamples;

	if ((param->m_paramFlags & 4u) != 0u) {
		pos = 0u;
		voice->m_lfoPos = 0u;
		voice->m_lfoPrevVal = (uint8_t)(curGain >> 7);
		voice->m_lfoSegIdx = param->m_lfoStartIdx;
	}
	if ((voice->m_flags & 8u) != 0u) {
		releaseMode = 1u;
		endIdx += param->m_lfoCount;
	}

	while (done < total) {
		uint32_t idx = voice->m_lfoSegIdx;
		int32_t dur;
		int32_t targetGain;

		if (idx >= endIdx)
			break;

		dur = param->m_lfoDurations[idx];
		targetGain = (int32_t)param->m_lfoTargets[idx] << 7;
		if (dur > (int32_t)pos) {
			uint32_t count = (uint32_t)dur - pos;
			int32_t startGain = (int32_t)voice->m_lfoPrevVal << 7;
			int32_t delta = targetGain - startGain;
			uint8_t curve = param->m_lfoCurves[idx];
			uint32_t i;

			if (count > total - done)
				count = total - done;

			if (curve == 4u) {
				int32_t phaseStep = 0x40000000 / dur;
				int32_t phase = phaseStep * (int32_t)pos;
				if (delta < 0) {
					int32_t invPhase = 0x40000000 - phase;
					for (i = 0; i < count; ++i) {
						int32_t frac = (invPhase >> 8) & 0x3FFF;
						uint32_t ti = (uint32_t)invPhase >> 22;
						int32_t lut = frac * kSndxEnvSineTable[ti + 1] +
							      (0x4000 - frac) * kSndxEnvSineTable[ti];
						invPhase -= phaseStep;
						curGain = (uint16_t)(targetGain - ((delta * (lut >> 15)) >> 14));
						samples[i] = (int16_t)(((int32_t)curGain * samples[i]) >> 14);
					}
				} else {
					for (i = 0; i < count; ++i) {
						int32_t frac = (phase >> 8) & 0x3FFF;
						uint32_t ti = (uint32_t)phase >> 22;
						int32_t lut = frac * kSndxEnvSineTable[ti + 1] +
							      (0x4000 - frac) * kSndxEnvSineTable[ti];
						phase += phaseStep;
						curGain = (uint16_t)(startGain + ((delta * (lut >> 15)) >> 14));
						samples[i] = (int16_t)(((int32_t)curGain * samples[i]) >> 14);
					}
				}
			} else if (curve >= 1u && curve <= 3u) {
				const int16_t *tbl = (curve == 1u) ? kSndxEnvCurve2Table :
						     (curve == 2u) ? kSndxEnvCurve3Table :
								     kSndxEnvCurve1Table;
				int32_t phaseStep = 0x40000000 / dur;
				int32_t phase = phaseStep * (int32_t)pos;
				for (i = 0; i < count; ++i) {
					int32_t frac = (phase >> 8) & 0x3FFF;
					uint32_t ti = (uint32_t)phase >> 22;
					int32_t lut = frac * tbl[ti + 1] + (0x4000 - frac) * tbl[ti];
					phase += phaseStep;
					curGain = (uint16_t)(startGain + ((delta * (lut >> 15)) >> 14));
					samples[i] = (int16_t)(((int32_t)curGain * samples[i]) >> 14);
				}
			} else {
				int32_t slope = (delta << 16) / dur;
				int32_t acc = (startGain << 16) + slope * (int32_t)pos;
				for (i = 0; i < count; ++i) {
					curGain = (uint16_t)(acc >> 16);
					acc += slope;
					samples[i] = (int16_t)(((int32_t)curGain * samples[i]) >> 14);
				}
			}
			samples += count;
			done += count;
			pos += count;
			voice->m_lfoPos = pos;
		} else {
			curGain = (uint16_t)targetGain;
			pos = 0u;
			voice->m_lfoPos = 0u;
			voice->m_lfoPrevVal = param->m_lfoTargets[idx];
			voice->m_lfoSegIdx = (uint8_t)(idx + 1u);
		}
	}

	if (done < total) {
		if (releaseMode != 0u) {
			curGain = 0u;
			voice->m_flags = 0u;
			while (done < total) {
				*samples++ = 0;
				++done;
			}
		} else if (curGain == 0u) {
			voice->m_flags = 0u;
			while (done < total) {
				*samples++ = 0;
				++done;
			}
		} else if (curGain != 0x4000u) {
			while (done < total) {
				*samples = (int16_t)(((int32_t)curGain * *samples) >> 14);
				++samples;
				++done;
			}
		}
	}

	voice->m_lfoLevel = curGain;
	voice->m_envGainQ14 = curGain;
	return voice;
}

static int16_t sndxClampToInt16(float val)
{
	if (val < -32768.0f)
		val = -32768.0f;
	else if (val > 32767.0f)
		val = 32767.0f;
	return (int16_t)(int32_t)val;
}

int32_t sndxVoiceCalcBiquadCoeffs(int filterType, uint32_t sampleRate,
				  const int16_t *spec, int16_t *outCoeffs)
{
	float normFreq;
	float qRaw;
	float qVal;
	float gainLin;
	float omega;
	float sinW;
	float cosW;
	float alpha;
	float beta;
	float coefB0;
	float coefB1;
	float coefB2;
	float coefA0;
	float coefA1;
	float coefA2;
	float invA0;

	if (filterType == 11) {
		outCoeffs[0] = spec[0];
		outCoeffs[1] = spec[1];
		outCoeffs[2] = spec[2];
		outCoeffs[3] = spec[3];
		outCoeffs[4] = spec[4];
		return spec[4];
	}

	normFreq = (float)spec[0] / (float)sampleRate;
	if (normFreq < 0.005f)
		normFreq = 0.005f;
	else if (normFreq > 0.4995f)
		normFreq = 0.4995f;

	qRaw = 1.0f - (float)spec[1] * 0.000061035156f;
	if (qRaw < 0.0001f)
		qRaw = 0.0001f;
	qVal = 0.5f / sndxSasSqrtf(qRaw);

	gainLin = (float)spec[2] * 0.00024414062f;
	if (gainLin < 0.0001f)
		gainLin = 0.0001f;

	omega = normFreq * 6.2831855f;
	sinW = sndxSasSinf(omega);
	cosW = sndxSasCosf(omega);
	alpha = sinW / (qVal * 2.0f);

	if (filterType == 6 || filterType == 7 || filterType == 8)
		beta = sndxSasSqrtf(gainLin) / qVal;
	else
		beta = 0.0f;

	switch (filterType) {
	case 1: {
		float oneMinusC = 1.0f - cosW;
		coefB0 = oneMinusC * 0.5f;
		coefB1 = oneMinusC;
		coefB2 = oneMinusC * 0.5f;
		coefA0 = 1.0f + alpha;
		coefA1 = cosW * -2.0f;
		coefA2 = 1.0f - alpha;
		break;
	}
	case 2: {
		float onePlusC = 1.0f + cosW;
		coefB0 = onePlusC * 0.5f;
		coefB1 = -onePlusC;
		coefB2 = onePlusC * 0.5f;
		coefA0 = 1.0f + alpha;
		coefA1 = cosW * -2.0f;
		coefA2 = 1.0f - alpha;
		break;
	}
	case 3:
		coefB0 = 1.0f;
		coefB1 = cosW * -2.0f;
		coefB2 = 1.0f;
		coefA0 = 1.0f + alpha;
		coefA1 = cosW * -2.0f;
		coefA2 = 1.0f - alpha;
		break;
	case 4:
		coefB0 = sinW * 0.5f;
		coefB1 = 0.0f;
		coefB2 = sinW * -0.5f;
		coefA0 = 1.0f + alpha;
		coefA1 = cosW * -2.0f;
		coefA2 = 1.0f - alpha;
		break;
	case 5:
		coefB0 = alpha;
		coefB1 = 0.0f;
		coefB2 = -alpha;
		coefA0 = 1.0f + alpha;
		coefA1 = cosW * -2.0f;
		coefA2 = 1.0f - alpha;
		break;
	case 6: {
		float tMinus = (gainLin - 1.0f) * cosW;
		float tPlus = (gainLin + 1.0f) * cosW;
		float bs = beta * sinW;
		coefB0 = gainLin * ((gainLin + 1.0f) - tMinus + bs);
		coefB1 = (gainLin * 2.0f) * ((gainLin - 1.0f) - tPlus);
		coefB2 = gainLin * ((gainLin + 1.0f) - tMinus - bs);
		coefA0 = (gainLin + 1.0f) + tMinus + bs;
		coefA1 = ((gainLin - 1.0f) + tPlus) * -2.0f;
		coefA2 = (gainLin + 1.0f) + tMinus - bs;
		break;
	}
	case 7: {
		float tMinus = (gainLin - 1.0f) * cosW;
		float tPlus = (gainLin + 1.0f) * cosW;
		float bs = beta * sinW;
		coefB0 = gainLin * ((gainLin + 1.0f) + tMinus + bs);
		coefB1 = (gainLin * -2.0f) * ((gainLin - 1.0f) + tPlus);
		coefB2 = gainLin * ((gainLin + 1.0f) + tMinus - bs);
		coefA0 = (gainLin + 1.0f) - tMinus + bs;
		coefA1 = ((gainLin - 1.0f) - tPlus) * 2.0f;
		coefA2 = (gainLin + 1.0f) - tMinus - bs;
		break;
	}
	case 8: {
		float aMul = alpha * gainLin;
		float aDiv = alpha / gainLin;
		coefB0 = 1.0f + aMul;
		coefB1 = cosW * -2.0f;
		coefB2 = 1.0f - aMul;
		coefA0 = 1.0f + aDiv;
		coefA1 = cosW * -2.0f;
		coefA2 = 1.0f - aDiv;
		break;
	}
	case 9:
		coefB0 = sinW;
		coefB1 = sinW;
		coefB2 = 0.0f;
		coefA0 = sinW + sinW + 1.0f;
		coefA1 = -1.0f;
		coefA2 = 0.0f;
		break;
	case 10:
		coefB0 = sinW;
		coefB1 = -sinW - 1.0f;
		coefB2 = 0.0f;
		coefA0 = sinW + sinW + 1.0f;
		coefA1 = -1.0f;
		coefA2 = 0.0f;
		break;
	default:
		coefB0 = 1.0f;
		coefB1 = 0.0f;
		coefB2 = 0.0f;
		coefA0 = 1.0f;
		coefA1 = 0.0f;
		coefA2 = 0.0f;
		break;
	}

	invA0 = 1.0f / coefA0;
	outCoeffs[0] = sndxClampToInt16((invA0 * coefB0) * 4096.0f);
	outCoeffs[1] = sndxClampToInt16((invA0 * coefB1) * 4096.0f);
	outCoeffs[2] = sndxClampToInt16((invA0 * coefB2) * 4096.0f);
	outCoeffs[3] = sndxClampToInt16(-(invA0 * coefA1) * 4096.0f);
	outCoeffs[4] = sndxClampToInt16(-(invA0 * coefA2) * 4096.0f);
	return outCoeffs[4];
}

int sndxVoiceBiquadProcess(const SndxVoiceFrame *frame, const SndxVoiceParam *param,
			  SndxVoiceState *voice, int stage,
			  int16_t *inBuf, int16_t *outBuf)
{
	int applied = 0;
	uint32_t mask = param->m_filterMask;
	const uint8_t *meta = param->m_filterMeta;
	uint32_t slot = 0u;
	uint32_t coeffOff = 0u;
	uint32_t histOff = 0u;

	while (mask != 0u) {
		if ((mask & 1u) != 0u && meta[1] == (uint8_t)stage) {
			const int16_t *spec = (const int16_t *)((const uint8_t *)param->m_filterSpecs + coeffOff);
			int16_t *coeffs = (int16_t *)((uint8_t *)voice->m_filterCoeffs + coeffOff);
			int16_t *hist = (int16_t *)((uint8_t *)voice->m_filterHist + histOff);
			int32_t coefB0;
			int32_t coefB1;
			int32_t coefB2;
			int32_t coefA1;
			int32_t coefA2;
			int32_t inPrev1;
			int32_t inPrev2;
			int32_t outPrev1;
			int32_t outPrev2;
			uint32_t i;

			if ((voice->m_filterMask & (1u << slot)) == 0u) {
				sndxSasZeroMem(hist, 8u);
				sndxVoiceCalcBiquadCoeffs(meta[0], frame->m_sampleRate, spec, coeffs);
				voice->m_filterMask |= (1u << slot);
			} else if ((param->m_paramFlags & 0x80u) != 0u) {
				sndxVoiceCalcBiquadCoeffs(meta[0], frame->m_sampleRate, spec, coeffs);
			}

			coefB0 = coeffs[0];
			coefB1 = coeffs[1];
			coefB2 = coeffs[2];
			coefA1 = coeffs[3];
			coefA2 = coeffs[4];
			inPrev1 = hist[0];
			inPrev2 = hist[1];
			outPrev1 = hist[2];
			outPrev2 = hist[3];

			for (i = 0; i < frame->m_numSamples; ++i) {
				int32_t curIn = inBuf[i];
				int32_t acc = curIn * coefB0 + inPrev1 * coefB1 +
					      inPrev2 * coefB2 + outPrev1 * coefA1 +
					      outPrev2 * coefA2;
				int16_t curOut = (int16_t)sndxFxSaturate16(acc >> 12);
				outBuf[i] = curOut;
				inPrev2 = inPrev1;
				inPrev1 = curIn;
				outPrev2 = outPrev1;
				outPrev1 = curOut;
			}

			hist[0] = (int16_t)inPrev1;
			hist[1] = (int16_t)inPrev2;
			hist[2] = (int16_t)outPrev1;
			hist[3] = (int16_t)outPrev2;
			inBuf = outBuf;
			applied = 1;
		}
		mask >>= 1;
		meta += 2;
		++slot;
		coeffOff += 10u;
		histOff += 8u;
	}
	return applied;
}

int sndxOscillatorProcess(const SndxWaveDesc *wave, SndxVoiceState *voice,
			  const SndxWaveSeg *seg, int16_t *outBuf, uint32_t count)
{
	uint32_t basePhase = ((uint32_t)seg->m_data * 0x10000u / 48000u) << 16;
	uint32_t phaseStep = ((seg->m_dataBytes << 16) / 48000u) << 16;
	uint32_t phase = voice->m_oscOrLfsr + basePhase;
	uint32_t i;

	switch (wave->m_format) {
	case 0x10:
		for (i = 0; i < count; ++i) {
			uint32_t qIdx = phase >> 22;
			uint32_t frac = (phase >> 8) & 0x3FFFu;
			int32_t loVal;
			int32_t hiVal;
			if (phase >= 0xC0000000u) {
				loVal = -kSndxEnvSineTable[1024u - qIdx];
				hiVal = -kSndxEnvSineTable[1023u - qIdx];
			} else if (phase >= 0x80000000u) {
				loVal = -kSndxEnvSineTable[qIdx - 512u];
				hiVal = -kSndxEnvSineTable[qIdx - 511u];
			} else if (phase >= 0x40000000u) {
				loVal = kSndxEnvSineTable[512u - qIdx];
				hiVal = kSndxEnvSineTable[511u - qIdx];
			} else {
				loVal = kSndxEnvSineTable[qIdx];
				hiVal = kSndxEnvSineTable[qIdx + 1u];
			}
			outBuf[i] = (int16_t)(loVal + (int32_t)((frac * (uint32_t)(hiVal - loVal)) >> 14));
			phase += phaseStep;
		}
		break;
	case 0x11:
		for (i = 0; i < count; ++i) {
			uint32_t hi = phase >> 16;
			outBuf[i] = (int16_t)((phase < 0x80000000u) ? hi : (hi - 0x10000u));
			phase += phaseStep;
		}
		break;
	case 0x12:
		for (i = 0; i < count; ++i) {
			uint32_t hi = phase >> 16;
			outBuf[i] = (int16_t)((phase <= 0x80000000u) ? (-(int32_t)hi) : (int32_t)(0x10000u - hi));
			phase += phaseStep;
		}
		break;
	case 0x13:
		for (i = 0; i < count; ++i) {
			uint32_t tri = phase >> 15;
			if (phase >= 0x40000000u && phase < 0xC0000000u) {
				uint32_t fold = 0x10000u - tri;
				outBuf[i] = (int16_t)((fold < 0x7FFFu) ? fold : 0x7FFFu);
			} else {
				outBuf[i] = (int16_t)tri;
			}
			phase += phaseStep;
		}
		break;
	case 0x14:
		for (i = 0; i < count; ++i) {
			outBuf[i] = (phase < 0x80000000u) ? 0x7FFF : (int16_t)-32768;
			phase += phaseStep;
		}
		break;
	case 0x15:
		for (i = 0; i < count; ++i) {
			uint32_t next = 0x0019660Du * phase + 1u;
			outBuf[i] = (int16_t)(next >> 12);
			phase = next + phaseStep;
		}
		break;
	default:
		break;
	}

	voice->m_oscOrLfsr = phase - basePhase;
	return 0;
}

static int16_t sndxAdpcmDecodeNibble(int32_t nibbleSigned, int32_t shift,
				     int32_t predAcc)
{
	return (int16_t)sndxFxSaturate16(((nibbleSigned << 28) >> shift) + (predAcc >> 13));
}

int sndxDecodeAdpcm4(const SndxWaveDesc *wave, SndxVoiceState *voice,
		     const SndxWaveSeg *seg, int16_t *outBuf, uint32_t *inOutSamples)
{
	uint32_t numCh = wave->m_numCh;
	uint32_t strideBytes = 16u * numCh;
	uint32_t numBlocks = (*inOutSamples + 27u) / 28u;
	uint32_t blockPos = voice->m_segSamplePos / 28u;
	const uint8_t *src = seg->m_data + 16u * (wave->m_chIndex + blockPos * numCh);
	int16_t hist0 = voice->m_histWord0;
	int16_t hist1 = voice->m_histWord1;
	int16_t hist2 = voice->m_histWord2;
	int16_t hist3 = voice->m_histWord3;
	uint32_t done = 0u;

	while (done < numBlocks) {
		uint8_t header0 = src[0];
		uint8_t flags = src[1];
		uint32_t filtIdx = (flags & 0xF0u) | ((header0 >> 4) & 0x0Fu);
		const int16_t *filt = &kSndxAdpcm4FilterTable[filtIdx * 4u];
		int32_t coef0 = filt[0];
		int32_t coef1 = filt[1];
		int32_t coef2 = filt[2];
		int32_t coef3 = filt[3];
		int32_t shift = (header0 & 0x0Fu) + 16;
		uint32_t b;

		for (b = 0; b < 14u; ++b) {
			uint8_t packed = src[2u + b];
			int32_t loNib = (int32_t)(packed & 0x0Fu);
			int32_t hiNib = (int32_t)(packed >> 4);
			int32_t predLo = coef0 * hist0 + coef1 * hist1 + coef2 * hist2 + coef3 * hist3;
			int16_t sampleLo = sndxAdpcmDecodeNibble(loNib, shift, predLo);
			int32_t predHi;
			int16_t sampleHi;

			hist3 = hist2;
			hist2 = hist1;
			hist1 = hist0;
			hist0 = sampleLo;
			outBuf[b * 2u] = sampleLo;

			predHi = coef0 * hist0 + coef1 * hist1 + coef2 * hist2 + coef3 * hist3;
			sampleHi = sndxAdpcmDecodeNibble(hiNib, shift, predHi);
			hist3 = hist2;
			hist2 = hist1;
			hist1 = hist0;
			hist0 = sampleHi;
			outBuf[b * 2u + 1u] = sampleHi;
		}

		outBuf += 28;
		if ((wave->m_waveFlags & 1u) != 0u) {
			uint32_t flagLow = flags & 0x0Fu;
			if (flagLow == 6u) {
				voice->m_oscOrLfsr = blockPos;
			} else if (flagLow == 3u) {
				uint32_t loopBlock = voice->m_oscOrLfsr;
				++done;
				voice->m_segSamplePos = 28u * loopBlock;
				voice->m_segBytePos = 16u * loopBlock;
				break;
			} else if (flagLow == 1u) {
				voice->m_flags = 0u;
				++done;
				break;
			}
		}
		++blockPos;
		++done;
		src += strideBytes;
	}

	voice->m_histWord0 = hist0;
	voice->m_histWord1 = hist1;
	voice->m_histWord2 = hist2;
	voice->m_histWord3 = hist3;
	*inOutSamples = 28u * done;
	return (int)(strideBytes * done);
}

int sndxDecodeVoiceSamples(const SndxVoiceBank *bank, const SndxWaveDesc *wave,
			   SndxVoiceState *voice, int16_t *outBuf, uint32_t reqSamples)
{
	uint32_t carry = voice->m_carryCount;
	uint32_t outCount = 0u;
	uint32_t zeroSegRuns = 0u;
	const SndxWaveSeg *seg = &wave->m_segs[voice->m_segIdx];

	if (carry != 0u) {
		uint32_t take = (carry < reqSamples) ? carry : reqSamples;
		sndxSasCopyMem(outBuf, &voice->m_carryPcm[28u - carry], take * 2u);
		voice->m_carryCount = (uint8_t)(carry - take);
		outCount = take;
		outBuf += take;
	}

	while (outCount < reqSamples && voice->m_flags != 0u) {
		uint32_t segPos = voice->m_segSamplePos;
		uint32_t segLen = seg->m_numSamples;
		uint32_t chunk;
		uint32_t decodedSamples = 0u;
		uint32_t consumedBytes = 0u;

		if (segPos >= segLen) {
			if (segLen == 0u) {
				if (zeroSegRuns++ >= bank->m_numSegs) {
					voice->m_flags |= 0x20u;
					break;
				}
				continue;
			}
			{
				uint8_t nextIter = voice->m_loopIter;
				if ((uint32_t)nextIter + 1u < seg->m_loopCount)
					++nextIter;
				else
					nextIter = seg->m_loopCount;
				voice->m_loopIter = nextIter;
				if (seg->m_loopCount == 0u || nextIter < seg->m_loopCount) {
					voice->m_segSamplePos = 0u;
					voice->m_segBytePos = 0u;
					continue;
				}
				if (seg->m_nextSeg == -2) {
					voice->m_flags |= 0x20u;
					break;
				}
				if (seg->m_nextSeg == -1) {
					voice->m_flags = 0u;
					break;
				}
				if (seg->m_nextSeg < 0 || seg->m_nextSeg >= (int)bank->m_numSegs) {
					voice->m_flags = (uint16_t)((voice->m_flags & 0xFFFDu) | 0x40u);
					voice->m_errorCode = -5;
					break;
				}
				voice->m_segIdx = (uint8_t)seg->m_nextSeg;
				voice->m_loopIter = 0u;
				voice->m_segSamplePos = 0u;
				voice->m_segBytePos = 0u;
				seg = &wave->m_segs[(uint8_t)seg->m_nextSeg];
				zeroSegRuns = 0u;
				segPos = 0u;
				segLen = seg->m_numSamples;
			}
		}

		chunk = segLen - segPos;
		if (chunk > reqSamples - outCount)
			chunk = reqSamples - outCount;
		voice->m_flags = (uint16_t)((voice->m_flags & 0xFFDDu) | 2u);
		decodedSamples = chunk;

		switch (wave->m_format) {
		case 0: {
			uint32_t i;
			for (i = 0; i < chunk; ++i)
				outBuf[i] = 0;
			consumedBytes = 0u;
			break;
		}
		case 16:
		case 17:
		case 18:
		case 19:
		case 20:
		case 21:
			consumedBytes = (uint32_t)sndxOscillatorProcess(wave, voice, seg, outBuf, chunk);
			break;
		case 22: {
			uint32_t rateIdx = ((uint32_t)seg->m_data < 63u) ? (uint32_t)seg->m_data : 63u;
			uint32_t holdMax = 0x4000u >> (rateIdx >> 2);
			uint32_t mask = 0xFFFFFFFFu;
			int16_t holdCnt = voice->m_histWord0;
			uint16_t bitIdx = (uint16_t)voice->m_histWord1;
			uint32_t lfsr = voice->m_oscOrLfsr;
			uint32_t i;
			if (holdMax != 0u)
				mask = 0x01010101u * (uint8_t)(0xFFFFEEAAu >> (4u * (rateIdx & 3u)));
			else
				holdMax = 1u;
			for (i = 0; i < chunk; ++i) {
				outBuf[i] = (int16_t)lfsr;
				if (--holdCnt < 0) {
					holdCnt = (int16_t)holdMax;
					if (((mask >> bitIdx) & 1u) != 0u) {
						uint32_t fb = ((105u >> (((2u * lfsr) >> 10) & 7u)) ^
							       ((2u * lfsr) >> 15)) & 1u;
						lfsr = (2u * lfsr) | fb;
					}
					bitIdx = (uint16_t)((bitIdx - 1u) & 0x1Fu);
				}
			}
			voice->m_oscOrLfsr = lfsr;
			voice->m_histWord0 = holdCnt;
			voice->m_histWord1 = (int16_t)bitIdx;
			consumedBytes = 0u;
			break;
		}
		case 32:
		case 33: {
			uint32_t stride = wave->m_numCh;
			const uint8_t *src = seg->m_data + wave->m_chIndex + segPos * stride;
			uint32_t i;
			if (wave->m_format == 32u) {
				for (i = 0; i < chunk; ++i)
					outBuf[i] = (int16_t)(((int32_t)src[i * stride] - 128) << 8);
			} else {
				for (i = 0; i < chunk; ++i)
					outBuf[i] = (int16_t)(((int8_t)src[i * stride]) << 8);
			}
			consumedBytes = chunk * stride;
			break;
		}
		case 34:
		case 35: {
			uint32_t strideBytes = wave->m_numCh * 2u;
			const uint8_t *src = seg->m_data + (wave->m_chIndex + segPos * wave->m_numCh) * 2u;
			uint32_t i;
			if (wave->m_format == 34u) {
				for (i = 0; i < chunk; ++i) {
					outBuf[i] = (int16_t)(src[0] | ((uint16_t)src[1] << 8));
					src += strideBytes;
				}
			} else {
				for (i = 0; i < chunk; ++i) {
					outBuf[i] = (int16_t)(src[1] | ((uint16_t)src[0] << 8));
					src += strideBytes;
				}
			}
			consumedBytes = chunk * strideBytes;
			break;
		}
		case 36:
		case 37: {
			uint32_t strideBytes = wave->m_numCh * 3u;
			const uint8_t *src = seg->m_data + (wave->m_chIndex + segPos * wave->m_numCh) * 3u;
			uint32_t i;
			if (wave->m_format == 36u) {
				for (i = 0; i < chunk; ++i) {
					outBuf[i] = (int16_t)(src[1] | ((uint16_t)src[2] << 8));
					src += strideBytes;
				}
			} else {
				for (i = 0; i < chunk; ++i) {
					outBuf[i] = (int16_t)(src[1] | ((uint16_t)src[0] << 8));
					src += strideBytes;
				}
			}
			consumedBytes = chunk * strideBytes;
			break;
		}
		case 38:
		case 39: {
			uint32_t strideBytes = wave->m_numCh * 4u;
			const uint8_t *src = seg->m_data + (wave->m_chIndex + segPos * wave->m_numCh) * 4u;
			uint32_t i;
			if (wave->m_format == 38u) {
				for (i = 0; i < chunk; ++i) {
					uint32_t word = (uint32_t)src[0] | ((uint32_t)src[1] << 8) |
							((uint32_t)src[2] << 16) | ((uint32_t)src[3] << 24);
					outBuf[i] = (int16_t)(word >> 16);
					src += strideBytes;
				}
			} else {
				for (i = 0; i < chunk; ++i) {
					uint32_t word = (uint32_t)src[3] | ((uint32_t)src[2] << 8) |
							((uint32_t)src[1] << 16) | ((uint32_t)src[0] << 24);
					outBuf[i] = (int16_t)(word >> 16);
					src += strideBytes;
				}
			}
			consumedBytes = chunk * strideBytes;
			break;
		}
		case 40:
		case 41: {
			uint32_t strideBytes = wave->m_numCh * 4u;
			const uint8_t *src = seg->m_data + (wave->m_chIndex + segPos * wave->m_numCh) * 4u;
			uint32_t i;
			for (i = 0; i < chunk; ++i) {
				uint32_t bits;
				float sample;
				if (wave->m_format == 40u) {
					bits = (uint32_t)src[0] | ((uint32_t)src[1] << 8) |
					       ((uint32_t)src[2] << 16) | ((uint32_t)src[3] << 24);
				} else {
					bits = (uint32_t)src[3] | ((uint32_t)src[2] << 8) |
					       ((uint32_t)src[1] << 16) | ((uint32_t)src[0] << 24);
				}
				sndxSasCopyMem(&sample, &bits, 4u);
				sample *= 32768.0f;
				if (sample < -524303.0f)
					sample = -524303.0f;
				else if (sample > 32767.0f)
					sample = 32767.0f;
				outBuf[i] = (int16_t)(int32_t)sample;
				src += strideBytes;
			}
			consumedBytes = chunk * strideBytes;
			break;
		}
		case 48:
			consumedBytes = (uint32_t)sndxDecodeAdpcm4(wave, voice, seg, outBuf, &decodedSamples);
			break;
		case 49: {
			uint32_t numCh = wave->m_numCh;
			uint32_t strideBytes = numCh * 4u;
			uint32_t numBlocks = (chunk + 5u) / 6u;
			const uint8_t *src = seg->m_data + (wave->m_chIndex + numCh * (segPos / 6u)) * 4u;
			int16_t hist0 = voice->m_histWord0;
			int16_t hist1 = voice->m_histWord1;
			uint32_t b;
			for (b = 0; b < numBlocks; ++b) {
				uint8_t header = src[0];
				const int16_t *filt = &kSndxHevagFilterTable[(header >> 4) * 4u];
				int32_t coef0 = filt[0];
				int32_t coef1 = filt[1];
				int32_t shift = (header & 0x0Fu) + 16;
				uint32_t k;
				for (k = 0; k < 3u; ++k) {
					uint8_t packed = src[1u + k];
					int16_t sLo = sndxAdpcmDecodeNibble(packed & 0x0Fu, shift,
									    coef0 * hist0 + coef1 * hist1);
					int16_t sHi;
					hist1 = hist0;
					hist0 = sLo;
					outBuf[b * 6u + k * 2u] = sLo;
					sHi = sndxAdpcmDecodeNibble(packed >> 4, shift,
								    coef0 * hist0 + coef1 * hist1);
					hist1 = hist0;
					hist0 = sHi;
					outBuf[b * 6u + k * 2u + 1u] = sHi;
				}
				src += strideBytes;
			}
			voice->m_histWord0 = hist0;
			voice->m_histWord1 = hist1;
			decodedSamples = numBlocks * 6u;
			consumedBytes = numBlocks * strideBytes;
			break;
		}
		default:
			voice->m_flags = (uint16_t)((voice->m_flags & 0xFFFDu) | 0x40u);
			voice->m_errorCode = -9;
			break;
		}

		if (voice->m_errorCode == -9)
			break;

		voice->m_segBytePos += consumedBytes;
		voice->m_segSamplePos += decodedSamples;
		voice->m_totalSamples += decodedSamples;
		voice->m_totalBytes += consumedBytes;
		outBuf += decodedSamples;
		outCount += decodedSamples;
	}

	if (outCount > reqSamples) {
		uint32_t extra = outCount - reqSamples;
		sndxSasCopyMem(&voice->m_carryPcm[28u - extra], outBuf - extra, extra * 2u);
		voice->m_carryCount = (uint8_t)extra;
		return (int)extra;
	}
	if (outCount < reqSamples) {
		sndxSasZeroMem(outBuf, (reqSamples - outCount) * 2u);
	}
	return (int)outCount;
}

void sndxResampleVoiceBlock(const SndxWaveDesc *wave, SndxVoiceState *voice,
			    int16_t *inBuf, int16_t *outBuf, uint32_t outCount)
{
	uint32_t step = wave->m_pitchStepQ14;
	uint32_t phase = voice->m_resamplePhase;

	sndxSasCopyMem(inBuf, voice->m_resampleCarry, 8u);
	if (step == 0x4000u && phase == 0u) {
		sndxSasCopyMem(outBuf, inBuf, outCount * 2u);
		inBuf += outCount;
	} else {
		uint32_t i;
		for (i = 0; i < outCount; ++i) {
			const int16_t *k = &kSndxResampleKernel[(phase >> 5) * 4u];
			int32_t acc = k[0] * inBuf[0] + k[1] * inBuf[1] +
				      k[2] * inBuf[2] + k[3] * inBuf[3];
			phase += step;
			inBuf += (phase >> 14);
			phase &= 0x3FFFu;
			outBuf[i] = (int16_t)sndxFxSaturate16(acc >> 14);
		}
		voice->m_resamplePhase = (uint16_t)phase;
	}
	sndxSasCopyMem(voice->m_resampleCarry, inBuf, 8u);
}

void sndxVoiceDecodeAndResample(const SndxVoiceFrame *frame, const SndxVoiceBank *bank,
				const SndxWaveDesc *wave, SndxVoiceState *voice,
				int16_t *scratchBuf, int16_t *outBuf)
{
	uint32_t needSamples = ((uint32_t)voice->m_resamplePhase +
				frame->m_numSamples * wave->m_pitchStepQ14) >> 14;
	sndxDecodeVoiceSamples(bank, wave, voice, scratchBuf + 4, needSamples);
	sndxResampleVoiceBlock(wave, voice, scratchBuf, outBuf, frame->m_numSamples);
}

static const int16_t kSndxChorusSineTable[257] = {
	0, 100, 200, 301, 401, 501, 601, 700,
	799, 897, 995, 1092, 1189, 1284, 1379, 1474,
	1567, 1659, 1751, 1841, 1930, 2018, 2105, 2191,
	2275, 2358, 2439, 2519, 2598, 2675, 2750, 2824,
	2896, 2966, 3034, 3101, 3166, 3229, 3289, 3348,
	3405, 3460, 3513, 3563, 3612, 3658, 3702, 3744,
	3784, 3821, 3856, 3889, 3919, 3947, 3973, 3996,
	4017, 4035, 4051, 4065, 4076, 4084, 4091, 4094,
	4096, 4094, 4091, 4084, 4076, 4065, 4051, 4035,
	4017, 3996, 3973, 3947, 3919, 3889, 3856, 3821,
	3784, 3744, 3702, 3658, 3612, 3563, 3513, 3460,
	3405, 3348, 3289, 3229, 3166, 3101, 3034, 2966,
	2896, 2824, 2750, 2675, 2598, 2519, 2439, 2358,
	2275, 2191, 2105, 2018, 1930, 1841, 1751, 1659,
	1567, 1474, 1379, 1284, 1189, 1092, 995, 897,
	799, 700, 601, 501, 401, 301, 200, 100,
	0, -101, -201, -302, -402, -502, -602, -701,
	-800, -898, -996, -1093, -1190, -1285, -1380, -1475,
	-1568, -1660, -1752, -1842, -1931, -2019, -2106, -2192,
	-2276, -2359, -2440, -2520, -2599, -2676, -2751, -2825,
	-2897, -2967, -3035, -3102, -3167, -3230, -3290, -3349,
	-3406, -3461, -3514, -3564, -3613, -3659, -3703, -3745,
	-3785, -3822, -3857, -3890, -3920, -3948, -3974, -3997,
	-4018, -4036, -4052, -4066, -4077, -4085, -4092, -4095,
	-4096, -4095, -4092, -4085, -4077, -4066, -4052, -4036,
	-4018, -3997, -3974, -3948, -3920, -3890, -3857, -3822,
	-3785, -3745, -3703, -3659, -3613, -3564, -3514, -3461,
	-3406, -3349, -3290, -3230, -3167, -3102, -3035, -2967,
	-2897, -2825, -2751, -2676, -2599, -2520, -2440, -2359,
	-2276, -2192, -2106, -2019, -1931, -1842, -1752, -1660,
	-1568, -1475, -1380, -1285, -1190, -1093, -996, -898,
	-800, -701, -602, -502, -402, -302, -201, -101,
	0
};

static inline int32_t sndxChorusLfoLookup(uint32_t phase)
{
	uint32_t idx = phase >> 24;
	int32_t frac = (int32_t)((phase >> 10) & 0x3FFFu);
	return (frac * kSndxChorusSineTable[idx + 1u] +
		(0x4000 - frac) * kSndxChorusSineTable[idx]) >> 14;
}

static inline int32_t sndxChorusReadDelay(const int16_t *buf, uint32_t writePos,
					  uint32_t delayQ12)
{
	uint32_t frac = delayQ12 & 0xFFFu;
	uint32_t pos0 = (writePos + (delayQ12 >> 12)) & 0xFFFu;
	uint32_t pos1 = (pos0 + 1u) & 0xFFFu;
	return ((int32_t)frac * buf[pos1] + (4096 - (int32_t)frac) * buf[pos0]) >> 12;
}

typedef struct SndxChorusRuntimeParam {
	uint8_t m_header[16];
	uint16_t m_dryGain;
	uint16_t m_wetGain;
	uint32_t m_lfoStep;
	uint16_t m_depth;
	uint16_t m_feedback;
	uint16_t m_maxDelay;
	uint8_t m_numStages;
	uint8_t m_tailAlign;
} SndxChorusRuntimeParam;

typedef struct SndxChorusRuntimeHist {
	uint32_t m_header[3];
	uint32_t m_lfoPhase;
	uint32_t m_writePos;
	int16_t *m_delayBuf;
} SndxChorusRuntimeHist;

/* 0x810afdbc */
void sndxChorusProcessCore(SndxFxDspCommon *dsp, const SndxFxExecParam *paramPtr,
			   SndxFxSendHistory *histPtr, int32_t **srcBus)
{
	const SndxChorusRuntimeParam *param = (const SndxChorusRuntimeParam *)paramPtr;
	SndxChorusRuntimeHist *hist = (SndxChorusRuntimeHist *)histPtr;
	int32_t dryGain = param->m_dryGain;
	int32_t wetGain = param->m_wetGain;
	uint32_t lfoStep = param->m_lfoStep;
	int32_t depth = param->m_depth;
	int32_t feedback = param->m_feedback;
	uint32_t maxDelay = param->m_maxDelay;
	uint32_t baseDelayQ12 = (maxDelay + 1u) << 12;
	uint8_t numCh = dsp->m_numCh;
	uint32_t numSamples = dsp->m_numSamples;
	uint32_t startPhase = hist->m_lfoPhase;
	uint32_t startWritePos = hist->m_writePos;
	int16_t *chBuf = hist->m_delayBuf;
	uint8_t numStages = param->m_numStages;
	uint32_t ch;

	for (ch = 0; ch < numCh; ++ch) {
		int32_t *samples = srcBus[ch];
		uint32_t phase = startPhase;
		uint32_t writePos = startWritePos;
		uint32_t i;

		if (numStages == 1u) {
			int16_t *stage0 = chBuf;
			chBuf += 4096;
			for (i = 0; i < numSamples; ++i) {
				uint32_t delayStage0 = baseDelayQ12 + (uint32_t)((int32_t)maxDelay * ((depth * sndxChorusLfoLookup(phase)) >> 12));
				int32_t dry = sndxFxSaturate19(samples[i]);
				int32_t tap0 = sndxChorusReadDelay(stage0, writePos, delayStage0);
				stage0[writePos] = (int16_t)sndxFxSaturate16(dry + (tap0 * feedback) / 4096);
				samples[i] = (tap0 * wetGain + dry * dryGain) >> 12;
				writePos = (writePos - 1u) & 0xFFFu;
				phase += lfoStep;
			}
		} else if (numStages == 2u) {
			int16_t *stage0 = chBuf;
			int16_t *stage1 = chBuf + 4096;
			chBuf += 8192;
			for (i = 0; i < numSamples; ++i) {
				uint32_t delayStage0 = baseDelayQ12 + (uint32_t)((int32_t)maxDelay * ((depth * sndxChorusLfoLookup(phase)) >> 12));
				uint32_t delayStage1 = baseDelayQ12 + (uint32_t)((int32_t)maxDelay * ((depth * sndxChorusLfoLookup(phase + 0x80000000u)) >> 12));
				int32_t dry = sndxFxSaturate19(samples[i]);
				int32_t tap0 = sndxChorusReadDelay(stage0, writePos, delayStage0);
				int32_t tap1 = sndxChorusReadDelay(stage1, writePos, delayStage1);
				stage0[writePos] = (int16_t)sndxFxSaturate16(dry + (tap0 * feedback) / 4096);
				stage1[writePos] = (int16_t)sndxFxSaturate16(tap0 + (tap1 * feedback) / 4096);
				samples[i] = (wetGain * tap1 + dry * dryGain) >> 12;
				writePos = (writePos - 1u) & 0xFFFu;
				phase += lfoStep;
			}
		} else if (numStages == 3u) {
			int16_t *stage0 = chBuf;
			int16_t *stage1 = chBuf + 4096;
			int16_t *stage2 = chBuf + 8192;
			chBuf += 12288;
			for (i = 0; i < numSamples; ++i) {
				uint32_t delayStage0 = baseDelayQ12 + (uint32_t)((int32_t)maxDelay * ((depth * sndxChorusLfoLookup(phase)) >> 12));
				uint32_t delayStage1 = baseDelayQ12 + (uint32_t)((int32_t)maxDelay * ((depth * sndxChorusLfoLookup(phase + 0x55555555u)) >> 12));
				uint32_t delayStage2 = baseDelayQ12 + (uint32_t)((int32_t)maxDelay * ((depth * sndxChorusLfoLookup(phase - 0x55555556u)) >> 12));
				int32_t dry = sndxFxSaturate19(samples[i]);
				int32_t tap0 = sndxChorusReadDelay(stage0, writePos, delayStage0);
				int32_t tap1 = sndxChorusReadDelay(stage1, writePos, delayStage1);
				int32_t tap2 = sndxChorusReadDelay(stage2, writePos, delayStage2);
				stage0[writePos] = (int16_t)sndxFxSaturate16(dry + (tap0 * feedback) / 4096);
				stage1[writePos] = (int16_t)sndxFxSaturate16(tap0 + (tap1 * feedback) / 4096);
				stage2[writePos] = (int16_t)sndxFxSaturate16(tap1 + (tap2 * feedback) / 4096);
				samples[i] = (wetGain * tap2 + dry * dryGain) >> 12;
				writePos = (writePos - 1u) & 0xFFFu;
				phase += lfoStep;
			}
		} else if (numStages == 4u) {
			int16_t *stage0 = chBuf;
			int16_t *stage1 = chBuf + 4096;
			int16_t *stage2 = chBuf + 8192;
			int16_t *stage3 = chBuf + 12288;
			chBuf += 16384;
			for (i = 0; i < numSamples; ++i) {
				uint32_t delayStage0 = baseDelayQ12 + (uint32_t)((int32_t)maxDelay * ((depth * sndxChorusLfoLookup(phase)) >> 12));
				uint32_t delayStage1 = baseDelayQ12 + (uint32_t)((int32_t)maxDelay * ((depth * sndxChorusLfoLookup(phase + 0x40000000u)) >> 12));
				uint32_t delayStage2 = baseDelayQ12 + (uint32_t)((int32_t)maxDelay * ((depth * sndxChorusLfoLookup(phase + 0x80000000u)) >> 12));
				uint32_t delayStage3 = baseDelayQ12 + (uint32_t)((int32_t)maxDelay * ((depth * sndxChorusLfoLookup(phase - 0x40000000u)) >> 12));
				int32_t dry = sndxFxSaturate19(samples[i]);
				int32_t tap0 = sndxChorusReadDelay(stage0, writePos, delayStage0);
				int32_t tap1 = sndxChorusReadDelay(stage1, writePos, delayStage1);
				int32_t tap2 = sndxChorusReadDelay(stage2, writePos, delayStage2);
				int32_t tap3 = sndxChorusReadDelay(stage3, writePos, delayStage3);
				stage0[writePos] = (int16_t)sndxFxSaturate16(dry + (tap0 * feedback) / 4096);
				stage1[writePos] = (int16_t)sndxFxSaturate16(tap0 + (tap1 * feedback) / 4096);
				stage2[writePos] = (int16_t)sndxFxSaturate16(tap1 + (tap2 * feedback) / 4096);
				stage3[writePos] = (int16_t)sndxFxSaturate16(tap2 + (tap3 * feedback) / 4096);
				samples[i] = (wetGain * tap3 + dry * dryGain) >> 12;
				writePos = (writePos - 1u) & 0xFFFu;
				phase += lfoStep;
			}
		}
	}

	hist->m_writePos = (startWritePos - numSamples) & 0xFFFu;
	hist->m_lfoPhase = startPhase + numSamples * lfoStep;
}

typedef struct SndxReverbBankCfg {
	uint8_t m_header[4];
	uint32_t m_tapMask;
	uint16_t m_tapDelay[4];
	int16_t m_tapGain[4];
	uint16_t m_lateDelay;
	int16_t m_lateGain;
	uint32_t m_combMask;
	uint16_t m_combDelay[8];
	int16_t m_combDamp;
	int16_t m_combFeedback;
	uint32_t m_apMask;
	uint16_t m_apDelay[4];
	uint32_t m_shelfMask;
	int16_t m_lowShelf[5];
	int16_t m_highShelf[5];
	int32_t m_outputGain;
} SndxReverbBankCfg;

typedef struct SndxReverbInputCfg {
	uint8_t m_header[16];
	uint8_t m_dirty;
	uint8_t m_alignA;
	uint8_t m_preset;
	uint8_t m_alignB;
	int16_t m_dryGain;
	int16_t m_wetGain;
	SndxReverbBankCfg m_bank;
} SndxReverbInputCfg;

typedef struct SndxReverbExecState {
	SndxFxSendHistory m_sendHist;
	int16_t *m_tankBuf;
	uint32_t m_bufSamples;
	uint32_t m_usedSamples;
	uint32_t m_maxTapDelay;
	const SndxReverbBankCfg *m_activeCfg;
	uint16_t m_tankWritePos[2];
	uint16_t m_combWritePos[16];
	int16_t m_combLastOut[16];
	uint16_t m_apWritePos[8];
	int16_t m_lowShelfHist[8];
	int16_t m_highShelfHist[8];
} SndxReverbExecState;

static inline int32_t sndxReverbClampQ14(float val)
{
	float scaled = val * 16384.0f;
	if (scaled < -2147483648.0f)
		scaled = -2147483648.0f;
	else if (scaled > 2147483648.0f)
		scaled = 2147483648.0f;
	return (int32_t)scaled;
}

static inline int16_t sndxReverbClampQ12(float val)
{
	float scaled = val * 4096.0f;
	if (scaled < -32768.0f)
		scaled = -32768.0f;
	else if (scaled > 32767.0f)
		scaled = 32767.0f;
	return (int16_t)(int32_t)scaled;
}

/* 0x810aac22 */
int sndxReverbPrepare(SndxReverbState *rev, const unsigned int *sampleRatePtr)
{
	SndxReverbInputCfg *inputCfg = (SndxReverbInputCfg *)rev->m_inputObj;
	SndxReverbBankCfg *bank = &inputCfg->m_bank;
	uint32_t dirty;

	inputCfg->m_dirty = 0u;
	dirty = rev->m_dirty;
	if (dirty == 0u)
		return 0;

	sndxFxAcquireLock(&rev->m_lock);
	dirty = rev->m_dirty;
	rev->m_dirty = 0u;

	if ((dirty & 1u) != 0u)
		sndxFxCommonPrepare(&rev->m_inPort, inputCfg);

	if ((dirty & 2u) != 0u) {
		inputCfg->m_dryGain = sndxReverbClampQ12(sndxCalcDbToLinear(rev->m_wetLevel, -96.0f));
		inputCfg->m_wetGain = sndxReverbClampQ12(sndxCalcDbToLinear(rev->m_dryLevel, -96.0f));
	}

	if ((dirty & 4u) != 0u) {
		inputCfg->m_preset = (uint8_t)rev->m_preset;
		inputCfg->m_dirty = 1u;
	}

	if ((dirty & 8u) != 0u) {
		float sampleRate = (float)*sampleRatePtr;
		float damp = rev->m_damping;
		float dampNorm = (damp != 100.0f) ? (damp * 0.01f) : 1.0f;
		float angle = dampNorm * 0.7853982f;
		float earlyDb;
		float earlyLin;
		float lateDb;
		float lateLin;
		float combDamp;
		float combFb;
		float outDb;
		uint32_t maxTap;
		uint32_t used;
		uint32_t i;

		bank->m_tapGain[0] = 0;
		bank->m_tapMask = 0u;
		((int16_t *)bank->m_header)[0] = 0;
		((int16_t *)bank->m_header)[1] = 0;
		bank->m_tapDelay[0] = 0u;
		/* Store sin/cos damping mix angles into bank header */
		{
			int16_t cosVal = (int16_t)sndxReverbClampQ14(sndxSasCosf(angle));
			int16_t sinVal = (int16_t)sndxReverbClampQ14(sndxSasSinf(angle));
			((int16_t *)&bank->m_header[0])[0] = cosVal;
			((int16_t *)&bank->m_header[0])[1] = sinVal;
		}

		earlyDb = rev->m_earlyTaps[0];
		if (earlyDb < -96.0f)
			earlyDb = -96.0f;
		else if (earlyDb > 0.0f)
			earlyDb = 0.0f;
		earlyLin = sndxCalcDbToLinear(earlyDb, -96.0f);

		for (i = 0; i < 4u; ++i) {
			if (rev->m_enableEarly[i] != 0u) {
				float gain = rev->m_earlyTaps[4u + i];
				float gainNorm;
				if (gain < -100.0f)
					gain = -100.0f;
				else if (gain > 100.0f)
					gain = 100.0f;
				gainNorm = (gain != 100.0f) ? (gain * 0.01f) : 1.0f;
				bank->m_tapMask |= (1u << i);
				bank->m_tapDelay[i] = (uint16_t)(((uint32_t)(sampleRate * rev->m_earlyTaps[i] * 0.0005f) + 3u) & 0xFFFCu);
				bank->m_tapGain[i] = (int16_t)sndxReverbClampQ14(earlyLin * gainNorm);
			}
		}

		bank->m_lateDelay = (uint16_t)(((uint32_t)(sampleRate * rev->m_lateTaps[0] * 0.0005f) + 3u) & 0xFFFCu);
		lateDb = rev->m_lateTaps[1];
		if (lateDb < -96.0f)
			lateDb = -96.0f;
		else if (lateDb > 0.0f)
			lateDb = 0.0f;
		lateLin = sndxCalcDbToLinear(lateDb, -96.0f);
		bank->m_lateGain = (int16_t)sndxReverbClampQ14(lateLin);

		bank->m_combMask = 0u;
		for (i = 0; i < 8u; ++i) {
			if (rev->m_enableLate[i] != 0u && rev->m_lateTaps[2u + i] > 0.0f) {
				bank->m_combMask |= (1u << i);
				bank->m_combDelay[i] = (uint16_t)(((uint32_t)(sampleRate * rev->m_lateTaps[2u + i] * 0.0005f) + 3u) & 0xFFFCu);
			}
		}

		combDamp = rev->m_diffTaps[1];
		if (combDamp < 0.0f)
			combDamp = 0.0f;
		else if (combDamp > 100.0f)
			combDamp = 100.0f;
		bank->m_combDamp = (int16_t)sndxReverbClampQ14((combDamp != 100.0f) ? (combDamp * 0.01f) : 1.0f);

		combFb = rev->m_diffTaps[0];
		if (combFb < 0.0f)
			combFb = 0.0f;
		else if (combFb > 100.0f)
			combFb = 100.0f;
		bank->m_combFeedback = (int16_t)sndxReverbClampQ14((combFb != 100.0f) ? (combFb * 0.01f) : 1.0f);

		bank->m_apMask = 0u;
		for (i = 0; i < 4u; ++i) {
			if (rev->m_enableDiff[i] != 0u && rev->m_diffTaps[i] > 0.0f) {
				bank->m_apMask |= (1u << i);
				bank->m_apDelay[i] = (uint16_t)(((uint32_t)(sampleRate * rev->m_diffTaps[i] * 0.0005f) + 3u) & 0xFFFCu);
			}
		}

		bank->m_shelfMask = 0u;
		if (((const uint8_t *)&rev->m_subMeta[0])[0] != 0u) {
			bank->m_shelfMask |= 1u;
			sndxReverbCalcShelfCoeffs(0, bank->m_lowShelf,
						  sampleRate, 0.0f,
						  sndxCalcDbToLinear(0.0f, -96.0f));
		}
		if (((const uint8_t *)&rev->m_subMeta[0])[1] != 0u) {
			bank->m_shelfMask |= 2u;
			sndxReverbCalcShelfCoeffs(1, bank->m_highShelf,
						  sampleRate, 0.0f,
						  sndxCalcDbToLinear(0.0f, -96.0f));
		}

		outDb = rev->m_diffTaps[3];
		if (outDb < -96.0f)
			outDb = -96.0f;
		else if (outDb > 0.0f)
			outDb = 0.0f;
		bank->m_outputGain = sndxReverbClampQ14(sndxCalcDbToLinear(outDb, -96.0f));

		maxTap = 2048u;
		for (i = 0; i < 4u; ++i) {
			uint32_t d = ((bank->m_tapMask & (1u << i)) != 0u) ? bank->m_tapDelay[i] : 0u;
			if (d > maxTap)
				maxTap = d;
		}
		used = maxTap;
		for (i = 0; i < 8u; ++i) {
			if ((bank->m_combMask & (1u << i)) != 0u)
				used += bank->m_combDelay[i];
		}
		for (i = 0; i < 4u; ++i) {
			if ((bank->m_apMask & (1u << i)) != 0u)
				used += bank->m_apDelay[i];
		}
		used *= 2u;
		if (rev->m_numSamples < used) {
			sndxSasLogError(-4, "*** T-verb: Overflow buffer samples (%d<%d)\n",
					rev->m_numSamples, used);
		}
		inputCfg->m_dirty = 1u;
	}

	sndxFxReleaseLock(&rev->m_lock);
	return 0;
}

/* 0x810ab89e */
int sndxReverbProcess(void *dspObj, void *execArg)
{
	SndxFxDspCommon *dsp = (SndxFxDspCommon *)dspObj;
	SndxFxExecArg *arg = (SndxFxExecArg *)execArg;
	const SndxReverbInputCfg *inputCfg = (const SndxReverbInputCfg *)arg->m_param;
	const SndxFxExecParam *fxParam = (const SndxFxExecParam *)arg->m_param;
	SndxReverbExecState *state = (SndxReverbExecState *)arg->m_hist;
	int32_t **srcBus;
	uint32_t numCh = dsp->m_numCh;
	uint32_t numSamples = dsp->m_numSamples;

	if (fxParam->m_inputBus >= dsp->m_numBuses)
		return 0;
	srcBus = &dsp->m_busPtrs[fxParam->m_inputBus * numCh];
	if (srcBus[0] == NULL)
		return 0;

	if (inputCfg->m_dirty != 0u) {
		const SndxReverbBankCfg *cfg = &inputCfg->m_bank;
		uint32_t maxTap = 2048u;
		uint32_t used;
		uint32_t i;

		state->m_tankWritePos[0] = 0u;
		state->m_tankWritePos[1] = 0u;
		for (i = 0; i < 16u; ++i) {
			state->m_combWritePos[i] = 0u;
			state->m_combLastOut[i] = 0;
		}
		for (i = 0; i < 8u; ++i)
			state->m_apWritePos[i] = 0u;
		sndxSasZeroMem(state->m_lowShelfHist, sizeof(state->m_lowShelfHist));
		sndxSasZeroMem(state->m_highShelfHist, sizeof(state->m_highShelfHist));

		for (i = 0; i < 4u; ++i) {
			uint32_t d = ((cfg->m_tapMask & (1u << i)) != 0u) ? cfg->m_tapDelay[i] : 0u;
			if (d > maxTap)
				maxTap = d;
		}
		state->m_maxTapDelay = maxTap;
		used = maxTap;
		for (i = 0; i < 8u; ++i) {
			if ((cfg->m_combMask & (1u << i)) != 0u)
				used += cfg->m_combDelay[i];
		}
		for (i = 0; i < 4u; ++i) {
			if ((cfg->m_apMask & (1u << i)) != 0u)
				used += cfg->m_apDelay[i];
		}
		used *= numCh;
		state->m_usedSamples = used;
		if (used < state->m_bufSamples)
			sndxSasZeroMem(state->m_tankBuf, state->m_bufSamples * 2u);
		state->m_activeCfg = cfg;
	}

	if (state->m_bufSamples >= state->m_usedSamples && state->m_activeCfg != NULL) {
		const SndxReverbBankCfg *cfg = state->m_activeCfg;
		uint32_t halfSamples = numSamples >> 1;
		int16_t earlyBuf[256];
		int16_t lateBuf[256];
		int16_t wetBuf[256];
		int16_t *tankCursor = state->m_tankBuf;
		uint32_t ch;

		for (ch = 0; ch < numCh; ++ch) {
			const int32_t *inA = (ch == 1u) ? srcBus[1] : srcBus[0];
			const int32_t *inB = (ch == 1u) ? srcBus[0] : srcBus[1];
			int16_t *combBuf = sndxReverbProcessTankChannel(
				halfSamples, (SndxReverbTankState *)state, ch,
				inA, inB, tankCursor, earlyBuf, lateBuf);
			int32_t damp = cfg->m_combDamp;
			int32_t oneMinusDamp = 0x4000 - damp;
			int32_t fb = cfg->m_combFeedback;
			int32_t wetMix = (inputCfg->m_wetGain * cfg->m_outputGain) >> 14;
			int32_t dryMix = inputCfg->m_dryGain;
			int32_t *out = srcBus[ch];
			uint32_t i;

			sndxSasZeroMem(wetBuf, halfSamples * 2u);

			for (i = 0; i < 8u; ++i) {
				if ((cfg->m_combMask & (1u << i)) != 0u) {
					uint32_t len = cfg->m_combDelay[i] - kSndxReverbTapOffset[i];
					uint32_t pos = state->m_combWritePos[ch * 8u + i];
					int32_t last = state->m_combLastOut[ch * 8u + i];
					uint32_t j;
					for (j = 0; j < halfSamples; ++j) {
						int32_t delayed = combBuf[pos];
						last = (damp * delayed + oneMinusDamp * last) / 0x4000;
						combBuf[pos] = (int16_t)sndxFxSaturate16(lateBuf[j] + (last * fb) / 0x4000);
						wetBuf[j] = (int16_t)sndxFxSaturate16(wetBuf[j] + delayed);
						if (++pos >= len)
							pos = 0u;
					}
					state->m_combWritePos[ch * 8u + i] = (uint16_t)pos;
					state->m_combLastOut[ch * 8u + i] = (int16_t)last;
					combBuf += len;
				}
			}

			for (i = 0; i < 4u; ++i) {
				if ((cfg->m_apMask & (1u << i)) != 0u) {
					uint32_t len = cfg->m_apDelay[i] - kSndxReverbTapOffset[i];
					uint32_t pos = state->m_apWritePos[ch * 4u + i];
					uint32_t j;
					for (j = 0; j < halfSamples; ++j) {
						int32_t delayed = combBuf[pos];
						int32_t inVal = wetBuf[j];
						wetBuf[j] = (int16_t)sndxFxSaturate16(delayed - inVal);
						combBuf[pos] = (int16_t)sndxFxSaturate16(inVal + (delayed >> 1));
						if (++pos >= len)
							pos = 0u;
					}
					state->m_apWritePos[ch * 4u + i] = (uint16_t)pos;
					combBuf += len;
				}
			}
			tankCursor = combBuf;

			if ((cfg->m_shelfMask & 1u) != 0u)
				sndxReverbApplyComb4(halfSamples, cfg->m_lowShelf, &state->m_lowShelfHist[ch * 4u], wetBuf);
			if ((cfg->m_shelfMask & 2u) != 0u)
				sndxReverbApplyComb4(halfSamples, cfg->m_highShelf, &state->m_highShelfHist[ch * 4u], wetBuf);

			for (i = 0; i < halfSamples; ++i) {
				int32_t mixed = (wetMix * ((int32_t)earlyBuf[i] + wetBuf[i])) >> 12;
				out[i * 2u] = ((dryMix * sndxFxSaturate19(out[i * 2u])) >> 12) + mixed;
				out[i * 2u + 1u] = ((dryMix * sndxFxSaturate19(out[i * 2u + 1u])) >> 12) + mixed;
			}
		}
	}

	sndxFxMixSends(dsp, fxParam, &state->m_sendHist, srcBus);
	return 0;
}

/* ------------------------------------------------------------------------- */
/* Synth engine: create, prepare, and main process loop                      */
/* ------------------------------------------------------------------------- */

extern void *sndxSasQueryGetBase(void *query);

typedef struct SndxSynthLfoEntry {
	uint32_t m_curve;
	float m_level;
	int32_t m_duration;
} SndxSynthLfoEntry;

typedef struct SndxSynthFilterEntry {
	uint8_t m_type;
	uint8_t m_stage;
	uint16_t m_align;
	float m_coeff[5];
} SndxSynthFilterEntry;

typedef struct SndxSynthSendEntry {
	uint8_t m_busIdx;
	uint8_t m_volIdx;
	uint16_t m_align;
	float m_gain;
} SndxSynthSendEntry;

typedef struct SndxSynthVoiceParamIn {
	uint32_t m_lock;
	uint32_t m_dirty;
	uint16_t m_cmdFlags;
	uint16_t m_prevCmdFlags;
	uint16_t m_keyId;
	uint16_t m_keyAlign;
	void *m_owner;
	uint32_t m_voiceId;
	uint8_t m_numSources;
	uint8_t m_waveFlags;
	uint8_t m_format;
	uint8_t m_numCh;
	uint8_t m_chIndex;
	uint8_t m_groupId;
	uint8_t m_outSlot;
	uint8_t m_srcAlign;
	uint32_t m_configWord;
	const void *m_srcTable;
	void *m_pitchOwner;
	uint32_t m_pitchId;
	float m_pitch;
	void *m_envOwner;
	uint32_t m_envId;
	uint8_t m_envEnabled;
	uint8_t m_envAlign[3];
	int32_t m_sustainLevel;
	int32_t m_envAttack;
	int32_t m_envDecay;
	int32_t m_envRelease;
	int32_t m_envSustainRate;
	int32_t m_envHold;
	void *m_lfoOwner;
	uint32_t m_lfoId;
	uint8_t m_lfoStartIdx;
	uint8_t m_lfoCount;
	uint8_t m_numEnvelopes;
	uint8_t m_lfoAlign;
	const SndxSynthLfoEntry *m_lfoTable;
	void *m_clipOwner;
	uint32_t m_clipId;
	uint8_t m_clipEnabled;
	uint8_t m_clipAlign[3];
	float m_clipThresh;
	float m_clipGain;
	void *m_volOwner;
	uint32_t m_volId;
	uint8_t m_numVols;
	uint8_t m_numVolCh;
	uint8_t m_volAlign[2];
	float *m_volGains;
	void *m_gainOwner;
	uint32_t m_gainId;
	float m_preGain;
	float m_postGain;
	void *m_filtOwner;
	uint32_t m_filtId;
	uint32_t m_filtMask;
	uint32_t m_filtMeta;
	uint8_t m_numFilters;
	uint8_t m_filtAlign[3];
	const SndxSynthFilterEntry *m_filtTable;
	void *m_sendOwner;
	uint32_t m_sendId;
	uint32_t m_sendMask;
	uint8_t m_numSends;
	uint8_t m_sendAlign[3];
	const SndxSynthSendEntry *m_sendTable;
} SndxSynthVoiceParamIn;

typedef struct SndxSynthVoiceRuntimeParam {
	uint16_t m_cmdFlags;
	uint16_t m_keyId;
	uint8_t m_waveFlags;
	uint8_t m_format;
	uint8_t m_chIndex;
	uint8_t m_numCh;
	uint8_t m_groupId;
	uint8_t m_outSlot;
	uint16_t m_srcAlign;
	uint32_t m_configWord;
	uint32_t m_pitchStepQ14;
	int32_t m_envRate[4];
	int32_t m_sustainLevel;
	uint8_t m_envCurve[4];
	uint8_t m_envEnabled;
	uint8_t m_lfoStartIdx;
	uint8_t m_lfoCount;
	uint8_t m_clipEnabled;
	int16_t m_clipThresh;
	int16_t m_clipGain;
	int16_t m_preGainQ10;
	int16_t m_postGainQ10;
	uint32_t m_filtMask;
	uint32_t m_sendMask;
	uint8_t *m_segs;
	int16_t *m_volGains;
	uint8_t *m_lfoCurves;
	uint8_t *m_lfoTargets;
	int32_t *m_lfoDurations;
	uint8_t *m_filtMeta;
	int16_t *m_filtSpecs;
	uint8_t *m_sendMeta;
	int16_t *m_sendGains;
} SndxSynthVoiceRuntimeParam;

typedef struct SndxSynthVoiceExecState {
	uint16_t m_keyId;
	uint16_t m_flags;
	uint16_t m_ctrlFlags;
	int16_t m_errorCode;
	int16_t m_carryPcm[28];
	uint8_t m_carryCount;
	int8_t m_peakIdx;
	uint8_t m_segIdx;
	uint8_t m_loopIter;
	uint32_t m_segSamplePos;
	uint32_t m_segBytePos;
	uint32_t m_oscOrLfsr;
	void *m_at9Job;
	uint32_t m_histWord;
	uint64_t m_totalSamples;
	uint64_t m_totalBytes;
	int16_t m_peakHist[8];
	int16_t m_peakMax;
	uint16_t m_resamplePhase;
	int16_t m_resampleCarry[4];
	int32_t m_envLevel;
	uint8_t m_envStage;
	uint8_t m_lfoSegIdx;
	uint8_t m_lfoPrevVal;
	uint8_t m_lfoAlign;
	uint32_t m_lfoPos;
	uint16_t m_lfoLevel;
	uint16_t m_envGainQ14;
	uint32_t m_filterMask;
	int16_t *m_filterCoeffs;
	int16_t *m_filterHist;
	int16_t *m_prevVolGains;
	int16_t *m_prevSendGains;
} SndxSynthVoiceExecState;

typedef struct SndxSynthRuntimeDesc {
	uint8_t m_numDecoders;
	uint8_t m_numSources;
	uint8_t m_numEnvelopes;
	uint8_t m_numVolumes;
	uint8_t m_numVolCh;
	uint8_t m_numFilters;
	uint8_t m_numSends;
	uint8_t m_descAlign;
	uint32_t m_numVoices;
	SndxSynthVoiceRuntimeParam *m_rtParams;
	SndxSynthVoiceExecState *m_execStates;
	SndxSynthVoiceState *m_activeOut;
	SndxAt9Context *m_at9Ctx;
	int16_t **m_scratchBufs;
} SndxSynthRuntimeDesc;

typedef struct SndxSynthRackFull {
	uint32_t m_header[22];
	uint16_t m_numGrains;
	uint8_t m_numChannels;
	uint8_t m_numSources;
	uint8_t m_numEnvelopes;
	uint8_t m_numVolumes;
	uint8_t m_numFilters;
	uint8_t m_numSends;
	uint16_t m_numVoices;
	uint16_t m_numVoicesAlign;
	SndxSynthVoiceParamIn *m_voices;
	SndxSynthVoiceRuntimeParam *m_rtParams;
	SndxSynthVoiceExecState *m_execStates;
	SndxSynthVoiceState *m_stateBufs[2];
	unsigned int m_frontBuf;
	SndxSynthRuntimeDesc *m_runtime;
	unsigned int m_cmdLock;
	unsigned int m_stateLock;
	uint32_t m_processSlotId;
	void *m_processCb;
	uint32_t m_rtSlotId;
	void *m_rtSlotObj;
	int m_rtSlotHandle;
	uint32_t m_tail[21];
	uint32_t m_readyFlag;
} SndxSynthRackFull;

static inline int sndxRoundUpPow2(int val)
{
	int tmp = val;
	int shift = 0;
	int pow2 = 0;
	if (tmp != 0) {
		do {
			shift++;
			tmp >>= 1;
		} while (tmp != 0);
		pow2 = 1 << (shift - 1);
	}
	return (val + pow2 - 1) & -pow2;
}

static inline int16_t sndxSynthClampI16(float val)
{
	if (val < -32768.0f)
		val = -32768.0f;
	else if (val > 32767.0f)
		val = 32767.0f;
	return (int16_t)(int32_t)val;
}

int sndxSynthProcess(void *dspObj, void *execArg);

/* 0x810a7888 */
int sndxSynthCreate(void *ctx, void *params, void **outSynth)
{
	int numCh = 2;
	int numGrains = 256;
	int numDecoders = 8;
	int numVoices = 128;
	int numSources = 8;
	int numEnvelopes = 4;
	int numFilters = 4;
	int numVolumes = 1;
	int numSends = 4;
	SndxSynthRackFull *rack;
	SndxSynthVoiceParamIn *voices;
	SndxSynthVoiceRuntimeParam *rtParams;
	SndxSynthVoiceExecState *execStates;
	SndxSynthVoiceState *stateBufA;
	SndxSynthVoiceState *stateBufB;
	SndxAt9Context *at9Ctx = NULL;
	int16_t **scratchBufs = NULL;
	SndxSynthRuntimeDesc *rtDesc;
	uint8_t *vSrc;
	uint8_t *vEnv;
	uint8_t *vVol;
	uint8_t *vFilt;
	uint8_t *vSend;
	uint8_t *rtSrc;
	uint8_t *rtEnvCurve;
	uint8_t *rtEnvTarget;
	uint8_t *rtEnvDur;
	uint8_t *rtVol;
	uint8_t *rtFiltSpec;
	uint8_t *rtFiltMeta;
	uint8_t *rtSendGain;
	uint8_t *rtSendMeta;
	uint8_t *esFiltCoeff;
	uint8_t *esFiltHist;
	uint8_t *esPrevVol;
	uint8_t *esPrevSend;
	int i;

	sndxSasParseGetInt(params, "numChannels", 2, &numCh);
	if (numCh < 2)
		numCh = 2;
	else if (numCh > 8)
		numCh = 8;

	sndxSasParseGetInt(params, "numGrains", 256, &numGrains);
	if (numGrains < 32)
		numGrains = 32;
	else if (numGrains > 2048)
		numGrains = 2048;
	numGrains = sndxRoundUpPow2(numGrains);

	sndxSasParseGetInt(params, "numDecoders", 8, &numDecoders);
	if (numDecoders > 255)
		numDecoders = 255;

	sndxSasParseGetInt(params, "numVoices", 128, &numVoices);
	if (numVoices == 0)
		numVoices = 1;
	else if (numVoices > 1024)
		numVoices = 1024;

	sndxSasParseGetInt(params, "numVoiceSources", 8, &numSources);
	if (numSources == 0)
		numSources = 1;
	else if (numSources > 32)
		numSources = 32;
	numSources = sndxRoundUpPow2(numSources);

	sndxSasParseGetInt(params, "numVoiceEnvelopes", 4, &numEnvelopes);
	if (numEnvelopes == 0)
		numEnvelopes = 1;
	else if (numEnvelopes > 32)
		numEnvelopes = 32;
	numEnvelopes = sndxRoundUpPow2(numEnvelopes);

	sndxSasParseGetInt(params, "numVoiceFilters", 4, &numFilters);
	if (numFilters > 32)
		numFilters = 32;
	numFilters = sndxRoundUpPow2(numFilters);

	sndxSasParseGetInt(params, "numVoiceVolumes", 1, &numVolumes);
	if (numVolumes == 0)
		numVolumes = 1;
	else if (numVolumes > 32)
		numVolumes = 32;
	numVolumes = sndxRoundUpPow2(numVolumes);

	sndxSasParseGetInt(params, "numVoiceSends", 4, &numSends);
	if (numSends == 0)
		numSends = 1;
	else if (numSends > 32)
		numSends = 32;
	numSends = sndxRoundUpPow2(numSends);

	rack = (SndxSynthRackFull *)sndxSasArenaAllocAligned(ctx, 244u, 16u, 1u);
	if (rack != NULL) {
		rack->m_numGrains = (uint16_t)numGrains;
		rack->m_numChannels = (uint8_t)numCh;
		rack->m_numVoices = (uint16_t)numVoices;
		rack->m_numSources = (uint8_t)numSources;
		rack->m_numEnvelopes = (uint8_t)numEnvelopes;
		rack->m_numVolumes = (uint8_t)numVolumes;
		rack->m_numFilters = (uint8_t)numFilters;
		rack->m_numSends = (uint8_t)numSends;
		rack->m_processSlotId = 0u;
		rack->m_processCb = (void *)sndxSynthProcess;
		rack->m_readyFlag = 1u;
	}

	voices = (SndxSynthVoiceParamIn *)sndxSasQueryAlloc(ctx, (unsigned int)(200 * numVoices), 1u);
	vSrc = (uint8_t *)sndxSasQueryAlloc(ctx, (unsigned int)(numVoices * 16 * numSources), 1u);
	vEnv = (uint8_t *)sndxSasQueryAlloc(ctx, (unsigned int)(12 * numVoices * numEnvelopes), 1u);
	vVol = (uint8_t *)sndxSasQueryAlloc(ctx, (unsigned int)(numVoices * numCh * 4 * numVolumes), 1u);
	vFilt = (uint8_t *)sndxSasQueryAlloc(ctx, (unsigned int)(24 * numVoices * numFilters), 1u);
	vSend = (uint8_t *)sndxSasQueryAlloc(ctx, (unsigned int)(numVoices * 8 * numSends), 1u);

	if (voices != NULL) {
		for (i = 0; i < numVoices; ++i) {
			SndxSynthVoiceParamIn *v = &voices[i];
			uint32_t j;
			float *volPtr;

			v->m_owner = rack;
			v->m_voiceId = (uint32_t)i;
			v->m_numSources = (uint8_t)numSources;
			v->m_srcTable = vSrc + (i * numSources) * 16;
			for (j = 0; j < (uint32_t)numSources; ++j) {
				uint8_t *slot = (uint8_t *)v->m_srcTable + j * 16u;
				slot[0] = 0xFFu;
				slot[1] = 1u;
			}
			v->m_envOwner = rack;
			v->m_envId = (uint32_t)i | 0x20000u;
			v->m_numEnvelopes = (uint8_t)numEnvelopes;
			v->m_pitchOwner = rack;
			v->m_pitchId = (uint32_t)i | 0x10000u;
			v->m_pitch = 1.0f;
			v->m_lfoTable = (const SndxSynthLfoEntry *)(vEnv + (i * numEnvelopes) * 12);
			v->m_clipOwner = rack;
			v->m_clipId = (uint32_t)i | 0x40000u;
			v->m_clipEnabled = 0u;
			v->m_clipThresh = 1.0f;
			v->m_clipGain = 1.0f;
			v->m_lfoOwner = rack;
			v->m_lfoId = (uint32_t)i | 0x30000u;
			v->m_gainOwner = rack;
			v->m_gainId = (uint32_t)i | 0x50000u;
			v->m_preGain = 1.0f;
			v->m_postGain = 1.0f;
			v->m_filtOwner = rack;
			v->m_filtId = (uint32_t)i | 0x60000u;
			v->m_numFilters = (uint8_t)numFilters;
			v->m_filtTable = (const SndxSynthFilterEntry *)(vFilt + (i * numFilters) * 24);
			v->m_volOwner = rack;
			v->m_volId = (uint32_t)i | 0x70000u;
			v->m_numVols = (uint8_t)numVolumes;
			v->m_numVolCh = (uint8_t)numCh;
			volPtr = (float *)(vVol + (i * numCh * numVolumes) * 4);
			v->m_volGains = volPtr;
			for (j = 0; j < (uint32_t)(numCh * numVolumes); ++j)
				volPtr[j] = 1.0f;
			v->m_sendOwner = rack;
			v->m_sendId = (uint32_t)i | 0x80000u;
			v->m_sendMask = 1u;
			v->m_numSends = (uint8_t)numSends;
			v->m_sendTable = (const SndxSynthSendEntry *)(vSend + (i * numSends) * 8);
			for (j = 0; j < (uint32_t)numSends; ++j) {
				SndxSynthSendEntry *sSlot = (SndxSynthSendEntry *)v->m_sendTable + j;
				sSlot->m_busIdx = 0u;
				sSlot->m_gain = 1.0f;
			}
		}
	}
	if (rack != NULL)
		rack->m_voices = voices;

	rtParams = (SndxSynthVoiceRuntimeParam *)sndxSasQueryAlloc(ctx, (unsigned int)(100 * numVoices), 1u);
	rtSrc = (uint8_t *)sndxSasQueryAlloc(ctx, (unsigned int)(numVoices * 16 * numSources), 1u);
	rtEnvCurve = (uint8_t *)sndxSasQueryAlloc(ctx, (unsigned int)(numVoices * numEnvelopes), 1u);
	rtEnvTarget = (uint8_t *)sndxSasQueryAlloc(ctx, (unsigned int)(numVoices * numEnvelopes), 1u);
	rtEnvDur = (uint8_t *)sndxSasQueryAlloc(ctx, (unsigned int)(numVoices * 4 * numEnvelopes), 1u);
	rtVol = (uint8_t *)sndxSasQueryAlloc(ctx, (unsigned int)(numVoices * numVolumes * 2 * numCh), 1u);
	rtFiltSpec = (uint8_t *)sndxSasQueryAlloc(ctx, (unsigned int)(10 * numVoices * numFilters), 1u);
	rtFiltMeta = (uint8_t *)sndxSasQueryAlloc(ctx, (unsigned int)(numVoices * 2 * numFilters), 1u);
	rtSendGain = (uint8_t *)sndxSasQueryAlloc(ctx, (unsigned int)(numVoices * 2 * numSends), 1u);
	rtSendMeta = (uint8_t *)sndxSasQueryAlloc(ctx, (unsigned int)(numVoices * 2 * numSends), 1u);

	if (rtParams != NULL) {
		for (i = 0; i < numVoices; ++i) {
			SndxSynthVoiceRuntimeParam *rp = &rtParams[i];
			uint32_t j;
			int16_t *volGains = (int16_t *)(rtVol + (i * numCh * numVolumes) * 2);

			rp->m_segs = rtSrc + (i * numSources) * 16;
			rp->m_lfoCurves = rtEnvCurve + (i * numEnvelopes);
			rp->m_lfoTargets = rtEnvTarget + (i * numEnvelopes);
			rp->m_lfoDurations = (int32_t *)(rtEnvDur + (i * numEnvelopes) * 4);
			rp->m_volGains = volGains;
			rp->m_filtMeta = rtFiltMeta + (i * numFilters) * 2;
			rp->m_filtSpecs = (int16_t *)(rtFiltSpec + (i * numFilters) * 10);
			rp->m_sendMeta = rtSendMeta + (i * numSends) * 2;
			rp->m_sendGains = (int16_t *)(rtSendGain + (i * numSends) * 2);
			rp->m_pitchStepQ14 = 0x4000u;
			for (j = 0; j < (uint32_t)(numCh * numVolumes); ++j)
				volGains[j] = 4096;
			rp->m_preGainQ10 = 1024;
			rp->m_postGainQ10 = 1024;
			rp->m_sendMask = 1u;
			rp->m_sendGains[0] = 4096;
		}
	}
	if (rack != NULL)
		rack->m_rtParams = rtParams;

	execStates = (SndxSynthVoiceExecState *)sndxSasQueryAlloc(ctx, (unsigned int)(168 * numVoices), 1u);
	esFiltCoeff = (uint8_t *)sndxSasQueryAlloc(ctx, (unsigned int)(10 * numVoices * numFilters), 1u);
	esFiltHist = (uint8_t *)sndxSasQueryAlloc(ctx, (unsigned int)(numVoices * 8 * numFilters), 1u);
	esPrevVol = (uint8_t *)sndxSasQueryAlloc(ctx, (unsigned int)(numVoices * numVolumes * 2 * numCh), 1u);
	esPrevSend = (uint8_t *)sndxSasQueryAlloc(ctx, (unsigned int)(numVoices * 2 * numSends), 1u);

	if (execStates != NULL) {
		for (i = 0; i < numVoices; ++i) {
			SndxSynthVoiceExecState *es = &execStates[i];
			es->m_filterCoeffs = (int16_t *)(esFiltCoeff + (i * numFilters) * 10);
			es->m_filterHist = (int16_t *)(esFiltHist + (i * numFilters) * 8);
			es->m_prevVolGains = (int16_t *)(esPrevVol + (i * numCh * numVolumes) * 2);
			es->m_prevSendGains = (int16_t *)(esPrevSend + (i * numSends) * 2);
		}
	}
	if (rack != NULL)
		rack->m_execStates = execStates;

	stateBufA = (SndxSynthVoiceState *)sndxSasQueryAlloc(ctx, (unsigned int)(32 * numVoices), 1u);
	stateBufB = (SndxSynthVoiceState *)sndxSasQueryAlloc(ctx, (unsigned int)(32 * numVoices), 1u);
	if (rack != NULL) {
		rack->m_stateBufs[0] = stateBufA;
		rack->m_stateBufs[1] = stateBufB;
		rack->m_frontBuf = 0u;
	}

	if (numDecoders != 0) {
		unsigned int at9Bytes = 0u;
		int err;

		scratchBufs = (int16_t **)sndxSasQueryAlloc(ctx, (unsigned int)(4 * numDecoders), 1u);
		for (i = 0; i < numDecoders; ++i) {
			int16_t *buf = (int16_t *)sndxSasArenaAllocAligned(ctx, (unsigned int)(2 * numGrains), 256u, 1u);
			if (scratchBufs != NULL)
				scratchBufs[i] = buf;
		}
		err = sndxAt9QuerySize((unsigned int)numDecoders, &at9Bytes);
		if (err < 0)
			return err;
		{
			void *at9Mem = sndxSasQueryAlloc(ctx, at9Bytes, 1u);
			if (sndxSasQueryGetBase(ctx) != NULL) {
				err = sndxAt9Init((unsigned int)numDecoders, (unsigned int)at9Mem, at9Bytes, &at9Ctx);
				if (err < 0)
					return err;
			}
		}
	}

	rtDesc = (SndxSynthRuntimeDesc *)sndxSasQueryAlloc(ctx, 32u, 1u);
	if (rtDesc != NULL && rack != NULL) {
		rtDesc->m_numDecoders = (uint8_t)numDecoders;
		rtDesc->m_numVoices = (uint32_t)numVoices;
		rtDesc->m_numSources = (uint8_t)numSources;
		rtDesc->m_numEnvelopes = (uint8_t)numEnvelopes;
		rtDesc->m_numVolumes = (uint8_t)numVolumes;
		rtDesc->m_numVolCh = (uint8_t)(numCh * numVolumes);
		rtDesc->m_numFilters = (uint8_t)numFilters;
		rtDesc->m_numSends = (uint8_t)numSends;
		rtDesc->m_rtParams = rack->m_rtParams;
		rtDesc->m_execStates = rack->m_execStates;
		rtDesc->m_activeOut = NULL;
		rtDesc->m_at9Ctx = at9Ctx;
		rtDesc->m_scratchBufs = scratchBufs;
		rack->m_runtime = rtDesc;
		rack->m_rtSlotId = 2u;
		rack->m_rtSlotObj = rtDesc;
		rack->m_rtSlotHandle = sndxSasQueryRegister(ctx, rtDesc);
	}

	if (outSynth != NULL)
		*outSynth = rack;
	return 0;
}

/* 0x810a8848 */
int sndxSynthPrepare(SndxSynthRackFull *rack)
{
	uint32_t i;

	sndxBitLockU32(&rack->m_cmdLock, 1u);
	for (i = 0; i < rack->m_numVoices; ++i) {
		SndxSynthVoiceParamIn *v = &rack->m_voices[i];
		SndxSynthVoiceRuntimeParam *rp = &rack->m_rtParams[i];
		uint32_t dirty;

		sndxFxAcquireLock(&v->m_lock);
		dirty = v->m_dirty;
		if (dirty == 0u) {
			rp->m_cmdFlags = 0u;
			sndxFxReleaseLock(&v->m_lock);
			continue;
		}

		uint16_t cmdFlags = 0u;
		if ((dirty & 1u) != 0u) {
			if (rp->m_keyId != v->m_keyId) {
				rp->m_cmdFlags = 0u;
				rp->m_keyId = v->m_keyId;
				rp->m_waveFlags = v->m_waveFlags;
				rp->m_format = v->m_format;
				rp->m_numCh = v->m_numCh;
				rp->m_chIndex = v->m_chIndex;
				rp->m_groupId = v->m_groupId;
				rp->m_outSlot = v->m_outSlot;
				rp->m_configWord = v->m_configWord;
				v->m_prevCmdFlags = 0u;
				sndxSasCopyMem(rp->m_segs, v->m_srcTable, (unsigned int)rack->m_numSources * 16u);
			} else if ((v->m_cmdFlags & 0x40u) != 0u && rp->m_format == v->m_format) {
				sndxSasCopyMem(rp->m_segs, v->m_srcTable, (unsigned int)rack->m_numSources * 16u);
			}
			cmdFlags = (uint16_t)(v->m_prevCmdFlags ^ v->m_cmdFlags);
			v->m_cmdFlags &= 0xFF3Fu;
			v->m_prevCmdFlags = v->m_cmdFlags;
		}

		if ((dirty & 4u) != 0u) {
			float pitch = v->m_pitch;
			if (pitch < 0.0f)
				pitch = 0.0f;
			else if (pitch > 4.0f)
				pitch = 4.0f;
			rp->m_pitchStepQ14 = (uint32_t)sndxReverbClampQ14(pitch);
		}

		if ((dirty & 8u) != 0u) {
			rp->m_envEnabled = v->m_envEnabled;
			rp->m_sustainLevel = v->m_sustainLevel;
			rp->m_envRate[0] = v->m_envAttack;
			rp->m_envRate[1] = v->m_envDecay;
			rp->m_envRate[2] = v->m_envSustainRate;
			rp->m_envRate[3] = v->m_envHold;
			rp->m_envCurve[0] = (uint8_t)v->m_envRelease;
			rp->m_envCurve[1] = (uint8_t)(v->m_envRelease >> 8);
			rp->m_envCurve[2] = (uint8_t)(v->m_envRelease >> 16);
			rp->m_envCurve[3] = (uint8_t)(v->m_envRelease >> 24);
		}

		if ((dirty & 0x10u) != 0u) {
			uint32_t start = (v->m_lfoStartIdx < rack->m_numEnvelopes) ? v->m_lfoStartIdx : rack->m_numEnvelopes;
			uint32_t rem = rack->m_numEnvelopes - start;
			uint32_t count = (v->m_lfoCount < rem) ? v->m_lfoCount : rem;
			uint32_t j;
			rp->m_lfoStartIdx = (uint8_t)start;
			rp->m_lfoCount = (uint8_t)count;
			for (j = 0; j < start + count; ++j) {
				const SndxSynthLfoEntry *src = &v->m_lfoTable[j];
				float lvl = src->m_level;
				if (lvl < 0.0f)
					lvl = 0.0f;
				else if (lvl > 1.0f)
					lvl = 1.0f;
				rp->m_lfoCurves[j] = (uint8_t)src->m_curve;
				rp->m_lfoTargets[j] = (uint8_t)(lvl * 128.0f);
				rp->m_lfoDurations[j] = src->m_duration;
			}
		}

		if ((dirty & 0x20u) != 0u) {
			float thr = v->m_clipThresh;
			float gn = v->m_clipGain;
			if (thr < 0.0f)
				thr = 0.0f;
			else if (thr > 31.0f)
				thr = 31.0f;
			if (gn < 0.0f)
				gn = 0.0f;
			else if (gn > 7.0f)
				gn = 7.0f;
			rp->m_clipEnabled = v->m_clipEnabled;
			rp->m_clipThresh = sndxSynthClampI16(thr * 1024.0f);
			rp->m_clipGain = sndxSynthClampI16(gn * 4096.0f);
		}

		if ((dirty & 0x40u) != 0u) {
			float pre = v->m_preGain;
			float post = v->m_postGain;
			if (pre < 0.0f)
				pre = 0.0f;
			else if (pre > 31.0f)
				pre = 31.0f;
			if (post < 0.0f)
				post = 0.0f;
			else if (post > 31.0f)
				post = 31.0f;
			rp->m_preGainQ10 = sndxSynthClampI16(pre * 1024.0f);
			rp->m_postGainQ10 = sndxSynthClampI16(post * 1024.0f);
		}

		if ((dirty & 0x80u) != 0u) {
			uint32_t mask = v->m_filtMask & ((1u << rack->m_numFilters) - 1u);
			uint8_t *meta = rp->m_filtMeta;
			int16_t *spec = rp->m_filtSpecs;
			const SndxSynthFilterEntry *src = v->m_filtTable;
			rp->m_filtMask = mask;
			while (mask != 0u) {
				if ((mask & 1u) != 0u) {
					meta[0] = src->m_type;
					meta[1] = src->m_stage;
					if (src->m_type == 11u) {
						spec[0] = sndxSynthClampI16(src->m_coeff[0] * 4096.0f);
						spec[1] = sndxSynthClampI16(src->m_coeff[1] * 4096.0f);
						spec[2] = sndxSynthClampI16(src->m_coeff[2] * 4096.0f);
						spec[3] = sndxSynthClampI16(src->m_coeff[3] * 4096.0f);
						spec[4] = sndxSynthClampI16(src->m_coeff[4] * 4096.0f);
					} else {
						spec[0] = (int16_t)sndxFxSaturate16((int32_t)src->m_coeff[0]);
						spec[1] = sndxSynthClampI16(src->m_coeff[1] * 16384.0f);
						spec[2] = sndxSynthClampI16(src->m_coeff[2] * 4096.0f);
						spec[3] = 0;
						spec[4] = 0;
					}
				}
				mask >>= 1;
				meta += 2;
				spec += 5;
				++src;
			}
			cmdFlags |= 0x80u;
		}

		if ((dirty & 0x100u) != 0u) {
			uint32_t cnt = (uint32_t)v->m_numVols * v->m_numVolCh;
			uint32_t j;
			for (j = 0; j < cnt; ++j)
				rp->m_volGains[j] = sndxSynthClampI16(v->m_volGains[j] * 4096.0f);
		}

		if ((dirty & 0x200u) != 0u) {
			uint32_t mask = v->m_sendMask & ((1u << rack->m_numSends) - 1u);
			uint8_t *meta = rp->m_sendMeta;
			int16_t *gain = rp->m_sendGains;
			const SndxSynthSendEntry *src = v->m_sendTable;
			rp->m_sendMask = mask;
			while (mask != 0u) {
				if ((mask & 1u) != 0u) {
					meta[0] = src->m_busIdx;
					meta[1] = src->m_volIdx;
					*gain = sndxSynthClampI16(src->m_gain * 4096.0f);
				}
				mask >>= 1;
				meta += 2;
				++gain;
				++src;
			}
		}

		rp->m_cmdFlags = cmdFlags;
		v->m_dirty = 0u;
		sndxFxReleaseLock(&v->m_lock);
	}
	sndxBitUnlockU32(&rack->m_cmdLock, 1u);
	return 0;
}

/* 0x810a92b8 */
int sndxSynthProcess(void *dspObj, void *execArg)
{
	SndxFxDspCommon *dsp = (SndxFxDspCommon *)dspObj;
	SndxFxExecArg *arg = (SndxFxExecArg *)execArg;
	SndxSynthRuntimeDesc *rt = (SndxSynthRuntimeDesc *)arg->m_param;
	uint32_t busActiveMask[8];
	uint32_t numVoices = rt->m_numVoices;
	uint32_t numSamples = dsp->m_numSamples;
	uint32_t numCh = dsp->m_numCh;
	uint32_t numBuses = dsp->m_numBuses;
	SndxAt9Job at9JobsPri[8];
	SndxAt9Job at9JobsSec[8];
	uint32_t numJobsPri = 0u;
	uint32_t numJobsSec = 0u;
	int16_t scratchPcm[512];
	int16_t outPcm[512];
	uint32_t i;

	sndxSasZeroMem(busActiveMask, sizeof(busActiveMask));

	for (i = 0; i < numVoices; ++i) {
		SndxSynthVoiceRuntimeParam *rp = &rt->m_rtParams[i];
		SndxSynthVoiceExecState *es = &rt->m_execStates[i];
		SndxSynthVoiceState *outState = &rt->m_activeOut[i];
		uint16_t cmd = rp->m_cmdFlags;

		if (es->m_flags == 0u && es->m_keyId == rp->m_keyId) {
			outState->m_status = 0u;
			outState->m_keyId = rp->m_keyId;
			continue;
		}

		if (rp->m_keyId != es->m_keyId) {
			es->m_keyId = rp->m_keyId;
			if ((cmd & 8u) != 0u) {
				outState->m_status = 0u;
				outState->m_keyId = rp->m_keyId;
				continue;
			}
			es->m_flags = 1u;
			es->m_ctrlFlags = 2u;
			es->m_segIdx = 0u;
			es->m_loopIter = 0u;
			es->m_segSamplePos = 0u;
			es->m_segBytePos = 0u;
			es->m_oscOrLfsr = 0u;
			es->m_at9Job = NULL;
			es->m_histWord = 0u;
			es->m_carryCount = 0u;
			es->m_resamplePhase = 0u;
			sndxSasZeroMem(es->m_resampleCarry, sizeof(es->m_resampleCarry));
			es->m_envStage = 0u;
			es->m_totalSamples = 0u;
			es->m_totalBytes = 0u;
			es->m_envLevel = (rp->m_envEnabled != 0u) ? 0 : 0x40000000;
			es->m_lfoSegIdx = 0u;
			es->m_lfoPos = 0u;
			es->m_lfoPrevVal = 0u;
			es->m_envGainQ14 = (rp->m_lfoStartIdx > 0u) ? 0u : 0x4000u;
			es->m_peakMax = 0;
			es->m_peakIdx = -1;
			es->m_filterMask = 0u;
			sndxSasCopyMem(es->m_prevVolGains, rp->m_volGains, (unsigned int)rt->m_numVolCh * 2u);
			sndxSasCopyMem(es->m_prevSendGains, rp->m_sendGains, (unsigned int)rt->m_numSends * 2u);
		}

		if (cmd != 0u) {
			if ((es->m_flags & 4u) != 0u) {
				if ((cmd & 0x20u) != 0u) {
					es->m_flags &= (uint16_t)~4u;
					es->m_ctrlFlags |= 0x20u;
				}
			} else if ((cmd & 0x10u) != 0u) {
				if ((es->m_ctrlFlags & 2u) != 0u)
					es->m_flags |= 4u;
				else
					es->m_ctrlFlags |= 0x10u;
			}
			if ((cmd & 4u) != 0u && (es->m_flags & 8u) == 0u) {
				es->m_flags |= 8u;
				if (rp->m_envEnabled != 0u || rp->m_lfoCount != 0u)
					es->m_ctrlFlags |= 4u;
				else
					es->m_ctrlFlags |= 8u;
			}
			if ((cmd & 8u) != 0u && (es->m_flags & 0x10u) == 0u)
				es->m_ctrlFlags |= 8u;
			if ((cmd & 0x100u) != 0u) {
				es->m_peakIdx = 0;
				sndxSasZeroMem(es->m_peakHist, sizeof(es->m_peakHist));
			}
		}

		if (rp->m_format == 66u) {
			if ((es->m_ctrlFlags & 8u) != 0u) {
				numJobsSec = sndxAt9BuildJob((const SndxVoiceFrame *)dsp, (const SndxVoiceBank *)rt,
							     (const SndxWaveDesc *)rp, (SndxVoiceJobState *)es,
							     at9JobsSec, numJobsSec);
			} else if ((es->m_flags & 4u) == 0u) {
				numJobsPri = sndxAt9BuildJob((const SndxVoiceFrame *)dsp, (const SndxVoiceBank *)rt,
							     (const SndxWaveDesc *)rp, (SndxVoiceJobState *)es,
							     at9JobsPri, numJobsPri);
			}
		}
	}

	if (numJobsSec != 0u) {
		sndxAt9DecodeBatch(rt->m_at9Ctx, at9JobsSec, numJobsSec);
		sndxAt9DummyReset();
	}
	if (numJobsPri != 0u) {
		sndxAt9DecodeBatch(rt->m_at9Ctx, at9JobsPri, numJobsPri);
		sndxAt9DummyReset();
	}

	for (i = 0; i < numVoices; ++i) {
		SndxSynthVoiceRuntimeParam *rp = &rt->m_rtParams[i];
		SndxSynthVoiceExecState *es = &rt->m_execStates[i];
		SndxSynthVoiceState *outState = &rt->m_activeOut[i];
		int16_t *voiceBuf = outPcm;
		uint32_t j;

		if (es->m_flags == 0u)
			continue;

		if (rp->m_format == 66u && (es->m_flags & 4u) == 0u) {
			voiceBuf = sndxAt9FinishJob((const SndxVoiceFrame *)dsp, (const SndxVoiceBank *)rt,
						    (const SndxWaveDesc *)rp, (SndxVoiceJobState *)es);
		} else if ((es->m_flags & 4u) != 0u) {
			sndxSasZeroMem(voiceBuf, numSamples * 2u);
		} else {
			sndxVoiceDecodeAndResample((const SndxVoiceFrame *)dsp, (const SndxVoiceBank *)rt,
						   (const SndxWaveDesc *)rp, (SndxVoiceState *)es,
						   scratchPcm, voiceBuf);
		}

		if ((es->m_flags & 4u) == 0u) {
			if (rp->m_envEnabled != 0u)
				sndxVoiceEnvelopeProcess((const SndxVoiceFrame *)dsp, (const SndxVoiceParam *)rp,
							 (SndxVoiceState *)es, voiceBuf);
			if (rp->m_lfoStartIdx != 0u || rp->m_lfoCount != 0u)
				sndxVoiceLfoProcess((const SndxVoiceFrame *)dsp, (const SndxVoiceParam *)rp,
						    (SndxVoiceState *)es, voiceBuf);
		}

		if (rp->m_preGainQ10 != 1024) {
			for (j = 0; j < numSamples; ++j)
				voiceBuf[j] = (int16_t)sndxFxSaturate16(((int32_t)voiceBuf[j] * rp->m_preGainQ10) >> 10);
		}

		if (rp->m_filtMask != 0u)
			sndxVoiceBiquadProcess((const SndxVoiceFrame *)dsp, (const SndxVoiceParam *)rp,
					       (SndxVoiceState *)es, 0, voiceBuf, voiceBuf);

		if (rp->m_postGainQ10 != 1024) {
			for (j = 0; j < numSamples; ++j)
				voiceBuf[j] = (int16_t)sndxFxSaturate16(((int32_t)voiceBuf[j] * rp->m_postGainQ10) >> 10);
		}

		if ((rp->m_clipEnabled & 1u) != 0u) {
			for (j = 0; j < numSamples; ++j)
				voiceBuf[j] = (int16_t)sndxAt9SoftClip(
					(const SndxFxDspCommon *)dsp, (const SndxAt9SoftClipState *)rp,
					(const SndxFxExecParam *)es, &voiceBuf[j]);
		}

		if ((es->m_ctrlFlags & 8u) != 0u) {
			int32_t ramp = 0x10000000;
			for (j = 0; j < 32u && j < numSamples; ++j) {
				voiceBuf[j] = (int16_t)(((ramp >> 16) * voiceBuf[j]) >> 12);
				ramp -= 0x800000;
			}
			for (j = 32u; j < numSamples; ++j)
				voiceBuf[j] = 0;
		}
		if ((es->m_ctrlFlags & 0x10u) != 0u && numSamples >= 32u) {
			int32_t ramp = 0x10000000;
			for (j = 0; j < 32u; ++j) {
				voiceBuf[numSamples - 32u + j] = (int16_t)(((ramp >> 16) * voiceBuf[numSamples - 32u + j]) >> 12);
				ramp -= 0x800000;
			}
		}
		if ((es->m_ctrlFlags & 0x20u) != 0u) {
			int32_t ramp = 0;
			for (j = 0; j < 32u && j < numSamples; ++j) {
				voiceBuf[j] = (int16_t)(((ramp >> 16) * voiceBuf[j]) >> 12);
				ramp += 0x800000;
			}
		}

		if (es->m_peakIdx >= 0) {
			int16_t peak = 0;
			for (j = 0; j < numSamples; ++j) {
				int32_t absVal = (voiceBuf[j] < 0) ? -voiceBuf[j] : voiceBuf[j];
				if (absVal > peak)
					peak = (int16_t)absVal;
			}
			es->m_peakHist[(uint8_t)es->m_peakIdx] = peak;
			es->m_peakIdx = (int8_t)((es->m_peakIdx + 1) & 7);
			peak = 0;
			for (j = 0; j < 8u; ++j) {
				if (es->m_peakHist[j] > peak)
					peak = es->m_peakHist[j];
			}
			es->m_peakMax = peak;
		}

		for (j = 0; j < rt->m_numSends; ++j) {
			int16_t *sendBuf = voiceBuf;
			if (rp->m_filtMask != 0u) {
				if (sndxVoiceBiquadProcess((const SndxVoiceFrame *)dsp, (const SndxVoiceParam *)rp,
							   (SndxVoiceState *)es, (int)(j + 1u),
							   voiceBuf, scratchPcm) != 0) {
					sendBuf = scratchPcm;
				}
			}
			if ((rp->m_sendMask & (1u << j)) != 0u) {
				uint8_t busIdx = rp->m_sendMeta[j * 2u];
				uint8_t volIdx = rp->m_sendMeta[j * 2u + 1u];
				if (busIdx < numBuses && volIdx < rt->m_numVolumes) {
					uint32_t wordIdx = busIdx >> 5;
					uint32_t bit = 1u << (busIdx & 0x1Fu);
					int active = (busActiveMask[wordIdx] & bit) != 0u;
					uint32_t ch;
					for (ch = 0; ch < numCh; ++ch) {
						int32_t *dst = dsp->m_busPtrs[busIdx * numCh + ch];
						int32_t curG;
						int32_t prevG;
						uint32_t k;
						if (dst == NULL)
							continue;
						curG = (rp->m_volGains[volIdx * numCh + ch] * rp->m_sendGains[j]) >> 12;
						prevG = (es->m_prevVolGains[volIdx * numCh + ch] * es->m_prevSendGains[j]) >> 12;
						if (curG == prevG) {
							if (active) {
								for (k = 0; k < numSamples; ++k)
									dst[k] += (sendBuf[k] * curG) >> 12;
							} else {
								for (k = 0; k < numSamples; ++k)
									dst[k] = (sendBuf[k] * curG) >> 12;
							}
						} else {
							int32_t gAcc = prevG << 16;
							int32_t gStep = ((curG << 16) - gAcc) / (int32_t)numSamples;
							if (active) {
								for (k = 0; k < numSamples; ++k) {
									dst[k] += (sendBuf[k] * (gAcc >> 16)) >> 12;
									gAcc += gStep;
								}
							} else {
								for (k = 0; k < numSamples; ++k) {
									dst[k] = (sendBuf[k] * (gAcc >> 16)) >> 12;
									gAcc += gStep;
								}
							}
						}
					}
					busActiveMask[wordIdx] |= bit;
				}
			}
			es->m_prevSendGains[j] = rp->m_sendGains[j];
		}

		sndxSasCopyMem(es->m_prevVolGains, rp->m_volGains, (unsigned int)rt->m_numVolCh * 2u);
		if ((es->m_ctrlFlags & 0x10u) != 0u)
			es->m_flags = (uint16_t)((es->m_flags & 0xFFF9u) | 4u);
		if ((es->m_ctrlFlags & 8u) != 0u)
			es->m_flags = 0u;

		outState->m_status = es->m_flags;
		outState->m_keyId = rp->m_keyId;
		outState->m_pitch = (uint16_t)es->m_peakMax;
		outState->m_pitchAlign = (uint16_t)es->m_errorCode;
		outState->m_envStage = es->m_segIdx;
		outState->m_frameTag = es->m_segSamplePos;
		outState->m_phaseInfo = es->m_totalSamples;
		outState->m_samplePos = es->m_totalBytes;
		outState->m_envLevel = es->m_envGainQ14;
		es->m_ctrlFlags = 0u;
	}

	for (i = 0; i < numBuses; ++i) {
		if ((busActiveMask[i >> 5] & (1u << (i & 0x1Fu))) == 0u) {
			uint32_t ch;
			for (ch = 0; ch < numCh; ++ch) {
				int32_t *dst = dsp->m_busPtrs[i * numCh + ch];
				if (dst != NULL)
					sndxSasZeroMem(dst, numSamples * 4u);
			}
		}
	}
	return 0;
}
