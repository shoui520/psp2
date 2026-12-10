/*
 * SceSensMe WMA / ASF metadata parser, reader, and shared GEOB SMFMF header scanner.
 */
#include "sensme_internal.h"

namespace sensme {


static const uint8_t kAsfGuidEmpty[16] = {
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};
static const uint8_t kAsfGuidHeader[16] = {
	0x30, 0x26, 0xB2, 0x75, 0x8E, 0x66, 0xCF, 0x11,
	0xA6, 0xD9, 0x00, 0xAA, 0x00, 0x62, 0xCE, 0x6C
};
static const uint8_t kAsfGuidContentDesc[16] = {
	0x33, 0x26, 0xB2, 0x75, 0x8E, 0x66, 0xCF, 0x11,
	0xA6, 0xD9, 0x00, 0xAA, 0x00, 0x62, 0xCE, 0x6C
};
static const uint8_t kAsfGuidExtContentDesc[16] = {
	0x40, 0xA4, 0xD0, 0xD2, 0x07, 0xE3, 0xD2, 0x11,
	0x97, 0xF0, 0x00, 0xA0, 0xC9, 0x5E, 0xA8, 0x50
};
static const uint8_t kAsfGuidFileProp[16] = {
	0xA1, 0xDC, 0xAB, 0x8C, 0x47, 0xA9, 0xCF, 0x11,
	0x8E, 0xE4, 0x00, 0xC0, 0x0C, 0x20, 0x53, 0x65
};
static const uint8_t kAsfGuidHeaderExt[16] = {
	0xB5, 0x03, 0xBF, 0x5F, 0x2E, 0xA9, 0xCF, 0x11,
	0x8E, 0xE3, 0x00, 0xC0, 0x0C, 0x20, 0x53, 0x65
};
static const uint8_t kAsfGuidMetaLib[16] = {
	0x94, 0x1C, 0x23, 0x44, 0x98, 0x94, 0xD1, 0x49,
	0xA1, 0x41, 0x1D, 0x13, 0x4E, 0x45, 0x70, 0x54
};

static const uint8_t *GetAsfGuid(int32_t kind)
{
	switch (kind) {
	case 1:  return kAsfGuidHeader;
	case 2:  return kAsfGuidContentDesc;
	case 3:  return kAsfGuidExtContentDesc;
	case 4:  return kAsfGuidHeaderExt;
	case 5:  return kAsfGuidFileProp;
	case 6:  return kAsfGuidMetaLib;
	default: return kAsfGuidEmpty;
	}
}

static const uint16_t kUtf16Smfmf[6] = { 'S', 'M', 'F', 'M', 'F', 0 };
static const uint16_t kUtf16WmPicture[11] = { 'W', 'M', '/', 'P', 'i', 'c', 't', 'u', 'r', 'e', 0 };
static const uint16_t kUtf16WmAlbumTitle[14] = {
	'W', 'M', '/', 'A', 'l', 'b', 'u', 'm', 'T', 'i', 't', 'l', 'e', 0
};
static const uint16_t kUtf16WmAlbumArtist[15] = {
	'W', 'M', '/', 'A', 'l', 'b', 'u', 'm', 'A', 'r', 't', 'i', 's', 't', 0
};
static const uint16_t kUtf16WmGenre[9] = { 'W', 'M', '/', 'G', 'e', 'n', 'r', 'e', 0 };
static const uint16_t kUtf16WmYear[8] = { 'W', 'M', '/', 'Y', 'e', 'a', 'r', 0 };
static const uint16_t kUtf16WmTrackNumber[15] = {
	'W', 'M', '/', 'T', 'r', 'a', 'c', 'k', 'N', 'u', 'm', 'b', 'e', 'r', 0
};
static const uint16_t kUtf16GnUniqueFileId[24] = {
	'G', 'N', '/', 'U', 'n', 'i', 'q', 'u', 'e', 'F', 'i', 'l',
	'e', 'I', 'd', 'e', 'n', 't', 'i', 'f', 'i', 'e', 'r', 0
};
static const uint16_t kUtf16ImageJpeg[11] = { 'i', 'm', 'a', 'g', 'e', '/', 'j', 'p', 'e', 'g', 0 };
static const uint16_t kUtf16ImagePng[10] = { 'i', 'm', 'a', 'g', 'e', '/', 'p', 'n', 'g', 0 };

static const uint8_t kZeroBytes[4] = { 0, 0, 0, 0 };
static const uint8_t kBomBe[2] = { 0xFE, 0xFF };
static const uint8_t kBomLe[2] = { 0xFF, 0xFE };
static const uint8_t kUsrSmfmfUtf16Be[20] = {
	0, 'U', 0, 'S', 0, 'R', 0, '_', 0, 'S', 0, 'M', 0, 'F', 0, 'M', 0, 'F', 0, 0
};
static const uint8_t kUsrSmfmfUtf16Le[20] = {
	'U', 0, 'S', 0, 'R', 0, '_', 0, 'S', 0, 'M', 0, 'F', 0, 'M', 0, 'F', 0, 0, 0
};

static inline int32_t DetectUtf16Encoding(const uint8_t *buf)
{
	if (buf[0] == 0xFE && buf[1] == 0xFF)
		return 3;
	if (buf[0] == 0xFF && buf[1] == 0xFE)
		return 5;
	return 4;
}


/* ==================== Shared SMFMF GEOB payload scanner ==================== */

int32_t ParseSmfmfGeobHeader(InputStream *stream, int32_t availSize, int32_t *outPayloadSize, uint8_t skipDesc)
{
	if (stream == NULL || outPayloadSize == NULL)
		return -2;

	StreamPosGuard guard;
	int32_t ret = guard.Save(stream);
	if (ret != 0)
		return ret;
	if (availSize < 0)
		return -3;

	uint8_t enc = 0;
	ret = stream->Read(&enc, 1);
	if (ret != 0)
		return ret;

	uint32_t charUnit = (enc != 0 && enc <= 2) ? 2 : 1;
	if (availSize - 1 < 0)
		return -3;

	char mime[20];
	ret = stream->Read(mime, 18);
	if (ret != 0)
		return ret;
	if (sce_paf_strcasecmp("application/smfmf", mime) != 0)
		return 1;

	int32_t remain = availSize - 19;
	if (remain < 0)
		return -3;

	uint8_t ch[4];
	do {
		ret = stream->Read(ch, charUnit);
		if (ret != 0)
			return ret;
		remain -= (int32_t)charUnit;
		if (remain < 0)
			return -3;
	} while (sce_paf_memcmp(ch, kZeroBytes, charUnit) != 0);

	if (skipDesc != 0) {
		for (;;) {
			uint8_t d[4];
			ret = stream->Read(d, charUnit);
			if (ret != 0)
				return ret;
			remain -= (int32_t)charUnit;
			if (remain < 0)
				return -3;
			if (sce_paf_memcmp(d, kZeroBytes, charUnit) == 0)
				break;
		}
		*outPayloadSize = remain;
		return 0;
	}

	if (enc == 0 || enc > 2) {
		char desc[12];
		ret = stream->Read(desc, 10);
		if (ret != 0)
			return ret;
		if (sce_paf_memcmp("USR_SMFMF", desc, 10) != 0)
			return 1;
		remain -= 10;
		if (remain < 0)
			return -3;
		*outPayloadSize = remain;
		return 0;
	}

	int32_t bomKind = 0;
	if (enc == 1) {
		uint8_t bom[2];
		ret = stream->Read(bom, 2);
		if (ret != 0)
			return ret;
		if (sce_paf_memcmp(kBomBe, bom, 2) == 0)
			bomKind = 2;
		else if (sce_paf_memcmp(kBomLe, bom, 2) == 0)
			bomKind = 1;
		else
			return -3;
		remain -= 2;
		if (remain < 0)
			return -3;
	}

	uint8_t udesc[20];
	ret = stream->Read(udesc, 20);
	if (ret != 0)
		return ret;

	if (bomKind <= 0) {
		if (sce_paf_memcmp(kUsrSmfmfUtf16Le, udesc, 20) != 0 &&
		    sce_paf_memcmp(kUsrSmfmfUtf16Be, udesc, 20) != 0)
			return 1;
	} else if (bomKind == 1) {
		if (sce_paf_memcmp(kUsrSmfmfUtf16Le, udesc, 20) != 0)
			return 1;
	} else {
		if (sce_paf_memcmp(kUsrSmfmfUtf16Be, udesc, 20) != 0)
			return 1;
	}

	remain -= 20;
	if (remain < 0)
		return -3;

	*outPayloadSize = remain;
	return 0;
}

int32_t ScanSmfmfGeobPayload(InputStream *stream, int32_t availSize, int32_t *outPayloadSize)
{
	if (stream == NULL || outPayloadSize == NULL)
		return -2;
	int32_t ret = ParseSmfmfGeobHeader(stream, availSize, outPayloadSize, 0);
	if (ret != 0) {
		ret = ParseSmfmfGeobHeader(stream, availSize, outPayloadSize, 1);
		if (ret != 0)
			return 1;
	}
	return ret;
}

/* ==================== ASF Object & Descriptor classes ==================== */

class AsfObjectHeader {
public:
	AsfObjectHeader();
	~AsfObjectHeader();
	int32_t ReadHeader(InputStream *stream);
	const uint8_t *GetGuid() const;
	uint32_t GetBodySize() const;

private:
	uint8_t m_guid[16];
	uint32_t m_sizeLo;
	uint32_t m_sizeHi;
	uint32_t m_bodyOffset;
};

/* Non-virtual Extended Content Descriptor (20 bytes) */
class AsfExtContentDesc {
public:
	AsfExtContentDesc();
	~AsfExtContentDesc();
	int32_t Read(InputStream *stream);
	int32_t Write(OutputStream *stream);
	uint16_t GetValueType() const;
	uint16_t GetValueSize() const;
	uint32_t GetValueOffset() const;
	int32_t GetAttrKind() const;

private:
	uint16_t m_nameLen;
	uint16_t m_valType;
	uint16_t m_valLen;
	uint8_t *m_name;
	bool m_nameOwned;
	uint32_t m_valOffset;
};

/* Virtual Metadata Library Descriptor (28 bytes) */
class AsfMetaLibDesc {
public:
	AsfMetaLibDesc();
	virtual ~AsfMetaLibDesc();
	int32_t Read(InputStream *stream);
	int32_t Write(OutputStream *stream);
	uint32_t GetDataSize() const;
	uint32_t GetValueOffset() const;
	int32_t GetAttrKind() const;

private:
	uint16_t m_langIdx;
	uint16_t m_streamNum;
	uint16_t m_nameLen;
	uint16_t m_dataType;
	uint32_t m_dataLen;
	uint8_t *m_name;
	bool m_nameOwned;
	uint32_t m_valOffset;
};

class AsfExtContentBody {
public:
	AsfExtContentBody(OwnPtr<AsfExtContentDesc> &desc);
	virtual ~AsfExtContentBody();
	virtual int32_t ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize);
	virtual int32_t CopyTo(InputStream *inStream, OutputStream *outStream);

protected:
	OwnPtr<AsfExtContentDesc> m_desc;
};

