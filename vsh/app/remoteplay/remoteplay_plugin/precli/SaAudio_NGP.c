/* The PREMO client's audio output: a double buffer on the BGM port. */
#include <std/string.h>
#include <audioout.h>
#include <kernel/appmgr.h>
#include <kernel/threadmgr.h>
#include "sa.h"

#define SA_AUDIO_BGM_PRIORITY	0xBFF
#define SA_AUDIO_FRAME_USEC	21334

static int s_bufferIndex;
static char *s_buffer;
static int s_port = -1;
static int s_volume;
static char s_mute;
static char s_volumeChanged;
static char s_bgmAcquired;
static int s_bufferSize;

int SaAudioAcquire(void)
{
	int ret = 0;

	if (!s_bgmAcquired) {
		ret = sceAppMgrAcquireBgmPortWithPriority(SA_AUDIO_BGM_PRIORITY);
		if (ret >= 0)
			s_bgmAcquired = 1;
	}
	return ret;
}

static inline void ReleasePort(void)
{
	if (s_port >= 0) {
		sceAudioOutOutput(s_port, NULL);
		sceAudioOutReleasePort(s_port);
		s_port = -1;
	}
}

void SaAudioClose(void)
{
	if (s_buffer != NULL) {
		SaMemFree(s_buffer);
		s_buffer = NULL;
	}
	ReleasePort();
}

static inline void SetVolume(int volume)
{
	if (s_volume != volume || s_volumeChanged) {
		SceInt32 vol[2];

		s_volume = volume;
		if (s_mute)
			volume = 0;
		vol[0] = volume;
		vol[1] = volume;
		sceAudioOutSetVolume(s_port,
				     SCE_AUDIO_VOLUME_FLAG_L_CH | SCE_AUDIO_VOLUME_FLAG_R_CH, vol);
		s_volumeChanged = 0;
	}
}

int SaAudioOpen(int channels, int bits, int samples, int rate, int *size)
{
	int ret;

	if (channels != 2 || bits != 16 || rate != 48000)
		return PREMO_ERROR_INVALID;

	s_bufferIndex = 0;
	s_bufferSize = channels * (bits / 8) * samples;
	*size = s_bufferSize;

	ret = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_BGM, samples, rate,
				  SCE_AUDIO_OUT_PARAM_FORMAT_S16_STEREO);
	if (ret >= 0) {
		s_port = ret;
		s_buffer = SaMemAlloc(s_bufferSize * 2);
		if (s_buffer == NULL) {
			ret = PREMO_ERROR_NO_MEMORY;
			ReleasePort();
		} else {
			sce_paf_memset(s_buffer, 0, s_bufferSize * 2);
			SetVolume(SCE_AUDIO_VOLUME_0DB);
			ret = 0;
		}
	}
	return ret;
}

void SaAudioRelease(void)
{
	if (s_bgmAcquired) {
		sceAppMgrReleaseBgmPort();
		s_bgmAcquired = 0;
	}
}

void *SaAudioGetBuffer(void)
{
	s_bufferIndex ^= 1;
	return s_buffer + s_bufferIndex * s_bufferSize;
}

int SaAudioOutput(void *buf)
{
	return sceAudioOutOutput(s_port, s_buffer + s_bufferIndex * s_bufferSize);
}

int SaAudioWait(void)
{
	sceKernelDelayThread(SA_AUDIO_FRAME_USEC);
	return 0;
}

void SaAudioSetMute(char mute)
{
	s_mute = mute;
	s_volumeChanged = 1;
}
