#include <stdarg.h>
#include <stdint.h>
#include <stddef.h>

#include "../inc/sndx_helpers.h"
#include "../inc/sndx_system.h"

#define SNDX_PLAYER_WAVE_FILE "c:/projects/sndx_systems/source/sndx/sndx_player_wave.c"

extern unsigned int g_sndxApiFlags;
extern int g_sndxLogErrState;

extern void sndxMemZero(void *dst, unsigned int size);
extern int sndxLogOutput(int flags, int level, int err, const char *file,
			 int line, const char *fmt, va_list ap);
extern int sndxWaveTimerInit(void *timer, unsigned int flags,
			     int (*cb)(void *), void *arg);
extern int sndxWaveTimerStop(void *timer);
extern int sndxStreamReleaseHandle(void *streamBuf);
extern int sndxEngineVoiceRelease(void *engineVoice);
extern int sndxEngineVoiceCommand(void *engineVoice, int flags, const void *cmd);
extern unsigned long long sndxEngineVoiceGetSamples(void *engineVoice);
extern int sndxStreamPeekChunk(void *streamBuf, void *info);
extern int sndxStreamConsumeChunk(void *streamBuf, unsigned int bytes);
extern int sndxStreamAdvancePos(void *streamBuf, unsigned int bytes);
struct SndxWaveVoice;
int sndxWaveSetupMemory(struct SndxWaveVoice *voice, unsigned int waveIndex,
			unsigned int gainA, unsigned int gainB);
extern const void *sndxResourceGetWave(const void *resource, unsigned int index);
extern int sndxResourceFindSubData(const void *resource, const void *ptr);
extern const void *sndxResourceGetBussFxSection(const void *resource);
extern int sndxStreamAcquireHandle(int resHandle, unsigned int segOffset,
				   unsigned int segSize, void **outStream);
extern int sndxStreamConfigure(void *streamPtr, unsigned int align, unsigned int unitSize);
extern int sndxStreamSetCrypto(void *streamPtr, unsigned int unused, uint64_t key,
			       unsigned int paramA, unsigned int paramB);
extern int sndxStreamPushFileSection(void *streamPtr, const char *path, uint64_t fileOff,
				     unsigned int fileSize, unsigned char flag,
				     unsigned int sampleOff, unsigned int sampleCount);
extern int sndxStreamMarkReady(void *streamPtr);
extern void sndxVoiceSetParam(void *voiceParams, int paramId, int value);
extern int sndxStreamGetError(void *streamBuf);
extern int sndxStreamIsClosing(void *streamBuf);
extern int sndxStreamHasPool(void *streamBuf);
extern int sndxStreamBindPool(void *streamBuf, unsigned int poolId, int flag);
extern int sndxStreamPeekRegion(void *streamBuf, int a, int b, int *outHasData);
extern const void *sndxResourceFindSubDataWithDefault(void *res, unsigned int off, const void *def);
extern int sndxResourceGetRefCount(int handle);
extern int sndxEngineVoiceStart(void *engineVoice, const void *startParam, unsigned int channels);
extern int sndxWaveStartMemory(void *voice, const void *data);
extern unsigned int sndxEngineVoiceGetStatus(void *engineVoice);
extern int sndxStreamIsDone(void *streamBuf);
extern void sndxStreamResetState(void *streamBuf);
extern int sndxStreamHasPending(void *streamBuf);
extern float sndxEngineVoiceGetLevel(void *engineVoice);
extern int sndxEngineVoiceEvent(void *engineVoice, int eventType);
extern void sndxPlayerPostUpdate(void *voice, void *outState);
extern int sndxPlayerNodeFree(void *voice);
extern int sndxVoiceGetParam(const void *state, int id);
extern float sndxCalcGainScale(int pitch);
extern void sndxCalcChannelVolumes(const void *ctx, unsigned int ch, void *outVols);
extern void sndxWaveTimerStart(void *timer);

typedef struct SndxWaveInstanceRef {
	unsigned int m_handle;
	unsigned char m_stateBytes[0x1B8 - 4];
	float m_startRatio;
	unsigned char m_tailBytes[0x278 - 0x1BC];
	void *m_streamBuf;
} SndxWaveInstanceRef;

typedef struct SndxWaveVoice {
	SndxWaveInstanceRef *m_instance;
	unsigned char m_baseState[0x54];
	int m_streamHandle;
	unsigned char m_voiceState[0xB8];
	unsigned int m_engineVoice[0x68 / 4];
	struct SndxWaveVoice *m_self;
	unsigned int m_timer[6];
	void *m_streamBuf;
	unsigned char m_waveType;
	unsigned char m_waveFormat;
	unsigned char m_channels;
	unsigned char m_stateFlags;
	void *m_sampleData;
	void *m_loopData;
	unsigned char m_frameGroupSize;
	unsigned char m_groupReserved[3];
	unsigned short m_frameSamplesA;
	unsigned short m_frameSamplesB;
	unsigned short m_samplesPerBlock;
	unsigned short m_frameAlign;
	unsigned short m_bytesPerBlock;
	unsigned short m_blockAlign;
	signed char m_codecIndex;
	unsigned char m_codecFlags[3];
	unsigned short m_pitchA;
	unsigned short m_pitchB;
	unsigned char m_notifyType;
	unsigned char m_notifyCount;
	unsigned int m_notifyParams[4];
	void *m_loopStartPtr;
	void *m_loopEndPtr;
	int m_loopStartSample;
	int m_loopEndSample;
	unsigned int m_configData[2];
	unsigned char m_streamContext[0x80];
	void *m_tailPtrs[3];
	unsigned long long m_consumedSamples;
} SndxWaveVoice;

typedef struct SndxWaveSetupParam {
	unsigned int m_header[5];
	int m_waveType;
	union {
		unsigned int m_memoryParam;
		struct {
			unsigned char m_format;
			unsigned char m_channels;
			unsigned short m_reserved;
		} m_stream;
	} m_spec;
	unsigned int m_sampleRate;
	unsigned int m_configDataA;
	unsigned int m_configDataB;
} SndxWaveSetupParam;

typedef struct SndxStreamChunkInfo {
	unsigned char m_ready;
	unsigned char m_eof;
	unsigned char m_flags[2];
	void *m_data;
	unsigned int m_size;
	unsigned int m_offset;
	unsigned int m_endOffset;
	unsigned int m_loopEnd;
	unsigned int m_loopStart;
} SndxStreamChunkInfo;

typedef struct SndxWaveVoiceCmd {
	unsigned int m_op;
	unsigned int m_format;
	unsigned int m_configA;
	unsigned int m_configB;
	void *m_data;
	unsigned int m_byteSize;
	unsigned int m_sampleCount;
	unsigned int m_skipSamples;
	unsigned char m_isEnd;
	unsigned char m_isValid;
	unsigned short m_streamFlag;
	unsigned int m_bodyWords[51];
	unsigned int m_finalFlag;
} SndxWaveVoiceCmd;

/* 0x810951a4 */
int sndxWaveLogError(int err, const char *file, int line, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	if ((g_sndxApiFlags & 1u) != 0 || g_sndxLogErrState != 0)
		sndxLogOutput(0, 1, err, file, line, fmt, ap);
	va_end(ap);
	return err;
}

