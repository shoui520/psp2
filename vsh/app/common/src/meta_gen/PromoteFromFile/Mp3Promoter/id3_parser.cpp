/*
 * Mp3Promoter: ID3v2 frame and tag parser (Id3Frame, Id3TagParser, genre helpers).
 */
#include "mp3_promoter.h"
#include <std/string.h>
#include <std/stdlib.h>
#include <std/ctype.h>

namespace metagen {

static const char *const s_itunesCommentSkips[] = {
	"iTunNORM",
	"iTunes_CDDB_IDs",
	"iTunSMPB",
	"iTunPGAP",
	"iTunes_CDDB_TrackNumber",
	"iTunes_CDDB_1",
	NULL
};

static const uint8_t s_pngSignature[8] = {
	0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'
};

static void *DefaultId3Malloc(size_t size)
{
	return sce_paf_malloc(size);
}

static void DefaultId3Free(void *ptr)
{
	sce_paf_free(ptr);
}

uint16_t ReadU16BE(const uint8_t *p)
{
	return (uint16_t)(((uint32_t)p[0] << 8) | (uint32_t)p[1]);
}

uint32_t ReadU32BE(const uint8_t *p)
{
	return (uint32_t)p[3] |
	       (((uint32_t)p[2] |
		 ((uint32_t)(uint16_t)(((uint32_t)p[0] << 8) | (uint32_t)p[1]) << 8)) << 8);
}

Id3Frame::Id3Frame(const Id3AllocatorPair *alloc)
{
	m_id[0] = 0;
	m_hasDecoded = false;
	m_hasData = false;
	m_data = NULL;
	m_size = 0;
	m_flags = 0;
	m_decoded = NULL;
	m_allocFn = NULL;
	m_freeFn = NULL;
	if (alloc != NULL) {
		m_allocFn = alloc->allocFn;
		m_freeFn = alloc->freeFn;
	}
}

Id3Frame::~Id3Frame()
{
	if (m_hasData && m_data != NULL)
		delete[] m_data;
	m_data = NULL;
	m_size = 0;
	m_hasData = false;
	m_id[0] = 0;
	m_flags = 0;
	if (m_hasDecoded && m_decoded != NULL) {
		delete[] m_decoded;
		m_decoded = NULL;
	}
	m_hasDecoded = false;
}

int32_t Id3Frame::ParseV24(const uint8_t *src, uint32_t avail)
{
	if (m_hasData && m_data != NULL)
		delete[] m_data;
	m_data = NULL;
	m_size = 0;
	m_hasData = false;
	m_id[0] = 0;
	m_flags = 0;
	if (m_hasDecoded && m_decoded != NULL) {
		delete[] m_decoded;
		m_decoded = NULL;
	}
	m_hasDecoded = false;

	if (avail < 10)
		return -1;

	uint32_t size;
	if ((src[7] & 0x80) == 0) {
		size = ((uint32_t)(src[4] & 0x7F) << 21) |
		       ((uint32_t)(src[5] & 0x7F) << 14) |
		       ((uint32_t)(src[6] & 0x7F) << 7) |
		       (uint32_t)(src[7] & 0x7F);
	} else {
		size = ((uint32_t)src[4] << 24) |
		       ((uint32_t)src[5] << 16) |
		       ((uint32_t)src[6] << 8) |
		       (uint32_t)src[7];
	}

	if (size > 0x200000)
		return -1;
	if (size + 10 > avail)
		return -1;

	sce_paf_memcpy(m_id, src, 4);
	if (m_data != NULL) {
		delete[] m_data;
		m_data = NULL;
		m_size = 0;
	}

	uint32_t allocSize = size;
	if (allocSize < 0x80)
		allocSize = 0x80;
	if ((allocSize & 1) == 1)
		allocSize++;

	m_data = (uint8_t *)ScePafStdc_3CF19248(allocSize, g_musicHeapOps.getAllocatorFn());
	if (m_data == NULL)
		return -1;

	m_size = size;
	m_hasData = true;
	m_flags = (uint16_t)(((uint32_t)src[8] << 8) | (uint32_t)src[9]);
	sce_paf_memcpy(m_data, src + 10, size);
	return (int32_t)(size + 10);
}

int32_t Id3Frame::ParseV23(const uint8_t *src, uint32_t avail)
{
	if (m_hasData && m_data != NULL)
		delete[] m_data;
	m_data = NULL;
	m_size = 0;
	m_hasData = false;
	m_id[0] = 0;
	m_flags = 0;
	if (m_hasDecoded && m_decoded != NULL) {
		delete[] m_decoded;
		m_decoded = NULL;
	}
	m_hasDecoded = false;

	if (avail < 10)
		return -1;

	uint32_t size = ((uint32_t)src[4] << 24) |
			((uint32_t)src[5] << 16) |
			((uint32_t)src[6] << 8) |
			(uint32_t)src[7];
	if (size == 0)
		return 10;
	if (size > 0x200000)
		return -1;
	if (size + 10 > avail)
		return -1;

	sce_paf_memcpy(m_id, src, 4);

	uint32_t allocSize = size;
	if (allocSize < 0x80)
		allocSize = 0x80;
	if ((allocSize & 1) == 1)
		allocSize++;

	m_data = (uint8_t *)ScePafStdc_3CF19248(allocSize, g_musicHeapOps.getAllocatorFn());
	if (m_data == NULL)
		return -1;

	m_size = size;
	m_hasData = true;
	m_flags = (uint16_t)(((uint32_t)src[8] << 8) | (uint32_t)src[9]);
	sce_paf_memcpy(m_data, src + 10, size);
	return (int32_t)(size + 10);
}

int32_t Id3Frame::ParseV22(const uint8_t *src, uint32_t avail)
{
	if (m_hasData && m_data != NULL)
		delete[] m_data;
	m_data = NULL;
	m_size = 0;
	m_hasData = false;
	m_id[0] = 0;
	m_flags = 0;
	if (m_hasDecoded && m_decoded != NULL) {
		delete[] m_decoded;
		m_decoded = NULL;
	}
	m_hasDecoded = false;

	if (avail < 6)
		return -1;

	uint32_t size = ((uint32_t)src[3] << 16) |
			((uint32_t)src[4] << 8) |
			(uint32_t)src[5];
	if (size > 0x200000)
		return -1;
	if (size + 6 > avail)
		return -1;

	char tag3[4];
	sce_paf_memcpy(tag3, src, 3);
	m_size = size;
	tag3[3] = 0;
	m_flags = 0;

	if (sce_paf_memcmp(tag3, "TT2", 3) == 0)
		sce_paf_memcpy(m_id, "TIT2", 4);
	else if (sce_paf_memcmp(tag3, "TRK", 3) == 0)
		sce_paf_memcpy(m_id, "TRCK", 4);
	else if (sce_paf_memcmp(tag3, "TP1", 3) == 0)
		sce_paf_memcpy(m_id, "TPE1", 4);
	else if (sce_paf_memcmp(tag3, "TAL", 3) == 0)
		sce_paf_memcpy(m_id, "TALB", 4);
	else if (sce_paf_memcmp(tag3, "TYE", 3) == 0)
		sce_paf_memcpy(m_id, "TYER", 4);
	else if (sce_paf_memcmp(tag3, "TCO", 3) == 0)
		sce_paf_memcpy(m_id, "TCON", 4);
	else if (sce_paf_memcmp(tag3, "COM", 3) == 0)
		sce_paf_memcpy(m_id, "COMM", 4);
	else if (sce_paf_memcmp(tag3, "TCM", 3) == 0)
		sce_paf_memcpy(m_id, "TCOM", 4);
	else if (sce_paf_memcmp(tag3, "TDA", 3) == 0)
		sce_paf_memcpy(m_id, "TDAT", 4);
	else if (sce_paf_memcmp(tag3, "TOA", 3) == 0)
		sce_paf_memcpy(m_id, "TOPE", 4);
	else if (sce_paf_memcmp(tag3, "TOR", 3) == 0)
		sce_paf_memcpy(m_id, "TORY", 4);
	else if (sce_paf_memcmp(tag3, "TCR", 3) == 0)
		sce_paf_memcpy(m_id, "TCOP", 4);
	else if (sce_paf_memcmp(tag3, "TPA", 3) == 0)
		sce_paf_memcpy(m_id, "TPOS", 4);
	else if (sce_paf_memcmp(tag3, "TBP", 3) == 0)
		sce_paf_memcpy(m_id, "TBPM", 4);
	else if (sce_paf_memcmp(tag3, "WXX", 3) == 0)
		sce_paf_memcpy(m_id, "WXXX", 4);
	else if (sce_paf_memcmp(tag3, "TSS", 3) == 0)
		sce_paf_memcpy(m_id, "TSSE", 4);
	else if (sce_paf_memcmp(tag3, "TEN", 3) == 0)
		sce_paf_memcpy(m_id, "TENC", 4);
	else if (sce_paf_memcmp(tag3, "PIC", 3) == 0)
		sce_paf_memcpy(m_id, "APIC", 4);
	else if (sce_paf_memcmp(tag3, "GEO", 3) == 0)
		sce_paf_memcpy(m_id, "GEOB", 4);
	else
		return -(int32_t)(size + 6);

	uint32_t allocSize = size;
	if (allocSize < 0x80)
		allocSize = 0x80;
	if ((allocSize & 1) == 1)
		allocSize++;

	m_data = (uint8_t *)ScePafStdc_3CF19248(allocSize, g_musicHeapOps.getAllocatorFn());
	if (m_data == NULL)
		return -1;

	m_size = size;
	m_hasData = true;
	sce_paf_memcpy(m_data, src + 6, size);
	return (int32_t)(size + 6);
}

int32_t Id3Frame::DecodeSjis(uint32_t offset)
{
	if (offset >= m_size)
		return 0;

	uint32_t rem = m_size - offset;
	if (rem == 0)
		return 0;

	paf::string utf8;
	TextEncodingConverter conv;
	paf::string src(reinterpret_cast<const char *>(m_data + offset), rem);

	if (conv.SjisToUtf8(&src, &utf8) != 0)
		return 0;

	if (m_hasDecoded && m_decoded != NULL) {
		delete[] m_decoded;
		m_decoded = NULL;
	}
	m_hasDecoded = false;

	m_decoded = (char *)ScePafStdc_3CF19248(utf8.size() + 1, g_musicHeapOps.getAllocatorFn());
	if (m_decoded == NULL)
		return -1;

	m_hasDecoded = true;
	sce_paf_memcpy(m_decoded, utf8.c_str(), utf8.size());
	m_decoded[utf8.size()] = 0;
	return (int32_t)utf8.size();
}

int32_t Id3Frame::DetectEncoding(uint32_t *outFlags, uint32_t offset)
{
	*outFlags = 0;
	if (offset >= m_size)
		return 0;

	if (m_size >= 4 && m_data[0] == 1) {
		uint16_t bom = *(const uint16_t *)(m_data + offset);
		if (bom == 0xFFFE) {
			*outFlags = 0x1122;
			return 1;
		}
		if (bom == 0xFEFF) {
			*outFlags = 0x0122;
			return 1;
		}
	}

	if (m_size == 0) {
		*outFlags = 0;
		return 0;
	}

	switch ((int8_t)m_data[0]) {
	case 0:
		*outFlags = 0x11;
		return 0;
	case 2:
		*outFlags = 0x22;
		return 1;
	case 3:
		*outFlags = 0x12;
		return 0;
	default:
		*outFlags = 0;
		return 0;
	}
}

int32_t Id3Frame::DecodeComm()
{
	if (sce_paf_memcmp(m_id, "COMM", 4) != 0)
		return -1;

	m_descPtr = (char *)(m_data + 4);
	uint32_t encFlags = 0;
	if (m_hasDecoded && m_decoded != NULL) {
		delete[] m_decoded;
		m_decoded = NULL;
	}
	m_hasDecoded = false;

	if (DetectEncoding(&encFlags, 4) != 0) {
		size_t descLen = sce_paf_wcslen(reinterpret_cast<const wchar_t *>(m_descPtr));
		uint32_t bomSkip = (encFlags & 0x100) ? 2 : 0;
		uint32_t textOff = bomSkip + (uint32_t)(descLen * 2) + 6;
		if (m_size <= textOff) {
			m_id[1] = '-';
			return -1;
		}

		uint32_t charCount = (m_size - textOff) >> 1;
		if ((encFlags & 0x1022) != 0) {
			uint8_t *p = m_data + textOff;
			for (uint32_t i = 0; i < charCount; i++) {
				uint8_t tmp = p[0];
				p[0] = p[1];
				p[1] = tmp;
				p += 2;
			}
			encFlags &= ~0x1000u;
		}

		paf::string utf8;
		TextEncodingConverter conv;
		if (conv.Utf16ToUtf8(m_data + textOff, charCount, 2, &utf8) != 0)
			return -1;

		m_decoded = (char *)ScePafStdc_3CF19248(utf8.size() + 1, g_musicHeapOps.getAllocatorFn());
		if (m_decoded == NULL)
			return -1;

		m_hasDecoded = true;
		sce_paf_memcpy(m_decoded, utf8.c_str(), utf8.size());
		m_decoded[utf8.size()] = 0;
		return (int32_t)utf8.size();
	}

	uint32_t textOff = 0;
	if ((encFlags & 0x10) != 0) {
		size_t descLen = sce_paf_strlen(m_descPtr);
		textOff = (uint32_t)descLen + 5;
		if (m_size <= textOff) {
			m_id[1] = '-';
			return -1;
		}
	} else {
		if (m_size == 0) {
			m_id[1] = '-';
			return -1;
		}
	}

	if (encFlags == 0x12) {
		uint32_t copyLen = m_size - textOff;
		m_decoded = (char *)ScePafStdc_3CF19248(copyLen + 1, g_musicHeapOps.getAllocatorFn());
		if (m_decoded == NULL)
			return -1;

		m_hasDecoded = true;
		sce_paf_memcpy(m_decoded, m_data + textOff, copyLen);
		m_decoded[copyLen] = 0;
		return (int32_t)copyLen;
	}

	if (encFlags == 0x11) {
		int32_t ret = DecodeSjis(textOff);
		return ret < 0 ? -1 : ret;
	}

	return 0;
}

int32_t Id3Frame::DecodeText()
{
	uint32_t encFlags = 0;
	if (m_hasDecoded && m_decoded != NULL) {
		delete[] m_decoded;
		m_decoded = NULL;
	}
	m_hasDecoded = false;

	if (DetectEncoding(&encFlags, 1) != 0) {
		bool hasBom = (encFlags & 0x100) != 0;
		uint32_t bomSkip = hasBom ? 2 : 0;
		uint32_t charCount = (m_size - bomSkip - 1) >> 1;
		if (hasBom && charCount == 1) {
			m_id[1] = '-';
			return -1;
		}

		if ((encFlags & 0x1022) != 0) {
			uint8_t *p = m_data + bomSkip + 1;
			for (uint32_t i = 0; i < charCount; i++) {
				uint8_t tmp = p[0];
				p[0] = p[1];
				p[1] = tmp;
				p += 2;
			}
			encFlags &= ~0x1000u;
		}

		if (sce_paf_wcslen(reinterpret_cast<const wchar_t *>(m_data + (hasBom ? 2 : 0) + 1)) == 0)
			return -1;

		paf::string utf8;
		TextEncodingConverter conv;
		if (conv.Utf16ToUtf8(m_data + 1, m_size - 1, hasBom ? 2 : 4, &utf8) != 0)
			return -1;

		m_decoded = (char *)ScePafStdc_3CF19248(utf8.size() + 1, g_musicHeapOps.getAllocatorFn());
		if (m_decoded == NULL)
			return -1;

		m_hasDecoded = true;
		sce_paf_memcpy(m_decoded, utf8.c_str(), utf8.size());
		m_decoded[utf8.size()] = 0;
		return (int32_t)utf8.size();
	}

	if (m_size == 0)
		return 0;

	if (m_data[0] == 3) {
		m_decoded = (char *)ScePafStdc_3CF19248(m_size + 1, g_musicHeapOps.getAllocatorFn());
		if (m_decoded == NULL)
			return -1;

		m_hasDecoded = true;
		sce_paf_memcpy(m_decoded, m_data + 1, m_size - 1);
		m_decoded[m_size] = 0;
		return (int32_t)(m_size - 1);
	}

	if (m_data[0] == 0) {
		int32_t ret = DecodeSjis(1);
		return ret < 0 ? -1 : ret;
	}

	return 0;
}

int32_t Id3Frame::Decode()
{
	switch (m_id[0]) {
	case 'T':
		return DecodeText();
	case 'C':
		return DecodeComm();
	default:
		return -1;
	}
}

Id3TagParser::Id3TagParser(const char *path, MusicMetadata *meta)
{
	m_path = path;
	m_field04 = false;
	m_field20 = false;
	m_encoding = 0;
	m_unsync = true;
	m_apicCount = 0;
	m_frameOffset = 0;
	m_extraBuf = NULL;
	sce_paf_memset(m_header, 0, sizeof(m_header));
	sce_paf_memcpy(m_header, "ID3", 3);
	m_meta = meta;
	m_version = 0x300;
	m_baseOffset = 0;
}

Id3TagParser::~Id3TagParser()
{
	if (m_extraBuf != NULL)
		::operator delete(m_extraBuf);
}

int32_t Id3TagParser::ParseGeob(Id3Frame *frame)
{
	uint32_t size = frame->m_size;
	const uint8_t *data = frame->m_data;
	if (size < 4)
		return -1;

	uint32_t dataOff;
	if (m_version < 0x300) {
		char mime[4];
		sce_paf_memcpy(mime, data + 1, 3);
		mime[3] = 0;
		size_t descLen = sce_paf_strlen(reinterpret_cast<const char *>(data + 5));
		if (descLen >= size - 6)
			return 15015;
		dataOff = (uint32_t)descLen + 6;
	} else {
		size_t mimeLen = sce_paf_strlen(reinterpret_cast<const char *>(data + 1));
		if (mimeLen >= size - 4)
			return 15015;
		size_t fileLen = sce_paf_strlen(reinterpret_cast<const char *>(data + mimeLen + 2));
		if (fileLen >= size - mimeLen - 4)
			return 15015;
		dataOff = (uint32_t)(fileLen + mimeLen + 4);
	}

	return (dataOff < size) ? 0 : -1;
}

int32_t Id3TagParser::ParseJpegDimensions(const uint8_t *data, int32_t len,
					  int32_t *outW, int32_t *outH)
{
	*outH = 0;
	*outW = 0;
	const uint8_t *p = data;
	const uint8_t *end = data + len;

	while (p + 8 < end) {
		if (p[0] != 0xFF)
			return -1;
		uint8_t marker = p[1];
		uint32_t segLen = ((uint32_t)p[2] << 8) | (uint32_t)p[3];
		if ((marker & 0xF8) == 0xD0 || marker == 0xD8 || marker == 0xD9) {
			p += 2;
		} else if (marker == 0xC0) {
			*outH = ReadU16BE(p + 5);
			*outW = ReadU16BE(p + 7);
			return 0;
		} else {
			p += segLen + 2;
		}
	}
	return 0;
}

int32_t Id3TagParser::ParseApic(Id3Frame *frame, int32_t *outCodec, int64_t *outOffset,
				uint64_t *outSize, int32_t *outW, int32_t *outH)
{
	const uint8_t *data = frame->m_data;
	uint32_t size = frame->m_size;
	if (size < 4)
		return -1;

	uint8_t textEnc = data[0];
	char mime3[4];
	const char *mimeStr;
	const uint8_t *descPtr;
	uint32_t mimeLen;
	uint32_t headerSize;

	if (m_version >= 0x300) {
		mimeStr = reinterpret_cast<const char *>(data + 1);
		mimeLen = (uint32_t)sce_paf_strlen(mimeStr) + 1;
		if (mimeLen >= size - 4)
			return 15015;
		descPtr = data + mimeLen + 2;
		headerSize = 10;
	} else {
		mimeStr = mime3;
		sce_paf_memcpy(mime3, data + 1, 3);
		mime3[3] = 0;
		descPtr = data + 5;
		mimeLen = 3;
		headerSize = 6;
	}

	uint32_t descLen;
	if (*(const uint16_t *)descPtr == 0xFFD8) {
		descLen = 0;
	} else {
		if (textEnc == 0 || textEnc == 3) {
			descLen = (uint32_t)sce_paf_strlen(reinterpret_cast<const char *>(descPtr)) + 1;
		} else if (textEnc <= 2) {
			descLen = (uint32_t)(sce_paf_wcslen(reinterpret_cast<const wchar_t *>(descPtr)) * 2 + 2);
		} else {
			return -1;
		}
		if (descLen >= size - mimeLen - 4)
			return 15015;
	}

	uint32_t imgOff = descLen + mimeLen + 2;
	*outOffset = m_baseOffset + (int64_t)(m_frameOffset + headerSize + imgOff);
	uint32_t imgSize = size - imgOff;

	int32_t codec = 17;
	if (mimeStr != NULL && sce_paf_strlen(mimeStr) != 0) {
		if (sce_paf_private_strtok(mimeStr, "jpg") != NULL ||
		    sce_paf_private_strtok(mimeStr, "jpeg") != NULL) {
			codec = 17;
		} else if (sce_paf_private_strtok(mimeStr, "png") != NULL ||
			   sce_paf_strncasecmp(mimeStr, "PNG", 3) == 0) {
			codec = 18;
		}
	}

	*outCodec = codec;
	*outSize = imgSize;

	if (imgOff >= size)
		return -1;

	const uint8_t *imgData = data + imgOff;
	if (ParseJpegDimensions(imgData, (int32_t)imgSize, outW, outH) != 0 &&
	    imgSize >= 32 &&
	    sce_paf_memcmp(s_pngSignature, imgData, 8) == 0 &&
	    sce_paf_memcmp("IHDR", imgData + 12, 4) == 0) {
		*outW = (int32_t)ReadU32BE(imgData + 16);
		*outH = (int32_t)ReadU32BE(imgData + 20);
	}

	if (*outW != 0 && *outH != 0)
		m_apicCount++;

	return 0;
}

int32_t Id3TagParser::ApplyFrame(Id3Frame *frame)
{
	int32_t decodedLen = frame->Decode();
	const char *text = NULL;
	size_t textLen = 0;

	if (decodedLen > 0) {
		text = frame->m_decoded;
		textLen = (size_t)decodedLen;
		if (text != NULL) {
			size_t actualLen = sce_paf_strlen(text);
			if (actualLen != 0 && textLen > actualLen)
				textLen = actualLen;
		}
	} else if (frame->m_id[0] == 'T') {
		return 0;
	}

	switch (frame->m_id[1]) {
	case 'A':
		if (sce_paf_memcmp(frame->m_id, "TALB", 4) == 0 && m_meta != NULL) {
			paf::string s(text, textLen);
			m_meta->albumName = s;
		}
		break;
	case 'B':
		if (sce_paf_memcmp(frame->m_id, "TBPM", 4) == 0 &&
		    (sce_paf_look_ctype_table(text[0]) & 4) != 0 &&
		    textLen < 4) {
			char buf[4];
			sce_paf_memcpy(buf, text, textLen);
			buf[textLen] = 0;
			sce_paf_atoi(buf);
		}
		break;
	case 'C':
		if (sce_paf_memcmp(frame->m_id, "TCON", 4) == 0) {
			size_t copyLen = textLen < 128 ? textLen : 127;
			char *tmp = new char[copyLen + 1];
			if (tmp != NULL) {
				sce_paf_memcpy(tmp, text, copyLen);
				tmp[copyLen] = 0;
				const char *p = tmp;
				const char *genreName = ParseId3Genre(&p);
				if (genreName != NULL) {
					paf::string g(genreName);
					if (m_meta != NULL)
						m_meta->genre = g;
				} else {
					paf::string g(p, copyLen - (size_t)(p - tmp));
					if (m_meta != NULL)
						m_meta->genre = g;
				}
				delete[] tmp;
			}
		}
		break;
	case 'D':
		if (sce_paf_memcmp(frame->m_id, "TDRL", 4) == 0) {
			m_datePriority = 8;
		} else if (sce_paf_memcmp(frame->m_id, "TDRC", 4) == 0 && m_datePriority < 4) {
			m_datePriority = 4;
		} else if (sce_paf_memcmp(frame->m_id, "TDOR", 4) == 0 && m_datePriority < 2) {
			m_datePriority = 2;
		} else {
			break;
		}
		if ((sce_paf_look_ctype_table(text[0]) & 4) != 0) {
			char yearBuf[8];
			size_t n = textLen > 4 ? 4 : textLen;
			sce_paf_strncpy(yearBuf, text, n);
		}
		break;
	case 'E':
		if (sce_paf_memcmp(frame->m_id, "GEOB", 4) == 0)
			ParseGeob(frame);
		break;
	case 'I':
		if (sce_paf_memcmp(frame->m_id, "TIT2", 4) == 0) {
			if (m_meta != NULL) {
				paf::string s(text, textLen);
				m_meta->title = s;
			}
		} else {
			sce_paf_memcmp(frame->m_id, "TIT3", 4);
		}
		break;
	case 'L':
		sce_paf_memcmp(frame->m_id, "TLAN", 4);
		break;
	case 'O':
		if (sce_paf_memcmp(frame->m_id, "COMM", 4) == 0) {
			if (frame->m_data != NULL && frame->m_size >= 4 && frame->m_descPtr != NULL) {
				bool skip = false;
				if (frame->m_data[0] == 0 && frame->m_size > 7) {
					for (const char *const *it = s_itunesCommentSkips; *it != NULL; ++it) {
						size_t len = sce_paf_strlen(*it);
						if (sce_paf_memcmp(frame->m_descPtr, *it, len) == 0) {
							skip = true;
							break;
						}
					}
				}
				if (!skip && m_meta != NULL) {
					paf::string s(text, textLen);
					m_meta->comment = s;
				}
			}
		} else if (sce_paf_memcmp(frame->m_id, "TORY", 4) == 0) {
			if (m_meta != NULL) {
				paf::string s(text, textLen);
				m_meta->releasedDate = s;
			}
		}
		break;
	case 'P':
		if (sce_paf_memcmp(frame->m_id, "TPE1", 4) == 0) {
			if (m_meta != NULL) {
				paf::string s(text, textLen);
				m_meta->artist = s;
			}
		} else if (sce_paf_memcmp(frame->m_id, "TPE2", 4) == 0) {
			if (m_meta != NULL) {
				paf::string s(text, textLen);
				m_meta->albumArtist = s;
			}
		} else if (sce_paf_memcmp(frame->m_id, "APIC", 4) == 0) {
			if (m_apicCount != 0) {
				m_apicCount++;
			} else {
				int32_t codec = 0;
				int64_t offset = 0;
				uint64_t size = 0;
				int32_t width = 0;
				int32_t height = 0;
				if (ParseApic(frame, &codec, &offset, &size, &width, &height) == 0 &&
				    m_meta != NULL) {
					m_meta->iconOffset = offset;
					m_meta->iconSize = (int64_t)size;
					m_meta->iconWidth = width;
					m_meta->iconHeight = height;
					m_meta->iconCodecType = codec;
				}
			}
		} else if (sce_paf_memcmp(frame->m_id, "TPOS", 4) == 0 &&
			   (sce_paf_look_ctype_table(text[0]) & 4) != 0 &&
			   m_meta != NULL) {
			paf::string s(text, textLen);
			m_meta->discNum = sce_paf_atoi(s.c_str());
		}
		break;
	case 'R':
		if (sce_paf_memcmp(frame->m_id, "TRCK", 4) == 0 && m_meta != NULL) {
			paf::string s(text, textLen);
			m_meta->trackNum = sce_paf_atoi(s.c_str());
		}
		break;
	case 'Y':
		if (sce_paf_memcmp(frame->m_id, "TYER", 4) == 0 && m_meta != NULL) {
			paf::string s(text, textLen);
			m_meta->releasedDate = s;
		}
		break;
	default:
		break;
	}
	return 0;
}

int32_t Id3TagParser::Parse(uint8_t *hdr10, BufferedFileReader *reader, int64_t *outTagEnd)
{
	if (reader == NULL)
		return 1;
	if (sce_paf_memcmp(hdr10, "ID3", 3) != 0)
		return 1;

	uint16_t ver = ReadU16BE(hdr10 + 3);
	if (ver != 0x200 && ver != 0x300 && ver != 0x301 && ver != 0x400)
		return 15009;
	if (ver == 0x301)
		ver = 0x400;

	m_version = ver;
	uint32_t tagSize = ((uint32_t)(hdr10[6] & 0x7F) << 21) |
			   ((uint32_t)(hdr10[7] & 0x7F) << 14) |
			   ((uint32_t)(hdr10[8] & 0x7F) << 7) |
			   (uint32_t)(hdr10[9] & 0x7F);
	m_frameOffset = 10;

	uint8_t *buf = (uint8_t *)ScePafStdc_3CF19248(tagSize, g_musicHeapOps.getAllocatorFn());
	if (buf == NULL)
		return 11;

	int32_t bytesRead = 0;
	if (reader->Read(buf, tagSize, &bytesRead) != 0 || (uint32_t)bytesRead != tagSize) {
		delete[] buf;
		return 37;
	}

	uint32_t parsedSize = tagSize;
	if ((hdr10[5] & 0x80) != 0) {
		uint32_t outIdx = 0;
		bool prevFF = false;
		for (uint32_t i = 0; i < tagSize; i++) {
			uint8_t b = buf[i];
			if (b == 0xFF) {
				prevFF = true;
				buf[outIdx++] = b;
			} else if (prevFF && b == 0x00) {
				prevFF = false;
			} else {
				prevFF = false;
				buf[outIdx++] = b;
			}
		}
		parsedSize = outIdx;
		m_unsync = true;
	} else {
		m_unsync = false;
	}

	uint32_t rem = parsedSize;
	if (ver != 0x200 && (hdr10[5] & 0x40) != 0) {
		uint32_t extSize = (((uint32_t)(buf[0] & 0x7F) << 21) |
				    ((uint32_t)(buf[1] & 0x7F) << 14) |
				    ((uint32_t)(buf[2] & 0x7F) << 7) |
				    (uint32_t)(buf[3] & 0x7F)) + 4;
		if (extSize > parsedSize) {
			delete[] buf;
			return 15009;
		}
		rem = parsedSize - extSize;
		m_frameOffset += extSize;
	}

	hdr10[5] &= (uint8_t)~0x40;
	m_datePriority = 0;
	m_apicCount = 0;

	Id3AllocatorPair allocPair = { &DefaultId3Malloc, &DefaultId3Free };
	Id3Frame frame(&allocPair);

	while (rem != 0) {
		if (parsedSize < rem || buf[parsedSize - rem] == 0)
			break;

		const uint8_t *cur = buf + (parsedSize - rem);
		int32_t step;
		if (m_version >= 0x400)
			step = frame.ParseV24(cur, rem);
		else if (m_version >= 0x300)
			step = frame.ParseV23(cur, rem);
		else
			step = frame.ParseV22(cur, rem);

		if (step == -1 || step == 0)
			break;

		uint32_t advance;
		if (step >= 0) {
			rem -= (uint32_t)step;
			advance = (uint32_t)step;
			if (frame.m_size != 0) {
				if (frame.m_data != NULL) {
					switch ((int8_t)frame.m_data[0]) {
					case 1:
						m_encoding = 1;
						break;
					case 2:
						m_encoding = 2;
						break;
					case 3:
						m_encoding = 3;
						break;
					default:
						m_encoding = 0;
						break;
					}
				}
				ApplyFrame(&frame);
			}
		} else {
			advance = (uint32_t)(-step);
			rem -= advance;
		}
		m_frameOffset += advance;
	}

	delete[] buf;
	if (outTagEnd != NULL)
		*outTagEnd = (int64_t)(parsedSize + 10);
	return 0;
}

void Id3TagParser::SetOffset(uint32_t offset)
{
	m_frameOffset = offset;
}

const char *ParseId3Genre(const char **inOutStr)
{
	const char *p = *inOutStr;
	if (*p != '(')
		return NULL;

	*inOutStr = p + 1;
	if (p[1] == '(')
		return NULL;

	if ((sce_paf_look_ctype_table(p[1]) & 4) == 0) {
		*inOutStr = p;
		return NULL;
	}

	int32_t id = sce_paf_atoi(*inOutStr);
	const char *name = GetId3GenreName(id);
	if (name != NULL)
		return name;

	--(*inOutStr);
	return NULL;
}

} /* namespace metagen */
