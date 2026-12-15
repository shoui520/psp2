#define sceNetShowIfconfig sceNetShowIfconfig_sdk
#include "NetBuffer.h"
#undef sceNetShowIfconfig

extern "C" int sceNetShowIfconfig(void *buf, int num);

int gkNetShowIfconfig(void *buf, int num)
{
	return sceNetShowIfconfig(buf, num);
}

NetBuffer::NetBuffer()
	: m_totalSize(0)
{
}

NetBuffer::~NetBuffer()
{
}

void NetBuffer::append(void *data, size_t size)
{
	SceNetIovec iov;
	iov.iov_base = data;
	iov.iov_len = size;
	m_iovecs.push_back(iov);
	m_totalSize += size;
}

void NetBuffer::append(const NetBuffer &other)
{
	m_iovecs.reserve(m_iovecs.size() + other.m_iovecs.size());
	m_iovecs.insert(m_iovecs.end(), other.m_iovecs.begin(), other.m_iovecs.end());
	m_totalSize += other.m_totalSize;
}

size_t NetBuffer::getBufferCount() const
{
	return m_iovecs.size();
}

void *NetBuffer::getBuffer(size_t index) const
{
	if (index < m_iovecs.size()) {
		return m_iovecs[index].iov_base;
	}
	return NULL;
}

size_t NetBuffer::getBufferSize(size_t index) const
{
	if (index < m_iovecs.size()) {
		return m_iovecs[index].iov_len;
	}
	return 0;
}

void NetBuffer::truncate(size_t count)
{
	if (count < m_iovecs.size()) {
		m_iovecs.resize(count);
		m_totalSize = 0;
		for (std::vector<SceNetIovec>::iterator it = m_iovecs.begin(); it != m_iovecs.end(); ++it) {
			m_totalSize += it->iov_len;
		}
	}
}
