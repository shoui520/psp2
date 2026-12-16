#include "GaikaiSocketVita.h"
#include "GaikaiLog.h"

#include <libnetctl.h>
#include <stdio.h>
#include <string.h>
#include <sstream>

static unsigned short s_socketBindPort = 0;
static SceNetEpollEvent s_epollEvents[9];

static const int s_protocols[4] = { 6, 17, 6, 17 };
static const int s_sockTypes[4] = { 1, 2, 1, 6 };
static const char *const s_sockNames[4] = { "tcp", "udp", "tcp", "udp_p2p" };

void SetSocketBindPort(unsigned short port)
{
	s_socketBindPort = port;
}

GaikaiSocketVita::GaikaiSocketVita()
	: m_protocol(0)
	, m_addrLen(sizeof(SceNetSockaddrIn))
	, m_socket(-1)
	, m_epollId(-1)
	, m_connected(false)
{
	memset(&m_addr, 0, sizeof(m_addr));
	setTimeout(m_timeoutMs);
}

GaikaiSocketVita::~GaikaiSocketVita()
{
	GaikaiSocketVita::close();
}

void GaikaiSocketVita::close()
{
	if (m_socket != -1) {
		sceNetShutdown(m_socket, 2);
		sceNetSocketClose(m_socket);
		m_socket = -1;
		GaikaiSocket::close();
	}
	if (m_epollId >= 0) {
		sceNetEpollDestroy(m_epollId);
		m_epollId = -1;
	}
}

int GaikaiSocketVita::resolveAddress(const char *host, unsigned short port, int unused, SceNetSockaddrIn *outAddr)
{
	(void)unused;
	memset(outAddr, 0, 4);
	outAddr->sin_len = 4;
	outAddr->sin_port = sceNetHtons(port);
	outAddr->sin_family = SCE_NET_AF_INET;

	int ret = sceNetInetPton(SCE_NET_AF_INET, host, &outAddr->sin_addr);
	if (ret != 0) {
		if (ret < 0) {
			getLogger()->error("sceNetInetPton() failed (0x%x errno=%d)\n", ret, *sceNetErrnoLoc());
			return -4;
		}
		return 0;
	}

	int rid = sceNetResolverCreate("resolver", NULL, 0);
	if (rid < 0) {
		getLogger()->error("sceNetResolverCreate() failed (0x%x errno=%d)\n", rid, *sceNetErrnoLoc());
		return -4;
	}
	int started = sceNetResolverStartNtoa(rid, host, &outAddr->sin_addr, 3000000, 1, 0);
	if (started < 0) {
		getLogger()->error("sceNetResolverStartNtoa() failed (0x%x errno=%d)\n", started, *sceNetErrnoLoc());
		sceNetResolverDestroy(rid);
		return -4;
	}
	if (sceNetResolverDestroy(rid) < 0) {
		getLogger()->error("sceNetResolverDestroy() failed (0x%x errno=%d)\n", rid, *sceNetErrnoLoc());
		return -4;
	}
	return 0;
}

