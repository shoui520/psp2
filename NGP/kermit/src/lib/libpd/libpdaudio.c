/*
 * NGP/kermit/src/lib/libpd/libpdaudio.c
 *
 * Factory audio playback, sine wave synthesis, WAV file/memory player,
 * audio loopback (4-buffer ring between input and output threads),
 * recording, mixer volume control, and error callback notification.
 */

#include "libpd.h"

#define AUDIO_ERR_INVALID_PARAM    ((int)0x80010016)
#define AUDIO_ERR_NO_MEMORY        ((int)0x8001000C)
#define AUDIO_ERR_BAD_WAV          ((int)0x8001002F)
#define AUDIO_ERR_ALREADY_STARTED  ((int)0x80010078)
#define AUDIO_ERR_UNSUPPORTED      ((int)0x80010086)
#define AUDIO_EVF_TIMEOUT          ((int)0x80028005)
#define AUDIO_EVF_COND             ((int)0x800280E3)

#define AUDIO_SAMPLES_PER_FRAME    1536
#define AUDIO_FRAME_BYTES          (AUDIO_SAMPLES_PER_FRAME * 4)
#define AUDIO_LOOP_BUFS            4
#define AUDIO_OUT_MODE_STEREO      1
#define AUDIO_VOL_FLAG_LR          3

enum AudioThreadSlot {
	AUDIO_SLOT_SINOUT   = 0,
	AUDIO_SLOT_WAV_FILE = 1,
	AUDIO_SLOT_WAV_MEM  = 2,
	AUDIO_SLOT_LOOP_OUT = 3,
	AUDIO_SLOT_LOOP_IN  = 4,
	AUDIO_SLOT_REC      = 5,
	AUDIO_SLOT_MAX      = 6
};

typedef struct AudioThreadEntry {
	SceUID thid;
	SceUID evfid;
	int    port;
	int    lastErr;
	const char *threadName;
	const char *evfName;
	SceKernelThreadEntry entry;
} AudioThreadEntry;

typedef struct AudioErrNotify {
	int type;
	int errCode;
} AudioErrNotify;

typedef struct AudioRecParam {
	SceInt32    mode;
	SceInt32    recTimeSec;
	const char *filePath;
} AudioRecParam;

int vshSysconGetHardwareInfo2Wrapper(void *outBuf);

static int audio_sinout_thread(SceSize args, void *argp);
static int audio_wav_file_thread(SceSize args, void *argp);
static int audio_wav_mem_thread(SceSize args, void *argp);
static int audio_loop_out_thread(SceSize args, void *argp);
static int audio_loop_in_thread(SceSize args, void *argp);
static int audio_rec_thread(SceSize args, void *argp);

static AudioThreadEntry s_audioThreads[AUDIO_SLOT_MAX] = {
	{ -1, -1, -1, 0, "pdLibAudioSinOutThread",  "pdLibAudioSinOutEvf",  audio_sinout_thread   },
	{ -1, -1, -1, 0, "pdLibAudioWavFileThread", "pdLibAudioWavFileEvf", audio_wav_file_thread },
	{ -1, -1, -1, 0, "pdLibAudioWavMemThread",  "pdLibAudioWavMemEvf",  audio_wav_mem_thread  },
	{ -1, -1, -1, 0, "pdLibAudioLoopOutThread", "pdLibAudioLoopOutEvf", audio_loop_out_thread },
	{ -1, -1, -1, 0, "pdLibAudioLoopInThread",  "pdLibAudioLoopInEvf",  audio_loop_in_thread  },
	{ -1, -1, -1, 0, "pdLibAudioRecThread",     "pdLibAudioRecEvf",     audio_rec_thread      },
};

static SceUID s_loopSema = -1;
static SceUInt8 s_loopRingBuf[AUDIO_LOOP_BUFS][AUDIO_FRAME_BYTES];
static int s_loopBufReady[AUDIO_LOOP_BUFS];

static SceInt16 s_sinBuf[2][AUDIO_SAMPLES_PER_FRAME * 2];
static char s_wavFilePath[256];
static char s_recFilePath[256];
static SceUInt32 s_wavDataOffset = 0;
static SceUInt32 s_wavDataSize = 0;
static int s_wavIs44k = 0;
static int s_isRecording = 0;
static int s_codecIsConexant = 0;
static SceUID s_errorCbId = -1;
static AudioErrNotify s_errNotify;

static SceUInt32 read_le32_u8(const SceUInt8 *p)
{
	return (SceUInt32)p[0] |
	       ((SceUInt32)p[1] << 8) |
	       ((SceUInt32)p[2] << 16) |
	       ((SceUInt32)p[3] << 24);
}