/* 0x810952b4 */
int sndxWaveAlignLoopSamples(SndxWaveVoice *voice)
{
	unsigned int spb = voice->m_samplesPerBlock;
	unsigned int start =
		(((unsigned int)voice->m_loopStartPtr + spb - 1u) / spb) * spb;
	unsigned int end =
		(((unsigned int)voice->m_loopEndPtr + spb - 1u) / spb) * spb;
	int loopStart = voice->m_loopStartSample;
	int loopEnd = voice->m_loopEndSample;

	voice->m_loopStartPtr = (void *)start;
	voice->m_loopEndPtr = (void *)end;
	if (loopStart < 0 || loopStart >= loopEnd) {
		loopStart = -1;
		loopEnd = -1;
	} else {
		loopStart = (int)(((unsigned int)loopStart / spb) * spb);
		loopEnd = (int)((((unsigned int)loopEnd + spb - 1u) / spb) * spb);
	}
	voice->m_loopStartSample = loopStart;
	voice->m_loopEndSample = loopEnd;
	return 0;
}

/* 0x8109532c */
int sndxWaveSetupStream(SndxWaveVoice *voice)
{
	unsigned char fmt = voice->m_waveFormat;
	unsigned short spb;
	unsigned short bpb;
	unsigned short group;

	switch (fmt) {
	case 0:
	case 1:
		bpb = voice->m_channels;
		spb = 1u;
		group = voice->m_frameGroupSize;
		break;
	case 4:
	case 5:
		bpb = (unsigned short)(voice->m_channels * 2u);
		spb = 1u;
		group = voice->m_frameGroupSize;
		break;
	case 8:
	case 9:
		bpb = (unsigned short)(voice->m_channels * 3u);
		spb = 1u;
		group = voice->m_frameGroupSize;
		break;
	case 12:
	case 13:
	case 16:
	case 17:
		bpb = (unsigned short)(voice->m_channels * 4u);
		spb = 1u;
		group = voice->m_frameGroupSize;
		break;
	case 32:
	case 33:
		voice->m_bytesPerBlock = (unsigned short)(voice->m_channels * 16u);
		voice->m_samplesPerBlock = 28u;
		sndxWaveAlignLoopSamples(voice);
		bpb = voice->m_bytesPerBlock;
		spb = voice->m_samplesPerBlock;
		group = voice->m_frameGroupSize;
		break;
	case 34:
		voice->m_bytesPerBlock = (unsigned short)(voice->m_channels * 4u);
		voice->m_samplesPerBlock = 6u;
		sndxWaveAlignLoopSamples(voice);
		bpb = voice->m_bytesPerBlock;
		spb = voice->m_samplesPerBlock;
		group = voice->m_frameGroupSize;
		break;
	case 40:
	case 48:
	case 49:
	case 50:
	case 51:
	case 52:
	case 53:
		bpb = voice->m_bytesPerBlock;
		spb = voice->m_samplesPerBlock;
		group = voice->m_frameGroupSize;
		break;
	case 66: {
		unsigned int cfg = voice->m_configData[0];
		if ((cfg >> 24) != 0xFEu)
			return sndxWaveLogError(-8, SNDX_PLAYER_WAVE_FILE, 239,
						"Invalid ATRAC9 configure data (%08X)\n", cfg);
		group = (unsigned short)(1u << ((cfg >> 3) & 3u));
		voice->m_frameGroupSize = (unsigned char)group;
		voice->m_frameSamplesA = 256u;
		voice->m_frameSamplesB = 256u;
		voice->m_samplesPerBlock = 256u;
		bpb = (unsigned short)(((cfg >> 5) & 0x7FFu) + 1u);
		voice->m_bytesPerBlock = bpb;
		spb = 256u;
		break;
	}
	default:
		return sndxWaveLogError(-8, SNDX_PLAYER_WAVE_FILE, 262,
					"Unsupported wave format (%d)\n", fmt);
	}

	voice->m_samplesPerBlock = spb;
	voice->m_bytesPerBlock = bpb;
	voice->m_frameAlign = (unsigned short)(group * spb);
	voice->m_blockAlign = (unsigned short)(group * bpb);
	return 0;
}

/* 0x81095d12 */
int sndxWaveFeedStream(SndxWaveVoice *voice, unsigned int op, unsigned char syncPos)
{
	unsigned int blockAlign = voice->m_blockAlign;
	SndxStreamChunkInfo chunk;

	if (syncPos != 0) {
		unsigned long long curPos = sndxEngineVoiceGetSamples(voice->m_engineVoice);
		unsigned long long prevPos = voice->m_consumedSamples;
		if (curPos != prevPos) {
			unsigned int diff =
				(unsigned int)(curPos - prevPos) / blockAlign * blockAlign;
			sndxStreamAdvancePos(voice->m_streamBuf, diff);
			voice->m_consumedSamples += diff;
		}
	}

	while (sndxStreamPeekChunk(voice->m_streamBuf, &chunk) >= 0) {
		unsigned int blocks = chunk.m_size / blockAlign;
		unsigned int byteLen;
		unsigned int sampleCount;
		unsigned int skipSamples;
		SndxWaveVoiceCmd cmd;

		if (blocks == 0)
			break;

		if (voice->m_waveType == 0) {
			unsigned int frameAlign = voice->m_frameAlign;
			unsigned int startBlock = chunk.m_offset / blockAlign;
			unsigned int startSample = startBlock * frameAlign;
			unsigned int maxSamples =
				(unsigned int)voice->m_frameSamplesB + chunk.m_endOffset - startSample;
			sampleCount = blocks * frameAlign;
			if (sampleCount > maxSamples)
				sampleCount = maxSamples;
			if (startSample < chunk.m_loopEnd) {
				unsigned int lead = chunk.m_loopEnd - startSample;
				if (lead < sampleCount)
					sampleCount = lead;
				skipSamples = sampleCount;
				sampleCount -= skipSamples;
			} else {
				skipSamples = 0;
			}
		} else if (voice->m_waveType == 1) {
			skipSamples = 0;
			sampleCount = blocks * voice->m_frameAlign;
		} else {
			sampleCount = 0;
			skipSamples = 0;
		}

		byteLen = blocks * blockAlign;
		cmd.m_op = op;
		cmd.m_format = voice->m_waveFormat;
		cmd.m_configA = voice->m_configData[0];
		cmd.m_configB = voice->m_configData[1];
		cmd.m_data = chunk.m_data;
		cmd.m_byteSize = byteLen;
		cmd.m_skipSamples = skipSamples;
		cmd.m_sampleCount = sampleCount;
		cmd.m_isEnd = (chunk.m_endOffset <= chunk.m_offset + byteLen) ? 1u : 0u;
		cmd.m_isValid = 1u;
		cmd.m_streamFlag = 0u;
		cmd.m_finalFlag = 1u;
		if (sndxEngineVoiceCommand(voice->m_engineVoice, 0, &cmd) < 0)
			break;

		sndxStreamConsumeChunk(voice->m_streamBuf, byteLen);
		op = 2u;
	}

	if (chunk.m_eof != 0) {
		SndxWaveVoiceCmd endCmd;
		endCmd.m_op = 3u;
		endCmd.m_finalFlag = 0u;
		sndxEngineVoiceCommand(voice->m_engineVoice, 0, &endCmd);
	}
	return 0;
}

