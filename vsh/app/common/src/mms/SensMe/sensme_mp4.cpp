/*
 * SceSensMe MP4 / M4A / 3GP box parsers and readers.
 */
#include "sensme_internal.h"

namespace sensme {


static const uint8_t kUuidEa3Container[16] = {
	0xBA, 0x91, 0x54, 0x7A, 0xD2, 0x33, 0x47, 0x74,
	0xAC, 0x94, 0x9B, 0x6C, 0x0F, 0x04, 0x59, 0x5C
};
static const uint8_t kUuidProf[16] = {
	0x50, 0x52, 0x4F, 0x46, 0x21, 0xD2, 0x4F, 0xCE,
	0xBB, 0x88, 0x69, 0x5C, 0xFA, 0xC9, 0xC7, 0x40
};
static const uint8_t kUuidEa3Child[16] = {
	0xA0, 0x5B, 0x10, 0xE2, 0x4E, 0xA6, 0x47, 0x19,
	0x9D, 0x69, 0x08, 0x61, 0xE6, 0x10, 0xFF, 0x2D
};

static const uint8_t kUtf16FaecaLe[12] = { 0xFF, 0xFE, 'F', 0, 'A', 0, 'E', 0, 'C', 0, 'A', 0 };
static const uint8_t kUtf16FaecaBe[12] = { 0xFE, 0xFF, 0, 'F', 0, 'A', 0, 'E', 0, 'C', 0, 'A' };
static const uint8_t kUtf16LyricLe[12] = { 0xFF, 0xFE, 'L', 0, 'Y', 0, 'R', 0, 'I', 0, 'C', 0 };
static const uint8_t kUtf16LyricBe[12] = { 0xFE, 0xFF, 0, 'L', 0, 'Y', 0, 'R', 0, 'I', 0, 'C' };
static const uint8_t kUtf16FthblLe[12] = { 0xFF, 0xFE, 'F', 0, 'T', 0, 'H', 0, 'B', 0, 'L', 0 };
static const uint8_t kUtf16FthblBe[12] = { 0xFE, 0xFF, 0, 'F', 0, 'T', 0, 'H', 0, 'B', 0, 'L' };

static inline uint32_t ReadBe32Bytes(const uint8_t *b)
{
	return ((uint32_t)b[0] << 24) | ((uint32_t)b[1] << 16) |
	       ((uint32_t)b[2] << 8)  | (uint32_t)b[3];
}

static inline uint16_t ReadBe16Bytes(const uint8_t *b)
{
	return (uint16_t)(((uint16_t)b[0] << 8) | (uint16_t)b[1]);
}

static inline int32_t ReadStreamBe32(InputStream *stream, uint32_t *outVal)
{
	if (stream == NULL)
		return -2;
	uint8_t b[4];
	int32_t ret = stream->Read(b, 4);
	if (ret != 0)
		return ret;
	*outVal = ReadBe32Bytes(b);
	return 0;
}

static inline int32_t ReadStreamBe16(InputStream *stream, uint16_t *outVal)
{
	if (stream == NULL)
		return -2;
	uint8_t b[2];
	int32_t ret = stream->Read(b, 2);
	if (ret != 0)
		return ret;
	*outVal = ReadBe16Bytes(b);
	return 0;
}

static int32_t SkipNoHeader(InputStream *stream, int32_t bodySize)
{
	(void)stream;
	(void)bodySize;
	return 0;
}

static int32_t SkipFullBox4(InputStream *stream, int32_t bodySize)
{
	if (bodySize < 0)
		return -3;
	uint8_t ver = 0;
	int32_t ret = stream->Read(&ver, 1);
	if (ret != 0)
		return ret;
	if (bodySize - 1 < 0)
		return -3;
	uint8_t flags[3];
	ret = stream->Read(flags, 3);
	if (ret != 0)
		return ret;
	return (bodySize - 4 >= 0) ? 0 : -3;
}

static int32_t SkipFullBox8(InputStream *stream, int32_t bodySize)
{
	if (bodySize < 0)
		return -3;
	uint8_t ver = 0;
	int32_t ret = stream->Read(&ver, 1);
	if (ret != 0)
		return ret;
	if (bodySize - 1 < 0)
		return -3;
	uint8_t flags[3];
	ret = stream->Read(flags, 3);
	if (ret != 0)
		return ret;
	if (bodySize - 4 < 0)
		return -3;
	uint8_t cnt[4];
	ret = stream->Read(cnt, 4);
	if (ret != 0)
		return ret;
	return (bodySize - 8 >= 0) ? 0 : -3;
}

static int32_t SkipStsdHeader(InputStream *stream, int32_t bodySize)
{
	if (bodySize < 0)
		return -3;
	uint8_t rsv[6];
	int32_t ret = stream->Read(rsv, 6);
	if (ret != 0)
		return ret;
	if (bodySize - 6 < 0)
		return -3;
	uint8_t idx[2];
	ret = stream->Read(idx, 2);
	if (ret != 0)
		return ret;
	return (bodySize - 8 >= 0) ? 0 : -3;
}

static int32_t M4aFourCcToTagId(uint32_t fcc)
{
	switch (fcc) {
	case SENSME_FOURCC('g', 'n', 'r', 'e'):
	case SENSME_FOURCC(0xA9, 'g', 'e', 'n'):
		return 2;
	case SENSME_FOURCC('t', 'r', 'k', 'n'):
		return 7;
	case SENSME_FOURCC(0xA9, 'A', 'R', 'T'):
	case SENSME_FOURCC(0xA9, 'a', 'r', 't'):
		return 0;
	case SENSME_FOURCC(0xA9, 'a', 'l', 'b'):
		return 3;
	case SENSME_FOURCC(0xA9, 'd', 'a', 'y'):
		return 6;
	case SENSME_FOURCC(0xA9, 'n', 'a', 'm'):
		return 1;
	case SENSME_FOURCC(0xA9, 'w', 'r', 't'):
		return 4;
	default:
		return -1;
	}
}

static int32_t ThreeGpFourCcToTagId(uint32_t fcc)
{
	switch (fcc) {
	case SENSME_FOURCC('a', 'l', 'b', 'm'): return 3;
	case SENSME_FOURCC('g', 'n', 'r', 'e'): return 2;
	case SENSME_FOURCC('p', 'e', 'r', 'f'): return 0;
	case SENSME_FOURCC('t', 'i', 't', 'l'): return 1;
	case SENSME_FOURCC('y', 'r', 'r', 'c'): return 6;
	default: return -1;
	}
}

static inline int32_t DigitCount(int32_t v)
{
	if (v < 10) return 1;
	if (v < 100) return 2;
	if (v < 1000) return 3;
	return 0;
}


/* ==================== Mp4BoxHeader hierarchy ==================== */

class Mp4BoxHeader {
public:
	Mp4BoxHeader();
	virtual ~Mp4BoxHeader();

	virtual uint32_t GetBoxType();
	uint32_t GetHeaderSize();
	int32_t ReadHeader(InputStream *stream);
	int32_t WriteHeader(OutputStream *stream, uint32_t totalSize);
	int32_t WriteHeaderDefault(OutputStream *stream);