static void notify_audio_error(int type, int errCode)
{
	if (s_errorCbId != -1) {
		s_errNotify.type = type;
		s_errNotify.errCode = errCode;
		sceKernelNotifyCallback(s_errorCbId, (int)(uintptr_t)&s_errNotify);
	}
}

static int audio_thread_start(int slot, SceSize argLen, void *argp)
{
	AudioThreadEntry *e;
	SceUID ev, th;
	SceUInt outBits = 0;
	SceUInt timeout = 1000000u;
	int ret;

	if (slot < 0 || slot >= AUDIO_SLOT_MAX) {
		PD_LOG_ERR("libpdaudio.c", 1410, "Param Error, type=%d\n", slot);
		return AUDIO_ERR_INVALID_PARAM;
	}
	e = &s_audioThreads[slot];
	if (e->thid != -1 || e->evfid != -1 || e->port != -1) {
		PD_LOG_ERR("libpdaudio.c", 1420, "Thread Already Start, thId=0x%x\n", e->thid);
		return AUDIO_ERR_ALREADY_STARTED;
	}

	ev = sceKernelCreateEventFlag(e->evfName, 0, 0, SCE_NULL);
	if (ev < 0) {
		PD_LOG_ERR("libpdaudio.c", 1428, "sceKernelCreateEventFlag() ret=0x%x\n", ev);
		return ev;
	}
	e->evfid = ev;

	th = sceKernelCreateThread(e->threadName, e->entry, 0x100000E0, 0x40000u, 0, 0x70000, SCE_NULL);
	if (th < 0) {
		PD_LOG_ERR("libpdaudio.c", 1440, "sceKernelCreateThread() ret=0x%x\n", th);
		return th;
	}
	e->thid = th;

	ret = sceKernelStartThread(th, argLen, argp);
	if (ret < 0) {
		PD_LOG_ERR("libpdaudio.c", 1448, "sceKernelStartThread() ret=0x%x\n", ret);
		return ret;
	}

	ret = sceKernelWaitEventFlag(e->evfid, 2u, 5u, &outBits, &timeout);
	if (ret < 0 && ret != AUDIO_EVF_TIMEOUT) {
		PD_LOG_ERR("libpdaudio.c", 1460, "sceKernelWaitEventFlag(), ret=0x%08x\n", ret);
		return ret;
	}
	if (e->lastErr < 0) {
		ret = e->lastErr;
		e->lastErr = 0;
	}
	return ret;
}

static int audio_thread_stop(int slot, SceUInt32 timeoutMs)
{
	AudioThreadEntry *e;
	int ret = 0;

	if (slot < 0 || slot >= AUDIO_SLOT_MAX) {
		PD_LOG_ERR("libpdaudio.c", 1483, "Param Error, type=%d\n", slot);
		return AUDIO_ERR_INVALID_PARAM;
	}
	e = &s_audioThreads[slot];
	if (e->thid != -1) {
		SceUInt timeoutUs = timeoutMs * 1000u;
		int r = sceKernelSetEventFlag(e->evfid, 1u);
		if (r < 0) {
			PD_LOG_ERR("libpdaudio.c", 1495, "sceKernelSetEventFlag() ret=0x%x\n", r);
			ret = r;
		}
		r = sceKernelWaitThreadEnd(e->thid, SCE_NULL, &timeoutUs);
		if (r < 0) {
			PD_LOG_ERR("libpdaudio.c", 1505, "sceKernelWaitThreadEnd() ret=0x%x\n", r);
			if (ret == 0)
				ret = r;
		}
		r = sceKernelDeleteThread(e->thid);
		if (r < 0) {
			PD_LOG_ERR("libpdaudio.c", 1513, "sceKernelDeleteThread() ret=0x%x\n", r);
			if (ret >= 0)
				ret = r;
		} else {
			e->thid = -1;
		}
	}
	if (e->evfid != -1) {
		int r = sceKernelDeleteEventFlag(e->evfid);
		if (r < 0) {
			PD_LOG_ERR("libpdaudio.c", 1526, "sceKernelDeleteEventFlag() ret=0x%x\n", ret);
			if (ret >= 0)
				ret = r;
		} else {
			e->evfid = -1;
		}
	}
	if (e->lastErr < 0) {
		ret = e->lastErr;
		e->lastErr = 0;
	}
	return ret;
}

static int check_stop_requested(SceUID evfid, int *outErr)
{
	SceUInt outBits = 0;
	int r = sceKernelPollEventFlag(evfid, 1u, 5u, &outBits);
	if (r == 0)
		return (outBits & 1u) != 0;
	if (r != AUDIO_EVF_COND && r < 0) {
		if (outErr != SCE_NULL)
			*outErr = r;
	}
	return 0;
}

