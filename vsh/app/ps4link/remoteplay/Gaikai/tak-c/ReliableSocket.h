#ifndef GAIKAI_TAKC_RELIABLE_SOCKET_H
#define GAIKAI_TAKC_RELIABLE_SOCKET_H

#include "IpAddress.h"
#include <stddef.h>
#include <stdint.h>

class ReliableSocket;

struct ReliableRecvInfo {
	uint16_t streamId;
	uint16_t ssn;
	uint16_t flags;
	uint32_t ppid;
	uint32_t tsn;
	uint32_t cumtsn;
	uint32_t context;
	uint32_t assocId;
};

typedef void (*ReliableAcceptCallback)(ReliableSocket *sock, const IpAddress &ip, uint16_t port, void *userData, int flags);
typedef void (*ReliableRecvCallback)(ReliableSocket *sock, const IpAddress &ip, uint16_t port, void *data, size_t len, const ReliableRecvInfo &info, int flags, void *userData);

class ReliableSocket {
public:
	virtual ~ReliableSocket() {}
	virtual int connect(const IpAddress &ip, uint16_t port, uint16_t localPort, uint16_t udpEncapPort, ReliableRecvCallback recvCb, void *userData) = 0;
	virtual int listen(const IpAddress &ip, uint16_t port, int backlog, ReliableAcceptCallback acceptCb, ReliableRecvCallback recvCb, void *userData) = 0;
	virtual ReliableSocket *accept() { return 0; }
	virtual int send(const void *data, size_t len, uint16_t streamId, bool unordered) = 0;
	virtual int recv(void *buf, size_t len) { return 0; }
	virtual int close() = 0;
	virtual int shutdown() { return 0; }
	virtual bool setMtu(uint32_t mtu) { return true; }
	virtual const IpAddress &getRemoteIp() const = 0;
	virtual uint16_t getRemotePort() const { return 0; }
	virtual uint16_t getUdpEncapPort() const { return 0; }
	virtual void receivePacket(const void *data, size_t len, const IpAddress &ip, uint16_t port) {}
	virtual void setCallbacks(void *cb1, void *cb2) {}
	virtual void getName(char *buf) {}
};

#endif
