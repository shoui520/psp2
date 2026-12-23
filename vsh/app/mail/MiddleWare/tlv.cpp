#include <std/string.h>
#include "tlv.h"

namespace msgmw {

TlvHeader::TlvHeader() : tag(0), size(0)
{
}

TlvWriter::TlvWriter(void *buf, SceSize size, const char *path)
	: m_isOpen(false), m_buf((char *)buf), m_cur((char *)buf), m_size(size), m_flushed(0),
	  m_valueOffset(0)
{
	m_isOpen = m_file.Open(path, FileStream::OPEN_WRITE_NEW);
	m_end = m_buf + m_size;
}

TlvWriter::~TlvWriter()
{
	if (m_isOpen) {
		m_isOpen = false;
		m_file.Close();
	}
}

int TlvWriter::Write(int tag, const void *value, SceSize size)
{
	SceSize total = size + sizeof(TlvHeader);
	int ret;

	if ((SceSize)(m_end - m_cur) < total) {
		ret = m_file.Write(m_buf, m_cur - m_buf);
		if (ret == m_cur - m_buf) {
			m_flushed += ret;
			m_cur = m_buf;
		} else if (ret > 0) {
			return MSG_ERROR_FILE;
		} else if (ret != 0) {
			return ret;
		}

		if (m_size < total) {
			TlvHeader header;

			header.tag = tag;
			header.size = size;
			ret = m_file.Write(&header, sizeof(header));
			if (ret != sizeof(header))
				return ret > 0 ? MSG_ERROR_FILE : ret;
			m_flushed += ret;
			m_valueOffset = m_flushed;
			ret = m_file.Write(value, size);
			if (ret != (int)size)
				return ret > 0 ? MSG_ERROR_FILE : ret;
			m_flushed += ret;
			return 0;
		}
	}

	TlvHeader *header = (TlvHeader *)m_cur;

	header->tag = tag;
	header->size = size;
	m_valueOffset = m_flushed + ((char *)&header->size - m_buf);
	m_cur = (char *)(header + 1);
	if (value != NULL && size != 0) {
		sce_paf_memcpy(m_cur, value, size);
		m_cur += size;
	}
	return 0;
}

int TlvWriter::Add(int tag, const void *value, SceSize size)
{
	int valueOffset = m_valueOffset;
	int ret = Write(tag, value, size);

	m_valueOffset = valueOffset;
	return ret;
}

int TlvWriter::Flush()
{
	int ret = m_file.Write(m_buf, m_cur - m_buf);

	if (ret == m_cur - m_buf) {
		m_flushed += ret;
		m_cur = m_buf;
		return 0;
	}
	return ret > 0 ? MSG_ERROR_FILE : ret;
}

TlvReader::TlvReader()
	: m_isOpen(false), m_buf(NULL), m_cur(NULL), m_size(0), m_filled(0), m_offset(0),
	  m_reserved(0), m_limit(0)
{
}

TlvReader::~TlvReader()
{
	if (m_isOpen) {
		m_isOpen = false;
		m_file.Close();
	}
}

int TlvReader::Open(void *buf, SceSize size, const char *path)
{
	m_path = path;
	m_cur = (char *)buf;
	m_buf = (char *)buf;
	m_size = size;
	if (!m_file.Open(path, FileStream::OPEN_READ))
		return -1;

	m_isOpen = true;
	int ret = m_file.Read(m_buf, size);
	m_filled = ret > 0 ? ret : 0;
	m_offset += m_filled;
	return 0;
}

int TlvReader::ReadHeader(TlvHeader *header)
{
	if (m_cur - m_buf >= m_filled)
		return -1;
	sce_paf_memcpy(header, m_cur, sizeof(*header));
	return 0;
}

int TlvReader::ReadValue(void *value, SceSize size)
{
	int left = m_filled - (m_cur - m_buf) - sizeof(TlvHeader);
	int missing = size - left;

	if (missing > 0) {
		sce_paf_memcpy(value, m_cur + sizeof(TlvHeader), left);
		int ret = m_file.Read((char *)value + left, missing);
		m_file.Seek(-ret, Stream::SEEK_CURRENT);
	} else {
		sce_paf_memcpy(value, m_cur + sizeof(TlvHeader), size);
	}
	return 0;
}

bool TlvReader::IsEnd()
{
	int left = m_filled - (m_cur - m_buf);

	if (m_limit != 0 && m_offset - left == m_limit)
		return true;
	return m_filled == 0;
}

int TlvReader::Next()
{
	int filled = m_filled;
	int left = filled - (m_cur - m_buf);
	char *next;

	if (m_limit != 0 && (m_offset - left == m_limit || filled == 0))
		return -1;

	SceSize size = ((TlvHeader *)m_cur)->size;

	if (left <= size + sizeof(TlvHeader)) {
		int skip = size - left + sizeof(TlvHeader);

		m_file.Seek(skip, Stream::SEEK_CURRENT);
		m_offset += skip;
		filled = m_file.Read(m_buf, m_size);
		m_filled = filled;
		m_offset += filled;
		next = m_buf;
	} else if (left < size + 2 * sizeof(TlvHeader)) {
		/* a part of the next header */
		int rest = left - (size + sizeof(TlvHeader));

		sce_paf_memcpy(m_buf, m_cur + size + sizeof(TlvHeader), rest);

		int read = m_file.Read(m_buf + rest, m_size - rest);

		filled = read + rest;
		m_filled = filled;
		m_offset += read;
		next = m_buf;
	} else {
		next = m_cur + size + sizeof(TlvHeader);
	}
	m_cur = next;
	return filled == 0 ? -1 : 0;
}

}
