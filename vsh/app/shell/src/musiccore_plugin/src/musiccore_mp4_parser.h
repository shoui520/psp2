/*
 * musiccore_mp4_parser.h: MusicCoreMp4Parser and MusicCoreMp4Reader
 * (3.650.011-CEX: 0x811EBA70..0x811EDBD3, 0x811F8ED0).
 */
#ifndef MUSICCORE_MP4_PARSER_H
#define MUSICCORE_MP4_PARSER_H

#include <stdint.h>
#include "musiccore_codec_helper.h"
#include "musiccore_file_stream.h"
#include "musiccore_mp4_sub.h"

struct MusicCoreMp4FramePacket {
	void *data;			/* +0x00 */
	uint32_t size;			/* +0x04 */
	uint32_t sampleRate;		/* +0x08 */
	uint32_t samplesPerFrame;	/* +0x0C */
	uint8_t profile;		/* +0x10 */
	uint8_t channels;		/* +0x11 */
	uint16_t extraFlags;		/* +0x12 */
	void *pinToken;			/* +0x14 */
	uint16_t encoderDelay;		/* +0x18 */
	uint16_t encoderPadding;	/* +0x1A */
};

/* vtable 0x815334B0, size 0x218 */
class MusicCoreMp4Reader {
public:
	MusicCoreMp4Reader(MusicCoreFileStream *stream);
	virtual ~MusicCoreMp4Reader();

	int Close();
	int ParseHeader(int *outErr);
	const char *GetPath();
	int SetDirection(int dir, int reservedA, int reservedB);
	int GetDuration(uint32_t *outDurationMs, int *outErr);
	int GetSampleRate(uint32_t *outSampleRate, int *outErr);
	int GetSbrSampleRate(uint32_t *outSampleRate, int *outErr);
	int HasSbr(uint8_t *outHasSbr, int *outErr);
	int GetFrameSamples(uint16_t *outSamples, int *outErr);
	int ReadFirstSample(MusicCoreMp4FramePacket *outPkt, int *outErr);
	int ReadNextSample(uint32_t skipCount, MusicCoreMp4FramePacket *outPkt, int *outErr);
	int ReadPrevSample(uint32_t skipCount, MusicCoreMp4FramePacket *outPkt, int *outErr);
	int SeekSample(uint32_t targetMs, MusicCoreMp4FramePacket *outPkt,
		       uint32_t *outSampleIdx, int *outErr);
	int ReleaseFrame(MusicCoreMp4FramePacket pkt, int *outErr);
	int SetCacheConfig(int cacheSize, int blockSize, int numBlocks,
			   int readAhead, int preRead, int arg, int flags,
			   int *outErr);

	MusicCoreFileStream *m_stream;	/* +0x04 */
	int m_openResult;		/* +0x08 */
	int m_curSampleIdx;		/* +0x0C */
	Mp4MdhdParser m_mdhdParser;	/* +0x10 */
	Mp4StblParser m_stblParser;	/* +0x1C */
	Mp4SttsParser m_sttsParser;	/* +0x28 */
	Mp4StszParser m_stszParser;	/* +0x34 */
	Mp4StscParser m_stscParser;	/* +0x40 */
	Mp4StcoParser m_stcoParser;	/* +0x4C */
	Mp4MdhdBox m_mdhdBox;		/* +0x58 */
	Mp4StblBox m_stblBox;		/* +0x8C */
	Mp4SttsBox m_sttsBox;		/* +0xA8 */
	Mp4StszBox m_stszBox;		/* +0xD0 */
	Mp4StscBox m_stscBox;		/* +0xFC */
	Mp4StcoBox m_stcoBox;		/* +0x124 */
	Mp4Mp4aBox m_mp4aBox;		/* +0x14C */
	Mp4EsdsBox m_esdsBox;		/* +0x17C */
	Mp4SampleTable m_sampleTable;	/* +0x1B4 */
};

class MusicCoreMp4Parser : public MusicCoreParserBase {
public:
	MusicCoreMp4Parser(const char *path, int srcMode);
	virtual ~MusicCoreMp4Parser();
	virtual int ParseHeader(MusicCoreParserTrackInfo *outInfo, int extraParam);

	int m_srcMode;			/* +0x80C */
	MusicCoreMp4Reader *m_reader;	/* +0x810 */
	MusicCoreFileStream *m_stream;	/* +0x814 (total 0x818) */
};

MusicCoreParserBase *musicCoreCreateMp4Parser(void *factory, const char *path, int srcMode);
int musicCoreMapMp4Error(uint32_t err);

#endif /* MUSICCORE_MP4_PARSER_H */
