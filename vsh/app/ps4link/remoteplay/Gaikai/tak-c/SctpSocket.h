#ifndef GAIKAI_TAKC_SCTP_SOCKET_H
#define GAIKAI_TAKC_SCTP_SOCKET_H

#include "ReliableSocket.h"
#include <usrsctp.h>

class SctpSocket : public ReliableSocket {
public:
	SctpSocket();
	virtual ~SctpSocket();

	virtual int connect(const IpAddress &ip, uint16_t port, uint16_t localPort, uint16_t udpEncapPort, ReliableRecvCallback recvCb, void *userData);
	virtual int listen(const IpAddress &ip, uint16_t port, int backlog, ReliableAcceptCallback acceptCb, ReliableRecvCallback recvCb, void *userData);
	virtual ReliableSocket *accept();
	virtual int send(const void *data, size_t len, uint16_t streamId, bool unordered);
	virtual int recv(void *buf, size_t len);
	virtual int close();
	virtual int shutdown();
	virtual bool setMtu(uint32_t mtu);
	virtual const IpAddress &getRemoteIp() const { return m_remoteIp; }
	virtual uint16_t getRemotePort() const { return m_remotePort; }
	virtual uint16_t getUdpEncapPort() const { return m_udpEncapPort; }

private:
	SctpSocket(const SctpSocket *parent, struct socket *sock, const struct sockaddr *addr);

	static int receiveCallback(struct socket *sock, union sctp_sockstore addr, void *data, size_t datalen, struct sctp_rcvinfo rcv, int flags, void *ulp_info);
	static void sockaddrToIpPort(const struct sockaddr *addr, IpAddress *outIp, uint16_t *outPort);
	static bool setNoDelay(struct socket *sock, bool enable);
	static bool disableHeartbeat(struct socket *sock, uint8_t family);

	struct socket *m_sock;
	IpAddress m_remoteIp;
	uint16_t m_remotePort;
	uint16_t m_udpEncapPort;
	ReliableAcceptCallback m_acceptCb;
	ReliableRecvCallback m_recvCb;
	void *m_userData;
};

#endif