class AsfExtSmfmfBody : public AsfExtContentBody {
public:
	AsfExtSmfmfBody(OwnPtr<AsfExtContentDesc> &desc);
	virtual ~AsfExtSmfmfBody();
	virtual int32_t ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize);
};

class AsfExtPictureBody : public AsfExtContentBody {
public:
	AsfExtPictureBody(OwnPtr<AsfExtContentDesc> &desc);
	virtual ~AsfExtPictureBody();
	virtual int32_t ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize);
	uint8_t GetPicType() const;
	int32_t GetMime() const;

private:
	uint8_t m_picType;
	int32_t m_mime;
};

class AsfMetaLibBody {
public:
	AsfMetaLibBody(OwnPtr<AsfMetaLibDesc> &desc);
	virtual ~AsfMetaLibBody();
	virtual int32_t ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize);
	virtual int32_t CopyTo(InputStream *inStream, OutputStream *outStream);

protected:
	OwnPtr<AsfMetaLibDesc> m_desc;
};

class AsfMetaLibSmfmfBody : public AsfMetaLibBody {
public:
	AsfMetaLibSmfmfBody(OwnPtr<AsfMetaLibDesc> &desc);
	virtual ~AsfMetaLibSmfmfBody();
	virtual int32_t ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize);
};

