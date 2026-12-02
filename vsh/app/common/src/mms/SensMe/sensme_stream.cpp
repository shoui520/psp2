/*
 * SceSensMe input streams, position guard, stream copy, and MediaFileReader base.
 */
#include "sensme_internal.h"

namespace sensme {

/* ==================== InputStream ==================== */

InputStream::~InputStream()
{
}

/* ==================== BufferedInputStream ==================== */

BufferedInputStream::BufferedInputStream(OwnPtr<InputStream> &src)
	: m_src(src), m_buf(NULL), m_bufPos(0), m_bufLen(0)
{
}

BufferedInputStream::~BufferedInputStream()
{
	Close();
}

int32_t BufferedInputStream::Close()
{
	m_src.reset();
	if (m_buf != NULL) {
		delete[] m_buf;
		m_buf = NULL;
	}
	m_bufPos = 0;
	m_bufLen = 0;
	return 0;
}

int32_t BufferedInputStream::Read(void *buf, uint32_t size)
{
	if (buf == NULL)
		return -2;
	if (m_src.get() == NULL)
		return -1;

	if (m_buf == NULL) {
		m_buf = new uint8_t[0x10000];
		if (m_buf == NULL)
			return -4;
		m_bufPos = 0;
		m_bufLen = 0;
	}

	uint8_t *dst = (uint8_t *)buf;
	uint32_t remain = size;
	uint32_t avail = m_bufLen - m_bufPos;
	const uint8_t *srcPtr = m_buf + m_bufPos;

	while (remain > avail) {
		if (dst != NULL && srcPtr != NULL && remain >= avail)
			sce_paf_memcpy(dst, srcPtr, avail);
		dst += avail;
		remain -= avail;
		m_bufPos += avail;

		uint32_t totalSize = 0;
		int32_t ret = GetSize(&totalSize);
		if (ret != 0)
			return ret;

		uint32_t curPos = 0;
		ret = Tell(&curPos);
		if (ret != 0)
			return ret;

		if (remain > totalSize - curPos)
			return -8;

		uint32_t chunk = 0x10000;
		if (totalSize - curPos < 0x10000)
			chunk = totalSize - curPos;

		ret = m_src.get()->Read(m_buf, chunk);
		if (ret != 0)
			return ret;

		m_bufLen = chunk;
		m_bufPos = 0;
		srcPtr = m_buf;
		avail = chunk;
	}

	if (dst != NULL && srcPtr != NULL)
		sce_paf_memcpy(dst, srcPtr, remain);
	m_bufPos += remain;
	return 0;
}

int32_t BufferedInputStream::Seek(int32_t offset, int32_t origin)
{
	if (m_src.get() == NULL)
		return -1;

	uint32_t totalSize = 0;
	int32_t ret = m_src.get()->GetSize(&totalSize);
	if (ret != 0)
		return ret;

	uint32_t rawPos = 0;
	ret = m_src.get()->Tell(&rawPos);
	if (ret != 0)
		return ret;

	uint32_t curPos = 0;
	ret = Tell(&curPos);
	if (ret != 0)
		return ret;

	int32_t bufStart = (int32_t)(rawPos - m_bufLen);
	int32_t target;
	if (origin == 0)
		target = offset;
	else if (origin == 1)
		target = (int32_t)curPos + offset;
	else if (origin == 2)
		target = (int32_t)totalSize + offset;
	else
		return -2;

	if (bufStart <= target && (int32_t)rawPos >= target) {
		m_bufPos = (uint32_t)(target - bufStart);
		return 0;
	}

	ret = m_src.get()->Seek(target, 0);
	if (ret == 0) {
		m_bufPos = 0;
		m_bufLen = 0;
	}
	return ret;
}

int32_t BufferedInputStream::Tell(uint32_t *outPos)
{
	if (outPos == NULL)
		return -2;
	if (m_src.get() == NULL)
		return -1;

	uint32_t rawPos = 0;
	int32_t ret = m_src.get()->Tell(&rawPos);
	if (ret == 0)
		*outPos = rawPos - m_bufLen + m_bufPos;
	return ret;
}

int32_t BufferedInputStream::GetSize(uint32_t *outSize)
{
	return m_src.get()->GetSize(outSize);
}

/* ==================== FileInputStream ==================== */

FileInputStream::FileInputStream()
	: m_fp(NULL), m_size(0)
{
}

FileInputStream::~FileInputStream()
{
	Close();
}

int32_t FileInputStream::Close()
{
	void *fp = m_fp;
	m_fp = NULL;
	if (fp != NULL)
		sce_paf_fclose((sce_paf_FILE *)fp);
	return 0;
}

int32_t FileInputStream::Open(const char *path)
{
	if (path == NULL)
		return -2;
	if (m_fp != NULL)
		return -6;

	sce_paf_FILE *fp = sce_paf_fopen(path, "rb");
	if (fp == NULL)
		return -6;

	if (sce_paf_fseek(fp, 0, 2) != 0) {
		sce_paf_fclose(fp);
		return -10;
	}

	m_size = (uint32_t)sce_paf_ftell(fp);
	sce_paf_fseek(fp, 0, 0);
	m_fp = fp;
	return 0;
}

int32_t FileInputStream::Read(void *buf, uint32_t size)
{
	if (buf == NULL)
		return -2;
	if (m_fp == NULL)
		return -1;
	if (sce_paf_fread(buf, 1, size, (sce_paf_FILE *)m_fp) == size)
		return 0;
	return -8;
}

int32_t FileInputStream::Seek(int32_t offset, int32_t origin)
{
	if (m_fp == NULL)
		return -1;
	if (sce_paf_fseek((sce_paf_FILE *)m_fp, offset, origin) != 0)
		return -10;
	return 0;
}

int32_t FileInputStream::Tell(uint32_t *outPos)
{
	if (outPos == NULL)
		return -2;
	if (m_fp == NULL)
		return -1;
	*outPos = (uint32_t)sce_paf_ftell((sce_paf_FILE *)m_fp);
	return 0;
}

int32_t FileInputStream::GetSize(uint32_t *outSize)
{
	if (outSize == NULL)
		return -2;
	if (m_fp == NULL)
		return -1;
	*outSize = m_size;
	return 0;
}

/* ==================== StreamPosGuard ==================== */

StreamPosGuard::StreamPosGuard()
	: m_stream(NULL), m_pos(0)
{
}

StreamPosGuard::~StreamPosGuard()
{
	InputStream *s = m_stream;
	m_stream = NULL;
	if (s != NULL)
		s->Seek((int32_t)m_pos, 0);
}

int32_t StreamPosGuard::Save(InputStream *stream)
{
	if (stream == NULL)
		return -2;
	int32_t ret = stream->Tell(&m_pos);
	if (ret == 0)
		m_stream = stream;
	return ret;
}

/* ==================== CopyStream ==================== */

int32_t CopyStream(OutputStream *dst, InputStream *src, uint32_t size)
{
	if (src == NULL)
		return -2;

	uint8_t buf[1024];
	uint32_t remain = size;
	while (remain != 0) {
		uint32_t chunk = (remain > sizeof(buf)) ? sizeof(buf) : remain;
		int32_t ret = src->Read(buf, chunk);
		if (ret != 0)
			return ret;
		ret = dst->Write(buf, chunk);
		if (ret != 0)
			return ret;
		remain -= chunk;
	}
	return 0;
}

/* ==================== MediaFileReader ==================== */

MediaFileReader::MediaFileReader()
	: m_smfmfCb(NULL), m_smfmfCtx(NULL),
	  m_picCb(NULL), m_picCtx(NULL),
	  m_tagCb(NULL), m_tagCtx(NULL),
	  m_ufidCb(NULL), m_ufidCtx(NULL)
{
}

MediaFileReader::~MediaFileReader()
{
}

int32_t MediaFileReader::SetSmfmfCallback(SmfmfCallback cb, void *ctx)
{
	m_smfmfCb = cb;
	m_smfmfCtx = ctx;
	return 0;
}

int32_t MediaFileReader::SetPictureCallback(PictureCallback cb, void *ctx)
{
	m_picCb = cb;
	m_picCtx = ctx;
	return 0;
}

int32_t MediaFileReader::SetTagCallback(TagCallback cb, void *ctx)
{
	m_tagCb = cb;
	m_tagCtx = ctx;
	return 0;
}

} /* namespace sensme */
