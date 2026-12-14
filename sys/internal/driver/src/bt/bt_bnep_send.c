/* BNEP Ethernet frame transmission; original source filename unavailable. */
#include "bt_internal.h"
#include <string.h>
#include <driver/bt.h>

void BtCancelBnepTimers(BtConnection *connection)
{
	BtChannel *channel = connection->channels;
	BtChannel *end = connection->channels + 16;

	for (; channel < end; channel++) {
		if (channel->psm == 15)
			channel->protocol.bnep.retryTimer =
				BtCancelTimer(channel->protocol.bnep.retryTimer);
	}
}

int BtSendBnepFrame(BtConnection *connection, const void *data, int length,
		    int userMode)
{
	const BtEthernetFrame *frame = data;
	BtStack *stack = connection->stack;
	BtChannel *channel = BtFindChannel(connection, 4, 15);
	uint64_t destinationAddress;
	int payloadLength;
	int packetLength;

	if (!channel)
		return SCE_BT_ERROR_BNEP_SEND_NO_CHANNEL;
	if (length <= 13)
		return SCE_BT_ERROR_BNEP_SEND_INVALID_LENGTH;
	BtUnpack(frame->ethernet.ether_dhost, 6, "E", &destinationAddress);
	payloadLength = length - sizeof(frame->ethernet);
	if (connection->deviceAddress == destinationAddress) {
		BtBnepCompressedPacket *packet =
			(BtBnepCompressedPacket *)stack->scratch;

		packet->packetType = 2;
		memcpy(packet->protocolBe, &frame->ethernet.ether_type,
		       sizeof(packet->protocolBe));
		memcpy(packet->payload, frame->payload, payloadLength);
		packetLength = payloadLength + sizeof(*packet);
	} else {
		BtBnepDestinationPacket *packet =
			(BtBnepDestinationPacket *)stack->scratch;

		packet->packetType = 4;
		memcpy(packet->destination, frame->ethernet.ether_dhost,
		       sizeof(packet->destination));
		memcpy(packet->protocolBe, &frame->ethernet.ether_type,
		       sizeof(packet->protocolBe));
		memcpy(packet->payload, frame->payload, payloadLength);
		packetLength = payloadLength + sizeof(*packet);
	}
	return BtSendL2capPacket(connection, channel->remoteCid, "C#", 0x200,
				userMode, stack->scratch, packetLength);
}
