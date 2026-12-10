/*
 * SceJpegPromoter (vs0:vsh/common/mms/jpeg_promoter.suprx): JPEG / EXIF / GPS /
 * IPTC / MakerNote and MPO multi-picture metadata promoter.
 */
#include "../photo_promoter.h"
#include <module/module.h>
#include <common/char_encoding.h>
#include <rtc/rtc.h>
#include "../../../photo_makernote/photo_makernote.h"
#include "../../../mpo/mpo.h"

namespace metagen {

static inline uint16_t SwapU16(uint16_t v)
{
	return (uint16_t)((v << 8) | (v >> 8));
}

static inline uint32_t SwapU32(uint32_t v)
{
	return ((v & 0x000000FFu) << 24) |
	       ((v & 0x0000FF00u) << 8) |
	       ((v & 0x00FF0000u) >> 8) |
	       ((v & 0xFF000000u) >> 24);
}

static const PhotoColumnMapEntry kJpegColumnMap[56] = {
	{ PHOTO_F_TITLE,			PHOTO_TABLE_VPCONTENT,  0 },
	{ PHOTO_F_GENRE_TYPE,			PHOTO_TABLE_VPCONTENT,  1 },
	{ PHOTO_F_DURATION,			PHOTO_TABLE_VPCONTENT,  2 },
	{ 23,					PHOTO_TABLE_VPCONTENT,  3 },
	{ 57,					PHOTO_TABLE_VPCONTENT,  3 },
	{ 24,					PHOTO_TABLE_VPCONTENT,  3 },
	{ 90,					PHOTO_TABLE_VPCONTENT,  3 },
	{ 77,					PHOTO_TABLE_VPCONTENT,  4 },
	{ PHOTO_F_CREATED_TIME,			PHOTO_TABLE_VPCONTENT,  4 },
	{ PHOTO_F_LAST_UPDATED_TIME,		PHOTO_TABLE_VPCONTENT,  5 },
	{ PHOTO_F_IMPORTED_TIME,		PHOTO_TABLE_VPCONTENT,  6 },
	{ PHOTO_F_SIZE,				PHOTO_TABLE_VPCONTENT,  7 },
	{ PHOTO_F_CONTENT_TYPE,			PHOTO_TABLE_VPCONTENT,  8 },
	{ PHOTO_F_CONTAINER_TYPE,		PHOTO_TABLE_VPCONTENT,  9 },
	{ PHOTO_F_APPLI_TITLE,			PHOTO_TABLE_VPCONTENT, 12 },
	{ PHOTO_F_APPLI_TITLE_ID,		PHOTO_TABLE_VPCONTENT, 13 },
	{ PHOTO_F_APPLI_CONTENT_ID,		PHOTO_TABLE_VPCONTENT, 14 },
	{ PHOTO_F_APPLI_DESCRIPTION,		PHOTO_TABLE_VPCONTENT, 15 },
	{ PHOTO_F_CONTENT_PATH,			PHOTO_TABLE_VPCONTENT, 10 },
	{ PHOTO_F_CONTENT_PATH_EXT,		PHOTO_TABLE_VPCONTENT, 11 },
	{ 64,					PHOTO_TABLE_VPCONTENT, 16 },
	{ PHOTO_F_STATUS,			PHOTO_TABLE_VPCONTENT, 17 },
	{ 48,					PHOTO_TABLE_VPCONTENT, 19 },
	{ 49,					PHOTO_TABLE_VPCONTENT, 20 },
	{ 53,					PHOTO_TABLE_VPCONTENT, 19 },
	{ 54,					PHOTO_TABLE_VPCONTENT, 20 },
	{ PHOTO_F_ORIENTATION_TYPE,		PHOTO_TABLE_VPCONTENT, 21 },
	{ 94,					PHOTO_TABLE_VPCONTENT, 22 },
	{ PHOTO_F_APPLI_TITLE_FOR_SORT,		PHOTO_TABLE_VPCONTENT, 23 },
	{ PHOTO_F_CREATED_LOCAL_TIME_MONTH,	PHOTO_TABLE_VPCONTENT, 24 },
	{ PHOTO_F_SUPPORTED_VERSION,		PHOTO_TABLE_VPCONTENT, 25 },
	{ PHOTO_F_CODEC_TYPE,			PHOTO_TABLE_PHOTO,      0 },
	{ PHOTO_F_PHOTO_GPS_ID,			PHOTO_TABLE_PHOTO,      2 },
	{ PHOTO_F_PHOTO_BASE_ID,		PHOTO_TABLE_PHOTO,      3 },
	{ 76,					PHOTO_TABLE_PHOTO,      4 },
	{ 96,					PHOTO_TABLE_PHOTO,      5 },
	{ 97,					PHOTO_TABLE_PHOTO,      6 },
	{ 98,					PHOTO_TABLE_PHOTO,      7 },
	{ PHOTO_F_GPS_CONTENT_ID,		PHOTO_TABLE_GPS,        0 },
	{ PHOTO_F_LATITUDE,			PHOTO_TABLE_GPS,        1 },
	{ PHOTO_F_LONGITUDE,			PHOTO_TABLE_GPS,        2 },
	{ PHOTO_F_ALTITUDE,			PHOTO_TABLE_GPS,        3 },
	{ 95,					PHOTO_TABLE_GPS,        4 },
	{ 31,					PHOTO_TABLE_GPS,        5 },
	{ 32,					PHOTO_TABLE_GPS,        6 },
	{ 33,					PHOTO_TABLE_GPS,        7 },
	{ PHOTO_F_ICON_CONTENT_ID,		PHOTO_TABLE_ICON,       0 },
	{ PHOTO_F_ICON_CONTENT_TABLE_TYPE,	PHOTO_TABLE_ICON,       1 },
	{ PHOTO_F_ICON_DATA_TYPE,		PHOTO_TABLE_ICON,       5 },
	{ PHOTO_F_ICON_WIDTH,			PHOTO_TABLE_ICON,       3 },
	{ PHOTO_F_ICON_HEIGHT,			PHOTO_TABLE_ICON,       4 },
	{ PHOTO_F_ICON_PATH,			PHOTO_TABLE_ICON,       2 },
	{ PHOTO_F_ICON_SIZE,			PHOTO_TABLE_ICON,       7 },
	{ PHOTO_F_ICON_DATA,			PHOTO_TABLE_ICON,       9 },
	{ PHOTO_F_ICON_CODEC_TYPE,		PHOTO_TABLE_ICON,       8 },
	{ PHOTO_F_ICON_ASPECT_RATIO,		PHOTO_TABLE_ICON,      10 }
};

static const uint32_t kTiffTypeSizes[13] = {
	0, 1, 1, 2, 4, 8, 1, 1, 2, 4, 8, 4, 8
};

static const char *kResUnitInch = "pixel/inch";
static const char *kResUnitCm = "pixel/cm";
static const char *kResUnitReserved = "reserved";

struct TiffTagEntry {
	uint16_t tag;		/* +0x00 */
	uint16_t type;		/* +0x02 */
	uint32_t count;		/* +0x04 */
	uint32_t inlineVal;	/* +0x08 */
	uint32_t valueOffset;	/* +0x0C */
	uint32_t byteSize;	/* +0x10 */
	uint8_t rawEntry[12];	/* +0x14 */
	int64_t fileOffset;	/* +0x20 */
};

#pragma pack(push, 1)
struct TiffIfdEntryRaw {
	uint16_t tag;
	uint16_t type;
	uint32_t count;
	union {
		uint32_t valueOrOffset;
		uint16_t inlineU16;
		uint8_t inlineBytes[4];
	} val;
};

struct JpegSofHeader {
	uint8_t precision;
	uint16_t height;
	uint16_t width;
	uint8_t numComponents;
};

struct JpegSofComponent {
	uint8_t componentId;
	uint8_t samplingFactors;
	uint8_t quantTableId;
};

struct IptcRecordHeader {
	uint8_t tagMarker;
	uint8_t recordNum;
	uint8_t datasetNum;
	uint16_t dataSize;
};
#pragma pack(pop)

class TiffIfdParser : public PhotoPromoter {
public:
	__attribute__((noinline)) TiffIfdParser();
	virtual ~TiffIfdParser();

	virtual int OnIfdsComplete() { return 0; }
	virtual int OnTag(uint16_t tag) { (void)tag; return 0; }

	__attribute__((noinline)) int InitTiff(PromoterFileContext *fileCtx, int fieldCount, int codecType);
	__attribute__((noinline)) int TermTiff();
	__attribute__((noinline)) int ParseTiffHeader();
	__attribute__((noinline)) int ParseIfd(int ifdKind);
	__attribute__((noinline)) int ParseAllIfds(int startKind, int *outHeaderErr);
	__attribute__((noinline)) int ReadTagData(void *buf, uint32_t size, uint32_t *outRead);

protected:
	uint32_t m_nextIfdOffset;	/* +0x58 */
	uint16_t m_entryCount;		/* +0x5C */
	uint32_t m_ifdBytes;		/* +0x60 */
	int32_t m_ifdKind;		/* +0x64 */
	uint32_t m_curIfdOffset;	/* +0x68 */
	int32_t m_byteOrder;		/* +0x6C: 1=MM (BE), 2=II (LE) */
	TiffTagEntry m_tag;		/* +0x70..+0x97 */
	int32_t m_ifdCount;		/* +0x98 */
	int64_t m_tiffBaseOffset;	/* +0xA0 */
};

struct JpegSegment {
	uint16_t marker;	/* +0x00 */
	int64_t pos;		/* +0x08 */
	uint32_t len;		/* +0x10 */
};

class JpegParserBase : public TiffIfdParser {
public:
	__attribute__((noinline)) JpegParserBase();
	virtual ~JpegParserBase();

