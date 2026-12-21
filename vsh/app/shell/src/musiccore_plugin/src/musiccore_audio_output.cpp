/*
 * musiccore_audio_output.cpp: MusicCore audio output thread and volume fader
 * (3.650.011-CEX: 0x811E6D64..0x811E91C3).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/string.h>
#include <audioout.h>
#include <kernel/threadmgr.h>
#include "musiccore_audio_output.h"
#include "musiccore_heap.h"

extern "C" {
int sceAudioOutSetEffectType(int type);
int sceAppMgrAcquireBgmPortWithPriority(int priority);
int sceAppMgrReleaseBgmPort(void);
int sceAppMgrGetCurrentBgmState2(void *state);
int SceThreadmgrCoredumpTime_sceKernelExitThread(int status);
int sceShellAcquireSoundOutExclusive(int mode, int reserved, int flags,
				     int extraParam, int auxParam);
int sceShellReleaseSoundOutExclusive(void);
}

#define MUSICCORE_ERR_INTERNAL		((int)0x8FFF0002u)
#define MUSICCORE_ERR_NO_MEM		((int)0x8FFF0004u)
#define MUSICCORE_ERR_PARAM		((int)0x8FFF0005u)
#define MUSICCORE_ERR_EMPTY		((int)0x8FFF0011u)
#define MUSICCORE_ERR_CANCELED		((int)0x8FFF0012u)
#define MUSICCORE_ERR_QUEUE_FULL	((int)0x8FFF0013u)

#define SCE_KERNEL_ERR_NO_MEMORY	((int)0x8002710Bu)
#define SCE_KERNEL_ERR_WAIT_CANCEL	((int)0x80028007u)
#define SCE_AUDIO_ERR_BUSY		((int)0x80260002u)
#define SCE_AUDIO_ERR_NO_MEM		((int)0x8026000Du)

#define MUSICCORE_MIN_DB		(-96.4f)
#define MUSICCORE_QUEUE_CAP		16

struct MusicCoreVolumeDbEntry {
	double db;
	double linear;
};

static const MusicCoreVolumeDbEntry s_volumeDbTable[15] = {
	{   0.0,  32768.0   },
	{  -1.0,  29204.511 },
	{  -3.0,  23197.967 },
	{  -5.0,  18426.801 },
	{  -7.0,  14636.928 },
	{ -10.0,  10362.151 },
	{ -15.0,   5827.066 },
	{ -20.0,   3276.8   },
	{ -25.0,   1842.68  },
	{ -30.0,   1036.215 },
	{ -40.0,    327.68  },
	{ -50.0,    103.622 },
	{ -60.0,     32.768 },
	{ -75.0,      5.827 },
	{ (double)(-96.4f), 0.496 },
};

static inline int mapKernelErr(int err)
{
	if (err == SCE_KERNEL_ERR_WAIT_CANCEL)
		return MUSICCORE_ERR_CANCELED;
	if (err == SCE_KERNEL_ERR_NO_MEMORY)
		return MUSICCORE_ERR_NO_MEM;
	return MUSICCORE_ERR_INTERNAL;
}

static inline int mapAudioErr(int err)
{
	if (err == SCE_AUDIO_ERR_NO_MEM)
		return MUSICCORE_ERR_NO_MEM;
	return MUSICCORE_ERR_INTERNAL;
}

static inline int roundFloatToInt(float val)
{
	double d = (double)val;
	if (val >= 0.0f)
		return (int)(d + 0.5);
	return (int)(d - 0.5);
}

/* 0x811E732E */
static float musicCoreLinearToDb(float linearVol)
{
	double val = (double)linearVol;
	double dbHi = 0.0, dbLo = 0.0, linHi = 0.0, linLo = 0.0;
	int i;

	if (val >= s_volumeDbTable[7].linear) {
		for (i = 0; i <= 7; ++i) {
			if (val >= s_volumeDbTable[i].linear) {
				if (i == 0)
					return (float)s_volumeDbTable[0].db;
				dbHi = s_volumeDbTable[i - 1].db;
				linLo = s_volumeDbTable[i].linear;
				dbLo = s_volumeDbTable[i].db;
				linHi = s_volumeDbTable[i - 1].linear;
				break;
			}
		}
	} else {
		for (i = 7; i < 15; ++i) {
			if (val >= s_volumeDbTable[i].linear) {
				if (i == 0)
					return (float)s_volumeDbTable[0].db;
				dbHi = s_volumeDbTable[i - 1].db;
				linLo = s_volumeDbTable[i].linear;
				dbLo = s_volumeDbTable[i].db;
				linHi = s_volumeDbTable[i - 1].linear;
				break;
			}
		}
		if (i >= 15)
			return (float)s_volumeDbTable[14].db;
	}

	return (float)(dbLo + (val - linLo) * ((dbHi - dbLo) / (linHi - linLo)));
}

/* 0x811E88CE */
static float musicCoreDbToLinear(float dbVal)
{
	double val = (double)dbVal;
	double linHi = 0.0, linLo = 0.0, dbHi = 0.0, dbLo = 0.0;
	int i;

	if (val >= s_volumeDbTable[7].db) {
		for (i = 0; i <= 7; ++i) {
			if (val >= s_volumeDbTable[i].db) {
				if (i == 0)
					return (float)s_volumeDbTable[0].linear;
				dbHi = s_volumeDbTable[i - 1].db;
				dbLo = s_volumeDbTable[i].db;
				linHi = s_volumeDbTable[i - 1].linear;
				linLo = s_volumeDbTable[i].linear;
				break;
			}
		}
	} else {
		for (i = 7; i < 15; ++i) {
			if (val >= s_volumeDbTable[i].db) {
				if (i == 0)
					return (float)s_volumeDbTable[0].linear;
				dbHi = s_volumeDbTable[i - 1].db;
				dbLo = s_volumeDbTable[i].db;
				linHi = s_volumeDbTable[i - 1].linear;
				linLo = s_volumeDbTable[i].linear;
				break;
			}
		}
		if (i >= 15)
			return (float)s_volumeDbTable[14].linear;
	}

	return (float)(linHi + (val - dbHi) * ((linLo - linHi) / (dbLo - dbHi)));
}

