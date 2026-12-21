/*
 * musiccore_mp4_sub.cpp: MP4 atom/box data models, parsers, and sample table
 * (3.650.011-CEX: 0x811FF930..0x8120305B).
 */
#include "musiccore_mp4_sub.h"
#include <std/string.h>

static const uint32_t s_aacSampleRates[16] = {
	96000u, 88200u, 64000u, 48000u,
	44100u, 32000u, 24000u, 22050u,
	16000u, 12000u, 11025u,  8000u,
	 7350u,     0u,     0u,     0u
};

static inline uint32_t mp4ReadBe32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) |
	       ((uint32_t)p[1] << 16) |
	       ((uint32_t)p[2] << 8)  |
	       (uint32_t)p[3];
}

static inline uint16_t mp4ReadBe16(const uint8_t *p)
{
	return (uint16_t)(((uint16_t)p[0] << 8) | (uint16_t)p[1]);
}

static inline uint64_t mp4ReadBe64(const uint8_t *p)
{
	return ((uint64_t)mp4ReadBe32(p) << 32) | (uint64_t)mp4ReadBe32(p + 4);
}

static uint32_t mp4ReadDescrLength(const uint8_t *buf, uint32_t maxLen,
				   uint32_t *outBytesUsed)
{
	uint32_t len = 0;
	uint32_t used = 0;
	while (used < maxLen && used < 4u) {
		uint8_t b = buf[used++];
		len = (len << 7) | (uint32_t)(b & 0x7Fu);
		if ((b & 0x80u) == 0u)
			break;
	}
	if (outBytesUsed != NULL)
		*outBytesUsed = used;
	return len;
}

/* =========================================================================
 * Mp4BoxBase (0x811FFC28..0x811FFC73)
 * ========================================================================= */

Mp4BoxBase::Mp4BoxBase()
	: m_boxOffset(0),
	  m_boxSize(0),
	  m_payloadOffset(0),
	  m_payloadSize(0),
	  m_valid(0)
{
	m_boxType[0] = 0;
	m_boxType[1] = 0;
	m_boxType[2] = 0;
	m_boxType[3] = 0;
}

Mp4BoxBase::~Mp4BoxBase()
{
}

void Mp4BoxBase::SetBoxSize(uint32_t size)
{
	m_boxSize = size;
}

void Mp4BoxBase::SetBoxType(const char *type)
{
	if (type != NULL)
		sce_paf_memcpy(m_boxType, type, 4);
}

void Mp4BoxBase::SetBoxOffset(uint32_t offset)
{
	m_boxOffset = offset;
}

/* 0x811FFC4C */
__attribute__((noinline)) void Mp4BoxBase::ClearPayloadSize()
{
	m_payloadSize = 0;
}

__attribute__((noinline)) void Mp4BoxBase::Reset()
{
	m_boxOffset = 0;
	m_boxSize = 0;
	m_boxType[0] = 0;
	m_boxType[1] = 0;
	m_boxType[2] = 0;
	m_boxType[3] = 0;
	m_payloadOffset = 0;
	m_payloadSize = 0;
	m_valid = 0;
}

/* =========================================================================
 * Mp4BoxParserBase (0x811FFC74..0x811FFF5B)
 * ========================================================================= */

Mp4BoxParserBase::Mp4BoxParserBase(MusicCoreFileStream *stream, uint8_t slot)
	: m_stream(stream),
	  m_slot(slot)
{
}

Mp4BoxParserBase::~Mp4BoxParserBase()
{
}

/* 0x811FFC96 */
int Mp4BoxParserBase::ParseBoxHeader(uint32_t offset, uint32_t *outBoxSize,
				     uint8_t *outType, uint32_t *outHeaderSize,
				     int *outErr)
{
	if (m_stream == NULL || outBoxSize == NULL || outType == NULL ||
	    outHeaderSize == NULL || outErr == NULL) {
		if (outErr != NULL)
			*outErr = -1;
		return 0;
	}

	uint8_t *hdr = (uint8_t *)m_stream->ReadSync(m_slot, (int)offset, 8, outErr);
	if (hdr == NULL)
		return 0;

	uint32_t size32 = mp4ReadBe32(hdr);
	sce_paf_memcpy(outType, hdr + 4, 4);
	uint32_t hdrSize = 8u;

	if (size32 == 1u) {
		uint8_t *ext = (uint8_t *)m_stream->ReadSync(m_slot, (int)(offset + 8u), 8, outErr);
		if (ext == NULL)
			return 0;
		uint64_t size64 = mp4ReadBe64(ext);
		if (size64 > 0x7FFFFFFFull || size64 < 16ull) {
			*outErr = (int)0x80280021u;
			return 0;
		}
		size32 = (uint32_t)size64;
		hdrSize = 16u;
	} else if (size32 == 0u) {
		int fileSize = m_stream->GetSize();
		if (fileSize <= (int)offset) {
			*outErr = (int)0x80280021u;
			return 0;
		}
		size32 = (uint32_t)(fileSize - (int)offset);
	} else if (size32 < 8u) {
		*outErr = (int)0x80280021u;
		return 0;
	}

	*outBoxSize = size32;
	*outHeaderSize = hdrSize;
	*outErr = 0;
	return 1;
}

/* 0x811FFDC2 */
int Mp4BoxParserBase::FindChildBox(const Mp4BoxBase *parent, const char *fourcc,
				   uint32_t startOffset, uint32_t *outBoxOffset,
				   uint32_t *outBoxSize, uint32_t *outHeaderSize,
				   int *outErr)
{
	if (m_stream == NULL || fourcc == NULL || outBoxOffset == NULL ||
	    outBoxSize == NULL || outHeaderSize == NULL || outErr == NULL) {
		if (outErr != NULL)
			*outErr = -1;
		return 0;
	}

	uint32_t cur = startOffset;
	uint32_t endPos = 0;
	if (parent != NULL) {
		if (cur == 0u)
			cur = parent->m_payloadOffset;
		endPos = parent->m_boxOffset + parent->m_boxSize;
	} else {
		int fsz = m_stream->GetSize();
		if (fsz <= 0) {
			*outErr = (int)0x80280021u;
			return 0;
		}
		endPos = (uint32_t)fsz;
	}

	while (cur + 8u <= endPos) {
		uint32_t boxSize = 0;
		uint32_t hdrSize = 0;
		uint8_t boxType[4];
		if (ParseBoxHeader(cur, &boxSize, boxType, &hdrSize, outErr) == 0)
			return 0;
		if (boxSize < hdrSize || cur + boxSize > endPos) {
			*outErr = (int)0x80280021u;
			return 0;
		}
		if (sce_paf_memcmp(boxType, fourcc, 4) == 0) {
			*outBoxOffset = cur;
			*outBoxSize = boxSize;
			*outHeaderSize = hdrSize;
			*outErr = 0;
			return 1;
		}
		cur += boxSize;
	}

	*outErr = (int)0x80280021u;
	return 0;
}

/* =========================================================================
 * Mp4FullBoxBase / Mp4FullBoxParserBase (0x81200188..0x81200323)
 * ========================================================================= */

Mp4FullBoxBase::Mp4FullBoxBase()
	: Mp4BoxBase(),
	  m_version(0),
	  m_fullPayloadOffset(0)
{
	m_flags[0] = 0;
	m_flags[1] = 0;
	m_flags[2] = 0;
}

Mp4FullBoxBase::~Mp4FullBoxBase()
{
}

__attribute__((noinline)) void Mp4FullBoxBase::ResetFullBox()
{
	Reset();
	m_version = 0;
	m_flags[0] = 0;
	m_flags[1] = 0;
	m_flags[2] = 0;
	m_fullPayloadOffset = 0;
}

Mp4FullBoxParserBase::Mp4FullBoxParserBase(MusicCoreFileStream *stream, uint8_t slot)
	: Mp4BoxParserBase(stream, slot)
{
}

Mp4FullBoxParserBase::~Mp4FullBoxParserBase()
{
}

/* 0x812001E2 */
int Mp4FullBoxParserBase::ParseFullHeader(const Mp4BoxBase *parent, const char *fourcc,
					  Mp4FullBoxBase *outBox, int *outErr)
{
	if (outBox == NULL || outErr == NULL) {
		if (outErr != NULL)
			*outErr = -1;
		return 0;
	}

	uint32_t boxOffset = 0;
	uint32_t boxSize = 0;
	uint32_t hdrSize = 0;
	if (FindChildBox(parent, fourcc, 0u, &boxOffset, &boxSize, &hdrSize, outErr) == 0)
		return 0;
	if (boxSize < hdrSize + 4u) {
		*outErr = (int)0x80280021u;
		return 0;
	}

	uint8_t *vf = (uint8_t *)m_stream->ReadSync(m_slot, (int)(boxOffset + hdrSize), 4, outErr);
	if (vf == NULL)
		return 0;

	outBox->m_boxOffset = boxOffset;
	outBox->m_boxSize = boxSize;
	outBox->SetBoxType(fourcc);
	outBox->m_payloadOffset = boxOffset + hdrSize;
	outBox->m_payloadSize = boxSize - hdrSize;
	outBox->m_version = vf[0];
	outBox->m_flags[0] = vf[1];
	outBox->m_flags[1] = vf[2];
	outBox->m_flags[2] = vf[3];
	outBox->m_fullPayloadOffset = boxOffset + hdrSize + 4u;
	outBox->m_valid = 1;
	*outErr = 0;
	return 1;
}

/* =========================================================================
 * Mp4ContainerBoxBase / Mp4ContainerBoxParserBase (0x812004D0..0x812005A3)
 * ========================================================================= */

