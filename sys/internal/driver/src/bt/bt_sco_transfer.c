/* Bluetooth SCO transmission; original source filename unavailable. */
#include <string.h>
#include "bt_internal.h"
#include "bt_transport.h"
#include <driver/bt.h>

int BtSendScoPacket(BtConnection *connection, const void *data, int length,
		    int userMode)
{
	uint32_t profiles = connection->connectedProfiles;
	BtStack *stack = connection->stack;
	BtChannel *channel;
	int identifier;
	int packetLength;
	BtHciScoPacket *packet;

	if (profiles & 1)
		identifier = connection->hfpHandsfreeChannel;
	else if (profiles & 2)
		identifier = connection->hfpAudioGatewayChannel;
	else if (profiles & 0x10000)
		identifier = connection->hspHeadsetChannel;
	else if (profiles & 0x20000)
		identifier = connection->hspAudioGatewayChannel;
	else
		return SCE_BT_ERROR_SCO_SEND_NO_CHANNEL;
	channel = BtFindChannel(connection, 7, identifier);
	if (!channel)
		return SCE_BT_ERROR_SCO_SEND_NO_CHANNEL;
	if (userMode)
		return SCE_BT_ERROR_SCO_SEND_USER_DENIED;
	if ((channel->flags & 0x30000000) != 0x20000000)
		return SCE_BT_ERROR_SCO_SEND_BAD_STATE;
	if (length > 240)
		return SCE_BT_ERROR_SCO_SEND_INVALID_LENGTH;
	packet = &stack->scoPacket;
	packetLength = length + sizeof(*packet);
	BtWriteLe16(packet->handleLe, connection->scoHandle);
	packet->length = length;
	memcpy(packet->payload, data, packetLength);
	return BtQueueTransmit(3, (uint8_t *)packet, packetLength, NULL, NULL);
}
