/*
 * musiccore_mp4_sub.h: MP4 atom/box data models, parsers, and sample table
 * (3.650.011-CEX: 0x811FF930..0x8120305B).
 */
#ifndef MUSICCORE_MP4_SUB_H
#define MUSICCORE_MP4_SUB_H

#include <stdint.h>
#include "musiccore_file_stream.h"

/* Base MP4 box (0x815341B8, size 0x1C) */
class Mp4BoxBase {
public:
	__attribute__((noinline)) Mp4BoxBase();
	__attribute__((noinline)) virtual ~Mp4BoxBase();
	virtual uint32_t GetChildOffset() const = 0;

	void SetBoxSize(uint32_t size);
	void SetBoxType(const char *type);
	void SetBoxOffset(uint32_t offset);
	void Reset();
	void ClearPayloadSize();

	uint32_t m_boxOffset;		/* +0x04 */
	uint32_t m_boxSize;		/* +0x08 */
	uint8_t m_boxType[4];		/* +0x0C */
	uint32_t m_payloadOffset;	/* +0x10 */
	uint32_t m_payloadSize;		/* +0x14 */
	uint8_t m_valid;		/* +0x18 */
};

/* Base MP4 box parser (0x815341CC, size 0x0C) */
class Mp4BoxParserBase {
public:
	__attribute__((noinline)) Mp4BoxParserBase(MusicCoreFileStream *stream, uint8_t slot);
	__attribute__((noinline)) virtual ~Mp4BoxParserBase();

	int FindChildBox(const Mp4BoxBase *parent, const char *fourcc,
			 uint32_t startOffset, uint32_t *outBoxOffset,
			 uint32_t *outBoxSize, uint32_t *outHeaderSize,
			 int *outErr);
	int ParseBoxHeader(uint32_t offset, uint32_t *outBoxSize,
			   uint8_t *outType, uint32_t *outHeaderSize,
			   int *outErr);
	int ParseContainer(const Mp4BoxBase *parent, const char *fourcc,
			   Mp4BoxBase *outBox, int *outErr);

	MusicCoreFileStream *m_stream;	/* +0x04 */
	uint8_t m_slot;			/* +0x08 */
};

/* FullBox base (0x81534200, size 0x24) */
class Mp4FullBoxBase : public Mp4BoxBase {
public:
	__attribute__((noinline)) Mp4FullBoxBase();
	__attribute__((noinline)) virtual ~Mp4FullBoxBase();
	virtual uint32_t GetChildOffset() const = 0;

	void ResetFullBox();

	uint8_t m_version;		/* +0x1C */
	uint8_t m_flags[3];		/* +0x1D */
	uint32_t m_fullPayloadOffset;	/* +0x20 */
};

/* FullBox parser base (0x81534214, size 0x0C) */
class Mp4FullBoxParserBase : public Mp4BoxParserBase {
public:
	__attribute__((noinline)) Mp4FullBoxParserBase(MusicCoreFileStream *stream, uint8_t slot);
	__attribute__((noinline)) virtual ~Mp4FullBoxParserBase();

	int ParseFullHeader(const Mp4BoxBase *parent, const char *fourcc,
			    Mp4FullBoxBase *outBox, int *outErr);
};

/* ContainerBox base (0x81534248, size 0x24) */
class Mp4ContainerBoxBase : public Mp4FullBoxBase {
public:
	__attribute__((noinline)) Mp4ContainerBoxBase();
	__attribute__((noinline)) virtual ~Mp4ContainerBoxBase();
	virtual uint32_t GetChildOffset() const = 0;
};

/* ContainerBox parser base (0x8153425C, size 0x0C) */
class Mp4ContainerBoxParserBase : public Mp4FullBoxParserBase {
public:
	__attribute__((noinline)) Mp4ContainerBoxParserBase(MusicCoreFileStream *stream, uint8_t slot);
	__attribute__((noinline)) virtual ~Mp4ContainerBoxParserBase();

