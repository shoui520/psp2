#include "ByteArrayOutputStream.h"
#include "../IbisMailEngine/PRXMain.h"

ByteArrayOutputStream::ByteArrayOutputStream()
	: m_buffer(NULL)
	, m_capacity(0)
	, m_length(0)
	, m_offset(0)
{
}

void ByteArrayOutputStream::Close()
{
	IbisScopedLock lock(m_mutex);
	m_capacity = 0;
	m_length = 0;
	m_offset = 0;
}

ByteArrayOutputStream::~ByteArrayOutputStream()
{
	Close();
	if (m_buffer)
		emailFree(m_buffer);
	m_buffer = NULL;
}

int ByteArrayOutputStream::Write(const char *buffer, int offset, int length)
{
	IbisScopedLock lock(m_mutex);
	int needed = m_offset + m_length + length + 1;
	if (needed > m_capacity) {
		while (m_capacity < needed)
			m_capacity += 512;
		char *next = static_cast<char *>(emailRealloc(m_buffer, m_capacity));
		if (!next) {
			if (m_buffer) {
				emailFree(m_buffer);
				m_buffer = NULL;
			}
			m_capacity = 0;
			m_length = 0;
			m_offset = 0;
			return static_cast<int>(0x80106A04u);
		}
		m_buffer = next;
	}
	email_memcpy(m_buffer + m_offset + m_length, buffer + offset, length);
	m_length += length;
	m_buffer[m_offset + m_length] = 0;
	return length;
}

char *ByteArrayOutputStream::GetBuffer()
{
	IbisScopedLock lock(m_mutex);
	return m_buffer + m_offset;
}

int ByteArrayOutputStream::GetLength()
{
	IbisScopedLock lock(m_mutex);
	return m_length;
}

void ByteArrayOutputStream::Reset()
{
	IbisScopedLock lock(m_mutex);
	Close();
}
