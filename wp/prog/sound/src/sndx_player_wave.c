#include <stdarg.h>
#include <stdint.h>
#include <stddef.h>

#include "../inc/sndx_helpers.h"
#include "../inc/sndx_system.h"

#define SNDX_PLAYER_WAVE_FILE "c:/projects/sndx_systems/source/sndx/sndx_player_wave.c"

extern unsigned int g_sndxApiFlags;
extern int g_sndxLogErrState;

extern void sndxMemZero(void *dst, unsigned int size);
extern int sndxParamGetU32(const char *params, const char *key,
			   unsigned int defaultValue, unsigned int *outValue);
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
extern int sndxWaveSetupMemory(void *voice, unsigned int param,
			       unsigned int gainA, unsigned int gainB);

typedef struct SndxWaveInstanceRef {
	unsigned int m_handle;
	unsigned char m_stateBytes[0x274];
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

	sndxParamGetU32((const char *)params, "maxWaves", 96u, &maxWaves);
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
