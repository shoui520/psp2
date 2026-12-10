/*
 * SceNpMatching2: the sockets the connections to the matching servers run over.
 */

#include <skeleton.h>
#include <net/socket.h>
#include <net/epoll.h>
#include <net/resolver.h>
#include <net/inet.h>
#include <net/errno.h>
#include "np_matching2_internal.h"

/* zeroes through a pointer the compiler does not see through */
static void *(*volatile s_memset)(void *dst, int ch, SceSize len) = sceClibMemset;

inline Socket::Socket(void) : m_aborted(0), m_name(NULL), m_sock(-1), m_resolverId(-1),
	m_epollId(-1), m_state(0)
{
	s_memset(&m_addr, 0, sizeof(m_addr));
}

bool Socket::init(const char *name, void *(*allocFunc)(SceSize size),
	void *(*reallocFunc)(void *ptr, SceSize size), void (*freeFunc)(void *ptr))
{
	m_name = name;
	if (!m_allocator.init(allocFunc, reallocFunc, freeFunc))
		return false;
	return setup();
}

int Socket::poll(bool *writable, bool *readable)
{
	SceNetEpollEvent event;
	int error;
	SceNetSocklen_t len;
	int ret;

	*writable = false;
	*readable = false;
	ret = sceNetEpollWait(m_epollId, &event, 1, 0);
	if (ret < 0)
		return ret;
	if (ret <= 0)
		return 0;
	if (event.events & SCE_NET_EPOLLERR) {
		error = 0;
		len = sizeof(error);
		ret = sceNetGetsockopt(m_sock, SCE_NET_SOL_SOCKET, SCE_NET_SO_ERROR, &error, &len);
		if (ret >= 0)
			ret = error | NET_ERROR_BASE;
		return ret;
	}
	if (event.events & SCE_NET_EPOLLIN)
		*readable = true;
	if (event.events & SCE_NET_EPOLLOUT)
		*writable = true;
	return 0;
}

int Socket::connectAddress(const SceNetSockaddrIn *addr, int timeout)
{
	SceNetEpollEvent event;
	int saved;
	SceNetSocklen_t len;
	int sock;
	int ret;

	sock = m_sock;
	if (sock == -1) {
		ret = open();
		if (ret < 0)
			return ret;
		sock = m_sock;
		if (m_aborted != 0)
			return SCE_NET_ERROR_EINTR;
	}
	saved = 0;
	len = sizeof(saved);
	ret = sceNetGetsockopt(sock, SCE_NET_SOL_SOCKET, SCE_NET_SO_SNDTIMEO, &saved, &len);
	if (ret < 0)
		return ret;
	ret = sceNetSetsockopt(m_sock, SCE_NET_SOL_SOCKET, SCE_NET_SO_SNDTIMEO, &timeout,
		sizeof(timeout));
	if (ret < 0)
		return ret;
	ret = connect(addr);
	sceNetSetsockopt(m_sock, SCE_NET_SOL_SOCKET, SCE_NET_SO_SNDTIMEO, &saved, sizeof(saved));
	if (ret < 0)
		return ret;
	if (m_sock == -1) {
		ret = SCE_NET_ERROR_EBADF;
	} else if (m_epollId == -1) {
		ret = sceNetEpollCreate(m_name, 0);
		if (ret >= 0) {
			m_epollId = ret;
			s_memset(&event, 0, sizeof(event));
			event.data.fd = m_sock;
			event.events = SCE_NET_EPOLLIN | SCE_NET_EPOLLOUT;
			ret = sceNetEpollControl(m_epollId, SCE_NET_EPOLL_CTL_ADD, event.data.fd,
				&event);
		}
		if (ret < 0) {
			if (m_epollId != -1) {
				sceNetEpollDestroy(m_epollId);
				m_epollId = -1;
			}
		} else {
			ret = 0;
		}
	} else {
		ret = SCE_NET_ERROR_EEXIST;
	}
	if (ret < 0)
		return ret;
	m_state = SOCKET_STATE_CONNECTED;
	return 0;
}

int Socket::connectHost(const char *hostName, SceUShort16 port, int timeout, int retry)
{
	SceNetResolverParam param;
	int ret;

	m_addr.sin_family = SCE_NET_AF_INET;
	m_addr.sin_len = sizeof(m_addr);
	m_addr.sin_port = sceNetHtons(port);
	if (m_resolverId == -1) {
		s_memset(&param, 0, sizeof(param));
		param.allocate = resolverAlloc;
		param.free = resolverFree;
		param.user = this;
		ret = sceNetResolverCreate(m_name, &param, 0);
		if (ret >= 0) {
			sceAtomicExchange32AcqRel(&m_resolverId, ret);
			ret = 0;
		}
		if (ret < 0)
			return ret;
		if (m_aborted != 0) {
			sceNetResolverDestroy(m_resolverId);
			sceAtomicExchange32AcqRel(&m_resolverId, -1);
			return SCE_NET_ERROR_EINTR;
		}
	}
	setHostName(hostName);
	ret = sceNetResolverStartNtoa(m_resolverId, hostName, &m_addr.sin_addr, timeout, retry, 0);
	sceNetResolverDestroy(m_resolverId);
	sceAtomicExchange32AcqRel(&m_resolverId, -1);
	if (ret < 0)
		return ret;
	return connectAddress(&m_addr, timeout);
}

