/*
 * musiccore_mp3_sub.h: MP3 ID3v1/v2, sync-finder, Xing/VBRI/CBR seekers,
 * and frame reader sub-parsers (3.650.011-CEX: 0x811FDBC0..0x811FF92F).
 */
#ifndef MUSICCORE_MP3_SUB_H
#define MUSICCORE_MP3_SUB_H

#include <stdint.h>
#include "musiccore_file_stream.h"

struct MusicCoreMp3FramePacket;

/* Frame header & bitstream helpers (0x811EB74C..0x811EBA6F) */
int mp3ValidateFrameHeader(uint32_t hdr, int *outReason);
int mp3GetBitRate(uint32_t hdr);
int mp3GetSampleRate(uint32_t hdr);
int mp3GetSamplesPerFrame(uint32_t hdr);
uint32_t mp3GetFrameBytes(uint32_t hdr);
int mp3SameSampleRate(uint32_t hdrA, uint32_t hdrB);
uint8_t mp3BitMask(uint8_t bits);
uint32_t mp3ReadBe32(const uint8_t *p);
uint32_t mp3ReadBe24(const uint8_t *p);
uint16_t mp3ReadBe16(const uint8_t *p);

struct Mp3FrameHeader {
	Mp3FrameHeader();				/* 0x811EB942 */
	~Mp3FrameHeader() {}
	int Parse(uint32_t rawWord);			/* 0x811EB94A */
	int GetBitRate() const;				/* 0x811EB98C */
	int GetSampleRate() const;			/* 0x811EB996 */

	uint32_t word;					/* +0x00 */
	uint8_t valid;					/* +0x04 */
	uint8_t pad[3];					/* +0x05..+0x07 */
};

struct Mp3XingHeader {
	int Parse(const void *buf);			/* 0x811EB9A0 */
	uint8_t data[16];				/* +0x00..+0x0F */
	uint8_t valid;					/* +0x10 */
	uint8_t pad[3];					/* +0x11..+0x13 */
};

struct Mp3VbriHeader {
	int Parse(const void *buf);			/* 0x811EB9E2 */
	uint32_t GetFrameCount() const;			/* 0x811EB910 */
	uint16_t GetTocEntryCount() const;		/* 0x811EB91A */
	uint16_t GetTocScale() const;			/* 0x811EB924 */
	uint16_t GetTocEntryBytes() const;		/* 0x811EB92E */
	uint16_t GetFramesPerTocEntry() const;		/* 0x811EB938 */

	uint8_t data[26];				/* +0x00..+0x19 */
	uint8_t valid;					/* +0x1A */
	uint8_t pad;					/* +0x1B */
};

struct Mp3Id3v2Header {
	Mp3Id3v2Header();				/* 0x811FE0F8 */
	~Mp3Id3v2Header() {}
	int Parse(const uint8_t *buf);			/* 0x811FE042 */
	int ParseWithFooter(const uint8_t *buf);	/* 0x811FE0FE */
	int GetTagSize() const;				/* 0x811FE018 */

	uint8_t raw[10];				/* +0x00..+0x09 */
	uint8_t valid;					/* +0x0A */
	uint8_t pad;					/* +0x0B */
};

/* vtable 0x815340C4, sizeof 0x0C */
class Mp3Id3v1Parser {
public:
	Mp3Id3v1Parser(MusicCoreFileStream *stream);	/* 0x811FDBC0 */
	virtual ~Mp3Id3v1Parser();			/* 0x811FDBD8 / 0x811FDBE6 */
	int Parse(int *outErr);				/* 0x811FDBFC */

	MusicCoreFileStream *m_stream;			/* +0x04 */
	int m_hasTag;					/* +0x08 (255=uninit, 0=no, 1=yes) */
};

/* vtable 0x815340D4, sizeof 0x2C */
class Mp3Id3v2Parser {
public:
	Mp3Id3v2Parser(MusicCoreFileStream *stream);	/* 0x811FDCC4 */
	virtual ~Mp3Id3v2Parser();			/* 0x811FDCF8 / 0x811FDD14 */
	int ParseTag(uint8_t atStart, int *outErr);	/* 0x811FDD34 */
	int HasTag() const;				/* 0x811FDED0 */
	int ProbeTag(uint8_t atStart, int *outErr);	/* 0x811FDEE0 */
	Mp3Id3v2Header *GetHeader();			/* 0x811FE00C */

