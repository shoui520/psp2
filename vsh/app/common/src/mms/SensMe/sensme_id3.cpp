/*
 * SceSensMe ID3 (v2.2 / v2.3 / v2.4 / ea3) tag parser and reader.
 */
#include "sensme_internal.h"

namespace sensme {

/* ==================== Id3TagHeader ==================== */

Id3TagHeader::Id3TagHeader()
	: m_magicPad(0), m_version(0x0300), m_flags(0), m_flagsPad(0), m_size(0), m_bodyOffset(0)
{
	m_magic[0] = 'I';
	m_magic[1] = 'D';
	m_magic[2] = '3';
}

Id3TagHeader::~Id3TagHeader()
{
}

int32_t Id3TagHeader::Parse(InputStream *stream)
{
	if (stream == NULL)
		return -2;

	uint8_t b = 0;
	do {
		int32_t ret = stream->Read(&b, 1);
		if (ret != 0)
			return ret;
	} while (b == 0);

	int32_t ret = stream->Seek(-1, 1);
	if (ret != 0)
		return ret;

	uint8_t hdr[10];
	ret = stream->Read(hdr, 10);
	if (ret != 0)
		return ret;

	m_magic[0] = hdr[0];
	m_magic[1] = hdr[1];
	m_magic[2] = hdr[2];

	if (sce_paf_memcmp(m_magic, "ID3", 3) != 0 &&
	    sce_paf_memcmp(m_magic, "ea3", 3) != 0) {
		if (hdr[0] == 0xFF) {
			uint8_t hi = hdr[1] & 0xF0;
			if ((hi == 0xF0 || hi == 0xE0) && (hdr[1] & 0x06) != 0) {
				m_magic[0] = 'I';
				m_magic[1] = 'D';
				m_magic[2] = '3';
				m_version = 0x0300;
				m_flags = 0;
				m_size = 0;
				m_bodyOffset = 0;
				return stream->Seek(0, 0);
			}
		}
		return -3;
	}

	uint16_t ver = (uint16_t)(((uint16_t)hdr[3] << 8) | hdr[4]);
	m_version = ver;
	if (ver != 0x0200 && ver != 0x0300 && ver != 0x0301 && ver != 0x0400)
		return -3;

	m_flags = hdr[5];
	m_size = ((uint32_t)(hdr[6] & 0x7F) << 21) |
		 ((uint32_t)(hdr[7] & 0x7F) << 14) |
		 ((uint32_t)(hdr[8] & 0x7F) << 7) |
		 (uint32_t)(hdr[9] & 0x7F);

	return stream->Tell(&m_bodyOffset);
}

int32_t Id3TagHeader::GetVersionKind() const
{
	if (m_version == 0x0400 || m_version == 0x0301)
		return 3;
	if (m_version == 0x0300)
		return 2;
	return (m_version == 0x0200) ? 1 : 0;
}

uint32_t Id3TagHeader::GetTagSize() const
{
	return m_size;
}

uint32_t Id3TagHeader::GetBodyOffset() const
{
	return m_bodyOffset;
}

/* ==================== Id3FrameHeader hierarchy ==================== */

Id3FrameHeader::Id3FrameHeader()
	: m_bodyOffset(0), m_bodySize(0)
{
}

Id3FrameHeader::~Id3FrameHeader()
{
}

uint32_t Id3FrameHeader::GetBodyOffset() const
{
	return m_bodyOffset;
}

uint32_t Id3FrameHeader::GetBodySize() const
{
	return m_bodySize;
}

int32_t Id3FrameHeader::WriteHeaderDefault(OutputStream *stream)
{
	if (stream == NULL)
		return -2;
	return WriteHeader(stream, m_bodySize);
}

Id3v22FrameHeader::Id3v22FrameHeader()
{
	sce_paf_memset(m_id, 0, 3);
}

Id3v22FrameHeader::~Id3v22FrameHeader()
{
}

int32_t Id3v22FrameHeader::ReadHeader(InputStream *stream)
{
	if (stream == NULL)
		return -2;

	int32_t ret = stream->Read(m_id, 3);
	if (ret != 0)
		return ret;

	uint8_t sz[3];
	ret = stream->Read(sz, 3);
	if (ret != 0)
		return ret;

	m_bodySize = ((uint32_t)sz[0] << 16) | ((uint32_t)sz[1] << 8) | sz[2];
	return stream->Tell(&m_bodyOffset);
}

int32_t Id3v22FrameHeader::WriteHeader(OutputStream *stream, uint32_t size)
{
	if (stream == NULL)
		return -2;

	int32_t ret = stream->Write(m_id, 3);
	if (ret != 0)
		return ret;

	uint8_t sz[3];
	sz[0] = (uint8_t)(size >> 16);
	sz[1] = (uint8_t)(size >> 8);
	sz[2] = (uint8_t)size;
	return stream->Write(sz, 3);
}

int32_t Id3v22FrameHeader::GetFrameKind()
{
	if (m_id[0] == 0)
		return 1;
	if (sce_paf_memcmp("GEO", m_id, 3) == 0)
		return 2;
	if (sce_paf_memcmp("PIC", m_id, 3) == 0)
		return 3;
	if (sce_paf_memcmp("TAL", m_id, 3) == 0)
		return 4;
	if (sce_paf_memcmp("TCO", m_id, 3) == 0)
		return 5;
	if (sce_paf_memcmp("TT2", m_id, 3) == 0)
		return 6;
	if (sce_paf_memcmp("TP1", m_id, 3) == 0)
		return 7;
	if (sce_paf_memcmp("TP2", m_id, 3) == 0)
		return 8;
	if (sce_paf_memcmp("TOA", m_id, 3) == 0)
		return 9;
	if (sce_paf_memcmp("TYE", m_id, 3) == 0)
		return 10;
	if (sce_paf_memcmp("TRK", m_id, 3) == 0)
		return 11;
	if (sce_paf_memcmp("UFI", m_id, 3) == 0)
		return 12;
	return 0;
}

uint32_t Id3v22FrameHeader::GetHeaderSize()
{
	return 6;
}

Id3v23FrameHeader::Id3v23FrameHeader()
	: m_flags(0)
{
	sce_paf_memset(m_id, 0, 4);
}

Id3v23FrameHeader::~Id3v23FrameHeader()
{
}

int32_t Id3v23FrameHeader::ReadHeader(InputStream *stream)
{
	if (stream == NULL)
		return -2;

	int32_t ret = stream->Read(m_id, 4);
	if (ret != 0)
		return ret;

	uint8_t sz[4];
	ret = stream->Read(sz, 4);
	if (ret != 0)
		return ret;

	m_bodySize = ((uint32_t)sz[0] << 24) | ((uint32_t)sz[1] << 16) |
		     ((uint32_t)sz[2] << 8) | sz[3];

	uint8_t fl[2];
	ret = stream->Read(fl, 2);
	if (ret != 0)
		return ret;

	m_flags = (uint16_t)(((uint16_t)fl[0] << 8) | fl[1]);
	return stream->Tell(&m_bodyOffset);
}

int32_t Id3v23FrameHeader::WriteHeader(OutputStream *stream, uint32_t size)
{
	if (stream == NULL)
		return -2;

	int32_t ret = stream->Write(m_id, 4);
	if (ret != 0)
		return ret;

	uint8_t sz[4];
	sz[0] = (uint8_t)(size >> 24);
	sz[1] = (uint8_t)(size >> 16);
	sz[2] = (uint8_t)(size >> 8);
	sz[3] = (uint8_t)size;
	ret = stream->Write(sz, 4);
	if (ret != 0)
		return ret;

	uint8_t fl[2];
	fl[0] = (uint8_t)(m_flags >> 8);
	fl[1] = (uint8_t)m_flags;
	return stream->Write(fl, 2);
}

int32_t Id3v23FrameHeader::GetFrameKind()
{
	if (m_id[0] == 0)
		return 1;
	if (sce_paf_memcmp("GEOB", m_id, 4) == 0)
		return 2;
	if (sce_paf_memcmp("APIC", m_id, 4) == 0)
		return 3;
	if (sce_paf_memcmp("TALB", m_id, 4) == 0)
		return 4;
	if (sce_paf_memcmp("TCON", m_id, 4) == 0)
		return 5;
	if (sce_paf_memcmp("TIT2", m_id, 4) == 0)
		return 6;
	if (sce_paf_memcmp("TPE1", m_id, 4) == 0)
		return 7;
	if (sce_paf_memcmp("TPE2", m_id, 4) == 0)
		return 8;
	if (sce_paf_memcmp("TOPE", m_id, 4) == 0)
		return 9;
	if (sce_paf_memcmp("TYER", m_id, 4) == 0)
		return 10;
	if (sce_paf_memcmp("TRCK", m_id, 4) == 0)
		return 11;
	if (sce_paf_memcmp("UFID", m_id, 4) == 0)
		return 12;
	if (sce_paf_memcmp("TXXX", m_id, 4) == 0)
		return 13;
	return 0;
}

uint32_t Id3v23FrameHeader::GetHeaderSize()
{
	return 10;
}

Id3v24FrameHeader::Id3v24FrameHeader()
	: m_flags(0)
{
	sce_paf_memset(m_id, 0, 4);
}

Id3v24FrameHeader::~Id3v24FrameHeader()
{
}

int32_t Id3v24FrameHeader::ReadHeader(InputStream *stream)
{
	if (stream == NULL)
		return -2;

	int32_t ret = stream->Read(m_id, 4);
	if (ret != 0)
		return ret;

	uint8_t sz[4];
	ret = stream->Read(sz, 4);
	if (ret != 0)
		return ret;

	m_bodySize = ((uint32_t)(sz[0] & 0x7F) << 21) |
		     ((uint32_t)(sz[1] & 0x7F) << 14) |
		     ((uint32_t)(sz[2] & 0x7F) << 7) |
		     (uint32_t)(sz[3] & 0x7F);

	uint8_t fl[2];
	ret = stream->Read(fl, 2);
	if (ret != 0)
		return ret;

	m_flags = (uint16_t)(((uint16_t)fl[0] << 8) | fl[1]);
	return stream->Tell(&m_bodyOffset);
}

int32_t Id3v24FrameHeader::WriteHeader(OutputStream *stream, uint32_t size)
{
	if (stream == NULL)
		return -2;

	int32_t ret = stream->Write(m_id, 4);
	if (ret != 0)
		return ret;

	uint8_t sz[4];
	sz[0] = (uint8_t)((size >> 21) & 0x7F);
	sz[1] = (uint8_t)((size >> 14) & 0x7F);
	sz[2] = (uint8_t)((size >> 7) & 0x7F);
	sz[3] = (uint8_t)(size & 0x7F);
	ret = stream->Write(sz, 4);
	if (ret != 0)
		return ret;

	uint8_t fl[2];
	fl[0] = (uint8_t)(m_flags >> 8);
	fl[1] = (uint8_t)m_flags;
	return stream->Write(fl, 2);
}

int32_t Id3v24FrameHeader::GetFrameKind()
{
	if (m_id[0] == 0)
		return 1;
	if (sce_paf_memcmp("GEOB", m_id, 4) == 0)
		return 2;
	if (sce_paf_memcmp("APIC", m_id, 4) == 0)
		return 3;
	if (sce_paf_memcmp("TALB", m_id, 4) == 0)
		return 4;
	if (sce_paf_memcmp("TCON", m_id, 4) == 0)
		return 5;
	if (sce_paf_memcmp("TIT2", m_id, 4) == 0)
		return 6;
	if (sce_paf_memcmp("TPE1", m_id, 4) == 0)
		return 7;
	if (sce_paf_memcmp("TPE2", m_id, 4) == 0)
		return 8;
	if (sce_paf_memcmp("TOPE", m_id, 4) == 0)
		return 9;
	if (sce_paf_memcmp("TYER", m_id, 4) == 0)
		return 10;
	if (sce_paf_memcmp("TRCK", m_id, 4) == 0)
		return 11;
	if (sce_paf_memcmp("UFID", m_id, 4) == 0)
		return 12;
	return 0;
}

uint32_t Id3v24FrameHeader::GetHeaderSize()
{
	return 10;
}

/* ==================== Id3FrameBody hierarchy ==================== */

Id3FrameBody::Id3FrameBody(OwnPtr<Id3FrameHeader> &header)
	: m_header(header)
{
}

Id3FrameBody::~Id3FrameBody()
{
}

uint32_t Id3FrameBody::GetTotalSize()
{
	return m_header.get()->GetHeaderSize() + m_header.get()->GetBodySize();
}

int32_t Id3FrameBody::ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize)
{
	if (stream == NULL || outOffset == NULL || outSize == NULL)
		return -2;
	if (m_header.get() == NULL)
		return -1;
	*outOffset = m_header.get()->GetBodyOffset();
	*outSize = m_header.get()->GetBodySize();
	return 0;
}