	const uint8_t *GetUuid() const;
	uint32_t GetBodyOffset() const;
	uint32_t GetBodySize();

protected:
	uint32_t m_size;
	uint8_t m_type[4];
	uint8_t m_uuid[16];
	uint32_t m_bodyOffset;
};

class Mp4Id32BoxHeader : public Mp4BoxHeader {
public:
	Mp4Id32BoxHeader();
	virtual ~Mp4Id32BoxHeader();
	virtual uint32_t GetBoxType();
};

class M4aBoxHeader : public Mp4BoxHeader {
public:
	M4aBoxHeader();
	virtual ~M4aBoxHeader();
	virtual uint32_t GetBoxType();
};

class ThreeGpBoxHeader : public Mp4BoxHeader {
public:
	ThreeGpBoxHeader();
	virtual ~ThreeGpBoxHeader();
	virtual uint32_t GetBoxType();
};

Mp4BoxHeader::Mp4BoxHeader()
	: m_size(0), m_bodyOffset(0)
{
	sce_paf_memset(m_type, 0, 4);
	sce_paf_memset(m_uuid, 0, 16);
}

Mp4BoxHeader::~Mp4BoxHeader()
{
}

uint32_t Mp4BoxHeader::GetBoxType()
{
	uint32_t t = ReadBe32Bytes(m_type);
	switch (t) {
	case SENSME_FOURCC('A', 'P', 'R', 'F'):
	case SENSME_FOURCC('V', 'P', 'R', 'F'):
	case SENSME_FOURCC('a', 'l', 'a', 'c'):
	case SENSME_FOURCC('d', 'r', 'm', 's'):
	case SENSME_FOURCC('f', 't', 'y', 'p'):
	case SENSME_FOURCC('h', 'd', 'l', 'r'):
	case SENSME_FOURCC('m', 'd', 'a', 't'):
	case SENSME_FOURCC('m', 'd', 'i', 'a'):
	case SENSME_FOURCC('m', 'e', 't', 'a'):
	case SENSME_FOURCC('m', 'i', 'n', 'f'):
	case SENSME_FOURCC('m', 'o', 'o', 'v'):
	case SENSME_FOURCC('s', 'm', 'h', 'd'):
	case SENSME_FOURCC('s', 't', 'b', 'l'):
	case SENSME_FOURCC('s', 't', 'c', 'o'):
	case SENSME_FOURCC('s', 't', 's', 'd'):
	case SENSME_FOURCC('t', 'r', 'a', 'k'):
	case SENSME_FOURCC('u', 'd', 't', 'a'):
	case SENSME_FOURCC('u', 'u', 'i', 'd'):
	case SENSME_FOURCC('v', 'm', 'h', 'd'):
		return t;
	default:
		return 0;
	}
}

uint32_t Mp4BoxHeader::GetHeaderSize()
{
	return (GetBoxType() == SENSME_FOURCC('u', 'u', 'i', 'd')) ? 24 : 8;
}

int32_t Mp4BoxHeader::ReadHeader(InputStream *stream)
{
	if (stream == NULL)
		return -2;
	uint32_t sz = 0;
	int32_t ret = ReadStreamBe32(stream, &sz);
	if (ret != 0)
		return ret;
	m_size = sz;
	if (m_size == 0) {
		uint32_t pos = 0, total = 0;
		ret = stream->Tell(&pos);
		if (ret != 0)
			return ret;
		pos -= 4;
		ret = stream->GetSize(&total);
		if (ret != 0)
			return ret;
		m_size = total - pos;
	}
	ret = stream->Read(m_type, 4);
	if (ret != 0)
		return ret;
	if (GetBoxType() == SENSME_FOURCC('u', 'u', 'i', 'd')) {
		ret = stream->Read(m_uuid, 16);
		if (ret != 0)
			return ret;
	}
	uint32_t hdrSize = GetHeaderSize();
	if (m_size < hdrSize)
		return -3;
	return stream->Tell(&m_bodyOffset);
}

int32_t Mp4BoxHeader::WriteHeader(OutputStream *stream, uint32_t totalSize)
{
	if (stream == NULL)
		return -2;
	uint8_t sz[4];
	sz[0] = (uint8_t)(totalSize >> 24);
	sz[1] = (uint8_t)(totalSize >> 16);
	sz[2] = (uint8_t)(totalSize >> 8);
	sz[3] = (uint8_t)totalSize;
	int32_t ret = stream->Write(sz, 4);
	if (ret != 0)
		return ret;
	ret = stream->Write(m_type, 4);
	if (ret != 0)
		return ret;
	if (GetBoxType() == SENSME_FOURCC('u', 'u', 'i', 'd')) {
		ret = stream->Write(m_uuid, 16);
		if (ret != 0)
			return ret;
	}
	return 0;
}

int32_t Mp4BoxHeader::WriteHeaderDefault(OutputStream *stream)
{
	return WriteHeader(stream, m_size);
}

const uint8_t *Mp4BoxHeader::GetUuid() const
{
	return m_uuid;
}

uint32_t Mp4BoxHeader::GetBodyOffset() const
{
	return m_bodyOffset;
}

uint32_t Mp4BoxHeader::GetBodySize()
{
	return m_size - GetHeaderSize();
}

Mp4Id32BoxHeader::Mp4Id32BoxHeader()
{
}

Mp4Id32BoxHeader::~Mp4Id32BoxHeader()
{
}

uint32_t Mp4Id32BoxHeader::GetBoxType()
{
	uint32_t t = Mp4BoxHeader::GetBoxType();
	if (t != 0)
		return t;
	t = ReadBe32Bytes(m_type);
	return (t == SENSME_FOURCC('I', 'D', '3', '2')) ? t : 0;
}

M4aBoxHeader::M4aBoxHeader()
{
}

M4aBoxHeader::~M4aBoxHeader()
{
}

uint32_t M4aBoxHeader::GetBoxType()
{
	uint32_t t = Mp4BoxHeader::GetBoxType();
	if (t != 0)
		return t;
	t = ReadBe32Bytes(m_type);
	switch (t) {
	case SENSME_FOURCC('-', '-', '-', '-'):
	case SENSME_FOURCC('c', 'o', 'v', 'r'):
	case SENSME_FOURCC('d', 'a', 't', 'a'):
	case SENSME_FOURCC('g', 'n', 'r', 'e'):
	case SENSME_FOURCC('i', 'l', 's', 't'):
	case SENSME_FOURCC('m', 'e', 'a', 'n'):
	case SENSME_FOURCC('n', 'a', 'm', 'e'):
	case SENSME_FOURCC('t', 'r', 'k', 'n'):
	case SENSME_FOURCC(0xA9, 'A', 'R', 'T'):
	case SENSME_FOURCC(0xA9, 'a', 'l', 'b'):
	case SENSME_FOURCC(0xA9, 'a', 'r', 't'):
	case SENSME_FOURCC(0xA9, 'd', 'a', 'y'):
	case SENSME_FOURCC(0xA9, 'g', 'e', 'n'):
	case SENSME_FOURCC(0xA9, 'n', 'a', 'm'):
	case SENSME_FOURCC(0xA9, 'w', 'r', 't'):
		return t;
	default:
		return 0;
	}
}

ThreeGpBoxHeader::ThreeGpBoxHeader()
{
}

ThreeGpBoxHeader::~ThreeGpBoxHeader()
{
}

uint32_t ThreeGpBoxHeader::GetBoxType()
{
	uint32_t t = Mp4BoxHeader::GetBoxType();
	if (t != 0)
		return t;
	t = ReadBe32Bytes(m_type);
	switch (t) {
	case SENSME_FOURCC('a', 'l', 'b', 'm'):
	case SENSME_FOURCC('g', 'n', 'r', 'e'):
	case SENSME_FOURCC('p', 'e', 'r', 'f'):
	case SENSME_FOURCC('t', 'i', 't', 'l'):
	case SENSME_FOURCC('y', 'r', 'r', 'c'):
		return t;
	default:
		return 0;
	}
}

/* ==================== Box predicates ==================== */

static bool IsMoovBox(Mp4BoxHeader *hdr) { return hdr->GetBoxType() == SENSME_FOURCC('m', 'o', 'o', 'v'); }
static bool IsMetaBox(Mp4BoxHeader *hdr) { return hdr->GetBoxType() == SENSME_FOURCC('m', 'e', 't', 'a'); }
static bool IsUdtaBox(Mp4BoxHeader *hdr) { return hdr->GetBoxType() == SENSME_FOURCC('u', 'd', 't', 'a'); }
static bool IsIlstBox(Mp4BoxHeader *hdr) { return hdr->GetBoxType() == SENSME_FOURCC('i', 'l', 's', 't'); }
static bool IsTrakBox(Mp4BoxHeader *hdr) { return hdr->GetBoxType() == SENSME_FOURCC('t', 'r', 'a', 'k'); }
static bool IsMdiaBox(Mp4BoxHeader *hdr) { return hdr->GetBoxType() == SENSME_FOURCC('m', 'd', 'i', 'a'); }
static bool IsMinfBox(Mp4BoxHeader *hdr) { return hdr->GetBoxType() == SENSME_FOURCC('m', 'i', 'n', 'f'); }
static bool IsStblBox(Mp4BoxHeader *hdr) { return hdr->GetBoxType() == SENSME_FOURCC('s', 't', 'b', 'l'); }
static bool IsStsdBox(Mp4BoxHeader *hdr) { return hdr->GetBoxType() == SENSME_FOURCC('s', 't', 's', 'd'); }
static bool IsCovrBox(Mp4BoxHeader *hdr) { return hdr->GetBoxType() == SENSME_FOURCC('c', 'o', 'v', 'r'); }

static bool IsEa3ContainerUuid(Mp4BoxHeader *hdr)
{
	if (hdr->GetBoxType() != SENSME_FOURCC('u', 'u', 'i', 'd'))
		return false;
	uint8_t expected[16];
	sce_paf_memcpy(expected, kUuidEa3Container, 16);
	return sce_paf_memcmp(hdr->GetUuid(), expected, 16) == 0;
}

static bool IsProfUuid(Mp4BoxHeader *hdr)
{
	if (hdr->GetBoxType() != SENSME_FOURCC('u', 'u', 'i', 'd'))
		return false;
	uint8_t expected[16];
	sce_paf_memcpy(expected, kUuidProf, 16);
	return sce_paf_memcmp(hdr->GetUuid(), expected, 16) == 0;
}

/* ==================== Mp4BoxBody hierarchy ==================== */

class Mp4BoxBody {
public:
	Mp4BoxBody(OwnPtr<Mp4BoxHeader> &hdr);
	virtual ~Mp4BoxBody();

	virtual int32_t ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize);
	virtual int32_t Prepare(InputStream *stream);
	virtual int32_t CopyTo(InputStream *inStream, OutputStream *outStream);
	virtual int32_t UnusedVirtual();
	virtual uint32_t GetTotalSize();

protected:
	OwnPtr<Mp4BoxHeader> m_header;
	uint8_t m_ver;
	uint8_t m_pad;
	uint8_t m_flags[3];
};

class Mp4NameBoxBody : public Mp4BoxBody {
public:
	Mp4NameBoxBody(OwnPtr<Mp4BoxHeader> &hdr);
	virtual ~Mp4NameBoxBody();
	virtual int32_t ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize);
};

class Mp4DataBoxBody : public Mp4BoxBody {
public:
	Mp4DataBoxBody(OwnPtr<Mp4BoxHeader> &hdr);
	virtual ~Mp4DataBoxBody();
	virtual int32_t ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize);
	uint8_t GetDataType() const;

private:
	uint8_t m_typeVer;
	uint8_t m_typeFlags[3];
};

class Mp4FreeformBoxBody : public Mp4BoxBody {
public:
	Mp4FreeformBoxBody(OwnPtr<Mp4BoxHeader> &hdr);
	virtual ~Mp4FreeformBoxBody();
	virtual int32_t ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize);
};

class Mp4GnreBoxBody : public Mp4BoxBody {
public:
	Mp4GnreBoxBody(OwnPtr<Mp4BoxHeader> &hdr);
	virtual ~Mp4GnreBoxBody();
	virtual int32_t ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize);
	uint8_t GetGenreIndex() const;

private:
	uint8_t m_genre;
};

class Mp4IlstTextBoxBody : public Mp4BoxBody {
public:
	Mp4IlstTextBoxBody(OwnPtr<Mp4BoxHeader> &hdr);
	virtual ~Mp4IlstTextBoxBody();
	virtual int32_t ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize);
};

class Mp4TrknBoxBody : public Mp4BoxBody {
public:
	Mp4TrknBoxBody(OwnPtr<Mp4BoxHeader> &hdr);
	virtual ~Mp4TrknBoxBody();
	virtual int32_t ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize);
	uint16_t GetTrackNum() const;
	uint16_t GetTrackTotal() const;

private:
	uint16_t m_trackNum;
	uint16_t m_trackTotal;
};

class ThreeGpTextBoxBody : public Mp4BoxBody {
public:
	ThreeGpTextBoxBody(OwnPtr<Mp4BoxHeader> &hdr);
	virtual ~ThreeGpTextBoxBody();
	virtual int32_t ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize);
};

class ThreeGpYrrcBoxBody : public Mp4BoxBody {
public:
	ThreeGpYrrcBoxBody(OwnPtr<Mp4BoxHeader> &hdr);
	virtual ~ThreeGpYrrcBoxBody();
	virtual int32_t ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize);
	uint16_t GetYear() const;

private:
	uint16_t m_year;
};

Mp4BoxBody::Mp4BoxBody(OwnPtr<Mp4BoxHeader> &hdr)
	: m_header(hdr), m_ver(0), m_pad(0)
{
	sce_paf_memset(m_flags, 0, 3);
}

Mp4BoxBody::~Mp4BoxBody()
{
}

int32_t Mp4BoxBody::ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize)
{
	if (stream == NULL || outOffset == NULL || outSize == NULL)
		return -2;
	if (m_header.get() == NULL)
		return -1;
	*outOffset = m_header.get()->GetBodyOffset();
	*outSize = m_header.get()->GetBodySize();
	return 0;
}

int32_t Mp4BoxBody::Prepare(InputStream *stream)
{
	if (stream == NULL)
		return -2;
	return (m_header.get() != NULL) ? 0 : -1;
}

int32_t Mp4BoxBody::CopyTo(InputStream *inStream, OutputStream *outStream)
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

int32_t Mp4BoxBody::UnusedVirtual()
{
	return 0;
}