/* 0x810968f2 */
int sndxWaveStreamCallback(void *ctx)
{
	return sndxWaveFeedStream((SndxWaveVoice *)ctx, 2u, 1u);
}

/* 0x8109520e */
int sndxWaveDriverInit(SndxArena *arena, void *params, void **outPool,
		       unsigned int *outElemSize, unsigned int *outCount)
{
	unsigned int maxWaves = 0;
	SndxWaveVoice *voices;
	unsigned int i;

	sndxParamGetInt((const SndxParamList *)params, "maxWaves", 96, (int *)&maxWaves);
	if (maxWaves < 1u)
		maxWaves = 1u;
	else if (maxWaves > 1024u)
		maxWaves = 1024u;

	voices = (SndxWaveVoice *)sndxArenaAlloc(arena, maxWaves * sizeof(SndxWaveVoice), 1u);
	if (voices != NULL) {
		for (i = 0; i < maxWaves; ++i) {
			SndxWaveVoice *voice = &voices[i];
			sndxWaveTimerInit(voice->m_timer, 0u, sndxWaveStreamCallback, voice);
			voice->m_self = voice;
		}
	}

	if (outPool != NULL)
		*outPool = voices;
	if (outElemSize != NULL)
		*outElemSize = sizeof(SndxWaveVoice);
	if (outCount != NULL)
		*outCount = maxWaves;
	return 0;
}

/* 0x81095adc */
int sndxWaveDriverSetup(SndxWaveVoice *voice, const SndxWaveSetupParam *param)
{
	int err;
	int waveType;

	voice->m_streamBuf = NULL;
	voice->m_waveType = (unsigned char)param->m_waveType;
	voice->m_waveFormat = 0;
	voice->m_channels = 0;
	voice->m_stateFlags = 0;
	voice->m_sampleData = NULL;
	voice->m_frameGroupSize = 1;
	voice->m_frameSamplesA = 0;
	voice->m_frameSamplesB = 0;
	voice->m_samplesPerBlock = 0;
	voice->m_frameAlign = 0;
	voice->m_bytesPerBlock = 0;
	voice->m_blockAlign = 0;
	voice->m_loopStartPtr = NULL;
	voice->m_loopEndPtr = NULL;
	voice->m_loopStartSample = -1;
	voice->m_loopEndSample = -1;
	voice->m_loopData = NULL;
	voice->m_codecIndex = -1;
	voice->m_codecFlags[0] = 0;
	voice->m_codecFlags[1] = 0;
	voice->m_codecFlags[2] = 0;
	voice->m_pitchA = 0x4000u;
	voice->m_pitchB = 0x4000u;
	voice->m_notifyType = 0;
	voice->m_notifyCount = 0;
	sndxMemZero(voice->m_configData, sizeof(voice->m_configData));
	voice->m_tailPtrs[0] = NULL;
	voice->m_tailPtrs[1] = NULL;
	voice->m_tailPtrs[2] = NULL;
	voice->m_consumedSamples = 0;

	waveType = param->m_waveType;
	if (waveType > 0) {
		if (waveType <= 1) {
			unsigned char format = param->m_spec.m_stream.m_format;
			unsigned char channels = param->m_spec.m_stream.m_channels;
			void *streamBuf = voice->m_instance->m_streamBuf;
			if (streamBuf != NULL) {
				voice->m_streamBuf = streamBuf;
				voice->m_streamHandle = -1;
				voice->m_waveFormat = format;
				voice->m_configData[0] = param->m_configDataA;
				voice->m_configData[1] = param->m_configDataB;
				voice->m_channels = channels;
				voice->m_pitchB =
					(unsigned short)((param->m_sampleRate << 14) / 48000u);
				err = sndxWaveSetupStream(voice);
				if (err >= 0)
					return 0;
				return err;
			}
			return sndxWaveLogError(-14, SNDX_PLAYER_WAVE_FILE, 617,
						"Wave stream needed streaming buffer (%X)\n",
						voice->m_instance->m_handle);
		}
		return sndxWaveLogError(-7, SNDX_PLAYER_WAVE_FILE, 731,
					"Unknown wave type (%d)\n", waveType);
	}
	if (waveType < 0)
		return sndxWaveLogError(-7, SNDX_PLAYER_WAVE_FILE, 731,
					"Unknown wave type (%d)\n", waveType);

	err = sndxWaveSetupMemory(voice, param->m_spec.m_memoryParam, 0x4000u, 0x4000u);
	if (err >= 0)
		return 0;
	return err;
}

/* 0x81095c84 */
int sndxWaveDriverRelease(SndxWaveVoice *voice)
{
	if (voice->m_streamBuf != NULL) {
		sndxWaveTimerStop(voice->m_timer);
		if (voice->m_streamBuf != voice->m_instance->m_streamBuf)
			sndxStreamReleaseHandle(voice->m_streamBuf);
	}
	sndxEngineVoiceRelease(voice->m_engineVoice);
	return 0;
}

typedef struct SndxWaveProcInstance {
	uint8_t m_hdr[0x24];
	int m_lastErr;                  /* 0x24 */
	uint8_t m_mid[0x78 - 0x28];
	uint32_t m_flags;               /* 0x78 */
	uint8_t m_flagsMid[0x8A - 0x7C];
	uint8_t m_busFlags;             /* 0x8A */
	uint8_t m_busPad[2];            /* 0x8B..0x8C */
	uint8_t m_poolId;               /* 0x8D */
	uint8_t m_hasStarted;           /* 0x8E */
	uint8_t m_statePad;             /* 0x8F */
	uint8_t m_hasLoop;              /* 0x90 */
	uint8_t m_flagMid[0x98 - 0x91];
	int m_volume;                   /* 0x98 */
	uint8_t m_volTail[0x170 - 0x9C];
	uint32_t m_driverData;          /* 0x170 */
	uint8_t m_sendTail[0x1C8 - 0x174];
	uint8_t m_chGains[16];          /* 0x1C8 */
	uint8_t m_sendIds[0x258 - 0x1D8]; /* 0x1D8 */
	uint32_t m_busCount;            /* 0x258 */
	uint8_t m_busTail[0x260 - 0x25C];
	float m_elapsedSec;             /* 0x260 */
	uint8_t m_groupGains[16];       /* 0x264 */
} SndxWaveProcInstance;