static int audio_sinout_thread(SceSize args, void *argp)
{
	PdAudioSinOutParam param;
	AudioThreadEntry *e = &s_audioThreads[AUDIO_SLOT_SINOUT];
	int port, ret = 0, bufIdx = 0;
	int sampleIdx = 0;
	int vol[2];

	memset(&param, 0, sizeof(param));
	if (argp != SCE_NULL && args >= sizeof(param))
		memcpy(&param, argp, sizeof(param));
	if (param.sampleRate <= 0)
		param.sampleRate = 48000;

	port = sceAudioOutOpenPort(param.port, AUDIO_SAMPLES_PER_FRAME, param.sampleRate,
	                           AUDIO_OUT_MODE_STEREO);
	if (port < 0) {
		e->lastErr = port;
		sceKernelSetEventFlag(e->evfid, 2u);
		return sceKernelExitThread(0);
	}
	e->port = port;
	vol[0] = param.volL;
	vol[1] = param.volR;
	sceAudioOutSetVolume(port, AUDIO_VOL_FLAG_LR, vol);
	sceKernelSetEventFlag(e->evfid, 2u);

	for (;;) {
		if (param.freqHz != 0) {
			int i;
			SceInt16 *dst = s_sinBuf[bufIdx];
			for (i = 0; i < AUDIO_SAMPLES_PER_FRAME; ++i) {
				double phase = 6.283185307179586 * (double)param.freqHz *
				               (double)((sampleIdx + i) % param.sampleRate) / (double)param.sampleRate;
				int s = (int)(sin(phase) * 32767.0);
				if (s > 32767) s = 32767;
				if (s < -32768) s = -32768;
				dst[i * 2]     = (SceInt16)s;
				dst[i * 2 + 1] = (SceInt16)s;
			}
		} else {
			memset(s_sinBuf[bufIdx], 0, AUDIO_FRAME_BYTES);
		}
		ret = sceAudioOutOutput(port, s_sinBuf[bufIdx]);
		if (ret < 0) {
			PD_LOG_ERR("libpdaudio.c", 625, "sceAudioOutOutput() ret=0x%08x\n", ret);
			notify_audio_error(1, ret);
		}
		sampleIdx = (sampleIdx + AUDIO_SAMPLES_PER_FRAME) % param.sampleRate;
		bufIdx ^= 1;
		if (check_stop_requested(e->evfid, &ret))
			break;
	}

	sceAudioOutOutput(port, SCE_NULL);
	{
		int rr = sceAudioOutReleasePort(port);
		if (rr < 0) {
			PD_LOG_ERR("libpdaudio.c", 661, "sceAudioOutReleasePort() Error, ret=0x%x\n", rr);
			ret = rr;
		} else {
			e->port = -1;
		}
	}
	if (ret < 0)
		notify_audio_error(1, ret);
	e->lastErr = ret;
	PD_LOG_DBG("libpdaudio.c", 675, "_audioSinOutThread() end, ret=0x%08x\n", ret);
	return sceKernelExitThread(0);
}

static int audio_wav_file_thread(SceSize args, void *argp)
{
	PdAudioPlayBufParam param;
	AudioThreadEntry *e = &s_audioThreads[AUDIO_SLOT_WAV_FILE];
	SceUID fd;
	int port, ret = 0, bufIdx = 0;
	int vol[2];
	SceUInt32 remaining;

	memset(&param, 0, sizeof(param));
	if (argp != SCE_NULL && args >= sizeof(param))
		memcpy(&param, argp, sizeof(param));

	fd = sceIoOpen(s_wavFilePath, SCE_O_RDONLY, 0);
	if (fd < 0) {
		e->lastErr = fd;
		sceKernelSetEventFlag(e->evfid, 2u);
		return sceKernelExitThread(0);
	}
	port = sceAudioOutOpenPort(param.port, AUDIO_SAMPLES_PER_FRAME,
	                           param.sampleRate ? param.sampleRate : 48000,
	                           AUDIO_OUT_MODE_STEREO);
	if (port < 0) {
		sceIoClose(fd);
		e->lastErr = port;
		sceKernelSetEventFlag(e->evfid, 2u);
		return sceKernelExitThread(0);
	}
	e->port = port;
	vol[0] = param.volL;
	vol[1] = param.volR;
	sceAudioOutSetVolume(port, AUDIO_VOL_FLAG_LR, vol);
	sceKernelSetEventFlag(e->evfid, 2u);

	sceIoLseek(fd, (SceOff)s_wavDataOffset, SCE_SEEK_SET);
	remaining = s_wavDataSize;
	for (;;) {
		SceUInt32 chunk = (remaining > AUDIO_FRAME_BYTES) ? AUDIO_FRAME_BYTES : remaining;
		memset(s_sinBuf[bufIdx], 0, AUDIO_FRAME_BYTES);
		if (chunk > 0) {
			SceSSize rd = sceIoRead(fd, s_sinBuf[bufIdx], chunk);
			if (rd < 0) {
				ret = (int)rd;
				break;
			}
			remaining -= (SceUInt32)rd;
		}
		ret = sceAudioOutOutput(port, s_sinBuf[bufIdx]);
		bufIdx ^= 1;
		if (remaining == 0) {
			sceIoLseek(fd, (SceOff)s_wavDataOffset, SCE_SEEK_SET);
			remaining = s_wavDataSize;
		}
		if (check_stop_requested(e->evfid, &ret))
			break;
	}

	sceAudioOutOutput(port, SCE_NULL);
	sceAudioOutReleasePort(port);
	e->port = -1;
	sceIoClose(fd);
	e->lastErr = ret;
	return sceKernelExitThread(0);
}

