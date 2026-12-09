/*
 * NGP/kermit/src/lib/libpd/libpdaudio.c
 *
 * Factory audio playback and test tone generator:
 *   - Real-time sine wave synthesis over SceAudioOut
 *   - Mic/line-in loopback via SceAudioInForDiag -> SceAudioOut
 *   - WAV file streaming playback from storage
 */

#include "libpd.h"

#define AUDIO_GRAIN_SAMPLES  256
#define AUDIO_SAMPLE_RATE    48000
#define PI_F                 3.14159265358979323846f

static SceUID s_sinThreadId = -1;
static SceUID s_sinEventId  = -1;
static int    s_sinFreqHz   = 1000;
static int    s_sinVolume   = 0x8000;
static int    s_sinChMask   = 3;

static SceUID s_loopThreadId = -1;
static SceUID s_loopEventId  = -1;
static int    s_loopMode     = 0;

static int audio_sinout_thread(SceSize args, void *argp)
{
	SceInt16 pcm[AUDIO_GRAIN_SAMPLES * 2];
	SceUInt outBits = 0;
	int port;
	int vols[2];
	float phase = 0.0f;
	float step = (2.0f * PI_F * (float)s_sinFreqHz) / (float)AUDIO_SAMPLE_RATE;

	(void)args;
	(void)argp;

	port = sceAudioOutOpenPort(0, AUDIO_GRAIN_SAMPLES, AUDIO_SAMPLE_RATE, 1);
	if (port < 0)
		return sceKernelExitThread(port);

	vols[0] = (s_sinChMask & 1) ? s_sinVolume : 0;
	vols[1] = (s_sinChMask & 2) ? s_sinVolume : 0;
	sceAudioOutSetVolume(port, 3, vols);

	for (;;) {
		int i;
		if (sceKernelPollEventFlag(s_sinEventId, 1u,
		                           SCE_KERNEL_EVF_WAITMODE_OR | SCE_KERNEL_EVF_WAITMODE_CLEAR_PAT,
		                           &outBits) == 0 && (outBits & 1u) != 0)
			break;

		for (i = 0; i < AUDIO_GRAIN_SAMPLES; ++i) {
			SceInt16 s = (SceInt16)(sinf(phase) * 28000.0f);
			pcm[i * 2]     = (s_sinChMask & 1) ? s : 0;
			pcm[i * 2 + 1] = (s_sinChMask & 2) ? s : 0;
			phase += step;
			if (phase >= 2.0f * PI_F)
				phase -= 2.0f * PI_F;
		}
		sceAudioOutOutput(port, pcm);
	}

	sceAudioOutReleasePort(port);
	return sceKernelExitThread(0);
}

static int audio_loopback_thread(SceSize args, void *argp)
{
	SceInt16 inBuf[AUDIO_GRAIN_SAMPLES];
	SceInt16 outBuf[AUDIO_GRAIN_SAMPLES * 2];
	SceUInt outBits = 0;
	int inPort, outPort;

	(void)args;
	(void)argp;

	inPort = sceAudioInOpenPortForDiag(s_loopMode, AUDIO_GRAIN_SAMPLES, 16000, 0);
	if (inPort < 0)
		return sceKernelExitThread(inPort);

	outPort = sceAudioOutOpenPort(0, AUDIO_GRAIN_SAMPLES, 16000, 1);
	if (outPort < 0) {
		sceAudioInReleasePort(inPort);
		return sceKernelExitThread(outPort);
	}

	for (;;) {
		int i;
		if (sceKernelPollEventFlag(s_loopEventId, 1u,
		                           SCE_KERNEL_EVF_WAITMODE_OR | SCE_KERNEL_EVF_WAITMODE_CLEAR_PAT,
		                           &outBits) == 0 && (outBits & 1u) != 0)
			break;

		if (sceAudioInInput(inPort, inBuf) < 0) {
			sceKernelDelayThread(5000);
			continue;
		}
		for (i = 0; i < AUDIO_GRAIN_SAMPLES; ++i) {
			outBuf[i * 2]     = inBuf[i];
			outBuf[i * 2 + 1] = inBuf[i];
		}
		sceAudioOutOutput(outPort, outBuf);
	}

	sceAudioOutReleasePort(outPort);
	sceAudioInReleasePort(inPort);
	return sceKernelExitThread(0);
}

