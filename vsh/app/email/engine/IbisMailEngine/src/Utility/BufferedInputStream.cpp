#include "BufferedInputStream.h"
#include "../IbisMailEngine/PRXMain.h"

__attribute__((noinline)) void BufferedInputStream::FillBuffer()
{
	if (!m_buffer)
		return;
	int writeOff = m_writePos & m_bufMask;
	if (writeOff < m_bufSize - 1) {
		int n = m_stream->Read(m_buffer, writeOff, m_bufSize - writeOff);
		if (n > 0)
			m_writePos += n;
	}
	int blockStart = (m_readPos / m_bufSize) * m_bufSize;
	int keepStart = m_readPos - m_keepSize;
	if (blockStart > keepStart)
		keepStart = blockStart;
	if ((m_writePos & m_bufMask) == 0 && (keepStart & m_bufMask) > 0) {
		int n = m_stream->Read(m_buffer, 0, keepStart & m_bufMask);
		if (n > 0)
			m_writePos += n;
	}
}

BufferedInputStream::BufferedInputStream(IbisInputStream *stream, int keepSize, bool ownStream)
	: m_stream(stream)
	, m_ownStream(ownStream)
	, m_buffer(NULL)
	, m_bufSize(0)
	, m_bufMask(0)
	, m_readPos(0)
	, m_writePos(0)
	, m_keepSize(keepSize)
{
	for (int shift = 15; shift > 5; --shift) {
		int size = 1 << shift;
		m_buffer = static_cast<char *>(emailMemalign(0x40, size));
		if (m_buffer)
			email_memset(m_buffer, 0, size);
		m_bufSize = size;
		m_bufMask = ~((~0u >> shift) << shift);
		if (m_buffer)
			break;
	}
	FillBuffer();
}

BufferedInputStream::~BufferedInputStream()
{
	if (m_ownStream && m_stream)
		delete m_stream;
	delete[] m_buffer;
	m_bufSize = 0;
	m_bufMask = 0;
	m_readPos = 0;
	m_writePos = 0;
}

void BufferedInputStream::Close()
{
	m_stream->Close();
}

int BufferedInputStream::Skip(int count)
{
	if (!m_buffer)
		return m_stream->Skip(count);
	int buffered = m_writePos - m_readPos;
	if (buffered > count) {
		m_readPos += count;
		return count;
	}
	int rem = count - buffered;
	if (rem > m_bufSize - m_keepSize)
		rem = m_bufSize - m_keepSize;
	int skipped = m_stream->Skip(rem);
	int savedKeep = m_keepSize;
	int newPos = m_writePos + skipped - savedKeep;
	m_readPos = newPos;
	m_writePos = newPos;
	m_keepSize = 0;
	FillBuffer();
	m_keepSize = savedKeep;
	m_readPos += savedKeep;
	return buffered + skipped;
}

int BufferedInputStream::GetPosition()
{
	return m_readPos;
}

int BufferedInputStream::Read(char *buffer, int offset, int length)
{
	if (!buffer)
		return 0;
	if (!m_buffer)
		return m_stream->Read(buffer, offset, length);
	int total = 0;
	int rem = length;
	while (rem > 0) {
		if (m_readPos == m_writePos) {
			FillBuffer();
			if (m_readPos == m_writePos)
				break;
		}
		int rOff = m_readPos & m_bufMask;
		int wOff = m_writePos & m_bufMask;
		int chunk;
		if (rOff < wOff) {
			chunk = (m_writePos - m_readPos) & m_bufMask;
			if (chunk > rem)
				chunk = rem;
			email_memcpy(buffer + offset + total, m_buffer + rOff, chunk);
		} else {
			chunk = m_bufSize - rOff;
			if (chunk > rem)
				chunk = rem;
			email_memcpy(buffer + offset + total, m_buffer + rOff, chunk);
		}
		rem -= chunk;
		m_readPos += chunk;
		total += chunk;
	}
	return total;
}

int BufferedInputStream::Read()
{
	if (!m_buffer)
		return m_stream->Read();
	if (m_readPos == m_writePos) {
		FillBuffer();
		if (m_readPos == m_writePos)
			return -1;
	}
	int pos = m_readPos;
	m_readPos = pos + 1;
	return m_buffer[pos & m_bufMask];
}

int BufferedInputStream::ReadFiltered(char *buffer, int offset, int length)
{
	if (!buffer)
		return 0;
	if (!m_buffer)
		return 0;
	int total = 0;
	int rem = length;
	while (rem > 0) {
		if (m_readPos == m_writePos) {
			FillBuffer();
			if (m_readPos == m_writePos)
				break;
		}
		int rOff = m_readPos & m_bufMask;
		int wOff = m_writePos & m_bufMask;
		int chunk;
		int filtered;
		if (rOff < wOff) {
			chunk = (m_writePos - m_readPos) & m_bufMask;
			if (chunk > rem)
				chunk = rem;
			filtered = FilterControlChars(buffer + offset + total, m_buffer + rOff, chunk);
		} else {
			chunk = m_bufSize - rOff;
			if (chunk > rem)
				chunk = rem;
			filtered = FilterControlChars(buffer + offset + total, m_buffer + rOff, chunk);
		}
		rem -= chunk;
		m_readPos += chunk;
		total += filtered;
	}
	return total;
}

void BufferedInputStream::Unread(int count)
{
	m_readPos -= count;
	if (m_readPos < 0)
		m_readPos = 0;
}

bool BufferedInputStream::IsEof()
{
	if (m_readPos < m_writePos)
		return false;
	FillBuffer();
	return m_readPos >= m_writePos;
}