static int audio_wav_mem_thread(SceSize args, void *argp)
{
	PdAudioPlayBufParam param;
	AudioThreadEntry *e = &s_audioThreads[AUDIO_SLOT_WAV_MEM];
	const SceUInt8 *base;
	SceUInt32 pos = 0;
	int port, ret = 0, bufIdx = 0;
	int vol[2];

	memset(&param, 0, sizeof(param));
	if (argp != SCE_NULL && args >= sizeof(param))
		memcpy(&param, argp, sizeof(param));

	port = sceAudioOutOpenPort(param.port, AUDIO_SAMPLES_PER_FRAME,
	                           param.sampleRate ? param.sampleRate : 48000,
	                           AUDIO_OUT_MODE_STEREO);
	if (port < 0) {
		e->lastErr = port;
		sceKernelSetEventFlag(e->evfid, 2u);
		return sceKernelExitThread(0);
	}
	e->port = port;
	vol[0] = param.volL;
	vol[1] = param.volR;
	sceAudioOutSetVolume(port, AUDIO_VOL_FLAG_LR, vol);
	sceKernelSetEventFlag(e->evfid, 2u);

	base = (const SceUInt8 *)param.pcmBuf + s_wavDataOffset;
	for (;;) {
		SceUInt32 avail = (pos < s_wavDataSize) ? (s_wavDataSize - pos) : 0u;
		SceUInt32 chunk = (avail > AUDIO_FRAME_BYTES) ? AUDIO_FRAME_BYTES : avail;
		memset(s_sinBuf[bufIdx], 0, AUDIO_FRAME_BYTES);
		if (chunk > 0 && param.pcmBuf != SCE_NULL) {
			memcpy(s_sinBuf[bufIdx], base + pos, chunk);
			pos += chunk;
		}
		ret = sceAudioOutOutput(port, s_sinBuf[bufIdx]);
		bufIdx ^= 1;
		if (pos >= s_wavDataSize)
			pos = 0;
		if (check_stop_requested(e->evfid, &ret))
			break;
	}

	sceAudioOutOutput(port, SCE_NULL);
	sceAudioOutReleasePort(port);
	e->port = -1;
	e->lastErr = ret;
	return sceKernelExitThread(0);
}

static int audio_loop_out_thread(SceSize args, void *argp)
{
	PdAudioLoopbackParam param;
	AudioThreadEntry *e = &s_audioThreads[AUDIO_SLOT_LOOP_OUT];
	int port, ret = 0, idx = 0;
	int vol[2];

	memset(&param, 0, sizeof(param));
	if (argp != SCE_NULL && args >= sizeof(param))
		memcpy(&param, argp, sizeof(param));

	port = sceAudioOutOpenPort(param.port, AUDIO_SAMPLES_PER_FRAME,
	                           param.sampleRate ? param.sampleRate : 48000,
	                           AUDIO_OUT_MODE_STEREO);
	if (port < 0) {
		e->lastErr = port;
		sceKernelSetEventFlag(e->evfid, 2u);
		return sceKernelExitThread(0);
	}
	e->port = port;
	vol[0] = param.volL;
	vol[1] = param.volR;
	sceAudioOutSetVolume(port, AUDIO_VOL_FLAG_LR, vol);
	sceKernelSetEventFlag(e->evfid, 2u);

	for (;;) {
		if (s_loopBufReady[idx] != 0) {
			ret = sceAudioOutOutput(port, s_loopRingBuf[idx]);
			sceKernelWaitSema(s_loopSema, 1, SCE_NULL);
			s_loopBufReady[idx] = 0;
			idx = (idx + 1) % AUDIO_LOOP_BUFS;
			sceKernelSignalSema(s_loopSema, 1);
		} else {
			sceKernelDelayThread(200);
		}
		if (check_stop_requested(e->evfid, &ret))
			break;
	}

	sceAudioOutOutput(port, SCE_NULL);
	sceAudioOutReleasePort(port);
	e->port = -1;
	e->lastErr = ret;
	return sceKernelExitThread(0);
}

