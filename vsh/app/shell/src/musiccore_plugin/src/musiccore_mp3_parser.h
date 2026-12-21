/*
 * musiccore_mp3_parser.h: MusicCoreMp3Parser and MusicCoreMp3Reader
 * (3.650.011-CEX: 0x811EA894..0x811EBA6F, 0x811F78C2).
 */
#ifndef MUSICCORE_MP3_PARSER_H
#define MUSICCORE_MP3_PARSER_H

#include <stdint.h>
#include "musiccore_codec_helper.h"
#include "musiccore_file_stream.h"
#include "musiccore_mp3_sub.h"

struct MusicCoreMp3FramePacket {
	void *data;			/* +0x00 */
	uint32_t size;			/* +0x04 */
	uint32_t sampleRate;		/* +0x08 */
	uint32_t samplesPerFrame;	/* +0x0C */
	uint8_t mpegVersion;		/* +0x10 */
	uint8_t versionAlign;		/* +0x11 */
	uint16_t encoderDelay;		/* +0x12 */
	uint16_t encoderPadding;	/* +0x14 */
	uint8_t channelMode;		/* +0x16 */
	uint8_t modeAlign;		/* +0x17 */
	void *pinToken;			/* +0x18 */
};

/* vtable 0x81534144 */
class MusicCoreMp3ReaderBase {
public:
	MusicCoreMp3ReaderBase();
	virtual ~MusicCoreMp3ReaderBase() = 0;
	virtual int ReadFirstFrame(MusicCoreMp3FramePacket *outPkt, int *outErr) = 0;
	virtual int ReadNextFrame(MusicCoreMp3FramePacket *outPkt, int *outErr) = 0;
	virtual int ReadPrevFrame(MusicCoreMp3FramePacket *outPkt, int *outErr) = 0;
	virtual int SeekAndReadFrame(uint32_t targetMs, MusicCoreMp3FramePacket *outPkt, int *outErr) = 0;
};

/* vtable 0x8153346C (primary) + 0x8153348C (-4 thunk), sizeof 0x134 */
class MusicCoreMp3Reader : public MusicCoreMp3ReaderBase, public Mp3CurFrameState {
public:
	MusicCoreMp3Reader(MusicCoreFileStream *stream);	/* 0x811EAB1C */
	virtual ~MusicCoreMp3Reader();				/* 0x811EABF2 / 0x811EAC98 */

	virtual int ReadFirstFrame(MusicCoreMp3FramePacket *outPkt, int *outErr);	/* 0x811EB0B6 */
	virtual int ReadNextFrame(MusicCoreMp3FramePacket *outPkt, int *outErr);	/* 0x811EB38E */
	virtual int ReadPrevFrame(MusicCoreMp3FramePacket *outPkt, int *outErr) { (void)outPkt; (void)outErr; return 0; }
	virtual int SeekAndReadFrame(uint32_t targetMs, MusicCoreMp3FramePacket *outPkt, int *outErr); /* 0x811EB548 */

	int Open();						/* 0x811EACA8 */
	const char *GetPath();					/* 0x811EACD0 */
	int SetDirection(int dir, int reservedA, int reservedB); /* 0x811EACE2 */
	int InitAudioDataSize(int *outErr);			/* 0x811EAD36 */
	int GetDuration(uint32_t *outDurationMs, int *outErr);	/* 0x811EADCC */
	int GetSampleRate(uint32_t *outSampleRate, int *outErr); /* 0x811EAFB4 */
	int GetFrameSamples(uint16_t *outSamples, int *outErr);	/* 0x811EB034 */
	int ReleaseFrame(MusicCoreMp3FramePacket pkt, int *outErr); /* 0x811EB6CC */

	MusicCoreFileStream *m_stream;				/* +0x14 */
	int m_openResult;					/* +0x18 */
	Mp3Id3v1Parser m_id3v1;					/* +0x1C..+0x27 */
	Mp3Id3v2Parser m_id3v2;					/* +0x28..+0x53 */
	Mp3FrameSyncFinder m_syncFinder;			/* +0x54..+0x57 */
	Mp3FirstFrameFinder m_firstFrame;			/* +0x58..+0x77 */
	Mp3NextFrameFinder m_nextFrame;				/* +0x78..+0x7F */
	Mp3CbrSeeker m_cbrSeeker;				/* +0x80..+0x8B */
	Mp3XingParser m_xingParser;				/* +0x8C..+0xC3 */
	Mp3XingSeeker m_xingSeeker;				/* +0xC4..+0xD3 */
	Mp3VbriParser m_vbriParser;				/* +0xD4..+0x10B */
	Mp3VbriSeeker m_vbriSeeker;				/* +0x10C..+0x11B */
	Mp3SeekerMux m_seekerMux;				/* +0x11C..+0x127 */
	Mp3FrameDataReader m_frameReader;			/* +0x128..+0x12F */
	int m_audioDataSize;					/* +0x130 */
};

class MusicCoreMp3Parser : public MusicCoreParserBase {
public:
	MusicCoreMp3Parser(const char *path, int srcMode);
	virtual ~MusicCoreMp3Parser();
	virtual int ParseHeader(MusicCoreParserTrackInfo *outInfo, int extraParam);

	int m_srcMode;			/* +0x80C */
	MusicCoreMp3Reader *m_reader;	/* +0x810 */
	MusicCoreFileStream *m_stream;	/* +0x814 (total 0x818) */
};

MusicCoreParserBase *musicCoreCreateMp3Parser(void *factory, const char *path, int srcMode);
int musicCoreMapMp3Error(uint32_t err);

#endif /* MUSICCORE_MP3_PARSER_H */