	int ParseContainerHeader(const Mp4BoxBase *parent, const char *fourcc,
				 Mp4FullBoxBase *outBox, int *outErr);
};

/* Generic container box parser (0x81534280, size 0x0C) */
class Mp4ContainerParser : public Mp4BoxParserBase {
public:
	__attribute__((noinline)) Mp4ContainerParser(MusicCoreFileStream *stream, uint8_t slot);
	__attribute__((noinline)) virtual ~Mp4ContainerParser();
};

/* SampleEntry base (0x815342D8, size 0x2C) */
class Mp4SampleEntryBoxBase : public Mp4BoxBase {
public:
	__attribute__((noinline)) Mp4SampleEntryBoxBase();
	__attribute__((noinline)) virtual ~Mp4SampleEntryBoxBase();
	virtual uint32_t GetChildOffset() const = 0;

	uint8_t m_reservedEntry[6];	/* +0x1C */
	uint16_t m_dataRefIndex;	/* +0x22 */
	uint32_t m_entryPayloadOffset;	/* +0x24 */
	uint32_t m_entryPayloadSize;	/* +0x28 */
};

/* SampleEntry parser base (0x815342EC, size 0x0C) */
class Mp4SampleEntryParserBase : public Mp4BoxParserBase {
public:
	__attribute__((noinline)) Mp4SampleEntryParserBase(MusicCoreFileStream *stream, uint8_t slot);
	__attribute__((noinline)) virtual ~Mp4SampleEntryParserBase();

	int ParseSampleEntry(const Mp4BoxBase *parent, const char *fourcc,
			     uint32_t startOffset,
			     Mp4SampleEntryBoxBase *outBox, int *outErr);
};

/* SampleTableLeaf base (0x815343B4, size 0x24) */
class Mp4SampleTableBoxBase : public Mp4FullBoxBase {
public:
	Mp4SampleTableBoxBase();
	virtual ~Mp4SampleTableBoxBase();
	virtual uint32_t GetChildOffset() const = 0;
};

/* SampleTableLeaf parser base (0x815343C8, size 0x0C) */
class Mp4SampleTableParserBase : public Mp4FullBoxParserBase {
public:
	Mp4SampleTableParserBase(MusicCoreFileStream *stream, uint8_t slot);
	virtual ~Mp4SampleTableParserBase();
};

/* FileType / Soun base (0x815343B0, size 0x20) */
class Mp4FileTypeBoxBase : public Mp4BoxBase {
public:
	__attribute__((noinline)) Mp4FileTypeBoxBase();
	__attribute__((noinline)) virtual ~Mp4FileTypeBoxBase();
	virtual uint32_t GetChildOffset() const = 0;

	uint16_t m_tableFlags;		/* +0x18 */
	uint32_t m_tableSize;		/* +0x1C */
};

/* FileType / Soun parser base (0x815343C4, size 0x0C) */
class Mp4FileTypeParserBase : public Mp4BoxParserBase {
public:
	__attribute__((noinline)) Mp4FileTypeParserBase(MusicCoreFileStream *stream, uint8_t slot);
	__attribute__((noinline)) virtual ~Mp4FileTypeParserBase();
};

/* ---- Concrete Boxes & Parsers ---- */

/* esds (0x81534194, size 0x38) */
class Mp4EsdsBox : public Mp4ContainerBoxBase {
public:
	Mp4EsdsBox();
	virtual ~Mp4EsdsBox();
	virtual uint32_t GetChildOffset() const;

	uint32_t GetSampleRate() const;
	uint32_t GetSbrSampleRate() const { return m_sbrSampleRate; }
	uint8_t GetChannels() const;
	void ResetEsds() {
		ResetFullBox();
		m_sampleRate = 0;
		m_sbrSampleRate = 0;
		m_channels = 0;
		m_objectType = 0;
		m_hasSbr = 0;
		m_frameLengthFlag = 0;
		m_maxBitrate = 0;
		m_avgBitrate = 0;
	}

