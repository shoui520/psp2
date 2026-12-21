/*
 * musiccore_codec_helper.h: MusicCore codec/parser helper & factory dispatch
 * (3.650.011-CEX: 0x811E91C4..0x811E9AEF, vtable 0x8153326C).
 */
#ifndef MUSICCORE_CODEC_HELPER_H
#define MUSICCORE_CODEC_HELPER_H

#include <stdint.h>

struct MusicCoreParserTrackInfo;
class MusicCorePlaylistBase;

class MusicCoreParserBase {
public:
	virtual ~MusicCoreParserBase() {}
	virtual int ParseHeader(MusicCoreParserTrackInfo *outInfo, int extraParam) = 0;

	uint32_t m_fourcc;		/* +0x04 */
	uint8_t m_bound;		/* +0x08 */
	uint8_t m_boundAlign[3];
};

class MusicCoreCodecBase {
public:
	MusicCoreCodecBase(const char *semaName, const char *evfName);
	virtual ~MusicCoreCodecBase();
	virtual void OnInitComplete(int err) {}
	virtual void OnCloseComplete(int err) {}
	virtual void OnResetComplete() {}
	virtual void OnStartComplete(int err) {}
	virtual void OnStopComplete(int err) {}
	virtual void OnSeekComplete(int err) {}
	virtual void OnPauseComplete(int err) {}
	virtual void OnEndOfTrack(int err) {}
	virtual int Open(void *paramA, void *paramB) = 0;		/* slot 10 (+0x28) */
	virtual int Close() = 0;					/* slot 11 (+0x2C) */
	virtual int StartDecode(MusicCoreParserBase *parser, uint32_t startMs,
				uint32_t endMs, uint32_t posMs, int speed) = 0; /* slot 12 (+0x30) */
	virtual int PauseDecode() = 0;					/* slot 13 (+0x34) */
	virtual int StopDecode() = 0;					/* slot 14 (+0x38) */
	virtual int Seek(uint32_t posMs, int speed) = 0;		/* slot 15 (+0x3C) */
	virtual int ResumeDecode() = 0;					/* slot 16 (+0x40) */
	virtual int GetCurrentTimeMs() = 0;				/* slot 17 (+0x44) */
	virtual int SetSpeed(int speed) = 0;				/* slot 18 (+0x48) */
	virtual void LookupCachedParser(const char *path, MusicCoreParserBase **outParser) = 0; /* slot 19 (+0x4C) */
	virtual int IsCodecSupported(int codecType) = 0;		/* slot 20 (+0x50) */

	int SetCallbacks(void *cbOpen, void *cbClose, void *cbError, void *cbEnd, void *userArg);
	int SetAudioCallbacks(void *startCb, void *stopCb, void *pushCb, void *userArg);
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