typedef struct SndxWaveProcVoice {
	SndxWaveProcInstance *m_inst;   /* 0x00 */
	uint8_t m_nodeHdr[0x24 - 0x04];
	uint32_t *m_parentState;        /* 0x24 */
	uint8_t m_parentTail[0x4C - 0x28];
	void *m_resource;               /* 0x4C */
	void *m_toneData;               /* 0x50 */
	uint8_t m_groupIdx;             /* 0x54 */
	uint8_t m_nodeTail[0x62 - 0x55];
	uint16_t m_playState;           /* 0x62 */
	uint8_t m_stateTail[0x78 - 0x64];
	int m_handle;                   /* 0x78 */
	uint8_t m_cmdPad[4];            /* 0x7C */
	uint8_t m_prevCmd;              /* 0x80 */
	uint8_t m_curCmd;               /* 0x81 */
	uint8_t m_cmdTail[2];           /* 0x82 */
	uint32_t m_cmdMask;             /* 0x84 */
	uint8_t m_engPad[0x114 - 0x88];
	uint32_t m_engineVoice[0x68 / 4]; /* 0x114 */
	uint8_t m_timerPad[0x180 - 0x17C];
	uint32_t m_timer[6];            /* 0x180 */
	void *m_streamBuf;              /* 0x198 */
	uint8_t m_waveFormat;           /* 0x19C */
	uint8_t m_waveCodec;            /* 0x19D */
	uint8_t m_channels;             /* 0x19E */
	uint8_t m_pendingEvents;        /* 0x19F */
	uint32_t m_dirtyFlags;          /* 0x1A0 */
	uint32_t m_waveDataOff;         /* 0x1A4 */
	uint8_t m_offTail[0x1B8 - 0x1A8];
	int8_t m_volOffset;             /* 0x1B8 */
	uint8_t m_codecA;               /* 0x1B9 */
	uint8_t m_codecB;               /* 0x1BA */
	uint8_t m_codecC;               /* 0x1BB */
	int16_t m_gainScale;            /* 0x1BC */
	int16_t m_pitchScale;           /* 0x1BE */
	uint8_t m_busMode;              /* 0x1C0 */
	uint8_t m_busCount;             /* 0x1C1 */
	uint8_t m_busTail[2];
	uint32_t m_busIds[4];           /* 0x1C4 */
	uint32_t m_busTailWords[6];     /* 0x1D4..0x1EC */
	uint32_t m_sendIds[4];          /* 0x1EC */
	uint32_t m_infoTailWords[27];   /* 0x1FC..0x268 */
	uint32_t m_sendCount;           /* 0x268 */
} SndxWaveProcVoice;

typedef struct SndxWaveEvalResult {
	uint32_t m_params[45];
	uint32_t m_dirty;
	uint32_t m_dirtyExt;
} SndxWaveEvalResult;

typedef struct SndxWaveStartDesc {
	uint32_t m_codec;
	uint32_t m_busA;
	uint32_t m_busB;
	uint32_t m_channels;
	int m_vol;
	uint32_t m_extA;
	uint32_t m_extB;
	uint32_t m_extC;
	uint32_t m_driverData;
	void *m_instance;
} SndxWaveStartDesc;

typedef struct SndxWaveVolumeCtx {
	uint32_t m_baseVol;
	uint32_t m_channels;
	float m_chL;
	float m_chR;
	float m_chC;
	uint32_t m_extraA;
	uint32_t m_extraB;
	uint32_t m_extraC;
	uint32_t m_extraD;
	void *m_sendIds;
	uint32_t m_sendCount;
} SndxWaveVolumeCtx;

typedef struct SndxWaveChCmd {
	uint32_t m_channel;
	uint8_t m_data[16];
	float m_scale;
	float m_valA;
	float m_valB;
} SndxWaveChCmd;

typedef struct SndxWaveMemVoice {
	uint8_t m_hdr[0x114];
	uint32_t m_engineVoice[0x68 / 4]; /* 0x114 */
	uint8_t m_mid[0x19D - 0x17C];
	uint8_t m_codec;                  /* 0x19D */
	uint8_t m_codecTail[0x1AC - 0x19E];
	uint16_t m_leadOffset;            /* 0x1AC */
	uint16_t m_startOffset;           /* 0x1AE */
	uint16_t m_frameSamplesB;         /* 0x1B0 */
	uint16_t m_samplesPerBlock;       /* 0x1B2 */
	uint16_t m_frameAlign;            /* 0x1B4 */
	uint16_t m_bytesPerBlock;         /* 0x1B6 */
	uint8_t m_tail[0x1D4 - 0x1B8];
	uint32_t m_sampleStart;           /* 0x1D4 */
	uint32_t m_sampleEnd;             /* 0x1D8 */
	uint32_t m_loopStart;             /* 0x1DC */
	uint32_t m_loopEnd;               /* 0x1E0 */
	uint32_t m_configA;               /* 0x1E4 */
	uint32_t m_configB;               /* 0x1E8 */
} SndxWaveMemVoice;

typedef struct SndxWaveMemSegment {
	uint32_t m_zero;
	uint32_t m_codec;
	uint32_t m_configA;
	uint32_t m_configB;
	uint32_t m_dataPtr;
	uint32_t m_dataSize;
	uint16_t m_flags;
	uint16_t m_sampleOffset;
	uint32_t m_sampleCount;
} SndxWaveMemSegment;

typedef struct SndxWaveMemStartCmd {
	uint32_t m_segCount;
	SndxWaveMemSegment m_segs[2];
} SndxWaveMemStartCmd;

