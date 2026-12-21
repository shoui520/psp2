/*
 * musiccore_audio_output.h: MusicCore audio output thread and mixer/fader
 * (3.650.011-CEX: 0x811E6D64..0x811E91C3).
 */
#ifndef MUSICCORE_AUDIO_OUTPUT_H
#define MUSICCORE_AUDIO_OUTPUT_H

#include <stdint.h>
#include <scetypes.h>

struct MusicCoreAudioOutConfig {
	int grain;
	int freq;
	int mode;
};

struct MusicCoreAudioOutItem {
	int freq;			/* +0x00 */
	int sampleCount;		/* +0x04 */
	int timestamp;			/* +0x08 */
	int channels;			/* +0x0C */
	void *pcmData;			/* +0x10 */
	void (*releaseCb)(void *);	/* +0x14 */
	int active;			/* +0x18 */
};

struct MusicCoreExclusiveAudioParam {
	int mode;			/* +0x00 (default 5) */
	int reserved;			/* +0x04 */
	int flags;			/* +0x08 */
	int unusedWord;			/* +0x0C */
	int extraParam;			/* +0x10 */
	int auxParam;			/* +0x14 */
};

class MusicCoreAudioOutput {
public:
	typedef int (*StartFn)(MusicCoreAudioOutput *);
	typedef int (*StopFn)(MusicCoreAudioOutput *);
	typedef int (*PushPcmFn)(MusicCoreAudioOutput *, int, int, int, int,
				 void *, void (*)(void *));
	typedef int (*FlushFn)(MusicCoreAudioOutput *);
	typedef void (*ProgressCb)(void *, int);
	typedef void (*AdoptCb)(void *, int, int);
	typedef void (*FadeDoneCb)(void *, int, int);

	MusicCoreAudioOutput();
	~MusicCoreAudioOutput();

	int SetCallbacks(AdoptCb adoptCb, FadeDoneCb fadeCb, void *userArg);
	int SetProgressCallback(ProgressCb progressCb, void *userArg);
	__attribute__((noinline)) int SetAdoptCheckEnabled(uint8_t enable);
	int SetBgmPriority(int priority, uint8_t triggerAdopt);
	int SetBgmPriorityExclusive(int priority,
				    const MusicCoreExclusiveAudioParam *param,
				    uint8_t triggerAdopt);
	int Init(const MusicCoreAudioOutConfig *config, int noPcmBuf);
	int Term();

	int OpenPort(unsigned int volume, const unsigned int *effectType,
		     unsigned int alcMode);
	int ClosePort();

	__attribute__((noinline)) int StartOutput();
	__attribute__((noinline)) int StopOutput();
	__attribute__((noinline)) int PushPcm(int timestamp, int channels,
					      int freq, int byteSize,
					      void *pcmData,
					      void (*releaseCb)(void *));
	__attribute__((noinline)) int FlushQueue();

	int SetLinearFade(int target, int durationMs, uint8_t *outStarted);
	int SetDbFade(unsigned int targetVolume, int durationMs,
		      uint8_t *outStarted);
	int SetEffectType(int effectType);
	int SetAlcMode(int alcMode);
	int SetMute(uint8_t mute, uint32_t *outDelayMs);

	float CalcDbFadeStep(float curOffsetDb, float targetDb, float stepMs,
			     int remainMs);
	float CalcLinearFadeStep(float curGain, float targetGain, float stepMs,
				 int remainMs);
	void ApplyFadeOutRamp();
	int FillPcmBuffer();
	int PrepareNextPcmBuffer();
	int UpdateAudioConfig(int *outTimestamp);
	int UpdateBgmAdopt();
	int ThreadMain();

	static int StartThunk(MusicCoreAudioOutput *self);
	static int StopThunk(MusicCoreAudioOutput *self);
	static int PushPcmThunk(MusicCoreAudioOutput *self, int timestamp,
				int channels, int freq, int byteSize,
				void *pcmData, void (*releaseCb)(void *));
	static int FlushThunk(MusicCoreAudioOutput *self);
	static int ThreadEntry(SceSize args, void *argp);

	StartFn m_fnStart;				/* +0x00 */
	StopFn m_fnStop;				/* +0x04 */
	PushPcmFn m_fnPushPcm;				/* +0x08 */
	FlushFn m_fnFlush;				/* +0x0C */
	SceUID m_threadId;				/* +0x10 */
	uint8_t m_exitFlag;				/* +0x14 */
	uint8_t m_exitAlign[3];				/* +0x15 */
	SceUID m_mainStatusEvf;				/* +0x18 */
	SceUID m_mutex;					/* +0x1C */
	int m_paused;					/* +0x20 */
	uint8_t m_reqOpenPort;				/* +0x24 */
	uint8_t m_reqClosePort;				/* +0x25 */
	uint8_t m_reqAlign[2];				/* +0x26 */
	SceUID m_stoppedEvf;				/* +0x28 */
	uint8_t m_initialized;				/* +0x2C */
	uint8_t m_initAlign[3];				/* +0x2D */
	int m_channels;					/* +0x30 */
	int m_grain;					/* +0x34 */
	int m_freq;					/* +0x38 */
	int m_mode;					/* +0x3C */
	int m_curVolume;				/* +0x40 */
	int m_queueCount;				/* +0x44 */
	int m_effectType;				/* +0x48 */
	int m_effectParams[3];				/* +0x4C..+0x54 */
	int m_alcMode;					/* +0x58 */
	int m_port;					/* +0x5C */
	void *m_pcmBuf[3];				/* +0x60..+0x68 */
	int m_pcmBufIdx;				/* +0x6C */
	MusicCoreAudioOutItem *m_queue;			/* +0x70 */
	int m_writeIdx;					/* +0x74 */
	int m_readIdx;					/* +0x78 */
	ProgressCb m_progressCb;			/* +0x7C */
	void *m_progressArg;				/* +0x80 */
	int m_lastTimestamp;				/* +0x84 */
	AdoptCb m_adoptCb;				/* +0x88 */
	void *m_adoptArg;				/* +0x8C */
	int m_curBgmPriority;				/* +0x90 */
	int m_reqBgmPriority;				/* +0x94 */
	int m_prevBgmPriority;				/* +0x98 */
	FadeDoneCb m_fadeCb;				/* +0x9C */
	void *m_fadeArg;				/* +0xA0 */
	int m_targetVolume;				/* +0xA4 */
	float m_baseDb;					/* +0xA8 */
	int m_linearFadeRemainMs;			/* +0xAC */
	int m_linearFadeMode;				/* +0xB0 */
	float m_linearGain;				/* +0xB4 */
	int m_dbFadeRemainMs;				/* +0xB8 */
	int m_dbFadeMode;				/* +0xBC */
	float m_dbOffset;				/* +0xC0 */
	uint8_t m_muted;				/* +0xC4 */
	uint8_t m_mutedAlign[3];			/* +0xC5 */
	MusicCoreExclusiveAudioParam m_exclParam;	/* +0xC8..+0xDF */
};

#endif /* MUSICCORE_AUDIO_OUTPUT_H */