int32_t Id3FrameBody::Prepare(InputStream *stream)
{
	return (stream != NULL) ? 0 : -2;
}

int32_t Id3FrameBody::CopyTo(InputStream *inStream, OutputStream *outStream)
{
	if (inStream == NULL || outStream == NULL)
		return -2;
	if (m_header.get() == NULL)
		return -1;

	int32_t ret = m_header.get()->WriteHeaderDefault(outStream);
	if (ret != 0)
		return ret;

	StreamPosGuard guard;
	ret = guard.Save(inStream);
	if (ret != 0)
		return ret;

	ret = inStream->Seek((int32_t)m_header.get()->GetBodyOffset(), 0);
	if (ret != 0)
		return ret;

	return CopyStream(outStream, inStream, m_header.get()->GetBodySize());
}

Id3PicFrameBase::Id3PicFrameBase(OwnPtr<Id3FrameHeader> &header, uint8_t picType, int32_t mime)
	: Id3FrameBody(header), m_picType(picType), m_mime(mime)
{
}

Id3PicFrameBase::~Id3PicFrameBase()
{
}

uint8_t Id3PicFrameBase::GetPicType() const
{
	return m_picType;
}

int32_t Id3PicFrameBase::GetMime() const
{
	return m_mime;
}

Id3v22PicFrame::Id3v22PicFrame(OwnPtr<Id3FrameHeader> &header, uint8_t picType, int32_t mime)
	: Id3PicFrameBase(header, picType, mime)
{
}