/* 0x811E6D64 */
MusicCoreAudioOutput::MusicCoreAudioOutput()
{
	m_muted = 0;
	m_initialized = 0;
	m_reqClosePort = 0;
	m_reqOpenPort = 0;
	m_exitFlag = 0;
	m_fnStart = NULL;
	m_fnStop = NULL;
	m_fnPushPcm = NULL;
	m_fnFlush = NULL;
	m_threadId = -1;
	m_mainStatusEvf = -1;
	m_mutex = -1;
	m_paused = 0;
	m_stoppedEvf = -1;
	m_channels = 0;
	m_grain = 0;
	m_freq = 0;
	m_mode = 0;
	m_curVolume = 0x8000;
	m_queueCount = 0;
	m_effectType = 0;
	m_effectParams[0] = 0;
	m_effectParams[1] = 0;
	m_effectParams[2] = 0;
	m_alcMode = 0;
	m_port = -1;
	m_queue = NULL;
	m_writeIdx = 0;
	m_readIdx = 0;
	m_progressCb = NULL;
	m_progressArg = NULL;
	m_lastTimestamp = -1;
	m_adoptCb = NULL;
	m_adoptArg = NULL;
	m_curBgmPriority = -1;
	m_reqBgmPriority = -1;
	m_prevBgmPriority = -1;
	m_fadeCb = NULL;
	m_fadeArg = NULL;
	m_targetVolume = 0x8000;
	m_baseDb = 0.0f;
	m_linearFadeRemainMs = 0;
	m_linearFadeMode = 3;
	m_linearGain = 1.0f;
	m_dbFadeRemainMs = 0;
	m_dbFadeMode = 3;
	m_dbOffset = 0.0f;
	m_exclParam.mode = 5;
	m_exclParam.reserved = 0;
	m_exclParam.flags = 0;
	m_exclParam.unusedWord = 0;
	m_exclParam.extraParam = 0;
	m_exclParam.auxParam = 0;
	m_pcmBuf[0] = NULL;
	m_pcmBuf[1] = NULL;
	m_pcmBufIdx = 0;
	m_pcmBuf[2] = NULL;
}

/* 0x811E6E22 */
MusicCoreAudioOutput::~MusicCoreAudioOutput()
{
	m_initialized = 0;
	m_pcmBuf[0] = NULL;
	m_pcmBuf[1] = NULL;
	m_pcmBuf[2] = NULL;
	m_channels = 0;
	m_grain = 0;
	m_freq = 0;
	m_mode = 0;
	m_curVolume = 0x8000;
	m_queueCount = 0;
	m_effectType = 0;
	m_effectParams[0] = 0;
	m_effectParams[1] = 0;
	m_effectParams[2] = 0;
	m_alcMode = 0;
	m_fnStart = NULL;
	m_fnStop = NULL;
	m_fnFlush = NULL;
	m_fnPushPcm = NULL;
}

/* 0x811E6E54 */
int MusicCoreAudioOutput::SetCallbacks(AdoptCb adoptCb, FadeDoneCb fadeCb,
				       void *userArg)
{
	m_adoptCb = adoptCb;
	m_adoptArg = userArg;
	m_fadeArg = userArg;
	m_fadeCb = fadeCb;
	return 0;
}

/* 0x811E6E68 */
int MusicCoreAudioOutput::SetProgressCallback(ProgressCb progressCb,
					      void *userArg)
{
	m_progressArg = userArg;
	m_progressCb = progressCb;
	return 0;
}

/* 0x811E6E72 */
int MusicCoreAudioOutput::SetAdoptCheckEnabled(uint8_t enable)
{
	int ret = 0;
	if (enable == 1) {
		int err = sceKernelSetEventFlag(m_mainStatusEvf, 0x10u);
		if (err < 0)
			ret = mapKernelErr(err);
	} else {
		int err = sceKernelClearEventFlag(m_mainStatusEvf, ~0x10u);
		if (err < 0)
			ret = mapKernelErr(err);
	}
	return ret;
}

/* 0x811E6EF8 */
int MusicCoreAudioOutput::SetBgmPriority(int priority, uint8_t triggerAdopt)
{
	m_reqBgmPriority = priority;
	if (triggerAdopt == 1)
		return SetAdoptCheckEnabled(1);
	return 0;
}

/* 0x811E6F14 */
int MusicCoreAudioOutput::SetBgmPriorityExclusive(
	int priority, const MusicCoreExclusiveAudioParam *param,
	uint8_t triggerAdopt)
{
	m_reqBgmPriority = priority;
	if (priority == 0x7FFFFFFF && param != NULL)
		m_exclParam = *param;
	if (triggerAdopt == 1)
		return SetAdoptCheckEnabled(1);
	return 0;
}

/* 0x811E6F5E */
int MusicCoreAudioOutput::Init(const MusicCoreAudioOutConfig *config,
			       int noPcmBuf)
{
	if (m_initialized == 1)
		return 0;
	if (config == NULL)
		return MUSICCORE_ERR_PARAM;

	SceKernelMutexOptParam mutexOpt;
	sce_paf_memset(&mutexOpt, 0, sizeof(mutexOpt));
	mutexOpt.size = sizeof(mutexOpt);
	mutexOpt.ceilingPriority = 0x100000E1;

	SceUID mtx = sceKernelCreateMutex("SceShellMusicCoreAOutTotal",
					  0, 0, &mutexOpt);
	if (mtx < 0)
		return mapKernelErr(mtx);

	m_mutex = mtx;
	m_exitFlag = 0;
	m_writeIdx = 0;
	m_readIdx = 0;
	m_pcmBufIdx = 0;
	m_channels = 0;
	m_grain = 0;
	m_freq = 0;
	m_mode = 0;
	m_curVolume = 0x8000;
	m_queueCount = 0;
	m_effectType = 0;
	m_effectParams[0] = 0;
	m_effectParams[1] = 0;
	m_effectParams[2] = 0;
	m_alcMode = 0;
	m_initialized = 1;

	sceKernelLockMutex(mtx, 1, NULL);
	m_port = -1;
	m_freq = config->freq;
	m_grain = config->grain;
	m_mode = config->mode;
	if ((uint8_t)config->mode == 1)
		m_channels = 2;
	else if ((uint8_t)config->mode == 0)
		m_channels = 1;
	sceKernelUnlockMutex(m_mutex, 1);

	m_fnStart = &StartThunk;
	m_fnStop = &StopThunk;
	m_fnPushPcm = &PushPcmThunk;
	m_fnFlush = &FlushThunk;

	SceUID thid = sceKernelCreateThread("SceShellMusicCoreAudioOutput",
					    &ThreadEntry, 0x100000E1,
					    0x1000u, 0, 0, NULL);
	if (thid < 0)
		return mapKernelErr(thid);
	m_threadId = thid;

	SceUID mainEvf = sceKernelCreateEventFlag(
		"SceShellMusicCoreAOutMainStatus", 0, 0, NULL);
	if (mainEvf < 0)
		return mapKernelErr(mainEvf);
	m_mainStatusEvf = mainEvf;

	int err = sceKernelSetEventFlag(mainEvf, 0x10u);
	if (err != 0)
		return mapKernelErr(err);

	SceUID stopEvf = sceKernelCreateEventFlag(
		"SceShellMusicCoreAOutStopped", 0, 0, NULL);
	if (stopEvf < 0)
		return mapKernelErr(stopEvf);
	m_stoppedEvf = stopEvf;

	m_queue = (MusicCoreAudioOutItem *)musicCoreMalloc(
		sizeof(MusicCoreAudioOutItem) * MUSICCORE_QUEUE_CAP);
	if (m_queue == NULL)
		return MUSICCORE_ERR_NO_MEM;

	if (noPcmBuf == 0) {
		m_pcmBuf[0] = musicCoreMalloc(0x2000u);
		if (m_pcmBuf[0] == NULL)
			return MUSICCORE_ERR_NO_MEM;
		m_pcmBuf[1] = musicCoreMalloc(0x2000u);
		if (m_pcmBuf[1] == NULL)
			return MUSICCORE_ERR_NO_MEM;
		m_pcmBuf[2] = musicCoreMalloc(0x2000u);
		if (m_pcmBuf[2] == NULL)
			return MUSICCORE_ERR_NO_MEM;
	}

	for (int i = 0; i < MUSICCORE_QUEUE_CAP; ++i)
		m_queue[i].active = 0;

	MusicCoreAudioOutput *arg = this;
	int started = sceKernelStartThread(m_threadId, sizeof(arg), &arg);
	if (started < 0)
		return mapKernelErr(started);
	return 0;
}