uint32_t Mp4BoxBody::GetTotalSize()
{
	return m_header.get()->GetHeaderSize() + m_header.get()->GetBodySize();
}

Mp4NameBoxBody::Mp4NameBoxBody(OwnPtr<Mp4BoxHeader> &hdr)
	: Mp4BoxBody(hdr)
{
}

Mp4NameBoxBody::~Mp4NameBoxBody()
{
}

int32_t Mp4NameBoxBody::ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize)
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
	uint8_t ver = 0, fl[3];
	ret = stream->Read(&ver, 1);
	if (ret != 0)
		return ret;
	if (bodyLen - 1 < 0)
		return -3;
	ret = stream->Read(fl, 3);
	if (ret != 0)
		return ret;
	if (bodyLen - 4 < 0)
		return -3;
	*outOffset = baseOff + 4;
	*outSize = (uint32_t)(bodyLen - 4);
	return 0;
}

Mp4DataBoxBody::Mp4DataBoxBody(OwnPtr<Mp4BoxHeader> &hdr)
	: Mp4BoxBody(hdr), m_typeVer(0)
{
	sce_paf_memset(m_typeFlags, 0, 3);
}

Mp4DataBoxBody::~Mp4DataBoxBody()
{
}

int32_t Mp4DataBoxBody::ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize)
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
	ret = stream->Read(&m_typeVer, 1);
	if (ret != 0)
		return ret;
	if (bodyLen - 1 < 0)
		return -3;
	ret = stream->Read(m_typeFlags, 3);
	if (ret != 0)
		return ret;
	if (bodyLen - 4 < 0)
		return -3;
	uint8_t locale[4];
	ret = stream->Read(locale, 4);
	if (ret != 0)
		return ret;
	if (bodyLen - 8 < 0)
		return -3;
	*outOffset = baseOff + 8;
	*outSize = (uint32_t)(bodyLen - 8);
	return 0;
}

uint8_t Mp4DataBoxBody::GetDataType() const
{
	return m_typeFlags[2];
}

Mp4FreeformBoxBody::Mp4FreeformBoxBody(OwnPtr<Mp4BoxHeader> &hdr)
	: Mp4BoxBody(hdr)
{
}

Mp4FreeformBoxBody::~Mp4FreeformBoxBody()
{
}

int32_t Mp4FreeformBoxBody::ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize)
{
	if (stream == NULL || outOffset == NULL || outSize == NULL)
		return -2;
	if (m_header.get() == NULL)
		return -1;

	StreamPosGuard guard;
	int32_t ret = guard.Save(stream);
	if (ret != 0)
		return ret;

	uint32_t curPos = m_header.get()->GetBodyOffset();
	ret = stream->Seek((int32_t)curPos, 0);
	if (ret != 0)
		return ret;

	uint32_t endPos = curPos + m_header.get()->GetBodySize();
	uint32_t dataOff = 0, dataSize = 0;
	bool matchedName = false;
	M4aBoxHeader child;

	for (;;) {
		ret = stream->Tell(&curPos);
		if (ret != 0)
			return ret;
		if ((int32_t)curPos >= (int32_t)endPos)
			break;
		ret = child.ReadHeader(stream);
		if (ret != 0)
			return ret;

		uint32_t fcc = child.GetBoxType();
		if (fcc == SENSME_FOURCC('n', 'a', 'm', 'e')) {
			OwnPtr<Mp4BoxHeader> ref(&child, false);
			Mp4NameBoxBody nameBox(ref);
			uint32_t nameOff = 0, nameLen = 0;
			ret = nameBox.ParseBody(stream, &nameOff, &nameLen);
			if (ret != 0)
				return ret;
			uint8_t *buf = new uint8_t[nameLen];
			if (buf == NULL)
				return -4;
			StreamPosGuard nameGuard;
			ret = nameGuard.Save(stream);
			if (ret != 0) {
				delete[] buf;
				return ret;
			}
			ret = stream->Seek((int32_t)nameOff, 0);
			if (ret != 0) {
				delete[] buf;
				return ret;
			}
			ret = stream->Read(buf, nameLen);
			if (ret != 0) {
				delete[] buf;
				return ret;
			}
			bool match = (sce_paf_memcmp(buf, "UFIDhttp://www.cddb.com/id3/taginfo1.html", nameLen - 4) == 0 ||
				      sce_paf_memcmp(buf, "gnid", nameLen - 4) == 0);
			delete[] buf;
			if (!match)
				return 1;
			matchedName = true;
		} else if (fcc == SENSME_FOURCC('d', 'a', 't', 'a')) {
			OwnPtr<Mp4BoxHeader> ref(&child, false);
			Mp4DataBoxBody dataBox(ref);
			ret = dataBox.ParseBody(stream, &dataOff, &dataSize);
			if (ret != 0)
				return ret;
		}

		ret = stream->Seek((int32_t)child.GetBodySize(), 1);
		if (ret != 0)
			return ret;
	}

	if (!matchedName)
		return 1;
	*outOffset = dataOff;
	*outSize = dataSize;
	return 0;
}

Mp4GnreBoxBody::Mp4GnreBoxBody(OwnPtr<Mp4BoxHeader> &hdr)
	: Mp4BoxBody(hdr), m_genre(0)
{
}

Mp4GnreBoxBody::~Mp4GnreBoxBody()
{
}

int32_t Mp4GnreBoxBody::ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize)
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
	uint8_t prefix[17];
	ret = stream->Read(prefix, 17);
	if (ret != 0)
		return ret;
	if (bodyLen - 17 < 0)
		return -3;
	*outOffset = baseOff + 17;
	*outSize = (uint32_t)(bodyLen - 17);
	ret = stream->Read(&m_genre, 1);
	if (ret != 0)
		return ret;
	return (bodyLen - 18 >= 0) ? 0 : -3;
}

uint8_t Mp4GnreBoxBody::GetGenreIndex() const
{
	return (uint8_t)(m_genre - 1);
}

Mp4IlstTextBoxBody::Mp4IlstTextBoxBody(OwnPtr<Mp4BoxHeader> &hdr)
	: Mp4BoxBody(hdr)
{
}

Mp4IlstTextBoxBody::~Mp4IlstTextBoxBody()
{
}

int32_t Mp4IlstTextBoxBody::ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize)
{
	if (stream == NULL || outOffset == NULL || outSize == NULL)
		return -2;
	if (m_header.get() == NULL)
		return -1;
	StreamPosGuard guard;
	int32_t ret = guard.Save(stream);
	if (ret != 0)
		return ret;
	ret = stream->Seek((int32_t)m_header.get()->GetBodyOffset(), 0);
	if (ret != 0)
		return ret;
	M4aBoxHeader child;
	ret = child.ReadHeader(stream);
	if (ret != 0)
		return ret;
	OwnPtr<Mp4BoxHeader> ref(&child, false);
	Mp4DataBoxBody dataBox(ref);
	return dataBox.ParseBody(stream, outOffset, outSize);
}

Mp4TrknBoxBody::Mp4TrknBoxBody(OwnPtr<Mp4BoxHeader> &hdr)
	: Mp4BoxBody(hdr), m_trackNum(0), m_trackTotal(0)
{
}

Mp4TrknBoxBody::~Mp4TrknBoxBody()
{
}

int32_t Mp4TrknBoxBody::ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize)
{
	if (stream == NULL || outOffset == NULL || outSize == NULL)
		return -2;
	if (m_header.get() == NULL)
		return -1;
	StreamPosGuard guard;
	int32_t ret = guard.Save(stream);
	if (ret != 0)
		return ret;
	ret = stream->Seek((int32_t)m_header.get()->GetBodyOffset(), 0);
	if (ret != 0)
		return ret;
	M4aBoxHeader child;
	ret = child.ReadHeader(stream);
	if (ret != 0)
		return ret;
	OwnPtr<Mp4BoxHeader> ref(&child, false);
	Mp4DataBoxBody dataBox(ref);
	ret = dataBox.ParseBody(stream, outOffset, outSize);
	if (ret != 0)
		return ret;
	ret = stream->Seek((int32_t)*outOffset, 0);
	if (ret != 0)
		return ret;
	int32_t dataLen = (int32_t)*outSize;
	ret = stream->Seek(2, 1);
	if (ret != 0)
		return ret;
	if (dataLen - 2 < 0)
		return -3;
	ret = ReadStreamBe16(stream, &m_trackNum);
	if (ret != 0)
		return ret;
	if (dataLen - 4 < 0)
		return -3;
	ret = ReadStreamBe16(stream, &m_trackTotal);
	if (ret != 0)
		return ret;
	return (dataLen - 6 >= 0) ? 0 : -3;
}

uint16_t Mp4TrknBoxBody::GetTrackNum() const
{
	return m_trackNum;
}

uint16_t Mp4TrknBoxBody::GetTrackTotal() const
{
	return m_trackTotal;
}

ThreeGpTextBoxBody::ThreeGpTextBoxBody(OwnPtr<Mp4BoxHeader> &hdr)
	: Mp4BoxBody(hdr)
{
}

ThreeGpTextBoxBody::~ThreeGpTextBoxBody()
{
}

int32_t ThreeGpTextBoxBody::ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize)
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
	uint8_t ver = 0, fl[3], lang[2];
	ret = stream->Read(&ver, 1);
	if (ret != 0)
		return ret;
	if (bodyLen - 1 < 0)
		return -3;
	ret = stream->Read(fl, 3);
	if (ret != 0)
		return ret;
	if (bodyLen - 4 < 0)
		return -3;
	ret = stream->Read(lang, 2);
	if (ret != 0)
		return ret;
	if (bodyLen - 6 < 0)
		return -3;
	*outOffset = baseOff + 6;
	*outSize = (uint32_t)(bodyLen - 6);
	return 0;
}

ThreeGpYrrcBoxBody::ThreeGpYrrcBoxBody(OwnPtr<Mp4BoxHeader> &hdr)
	: Mp4BoxBody(hdr), m_year(0)
{
}

ThreeGpYrrcBoxBody::~ThreeGpYrrcBoxBody()
{
}

int32_t ThreeGpYrrcBoxBody::ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize)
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
	uint8_t ver = 0, fl[3];
	ret = stream->Read(&ver, 1);
	if (ret != 0)
		return ret;
	if (bodyLen - 1 < 0)
		return -3;
	ret = stream->Read(fl, 3);
	if (ret != 0)
		return ret;
	if (bodyLen - 4 < 0)
		return -3;
	*outOffset = baseOff + 4;
	*outSize = (uint32_t)(bodyLen - 4);
	ret = ReadStreamBe16(stream, &m_year);
	if (ret != 0)
		return ret;
	return (bodyLen - 6 >= 0) ? 0 : -3;
}

uint16_t ThreeGpYrrcBoxBody::GetYear() const
{
	return m_year;
}

/* ==================== EA3-in-UUID classes (3GP) ==================== */

