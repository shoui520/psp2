#include "SctpSocket.h"
#include "ByteOrder.h"
#include "heap.h"
#include <string.h>

extern "C" {
void register_ulp_info(struct socket *so, void *ulp_info);
}

SctpSocket::SctpSocket()
	: m_sock(0),
	  m_remoteIp(),
	  m_remotePort(0),
	  m_udpEncapPort(0),
	  m_acceptCb(0),
	  m_recvCb(0),
	  m_userData(0)
{
}

SctpSocket::~SctpSocket()
{
	close();
}

int SctpSocket::connect(const IpAddress &ip, uint16_t port, uint16_t localPort, uint16_t udpEncapPort, ReliableRecvCallback recvCb, void *userData)
{
	m_recvCb = recvCb;
	m_userData = userData;
	m_remoteIp = ip;
	m_remotePort = gk_hton16(port);
	m_udpEncapPort = gk_hton16(udpEncapPort);

	m_sock = usrsctp_socket(AF_INET, SOCK_STREAM, IPPROTO_SCTP,
		recvCb ? receiveCallback : 0, 0, 0, recvCb ? this : 0);
	if (!m_sock)
		return -1;

	if (!setNoDelay(m_sock, true) || !disableHeartbeat(m_sock, AF_INET)) {
		usrsctp_close(m_sock);
		m_sock = 0;
		return -1;
	}

	if (udpEncapPort != 0) {
		struct sctp_udpencaps encaps;
		memset(&encaps, 0, sizeof(encaps));
		encaps.sue_address.ss_family = AF_INET;
		encaps.sue_port = m_udpEncapPort;
		usrsctp_setsockopt(m_sock, IPPROTO_SCTP, SCTP_REMOTE_UDP_ENCAPS_PORT, &encaps, sizeof(encaps));
	}

	union sctp_sockstore ss;
	memset(&ss, 0, sizeof(ss));
	socklen_t addrLen = 0;
	if (ip.getFamily() == 1) {
		ss.sin.sin_len = sizeof(struct sockaddr_in);
		ss.sin.sin_family = AF_INET;
		ss.sin.sin_port = gk_hton16(localPort);
		addrLen = sizeof(struct sockaddr_in);
	}

	if (localPort != 0) {
		int on = 1;
		usrsctp_setsockopt(m_sock, IPPROTO_SCTP, SCTP_REUSE_PORT, &on, sizeof(on));
		if (usrsctp_bind(m_sock, &ss.sa, addrLen) < 0) {
			usrsctp_close(m_sock);
			m_sock = 0;
			return -1;
		}
	}

	if (ip.getFamily() == 1) {
		ss.sin.sin_port = m_remotePort;
		ss.sin.sin_addr.s_addr = *static_cast<const uint32_t *>(ip.getAddr());
	}

	if (usrsctp_connect(m_sock, &ss.sa, addrLen) < 0) {
		usrsctp_close(m_sock);
		m_sock = 0;
		return -5;
	}

	return 0;
}

int SctpSocket::listen(const IpAddress &ip, uint16_t port, int backlog, ReliableAcceptCallback acceptCb, ReliableRecvCallback recvCb, void *userData)
{
	if ((recvCb == 0) != (acceptCb == 0))
		return -1;

	m_acceptCb = acceptCb;
	m_recvCb = recvCb;
	m_userData = userData;

	m_sock = usrsctp_socket(AF_INET, SOCK_STREAM, IPPROTO_SCTP,
		recvCb ? receiveCallback : 0, 0, 0, recvCb ? this : 0);
	if (!m_sock)
		return -1;

	if (!setNoDelay(m_sock, true) || !disableHeartbeat(m_sock, AF_INET)) {
		usrsctp_close(m_sock);
		m_sock = 0;
		return -1;
	}

	union sctp_sockstore ss;
	memset(&ss, 0, sizeof(ss));
	socklen_t addrLen = 0;
	if (ip.getFamily() == 1) {
		ss.sin.sin_len = sizeof(struct sockaddr_in);
		ss.sin.sin_family = AF_INET;
		ss.sin.sin_port = gk_hton16(port);
		ss.sin.sin_addr.s_addr = *static_cast<const uint32_t *>(ip.getAddr());
		addrLen = sizeof(struct sockaddr_in);
	}

	if (usrsctp_bind(m_sock, &ss.sa, addrLen) < 0) {
		usrsctp_close(m_sock);
		m_sock = 0;
		return -1;
	}

	return usrsctp_listen(m_sock, backlog > 0 ? backlog : -1);
}

ReliableSocket *SctpSocket::accept()
{
	if (!m_sock)
		return 0;

	union sctp_sockstore ss;
	socklen_t addrLen = sizeof(ss);
	struct socket *clientSock = usrsctp_accept(m_sock, &ss.sa, &addrLen);
	if (!clientSock)
		return 0;

	SctpSocket *client = new SctpSocket(this, clientSock, &ss.sa);
	if (m_acceptCb)
		m_acceptCb(client, client->getRemoteIp(), client->getRemotePort(), m_userData, 0);
	return client;
}

int SctpSocket::close()
{
	if (m_sock) {
		usrsctp_close(m_sock);
		m_sock = 0;
		return 0;
	}
	return 0;
}