/* 0x81095e9e */
int sndxWaveStartMemory(void *voicePtr, const void *dataPtr)
{
	SndxWaveMemVoice *v = (SndxWaveMemVoice *)voicePtr;
	const uint32_t *hdr = (const uint32_t *)dataPtr;
	uint32_t basePtr = 0;
	uint32_t codec = v->m_codec;
	SndxWaveMemStartCmd cmd;

	if (hdr[9] != 0)
		basePtr = (uint32_t)((uintptr_t)hdr + 36u + hdr[9]);

	if (codec <= 31u) {
		switch (codec) {
		case 0:
		case 1:
		case 4:
		case 5:
		case 8:
		case 9:
		case 12:
		case 13:
		case 16:
		case 17:
			break;
		default:
			return sndxWaveLogError(-8, SNDX_PLAYER_WAVE_FILE, 1032,
						"Unsupported wave format (%d)\n", codec);
		}
	} else if (codec <= 34u || codec == 66u) {
		/* block-based codec */
	} else if (codec == 40u || (codec >= 48u && codec <= 53u)) {
		cmd.m_segCount = 1u;
		cmd.m_segs[0].m_zero = 0;
		cmd.m_segs[0].m_codec = codec;
		cmd.m_segs[0].m_configA = v->m_configA;
		cmd.m_segs[0].m_configB = v->m_configB;
		cmd.m_segs[0].m_dataPtr = 0;
		cmd.m_segs[0].m_dataSize = 0;
		cmd.m_segs[0].m_flags = 0;
		cmd.m_segs[0].m_sampleOffset = 0;
		cmd.m_segs[0].m_sampleCount = (uint32_t)-1;
		sndxEngineVoiceCommand(v->m_engineVoice, 0, &cmd);
		return 0;
	} else {
		return sndxWaveLogError(-8, SNDX_PLAYER_WAVE_FILE, 1032,
					"Unsupported wave format (%d)\n", codec);
	}

	{
		uint32_t start = v->m_sampleStart;
		uint32_t loopStart = v->m_loopStart;
		uint32_t loopEnd = v->m_loopEnd;
		uint32_t spb = v->m_samplesPerBlock;
		uint32_t bpb = v->m_bytesPerBlock;
		uint32_t adjStart = v->m_startOffset + start;
		uint32_t lead = v->m_leadOffset;

		if (loopStart < loopEnd) {
			uint32_t firstLen = loopEnd - start;
			uint32_t startBlock = (adjStart - lead) / spb;
			uint32_t endBlock = (adjStart + firstLen + spb - 1u) / spb;
			uint32_t lAdj = v->m_startOffset + loopStart;
			uint32_t lLen = loopEnd - loopStart;
			uint32_t lb0 = (lAdj - lead) / spb;
			uint32_t lb1 = (lAdj + lLen + spb - 1u) / spb;

			cmd.m_segCount = 2u;
			cmd.m_segs[0].m_zero = 0;
			cmd.m_segs[0].m_codec = codec;
			cmd.m_segs[0].m_configA = v->m_configA;
			cmd.m_segs[0].m_configB = v->m_configB;
			cmd.m_segs[0].m_dataPtr = basePtr + startBlock * bpb;
			cmd.m_segs[0].m_dataSize = (endBlock - startBlock) * bpb;
			cmd.m_segs[0].m_flags = 0x0100u;
			cmd.m_segs[0].m_sampleOffset = (uint16_t)(adjStart - startBlock * spb);
			cmd.m_segs[0].m_sampleCount = firstLen;

			cmd.m_segs[1].m_zero = 0;
			cmd.m_segs[1].m_codec = codec;
			cmd.m_segs[1].m_configA = v->m_configA;
			cmd.m_segs[1].m_configB = v->m_configB;
			cmd.m_segs[1].m_dataPtr = basePtr + lb0 * bpb;
			cmd.m_segs[1].m_dataSize = (lb1 - lb0) * bpb;
			cmd.m_segs[1].m_flags = 0;
			cmd.m_segs[1].m_sampleOffset = (uint16_t)(lAdj - lb0 * spb);
			cmd.m_segs[1].m_sampleCount = lLen;
		} else {
			uint32_t len = v->m_sampleEnd - start;
			uint32_t startBlock = (adjStart - lead) / spb;
			uint32_t endBlock = (adjStart + len + spb - 1u) / spb;

			cmd.m_segCount = 1u;
			cmd.m_segs[0].m_zero = 0;
			cmd.m_segs[0].m_codec = codec;
			cmd.m_segs[0].m_configA = v->m_configA;
			cmd.m_segs[0].m_configB = v->m_configB;
			cmd.m_segs[0].m_dataPtr = basePtr + startBlock * bpb;
			cmd.m_segs[0].m_dataSize = (endBlock - startBlock) * bpb;
			cmd.m_segs[0].m_flags = 0x0100u;
			cmd.m_segs[0].m_sampleOffset = (uint16_t)(adjStart - startBlock * spb);
			cmd.m_segs[0].m_sampleCount = len;
		}
	}

	sndxEngineVoiceCommand(v->m_engineVoice, 0, &cmd);
	return 0;
}