class Ea3Id3v23FrameHeader : public Id3v23FrameHeader {
public:
	Ea3Id3v23FrameHeader();
	virtual ~Ea3Id3v23FrameHeader();
	int32_t ReadEa3Header(InputStream *stream, uint32_t bodySize);
	virtual int32_t WriteHeader(OutputStream *stream, uint32_t size);
	virtual uint32_t GetHeaderSize();
};

class Ea3ApicFrame : public Id3ApicFrame {
public:
	Ea3ApicFrame(OwnPtr<Id3FrameHeader> &header, uint8_t picType, int32_t mime);
	virtual ~Ea3ApicFrame();
	virtual uint32_t GetTotalSize();
	virtual int32_t ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize);
	virtual int32_t Prepare(InputStream *stream);
	virtual int32_t CopyTo(InputStream *inStream, OutputStream *outStream);

private:
	uint32_t m_cachedOffset;
	uint32_t m_cachedSize;
	int32_t m_picIndex;
};

class Ea3UfidFrame : public Id3UfidFrame {
public:
	Ea3UfidFrame(OwnPtr<Id3FrameHeader> &header);
	virtual ~Ea3UfidFrame();
	virtual int32_t Prepare(InputStream *stream);

private:
	bool m_valid;
};

Ea3Id3v23FrameHeader::Ea3Id3v23FrameHeader()
{
}

Ea3Id3v23FrameHeader::~Ea3Id3v23FrameHeader()
{
}

int32_t Ea3Id3v23FrameHeader::ReadEa3Header(InputStream *stream, uint32_t bodySize)
{
	if (stream == NULL)
		return -2;
	int32_t ret = stream->Read(m_id, 4);
	if (ret != 0)
		return ret;
	m_bodySize = bodySize;
	ret = ReadStreamBe16(stream, &m_flags);
	if (ret != 0)
		return ret;
	return stream->Tell(&m_bodyOffset);
}

int32_t Ea3Id3v23FrameHeader::WriteHeader(OutputStream *stream, uint32_t size)
{
	(void)size;
	if (stream == NULL)
		return -2;
	int32_t ret = stream->Write(m_id, 4);
	if (ret != 0)
		return ret;
	uint8_t fl[2];
	fl[0] = (uint8_t)(m_flags >> 8);
	fl[1] = (uint8_t)m_flags;
	return stream->Write(fl, 2);
}

uint32_t Ea3Id3v23FrameHeader::GetHeaderSize()
{
	return 6;
}

Ea3ApicFrame::Ea3ApicFrame(OwnPtr<Id3FrameHeader> &header, uint8_t picType, int32_t mime)
	: Id3ApicFrame(header, picType, mime), m_cachedOffset(0), m_cachedSize(0), m_picIndex(1)
{
}

Ea3ApicFrame::~Ea3ApicFrame()
{
}

uint32_t Ea3ApicFrame::GetTotalSize()
{
	const char *mimeStr = (m_mime == 1) ? "image/png" : "image/jpeg";
	size_t mimeLen = sce_paf_strlen(mimeStr);
	int32_t digits = DigitCount(m_picIndex);
	return m_header.get()->GetHeaderSize() + (uint32_t)mimeLen + (uint32_t)(2 * digits) + m_cachedSize + 17;
}

int32_t Ea3ApicFrame::ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize)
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

	if (sce_paf_strcmp("image/jpeg", mimeBuf) == 0)
		m_mime = 0;
	else if (sce_paf_strcmp("image/png", mimeBuf) == 0)
		m_mime = 1;

	ret = stream->Read(&m_picType, 1);
	if (ret != 0)
		return ret;
	remain--;
	if (remain < 0)
		return -3;

	int32_t picIdx = 0;
	if (enc == 0) {
		char tag[8];
		ret = stream->Read(tag, 5);
		if (ret != 0)
			return ret;
		remain -= 5;
		if (remain < 0)
			return -3;
		if (sce_paf_memcmp(tag, "FAECA", 5) == 0)
			m_picType = 3;
		else if (sce_paf_memcmp(tag, "LYRIC", 5) == 0)
			m_picType = 0x80;
		else if (sce_paf_memcmp(tag, "FTHBL", 5) == 0)
			m_picType = 0x81;
		else
			return -3;

		for (;;) {
			uint8_t ch = 0;
			ret = stream->Read(&ch, 1);
			if (ret != 0)
				return ret;
			remain--;
			if (remain < 0)
				return -3;
			if (ch == 0)
				break;
			picIdx = picIdx * 10 + (int32_t)ch - '0';
		}
	} else {
		uint8_t tag[12];
		ret = stream->Read(tag, 12);
		if (ret != 0)
			return ret;
		remain -= 12;
		if (remain < 0)
			return -3;
		bool bigEndian = false;
		if (sce_paf_memcmp(tag, kUtf16FaecaLe, 12) == 0) {
			m_picType = 3;
			bigEndian = false;
		} else if (sce_paf_memcmp(tag, kUtf16FaecaBe, 12) == 0) {
			m_picType = 3;
			bigEndian = true;
		} else if (sce_paf_memcmp(tag, kUtf16LyricLe, 12) == 0) {
			m_picType = 0x80;
			bigEndian = false;
		} else if (sce_paf_memcmp(tag, kUtf16LyricBe, 12) == 0) {
			m_picType = 0x80;
			bigEndian = true;
		} else if (sce_paf_memcmp(tag, kUtf16FthblLe, 12) == 0) {
			m_picType = 0x81;
			bigEndian = false;
		} else if (sce_paf_memcmp(tag, kUtf16FthblBe, 12) == 0) {
			m_picType = 0x81;
			bigEndian = false;
		} else {
			return -3;
		}

		for (;;) {
			uint8_t ch[2];
			ret = stream->Read(ch, 2);
			if (ret != 0)
				return ret;
			remain -= 2;
			if (remain < 0)
				return -3;
			if (ch[0] == 0 && ch[1] == 0)
				break;
			uint8_t digit = bigEndian ? ch[1] : ch[0];
			picIdx = picIdx * 10 + (int32_t)digit - '0';
		}
	}

	m_picIndex = picIdx;
	*outOffset = baseOff + (uint32_t)(totalLen - remain);
	*outSize = (uint32_t)remain;
	return 0;
}

int32_t Ea3ApicFrame::Prepare(InputStream *stream)
{
	if (stream == NULL)
		return -2;
	int32_t ret = ParseBody(stream, &m_cachedOffset, &m_cachedSize);
	return (ret >= 0) ? 0 : ret;
}

int32_t Ea3ApicFrame::CopyTo(InputStream *inStream, OutputStream *outStream)
{
	if (inStream == NULL || outStream == NULL)
		return -2;
	if (m_header.get() == NULL)
		return -1;

	const char *mimeStr = (m_mime == 1) ? "image/png" : "image/jpeg";
	size_t mimeLen = sce_paf_strlen(mimeStr);
	int32_t digits = DigitCount(m_picIndex);
	uint32_t bodySize = (uint32_t)mimeLen + (uint32_t)(2 * digits) + m_cachedSize + 17;

	int32_t ret = m_header.get()->WriteHeader(outStream, bodySize);
	if (ret != 0)
		return ret;

	uint8_t enc = 1;
	ret = outStream->Write(&enc, 1);
	if (ret != 0)
		return ret;
	ret = outStream->Write(mimeStr, (uint32_t)mimeLen + 1);
	if (ret != 0)
		return ret;

	uint8_t wirePicType;
	if (m_picType == 3)
		wirePicType = 3;
	else if (m_picType == 0x80 || m_picType == 0x81)
		wirePicType = 0;
	else
		return -1;

	ret = outStream->Write(&wirePicType, 1);
	if (ret != 0)
		return ret;

	uint8_t descBuf[128];
	if (m_picType == 3)
		sce_paf_memcpy(descBuf, kUtf16FaecaBe, 12);
	else if (m_picType == 0x80)
		sce_paf_memcpy(descBuf, kUtf16LyricBe, 12);
	else if (m_picType == 0x81)
		sce_paf_memcpy(descBuf, kUtf16FthblBe, 12);
	else
		return -1;

	int32_t idxVal = m_picIndex;
	int32_t pos = 12;
	while (idxVal > 0) {
		descBuf[pos] = 0;
		descBuf[pos + 1] = (uint8_t)(idxVal % 10 + '0');
		idxVal /= 10;
		pos += 2;
	}
	descBuf[pos] = 0;
	descBuf[pos + 1] = 0;
	ret = outStream->Write(descBuf, (uint32_t)(pos + 2));
	if (ret != 0)
		return ret;

	StreamPosGuard guard;
	ret = guard.Save(inStream);
	if (ret != 0)
		return ret;
	ret = inStream->Seek((int32_t)m_cachedOffset, 0);
	if (ret != 0)
		return ret;
	return CopyStream(outStream, inStream, m_cachedSize);
}

Ea3UfidFrame::Ea3UfidFrame(OwnPtr<Id3FrameHeader> &header)
	: Id3UfidFrame(header), m_valid(false)
{
}

Ea3UfidFrame::~Ea3UfidFrame()
{
}

int32_t Ea3UfidFrame::Prepare(InputStream *stream)
{
	if (stream == NULL)
		return -2;
	uint32_t off = 0, sz = 0;
	m_valid = false;
	int32_t ret = ParseBody(stream, &off, &sz);
	if (ret >= 0) {
		m_valid = (ret == 0);
		ret = 0;
	}
	return ret;
}

/* ==================== Concrete MP4 format readers ==================== */

class M4AMediaFileReader : public MP4MediaFileReader {
public:
	M4AMediaFileReader();
	virtual ~M4AMediaFileReader();
	virtual int32_t Parse();

private:
	int32_t ParseUdta(Mp4BoxHeader *hdr);
	int32_t ParseMeta(Mp4BoxHeader *hdr);
	int32_t ParseIlst(Mp4BoxHeader *hdr);
	int32_t ParseIlstChild(Mp4BoxHeader *hdr);
	int32_t HandleCovr(Mp4BoxHeader *hdr);
	int32_t HandleCovrData(Mp4BoxHeader *hdr);
	int32_t HandleIlstTag(Mp4BoxHeader *hdr);
	int32_t HandleFreeform(Mp4BoxHeader *hdr);
};

class MP4FormatMediaFileReader : public MP4MediaFileReader {
public:
	MP4FormatMediaFileReader();
	virtual ~MP4FormatMediaFileReader();
	virtual int32_t Parse();

private:
	int32_t ParseMeta(Mp4BoxHeader *hdr);
	int32_t HandleId32(Mp4BoxHeader *hdr);
};