	uint32_t m_sampleRate;		/* +0x24 -> wait: check offsets! */
	uint32_t m_sbrSampleRate;	/* +0x28 */
	uint8_t m_channels;		/* +0x2C */
	uint8_t m_objectType;		/* +0x2D */
	uint8_t m_hasSbr;		/* +0x2E */
	uint8_t m_frameLengthFlag;	/* +0x2F */
	uint32_t m_maxBitrate;		/* +0x30 */
	uint32_t m_avgBitrate;		/* +0x34 */
};

/* esds parser (0x815341A8, size 0x0C) */
class Mp4EsdsParser : public Mp4ContainerBoxParserBase {
public:
	Mp4EsdsParser(MusicCoreFileStream *stream, uint8_t slot);
	virtual ~Mp4EsdsParser();

	int Parse(uint32_t offset, uint32_t size, Mp4EsdsBox *outBox, int *outErr);
	int ParseEsdsHeader(const Mp4BoxBase *parent, const char *fourcc,
			    Mp4FullBoxBase *outBox, int *outErr);
	int ParseAudioSpecificConfig(const uint8_t *buf, uint32_t size,
				     Mp4EsdsBox *outBox, int *outErr);
};

/* ftyp (0x815341DC, size 0x28) */
class Mp4FtypBox : public Mp4FileTypeBoxBase {
public:
	Mp4FtypBox();
	virtual ~Mp4FtypBox();
	virtual uint32_t GetChildOffset() const;

	uint8_t m_majorBrand[4];	/* +0x20 */
	uint32_t m_minorVersion;	/* +0x24 */
	uint32_t m_compatCount;		/* +0x28 */
};

/* ftyp parser (0x815341F0, size 0x0C) */
class Mp4FtypParser : public Mp4FileTypeParserBase {
public:
	__attribute__((noinline)) Mp4FtypParser(MusicCoreFileStream *stream, uint8_t slot);
	__attribute__((noinline)) virtual ~Mp4FtypParser();

	int Parse(Mp4FtypBox *outBox, int *outErr);
	int HasBrand(const Mp4FtypBox *box, const char *brand);
};

/* mp4a (0x81534224, size 0x30) */
class Mp4Mp4aBox : public Mp4SampleEntryBoxBase {
public:
	Mp4Mp4aBox();
	virtual ~Mp4Mp4aBox();
	virtual uint32_t GetChildOffset() const;

	uint32_t m_childOffset;		/* +0x2C */
};

/* mp4a parser (0x81534238, size 0x0C) */
class Mp4Mp4aParser : public Mp4SampleEntryParserBase {
public:
	Mp4Mp4aParser(MusicCoreFileStream *stream, uint8_t slot);
	virtual ~Mp4Mp4aParser();

	int Parse(const Mp4BoxBase *stsdBox, uint32_t startOffset,
		  Mp4Mp4aBox *outBox, int *outErr);
};

/* dinf / hdlr / minf / mdia / moov / mvhd / stbl / trak / tkhd / stsd */

/* hdlr (0x81534290, size 0x28) */
class Mp4HdlrBox : public Mp4FullBoxBase {
public:
	Mp4HdlrBox();
	virtual ~Mp4HdlrBox();
	virtual uint32_t GetChildOffset() const;

	uint8_t m_handlerType[4];	/* +0x24 */
};

/* hdlr parser (0x815342A4, size 0x0C) */
class Mp4HdlrParser : public Mp4FullBoxParserBase {
public:
	Mp4HdlrParser(MusicCoreFileStream *stream, uint8_t slot);
	virtual ~Mp4HdlrParser();

	int Parse(const Mp4BoxBase *mdiaBox, Mp4HdlrBox *outBox, int *outErr);
};

/* stsd (0x815342B4, size 0x28) */
class Mp4StsdBox : public Mp4FullBoxBase {
public:
	Mp4StsdBox();
	virtual ~Mp4StsdBox();
	virtual uint32_t GetChildOffset() const;

