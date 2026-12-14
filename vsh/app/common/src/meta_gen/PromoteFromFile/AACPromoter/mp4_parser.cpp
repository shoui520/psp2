/*
 * AACPromoter: MP4/M4A/3GP box parser (Mp4Box, Mp4ParserBase, IsVideoMp4File).
 */
#include "aac_promoter.h"
#include <std/string.h>
#include <std/stdlib.h>
#include <std/stdio.h>

namespace metagen {

typedef char assert_box_size[(sizeof(Mp4Box) == 72) ? 1 : -1];
typedef char assert_slots_off[(offsetof(Mp4ParserBase, m_slots) == 72) ? 1 : -1];
typedef char assert_box_off[(offsetof(Mp4ParserBase, m_box) == 896) ? 1 : -1];
typedef char assert_mode_off[(offsetof(Mp4ParserBase, m_parseMode) == 968) ? 1 : -1];
typedef char assert_meta_off[(offsetof(Mp4ParserBase, m_meta) == 976) ? 1 : -1];
typedef char assert_flags_off[(offsetof(Mp4ParserBase, m_flags) == 1304) ? 1 : -1];
typedef char assert_mdat_off[(offsetof(AACPromoter, m_mdatBox) == 1312) ? 1 : -1];
typedef char assert_id3_off[(offsetof(AACPromoter, m_id3Parser) == 1384) ? 1 : -1];
typedef char assert_aac_size[(sizeof(AACPromoter) == 1392) ? 1 : -1];

struct ThreeGpText {
	uint8_t version;
	uint8_t flags[3];
	uint16_t language;
	uint16_t firstCodeUnit;
};

struct Mp4MetaTagDef {
	int32_t slot;
	const char *name;
	int32_t kind;
	uint32_t flags;
	const char *atom3gp;
	uint64_t ilstAtomShifted;
	uint64_t reserved;
};

static const Mp4MetaTagDef s_mp4TagTable[] = {
	{  8, "Music:Common.title",               9, 0x0c, "titl", 0x0000000152DCC2DAULL, 0 },
	{  7, "Music:Common.timeCreated",         5, 0x24, "yrrc", 0x0000000152C8C2F2ULL, 0 },
	{  1, "Music:Common.copyright",          10, 0x00, NULL, 0x0000000000000000ULL, 0 },
	{  2, "Music:Common.thumbnail",           9, 0x00, NULL, 0x0000000000000000ULL, 0 },
	{  3, "Music:Common.thumbnailOffset",     4, 0x00, NULL, 0x0000000000000000ULL, 0 },
	{  4, "Music:Common.thumbnailSize",       4, 0x00, NULL, 0x0000000000000000ULL, 0 },
	{  5, "Music:Common.thumbnailCodec",      6, 0x00, NULL, 0x0000000000000000ULL, 0 },
	{  6, "Music:Common.thumbnailOption",     9, 0x00, NULL, 0x0000000000000000ULL, 0 },
	{  9, "Music:Common.stat.contentsStatus", 6, 0x00, NULL, 0x0000000000000000ULL, 0 },
	{ 10, "Music:Common.stat.playCount",      2, 0x00, NULL, 0x0000000000000000ULL, 0 },
	{ 11, "Music:Common.stat.rating",         6, 0x00, NULL, 0x0000000000000000ULL, 0 },
	{ 12, "Music:Music.codec",                6, 0x00, NULL, 0x0000000000000000ULL, 0 },
	{ 13, "Music:Music.bitrate",              2, 0x00, NULL, 0x0000000000000000ULL, 0 },
	{ 14, "Music:MusicServed.genre",          9, 0x0e, "gnre", 0x0000000000000000ULL, 0 },
	{ 15, "Music:MusicServed.duration",       4, 0x00, NULL, 0x0000000000000000ULL, 0 },
	{ 16, "Music:MusicServed.trackNumber",    2, 0x44, "albm", 0x00000000E8E4D6DCULL, 0 },
	{ 18, "Music:MusicServed.player",         9, 0x0c, "perf", 0x000000015282A4A8ULL, 0 },
	{ 19, "Music:MusicServed.listTitle",      9, 0x14, "albm", 0x0000000152C2D8C4ULL, 0 },
	{ 20, "Music:MusicServed_Ex.label",      10, 0x00, NULL, 0x0000000000000000ULL, 0 },
	{ 23, "Music:MusicServed_Ex.subtitle",   10, 0x00, NULL, 0x0000000000000000ULL, 0 },
	{ 24, "Music:MusicServed_Ex.language",    9, 0x00, NULL, 0x0000000000000000ULL, 0 },
	{ 25, "Music:MusicServed_Ex.country",    10, 0x00, NULL, 0x0000000000000000ULL, 0 },
	{ 26, "Music:MusicServed_Ex.description",10, 0x0c, "dscp", 0x0000000000000000ULL, 0 },
	{ 17, "Music:MusicServerd.numOfTracks",   2, 0x00, NULL, 0x0000000000000000ULL, 0 },
	{ 28, "Music:MusicServed.diskId",         9, 0x00, NULL, 0x0000000000000000ULL, 0 },
	{ 29, "Music:Music.stat.albumId",         4, 0x00, NULL, 0x0000000000000000ULL, 0 },
	{ 30, "Music:MusicServed.discNumber",     9, 0x00, NULL, 0x0000000000000000ULL, 0 },
	{ 31, "Music:Music.samplingRate",         2, 0x00, NULL, 0x0000000000000000ULL, 0 },
	{ 32, "Music:Music.quantizationBitRate",  2, 0x00, NULL, 0x0000000000000000ULL, 0 },
	{ 33, "Music:Music.channelType",          6, 0x00, NULL, 0x0000000000000000ULL, 0 },
	{ 46, "Music:Common.altThumbnailCodec",   6, 0x00, NULL, 0x0000000000000000ULL, 0 },
	{ 47, "Music:Common.altThumbnailOption",  9, 0x00, NULL, 0x0000000000000000ULL, 0 },
	{ 48, "Music:Common.altThumbnail",        9, 0x2084, NULL, 0x0000000000000000ULL, 0 },
	{  0, NULL,                               0, 0x00, NULL, 0x0000000000000000ULL, 0 },
};

static const uint32_t s_uuidSonyMeta1[4] = {
	0xBA91547AU, 0xD2334774U, 0xAC949B6CU, 0x0F04595CU
};

static const uint32_t s_uuidSonyMeta2[4] = {
	0xADC71CACU, 0x01EC4A20U, 0x8BDE1C9DU, 0xD542ADA3U
};

static const uint8_t s_uuidSonyId3[16] = {
	0xE2, 0x10, 0x5B, 0xA0, 0x19, 0x47, 0xA6, 0x4E,
	0x61, 0x08, 0x69, 0x9D, 0x2D, 0xFF, 0x10, 0xE6
};

uint32_t g_mp4ParseFlags = 0;

/* "uuid" as the box type word reads it */
static const uint32_t kMp4BoxTypeUuid = 0x64697575;

static inline uint32_t LoadU32BE(const uint8_t *p)
{
	return (uint32_t)p[3] |
	       (((uint32_t)p[2] |
		 ((uint32_t)(uint16_t)(((uint32_t)p[0] << 8) | (uint32_t)p[1]) << 8)) << 8);
}

static inline uint64_t LoadU64BE(const uint8_t *p)
{
	uint64_t val = 0;
	for (int i = 0; i < 4; i++) {
		val = ((val << 8) | (uint64_t)p[0]);
		val = ((val << 8) | (uint64_t)p[1]);
		p += 2;
	}
	return val;
}

Mp4Box::Mp4Box()
{
	m_size = 0;
	m_reservedFlag = false;
	m_is64BitSize = false;
	m_version = 0;
	m_data = NULL;
	m_flags = 0;
	m_headerSize = 0;
	m_bytesRead = 0;
	m_offset = 0;
	m_ownsData = true;
}

int32_t Mp4Box::Reset()
{
	m_version = 0;
	m_headerSize = 0;
	m_bytesRead = 0;
	m_flags = 0;
	*(uint32_t *)m_type = 0;
	m_size = 0;
	m_offset = 0;
	__builtin_memset(m_uuid, 0, sizeof(m_uuid));
	if (m_ownsData && m_data != NULL) {
		sce_paf_free(m_data);
		m_ownsData = false;
	}
	m_data = NULL;
	m_is64BitSize = false;
	m_reservedFlag = false;
	return 0;
}

Mp4Box::~Mp4Box()
{
	Reset();
}

bool Mp4Box::TypeNotEquals(const char *fourcc) const
{
	return *(const uint32_t *)m_type != *(const uint32_t *)fourcc;
}

bool Mp4Box::TypeNotEqualsShifted(uint64_t packed, uint32_t shift) const
{
	return (uint64_t)(*(const uint32_t *)m_type) != (packed >> shift);
}

int32_t Mp4Box::CompareUuid(const uint32_t *uuid4) const
{
	if (*(const uint32_t *)m_type != kMp4BoxTypeUuid)
		return -1;

	const uint32_t *cur = reinterpret_cast<const uint32_t *>(m_uuid);
	for (int i = 0; i < 4; i++, uuid4++, cur++) {
		if (*uuid4 != *cur)
			return 1;
	}
	return 0;
}

Mp4ParserBase::Mp4ParserBase()
	: BufferedFileReader(), m_box(), m_parseMode(0), m_meta()
{
	sce_paf_memset(m_slots, 0, sizeof(m_slots));
}

void Mp4ParserBase::ClearTags()
{
	for (const Mp4MetaTagDef *def = s_mp4TagTable; def->name != NULL; ++def) {
		if (def->kind == 9 || def->kind == 10) {
			void *ptr = m_slots[def->slot].value.ptr;
			if (ptr != NULL) {
				sce_paf_free(ptr);
				m_slots[def->slot].value.ptr = NULL;
			}
		}
	}
	sce_paf_memset(m_slots, 0, sizeof(m_slots));
}

Mp4ParserBase::~Mp4ParserBase()
{
	FreeScratchBuffer();
	ClearTags();
}

int32_t Mp4ParserBase::Initialize()
{
	if (AllocScratchBuffer() != 0)
		return 11;
	return 0;
}

int32_t Mp4ParserBase::ParseBoxes()
{
	int32_t ret = 0;
	while (ReadBoxHeader() == 0) {
		uint32_t fourcc = *(const uint32_t *)m_box.m_type;
		if (fourcc == *(const uint32_t *)"moov")
			ret = ParseMoov();
		else if (fourcc == *(const uint32_t *)"mvhd")
			ret = ParseMvhd();
		else if (fourcc == *(const uint32_t *)"tkhd")
			ret = ParseTkhd();
		else if (fourcc == *(const uint32_t *)"uuid")
			ret = ParseUuid();
		else if (fourcc == *(const uint32_t *)"free")
			ret = ParseFree();
		else if (fourcc == *(const uint32_t *)"mdat")
			ret = ParseMdat();
		else
			ret = SkipBox();

		if (ret != 0)
			break;
	}
	return ret;
}

int32_t Mp4ParserBase::ParseFile()
{
	if (RefreshFileSize() != 0)
		return 37;

	m_flags = 0;
	if (ReadBoxHeader() != 0)
		return 15015;
	if (*(const uint32_t *)m_box.m_type != *(const uint32_t *)"ftyp")
		return 15015;
	if (ParseFtyp() != 0)
		return 15015;

	if ((g_mp4ParseFlags & 0x100U) != 0) {
		m_flags |= 2U;
		if (m_parseMode == 2)
			return 0;
	}

	ParseBoxes();
	if ((g_mp4ParseFlags & 0xFFFFFFFCU) == 0)
		return 15015;

	if ((g_mp4ParseFlags & 0x100U) != 0)
		m_flags |= 2U;

	if (m_parseMode == 2)
		return 0;
	if (m_parseMode != 1)
		return 15015;

	m_meta.status = (m_meta.codecType == 13) ? 2 : 7;
	return 0;
}

int32_t Mp4ParserBase::OpenAndParse(const char *path)
{
	if (path == NULL)
		return 1;

	m_parseMode = 1;
	ClearTags();
	g_mp4ParseFlags &= 0x800U;

	if (Open(path, 1, 512) != 0)
		return 37;

	int32_t ret = 37;
	if (RefreshFileSize() == 0) {
		ret = ParseFile();
		if (ret != 0)
			ret = 37;
	}
	Close();
	return ret;
}

int32_t Mp4ParserBase::ReadBoxData(size_t size, void *dst)
{
	int32_t bytesRead = 0;
	void *buf = (dst != NULL) ? dst : (void *)m_buf;
	Read(buf, size, &bytesRead);
	m_box.m_bytesRead += (uint32_t)bytesRead;
	return bytesRead;
}

bool Mp4ParserBase::HasVideo() const
{
	return (m_flags & 2U) != 0;
}

int32_t Mp4ParserBase::ReadBoxHeader()
{
	m_box.Reset();
	m_box.m_offset = (uint64_t)m_pos;

	int32_t bytesRead = 0;
	Read(m_buf, 8, &bytesRead);
	m_box.m_bytesRead += (uint32_t)bytesRead;
	if (bytesRead != 8)
		return -1;

	struct Mp4BoxHeader {
		uint8_t size[4];
		uint32_t type;
	};
	uint32_t fourcc = reinterpret_cast<const Mp4BoxHeader *>(m_buf)->type;
	*(uint32_t *)m_box.m_type = fourcc;
	uint64_t boxSize = LoadU32BE(m_buf);
	uint32_t hdrSize = 8;
	m_box.m_size = boxSize;

	if ((uint64_t)m_pos + boxSize - m_box.m_bytesRead > (uint64_t)m_fileSize)
		return -1;

	if ((uint32_t)boxSize == 1) {
		int32_t extRead = 0;
		Read(m_buf, 8, &extRead);
		m_box.m_bytesRead += (uint32_t)extRead;
		if (extRead != 8) {
			m_box.m_headerSize = hdrSize;
			return -1;
		}
		hdrSize = 16;
		boxSize = LoadU64BE(m_buf);
		m_box.m_size = boxSize;
		if (boxSize > (uint64_t)m_fileSize)
			return -1;
		m_box.m_is64BitSize = true;
	} else if ((uint32_t)boxSize == 0) {
		m_box.m_headerSize = hdrSize;
		return -2;
	}

	if ((uint64_t)m_pos + boxSize - m_box.m_bytesRead > (uint64_t)m_fileSize)
		return -1;

	if (fourcc == *(const uint32_t *)"uuid") {
		int32_t uuidRead = 0;
		Read(m_buf, 16, &uuidRead);
		m_box.m_bytesRead += (uint32_t)uuidRead;
		if (uuidRead != 16) {
			m_box.m_headerSize = hdrSize;
			return -1;
		}
		hdrSize += 16;
		sce_paf_memcpy(m_box.m_uuid, m_buf, 16);
	}

	m_box.m_headerSize = hdrSize;
	return 0;
}

int32_t Mp4ParserBase::ReadFullBoxHeader()
{
	int32_t bytesRead = 0;
	Read(m_buf, 4, &bytesRead);
	m_box.m_bytesRead += (uint32_t)bytesRead;
	if (bytesRead != 4)
		return -1;

	m_box.m_version = m_buf[0];
	m_box.m_flags = 0;
	sce_paf_memcpy(&m_box.m_flags, m_buf + 1, 3);
	m_box.m_headerSize += 4;
	return 0;
}

int32_t Mp4ParserBase::SkipBox()
{
	int64_t rem = (int64_t)m_box.m_size - (int64_t)m_box.m_headerSize;
	if (rem < 0)
		return -1;

	int64_t newPos = 0;
	int ret = Seek(rem, 1, &newPos);
	m_box.m_bytesRead += (uint32_t)rem;
	return (ret != 0) ? -1 : 0;
}

int32_t Mp4ParserBase::SeekEndOfBox()
{
	uint64_t endOff = m_box.m_offset + m_box.m_size;
	if (endOff > (uint64_t)m_fileSize)
		return -1;

	int64_t newPos = 0;
	int ret = Seek((int64_t)endOff, 0, &newPos);
	m_box.m_bytesRead += (uint32_t)endOff;
	return (ret != 0) ? -1 : 0;
}

int32_t Mp4ParserBase::ParseFtyp()
{
	g_mp4ParseFlags |= 1U;
	if (m_parseMode == 2) {
		int32_t bytesRead = 0;
		Read(m_buf, 4, &bytesRead);
		m_box.m_bytesRead += (uint32_t)bytesRead;
		if (bytesRead != 4)
			return -1;
		const char *brand = reinterpret_cast<const char *>(m_buf);
		if (sce_paf_strncasecmp(brand, "MSSV", 4) == 0 ||
		    sce_paf_strncasecmp(brand, "MSNV", 4) == 0 ||
		    sce_paf_strncasecmp(brand, "MLNV", 4) == 0) {
			g_mp4ParseFlags |= 0x100U;
		}
	}
	return SeekEndOfBox();
}

int32_t Mp4ParserBase::ParseMoov()
{
	Mp4Box saved(m_box);
	g_mp4ParseFlags |= 2U;

	int32_t ret;
	do {
		ret = ReadBoxHeader();
		if (ret != 0)
			break;
		uint32_t fourcc = *(const uint32_t *)m_box.m_type;
		if (fourcc == *(const uint32_t *)"mvhd")
			ret = ParseMvhd();
		else if (fourcc == *(const uint32_t *)"trak")
			ret = ParseTrak();
		else if (fourcc == *(const uint32_t *)"udta")
			ret = ParseUdta();
		else
			ret = SkipBox();
		if (ret != 0)
			break;
	} while ((uint64_t)m_pos < saved.m_offset + saved.m_size);

	m_box = saved;
	return ret;
}

int32_t Mp4ParserBase::ParseMvhd()
{
	if (ReadFullBoxHeader() < 0)
		return -1;

	g_mp4ParseFlags |= 4U;
	if (m_parseMode != 1)
		return SeekEndOfBox();

	uint64_t durTicks = 0;
	uint32_t timescale = 0;

	if (m_box.m_version == 0) {
		int32_t bytesRead = 0;
		Read(m_buf, 96, &bytesRead);
		m_box.m_bytesRead += (uint32_t)bytesRead;
		if (bytesRead != 96)
			return -1;
		timescale = LoadU32BE(m_buf + 8);
		durTicks = (uint64_t)LoadU32BE(m_buf + 12) * 1000ULL;
	} else if (m_box.m_version == 1) {
		int32_t bytesRead = 0;
		Read(m_buf, 108, &bytesRead);
		m_box.m_bytesRead += (uint32_t)bytesRead;
		if (bytesRead != 108)
			return -1;
		timescale = LoadU32BE(m_buf + 16);
		durTicks = LoadU64BE(m_buf + 20) * 1000ULL;
	}

	m_slots[15].present = true;
	uint64_t durationMs = durTicks / (uint64_t)timescale;
	m_meta.duration = (int64_t)durationMs;
	m_slots[15].value.durationMs = durationMs;
	return SeekEndOfBox();
}

int32_t Mp4ParserBase::ParseTrak()
{
	Mp4Box saved(m_box);
	g_mp4ParseFlags |= 8U;

	int32_t ret;
	do {
		ret = ReadBoxHeader();
		if (ret != 0)
			break;
		uint32_t fourcc = *(const uint32_t *)m_box.m_type;
		if (fourcc == *(const uint32_t *)"tkhd")
			ret = ParseTkhd();
		else if (fourcc == *(const uint32_t *)"udta")
			ret = ParseUdta();
		else if (fourcc == *(const uint32_t *)"mdia")
			ret = ParseMdia();
		else
			ret = SkipBox();
		if (ret != 0)
			break;
	} while ((uint64_t)m_pos < saved.m_offset + saved.m_size);

	m_box = saved;
	return ret;
}

int32_t Mp4ParserBase::ParseTkhd()
{
	if (ReadFullBoxHeader() < 0)
		return -1;

	g_mp4ParseFlags |= 0x10U;
	if (m_box.m_version == 0) {
		int32_t bytesRead = 0;
		Read(m_buf, 76, &bytesRead);
		m_box.m_bytesRead += (uint32_t)bytesRead;
		if (bytesRead != 76)
			return -1;
	} else if (m_box.m_version == 1) {
		int32_t bytesRead = 0;
		Read(m_buf, 88, &bytesRead);
		m_box.m_bytesRead += (uint32_t)bytesRead;
		if (bytesRead != 88)
			return -1;
	}
	return SeekEndOfBox();
}

int32_t Mp4ParserBase::ParseUdta()
{
	Mp4Box saved(m_box);
	g_mp4ParseFlags |= 0x20U;

	int32_t ret;
	do {
		ret = ReadBoxHeader();
		if (ret != 0)
			break;
		ret = ParseUdtaChild();
		if (ret != 0)
			break;
	} while ((uint64_t)m_pos < saved.m_offset + saved.m_size);

	m_box = saved;
	return ret;
}

int32_t Mp4ParserBase::ParseMdia()
{
	Mp4Box saved(m_box);

	int32_t ret;
	do {
		ret = ReadBoxHeader();
		if (ret != 0)
			break;
		uint32_t fourcc = *(const uint32_t *)m_box.m_type;
		if (fourcc == *(const uint32_t *)"minf")
			ret = ParseMinf();
		else if (fourcc == *(const uint32_t *)"hdlr")
			ret = ParseHdlr();
		else if (fourcc == *(const uint32_t *)"mdhd")
			ret = ParseMdhd();
		else
			ret = SkipBox();
		if (ret != 0)
			break;
	} while ((uint64_t)m_pos < saved.m_offset + saved.m_size);

	m_box = saved;
	return ret;
}

int32_t Mp4ParserBase::ParseMdhd()
{
	if (ReadFullBoxHeader() != 0)
		return -1;

	if (m_parseMode != 1)
		return SeekEndOfBox();

	uint32_t timescale = 0;
	uint64_t dur = 0;
	bool valid = false;

	if (m_box.m_version == 0) {
		int32_t bytesRead = 0;
		Read(m_buf, 16, &bytesRead);
		m_box.m_bytesRead += (uint32_t)bytesRead;
		if (bytesRead != 16)
			return -1;
		timescale = LoadU32BE(m_buf + 8);
		dur = (uint64_t)LoadU32BE(m_buf + 12);
		valid = true;
	} else if (m_box.m_version == 1) {
		int32_t bytesRead = 0;
		Read(m_buf, 28, &bytesRead);
		m_box.m_bytesRead += (uint32_t)bytesRead;
		if (bytesRead != 28)
			return -1;
		timescale = LoadU32BE(m_buf + 16);
		dur = LoadU64BE(m_buf + 20);
		valid = true;
	}

	if (valid && timescale != 0) {
		m_slots[15].value.durationMs = (dur * 1000ULL) / (uint64_t)timescale;
		m_slots[15].present = true;
	}
	return SeekEndOfBox();
}

int32_t Mp4ParserBase::ParseMinf()
{
	Mp4Box saved(m_box);

	int32_t ret;
	do {
		ret = ReadBoxHeader();
		if (ret != 0)
			break;
		uint32_t fourcc = *(const uint32_t *)m_box.m_type;
		if (fourcc == *(const uint32_t *)"vmhd") {
			g_mp4ParseFlags |= 0x100U;
			return -1;
		}
		if (fourcc == *(const uint32_t *)"stbl")
			ret = ParseStbl();
		else
			ret = SkipBox();
		if (ret != 0)
			break;
	} while ((uint64_t)m_pos < saved.m_offset + saved.m_size);

	m_box = saved;
	return ret;
}

int32_t Mp4ParserBase::ParseMdat()
{
	return SkipBox();
}

int32_t Mp4ParserBase::ParseStbl()
{
	Mp4Box saved(m_box);

	int32_t ret;
	do {
		ret = ReadBoxHeader();
		if (ret != 0)
			break;
		if (*(const uint32_t *)m_box.m_type == *(const uint32_t *)"stsd")
			ret = ParseStsd();
		else
			ret = SkipBox();
		if (ret != 0)
			break;
	} while ((uint64_t)m_pos < saved.m_offset + saved.m_size);

	m_box = saved;
	return ret;
}

uint32_t __attribute__((noinline)) ReadU16Endian(const char *p, uint8_t bigEndian)
{
	uint8_t firstByte = (uint8_t)p[0];
	uint8_t secondByte = (uint8_t)p[1];
	if (bigEndian == 1)
		return (uint32_t)secondByte | ((uint32_t)firstByte << 8);
	return (uint32_t)firstByte | ((uint32_t)secondByte << 8);
}

int32_t Mp4ParserBase::ParseStsd()
{
	if (ReadFullBoxHeader() < 0)
		return -1;

	Mp4Box saved(m_box);

	int32_t bytesRead = 0;
	Read(m_buf, 4, &bytesRead);
	m_box.m_bytesRead += (uint32_t)bytesRead;
	if (bytesRead != 4)
		return -1;

	int32_t entryCount = (int32_t)LoadU32BE(m_buf);
	if (entryCount <= 0 || entryCount >= 10)
		return 0;

	int32_t ret = 0;
	do {
		ret = ReadBoxHeader();
		if (ret != 0)
			break;

		uint32_t fourcc = *(const uint32_t *)m_box.m_type;
		if (fourcc == *(const uint32_t *)"mp4a") {
			m_meta.containerType = 4;
			m_meta.codecType = 13;
			m_slots[12].present = true;
			m_slots[12].value.number = 13;

			int32_t entryRead = 0;
			Read(m_buf, 28, &entryRead);
			m_box.m_bytesRead += (uint32_t)entryRead;
			if (entryRead != 28) {
				ret = -1;
				break;
			}

			uint32_t chCount = ((uint32_t)m_buf[16] << 8) | (uint32_t)m_buf[17];
			uint32_t srFixed = LoadU32BE(m_buf + 24);
			uint32_t sampleRate = srFixed >> 16;
			m_meta.samplingRate = (int32_t)sampleRate;

			int32_t chType = 0;
			if (chCount != 0) {
				switch (chCount) {
				case 1: chType = 1; break;
				case 2: chType = 2; break;
				case 5: chType = 8; break;
				case 6: chType = 9; break;
				case 7: chType = 11; break;
				default: break;
				}
				m_slots[33].value.number = (uint32_t)chType;
				m_slots[33].present = true;
			}
			m_meta.channelType = chType;

			if (sampleRate != 0) {
				m_slots[31].value.number = sampleRate;
				m_slots[31].present = true;
			}

			if ((uint64_t)m_pos >= saved.m_offset + saved.m_size)
				break;

			Mp4Box mp4aSaved(m_box);
			ret = ReadBoxHeader();
			if (ret != 0)
				break;
			if (*(const uint32_t *)m_box.m_type == *(const uint32_t *)"esds") {
				ret = ParseEsds();
				if (ret != 0)
					break;
			}
			uint32_t subRead = m_box.m_bytesRead;
			m_box = mp4aSaved;
			m_box.m_bytesRead += subRead;
		} else if (fourcc == *(const uint32_t *)"alac") {
			m_slots[12].value.number = 0;
			m_slots[12].present = true;
			m_meta.codecType = 0;
			m_meta.containerType = 4;
		}

		ret = SeekEndOfBox();
	} while (ret == 0 && (uint64_t)m_pos < saved.m_offset + saved.m_size);

	m_box = saved;
	return ret;
}

int32_t Mp4ParserBase::ParseEsds()
{
	if (ReadFullBoxHeader() != 0)
		return -1;

	uint32_t rem = (uint32_t)m_box.m_size - m_box.m_headerSize;
	if (rem > 0x400)
		return -1;

	int32_t bytesRead = 0;
	Read(m_buf, rem, &bytesRead);
	m_box.m_bytesRead += (uint32_t)bytesRead;
	if ((uint32_t)bytesRead != rem)
		return -1;

	uint8_t *p = m_buf;
	ParseEsdsDescriptor(&p, (int32_t)rem, 0);
	return SeekEndOfBox();
}

int32_t Mp4ParserBase::ParseHdlr()
{
	int32_t bytesRead = 0;
	Read(m_buf, 8, &bytesRead);
	m_box.m_bytesRead += (uint32_t)bytesRead;
	if (bytesRead != 8)
		return -1;

	if (sce_paf_memcmp(m_buf + 4, "vide", 4) == 0)
		g_mp4ParseFlags |= 0x100U;
	return SeekEndOfBox();
}

int32_t Mp4ParserBase::ParseUuidPayload()
{
	return SeekEndOfBox();
}

int32_t Mp4ParserBase::ParseFree()
{
	g_mp4ParseFlags |= 0x40U;
	return SkipBox();
}

int32_t Mp4ParserBase::ParseEsdsDescriptor(uint8_t **inOutPtr, int32_t size, int32_t depth)
{
	if (depth > 32)
		return -1;

	uint8_t *p = *inOutPtr;
	const uint32_t aacSampleRates[13] = {
		96000, 88200, 64000, 48000, 44100, 32000,
		24000, 22050, 16000, 12000, 11025, 8000, 7350
	};

	while (size > 0) {
		uint8_t tag = *p++;
		int32_t padCount = 0;
		uint8_t lenByte = *p;
		while (lenByte == 0x80 && padCount < 3) {
			p++;
			padCount++;
			lenByte = *p;
		}
		uint8_t *lenPtr = p;
		p++;
		uint8_t *payloadStart = p;

		if (tag == 3) {
			p = lenPtr + 4;
			depth++;
		} else if (tag == 4) {
			if (*p != 64) {
				*inOutPtr = p;
				return 0;
			}
			uint32_t maxBitrate = LoadU32BE(lenPtr + 6);
			m_meta.bitrate = (int32_t)maxBitrate;
			uint32_t avgBitrate = LoadU32BE(lenPtr + 10);
			p = lenPtr + 14;
			depth++;
			if (avgBitrate != 0) {
				m_slots[13].value.number = avgBitrate;
				m_slots[13].present = true;
				m_meta.bitrate = (int32_t)avgBitrate;
			}
		} else if (tag == 5) {
			depth++;
			uint32_t sr = 0;
			uint32_t srIdx = (*(const uint16_t *)p >> 7) & 0xFU;
			if (srIdx == 15) {
				uint32_t packed = (uint32_t)payloadStart[1] | ((uint32_t)payloadStart[2] << 8) |
					((uint32_t)payloadStart[3] << 16) | ((uint32_t)payloadStart[4] << 24);
				sr = (packed >> 7) & 0xFFFFFFU;
				p = lenPtr + lenByte + 1;
			} else {
				if (srIdx <= 12)
					sr = aacSampleRates[srIdx];
				p = payloadStart + lenByte;
			}
			if (sr != 0) {
				m_slots[31].value.number = sr;
				m_slots[31].present = true;
			}
		} else {
			depth++;
			p = payloadStart + lenByte;
		}

		int32_t remOuter = size - (int32_t)(p - *inOutPtr);
		int32_t remChild = (int32_t)lenByte - (int32_t)(p - payloadStart);
		if (remChild != 0) {
			if (ParseEsdsDescriptor(&p, remChild, ++depth) != 0)
				return -1;
		}
		size = remOuter - remChild;
	}

	*inOutPtr = p;
	return 0;
}

int32_t Mp4ParserBase::ParseMeta()
{
	if (ReadFullBoxHeader() < 0)
		return -1;

	Mp4Box saved(m_box);
	uint32_t prevFlags = g_mp4ParseFlags;
	g_mp4ParseFlags = prevFlags | 0x200U;

	int32_t ret = 0;
	if ((prevFlags & 0x800U) != 0) {
		uint32_t skipCount = 0;
		do {
			if (skipCount >= 2)
				break;
			ret = ReadBoxHeader();
			if (ret != 0)
				break;
			if (m_box.TypeNotEqualsShifted(0x00000000D2D8E6E8ULL, 1)) {
				ret = SkipBox();
				if (ret != 0)
					break;
				skipCount++;
			} else {
				ret = ParseIlst();
				if (ret != 0)
					break;
			}
		} while ((uint64_t)m_pos < saved.m_offset + saved.m_size);
	} else {
		ret = SkipBox();
	}

	m_box = saved;
	return ret;
}

int32_t Mp4ParserBase::ParseIlst()
{
	Mp4Box saved(m_box);
	int32_t ret = 0;

	for (;;) {
		ret = ReadBoxHeader();
		if (ret != 0)
			break;

		Mp4Box itemBox(m_box);
		ret = ReadBoxHeader();
		if (ret != 0)
			break;

		uint32_t rem = (uint32_t)m_box.m_size - m_box.m_bytesRead;
		if (rem <= 8 || rem > 0x400)
			break;

		ret = ReadBoxData(rem, NULL);
		if ((uint32_t)ret != rem)
			break;

		uint32_t dataLen = rem - 8;
		for (const Mp4MetaTagDef *def = s_mp4TagTable; def->name != NULL; ++def) {
			if (!itemBox.TypeNotEqualsShifted(def->ilstAtomShifted, 1)) {
				if (def->kind == 9) {
					if (m_slots[def->slot].value.ptr == NULL) {
						void *copy = sce_paf_malloc(dataLen);
						if (copy != NULL) {
							sce_paf_memcpy(copy, m_buf + 8, dataLen);
							m_slots[def->slot].value.ptr = copy;
							m_slots[def->slot].size = dataLen;
							m_slots[def->slot].present = true;
						}
					}
				} else if (def->kind == 2) {
					m_slots[def->slot].value.number = m_buf[11];
					m_slots[def->slot].present = true;
					m_slots[def->slot + 1].value.number = m_buf[13];
					m_slots[def->slot + 1].present = true;
				}
			}
		}

		m_box = itemBox;
		ret = SeekEndOfBox();
		if ((uint64_t)m_pos >= saved.m_offset + saved.m_size)
			break;
	}

	m_box = saved;
	return ret;
}

int32_t Mp4ParserBase::ParseUuid()
{
	if (m_box.CompareUuid(s_uuidSonyMeta1) != 0) {
		if (m_box.CompareUuid(s_uuidSonyMeta2) != 0)
			return SkipBox();
		g_mp4ParseFlags |= 0x800U;
	}

	Mp4Box saved(m_box);
	g_mp4ParseFlags |= 0x400U;

	int32_t ret;
	do {
		ret = ReadBoxHeader();
		if (ret != 0)
			break;
		if (m_parseMode == 1 &&
		    !m_box.TypeNotEquals("uuid") &&
		    sce_paf_memcmp(m_box.m_uuid, s_uuidSonyId3, 16) == 0) {
			ret = ParseUuidPayload();
		} else {
			ret = SkipBox();
		}
		if (ret != 0)
			break;
	} while ((uint64_t)m_pos < saved.m_offset + saved.m_size);

	m_box = saved;
	return ret;
}

int32_t Mp4ParserBase::Parse3gpTextAtom(paf::string *out)
{
	uint32_t rem = (uint32_t)m_box.m_size - m_box.m_bytesRead;
	if (rem == 0 || rem >= 0xFFFF)
		return -1;

	void *buf = sce_paf_malloc(rem);
	if (buf == NULL)
		return -1;

	int32_t ret;
	if ((uint32_t)ReadBoxData(rem, buf) == rem) {
		ret = Decode3gpText(rem, buf, out);
		if (ret != 0)
			ret = 0;
	} else {
		ret = -1;
	}
	sce_paf_free(buf);
	return ret;
}

int32_t Mp4ParserBase::ParseAlbm()
{
	uint32_t rem = (uint32_t)m_box.m_size - m_box.m_bytesRead;
	if (rem <= 6 || rem >= 0x7FFF)
		return -1;

	uint8_t *buf = (uint8_t *)sce_paf_malloc(rem);
	if (buf == NULL)
		return -1;

	uint32_t textBytes = 0;
	int32_t ret = ReadBoxData(rem, buf);
	if ((uint32_t)ret == rem) {
		char *copy = new char[rem + 1];
		if (copy != NULL) {
			sce_paf_memcpy(copy, buf, rem);
			copy[rem] = 0;

			paf::string decoded;
			paf::string raw(copy + 6);
			if (reinterpret_cast<const ThreeGpText *>(copy)->firstCodeUnit == 0xFFFE) {
				TextEncodingConverter conv;
				if (conv.SjisToUtf8(&raw, &decoded) != 0)
					decoded = raw;
				textBytes = (uint32_t)(sce_paf_wcslen(reinterpret_cast<const wchar_t *>(copy + 6)) * 2 + 2);
			} else {
				size_t len = sce_paf_strlen(copy + 6);
				decoded = raw;
				textBytes = (uint32_t)(len + 1);
			}
			m_meta.albumName = decoded;
			ret = 0;
			delete[] copy;
		}
	}

	if (rem > textBytes + 6) {
		uint8_t track = buf[textBytes + 6];
		if (track != 0) {
			m_slots[16].value.number = track;
			m_slots[16].present = true;
			m_meta.trackNum = track;
		}
	}
	sce_paf_free(buf);
	return ret;
}

int32_t Mp4ParserBase::ParseYrrc()
{
	uint32_t rem = (uint32_t)m_box.m_size - m_box.m_bytesRead;
	if (rem == 0 || rem > 7)
		return -1;

	int32_t ret = ReadBoxData(rem, NULL);
	if ((uint32_t)ret != rem)
		return ret;

	uint16_t year = (uint16_t)ReadU16Endian(reinterpret_cast<const char *>(m_buf + 4), 1);
	char yearStr[64];
	sce_paf_snprintf(yearStr, sizeof(yearStr), "%lld", (int64_t)year);
	paf::string s(yearStr, sce_paf_strlen(yearStr));
	m_meta.releasedDate = s;
	return 0;
}

int32_t Mp4ParserBase::ParseUdtaChild()
{
	paf::string text;
	text.clear();

	if (!m_box.TypeNotEquals("meta"))
		return ParseMeta();

	if (!m_box.TypeNotEquals("titl")) {
		int32_t ret = Parse3gpTextAtom(&text);
		if (ret == 0)
			m_meta.title = text;
		return ret;
	}

	if (!m_box.TypeNotEquals("dscp")) {
		int32_t ret = Parse3gpTextAtom(&text);
		if (ret == 0)
			m_meta.comment = text;
		return ret;
	}

	if (!m_box.TypeNotEquals("cprt"))
		return Parse3gpTextAtom(&text);

	if (!m_box.TypeNotEquals("perf")) {
		int32_t ret = Parse3gpTextAtom(&text);
		if (ret == 0)
			m_meta.artist = text;
		return ret;
	}

	if (!m_box.TypeNotEquals("gnre")) {
		int32_t ret = Parse3gpTextAtom(&text);
		if (ret == 0)
			m_meta.genre = text;
		return ret;
	}

	if (!m_box.TypeNotEquals("clsf") || !m_box.TypeNotEquals("kywd"))
		return Parse3gpTextAtom(&text);

	if (!m_box.TypeNotEquals("albm"))
		return ParseAlbm();

	if (!m_box.TypeNotEquals("yrrc"))
		return ParseYrrc();

	return SkipBox();
}

int32_t Mp4ParserBase::Decode3gpText(size_t size, const void *buf, paf::string *out)
{
	char *copy = new char[size + 1];
	if (copy != NULL) {
		sce_paf_memcpy(copy, buf, size);
		copy[size] = 0;

		if (reinterpret_cast<const ThreeGpText *>(copy)->firstCodeUnit == 0xFFFE) {
			TextEncodingConverter conv;
			paf::string raw(copy + 6);
			if (conv.SjisToUtf8(&raw, out) != 0)
				*out = raw;
		} else {
			*out = copy + 6;
		}
		delete[] copy;
	}
	return 0;
}

int32_t Mp4ParserBase::StoreRawTagSlot(size_t size, const void *data)
{
	int32_t slot;
	switch (m_box.m_type[0]) {
	case 'a': slot = 19; break;
	case 'c': slot = 1;  break;
	case 'd': slot = 26; break;
	case 'g': slot = 14; break;
	case 'p': slot = 18; break;
	case 't': slot = 8;  break;
	default:  return 0;
	}

	void *copy = sce_paf_malloc(size + 1);
	if (copy == NULL)
		return -1;

	sce_paf_memcpy(copy, data, size);
	m_slots[slot].size = (uint32_t)size;
	m_slots[slot].value.ptr = copy;
	m_slots[slot].present = true;
	return 0;
}

int32_t Mp4ParserBase::DefaultTagStatus()
{
	return 0;
}

int32_t Mp4ParserBase::ConvertSjisBuffer(const void *src, size_t size, char *outBuf, int32_t retVal)
{
	if (src == NULL || size == 0) {
		if (outBuf != NULL)
			delete[] outBuf;
		return retVal;
	}

	bool failed = false;
	char *copy = new char[size + 1];
	if (copy != NULL) {
		sce_paf_memcpy(copy, src, size);
		copy[size] = 0;

		TextEncodingConverter conv;
		paf::string sjis(copy, sce_paf_strlen(copy));
		paf::string utf8;
		if (conv.SjisToUtf8(&sjis, &utf8) == 0 && !utf8.empty()) {
			outBuf = new char[utf8.size() + 1];
			sce_paf_memcpy(outBuf, utf8.c_str(), utf8.size());
			outBuf[utf8.size()] = 0;
		}
		delete[] copy;
	} else {
		failed = true;
	}

	if (failed && outBuf != NULL)
		delete[] outBuf;

	return retVal;
}

} /* namespace metagen */

extern "C" bool IsVideoMp4File(const char *path)
{
	metagen::Mp4VideoChecker checker;
	if (checker.AllocScratchBuffer() != 0 || checker.OpenAndParse(path) != 0)
		return false;

	bool hasVideo = checker.HasVideo();
	checker.FreeScratchBuffer();
	checker.ClearTags();
	return hasVideo;
}
