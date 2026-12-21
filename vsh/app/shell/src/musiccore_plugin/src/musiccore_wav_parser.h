/*
 * musiccore_wav_parser.h: MusicCoreWavParser and MusicCoreWavReader
 * (3.650.011-CEX: 0x811EDBD4..0x811EE30B, 0x811FA3A4).
 */
#ifndef MUSICCORE_WAV_PARSER_H
#define MUSICCORE_WAV_PARSER_H

#include <stdint.h>
#include "musiccore_codec_helper.h"
#include "musiccore_file_stream.h"

struct MusicCoreWavFmt {
	uint16_t formatTag;		/* +0x00 */
	uint16_t channels;		/* +0x02 */
	uint32_t sampleRate;		/* +0x04 */
	uint32_t avgBytesPerSec;	/* +0x08 */
	uint16_t blockAlign;		/* +0x0C */
	uint16_t bitsPerSample;		/* +0x0E */
};

class MusicCoreWavReader : public MusicCoreFileStream {
public:
	MusicCoreWavReader(const char *path, int blockSize, int blockCount,
			   uint8_t cacheFlag, int fixedSize, int fixedCount);
	virtual ~MusicCoreWavReader();
	virtual int SetPath(const char *path);

	int ParseChunks(uint8_t reqMask);
	int ReadFmt(MusicCoreWavFmt *outFmt);
	int ReadData(uint32_t offset, uint32_t size, void **outPtr, uint32_t *outRead);

	uint8_t m_parsedMask;		/* +0x30 */
	uint8_t m_pad[3];		/* +0x31..+0x33 */
	uint32_t m_fmtOff;		/* +0x34 */
	uint32_t m_fmtSize;		/* +0x38 */
	uint32_t m_dataOff;		/* +0x3C */
	uint32_t m_dataSize;		/* +0x40 */
	uint32_t m_infoOff;		/* +0x44 */
	uint32_t m_infoSize;		/* +0x48 */
	uint32_t m_reserved;		/* +0x4C (total 0x50) */
};

class MusicCoreWavParser : public MusicCoreParserBase {
public:
	MusicCoreWavParser(const char *path);
	virtual ~MusicCoreWavParser();
	virtual int ParseHeader(MusicCoreParserTrackInfo *outInfo, int extraParam);

	MusicCoreWavReader *m_reader;	/* +0x80C (total 0x810) */
};

MusicCoreParserBase *musicCoreCreateWavParser(void *factory, const char *path);

#endif /* MUSICCORE_WAV_PARSER_H */