	uint8_t m_esId;			/* +0x18 */
	uint8_t m_depFlag;		/* +0x19 */
	uint8_t m_urlFlag;		/* +0x1A */
	uint8_t m_flagsAlign;		/* +0x1B */
	uint8_t m_ocrFlag;		/* +0x1C */
	uint8_t m_priority;		/* +0x1D */
	uint8_t m_tailAlign[2];		/* +0x1E */
	uint32_t m_entryCount;		/* +0x20 */
};

/* stsd parser (0x815342C8, size 0x0C) */
class Mp4StsdParser : public Mp4SampleEntryParserBase {
public:
	__attribute__((noinline)) Mp4StsdParser(MusicCoreFileStream *stream, uint8_t slot);
	__attribute__((noinline)) virtual ~Mp4StsdParser();

	int Parse(const Mp4BoxBase *stblBox, uint32_t startOffset,
		  Mp4StsdBox *outBox, int *outErr);
};

/* mdhd (0x815342FC, size 0x34) */
class Mp4MdhdBox : public Mp4FullBoxBase {
public:
	Mp4MdhdBox();
	virtual ~Mp4MdhdBox();
	virtual uint32_t GetChildOffset() const;

	uint32_t m_timescale;		/* +0x24 */
	uint32_t m_durationLo;		/* +0x28 */
	uint32_t m_durationHi;		/* +0x2C */
	uint16_t m_language;		/* +0x30 */
};

/* mdhd parser (0x81534310, size 0x0C) */
class Mp4MdhdParser : public Mp4FullBoxParserBase {
public:
	Mp4MdhdParser(MusicCoreFileStream *stream, uint8_t slot);
	virtual ~Mp4MdhdParser();

	int Parse(const Mp4BoxBase *mdiaBox, Mp4MdhdBox *outBox, int *outErr);
};

/* mdia (0x81534320, size 0x1C) */
class Mp4MdiaBox : public Mp4BoxBase {
public:
	Mp4MdiaBox();
	virtual ~Mp4MdiaBox();
	virtual uint32_t GetChildOffset() const;
};

/* mdia parser (0x81534330, size 0x0C) */
class Mp4MdiaParser : public Mp4BoxParserBase {
public:
	Mp4MdiaParser(MusicCoreFileStream *stream, uint8_t slot);
	virtual ~Mp4MdiaParser();
};

/* minf (0x81534340, size 0x1C) */
class Mp4MinfBox : public Mp4BoxBase {
public:
	Mp4MinfBox();
	virtual ~Mp4MinfBox();
	virtual uint32_t GetChildOffset() const;
};

/* minf parser (0x81534350, size 0x0C) */
class Mp4MinfParser : public Mp4BoxParserBase {
public:
	Mp4MinfParser(MusicCoreFileStream *stream, uint8_t slot);
	virtual ~Mp4MinfParser();
};

/* moov (0x81534360, size 0x1C) */
class Mp4MoovBox : public Mp4BoxBase {
public:
	Mp4MoovBox();
	virtual ~Mp4MoovBox();
	virtual uint32_t GetChildOffset() const;
};

/* moov parser (0x81534370, size 0x0C) */
class Mp4MoovParser : public Mp4BoxParserBase {
public:
	Mp4MoovParser(MusicCoreFileStream *stream, uint8_t slot);
	virtual ~Mp4MoovParser();

	int Parse(Mp4MoovBox *outBox, int *outErr);
};

/* mvhd (0x81534380, size 0x34) */
class Mp4MvhdBox : public Mp4FullBoxBase {
public:
	Mp4MvhdBox();
	virtual ~Mp4MvhdBox();
	virtual uint32_t GetChildOffset() const;

	uint32_t m_timescale;		/* +0x24 */
	uint32_t m_durationLo;		/* +0x28 */
	uint32_t m_durationHi;		/* +0x2C */
	uint32_t m_nextTrackId;		/* +0x30 */
};

/* mvhd parser (0x81534394, size 0x0C) */
class Mp4MvhdParser : public Mp4FullBoxParserBase {
public:
	Mp4MvhdParser(MusicCoreFileStream *stream, uint8_t slot);
	virtual ~Mp4MvhdParser();

