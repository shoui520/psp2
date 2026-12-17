#include "ByteArrayInputStream.h"
#include "../IbisMailEngine/PRXMain.h"

void ByteArrayInputStream::Close()
{
	IbisScopedLock lock(m_mutex);
	if (m_ownBuffer)
		emailFree(m_buffer);
	m_buffer = NULL;
	m_length = 0;
	m_pos = 0;
}

ByteArrayInputStream::ByteArrayInputStream(const char *data, int offset, int end, bool copy)
	: m_buffer(NULL)
	, m_length(0)
	, m_pos(0)
	, m_ownBuffer(false)
{
	int len = end - offset;
	if (copy) {
		Close();
		m_buffer = static_cast<char *>(emailMalloc(len));
		email_memcpy(m_buffer, data, len);
	} else {
		m_buffer = const_cast<char *>(data + offset);
	}
	m_length = len;
	m_pos = 0;
	m_ownBuffer = copy;
}

ByteArrayInputStream::~ByteArrayInputStream()
{
	Close();
}

int ByteArrayInputStream::Read(char *buffer, int offset, int length)
{
	IbisScopedLock lock(m_mutex);
	if (!buffer)
		return 0;
	int count = length - offset;
	if (count > m_length - m_pos)
		count = m_length - m_pos;
	if (count > 0) {
		email_memcpy(buffer + offset, m_buffer + m_pos, count);
		m_pos += count;
	}
	return count;
}

int ByteArrayInputStream::Read()
{
	IbisScopedLock lock(m_mutex);
	if (m_length - m_pos <= 0)
		return -1;
	unsigned char ch = static_cast<unsigned char>(m_buffer[m_pos]);
	++m_pos;
	return ch;
}

int ByteArrayInputStream::ReadFiltered(char *buffer, int offset, int length)
{
	IbisScopedLock lock(m_mutex);
	if (!buffer)
		return 0;
	int count = length - offset;
	if (count > m_length - m_pos)
		count = m_length - m_pos;
	if (count > 0) {
		int n = FilterControlChars(buffer + offset, m_buffer + m_pos, count);
		m_pos += count;
		return n;
	}
	return count;
}

void ByteArrayInputStream::Unread(int count)
{
	m_pos -= count;
	if (m_pos < 0)
		m_pos = 0;
}

int ByteArrayInputStream::GetPosition()
{
	return m_pos;
}

ByteArrayLineInputStream::ByteArrayLineInputStream(const char *data, int length)
	: m_buffer(data)
	, m_length(length)
	, m_pos(0)
	, m_tailLen(0)
{
	email_memset(m_tailBuf, 0, sizeof(m_tailBuf));
}

void ByteArrayLineInputStream::Close()
{
	IbisScopedLock lock(m_mutex);
	m_buffer = NULL;
	m_length = 0;
	m_pos = 0;
}

ByteArrayLineInputStream::~ByteArrayLineInputStream()
{
	Close();
}

int ByteArrayLineInputStream::Read(char *buffer, int offset, int length)
{
	IbisScopedLock lock(m_mutex);
	if (!buffer)
		return 0;
	int count = length - offset;
	if (count > m_length - m_pos)
		count = m_length - m_pos;
	if (count > 0) {
		const char *src = m_buffer + m_pos;
		unsigned char last = static_cast<unsigned char>(src[count - 1]);
		if (static_cast<unsigned char>(src[count - 2]) == '\r' && last == '\n')
			count -= 2;
		else if (last == '\r')
			--count;
		email_memcpy(buffer + offset, src, count);
		m_pos += count;
	}
	return count;
}

int ByteArrayLineInputStream::Read()
{
	return -1;
}

int ByteArrayLineInputStream::ReadFiltered(char *buffer, int offset, int length)
{
	IbisScopedLock lock(m_mutex);
	if (!buffer)
		return 0;
	int count = length - offset;
	if (count > m_length - m_pos)
		count = m_length - m_pos;
	if (count > 0) {
		const char *src = m_buffer + m_pos;
		unsigned char last = static_cast<unsigned char>(src[count - 1]);
		if (static_cast<unsigned char>(src[count - 2]) == '\r' && last == '\n')
			count -= 2;
		else if (last == '\r')
			--count;
		int n = FilterControlChars(buffer + offset, src, count);
		m_pos += count;
		return n;
	}
	return count;
}

void ByteArrayLineInputStream::Unread(int count)
{
	int newPos = m_pos - count;
	if (m_pos == m_length) {
		m_tailLen = count;
		int copyPos = newPos;
		if (copyPos < 0)
			copyPos = 0;
		email_memset(m_tailBuf, 0, sizeof(m_tailBuf));
		email_memcpy(m_tailBuf, m_buffer + copyPos, count);
		newPos = m_pos - count;
	}
	m_pos = newPos;
	if (newPos < 0)
		m_pos = 0;
}

int ByteArrayLineInputStream::GetPosition()
{
	return m_pos;
}

int ByteArrayLineInputStream::ReadTail(void *buffer, int maxLen)
{
	if (m_tailLen <= 0)
		return 0;
	if (m_tailLen > maxLen)
		m_tailLen = maxLen;
	email_memcpy(buffer, m_tailBuf, m_tailLen);
	return m_tailLen;
}
