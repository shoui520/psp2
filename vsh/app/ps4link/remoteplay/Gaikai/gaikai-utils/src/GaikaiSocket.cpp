#include "GaikaiSocket.h"
#include "GaikaiSocketVita.h"
#include "GaikaiLog.h"
#include "gaikai-player.h"

#include <string.h>

void SetSocketBindPort(unsigned short port);

void SetBindPort(unsigned short port)
{
	SetSocketBindPort(port);
}

GaikaiSocket::GaikaiSocket()
	: m_timeoutMs(1000)
	, m_reuseAddress(false)
	, m_dontFragment(false)
	, m_noDelay(false)
	, m_abortEvent(false, NULL)
	, m_stopwatch(GaikaiTimer::UNIT_MILLISECONDS)
	, m_readBuffer(NULL)
	, m_readPtr(NULL)
	, m_readAvailable(0)
	, m_readEnd(0)
{
}

GaikaiSocket::~GaikaiSocket()
{
	delete[] m_readBuffer;
	m_readBuffer = NULL;
}

GaikaiSocket *GaikaiSocket::create()
{
	return new GaikaiSocketVita();
}

int GaikaiSocket::getDefaultError()
{
	return -1;
}

std::string GaikaiSocket::ipToString(const IpAddress &addr)
{
	return GaikaiSocketVita::ipToStringVita(addr);
}

int GaikaiSocket::connect(const std::string &host, unsigned short port, int protocol, int family)
{
	(void)host;
	(void)port;
	(void)protocol;
	(void)family;
	return -1;
}

GaikaiSocket *GaikaiSocket::accept()
{
	return NULL;
}

void GaikaiSocket::close()
{
	m_readAvailable = 0;
}

int GaikaiSocket::listen(const std::string &host, unsigned short port, int protocol, int backlog, int family)
{
	(void)host;
	(void)port;
	(void)protocol;
	(void)backlog;
	(void)family;
	return -1;
}

int GaikaiSocket::receive(void *buf, size_t size)
{
	(void)buf;
	(void)size;
	return -1;
}

int GaikaiSocket::receiveFrom(void *buf, size_t size, IpAddress *addr, unsigned short *port)
{
	(void)buf;
	(void)size;
	(void)addr;
	(void)port;
	return -1;
}

int GaikaiSocket::fillReadBuffer()
{
	int got = receive(m_readPtr + m_readAvailable, 0x10000 - m_readEnd);
	if (got > 0) {
		m_readAvailable += got;
		m_readEnd += got;
	}
	return got;
}

int GaikaiSocket::readExact(void *buf, size_t size, int timeoutMs)
{
	if (buf == NULL || size > 0x10000) {
		return -1;
	}
	if (!isOpen()) {
		if (m_readAvailable != 0) {
			m_readAvailable = 0;
		}
		return -1;
	}
	if (m_readBuffer == NULL) {
		m_readBuffer = new char[0x10000];
		m_readPtr = m_readBuffer;
	}
	if (timeoutMs >= 0) {
		m_stopwatch.m_timer.reset();
	}
	double remaining = (double)timeoutMs;
	int savedTimeout = m_timeoutMs;
	if (m_readEnd + size - m_readAvailable > 0x10000) {
		memmove(m_readBuffer, m_readPtr, m_readAvailable);
		m_readPtr = m_readBuffer;
		m_readEnd = m_readAvailable;
	}
	while (m_readAvailable < size) {
		double dt = m_stopwatch.m_timer.elapsed();
		if (dt <= remaining) {
			remaining -= dt;
		}
		if (timeoutMs >= 0 && remaining < (double)savedTimeout) {
			setTimeout((int)remaining);
		}
		int got = fillReadBuffer();
		setTimeout(savedTimeout);
		if (got < 0 && got != -6) {
			return got;
		}
		if (m_abortEvent) {
			m_abortEvent.reset();
			return -1;
		}
		if (m_readAvailable < size && timeoutMs >= 0) {
			if (m_stopwatch.elapsed() >= (double)timeoutMs) {
				return 0;
			}
		}
	}
	memcpy(buf, m_readPtr, size);
	m_readPtr += size;
	m_readAvailable -= size;
	return (int)size;
}

void GaikaiSocket::abort()
{
	m_abortEvent.set();
}

int GaikaiSocket::send(const void *buf, size_t size)
{
	(void)buf;
	(void)size;
	return -1;
}

int GaikaiSocket::sendTo(const void *buf, size_t size, const IpAddress &addr, unsigned short port)
{
	(void)buf;
	(void)size;
	(void)addr;
	(void)port;
	return -1;
}

int GaikaiSocket::sendBuffers(const NetBuffer &buf, const IpAddress &addr, unsigned short port)
{
	(void)buf;
	(void)addr;
	(void)port;
	return -1;
}

void GaikaiSocket::setTimeout(int timeoutMs)
{
	m_timeoutMs = timeoutMs;
}

void GaikaiSocket::setReuseAddress(bool reuse)
{
	m_reuseAddress = reuse;
}

void GaikaiSocket::setDontFragment(bool df)
{
	m_dontFragment = df;
}

int GaikaiSocket::setReceiveBufferSize(int size)
{
	(void)size;
	return -1;
}

void GaikaiSocket::setNoDelay(bool noDelay)
{
	m_noDelay = noDelay;
}

std::string GaikaiSocket::getLocalIpString()
{
	return "";
}

bool GaikaiSocket::getLocalIp(IpAddress &addr)
{
	(void)addr;
	return false;
}

unsigned short GaikaiSocket::getLocalPort()
{
	return 0;
}

std::string GaikaiSocket::getRemoteIpString()
{
	return "";
}

bool GaikaiSocket::getRemoteIp(IpAddress &addr)
{
	(void)addr;
	return false;
}

unsigned short GaikaiSocket::getRemotePort()
{
	return 0;
}

std::string GaikaiSocket::getMacAddress()
{
	return "";
}

bool GaikaiSocket::isOpen()
{
	return false;
}

std::string GaikaiSocket::getInterfaceName()
{
	return "";
}

int GaikaiSocket::getLastError()
{
	return 0;
}

std::string GaikaiSocket::getHostName()
{
	return "";
}

std::string GaikaiSocket::resolveHost(const std::string &host)
{
	(void)host;
	return "";
}

GaikaiLog *GaikaiSocket::getLogger()
{
	static GaikaiLog *s_logger = GaikaiLog::getLogger(GaikaiLog::CATEGORY_SOCKET);
	return s_logger;
}

void gk_socket_stub_a()
{
	gk_socket_stub_a();
}

void gk_socket_stub_b()
{
	gk_socket_stub_b();
}
