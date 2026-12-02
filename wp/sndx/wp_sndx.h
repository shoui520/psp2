#ifndef WP_SNDX_WP_SNDX_H
#define WP_SNDX_WP_SNDX_H

#include "wp_sdk.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef int32_t WpSndxResourceId;
typedef int32_t WpSndxVoiceHandle;

typedef struct WpSndxSystemParam {
	uint32_t maxVoices;
	uint32_t sampleRate;
	uint32_t grainSamples;
	int32_t threadPriority;
} WpSndxSystemParam;

typedef struct WpSndxWaveDesc {
	const void *pcmData;
	uint32_t dataSize;
	uint32_t sampleRate;
	uint16_t channels;
	uint16_t format; /* 0 = PCM16, 1 = Sony VAG ADPCM */
	uint32_t loopStart;
	uint32_t loopEnd;
	uint8_t isLoop;
	char name[64];
} WpSndxWaveDesc;

int32_t sceSndxSystemInit(const WpSndxSystemParam *param);
int32_t sceSndxSystemFinalize(void);
int32_t sceSndxSystemUpdate(uint64_t deltaUsec);
int32_t sceSndxSystemSetMasterVolume(float volume);

WpSndxResourceId sceSndxResourceRegister(const void *sxdHeaderData, size_t headerSize,
	const void *sxdBodyData, size_t bodySize, const char *bodyFilePath);
int32_t sceSndxResourceUnregister(WpSndxResourceId resId, void **outHeaderPtr);

int32_t sceSndxBussFxGetNeededBufferSize(WpSndxResourceId resId, uint32_t *outSize);
int32_t sceSndxBussFxSetup(WpSndxResourceId resId, void *buffer, uint32_t bufferSize);
int32_t sceSndxBussFxPatchByName(const char *patchName);

WpSndxVoiceHandle sceSndxPlayByIndex(WpSndxResourceId resId, uint32_t waveIndex,
	float volume, float pan, float pitch, int loop);
WpSndxVoiceHandle sceSndxPlayByName(WpSndxResourceId resId, const char *soundName,
	float volume, float pan, float pitch, int loop);
int32_t sceSndxVoiceStop(WpSndxVoiceHandle handle);
int32_t sceSndxVoiceStopAll(void);
int32_t sceSndxVoicePause(WpSndxVoiceHandle handle, int pause);
int32_t sceSndxVoiceSetVolume(WpSndxVoiceHandle handle, float volume);
int32_t sceSndxVoiceSetPan(WpSndxVoiceHandle handle, float pan);
int32_t sceSndxVoiceSetPitch(WpSndxVoiceHandle handle, float pitch);
int32_t sceSndxVoiceIsPlaying(WpSndxVoiceHandle handle);

/* Dynamic SXD bank builder (used by boundwave microphone sampling) */
int32_t sceSndxBuilderGetSndxNeededMemorySize(const WpSndxWaveDesc *waves, uint32_t waveCount, uint32_t *outSize);
int32_t sceSndxBuildPackSndxd(const WpSndxWaveDesc *waves, uint32_t waveCount, void *outBuffer, uint32_t bufferSize);

#ifdef __cplusplus
}
#endif

#endif