Id3v22PicFrame::~Id3v22PicFrame()
{
}

int32_t Id3v22PicFrame::ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize)
{
	if (stream == NULL || outOffset == NULL || outSize == NULL)
		return -2;
	if (m_header.get() == NULL)
		return -1;

	StreamPosGuard guard;
	int32_t ret = guard.Save(stream);
	if (ret != 0)
		return ret;

	uint32_t baseOff = m_header.get()->GetBodyOffset();
	ret = stream->Seek((int32_t)baseOff, 0);
	if (ret != 0)
		return ret;

	int32_t totalLen = (int32_t)m_header.get()->GetBodySize();
	uint8_t enc = 0;
	ret = stream->Read(&enc, 1);
	if (ret != 0)
		return ret;
	if (totalLen - 1 < 0)
		return -3;

	char fmt[4];
	ret = stream->Read(fmt, 3);
	if (ret != 0)
		return ret;
	if (totalLen - 4 < 0)
		return -3;

	if (sce_paf_memcmp(fmt, "JPG", 3) == 0)
		m_mime = 0;
	else if (sce_paf_memcmp(fmt, "PNG", 3) == 0)
		m_mime = 1;

	ret = stream->Read(&m_picType, 1);
	if (ret != 0)
		return ret;

	int32_t remain = totalLen - 5;
	if (remain < 0)
		return -3;

	if (enc != 0) {
		for (;;) {
			uint16_t ch = 0;
			ret = stream->Read(&ch, 2);
			if (ret != 0)
				return ret;
			remain -= 2;
			if (ch == 0)
				break;
			if (remain < 0)
				return -3;
		}
	} else {
		for (;;) {
			uint8_t ch = 0;
			ret = stream->Read(&ch, 1);
			if (ret != 0)
				return ret;
			remain -= 1;
			if (ch == 0)
				break;
			if (remain < 0)
				return -3;
		}
	}

	*outOffset = baseOff + (uint32_t)(totalLen - remain);
	*outSize = (uint32_t)remain;
	return 0;
}