	virtual int OnIfdsComplete();
	virtual int OnTag(uint16_t tag);
	virtual int OnUnhandledTag(uint16_t tag) { (void)tag; return 0; }

	__attribute__((noinline)) int InitJpeg(PromoterFileContext *fileCtx, int codecType);
	__attribute__((noinline)) int TermJpeg();
	__attribute__((noinline)) int ParseJpegStream(int32_t offset, int32_t size);
	__attribute__((noinline)) int ParseCom();
	__attribute__((noinline)) int ParseSof(int kind);
	__attribute__((noinline)) int ParseApp13Iptc();
	__attribute__((noinline)) int ParseExifThumbSof();
	__attribute__((noinline)) int PickDescriptionField();
	__attribute__((noinline)) int ValidateExifDateTime(int fieldId);
	__attribute__((noinline)) int HasExifDateTime();
	__attribute__((noinline)) double ParseDmsToDegrees(uint32_t *dms, bool positive);
	__attribute__((noinline)) int ParseMakerNote();

protected:
	int32_t m_jpegState;		/* +0xA8 */
	JpegSegment m_seg;		/* +0xB0..+0xC7 (24B, 8B aligned) */
	JpegSegment m_thumbSeg;		/* +0xC8..+0xDF (24B, 8B aligned) */
	uint32_t m_flags;		/* +0xE0: bit 0=SOF2, bit 2=Exif */
	uint32_t m_exifIfdOffset;	/* +0xE4 */
	uint32_t m_gpsIfdOffset;	/* +0xE8 */
	uint8_t m_parsedExif;		/* +0xEC */
	uint8_t m_parsedGps;		/* +0xED */
	uint32_t m_sofCount;		/* +0xF0 */
	uint8_t m_numComponents;	/* +0xF4 */
	uint32_t m_app2Type;		/* +0xF8 */
};

class JpegPromoter : public JpegParserBase {
public:
	__attribute__((noinline)) JpegPromoter(int codecId);
	virtual ~JpegPromoter();

	virtual int ParseHeader();
	virtual bool ValidateDimensions();
	virtual int FillTableFields();
	virtual int EmitColumn(int fieldId, int *outErr, bool isKey);

	__attribute__((noinline)) int Init(DbContext *dbCtx, PromoterFileContext *fileCtx);
	__attribute__((noinline)) int Term(DbContext *dbCtx);

protected:
	paf::thread::Mutex m_mutex;	/* +0x100 */
	int32_t m_codecId;		/* +0x120 */
};

class MpoPromoter : public JpegPromoter {
public:
	__attribute__((noinline)) MpoPromoter(int codecId);
	virtual ~MpoPromoter();

	virtual int ParseHeader();
	virtual bool ValidateDimensions();
	virtual int FillTableFields();