class AsfMetaLibPictureBody : public AsfMetaLibBody {
public:
	AsfMetaLibPictureBody(OwnPtr<AsfMetaLibDesc> &desc);
	virtual ~AsfMetaLibPictureBody();
	virtual int32_t ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize);
	uint8_t GetPicType() const;
	int32_t GetMime() const;

private:
	uint8_t m_picType;
	int32_t m_mime;
};

AsfObjectHeader::AsfObjectHeader()
	: m_sizeLo(24), m_sizeHi(0), m_bodyOffset(0)
{
	sce_paf_memset(m_guid, 0, 16);
}

AsfObjectHeader::~AsfObjectHeader()
{
}

int32_t AsfObjectHeader::ReadHeader(InputStream *stream)
{
	if (stream == NULL)
		return -2;
	int32_t ret = stream->Read(m_guid, 16);
	if (ret != 0)
		return ret;
	uint8_t lo[4], hi[4];
	ret = stream->Read(lo, 4);
	if (ret != 0)
		return ret;
	m_sizeLo = (uint32_t)lo[0] | ((uint32_t)lo[1] << 8) |
		   ((uint32_t)lo[2] << 16) | ((uint32_t)lo[3] << 24);
	ret = stream->Read(hi, 4);
	if (ret != 0)
		return ret;
	m_sizeHi = (uint32_t)hi[0] | ((uint32_t)hi[1] << 8) |
		   ((uint32_t)hi[2] << 16) | ((uint32_t)hi[3] << 24);
	if (m_sizeLo < 24)
		return -3;
	return stream->Tell(&m_bodyOffset);
}

const uint8_t *AsfObjectHeader::GetGuid() const
{
	return m_guid;
}

uint32_t AsfObjectHeader::GetBodySize() const
{
	return m_sizeLo - 24;
}

AsfExtContentDesc::AsfExtContentDesc()
	: m_nameLen(0), m_valType(0), m_valLen(0),
	  m_name(NULL), m_nameOwned(true), m_valOffset(0)
{
}

AsfExtContentDesc::~AsfExtContentDesc()
{
	if (m_name != NULL) {
		if (m_nameOwned) {
			uint8_t *old = m_name;
			m_name = NULL;
			delete[] old;
		}
		m_name = NULL;
		m_nameOwned = true;
	}
}

int32_t AsfExtContentDesc::Read(InputStream *stream)
{
	if (stream == NULL)
		return -2;
	uint8_t b[2];
	int32_t ret = stream->Read(b, 2);
	if (ret != 0)
		return ret;
	m_nameLen = (uint16_t)(b[0] | ((uint16_t)b[1] << 8));
	uint8_t *buf = new uint8_t[m_nameLen];
	if (m_name != buf) {
		if (m_name != NULL && m_nameOwned) {
			uint8_t *old = m_name;
			m_name = NULL;
			delete[] old;
		}
		m_name = buf;
		m_nameOwned = true;
	}
	if (m_name == NULL)
		return -4;
	ret = stream->Read(m_name, m_nameLen);
	if (ret != 0)
		return ret;
	ret = stream->Read(b, 2);
	if (ret != 0)
		return ret;
	m_valType = (uint16_t)(b[0] | ((uint16_t)b[1] << 8));
	ret = stream->Read(b, 2);
	if (ret != 0)
		return ret;
	m_valLen = (uint16_t)(b[0] | ((uint16_t)b[1] << 8));
	return stream->Tell(&m_valOffset);
}

int32_t AsfExtContentDesc::Write(OutputStream *stream)
{
	if (stream == NULL)
		return -2;
	if (m_name == NULL)
		return -1;
	uint8_t b[2];
	b[0] = (uint8_t)m_nameLen;
	b[1] = (uint8_t)(m_nameLen >> 8);
	int32_t ret = stream->Write(b, 2);
	if (ret != 0)
		return ret;
	ret = stream->Write(m_name, m_nameLen);
	if (ret != 0)
		return ret;
	b[0] = (uint8_t)m_valType;
	b[1] = (uint8_t)(m_valType >> 8);
	ret = stream->Write(b, 2);
	if (ret != 0)
		return ret;
	b[0] = (uint8_t)m_valLen;
	b[1] = (uint8_t)(m_valLen >> 8);
	return stream->Write(b, 2);
}

uint16_t AsfExtContentDesc::GetValueType() const
{
	return m_valType;
}

uint16_t AsfExtContentDesc::GetValueSize() const
{
	return m_valLen;
}

uint32_t AsfExtContentDesc::GetValueOffset() const
{
	return m_valOffset;
}

int32_t AsfExtContentDesc::GetAttrKind() const
{
	if (m_nameLen == 12 && sce_paf_memcmp(m_name, kUtf16Smfmf, 12) == 0)
		return 1;
	if (m_nameLen == 22 && sce_paf_memcmp(m_name, kUtf16WmPicture, 22) == 0)
		return 2;
	if (m_nameLen == 28 && sce_paf_memcmp(m_name, kUtf16WmAlbumTitle, 28) == 0)
		return 3;
	if (m_nameLen == 30 && sce_paf_memcmp(m_name, kUtf16WmAlbumArtist, 30) == 0)
		return 4;
	if (m_nameLen == 18 && sce_paf_memcmp(m_name, kUtf16WmGenre, 18) == 0)
		return 5;
	if (m_nameLen == 16 && sce_paf_memcmp(m_name, kUtf16WmYear, 16) == 0)
		return 6;
	if (m_nameLen == 30 && sce_paf_memcmp(m_name, kUtf16WmTrackNumber, 30) == 0)
		return 7;
	if (m_nameLen == 48 && sce_paf_memcmp(m_name, kUtf16GnUniqueFileId, 48) == 0)
		return 8;
	return 0;
}

AsfMetaLibDesc::AsfMetaLibDesc()
	: m_langIdx(0), m_streamNum(0), m_nameLen(0), m_dataType(0),
	  m_dataLen(0), m_name(NULL), m_nameOwned(true), m_valOffset(0)
{
}

