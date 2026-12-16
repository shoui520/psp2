#ifndef GAIKAI_UTILS_GAIKAI_SOCKET_H
#define GAIKAI_UTILS_GAIKAI_SOCKET_H

#include "GaikaiEvent.h"
#include "GaikaiTimer.h"
#include "IpAddress.h"
#include "NetBuffer.h"

#include <stddef.h>
#include <string>

class GaikaiLog;

class GaikaiSocket {
public:
	GaikaiSocket();
	virtual ~GaikaiSocket();

	static GaikaiSocket *create();
	static int getDefaultError();
	static std::string ipToString(const IpAddress &addr);
	static void setSocketBindPort(unsigned short port);

	virtual int connect(const std::string &host, unsigned short port, int protocol, int family);
	virtual GaikaiSocket *accept();
	virtual void close();
	virtual int listen(const std::string &host, unsigned short port, int protocol, int backlog, int family);
	virtual int receive(void *buf, size_t size);
	virtual int receiveFrom(void *buf, size_t size, IpAddress *addr, unsigned short *port);
	virtual int send(const void *buf, size_t size);
	virtual int sendTo(const void *buf, size_t size, const IpAddress &addr, unsigned short port);
	virtual int sendBuffers(const NetBuffer &buf, const IpAddress &addr, unsigned short port);
	virtual void setTimeout(int timeoutMs);
	virtual void setReuseAddress(bool reuse);
	virtual void setDontFragment(bool df);
	virtual int setReceiveBufferSize(int size);
	virtual void setNoDelay(bool noDelay);
	virtual std::string getLocalIpString();
	virtual bool getLocalIp(IpAddress &addr);
	virtual unsigned short getLocalPort();
	virtual std::string getRemoteIpString();
	virtual bool getRemoteIp(IpAddress &addr);
	virtual unsigned short getRemotePort();
	virtual std::string getMacAddress();
	virtual bool isOpen();
	virtual std::string getInterfaceName();
	virtual int getLastError();
	virtual std::string getHostName();
	virtual std::string resolveHost(const std::string &host);

	int fillReadBuffer();
	int readExact(void *buf, size_t size, int timeoutMs);
	void abort();

	static GaikaiLog *getLogger();

	int m_timeoutMs;
	bool m_reuseAddress;
	bool m_dontFragment;
	bool m_noDelay;
	GaikaiEvent m_abortEvent;
	GaikaiStopwatch m_stopwatch;
	char *m_readBuffer;
	char *m_readPtr;
	size_t m_readAvailable;
	size_t m_readEnd;
	unsigned short m_localPort;
};

#endif
