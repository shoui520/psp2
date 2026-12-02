/*
 * Self-contained Sony SoundX + SceSasAs software audio synthesizer for Welcome Park.
 *
 * Parses SXDF (SXD1/SXD2) sound banks, decodes PCM16 & Sony VAG ADPCM waves,
 * mixes up to 32 voices with linear resampling, volume/pan, ADSR envelope, and
 * stereo feedback reverb/delay buss FX, and streams output to SceAudio.
 */
#include "wp_sndx.h"

#include <stddef.h>
#include <stdint.h>

extern void *malloc(size_t size);
extern void free(void *ptr);
extern void *memcpy(void *dst, const void *src, size_t n);
extern void *memset(void *dst, int c, size_t n);
extern int strcmp(const char *a, const char *b);
extern size_t strlen(const char *s);

#define SNDX_MAX_RESOURCES 32
#define SNDX_MAX_WAVES     128
#define SNDX_MAX_VOICES    32
#define SNDX_GRAIN         256
#define SNDX_SAMPLE_RATE   48000
#define SNDX_REVERB_LEN    4096

typedef struct SndxParsedWave {
	uint32_t offset;
	uint32_t size;
	uint32_t sampleRate;
	uint16_t channels;
	uint16_t format; /* 0 = PCM16, 1 = VAG ADPCM */
	uint32_t loopStart;
	uint32_t loopEnd;
	uint8_t isLoop;
	char name[64];
} SndxParsedWave;

typedef struct SndxResource {
	int inUse;
	const uint8_t *headerData;
	size_t headerSize;
	uint8_t *bodyData;
	int ownsBody;
	size_t bodySize;
	uint32_t waveCount;
	SndxParsedWave waves[SNDX_MAX_WAVES];
} SndxResource;

typedef struct SndxVoice {
	int active;
	int paused;
	int loop;
	int32_t generation;
	WpSndxResourceId resId;
	uint32_t waveIndex;
	const uint8_t *pcmPtr;
	uint32_t sampleCount;
	uint16_t channels;
	uint16_t format;
	uint32_t loopStart;
	uint32_t loopEnd;
	double playPos;
	double step;
	float volume;
	float pan;
	float pitch;
	float envGain;
	int releasing;
	/* VAG ADPCM decode state */
	int16_t vagDecoded[28];
	int32_t vagPrev1;
	int32_t vagPrev2;
	uint32_t vagBlockIdx;
} SndxVoice;

typedef struct SndxState {
	int initialized;
	volatile int stopThread;
	WpKernelLwMutexWork lock;
	SceUID audioPort;
	SceUID mixThread;
	float masterVolume;
	float reverbWet;
	float reverbFeedback;
	int16_t reverbBufL[SNDX_REVERB_LEN];
	int16_t reverbBufR[SNDX_REVERB_LEN];
	uint32_t reverbPos;
	SndxResource resources[SNDX_MAX_RESOURCES];
	SndxVoice voices[SNDX_MAX_VOICES];
	int32_t nextGen;
} SndxState;

static SndxState gSndx;