Mp4ContainerBoxBase::Mp4ContainerBoxBase()
	: Mp4FullBoxBase()
{
}

Mp4ContainerBoxBase::~Mp4ContainerBoxBase()
{
}

Mp4ContainerBoxParserBase::Mp4ContainerBoxParserBase(MusicCoreFileStream *stream, uint8_t slot)
	: Mp4FullBoxParserBase(stream, slot)
{
}

Mp4ContainerBoxParserBase::~Mp4ContainerBoxParserBase()
{
}

/* 0x81200580 */
__attribute__((noinline)) int Mp4ContainerBoxParserBase::ParseContainerHeader(
	const Mp4BoxBase *parent, const char *fourcc, Mp4FullBoxBase *outBox, int *outErr)
{
	if (ParseFullHeader(parent, fourcc, outBox, outErr) == 0)
		return 0;
	outBox->m_fullPayloadOffset = outBox->m_payloadOffset;
	*outErr = 0;
	return 1;
}

/* 0x81200600 / 0x81200618 / 0x81200634 */
Mp4ContainerParser::Mp4ContainerParser(MusicCoreFileStream *stream, uint8_t slot)
	: Mp4BoxParserBase(stream, slot)
{
}

Mp4ContainerParser::~Mp4ContainerParser()
{
}

/* 0x81200580 / 0x81200654 */
int Mp4BoxParserBase::ParseContainer(const Mp4BoxBase *parent, const char *fourcc,
				     Mp4BoxBase *outBox, int *outErr)
{
	if (outBox == NULL || outErr == NULL) {
		if (outErr != NULL)
			*outErr = -1;
		return 0;
	}

	uint32_t boxOffset = 0;
	uint32_t boxSize = 0;
	uint32_t hdrSize = 0;
	if (FindChildBox(parent, fourcc, 0u, &boxOffset, &boxSize, &hdrSize, outErr) == 0)
		return 0;

	outBox->m_boxOffset = boxOffset;
	outBox->m_boxSize = boxSize;
	outBox->SetBoxType(fourcc);
	outBox->m_payloadOffset = boxOffset + hdrSize;
	outBox->m_payloadSize = boxSize - hdrSize;
	outBox->m_valid = 1;
	*outErr = 0;
	return 1;
}

/* =========================================================================
 * Mp4SampleEntryBoxBase / Mp4SampleEntryParserBase (0x81200984..0x81200AC3)
 * ========================================================================= */

Mp4SampleEntryBoxBase::Mp4SampleEntryBoxBase()
	: Mp4BoxBase(),
	  m_dataRefIndex(0),
	  m_entryPayloadOffset(0),
	  m_entryPayloadSize(0)
{
	sce_paf_memset(m_reservedEntry, 0, sizeof(m_reservedEntry));
}

Mp4SampleEntryBoxBase::~Mp4SampleEntryBoxBase()
{
}

Mp4SampleEntryParserBase::Mp4SampleEntryParserBase(MusicCoreFileStream *stream, uint8_t slot)
	: Mp4BoxParserBase(stream, slot)
{
}

Mp4SampleEntryParserBase::~Mp4SampleEntryParserBase()
{
}

/* 0x81200A30 */
int Mp4SampleEntryParserBase::ParseSampleEntry(const Mp4BoxBase *parent, const char *fourcc,
					       uint32_t startOffset,
					       Mp4SampleEntryBoxBase *outBox, int *outErr)
{
	if (outBox == NULL || outErr == NULL) {
		if (outErr != NULL)
			*outErr = -1;
		return 0;
	}

	uint32_t boxOffset = 0;
	uint32_t boxSize = 0;
	uint32_t hdrSize = 0;
	if (FindChildBox(parent, fourcc, startOffset, &boxOffset, &boxSize, &hdrSize, outErr) == 0)
		return 0;
	if (boxSize < hdrSize + 8u) {
		*outErr = (int)0x80280021u;
		return 0;
	}

	uint8_t *hdr = (uint8_t *)m_stream->ReadSync(m_slot, (int)(boxOffset + hdrSize), 8, outErr);
	if (hdr == NULL)
		return 0;

	static const uint8_t kZero6[6] = { 0, 0, 0, 0, 0, 0 };
	if (sce_paf_memcmp(hdr, kZero6, 6) != 0) {
		*outErr = (int)0x80280021u;
		return 0;
	}

	outBox->m_boxOffset = boxOffset;
	outBox->m_boxSize = boxSize;
	outBox->SetBoxType(fourcc);
	outBox->m_payloadOffset = boxOffset + hdrSize;
	outBox->m_payloadSize = boxSize - hdrSize;
	sce_paf_memcpy(outBox->m_reservedEntry, hdr, 6);
	outBox->m_dataRefIndex = mp4ReadBe16(hdr + 6);
	outBox->m_entryPayloadOffset = boxOffset + hdrSize + 8u;
	outBox->m_entryPayloadSize = boxSize - hdrSize - 8u;
	outBox->m_valid = 1;
	*outErr = 0;
	return 1;
}

/* =========================================================================
 * Mp4SampleTableBoxBase / Mp4SampleTableParserBase
 * ========================================================================= */

Mp4SampleTableBoxBase::Mp4SampleTableBoxBase()
	: Mp4FullBoxBase()
{
}

Mp4SampleTableBoxBase::~Mp4SampleTableBoxBase()
{
}

Mp4SampleTableParserBase::Mp4SampleTableParserBase(MusicCoreFileStream *stream, uint8_t slot)
	: Mp4FullBoxParserBase(stream, slot)
{
}

Mp4SampleTableParserBase::~Mp4SampleTableParserBase()
{
}

__attribute__((noinline)) Mp4FileTypeBoxBase::Mp4FileTypeBoxBase()
	: Mp4BoxBase(),
	  m_tableFlags(0),
	  m_tableSize(0)
{
}

__attribute__((noinline)) Mp4FileTypeBoxBase::~Mp4FileTypeBoxBase()
{
}

__attribute__((noinline)) Mp4FileTypeParserBase::Mp4FileTypeParserBase(MusicCoreFileStream *stream, uint8_t slot)
	: Mp4BoxParserBase(stream, slot)
{
}

__attribute__((noinline)) Mp4FileTypeParserBase::~Mp4FileTypeParserBase()
{
}

/* =========================================================================
 * Mp4EsdsBox / Mp4EsdsParser (0x811FF930..0x811FFC27)
 * ========================================================================= */

Mp4EsdsBox::Mp4EsdsBox()
	: Mp4ContainerBoxBase(),
	  m_sampleRate(0),
	  m_sbrSampleRate(0),
	  m_channels(0),
	  m_objectType(0),
	  m_hasSbr(0),
	  m_frameLengthFlag(0),
	  m_maxBitrate(0),
	  m_avgBitrate(0)
{
}

Mp4EsdsBox::~Mp4EsdsBox()
{
}

uint32_t Mp4EsdsBox::GetChildOffset() const
{
	return 0u;
}

uint32_t Mp4EsdsBox::GetSampleRate() const
{
	return m_sampleRate;
}

uint8_t Mp4EsdsBox::GetChannels() const
{
	return m_channels;
}

Mp4EsdsParser::Mp4EsdsParser(MusicCoreFileStream *stream, uint8_t slot)
	: Mp4ContainerBoxParserBase(stream, slot)
{
}

Mp4EsdsParser::~Mp4EsdsParser()
{
}

/* 0x811FF9FC */
int Mp4EsdsParser::Parse(uint32_t offset, uint32_t size, Mp4EsdsBox *outBox, int *outErr)
{
	if (m_stream == NULL || outBox == NULL || outErr == NULL) {
		if (outErr != NULL)
			*outErr = -1;
		return 0;
	}
	if (offset == 0u && size == 0u)
		return ParseContainerHeader(NULL, "esds", outBox, outErr);

	uint32_t boxOffset = 0;
	uint32_t boxSize = 0;
	uint32_t hdrSize = 0;
	uint32_t cur = offset;
	uint32_t endPos = offset + size;
	int found = 0;

	while (cur + 8u <= endPos) {
		uint8_t boxType[4];
		if (ParseBoxHeader(cur, &boxSize, boxType, &hdrSize, outErr) == 0)
			return 0;
		if (boxSize < hdrSize || cur + boxSize > endPos) {
			*outErr = (int)0x80280021u;
			return 0;
		}
		if (sce_paf_memcmp(boxType, "esds", 4) == 0) {
			boxOffset = cur;
			found = 1;
			break;
		}
		cur += boxSize;
	}
	if (!found || boxSize < hdrSize + 4u) {
		*outErr = (int)0x80280021u;
		return 0;
	}

	uint32_t payloadLen = boxSize - hdrSize;
	if (payloadLen > 1024u)
		payloadLen = 1024u;
	uint8_t *buf = (uint8_t *)m_stream->ReadSync(m_slot, (int)(boxOffset + hdrSize),
						     (int)payloadLen, outErr);
	if (buf == NULL)
		return 0;

	outBox->m_boxOffset = boxOffset;
	outBox->m_boxSize = boxSize;
	outBox->SetBoxType("esds");
	outBox->m_payloadOffset = boxOffset + hdrSize;
	outBox->m_payloadSize = boxSize - hdrSize;
	outBox->m_version = buf[0];
	outBox->m_flags[0] = buf[1];
	outBox->m_flags[1] = buf[2];
	outBox->m_flags[2] = buf[3];
	outBox->m_fullPayloadOffset = boxOffset + hdrSize + 4u;

	uint32_t pos = 4u;
	if (pos >= payloadLen || buf[pos] != 0x03u) {
		*outErr = (int)0x80280021u;
		return 0;
	}
	pos++;
	uint32_t used = 0;
	uint32_t esLen = mp4ReadDescrLength(buf + pos, payloadLen - pos, &used);
	pos += used;
	if (pos + 3u > payloadLen || esLen < 3u) {
		*outErr = (int)0x80280021u;
		return 0;
	}
	uint8_t esFlags = buf[pos + 2u];
	pos += 3u;
	if ((esFlags & 0x80u) != 0u)
		pos += 2u;
	if ((esFlags & 0x40u) != 0u) {
		if (pos >= payloadLen) {
			*outErr = (int)0x80280021u;
			return 0;
		}
		pos += 1u + (uint32_t)buf[pos];
	}
	if ((esFlags & 0x20u) != 0u)
		pos += 2u;

	if (pos >= payloadLen || buf[pos] != 0x04u) {
		*outErr = (int)0x80280021u;
		return 0;
	}
	pos++;
	uint32_t dcdLen = mp4ReadDescrLength(buf + pos, payloadLen - pos, &used);
	pos += used;
	if (pos + 13u > payloadLen || dcdLen < 13u) {
		*outErr = (int)0x80280021u;
		return 0;
	}
	uint8_t objTypeIndication = buf[pos];
	if (objTypeIndication != 0x40u) {
		*outErr = (int)0x80280021u;
		return 0;
	}
	outBox->m_maxBitrate = mp4ReadBe32(buf + pos + 5u);
	outBox->m_avgBitrate = mp4ReadBe32(buf + pos + 9u);
	pos += 13u;

	if (pos >= payloadLen || buf[pos] != 0x05u) {
		*outErr = (int)0x80280021u;
		return 0;
	}
	pos++;
	uint32_t dsiLen = mp4ReadDescrLength(buf + pos, payloadLen - pos, &used);
	pos += used;
	if (pos + dsiLen > payloadLen || dsiLen < 2u) {
		*outErr = (int)0x80280021u;
		return 0;
	}

	if (ParseAudioSpecificConfig(buf + pos, dsiLen, outBox, outErr) == 0)
		return 0;

	outBox->m_valid = 1;
	*outErr = 0;
	return 1;
}