static int audio_loop_in_thread(SceSize args, void *argp)
{
	PdAudioLoopbackParam param;
	AudioThreadEntry *e = &s_audioThreads[AUDIO_SLOT_LOOP_IN];
	int inPort, ret = 0, idx = 0;

	memset(&param, 0, sizeof(param));
	if (argp != SCE_NULL && args >= sizeof(param))
		memcpy(&param, argp, sizeof(param));

	PD_LOG_DBG("libpdaudio.c", 1155, "_audioLoopInThread() start\n");
	inPort = sceAudioInOpenPortForDiag(14, AUDIO_SAMPLES_PER_FRAME, 48000, 0);
	if (inPort < 0) {
		PD_LOG_ERR("libpdaudio.c", 1160, "sceAudioInOpenPortForDiag(), ret=0x%08x\n", inPort);
		ret = inPort;
		notify_audio_error(4, ret);
		e->lastErr = ret;
		return sceKernelExitThread(0);
	}
	ret = sceKernelSetEventFlag(e->evfid, 2u);
	if (ret < 0) {
		PD_LOG_ERR("libpdaudio.c", 1168, "sceKernelSetEventFlag() ret=0x%x\n", ret);
		sceAudioInReleasePort(inPort);
		notify_audio_error(4, ret);
		e->lastErr = ret;
		return sceKernelExitThread(0);
	}

	for (;;) {
		if (s_loopBufReady[idx] == 0) {
			SceInt16 *samples = (SceInt16 *)s_loopRingBuf[idx];
			int i;
			ret = sceAudioInInput(inPort, samples);
			if (ret < 0)
				PD_LOG_ERR("libpdaudio.c", 1185, "sceAudioInInput(), ret=0x%08x\n", ret);

			if ((SceUInt32)param.inputMode <= 1u) {
				if (s_codecIsConexant == 1 || param.inputMode == 0) {
					for (i = 0; i < AUDIO_SAMPLES_PER_FRAME; ++i)
						samples[i * 2 + 1] = samples[i * 2];
				} else {
					for (i = 0; i < AUDIO_SAMPLES_PER_FRAME; ++i)
						samples[i * 2] = samples[i * 2 + 1];
				}
			}

			sceKernelWaitSema(s_loopSema, 1, SCE_NULL);
			s_loopBufReady[idx] = 1;
			idx = (idx + 1) % AUDIO_LOOP_BUFS;
			sceKernelSignalSema(s_loopSema, 1);
		} else {
			sceKernelDelayThread(200);
		}

		if (check_stop_requested(e->evfid, &ret))
			break;
		if (ret < 0)
			notify_audio_error(4, ret);
	}

	{
		int rr = sceAudioInReleasePort(inPort);
		if (rr < 0) {
			PD_LOG_ERR("libpdaudio.c", 1244, "sceAudioInReleasePort(), ret=0x%08x\n", rr);
			ret = rr;
		}
	}
	if (ret < 0)
		notify_audio_error(4, ret);
	e->lastErr = ret;
	PD_LOG_DBG("libpdaudio.c", 1256, "_audioLoopInThread() end, ret=0x%08x\n", ret);
	return sceKernelExitThread(0);
}

static int audio_rec_thread(SceSize args, void *argp)
{
	AudioRecParam param;
	AudioThreadEntry *e = &s_audioThreads[AUDIO_SLOT_REC];
	int inPort, ret = 0;
	SceUID fd;
	int frames;

	memset(&param, 0, sizeof(param));
	if (argp != SCE_NULL && args >= sizeof(param))
		memcpy(&param, argp, sizeof(param));

	inPort = sceAudioInOpenPortForDiag(14, AUDIO_SAMPLES_PER_FRAME, 48000, 0);
	if (inPort < 0) {
		e->lastErr = inPort;
		sceKernelSetEventFlag(e->evfid, 2u);
		return sceKernelExitThread(0);
	}
	fd = sceIoOpen(s_recFilePath, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0606);
	if (fd < 0) {
		sceAudioInReleasePort(inPort);
		e->lastErr = fd;
		sceKernelSetEventFlag(e->evfid, 2u);
		return sceKernelExitThread(0);
	}
	sceKernelSetEventFlag(e->evfid, 2u);

	frames = (param.recTimeSec > 0 ? param.recTimeSec : 1) * 48000 / AUDIO_SAMPLES_PER_FRAME;
	while (frames-- > 0) {
		ret = sceAudioInInput(inPort, s_loopRingBuf[0]);
		if (ret < 0)
			break;
		sceIoWrite(fd, s_loopRingBuf[0], AUDIO_FRAME_BYTES);
		if (check_stop_requested(e->evfid, &ret))
			break;
	}

	sceIoClose(fd);
	sceAudioInReleasePort(inPort);
	s_isRecording = 0;
	e->lastErr = ret;
	return sceKernelExitThread(0);
}

