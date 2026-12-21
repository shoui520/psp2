/*
 * musiccore_audio_decoders.h: SceAudiocodec control block and MP3/AAC/AT9
 * decoder threads (3.650.011-CEX: 0x81207E74..0x81208C33).
 */
#ifndef MUSICCORE_AUDIO_DECODERS_H
#define MUSICCORE_AUDIO_DECODERS_H

#include <stdint.h>
#include "musiccore_pipeline.h"

extern "C" {
int SceAudiocodec_E2AF3A54(void *ctrl, int codecType);
int SceAudiocodec_1F9A3722(void *ctrl, int codecType);
int SceAudiocodec_E827E04F(void *ctrl, int codecType);
}

int musicCoreIsAudioCodecLoaded();
int musicCoreMapAt9Error(uint32_t err);
int musicCoreMapMp3Error(uint32_t err);
int musicCoreMapMp4Error(uint32_t err);

struct MusicCoreAudiocodecCtrl {
	int32_t error;			/* +0x00 */
	void *workBuf;			/* +0x04 */
	uint32_t workSize;		/* +0x08 */
	uint32_t workAttr;		/* +0x0C */
	void *inBuf;			/* +0x10 */
	int32_t readSize;		/* +0x14 */
	void *outBuf;			/* +0x18 */
	int32_t outSize;		/* +0x1C */
	uint8_t codecInfo[0x40];	/* +0x20..+0x5F (total 0x60) */
};

/* vtable 0x815347B8 + -4 (0x815347FC) + -8 (0x81534814), size 0xA8 */
class MusicCoreMp3DecoderThread : public MusicCoreDecoderThreadBase {
public:
	MusicCoreMp3DecoderThread(const char *name);
	virtual ~MusicCoreMp3DecoderThread();
	virtual int OnPipeOutputReady(int arg);
	virtual int OnPipeOutputWait();
	virtual int OnPipeOutputEvent(int arg);
	virtual int OnStart();
	virtual int OnStop();
	virtual int OnProcess(MusicCorePipeChunk *inChunk, MusicCorePipeChunk *outChunk);
	virtual int SetConfig(const void *data, uint32_t size);
	virtual bool IsValid();

private:
	MusicCoreAudiocodecCtrl *m_codecCtrl;	/* +0x38 */
	uint8_t m_codecCtrlBuf[0x64];		/* +0x3C..+0x9F */
	void *m_workBuf;			/* +0xA0 */
	uint8_t m_initialized;			/* +0xA4 (total 0xA8) */
};

/* vtable 0x81534830 + -4 (0x81534874) + -8 (0x8153488C), size 0xD0 */
class MusicCoreMp4DecoderThread : public MusicCoreDecoderThreadBase {
public:
	MusicCoreMp4DecoderThread(const char *name);
	virtual ~MusicCoreMp4DecoderThread();
	virtual int OnPipeOutputReady(int arg);
	virtual int OnPipeOutputWait();
	virtual int OnPipeOutputEvent(int arg);
	virtual int OnStart();
	virtual int OnStop();
	virtual int OnProcess(MusicCorePipeChunk *inChunk, MusicCorePipeChunk *outChunk);
	virtual int SetConfig(const void *data, uint32_t size);
	virtual bool IsValid();

private:
	MusicCoreAudiocodecCtrl *m_codecCtrl;	/* +0x38 */
	uint8_t m_codecCtrlBuf[0x64];		/* +0x3C..+0x9F */
	void *m_workBuf;			/* +0xA0 */
	uint8_t m_initialized;			/* +0xA4 */
	uint32_t m_cfgSampleRate;		/* +0xA8 */
	uint32_t m_cfgCoreRate;			/* +0xAC */
	uint32_t m_cfgErr;			/* +0xB0 */
	uint8_t m_cfgSbr;			/* +0xB4 */
	uint32_t m_curSampleRate;		/* +0xB8 */
	uint32_t m_curCoreRate;			/* +0xBC */
	uint32_t m_curErr;			/* +0xC0 */
	uint8_t m_curSbr;			/* +0xC4 */
	int m_lastFlags;			/* +0xC8 */
	uint8_t m_errCount;			/* +0xCC (total 0xD0) */
};

/* vtable 0x815348A8 + -4 (0x815348EC) + -8 (0x81534904), size 0x4AC */
class MusicCoreAt9DecoderThread : public MusicCoreDecoderThreadBase {
public:
	MusicCoreAt9DecoderThread(const char *name);
	virtual ~MusicCoreAt9DecoderThread();
	virtual int OnPipeOutputReady(int arg);
	virtual int OnPipeOutputWait();
	virtual int OnPipeOutputEvent(int arg);
	virtual int OnStart();
	virtual int OnStop();
	virtual int OnProcess(MusicCorePipeChunk *inChunk, MusicCorePipeChunk *outChunk);
	virtual int SetConfig(const void *data, uint32_t size);
	virtual bool IsValid();

private:
	MusicCoreAudiocodecCtrl *m_codecCtrl;	/* +0x38 */
	uint8_t m_codecCtrlBuf[0x64];		/* +0x3C..+0x9F */
	void *m_workBuf;			/* +0xA0 */
	uint32_t m_configErr;			/* +0xA4 */
	uint8_t m_configData[4];		/* +0xA8 */
	int16_t m_pcmBuf[2][256];		/* +0xAC..+0x4AB (total 0x4AC) */
};

#endif /* MUSICCORE_AUDIO_DECODERS_H */