/* 0x811E7278 */
int MusicCoreAudioOutput::Term()
{
	if (m_initialized != 0) {
		int port = m_port;
		m_initialized = 0;
		if (port != -1) {
			sceKernelLockMutex(m_mutex, 1, NULL);
			m_port = -1;
			sceKernelUnlockMutex(m_mutex, 1);
			sceAudioOutReleasePort(port);
		}
		musicCoreFree(m_queue);
		musicCoreFree(m_pcmBuf[0]);
		musicCoreFree(m_pcmBuf[1]);
		musicCoreFree(m_pcmBuf[2]);
		m_queue = NULL;
		m_pcmBuf[0] = NULL;
		m_pcmBuf[1] = NULL;
		m_pcmBuf[2] = NULL;
		m_fnStart = NULL;
		m_fnStop = NULL;
		m_fnPushPcm = NULL;
		m_fnFlush = NULL;
		m_exitFlag = 1;
		sceKernelSetEventFlag(m_mainStatusEvf, 0xFFFFFFFFu);
		if (sceKernelWaitThreadEnd(m_threadId, NULL, NULL) >= 0)
			sceKernelDeleteThread(m_threadId);
		m_threadId = -1;
		sceKernelDeleteEventFlag(m_mainStatusEvf);
		sceKernelDeleteEventFlag(m_stoppedEvf);
		if (m_mutex != -1) {
			sceKernelDeleteMutex(m_mutex);
			m_mutex = -1;
		}
	}
	return 0;
}

/* 0x811E7402 */
int MusicCoreAudioOutput::OpenPort(unsigned int volume,
				   const unsigned int *effectType,
				   unsigned int alcMode)
{
	if (m_initialized != 1)
		return MUSICCORE_ERR_INTERNAL;
	if (effectType == NULL)
		return MUSICCORE_ERR_PARAM;

	int err = sceKernelLockMutex(m_mutex, 1, NULL);
	if (err < 0)
		return mapKernelErr(err);

	if (m_port != -1) {
		m_reqOpenPort = 0;
		sceKernelUnlockMutex(m_mutex, 1);
		return 0;
	}

	m_targetVolume = (int)volume;
	if (volume != 0) {
		float db = musicCoreLinearToDb((float)volume);
		m_baseDb = db;
		if (db < MUSICCORE_MIN_DB)
			m_baseDb = MUSICCORE_MIN_DB;
	} else {
		m_baseDb = MUSICCORE_MIN_DB;
	}
	m_linearGain = 0.0f;
	m_dbOffset = MUSICCORE_MIN_DB;
	m_curVolume = 0x8000;
	m_alcMode = ((int)alcMode >= 0 && (int)alcMode < 2) ? (int)alcMode : 0;

	int eff = (int)*effectType;
	if (eff < 0 || eff >= 5) {
		eff = 0;
		m_effectParams[0] = 0;
		m_effectParams[1] = 0;
		m_effectParams[2] = 0;
	}
	m_effectType = eff;

	int ret = 0;
	m_reqOpenPort = 1;
	uint8_t pending;
	do {
		sceKernelUnlockMutex(m_mutex, 1);
		sceKernelDelayThread(20000);
		int lockErr = sceKernelLockMutex(m_mutex, 1, NULL);
		pending = m_reqOpenPort;
		if (lockErr < 0) {
			m_reqOpenPort = 0;
			pending = 0;
			ret = mapKernelErr(lockErr);
		}
	} while (pending == 1);

	if (m_port == -1)
		ret = MUSICCORE_ERR_INTERNAL;
	sceKernelUnlockMutex(m_mutex, 1);
	return ret;
}

/* 0x811E7584 */
int MusicCoreAudioOutput::ClosePort()
{
	if (m_initialized != 1)
		return MUSICCORE_ERR_INTERNAL;

	int err = sceKernelLockMutex(m_mutex, 1, NULL);
	if (err < 0)
		return mapKernelErr(err);

	if (m_port == -1) {
		m_reqClosePort = 0;
		sceKernelUnlockMutex(m_mutex, 1);
		return 0;
	}

	m_reqClosePort = 1;
	int ret = 0;
	uint8_t pending;
	do {
		sceKernelUnlockMutex(m_mutex, 1);
		sceKernelDelayThread(20000);
		int lockErr = sceKernelLockMutex(m_mutex, 1, NULL);
		pending = m_reqClosePort;
		if (lockErr < 0) {
			m_reqClosePort = 0;
			pending = 0;
			ret = mapKernelErr(lockErr);
		}
	} while (pending == 1);

	if (m_port != -1)
		ret = MUSICCORE_ERR_INTERNAL;
	sceKernelUnlockMutex(m_mutex, 1);
	return ret;
}