class ThreeGPMediaFileReader : public MP4MediaFileReader {
public:
	ThreeGPMediaFileReader();
	virtual ~ThreeGPMediaFileReader();
	virtual int32_t Parse();

private:
	int32_t ParseUdta(Mp4BoxHeader *hdr);
	int32_t ParseUdtaChild(Mp4BoxHeader *hdr);
	int32_t HandleThreeGpTag(Mp4BoxHeader *hdr);
	int32_t HandleEa3ChildUuid(Mp4BoxHeader *hdr);
	int32_t HandleEa3Geob(Id3FrameHeader *hdr);
	int32_t HandleEa3Apic(Id3FrameHeader *hdr);
	int32_t HandleEa3Ufid(Id3FrameHeader *hdr);
};

M4AMediaFileReader::M4AMediaFileReader()
{
}

M4AMediaFileReader::~M4AMediaFileReader()
{
	Close();
}

MP4FormatMediaFileReader::MP4FormatMediaFileReader()
{
}

MP4FormatMediaFileReader::~MP4FormatMediaFileReader()
{
	Close();
}

ThreeGPMediaFileReader::ThreeGPMediaFileReader()
{
}

ThreeGPMediaFileReader::~ThreeGPMediaFileReader()
{
	Close();
}

/* ==================== MP4MediaFileReader base ==================== */

MP4MediaFileReaderBase::MP4MediaFileReaderBase()
	: m_drmsCb(NULL), m_drmsCtx(NULL),
	  m_alacCb(NULL), m_alacCtx(NULL),
	  m_vmhdCb(NULL), m_vmhdCtx(NULL),
	  m_smhdCb(NULL), m_smhdCtx(NULL),
	  m_videoEntryCb(NULL), m_videoEntryCtx(NULL),
	  m_audioEntryCb(NULL), m_audioEntryCtx(NULL),
	  m_vprfCb(NULL), m_vprfCtx(NULL),
	  m_aprfCb(NULL), m_aprfCtx(NULL),
	  m_ftypCb(NULL), m_ftypCtx(NULL)
{
}

MP4MediaFileReaderBase::~MP4MediaFileReaderBase()
{
}

MP4MediaFileReader::MP4MediaFileReader()
	: m_stream(), m_handlerType(0)
{
}

MP4MediaFileReader::~MP4MediaFileReader()
{
	Close();
}

int32_t MP4MediaFileReader::Close()
{
	m_stream.reset();
	return 0;
}

int32_t MP4MediaFileReader::Open(OwnPtr<InputStream> &src)
{
	Close();
	BufferedInputStream *bs = new BufferedInputStream(src);
	if (bs == NULL)
		return -4;

	uint32_t totalSize = 0;
	int32_t ret = bs->GetSize(&totalSize);
	if (ret != 0) {
		delete bs;
		return ret;
	}

	Mp4BoxHeader hdr;
	for (;;) {
		uint32_t curPos = 0;
		ret = bs->Tell(&curPos);
		if (ret != 0) {
			delete bs;
			return ret;
		}
		if (curPos >= totalSize) {
			delete bs;
			return -3;
		}
		ret = hdr.ReadHeader(bs);
		if (ret != 0) {
			delete bs;
			return ret;
		}
		if (hdr.GetBoxType() == SENSME_FOURCC('m', 'd', 'a', 't'))
			break;
		ret = bs->Seek((int32_t)hdr.GetBodySize(), 1);
		if (ret != 0) {
			delete bs;
			return ret;
		}
	}

	m_stream.reset(bs, true);
	return 0;
}

int32_t MP4MediaFileReader::Create(InputStream *stream, MediaFileReader **outReader, int32_t format, bool takeOwnership)
{
	if (stream == NULL)
		return -2;
	OwnPtr<InputStream> guard(stream, takeOwnership);
	if (outReader == NULL)
		return -2;

	int32_t ret = stream->Seek(0, 0);
	if (ret != 0)
		return ret;

	MP4MediaFileReader *reader = NULL;
	if (format == 0)
		reader = new MP4FormatMediaFileReader();
	else if (format == 1)
		reader = new M4AMediaFileReader();
	else if (format == 2)
		reader = new ThreeGPMediaFileReader();
	else
		return -2;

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

int32_t MP4MediaFileReader::ReadBytes(uint32_t offset, void *buf, uint32_t size)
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

int32_t MP4MediaFileReader::ParseFtyp(Mp4BoxHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	if (m_ftypCb == NULL || hdr->GetBoxType() != SENSME_FOURCC('f', 't', 'y', 'p'))
		return 0;

	StreamPosGuard guard;
	int32_t ret = guard.Save(m_stream.get());
	if (ret != 0)
		return ret;

	int32_t bodyLen = (int32_t)hdr->GetBodySize();
	uint32_t majorBrand = 0;
	ret = ReadStreamBe32(m_stream.get(), &majorBrand);
	if (ret != 0)
		return ret;
	if (bodyLen - 4 < 0)
		return -3;

	uint8_t minorVer[4];
	ret = m_stream.get()->Read(minorVer, 4);
	if (ret != 0)
		return ret;

	int32_t remain = bodyLen - 8;
	if (remain < 0)
		return -3;

	int32_t count = remain / 4;
	uint32_t *brands = new uint32_t[count];
	if (brands == NULL)
		return -4;

	for (int32_t i = 0; i < count; i++) {
		ret = ReadStreamBe32(m_stream.get(), &brands[i]);
		if (ret != 0) {
			delete[] brands;
			return ret;
		}
	}

	ret = m_ftypCb(m_ftypCtx, majorBrand, brands, count);
	delete[] brands;
	return ret;
}

int32_t MP4MediaFileReader::ParseAudioSampleEntry(Mp4BoxHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	if (m_audioEntryCb == NULL)
		return 0;

	StreamPosGuard guard;
	int32_t ret = guard.Save(m_stream.get());
	if (ret != 0)
		return ret;

	int32_t bodyLen = (int32_t)hdr->GetBodySize();
	uint8_t sampleReserved[6], dataRefIndex[2], audioReserved[8], preDefined[2], tailReserved[2];
	ret = m_stream.get()->Read(sampleReserved, 6);
	if (ret != 0)
		return ret;
	if (bodyLen - 6 < 0)
		return -3;
	ret = m_stream.get()->Read(dataRefIndex, 2);
	if (ret != 0)
		return ret;
	if (bodyLen - 8 < 0)
		return -3;
	ret = m_stream.get()->Read(audioReserved, 8);
	if (ret != 0)
		return ret;
	if (bodyLen - 16 < 0)
		return -3;

	struct {
		uint16_t channels;
		uint16_t sampleSize;
		uint32_t sampleRate;
	} info;

	ret = ReadStreamBe16(m_stream.get(), &info.channels);
	if (ret != 0)
		return ret;
	if (bodyLen - 18 < 0)
		return -3;
	ret = ReadStreamBe16(m_stream.get(), &info.sampleSize);
	if (ret != 0)
		return ret;
	if (bodyLen - 20 < 0)
		return -3;
	ret = m_stream.get()->Read(preDefined, 2);
	if (ret != 0)
		return ret;
	if (bodyLen - 22 < 0)
		return -3;
	ret = m_stream.get()->Read(tailReserved, 2);
	if (ret != 0)
		return ret;
	if (bodyLen - 24 < 0)
		return -3;
	ret = ReadStreamBe32(m_stream.get(), &info.sampleRate);
	if (ret != 0)
		return ret;
	if (bodyLen - 28 < 0)
		return -3;

	return m_audioEntryCb(m_audioEntryCtx, &info);
}

int32_t MP4MediaFileReader::ParseVideoSampleEntry(Mp4BoxHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	if (m_videoEntryCb == NULL)
		return 0;

	StreamPosGuard guard;
	int32_t ret = guard.Save(m_stream.get());
	if (ret != 0)
		return ret;

	int32_t bodyLen = (int32_t)hdr->GetBodySize();
	uint8_t sampleReserved[6], dataRefIndex[2], preDefinedFlag[2], visualReserved[2], preDefinedData[12], sizeReserved[4];
	ret = m_stream.get()->Read(sampleReserved, 6);
	if (ret != 0)
		return ret;
	if (bodyLen - 6 < 0)
		return -3;
	ret = m_stream.get()->Read(dataRefIndex, 2);
	if (ret != 0)
		return ret;
	if (bodyLen - 8 < 0)
		return -3;
	ret = m_stream.get()->Read(preDefinedFlag, 2);
	if (ret != 0)
		return ret;
	if (bodyLen - 10 < 0)
		return -3;
	ret = m_stream.get()->Read(visualReserved, 2);
	if (ret != 0)
		return ret;
	if (bodyLen - 12 < 0)
		return -3;
	ret = m_stream.get()->Read(preDefinedData, 12);
	if (ret != 0)
		return ret;
	if (bodyLen - 24 < 0)
		return -3;

	struct {
		uint16_t width;
		uint16_t height;
		uint32_t hres;
		uint32_t vres;
		uint16_t frameCount;
		uint8_t compressor[32];
		uint16_t depth;
	} info;

	ret = ReadStreamBe16(m_stream.get(), &info.width);
	if (ret != 0)
		return ret;
	if (bodyLen - 26 < 0)
		return -3;
	ret = ReadStreamBe16(m_stream.get(), &info.height);
	if (ret != 0)
		return ret;
	if (bodyLen - 28 < 0)
		return -3;
	ret = ReadStreamBe32(m_stream.get(), &info.hres);
	if (ret != 0)
		return ret;
	if (bodyLen - 32 < 0)
		return -3;
	ret = ReadStreamBe32(m_stream.get(), &info.vres);
	if (ret != 0)
		return ret;
	if (bodyLen - 36 < 0)
		return -3;
	ret = m_stream.get()->Read(sizeReserved, 4);
	if (ret != 0)
		return ret;
	if (bodyLen - 40 < 0)
		return -3;
	ret = ReadStreamBe16(m_stream.get(), &info.frameCount);
	if (ret != 0)
		return ret;
	if (bodyLen - 42 < 0)
		return -3;
	ret = m_stream.get()->Read(info.compressor, 32);
	if (ret != 0)
		return ret;
	if (bodyLen - 74 < 0)
		return -3;
	ret = ReadStreamBe16(m_stream.get(), &info.depth);
	if (ret != 0)
		return ret;
	if (bodyLen - 76 < 0)
		return -3;

	return m_videoEntryCb(m_videoEntryCtx, &info);
}

int32_t MP4MediaFileReader::ParseSampleEntry(Mp4BoxHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	if (m_drmsCb != NULL && hdr->GetBoxType() == SENSME_FOURCC('d', 'r', 'm', 's')) {
		int32_t ret = m_drmsCb(m_drmsCtx);
		if (ret != 0)
			return ret;
	}
	if (m_alacCb != NULL && hdr->GetBoxType() == SENSME_FOURCC('a', 'l', 'a', 'c')) {
		int32_t ret = m_alacCb(m_alacCtx);
		if (ret != 0)
			return ret;
	}
	if (m_handlerType == 1)
		return ParseVideoSampleEntry(hdr);
	if (m_handlerType == 2)
		return ParseAudioSampleEntry(hdr);
	return 0;
}

int32_t MP4MediaFileReader::ParseStsd(Mp4BoxHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	if (!IsStsdBox(hdr))
		return 0;

	StreamPosGuard guard;
	int32_t ret = guard.Save(m_stream.get());
	if (ret != 0)
		return ret;
	int32_t bodyLen = (int32_t)hdr->GetBodySize();
	uint32_t endPos = guard.GetPos() + (uint32_t)bodyLen;
	ret = SkipStsdHeader(m_stream.get(), bodyLen);
	if (ret != 0)
		return ret;

	Mp4BoxHeader child;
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
		ret = ParseSampleEntry(&child);
		if (ret != 0)
			return ret;
		ret = m_stream.get()->Seek((int32_t)child.GetBodySize(), 1);
		if (ret != 0)
			return ret;
	}
	return 0;
}