	Mp3Id3v2Header m_header;			/* +0x04..+0x0F */
	int m_tagKind;					/* +0x10 (255=uninit, 1=head, 2=foot) */
	int m_headerFlags;				/* +0x14 */
	uint8_t m_flags;				/* +0x18 */
	uint8_t m_flagsPad[3];				/* +0x19..+0x1B */
	int m_tagOffset;				/* +0x1C */
	int m_headState;				/* +0x20 */
	int m_footState;				/* +0x24 */
	MusicCoreFileStream *m_stream;			/* +0x28 */
};

/* sizeof 0x04 */
class Mp3FrameSyncFinder {
public:
	Mp3FrameSyncFinder(MusicCoreFileStream *stream) : m_stream(stream) {} /* 0x811FEEC8 */
	~Mp3FrameSyncFinder() {}
	int FindSync(int startOff, int endOff, const Mp3FrameHeader *refHdr,
		     int verifyDepth, int limitSize, int *outOffset,
		     Mp3FrameHeader *outHdr, int *outDepthReached, int *outErr); /* 0x811FEECC */

	MusicCoreFileStream *m_stream;			/* +0x00 */
};

/* vtable 0x815340E4, sizeof 0x10 */
class Mp3CurFrameState {
public:
	Mp3CurFrameState();				/* 0x811FE1B4 */
	virtual ~Mp3CurFrameState();			/* 0x811FE1D8 */

	int m_curOffset;				/* +0x04 */
	Mp3FrameHeader m_curHeader;			/* +0x08..+0x0F */
};

/* vtable 0x815340F4, sizeof 0x20 */
class Mp3FirstFrameFinder {
public:
	Mp3FirstFrameFinder(MusicCoreFileStream *stream,
			    Mp3Id3v2Parser *id3v2,
			    Mp3FrameSyncFinder *sync);	/* 0x811FE1F8 */
	virtual ~Mp3FirstFrameFinder();			/* 0x811FE234 / 0x811FE252 */
	int Find(int limitSize, int *outErr);		/* 0x811FE276 */

	int m_state;					/* +0x04 (255=uninit, 0=fail, 1=ok) */
	int m_firstOffset;				/* +0x08 */
	Mp3FrameHeader m_firstHeader;			/* +0x0C..+0x13 */
	MusicCoreFileStream *m_stream;			/* +0x14 */
	Mp3Id3v2Parser *m_id3v2;			/* +0x18 */
	Mp3FrameSyncFinder *m_sync;			/* +0x1C */
};

/* vtable 0x81534184, sizeof 0x38 */
class Mp3XingParser {
public:
	Mp3XingParser(MusicCoreFileStream *stream,
		      Mp3FirstFrameFinder *first);	/* 0x811FF550 */
	virtual ~Mp3XingParser();			/* 0x811FF578 / 0x811FF598 */
	int ParseHeader(int limitSize, int *outErr);	/* 0x811FF5BC */
	int ParseToc(int limitSize, int *outErr);	/* 0x811FF706 */
	int ParseLameDelay(int limitSize, int *outErr);	/* 0x811FF7DE */
	uint16_t GetEncoderDelay(int limitSize);	/* 0x811FF8A0 */
	uint16_t GetEncoderPadding(int limitSize);	/* 0x811FF8E8 */

	int m_hdrState;					/* +0x04 */
	Mp3XingHeader m_header;				/* +0x08..+0x1B */
	int m_headerOffset;				/* +0x1C */
	int m_tocState;					/* +0x20 */
	uint8_t *m_toc;					/* +0x24 */
	MusicCoreFileStream *m_stream;			/* +0x28 */
	Mp3FirstFrameFinder *m_first;			/* +0x2C */
	int m_encoderDelay;				/* +0x30 */
	int m_encoderPadding;				/* +0x34 */
};

/* vtable 0x81534174, sizeof 0x38 */
class Mp3VbriParser {
public:
	Mp3VbriParser(MusicCoreFileStream *stream,
		      Mp3FirstFrameFinder *first);	/* 0x811FF140 */
	virtual ~Mp3VbriParser();			/* 0x811FF164 / 0x811FF184 */
	int ParseHeader(int limitSize, int *outErr);	/* 0x811FF1A8 */
	int ParseToc(int limitSize, int *outErr);	/* 0x811FF2F8 */

	int m_hdrState;					/* +0x04 */
	Mp3VbriHeader m_header;				/* +0x08..+0x23 */
	int m_headerOffset;				/* +0x24 */
	int m_tocState;					/* +0x28 */
	int *m_toc;					/* +0x2C */
	MusicCoreFileStream *m_stream;			/* +0x30 */
	Mp3FirstFrameFinder *m_first;			/* +0x34 */
};

