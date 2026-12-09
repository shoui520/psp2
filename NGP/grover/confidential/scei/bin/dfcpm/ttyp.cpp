/*
 * TTYP: the packets received given to the handler set for them, and built.
 */

#include <stdlib.h>
#include <string.h>

#include "route.h"
#include "transport.h"
#include "ttyp.h"

/* what a packet's size leaves out of the bytes it must hold: the receiver's test */
#define RECEIVED_WORDS		6

static protocol_handler_t handler;

static int ttyp_receive(int handle, int channel, int reserved,
    struct protocol_header *packet, void *body, size_t size);

void
ttyp_term(void)
{
}

/*
 * Sets the handler of the packets received: the one there was.
 */
protocol_handler_t
ttyp_set_handler(protocol_handler_t new_handler)
{
	protocol_handler_t old = handler;

	handler = new_handler;
	return old;
}

/*
 * Gives the handler a packet's words: what it answers, PROTOCOL_PASSED without one.
 */
int
ttyp_deliver(int handle, u_int32_t channel, u_int32_t port, u_int8_t type, u_int32_t pid,
    u_int32_t tid, u_int32_t time_low, u_int32_t time_high, size_t size, void *bytes)
{
	struct ttyp_message message;

	int result;

	message.channel = channel;
	message.port = port;
	message.type = type;
	message.pid = pid;
	message.tid = tid;
	message.time[0] = time_low;
	message.time[1] = time_high;
	message.size = size;
	if (handler == NULL) {
		result = PROTOCOL_PASSED;
	} else {
		message.bytes = bytes;
		result = handler(handle, &message);
	}
	return result;
}

/*
 * A channel's protocol number, 0 for none.
 */
u_int32_t
ttyp_protocol(unsigned int channel)
{
	if (channel < TTYP_CHANNELS)
		return TTYP_PROTOCOL + channel;
	switch (channel) {
	case TTYP_CHANNEL_FIRST:
		return TTYP_PROTOCOL + 0x90;
	case TTYP_CHANNEL_FIRST + 1:
		return TTYP_PROTOCOL + 0x91;
	case TTYP_CHANNEL_FIRST + 2:
		return TTYP_PROTOCOL + 0x92;
	case TTYP_CHANNEL_LAST:
		return TTYP_PROTOCOL + 0x93;
	case TTYP_CHANNEL_CP:
		return TTYP_PROTOCOL + 0x81;
	case TTYP_CHANNEL_OTHER:
		return TTYP_PROTOCOL + 0xc0;
	}
	return 0;
}

/*
 * The words of a packet after its size. The port and the type are stored as words: the
 * type's, stored after the pid, clears the reserved byte and the pid's lower half.
 */
static inline void
ttyp_fill(struct ttyp_packet *packet, int destination, unsigned int channel,
    u_int16_t port, u_int32_t pid, u_int32_t tid, u_int32_t time_low, u_int32_t time_high,
    u_int8_t type, size_t size)
{
	*(u_int32_t *)(void *)&packet->port = port;
	packet->pid = pid;
	packet->header.nodes = route_address | destination << 16;
	packet->header.protocol = ttyp_protocol(channel);
	packet->header.reserved = 1;
	packet->tid = tid;
	packet->time[0] = time_low;
	packet->time[1] = time_high;
	*(u_int32_t *)(void *)&packet->type = type;
	packet->size = size;
}

/*
 * A packet written where the caller has room for it.
 */
void
ttyp_make(struct ttyp_packet *packet, int destination, unsigned int channel,
    const void *bytes, size_t size, u_int16_t port, u_int32_t pid, u_int32_t tid,
    u_int32_t time_low, u_int32_t time_high, u_int8_t type)
{
	packet->header.size = ((size + sizeof(*packet)) & PROTOCOL_SIZE_MASK) |
	    PROTOCOL_VERSION << 24;
	ttyp_fill(packet, destination, channel, port, pid, tid, time_low, time_high, type,
	    size);
	memcpy(packet->bytes, bytes, size);
}

int
ttyp_init(void)
{
	handler = NULL;
	protocol_register(TTYP_PROTOCOL, ttyp_receive, NULL);
	return 0;
}

static int
ttyp_receive(int handle, int channel, int reserved, struct protocol_header *packet,
    void *body, size_t size)
{
	u_int32_t *words = (u_int32_t *)body;
	u_int32_t port, pid, tid, time_low, time_high, length;
	u_int8_t type;

	if (size < RECEIVED_WORDS * sizeof(words[0]))
		return PROTOCOL_SHORT;
	port = words[0] & 0xffff;
	type = words[0] >> 16;
	pid = words[1];
	tid = words[2];
	time_low = words[4];
	time_high = words[5];
	length = words[6];
	if (length > size - RECEIVED_WORDS * sizeof(words[0]))
		return PROTOCOL_SHORT;
	return ttyp_deliver(handle, channel, port, type, pid, tid, time_low, time_high, length,
	    &words[7]);
}

/*
 * Sends bytes on a channel from the CP's node: 0, or -1.
 */
int
ttyp_send(int handle, int destination, unsigned int channel, const void *bytes, int size,
    u_int16_t port, u_int32_t pid, u_int32_t tid, u_int32_t time_low, u_int32_t time_high,
    u_int8_t type)
{
	void *room;
	struct transport_send_buffer *buffer;
	struct ttyp_packet *packet;

	if (((size + sizeof(*packet) > PROTOCOL_PACKET_MAX) | (size > PROTOCOL_PACKET_MAX)) ||
	    size < 0) {
		protocol_drop(TTYP_PROTOCOL);
		return -1;
	}
	if (transport_send_get(handle, size + sizeof(*packet), &room, &buffer, false) != 0)
		return -1;
	packet = (struct ttyp_packet *)room;
	if (packet == NULL)
		return -1;
	packet->header.size = ((size + sizeof(*packet)) & PROTOCOL_SIZE_MASK) |
	    PROTOCOL_VERSION << 24;
	ttyp_fill(packet, destination, channel, port, pid, tid, time_low, time_high, type,
	    size);
	memcpy(packet->bytes, bytes, size);
	transport_send_put(handle, buffer);
	return 0;
}