Id3ApicFrame::Id3ApicFrame(OwnPtr<Id3FrameHeader> &header, uint8_t picType, int32_t mime)
	: Id3PicFrameBase(header, picType, mime)
{
}

Id3ApicFrame::~Id3ApicFrame()
{
}

int32_t Id3ApicFrame::ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize)
{
	if (stream == NULL || outOffset == NULL || outSize == NULL)
		return -2;
	if (m_header.get() == NULL)
		return -1;

	StreamPosGuard guard;
	int32_t ret = guard.Save(stream);
	if (ret != 0)
		return ret;

	uint32_t baseOff = m_header.get()->GetBodyOffset();
	ret = stream->Seek((int32_t)baseOff, 0);
	if (ret != 0)
		return ret;

	int32_t totalLen = (int32_t)m_header.get()->GetBodySize();
	uint8_t enc = 0;
	ret = stream->Read(&enc, 1);
	if (ret != 0)
		return ret;

	int32_t remain = totalLen - 1;
	if (remain < 0)
		return -3;

	char mimeBuf[32];
	sce_paf_memset(mimeBuf, 0, sizeof(mimeBuf));
	int32_t idx = 0;
	for (;;) {
		ret = stream->Read(&mimeBuf[idx], 1);
		if (ret != 0)
			return ret;
		remain--;
		if (mimeBuf[idx] == '\0')
			break;
		idx++;
		if (idx >= 32 || remain < 0)
			return -3;
	}

	if (sce_paf_strcmp("image/jpeg", mimeBuf) == 0 ||
	    sce_paf_strcmp("image/jpg", mimeBuf) == 0 ||
	    sce_paf_strcmp("image/jpe", mimeBuf) == 0) {
		m_mime = 0;
	} else if (sce_paf_strcmp("image/png", mimeBuf) == 0 ||
		   sce_paf_strcmp("image/x-png", mimeBuf) == 0) {
		m_mime = 1;
	}

	ret = stream->Read(&m_picType, 1);
	if (ret != 0)
		return ret;

	remain--;
	if (remain < 0)
		return -3;

	if (enc != 0) {
		for (;;) {
			uint16_t ch = 0;
			ret = stream->Read(&ch, 2);
			if (ret != 0)
				return ret;
			remain -= 2;
			if (ch == 0)
				break;
			if (remain < 0)
				return -3;
		}
	} else {
		for (;;) {
			uint8_t ch = 0;
			ret = stream->Read(&ch, 1);
			if (ret != 0)
				return ret;
			remain -= 1;
			if (ch == 0)
				break;
			if (remain < 0)
				return -3;
		}
	}

	*outOffset = baseOff + (uint32_t)(totalLen - remain);
	*outSize = (uint32_t)remain;
	return 0;
}