/* 0x81096108 */
int sndxWaveDriverProcess(SndxWaveVoice *voicePtr, float dt)
{
	SndxWaveProcVoice *v = (SndxWaveProcVoice *)voicePtr;
	int started = 0;

	if ((v->m_playState & 2u) == 0) {
		int canStart = 1;
		if (v->m_streamBuf != NULL) {
			int err = sndxStreamGetError(v->m_streamBuf);
			if (err < 0) {
				v->m_inst->m_lastErr = err;
				v->m_playState |= 0x102u;
				canStart = 0;
			} else if (sndxStreamIsClosing(v->m_streamBuf) != 0) {
				v->m_playState |= 0x102u;
				canStart = 0;
			} else if (sndxStreamHasPool(v->m_streamBuf) == 0) {
				int berr = sndxStreamBindPool(v->m_streamBuf, v->m_inst->m_poolId, 1);
				if (berr < 0) {
					if (berr == -11) {
						sndxWaveLogError(-11, SNDX_PLAYER_WAVE_FILE, 1198,
								 "Unregistered stream buffer pool ID (%d)\n",
								 v->m_inst->m_poolId);
						v->m_playState |= 0x102u;
					}
					canStart = 0;
				}
			}
			if (canStart != 0) {
				int hasData = 0;
				if (sndxStreamPeekRegion(v->m_streamBuf, 0, 0, &hasData) < 0) {
					v->m_playState |= 0x102u;
					canStart = 0;
				} else if (hasData == 0) {
					canStart = 0;
				}
			}
		}

		if (canStart != 0) {
			SndxWaveStartDesc desc;
			SndxWaveProcInstance *inst = v->m_inst;
			const void *waveData = NULL;
			int vol = v->m_volOffset;
			int ret;

			if (v->m_waveDataOff != 0)
				waveData = sndxResourceFindSubDataWithDefault(v->m_toneData, v->m_waveDataOff, NULL);

			if (vol >= 0) {
				int sum = inst->m_volume + vol;
				if (sum < 0)
					sum = 0;
				else if (sum > 127)
					sum = 127;
				vol = sum;
			}

			desc.m_codec = v->m_waveCodec;
			desc.m_busA = v->m_busIds[2];
			desc.m_busB = v->m_busIds[3];
			desc.m_channels = v->m_channels;
			desc.m_vol = vol;
			if (v->m_codecA != 0) {
				if (v->m_codecA > 0x7Fu) {
					desc.m_extA = (uint32_t)v->m_codecA | 0xFFFF0000u;
				} else {
					desc.m_extA = (uint32_t)v->m_codecA |
						      ((uint32_t)(unsigned short)sndxResourceGetRefCount((int)(uintptr_t)v->m_resource) << 16);
				}
				desc.m_extB = v->m_codecB;
				desc.m_extC = v->m_codecC;
			} else {
				desc.m_extA = 0;
				desc.m_extB = 0;
				desc.m_extC = 0;
			}
			desc.m_driverData = inst->m_driverData;
			desc.m_instance = inst;

			ret = sndxEngineVoiceStart(v->m_engineVoice, &desc, v->m_codecC);
			if (ret >= 0) {
				uint8_t busCfg[16];
				unsigned int i;

				if (v->m_streamBuf != NULL)
					sndxWaveFeedStream(voicePtr, 1, 0);
				else
					sndxWaveStartMemory(voicePtr, waveData);

				busCfg[0] = v->m_busMode;
				busCfg[1] = v->m_busCount;
				for (i = 0; i < v->m_busCount && i < 14u; i++)
					busCfg[2 + i] = (uint8_t)v->m_busIds[i];
				sndxEngineVoiceCommand(v->m_engineVoice, 3, busCfg);
				sndxEngineVoiceCommand(v->m_engineVoice, 6, NULL);
				sndxEngineVoiceCommand(v->m_engineVoice, 12, NULL);
				v->m_handle = -1;
				ret = 0;
			}

			if (ret < 0)
				v->m_playState |= 0x102u;
			else
				v->m_playState |= 2u;
			if ((v->m_inst->m_flags & 8u) != 0)
				v->m_pendingEvents |= 0x80u;
			started = 1;
		}
	}

	if ((v->m_playState & 2u) != 0 ||
	    (((uint8_t)v->m_cmdMask & (uint8_t)(v->m_curCmd ^ v->m_prevCmd) & 0x40u) != 0)) {
		unsigned int status = sndxEngineVoiceGetStatus(v->m_engineVoice);
		int stErr = 0;
		unsigned int evBits;
		unsigned int bit;

		if (v->m_streamBuf != NULL)
			stErr = sndxStreamGetError(v->m_streamBuf);
		if ((status & 1u) != 0 && ((status & 0x100u) != 0 || stErr < 0)) {
			sndxEngineVoiceRelease(v->m_engineVoice);
			if (v->m_streamBuf != NULL) {
				if (stErr < 0)
					v->m_inst->m_lastErr = stErr;
				sndxWaveTimerStop(v->m_timer);
				sndxStreamResetState(v->m_streamBuf);
			}
		}
		if ((status & 0x10u) != 0)
			v->m_inst->m_hasLoop = 1;
		if (v->m_streamBuf != NULL) {
			if (sndxStreamIsDone(v->m_streamBuf) != 0)
				v->m_inst->m_hasStarted = 1;
		} else {
			v->m_inst->m_hasStarted = 1;
		}
		if ((v->m_inst->m_flags & 8u) != 0) {
			float prev = v->m_inst->m_elapsedSec;
			float lvl = sndxEngineVoiceGetLevel(v->m_engineVoice);
			v->m_inst->m_elapsedSec = (lvl > prev) ? lvl : prev;
		}
		if ((status & 0x100u) != 0 && v->m_parentState[2] == 0 &&
		    (v->m_streamBuf == NULL || sndxStreamHasPending(v->m_streamBuf) == 0)) {
			sndxPlayerNodeFree(v);
			return 0;
		}

		if (started != 0 || v->m_dirtyFlags != 0) {
			SndxWaveEvalResult eval;
			unsigned int dirty;
			unsigned int dirtyExt;

			sndxPlayerPostUpdate(v, &eval);
			dirty = eval.m_dirty | v->m_dirtyFlags;
			dirtyExt = eval.m_dirtyExt;
			v->m_dirtyFlags = 0;

			if ((dirty & 1u) != 0) {
				SndxWaveProcInstance *inst = v->m_inst;
				SndxWaveVolumeCtx vctx;
				SndxWaveChCmd chCmd;
				float baseGain;
				float lGain;
				float rGain;
				float cGain;
				unsigned int ch;

				sndxMemZero(&vctx, sizeof(vctx));
				vctx.m_baseVol = (uint32_t)sndxVoiceGetParam(eval.m_params, 0);
				vctx.m_channels = v->m_channels;
				vctx.m_extraA = (uint32_t)sndxVoiceGetParam(eval.m_params, 7);
				vctx.m_extraB = (uint32_t)sndxVoiceGetParam(eval.m_params, 8);
				if ((inst->m_busFlags & 1u) != 0) {
					vctx.m_sendIds = inst->m_sendIds;
					vctx.m_sendCount = inst->m_busCount;
				} else if (v->m_sendCount != 0) {
					vctx.m_sendIds = v->m_sendIds;
					vctx.m_sendCount = v->m_sendCount;
				}

				baseGain = ((float)v->m_gainScale * 0.000061035156f) *
					   ((float)sndxVoiceGetParam(eval.m_params, 1) * 0.000061035156f) *
					   ((float)sndxVoiceGetParam(eval.m_params, 3) * 0.000061035156f);
				if ((inst->m_busFlags & 4u) != 0 && v->m_groupIdx < 16u)
					baseGain *= (float)inst->m_groupGains[v->m_groupIdx] * 0.0078125f;

				lGain = (float)sndxVoiceGetParam(eval.m_params, 4) * 0.000061035156f;
				rGain = (float)sndxVoiceGetParam(eval.m_params, 5) * 0.000061035156f;
				cGain = (float)sndxVoiceGetParam(eval.m_params, 6) * 0.000061035156f;
				for (ch = 0; ch < v->m_channels; ch++) {
					float g = baseGain;
					if ((inst->m_busFlags & 2u) != 0)
						g *= (float)inst->m_chGains[ch] * 0.0078125f;
					vctx.m_chL = lGain * g;
					vctx.m_chR = rGain * g;
					vctx.m_chC = cGain * g;
					chCmd.m_channel = ch;
					chCmd.m_scale = g;
					sndxCalcChannelVolumes(&vctx, ch, chCmd.m_data);
					sndxEngineVoiceCommand(v->m_engineVoice, 1, &chCmd);
				}
			}

			if ((dirty & 2u) != 0) {
				float pitchVal;
				if (v->m_waveCodec == 40u) {
					pitchVal = 1.0f;
				} else {
					int p = sndxVoiceGetParam(eval.m_params, 2) +
						sndxVoiceGetParam(eval.m_params, 10);
					float s = ((float)v->m_pitchScale * 0.000061035156f) *
						  ((float)sndxVoiceGetParam(eval.m_params, 9) * 0.00024414062f);
					pitchVal = s * sndxCalcGainScale(p);
				}
				sndxEngineVoiceCommand(v->m_engineVoice, 2, &pitchVal);
			}

			if ((dirty & 0x10u) != 0) {
				float filter[2];
				filter[0] = (float)sndxVoiceGetParam(eval.m_params, 15) * 0.00024414062f;
				filter[1] = (float)sndxVoiceGetParam(eval.m_params, 16) * 0.00024414062f;
				sndxEngineVoiceCommand(v->m_engineVoice, 5, filter);
			}

			if ((dirty & 0xFF0000u) != 0 && (dirtyExt & 0xFF0000u) != 0) {
				int i;
				for (i = 0; i < 4; i++) {
					if (((1u << (i + 16)) & dirty) != 0) {
						float lfo[5];
						lfo[0] = (float)sndxVoiceGetParam(eval.m_params, i + 17);
						lfo[1] = (float)sndxVoiceGetParam(eval.m_params, i + 21);
						lfo[2] = (float)sndxVoiceGetParam(eval.m_params, i + 25);
						lfo[3] = (float)sndxVoiceGetParam(eval.m_params, i + 29) *
							 0.000061035156f;
						lfo[4] = (float)sndxVoiceGetParam(eval.m_params, i + 33) *
							 0.00024414062f;
						sndxEngineVoiceCommand(v->m_engineVoice, i + 7, lfo);
					}
				}
			}

			if ((dirty & 0xFF000000u) != 0 && (dirtyExt & 0xFF000000u) != 0) {
				int j;
				for (j = 0; j < 4; j++) {
					if (((1u << (j + 24)) & dirty) != 0) {
						float fx[2];
						fx[0] = (float)sndxVoiceGetParam(eval.m_params, j + 37);
						fx[1] = (float)sndxVoiceGetParam(eval.m_params, j + 41) *
							0.000061035156f;
						sndxEngineVoiceCommand(v->m_engineVoice, j + 13, fx);
					}
				}
			}
		}

		evBits = (unsigned int)v->m_pendingEvents |
			 ((unsigned int)v->m_cmdMask &
			  (unsigned int)(v->m_curCmd ^ v->m_prevCmd));
		v->m_pendingEvents = 0;
		for (bit = 0; evBits != 0 && bit < 8u; bit++, evBits >>= 1) {
			if ((evBits & 1u) != 0) {
				sndxEngineVoiceEvent(v->m_engineVoice, (int)bit);
				if (bit == 0 && v->m_streamBuf != NULL)
					sndxWaveTimerStart(v->m_timer);
			}
		}
	} else {
		v->m_pendingEvents |= (uint8_t)((uint8_t)v->m_cmdMask &
						(uint8_t)(v->m_curCmd ^ v->m_prevCmd));
		if (started != 0) {
			SndxWaveEvalResult eval;
			sndxPlayerPostUpdate(v, &eval);
			v->m_dirtyFlags |= eval.m_dirty;
		}
	}

	return 0;
}

