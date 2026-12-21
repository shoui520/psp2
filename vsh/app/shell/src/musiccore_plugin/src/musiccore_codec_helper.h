/*
 * musiccore_codec_helper.h: MusicCore codec/parser helper & factory dispatch
 * (3.650.011-CEX: 0x811E91C4..0x811E9AEF, vtable 0x8153326C).
 */
#ifndef MUSICCORE_CODEC_HELPER_H
#define MUSICCORE_CODEC_HELPER_H

#include <stdint.h>
#include "musiccore_sema.h"
#include "musiccore_evflag.h"

struct MusicCoreParserTrackInfo;
class MusicCorePlaylistBase;

class MusicCoreParserBase {
public:
	MusicCoreParserBase(const char *path, uint32_t fourcc);
	virtual ~MusicCoreParserBase();
	virtual int ParseHeader(MusicCoreParserTrackInfo *outInfo, int extraParam) = 0;

	uint32_t m_fourcc;		/* +0x04 */
	uint8_t m_bound;		/* +0x08 */
	char m_path[2049];		/* +0x09..+0x809 */
	uint8_t m_pathPad[2];		/* +0x80A..+0x80B (total 0x80C) */
};

class MusicCoreCodecListenerBase;

struct MusicCoreDecoderBase {
	void *vtable;				/* +0x00 */
	void *m_stream;				/* +0x04 */
	void *m_parserCache;			/* +0x08 */
	void *m_codecObj;			/* +0x0C */
	void *m_ringBuf;			/* +0x10 */
	void *m_extraObj;			/* +0x14 */
	void *m_unused;				/* +0x18 */
	MusicCoreCodecListenerBase *m_listener;	/* +0x1C */
	uint8_t m_pad[8];			/* +0x20..+0x27 */
	MusicCoreSema m_sema;			/* +0x28..+0x2F */
	MusicCoreEventFlag m_evf;		/* +0x30..+0x37 */
	int m_state;				/* +0x38 */
	int m_cmd;				/* +0x3C */
	MusicCoreParserBase *m_cmdParser;	/* +0x40 */
	uint32_t m_cmdStartMs;			/* +0x44 */
	uint32_t m_cmdEndMs;			/* +0x48 */
	int m_cmdSpeed;				/* +0x4C */
	int m_cmdSeekSpeed;			/* +0x50 */
	int m_cmdPauseParam;			/* +0x54 */

	__attribute__((noinline)) void SetListener(MusicCoreCodecListenerBase *listener);
	__attribute__((noinline)) int PostStart(MusicCoreParserBase *parser,
						uint32_t startMs, uint32_t endMs, int speed);
	__attribute__((noinline)) int PostStop();
	__attribute__((noinline)) int PostSeek(int speed);
	__attribute__((noinline)) int PostPause(int param);
	__attribute__((noinline)) int PostGetPos();
};

class MusicCoreParserThreadBase {
public:
	virtual ~MusicCoreParserThreadBase() {}
	virtual int StartStream() = 0;
	virtual int StopStream() = 0;
	virtual int CheckCachedSource() = 0;
	virtual int ProcessLoop() = 0;
	virtual int OpenParser() = 0;
	virtual int CloseParser() = 0;
	virtual int ParseFrames() = 0;
	virtual int LookupCachedParser(const char *path, MusicCoreParserBase **outParser) = 0; /* slot 9 (+0x24) */
};

class MusicCoreCodecListenerBase {
public:
	__attribute__((noinline)) MusicCoreCodecListenerBase();
	__attribute__((noinline)) virtual ~MusicCoreCodecListenerBase() {}
	virtual void OnPlaybackReady() = 0;				/* slot 2 (+0x08) */
	virtual void OnPlaybackError(int code, uint32_t err) = 0;	/* slot 3 (+0x0C) */
	virtual void OnPlaybackNotify() = 0;				/* slot 4 (+0x10) */
	virtual void OnStartComplete(int err, int extra) = 0;		/* slot 5 (+0x14) */
	virtual void OnStopComplete(int err) = 0;			/* slot 6 (+0x18) */
	virtual void OnSeekComplete(int err) = 0;			/* slot 7 (+0x1C) */
	virtual void OnPauseComplete(int err) = 0;			/* slot 8 (+0x20) */
	virtual void OnEndOfTrack(int pos, int err) = 0;		/* slot 9 (+0x24) */
};

class MusicCoreCodecBase : public MusicCoreCodecListenerBase {
public:
	__attribute__((noinline)) MusicCoreCodecBase(const char *semaName, const char *evfName);
	virtual ~MusicCoreCodecBase();
	virtual void OnPlaybackReady();					/* slot 2 (+0x08) */
	virtual void OnPlaybackError(int code, uint32_t err);		/* slot 3 (+0x0C) */
	virtual void OnPlaybackNotify();				/* slot 4 (+0x10) */
	virtual void OnStartComplete(int err, int extra);		/* slot 5 (+0x14) */
	virtual void OnStopComplete(int err);				/* slot 6 (+0x18) */
	virtual void OnSeekComplete(int err);				/* slot 7 (+0x1C) */
	virtual void OnPauseComplete(int err);				/* slot 8 (+0x20) */
	virtual void OnEndOfTrack(int pos, int err);			/* slot 9 (+0x24) */
	virtual int Open(void *paramA, void *paramB) = 0;		/* slot 10 (+0x28) */
	virtual int Close() = 0;					/* slot 11 (+0x2C) */
	virtual int StartDecode(MusicCoreParserBase *parser, uint32_t startMs,
				uint32_t endMs, uint32_t speed, int extraBuf); /* slot 12 (+0x30) */
	virtual int PauseDecode(int param);				/* slot 13 (+0x34) */
	virtual int StopDecode();					/* slot 14 (+0x38) */
	virtual int Seek(uint32_t posMs, int speed);			/* slot 15 (+0x3C) */
	virtual int GetPosition(uint32_t *outPos);			/* slot 16 (+0x40) */
	virtual int IsOpened();						/* slot 17 (+0x44) */
	virtual int GetStreamInfo(void *arg, uint32_t *outVal);		/* slot 18 (+0x48) */
	virtual int LookupCachedParser(const char *path, MusicCoreParserBase **outParser); /* slot 19 (+0x4C) */
	virtual int IsCodecSupported(int codecType) = 0;		/* slot 20 (+0x50) */