/* 0x811E7670 */
int MusicCoreAudioOutput::StartOutput()
{
	if (m_initialized != 1)
		return MUSICCORE_ERR_INTERNAL;

	int err = sceKernelLockMutex(m_mutex, 1, NULL);
	if (err < 0)
		return mapKernelErr(err);

	m_paused = 0;
	int evfErr = sceKernelSetEventFlag(m_mainStatusEvf, 1u);
	if (evfErr < 0) {
		sceKernelUnlockMutex(m_mutex, 1);
		return mapKernelErr(evfErr);
	}
	sceKernelUnlockMutex(m_mutex, 1);
	return 0;
}

/* 0x811E7718 */
int MusicCoreAudioOutput::StartThunk(MusicCoreAudioOutput *self)
{
	return self->StartOutput();
}

/* 0x811E7720 */
int MusicCoreAudioOutput::StopOutput()
{
	if (m_initialized != 1)
		return MUSICCORE_ERR_INTERNAL;

	m_paused = 1;
	unsigned int outBits = 0;
	int err = sceKernelWaitEventFlag(m_stoppedEvf, 1u, 0, &outBits, NULL);
	if (err < 0)
		return mapKernelErr(err);
	return 0;
}

/* 0x811E77A0 */
int MusicCoreAudioOutput::StopThunk(MusicCoreAudioOutput *self)
{
	return self->StopOutput();
}

/* 0x811E77A8 */
int MusicCoreAudioOutput::PushPcm(int timestamp, int channels, int freq,
				  int byteSize, void *pcmData,
				  void (*releaseCb)(void *))
{
	if (m_initialized != 1)
		return MUSICCORE_ERR_INTERNAL;

	int err = sceKernelLockMutex(m_mutex, 1, NULL);
	if (err < 0)
		return mapKernelErr(err);

	if (m_queueCount >= MUSICCORE_QUEUE_CAP) {
		sceKernelUnlockMutex(m_mutex, 1);
		return MUSICCORE_ERR_QUEUE_FULL;
	}

	if (sceKernelSetEventFlag(m_mainStatusEvf, 2u) < 0)
		sceKernelUnlockMutex(m_mutex, 1);

	int idx = m_writeIdx;
	MusicCoreAudioOutItem *item = &m_queue[idx];
	item->freq = freq;
	item->sampleCount = byteSize / (2 * channels);
	item->timestamp = timestamp;
	item->channels = channels;
	item->pcmData = pcmData;
	item->releaseCb = releaseCb;
	item->active = 1;

	m_writeIdx = (idx + 1) % MUSICCORE_QUEUE_CAP;
	m_queueCount++;
	sceKernelUnlockMutex(m_mutex, 1);
	return 0;
}

/* 0x811E78A8 */
int MusicCoreAudioOutput::PushPcmThunk(MusicCoreAudioOutput *self,
				       int timestamp, int channels, int freq,
				       int byteSize, void *pcmData,
				       void (*releaseCb)(void *))
{
	return self->PushPcm(timestamp, channels, freq, byteSize,
			     pcmData, releaseCb);
}

/* 0x811E78C0 */
int MusicCoreAudioOutput::FlushQueue()
{
	if (m_initialized != 1)
		return MUSICCORE_ERR_INTERNAL;

	int wasPaused = m_paused;
	int ret = StopOutput();
	if (ret == 0) {
		int err = sceKernelClearEventFlag(m_mainStatusEvf, ~2u);
		if (err < 0) {
			ret = mapKernelErr(err);
		} else {
			for (int i = 0; i < MUSICCORE_QUEUE_CAP; ++i) {
				int idx = (m_readIdx + i) % MUSICCORE_QUEUE_CAP;
				if (m_queue[idx].active != 0) {
					m_queue[idx].releaseCb(m_queue[idx].pcmData);
					m_queue[idx].active = 0;
				}
			}
			m_writeIdx = 0;
			m_readIdx = 0;
			m_queueCount = 0;
		}
	}
	if (wasPaused == 0)
		return StartOutput();
	return ret;
}

/* 0x811E797E */
int MusicCoreAudioOutput::FlushThunk(MusicCoreAudioOutput *self)
{
	return self->FlushQueue();
}

/* 0x811E7986 */
int MusicCoreAudioOutput::SetLinearFade(int target, int durationMs,
					uint8_t *outStarted)
{
	if (m_initialized != 1) {
		*outStarted = 0;
		return MUSICCORE_ERR_INTERNAL;
	}
	if (durationMs < 0) {
		*outStarted = 0;
		return MUSICCORE_ERR_PARAM;
	}

	int err = sceKernelLockMutex(m_mutex, 1, NULL);
	if (err < 0) {
		*outStarted = 0;
		return mapKernelErr(err);
	}

	int ret = 0;
	int mode;
	int remain = 0;
	if (target == -1) {
		if (m_linearFadeMode == 0 || m_linearFadeMode == 1 ||
		    m_linearFadeMode == 2) {
			if (m_linearGain >= 1.0f) {
				remain = 0;
			} else {
				remain = (int)((double)durationMs *
					       (1.0 - (double)m_linearGain));
			}
		} else {
			remain = 0;
		}
		m_linearFadeRemainMs = remain;
		mode = 0;
	} else if (target == -2) {
		if (m_linearGain > 0.0f) {
			float g = m_linearGain;
			if (g > 1.0f) {
				g = 1.0f;
				m_linearGain = 1.0f;
			}
			remain = (int)((float)durationMs * g);
		} else {
			remain = 0;
		}
		m_linearFadeRemainMs = remain;
		mode = 1;
	} else {
		ret = MUSICCORE_ERR_PARAM;
		*outStarted = 0;
		sceKernelUnlockMutex(m_mutex, 1);
		return ret;
	}

	m_linearFadeMode = mode;
	*outStarted = (remain > 0) ? 1 : 0;
	sceKernelUnlockMutex(m_mutex, 1);
	return ret;
}