typedef struct SxdWaveEntry {
	uint32_t m_flags;               /* 0x00 */
	uint8_t m_format;               /* 0x04 */
	uint8_t m_channels;             /* 0x05 */
	uint16_t m_headerPad;           /* 0x06 */
	uint32_t m_sampleRate;          /* 0x08 */
	uint16_t m_basePitch;           /* 0x0C */
	uint16_t m_baseVolume;          /* 0x0E */
	uint32_t m_codecParam;          /* 0x10 */
	int32_t m_sampleCount;          /* 0x14 */
	int32_t m_loopStart;            /* 0x18 */
	int32_t m_loopEnd;              /* 0x1C */
	uint32_t m_extraOffset;         /* 0x20 */
	uint32_t m_streamOffset;        /* 0x24 */
} SxdWaveEntry;

typedef struct SxdWaveChunkHdr {
	uint8_t m_type;                 /* 0x00 */
	uint8_t m_count;                /* 0x01 */
	int16_t m_nextDelta;            /* 0x02 */
} SxdWaveChunkHdr;

typedef struct SxdWaveBussFxInfo {
	uint32_t m_mode;                /* 0x00 */
	uint8_t m_fileRef[0x100];       /* 0x04..0x103 */
	uint32_t m_reserved;            /* 0x104 */
	uint64_t m_baseOffset;          /* 0x108 */
} SxdWaveBussFxInfo;

typedef struct SndxWaveSubEntry {
	uint8_t m_a;
	uint8_t m_b;
	uint16_t m_c;
	uint16_t m_d;
	uint16_t m_e;
} SndxWaveSubEntry;

typedef struct SxdWaveEnvEntry {
	uint8_t m_mode;
	uint8_t m_param;
	uint16_t m_attack;
	uint16_t m_decay;
	uint16_t m_release;
} SxdWaveEnvEntry;

typedef struct SxdWaveLfoEntry {
	uint8_t m_index;
	uint8_t m_target;
	uint16_t m_depth;
} SxdWaveLfoEntry;

typedef struct SxdWaveFilterEntry {
	uint16_t m_cutoff;
	uint16_t m_resonance;
} SxdWaveFilterEntry;

typedef struct SxdWaveSubSrc {
	uint8_t m_a;
	uint8_t m_b;
	uint16_t m_c;
	uint16_t m_d;
	uint16_t m_e;
	uint32_t m_extra;
} SxdWaveSubSrc;