	int SetCallbacks(void *cbOpen, void *cbClose, void *cbError, void *cbEnd, void *userArg);
	int SetAudioCallbacks(void *startCb, void *stopCb, void *pushCb, void *userArg);

	void *m_cbOpen;				/* +0x04 */
	void *m_cbClose;			/* +0x08 */
	void *m_cbEnd;				/* +0x0C */
	void *m_cbError;			/* +0x10 */
	void *m_cbUserArg;			/* +0x14 */
	void *m_audioStartCb;			/* +0x18 */
	void *m_extraBuf;			/* +0x1C */
	void *m_audioStopCb;			/* +0x20 */
	void *m_audioPushCb;			/* +0x24 */
	void *m_audioUserArg;			/* +0x28 */
	void *m_decoder;			/* +0x2C */
	MusicCoreSema m_sema;			/* +0x30..+0x37 */
	MusicCoreEventFlag m_evf;		/* +0x38..+0x3F */
	int m_lastPos;				/* +0x40 */
	uint32_t m_lastErr;			/* +0x44 */
	int m_lastExtra;			/* +0x48 */
	uint8_t m_lastEvent;			/* +0x4C */
	uint8_t m_tailPad[3];			/* +0x4D..+0x4F */
};

class MusicCoreCodecAt9 : public MusicCoreCodecBase {
public:
	MusicCoreCodecAt9(const char *semaName, const char *evfName);
	virtual ~MusicCoreCodecAt9();
	virtual int Open(void *paramA, void *paramB);
	virtual int Close();
	virtual int IsCodecSupported(int codecType);
};

class MusicCoreCodecMp3 : public MusicCoreCodecBase {
public:
	MusicCoreCodecMp3(const char *semaName, const char *evfName);
	virtual ~MusicCoreCodecMp3();
	virtual int Open(void *paramA, void *paramB);
	virtual int Close();
	virtual int IsCodecSupported(int codecType);
};

class MusicCoreCodecMp4 : public MusicCoreCodecBase {
public:
	MusicCoreCodecMp4(const char *semaName, const char *evfName);
	virtual ~MusicCoreCodecMp4();
	virtual int Open(void *paramA, void *paramB);
	virtual int Close();
	virtual int IsCodecSupported(int codecType);
};

class MusicCoreCodecWav : public MusicCoreCodecBase {
public:
	MusicCoreCodecWav(const char *semaName, const char *evfName);
	virtual ~MusicCoreCodecWav();
	virtual int Open(void *paramA, void *paramB);
	virtual int Close();
	virtual int IsCodecSupported(int codecType);
};

int musicCoreMapCodecError(uint32_t err);
int musicCoreLocalFileExists(const char *path);
int musicCoreCheckUriSource(const char *path, int *outSourceType);
int musicCoreCloseParser(MusicCoreParserBase **ioParser, uint8_t releaseSema);
int musicCoreOpenParser(const char *path, int codecHint, uint8_t parseHeader,
			MusicCoreCodecBase *codec,
			MusicCoreParserBase **outParser,
			MusicCoreParserTrackInfo *outInfo, int extraParam);
int musicCoreParserFactoryDestroy(void *factory, MusicCoreParserBase **ioParser);

class MusicCoreCodecHelper {
public:
	MusicCoreCodecHelper();
	virtual ~MusicCoreCodecHelper();

	int SetCallbacks(void *cbOpen, void *cbClose, void *cbError, void *cbEnd, void *userArg);
	int SetAudioCallbacks(void *startCb, void *stopCb, void *pushCb, void *userArg);
	int OpenCodec(int codecId, void *paramA, void *paramB);
	int CloseCodec();
	int IsCodecSupported(int codecType);
	int StartDecode(MusicCoreParserBase *parser, uint32_t startMs,
			uint32_t endMs, uint32_t posMs, int speed);
	int StopDecode();
	int Seek(uint32_t posMs, int speed);

	MusicCoreCodecBase *m_codec;		/* +0x04 */
	int m_codecId;				/* +0x08 */
	void *m_cbOpen;				/* +0x0C */
	void *m_cbClose;			/* +0x10 */
	void *m_cbEnd;				/* +0x14 */
	void *m_cbError;			/* +0x18 */
	void *m_cbUserArg;			/* +0x1C */
	void *m_audioStartCb;			/* +0x20 */
	void *m_audioStopCb;			/* +0x24 */
	void *m_audioPushCb;			/* +0x28 */
	void *m_audioUserArg;			/* +0x2C */
	int m_extra;				/* +0x30 */
};

#endif /* MUSICCORE_CODEC_HELPER_H */