/* 0x81200580 */
__attribute__((noinline)) int Mp4EsdsParser::ParseEsdsHeader(const Mp4BoxBase *parent,
							     const char *fourcc,
							     Mp4FullBoxBase *outBox, int *outErr)
{
	if (ParseFullHeader(parent, fourcc, outBox, outErr) == 0)
		return 0;
	outBox->m_fullPayloadOffset = outBox->m_payloadOffset;
	*outErr = 0;
	return 1;
}

/* 0x8120111A */
static __attribute__((noinline)) uint32_t mp4ReadBits(const uint8_t *buf,
						      uint32_t bitOffset, uint8_t bitCount)
{
	uint32_t endBit = bitOffset + bitCount;
	uint32_t endByte = endBit >> 3;
	uint32_t curByte = bitOffset >> 3;
	uint32_t result = 0;
	if (curByte <= endByte) {
		const uint8_t *p = buf + curByte;
		do {
			uint32_t startBitInByte = (curByte == (bitOffset >> 3)) ? (bitOffset & 7u) : 0u;
			uint32_t endBitInByte = (curByte == endByte) ? (endBit & 7u) : 8u;
			uint32_t bits = endBitInByte - startBitInByte;
			uint8_t byteVal = *p++;
			++curByte;
			result = (result << bits) |
				 ((byteVal >> (8u - endBitInByte)) &
				  static_cast<uint8_t>((1u << bits) - 1u));
		} while (curByte <= endByte);
	}
	return result;
}

/* 0x811FFBF8 */
int Mp4EsdsParser::ParseAudioSpecificConfig(const uint8_t *buf, uint32_t size,
					    Mp4EsdsBox *outBox, int *outErr)
{
	if (buf == NULL || size < 2u || outBox == NULL || outErr == NULL) {
		if (outErr != NULL)
			*outErr = (int)0x80280021u;
		return 0;
	}

	uint8_t objType = static_cast<uint8_t>(mp4ReadBits(buf, 0, 5));
	uint8_t srIdx = static_cast<uint8_t>(mp4ReadBits(buf, 5, 4));
	uint8_t chCfg = static_cast<uint8_t>(mp4ReadBits(buf, 9, 4));
	uint8_t frameLenFlag = static_cast<uint8_t>(mp4ReadBits(buf, 13, 1));

	if (objType != 2u && objType != 5u) {
		*outErr = (int)0x80280021u;
		return 0;
	}
	if (srIdx >= 13u || s_aacSampleRates[srIdx] == 0u) {
		*outErr = (int)0x80280021u;
		return 0;
	}
	if (chCfg == 0u || chCfg > 2u) {
		*outErr = (int)0x80280021u;
		return 0;
	}

	outBox->m_objectType = objType;
	outBox->m_sampleRate = s_aacSampleRates[srIdx];
	outBox->m_sbrSampleRate = outBox->m_sampleRate;
	outBox->m_channels = chCfg;
	outBox->m_frameLengthFlag = frameLenFlag;
	outBox->m_hasSbr = (objType == 5u) ? 1u : 0u;

	if (objType == 5u && size >= 4u) {
		uint8_t extSrIdx = (uint8_t)(((buf[1] & 0x07u) << 1) | ((buf[2] >> 7) & 0x01u));
		if (extSrIdx < 13u && s_aacSampleRates[extSrIdx] != 0u)
			outBox->m_sbrSampleRate = s_aacSampleRates[extSrIdx];
	} else if (size >= 5u) {
		/* Check for explicit syncExtensionType 0x2B7 (SBR) */
		uint16_t syncExt = (uint16_t)(((uint16_t)buf[2] << 3) | ((uint16_t)(buf[3] >> 5) & 0x07u));
		if (syncExt == 0x2B7u) {
			uint8_t extObj = (uint8_t)(buf[3] & 0x1Fu);
			if (extObj == 5u && (buf[4] & 0x80u) != 0u) {
				uint8_t extSrIdx = (uint8_t)((buf[4] >> 3) & 0x0Fu);
				if (extSrIdx < 13u && s_aacSampleRates[extSrIdx] != 0u) {
					outBox->m_hasSbr = 1u;
					outBox->m_sbrSampleRate = s_aacSampleRates[extSrIdx];
				}
			}
		}
	}

	*outErr = 0;
	return 1;
}

/* =========================================================================
 * Mp4FtypBox / Mp4FtypParser (0x811FFF5C..0x81200187)
 * ========================================================================= */

Mp4FtypBox::Mp4FtypBox()
	: Mp4FileTypeBoxBase(),
	  m_minorVersion(0),
	  m_compatCount(0)
{
	m_majorBrand[0] = 0;
	m_majorBrand[1] = 0;
	m_majorBrand[2] = 0;
	m_majorBrand[3] = 0;
}

Mp4FtypBox::~Mp4FtypBox()
{
}

uint32_t Mp4FtypBox::GetChildOffset() const
{
	return m_boxOffset + 20u;
}

__attribute__((noinline)) Mp4FtypParser::Mp4FtypParser(MusicCoreFileStream *stream, uint8_t slot)
	: Mp4FileTypeParserBase(stream, slot)
{
}

__attribute__((noinline)) Mp4FtypParser::~Mp4FtypParser()
{
}

/* 0x8120001A */
int Mp4FtypParser::Parse(Mp4FtypBox *outBox, int *outErr)
{
	if (outBox == NULL || outErr == NULL) {
		if (outErr != NULL)
			*outErr = -1;
		return 0;
	}

	uint32_t boxOffset = 0;
	uint32_t boxSize = 0;
	uint32_t hdrSize = 0;
	if (FindChildBox(NULL, "ftyp", 0u, &boxOffset, &boxSize, &hdrSize, outErr) == 0)
		return 0;
	if (boxSize < hdrSize + 8u) {
		*outErr = (int)0x80280021u;
		return 0;
	}

	uint8_t *buf = (uint8_t *)m_stream->ReadSync(m_slot, (int)(boxOffset + hdrSize), 8, outErr);
	if (buf == NULL)
		return 0;

	outBox->m_boxOffset = boxOffset;
	outBox->m_boxSize = boxSize;
	outBox->SetBoxType("ftyp");
	outBox->m_payloadOffset = boxOffset + hdrSize;
	outBox->m_payloadSize = boxSize - hdrSize;
	sce_paf_memcpy(outBox->m_majorBrand, buf, 4);
	outBox->m_minorVersion = mp4ReadBe32(buf + 4);
	outBox->m_compatCount = (boxSize - hdrSize - 8u) / 4u;
	outBox->m_valid = 1;
	*outErr = 0;
	return 1;
}

/* 0x8120016C */
int Mp4FtypParser::HasBrand(const Mp4FtypBox *box, const char *brand)
{
	if (box == NULL || brand == NULL || !box->m_valid)
		return 0;
	if (sce_paf_memcmp(box->m_majorBrand, brand, 4) == 0)
		return 1;
	return 0;
}

/* =========================================================================
 * Mp4Mp4aBox / Mp4Mp4aParser (0x81200324..0x812004CF)
 * ========================================================================= */

Mp4Mp4aBox::Mp4Mp4aBox()
	: Mp4SampleEntryBoxBase(),
	  m_childOffset(0)
{
}

Mp4Mp4aBox::~Mp4Mp4aBox()
{
}

uint32_t Mp4Mp4aBox::GetChildOffset() const
{
	return m_childOffset;
}

Mp4Mp4aParser::Mp4Mp4aParser(MusicCoreFileStream *stream, uint8_t slot)
	: Mp4SampleEntryParserBase(stream, slot)
{
}

Mp4Mp4aParser::~Mp4Mp4aParser()
{
}