/* 0x81095502 */
int sndxWaveSetupMemory(SndxWaveVoice *voice, unsigned int waveIndex,
			unsigned int gainA, unsigned int gainB)
{
	const SndxWaveProcVoice *pv = (const SndxWaveProcVoice *)voice;
	const void *res = pv->m_toneData;
	const SxdWaveEntry *wave;
	void *stream = NULL;
	const uint32_t *cryptoPtr = NULL;
	int err;
	int32_t totalSamples;
	int32_t sampleCount;
	int32_t loopStart;
	int32_t loopEnd;
	uint32_t sampleRate;
	void *voiceParams;

	wave = (const SxdWaveEntry *)sndxResourceGetWave(res, waveIndex);
	if (wave == NULL)
		return sndxWaveLogError(-7, SNDX_PLAYER_WAVE_FILE, 313,
					"Unknown waveform data (%d)\n", waveIndex);

	voice->m_streamHandle = (int)waveIndex;
	voice->m_sampleData = (void *)(uintptr_t)sndxResourceFindSubData(res, wave);
	voice->m_waveFormat = wave->m_format;
	voice->m_channels = wave->m_channels;
	sampleRate = wave->m_sampleRate;
	sampleCount = wave->m_sampleCount;
	loopStart = wave->m_loopStart;
	loopEnd = wave->m_loopEnd;
	voiceParams = &voice->m_voiceState[0x0C]; /* offset 0x68 (word 26) */
	totalSamples = 0;
	if (voice->m_instance->m_handle == 0)
		totalSamples = (int32_t)(voice->m_instance->m_startRatio * (float)sampleRate);
	voice->m_loopStartPtr = (void *)(uintptr_t)totalSamples;
	voice->m_loopEndPtr = (void *)(uintptr_t)sampleCount;
	voice->m_loopStartSample = loopStart;
	voice->m_loopEndSample = loopEnd;
	if (sampleCount < totalSamples) {
		voice->m_loopStartPtr = (void *)(uintptr_t)sampleCount;
		totalSamples = sampleCount;
	}
	if (loopStart >= 0 && loopStart < loopEnd && loopEnd < totalSamples)
		voice->m_loopStartPtr = (void *)(uintptr_t)loopEnd;
	if (wave->m_codecParam != 0) {
		voice->m_notifyType = 1u;
		voice->m_notifyCount = 1u;
		voice->m_notifyParams[0] = wave->m_codecParam;
	}
	voice->m_pitchA = (unsigned short)((gainB * wave->m_basePitch) >> 14);
	voice->m_pitchB = (unsigned short)((gainA * sampleRate) / 48000u);
	sndxVoiceSetParam(voiceParams, 7, (int)(int16_t)wave->m_baseVolume);

	if ((wave->m_flags & 1u) != 0) {
		const uint8_t *cur = (const uint8_t *)(wave + 1);
		while (cur != NULL) {
			const SxdWaveChunkHdr *hdr = (const SxdWaveChunkHdr *)cur;
			unsigned int i;
			switch (hdr->m_type) {
			case 0: {
				unsigned int cnt = hdr->m_count < 16u ? hdr->m_count : 16u;
				const SxdWaveSubSrc *src = (const SxdWaveSubSrc *)(hdr + 1);
				SndxWaveSubEntry *dst = (SndxWaveSubEntry *)voice->m_streamContext;
				for (i = 0; i < cnt; ++i) {
					dst[i].m_a = src[i].m_a;
					dst[i].m_b = src[i].m_b;
					dst[i].m_c = src[i].m_c;
					dst[i].m_d = src[i].m_d;
					dst[i].m_e = src[i].m_e;
				}
				voice->m_tailPtrs[0] = (void *)(uintptr_t)cnt;
				break;
			}
			case 1: {
				unsigned int cnt = hdr->m_count < 4u ? hdr->m_count : 4u;
				const uint32_t *src = (const uint32_t *)(hdr + 1);
				voice->m_notifyType = 2u;
				voice->m_notifyCount = (unsigned char)cnt;
				for (i = 0; i < cnt; ++i)
					voice->m_notifyParams[i] = src[i];
				break;
			}
			case 2: {
				unsigned int cnt = hdr->m_count < 4u ? hdr->m_count : 4u;
				const SxdWaveEnvEntry *entries = (const SxdWaveEnvEntry *)(hdr + 1);
				for (i = 0; i < cnt; ++i) {
					sndxVoiceSetParam(voiceParams, (int)i + 17, entries[i].m_mode);
					sndxVoiceSetParam(voiceParams, (int)i + 21, entries[i].m_param);
					sndxVoiceSetParam(voiceParams, (int)i + 25, entries[i].m_attack);
					sndxVoiceSetParam(voiceParams, (int)i + 29, entries[i].m_decay);
					sndxVoiceSetParam(voiceParams, (int)i + 33, entries[i].m_release);
				}
				break;
			}
			case 3: {
				const SxdWaveLfoEntry *entries = (const SxdWaveLfoEntry *)(hdr + 1);
				for (i = 0; i < hdr->m_count; ++i) {
					unsigned int idx = entries[i].m_index;
					if (idx < 4u) {
						sndxVoiceSetParam(voiceParams, (int)idx + 37, entries[i].m_target);
						sndxVoiceSetParam(voiceParams, (int)idx + 41, entries[i].m_depth);
					}
				}
				break;
			}
			case 5: {
				const SxdWaveFilterEntry *filt = (const SxdWaveFilterEntry *)(hdr + 1);
				sndxVoiceSetParam(voiceParams, 11, filt->m_cutoff);
				sndxVoiceSetParam(voiceParams, 12, filt->m_resonance);
				break;
			}
			case 6: {
				const uint8_t *codec = (const uint8_t *)(hdr + 1);
				voice->m_codecIndex = (signed char)codec[0];
				voice->m_codecFlags[0] = codec[1];
				voice->m_codecFlags[1] = codec[2];
				voice->m_codecFlags[2] = codec[3];
				break;
			}
			case 7:
				sndxVoiceSetParam(voiceParams, 0, ((const uint8_t *)(hdr + 1))[0]);
				break;
			case 0xA: {
				unsigned int cnt = hdr->m_count < 2u ? hdr->m_count : 2u;
				const uint32_t *src = (const uint32_t *)(hdr + 1);
				for (i = 0; i < cnt; ++i)
					voice->m_configData[i] = src[i];
				break;
			}
			case 0xB: {
				const uint32_t *src = (const uint32_t *)(hdr + 1);
				cryptoPtr = (src[1] != 0) ? src : NULL;
				break;
			}
			default:
				break;
			}
			if (hdr->m_nextDelta != 0)
				cur = cur + hdr->m_nextDelta + 2;
			else
				cur = NULL;
		}
	}

	err = sndxWaveSetupStream(voice);
	if (err < 0)
		return err;

	if ((wave->m_flags & 2u) != 0) {
		const SxdWaveBussFxInfo *bsfx =
			(const SxdWaveBussFxInfo *)sndxResourceGetBussFxSection(res);
		uint64_t baseOff;
		const char *path;
		unsigned int startSample;
		unsigned int blockAlign;
		unsigned int frameAlign;
		if (bsfx == NULL || bsfx->m_mode != 2u)
			return sndxWaveLogError(-14, SNDX_PLAYER_WAVE_FILE, 542,
						"Unattached stream file (%d)\n", waveIndex);
		if (sndxStreamAcquireHandle((int)(uintptr_t)pv->m_resource, 0, 0, &stream) < 0)
			return sndxWaveLogError(-4, SNDX_PLAYER_WAVE_FILE, 554,
						"Couldn't allocate stream (%d)\n", waveIndex);
		blockAlign = voice->m_blockAlign;
		frameAlign = voice->m_frameAlign;
		sndxStreamConfigure(stream, 16u, blockAlign);
		baseOff = bsfx->m_baseOffset + (uint64_t)wave->m_streamOffset;
		path = (const char *)bsfx->m_fileRef;
		if (cryptoPtr != NULL)
			sndxStreamSetCrypto(stream, 0,
					    (uint64_t)cryptoPtr[0] | ((uint64_t)cryptoPtr[1] << 32),
					    cryptoPtr[2], cryptoPtr[3]);
		startSample = (unsigned int)(uintptr_t)voice->m_loopStartPtr +
			      voice->m_frameSamplesB;
		if (voice->m_loopStartSample < 0 ||
		    voice->m_loopStartSample >= voice->m_loopEndSample) {
			unsigned int len = (unsigned int)(uintptr_t)voice->m_loopEndPtr -
					   (unsigned int)(uintptr_t)voice->m_loopStartPtr;
			unsigned int firstBlock = (startSample - voice->m_frameSamplesA) / frameAlign;
			unsigned int endBlock = (startSample + len + frameAlign - 1u) / frameAlign;
			sndxStreamPushFileSection(stream, path,
						  baseOff + (uint64_t)(firstBlock * blockAlign),
						  blockAlign * endBlock - firstBlock * blockAlign,
						  1u,
						  startSample - firstBlock * frameAlign,
						  len);
		} else {
			unsigned int len1 = (unsigned int)voice->m_loopEndSample -
					    (unsigned int)(uintptr_t)voice->m_loopStartPtr;
			unsigned int firstBlock = (startSample - voice->m_frameSamplesA) / frameAlign;
			unsigned int endBlock = (startSample + len1 + frameAlign - 1u) / frameAlign;
			unsigned int loopStartAdj = (unsigned int)voice->m_loopStartSample +
						    voice->m_frameSamplesB;
			unsigned int len2 = (unsigned int)voice->m_loopEndSample -
					    (unsigned int)voice->m_loopStartSample;
			unsigned int loopFirstBlock =
				(loopStartAdj - voice->m_frameSamplesA) / frameAlign;
			unsigned int loopEndBlock =
				(loopStartAdj + len2 + frameAlign - 1u) / frameAlign;
			sndxStreamPushFileSection(stream, path,
						  baseOff + (uint64_t)(firstBlock * blockAlign),
						  blockAlign * endBlock - firstBlock * blockAlign,
						  1u,
						  startSample - firstBlock * frameAlign,
						  len1);
			sndxStreamPushFileSection(stream, path,
						  baseOff + (uint64_t)(loopFirstBlock * blockAlign),
						  blockAlign * loopEndBlock - loopFirstBlock * blockAlign,
						  0u,
						  loopStartAdj - loopFirstBlock * frameAlign,
						  len2);
		}
		sndxStreamMarkReady(stream);
		voice->m_streamBuf = stream;
	}
	return 0;
}

/* 0x81095cb6 */
void sndxWaveHandleNotify(SndxWaveVoice *voice, unsigned int event, unsigned int param)
{
	if (event == 0x2000u) {
		voice->m_notifyType = 1u;
		voice->m_notifyCount = 1u;
		voice->m_notifyParams[0] = param;
	} else if (event == 0x2001u) {
		unsigned char count = voice->m_notifyCount;
		voice->m_notifyType = 2u;
		if (count < 4u) {
			voice->m_notifyCount = (unsigned char)(count + 1u);
			voice->m_notifyParams[count] = param;
		}
	}
}
