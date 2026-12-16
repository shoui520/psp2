#include "SocketTransport.h"
#include "ByteOrder.h"

SocketSender::SocketSender(GaikaiSocket *sock)
	: PacketSender(sock)
{
}

int SocketSender::sendBuffersTo(const NetBuffer &buffers, const IpAddress &ip, uint16_t port)
{
	return m_socket->sendBuffers(buffers, ip, port);
}

UdpSocketSender::UdpSocketSender(GaikaiSocket *sock, const IpAddress &ip, uint16_t port)
	: PacketSender(sock), m_addr(ip), m_port(port)
{
}

int UdpSocketSender::send(const void *data, unsigned int size)
{
	int ret = m_socket->sendTo(data, size, m_addr, m_port);
	return ret != 0 ? ret : static_cast<int>(size);
}

int UdpSocketSender::sendBuffers(const NetBuffer &buffers)
{
	return m_socket->sendBuffers(buffers, m_addr, m_port);
}

int UdpSocketSender::sendBuffersTo(const NetBuffer &buffers, const IpAddress &ip, uint16_t port)
{
	return m_socket->sendBuffers(buffers, ip, port);
}

ConnectedSocketSender::ConnectedSocketSender(GaikaiSocket *sock)
	: PacketSender(sock)
{
}

int ConnectedSocketSender::send(const void *data, unsigned int size)
{
	return m_socket->send(data, size);
}

int ConnectedSocketSender::sendBuffers(const NetBuffer &buffers)
{
	return m_socket->sendBuffers(buffers, IpAddress(), 0);
}

MuxSocketSender::MuxSocketSender(GaikaiSocket *sock, uint32_t muxId)
	: PacketSender(sock)
{
	gk_writeBE32(m_muxHeader, muxId);
}

int MuxSocketSender::send(const void *data, unsigned int size)
{
	NetBuffer buf;
	buf.append(m_muxHeader, 4);
	buf.append(const_cast<void *>(data), size);
	int ret = m_socket->sendBuffers(buf, IpAddress(), 0);
	if (ret > 0)
		ret = (ret > 4) ? (ret - 4) : -1;
	return ret;
}

int MuxSocketSender::sendBuffers(const NetBuffer &buffers)
{
	NetBuffer buf;
	buf.append(m_muxHeader, 4);
	buf.append(buffers);
	int ret = m_socket->sendBuffers(buf, IpAddress(), 0);
	if (ret > 0)
		ret = (ret > 4) ? (ret - 4) : -1;
	return ret;
}

unsigned int MuxSocketSender::getHeaderSize() const
{
	return 4;
}