	__attribute__((noinline)) bool IsSonyMpo(MpoHandle *mpo);
	static void *MpoAlloc(size_t size, void *arg);
	static int MpoFree(void *ptr, void *arg);

private:
	paf::thread::Mutex m_mpoMutex;	/* +0x128 */
};

/* ---------- TiffIfdParser ---------- */

TiffIfdParser::TiffIfdParser()
	: PhotoPromoter(),
	  m_nextIfdOffset(0),
	  m_entryCount(0),
	  m_ifdBytes(0),
	  m_ifdKind(0),
	  m_curIfdOffset(0),
	  m_byteOrder(0),
	  m_ifdCount(0),
	  m_tiffBaseOffset(0)
{
	sce_paf_memset(&m_tag, 0, sizeof(m_tag));
}

TiffIfdParser::~TiffIfdParser()
{
	TermTiff();
}

int TiffIfdParser::InitTiff(PromoterFileContext *fileCtx, int fieldCount, int codecType)
{
	return AllocFields(fileCtx, fieldCount, codecType);
}

int TiffIfdParser::TermTiff()
{
	return ResetFields();
}

int TiffIfdParser::ParseTiffHeader()
{
	if (m_reader == NULL)
		return (int)0x80103F02;

	struct {
		char bo[2];
		uint8_t magic[2];
		uint32_t firstIfd;
	} hdr;

	if (m_reader->Read(8, &hdr) <= 0)
		return (int)0x80103F02;

	uint16_t magicVal;
	uint8_t magicLo;
	if (hdr.bo[0] == 'I' && hdr.bo[1] == 'I') {
		magicVal = (uint16_t)(hdr.magic[0] + (hdr.magic[1] << 8));
		magicLo = hdr.magic[0];
		m_byteOrder = 2;
	} else if (hdr.bo[0] == 'M' && hdr.bo[1] == 'M') {
		magicVal = (uint16_t)((hdr.magic[0] << 8) + hdr.magic[1]);
		magicLo = hdr.magic[1];
		m_byteOrder = 1;
	} else {
		return (int)0x80103F02;
	}

	if (magicVal != 42 && (uint16_t)magicLo != 42)
		return (int)0x80103F02;

	uint32_t firstIfd = hdr.firstIfd;
	if (m_byteOrder == 1)
		firstIfd = SwapU32(firstIfd);
	m_curIfdOffset = firstIfd;
	return 0;
}

int TiffIfdParser::ParseIfd(int ifdKind)
{
	if (m_curIfdOffset == 0 || m_reader == NULL)
		return (int)0x80103F02;

	if (m_reader->Seek(m_tiffBaseOffset + (int64_t)m_curIfdOffset, true) != 0)
		return (int)0x80103F02;

	m_ifdKind = ifdKind;

	uint16_t count = 0;
	int rd = m_reader->Read(2, &count);
	if (m_byteOrder == 1)
		count = SwapU16(count);
	if (rd <= 0)
		return (int)0x80103F02;

	m_entryCount = count;
	m_ifdBytes = (uint32_t)count * 12u + 6u;

	int64_t afterCountPos = m_reader->GetPos();
	if (m_reader->Seek(m_tiffBaseOffset + (int64_t)m_curIfdOffset, true) != 0)
		return (int)0x80103F02;
	if (m_reader->Seek(afterCountPos, true) != 0)
		return (int)0x80103F02;

	uint32_t bodyBytes = m_ifdBytes - 2u;
	uint8_t *buf = (uint8_t *)sce_paf_malloc(bodyBytes);
	if (buf == NULL)
		return (int)0x80103F17;

	int nread = m_reader->Read(bodyBytes, buf);
	if (nread <= 0 || (uint32_t)nread != bodyBytes) {
		sce_paf_free(buf);
		return (int)0x80103F02;
	}

	const TiffIfdEntryRaw *entries = (const TiffIfdEntryRaw *)(const void *)buf;
	const uint32_t *nextIfdPtr = (const uint32_t *)(const void *)(entries + m_entryCount);
	uint32_t nextOff = *nextIfdPtr;
	if (m_byteOrder == 1)
		nextOff = SwapU32(nextOff);
	m_nextIfdOffset = nextOff;
	m_curIfdOffset = nextOff;

	int ret = 0;
	for (int i = 0; i < (int)m_entryCount; ++i) {
		const TiffIfdEntryRaw *ent = &entries[i];
		sce_paf_memset(&m_tag, 0, sizeof(m_tag));
		m_tag.fileOffset = afterCountPos + (int64_t)(i * 12);

		uint16_t tag = ent->tag;
		uint16_t type = ent->type;
		if (m_byteOrder == 1) {
			tag = SwapU16(tag);
			type = SwapU16(type);
		}
		m_tag.tag = tag;
		m_tag.type = type;

		if (type == 0 || type > 12)
			continue;

		uint32_t cnt = ent->count;
		if (m_byteOrder == 1)
			cnt = SwapU32(cnt);
		m_tag.count = cnt;

		uint32_t totalBytes = kTiffTypeSizes[type] * cnt;
		m_tag.byteSize = totalBytes;
		sce_paf_memcpy(m_tag.rawEntry, ent, sizeof(TiffIfdEntryRaw));

		if ((int64_t)totalBytes > m_reader->GetFileSize()) {
			ret = (int)0x80103F02;
			break;
		}
		if (m_nextIfdOffset != 0 && totalBytes > m_nextIfdOffset) {
			ret = (int)0x80103F02;
			break;
		}

		if (totalBytes <= 4) {
			switch (m_tag.type) {
			case 1:
			case 2:
			case 6:
			case 7:
				sce_paf_memcpy(&m_tag.inlineVal, ent->val.inlineBytes, totalBytes);
				ret = OnTag(m_tag.tag);
				break;
			case 3: {
				uint16_t v = ent->val.inlineU16;
				if (m_byteOrder == 1)
					v = SwapU16(v);
				m_tag.inlineVal = v;
				ret = OnTag(m_tag.tag);
				break;
			}
			case 4:
			case 11: {
				uint32_t v = ent->val.valueOrOffset;
				if (m_byteOrder == 1)
					v = SwapU32(v);
				m_tag.inlineVal = v;
				ret = OnTag(m_tag.tag);
				break;
			}
			default:
				ret = OnTag(m_tag.tag);
				break;
			}
		} else {
			uint32_t off = ent->val.valueOrOffset;
			if (m_byteOrder == 1)
				off = SwapU32(off);
			m_tag.valueOffset = off;
			ret = OnTag(m_tag.tag);
		}
		if (ret != 0)
			break;
	}

	sce_paf_free(buf);
	return ret;
}

int TiffIfdParser::ParseAllIfds(int startKind, int *outHeaderErr)
{
	m_tiffBaseOffset = m_reader->GetPos();
	*outHeaderErr = 0;

	int ret = ParseTiffHeader();
	if (ret != 0) {
		*outHeaderErr = 1;
		return ret;
	}

	int kind = startKind;
	do {
		if (ParseIfd(kind) != 0)
			break;
		++m_ifdCount;
		if (m_ifdCount > 20)
			break;
		if (kind == 1 && m_ifdCount == 1)
			kind = 2;
	} while (m_curIfdOffset != 0);

	return OnIfdsComplete();
}

int TiffIfdParser::ReadTagData(void *buf, uint32_t size, uint32_t *outRead)
{
	if (buf == NULL)
		return (int)0x80103F01;

	uint32_t toRead = size;
	if (toRead > 0x2000)
		toRead = 0x2000;

	if (m_reader->Seek(m_tiffBaseOffset + (int64_t)m_tag.valueOffset, true) != 0)
		return (int)0x80103F02;

	int n = m_reader->Read(toRead, buf);
	if (n <= 0)
		return (int)0x80103F02;

	if (outRead != NULL)
		*outRead = (uint32_t)n;
	return 0;
}

/* ---------- JpegParserBase ---------- */

JpegParserBase::JpegParserBase()
	: TiffIfdParser(),
	  m_jpegState(0),
	  m_flags(0),
	  m_exifIfdOffset(0),
	  m_gpsIfdOffset(0),
	  m_parsedExif(0),
	  m_parsedGps(0),
	  m_sofCount(0),
	  m_numComponents(0),
	  m_app2Type(0)
{
}

JpegParserBase::~JpegParserBase()
{
	TermJpeg();
}

int JpegParserBase::InitJpeg(PromoterFileContext *fileCtx, int codecType)
{
	return InitTiff(fileCtx, 99, codecType);
}

int JpegParserBase::TermJpeg()
{
	return TermTiff();
}

int JpegParserBase::ParseCom()
{
	int32_t len = (int32_t)m_seg.len - 2;
	if (len > 0x2000)
		len = 0x2000;

	char *buf = (char *)sce_paf_malloc((SceSize)len);
	if (buf == NULL)
		return (int)0x80103F17;

	sce_paf_memset(buf, 0, (SceSize)len);
	int n = m_reader->Read((size_t)len, buf);
	if (n > 0 && n <= len) {
		m_fields[24].allocBuf = buf;
		m_fields[24].valid = true;
		m_fields[24].type = PHOTO_FIELD_STRING;
		m_fields[24].count = 1;
		m_fields[24].strPtr = buf;
		m_fields[24].strLen = (SceSize)len;
		return 0;
	}

	sce_paf_free(buf);
	return (int)0x80103F02;
}

int JpegParserBase::ParseSof(int kind)
{
	SceSize len;
	int wField, hField, flagField, codecField;
	int subField = 99;

	switch (kind) {
	case 17:
		len = m_thumbSeg.len;
		wField = 72;
		hField = 73;
		flagField = 99;
		codecField = 71;
		break;
	case 0xFFC0:
		len = m_seg.len;
		wField = 48;
		hField = 49;
		flagField = 50;
		codecField = 47;
		subField = 51;
		break;
	case 0xFFC2:
		len = m_seg.len;
		m_flags |= 1u;
		wField = 53;
		hField = 54;
		flagField = 55;
		codecField = 52;
		subField = 56;
		break;
	default:
		return (int)0x80103F01;
	}

	uint8_t *buf = (uint8_t *)sce_paf_malloc(len);
	if (buf == NULL)
		return (int)0x80103F17;

	if (m_reader->Read(len, buf) <= 0) {
		sce_paf_free(buf);
		return (int)0x80103F02;
	}

	const JpegSofHeader *sof = (const JpegSofHeader *)(const void *)buf;
	uint16_t height = SwapU16(sof->height);
	uint16_t width = SwapU16(sof->width);
	uint8_t comps = sof->numComponents;
	m_numComponents = comps;

	uint8_t lumaSampling = 0, cbSampling = 0, crSampling = 0;
	if (comps == 3) {
		const JpegSofComponent *comp = (const JpegSofComponent *)(const void *)(sof + 1);
		lumaSampling = comp[0].samplingFactors;
		cbSampling = comp[1].samplingFactors;
		crSampling = comp[2].samplingFactors;
	}

	m_fields[wField].valid = true;
	m_fields[wField].intVal = (int32_t)width;
	m_fields[wField].type = PHOTO_FIELD_INT32;
	m_fields[wField].count = 1;

	m_fields[hField].valid = true;
	m_fields[hField].intVal = (int32_t)height;
	m_fields[hField].type = PHOTO_FIELD_INT32;
	m_fields[hField].count = 1;

	if (flagField != 99) {
		m_fields[flagField].valid = true;
		m_fields[flagField].intVal = 1;
		m_fields[flagField].type = PHOTO_FIELD_INT32;
		m_fields[flagField].count = 1;
	}

	m_fields[codecField].valid = true;
	m_fields[codecField].type = PHOTO_FIELD_INT32;
	m_fields[codecField].intVal = PHOTO_CODEC_JPEG;
	m_fields[codecField].count = 1;

	if (subField != 99) {
		if (lumaSampling == 0x11 && cbSampling == 0x11 && crSampling == 0x11) {
			m_fields[subField].valid = true;
			m_fields[subField].intVal = 1;
			m_fields[subField].type = PHOTO_FIELD_INT32;
			m_fields[subField].count = 1;
		} else if (lumaSampling == 0x21 && cbSampling == 0x11 && crSampling == 0x11) {
			m_fields[subField].valid = true;
			m_fields[subField].intVal = 2;
			m_fields[subField].type = PHOTO_FIELD_INT32;
			m_fields[subField].count = 1;
		} else if (lumaSampling == 0x22 && cbSampling == 0x11 && crSampling == 0x11) {
			m_fields[subField].valid = true;
			m_fields[subField].intVal = 3;
			m_fields[subField].type = PHOTO_FIELD_INT32;
			m_fields[subField].count = 1;
		} else if (lumaSampling == 0x41 && cbSampling == 0x11 && crSampling == 0x11) {
			m_fields[subField].valid = true;
			m_fields[subField].intVal = 4;
			m_fields[subField].type = PHOTO_FIELD_INT32;
			m_fields[subField].count = 1;
		}
	}

	sce_paf_free(buf);
	return 0;
}

int JpegParserBase::ParseApp13Iptc()
{
	int ret = 0;
	SceSize len = m_seg.len - 2;
	if (len > 0x2000)
		len = 0x2000;

	char *buf = (char *)sce_paf_malloc(len);
	if (buf == NULL)
		return (int)0x80103F17;

	if (m_reader->Read(len, buf) <= 0) {
		sce_paf_free(buf);
		return (int)0x80103F02;
	}

	if (len > 5) {
		SceSize pos = 0;
		char *p = buf;
		while (pos + 5 < len) {
			const IptcRecordHeader *rec = (const IptcRecordHeader *)(const void *)p;
			if (rec->tagMarker == 28) {
				uint16_t recLen = SwapU16(rec->dataSize);
				if (recLen != 0) {
					if (recLen > 2000)
						break;
					if (rec->recordNum == 2 && rec->datasetNum == 120) {
						char *caption = p + 5;
						if (caption + recLen <= buf + len) {
							if (m_fields[23].AllocBuffer((SceSize)recLen + 1) != 0) {
								return (int)0x80103F17;
							}
							sce_paf_memcpy(m_fields[23].allocBuf, caption, recLen);
							m_fields[23].strPtr = (char *)m_fields[23].allocBuf;
							m_fields[23].strLen = sce_paf_strlen(m_fields[23].strPtr);
							m_fields[23].valid = true;
							m_fields[23].type = PHOTO_FIELD_STRING;
							m_fields[23].count = 1;
						}
						break;
					}
					pos += recLen;
					p += recLen;
					continue;
				}
			}
			++p;
			++pos;
		}
	}

	sce_paf_free(buf);
	return ret;
}

int JpegParserBase::ParseExifThumbSof()
{
	if (!m_fields[69].valid || !m_fields[70].valid || m_fields[69].intVal <= 0)
		return 0;

	if (m_reader->Seek((int64_t)m_fields[69].intVal, true) != 0)
		return (int)0x80103F02;

	uint8_t hdr[6] = { 0, 0, 0, 0, 0, 0 };
	if (m_reader->Read(6, hdr) != 6)
		return (int)0x80103F02;

	uint16_t soi = (uint16_t)((hdr[0] << 8) | hdr[1]);
	uint16_t marker = (uint16_t)((hdr[2] << 8) | hdr[3]);
	uint16_t segLen = (uint16_t)((hdr[4] << 8) | hdr[5]);
	if (soi != 0xFFD8)
		return (int)0x80103F02;

	int32_t nextPos = m_fields[69].intVal + (int32_t)segLen + 4;
	while (nextPos < m_fields[69].intVal + m_fields[70].intVal) {
		if (marker == 0xFFC0) {
			m_thumbSeg.marker = marker;
			m_thumbSeg.len = segLen;
			return ParseSof(17);
		}
		if (m_reader->Seek((int64_t)nextPos, true) != 0)
			return (int)0x80103F02;
		if (m_reader->Read(4, hdr) != 4)
			return (int)0x80103F02;
		marker = (uint16_t)((hdr[0] << 8) | hdr[1]);
		segLen = (uint16_t)((hdr[2] << 8) | hdr[3]);
		nextPos += (int32_t)segLen + 2;
	}
	return 0;
}

int JpegParserBase::ParseJpegStream(int32_t offset, int32_t size)
{
	m_reader->InitFileSize((int64_t)(offset + size));
	if (m_reader->Seek((int64_t)offset, true) != 0)
		return (int)0x80103F02;

	uint16_t soi = 0;
	if (m_reader->Read(2, &soi) <= 0)
		return (int)0x80103F02;
	soi = SwapU16(soi);
	if (soi != 0xFFD8)
		return (int)0x80103F02;

	m_seg.marker = soi;
	m_seg.pos = 2;
	m_seg.len = 0;

	int err = 0;
	bool hitSos = false;
	bool hitEoi = false;

	do {
		sce_paf_memset(&m_seg, 0, sizeof(m_seg));
		uint8_t mBytes[2];
		if (m_reader->Read(2, mBytes) != 2) {
			err = (int)0x80103F02;
			break;
		}
		uint16_t marker = (uint16_t)((mBytes[0] << 8) | mBytes[1]);
		m_seg.marker = marker;

		int64_t curPos = m_reader->GetPos();
		if (curPos + 2 > m_reader->GetFileSize()) {
			err = (int)0x80103F02;
			break;
		}

		if (marker != 0xFFD8 && marker != 0xFFD9) {
			m_seg.pos = curPos;
			if (m_reader->Read(2, mBytes) != 2) {
				err = (int)0x80103F02;
				break;
			}
			uint32_t segLen = (uint32_t)((mBytes[0] << 8) | mBytes[1]);
			m_seg.len = segLen;
			if (segLen < 2) {
				err = (int)0x80103F02;
				break;
			}
			int64_t bodyPos = m_seg.pos + 2;
			if (bodyPos != m_reader->GetPos()) {
				if (m_reader->Seek(bodyPos, true) != 0) {
					err = (int)0x80103F02;
					break;
				}
			}
		}

		switch (marker) {
		case 0xFFC0:
		case 0xFFC2:
			++m_sofCount;
			err = ParseSof(marker);
			break;
		case 0xFFC1:
		case 0xFFC3:
		case 0xFFC5:
		case 0xFFC6:
		case 0xFFC7:
		case 0xFFC9:
		case 0xFFCA:
		case 0xFFCB:
		case 0xFFCC:
		case 0xFFCD:
		case 0xFFCE:
			++m_sofCount;
			break;
		case 0xFFD0:
		case 0xFFD1:
		case 0xFFD2:
		case 0xFFD3:
		case 0xFFD4:
		case 0xFFD5:
		case 0xFFD6:
		case 0xFFD7:
		case 0xFFD8:
			break;
		case 0xFFD9:
			hitEoi = true;
			break;
		case 0xFFDA:
			hitSos = true;
			break;
		case 0xFFE0:
			break;
		case 0xFFE1:
			if (m_seg.len <= 0xFFFF && m_parsedExif != 1) {
				char exifHdr[6];
				m_reader->Read(6, exifHdr);
				if (sce_paf_strncmp(exifHdr, "Exif", 4) == 0) {
					int headerErr = 0;
					err = ParseAllIfds(1, &headerErr);
					if (err == 0) {
						m_flags |= 4u;
						ParseExifThumbSof();
						m_parsedExif = 1;
					} else if (err == (int)0x80103F02 && headerErr == 1) {
						err = 0;
					}
				}
			}
			break;
		case 0xFFE2: {
			m_app2Type = 2;
			uint32_t dataLen = m_seg.len - 2;
			void *buf = sce_paf_malloc(dataLen);
			if (buf != NULL) {
				if (m_reader->Read(dataLen, buf) > 0) {
					if (sce_paf_memcmp(buf, "ICC_PROFILE", 12) == 0)
						m_app2Type = 4;
				}
				sce_paf_free(buf);
			} else {
				m_reader->Seek((int64_t)dataLen, false);
			}
			err = 0;
			break;
		}
		case 0xFFED:
			err = ParseApp13Iptc();
			break;
		case 0xFFEE:
			err = 0;
			break;
		case 0xFFFE:
			if (!m_fields[24].valid)
				err = ParseCom();
			break;
		default:
			break;
		}

		if (m_reader->Seek(curPos + (int64_t)m_seg.len, true) != 0) {
			err = (int)0x80103F02;
			break;
		}
	} while (!hitEoi && !hitSos && err == 0);

	return err;
}

int JpegParserBase::PickDescriptionField()
{
	if (m_fields[23].valid)
		return 23;
	if (m_fields[57].valid)
		return 57;
	if (m_fields[24].valid)
		return 24;
	if (m_fields[90].valid)
		return 90;
	return 99;
}

int JpegParserBase::ValidateExifDateTime(int fieldId)
{
	if (!m_fields[fieldId].valid)
		return 0;

	int ok = 0;
	if (m_fields[fieldId].strLen == 19) {
		char inBuf[64];
		sce_paf_memset(inBuf, 0, sizeof(inBuf));
		paf::rtc::Tick localTick = { 0 };
		paf::rtc::Tick utcTick = { 0 };

		const char *src = m_fields[fieldId].strPtr;
		int i = 0;
		for (; i < 19; ++i) {
			char c = src[i];
			if ((c < '0' || c > '9') && c != ':' && c != '-' && c != 'T')
				break;
			inBuf[i] = c;
		}
		if (i == 19) {
			inBuf[19] = 'Z';
			inBuf[20] = '\0';
			if (paf::rtc::ParseRFC3339(&localTick, inBuf) == 0 &&
			    paf::rtc::ConvertLocalTimeToUtc(&localTick, &utcTick) == 0) {
				char outBuf[64];
				sce_paf_memset(outBuf, 0, sizeof(outBuf));
				if (paf::rtc::FormatRFC3339(outBuf, &utcTick, 0) == 0) {
					outBuf[63] = '\0';
					for (size_t j = 0; j < sce_paf_strlen(outBuf); ++j) {
						if (outBuf[j] == '.')
							outBuf[j] = '\0';
					}
					SetStringField(fieldId, outBuf);
					ok = 1;
				}
			}
		}
	}

	if (!ok)
		m_fields[fieldId].FreeBuffer();
	return ok;
}

int JpegParserBase::HasExifDateTime()
{
	if (m_fields[77].valid)
		return ValidateExifDateTime(77);
	return 0;
}

int JpegParserBase::OnIfdsComplete()
{
	int ret = 0;
	uint32_t savedCur = m_curIfdOffset;

	if (m_exifIfdOffset != 0 &&
	    m_tiffBaseOffset + (int64_t)m_exifIfdOffset < m_seg.pos + (int64_t)m_seg.len) {
		m_curIfdOffset = m_exifIfdOffset;
		ret = ParseIfd(3);
		if (ret == (int)0x80103F17)
			return ret;
	}

	if (m_gpsIfdOffset != 0 &&
	    m_tiffBaseOffset + (int64_t)m_gpsIfdOffset < m_seg.pos + (int64_t)m_seg.len) {
		m_curIfdOffset = m_gpsIfdOffset;
		ret = ParseIfd(4);
		if (ret == (int)0x80103F17)
			return ret;
	}

	if (m_curIfdOffset != savedCur)
		m_curIfdOffset = savedCur;
	return ret;
}

double JpegParserBase::ParseDmsToDegrees(uint32_t *dms, bool positive)
{
	double sign = positive ? 1.0 : -1.0;

	if (m_byteOrder == 1) {
		for (int i = 0; i < 6; ++i)
			dms[i] = SwapU32(dms[i]);
	}

	if (dms[4] != 0) {
		if (dms[1] != 0 && dms[3] != 0 && dms[5] != 0) {
			double deg = (double)dms[0] / (double)dms[1];
			double min = ((double)dms[2] / (double)dms[3]) / 60.0;
			double sec = ((double)dms[4] / (double)dms[5]) / 3600.0;
			return (deg + min + sec) * sign;
		}
		return -9999.0;
	}

	if (dms[1] != 0 && dms[3] != 0) {
		double deg = (double)dms[0] / (double)dms[1];
		double min = ((double)dms[2] / (double)dms[3]) / 60.0;
		return (deg + min) * sign;
	}
	return -9999.0;
}

int JpegParserBase::ParseMakerNote()
{
	int ret = 0;
	void *buf = NULL;
	PhotoMakerNote *mn = new PhotoMakerNote();
	if (mn != NULL) {
		buf = sce_paf_malloc(m_tag.byteSize);
		if (buf != NULL) {
			ret = ReadTagData(buf, m_tag.byteSize, NULL);
			if (ret == 0) {
				ret = mn->Parse((const uint8_t *)buf, m_tag.byteSize);
				if (ret == 0) {
					PhotoMakerNoteText txt;
					if (mn->GetTag(PHOTO_MAKERNOTE_TAG_GDSC, &txt, 1) == 0)
						SetStringField(PHOTO_F_APPLI_DESCRIPTION, txt.text);
					if (mn->GetTag(PHOTO_MAKERNOTE_TAG_GPNM, &txt, 1) == 0)
						SetStringField(PHOTO_F_APPLI_TITLE_ID, txt.text);
					if (mn->GetTag(PHOTO_MAKERNOTE_TAG_GCID, &txt, 1) == 0)
						SetStringField(PHOTO_F_APPLI_CONTENT_ID, txt.text);
					if (mn->GetTag(PHOTO_MAKERNOTE_TAG_ALBM, &txt, 1) == 0 &&
					    !m_fields[PHOTO_F_APPLI_TITLE].valid)
						SetStringField(PHOTO_F_APPLI_TITLE, txt.text);
					if (mn->GetTag(PHOTO_MAKERNOTE_TAG_PSIS, &txt, 1) == 0) {
						char c = txt.text[0];
						if (c == '1')
							SetIntField(94, 1);
						else if (c == '2')
							SetIntField(94, 2);
						else
							SetIntField(94, 0);
					}
					PhotoMakerNoteValue val;
					if (mn->GetTag(PHOTO_MAKERNOTE_TAG_LLAC, &val, 1) == 0)
						SetDoubleField(95, (double)val.num / (double)val.den);
					ret = mn->GetTag(PHOTO_MAKERNOTE_TAG_PTYP, &txt, 1);
					if (ret == 0) {
						char c = txt.text[0];
						if (c == '0' || c == '1' || c == '2' || c == '3' || c == '4')
							SetIntField(PHOTO_F_GENRE_TYPE, 5);
					}
				}
			}
		} else {
			ret = (int)0x80103F17;
		}
		delete mn;
		if (buf != NULL)
			sce_paf_free(buf);
	}
	return ret;
}

int JpegParserBase::OnTag(uint16_t tag)
{
	int fieldId = 99;
	bool applyGeneric = false;

	if (tag > 514) {
		if (tag == 37510) {
			/* Exif UserComment */
			if (m_fields[90].valid)
				return 0;
			uint32_t sz = m_tag.byteSize;
			if (sz <= 8)
				return OnUnhandledTag(tag);
			if (sz > 0x2000)
				sz = 0x2000;
			uint8_t *buf = (uint8_t *)sce_paf_malloc(sz + 1);
			if (buf == NULL)
				return (int)0x80103F17;
			sce_paf_memset(buf, 0, sz + 1);
			uint32_t got = 0;
			if (ReadTagData(buf, sz, &got) != 0)
				return OnUnhandledTag(tag);

			if (got > 8) {
				int enc = 0;
				switch (buf[0]) {
				case 'A': {
					char sig[8] = "ASCII\0\0";
					if (sce_paf_memcmp(sig, buf, 8) == 0)
						enc = 1;
					break;
				}
				case 'J': {
					char sig[8] = "JIS\0\0\0\0";
					if (sce_paf_memcmp(sig, buf, 8) == 0)
						enc = 2;
					break;
				}
				case 'U': {
					char sig[8] = "UNICODE";
					if (sce_paf_memcmp(sig, buf, 8) == 0)
						enc = 3;
					break;
				}
				default:
					break;
				}

				if (enc == 1) {
					if (m_fields[90].AllocBuffer(got - 7) != 0)
						return (int)0x80103F17;
					fieldId = 90;
					sce_paf_memcpy(m_fields[90].allocBuf, buf + 8, got - 8);
					m_fields[90].strPtr = (char *)m_fields[90].allocBuf;
					m_fields[90].strLen = got - 8;
					m_fields[90].valid = true;
					m_fields[90].type = PHOTO_FIELD_STRING;
					m_fields[90].count = 1;
				} else if (enc == 3) {
					paf::wstring ws((const wchar_t *)(buf + 8));
					paf::string utf8;
					paf::common::Utf16ToUtf8(ws, &utf8);
					if (utf8.length() != 0) {
						if (m_fields[90].AllocBuffer(utf8.length() + 1) != 0)
							return (int)0x80103F17;
						fieldId = 90;
						sce_paf_memcpy(m_fields[90].allocBuf, utf8.c_str(), utf8.length());
						m_fields[90].strPtr = (char *)m_fields[90].allocBuf;
						m_fields[90].strLen = utf8.length();
						m_fields[90].type = PHOTO_FIELD_STRING;
						m_fields[90].count = 1;
						m_fields[90].valid = true;
					}
				}
			}
			sce_paf_free(buf);
			if (fieldId == 99)
				return OnUnhandledTag(tag);
			applyGeneric = true;
		} else {
			switch (tag) {
			case 37500: /* MakerNote */
				fieldId = 93;
				ParseMakerNote();
				applyGeneric = true;
				break;
			case 36867: /* DateTimeOriginal */
				m_fields[77].type = 4;
				fieldId = 77;
				applyGeneric = true;
				break;
			case 36864: /* ExifVersion */
				m_fields[76].type = PHOTO_FIELD_STRING;
				fieldId = 76;
				applyGeneric = true;
				break;
			case 34853: /* GPSInfoIFDPointer */
				m_gpsIfdOffset = m_tag.inlineVal;
				return OnUnhandledTag(tag);
			case 34665: /* ExifIFDPointer */
				m_exifIfdOffset = m_tag.inlineVal;
				return OnUnhandledTag(tag);
			case 33432: /* Copyright */
				m_fields[64].type = PHOTO_FIELD_STRING;
				fieldId = 64;
				applyGeneric = true;
				break;
			default:
				return OnUnhandledTag(tag);
			}
		}
	} else if (tag > 281) {
		switch (tag) {
		case 282: /* XResolution */
			fieldId = 60;
			applyGeneric = true;
			break;
		case 283: /* YResolution */
			fieldId = 61;
			applyGeneric = true;
			break;
		case 296: /* ResolutionUnit */
			if (m_ifdKind == 2)
				return 0;
			fieldId = 62;
			if (m_tag.inlineVal == 2)
				m_fields[62].strPtr = (char *)kResUnitInch;
			else if (m_tag.inlineVal == 3)
				m_fields[62].strPtr = (char *)kResUnitCm;
			else
				m_fields[62].strPtr = (char *)kResUnitReserved;
			m_fields[62].strLen = sce_paf_strlen(m_fields[62].strPtr);
			m_fields[62].type = PHOTO_FIELD_STRING;
			m_fields[62].count = 1;
			m_fields[62].valid = true;
			applyGeneric = true;
			break;
		case 513: /* JPEGInterchangeFormat */
			if (m_tag.type != 4 || m_tag.count != 1)
				return OnUnhandledTag(tag);
			if (m_tag.inlineVal <= 8 || m_tag.inlineVal >= m_seg.len)
				return OnUnhandledTag(tag);
			fieldId = 69;
			m_fields[69].type = PHOTO_FIELD_INT32;
			m_fields[69].valid = true;
			m_fields[69].count = 1;
			m_fields[69].intVal = (int32_t)(m_tag.inlineVal + (uint32_t)m_tiffBaseOffset);
			applyGeneric = true;
			break;
		case 514: /* JPEGInterchangeFormatLength */ {
			if (!m_fields[69].valid || m_tag.type != 4 || m_tag.count != 1)
				return OnUnhandledTag(tag);
			if (m_tag.inlineVal >= m_seg.len)
				return OnUnhandledTag(tag);
			int64_t thumbOff = (int64_t)m_fields[69].intVal;
			int64_t segEnd = m_seg.pos + (int64_t)m_seg.len;
			if (thumbOff <= m_seg.pos || thumbOff >= segEnd ||
			    thumbOff + (int64_t)m_tag.inlineVal > segEnd)
				return OnUnhandledTag(tag);
			fieldId = 70;
			m_fields[70].type = PHOTO_FIELD_INT32;
			m_fields[70].intVal = (int32_t)m_tag.inlineVal;
			m_fields[70].valid = true;
			m_fields[70].count = 1;
			applyGeneric = true;
			break;
		}
		default:
			return OnUnhandledTag(tag);
		}
	} else if (tag <= 255) {
		if (tag == 0 || tag > 18)
			return OnUnhandledTag(tag);
		switch (tag) {
		case 1: /* GPSLatitudeRef */
			fieldId = 28;
			applyGeneric = true;
			break;
		case 2: /* GPSLatitude */ {
			uint32_t dms[6];
			sce_paf_memset(dms, 0, sizeof(dms));
			if (m_tag.count != 3 || m_tag.byteSize != 24)
				return OnUnhandledTag(tag);
			int r = ReadTagData(dms, 24, NULL);
			if (r != 0)
				return r;
			if (!m_fields[28].valid || m_fields[28].strLen != 2)
				return OnUnhandledTag(tag);
			const char *ref = (const char *)m_fields[28].allocBuf;
			if ((ref[0] != 'S' || ref[1] != '\0') && (ref[0] != 'N' || ref[1] != '\0'))
				return OnUnhandledTag(tag);
			double deg = (ref[0] == 'N') ? ParseDmsToDegrees(dms, true)
						     : ParseDmsToDegrees(dms, false);
			fieldId = PHOTO_F_LATITUDE;
			m_fields[PHOTO_F_LATITUDE].doubleVal = deg;
			m_fields[PHOTO_F_LATITUDE].valid = true;
			m_fields[PHOTO_F_LATITUDE].type = PHOTO_FIELD_DOUBLE;
			m_fields[PHOTO_F_LATITUDE].count = 1;
			applyGeneric = true;
			break;
		}
		case 3: /* GPSLongitudeRef */
			fieldId = 29;
			applyGeneric = true;
			break;
		case 4: /* GPSLongitude */ {
			uint32_t dms[6];
			sce_paf_memset(dms, 0, sizeof(dms));
			if (m_tag.count != 3 || m_tag.byteSize != 24)
				return OnUnhandledTag(tag);
			int r = ReadTagData(dms, 24, NULL);
			if (r != 0)
				return r;
			if (!m_fields[29].valid || m_fields[29].strLen != 2)
				return OnUnhandledTag(tag);
			const char *ref = (const char *)m_fields[29].allocBuf;
			if ((ref[0] != 'W' || ref[1] != '\0') && (ref[0] != 'E' || ref[1] != '\0'))
				return OnUnhandledTag(tag);
			double deg = (ref[0] == 'E') ? ParseDmsToDegrees(dms, true)
						     : ParseDmsToDegrees(dms, false);
			fieldId = PHOTO_F_LONGITUDE;
			m_fields[PHOTO_F_LONGITUDE].doubleVal = deg;
			m_fields[PHOTO_F_LONGITUDE].valid = true;
			m_fields[PHOTO_F_LONGITUDE].type = PHOTO_FIELD_DOUBLE;
			m_fields[PHOTO_F_LONGITUDE].count = 1;
			applyGeneric = true;
			break;
		}
		case 5: /* GPSAltitudeRef */
			fieldId = 30;
			applyGeneric = true;
			break;
		case 6: /* GPSAltitude */ {
			uint32_t rat[2] = { 0, 0 };
			if (m_tag.count != 1 || m_tag.byteSize != 8)
				return OnUnhandledTag(tag);
			int r = ReadTagData(rat, 8, NULL);
			if (r != 0)
				return r;
			if (m_byteOrder == 1) {
				rat[0] = SwapU32(rat[0]);
				rat[1] = SwapU32(rat[1]);
			}
			if (rat[1] == 0 || !m_fields[30].valid)
				return OnUnhandledTag(tag);
			double alt = (double)rat[0] / (double)rat[1];
			uint8_t altRef = *(const uint8_t *)m_fields[30].allocBuf;
			if (altRef == 1)
				alt = -alt;
			else if (altRef != 0)
				return OnUnhandledTag(tag);
			fieldId = PHOTO_F_ALTITUDE;
			m_fields[PHOTO_F_ALTITUDE].doubleVal = alt;
			m_fields[PHOTO_F_ALTITUDE].valid = true;
			m_fields[PHOTO_F_ALTITUDE].type = PHOTO_FIELD_DOUBLE;
			m_fields[PHOTO_F_ALTITUDE].count = 1;
			applyGeneric = true;
			break;
		}
		case 16: /* GPSImgDirectionRef */ {
			char ref[2] = { 0, 0 };
			if (m_tag.byteSize != 2)
				return OnUnhandledTag(tag);
			sce_paf_memcpy(ref, &m_tag.inlineVal, 2);
			fieldId = 32;
			if (ref[0] == 'T' && ref[1] == '\0')
				m_fields[32].intVal = 1;
			else if (ref[0] == 'M' && ref[1] == '\0')
				m_fields[32].intVal = 2;
			else
				m_fields[32].intVal = 0;
			m_fields[32].valid = true;
			m_fields[32].type = PHOTO_FIELD_INT32;
			m_fields[32].count = 1;
			applyGeneric = true;
			break;
		}
		case 17: /* GPSImgDirection */ {
			uint32_t rat[2] = { 0, 0 };
			if (m_tag.count != 1 || m_tag.byteSize != 8)
				return OnUnhandledTag(tag);
			int r = ReadTagData(rat, 8, NULL);
			if (r != 0)
				return r;
			if (m_byteOrder == 1) {
				rat[0] = SwapU32(rat[0]);
				rat[1] = SwapU32(rat[1]);
			}
			if (rat[1] == 0)
				return OnUnhandledTag(tag);
			fieldId = 31;
			m_fields[31].doubleVal = (double)rat[0] / (double)rat[1];
			m_fields[31].valid = true;
			m_fields[31].type = PHOTO_FIELD_DOUBLE;
			m_fields[31].count = 1;
			applyGeneric = true;
			break;
		}
		case 18: /* GPSMapDatum */
			fieldId = 33;
			applyGeneric = true;
			break;
		default:
			return OnUnhandledTag(tag);
		}
	} else if (tag > 269) {
		if (tag <= 274) {
			switch (tag) {
			case 270: /* ImageDescription */
				if (m_fields[57].valid)
					return 0;
				fieldId = 57;
				applyGeneric = true;
				break;
			case 271: /* Make */
				fieldId = 58;
				applyGeneric = true;
				break;
			case 272: /* Model */
				fieldId = 59;
				applyGeneric = true;
				break;
			case 274: /* Orientation */
				if (m_ifdKind == 2)
					return 0;
				fieldId = PHOTO_F_ORIENTATION_TYPE;
				m_fields[PHOTO_F_ORIENTATION_TYPE].intVal = (int32_t)m_tag.inlineVal;
				m_fields[PHOTO_F_ORIENTATION_TYPE].valid = true;
				m_fields[PHOTO_F_ORIENTATION_TYPE].type = PHOTO_FIELD_INT32;
				m_fields[PHOTO_F_ORIENTATION_TYPE].count = 1;
				applyGeneric = true;
				break;
			default:
				return OnUnhandledTag(tag);
			}
		} else {
			return OnUnhandledTag(tag);
		}
	} else if (tag <= 259) {
		switch (tag) {
		case 256: /* ImageWidth */
			if (m_ifdKind == 1) {
				fieldId = 48;
				applyGeneric = true;
			} else if (m_ifdKind == 2) {
				fieldId = 72;
				applyGeneric = true;
			} else {
				return OnUnhandledTag(tag);
			}
			break;
		case 257: /* ImageLength */
			if (m_ifdKind == 1) {
				fieldId = 49;
				applyGeneric = true;
			} else if (m_ifdKind == 2) {
				fieldId = 73;
				applyGeneric = true;
			} else {
				return OnUnhandledTag(tag);
			}
			break;
		case 258: /* BitsPerSample */ {
			m_fields[92].type = PHOTO_FIELD_STRING;
			fieldId = 92;
			if (m_fields[92].AllocBuffer(12) != 0)
				return (int)0x80103F17;
			int n = sce_paf_snprintf((char *)m_fields[92].allocBuf, 12, "%d", (int)m_tag.inlineVal);
			m_fields[92].strPtr = (char *)m_fields[92].allocBuf;
			m_fields[92].strLen = (SceSize)n;
			m_fields[92].valid = true;
			m_fields[92].type = PHOTO_FIELD_STRING;
			m_fields[92].count = 1;
			applyGeneric = true;
			break;
		}
		case 259: /* Compression */
			if (m_ifdCount <= 0)
				return OnUnhandledTag(tag);
			fieldId = 71;
			m_fields[71].intVal = (m_tag.inlineVal == 6) ? PHOTO_CODEC_JPEG : 0;
			m_fields[71].type = PHOTO_FIELD_INT32;
			m_fields[71].count = 1;
			m_fields[71].valid = true;
			applyGeneric = true;
			break;
		default:
			return OnUnhandledTag(tag);
		}
	} else {
		return OnUnhandledTag(tag);
	}

	if (applyGeneric) {
		if (m_fields[fieldId].valid) {
			if (m_fields[fieldId].type == 4)
				m_fields[fieldId].type = PHOTO_FIELD_STRING;
		} else {
			switch (m_tag.type) {
			case 1:
			case 2:
			case 6:
			case 7: {
				uint32_t sz = m_tag.byteSize;
				if (sz > 0x2000)
					sz = 0x2000;
				if (m_fields[fieldId].AllocBuffer(sz + 1) != 0)
					return (int)0x80103F17;
				if (m_tag.byteSize > 4) {
					int r = ReadTagData(m_fields[fieldId].allocBuf, sz, NULL);
					if (r != 0)
						return r;
				} else {
					sce_paf_memcpy(m_fields[fieldId].allocBuf, &m_tag.inlineVal, sz);
				}
				if (m_fields[fieldId].type == 4) {
					char *p = (char *)m_fields[fieldId].allocBuf;
					for (uint32_t i = 0; i < sz; ++i) {
						if (p[i] == ':') {
							p[i] = '-';
						} else if (p[i] == ' ') {
							p[i] = 'T';
							break;
						}
					}
					if (sz == 20)
						sz = 19;
				}
				m_fields[fieldId].valid = true;
				m_fields[fieldId].count = 1;
				m_fields[fieldId].strLen = sz;
				m_fields[fieldId].type = PHOTO_FIELD_STRING;
				m_fields[fieldId].strPtr = (char *)m_fields[fieldId].allocBuf;
				break;
			}
			case 3:
				m_fields[fieldId].intVal = (int32_t)m_tag.inlineVal;
				m_fields[fieldId].valid = true;
				m_fields[fieldId].type = PHOTO_FIELD_INT32;
				m_fields[fieldId].count = 1;
				break;
			case 4:
				m_fields[fieldId].intVal = (int32_t)m_tag.inlineVal;
				m_fields[fieldId].valid = true;
				if (m_fields[fieldId].type == 0)
					m_fields[fieldId].type = PHOTO_FIELD_INT32;
				m_fields[fieldId].count = 1;
				break;
			case 5:
			case 10: {
				if (m_tag.valueOffset == 0 || m_tag.count != 1 || m_tag.byteSize != 8)
					break;
				uint32_t rat[2] = { 0, 0 };
				int r = ReadTagData(rat, 8, NULL);
				if (r != 0)
					return r;
				if (m_byteOrder == 1) {
					rat[0] = SwapU32(rat[0]);
					rat[1] = SwapU32(rat[1]);
				}
				if (m_fields[fieldId].AllocBuffer(64) != 0)
					return (int)0x80103F17;
				int n = sce_paf_snprintf((char *)m_fields[fieldId].allocBuf, 64,
							 "%d/%d", (int)rat[0], (int)rat[1]);
				m_fields[fieldId].strPtr = (char *)m_fields[fieldId].allocBuf;
				m_fields[fieldId].strLen = (SceSize)n;
				m_fields[fieldId].valid = true;
				m_fields[fieldId].type = PHOTO_FIELD_STRING;
				m_fields[fieldId].count = 1;
				break;
			}
			default:
				break;
			}
		}
	}

	return OnUnhandledTag(tag);
}

/* ---------- JpegPromoter ---------- */

JpegPromoter::JpegPromoter(int codecId)
	: JpegParserBase(), m_mutex("SceJpegPromoter", 0), m_codecId(codecId)
{
}

JpegPromoter::~JpegPromoter()
{
}

int JpegPromoter::Init(DbContext *dbCtx, PromoterFileContext *fileCtx)
{
	(void)dbCtx;
	return InitJpeg(fileCtx, m_codecId);
}

int JpegPromoter::Term(DbContext *dbCtx)
{
	(void)dbCtx;
	return TermJpeg();
}

int JpegPromoter::ParseHeader()
{
	int ret = ParseJpegStream(0, 0);
	if (ret != 0)
		return SCE_PHOTO_ERROR_HEADER;

	if ((m_flags & 1) != 0) {
		if (!m_fields[53].valid || !m_fields[54].valid)
			return SCE_PHOTO_ERROR_HEADER;
	} else {
		if (!m_fields[48].valid || !m_fields[49].valid)
			return SCE_PHOTO_ERROR_HEADER;
	}
	return ret;
}

bool JpegPromoter::ValidateDimensions()
{
	if ((m_flags & 1) != 0) {
		int64_t pixels = (int64_t)m_fields[53].intVal * (int64_t)m_fields[54].intVal;
		if (m_fields[56].valid && m_fields[56].intVal == 1) {
			if (pixels <= 0 || pixels > 522240)
				return false;
		} else {
			if (pixels <= 0 || pixels > 522240)
				return false;
		}
	} else {
		int64_t pixels = (int64_t)m_fields[48].intVal * (int64_t)m_fields[49].intVal;
		if (pixels <= 0 || pixels > 40000000)
			return false;
	}
	return true;
}

int JpegPromoter::FillTableFields()
{
	int err = 0;

	if (m_updateOnly == 1) {
		EmitColumn(PHOTO_F_APPLI_TITLE_ID, &err, false);
		EmitColumn(PHOTO_F_APPLI_TITLE, &err, false);
		EmitColumn(PHOTO_F_CONTENT_PATH, &err, true);
		return err;
	}

	EmitColumn(PHOTO_F_TITLE, &err, false);
	EmitColumn(PHOTO_F_GENRE_TYPE, &err, false);
	EmitColumn(PHOTO_F_DURATION, &err, false);
	EmitColumn(PHOTO_F_LAST_UPDATED_TIME, &err, false);
	EmitColumn(PHOTO_F_IMPORTED_TIME, &err, false);
	EmitColumn(PHOTO_F_SIZE, &err, false);
	EmitColumn(PHOTO_F_CONTENT_TYPE, &err, false);
	EmitColumn(PHOTO_F_CONTENT_PATH, &err, true);
	EmitColumn(PHOTO_F_CONTENT_PATH_EXT, &err, false);
	EmitColumn(PHOTO_F_APPLI_TITLE, &err, false);

	if ((m_flags & 1) != 0) {
		EmitColumn(53, &err, false);
		EmitColumn(54, &err, false);
		EmitColumn(55, &err, false);
		m_width = m_fields[53].intVal;
		m_height = m_fields[54].intVal;
	} else {
		EmitColumn(48, &err, false);
		EmitColumn(49, &err, false);
		EmitColumn(50, &err, false);
		m_width = m_fields[48].intVal;
		m_height = m_fields[49].intVal;
	}

	if ((m_flags & 4) != 0) {
		EmitColumn(76, &err, false);
		EmitColumn(PHOTO_F_ORIENTATION_TYPE, &err, false);
		EmitColumn(64, &err, false);
	}

	EmitColumn(PHOTO_F_APPLI_DESCRIPTION, &err, false);
	EmitColumn(PHOTO_F_APPLI_CONTENT_ID, &err, false);
	EmitColumn(PHOTO_F_APPLI_TITLE_ID, &err, false);
	EmitColumn(94, &err, false);

	if (HasExifDateTime() != 0) {
		EmitColumn(77, &err, false);
		SetLocalMonthField(paf::string(m_fields[77].strPtr), PHOTO_F_CREATED_LOCAL_TIME_MONTH);
		EmitColumn(PHOTO_F_CREATED_LOCAL_TIME_MONTH, &err, false);
	} else {
		EmitColumn(PHOTO_F_CREATED_TIME, &err, false);
		SetLocalMonthField(paf::string(m_fields[PHOTO_F_CREATED_TIME].strPtr),
				   PHOTO_F_CREATED_LOCAL_TIME_MONTH);
		EmitColumn(PHOTO_F_CREATED_LOCAL_TIME_MONTH, &err, false);
	}

	int descField = PickDescriptionField();
	if (descField != 99)
		EmitColumn(descField, &err, false);

	EmitColumn(PHOTO_F_SUPPORTED_VERSION, &err, false);
	EmitColumn(PHOTO_F_CODEC_TYPE, &err, false);
	EmitColumn(PHOTO_F_LATITUDE, &err, false);
	EmitColumn(PHOTO_F_LONGITUDE, &err, false);
	EmitColumn(PHOTO_F_ALTITUDE, &err, false);
	EmitColumn(95, &err, false);
	EmitColumn(31, &err, false);
	EmitColumn(32, &err, false);
	EmitColumn(33, &err, false);

	return err;
}

int JpegPromoter::EmitColumn(int fieldId, int *outErr, bool isKey)
{
	unsigned int idx = 0;
	while (idx < 56 && kJpegColumnMap[idx].fieldId != fieldId)
		++idx;
	if (idx >= 56)
		return 1;

	int tableId = kJpegColumnMap[idx].tableId;
	int colIdx = kJpegColumnMap[idx].colIdx;
	const char *colName = g_photoColumnNames[tableId][colIdx];
	if (colName == NULL)
		return 1;

	if (!m_fields[fieldId].valid)
		return 1;

	PhotoTable *tbl = &m_tables[tableId];
	unsigned int slot = 0;
	for (; slot < (unsigned int)tbl->count; ++slot) {
		if (sce_paf_strcmp(colName, tbl->fields[slot].name.c_str()) == 0)
			break;
	}

	int ret = ConvertFieldToDbField(colName, &m_fields[fieldId], outErr,
					&tbl->fields[slot], isKey);
	if (slot >= (unsigned int)tbl->count)
		tbl->count = (int32_t)tbl->count + 1;
	return ret;
}

/* ---------- MpoPromoter ---------- */

MpoPromoter::MpoPromoter(int codecId)
	: JpegPromoter(codecId), m_mpoMutex("SceMpoPromoter", 0)
{
}

MpoPromoter::~MpoPromoter()
{
}

void *MpoPromoter::MpoAlloc(size_t size, void *arg)
{
	paf::memory::HeapAllocator *alloc = (paf::memory::HeapAllocator *)arg;
	if (alloc != NULL)
		return alloc->sce_paf_malloc(size);
	return sce_paf_malloc(size);
}

int MpoPromoter::MpoFree(void *ptr, void *arg)
{
	paf::memory::HeapAllocator *alloc = (paf::memory::HeapAllocator *)arg;
	if (alloc != NULL)
		alloc->sce_paf_free(ptr);
	else
		sce_paf_free(ptr);
	return 0;
}

bool MpoPromoter::IsSonyMpo(MpoHandle *mpo)
{
	MpoTagInfo info;
	if (MpoSelectImage(mpo, 0) != 0 ||
	    MpoSelectSegment(mpo, 0xFFE1) < 0 ||
	    MpoSelectIfd(mpo, 0) != 0 ||
	    MpoGetTag(mpo, 271, &info, NULL, 0) < 0)
		return false;

	char *buf = (char *)sce_paf_malloc(info.size);
	if (buf == NULL)
		return false;

	bool isSony = false;
	if (MpoGetTag(mpo, 271, &info, buf, (int)info.size) >= 0) {
		buf[info.size - 1] = '\0';
		isSony = (sce_paf_strncmp("SONY", buf, sce_paf_strlen("SONY")) == 0);
	}
	sce_paf_free(buf);
	return isSony;
}

int MpoPromoter::ParseHeader()
{
	paf::string path(m_filePath);
	MpoCallbacks cbs;
	cbs.alloc = &MpoPromoter::MpoAlloc;
	cbs.allocArg = m_allocator;
	cbs.free = &MpoPromoter::MpoFree;
	cbs.freeArg = m_allocator;
	cbs.reader = NULL;
	cbs.readerArg = NULL;

	MpoHandle *mpo = NULL;
	int err = MpoOpen(&mpo, &cbs, path.c_str());
	if (err != 0)
		return SCE_PHOTO_ERROR_HEADER;

	int repIdx = MpoGetRepresentativeImage(mpo);
	if (repIdx < 0)
		repIdx = 0;

	int repOff = MpoGetImageWidth(mpo, repIdx);
	int repSize = 0;
	if (repOff >= 0) {
		repSize = MpoGetImageHeight(mpo, repIdx);
		if (repSize >= 0) {
			int count = MpoGetImageCount(mpo);
			int mpoType = 0;
			if (count >= 0) {
				int dispCount = 0;
				for (int i = 0; i < count; ++i) {
					if (MpoGetImageType(mpo, i) == MPO_TYPE_DISPARITY)
						++dispCount;
				}
				int repType = MpoGetImageType(mpo, repIdx);
				if (repType == MPO_TYPE_PANORAMA) {
					mpoType = 4;
				} else if (repType == MPO_TYPE_MULTI_ANGLE) {
					mpoType = 5;
				} else if (repType == MPO_TYPE_DISPARITY) {
					if (IsSonyMpo(mpo)) {
						if (dispCount == 2)
							mpoType = 1;
						else if (dispCount > 2)
							mpoType = 2;
					} else {
						if (dispCount == 2)
							mpoType = 3;
						else if (dispCount > 2)
							mpoType = 6;
					}
				}
			}
			SetIntField(96, mpoType);
			SetIntField(97, repOff);
			SetIntField(98, repSize);
		} else {
			err = repSize;
		}
	} else {
		err = repOff;
	}

	MpoClose(mpo);
	if (err < 0)
		return SCE_PHOTO_ERROR_HEADER;

	m_thumbSize = (size_t)repSize;
	m_thumbOffset = (int64_t)repOff;

	int ret = ParseJpegStream(repOff, repSize);
	if (ret != 0)
		return SCE_PHOTO_ERROR_HEADER;

	if ((m_flags & 1) != 0) {
		if (!m_fields[53].valid || !m_fields[54].valid)
			return SCE_PHOTO_ERROR_HEADER;
	} else {
		if (!m_fields[48].valid || !m_fields[49].valid)
			return SCE_PHOTO_ERROR_HEADER;
	}
	return ret;
}

bool MpoPromoter::ValidateDimensions()
{
	if ((m_flags & 1) != 0) {
		int64_t pixels = (int64_t)m_fields[53].intVal * (int64_t)m_fields[54].intVal;
		if (m_fields[56].valid && m_fields[56].intVal == 1) {
			if (pixels <= 0 || pixels > 522240)
				return false;
		} else {
			if (pixels <= 0 || pixels > 522240)
				return false;
		}
	} else {
		int64_t pixels = (int64_t)m_fields[48].intVal * (int64_t)m_fields[49].intVal;
		if (pixels <= 0 || pixels > 40000000)
			return false;
	}
	return true;
}

int MpoPromoter::FillTableFields()
{
	int err = 0;
	EmitColumn(96, &err, false);
	EmitColumn(97, &err, false);
	EmitColumn(98, &err, false);
	return JpegPromoter::FillTableFields();
}

} /* namespace metagen */