Id3GeobFrame::Id3GeobFrame(OwnPtr<Id3FrameHeader> &header)
	: Id3FrameBody(header)
{
}

Id3GeobFrame::~Id3GeobFrame()
{
}

int32_t Id3GeobFrame::ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize)
{
	if (stream == NULL || outOffset == NULL || outSize == NULL)
		return -2;
	if (m_header.get() == NULL)
		return -1;

	StreamPosGuard guard;
	int32_t ret = guard.Save(stream);
	if (ret != 0)
		return ret;

	uint32_t baseOff = m_header.get()->GetBodyOffset();
	ret = stream->Seek((int32_t)baseOff, 0);
	if (ret != 0)
		return ret;

	int32_t bodyLen = (int32_t)m_header.get()->GetBodySize();
	int32_t payloadLen = 0;
	ret = ScanSmfmfGeobPayload(stream, bodyLen, &payloadLen);
	if (ret != 0)
		return ret;

	*outOffset = baseOff + (uint32_t)(bodyLen - payloadLen);
	*outSize = (uint32_t)payloadLen;
	return 0;
}

Id3TextFrame::Id3TextFrame(OwnPtr<Id3FrameHeader> &header, int32_t encoding)
	: Id3FrameBody(header), m_encoding(encoding)
{
}