int SctpSocket::shutdown()
{
	if (!m_sock)
		return 0;

	struct sctp_sndinfo sndinfo;
	memset(&sndinfo, 0, sizeof(sndinfo));
	sndinfo.snd_flags = SCTP_ABORT;
	return static_cast<int>(usrsctp_sendv(m_sock, 0, 0, 0, 0, &sndinfo, sizeof(sndinfo), SCTP_SENDV_SNDINFO, 0));
}

int SctpSocket::recv(void *buf, size_t len)
{
	union sctp_sockstore from;
	socklen_t fromLen = sizeof(from);
	struct sctp_rcvinfo rcvinfo;
	socklen_t infoLen = sizeof(rcvinfo);
	unsigned int infoType = 0;
	int flags = 0;
	return static_cast<int>(usrsctp_recvv(m_sock, buf, len,
		&from.sa, &fromLen,
		&rcvinfo, &infoLen, &infoType, &flags));
}

int SctpSocket::send(const void *data, size_t len, uint16_t streamId, bool unordered)
{
	struct sctp_sndinfo sndinfo;
	memset(&sndinfo, 0, sizeof(sndinfo));
	sndinfo.snd_sid = streamId;
	sndinfo.snd_flags = unordered ? SCTP_UNORDERED : 0;
	return static_cast<int>(usrsctp_sendv(m_sock, data, len, 0, 0, &sndinfo, sizeof(sndinfo), SCTP_SENDV_SNDINFO, 0));
}

bool SctpSocket::setMtu(uint32_t mtu)
{
	if (!m_sock)
		return false;

	struct sctp_paddrparams params;
	memset(&params, 0, sizeof(params));
	params.spp_address.ss_family = AF_INET;
	params.spp_flags = SPP_PMTUD_DISABLE;
	params.spp_pathmtu = mtu - 28;
	if (usrsctp_setsockopt(m_sock, IPPROTO_SCTP, SCTP_PEER_ADDR_PARAMS, &params, sizeof(params)) < 0)
		return false;
	return true;
}

SctpSocket::SctpSocket(const SctpSocket *parent, struct socket *sock, const struct sockaddr *addr)
	: m_sock(sock),
	  m_remoteIp(),
	  m_remotePort(0),
	  m_udpEncapPort(0),
	  m_acceptCb(0),
	  m_recvCb(parent->m_recvCb),
	  m_userData(parent->m_userData)
{
	sockaddrToIpPort(addr, &m_remoteIp, &m_remotePort);
	if (m_sock) {
		if (m_recvCb)
			register_ulp_info(m_sock, this);
		struct sctp_udpencaps encaps;
		socklen_t optLen = sizeof(encaps);
		memset(&encaps, 0, sizeof(encaps));
		if (addr->sa_family == AF_INET)
			memcpy(&encaps.sue_address, addr, sizeof(struct sockaddr_in));
		if (usrsctp_getsockopt(m_sock, IPPROTO_SCTP, SCTP_REMOTE_UDP_ENCAPS_PORT, &encaps, &optLen) == 0)
			m_udpEncapPort = encaps.sue_port;
		setNoDelay(m_sock, true);
	}
}

int SctpSocket::receiveCallback(struct socket *sock, union sctp_sockstore addr, void *data, size_t datalen, struct sctp_rcvinfo rcv, int flags, void *ulp_info)
{
	SctpSocket *self = static_cast<SctpSocket *>(ulp_info);
	if (!self || !self->m_recvCb) {
		if (data)
			gk_free(data);
		return 0;
	}

	if (sock != self->m_sock) {
		if (!self->m_acceptCb) {
			if (data)
				gk_free(data);
			return 0;
		}
		while (true) {
			SctpSocket *accepted = static_cast<SctpSocket *>(self->accept());
			if (!accepted) {
				if (data)
					gk_free(data);
				return 0;
			}
			if (accepted->m_sock == sock) {
				self = accepted;
				break;
			}
		}
	}

	IpAddress ip;
	uint16_t port = 0;
	sockaddrToIpPort(&addr.sa, &ip, &port);
	ReliableRecvInfo info;
	memcpy(&info, &rcv, sizeof(info));
	self->m_recvCb(self, ip, port, data, datalen, info, flags, self->m_userData);
	gk_free(data);
	return 0;
}

void SctpSocket::sockaddrToIpPort(const struct sockaddr *addr, IpAddress *outIp, uint16_t *outPort)
{
	if (addr->sa_family == AF_INET) {
		const struct sockaddr_in *sin = reinterpret_cast<const struct sockaddr_in *>(addr);
		*outPort = sin->sin_port;
		*outIp = *reinterpret_cast<const SceNetInAddr *>(&sin->sin_addr);
	}
}

bool SctpSocket::setNoDelay(struct socket *sock, bool enable)
{
	int on = enable ? 1 : 0;
	return usrsctp_setsockopt(sock, IPPROTO_SCTP, SCTP_NODELAY, &on, sizeof(on)) == 0;
}

bool SctpSocket::disableHeartbeat(struct socket *sock, uint8_t family)
{
	struct sctp_paddrparams params;
	memset(&params, 0, sizeof(params));
	params.spp_address.ss_family = family;
	params.spp_flags = SPP_HB_DISABLE;
	return usrsctp_setsockopt(sock, IPPROTO_SCTP, SCTP_PEER_ADDR_PARAMS, &params, sizeof(params)) == 0;
}