/* 0x811E7AEC */
int MusicCoreAudioOutput::SetDbFade(unsigned int targetVolume, int durationMs,
				    uint8_t *outStarted)
{
	if (m_initialized != 1) {
		*outStarted = 0;
		return MUSICCORE_ERR_INTERNAL;
	}

	int err = sceKernelLockMutex(m_mutex, 1, NULL);
	if (err < 0) {
		*outStarted = 0;
		return mapKernelErr(err);
	}

	int ret = 0;
	if (durationMs < -1)
		durationMs = -1;

	if (targetVolume == 0xFFFFFFFFu) {
		if (durationMs != -1) {
			if (m_dbOffset >= 0.0f)
				m_dbFadeRemainMs = 0;
			else
				m_dbFadeRemainMs = durationMs;
		}
		m_dbFadeMode = 0;
	} else if (targetVolume == 0xFFFFFFFEu) {
		if (durationMs != -1)
			m_dbFadeRemainMs = durationMs;
		m_dbFadeMode = 1;
	} else if ((int)targetVolume >= 0 && (int)targetVolume <= 0x8000) {
		float prevBase = m_baseDb;
		float newBase;
		m_targetVolume = (int)targetVolume;
		if (targetVolume != 0) {
			newBase = musicCoreLinearToDb((float)targetVolume);
			m_baseDb = newBase;
			if (newBase < MUSICCORE_MIN_DB) {
				m_baseDb = MUSICCORE_MIN_DB;
				newBase = MUSICCORE_MIN_DB;
			}
		} else {
			m_baseDb = MUSICCORE_MIN_DB;
			newBase = MUSICCORE_MIN_DB;
		}

		float nextOffset = m_dbOffset + (prevBase - newBase);
		m_dbOffset = nextOffset;
		if (nextOffset > 0.0f)
			m_dbOffset = 0.0f;
		else if (nextOffset < MUSICCORE_MIN_DB)
			m_dbOffset = MUSICCORE_MIN_DB;

		if (durationMs == -1) {
			if (m_dbFadeMode == 3)
				m_dbFadeMode = 2;
		} else {
			m_dbFadeRemainMs = durationMs;
			m_dbFadeMode = 2;
		}
	} else {
		ret = MUSICCORE_ERR_PARAM;
		*outStarted = 0;
		sceKernelUnlockMutex(m_mutex, 1);
		return ret;
	}

	*outStarted = (m_dbFadeRemainMs > 0) ? 1 : 0;
	sceKernelUnlockMutex(m_mutex, 1);
	return ret;
}

/* 0x811E7CC6 */
int MusicCoreAudioOutput::SetEffectType(int effectType)
{
	if (m_initialized != 1)
		return MUSICCORE_ERR_INTERNAL;
	if (effectType < 0 || effectType > 4)
		return MUSICCORE_ERR_PARAM;
	if (m_effectType == effectType)
		return 0;
	if (m_port >= 0) {
		int err = sceAudioOutSetEffectType(effectType);
		if (err < 0)
			return mapAudioErr(err);
	}
	m_effectType = effectType;
	return 0;
}

/* 0x811E7D38 */
int MusicCoreAudioOutput::SetAlcMode(int alcMode)
{
	if (m_initialized != 1)
		return MUSICCORE_ERR_INTERNAL;
	if (alcMode < 0 || alcMode > 1)
		return MUSICCORE_ERR_PARAM;
	if (m_alcMode == alcMode)
		return 0;
	if (m_port >= 0) {
		int err = sceAudioOutSetAlcMode(alcMode);
		if (err < 0)
			return mapAudioErr(err);
	}
	m_alcMode = alcMode;
	return 0;
}

/* 0x811E7DA6 */
int MusicCoreAudioOutput::SetMute(uint8_t mute, uint32_t *outDelayMs)
{
	int ret = 0;
	int err = sceKernelLockMutex(m_mutex, 1, NULL);
	if (err < 0)
		return mapKernelErr(err);

	if (m_port < 0) {
		m_muted = mute;
	} else {
		int v = (mute == 1) ? 0 : m_curVolume;
		int vol[2] = { v, v };
		int volErr = sceAudioOutSetVolume(
			m_port, SCE_AUDIO_VOLUME_FLAG_L_CH | SCE_AUDIO_VOLUME_FLAG_R_CH,
			vol);
		if (volErr != 0)
			ret = mapAudioErr(volErr);
		else
			m_muted = mute;
	}

	uint64_t delayUs = 0;
	if (ret == 0) {
		int grain = m_grain;
		if (grain > 1024)
			grain = 1024;
		delayUs = ((uint64_t)grain * 1000000ULL) / (uint64_t)m_freq;
	}
	sceKernelUnlockMutex(m_mutex, 1);

	if (ret == 0) {
		if (outDelayMs == NULL)
			sceKernelDelayThread((SceUInt)delayUs);
		else
			*outDelayMs = (uint32_t)(delayUs / 1000ULL);
	}
	return ret;
}

/* 0x811E7ED8 */
float MusicCoreAudioOutput::CalcDbFadeStep(float curOffsetDb, float targetDb,
					   float stepMs, int remainMs)
{
	float curAbsDb = m_baseDb + curOffsetDb;
	int64_t targetMdb = (int64_t)(targetDb * 1000.0f);
	int64_t curMdb = (int64_t)(curAbsDb * 1000.0f);

	if (targetMdb > 0)
		targetMdb = 0;
	else if (targetMdb < -96400)
		targetMdb = -96400;

	if (curMdb > 0)
		curMdb = 0;
	else if (curMdb < -96400)
		curMdb = -96400;

	if (remainMs <= 0 || stepMs >= (float)remainMs)
		return targetDb - curAbsDb;

	float diffF = (float)(targetMdb - curMdb);
	int64_t deltaMdb = (int64_t)((double)((diffF * stepMs) / (float)remainMs) + 0.5);
	int64_t nextMdb = curMdb + deltaMdb;
	if (deltaMdb >= 0) {
		if (nextMdb >= targetMdb)
			return targetDb - curAbsDb;
	} else {
		if (nextMdb <= targetMdb)
			return targetDb - curAbsDb;
	}
	return (float)deltaMdb / 1000.0f;
}

/* 0x811E8166 */
float MusicCoreAudioOutput::CalcLinearFadeStep(float curGain, float targetGain,
					       float stepMs, int remainMs)
{
	int targetM = (int)(targetGain * 1000.0f);
	int curM = (int)(curGain * 1000.0f);

	if (targetM > 1000)
		targetM = 1000;
	else if (targetM < 0)
		targetM = 0;

	if (curM > 1000)
		curM = 1000;
	else if (curM < 0)
		curM = 0;

	if (remainMs <= 0 || stepMs >= (float)remainMs)
		return targetGain - curGain;

	float deltaF = ((float)(targetM - curM) * stepMs) / (float)remainMs;
	int deltaM = roundFloatToInt(deltaF);
	int nextM = curM + deltaM;
	if (deltaM >= 0) {
		if (nextM >= targetM)
			return targetGain - curGain;
	} else {
		if (nextM <= targetM)
			return targetGain - curGain;
	}
	return (float)deltaM / 1000.0f;
}