/* 0x81200400 */
int Mp4Mp4aParser::Parse(const Mp4BoxBase *stsdBox, uint32_t startOffset,
			 Mp4Mp4aBox *outBox, int *outErr)
{
	if (outBox == NULL || outErr == NULL) {
		if (outErr != NULL)
			*outErr = -1;
		return 0;
	}

	if (ParseSampleEntry(stsdBox, "mp4a", startOffset, outBox, outErr) == 0)
		return 0;
	if (outBox->m_entryPayloadSize < 20u) {
		*outErr = (int)0x80280022u;
		return 0;
	}

	int readErr = -1;
	uint8_t *hdr = (uint8_t *)m_stream->ReadSync(m_slot, (int)outBox->m_entryPayloadOffset, 20, &readErr);
	if (hdr == NULL) {
		*outErr = readErr;
		return 0;
	}
	uint16_t channelCount = mp4ReadBe16(hdr + 8);
	uint16_t sampleSize = mp4ReadBe16(hdr + 10);
	uint32_t sampleRateFixed = mp4ReadBe32(hdr + 16);
	if (channelCount == 0u || sampleSize == 0u || sampleRateFixed == 0u) {
		*outErr = (int)0x80280022u;
		return 0;
	}

	outBox->m_childOffset = outBox->m_entryPayloadOffset + 20u;
	outBox->m_valid = 1;
	*outErr = 0;
	return 1;
}

/* =========================================================================
 * Mp4AudioSampleBox / Mp4AudioSampleParser (0x812005A4..0x8120069B)
 * ========================================================================= */

Mp4AudioSampleBox::Mp4AudioSampleBox()
	: Mp4BoxBase()
{
	SetBoxType("dinf");
}

Mp4AudioSampleBox::~Mp4AudioSampleBox()
{
}

uint32_t Mp4AudioSampleBox::GetChildOffset() const
{
	return m_payloadOffset;
}

__attribute__((noinline)) Mp4AudioSampleParser::Mp4AudioSampleParser(MusicCoreFileStream *stream, uint8_t slot)
	: Mp4BoxParserBase(stream, slot)
{
}

__attribute__((noinline)) Mp4AudioSampleParser::~Mp4AudioSampleParser()
{
}

int Mp4AudioSampleParser::ParseChild(const Mp4BoxBase *parent, Mp4BoxBase *outBox, int *outErr)
{
	return ParseContainer(parent, "dinf", outBox, outErr);
}

/* =========================================================================
 * Mp4HdlrBox / Mp4HdlrParser (0x8120069C..0x812007AB)
 * ========================================================================= */

Mp4HdlrBox::Mp4HdlrBox()
	: Mp4FullBoxBase()
{
	m_handlerType[0] = 0;
	m_handlerType[1] = 0;
	m_handlerType[2] = 0;
	m_handlerType[3] = 0;
}

Mp4HdlrBox::~Mp4HdlrBox()
{
}

uint32_t Mp4HdlrBox::GetChildOffset() const
{
	return 0u;
}

Mp4HdlrParser::Mp4HdlrParser(MusicCoreFileStream *stream, uint8_t slot)
	: Mp4FullBoxParserBase(stream, slot)
{
}

Mp4HdlrParser::~Mp4HdlrParser()
{
}

/* 0x81200750 */
int Mp4HdlrParser::Parse(const Mp4BoxBase *mdiaBox, Mp4HdlrBox *outBox, int *outErr)
{
	if (ParseFullHeader(mdiaBox, "hdlr", outBox, outErr) == 0)
		return 0;
	if (outBox->m_payloadSize < 24u) {
		*outErr = (int)0x80280021u;
		return 0;
	}
	uint8_t *buf = (uint8_t *)m_stream->ReadSync(m_slot, (int)outBox->m_fullPayloadOffset, 8, outErr);
	if (buf == NULL)
		return 0;
	sce_paf_memcpy(outBox->m_handlerType, buf + 4, 4);
	*outErr = 0;
	return 1;
}

/* =========================================================================
 * Mp4StsdBox / Mp4StsdParser (0x812007AC..0x81200983)
 * ========================================================================= */

Mp4StsdBox::Mp4StsdBox()
	: Mp4FullBoxBase(),
	  m_esId(0),
	  m_depFlag(0),
	  m_urlFlag(0),
	  m_ocrFlag(0),
	  m_priority(0),
	  m_entryCount(0)
{
}

Mp4StsdBox::~Mp4StsdBox()
{
}

uint32_t Mp4StsdBox::GetChildOffset() const
{
	return m_fullPayloadOffset;
}

__attribute__((noinline)) Mp4StsdParser::Mp4StsdParser(MusicCoreFileStream *stream, uint8_t slot)
	: Mp4SampleEntryParserBase(stream, slot)
{
}

__attribute__((noinline)) Mp4StsdParser::~Mp4StsdParser()
{
}

/* 0x81200864 */
int Mp4StsdParser::Parse(const Mp4BoxBase *stblBox, uint32_t startOffset,
			 Mp4StsdBox *outBox, int *outErr)
{
	if (static_cast<Mp4FullBoxParserBase *>(static_cast<Mp4BoxParserBase *>(this))
		    ->ParseFullHeader(stblBox, "stsd", outBox, outErr) == 0)
		return 0;
	uint32_t hdrOff = outBox->m_fullPayloadOffset;
	if (outBox->m_payloadSize < hdrOff + 3u) {
		*outErr = (int)0x80280022u;
		return 0;
	}
	int readErr = -1;
	uint8_t *buf = (uint8_t *)m_stream->ReadSync(m_slot, (int)(startOffset + hdrOff), 3, &readErr);
	if (buf == NULL) {
		*outErr = readErr;
		return 0;
	}
	outBox->m_esId = (uint8_t)mp4ReadBe16(buf);
	uint8_t depFlag = buf[2] & 0x80u;
	uint8_t urlFlag = buf[2] & 0x40u;
	uint8_t ocrFlag = buf[2] & 0x20u;
	outBox->m_depFlag = depFlag;
	outBox->m_urlFlag = urlFlag;
	outBox->m_ocrFlag = ocrFlag;
	outBox->m_priority = buf[2] & 0x1Fu;
	uint32_t pos = outBox->m_fullPayloadOffset + (depFlag != 0 ? 5u : 3u);
	if (urlFlag != 0) {
		uint8_t *urlLenBuf = (uint8_t *)m_stream->ReadSync(
			m_slot, (int)(outBox->m_boxOffset + pos), 1, &readErr);
		if (urlLenBuf == NULL) {
			*outErr = readErr;
			return 0;
		}
		ocrFlag = outBox->m_ocrFlag;
		pos += (uint32_t)(*urlLenBuf) + 1u;
	}
	if (ocrFlag != 0)
		pos += 2u;
	if (pos > outBox->m_boxSize) {
		*outErr = (int)0x80280022u;
		return 0;
	}
	outBox->m_entryCount = pos;
	outBox->m_valid = 1;
	*outErr = 0;
	return 1;
}

/* =========================================================================
 * Mp4MdhdBox / Mp4MdhdParser (0x81200AC4..0x81200C77)
 * ========================================================================= */

Mp4MdhdBox::Mp4MdhdBox()
	: Mp4FullBoxBase(),
	  m_timescale(0),
	  m_durationLo(0),
	  m_durationHi(0),
	  m_language(0)
{
}

Mp4MdhdBox::~Mp4MdhdBox()
{
}

uint32_t Mp4MdhdBox::GetChildOffset() const
{
	return 0u;
}

Mp4MdhdParser::Mp4MdhdParser(MusicCoreFileStream *stream, uint8_t slot)
	: Mp4FullBoxParserBase(stream, slot)
{
}

Mp4MdhdParser::~Mp4MdhdParser()
{
}

/* 0x81200B8C */
int Mp4MdhdParser::Parse(const Mp4BoxBase *mdiaBox, Mp4MdhdBox *outBox, int *outErr)
{
	if (ParseFullHeader(mdiaBox, "mdhd", outBox, outErr) == 0)
		return 0;

	if (outBox->m_version == 0u) {
		if (outBox->m_payloadSize < 24u) {
			*outErr = (int)0x80280021u;
			return 0;
		}
		uint8_t *buf = (uint8_t *)m_stream->ReadSync(m_slot, (int)outBox->m_fullPayloadOffset, 20, outErr);
		if (buf == NULL)
			return 0;
		outBox->m_timescale = mp4ReadBe32(buf + 8);
		outBox->m_durationLo = mp4ReadBe32(buf + 12);
		outBox->m_durationHi = 0u;
		outBox->m_language = mp4ReadBe16(buf + 16);
	} else if (outBox->m_version == 1u) {
		if (outBox->m_payloadSize < 36u) {
			*outErr = (int)0x80280021u;
			return 0;
		}
		uint8_t *buf = (uint8_t *)m_stream->ReadSync(m_slot, (int)outBox->m_fullPayloadOffset, 32, outErr);
		if (buf == NULL)
			return 0;
		outBox->m_timescale = mp4ReadBe32(buf + 16);
		outBox->m_durationHi = mp4ReadBe32(buf + 20);
		outBox->m_durationLo = mp4ReadBe32(buf + 24);
		outBox->m_language = mp4ReadBe16(buf + 28);
	} else {
		*outErr = (int)0x80280021u;
		return 0;
	}

	if (outBox->m_timescale == 0u) {
		*outErr = (int)0x80280021u;
		return 0;
	}
	*outErr = 0;
	return 1;
}

/* =========================================================================
 * Mp4MdiaBox / Mp4MinfBox / Mp4MoovBox / Mp4StblBox / Mp4TrakBox
 * ========================================================================= */