static int parse_wav_file(const char *path)
{
	SceUID fd;
	SceUInt8 hdr[12];
	SceUInt8 tag[4], szBuf[4];
	SceUInt32 offset = 12;
	int ret = 0;

	fd = sceIoOpen(path, SCE_O_RDONLY, 0);
	if (fd < 0) {
		PD_LOG_ERR("libpdaudio.c", 1613, "sceIoOpen() ret=0x%08x, PATH=%s\n", fd, path);
		return fd;
	}
	if (sceIoLseek(fd, 0, SCE_SEEK_SET) < 0 || sceIoRead(fd, hdr, 12) < 12) {
		sceIoClose(fd);
		return AUDIO_ERR_BAD_WAV;
	}
	if (memcmp(hdr, "RIFF", 4) != 0 || memcmp(hdr + 8, "WAVE", 4) != 0) {
		sceIoClose(fd);
		return AUDIO_ERR_BAD_WAV;
	}

	for (;;) {
		SceUInt32 chunkSize;
		if (sceIoRead(fd, tag, 4) < 4 || sceIoRead(fd, szBuf, 4) < 4) {
			ret = AUDIO_ERR_BAD_WAV;
			break;
		}
		chunkSize = read_le32_u8(szBuf);
		if (memcmp(tag, "data", 4) == 0) {
			s_wavDataOffset = offset + 8u;
			s_wavDataSize = chunkSize;
			ret = 0;
			break;
		}
		if (chunkSize == 0) {
			ret = AUDIO_ERR_BAD_WAV;
			break;
		}
		{
			SceUInt8 *tmp = (SceUInt8 *)malloc(chunkSize);
			if (tmp == SCE_NULL) {
				ret = AUDIO_ERR_NO_MEMORY;
				break;
			}
			if (sceIoRead(fd, tmp, chunkSize) < (SceSSize)chunkSize) {
				free(tmp);
				ret = AUDIO_ERR_BAD_WAV;
				break;
			}
			if (memcmp(tag, "fmt ", 4) == 0 && chunkSize >= 8)
				s_wavIs44k = (tmp[4] == 0x44u && tmp[5] == 0xACu && tmp[6] == 0 && tmp[7] == 0);
			free(tmp);
		}
		offset += 8u + chunkSize;
	}
	sceIoClose(fd);
	return ret;
}

static int parse_wav_memory(const SceUInt8 *buf)
{
	const SceUInt8 *p;
	SceUInt32 offset = 12;

	if (buf == SCE_NULL || memcmp(buf, "RIFF", 4) != 0 || memcmp(buf + 8, "WAVE", 4) != 0)
		return AUDIO_ERR_BAD_WAV;

	p = buf + 12;
	for (;;) {
		SceUInt32 chunkSize = read_le32_u8(p + 4);
		if (memcmp(p, "data", 4) == 0) {
			s_wavDataOffset = offset + 8u;
			s_wavDataSize = chunkSize;
			return 0;
		}
		if (chunkSize == 0)
			return AUDIO_ERR_BAD_WAV;
		if (memcmp(p, "fmt ", 4) == 0 && chunkSize >= 8)
			s_wavIs44k = (p[12] == 0x44u && p[13] == 0xACu && p[14] == 0 && p[15] == 0);
		p += 8u + chunkSize;
		offset += 8u + chunkSize;
	}
}

int pdLibAudioInit(void)
{
	SceUInt8 hwInfo[20];
	int ret;

	s_codecIsConexant = 0;
	s_errorCbId = -1;
	memset(&s_errNotify, 0, sizeof(s_errNotify));
#ifdef KERMIT_APP_COMMITMENT_REPORT
	(void)hwInfo;
	ret = SCE_OK;
#else
	memset(hwInfo, 0, sizeof(hwInfo));
	ret = vshSysconGetHardwareInfo2Wrapper(hwInfo);
	if (ret < 0) {
		PD_LOG_ERR("libpdaudio.c", 1996, "vshSysconGetHardwareInfo2() fail (%08x)\n", ret);
		PD_LOG_ERR("libpdaudio.c", 174, "_audioCheckCodecIcType(), ret=0x%08x\n", ret);
	} else {
		s_codecIsConexant = (hwInfo[0] & 0x40u) != 0;
		PD_LOG_DBG("libpdaudio.c", 2006, "codecType=%d\n", s_codecIsConexant);
	}
#endif
	return ret;
}