int GaikaiSocketVita::connect(const std::string &host, unsigned short port, int protocol, int family)
{
	if (family == 1) {
		return -1;
	}

	int tableIdx = (s_socketBindPort != 0 ? 2 : 0) + protocol;
	const char *protoName = s_sockNames[tableIdx];
	m_protocol = s_protocols[tableIdx];
	int sockType = s_sockTypes[tableIdx];

	char name[32];
	snprintf(name, sizeof(name), "%s:p=%d:p2pp=%d", protoName, (int)port, (int)s_socketBindPort);

	if (resolveAddress(host.c_str(), port, 0, &m_addr) != 0) {
		return -4;
	}

	m_socket = sceNetSocket(name, SCE_NET_AF_INET, sockType, 0);
	if (m_socket < 0) {
		getLogger()->debug("GaikaiSocketVita::connect: sceNetSocket error[0x%08x]", m_socket);
		return -1;
	}
	if (protocol == 1) {
		setSocketDontFragment(m_socket, m_dontFragment);
	}

	m_epollId = sceNetEpollCreate(name, 0);
	if (m_epollId < 0) {
		getLogger()->error("sceNetEpollCreate() failed %s (0x%x errno=%d)\n", name, m_epollId, *sceNetErrnoLoc());
		close();
		return -1;
	}

	SceNetEpollEvent event;
	memset(&event, 0, sizeof(event));
	event.events = SCE_NET_EPOLLIN | SCE_NET_EPOLLERR | SCE_NET_EPOLLHUP;
	int epRet = sceNetEpollControl(m_epollId, SCE_NET_EPOLL_CTL_ADD, m_socket, &event);
	if (epRet < 0) {
		getLogger()->error("sceNetEpollControl(ADD) failed %s (0x%x errno=%d)\n", name, m_epollId, *sceNetErrnoLoc());
		close();
		return epRet;
	}

	if (sockType == 6) {
		SceNetSockaddrIn bindAddr;
		memset(&bindAddr, 0, sizeof(bindAddr));
		bindAddr.sin_family = SCE_NET_AF_INET;
		bindAddr.sin_port = sceNetHtons(0x0E4A);
		bindAddr.sin_vport = m_addr.sin_port;
		int bindRet = sceNetBind(m_socket, (const SceNetSockaddr *)&bindAddr, sizeof(bindAddr));
		if (bindRet < 0) {
			getLogger()->error("sceNetBind() failed %s (0x%x errno=%d)\n", name, bindRet, *sceNetErrnoLoc());
			close();
			return -5;
		}
		m_addr.sin_vport = m_addr.sin_port;
		m_addr.sin_port = sceNetHtons(s_socketBindPort);
		m_addr.sin_len = sizeof(SceNetSockaddrIn);
	}

	int connRet = sceNetConnect(m_socket, (const SceNetSockaddr *)&m_addr, sizeof(m_addr));
	if (connRet < 0) {
		getLogger()->error("sceNetConnect() failed %s (0x%x errno=%d)\n", name, connRet, *sceNetErrnoLoc());
		close();
		return -5;
	}
	m_connected = true;
	return 0;
}

GaikaiSocket *GaikaiSocketVita::accept()
{
	getLogger()->error("Accept Not supported.");
	return NULL;
}

int GaikaiSocketVita::listen(const std::string &host, unsigned short port, int protocol, int backlog, int family)
{
	(void)host;
	(void)port;
	(void)protocol;
	(void)backlog;
	(void)family;
	getLogger()->error("Listen Not supported.");
	return -1;
}

int GaikaiSocketVita::receive(void *buf, size_t size)
{
	int ret = -1;
	if (m_socket != -1) {
		setTimeout(m_timeoutMs);
		ret = sceNetEpollWait(m_epollId, s_epollEvents, 9, 1000 * m_timeoutMs);
		if (ret > 0) {
			ret = sceNetRecv(m_socket, buf, size, SCE_NET_MSG_DONTWAIT);
			if (ret == 0 && m_protocol == 6) {
				getLogger()->trace("Socket closed, no data.");
				return -7;
			}
			if (ret >= 0) {
				getLogger()->trace("Received %d bytes.", ret);
			} else {
				int err = *sceNetErrnoLoc();
				if (err == 35 || err == 40) {
					getLogger()->trace("Receive retry error.");
					return -6;
				}
				if (err == 54) {
					getLogger()->warn("Connection reset by peer.");
					return -8;
				}
			}
		}
	}
	return ret;
}