/* 0x811E8222 */
void MusicCoreAudioOutput::ApplyFadeOutRamp()
{
	int chCount = m_channels;
	int grain = m_grain;
	int samples[4];
	int frameStride = 2 * (chCount & 0x7F);
	int byteOff = 0;

	for (int s = 0; s < grain; ++s) {
		int8_t *buf = (int8_t *)m_pcmBuf[m_pcmBufIdx];
		for (int c = 0; c < chCount; ++c) {
			int off = byteOff + c * 2;
			samples[c] = (int)((uint8_t)buf[off]) |
				     ((int)buf[off + 1] << 8);
		}

		if (s < grain / 2) {
			int scale = grain - 2 * s;
			for (int c = 0; c < chCount; ++c) {
				int val = (samples[c] * scale) / grain;
				samples[c] = val;
				int8_t *dst = (int8_t *)m_pcmBuf[m_pcmBufIdx];
				int off = byteOff + c * 2;
				dst[off] = (int8_t)val;
				dst[off + 1] = (int8_t)(val >> 8);
				chCount = m_channels;
				grain = m_grain;
			}
		} else {
			for (int c = 0; c < chCount; ++c) {
				samples[c] = (samples[c] * s) / grain;
				int8_t *dst = (int8_t *)m_pcmBuf[m_pcmBufIdx];
				int off = byteOff + c * 2;
				dst[off] = 0;
				dst[off + 1] = 0;
				chCount = m_channels;
				grain = m_grain;
			}
		}
		byteOff += frameStride;
	}
}

/* 0x811E83D0 */
int MusicCoreAudioOutput::FillPcmBuffer()
{
	int channels = m_channels;
	int copied = 0;
	int ret = 0;
	int readIdx = m_readIdx % MUSICCORE_QUEUE_CAP;
	int frameBytes = 2 * (channels & 0x7F);

	for (int i = 0; i < MUSICCORE_QUEUE_CAP; ++i) {
		MusicCoreAudioOutItem *item = &m_queue[readIdx];
		int grain = m_grain;
		uint8_t *dst = (uint8_t *)m_pcmBuf[m_pcmBufIdx] +
			       copied * frameBytes;
		if (item->active == 0 || m_freq != item->freq ||
		    channels != item->channels) {
			sce_paf_memset(dst, 0, (grain - copied) * frameBytes);
			ret = (item->active == 0) ? MUSICCORE_ERR_EMPTY
						  : MUSICCORE_ERR_INTERNAL;
			break;
		}
		if (copied + item->sampleCount > grain) {
			int need = grain - copied;
			sce_paf_memcpy(dst, item->pcmData, need * frameBytes);
			sce_paf_memmove(item->pcmData,
					(uint8_t *)item->pcmData + need * frameBytes,
					(item->sampleCount - need) * frameBytes);
			item->sampleCount -= need;
			break;
		}
		sce_paf_memcpy(dst, item->pcmData, item->sampleCount * frameBytes);
		copied += item->sampleCount;
		item->sampleCount = 0;
		item->active = 0;
		m_queueCount--;
		item->releaseCb(item->pcmData);
		channels = m_channels;
		readIdx = (m_readIdx + i + 1) % MUSICCORE_QUEUE_CAP;
	}

	m_readIdx = readIdx;
	return ret;
}

/* 0x811E84F8 */
int MusicCoreAudioOutput::PrepareNextPcmBuffer()
{
	int fadeOut = 0;
	unsigned int clearBits = 0;
	int ret = FillPcmBuffer();
	int paused = m_paused;

	if (ret != 0) {
		fadeOut = 1;
		if (ret == MUSICCORE_ERR_EMPTY)
			clearBits = 2u;
	} else {
		int totalSamples = 0;
		int idx = m_readIdx;
		for (int i = 0; i < MUSICCORE_QUEUE_CAP; ++i) {
			MusicCoreAudioOutItem *item =
				&m_queue[idx % MUSICCORE_QUEUE_CAP];
			if (item->active == 0 || m_freq != item->freq ||
			    m_channels != item->channels)
				break;
			totalSamples += item->sampleCount;
			idx++;
		}
		if (totalSamples == 0)
			fadeOut = 1;
	}

	if (paused == 1) {
		clearBits |= 1u;
		ApplyFadeOutRamp();
	} else if (fadeOut == 1) {
		ApplyFadeOutRamp();
	}

	if (clearBits != 0)
		sceKernelClearEventFlag(m_mainStatusEvf, ~clearBits);
	return ret;
}

/* 0x811E85B0 */
int MusicCoreAudioOutput::UpdateAudioConfig(int *outTimestamp)
{
	MusicCoreAudioOutItem *item = &m_queue[m_readIdx];
	if (item->active == 0)
		return 0;

	int channels = m_channels;
	int grain = m_grain;
	int freq = m_freq;
	int mode = m_mode;
	int itemFreq = item->freq;
	int itemCh = item->channels;
	int needSet = 0;
	int modeLow = (channels != 1) ? 1 : 0;

	if (freq != itemFreq) {
		freq = itemFreq;
		grain = 0x800;
		uint64_t durationUs = 0x7A120000ULL / (uint64_t)itemFreq;
		if (durationUs > 60000ULL) {
			uint64_t samples = ((uint64_t)itemFreq * 60000ULL) / 1000000ULL;
			grain = ((int)samples / 64) * 64;
			if (grain > 0x400)
				grain = (grain / 1024) * 1024;
		} else {
			grain = (grain / 1024) * 1024;
		}
		needSet = 1;
	}

	if (channels != itemCh) {
		channels = itemCh;
		if (itemCh == 1) {
			modeLow = 0;
			channels = 1;
		} else if (itemCh == 2) {
			channels = 2;
			modeLow = 1;
		}
		mode = (mode & ~0xFF) | modeLow;
		needSet = 1;
	}

	if (needSet == 1) {
		int err = sceAudioOutSetConfig(m_port, grain, freq, mode);
		if (err < 0)
			return mapAudioErr(err);
		m_channels = channels;
		m_grain = grain;
		m_freq = freq;
		m_mode = mode;
		item = &m_queue[m_readIdx];
	}

	*outTimestamp = item->timestamp;
	return 0;
}