	int Parse(const Mp4BoxBase *moovBox, Mp4MvhdBox *outBox, int *outErr);
};

/* stbl (0x815343D4, size 0x1C) */
class Mp4StblBox : public Mp4BoxBase {
public:
	Mp4StblBox();
	virtual ~Mp4StblBox();
	virtual uint32_t GetChildOffset() const;
};

/* stbl parser (0x815343E4, size 0x0C) */
class Mp4StblParser : public Mp4BoxParserBase {
public:
	Mp4StblParser(MusicCoreFileStream *stream, uint8_t slot);
	virtual ~Mp4StblParser();
};

/* stco (0x81534404, size 0x28) */
class Mp4StcoBox : public Mp4SampleTableBoxBase {
public:
	Mp4StcoBox();
	virtual ~Mp4StcoBox();
	virtual uint32_t GetChildOffset() const;

	uint32_t m_entryCount;		/* +0x24 */
};

/* stco parser (0x81534418, size 0x0C) */
class Mp4StcoParser : public Mp4SampleTableParserBase {
public:
	Mp4StcoParser(MusicCoreFileStream *stream, uint8_t slot);
	virtual ~Mp4StcoParser();

	int Parse(const Mp4BoxBase *stblBox, Mp4StcoBox *outBox, int *outErr);
	int ReadChunkOffset(const Mp4StcoBox *box, uint32_t chunkIdx,
			    uint32_t *outOffset, int *outErr);
};

/* stsc (0x81534428, size 0x28) */
class Mp4StscBox : public Mp4SampleTableBoxBase {
public:
	Mp4StscBox();
	virtual ~Mp4StscBox();
	virtual uint32_t GetChildOffset() const;

	uint32_t m_entryCount;		/* +0x24 */
};

/* stsc parser (0x8153443C, size 0x0C) */
class Mp4StscParser : public Mp4SampleTableParserBase {
public:
	Mp4StscParser(MusicCoreFileStream *stream, uint8_t slot);
	virtual ~Mp4StscParser();

	int Parse(const Mp4BoxBase *stblBox, Mp4StscBox *outBox, int *outErr);
	__attribute__((noinline)) uint32_t ReadFirstChunk(const Mp4StscBox *box, uint32_t entryIdx, int *outErr);
	__attribute__((noinline)) uint32_t ReadSamplesPerChunk(const Mp4StscBox *box, uint32_t entryIdx, int *outErr);
	__attribute__((noinline)) uint32_t ReadSampleDescIndex(const Mp4StscBox *box, uint32_t entryIdx, int *outErr);
};

/* stsd/dref helper (0x8153426C, size 0x1C) */
class Mp4AudioSampleBox : public Mp4BoxBase {
public:
	Mp4AudioSampleBox();
	virtual ~Mp4AudioSampleBox();
	virtual uint32_t GetChildOffset() const;
};

/* (0x81534280, size 0x0C) */
class Mp4AudioSampleParser : public Mp4BoxParserBase {
public:
	__attribute__((noinline)) Mp4AudioSampleParser(MusicCoreFileStream *stream, uint8_t slot);
	__attribute__((noinline)) virtual ~Mp4AudioSampleParser();

	int ParseChild(const Mp4BoxBase *parent, Mp4BoxBase *outBox, int *outErr);
};

/* stsz (0x8153446C, size 0x2C) */
class Mp4StszBox : public Mp4SampleTableBoxBase {
public:
	Mp4StszBox();
	virtual ~Mp4StszBox();
	virtual uint32_t GetChildOffset() const;

	uint32_t m_sampleSize;		/* +0x24 */
	uint32_t m_sampleCount;		/* +0x28 */
};

/* stsz parser (0x81534480, size 0x0C) */
class Mp4StszParser : public Mp4SampleTableParserBase {
public:
	Mp4StszParser(MusicCoreFileStream *stream, uint8_t slot);
	virtual ~Mp4StszParser();

