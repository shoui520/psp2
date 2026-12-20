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
extern void sndxSynthRackInit(void *ctx, void *params, void *obj, int count);
extern void sndxReverbInputInit(void *ctx, void *params, void *obj, int flags);
extern void sndxReverbDelayInit(void *ctx, void *params, void *obj, int flags);
extern void sndxSasSetStage(void *stage, void *params);
extern void sndxSynthTermSub(void *sub, int mode, int flags);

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
	sndxSynthRackInit(ctx, params, rev, 104);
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
	sndxReverbInputInit(ctx, params, inputObj, 0);
	if (rev != NULL) {
		rev->m_inputObj = inputObj;
		rev->m_inputSlotId = 0u;
		rev->m_inputSlotObj = inputObj;
		rev->m_inputSlotHandle = sndxSasQueryRegister(ctx, inputObj, 0u);
	}
	SndxReverbDelayObj *delayObj = (SndxReverbDelayObj *)sndxSasQueryAlloc(ctx, 148u, 1u);
	void *delayBuf = sndxSasArenaAllocAligned(ctx, bufBytes, 16u, 1u);
	sndxReverbDelayInit(ctx, params, delayObj, 0);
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

extern void sndxFxCommonInit(void *state, void *params, void *ctrl, int offset);
extern void sndxFxCommonReset(void *ctrl, void *paramObj, void *dspObj);
extern void sndxFxCommonPrepare(void *ctrl, void *dspObj);
extern void sndxFxParamObjInit(void *ctx, void *params, void *obj, int flags);
extern void sndxFxDspObjInit(void *ctx, void *params, void *obj, int flags);
extern float sndxCalcDbToLinear(float db, float minDb);
extern float sndxCalcLogFast(float x);
extern void sndxEqProcess(void);
extern void sndxGainProcess(void);
extern void sndxCompProcess(void);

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
