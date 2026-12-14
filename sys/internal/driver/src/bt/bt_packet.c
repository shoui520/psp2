/* Bluetooth packet adapters; original source filename unavailable. */
#include "bt_internal.h"
#include <driver/bt.h>

uintptr_t BtNotifyPacketCompletion(BtConnection *connection, uint32_t profile,
				   unsigned int argument)
{
	if (profile & 8)
		return BtCompleteAudioPacket(connection);
	if (profile & 0x40)
		return BtContinueHidControl(connection, argument);
	if (profile & 0x10000000)
		return BtContinueHidInterrupt(connection, argument);
	if (profile & 0x300)
		return BtContinueSerialPacket(connection);
	return (uintptr_t)connection;
}

void BtDeliverMediaPacket(BtConnection *connection, BtChannel *channel,
			       uint8_t *packet, int length)
{
	(void)channel;
	BtDeliverConnectionData(connection, 4, packet, length);
}

void BtReceiveHciEvent(BtStack *stack, uint8_t *packet, int length)
{
	BtDispatchHciEvent(stack, packet, length);
}

BtConnection *BtReleaseOutstandingAclPackets(BtConnection *connection)
{
	int outstanding = connection->outstandingAclPackets;
	BtStack *stack = connection->stack;

	if (outstanding > 0)
		stack->outstandingAclPackets -= outstanding;
	return connection;
}

void BtReceiveAclPacket(BtStack *stack, uint8_t *packet, int length)
{
	BtDispatchAclPacket(stack, packet, length);
}

int BtInjectHidPacket(BtStack *stack, const void *buffer, unsigned int length,
		      int userMode)
{
	BtHidRawPacket *packet = &stack->hidRawPacket;
	uint64_t deviceAddress;
	BtConnection *connection;
	BtChannel *channel;
	int result;

	if (length - 8 > 0xff8)
		return SCE_BT_ERROR_STATUS_INVALID_ARG;
	result = BtCopyIn(buffer, stack->scratch, length, userMode);
	if (result < 0)
		return result;
	BtUnpack(packet->deviceAddress, sizeof(packet->deviceAddress), "E",
		 &deviceAddress);
	connection = BtFindConnection(stack, 1, deviceAddress);
	if (!connection)
		return SCE_BT_ERROR_STATUS_NOT_CONNECTED;
	if ((packet->psm & 0xfd) != 0x11)
		return SCE_BT_ERROR_STATUS_UNSUPPORTED;
	channel = BtFindChannel(connection, 0x24, packet->psm);
	if (!channel)
		return SCE_BT_ERROR_STATUS_UNSUPPORTED;
	return BtSendL2capPacket(channel->connection, channel->remoteCid, "#",
				packet->payload, length - 7);
}

void BtReceiveScoPacket(BtStack *stack, uint8_t *packet, int length)
{
	if (length > 2 && packet[2] == length - 3) {
		BtConnection *connection = BtFindConnection(stack, 3,
			BtReadLe16(packet) & 0xfff);

		if (connection)
			BtDeliverConnectionData(connection,
				0x20000000, packet, length);
	}
}
