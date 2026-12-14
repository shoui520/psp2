/*
 * AACPromoter (vs0:vsh/common/mms/AACPromoter.suprx): MP4/M4A/3GP/AAC metadata promoter.
 */
#ifndef META_GEN_AAC_PROMOTER_H
#define META_GEN_AAC_PROMOTER_H

#include "../music_promoter_common.h"
#include "../Mp3Promoter/mp3_promoter.h"

namespace metagen {

/* Metadata tag slot entry inside Mp4ParserBase (16 bytes) */
struct Mp4TagSlot {
	bool present;			/* +0x00 */
	uint32_t size;			/* +0x04 */
	union {
		void *ptr;
		uint32_t number;
		uint64_t durationMs;
	} value;			/* +0x08 */
};

/* MP4/ISO-BMFF box descriptor (72 bytes) */
class Mp4Box {
public:
	Mp4Box();
	virtual ~Mp4Box();

	int32_t __attribute__((noinline)) Reset();
	bool __attribute__((noinline)) TypeNotEquals(const char *fourcc) const;
	bool __attribute__((noinline)) TypeNotEqualsShifted(uint64_t packed, uint32_t shift) const;
	int32_t __attribute__((noinline)) CompareUuid(const uint32_t *uuid4) const;

	uint64_t m_size;		/* +0x08 */
	char m_type[4];			/* +0x10 */
	uint8_t m_uuid[16];		/* +0x14 */
	void *m_data;			/* +0x24 */
	uint8_t m_version;		/* +0x28 */
	uint32_t m_flags;		/* +0x2C */
	uint32_t m_headerSize;		/* +0x30 */
	uint32_t m_bytesRead;		/* +0x34 */
	uint64_t m_offset;		/* +0x38 */
	bool m_is64BitSize;		/* +0x40 */
	bool m_ownsData;		/* +0x41 */
	bool m_reservedFlag;			/* +0x42 */
};

/* Base MP4/M4A/3GP container parser (1312 bytes) */
class Mp4ParserBase : public BufferedFileReader {
public:
	Mp4ParserBase();
	virtual ~Mp4ParserBase();

	int32_t Initialize();
	void ClearTags();
	int32_t ParseBoxes();
	int32_t ParseFile();
	int32_t OpenAndParse(const char *path);
	int32_t __attribute__((noinline)) ReadBoxData(size_t size, void *dst);
	bool HasVideo() const;

	virtual int32_t ReadBoxHeader();
	virtual int32_t ReadFullBoxHeader();
	virtual int32_t SkipBox();
	virtual int32_t SeekEndOfBox();
	virtual int32_t ParseFtyp();
	virtual int32_t ParseMoov();
	virtual int32_t ParseMvhd();
	virtual int32_t ParseTrak();
	virtual int32_t ParseTkhd();
	virtual int32_t ParseUdta();
	virtual int32_t ParseMeta();
	virtual int32_t ParseIlst();
	virtual int32_t ParseMdia();
	virtual int32_t ParseMdhd();
	virtual int32_t ParseMinf();
	virtual int32_t ParseMdat();
	virtual int32_t ParseStbl();
	virtual int32_t ParseStsd();
	virtual int32_t ParseEsds();
	virtual int32_t ParseHdlr();
	virtual int32_t ParseUuid();
	virtual int32_t ParseUuidPayload();
	virtual int32_t Parse3gpTextAtom(paf::string *out);
	virtual int32_t ParseAlbm();
	virtual int32_t ParseYrrc();
	virtual int32_t ParseFree();
	virtual int32_t ParseUdtaChild();
	virtual int32_t Decode3gpText(size_t size, const void *buf, paf::string *out);
	virtual int32_t ParseEsdsDescriptor(uint8_t **inOutPtr, int32_t size, int32_t depth);
	virtual int32_t StoreRawTagSlot(size_t size, const void *data);
	virtual int32_t DefaultTagStatus();
	virtual int32_t ConvertSjisBuffer(const void *src, size_t size, char *outBuf, int32_t retVal);

	uint64_t m_reservedBeforeTags;		/* +0x040 */
	Mp4TagSlot m_slots[51];		/* +0x048..+0x377 */
	uint64_t m_reservedAfterTags;		/* +0x378 */
	Mp4Box m_box;			/* +0x380..+0x3C7 */
	int32_t m_parseMode;		/* +0x3C8 */
	MusicMetadata m_meta;		/* +0x3D0..+0x517 */
	uint32_t m_flags;		/* +0x518 */
};

/* Lightweight video-track probe subclass used by IsVideoMp4File */
class Mp4VideoChecker : public Mp4ParserBase {
public:
	Mp4VideoChecker() : Mp4ParserBase() {}
	virtual ~Mp4VideoChecker() {}
};

/* AAC/MP4 audio metadata promoter parser (1392 bytes) */
class AACPromoter : public Mp4ParserBase {
public:
	AACPromoter();
	virtual ~AACPromoter() {}

	int32_t Initialize();
	int32_t Release();
	int32_t Parse(const char *path, MusicMetadata *outMeta);
	bool HasVideoTrack() const;

	virtual int32_t ParseMdat();
	virtual int32_t ParseUuidPayload();

	int32_t m_aacReserved;		/* +0x51C */
	Mp4Box m_mdatBox;		/* +0x520..+0x567 */
	Id3TagParser *m_id3Parser;	/* +0x568 */
};

uint32_t __attribute__((noinline)) ReadU16Endian(const char *p, uint8_t bigEndian);

extern uint32_t g_mp4ParseFlags;

} /* namespace metagen */

extern "C" bool IsVideoMp4File(const char *path);

#endif /* META_GEN_AAC_PROMOTER_H */