	int Parse(const Mp4BoxBase *stblBox, Mp4StszBox *outBox, int *outErr);
	int ReadSampleSize(const Mp4StszBox *box, uint32_t sampleIdx,
			   uint32_t *outSize, int *outErr);
};

/* stts (0x81534490, size 0x28) */
class Mp4SttsBox : public Mp4SampleTableBoxBase {
public:
	Mp4SttsBox();
	virtual ~Mp4SttsBox();
	virtual uint32_t GetChildOffset() const;

	uint32_t m_entryCount;		/* +0x24 */
};

/* stts parser (0x815344A4, size 0x0C) */
class Mp4SttsParser : public Mp4SampleTableParserBase {
public:
	Mp4SttsParser(MusicCoreFileStream *stream, uint8_t slot);
	virtual ~Mp4SttsParser();

	int Parse(const Mp4BoxBase *stblBox, Mp4SttsBox *outBox, int *outErr);
	int ReadEntry(const Mp4SttsBox *box, uint32_t entryIdx,
		      uint32_t *outSampleCount, uint32_t *outSampleDelta,
		      int *outErr);
};

/* tkhd (0x815344B4, size 0x34) */
class Mp4TkhdBox : public Mp4FullBoxBase {
public:
	Mp4TkhdBox();
	virtual ~Mp4TkhdBox();
	virtual uint32_t GetChildOffset() const;

	int IsEnabled() const;

	uint32_t m_trackId;		/* +0x24 */
	uint32_t m_durationLo;		/* +0x28 */
	uint32_t m_durationHi;		/* +0x2C */
	uint16_t m_volume;		/* +0x30 */
};

/* tkhd parser (0x815344C8, size 0x0C) */
class Mp4TkhdParser : public Mp4FullBoxParserBase {
public:
	Mp4TkhdParser(MusicCoreFileStream *stream, uint8_t slot);
	virtual ~Mp4TkhdParser();

	int Parse(const Mp4BoxBase *trakBox, Mp4TkhdBox *outBox, int *outErr);
};

/* trak (0x815344E0, size 0x1C) */
class Mp4TrakBox : public Mp4BoxBase {
public:
	Mp4TrakBox();
	virtual ~Mp4TrakBox();
	virtual uint32_t GetChildOffset() const;
};

/* trak parser (0x815344F0, size 0x0C) */
class Mp4TrakParser : public Mp4BoxParserBase {
public:
	Mp4TrakParser(MusicCoreFileStream *stream, uint8_t slot);
	virtual ~Mp4TrakParser();

	int CountTracks(const Mp4BoxBase *moovBox, int *outErr);
	int ParseTrackAt(const Mp4BoxBase *moovBox, uint32_t trackIndex,
			 Mp4TrakBox *outBox, int *outErr);
};

/* stsd/dref/soun entry box (0x8153444C, size 0x30) */
class Mp4SounBox : public Mp4FullBoxBase {
public:
	Mp4SounBox();
	virtual ~Mp4SounBox();
	virtual uint32_t GetChildOffset() const;

	uint32_t m_entryCount;		/* +0x24 */
	uint32_t m_childOffset;		/* +0x28 */
	uint32_t m_entryFlags;		/* +0x2C */
};

/* soun parser (0x81534460, size 0x0C) */
class Mp4SounParser : public Mp4FtypParser {
public:
	Mp4SounParser(MusicCoreFileStream *stream, uint8_t slot);
	virtual ~Mp4SounParser();

	int Parse(const Mp4BoxBase *stblBox, Mp4SounBox *outBox, int *outErr);
	int ParseEntry(const Mp4SounBox *sounBox, const char *fourcc,
		       uint32_t startOffset, uint32_t *outOffset,
		       uint32_t *outSize, int *outErr);
};

/* Mp4SampleTable (0x815343F4, size 0x64) */
class Mp4SampleTable {
public:
	Mp4SampleTable(Mp4SttsParser *sttsParser, Mp4StszParser *stszParser,
		       Mp4StscParser *stscParser, Mp4StcoParser *stcoParser);
	virtual ~Mp4SampleTable();

