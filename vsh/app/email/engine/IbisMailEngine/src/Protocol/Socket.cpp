#include "Socket.h"
#include "../Utility/System.h"
#include "../Utility/Thread.h"
#include "../IbisMailEngine/PRXMain.h"
#include <net/socket.h>
#include <net/resolver.h>
#include <net/inet.h>

IbisSocket::IbisSocket(SocketEventListener *listener)
{
	m_listener = listener;
	m_socket = -1;
	m_resolver = -1;
	m_lastWasSend = false;
	m_aborted = false;
	m_host = NULL;
	m_port = 0;
	m_inputStream = NULL;
	m_outputStream = NULL;
	m_mutex = new IbisMutex("SceEmailEngineSocket");
	m_sendCount = 0;
	m_closing = false;
}

__attribute__((noinline)) int IbisSocket::CloseInternal()
{
	IbisScopedLock lock(m_mutex);
	int err = 0;
	m_closing = true;
	if (m_socket >= 0) {
		err = sceNetSocketClose(m_socket);
		m_socket = -1;
	}
	SceInt64 start = IbisSystem::GetProcessTimeMillis();
	while (m_sendCount > 0) {
		if (IbisSystem::GetProcessTimeMillis() - start > 5000)
			break;
		IbisThread::Sleep(10);
	}
	if (m_inputStream) {
		m_inputStream->Close();
		if (m_inputStream) {
			delete m_inputStream;
			m_inputStream = NULL;
		}
	}
	if (m_outputStream) {
		m_outputStream->Close();
		if (m_outputStream) {
			delete m_outputStream;
			m_outputStream = NULL;
		}
	}
	if (m_resolver >= 0) {
		sceNetResolverDestroy(m_resolver);
		m_resolver = -1;
	}
	if (m_host) {
		delete m_host;
		m_host = NULL;
	}
	m_port = 0;
	m_closing = false;
	return err;
}

int IbisSocket::Close()
{
	IbisScopedLock lock(m_mutex);
	m_aborted = false;
	return CloseInternal();
}

IbisSocket::~IbisSocket()
{
	{
		IbisScopedLock lock(m_mutex);
		m_aborted = false;
		CloseInternal();
	}
	if (m_mutex) {
		delete m_mutex;
		m_mutex = NULL;
	}
	if (m_host) {
		delete m_host;
		m_host = NULL;
	}
}

__attribute__((noinline)) int IbisSocket::ResolveAddress(SceNetSockaddrIn *addr, const char *host,
							 int port, int vport)
{
	if (!addr)
		return static_cast<int>(0x80106701u);

	addr->sin_len = sizeof(SceNetSockaddrIn);
	addr->sin_family = SCE_NET_AF_INET;

	int rc = sceNetInetPton(SCE_NET_AF_INET, host, &addr->sin_addr);
	if (rc < 0)
		return rc;
	if (rc == 0) {
		int resolveErr;
		if (m_aborted) {
			resolveErr = static_cast<int>(0x80106A02u);
		} else {
			resolveErr = 0;
			int ntoaErr = sceNetResolverStartNtoa(m_resolver, host, &addr->sin_addr,
							      m_resolverTimeout, m_resolverRetry, 0);
			if (ntoaErr < 0)
				resolveErr = ntoaErr;
		}
		if (resolveErr < 0)
			return resolveErr;
	}

	addr->sin_port = sceNetHtons(static_cast<SceNetInPort_t>(port));
	addr->sin_vport = sceNetHtons(static_cast<SceNetInPort_t>(vport));
	return 0;
}

__attribute__((noinline)) int IbisSocket::CreateSocket()
{
	int s = sceNetSocket("SceEmail", SCE_NET_AF_INET, SCE_NET_SOCK_STREAM, 0);
	if (s < 0)
		return s;

	int nbio = 0;
	int err = sceNetSetsockopt(s, SCE_NET_SOL_SOCKET, SCE_NET_SO_NBIO, &nbio, sizeof(nbio));
	if (err >= 0) {
		int timeout;
		if (m_recvTimeout == 0 ||
		    (timeout = m_recvTimeout,
		     (err = sceNetSetsockopt(s, SCE_NET_SOL_SOCKET, SCE_NET_SO_RCVTIMEO, &timeout, sizeof(timeout))) >= 0)) {
			timeout = m_sendTimeout;
			err = sceNetSetsockopt(s, SCE_NET_SOL_SOCKET, SCE_NET_SO_SNDTIMEO, &timeout, sizeof(timeout));
			if (err >= 0)
				return s;
		}
	}

	if (s >= 0)
		sceNetSocketClose(s);
	return err;
}