Id3TextFrame::~Id3TextFrame()
{
}

int32_t Id3TextFrame::ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize)
{
	if (stream == NULL || outOffset == NULL || outSize == NULL)
		return -2;
	if (m_header.get() == NULL)
		return -1;

	StreamPosGuard guard;
	int32_t ret = guard.Save(stream);
	if (ret != 0)
		return ret;

	uint32_t baseOff = m_header.get()->GetBodyOffset();
	ret = stream->Seek((int32_t)baseOff, 0);
	if (ret != 0)
		return ret;

	int32_t bodyLen = (int32_t)m_header.get()->GetBodySize();
	uint8_t enc = 0;
	ret = stream->Read(&enc, 1);
	if (ret != 0)
		return ret;

	int32_t textLen = bodyLen - 1;
	if (textLen < 0)
		return -3;

	*outOffset = baseOff + 1;
	*outSize = (uint32_t)textLen;
	m_encoding = -1;

	if (enc == 0) {
		m_encoding = 0;
	} else if (enc == 1) {
		if (textLen < 2) {
			m_encoding = 2;
		} else {
			uint8_t bom[2];
			ret = stream->Read(bom, 2);
			if (ret != 0)
				return ret;
			if (bom[0] == 0xFE && bom[1] == 0xFF)
				m_encoding = 3;
			else if (bom[0] == 0xFF && bom[1] == 0xFE)
				m_encoding = 5;
			else
				m_encoding = 2;
		}
	} else if (enc == 2) {
		m_encoding = 2;
	} else if (enc == 3) {
		m_encoding = 1;
	}

	return 0;
}

int32_t Id3TextFrame::GetEncoding() const
{
	return m_encoding;
}

Id3UfidFrame::Id3UfidFrame(OwnPtr<Id3FrameHeader> &header)
	: Id3FrameBody(header)
{
}

Id3UfidFrame::~Id3UfidFrame()
{
}

int32_t Id3UfidFrame::ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize)
{
	if (stream == NULL || outOffset == NULL || outSize == NULL)
		return -2;
	if (m_header.get() == NULL)
		return -1;

	StreamPosGuard guard;
	int32_t ret = guard.Save(stream);
	if (ret != 0)
		return ret;

	uint32_t baseOff = m_header.get()->GetBodyOffset();
	ret = stream->Seek((int32_t)baseOff, 0);
	if (ret != 0)
		return ret;

	int32_t totalLen = (int32_t)m_header.get()->GetBodySize();
	int32_t remain = totalLen;
	char owner[1024];
	sce_paf_memset(owner, 0, sizeof(owner));

	int32_t idx = 0;
	for (;;) {
		ret = stream->Read(&owner[idx], 1);
		if (ret != 0)
			return ret;
		remain--;
		if (owner[idx] == '\0')
			break;
		idx++;
		if (idx >= 1024 || remain < 0)
			return -3;
	}

	if (sce_paf_strcmp(owner, "http://www.cddb.com/id3/taginfo1.html") != 0 &&
	    sce_paf_strcmp(owner, "www.cddb.com/id3/taginfo.html") != 0)
		return 1;

	*outOffset = baseOff + (uint32_t)(totalLen - remain);
	*outSize = (uint32_t)remain;
	return 0;
}

