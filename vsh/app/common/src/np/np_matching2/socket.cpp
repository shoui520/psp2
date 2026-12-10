/*
 * SceNpMatching2: the sockets the connections to the matching servers run over.
 */

#include <skeleton.h>
#include <net/socket.h>
#include "np_matching2_internal.h"

bool Socket::init(const char *name, void *(*allocFunc)(SceSize size),
	void *(*reallocFunc)(void *ptr, SceSize size), void (*freeFunc)(void *ptr))
{
	m_name = name;
	if (!m_allocator.init(allocFunc, reallocFunc, freeFunc))
		return false;
	return setup();
}

int TcpSocket::send(const void *buf, SceSize len)
{
	return sceNetSend(m_sock, buf, len, 0);
}

int TcpSocket::recv(void *buf, SceSize len)
{
	return sceNetRecv(m_sock, buf, len, SCE_NET_MSG_DONTWAIT);
}

bool TcpSocket::setup(void)
{
	return true;
}

int TcpSocket::open(void)
{
	int sock;

	sock = sceNetSocket(m_name, SCE_NET_AF_INET, SCE_NET_SOCK_STREAM, 0);
	if (sock < 0)
		return sock;
	sceAtomicStore32AcqRel(&m_sock, sock);
	return 0;
}

int TcpSocket::connect(const SceNetSockaddrIn *addr)
{
	int ret;

	ret = sceNetConnect(m_sock, (const SceNetSockaddr *)addr, sizeof(*addr));
	if (ret < 0)
		return ret;
	return 0;
}

int TcpSocket::close(void)
{
	int ret;

	ret = sceNetSocketClose(m_sock);
	sceAtomicStore32AcqRel(&m_sock, -1);
	m_state = 0;
	return ret;
}

SslSocket::SslSocket(void)
{
	m_ssl = NULL;
}

/* PLACEHOLDER: the SSL session is not written yet */
SslSocket::~SslSocket()
{
}