int32_t MP4MediaFileReader::ParseMinfChild(Mp4BoxHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	if (hdr->GetBoxType() == SENSME_FOURCC('v', 'm', 'h', 'd')) {
		m_handlerType = 1;
		if (m_vmhdCb != NULL) {
			int32_t ret = m_vmhdCb(m_vmhdCtx);
			if (ret != 0)
				return ret;
		}
	}
	if (hdr->GetBoxType() == SENSME_FOURCC('s', 'm', 'h', 'd')) {
		m_handlerType = 2;
		if (m_smhdCb != NULL) {
			int32_t ret = m_smhdCb(m_smhdCtx);
			if (ret != 0)
				return ret;
		}
	}
	if (!IsStblBox(hdr))
		return 0;

	StreamPosGuard guard;
	int32_t ret = guard.Save(m_stream.get());
	if (ret != 0)
		return ret;
	uint32_t endPos = guard.GetPos() + hdr->GetBodySize();
	ret = SkipNoHeader(m_stream.get(), (int32_t)hdr->GetBodySize());
	if (ret != 0)
		return ret;

	Mp4BoxHeader child;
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
		ret = ParseStsd(&child);
		if (ret != 0)
			return ret;
		ret = m_stream.get()->Seek((int32_t)child.GetBodySize(), 1);
		if (ret != 0)
			return ret;
	}
	return 0;
}

int32_t MP4MediaFileReader::ParseMinf(Mp4BoxHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	if (!IsMinfBox(hdr))
		return 0;

	StreamPosGuard guard;
	int32_t ret = guard.Save(m_stream.get());
	if (ret != 0)
		return ret;
	uint32_t endPos = guard.GetPos() + hdr->GetBodySize();
	ret = SkipNoHeader(m_stream.get(), (int32_t)hdr->GetBodySize());
	if (ret != 0)
		return ret;

	Mp4BoxHeader child;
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
		ret = ParseMinfChild(&child);
		if (ret != 0)
			return ret;
		ret = m_stream.get()->Seek((int32_t)child.GetBodySize(), 1);
		if (ret != 0)
			return ret;
	}
	return 0;
}

int32_t MP4MediaFileReader::ParseMdia(Mp4BoxHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	if (!IsMdiaBox(hdr))
		return 0;

	StreamPosGuard guard;
	int32_t ret = guard.Save(m_stream.get());
	if (ret != 0)
		return ret;
	uint32_t endPos = guard.GetPos() + hdr->GetBodySize();
	ret = SkipNoHeader(m_stream.get(), (int32_t)hdr->GetBodySize());
	if (ret != 0)
		return ret;

	Mp4BoxHeader child;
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
		ret = ParseMinf(&child);
		if (ret != 0)
			return ret;
		ret = m_stream.get()->Seek((int32_t)child.GetBodySize(), 1);
		if (ret != 0)
			return ret;
	}
	return 0;
}

int32_t MP4MediaFileReader::ParseTrak(Mp4BoxHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	if (!IsTrakBox(hdr))
		return 0;

	StreamPosGuard guard;
	int32_t ret = guard.Save(m_stream.get());
	if (ret != 0)
		return ret;
	uint32_t endPos = guard.GetPos() + hdr->GetBodySize();
	ret = SkipNoHeader(m_stream.get(), (int32_t)hdr->GetBodySize());
	if (ret != 0)
		return ret;

	Mp4BoxHeader child;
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
		ret = ParseMdia(&child);
		if (ret != 0)
			return ret;
		ret = m_stream.get()->Seek((int32_t)child.GetBodySize(), 1);
		if (ret != 0)
			return ret;
	}
	return 0;
}

int32_t MP4MediaFileReader::ParseMoovTracks(Mp4BoxHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	if (m_drmsCb == NULL && m_alacCb == NULL && m_vmhdCb == NULL &&
	    m_smhdCb == NULL && m_videoEntryCb == NULL && m_audioEntryCb == NULL)
		return 0;
	if (!IsMoovBox(hdr))
		return 0;

	StreamPosGuard guard;
	int32_t ret = guard.Save(m_stream.get());
	if (ret != 0)
		return ret;
	uint32_t endPos = guard.GetPos() + hdr->GetBodySize();
	ret = SkipNoHeader(m_stream.get(), (int32_t)hdr->GetBodySize());
	if (ret != 0)
		return ret;

	Mp4BoxHeader child;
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
		ret = ParseTrak(&child);
		if (ret != 0)
			return ret;
		ret = m_stream.get()->Seek((int32_t)child.GetBodySize(), 1);
		if (ret != 0)
			return ret;
	}
	return 0;
}

int32_t MP4MediaFileReader::ParseAprf(Mp4BoxHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	if (m_aprfCb == NULL || hdr->GetBoxType() != SENSME_FOURCC('A', 'P', 'R', 'F'))
		return 0;

	StreamPosGuard guard;
	int32_t ret = guard.Save(m_stream.get());
	if (ret != 0)
		return ret;

	int32_t bodyLen = (int32_t)hdr->GetBodySize();
	uint8_t ver = 0, fl[3];
	ret = m_stream.get()->Read(&ver, 1);
	if (ret != 0)
		return ret;
	if (bodyLen - 1 < 0)
		return -3;
	ret = m_stream.get()->Read(fl, 3);
	if (ret != 0)
		return ret;
	if (bodyLen - 4 < 0)
		return -3;

	struct {
		uint32_t trackId;
		uint8_t codec[4];
		uint32_t fields[6];
	} info;

	ret = ReadStreamBe32(m_stream.get(), &info.trackId);
	if (ret != 0)
		return ret;
	if (bodyLen - 8 < 0)
		return -3;
	ret = m_stream.get()->Read(info.codec, 4);
	if (ret != 0)
		return ret;
	if (bodyLen - 12 < 0)
		return -3;

	for (int i = 0; i < 6; i++) {
		ret = ReadStreamBe32(m_stream.get(), &info.fields[i]);
		if (ret != 0)
			return ret;
		if (bodyLen - (16 + i * 4) < 0)
			return -3;
	}

	return m_aprfCb(m_aprfCtx, &info);
}

int32_t MP4MediaFileReader::ParseVprf(Mp4BoxHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	if (m_vprfCb == NULL || hdr->GetBoxType() != SENSME_FOURCC('V', 'P', 'R', 'F'))
		return 0;

	StreamPosGuard guard;
	int32_t ret = guard.Save(m_stream.get());
	if (ret != 0)
		return ret;

	int32_t bodyLen = (int32_t)hdr->GetBodySize();
	uint8_t ver = 0, fl[3];
	ret = m_stream.get()->Read(&ver, 1);
	if (ret != 0)
		return ret;
	if (bodyLen - 1 < 0)
		return -3;
	ret = m_stream.get()->Read(fl, 3);
	if (ret != 0)
		return ret;
	if (bodyLen - 4 < 0)
		return -3;

	struct {
		uint32_t trackId;
		uint8_t codec[4];
		uint32_t fields[8];
	} info;

	ret = ReadStreamBe32(m_stream.get(), &info.trackId);
	if (ret != 0)
		return ret;
	if (bodyLen - 8 < 0)
		return -3;
	ret = m_stream.get()->Read(info.codec, 4);
	if (ret != 0)
		return ret;
	if (bodyLen - 12 < 0)
		return -3;

	for (int i = 0; i < 8; i++) {
		ret = ReadStreamBe32(m_stream.get(), &info.fields[i]);
		if (ret != 0)
			return ret;
		if (bodyLen - (16 + i * 4) < 0)
			return -3;
	}

	return m_vprfCb(m_vprfCtx, &info);
}

int32_t MP4MediaFileReader::ParseProfChild(Mp4BoxHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	int32_t ret = ParseVprf(hdr);
	if (ret != 0)
		return ret;
	return ParseAprf(hdr);
}

int32_t MP4MediaFileReader::ParseProfUuid(Mp4BoxHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	if (m_vprfCb == NULL && m_aprfCb == NULL)
		return 0;
	if (!IsProfUuid(hdr))
		return 0;

	StreamPosGuard guard;
	int32_t ret = guard.Save(m_stream.get());
	if (ret != 0)
		return ret;
	int32_t bodyLen = (int32_t)hdr->GetBodySize();
	uint32_t endPos = guard.GetPos() + (uint32_t)bodyLen;
	ret = SkipFullBox8(m_stream.get(), bodyLen);
	if (ret != 0)
		return ret;

	Mp4BoxHeader child;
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
		ret = ParseProfChild(&child);
		if (ret != 0)
			return ret;
		ret = m_stream.get()->Seek((int32_t)child.GetBodySize(), 1);
		if (ret != 0)
			return ret;
	}
	return 0;
}

/* ==================== M4AMediaFileReader ==================== */

int32_t M4AMediaFileReader::HandleCovrData(Mp4BoxHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	if (hdr->GetBoxType() != SENSME_FOURCC('d', 'a', 't', 'a'))
		return 0;

	OwnPtr<Mp4BoxHeader> ref(hdr, false);
	Mp4DataBoxBody dataBox(ref);
	uint32_t off = 0, sz = 0;
	int32_t ret = dataBox.ParseBody(m_stream.get(), &off, &sz);
	if (ret != 0)
		return ret;

	uint8_t dt = dataBox.GetDataType();
	int32_t mime = 255;
	if (dt == 13)
		mime = 0;
	else if (dt == 14)
		mime = 1;

	return m_picCb(m_picCtx, off, sz, 0, mime);
}

int32_t M4AMediaFileReader::HandleCovr(Mp4BoxHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	if (m_picCb == NULL || !IsCovrBox(hdr))
		return 0;

	StreamPosGuard guard;
	int32_t ret = guard.Save(m_stream.get());
	if (ret != 0)
		return ret;
	uint32_t endPos = guard.GetPos() + hdr->GetBodySize();
	ret = SkipNoHeader(m_stream.get(), (int32_t)hdr->GetBodySize());
	if (ret != 0)
		return ret;

	M4aBoxHeader child;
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
		ret = HandleCovrData(&child);
		if (ret != 0)
			return ret;
		ret = m_stream.get()->Seek((int32_t)child.GetBodySize(), 1);
		if (ret != 0)
			return ret;
	}
	return 0;
}

