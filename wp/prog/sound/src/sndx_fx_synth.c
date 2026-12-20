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

/* 0x810aa66c */
int sndxReverbReset(SndxReverbState *rev)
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
		sndxReverbReset(rev);
	}
	if (outState != NULL)
		*outState = rev;
	return 0;
}