Mp4MdiaBox::Mp4MdiaBox() : Mp4BoxBase() {}
Mp4MdiaBox::~Mp4MdiaBox() {}
uint32_t Mp4MdiaBox::GetChildOffset() const { return m_payloadOffset; }

Mp4MdiaParser::Mp4MdiaParser(MusicCoreFileStream *stream, uint8_t slot)
	: Mp4BoxParserBase(stream, slot) {}
Mp4MdiaParser::~Mp4MdiaParser() {}

Mp4MinfBox::Mp4MinfBox() : Mp4BoxBase() {}
Mp4MinfBox::~Mp4MinfBox() {}
uint32_t Mp4MinfBox::GetChildOffset() const { return m_payloadOffset; }

Mp4MinfParser::Mp4MinfParser(MusicCoreFileStream *stream, uint8_t slot)
	: Mp4BoxParserBase(stream, slot) {}
Mp4MinfParser::~Mp4MinfParser() {}

Mp4MoovBox::Mp4MoovBox() : Mp4BoxBase() {}
Mp4MoovBox::~Mp4MoovBox() {}
uint32_t Mp4MoovBox::GetChildOffset() const { return m_payloadOffset; }

Mp4MoovParser::Mp4MoovParser(MusicCoreFileStream *stream, uint8_t slot)
	: Mp4BoxParserBase(stream, slot) {}
Mp4MoovParser::~Mp4MoovParser() {}

/* 0x81200E88 */
int Mp4MoovParser::Parse(Mp4MoovBox *outBox, int *outErr)
{
	return ParseContainer(NULL, "moov", outBox, outErr);
}

/* =========================================================================
 * Mp4MvhdBox / Mp4MvhdParser (0x81200EB4..0x81201187)
 * ========================================================================= */

Mp4MvhdBox::Mp4MvhdBox()
	: Mp4FullBoxBase(),
	  m_timescale(0),
	  m_durationLo(0),
	  m_durationHi(0),
	  m_nextTrackId(0)
{
}

Mp4MvhdBox::~Mp4MvhdBox()
{
}

uint32_t Mp4MvhdBox::GetChildOffset() const
{
	return 0u;
}

Mp4MvhdParser::Mp4MvhdParser(MusicCoreFileStream *stream, uint8_t slot)
	: Mp4FullBoxParserBase(stream, slot)
{
}

Mp4MvhdParser::~Mp4MvhdParser()
{
}

/* 0x81200F7C */
int Mp4MvhdParser::Parse(const Mp4BoxBase *moovBox, Mp4MvhdBox *outBox, int *outErr)
{
	if (ParseFullHeader(moovBox, "mvhd", outBox, outErr) == 0)
		return 0;

	if (outBox->m_version == 0u) {
		if (outBox->m_payloadSize < 100u) {
			*outErr = (int)0x80280021u;
			return 0;
		}
		uint8_t *buf = (uint8_t *)m_stream->ReadSync(m_slot, (int)outBox->m_fullPayloadOffset, 96, outErr);
		if (buf == NULL)
			return 0;
		outBox->m_timescale = mp4ReadBe32(buf + 8);
		outBox->m_durationLo = mp4ReadBe32(buf + 12);
		outBox->m_durationHi = 0u;
		outBox->m_nextTrackId = mp4ReadBe32(buf + 92);
	} else if (outBox->m_version == 1u) {
		if (outBox->m_payloadSize < 112u) {
			*outErr = (int)0x80280021u;
			return 0;
		}
		uint8_t *buf = (uint8_t *)m_stream->ReadSync(m_slot, (int)outBox->m_fullPayloadOffset, 108, outErr);
		if (buf == NULL)
			return 0;
		outBox->m_timescale = mp4ReadBe32(buf + 16);
		outBox->m_durationHi = mp4ReadBe32(buf + 20);
		outBox->m_durationLo = mp4ReadBe32(buf + 24);
		outBox->m_nextTrackId = mp4ReadBe32(buf + 104);
	} else {
		*outErr = (int)0x80280021u;
		return 0;
	}

	if (outBox->m_timescale == 0u) {
		*outErr = (int)0x80280021u;
		return 0;
	}
	*outErr = 0;
	return 1;
}

/* =========================================================================
 * Mp4StblBox / Mp4StblParser (0x812013A4..0x81201453)
 * ========================================================================= */

Mp4StblBox::Mp4StblBox() : Mp4BoxBase() {}
Mp4StblBox::~Mp4StblBox() {}
uint32_t Mp4StblBox::GetChildOffset() const { return m_payloadOffset; }

Mp4StblParser::Mp4StblParser(MusicCoreFileStream *stream, uint8_t slot)
	: Mp4BoxParserBase(stream, slot) {}
Mp4StblParser::~Mp4StblParser() {}

/* =========================================================================
 * Mp4StcoBox / Mp4StcoParser (0x81201D34..0x81201F77)
 * ========================================================================= */

Mp4StcoBox::Mp4StcoBox() : Mp4SampleTableBoxBase(), m_entryCount(0) {}
Mp4StcoBox::~Mp4StcoBox() {}
uint32_t Mp4StcoBox::GetChildOffset() const { return 0u; }

Mp4StcoParser::Mp4StcoParser(MusicCoreFileStream *stream, uint8_t slot)
	: Mp4SampleTableParserBase(stream, slot) {}
Mp4StcoParser::~Mp4StcoParser() {}

/* 0x81201DF4 */
int Mp4StcoParser::Parse(const Mp4BoxBase *stblBox, Mp4StcoBox *outBox, int *outErr)
{
	if (ParseFullHeader(stblBox, "stco", outBox, outErr) == 0)
		return 0;
	if (outBox->m_payloadSize < 8u) {
		*outErr = (int)0x80280021u;
		return 0;
	}
	uint8_t *buf = (uint8_t *)m_stream->ReadSync(m_slot, (int)outBox->m_fullPayloadOffset, 4, outErr);
	if (buf == NULL)
		return 0;
	outBox->m_entryCount = mp4ReadBe32(buf);
	if (outBox->m_entryCount == 0u ||
	    outBox->m_payloadSize < 8u + outBox->m_entryCount * 4u) {
		*outErr = (int)0x80280021u;
		return 0;
	}
	*outErr = 0;
	return 1;
}

int Mp4StcoParser::ReadChunkOffset(const Mp4StcoBox *box, uint32_t chunkIdx,
				   uint32_t *outOffset, int *outErr)
{
	if (box == NULL || outOffset == NULL || outErr == NULL ||
	    chunkIdx >= box->m_entryCount) {
		if (outErr != NULL)
			*outErr = (int)0x80280021u;
		return 0;
	}
	uint32_t filePos = box->m_fullPayloadOffset + 4u + chunkIdx * 4u;
	uint8_t *buf = (uint8_t *)m_stream->ReadSync(m_slot, (int)filePos, 4, outErr);
	if (buf == NULL)
		return 0;
	*outOffset = mp4ReadBe32(buf);
	*outErr = 0;
	return 1;
}

/* =========================================================================
 * Mp4StscBox / Mp4StscParser (0x81201F78..0x81202327)
 * ========================================================================= */

Mp4StscBox::Mp4StscBox() : Mp4SampleTableBoxBase(), m_entryCount(0) {}
Mp4StscBox::~Mp4StscBox() {}
uint32_t Mp4StscBox::GetChildOffset() const { return 0u; }

Mp4StscParser::Mp4StscParser(MusicCoreFileStream *stream, uint8_t slot)
	: Mp4SampleTableParserBase(stream, slot) {}
Mp4StscParser::~Mp4StscParser() {}

/* 0x81202038 */
int Mp4StscParser::Parse(const Mp4BoxBase *stblBox, Mp4StscBox *outBox, int *outErr)
{
	if (ParseFullHeader(stblBox, "stsc", outBox, outErr) == 0)
		return 0;
	if (outBox->m_payloadSize < 8u) {
		*outErr = (int)0x80280021u;
		return 0;
	}
	uint8_t *buf = (uint8_t *)m_stream->ReadSync(m_slot, (int)outBox->m_fullPayloadOffset, 4, outErr);
	if (buf == NULL)
		return 0;
	outBox->m_entryCount = mp4ReadBe32(buf);
	if (outBox->m_entryCount == 0u ||
	    outBox->m_payloadSize < 8u + outBox->m_entryCount * 12u) {
		*outErr = (int)0x80280021u;
		return 0;
	}
	*outErr = 0;
	return 1;
}

/* 0x8120212E */
uint32_t Mp4StscParser::ReadFirstChunk(const Mp4StscBox *box, uint32_t entryIdx, int *outErr)
{
	if (!box->m_valid) {
		*outErr = (int)0x80280024u;
		return 0u;
	}
	if (entryIdx == 0u || entryIdx > box->m_entryCount) {
		*outErr = (int)0x8010AFF1u;
		return 0u;
	}
	int readErr = -1;
	uint32_t filePos = box->m_fullPayloadOffset + 4u + 12u * entryIdx - 12u;
	const uint8_t *buf = (const uint8_t *)m_stream->ReadSync(m_slot, (int)filePos, 4, &readErr);
	if (buf == NULL) {
		*outErr = readErr;
		return 0u;
	}
	*outErr = 0;
	return mp4ReadBe32(buf);
}