int pdLibAudioSinoutStart(int freqHz, int volume, int channelMask)
{
	int ret;

	if (s_sinThreadId >= 0)
		pdLibAudioSinoutStop();

	s_sinFreqHz = (freqHz > 0) ? freqHz : 1000;
	s_sinVolume = (volume >= 0) ? volume : 0x8000;
	s_sinChMask = (channelMask != 0) ? channelMask : 3;

	s_sinEventId = sceKernelCreateEventFlag("PdAudioSinEvent", 0, 0, SCE_NULL);
	if (s_sinEventId < 0)
		return s_sinEventId;

	s_sinThreadId = sceKernelCreateThread("PdAudioSinThread", audio_sinout_thread,
	                                      0x100000E0, 0x8000u, 0, 0x70000, SCE_NULL);
	if (s_sinThreadId < 0) {
		sceKernelDeleteEventFlag(s_sinEventId);
		s_sinEventId = -1;
		return s_sinThreadId;
	}

	ret = sceKernelStartThread(s_sinThreadId, 0, SCE_NULL);
	if (ret < 0)
		pdLibAudioSinoutStop();
	return ret;
}

int pdLibAudioSinoutStop(void)
{
	if (s_sinEventId >= 0)
		sceKernelSetEventFlag(s_sinEventId, 1u);
	if (s_sinThreadId >= 0) {
		SceUInt timeout = 3000000u;
		sceKernelWaitThreadEnd(s_sinThreadId, SCE_NULL, &timeout);
		sceKernelDeleteThread(s_sinThreadId);
		s_sinThreadId = -1;
	}
	if (s_sinEventId >= 0) {
		sceKernelDeleteEventFlag(s_sinEventId);
		s_sinEventId = -1;
	}
	return SCE_OK;
}

int pdLibAudioLoopbackStart(int mode)
{
	int ret;

	if (s_loopThreadId >= 0)
		pdLibAudioLoopbackStop();

	s_loopMode = mode;
	s_loopEventId = sceKernelCreateEventFlag("PdAudioLoopEvent", 0, 0, SCE_NULL);
	if (s_loopEventId < 0)
		return s_loopEventId;

	s_loopThreadId = sceKernelCreateThread("PdAudioLoopThread", audio_loopback_thread,
	                                       0x100000E0, 0x8000u, 0, 0x70000, SCE_NULL);
	if (s_loopThreadId < 0) {
		sceKernelDeleteEventFlag(s_loopEventId);
		s_loopEventId = -1;
		return s_loopThreadId;
	}

	ret = sceKernelStartThread(s_loopThreadId, 0, SCE_NULL);
	if (ret < 0)
		pdLibAudioLoopbackStop();
	return ret;
}

int pdLibAudioLoopbackStop(void)
{
	if (s_loopEventId >= 0)
		sceKernelSetEventFlag(s_loopEventId, 1u);
	if (s_loopThreadId >= 0) {
		SceUInt timeout = 3000000u;
		sceKernelWaitThreadEnd(s_loopThreadId, SCE_NULL, &timeout);
		sceKernelDeleteThread(s_loopThreadId);
		s_loopThreadId = -1;
	}
	if (s_loopEventId >= 0) {
		sceKernelDeleteEventFlag(s_loopEventId);
		s_loopEventId = -1;
	}
	return SCE_OK;
}

int pdLibAudioPlayFile(const char *path)
{
	SceUID fd;
	SceInt16 buf[AUDIO_GRAIN_SAMPLES * 2];
	int port;
	int rd;

	if (path == SCE_NULL)
		return SCE_PD_ERROR_INVALID_ARG;

	fd = sceIoOpen(path, SCE_O_RDONLY, 0);
	if (fd < 0)
		return fd;

	/* Skip standard 44-byte RIFF/WAVE header if present */
	sceIoLseek(fd, 44, SCE_SEEK_SET);
	port = sceAudioOutOpenPort(0, AUDIO_GRAIN_SAMPLES, AUDIO_SAMPLE_RATE, 1);
	if (port < 0) {
		sceIoClose(fd);
		return port;
	}

	while ((rd = sceIoRead(fd, buf, sizeof(buf))) > 0) {
		if ((size_t)rd < sizeof(buf))
			memset((SceUInt8 *)buf + rd, 0, sizeof(buf) - (size_t)rd);
		sceAudioOutOutput(port, buf);
	}

	sceAudioOutReleasePort(port);
	sceIoClose(fd);
	return SCE_OK;
}