/* vtable 0x81534104, sizeof 0x0C */
class Mp3CbrSeeker {
public:
	Mp3CbrSeeker(Mp3FirstFrameFinder *first,
		     Mp3FrameSyncFinder *sync);		/* 0x811FE5B4 */
	virtual ~Mp3CbrSeeker();			/* 0x811FE5C8 / 0x811FE5D6 */
	int Seek(uint32_t targetMs, int limitSize, int *outOffset,
		 Mp3FrameHeader *outHdr, int *outErr);	/* 0x811FE5EC */

	Mp3FirstFrameFinder *m_first;			/* +0x04 */
	Mp3FrameSyncFinder *m_sync;			/* +0x08 */
};

/* vtable 0x81534124, sizeof 0x10 */
class Mp3XingSeeker {
public:
	Mp3XingSeeker(Mp3FirstFrameFinder *first,
		      Mp3XingParser *xing,
		      Mp3FrameSyncFinder *sync);	/* 0x811FE9EC */
	virtual ~Mp3XingSeeker();			/* 0x811FEA04 / 0x811FEA12 */
	int Seek(uint32_t targetMs, int limitSize, int *outOffset,
		 Mp3FrameHeader *outHdr, int *outErr);	/* 0x811FEA28 */

	Mp3FirstFrameFinder *m_first;			/* +0x04 */
	Mp3XingParser *m_xing;				/* +0x08 */
	Mp3FrameSyncFinder *m_sync;			/* +0x0C */
};

/* vtable 0x81534114, sizeof 0x10 */
class Mp3VbriSeeker {
public:
	Mp3VbriSeeker(Mp3FirstFrameFinder *first,
		      Mp3VbriParser *vbri,
		      Mp3FrameSyncFinder *sync);	/* 0x811FE724 */
	virtual ~Mp3VbriSeeker();			/* 0x811FE73C / 0x811FE74A */
	int Seek(uint32_t targetMs, int limitSize, int *outOffset,
		 Mp3FrameHeader *outHdr, int *outErr);	/* 0x811FE760 */

	Mp3FirstFrameFinder *m_first;			/* +0x04 */
	Mp3VbriParser *m_vbri;				/* +0x08 */
	Mp3FrameSyncFinder *m_sync;			/* +0x0C */
};

/* sizeof 0x0C */
class Mp3SeekerMux {
public:
	Mp3SeekerMux(Mp3CbrSeeker *cbr, Mp3XingSeeker *xing,
		     Mp3VbriSeeker *vbri);		/* 0x811FE4B4 */
	~Mp3SeekerMux() {}
	int Seek(uint32_t targetMs, int limitSize, int *outOffset,
		 Mp3FrameHeader *outHdr, uint8_t *outAtEnd, int *outErr); /* 0x811FE4BC */

	Mp3CbrSeeker *m_cbr;				/* +0x00 */
	Mp3XingSeeker *m_xing;				/* +0x04 */
	Mp3VbriSeeker *m_vbri;				/* +0x08 */
};

/* vtable 0x81534164, sizeof 0x08 */
class Mp3NextFrameFinder {
public:
	Mp3NextFrameFinder(Mp3FrameSyncFinder *sync);	/* 0x811FEDD4 */
	virtual ~Mp3NextFrameFinder();			/* 0x811FEDE8 / 0x811FEDF6 */
	int FindNext(const Mp3CurFrameState *cur, int limitSize,
		     int *outOffset, Mp3FrameHeader *outHdr,
		     int *outDepthReached, int *outErr); /* 0x811FEE0C */

	Mp3FrameSyncFinder *m_sync;			/* +0x04 */
};

/* vtable 0x81534134, sizeof 0x08 */
class Mp3FrameDataReader {
public:
	Mp3FrameDataReader(MusicCoreFileStream *stream); /* 0x811FECD0 */
	virtual ~Mp3FrameDataReader();			/* 0x811FECE4 / 0x811FECF2 */
	int Read(int offset, uint32_t frameBytes, uint16_t sampleRate,
		 uint16_t samplesPerFrame, uint8_t mpegVer, uint8_t chMode,
		 MusicCoreMp3FramePacket *outPkt, int *outErr); /* 0x811FED08 */

	MusicCoreFileStream *m_stream;			/* +0x04 */
};

#endif /* MUSICCORE_MP3_SUB_H */