int GaikaiSocketVita::receiveFrom(void *buf, size_t size, IpAddress *addr, unsigned short *port)
{
	int ret = -1;
	if (m_socket != -1) {
		setTimeout(m_timeoutMs);
		ret = sceNetEpollWait(m_epollId, s_epollEvents, 9, 1000 * m_timeoutMs);
		if (ret > 0) {
			SceNetSockaddrIn from;
			unsigned int fromLen = sizeof(from);
			ret = sceNetRecvfrom(m_socket, buf, size, SCE_NET_MSG_DONTWAIT, (SceNetSockaddr *)&from, &fromLen);
			if (fromLen != 0 && ret >= 0) {
				*addr = IpAddress(from.sin_addr);
				if (s_socketBindPort != 0) {
					*port = from.sin_vport;
				} else {
					*port = from.sin_port;
				}
			}
			if (ret == 0 && m_protocol == 6) {
				getLogger()->trace("Socket closed, no data.");
				return -7;
			}
			if (ret >= 0) {
				getLogger()->trace("Received %d bytes.", ret);
			} else {
				int err = *sceNetErrnoLoc();
				if (err == 35 || err == 40) {
					getLogger()->trace("Receive retry error.");
					return -6;
				}
				if (err == 54) {
					getLogger()->warn("Connection reset by peer.");
					return -8;
				}
			}
		}
	}
	return ret;
}

int GaikaiSocketVita::send(const void *buf, size_t size)
{
	int ret = -1;
	if (m_socket != -1) {
		ret = sceNetSend(m_socket, buf, size, SCE_NET_MSG_DONTWAIT);
	}
	getLogger()->trace("dataSize:%u ret:%d", (unsigned int)size, ret);
	if (ret >= 0) {
		getLogger()->trace("Sent %d bytes.", ret);
		return ret;
	}
	if (*sceNetErrnoLoc() == 35) {
		return -6;
	}
	if (*sceNetErrnoLoc() == 54) {
		ret = -8;
	} else if (*sceNetErrnoLoc() == 40) {
		ret = -9;
	} else if (*sceNetErrnoLoc() == 163) {
		int errorCode = 0;
		ret = -1;
		if (sceNetCtlInetGetResult(1, &errorCode) == 0) {
			ret = (errorCode == (int)0x80412118u) ? -10 : -6;
		}
	} else {
		ret = -1;
	}
	getLogger()->error("Send failed (0x%x errno=%d)\n", ret, *sceNetErrnoLoc());
	return ret;
}

int GaikaiSocketVita::sendBuffers(const NetBuffer &buf, const IpAddress &addr, unsigned short port)
{
	if (m_socket != -1) {
		SceNetSockaddrIn dest;
		SceNetSockaddrIn *destPtr = NULL;
		unsigned int destLen = 0;
		if (!m_connected) {
			memset(&dest, 0, sizeof(dest));
			dest.sin_len = sizeof(dest);
			dest.sin_family = SCE_NET_AF_INET;
			dest.sin_port = port;
			dest.sin_addr = *(const SceNetInAddr *)addr.getAddr();
			destPtr = &dest;
			destLen = sizeof(dest);
		}
		SceNetMsghdr msg;
		memset(&msg.msg_control, 0, 12);
		msg.msg_name = destPtr;
		msg.msg_namelen = destLen;
		msg.msg_iov = const_cast<SceNetIovec *>(&buf.m_iovecs[0]);
		msg.msg_iovlen = (int)buf.m_iovecs.size();
		int ret = sceNetSendmsg(m_socket, &msg, SCE_NET_MSG_DONTWAIT);
		if (ret >= 0) {
			getLogger()->trace("Sent %d bytes.", ret);
			return ret;
		}
	}
	if (*sceNetErrnoLoc() == 35) {
		return -6;
	}
	int ret;
	if (*sceNetErrnoLoc() == 54) {
		ret = -8;
	} else if (*sceNetErrnoLoc() == 40) {
		ret = -9;
	} else if (*sceNetErrnoLoc() == 163) {
		int errorCode = 0;
		ret = -1;
		if (sceNetCtlInetGetResult(1, &errorCode) == 0) {
			ret = (errorCode == (int)0x80412118u) ? -10 : -6;
		}
	} else {
		ret = -1;
	}
	getLogger()->error("Send failed (0x%x errno=%d)\n", ret, *sceNetErrnoLoc());
	return ret;
}

int GaikaiSocketVita::setReceiveBufferSize(int size)
{
	int optval = size;
	return sceNetSetsockopt(m_socket, SCE_NET_SOL_SOCKET, SCE_NET_SO_RCVBUF, &optval, sizeof(optval));
}