/* 0x811E872A */
int MusicCoreAudioOutput::UpdateBgmAdopt()
{
	int ret = 0;
	int reqPrio = m_reqBgmPriority;
	int curPrio = m_curBgmPriority;

	if (reqPrio != m_prevBgmPriority) {
		if (reqPrio == -1) {
			int relErr = (curPrio == 0x7FFFFFFF)
					     ? sceShellReleaseSoundOutExclusive()
					     : sceAppMgrReleaseBgmPort();
			if (relErr != 0)
				return MUSICCORE_ERR_INTERNAL;
		} else {
			if (curPrio == 0x7FFFFFFF) {
				if (sceShellReleaseSoundOutExclusive() != 0)
					return MUSICCORE_ERR_INTERNAL;
			}
			int acqErr;
			if (reqPrio == 0x7FFFFFFF) {
				acqErr = sceShellAcquireSoundOutExclusive(
					m_exclParam.mode, 0,
					m_exclParam.flags,
					m_exclParam.extraParam,
					m_exclParam.auxParam);
			} else {
				acqErr = sceAppMgrAcquireBgmPortWithPriority(reqPrio);
			}
			if (acqErr != 0)
				return MUSICCORE_ERR_INTERNAL;
		}
	}

	if (reqPrio == -1) {
		m_curBgmPriority = -1;
	} else if (reqPrio == 0x7FFFFFFF) {
		m_curBgmPriority = 0x7FFFFFFF;
	} else {
		int adopt = sceAudioOutGetAdopt(SCE_AUDIO_OUT_PORT_TYPE_BGM);
		if (adopt == 0) {
			m_curBgmPriority = -1;
		} else if (adopt > 0) {
			m_curBgmPriority = -1;
			struct {
				int status;
				int ownerId;
				int bgmPriority;
				int reserved[5];
			} bgmState;
			if (sceAppMgrGetCurrentBgmState2(&bgmState) == 0 &&
			    bgmState.bgmPriority <= reqPrio)
				m_curBgmPriority = reqPrio;
		} else {
			return mapAudioErr(adopt);
		}
	}

	if (m_adoptCb != NULL) {
		if (reqPrio != m_prevBgmPriority) {
			m_adoptCb(m_adoptArg, reqPrio,
				  (m_curBgmPriority != -1) ? 1 : 0);
		} else if (curPrio != m_curBgmPriority) {
			if (m_curBgmPriority == -1)
				m_adoptCb(m_adoptArg, curPrio, 0);
			else
				m_adoptCb(m_adoptArg, m_curBgmPriority, 1);
		}
	}

	m_prevBgmPriority = reqPrio;
	return ret;
}