void Socket::term(void)
{
	SceNetId resolverId;

	if (m_epollId != -1) {
		sceNetEpollDestroy(m_epollId);
		m_epollId = -1;
	}
	if (m_sock != -1)
		close();
	resolverId = m_resolverId;
	if (resolverId != -1) {
		sceNetResolverDestroy(resolverId);
		sceAtomicExchange32AcqRel(&m_resolverId, -1);
	}
	sceAtomicExchange32AcqRel(&m_aborted, 0);
	m_state = SOCKET_STATE_CLOSED;
}

int Socket::abort(void)
{
	int ret = 0;
	int err;

	sceAtomicExchange32AcqRel(&m_aborted, 1);
	err = sceNetResolverAbort(m_resolverId, SCE_NET_RESOLVER_ABORT_FLAG_NTOA_PRESERVATION |
		SCE_NET_RESOLVER_ABORT_FLAG_ATON_PRESERVATION);
	if (err < 0)
		ret = err;
	err = sceNetSocketAbort(m_sock, SCE_NET_SOCKET_ABORT_FLAG_RCV_PRESERVATION |
		SCE_NET_SOCKET_ABORT_FLAG_SND_PRESERVATION);
	if (err < 0)
		ret = err;
	return ret;
}

void *Socket::resolverAlloc(SceSize size, SceNetId rid, const char *name, void *user)
{
	return ((Socket *)user)->m_allocator.alloc(size);
}

void Socket::resolverFree(void *ptr, SceNetId rid, const char *name, void *user)
{
	((Socket *)user)->m_allocator.free(ptr);
}

TcpSocket::TcpSocket(void)
{
}

TcpSocket::~TcpSocket()
{
	int sock = m_sock;

	if (sock != -1)
		sceNetSocketClose(sock);
}

int TcpSocket::setNoDelay(void)
{
	int on = 1;

	return sceNetSetsockopt(m_sock, SCE_NET_IPPROTO_TCP, SCE_NET_TCP_NODELAY, &on, sizeof(on));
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
	sceAtomicExchange32AcqRel(&m_sock, sock);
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
	sceAtomicExchange32AcqRel(&m_sock, -1);
	m_state = SOCKET_STATE_CLOSED;
	return ret;
}

SslSocket::SslSocket(void)
{
	m_ssl = NULL;
}

SslSocket::~SslSocket()
{
	if (m_ssl != NULL) {
		npMatching2SslTerm(m_ssl);
		m_allocator.free(m_ssl);
	}
}

int SslSocket::send(const void *buf, SceSize len)
{
	return npMatching2SslWrite(m_ssl, buf, len);
}

int SslSocket::recv(void *buf, SceSize len)
{
	return npMatching2SslRead(m_ssl, buf, len);
}

bool SslSocket::setup(void)
{
	if (m_ssl != NULL)
		return true;
	m_ssl = (struct NpMatching2SslSession *)m_allocator.alloc(sizeof(*m_ssl));
	if (m_ssl != NULL)
		s_memset(m_ssl, 0, sizeof(*m_ssl));
	return m_ssl != NULL;
}

int SslSocket::connect(const SceNetSockaddrIn *addr)
{
	int ret;

	if (m_ssl == NULL)
		return -1;
	ret = sceNetConnect(m_sock, (const SceNetSockaddr *)addr, sizeof(*addr));
	if (ret < 0)
		return ret;
	m_ssl->verify.sslFlags = SCE_HTTPS_FLAG_SERVER_VERIFY | SCE_HTTPS_FLAG_CN_CHECK |
		SCE_HTTPS_FLAG_KNOWN_CA_CHECK | SSL_FLAG_CA_SEARCH | SSL_FLAG_SYSTEM_CA_ONLY;
	m_ssl->verify.userArg = NULL;
	m_ssl->verify.alloc = allocCallback;
	m_ssl->verify.allocatorArg = this;
	m_ssl->verify.realloc = reallocCallback;
	m_ssl->verify.free = freeCallback;
	m_ssl->verify.sslError = &m_ssl->sslError;
	m_ssl->verify.sslErrorDetail = &m_ssl->sslErrorDetail;
	m_ssl->verify.callback = NULL;
	ret = npMatching2SslConnect(m_ssl, m_sock);
	if (ret >= 0)
		return 0;
	sceNetSocketClose(m_sock);
	sceAtomicExchange32AcqRel(&m_sock, -1);
	m_state = SOCKET_STATE_CLOSED;
	return ret;
}

int SslSocket::close(void)
{
	int ret;

	npMatching2SslTerm(m_ssl);
	ret = sceNetSocketClose(m_sock);
	sceAtomicExchange32AcqRel(&m_sock, -1);
	m_state = SOCKET_STATE_CLOSED;
	return ret;
}

void SslSocket::setHostName(const char *hostName)
{
	m_ssl->verify.hostName = hostName;
}

void *SslSocket::allocCallback(void *arg, SceSize size)
{
	return ((SslSocket *)arg)->m_allocator.alloc(size);
}

void *SslSocket::reallocCallback(void *arg, void *ptr, SceSize size)
{
	return ((SslSocket *)arg)->m_allocator.realloc(ptr, size);
}

void SslSocket::freeCallback(void *arg, void *ptr)
{
	((SslSocket *)arg)->m_allocator.free(ptr);
}
