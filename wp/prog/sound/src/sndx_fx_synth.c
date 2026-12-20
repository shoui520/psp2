#include "sndx_helpers.h"

#include <stddef.h>
#include <stdint.h>

extern int sndxSasLogError(int code, const char *fmt, ...);
extern void sndxSasZeroMem(void *dst, unsigned int size);
extern void *sndxSasArenaAllocAligned(void *ctx, unsigned int size,
				      unsigned int align, unsigned int zero);
extern void *sndxSasQueryAlloc(void *ctx, unsigned int size, unsigned int zero);
extern int sndxSasParseGetInt(void *query, const char *name, int defVal, int *out);
extern int sndxSasQueryRegister(void *ctx, void *obj, unsigned int id);
extern void sndxSasSetStage(void *stage, void *params);
extern int sndxSynthTermSub(void *sub, int *outMem, int *outSize);
extern float sndxCalcDbToLinear(float db, float minDb);
extern float sndxCalcLogFast(float x);
extern void sndxEqProcess(void);
extern void sndxGainProcess(void);
extern void sndxCompProcess(void);
extern void sndxDelayProcess(void);
extern void sndxChorusProcess(void);
extern void sndxDistProcess(void);
extern void sndxDecimProcess(void);
extern void sndxThruProcess(void);
extern void sndxMatrixProcess(void);
extern void sndxLimiterProcess(void);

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
		rev->m_inputSlotHandle = sndxSasQueryRegister(ctx, inputObj, 0u);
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
		rev->m_delaySlotHandle = sndxSasQueryRegister(ctx, delayObj, 2u);
		sndxReverbResetInline(rev);
	}
	if (outState != NULL)
		*outState = rev;
	return 0;
}

extern void sndxEqProcess(void);
extern void sndxGainProcess(void);
extern void sndxCompProcess(void);
extern void sndxDelayProcess(void);
extern void sndxChorusProcess(void);
extern void sndxDistProcess(void);
extern void sndxDecimProcess(void);
extern void sndxThruProcess(void);
extern void sndxMatrixProcess(void);
extern void sndxLimiterProcess(void);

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
		eq->m_paramSlotHandle = sndxSasQueryRegister(ctx, paramObj, 0u);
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
		eq->m_dspSlotHandle = sndxSasQueryRegister(ctx, dspObj, 2u);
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
		gain->m_paramSlotHandle = sndxSasQueryRegister(ctx, paramObj, 0u);
	}
	void *dspObj = sndxSasQueryAlloc(ctx, 16u, 1u);
	sndxFxDspObjInit(ctx, params, dspObj, 0);
	if (gain != NULL) {
		gain->m_dspObj = dspObj;
		gain->m_dspSlotId = 2u;
		gain->m_dspSlotObj = dspObj;
		gain->m_dspSlotHandle = sndxSasQueryRegister(ctx, dspObj, 2u);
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
		comp->m_paramSlotHandle = sndxSasQueryRegister(ctx, paramObj, 0u);
	}
	void *dspObj = sndxSasQueryAlloc(ctx, 16u, 1u);
	sndxFxDspObjInit(ctx, params, dspObj, 0);
	if (comp != NULL) {
		comp->m_dspObj = dspObj;
		comp->m_dspSlotId = 2u;
		comp->m_dspSlotObj = dspObj;
		comp->m_dspSlotHandle = sndxSasQueryRegister(ctx, dspObj, 2u);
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
		delay->m_paramSlotHandle = sndxSasQueryRegister(ctx, paramObj, 0u);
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
		delay->m_dspSlotHandle = sndxSasQueryRegister(ctx, dspObj, 2u);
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
		chorus->m_paramSlotHandle = sndxSasQueryRegister(ctx, paramObj, 0u);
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
		chorus->m_dspSlotHandle = sndxSasQueryRegister(ctx, dspObj, 2u);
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
		dist->m_paramSlotHandle = sndxSasQueryRegister(ctx, paramObj, 0u);
	}
	void *dspObj = sndxSasQueryAlloc(ctx, 12u, 1u);
	sndxFxDspObjInit(ctx, params, dspObj, 0);
	if (dist != NULL) {
		dist->m_dspObj = dspObj;
		dist->m_dspSlotId = 2u;
		dist->m_dspSlotObj = dspObj;
		dist->m_dspSlotHandle = sndxSasQueryRegister(ctx, dspObj, 2u);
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
		decim->m_paramSlotHandle = sndxSasQueryRegister(ctx, paramObj, 0u);
	}
	void *dspObj = sndxSasQueryAlloc(ctx, 12u, 1u);
	sndxFxDspObjInit(ctx, params, dspObj, 0);
	if (decim != NULL) {
		decim->m_dspObj = dspObj;
		decim->m_dspSlotId = 2u;
		decim->m_dspSlotObj = dspObj;
		decim->m_dspSlotHandle = sndxSasQueryRegister(ctx, dspObj, 2u);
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
		thru->m_paramSlotHandle = sndxSasQueryRegister(ctx, paramObj, 0u);
	}
	void *dspObj = sndxSasQueryAlloc(ctx, 12u, 1u);
	sndxFxDspObjInit(ctx, params, dspObj, 0);
	if (thru != NULL) {
		thru->m_dspObj = dspObj;
		thru->m_dspSlotId = 2u;
		thru->m_dspSlotObj = dspObj;
		thru->m_dspSlotHandle = sndxSasQueryRegister(ctx, dspObj, 2u);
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
		matrix->m_paramSlotHandle = sndxSasQueryRegister(ctx, paramObj, 0u);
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
		matrix->m_dspSlotHandle = sndxSasQueryRegister(ctx, dspObj, 2u);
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
		lim->m_paramSlotHandle = sndxSasQueryRegister(ctx, paramObj, 0u);
	}
	void *dspObj = sndxSasQueryAlloc(ctx, 16u, 1u);
	sndxFxDspObjInit(ctx, params, dspObj, 0);
	if (lim != NULL) {
		lim->m_dspObj = dspObj;
		lim->m_dspSlotId = 1u;
		lim->m_dspSlotObj = dspObj;
		lim->m_dspSlotHandle = sndxSasQueryRegister(ctx, dspObj, 1u);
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