int pdLibAudioSinoutStartEx(const PdAudioSinOutParam *param)
{
	PdAudioSinOutParam copy;
	int ret;

	if (param == SCE_NULL)
		return AUDIO_ERR_INVALID_PARAM;
	copy = *param;
	ret = audio_thread_start(AUDIO_SLOT_SINOUT, sizeof(copy), &copy);
	if (ret < 0)
		PD_LOG_ERR("libpdaudio.c", 192, "_audioThreadStart() ret=0x%x\n", ret);
	return ret;
}

int pdLibAudioSinOutStop(SceUInt32 timeoutMs)
{
	return audio_thread_stop(AUDIO_SLOT_SINOUT, timeoutMs);
}

int pdLibAudioPlayBufStart(const PdAudioPlayBufParam *param)
{
	PdAudioPlayBufParam copy;
	int slot, ret;

	if (param == SCE_NULL)
		return AUDIO_ERR_INVALID_PARAM;
	if (s_audioThreads[AUDIO_SLOT_WAV_FILE].thid >= 0 ||
	    s_audioThreads[AUDIO_SLOT_WAV_MEM].thid >= 0) {
		PD_LOG_ERR("libpdaudio.c", 225, "Thread Already Stop\n");
		return AUDIO_ERR_ALREADY_STARTED;
	}

	copy = *param;
	if (copy.flags != 0 && copy.pcmBuf != SCE_NULL && ((const char *)copy.pcmBuf)[0] != 'R') {
		memset(s_wavFilePath, 0, sizeof(s_wavFilePath));
		strncpy(s_wavFilePath, (const char *)copy.pcmBuf, sizeof(s_wavFilePath) - 1);
		ret = parse_wav_file(s_wavFilePath);
		if (ret < 0) {
			PD_LOG_ERR("libpdaudio.c", 238, "_checkWavOutDataSize(), ret=0x%x\n", ret);
			return ret;
		}
		slot = AUDIO_SLOT_WAV_FILE;
	} else {
		ret = parse_wav_memory((const SceUInt8 *)copy.pcmBuf);
		if (ret < 0) {
			PD_LOG_ERR("libpdaudio.c", 249, "_checkWavOutDataSizeOnMemory(), ret=0x%x\n", ret);
			return ret;
		}
		slot = AUDIO_SLOT_WAV_MEM;
	}

	if (copy.sampleRate == 0) {
		if (s_wavIs44k) {
			copy.port = 1;
			copy.sampleRate = 44100;
			PD_LOG_DBG("libpdaudio.c", 261, "waveout smplFreq: 44.1KHz\n");
		} else {
			copy.port = 0;
			copy.sampleRate = 48000;
			PD_LOG_DBG("libpdaudio.c", 266, "waveout smplFreq: 48KHz\n");
		}
	}
	PD_LOG_DBG("libpdaudio.c", 270, "wavDataSize=%d\n", (int)s_wavDataSize);
	PD_LOG_DBG("libpdaudio.c", 271, "wavDataOffset=%d\n", (int)s_wavDataOffset);
	ret = audio_thread_start(slot, sizeof(copy), &copy);
	if (ret < 0)
		PD_LOG_ERR("libpdaudio.c", 276, "_audioThreadStart() ret=0x%x\n", ret);
	return ret;
}

int pdLibAudioPlayBufStop(SceUInt32 timeoutMs)
{
	int slot = (s_audioThreads[AUDIO_SLOT_WAV_MEM].thid >= 0) ? AUDIO_SLOT_WAV_MEM : AUDIO_SLOT_WAV_FILE;
	int ret = audio_thread_stop(slot, timeoutMs);
	if (ret < 0)
		PD_LOG_ERR("libpdaudio.c", 300, "_audioThreadStop() ret=0x%x\n", ret);
	s_wavDataSize = 0;
	return ret;
}

int pdLibAudioLoopbackStartEx(const PdAudioLoopbackParam *param)
{
	PdAudioLoopbackParam copy;
	int ret;

	if (param == SCE_NULL)
		return AUDIO_ERR_INVALID_PARAM;
	memset(s_loopBufReady, 0, sizeof(s_loopBufReady));
	if (s_loopSema == -1) {
		s_loopSema = sceKernelCreateSema("pdLibAudioLoopSema", 0, 1, 1, SCE_NULL);
		if (s_loopSema < 0)
			return s_loopSema;
	}
	copy = *param;
	ret = audio_thread_start(AUDIO_SLOT_LOOP_IN, sizeof(copy), &copy);
	if (ret < 0)
		return ret;
	return audio_thread_start(AUDIO_SLOT_LOOP_OUT, sizeof(copy), &copy);
}