/* 0x811E89A2 */
int MusicCoreAudioOutput::ThreadMain()
{
	int pendingTimestamp = 0;
	while (m_initialized != 0) {
		unsigned int outBits = 0;
		if (sceKernelWaitEventFlag(m_mainStatusEvf, 0x11u, 1u,
					   &outBits, NULL) < 0)
			continue;
		if (m_exitFlag == 1)
			return 0;

		if ((outBits & 0x10u) != 0 && m_muted == 0)
			UpdateBgmAdopt();

		int lockErr = sceKernelLockMutex(m_mutex, 1, NULL);
		if (lockErr < 0) {
			m_reqOpenPort = 0;
			m_reqClosePort = 0;
			return mapKernelErr(lockErr);
		}

		if (m_reqOpenPort == 1) {
			int port = sceAudioOutOpenPort(
				SCE_AUDIO_OUT_PORT_TYPE_BGM, m_grain,
				m_freq, m_mode);
			while (port == SCE_AUDIO_ERR_BUSY) {
				sceKernelDelayThread(20000);
				port = sceAudioOutOpenPort(
					SCE_AUDIO_OUT_PORT_TYPE_BGM, m_grain,
					m_freq, m_mode);
			}
			if (port >= 0) {
				int volVal = 0;
				float curDb = ((m_baseDb + m_dbOffset) - MUSICCORE_MIN_DB) *
						      m_linearGain +
					      MUSICCORE_MIN_DB;
				if (curDb >= MUSICCORE_MIN_DB) {
					float lin = musicCoreDbToLinear(curDb);
					volVal = roundFloatToInt(lin);
				}
				int setVol = (m_muted == 1) ? 0 : volVal;
				int vol[2] = { setVol, setVol };
				int vErr = sceAudioOutSetVolume(
					port,
					SCE_AUDIO_VOLUME_FLAG_L_CH |
						SCE_AUDIO_VOLUME_FLAG_R_CH,
					vol);
				if (m_muted == 1 || vErr == 0)
					m_curVolume = volVal;
				if (m_effectType >= 0 && m_effectType < 5)
					sceAudioOutSetEffectType(m_effectType);
				else
					m_effectType = 0;
				if (m_alcMode >= 0 && m_alcMode < 2)
					sceAudioOutSetAlcMode(m_alcMode);
				else
					m_alcMode = 0;
				m_port = port;
			}
		}
		m_reqOpenPort = 0;

		if (m_reqClosePort == 1) {
			sceAudioOutSetEffectType(0);
			sceAudioOutSetAlcMode(SCE_AUDIO_ALC_OFF);
			m_effectType = 0;
			m_effectParams[0] = 0;
			m_effectParams[1] = 0;
			m_effectParams[2] = 0;
			m_alcMode = 0;
			if (m_port != -1) {
				m_curVolume = 0x8000;
				sceAudioOutOutput(m_port, NULL);
				int port = m_port;
				while (sceAudioOutReleasePort(port) == SCE_AUDIO_ERR_BUSY)
					sceKernelDelayThread(20000);
			}
			m_curVolume = 0;
			m_linearFadeRemainMs = 0;
			m_linearFadeMode = 3;
			m_linearGain = 1.0f;
			m_dbFadeRemainMs = 0;
			m_dbFadeMode = 3;
			m_dbOffset = 0.0f;
			m_port = -1;
		}
		m_reqClosePort = 0;

		float stepMs = 50.0f;
		int bufRet;
		if (m_port == -1 || (outBits & 1u) == 0 || (outBits & 2u) == 0) {
			bufRet = MUSICCORE_ERR_INTERNAL;
			sceKernelSetEventFlag(m_stoppedEvf, 1u);
		} else {
			sceKernelClearEventFlag(m_stoppedEvf, ~1u);
			if (m_pcmBufIdx == 0)
				m_pcmBufIdx = 1;
			else
				m_pcmBufIdx = 0;
			bufRet = UpdateAudioConfig(&pendingTimestamp);
			if (bufRet == 0)
				bufRet = PrepareNextPcmBuffer();
		}

		if (bufRet == 0 && m_grain != 0)
			stepMs = ((float)m_grain * 1000.0f) / (float)m_freq;

		int prevLinearMode = m_linearFadeMode;
		float linearDelta = 0.0f;
		int fadeActive = 0;
		if (prevLinearMode == 0) {
			linearDelta = CalcLinearFadeStep(
				m_linearGain, 1.0f, stepMs, m_linearFadeRemainMs);
			fadeActive = 1;
		} else if (prevLinearMode == 1) {
			linearDelta = CalcLinearFadeStep(
				m_linearGain, 0.0f, stepMs, m_linearFadeRemainMs);
			fadeActive = 1;
		}

		int prevDbMode = m_dbFadeMode;
		float dbDelta = 0.0f;
		if (prevDbMode == 0) {
			dbDelta = CalcDbFadeStep(m_dbOffset, m_baseDb, stepMs,
						 m_dbFadeRemainMs);
			fadeActive = 1;
		} else if (prevDbMode == 1) {
			dbDelta = CalcDbFadeStep(m_dbOffset, MUSICCORE_MIN_DB,
						 stepMs, m_dbFadeRemainMs);
			fadeActive = 1;
		} else if (prevDbMode == 2) {
			dbDelta = CalcDbFadeStep(m_dbOffset, m_baseDb, stepMs,
						 m_dbFadeRemainMs);
			fadeActive = 1;
		}

		int deferredVol = 0;
		int notifyFadeDone = 0;
		if (fadeActive == 1) {
			m_dbOffset += dbDelta;
			m_linearGain += linearDelta;
			float curDb = ((m_baseDb + m_dbOffset) - MUSICCORE_MIN_DB) *
					      m_linearGain +
				      MUSICCORE_MIN_DB;
			int volVal = 0;
			if (curDb > MUSICCORE_MIN_DB) {
				float lin = musicCoreDbToLinear(curDb);
				volVal = roundFloatToInt(lin);
			}
			if (m_muted != 0 || m_port == -1) {
				m_curVolume = volVal;
			} else if (volVal != m_curVolume) {
				if (prevDbMode == 1) {
					deferredVol = volVal;
				} else {
					int vol[2] = { volVal, volVal };
					if (sceAudioOutSetVolume(
						    m_port,
						    SCE_AUDIO_VOLUME_FLAG_L_CH |
							    SCE_AUDIO_VOLUME_FLAG_R_CH,
						    vol) == 0)
						m_curVolume = volVal;
				}
			}

			int curLinearMode = m_linearFadeMode;
			int curDbMode = m_dbFadeMode;
			if (curLinearMode != 3) {
				int done = 0;
				if (curLinearMode == 0) {
					if (m_linearGain >= 1.0f ||
					    volVal == m_targetVolume ||
					    (m_baseDb < MUSICCORE_MIN_DB && volVal == 0)) {
						m_linearGain = 1.0f;
						done = 1;
					}
				} else if (curLinearMode == 1) {
					if (m_linearGain <= 0.0f || volVal == 0) {
						m_linearGain = 0.0f;
						done = 1;
					}
				}
				float rem = (float)m_linearFadeRemainMs;
				if (rem > stepMs)
					m_linearFadeRemainMs = roundFloatToInt(rem - stepMs);
				else
					m_linearFadeRemainMs = 0;
				if (done == 1) {
					curLinearMode = 3;
					m_linearFadeMode = 3;
				}
			}

			if (curDbMode != 3) {
				int done = 0;
				if (curDbMode == 0) {
					if (m_dbOffset >= 0.0f ||
					    volVal == m_targetVolume ||
					    (m_baseDb < MUSICCORE_MIN_DB && volVal == 0)) {
						m_dbOffset = 0.0f;
						done = 1;
					}
				} else if (curDbMode == 1) {
					if (m_dbOffset <= MUSICCORE_MIN_DB || volVal == 0) {
						m_dbOffset = MUSICCORE_MIN_DB - m_baseDb;
						done = 1;
					}
				} else if (curDbMode == 2) {
					float absDb = m_baseDb + m_dbOffset;
					int absVol = 0;
					if (absDb >= MUSICCORE_MIN_DB) {
						float lin = musicCoreDbToLinear(absDb);
						absVol = roundFloatToInt(lin);
					}
					if (absVol > 0x8000)
						absVol = 0x8000;
					if (absVol == m_targetVolume) {
						m_dbOffset = 0.0f;
						done = 1;
					}
				}
				float rem = (float)m_dbFadeRemainMs;
				if (rem > stepMs)
					m_dbFadeRemainMs = roundFloatToInt(rem - stepMs);
				else
					m_dbFadeRemainMs = 0;
				if (done == 1) {
					curDbMode = 3;
					m_dbFadeMode = 3;
				}
			}

			if (prevLinearMode != curLinearMode || prevDbMode != curDbMode)
				notifyFadeDone = 1;
		}

		sceKernelUnlockMutex(m_mutex, 1);

		if (notifyFadeDone == 1 && m_fadeCb != NULL && m_fadeArg != NULL)
			m_fadeCb(m_fadeArg, prevLinearMode, prevDbMode);

		if (bufRet != 0) {
			sceKernelDelayThread(50000);
		} else {
			if (pendingTimestamp >= 0) {
				if (m_progressCb != NULL)
					m_progressCb(m_progressArg, pendingTimestamp);
				m_lastTimestamp = pendingTimestamp;
				pendingTimestamp = -1;
			}
			if (sceAudioOutOutput(m_port, m_pcmBuf[m_pcmBufIdx]) >= 0 &&
			    prevLinearMode == 1) {
				if (m_muted != 0 || m_port == -1) {
					m_curVolume = deferredVol;
				} else if (deferredVol != m_curVolume) {
					int vol[2] = { deferredVol, deferredVol };
					if (sceAudioOutSetVolume(
						    m_port,
						    SCE_AUDIO_VOLUME_FLAG_L_CH |
							    SCE_AUDIO_VOLUME_FLAG_R_CH,
						    vol) == 0)
						m_curVolume = deferredVol;
				}
			}
		}
	}
	return 0;
}

/* 0x811E91B0 */
int MusicCoreAudioOutput::ThreadEntry(SceSize args, void *argp)
{
	(void)args;
	if (argp != NULL) {
		MusicCoreAudioOutput *self = *(MusicCoreAudioOutput **)argp;
		self->ThreadMain();
	}
	SceThreadmgrCoredumpTime_sceKernelExitThread(0);
	return 0;
}