int32_t M4AMediaFileReader::HandleIlstTag(Mp4BoxHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	if (m_tagCb == NULL)
		return 0;

	uint32_t fcc = hdr->GetBoxType();
	int32_t tagId = M4aFourCcToTagId(fcc);
	uint32_t dataSize = 0;
	char *buf = NULL;

	switch (tagId) {
	case 0:
	case 1:
	case 3:
	case 4:
	case 6: {
		OwnPtr<Mp4BoxHeader> ref(hdr, false);
		Mp4IlstTextBoxBody box(ref);
		uint32_t off = 0;
		int32_t ret = box.ParseBody(m_stream.get(), &off, &dataSize);
		if (ret != 0)
			return ret;
		if (dataSize > 1024)
			dataSize = 1024;
		buf = new char[dataSize];
		if (buf == NULL)
			return -4;
		ret = ReadBytes(off, buf, dataSize);
		if (ret != 0) {
			delete[] buf;
			return ret;
		}
		break;
	}
	case 2:
		if (fcc == SENSME_FOURCC(0xA9, 'g', 'e', 'n')) {
			OwnPtr<Mp4BoxHeader> ref(hdr, false);
			Mp4IlstTextBoxBody box(ref);
			uint32_t off = 0;
			int32_t ret = box.ParseBody(m_stream.get(), &off, &dataSize);
			if (ret != 0)
				return ret;
			if (dataSize > 1024)
				dataSize = 1024;
			buf = new char[dataSize];
			if (buf == NULL)
				return -4;
			ret = ReadBytes(off, buf, dataSize);
			if (ret != 0) {
				delete[] buf;
				return ret;
			}
		} else {
			OwnPtr<Mp4BoxHeader> ref(hdr, false);
			Mp4GnreBoxBody box(ref);
			uint32_t off = 0;
			int32_t ret = box.ParseBody(m_stream.get(), &off, &dataSize);
			if (ret != 0)
				return ret;
			uint8_t genreIdx = box.GetGenreIndex();
			buf = new char[128];
			if (buf == NULL)
				return -4;
			SensMeSnprintf(buf, 128, "%d", (int32_t)genreIdx);
			dataSize = (uint32_t)sce_paf_strlen(buf) + 1;
		}
		break;
	case 7: {
		OwnPtr<Mp4BoxHeader> ref(hdr, false);
		Mp4TrknBoxBody box(ref);
		uint32_t off = 0;
		int32_t ret = box.ParseBody(m_stream.get(), &off, &dataSize);
		if (ret != 0)
			return ret;
		uint16_t num = box.GetTrackNum();
		uint16_t tot = box.GetTrackTotal();
		buf = new char[128];
		if (buf == NULL)
			return -4;
		if (tot != 0)
			SensMeSnprintf(buf, 128, "%d/%d", (int32_t)num, (int32_t)tot);
		else
			SensMeSnprintf(buf, 128, "%d", (int32_t)num);
		dataSize = (uint32_t)sce_paf_strlen(buf) + 1;
		break;
	}
	default:
		return 0;
	}

	int32_t ret = m_tagCb(m_tagCtx, buf, dataSize, tagId, 1);
	delete[] buf;
	return ret;
}

int32_t M4AMediaFileReader::HandleFreeform(Mp4BoxHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	if (m_ufidCb == NULL || hdr->GetBoxType() != SENSME_FOURCC('-', '-', '-', '-'))
		return 0;

	OwnPtr<Mp4BoxHeader> ref(hdr, false);
	Mp4FreeformBoxBody box(ref);
	uint32_t off = 0, sz = 0;
	int32_t ret = box.ParseBody(m_stream.get(), &off, &sz);
	if (ret < 0)
		return ret;
	if (ret == 0)
		return m_ufidCb(m_ufidCtx, off, sz);
	return 0;
}

int32_t M4AMediaFileReader::ParseIlstChild(Mp4BoxHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	int32_t ret = HandleCovr(hdr);
	if (ret != 0)
		return ret;
	ret = HandleIlstTag(hdr);
	if (ret != 0)
		return ret;
	return HandleFreeform(hdr);
}

int32_t M4AMediaFileReader::ParseIlst(Mp4BoxHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	if (!IsIlstBox(hdr))
		return 0;

	StreamPosGuard guard;
	int32_t ret = guard.Save(m_stream.get());
	if (ret != 0)
		return ret;
	uint32_t endPos = guard.GetPos() + hdr->GetBodySize();
	ret = SkipNoHeader(m_stream.get(), (int32_t)hdr->GetBodySize());
	if (ret != 0)
		return ret;

	M4aBoxHeader child;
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
		ret = ParseIlstChild(&child);
		if (ret != 0)
			return ret;
		ret = m_stream.get()->Seek((int32_t)child.GetBodySize(), 1);
		if (ret != 0)
			return ret;
	}
	return 0;
}

int32_t M4AMediaFileReader::ParseMeta(Mp4BoxHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	if (!IsMetaBox(hdr))
		return 0;

	StreamPosGuard guard;
	int32_t ret = guard.Save(m_stream.get());
	if (ret != 0)
		return ret;
	int32_t bodyLen = (int32_t)hdr->GetBodySize();
	uint32_t endPos = guard.GetPos() + (uint32_t)bodyLen;
	ret = SkipFullBox4(m_stream.get(), bodyLen);
	if (ret != 0)
		return ret;

	M4aBoxHeader child;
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
		ret = ParseIlst(&child);
		if (ret != 0)
			return ret;
		ret = m_stream.get()->Seek((int32_t)child.GetBodySize(), 1);
		if (ret != 0)
			return ret;
	}
	return 0;
}

int32_t M4AMediaFileReader::ParseUdta(Mp4BoxHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	if (!IsUdtaBox(hdr))
		return 0;

	StreamPosGuard guard;
	int32_t ret = guard.Save(m_stream.get());
	if (ret != 0)
		return ret;
	uint32_t endPos = guard.GetPos() + hdr->GetBodySize();
	ret = SkipNoHeader(m_stream.get(), (int32_t)hdr->GetBodySize());
	if (ret != 0)
		return ret;

	M4aBoxHeader child;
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
		ret = ParseMeta(&child);
		if (ret != 0)
			return ret;
		ret = m_stream.get()->Seek((int32_t)child.GetBodySize(), 1);
		if (ret != 0)
			return ret;
	}
	return 0;
}

int32_t M4AMediaFileReader::Parse()
{
	if (m_stream.get() == NULL)
		return -1;
	uint32_t totalSize = 0;
	int32_t ret = m_stream.get()->GetSize(&totalSize);
	if (ret != 0)
		return ret;
	ret = m_stream.get()->Seek(0, 0);
	if (ret != 0)
		return ret;

	M4aBoxHeader top;
	for (;;) {
		uint32_t curPos = 0;
		ret = m_stream.get()->Tell(&curPos);
		if (ret != 0)
			return ret;
		if (curPos >= totalSize)
			break;
		ret = top.ReadHeader(m_stream.get());
		if (ret != 0)
			return ret;
		ret = ParseFtyp(&top);
		if (ret != 0)
			return ret;
		ret = ParseMoovTracks(&top);
		if (ret != 0)
			return ret;
		ret = ParseProfUuid(&top);
		if (ret != 0)
			return ret;

		if (IsMoovBox(&top)) {
			StreamPosGuard guard;
			ret = guard.Save(m_stream.get());
			if (ret != 0)
				return ret;
			uint32_t endPos = guard.GetPos() + top.GetBodySize();
			ret = SkipNoHeader(m_stream.get(), (int32_t)top.GetBodySize());
			if (ret != 0)
				return ret;

			M4aBoxHeader child;
			for (;;) {
				uint32_t childPos = 0;
				ret = m_stream.get()->Tell(&childPos);
				if (ret != 0)
					return ret;
				if ((int32_t)childPos >= (int32_t)endPos)
					break;
				ret = child.ReadHeader(m_stream.get());
				if (ret != 0)
					return ret;
				ret = ParseUdta(&child);
				if (ret != 0)
					return ret;
				ret = m_stream.get()->Seek((int32_t)child.GetBodySize(), 1);
				if (ret != 0)
					return ret;
			}
		}

		ret = m_stream.get()->Seek((int32_t)top.GetBodySize(), 1);
		if (ret != 0)
			return ret;
	}
	return 0;
}

/* ==================== MP4FormatMediaFileReader ==================== */

int32_t MP4FormatMediaFileReader::HandleId32(Mp4BoxHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	if (hdr->GetBoxType() != SENSME_FOURCC('I', 'D', '3', '2'))
		return 0;

	StreamPosGuard guard;
	int32_t ret = guard.Save(m_stream.get());
	if (ret != 0)
		return ret;

	uint8_t ver = 0, fl[3], lang[2];
	ret = m_stream.get()->Read(&ver, 1);
	if (ret != 0)
		return ret;
	ret = m_stream.get()->Read(fl, 3);
	if (ret != 0)
		return ret;
	ret = m_stream.get()->Read(lang, 2);
	if (ret != 0)
		return ret;

	OwnPtr<InputStream> streamRef(m_stream.get(), false);
	ID3MediaFileReader id3(1);
	ret = id3.Open(streamRef);
	if (ret != 0)
		return ret;
	ret = id3.SetSmfmfCallback(m_smfmfCb, m_smfmfCtx);
	if (ret != 0)
		return ret;
	ret = id3.SetPictureCallback(m_picCb, m_picCtx);
	if (ret != 0)
		return ret;
	ret = id3.SetTagCallback(m_tagCb, m_tagCtx);
	if (ret != 0)
		return ret;
	return id3.Parse();
}

int32_t MP4FormatMediaFileReader::ParseMeta(Mp4BoxHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	if (!IsMetaBox(hdr))
		return 0;

	StreamPosGuard guard;
	int32_t ret = guard.Save(m_stream.get());
	if (ret != 0)
		return ret;
	int32_t bodyLen = (int32_t)hdr->GetBodySize();
	uint32_t endPos = guard.GetPos() + (uint32_t)bodyLen;
	ret = SkipFullBox4(m_stream.get(), bodyLen);
	if (ret != 0)
		return ret;

	Mp4Id32BoxHeader child;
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
		ret = HandleId32(&child);
		if (ret != 0)
			return ret;
		ret = m_stream.get()->Seek((int32_t)child.GetBodySize(), 1);
		if (ret != 0)
			return ret;
	}
	return 0;
}