int pdLibAudioLoopbackStopEx(SceUInt32 timeoutMs)
{
	int ret = audio_thread_stop(AUDIO_SLOT_LOOP_OUT, timeoutMs);
	int r2 = audio_thread_stop(AUDIO_SLOT_LOOP_IN, timeoutMs);
	if (ret == 0)
		ret = r2;
	if (s_loopSema != -1) {
		int rs = sceKernelDeleteSema(s_loopSema);
		if (rs < 0) {
			PD_LOG_ERR("libpdaudio.c", 414, "sceKernelDeleteSema() ret=0x%x\n", rs);
			if (ret == 0)
				ret = rs;
		} else {
			s_loopSema = -1;
		}
	}
	return ret;
}

int pdLibAudioRecStart(const AudioRecParam *param)
{
	AudioRecParam copy;
	int ret;

	if (param == SCE_NULL || param->recTimeSec > 30) {
		PD_LOG_ERR("libpdaudio.c", 436, "recTime Param Error, recTime=%d\n",
		           param ? (int)param->recTimeSec : -1);
		return AUDIO_ERR_INVALID_PARAM;
	}
	memset(s_recFilePath, 0, sizeof(s_recFilePath));
	if (param->filePath != SCE_NULL)
		strncpy(s_recFilePath, param->filePath, sizeof(s_recFilePath) - 1);
	s_isRecording = 1;
	copy = *param;
	ret = audio_thread_start(AUDIO_SLOT_REC, sizeof(copy), &copy);
	if (ret < 0)
		PD_LOG_ERR("libpdaudio.c", 448, "_audioThreadStart() ret=0x%x\n", ret);
	return ret;
}

int pdLibAudioRecStop(SceUInt32 timeoutMs)
{
	int ret = audio_thread_stop(AUDIO_SLOT_REC, timeoutMs);
	if (ret < 0) {
		PD_LOG_ERR("libpdaudio.c", 465, "_audioThreadStop() ret=0x%x\n", ret);
		return ret;
	}
	s_isRecording = 0;
	return ret;
}

int pdLibAudioIsRecording(void)
{
	return s_isRecording;
}

int pdLibAudioOutputVolumeMixer(int volL, int volR)
{
	int vol[2] = { volL, volR };
	int i, ret = 0;

	for (i = 0; i < AUDIO_SLOT_MAX; ++i) {
		if (s_audioThreads[i].port >= 0 && s_audioThreads[i].lastErr >= 0) {
			ret = sceAudioOutSetVolume(s_audioThreads[i].port,
			                           AUDIO_VOL_FLAG_LR,
			                           vol);
			if (ret < 0) {
				PD_LOG_ERR("libpdaudio.c", 503, "sceAudioOutSetVolume() ret=0x%x\n", ret);
				return ret;
			}
		}
	}
	return ret;
}

int pdLibAudioRegisterErrorCallback(SceUID cbId)
{
	if (s_errorCbId != -1) {
		PD_LOG_ERR("libpdaudio.c", 523, "Callback Already Regist, errorCbId=0x%x\n", s_errorCbId);
		return AUDIO_ERR_ALREADY_STARTED;
	}
	s_errorCbId = cbId;
	return SCE_OK;
}

int pdLibAudioUnregisterErrorCallback(void)
{
	if (s_errorCbId == -1) {
		PD_LOG_ERR("libpdaudio.c", 537, "Callback Already UnRegist, errorCbId=0x%x\n", -1);
		return AUDIO_ERR_ALREADY_STARTED;
	}
	s_errorCbId = -1;
	return SCE_OK;
}

int pdLibAudioGetLoopbackDbgTime(void *outBuf, int count)
{
	(void)outBuf;
	(void)count;
	return AUDIO_ERR_UNSUPPORTED;
}

/* Convenience wrappers matching libpd.h legacy signatures */
int pdLibAudioSinoutStart(int freqHz, int volume, int channelMask)
{
	PdAudioSinOutParam p;
	memset(&p, 0, sizeof(p));
	p.sampleRate = 48000;
	p.volL = (channelMask & 1) ? volume : 0;
	p.volR = (channelMask & 2) ? volume : 0;
	p.freqHz = freqHz;
	return pdLibAudioSinoutStartEx(&p);
}

int pdLibAudioSinoutStop(void) { return pdLibAudioSinOutStop(3000); }

int pdLibAudioLoopbackStart(int mode)
{
	PdAudioLoopbackParam p;
	memset(&p, 0, sizeof(p));
	p.sampleRate = 48000;
	p.inputMode = mode;
	p.volL = 32767;
	p.volR = 32767;
	return pdLibAudioLoopbackStartEx(&p);
}

int pdLibAudioLoopbackStop(void) { return pdLibAudioLoopbackStopEx(3000); }

int pdLibAudioPlayFile(const char *path)
{
	PdAudioPlayBufParam p;
	memset(&p, 0, sizeof(p));
	p.volL = 32767;
	p.volR = 32767;
	p.flags = 1;
	p.pcmBuf = path;
	return pdLibAudioPlayBufStart(&p);
}
