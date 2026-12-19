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
	int result = 0;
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
		int readPos = m_readPos + total;
		rOff = readPos & m_bufMask;
		wOff = m_writePos & m_bufMask;
		m_readPos = readPos;
		result = total;
	}
	if (rOff < wOff) {
		int rem = wOff - rOff;
		int written = 0;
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
		result = written;
	}
	return result;
}

__attribute__((always_inline)) BufferedOutputStream::~BufferedOutputStream()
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
	if (rem > 0) {
		const char *src = buffer + offset;
		do {
			int readPos = m_readPos;
			int bufSize = m_bufSize;
			int writePos = m_writePos;
			if (writePos == readPos + bufSize) {
				int err = FlushBuffer();
				if (err < 0)
					return err;
				if (m_writePos == m_readPos + m_bufSize)
					return total;
			} else {
				int wOff = writePos & m_bufMask;
				int rOff = readPos & m_bufMask;
				char *dst = m_buffer + wOff;
				const char *data = src + total;
				if (wOff < rOff) {
					int chunk = rem;
					if (rOff - wOff <= chunk)
						chunk = rOff - wOff;
					email_memcpy(dst, data, chunk);
					bool autoFlush = m_autoFlush;
					total += chunk;
					m_writePos += chunk;
					rem -= chunk;
					if (autoFlush) {
						int err = FlushBuffer();
						if (err < 0)
							return err;
					}
				} else {
					int chunk = rem;
					if (bufSize - wOff <= chunk)
						chunk = bufSize - wOff;
					email_memcpy(dst, data, chunk);
					bool autoFlush = m_autoFlush;
					total += chunk;
					m_writePos += chunk;
					rem -= chunk;
					if (autoFlush) {
						int err = FlushBuffer();
						if (err < 0)
							return err;
					}
				}
			}
		} while (rem > 0);
	}
	return total;
}
