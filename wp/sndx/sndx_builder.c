/*
 * Dynamic SXD bank builder for Welcome Park (used by Loop It / boundwave
 * to pack microphone-recorded PCM16 samples into playable SoundX banks).
 */
#include "wp_sndx.h"

#include <stddef.h>
#include <stdint.h>

extern void *memcpy(void *dst, const void *src, size_t n);
extern void *memset(void *dst, int c, size_t n);
extern size_t strlen(const char *s);

static void writeLE32(uint8_t *p, uint32_t val)
{
	p[0] = (uint8_t)(val & 0xFFU);
	p[1] = (uint8_t)((val >> 8) & 0xFFU);
	p[2] = (uint8_t)((val >> 16) & 0xFFU);
	p[3] = (uint8_t)((val >> 24) & 0xFFU);
}

static void writeLE16(uint8_t *p, uint16_t val)
{
	p[0] = (uint8_t)(val & 0xFFU);
	p[1] = (uint8_t)((val >> 8) & 0xFFU);
}

static uint32_t align16(uint32_t val)
{
	return (val + 15U) & ~15U;
}

int32_t sceSndxBuilderGetSndxNeededMemorySize(const WpSndxWaveDesc *waves, uint32_t waveCount, uint32_t *outSize)
{
	if (!outSize)
		return -1;
	uint32_t total = align16(16U + waveCount * 88U);
	for (uint32_t i = 0U; i < waveCount; ++i) {
		if (waves && waves[i].dataSize > 0U)
			total += align16(waves[i].dataSize);
	}
	*outSize = total;
	return SCE_OK;
}

int32_t sceSndxBuildPackSndxd(const WpSndxWaveDesc *waves, uint32_t waveCount, void *outBuffer, uint32_t bufferSize)
{
	if (!waves || !outBuffer || waveCount == 0U)
		return -1;
	uint32_t needed = 0U;
	sceSndxBuilderGetSndxNeededMemorySize(waves, waveCount, &needed);
	if (bufferSize < needed)
		return -1;

	uint8_t *out = (uint8_t *)outBuffer;
	memset(out, 0, needed);

	/* Header: 'SXDF' + version 1 + 'WPBK' + waveCount */
	out[0] = 'S'; out[1] = 'X'; out[2] = 'D'; out[3] = 'F';
	writeLE32(out + 4U, 1U);
	writeLE32(out + 8U, 0x5750424BU);
	writeLE32(out + 12U, waveCount);

	uint32_t dataCursor = align16(16U + waveCount * 88U);
	for (uint32_t i = 0U; i < waveCount; ++i) {
		uint8_t *entry = out + 16U + i * 88U;
		writeLE32(entry + 0U, dataCursor);
		writeLE32(entry + 4U, waves[i].dataSize);
		writeLE32(entry + 8U, waves[i].sampleRate ? waves[i].sampleRate : 48000U);
		writeLE16(entry + 12U, waves[i].channels ? waves[i].channels : 1U);
		writeLE16(entry + 14U, waves[i].format);
		writeLE32(entry + 16U, waves[i].loopStart);
		writeLE32(entry + 20U, waves[i].loopEnd);
		entry[24] = waves[i].isLoop;
		size_t nlen = strlen(waves[i].name);
		if (nlen > 59U) nlen = 59U;
		memcpy(entry + 28U, waves[i].name, nlen);
		entry[28U + nlen] = '\0';

		if (waves[i].pcmData && waves[i].dataSize > 0U) {
			memcpy(out + dataCursor, waves[i].pcmData, waves[i].dataSize);
			dataCursor += align16(waves[i].dataSize);
		}
	}

	return (int32_t)needed;
}
