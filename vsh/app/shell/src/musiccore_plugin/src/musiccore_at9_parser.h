/*
 * musiccore_at9_parser.h: MusicCoreAt9Parser and MusicCoreAt9Reader
 * (3.650.011-CEX: 0x811EE30C..0x811EEC3F, 0x811FB0AA).
 */
#ifndef MUSICCORE_AT9_PARSER_H
#define MUSICCORE_AT9_PARSER_H

#include <stdint.h>
#include "musiccore_codec_helper.h"
#include "musiccore_file_stream.h"

struct MusicCoreAt9Fmt {
	uint16_t formatTag;		/* +0x00 */
	uint16_t channels;		/* +0x02 */
	uint32_t sampleRate;		/* +0x04 */
	uint32_t avgBytesPerSec;	/* +0x08 */
	uint16_t blockAlign;		/* +0x0C */
	uint16_t bitsPerSample;		/* +0x0E */
	uint16_t cbSize;		/* +0x10 */
	uint16_t samplesPerBlock;	/* +0x12 */
	uint32_t channelMask;		/* +0x14 */
	uint8_t subFormat[16];		/* +0x18 */
	uint32_t versionInfo;		/* +0x28 */
	uint8_t configData[4];		/* +0x2C */
};

struct MusicCoreAt9LoopInfo {
	uint32_t loopStart;		/* +0x00 */
	uint32_t loopEnd;		/* +0x04 */
};

class MusicCoreAt9Reader : public MusicCoreFileStream {
public:
	MusicCoreAt9Reader(const char *path, int blockSize, int blockCount,
			   uint8_t cacheFlag, int fixedSize, int fixedCount);
	virtual ~MusicCoreAt9Reader();
	virtual int SetPath(const char *path);

	int ParseChunks(uint8_t reqMask);
	int ReadFmt(MusicCoreAt9Fmt *outFmt);
	int ReadSmpl(MusicCoreAt9LoopInfo *outLoop);

	uint8_t m_parsedMask;		/* +0x30 */
	uint8_t m_pad[3];		/* +0x31..+0x33 */
	uint32_t m_fmtOff;		/* +0x34 */
	uint32_t m_fmtSize;		/* +0x38 */
	uint32_t m_dataOff;		/* +0x3C */
	uint32_t m_dataSize;		/* +0x40 */
	uint32_t m_infoOff;		/* +0x44 */
	uint32_t m_infoSize;		/* +0x48 */
	uint32_t m_smplOff;		/* +0x4C */
	uint32_t m_smplSize;		/* +0x50 */
	uint32_t m_reserved;		/* +0x54 (total 0x58) */
};

class MusicCoreAt9Parser : public MusicCoreParserBase {
public:
	MusicCoreAt9Parser(const char *path, int mode);
	virtual ~MusicCoreAt9Parser();
	virtual int ParseHeader(MusicCoreParserTrackInfo *outInfo, int extraParam);

	int m_mode;			/* +0x80C */
	MusicCoreAt9Reader *m_reader;	/* +0x810 (total 0x814) */
};

MusicCoreParserBase *musicCoreCreateAtracParser(void *factory, const char *path, int mode);

#endif /* MUSICCORE_AT9_PARSER_H */
