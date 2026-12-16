#include "IpcChannel.h"

IpcChannel::IpcChannel(const char *name, bool isServer, bool nonBlocking)
	: m_impl(0)
{
	(void)name;
	(void)isServer;
	(void)nonBlocking;
}

IpcChannel::~IpcChannel()
{
	if (m_impl != 0)
		delete m_impl;
	m_impl = 0;
}

bool IpcChannel::open(int *timeoutMs)
{
	if (m_impl != 0)
		return m_impl->open(timeoutMs);
	return false;
}

bool IpcChannel::connect(int timeoutMs)
{
	if (m_impl != 0)
		return m_impl->connect(timeoutMs);
	return false;
}

bool IpcChannel::read(std::string &out, int *timeoutMs)
{
	if (m_impl != 0)
		return m_impl->read(out, timeoutMs);
	return false;
}

bool IpcChannel::readRaw(void *buf, size_t size, int *timeoutMs)
{
	if (m_impl != 0)
		return m_impl->readRaw(buf, size, timeoutMs);
	return false;
}

bool IpcChannel::write(const void *data, size_t size, int *timeoutMs)
{
	if (m_impl != 0)
		return m_impl->write(data, size, timeoutMs);
	return false;
}

bool IpcChannel::close()
{
	if (m_impl != 0)
		return m_impl->close();
	return false;
}

void IpcChannel::cancel()
{
	if (m_impl != 0)
		m_impl->cancel();
}