int32_t MP4FormatMediaFileReader::Parse()
{
	if (m_stream.get() == NULL)
		return -1;
	uint32_t totalSize = 0;
	int32_t ret = m_stream.get()->GetSize(&totalSize);
	if (ret != 0)
		return ret;
	ret = m_stream.get()->Seek(0, 0);
	if (ret != 0)
		return ret;

	Mp4Id32BoxHeader top;
	for (;;) {
		uint32_t curPos = 0;
		ret = m_stream.get()->Tell(&curPos);
		if (ret != 0)
			return ret;
		if (curPos >= totalSize)
			break;
		ret = top.ReadHeader(m_stream.get());
		if (ret != 0)
			return ret;
		ret = ParseFtyp(&top);
		if (ret != 0)
			return ret;
		ret = ParseMoovTracks(&top);
		if (ret != 0)
			return ret;
		ret = ParseProfUuid(&top);
		if (ret != 0)
			return ret;

		if (IsMoovBox(&top)) {
			StreamPosGuard guard;
			ret = guard.Save(m_stream.get());
			if (ret != 0)
				return ret;
			uint32_t endPos = guard.GetPos() + top.GetBodySize();
			ret = SkipNoHeader(m_stream.get(), (int32_t)top.GetBodySize());
			if (ret != 0)
				return ret;

			Mp4Id32BoxHeader child;
			for (;;) {
				uint32_t childPos = 0;
				ret = m_stream.get()->Tell(&childPos);
				if (ret != 0)
					return ret;
				if ((int32_t)childPos >= (int32_t)endPos)
					break;
				ret = child.ReadHeader(m_stream.get());
				if (ret != 0)
					return ret;
				ret = ParseMeta(&child);
				if (ret != 0)
					return ret;
				ret = m_stream.get()->Seek((int32_t)child.GetBodySize(), 1);
				if (ret != 0)
					return ret;
			}
		}

		ret = m_stream.get()->Seek((int32_t)top.GetBodySize(), 1);
		if (ret != 0)
			return ret;
	}
	return 0;
}

/* ==================== ThreeGPMediaFileReader ==================== */

int32_t ThreeGPMediaFileReader::HandleThreeGpTag(Mp4BoxHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	if (m_tagCb == NULL)
		return 0;

	int32_t tagId = ThreeGpFourCcToTagId(hdr->GetBoxType());
	uint32_t dataSize = 0;
	int32_t enc = 1;
	uint8_t trackNum = 0;
	char *buf = NULL;

	switch (tagId) {
	case 0:
	case 1:
	case 2:
	case 3: {
		OwnPtr<Mp4BoxHeader> ref(hdr, false);
		ThreeGpTextBoxBody box(ref);
		uint32_t off = 0;
		int32_t ret = box.ParseBody(m_stream.get(), &off, &dataSize);
		if (ret != 0)
			return ret;
		if (dataSize > 1024)
			dataSize = 1024;
		buf = new char[dataSize];
		if (buf == NULL)
			return -4;
		ret = ReadBytes(off, buf, dataSize);
		if (ret != 0) {
			delete[] buf;
			return ret;
		}
		if (dataSize >= 2) {
			uint8_t bomFirst = (uint8_t)buf[0];
			uint8_t bomSecond = (uint8_t)buf[1];
			if (bomFirst == 0xFE && bomSecond == 0xFF)
				enc = 3;
			else if (bomFirst == 0xFF && bomSecond == 0xFE)
				enc = 5;
		}
		if (dataSize != 0 && tagId == 3)
			trackNum = (uint8_t)buf[--dataSize];
		break;
	}
	case 6: {
		OwnPtr<Mp4BoxHeader> ref(hdr, false);
		ThreeGpYrrcBoxBody box(ref);
		uint32_t off = 0;
		int32_t ret = box.ParseBody(m_stream.get(), &off, &dataSize);
		if (ret != 0)
			return ret;
		uint16_t year = box.GetYear();
		buf = new char[128];
		if (buf == NULL)
			return -4;
		SensMeSnprintf(buf, 128, "%d", (int32_t)year);
		dataSize = (uint32_t)sce_paf_strlen(buf) + 1;
		break;
	}
	default:
		return 0;
	}

	int32_t ret = m_tagCb(m_tagCtx, buf, dataSize, tagId, enc);
	if (ret != 0) {
		delete[] buf;
		return ret;
	}
	if (tagId == 3) {
		char trkStr[128];
		SensMeSnprintf(trkStr, sizeof(trkStr), "%d", (int32_t)trackNum);
		ret = m_tagCb(m_tagCtx, trkStr, (uint32_t)sce_paf_strlen(trkStr) + 1, 7, 1);
		if (ret != 0) {
			delete[] buf;
			return ret;
		}
	}
	delete[] buf;
	return 0;
}

int32_t ThreeGPMediaFileReader::ParseUdtaChild(Mp4BoxHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	return HandleThreeGpTag(hdr);
}

int32_t ThreeGPMediaFileReader::ParseUdta(Mp4BoxHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	if (!IsUdtaBox(hdr))
		return 0;

	StreamPosGuard guard;
	int32_t ret = guard.Save(m_stream.get());
	if (ret != 0)
		return ret;
	uint32_t endPos = guard.GetPos() + hdr->GetBodySize();
	ret = SkipNoHeader(m_stream.get(), (int32_t)hdr->GetBodySize());
	if (ret != 0)
		return ret;

	ThreeGpBoxHeader child;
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
		ret = ParseUdtaChild(&child);
		if (ret != 0)
			return ret;
		ret = m_stream.get()->Seek((int32_t)child.GetBodySize(), 1);
		if (ret != 0)
			return ret;
	}
	return 0;
}

int32_t ThreeGPMediaFileReader::HandleEa3Geob(Id3FrameHeader *hdr)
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

int32_t ThreeGPMediaFileReader::HandleEa3Apic(Id3FrameHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	if (m_picCb == NULL || hdr->GetFrameKind() != 3)
		return 0;

	OwnPtr<Id3FrameHeader> ref(hdr, false);
	Ea3ApicFrame frame(ref, 0, 255);
	uint32_t off = 0, sz = 0;
	int32_t ret = frame.ParseBody(m_stream.get(), &off, &sz);
	if (ret != 0)
		return ret;
	return m_picCb(m_picCtx, off, sz, frame.GetPicType(), frame.GetMime());
}

int32_t ThreeGPMediaFileReader::HandleEa3Ufid(Id3FrameHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	if (m_ufidCb == NULL || hdr->GetFrameKind() != 12)
		return 0;

	OwnPtr<Id3FrameHeader> ref(hdr, false);
	Ea3UfidFrame frame(ref);
	uint32_t off = 0, sz = 0;
	int32_t ret = frame.ParseBody(m_stream.get(), &off, &sz);
	if (ret < 0)
		return ret;
	if (ret == 0)
		return m_ufidCb(m_ufidCtx, off, sz);
	return 0;
}

int32_t ThreeGPMediaFileReader::HandleEa3ChildUuid(Mp4BoxHeader *hdr)
{
	if (hdr == NULL)
		return -2;
	if (hdr->GetBoxType() != SENSME_FOURCC('u', 'u', 'i', 'd'))
		return 0;
	uint8_t expected[16];
	sce_paf_memcpy(expected, kUuidEa3Child, 16);
	if (sce_paf_memcmp(hdr->GetUuid(), expected, 16) != 0)
		return 0;

	StreamPosGuard guard;
	int32_t ret = guard.Save(m_stream.get());
	if (ret != 0)
		return ret;

	uint32_t bodyLen = hdr->GetBodySize();
	Ea3Id3v23FrameHeader frameHdr;
	ret = frameHdr.ReadEa3Header(m_stream.get(), bodyLen - 6);
	if (ret != 0)
		return ret;
	ret = HandleEa3Geob(&frameHdr);
	if (ret != 0)
		return ret;
	ret = HandleEa3Apic(&frameHdr);
	if (ret != 0)
		return ret;
	return HandleEa3Ufid(&frameHdr);
}

int32_t ThreeGPMediaFileReader::Parse()
{
	if (m_stream.get() == NULL)
		return -1;
	uint32_t totalSize = 0;
	int32_t ret = m_stream.get()->GetSize(&totalSize);
	if (ret != 0)
		return ret;
	ret = m_stream.get()->Seek(0, 0);
	if (ret != 0)
		return ret;

	ThreeGpBoxHeader top;
	for (;;) {
		uint32_t curPos = 0;
		ret = m_stream.get()->Tell(&curPos);
		if (ret != 0)
			return ret;
		if (curPos >= totalSize)
			break;
		ret = top.ReadHeader(m_stream.get());
		if (ret != 0)
			return ret;
		ret = ParseFtyp(&top);
		if (ret != 0)
			return ret;
		ret = ParseMoovTracks(&top);
		if (ret != 0)
			return ret;
		ret = ParseProfUuid(&top);
		if (ret != 0)
			return ret;

		if (IsMoovBox(&top)) {
			StreamPosGuard guard;
			ret = guard.Save(m_stream.get());
			if (ret != 0)
				return ret;
			uint32_t endPos = guard.GetPos() + top.GetBodySize();
			ret = SkipNoHeader(m_stream.get(), (int32_t)top.GetBodySize());
			if (ret != 0)
				return ret;

			Mp4BoxHeader child;
			for (;;) {
				uint32_t childPos = 0;
				ret = m_stream.get()->Tell(&childPos);
				if (ret != 0)
					return ret;
				if ((int32_t)childPos >= (int32_t)endPos)
					break;
				ret = child.ReadHeader(m_stream.get());
				if (ret != 0)
					return ret;
				ret = ParseUdta(&child);
				if (ret != 0)
					return ret;
				ret = m_stream.get()->Seek((int32_t)child.GetBodySize(), 1);
				if (ret != 0)
					return ret;
			}
		}

		if (IsEa3ContainerUuid(&top)) {
			StreamPosGuard guard;
			ret = guard.Save(m_stream.get());
			if (ret != 0)
				return ret;
			uint32_t endPos = guard.GetPos() + top.GetBodySize();
			ret = SkipNoHeader(m_stream.get(), (int32_t)top.GetBodySize());
			if (ret != 0)
				return ret;

			Mp4BoxHeader child;
			for (;;) {
				uint32_t childPos = 0;
				ret = m_stream.get()->Tell(&childPos);
				if (ret != 0)
					return ret;
				if ((int32_t)childPos >= (int32_t)endPos)
					break;
				ret = child.ReadHeader(m_stream.get());
				if (ret != 0)
					return ret;
				ret = HandleEa3ChildUuid(&child);
				if (ret != 0)
					return ret;
				ret = m_stream.get()->Seek((int32_t)child.GetBodySize(), 1);
				if (ret != 0)
					return ret;
			}
		}

		ret = m_stream.get()->Seek((int32_t)top.GetBodySize(), 1);
		if (ret != 0)
			return ret;
	}
	return 0;
}

} /* namespace sensme */
