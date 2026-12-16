#ifndef GAIKAI_UTILS_GAIKAI_SOCKET_VITA_H
#define GAIKAI_UTILS_GAIKAI_SOCKET_VITA_H

#include "GaikaiSocket.h"

#include <net.h>

class GaikaiSocketVita : public GaikaiSocket {
public:
	GaikaiSocketVita();
	virtual ~GaikaiSocketVita();

	static std::string ipToStringVita(const IpAddress &addr);

	int resolveAddress(const char *host, unsigned short port, int unused, SceNetSockaddrIn *outAddr);

	virtual int connect(const std::string &host, unsigned short port, int protocol, int family);
	virtual GaikaiSocket *accept();
	virtual void close();
	virtual int listen(const std::string &host, unsigned short port, int protocol, int backlog, int family);
	virtual int receive(void *buf, size_t size);
	virtual int receiveFrom(void *buf, size_t size, IpAddress *addr, unsigned short *port);
	virtual int send(const void *buf, size_t size);
	virtual int sendBuffers(const NetBuffer &buf, const IpAddress &addr, unsigned short port);
	virtual int setReceiveBufferSize(int size);
	virtual std::string getLocalIpString();
	virtual bool getLocalIp(IpAddress &addr);
	virtual unsigned short getLocalPort();
	virtual std::string getRemoteIpString();
	virtual bool getRemoteIp(IpAddress &addr);
	virtual unsigned short getRemotePort();
	virtual std::string getMacAddress();
	virtual bool isOpen();
	virtual int getLastError();
	virtual std::string resolveHost(const std::string &host);
	virtual std::string getLastErrorString();
	virtual bool setSocketDontFragment(int sock, bool df);

	int m_protocol;
	SceNetSockaddrIn m_addr;
	unsigned int m_addrLen;
	int m_socket;
	int m_epollId;
	bool m_connected;
};

#endif