/* 0x812021D8 */
uint32_t Mp4StscParser::ReadSamplesPerChunk(const Mp4StscBox *box, uint32_t entryIdx, int *outErr)
{
	if (!box->m_valid) {
		*outErr = (int)0x80280024u;
		return 0u;
	}
	if (entryIdx == 0u || entryIdx > box->m_entryCount) {
		*outErr = (int)0x8010AFF1u;
		return 0u;
	}
	int readErr = -1;
	uint32_t filePos = box->m_fullPayloadOffset + 4u + 12u * entryIdx - 8u;
	const uint8_t *buf = (const uint8_t *)m_stream->ReadSync(m_slot, (int)filePos, 4, &readErr);
	if (buf == NULL) {
		*outErr = readErr;
		return 0u;
	}
	*outErr = 0;
	return mp4ReadBe32(buf);
}

/* 0x81202280 */
uint32_t Mp4StscParser::ReadSampleDescIndex(const Mp4StscBox *box, uint32_t entryIdx, int *outErr)
{
	if (!box->m_valid) {
		*outErr = (int)0x80280024u;
		return 0u;
	}
	if (entryIdx == 0u || entryIdx > box->m_entryCount) {
		*outErr = (int)0x8010AFF1u;
		return 0u;
	}
	int readErr = -1;
	uint32_t filePos = box->m_fullPayloadOffset + 4u + 12u * entryIdx - 4u;
	const uint8_t *buf = (const uint8_t *)m_stream->ReadSync(m_slot, (int)filePos, 4, &readErr);
	if (buf == NULL) {
		*outErr = readErr;
		return 0u;
	}
	*outErr = 0;
	return mp4ReadBe32(buf);
}

/* =========================================================================
 * Mp4SounBox / Mp4SounParser (0x81202328..0x812025F3)
 * ========================================================================= */

Mp4SounBox::Mp4SounBox()
	: Mp4FullBoxBase(),
	  m_entryCount(0),
	  m_childOffset(0),
	  m_entryFlags(0)
{
}

Mp4SounBox::~Mp4SounBox()
{
}

uint32_t Mp4SounBox::GetChildOffset() const
{
	return m_childOffset;
}

Mp4SounParser::Mp4SounParser(MusicCoreFileStream *stream, uint8_t slot)
	: Mp4FtypParser(stream, slot)
{
}

Mp4SounParser::~Mp4SounParser()
{
}

/* 0x81202408 */
int Mp4SounParser::Parse(const Mp4BoxBase *stblBox, Mp4SounBox *outBox, int *outErr)
{
	if (stblBox == NULL || !stblBox->m_valid) {
		*outErr = (int)0x80280025u;
		return 0;
	}
	if (static_cast<Mp4FullBoxParserBase *>(static_cast<Mp4BoxParserBase *>(this))
		    ->ParseFullHeader(stblBox, "stsd", outBox, outErr) == 0)
		return 0;
	if (outBox->m_payloadSize < 8u) {
		*outErr = (int)0x80280022u;
		return 0;
	}
	int readErr = -1;
	uint8_t *buf = (uint8_t *)m_stream->ReadSync(m_slot, (int)outBox->m_fullPayloadOffset, 4, &readErr);
	if (buf == NULL) {
		*outErr = readErr;
		return 0;
	}
	uint32_t entryCount = mp4ReadBe32(buf);
	outBox->m_entryCount = entryCount;
	if (entryCount != 1u) {
		*outErr = (int)0x80280021u;
		return 0;
	}
	uint8_t *fourccBuf = (uint8_t *)m_stream->ReadSync(
		m_slot, (int)(outBox->m_fullPayloadOffset + 8u), 4, &readErr);
	if (fourccBuf == NULL) {
		*outErr = readErr;
		return 0;
	}
	static const char kSupported[4] = { 'm', 'p', '4', 'a' };
	if (sce_paf_memcmp(fourccBuf, kSupported, 4) == 0) {
		outBox->m_childOffset = outBox->m_fullPayloadOffset + 4u;
		outBox->m_valid = 1;
		*outErr = 0;
		return 1;
	}
	static const char kUnsupported[8] = { 's', 'a', 'm', 'r', 'd', 'r', 'm', 's' };
	for (int j = 0; j < 2; j++) {
		if (sce_paf_memcmp(fourccBuf, kUnsupported + j * 4, 4) == 0) {
			*outErr = (int)0x80280021u;
			return 0;
		}
	}
	*outErr = (int)0x80280022u;
	return 0;
}

/* 0x81202550 */
int Mp4SounParser::ParseEntry(const Mp4SounBox *sounBox, const char *fourcc,
			      uint32_t entryIdx, uint32_t *outOffset,
			      uint32_t *outSize, int *outErr)
{
	if (entryIdx == 0u || entryIdx > sounBox->m_entryCount ||
	    sce_paf_memcmp(fourcc, "soun", 4) != 0) {
		*outErr = (int)0x8010AFF1u;
		return 0;
	}
	uint32_t hdrSize = 0;
	if (FindChildBox(sounBox, fourcc, entryIdx, outOffset, outSize, &hdrSize, outErr) == 0)
		return 0;
	*outErr = 0;
	return 1;
}

/* =========================================================================
 * Mp4StszBox / Mp4StszParser (0x812025F4..0x81202873)
 * ========================================================================= */

Mp4StszBox::Mp4StszBox() : Mp4SampleTableBoxBase(), m_sampleSize(0), m_sampleCount(0) {}
Mp4StszBox::~Mp4StszBox() {}
uint32_t Mp4StszBox::GetChildOffset() const { return 0u; }

Mp4StszParser::Mp4StszParser(MusicCoreFileStream *stream, uint8_t slot)
	: Mp4SampleTableParserBase(stream, slot) {}
Mp4StszParser::~Mp4StszParser() {}

/* 0x812026B4 */
int Mp4StszParser::Parse(const Mp4BoxBase *stblBox, Mp4StszBox *outBox, int *outErr)
{
	if (ParseFullHeader(stblBox, "stsz", outBox, outErr) == 0)
		return 0;
	if (outBox->m_payloadSize < 12u) {
		*outErr = (int)0x80280021u;
		return 0;
	}
	uint8_t *buf = (uint8_t *)m_stream->ReadSync(m_slot, (int)outBox->m_fullPayloadOffset, 8, outErr);
	if (buf == NULL)
		return 0;
	outBox->m_sampleSize = mp4ReadBe32(buf);
	outBox->m_sampleCount = mp4ReadBe32(buf + 4);
	if (outBox->m_sampleCount == 0u) {
		*outErr = (int)0x80280021u;
		return 0;
	}
	if (outBox->m_sampleSize == 0u &&
	    outBox->m_payloadSize < 12u + outBox->m_sampleCount * 4u) {
		*outErr = (int)0x80280021u;
		return 0;
	}
	*outErr = 0;
	return 1;
}

int Mp4StszParser::ReadSampleSize(const Mp4StszBox *box, uint32_t sampleIdx,
				  uint32_t *outSize, int *outErr)
{
	if (box == NULL || outSize == NULL || outErr == NULL ||
	    sampleIdx >= box->m_sampleCount) {
		if (outErr != NULL)
			*outErr = (int)0x80280021u;
		return 0;
	}
	if (box->m_sampleSize != 0u) {
		*outSize = box->m_sampleSize;
		*outErr = 0;
		return 1;
	}
	uint32_t filePos = box->m_fullPayloadOffset + 8u + sampleIdx * 4u;
	uint8_t *buf = (uint8_t *)m_stream->ReadSync(m_slot, (int)filePos, 4, outErr);
	if (buf == NULL)
		return 0;
	*outSize = mp4ReadBe32(buf);
	*outErr = 0;
	return 1;
}

/* =========================================================================
 * Mp4SttsBox / Mp4SttsParser (0x81202874..0x81202B5F)
 * ========================================================================= */

Mp4SttsBox::Mp4SttsBox() : Mp4SampleTableBoxBase(), m_entryCount(0) {}
Mp4SttsBox::~Mp4SttsBox() {}
uint32_t Mp4SttsBox::GetChildOffset() const { return 0u; }

Mp4SttsParser::Mp4SttsParser(MusicCoreFileStream *stream, uint8_t slot)
	: Mp4SampleTableParserBase(stream, slot) {}
Mp4SttsParser::~Mp4SttsParser() {}

/* 0x81202934 */
int Mp4SttsParser::Parse(const Mp4BoxBase *stblBox, Mp4SttsBox *outBox, int *outErr)
{
	if (ParseFullHeader(stblBox, "stts", outBox, outErr) == 0)
		return 0;
	if (outBox->m_payloadSize < 8u) {
		*outErr = (int)0x80280021u;
		return 0;
	}
	uint8_t *buf = (uint8_t *)m_stream->ReadSync(m_slot, (int)outBox->m_fullPayloadOffset, 4, outErr);
	if (buf == NULL)
		return 0;
	outBox->m_entryCount = mp4ReadBe32(buf);
	if (outBox->m_entryCount == 0u ||
	    outBox->m_payloadSize < 8u + outBox->m_entryCount * 8u) {
		*outErr = (int)0x80280021u;
		return 0;
	}
	*outErr = 0;
	return 1;
}

int Mp4SttsParser::ReadEntry(const Mp4SttsBox *box, uint32_t entryIdx,
			     uint32_t *outSampleCount, uint32_t *outSampleDelta,
			     int *outErr)
{
	if (box == NULL || outErr == NULL || entryIdx >= box->m_entryCount) {
		if (outErr != NULL)
			*outErr = (int)0x80280021u;
		return 0;
	}
	uint32_t filePos = box->m_fullPayloadOffset + 4u + entryIdx * 8u;
	uint8_t *buf = (uint8_t *)m_stream->ReadSync(m_slot, (int)filePos, 8, outErr);
	if (buf == NULL)
		return 0;
	if (outSampleCount != NULL)
		*outSampleCount = mp4ReadBe32(buf);
	if (outSampleDelta != NULL)
		*outSampleDelta = mp4ReadBe32(buf + 4);
	*outErr = 0;
	return 1;
}