AsfMetaLibDesc::~AsfMetaLibDesc()
{
	if (m_name != NULL) {
		if (m_nameOwned) {
			uint8_t *old = m_name;
			m_name = NULL;
			delete[] old;
		}
		m_name = NULL;
		m_nameOwned = true;
	}
}

int32_t AsfMetaLibDesc::Read(InputStream *stream)
{
	if (stream == NULL)
		return -2;
	uint8_t wordBuf[2], dwordBuf[4];
	int32_t ret = stream->Read(wordBuf, 2);
	if (ret != 0)
		return ret;
	m_langIdx = (uint16_t)(wordBuf[0] | ((uint16_t)wordBuf[1] << 8));
	ret = stream->Read(wordBuf, 2);
	if (ret != 0)
		return ret;
	m_streamNum = (uint16_t)(wordBuf[0] | ((uint16_t)wordBuf[1] << 8));
	ret = stream->Read(wordBuf, 2);
	if (ret != 0)
		return ret;
	m_nameLen = (uint16_t)(wordBuf[0] | ((uint16_t)wordBuf[1] << 8));
	ret = stream->Read(wordBuf, 2);
	if (ret != 0)
		return ret;
	m_dataType = (uint16_t)(wordBuf[0] | ((uint16_t)wordBuf[1] << 8));
	ret = stream->Read(dwordBuf, 4);
	if (ret != 0)
		return ret;
	m_dataLen = (uint32_t)dwordBuf[0] | ((uint32_t)dwordBuf[1] << 8) |
		    ((uint32_t)dwordBuf[2] << 16) | ((uint32_t)dwordBuf[3] << 24);

	uint8_t *buf = new uint8_t[m_nameLen];
	if (m_name != buf) {
		if (m_name != NULL && m_nameOwned) {
			uint8_t *old = m_name;
			m_name = NULL;
			delete[] old;
		}
		m_name = buf;
		m_nameOwned = true;
	}
	if (m_name == NULL)
		return -4;
	ret = stream->Read(m_name, m_nameLen);
	if (ret != 0)
		return ret;
	return stream->Tell(&m_valOffset);
}

int32_t AsfMetaLibDesc::Write(OutputStream *stream)
{
	if (stream == NULL)
		return -2;
	if (m_name == NULL)
		return -1;
	uint8_t wordBuf[2], dwordBuf[4];
	wordBuf[0] = (uint8_t)m_langIdx;
	wordBuf[1] = (uint8_t)(m_langIdx >> 8);
	int32_t ret = stream->Write(wordBuf, 2);
	if (ret != 0)
		return ret;
	wordBuf[0] = (uint8_t)m_streamNum;
	wordBuf[1] = (uint8_t)(m_streamNum >> 8);
	ret = stream->Write(wordBuf, 2);
	if (ret != 0)
		return ret;
	wordBuf[0] = (uint8_t)m_nameLen;
	wordBuf[1] = (uint8_t)(m_nameLen >> 8);
	ret = stream->Write(wordBuf, 2);
	if (ret != 0)
		return ret;
	wordBuf[0] = (uint8_t)m_dataType;
	wordBuf[1] = (uint8_t)(m_dataType >> 8);
	ret = stream->Write(wordBuf, 2);
	if (ret != 0)
		return ret;
	dwordBuf[0] = (uint8_t)m_dataLen;
	dwordBuf[1] = (uint8_t)(m_dataLen >> 8);
	dwordBuf[2] = (uint8_t)(m_dataLen >> 16);
	dwordBuf[3] = (uint8_t)(m_dataLen >> 24);
	ret = stream->Write(dwordBuf, 4);
	if (ret != 0)
		return ret;
	return stream->Write(m_name, m_nameLen);
}

uint32_t AsfMetaLibDesc::GetDataSize() const
{
	return m_dataLen;
}

uint32_t AsfMetaLibDesc::GetValueOffset() const
{
	return m_valOffset;
}

int32_t AsfMetaLibDesc::GetAttrKind() const
{
	if (m_nameLen == 12 && sce_paf_memcmp(m_name, kUtf16Smfmf, 12) == 0)
		return 1;
	if (m_nameLen == 22 && sce_paf_memcmp(m_name, kUtf16WmPicture, 22) == 0)
		return 2;
	return 0;
}

AsfExtContentBody::AsfExtContentBody(OwnPtr<AsfExtContentDesc> &desc)
	: m_desc(desc)
{
}

AsfExtContentBody::~AsfExtContentBody()
{
}

int32_t AsfExtContentBody::ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize)
{
	if (stream == NULL || outOffset == NULL || outSize == NULL)
		return -2;
	if (m_desc.get() == NULL)
		return -1;
	*outOffset = m_desc.get()->GetValueOffset();
	*outSize = m_desc.get()->GetValueSize();
	return 0;
}

int32_t AsfExtContentBody::CopyTo(InputStream *inStream, OutputStream *outStream)
{
	if (inStream == NULL || outStream == NULL)
		return -2;
	if (m_desc.get() == NULL)
		return -1;
	int32_t ret = m_desc.get()->Write(outStream);
	if (ret != 0)
		return ret;
	StreamPosGuard guard;
	ret = guard.Save(inStream);
	if (ret != 0)
		return ret;
	ret = inStream->Seek((int32_t)m_desc.get()->GetValueOffset(), 0);
	if (ret != 0)
		return ret;
	return CopyStream(outStream, inStream, m_desc.get()->GetValueSize());
}

AsfExtSmfmfBody::AsfExtSmfmfBody(OwnPtr<AsfExtContentDesc> &desc)
	: AsfExtContentBody(desc)
{
}

AsfExtSmfmfBody::~AsfExtSmfmfBody()
{
}

int32_t AsfExtSmfmfBody::ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize)
{
	if (stream == NULL || outOffset == NULL || outSize == NULL)
		return -2;
	if (m_desc.get() == NULL)
		return -1;

	StreamPosGuard guard;
	int32_t ret = guard.Save(stream);
	if (ret != 0)
		return ret;

	ret = stream->Seek((int32_t)m_desc.get()->GetValueOffset(), 0);
	if (ret != 0)
		return ret;

	int32_t totalLen = (int32_t)m_desc.get()->GetValueSize();
	int32_t payloadLen = 0;
	ret = ScanSmfmfGeobPayload(stream, totalLen, &payloadLen);
	if (ret < 0)
		return ret;

	uint32_t baseOff = m_desc.get()->GetValueOffset();
	if (ret == 0) {
		*outOffset = baseOff + (uint32_t)(totalLen - payloadLen);
		*outSize = (uint32_t)payloadLen;
	} else {
		*outOffset = baseOff;
		*outSize = m_desc.get()->GetValueSize();
	}
	return 0;
}

