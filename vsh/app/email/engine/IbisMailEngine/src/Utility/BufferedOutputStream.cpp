#include "BufferedOutputStream.h"
#include "../IbisMailEngine/PRXMain.h"

BufferedOutputStream::BufferedOutputStream(IbisOutputStream *stream, bool autoFlush)
	: m_stream(stream)
	, m_buffer(NULL)
	, m_bufSize(0)
	, m_bufMask(0)
	, m_readPos(0)
	, m_writePos(0)
	, m_autoFlush(autoFlush)
{
	for (int shift = 15; shift > 5; --shift) {
		int size = 1 << shift;
		m_buffer = static_cast<char *>(emailMemalign(0x40, size));
		m_bufSize = size;
		m_bufMask = ~((~0u >> shift) << shift);
		if (m_buffer)
			break;
	}
}

__attribute__((noinline)) int BufferedOutputStream::FlushBuffer()
{
	if (!m_buffer)
		return 0;
	if (m_readPos == m_writePos)
		return 0;
	int rOff = m_readPos & m_bufMask;
	int wOff = m_writePos & m_bufMask;
	int written = 0;
	if (rOff >= wOff) {
		int rem = m_bufSize - rOff;
		int total = 0;
		while (rem > 0) {
			int n = m_stream->Write(m_buffer, rOff, rem - total);
			if (n == 0)
				break;
			if (n < 0)
				return n;
			rem -= n;
			total += n;
		}
		if (total < 0)
			return total;
		m_readPos += total;
		rOff = m_readPos & m_bufMask;
		wOff = m_writePos & m_bufMask;
	}
	if (rOff < wOff) {
		int rem = wOff - rOff;
		while (rem > 0) {
			int n = m_stream->Write(m_buffer, rOff, rem - written);
			if (n == 0)
				break;
			if (n < 0)
				return n;
			rem -= n;
			written += n;
		}
		if (written >= 0)
			m_readPos += written;
	}
	return written;
}

BufferedOutputStream::~BufferedOutputStream()
{
	while (m_writePos > m_readPos) {
		if (FlushBuffer() < 0)
			break;
	}
	if (m_stream)
		delete m_stream;
	emailFree(m_buffer);
	m_autoFlush = false;
	m_buffer = NULL;
	m_bufSize = 0;
	m_bufMask = 0;
	m_readPos = 0;
	m_writePos = 0;
}

void BufferedOutputStream::Close()
{
	while (m_writePos > m_readPos) {
		if (FlushBuffer() < 0)
			break;
	}
	m_stream->Close();
}

int BufferedOutputStream::Write(const char *buffer, int offset, int length)
{
	if (!m_buffer) {
		int n = m_stream->Write(buffer, offset, length);
		if (n >= 0 && m_autoFlush) {
			int err = FlushBuffer();
			if (err < 0)
				return err;
		}
		return n;
	}
	int total = 0;
	int rem = length;
	while (rem > 0) {
		if (m_writePos == m_readPos + m_bufSize) {
			int err = FlushBuffer();
			if (err < 0)
				return err;
			if (m_writePos == m_readPos + m_bufSize)
				return total;
		} else {
			int wOff = m_writePos & m_bufMask;
			int rOff = m_readPos & m_bufMask;
			int chunk;
			if (wOff < rOff) {
				chunk = rOff - wOff;
				if (chunk > rem)
					chunk = rem;
				email_memcpy(m_buffer + wOff, buffer + offset + total, chunk);
			} else {
				chunk = m_bufSize - wOff;
				if (chunk > rem)
					chunk = rem;
				email_memcpy(m_buffer + wOff, buffer + offset + total, chunk);
			}
			total += chunk;
			m_writePos += chunk;
			rem -= chunk;
			if (m_autoFlush) {
				int err = FlushBuffer();
				if (err < 0)
					return err;
			}
		}
	}
	return total;
}