/* =========================================================================
 * Mp4TkhdBox / Mp4TkhdParser (0x81202B60..0x81202ED3)
 * ========================================================================= */

Mp4TkhdBox::Mp4TkhdBox()
	: Mp4FullBoxBase(),
	  m_trackId(0),
	  m_durationLo(0),
	  m_durationHi(0),
	  m_volume(0)
{
}

Mp4TkhdBox::~Mp4TkhdBox()
{
}

uint32_t Mp4TkhdBox::GetChildOffset() const
{
	return 0u;
}

/* 0x81202BD4 */
int Mp4TkhdBox::IsEnabled() const
{
	return (m_flags[2] & 0x01u) != 0u ? 1 : 0;
}

Mp4TkhdParser::Mp4TkhdParser(MusicCoreFileStream *stream, uint8_t slot)
	: Mp4FullBoxParserBase(stream, slot)
{
}

Mp4TkhdParser::~Mp4TkhdParser()
{
}

/* 0x81202C5A */
int Mp4TkhdParser::Parse(const Mp4BoxBase *trakBox, Mp4TkhdBox *outBox, int *outErr)
{
	if (ParseFullHeader(trakBox, "tkhd", outBox, outErr) == 0)
		return 0;

	if (outBox->m_version == 0u) {
		if (outBox->m_payloadSize < 84u) {
			*outErr = (int)0x80280021u;
			return 0;
		}
		uint8_t *buf = (uint8_t *)m_stream->ReadSync(m_slot, (int)outBox->m_fullPayloadOffset, 80, outErr);
		if (buf == NULL)
			return 0;
		outBox->m_trackId = mp4ReadBe32(buf + 8);
		outBox->m_durationLo = mp4ReadBe32(buf + 16);
		outBox->m_durationHi = 0u;
		outBox->m_volume = mp4ReadBe16(buf + 32);
	} else if (outBox->m_version == 1u) {
		if (outBox->m_payloadSize < 96u) {
			*outErr = (int)0x80280021u;
			return 0;
		}
		uint8_t *buf = (uint8_t *)m_stream->ReadSync(m_slot, (int)outBox->m_fullPayloadOffset, 92, outErr);
		if (buf == NULL)
			return 0;
		outBox->m_trackId = mp4ReadBe32(buf + 16);
		outBox->m_durationHi = mp4ReadBe32(buf + 24);
		outBox->m_durationLo = mp4ReadBe32(buf + 28);
		outBox->m_volume = mp4ReadBe16(buf + 44);
	} else {
		*outErr = (int)0x80280021u;
		return 0;
	}

	*outErr = 0;
	return 1;
}

/* =========================================================================
 * Mp4TrakBox / Mp4TrakParser (0x81202ED4..0x8120305B)
 * ========================================================================= */

Mp4TrakBox::Mp4TrakBox() : Mp4BoxBase() {}
Mp4TrakBox::~Mp4TrakBox() {}
uint32_t Mp4TrakBox::GetChildOffset() const { return m_payloadOffset; }

Mp4TrakParser::Mp4TrakParser(MusicCoreFileStream *stream, uint8_t slot)
	: Mp4BoxParserBase(stream, slot) {}
Mp4TrakParser::~Mp4TrakParser() {}

/* 0x81202F88 */
int Mp4TrakParser::CountTracks(const Mp4BoxBase *moovBox, int *outErr)
{
	if (moovBox == NULL || outErr == NULL) {
		if (outErr != NULL)
			*outErr = -1;
		return 0;
	}

	uint32_t cur = moovBox->m_payloadOffset;
	uint32_t endPos = moovBox->m_boxOffset + moovBox->m_boxSize;
	int count = 0;

	while (cur + 8u <= endPos) {
		uint32_t boxSize = 0;
		uint32_t hdrSize = 0;
		uint8_t boxType[4];
		if (ParseBoxHeader(cur, &boxSize, boxType, &hdrSize, outErr) == 0)
			return 0;
		if (boxSize < hdrSize || cur + boxSize > endPos) {
			*outErr = (int)0x80280021u;
			return 0;
		}
		if (sce_paf_memcmp(boxType, "trak", 4) == 0)
			count++;
		cur += boxSize;
	}

	*outErr = 0;
	return count;
}

/* 0x8120300C */
int Mp4TrakParser::ParseTrackAt(const Mp4BoxBase *moovBox, uint32_t trackIndex,
				Mp4TrakBox *outBox, int *outErr)
{
	if (moovBox == NULL || outBox == NULL || outErr == NULL || trackIndex == 0u) {
		if (outErr != NULL)
			*outErr = -1;
		return 0;
	}

	uint32_t cur = moovBox->m_payloadOffset;
	uint32_t endPos = moovBox->m_boxOffset + moovBox->m_boxSize;
	uint32_t seen = 0u;

	while (cur + 8u <= endPos) {
		uint32_t boxSize = 0;
		uint32_t hdrSize = 0;
		uint8_t boxType[4];
		if (ParseBoxHeader(cur, &boxSize, boxType, &hdrSize, outErr) == 0)
			return 0;
		if (boxSize < hdrSize || cur + boxSize > endPos) {
			*outErr = (int)0x80280021u;
			return 0;
		}
		if (sce_paf_memcmp(boxType, "trak", 4) == 0) {
			seen++;
			if (seen == trackIndex) {
				outBox->m_boxOffset = cur;
				outBox->m_boxSize = boxSize;
				outBox->SetBoxType("trak");
				outBox->m_payloadOffset = cur + hdrSize;
				outBox->m_payloadSize = boxSize - hdrSize;
				outBox->m_valid = 1;
				*outErr = 0;
				return 1;
			}
		}
		cur += boxSize;
	}

	*outErr = (int)0x80280021u;
	return 0;
}

/* =========================================================================
 * Mp4SampleTable (0x81201454..0x81201D33)
 * ========================================================================= */

Mp4SampleTable::Mp4SampleTable(Mp4SttsParser *sttsParser, Mp4StszParser *stszParser,
			       Mp4StscParser *stscParser, Mp4StcoParser *stcoParser)
	: m_sttsParser(sttsParser),
	  m_stszParser(stszParser),
	  m_stscParser(stscParser),
	  m_stcoParser(stcoParser),
	  m_sttsBox(NULL),
	  m_stszBox(NULL),
	  m_stscBox(NULL),
	  m_stcoBox(NULL),
	  m_curStscIdx(0),
	  m_curFirstChunk(0),
	  m_curSamplesPerChunk(0),
	  m_nextFirstChunk(0),
	  m_curChunkStartSample(0),
	  m_curChunkIdx(0),
	  m_curChunkFileOff(0),
	  m_curSampleInChunk(0),
	  m_curSampleFileOff(0),
	  m_curSttsIdx(0),
	  m_curSttsStartSample(0),
	  m_curSttsCount(0),
	  m_curSttsDelta(0),
	  m_curSttsTime(0),
	  m_cachedSampleIdx(0xFFFFFFFFu)
{
}

Mp4SampleTable::~Mp4SampleTable()
{
}

void Mp4SampleTable::SetSttsBox(const Mp4SttsBox *box) { m_sttsBox = box; }
void Mp4SampleTable::SetStszBox(const Mp4StszBox *box) { m_stszBox = box; }
void Mp4SampleTable::SetStscBox(const Mp4StscBox *box) { m_stscBox = box; }

/* 0x812014BE */
int Mp4SampleTable::GetChunkOffset(uint32_t chunkIdx, uint32_t *outOffset, int *outErr)
{
	if (m_stcoParser == NULL) {
		*outErr = -1;
		return 0;
	}
	if (m_stcoBox == NULL || !m_stcoBox->m_valid) {
		*outErr = (int)0x80280024u;
		return 0;
	}
	if (chunkIdx >= m_stcoBox->m_entryCount) {
		*outErr = (int)0x8010AFF1u;
		return 0;
	}
	if (m_curChunkIdx == chunkIdx && m_curChunkFileOff != 0u) {
		*outOffset = m_curChunkFileOff;
		*outErr = 0;
		return 1;
	}
	uint32_t off = 0;
	if (m_stcoParser->ReadChunkOffset(m_stcoBox, chunkIdx, &off, outErr) == 0)
		return 0;
	m_curChunkIdx = chunkIdx;
	m_curChunkFileOff = off;
	*outOffset = off;
	*outErr = 0;
	return 1;
}

/* 0x8120154C */
int Mp4SampleTable::SumSampleSizes(uint32_t startSample, uint32_t endSample,
				   uint32_t *outTotalSize, int *outErr)
{
	if (m_stszParser == NULL) {
		*outErr = -1;
		return 0;
	}
	if (m_stszBox == NULL || !m_stszBox->m_valid) {
		*outErr = (int)0x80280024u;
		return 0;
	}
	if (m_stszBox->m_sampleCount == 0u) {
		*outErr = (int)0x80280022u;
		return 0;
	}
	if (endSample >= m_stszBox->m_sampleCount || startSample > endSample) {
		*outErr = (int)0x8010AFF1u;
		return 0;
	}
	uint32_t total = 0;
	if (m_stszBox->m_sampleSize != 0u) {
		total = (endSample - startSample + 1u) * m_stszBox->m_sampleSize;
	} else {
		for (uint32_t i = startSample; i <= endSample; i++) {
			uint32_t sz = 0;
			if (m_stszParser->ReadSampleSize(m_stszBox, i, &sz, outErr) == 0)
				return 0;
			if (sz == 0u) {
				*outErr = (int)0x80280022u;
				return 0;
			}
			total += sz;
		}
	}
	*outTotalSize = total;
	*outErr = 0;
	return 1;
}