AsfExtPictureBody::AsfExtPictureBody(OwnPtr<AsfExtContentDesc> &desc)
	: AsfExtContentBody(desc), m_picType(0), m_mime(255)
{
}

AsfExtPictureBody::~AsfExtPictureBody()
{
}

int32_t AsfExtPictureBody::ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize)
{
	if (stream == NULL || outOffset == NULL || outSize == NULL)
		return -2;
	if (m_desc.get() == NULL)
		return -1;

	StreamPosGuard guard;
	int32_t ret = guard.Save(stream);
	if (ret != 0)
		return ret;

	uint32_t baseOff = m_desc.get()->GetValueOffset();
	ret = stream->Seek((int32_t)baseOff, 0);
	if (ret != 0)
		return ret;

	uint16_t totalLen = m_desc.get()->GetValueSize();
	ret = stream->Read(&m_picType, 1);
	if (ret != 0)
		return ret;
	if ((int32_t)totalLen - 1 < 0)
		return -3;

	uint8_t picSizeBytes[4];
	ret = stream->Read(picSizeBytes, 4);
	if (ret != 0)
		return ret;

	int32_t remain = (int32_t)totalLen - 5;
	if (remain < 0)
		return -3;

	uint16_t mimeBuf[32];
	sce_paf_memset(mimeBuf, 0, sizeof(mimeBuf));
	uint32_t idx = 0;
	for (;;) {
		ret = stream->Read(&mimeBuf[idx], 2);
		if (ret != 0)
			return ret;
		remain -= 2;
		if (mimeBuf[idx] == 0)
			break;
		idx++;
		if (idx >= 32 || remain < 0)
			return -3;
	}

	if (sce_paf_memcmp(kUtf16ImageJpeg, mimeBuf, 22) == 0)
		m_mime = 0;
	else if (sce_paf_memcmp(kUtf16ImagePng, mimeBuf, 20) == 0)
		m_mime = 1;
	else
		m_mime = 255;

	uint16_t descCh = 0;
	do {
		ret = stream->Read(&descCh, 2);
		if (ret != 0)
			return ret;
		remain -= 2;
		if (remain < 0)
			return -3;
	} while (descCh != 0);

	*outOffset = baseOff + (uint32_t)((int32_t)totalLen - remain);
	*outSize = (uint32_t)remain;
	return 0;
}

uint8_t AsfExtPictureBody::GetPicType() const
{
	return m_picType;
}

int32_t AsfExtPictureBody::GetMime() const
{
	return m_mime;
}

AsfMetaLibBody::AsfMetaLibBody(OwnPtr<AsfMetaLibDesc> &desc)
	: m_desc(desc)
{
}

AsfMetaLibBody::~AsfMetaLibBody()
{
}

int32_t AsfMetaLibBody::ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize)
{
	if (stream == NULL || outOffset == NULL || outSize == NULL)
		return -2;
	if (m_desc.get() == NULL)
		return -1;
	*outOffset = m_desc.get()->GetValueOffset();
	*outSize = m_desc.get()->GetDataSize();
	return 0;
}

int32_t AsfMetaLibBody::CopyTo(InputStream *inStream, OutputStream *outStream)
{
	if (inStream == NULL || outStream == NULL)
		return -2;
	if (m_desc.get() == NULL)
		return -1;
	int32_t ret = m_desc.get()->Write(outStream);
	if (ret != 0)
		return ret;
	StreamPosGuard guard;
	ret = guard.Save(inStream);
	if (ret != 0)
		return ret;
	ret = inStream->Seek((int32_t)m_desc.get()->GetValueOffset(), 0);
	if (ret != 0)
		return ret;
	return CopyStream(outStream, inStream, m_desc.get()->GetDataSize());
}

AsfMetaLibSmfmfBody::AsfMetaLibSmfmfBody(OwnPtr<AsfMetaLibDesc> &desc)
	: AsfMetaLibBody(desc)
{
}

AsfMetaLibSmfmfBody::~AsfMetaLibSmfmfBody()
{
}

int32_t AsfMetaLibSmfmfBody::ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize)
{
	if (stream == NULL || outOffset == NULL || outSize == NULL)
		return -2;
	if (m_desc.get() == NULL)
		return -1;

	StreamPosGuard guard;
	int32_t ret = guard.Save(stream);
	if (ret != 0)
		return ret;

	ret = stream->Seek((int32_t)m_desc.get()->GetValueOffset(), 0);
	if (ret != 0)
		return ret;

	int32_t totalLen = (int32_t)m_desc.get()->GetDataSize();
	int32_t payloadLen = 0;
	ret = ScanSmfmfGeobPayload(stream, totalLen, &payloadLen);
	if (ret < 0)
		return ret;

	uint32_t baseOff = m_desc.get()->GetValueOffset();
	if (ret == 0) {
		*outOffset = baseOff + (uint32_t)(totalLen - payloadLen);
		*outSize = (uint32_t)payloadLen;
	} else {
		*outOffset = baseOff;
		*outSize = m_desc.get()->GetDataSize();
	}
	return 0;
}

AsfMetaLibPictureBody::AsfMetaLibPictureBody(OwnPtr<AsfMetaLibDesc> &desc)
	: AsfMetaLibBody(desc), m_picType(0), m_mime(255)
{
}

AsfMetaLibPictureBody::~AsfMetaLibPictureBody()
{
}