std::string GaikaiSocketVita::getLocalIpString()
{
	SceNetSockInfo info;
	char dst[64];
	if (sceNetGetSockInfo(m_socket, &info, 1, 0) >= 0 &&
		sceNetInetNtop(SCE_NET_AF_INET, &info.local_adr, dst, sizeof(dst)) != NULL) {
		return std::string(dst);
	}
	return std::string("UNKNOWN");
}

bool GaikaiSocketVita::getLocalIp(IpAddress &addr)
{
	SceNetSockInfo info;
	if (sceNetGetSockInfo(m_socket, &info, 1, 0) < 0) {
		return false;
	}
	addr = info.local_adr;
	return true;
}

unsigned short GaikaiSocketVita::getLocalPort()
{
	SceNetSockInfo info;
	if (sceNetGetSockInfo(m_socket, &info, 1, 0) < 0) {
		return 0;
	}
	return sceNetNtohs(info.local_port);
}

std::string GaikaiSocketVita::getRemoteIpString()
{
	SceNetSockInfo info;
	char dst[64];
	if (sceNetGetSockInfo(m_socket, &info, 1, 0) >= 0 &&
		sceNetInetNtop(SCE_NET_AF_INET, &info.remote_adr, dst, sizeof(dst)) != NULL) {
		return std::string(dst);
	}
	return std::string("UNKNOWN");
}

bool GaikaiSocketVita::getRemoteIp(IpAddress &addr)
{
	SceNetSockInfo info;
	if (sceNetGetSockInfo(m_socket, &info, 1, 0) < 0) {
		return false;
	}
	addr = info.remote_adr;
	return true;
}

unsigned short GaikaiSocketVita::getRemotePort()
{
	SceNetSockInfo info;
	if (sceNetGetSockInfo(m_socket, &info, 1, 0) < 0) {
		return 0;
	}
	return sceNetNtohs(info.remote_port);
}

std::string GaikaiSocketVita::getMacAddress()
{
	std::string result("UNKNOWN");
	SceNetEtherAddr addr;
	char str[20];
	if (sceNetGetMacAddress(&addr, 0) == 0) {
		sceNetEtherNtostr(&addr, str, 18);
		result = str;
	}
	return result;
}

bool GaikaiSocketVita::isOpen()
{
	return m_socket != -1;
}

std::string GaikaiSocketVita::getLastErrorString()
{
	int err = *sceNetErrnoLoc();
	std::stringstream ss;
	ss << err << ": " << strerror(err);
	return ss.str();
}

int GaikaiSocketVita::getLastError()
{
	return *sceNetErrnoLoc();
}

std::string GaikaiSocketVita::resolveHost(const std::string &host)
{
	SceNetSockaddrIn addr;
	char dst[16];
	if (resolveAddress(host.c_str(), 0, 0, &addr) == 0 &&
		sceNetInetNtop(SCE_NET_AF_INET, &addr.sin_addr, dst, sizeof(dst)) != NULL) {
		return std::string(dst);
	}
	return std::string("");
}

bool GaikaiSocketVita::setSocketDontFragment(int sock, bool df)
{
	int optval = df ? 1 : 0;
	int ret = sceNetSetsockopt(sock, SCE_NET_IPPROTO_IP, SCE_NET_IP_DONTFRAG, &optval, sizeof(optval));
	if (ret != 0) {
		getLogger()->error("sceNetSetsockopt failed to set SCE_NET_IP_DONTFRAG (return = %d; error = %d)", ret, *sceNetErrnoLoc());
		return false;
	}
	return true;
}

std::string GaikaiSocketVita::ipToStringVita(const IpAddress &addr)
{
	char dst[64];
	memset(dst, 0, sizeof(dst));
	SceNetInAddr src = *(const SceNetInAddr *)addr.getAddr();
	sceNetInetNtop(SCE_NET_AF_INET, &src, dst, sizeof(dst));
	return std::string(dst);
}