int IbisSocket::Connect(const char *host, int port)
{
	IbisScopedLock lock(m_mutex);

	if (m_listener)
		m_listener->OnSocketEvent(0);

	int err = CreateSocket();
	if (err >= 0) {
		m_socket = err;
		err = sceNetResolverCreate("SceEmail", NULL, 0);
		if (err >= 0) {
			m_resolver = err;
			if (m_aborted) {
				err = static_cast<int>(0x80106A02u);
			} else {
				if (m_listener)
					m_listener->OnSocketEvent(1);

				SceNetSockaddrIn addr;
				email_memset(&addr, 0, sizeof(addr));
				err = ResolveAddress(&addr, host, port, 0);
				if (err >= 0) {
					err = sceNetConnect(m_socket, reinterpret_cast<const SceNetSockaddr *>(&addr), sizeof(addr));
					if (err >= 0) {
						m_host = new StringBase(host);
						m_port = port;
						m_lastWasSend = true;
						m_inputStream = new SocketInputStream(this);
						m_outputStream = new SocketOutputStream(this);
						return 0;
					}
				}
			}
		}
	}

	if (m_socket >= 0) {
		sceNetSocketClose(m_socket);
		m_socket = -1;
	}
	if (m_resolver >= 0) {
		sceNetResolverDestroy(m_resolver);
		m_resolver = -1;
	}
	return err;
}

int IbisSocket::Abort()
{
	m_aborted = true;
	if (m_socket >= 0)
		sceNetSocketAbort(m_socket, SCE_NET_SOCKET_ABORT_FLAG_RCV_PRESERVATION | SCE_NET_SOCKET_ABORT_FLAG_SND_PRESERVATION);
	if (m_resolver >= 0)
		sceNetResolverAbort(m_resolver, SCE_NET_RESOLVER_ABORT_FLAG_NTOA_PRESERVATION);
	return 0;
}

SocketInputStream *IbisSocket::GetInputStream()
{
	return m_inputStream;
}

SocketOutputStream *IbisSocket::GetOutputStream()
{
	return m_outputStream;
}

void IbisSocket::BeginSend()
{
	IbisScopedLock lock(m_mutex);
	++m_sendCount;
}

void IbisSocket::EndSend()
{
	IbisScopedLock lock(m_mutex);
	--m_sendCount;
}

bool IbisSocket::IsClosing() const
{
	return m_closing;
}

void IbisSocket::SetRecvTimeout(int timeout)
{
	m_recvTimeout = timeout;
}

void IbisSocket::SetSendTimeout(int timeout)
{
	m_sendTimeout = timeout;
}

void IbisSocket::SetResolverTimeout(int timeout, int retry)
{
	m_resolverTimeout = timeout;
	m_resolverRetry = retry;
}

int IbisSocket::Recv(char *buffer, int offset, unsigned int length)
{
	if (m_lastWasSend)
		m_lastWasSend = false;
	return sceNetRecv(m_socket, buffer + offset, length, 0);
}

__attribute__((noinline)) int IbisSocket::RecvPlain(char *buffer, int offset, unsigned int length)
{
	if (m_lastWasSend)
		m_lastWasSend = false;
	return sceNetRecv(m_socket, buffer + offset, length, 0);
}

int IbisSocket::Send(const char *buffer, int offset, unsigned int length)
{
	m_lastWasSend = true;
	return sceNetSend(m_socket, buffer + offset, length, 0);
}

__attribute__((noinline)) int IbisSocket::SendPlain(const char *buffer, int offset, unsigned int length)
{
	m_lastWasSend = true;
	return sceNetSend(m_socket, buffer + offset, length, 0);
}

__attribute__((noinline)) SocketInputStream::SocketInputStream(IbisSocket *socket)
	: m_socket(socket)
{
}

void SocketInputStream::Close()
{
	m_socket = NULL;
}

SocketInputStream::~SocketInputStream()
{
	m_socket = NULL;
}

int SocketInputStream::Read(char *buffer, int offset, int length)
{
	IbisScopedLock lock(m_mutex);
	if (!buffer)
		return 0;
	if (!m_socket)
		return 0;
	return m_socket->Recv(buffer, offset, static_cast<unsigned int>(length));
}

int SocketInputStream::Read(char *buffer, int offset, unsigned int length, bool plain)
{
	IbisScopedLock lock(m_mutex);
	if (!buffer)
		return 0;
	if (!m_socket)
		return 0;
	if (plain)
		return m_socket->RecvPlain(buffer, offset, length);
	return m_socket->Recv(buffer, offset, length);
}

__attribute__((noinline)) SocketOutputStream::SocketOutputStream(IbisSocket *socket)
	: m_socket(socket)
{
}

void SocketOutputStream::Close()
{
	m_socket = NULL;
}

SocketOutputStream::~SocketOutputStream()
{
	m_socket = NULL;
}

__attribute__((noinline)) int SocketOutputStream::Write(const char *buffer, int offset, unsigned int length, bool plain)
{
	IbisScopedLock lock(m_mutex);
	if (!m_socket)
		return 0;
	if (plain)
		return m_socket->SendPlain(buffer, offset, length);
	return m_socket->Send(buffer, offset, length);
}

int SocketOutputStream::Write(const char *buffer, int offset, int length)
{
	return Write(buffer, offset, static_cast<unsigned int>(length), false);
}