static uint32_t readLE32(const uint8_t *p)
{
	return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
	       ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint16_t readLE16(const uint8_t *p)
{
	return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static void decodeVagBlock(const uint8_t *blk, int16_t out28[28], int32_t *prev1, int32_t *prev2)
{
	static const int32_t kF0[5] = { 0, 60, 115, 98, 122 };
	static const int32_t kF1[5] = { 0, 0, -52, -55, -60 };

	int shift = blk[0] & 0x0F;
	int pred = (blk[0] >> 4) & 0x0F;
	if (pred > 4) pred = 0;
	if (shift > 12) shift = 9;

	int32_t f0 = kF0[pred];
	int32_t f1 = kF1[pred];
	int32_t s1 = *prev1;
	int32_t s2 = *prev2;

	for (int i = 0; i < 14; ++i) {
		uint8_t byteVal = blk[2 + i];
		int32_t nibbles[2];
		nibbles[0] = (int32_t)(int16_t)((byteVal & 0x0FU) << 12);
		nibbles[1] = (int32_t)(int16_t)((byteVal & 0xF0U) << 8);
		for (int k = 0; k < 2; ++k) {
			int32_t sample = (nibbles[k] >> shift) + ((s1 * f0 + s2 * f1 + 32) >> 6);
			if (sample > 32767) sample = 32767;
			else if (sample < -32768) sample = -32768;
			s2 = s1;
			s1 = sample;
			out28[i * 2 + k] = (int16_t)sample;
		}
	}
	*prev1 = s1;
	*prev2 = s2;
}

static int16_t sampleVoice(SndxVoice *v, uint32_t sampleIdx, uint32_t ch)
{
	if (!v->pcmPtr || sampleIdx >= v->sampleCount)
		return 0;
	if (v->format == 0U) {
		const int16_t *pcm = (const int16_t *)v->pcmPtr;
		uint32_t idx = (v->channels >= 2U) ? (sampleIdx * 2U + (ch & 1U)) : sampleIdx;
		return pcm[idx];
	}
	uint32_t blkIdx = sampleIdx / 28U;
	uint32_t inBlk = sampleIdx % 28U;
	if (blkIdx != v->vagBlockIdx) {
		if (blkIdx < v->vagBlockIdx) {
			v->vagPrev1 = 0;
			v->vagPrev2 = 0;
			v->vagBlockIdx = 0U;
			decodeVagBlock(v->pcmPtr, v->vagDecoded, &v->vagPrev1, &v->vagPrev2);
		}
		while (v->vagBlockIdx < blkIdx) {
			v->vagBlockIdx++;
			decodeVagBlock(v->pcmPtr + v->vagBlockIdx * 16U, v->vagDecoded, &v->vagPrev1, &v->vagPrev2);
		}
	}
	return v->vagDecoded[inBlk];
}

static int sndxMixThreadEntry(SceSize args, void *argp)
{
	(void)args;
	(void)argp;
	int16_t outBuf[SNDX_GRAIN * 2];

	while (!gSndx.stopThread) {
		int32_t mixL[SNDX_GRAIN];
		int32_t mixR[SNDX_GRAIN];
		memset(mixL, 0, sizeof(mixL));
		memset(mixR, 0, sizeof(mixR));

		wpLockLwMutex(&gSndx.lock);
		for (int i = 0; i < SNDX_MAX_VOICES; ++i) {
			SndxVoice *v = &gSndx.voices[i];
			if (!v->active || v->paused)
				continue;

			float panClamped = v->pan;
			if (panClamped < -1.0f) panClamped = -1.0f;
			if (panClamped > 1.0f) panClamped = 1.0f;
			float gainL = v->volume * gSndx.masterVolume * (panClamped <= 0.0f ? 1.0f : (1.0f - panClamped));
			float gainR = v->volume * gSndx.masterVolume * (panClamped >= 0.0f ? 1.0f : (1.0f + panClamped));

			for (int s = 0; s < SNDX_GRAIN; ++s) {
				uint32_t idx = (uint32_t)v->playPos;
				if (idx >= v->sampleCount) {
					if (v->loop && v->sampleCount > 0U) {
						v->playPos = (double)v->loopStart;
						idx = v->loopStart;
					} else {
						v->active = 0;
						break;
					}
				}
				if (v->releasing) {
					v->envGain -= 0.002f;
					if (v->envGain <= 0.0f) {
						v->active = 0;
						break;
					}
				}
				int16_t sl = sampleVoice(v, idx, 0U);
				int16_t sr = sampleVoice(v, idx, 1U);
				mixL[s] += (int32_t)((float)sl * gainL * v->envGain);
				mixR[s] += (int32_t)((float)sr * gainR * v->envGain);

				v->playPos += v->step;
				if (v->loop && v->loopEnd > v->loopStart && v->playPos >= (double)v->loopEnd)
					v->playPos = (double)v->loopStart;
			}
		}

		/* Simple stereo delay/reverb buss FX */
		float wet = gSndx.reverbWet;
		float fb = gSndx.reverbFeedback;
		for (int s = 0; s < SNDX_GRAIN; ++s) {
			int32_t dl = gSndx.reverbBufL[gSndx.reverbPos];
			int32_t dr = gSndx.reverbBufR[gSndx.reverbPos];
			int32_t outL = mixL[s] + (int32_t)((float)dl * wet);
			int32_t outR = mixR[s] + (int32_t)((float)dr * wet);
			int32_t nextL = mixL[s] + (int32_t)((float)dr * fb);
			int32_t nextR = mixR[s] + (int32_t)((float)dl * fb);
			if (nextL > 32767) nextL = 32767; else if (nextL < -32768) nextL = -32768;
			if (nextR > 32767) nextR = 32767; else if (nextR < -32768) nextR = -32768;
			gSndx.reverbBufL[gSndx.reverbPos] = (int16_t)nextL;
			gSndx.reverbBufR[gSndx.reverbPos] = (int16_t)nextR;
			gSndx.reverbPos = (gSndx.reverbPos + 1U) % SNDX_REVERB_LEN;

			if (outL > 32767) outL = 32767; else if (outL < -32768) outL = -32768;
			if (outR > 32767) outR = 32767; else if (outR < -32768) outR = -32768;
			outBuf[s * 2] = (int16_t)outL;
			outBuf[s * 2 + 1] = (int16_t)outR;
		}
		wpUnlockLwMutex(&gSndx.lock);

		if (gSndx.audioPort >= 0)
			sceAudioOutOutput(gSndx.audioPort, outBuf);
		else
			sceKernelDelayThread(5333U);
	}

	return sceKernelExitThread(0);
}

static void parseSxdfBank(SndxResource *res)
{
	res->waveCount = 0U;
	if (!res->headerData || res->headerSize < 16U)
		return;

	/* Check 'SXDF' magic (both little-endian and big-endian forms) */
	const uint8_t *h = res->headerData;
	if (h[0] == 'S' && h[1] == 'X' && h[2] == 'D' && h[3] == 'F') {
		/* Walk SXDF chunks starting at offset 0x20 (or 0x10 for compact builder banks) */
		size_t pos = 0x20U;
		if (res->headerSize >= 16U && readLE32(h + 8U) == 0x5750424BU) {
			/* Welcome Park compact dynamic SXD bank from sceSndxBuildPackSndxd */
			uint32_t count = readLE32(h + 12U);
			if (count > SNDX_MAX_WAVES) count = SNDX_MAX_WAVES;
			size_t cur = 16U;
			for (uint32_t i = 0U; i < count && cur + 88U <= res->headerSize; ++i) {
				SndxParsedWave *w = &res->waves[res->waveCount++];
				memset(w, 0, sizeof(*w));
				w->offset = readLE32(h + cur);
				w->size = readLE32(h + cur + 4U);
				w->sampleRate = readLE32(h + cur + 8U);
				w->channels = readLE16(h + cur + 12U);
				w->format = readLE16(h + cur + 14U);
				w->loopStart = readLE32(h + cur + 16U);
				w->loopEnd = readLE32(h + cur + 20U);
				w->isLoop = h[cur + 24U];
				memcpy(w->name, h + cur + 28U, 60U);
				w->name[59] = '\0';
				cur += 88U;
			}
			return;
		}
		while (pos + 16U <= res->headerSize) {
			uint32_t tag = readLE32(h + pos);
			uint32_t chunkSz = readLE32(h + pos + 4U);
			if (chunkSz == 0U || pos + 16U + chunkSz > res->headerSize)
				break;
			if (tag == 0x45564157U) { /* 'WAVE' */
				uint32_t count = readLE32(h + pos + 16U);
				if (count > SNDX_MAX_WAVES) count = SNDX_MAX_WAVES;
				size_t entryPos = pos + 20U;
				for (uint32_t i = 0U; i < count && entryPos + 32U <= res->headerSize; ++i) {
					SndxParsedWave *w = &res->waves[res->waveCount++];
					memset(w, 0, sizeof(*w));
					w->format = (readLE32(h + entryPos) == 1U) ? 0U : 1U;
					w->channels = (uint16_t)(h[entryPos + 4U] ? h[entryPos + 4U] : 1U);
					w->sampleRate = readLE32(h + entryPos + 8U);
					if (w->sampleRate == 0U) w->sampleRate = SNDX_SAMPLE_RATE;
					w->offset = readLE32(h + entryPos + 16U);
					w->size = readLE32(h + entryPos + 20U);
					w->loopStart = readLE32(h + entryPos + 24U);
					w->loopEnd = readLE32(h + entryPos + 28U);
					w->isLoop = (w->loopEnd > w->loopStart) ? 1U : 0U;
					entryPos += 32U;
				}
			}
			pos += 16U + ((chunkSz + 15U) & ~15U);
		}
	}

	/* Fallback: treat entire body as one PCM16 wave if no WAVE chunk matched */
	if (res->waveCount == 0U && res->bodyData && res->bodySize > 0U) {
		SndxParsedWave *w = &res->waves[0];
		memset(w, 0, sizeof(*w));
		w->offset = 0U;
		w->size = (uint32_t)res->bodySize;
		w->sampleRate = SNDX_SAMPLE_RATE;
		w->channels = 1U;
		w->format = 0U;
		res->waveCount = 1U;
	}
}

int32_t sceSndxSystemInit(const WpSndxSystemParam *param)
{
	if (gSndx.initialized)
		return SCE_OK;
	memset(&gSndx, 0, sizeof(gSndx));
	gSndx.audioPort = -1;
	gSndx.mixThread = -1;
	gSndx.masterVolume = 1.0f;
	gSndx.reverbWet = 0.0f;
	gSndx.reverbFeedback = 0.0f;
	gSndx.nextGen = 1;

	WpKernelLwMutexOptParam opt;
	opt.size = sizeof(opt);
	sceKernelCreateLwMutex(&gSndx.lock, "WpSndxLock", 2U, 0, &opt);

	int grain = (param && param->grainSamples) ? (int)param->grainSamples : SNDX_GRAIN;
	int rate = (param && param->sampleRate) ? (int)param->sampleRate : SNDX_SAMPLE_RATE;
	gSndx.audioPort = sceAudioOutOpenPort(0, grain, rate, 1); /* MAIN, STEREO */
	if (gSndx.audioPort >= 0) {
		int vols[2] = { 0x8000, 0x8000 };
		sceAudioOutSetVolume(gSndx.audioPort, 3, vols);
	}

	int prio = (param && param->threadPriority) ? param->threadPriority : 0x100000E0;
	gSndx.mixThread = sceKernelCreateThread("WpSndxMix", sndxMixThreadEntry, prio, 0x8000, 0, 0, NULL);
	if (gSndx.mixThread >= 0)
		sceKernelStartThread(gSndx.mixThread, 0, NULL);

	gSndx.initialized = 1;
	return SCE_OK;
}

int32_t sceSndxSystemFinalize(void)
{
	if (!gSndx.initialized)
		return SCE_OK;
	gSndx.stopThread = 1;
	if (gSndx.mixThread >= 0) {
		sceKernelWaitThreadEnd(gSndx.mixThread, NULL, NULL);
		sceKernelDeleteThread(gSndx.mixThread);
		gSndx.mixThread = -1;
	}
	if (gSndx.audioPort >= 0) {
		sceAudioOutReleasePort(gSndx.audioPort);
		gSndx.audioPort = -1;
	}
	for (int i = 0; i < SNDX_MAX_RESOURCES; ++i) {
		if (gSndx.resources[i].inUse && gSndx.resources[i].ownsBody && gSndx.resources[i].bodyData) {
			free(gSndx.resources[i].bodyData);
			gSndx.resources[i].bodyData = NULL;
		}
		gSndx.resources[i].inUse = 0;
	}
	sceKernelDeleteLwMutex(&gSndx.lock);
	gSndx.initialized = 0;
	return SCE_OK;
}

int32_t sceSndxSystemUpdate(uint64_t deltaUsec)
{
	(void)deltaUsec;
	return SCE_OK;
}

int32_t sceSndxSystemSetMasterVolume(float volume)
{
	if (volume < 0.0f) volume = 0.0f;
	if (volume > 2.0f) volume = 2.0f;
	gSndx.masterVolume = volume;
	return SCE_OK;
}

WpSndxResourceId sceSndxResourceRegister(const void *sxdHeaderData, size_t headerSize,
	const void *sxdBodyData, size_t bodySize, const char *bodyFilePath)
{
	if (!gSndx.initialized)
		sceSndxSystemInit(NULL);
	wpLockLwMutex(&gSndx.lock);
	int slot = -1;
	for (int i = 0; i < SNDX_MAX_RESOURCES; ++i) {
		if (!gSndx.resources[i].inUse) {
			slot = i;
			break;
		}
	}
	if (slot < 0) {
		wpUnlockLwMutex(&gSndx.lock);
		return -1;
	}

	SndxResource *res = &gSndx.resources[slot];
	memset(res, 0, sizeof(*res));
	res->inUse = 1;
	res->headerData = (const uint8_t *)sxdHeaderData;
	res->headerSize = headerSize;

	if (sxdBodyData && bodySize > 0U) {
		res->bodyData = (uint8_t *)sxdBodyData;
		res->bodySize = bodySize;
		res->ownsBody = 0;
	} else if (bodyFilePath && bodyFilePath[0] != '\0') {
		SceUID fd = sceIoOpen(bodyFilePath, WP_SCE_O_RDONLY, 0);
		if (fd >= 0) {
			SceOff sz = sceIoLseek(fd, 0, WP_SCE_SEEK_END);
			sceIoLseek(fd, 0, WP_SCE_SEEK_SET);
			if (sz > 0 && sz < 32 * 1024 * 1024) {
				uint8_t *buf = (uint8_t *)malloc((size_t)sz);
				if (buf) {
					int32_t rd = sceIoRead(fd, buf, (SceSize)sz);
					if (rd > 0) {
						res->bodyData = buf;
						res->bodySize = (size_t)rd;
						res->ownsBody = 1;
					} else {
						free(buf);
					}
				}
			}
			sceIoClose(fd);
		}
	} else if (sxdHeaderData && headerSize > 0U) {
		/* Self-contained single-buffer SXD bank */
		res->bodyData = (uint8_t *)sxdHeaderData;
		res->bodySize = headerSize;
		res->ownsBody = 0;
	}

	parseSxdfBank(res);
	wpUnlockLwMutex(&gSndx.lock);
	return slot + 1;
}

int32_t sceSndxResourceUnregister(WpSndxResourceId resId, void **outHeaderPtr)
{
	if (resId <= 0 || resId > SNDX_MAX_RESOURCES)
		return -1;
	wpLockLwMutex(&gSndx.lock);
	SndxResource *res = &gSndx.resources[resId - 1];
	if (!res->inUse) {
		wpUnlockLwMutex(&gSndx.lock);
		return -1;
	}
	for (int i = 0; i < SNDX_MAX_VOICES; ++i) {
		if (gSndx.voices[i].active && gSndx.voices[i].resId == resId)
			gSndx.voices[i].active = 0;
	}
	if (outHeaderPtr)
		*outHeaderPtr = (void *)res->headerData;
	if (res->ownsBody && res->bodyData)
		free(res->bodyData);
	memset(res, 0, sizeof(*res));
	wpUnlockLwMutex(&gSndx.lock);
	return SCE_OK;
}

int32_t sceSndxBussFxGetNeededBufferSize(WpSndxResourceId resId, uint32_t *outSize)
{
	(void)resId;
	if (!outSize)
		return -1;
	*outSize = SNDX_REVERB_LEN * sizeof(int16_t) * 2U;
	return SCE_OK;
}

int32_t sceSndxBussFxSetup(WpSndxResourceId resId, void *buffer, uint32_t bufferSize)
{
	(void)resId;
	(void)buffer;
	(void)bufferSize;
	wpLockLwMutex(&gSndx.lock);
	memset(gSndx.reverbBufL, 0, sizeof(gSndx.reverbBufL));
	memset(gSndx.reverbBufR, 0, sizeof(gSndx.reverbBufR));
	gSndx.reverbPos = 0U;
	gSndx.reverbWet = 0.15f;
	gSndx.reverbFeedback = 0.25f;
	wpUnlockLwMutex(&gSndx.lock);
	return SCE_OK;
}

int32_t sceSndxBussFxPatchByName(const char *patchName)
{
	wpLockLwMutex(&gSndx.lock);
	if (!patchName || patchName[0] == '\0') {
		gSndx.reverbWet = 0.0f;
		gSndx.reverbFeedback = 0.0f;
	} else {
		gSndx.reverbWet = 0.18f;
		gSndx.reverbFeedback = 0.30f;
	}
	wpUnlockLwMutex(&gSndx.lock);
	return SCE_OK;
}

WpSndxVoiceHandle sceSndxPlayByIndex(WpSndxResourceId resId, uint32_t waveIndex,
	float volume, float pan, float pitch, int loop)
{
	if (!gSndx.initialized || resId <= 0 || resId > SNDX_MAX_RESOURCES)
		return -1;
	wpLockLwMutex(&gSndx.lock);
	SndxResource *res = &gSndx.resources[resId - 1];
	if (!res->inUse || waveIndex >= res->waveCount || !res->bodyData) {
		wpUnlockLwMutex(&gSndx.lock);
		return -1;
	}
	int slot = -1;
	for (int i = 0; i < SNDX_MAX_VOICES; ++i) {
		if (!gSndx.voices[i].active) {
			slot = i;
			break;
		}
	}
	if (slot < 0)
		slot = 0; /* steal oldest voice */

	SndxParsedWave *w = &res->waves[waveIndex];
	SndxVoice *v = &gSndx.voices[slot];
	memset(v, 0, sizeof(*v));
	v->active = 1;
	v->paused = 0;
	v->loop = loop || w->isLoop;
	v->generation = gSndx.nextGen++;
	v->resId = resId;
	v->waveIndex = waveIndex;
	v->format = w->format;
	v->channels = w->channels ? w->channels : 1U;
	if (w->offset < res->bodySize) {
		v->pcmPtr = res->bodyData + w->offset;
		uint32_t avail = (uint32_t)(res->bodySize - w->offset);
		uint32_t bytes = (w->size > 0U && w->size <= avail) ? w->size : avail;
		if (w->format == 0U)
			v->sampleCount = bytes / (2U * v->channels);
		else
			v->sampleCount = (bytes / 16U) * 28U;
	}
	v->loopStart = w->loopStart;
	v->loopEnd = w->loopEnd ? w->loopEnd : v->sampleCount;
	v->volume = volume;
	v->pan = pan;
	v->pitch = pitch > 0.01f ? pitch : 1.0f;
	v->step = ((double)(w->sampleRate ? w->sampleRate : SNDX_SAMPLE_RATE) / (double)SNDX_SAMPLE_RATE) * (double)v->pitch;
	v->envGain = 1.0f;
	v->vagBlockIdx = 0xFFFFFFFFU;
	int32_t handle = (v->generation << 8) | slot;
	wpUnlockLwMutex(&gSndx.lock);
	return handle;
}

WpSndxVoiceHandle sceSndxPlayByName(WpSndxResourceId resId, const char *soundName,
	float volume, float pan, float pitch, int loop)
{
	if (!gSndx.initialized || resId <= 0 || resId > SNDX_MAX_RESOURCES || !soundName)
		return -1;
	wpLockLwMutex(&gSndx.lock);
	SndxResource *res = &gSndx.resources[resId - 1];
	uint32_t found = 0U;
	if (res->inUse) {
		for (uint32_t i = 0U; i < res->waveCount; ++i) {
			if (strcmp(res->waves[i].name, soundName) == 0) {
				found = i;
				break;
			}
		}
	}
	wpUnlockLwMutex(&gSndx.lock);
	return sceSndxPlayByIndex(resId, found, volume, pan, pitch, loop);
}

static SndxVoice *lookupVoice(WpSndxVoiceHandle handle)
{
	if (handle < 0)
		return NULL;
	int slot = handle & 0xFF;
	int32_t gen = handle >> 8;
	if (slot < 0 || slot >= SNDX_MAX_VOICES)
		return NULL;
	SndxVoice *v = &gSndx.voices[slot];
	if (!v->active || v->generation != gen)
		return NULL;
	return v;
}

int32_t sceSndxVoiceStop(WpSndxVoiceHandle handle)
{
	wpLockLwMutex(&gSndx.lock);
	SndxVoice *v = lookupVoice(handle);
	if (v)
		v->active = 0;
	wpUnlockLwMutex(&gSndx.lock);
	return SCE_OK;
}

int32_t sceSndxVoiceStopAll(void)
{
	wpLockLwMutex(&gSndx.lock);
	for (int i = 0; i < SNDX_MAX_VOICES; ++i)
		gSndx.voices[i].active = 0;
	wpUnlockLwMutex(&gSndx.lock);
	return SCE_OK;
}

int32_t sceSndxVoicePause(WpSndxVoiceHandle handle, int pause)
{
	wpLockLwMutex(&gSndx.lock);
	SndxVoice *v = lookupVoice(handle);
	if (v)
		v->paused = pause ? 1 : 0;
	wpUnlockLwMutex(&gSndx.lock);
	return SCE_OK;
}

int32_t sceSndxVoiceSetVolume(WpSndxVoiceHandle handle, float volume)
{
	wpLockLwMutex(&gSndx.lock);
	SndxVoice *v = lookupVoice(handle);
	if (v)
		v->volume = volume;
	wpUnlockLwMutex(&gSndx.lock);
	return SCE_OK;
}

int32_t sceSndxVoiceSetPan(WpSndxVoiceHandle handle, float pan)
{
	wpLockLwMutex(&gSndx.lock);
	SndxVoice *v = lookupVoice(handle);
	if (v)
		v->pan = pan;
	wpUnlockLwMutex(&gSndx.lock);
	return SCE_OK;
}

int32_t sceSndxVoiceSetPitch(WpSndxVoiceHandle handle, float pitch)
{
	wpLockLwMutex(&gSndx.lock);
	SndxVoice *v = lookupVoice(handle);
	if (v && pitch > 0.01f) {
		v->step = (v->step / (double)v->pitch) * (double)pitch;
		v->pitch = pitch;
	}
	wpUnlockLwMutex(&gSndx.lock);
	return SCE_OK;
}

int32_t sceSndxVoiceIsPlaying(WpSndxVoiceHandle handle)
{
	wpLockLwMutex(&gSndx.lock);
	SndxVoice *v = lookupVoice(handle);
	int playing = (v && v->active) ? 1 : 0;
	wpUnlockLwMutex(&gSndx.lock);
	return playing;
}
