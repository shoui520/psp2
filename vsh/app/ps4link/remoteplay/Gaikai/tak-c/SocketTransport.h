#ifndef GAIKAI_TAKC_SOCKET_TRANSPORT_H
#define GAIKAI_TAKC_SOCKET_TRANSPORT_H

#include "GaikaiSocket.h"
#include "IpAddress.h"
#include "NetBuffer.h"
#include <stdint.h>

class PacketReceiver {
public:
	PacketReceiver(GaikaiSocket *sock) : m_socket(sock) {}
	virtual ~PacketReceiver() {}
	virtual int receive(void *buf, unsigned int size, void **outPayload, IpAddress *outIp, uint16_t *outPort) = 0;
	virtual unsigned int getHeaderSize() const { return 0; }
	GaikaiSocket *getSocket() const { return m_socket; }

protected:
	GaikaiSocket *m_socket;
};

class SocketReceiver : public PacketReceiver {
public:
	SocketReceiver(GaikaiSocket *sock);
	virtual ~SocketReceiver() {}
	virtual int receive(void *buf, unsigned int size, void **outPayload, IpAddress *outIp, uint16_t *outPort);
};

class MuxSocketReceiver : public PacketReceiver {
public:
	MuxSocketReceiver(GaikaiSocket *sock);
	virtual ~MuxSocketReceiver() {}
	virtual int receive(void *buf, unsigned int size, void **outPayload, IpAddress *outIp, uint16_t *outPort);
	virtual unsigned int getHeaderSize() const;
};

class PacketSender {
public:
	PacketSender(GaikaiSocket *sock) : m_socket(sock) {}
	virtual ~PacketSender() {}
	virtual int send(const void *data, unsigned int size) = 0;
	virtual int sendBuffers(const NetBuffer &buffers) = 0;
	virtual int sendBuffersTo(const NetBuffer &buffers, const IpAddress &ip, uint16_t port) = 0;
	virtual unsigned int getHeaderSize() const { return 0; }
	GaikaiSocket *getSocket() const { return m_socket; }

protected:
	GaikaiSocket *m_socket;
};

class SocketSender : public PacketSender {
public:
	SocketSender(GaikaiSocket *sock);
	virtual ~SocketSender() {}
	virtual int send(const void *data, unsigned int size) { return -1; }
	virtual int sendBuffers(const NetBuffer &buffers) { return -1; }
	virtual int sendBuffersTo(const NetBuffer &buffers, const IpAddress &ip, uint16_t port);
};

class UdpSocketSender : public PacketSender {
public:
	UdpSocketSender(GaikaiSocket *sock, const IpAddress &ip, uint16_t port);
	virtual ~UdpSocketSender() {}
	virtual int send(const void *data, unsigned int size);
	virtual int sendBuffers(const NetBuffer &buffers);
	virtual int sendBuffersTo(const NetBuffer &buffers, const IpAddress &ip, uint16_t port);

protected:
	IpAddress m_addr;
	uint16_t m_port;
};

class ConnectedSocketSender : public PacketSender {
public:
	ConnectedSocketSender(GaikaiSocket *sock);
	virtual ~ConnectedSocketSender() {}
	virtual int send(const void *data, unsigned int size);
	virtual int sendBuffers(const NetBuffer &buffers);
	virtual int sendBuffersTo(const NetBuffer &buffers, const IpAddress &ip, uint16_t port)
	{
		return sendBuffers(buffers);
	}
};

class MuxSocketSender : public PacketSender {
public:
	MuxSocketSender(GaikaiSocket *sock, uint32_t muxId);
	virtual ~MuxSocketSender() {}
	virtual int send(const void *data, unsigned int size);
	virtual int sendBuffers(const NetBuffer &buffers);
	virtual int sendBuffersTo(const NetBuffer &buffers, const IpAddress &ip, uint16_t port)
	{
		return sendBuffers(buffers);
	}
	virtual unsigned int getHeaderSize() const;

protected:
	uint8_t m_muxHeader[4];
};

#endif
