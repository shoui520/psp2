#include <stdint.h>
#include <stddef.h>

#include "../inc/sndx_helpers.h"
#include "../inc/sndx_system.h"

#define SNDX_PLAYER_WAVE_FILE "c:/projects/sndx_systems/source/sndx/sndx_player_wave.c"

extern void sndxMemZero(void *dst, unsigned int size);
extern int sndxParamGetU32(const char *params, const char *key,
			   unsigned int defaultValue, unsigned int *outValue);
extern int sndxWaveLogError(int err, const char *file, int line, const char *fmt, ...);
extern int sndxWaveStreamCallback(void *ctx);
extern int sndxWaveTimerInit(void *timer, unsigned int flags,
			     int (*cb)(void *), void *arg);
extern int sndxWaveSetupStream(void *voice);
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
	unsigned char m_voiceState[0x120];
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
	unsigned short m_blockTail;
	signed char m_codecIndex;
	unsigned char m_codecFlags[3];
	unsigned short m_pitchA;
	unsigned short m_pitchB;
	unsigned char m_statusFlags[2];
	unsigned char m_decodeReserved[0x12];
	void *m_loopStartPtr;
	void *m_loopEndPtr;
	int m_loopStartSample;
	int m_loopEndSample;
	unsigned int m_configData[2];
	unsigned char m_streamContext[0x80];
	void *m_tailPtrs[5];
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
	voice->m_blockTail = 0;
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
	voice->m_statusFlags[0] = 0;
	voice->m_statusFlags[1] = 0;
	sndxMemZero(voice->m_configData, sizeof(voice->m_configData));
	voice->m_tailPtrs[0] = NULL;
	voice->m_tailPtrs[1] = NULL;
	voice->m_tailPtrs[2] = NULL;
	voice->m_tailPtrs[3] = NULL;
	voice->m_tailPtrs[4] = NULL;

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