int32_t AsfMetaLibPictureBody::ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize)
{
	if (stream == NULL || outOffset == NULL || outSize == NULL)
		return -2;
	if (m_desc.get() == NULL)
		return -1;

	StreamPosGuard guard;
	int32_t ret = guard.Save(stream);
	if (ret != 0)
		return ret;

	uint32_t baseOff = m_desc.get()->GetValueOffset();
	ret = stream->Seek((int32_t)baseOff, 0);
	if (ret != 0)
		return ret;

	int32_t totalLen = (int32_t)m_desc.get()->GetDataSize();
	ret = stream->Read(&m_picType, 1);
	if (ret != 0)
		return ret;
	if (totalLen - 1 < 0)
		return -3;

	uint8_t picSizeBytes[4];
	ret = stream->Read(picSizeBytes, 4);
	if (ret != 0)
		return ret;

	int32_t remain = totalLen - 5;
	if (remain < 0)
		return -3;

	uint16_t mimeBuf[32];
	sce_paf_memset(mimeBuf, 0, sizeof(mimeBuf));
	uint32_t idx = 0;
	for (;;) {
		ret = stream->Read(&mimeBuf[idx], 2);
		if (ret != 0)
			return ret;
		remain -= 2;
		if (mimeBuf[idx] == 0)
			break;
		idx++;
		if (idx >= 32 || remain < 0)
			return -3;
	}

	/* Preserve Sony's comparison without storing into m_mime */
	if (sce_paf_memcmp(kUtf16ImageJpeg, mimeBuf, 22) != 0)
		(void)sce_paf_memcmp(kUtf16ImagePng, mimeBuf, 20);

	uint16_t descCh = 0;
	do {
		ret = stream->Read(&descCh, 2);
		if (ret != 0)
			return ret;
		remain -= 2;
		if (remain < 0)
			return -3;
	} while (descCh != 0);

	*outOffset = baseOff + (uint32_t)(totalLen - remain);
	*outSize = (uint32_t)remain;
	return 0;
}

uint8_t AsfMetaLibPictureBody::GetPicType() const
{
	return m_picType;
}

int32_t AsfMetaLibPictureBody::GetMime() const
{
	return m_mime;
}

/* ==================== WMAMediaFileReader ==================== */

WMAMediaFileReaderBase::~WMAMediaFileReaderBase()
{
}

WMAMediaFileReader::WMAMediaFileReader()
	: m_stream()
{
}

WMAMediaFileReader::~WMAMediaFileReader()
{
	Close();
}

int32_t WMAMediaFileReader::Close()
{
	m_stream.reset();
	return 0;
}

int32_t WMAMediaFileReader::Open(OwnPtr<InputStream> &src)
{
	Close();
	BufferedInputStream *bs = new BufferedInputStream(src);
	if (bs == NULL)
		return -4;
	m_stream.reset(bs, true);
	return 0;
}