	void SetSttsBox(const Mp4SttsBox *box);
	void SetStszBox(const Mp4StszBox *box);
	void SetStscBox(const Mp4StscBox *box);
	void SetStcoBox(const Mp4StcoBox *box) { m_stcoBox = box; }
	void ResetState() {
		m_curStscIdx = 0;
		m_curFirstChunk = 0;
		m_curSamplesPerChunk = 0;
		m_curSampleDescIdx = 0;
		m_nextFirstChunk = 0;
		m_curChunkStartSample = 0;
		m_curChunkIdx = 0;
		m_curChunkFileOff = 0;
		m_curSampleInChunk = 0;
		m_curSampleFileOff = 0;
		m_curSttsIdx = 0;
		m_curSttsStartSample = 0;
		m_curSttsCount = 0;
		m_curSttsDelta = 0;
		m_curSttsTime = 0;
		m_cachedSampleIdx = 0xFFFFFFFFu;
	}

	__attribute__((noinline)) int GetChunkOffset(uint32_t chunkIdx, uint32_t *outOffset,
						     int *outErr);
	__attribute__((noinline)) int SumSampleSizes(uint32_t startSample, uint32_t endSample,
						     uint32_t *outTotalSize, int *outErr);
	__attribute__((noinline)) int FindChunkForSample(uint32_t sampleIdx, uint32_t *outChunkIdx,
							 uint32_t *outFirstSample,
							 uint32_t *outSamplesPerChunk,
							 uint32_t *outSampleDescIdx, int *outErr);
	int GetSampleLocation(uint32_t sampleIdx, uint32_t *outFileOffset,
			      uint32_t *outSampleSize, uint32_t *outDelta,
			      int *outErr);
	int FindSampleByTime(uint64_t targetTime, uint32_t *outSampleIdx,
			     int *outErr);
	int GetTotalDuration(uint64_t *outDuration, int *outErr);

	Mp4SttsParser *m_sttsParser;	/* +0x04 */
	Mp4StszParser *m_stszParser;	/* +0x08 */
	Mp4StscParser *m_stscParser;	/* +0x0C */
	Mp4StcoParser *m_stcoParser;	/* +0x10 */
	const Mp4SttsBox *m_sttsBox;	/* +0x14 */
	const Mp4StszBox *m_stszBox;	/* +0x18 */
	const Mp4StscBox *m_stscBox;	/* +0x1C */
	const Mp4StcoBox *m_stcoBox;	/* +0x20 */
	uint32_t m_curStscIdx;		/* +0x24 */
	uint32_t m_curFirstChunk;	/* +0x28 */
	uint32_t m_curSamplesPerChunk;	/* +0x2C */
	uint32_t m_curSampleDescIdx;	/* +0x30 */
	uint32_t m_nextFirstChunk;	/* +0x34 */
	uint32_t m_curChunkStartSample;	/* +0x38 */
	uint32_t m_curChunkIdx;		/* +0x38 */
	uint32_t m_curChunkFileOff;	/* +0x3C */
	uint32_t m_curSampleInChunk;	/* +0x40 */
	uint32_t m_curSampleFileOff;	/* +0x44 */
	uint32_t m_curSttsIdx;		/* +0x48 */
	uint32_t m_curSttsStartSample;	/* +0x4C */
	uint32_t m_curSttsCount;	/* +0x50 */
	uint32_t m_curSttsDelta;	/* +0x54 */
	uint64_t m_curSttsTime;		/* +0x58 */
	uint32_t m_cachedSampleIdx;	/* +0x60 */
};

/* Helper to validate AAC config against mdhd/soun/esds (0x81201188) */
int musicCoreMp4ValidateAudioTrack(const Mp4MdhdBox *mdhd,
				   const Mp4SounBox *soun,
				   const Mp4Mp4aBox *mp4a,
				   const Mp4EsdsBox *esds);

#endif /* MUSICCORE_MP4_SUB_H */
