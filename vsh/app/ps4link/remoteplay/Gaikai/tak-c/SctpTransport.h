#ifndef GAIKAI_TAKC_SCTP_TRANSPORT_H
#define GAIKAI_TAKC_SCTP_TRANSPORT_H

#include "IpAddress.h"
#include "NetBuffer.h"
#include <stddef.h>
#include <stdint.h>

class SctpPacketSender {
public:
	virtual ~SctpPacketSender() {}
	virtual void sendSctpPacket(int *outResult, const NetBuffer &buf, const IpAddress &dstIp, uint16_t dstPort, int flags) = 0;
	virtual uint16_t getDestPort() = 0;
};

bool sctpTransportInit(const IpAddress &localIp);
bool sctpTransportAddPeerSender(SctpPacketSender *sender, const IpAddress &ip, uint16_t port);
bool sctpTransportAddPortSender(SctpPacketSender *sender, uint16_t port);
bool sctpTransportRemoveSender(SctpPacketSender *sender);
void sctpTransportReceive(const void *data, size_t len, const IpAddress &srcIp, uint16_t srcPort, bool rewritePort);

#endif