/* ---------- Module exports and lifecycle ---------- */

extern "C" int JpegPromoterInit(metagen::DbContext *dbCtx, void *param)
{
	(void)dbCtx;
	(void)param;
	return 0;
}

extern "C" int JpegPromoterTerm(metagen::DbContext *dbCtx, void *param)
{
	(void)dbCtx;
	(void)param;
	return 0;
}

extern "C" int JpegPromoterPromote(metagen::DbContext *dbCtx,
				   int (*const *checkCancel)(metagen::DbContext *),
				   const metagen::DbCallbacks *callbacks,
				   metagen::PromoterFileContext *fileCtx)
{
	static paf::string s_extJpg(".jpg");
	static paf::string s_extJpeg(".jpeg");
	static paf::string s_extMpo(".mpo");

	if (fileCtx == NULL)
		return (int)0x80103F01;

	paf::string path(fileCtx->filePath);
	size_t dotPos = path.rfind(".", (size_t)-1, sce_paf_strlen("."));
	paf::string ext = path.substr(dotPos, path.length() - dotPos);

	paf::string lowerExt;
	for (size_t i = 0; i < ext.length(); ++i) {
		char ch[2];
		ch[0] = ext.c_str()[i];
		ch[1] = '\0';
		if (ch[0] >= 'A' && ch[0] <= 'Z')
			ch[0] = (char)(ch[0] + 32);
		lowerExt += ch;
	}

	metagen::JpegPromoter *promoter = NULL;
	if (lowerExt == s_extJpg || lowerExt == s_extJpeg) {
		promoter = new metagen::JpegPromoter(PHOTO_CODEC_JPEG);
	} else if (lowerExt == s_extMpo) {
		promoter = new metagen::MpoPromoter(PHOTO_CODEC_MPO);
	} else {
		return (int)0x80103F01;
	}

	int ret;
	if (promoter != NULL) {
		ret = promoter->Init(dbCtx, fileCtx);
		if (ret == 0) {
			ret = promoter->Execute(dbCtx, checkCancel, callbacks, fileCtx);
			if (ret == 0)
				ret = promoter->Term(dbCtx);
		}
		delete promoter;
	} else {
		ret = (int)0x80103F17;
	}
	return ret;
}

