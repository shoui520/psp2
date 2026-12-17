#include "ResponseBufferStream.h"
#include "../IbisMailEngine/PRXMain.h"

static const int kResponseBufferSize = 0x20000;
static const int kResponseBufferMask = 0x1FFFF;

ResponseBufferStream::ResponseBufferStream()
	: m_mutex(NULL)
	, m_buffer(NULL)
	, m_size(0)
	, m_writePos(0)
	, m_readPos(0)
{
	m_mutex = new IbisMutex("SceEmailEngineResponseBufferStream");
}

ResponseBufferStream::~ResponseBufferStream()
{
	{
		IbisScopedLock lock(m_mutex);
		if (m_buffer) {
			delete m_buffer;
			m_buffer = NULL;
		}
		m_size = 0;
		m_writePos = 0;
		m_readPos = 0;
	}
	if (m_mutex) {
		delete m_mutex;
		m_mutex = NULL;
	}
}

int ResponseBufferStream::Init()
{
	IbisScopedLock lock(m_mutex);
	m_buffer = static_cast<char *>(emailMalloc(kResponseBufferSize));
	if (!m_buffer)
		return static_cast<int>(0x80106A04u);
	return 0;
}

__attribute__((noinline)) int ResponseBufferStream::WriteInternal(const char *data, int length)
{
	int rem;
	if (m_writePos + length > kResponseBufferSize) {
		int first = kResponseBufferSize - m_writePos;
		rem = length - first;
		email_memcpy(m_buffer + m_writePos, data, first);
		m_writePos = (m_writePos + first) & kResponseBufferMask;
		email_memcpy(m_buffer + m_writePos, data + first, rem);
	} else {
		email_memcpy(m_buffer + m_writePos, data, length);
		rem = length;
	}
	m_writePos = (m_writePos + rem) & kResponseBufferMask;
	m_size += length;
	return length;
}

int ResponseBufferStream::GetFreeSpace() const
{
	IbisScopedLock lock(m_mutex);
	return kResponseBufferSize - m_size;
}

int ResponseBufferStream::Write(const char *data, int length)
{
	if (!data || length <= 0)
		return 0;
	IbisScopedLock lock(m_mutex);
	if (GetFreeSpace() < length)
		return 0;
	return WriteInternal(data, length);
}

__attribute__((noinline)) int ResponseBufferStream::ReadInternal(char *dst, int length)
{
	int rem;
	if (m_readPos + length > kResponseBufferSize) {
		int first = kResponseBufferSize - m_readPos;
		rem = length - first;
		email_memcpy(dst, m_buffer + m_readPos, first);
		email_memset(m_buffer + m_readPos, 0, first);
		m_readPos = (m_readPos + first) & kResponseBufferMask;
		email_memcpy(dst + first, m_buffer + m_readPos, rem);
		email_memset(m_buffer + m_readPos, 0, rem);
	} else {
		email_memcpy(dst, m_buffer + m_readPos, length);
		email_memset(m_buffer + m_readPos, 0, length);
		rem = length;
	}
	m_readPos = (m_readPos + rem) & kResponseBufferMask;
	m_size -= length;
	return length;
}

int ResponseBufferStream::Read(char *dst, int length)
{
	if (!dst || length <= 0)
		return 0;
	IbisScopedLock lock(m_mutex);
	int count = length;
	if (m_size < count)
		count = m_size;
	return ReadInternal(dst, count);
}

int ResponseBufferStream::GetAvailable() const
{
	IbisScopedLock lock(m_mutex);
	return m_size;
}

int ResponseBufferStream::GetLineLength() const
{
	IbisScopedLock lock(m_mutex);
	if (m_size <= 0)
		return 0;
	int pos = m_readPos;
	for (int i = 0; i < m_size; ++i) {
		if (m_buffer[pos & kResponseBufferMask] == '\n')
			return i + 1;
		++pos;
	}
	return 0;
}

void ResponseBufferStream::Reset()
{
	IbisScopedLock lock(m_mutex);
	m_size = 0;
	m_writePos = 0;
	m_readPos = 0;
}