/* ==================== ID3MediaFileReader ==================== */

int32_t Id3FrameKindToTagId(int32_t frameKind, bool allowSecondaryArtist)
{
	switch (frameKind) {
	case 4:  return 3;
	case 5:  return 2;
	case 6:  return 1;
	case 7:  return 0;
	case 8:
	case 9:  return allowSecondaryArtist ? 0 : -1;
	case 10: return 6;
	case 11: return 7;
	default: return -1;
	}
}

ID3MediaFileReaderBase::ID3MediaFileReaderBase()
	: m_geobRawCb(NULL), m_geobRawCtx(NULL),
	  m_txxxRawCb(NULL), m_txxxRawCtx(NULL)
{
}

ID3MediaFileReaderBase::~ID3MediaFileReaderBase()
{
}

ID3MediaFileReader::ID3MediaFileReader(int32_t mode)
	: m_stream(), m_header(), m_mode(mode)
{
}

ID3MediaFileReader::~ID3MediaFileReader()
{
	Close();
}

int32_t ID3MediaFileReader::Close()
{
	m_stream.reset();
	return 0;
}

int32_t ID3MediaFileReader::Open(OwnPtr<InputStream> &src)
{
	Close();
	BufferedInputStream *bs = new BufferedInputStream(src);
	if (bs == NULL)
		return -4;

	int32_t ret = m_header.Parse(bs);
	if (ret != 0) {
		delete bs;
		return ret;
	}

	m_stream.reset(bs, true);
	return 0;
}

int32_t ID3MediaFileReader::Create(InputStream *stream, MediaFileReader **outReader, bool takeOwnership)
{
	if (stream == NULL)
		return -2;
	OwnPtr<InputStream> guard(stream, takeOwnership);
	if (outReader == NULL)
		return -2;

	int32_t ret = stream->Seek(0, 0);
	if (ret != 0)
		return ret;

	ID3MediaFileReader *reader = new ID3MediaFileReader(0);
	if (reader == NULL)
		return -4;

	ret = reader->Open(guard);
	if (ret != 0) {
		delete reader;
		return ret;
	}

	*outReader = reader;
	return 0;
}

int32_t ID3MediaFileReader::HandleUfidFrame(Id3FrameHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	if (m_ufidCb == NULL || hdr->GetFrameKind() != 12)
		return 0;

	OwnPtr<Id3FrameHeader> ref(hdr, false);
	Id3UfidFrame frame(ref);
	uint32_t off = 0, sz = 0;
	int32_t ret = frame.ParseBody(m_stream.get(), &off, &sz);
	if (ret < 0)
		return ret;
	if (ret == 0)
		return m_ufidCb(m_ufidCtx, off, sz);
	return 0;
}

int32_t ID3MediaFileReader::HandleTextFrame(Id3FrameHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	if (m_tagCb == NULL)
		return 0;

	int32_t tagId = Id3FrameKindToTagId(hdr->GetFrameKind(), m_mode == 1);
	if (tagId == -1)
		return 0;

	OwnPtr<Id3FrameHeader> ref(hdr, false);
	Id3TextFrame frame(ref, -1);
	uint32_t off = 0, sz = 0;
	int32_t ret = frame.ParseBody(m_stream.get(), &off, &sz);
	if (ret != 0)
		return ret;

	if (sz > 1024)
		sz = 1024;

	int32_t enc = frame.GetEncoding();
	uint8_t *buf = new uint8_t[sz];
	if (buf == NULL)
		return -4;

	ret = ReadBytes(off, buf, sz);
	if (ret != 0) {
		delete[] buf;
		return ret;
	}

	ret = m_tagCb(m_tagCtx, buf, sz, tagId, enc);
	delete[] buf;
	return ret;
}