/* 0x812016A0 */
int Mp4SampleTable::FindChunkForSample(uint32_t sampleIdx, uint32_t *outChunkIdx,
				       uint32_t *outFirstSample,
				       uint32_t *outSamplesPerChunk,
				       uint32_t *outSampleDescIdx, int *outErr)
{
	if (m_stscParser == NULL) {
		*outErr = -1;
		return 0;
	}
	if (m_stscBox == NULL || !m_stscBox->m_valid) {
		*outErr = (int)0x80280024u;
		return 0;
	}
	uint32_t entryIdx = m_curStscIdx;
	uint32_t firstChunk = m_curFirstChunk;
	uint32_t spc = m_curSamplesPerChunk;
	uint32_t sdi = m_curSampleDescIdx;
	uint32_t startSample = m_curChunkStartSample;
	uint32_t nextFirstChunk = m_nextFirstChunk;
	uint32_t entryCount = m_stscBox->m_entryCount;
	if (entryCount == 0u) {
		*outErr = (int)0x80280022u;
		return 0;
	}

	if (entryIdx == 0u) {
		entryIdx = 1u;
		firstChunk = m_stscParser->ReadFirstChunk(m_stscBox, 1u, outErr);
		if (*outErr != 0)
			return 0;
		if (firstChunk == 0u) {
			*outErr = (int)0x80280022u;
			return 0;
		}
		spc = m_stscParser->ReadSamplesPerChunk(m_stscBox, 1u, outErr);
		if (*outErr != 0)
			return 0;
		if (spc == 0u) {
			*outErr = (int)0x80280022u;
			return 0;
		}
		sdi = m_stscParser->ReadSampleDescIndex(m_stscBox, 1u, outErr);
		if (*outErr != 0)
			return 0;
		if (sdi == 0u) {
			*outErr = (int)0x80280022u;
			return 0;
		}
		startSample = 1u;
		if (entryCount == 1u) {
			nextFirstChunk = 0u;
		} else {
			nextFirstChunk = m_stscParser->ReadFirstChunk(m_stscBox, 2u, outErr);
			if (*outErr != 0)
				return 0;
			if (nextFirstChunk == 0u || firstChunk >= nextFirstChunk) {
				*outErr = (int)0x80280022u;
				return 0;
			}
		}
	}

	bool found = false;
	if (sampleIdx >= startSample)
		found = (nextFirstChunk == 0u) || (sampleIdx < startSample + spc * (nextFirstChunk - firstChunk));

	if (sampleIdx < startSample) {
		while (--entryIdx != 0u) {
			nextFirstChunk = firstChunk;
			firstChunk = m_stscParser->ReadFirstChunk(m_stscBox, entryIdx, outErr);
			if (*outErr != 0)
				return 0;
			if (nextFirstChunk == 0u || firstChunk >= nextFirstChunk) {
				*outErr = (int)0x80280022u;
				return 0;
			}
			spc = m_stscParser->ReadSamplesPerChunk(m_stscBox, entryIdx, outErr);
			if (*outErr != 0)
				return 0;
			if (spc == 0u) {
				*outErr = (int)0x80280022u;
				return 0;
			}
			sdi = m_stscParser->ReadSampleDescIndex(m_stscBox, entryIdx, outErr);
			if (*outErr != 0)
				return 0;
			if (sdi == 0u) {
				*outErr = (int)0x80280022u;
				return 0;
			}
			startSample -= spc * (nextFirstChunk - firstChunk);
			if (startSample <= sampleIdx && sampleIdx < startSample + spc * (nextFirstChunk - firstChunk)) {
				found = true;
				break;
			}
		}
	} else if (!found) {
		while (++entryIdx <= entryCount) {
			if (nextFirstChunk != 0u)
				startSample += spc * (nextFirstChunk - firstChunk);
			else
				startSample = 0u;
			firstChunk = nextFirstChunk;
			spc = m_stscParser->ReadSamplesPerChunk(m_stscBox, entryIdx, outErr);
			if (*outErr != 0)
				return 0;
			if (spc == 0u) {
				*outErr = (int)0x80280022u;
				return 0;
			}
			sdi = m_stscParser->ReadSampleDescIndex(m_stscBox, entryIdx, outErr);
			if (*outErr != 0)
				return 0;
			if (sdi == 0u) {
				*outErr = (int)0x80280022u;
				return 0;
			}
			if (entryIdx + 1u <= entryCount) {
				nextFirstChunk = m_stscParser->ReadFirstChunk(m_stscBox, entryIdx + 1u, outErr);
				if (*outErr != 0)
					return 0;
				if (nextFirstChunk == 0u || firstChunk >= nextFirstChunk) {
					*outErr = (int)0x80280022u;
					return 0;
				}
			} else {
				nextFirstChunk = 0u;
			}
			if (startSample <= sampleIdx &&
			    (nextFirstChunk == 0u || sampleIdx < startSample + spc * (nextFirstChunk - firstChunk))) {
				found = true;
				break;
			}
		}
	}

	if (!found) {
		*outErr = (int)0x80280028u;
		return 0;
	}

	uint32_t chunkRel = (sampleIdx - startSample) / spc;
	*outChunkIdx = firstChunk + chunkRel;
	*outFirstSample = startSample + chunkRel * spc;
	*outSamplesPerChunk = spc;
	*outSampleDescIdx = sdi;
	*outErr = 0;
	m_curStscIdx = entryIdx;
	m_curFirstChunk = firstChunk;
	m_curSamplesPerChunk = spc;
	m_curSampleDescIdx = sdi;
	m_curChunkStartSample = startSample;
	m_nextFirstChunk = nextFirstChunk;
	return 1;
}

/* 0x81201A8E */
int Mp4SampleTable::GetSampleLocation(uint32_t sampleIdx, uint32_t *outFileOffset,
				      uint32_t *outSampleSize, uint32_t *outDelta,
				      int *outErr)
{
	uint32_t chunkIdx = 0;
	uint32_t firstSampleOfChunk = 0;
	uint32_t spc = 0;
	uint32_t sdi = 0;
	if (FindChunkForSample(sampleIdx, &chunkIdx, &firstSampleOfChunk, &spc, &sdi, outErr) == 0)
		return 0;

	uint32_t preBytes = 0;
	if (firstSampleOfChunk != sampleIdx &&
	    SumSampleSizes(firstSampleOfChunk, sampleIdx - 1u, &preBytes, outErr) == 0)
		return 0;

	if (SumSampleSizes(sampleIdx, sampleIdx, outSampleSize, outErr) == 0)
		return 0;

	uint32_t chunkOff = 0;
	if (GetChunkOffset(chunkIdx, &chunkOff, outErr) == 0)
		return 0;

	*outFileOffset = chunkOff + preBytes;
	if (outDelta != NULL)
		*outDelta = 1024u;
	m_cachedSampleIdx = sampleIdx;
	*outErr = 0;
	return 1;
}

/* 0x81201B56 */
int Mp4SampleTable::FindSampleByTime(uint64_t targetTime, uint32_t *outSampleIdx,
				     int *outErr)
{
	if (m_sttsBox == NULL || m_sttsParser == NULL || outSampleIdx == NULL || outErr == NULL) {
		if (outErr != NULL)
			*outErr = -1;
		return 0;
	}

	uint64_t curTime = 0;
	uint32_t curSample = 0;
	for (uint32_t i = 0; i < m_sttsBox->m_entryCount; i++) {
		uint32_t cnt = 0;
		uint32_t delta = 0;
		if (m_sttsParser->ReadEntry(m_sttsBox, i, &cnt, &delta, outErr) == 0)
			return 0;
		uint64_t span = (uint64_t)cnt * (uint64_t)delta;
		if (delta != 0u && targetTime < curTime + span) {
			*outSampleIdx = curSample + (uint32_t)((targetTime - curTime) / (uint64_t)delta);
			*outErr = 0;
			return 1;
		}
		curTime += span;
		curSample += cnt;
	}

	if (curSample > 0u) {
		*outSampleIdx = curSample - 1u;
		*outErr = 0;
		return 1;
	}
	*outErr = (int)0x80280028u;
	return 0;
}

int Mp4SampleTable::GetTotalDuration(uint64_t *outDuration, int *outErr)
{
	if (m_sttsBox == NULL || m_sttsParser == NULL || outDuration == NULL || outErr == NULL) {
		if (outErr != NULL)
			*outErr = -1;
		return 0;
	}
	uint64_t total = 0;
	for (uint32_t i = 0; i < m_sttsBox->m_entryCount; i++) {
		uint32_t cnt = 0;
		uint32_t delta = 0;
		if (m_sttsParser->ReadEntry(m_sttsBox, i, &cnt, &delta, outErr) == 0)
			return 0;
		total += (uint64_t)cnt * (uint64_t)delta;
	}
	*outDuration = total;
	*outErr = 0;
	return 1;
}

/* 0x81201188 */
int musicCoreMp4ValidateAudioTrack(const Mp4MdhdBox *mdhd,
				   const Mp4SounBox *soun,
				   const Mp4Mp4aBox *mp4a,
				   const Mp4EsdsBox *esds)
{
	(void)mdhd;
	(void)mp4a;
	if (soun->m_entryCount == 1u && esds->m_objectType == 2u) {
		uint32_t sr = esds->GetSampleRate();
		if (sr == 8000u || sr == 11025u || sr == 12000u ||
		    sr == 16000u || sr == 22050u || sr == 24000u ||
		    sr == 32000u || sr == 44100u || sr == 48000u) {
			uint8_t ch = esds->GetChannels();
			if (ch == 1u || ch == 2u)
				return 1;
		}
	}
	return 0;
}
