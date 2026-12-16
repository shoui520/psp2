#include "SocketTransport.h"

SocketReceiver::SocketReceiver(GaikaiSocket *sock)
	: PacketReceiver(sock)
{
}

int SocketReceiver::receive(void *buf, unsigned int size, void **outPayload, IpAddress *outIp, uint16_t *outPort)
{
	int ret = m_socket->receiveFrom(buf, size, outIp, outPort);
	if (ret > 0)
		*outPayload = buf;
	return ret;
}

MuxSocketReceiver::MuxSocketReceiver(GaikaiSocket *sock)
	: PacketReceiver(sock)
{
}

int MuxSocketReceiver::receive(void *buf, unsigned int size, void **outPayload, IpAddress *outIp, uint16_t *outPort)
{
	int ret = m_socket->receiveFrom(buf, size, outIp, outPort);
	if (ret > 0) {
		if (ret <= 4)
			return -1;
		*outPayload = static_cast<uint8_t *>(buf) + 4;
		ret -= 4;
	}
	return ret;
}

unsigned int MuxSocketReceiver::getHeaderSize() const
{
	return 4;
}