extern "C" metagen::PromoterInterface SceJpegPromoter_3AFAE967 = {
	&JpegPromoterInit,
	&JpegPromoterTerm,
	(int (*)(metagen::DbContext *, int (*const *)(metagen::DbContext *),
		 const metagen::DbCallbacks *, void *))&JpegPromoterPromote
};

extern "C" {
void *__dso_handle;
void __cxa_finalize(void *dso);
extern void (*__start__Zpreinit_array[])(void) __attribute__((weak));
extern void (*__stop__Zpreinit_array[])(void) __attribute__((weak));
extern void (*__start__Zinit_array[])(void) __attribute__((weak));
extern void (*__stop__Zinit_array[])(void) __attribute__((weak));
}

static __attribute__((noinline)) void runInitArray(void)
{
	void (**init)(void);

	__dso_handle = &__dso_handle;
	for (init = __start__Zpreinit_array; init < __stop__Zpreinit_array; ++init) {
		if (*init != NULL)
			(*init)();
	}
	for (init = __start__Zinit_array; init < __stop__Zinit_array; ++init) {
		if (*init != NULL)
			(*init)();
	}
}

static __attribute__((noinline)) void runFini(void)
{
	__cxa_finalize(&__dso_handle);
}

extern "C" int module_start(SceSize arglen, const void *argp)
{
	(void)arglen;
	runInitArray();
	paf::Module *mod = *(paf::Module *const *)argp;
	mod->SetInterface(1, &SceJpegPromoter_3AFAE967);
	return 0;
}

extern "C" int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	runFini();
	return 0;
}