int32_t ID3MediaFileReader::HandlePicFrame(Id3FrameHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	if (m_picCb == NULL || hdr->GetFrameKind() != 3)
		return 0;

	OwnPtr<Id3FrameHeader> ref(hdr, false);
	Id3PicFrameBase *frame = NULL;
	int32_t ver = m_header.GetVersionKind();
	if (ver == 1) {
		frame = new Id3v22PicFrame(ref, 0, 255);
	} else if (ver == 2 || ver == 3) {
		frame = new Id3ApicFrame(ref, 0, 255);
	} else {
		return -1;
	}
	if (frame == NULL)
		return -4;

	uint32_t off = 0, sz = 0;
	int32_t ret = frame->ParseBody(m_stream.get(), &off, &sz);
	if (ret != 0) {
		delete frame;
		return ret;
	}

	ret = m_picCb(m_picCtx, off, sz, frame->GetPicType(), frame->GetMime());
	delete frame;
	return ret;
}

int32_t ID3MediaFileReader::HandleGeobFrame(Id3FrameHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	if (m_smfmfCb == NULL || hdr->GetFrameKind() != 2)
		return 0;

	OwnPtr<Id3FrameHeader> ref(hdr, false);
	Id3GeobFrame frame(ref);
	uint32_t off = 0, sz = 0;
	int32_t ret = frame.ParseBody(m_stream.get(), &off, &sz);
	if (ret < 0)
		return ret;
	if (ret == 0)
		return m_smfmfCb(m_smfmfCtx, off, sz);
	return 0;
}

int32_t ID3MediaFileReader::Parse()
{
	if (m_stream.get() == NULL)
		return -1;

	uint32_t startOff = m_header.GetBodyOffset();
	uint32_t tagSize = m_header.GetTagSize();
	int32_t ret = m_stream.get()->Seek((int32_t)startOff, 0);
	if (ret != 0)
		return ret;

	Id3FrameHeader *hdr = NULL;
	int32_t ver = m_header.GetVersionKind();
	if (ver == 1)
		hdr = new Id3v22FrameHeader();
	else if (ver == 2)
		hdr = new Id3v23FrameHeader();
	else if (ver == 3)
		hdr = new Id3v24FrameHeader();
	else
		return -1;

	if (hdr == NULL)
		return -4;

	for (;;) {
		uint32_t pos = 0;
		ret = m_stream.get()->Tell(&pos);
		if (ret != 0)
			break;
		if (pos - startOff >= tagSize) {
			ret = 0;
			break;
		}
		ret = hdr->ReadHeader(m_stream.get());
		if (ret != 0)
			break;
		if (hdr->GetFrameKind() == 1) {
			ret = 0;
			break;
		}
		ret = HandleGeobFrame(hdr);
		if (ret != 0)
			break;
		ret = HandlePicFrame(hdr);
		if (ret != 0)
			break;
		ret = HandleTextFrame(hdr);
		if (ret != 0)
			break;
		ret = HandleUfidFrame(hdr);
		if (ret != 0)
			break;
		if (m_geobRawCb != NULL && hdr->GetFrameKind() == 2) {
			ret = m_geobRawCb(m_geobRawCtx, hdr->GetBodyOffset(), hdr->GetBodySize());
			if (ret != 0)
				break;
		}
		if (m_txxxRawCb != NULL && hdr->GetFrameKind() == 13) {
			ret = m_txxxRawCb(m_txxxRawCtx, hdr->GetBodyOffset(), hdr->GetBodySize());
			if (ret != 0)
				break;
		}
		ret = m_stream.get()->Seek((int32_t)hdr->GetBodySize(), 1);
		if (ret != 0)
			break;
	}

	delete hdr;
	return ret;
}

int32_t ID3MediaFileReader::ReadBytes(uint32_t offset, void *buf, uint32_t size)
{
	if (buf == NULL)
		return -2;
	if (m_stream.get() == NULL)
		return -1;

	StreamPosGuard guard;
	int32_t ret = guard.Save(m_stream.get());
	if (ret != 0)
		return ret;

	ret = m_stream.get()->Seek((int32_t)offset, 0);
	if (ret != 0)
		return ret;

	return m_stream.get()->Read(buf, size);
}

} /* namespace sensme */