int32_t WMAMediaFileReader::Create(InputStream *stream, MediaFileReader **outReader, bool takeOwnership)
{
	if (stream == NULL)
		return -2;
	OwnPtr<InputStream> guard(stream, takeOwnership);
	if (outReader == NULL)
		return -2;

	int32_t ret = stream->Seek(0, 0);
	if (ret != 0)
		return ret;

	WMAMediaFileReader *reader = new WMAMediaFileReader();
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

int32_t WMAMediaFileReader::HandleMetaLibPicture(AsfMetaLibDesc *desc)
{
	if (desc == NULL)
		return -2;
	if (m_picCb == NULL || desc->GetAttrKind() != 2)
		return 0;

	OwnPtr<AsfMetaLibDesc> ref(desc, false);
	AsfMetaLibPictureBody body(ref);
	uint32_t off = 0, sz = 0;
	int32_t ret = body.ParseBody(m_stream.get(), &off, &sz);
	if (ret != 0)
		return ret;

	return m_picCb(m_picCtx, off, sz, body.GetPicType(), body.GetMime());
}

int32_t WMAMediaFileReader::HandleMetaLibSmfmf(AsfMetaLibDesc *desc)
{
	if (desc == NULL)
		return -2;
	if (m_smfmfCb == NULL || desc->GetAttrKind() != 1)
		return 0;

	OwnPtr<AsfMetaLibDesc> ref(desc, false);
	AsfMetaLibSmfmfBody body(ref);
	uint32_t off = 0, sz = 0;
	int32_t ret = body.ParseBody(m_stream.get(), &off, &sz);
	if (ret != 0)
		return ret;

	return m_smfmfCb(m_smfmfCtx, off, sz);
}

int32_t WMAMediaFileReader::HandleMetaLibObject(AsfObjectHeader *obj)
{
	if (obj == NULL)
		return -2;
	if (sce_paf_memcmp(obj->GetGuid(), GetAsfGuid(6), 16) != 0)
		return 0;

	StreamPosGuard guard;
	int32_t ret = guard.Save(m_stream.get());
	if (ret != 0)
		return ret;

	uint32_t endPos = guard.GetPos() + obj->GetBodySize();
	if (m_stream.get() == NULL)
		return -2;

	uint8_t cntBytes[2];
	ret = m_stream.get()->Read(cntBytes, 2);
	if (ret != 0)
		return ret;
	uint16_t count = (uint16_t)(cntBytes[0] | ((uint16_t)cntBytes[1] << 8));

	AsfMetaLibDesc desc;
	for (;;) {
		uint32_t curPos = 0;
		ret = m_stream.get()->Tell(&curPos);
		if (ret != 0)
			return ret;
		if ((int32_t)curPos >= (int32_t)endPos || count == 0)
			break;

		ret = desc.Read(m_stream.get());
		if (ret != 0)
			return ret;
		ret = HandleMetaLibSmfmf(&desc);
		if (ret != 0)
			return ret;
		ret = HandleMetaLibPicture(&desc);
		if (ret != 0)
			return ret;
		ret = m_stream.get()->Seek((int32_t)desc.GetDataSize(), 1);
		if (ret != 0)
			return ret;
		count--;
	}
	return 0;
}

int32_t WMAMediaFileReader::HandleHeaderExtObject(AsfObjectHeader *obj)
{
	if (obj == NULL)
		return -2;
	if (sce_paf_memcmp(obj->GetGuid(), GetAsfGuid(4), 16) != 0)
		return 0;

	StreamPosGuard guard;
	int32_t ret = guard.Save(m_stream.get());
	if (ret != 0)
		return ret;

	uint32_t endPos = guard.GetPos() + obj->GetBodySize();
	uint8_t extReservedGuid[16], extReservedFlags[2], extDataSizeBytes[4];
	ret = m_stream.get()->Read(extReservedGuid, 16);
	if (ret != 0)
		return ret;
	ret = m_stream.get()->Read(extReservedFlags, 2);
	if (ret != 0)
		return ret;
	ret = m_stream.get()->Read(extDataSizeBytes, 4);
	if (ret != 0)
		return ret;

	AsfObjectHeader child;
	for (;;) {
		uint32_t curPos = 0;
		ret = m_stream.get()->Tell(&curPos);
		if (ret != 0)
			return ret;
		if ((int32_t)curPos >= (int32_t)endPos)
			break;

		ret = child.ReadHeader(m_stream.get());
		if (ret != 0)
			return ret;
		ret = HandleMetaLibObject(&child);
		if (ret != 0)
			return ret;
		ret = m_stream.get()->Seek((int32_t)child.GetBodySize(), 1);
		if (ret != 0)
			return ret;
	}
	return 0;
}

int32_t WMAMediaFileReader::HandleExtTag(AsfExtContentDesc *desc)
{
	if (desc == NULL)
		return -2;
	if (m_tagCb == NULL)
		return 0;

	int32_t tagId;
	switch (desc->GetAttrKind()) {
	case 3:  tagId = 3; break;
	case 4:  tagId = 4; break;
	case 5:  tagId = 2; break;
	case 6:  tagId = 6; break;
	case 7:  tagId = 7; break;
	default: return 0;
	}

	StreamPosGuard guard;
	int32_t ret = guard.Save(m_stream.get());
	if (ret != 0)
		return ret;

	if (tagId == 7) {
		uint16_t vtype = desc->GetValueType();
		if (vtype == 0) {
			uint32_t len = desc->GetValueSize();
			if (len > 1024)
				len = 1024;
			uint8_t *buf = new uint8_t[len];
			if (buf == NULL)
				return -4;
			ret = m_stream.get()->Read(buf, len);
			if (ret != 0) {
				delete[] buf;
				return ret;
			}
			int32_t enc = DetectUtf16Encoding(buf);
			ret = m_tagCb(m_tagCtx, buf, len, tagId, enc);
			delete[] buf;
			return ret;
		}
		if (vtype == 3) {
			if (m_stream.get() == NULL)
				return -2;
			uint8_t numBytes[4];
			ret = m_stream.get()->Read(numBytes, 4);
			if (ret != 0)
				return ret;
			uint32_t num = (uint32_t)numBytes[0] | ((uint32_t)numBytes[1] << 8) |
				       ((uint32_t)numBytes[2] << 16) | ((uint32_t)numBytes[3] << 24);
			char numStr[128];
			SensMeSnprintf(numStr, sizeof(numStr), "%d", num);
			return m_tagCb(m_tagCtx, numStr, (uint32_t)sce_paf_strlen(numStr) + 1, tagId, 0);
		}
		return 0;
	}

	uint32_t len = desc->GetValueSize();
	if (len > 1024)
		len = 1024;
	uint8_t *buf = new uint8_t[len];
	if (buf == NULL)
		return -4;
	ret = m_stream.get()->Read(buf, len);
	if (ret != 0) {
		delete[] buf;
		return ret;
	}
	int32_t enc = DetectUtf16Encoding(buf);
	ret = m_tagCb(m_tagCtx, buf, len, tagId, enc);
	delete[] buf;
	return ret;
}

int32_t WMAMediaFileReader::HandleExtPicture(AsfExtContentDesc *desc)
{
	if (desc == NULL)
		return -2;
	if (m_picCb == NULL || desc->GetAttrKind() != 2)
		return 0;

	OwnPtr<AsfExtContentDesc> ref(desc, false);
	AsfExtPictureBody body(ref);
	uint32_t off = 0, sz = 0;
	int32_t ret = body.ParseBody(m_stream.get(), &off, &sz);
	if (ret != 0)
		return ret;

	return m_picCb(m_picCtx, off, sz, body.GetPicType(), body.GetMime());
}

int32_t WMAMediaFileReader::HandleExtSmfmf(AsfExtContentDesc *desc)
{
	if (desc == NULL)
		return -2;
	if (m_smfmfCb == NULL || desc->GetAttrKind() != 1)
		return 0;

	OwnPtr<AsfExtContentDesc> ref(desc, false);
	AsfExtSmfmfBody body(ref);
	uint32_t off = 0, sz = 0;
	int32_t ret = body.ParseBody(m_stream.get(), &off, &sz);
	if (ret != 0)
		return ret;

	return m_smfmfCb(m_smfmfCtx, off, sz);
}

int32_t WMAMediaFileReader::HandleExtContentDescObject(AsfObjectHeader *obj)
{
	if (obj == NULL)
		return -2;
	if (sce_paf_memcmp(obj->GetGuid(), GetAsfGuid(3), 16) != 0)
		return 0;

	StreamPosGuard guard;
	int32_t ret = guard.Save(m_stream.get());
	if (ret != 0)
		return ret;

	uint32_t endPos = guard.GetPos() + obj->GetBodySize();
	if (m_stream.get() == NULL)
		return -2;

	uint8_t cntBytes[2];
	ret = m_stream.get()->Read(cntBytes, 2);
	if (ret != 0)
		return ret;
	uint16_t count = (uint16_t)(cntBytes[0] | ((uint16_t)cntBytes[1] << 8));

	AsfExtContentDesc desc;
	for (;;) {
		uint32_t curPos = 0;
		ret = m_stream.get()->Tell(&curPos);
		if (ret != 0)
			return ret;
		if ((int32_t)curPos >= (int32_t)endPos || count == 0)
			break;

		ret = desc.Read(m_stream.get());
		if (ret != 0)
			return ret;
		ret = HandleExtSmfmf(&desc);
		if (ret != 0)
			return ret;
		ret = HandleExtPicture(&desc);
		if (ret != 0)
			return ret;
		ret = HandleExtTag(&desc);
		if (ret != 0)
			return ret;
		if (m_ufidCb != NULL && desc.GetAttrKind() == 8) {
			ret = m_ufidCb(m_ufidCtx, desc.GetValueOffset(), desc.GetValueSize());
			if (ret != 0)
				return ret;
		}
		ret = m_stream.get()->Seek((int32_t)desc.GetValueSize(), 1);
		if (ret != 0)
			return ret;
		count--;
	}
	return 0;
}

int32_t WMAMediaFileReader::HandleContentDescObject(AsfObjectHeader *obj)
{
	if (obj == NULL)
		return -2;
	if (m_tagCb == NULL)
		return 0;
	if (sce_paf_memcmp(obj->GetGuid(), GetAsfGuid(2), 16) != 0)
		return 0;

	StreamPosGuard guard;
	int32_t ret = guard.Save(m_stream.get());
	if (ret != 0)
		return ret;

	uint8_t b[2];
	if (m_stream.get() == NULL)
		return -2;
	ret = m_stream.get()->Read(b, 2);
	if (ret != 0)
		return ret;
	uint16_t titleLen = (uint16_t)(b[0] | ((uint16_t)b[1] << 8));

	if (m_stream.get() == NULL)
		return -2;
	ret = m_stream.get()->Read(b, 2);
	if (ret != 0)
		return ret;
	uint16_t authorLen = (uint16_t)(b[0] | ((uint16_t)b[1] << 8));

	if (m_stream.get() == NULL)
		return -2;
	ret = m_stream.get()->Read(b, 2);
	if (ret != 0)
		return ret;

	if (m_stream.get() == NULL)
		return -2;
	ret = m_stream.get()->Read(b, 2);
	if (ret != 0)
		return ret;

	if (m_stream.get() == NULL)
		return -2;
	ret = m_stream.get()->Read(b, 2);
	if (ret != 0)
		return ret;

	if (titleLen != 0) {
		uint16_t readLen = titleLen;
		uint16_t skipLen = 0;
		if (titleLen > 1024) {
			skipLen = (uint16_t)(titleLen - 1024);
			readLen = 1024;
		}
		uint8_t *buf = new uint8_t[readLen];
		if (buf == NULL)
			return -4;
		ret = m_stream.get()->Read(buf, readLen);
		if (ret != 0) {
			delete[] buf;
			return ret;
		}
		ret = m_stream.get()->Seek(skipLen, 1);
		if (ret != 0) {
			delete[] buf;
			return ret;
		}
		int32_t enc = DetectUtf16Encoding(buf);
		ret = m_tagCb(m_tagCtx, buf, readLen, 1, enc);
		delete[] buf;
		if (ret != 0)
			return ret;
	}

	if (authorLen != 0) {
		uint16_t readLen = authorLen;
		uint16_t skipLen = 0;
		if (authorLen > 1024) {
			/* Matches original binary's overflow skip calculation */
			skipLen = (uint16_t)(titleLen - 1024);
			readLen = 1024;
		}
		uint8_t *buf = new uint8_t[readLen];
		if (buf == NULL)
			return -4;
		ret = m_stream.get()->Read(buf, readLen);
		if (ret != 0) {
			delete[] buf;
			return ret;
		}
		ret = m_stream.get()->Seek(skipLen, 1);
		if (ret != 0) {
			delete[] buf;
			return ret;
		}
		int32_t enc = DetectUtf16Encoding(buf);
		ret = m_tagCb(m_tagCtx, buf, readLen, 0, enc);
		delete[] buf;
		if (ret != 0)
			return ret;
	}

	return 0;
}

int32_t WMAMediaFileReader::HandleHeaderObject(AsfObjectHeader *obj)
{
	if (obj == NULL)
		return -2;
	if (sce_paf_memcmp(obj->GetGuid(), GetAsfGuid(1), 16) != 0)
		return 0;

	StreamPosGuard guard;
	int32_t ret = guard.Save(m_stream.get());
	if (ret != 0)
		return ret;

	uint32_t endPos = guard.GetPos() + obj->GetBodySize();
	if (m_stream.get() == NULL)
		return -2;

	uint8_t cntBytes[4];
	ret = m_stream.get()->Read(cntBytes, 4);
	if (ret != 0)
		return ret;
	uint32_t count = (uint32_t)cntBytes[0] | ((uint32_t)cntBytes[1] << 8) |
			 ((uint32_t)cntBytes[2] << 16) | ((uint32_t)cntBytes[3] << 24);

	uint8_t reservedFirstByte = 0, reservedSecondByte = 0;
	ret = m_stream.get()->Read(&reservedFirstByte, 1);
	if (ret != 0)
		return ret;
	ret = m_stream.get()->Read(&reservedSecondByte, 1);
	if (ret != 0)
		return ret;

	AsfObjectHeader child;
	for (;;) {
		uint32_t curPos = 0;
		ret = m_stream.get()->Tell(&curPos);
		if (ret != 0)
			return ret;
		if ((int32_t)curPos >= (int32_t)endPos || count == 0)
			break;

		ret = child.ReadHeader(m_stream.get());
		if (ret != 0)
			return ret;
		ret = HandleContentDescObject(&child);
		if (ret != 0)
			return ret;
		ret = HandleExtContentDescObject(&child);
		if (ret != 0)
			return ret;
		ret = HandleHeaderExtObject(&child);
		if (ret != 0)
			return ret;
		ret = m_stream.get()->Seek((int32_t)child.GetBodySize(), 1);
		if (ret != 0)
			return ret;
		count--;
	}
	return 0;
}

int32_t WMAMediaFileReader::Parse()
{
	if (m_stream.get() == NULL)
		return -1;

	int32_t ret = m_stream.get()->Seek(0, 0);
	if (ret != 0)
		return ret;

	uint32_t totalSize = 0;
	ret = m_stream.get()->GetSize(&totalSize);
	if (ret != 0)
		return ret;

	AsfObjectHeader obj;
	for (;;) {
		uint32_t curPos = 0;
		ret = m_stream.get()->Tell(&curPos);
		if (ret != 0)
			return ret;
		if (curPos >= totalSize)
			break;

		ret = obj.ReadHeader(m_stream.get());
		if (ret != 0)
			return ret;
		ret = HandleHeaderObject(&obj);
		if (ret != 0)
			return ret;
		ret = m_stream.get()->Seek((int32_t)obj.GetBodySize(), 1);
		if (ret != 0)
			return ret;
	}
	return 0;
}

int32_t WMAMediaFileReader::ReadBytes(uint32_t offset, void *buf, uint32_t size)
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
