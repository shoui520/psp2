/*
 * The log's protocol: the packets received given to the handler set for them, and built.
 */

#include <stdlib.h>
#include <string.h>

#include "logp.h"
#include "route.h"
#include "transport.h"

/* what a packet's size leaves out of the bytes it must hold: the receiver's test */
#define RECEIVED_WORDS		6

/* a packet: the words of TTYP's */
struct logp_packet {
	struct protocol_header header;
	u_int32_t port;
	u_int32_t pid;
	u_int32_t tid;
	u_int32_t tag;
	u_int32_t time[2];
	u_int32_t size;
	u_int8_t bytes[0];
};

static protocol_handler_t handler;

static int logp_receive(int handle, int channel, int reserved,
    struct protocol_header *packet, void *body, size_t size);

void
logp_term(void)
{
}

/*
 * Sets the handler of the packets received: the one there was.
 */
protocol_handler_t
logp_set_handler(protocol_handler_t new_handler)
{
	protocol_handler_t old = handler;

	handler = new_handler;
	return old;
}

/*
 * Gives the handler a packet's words: what it answers, PROTOCOL_PASSED without one.
 */
int
logp_deliver(int handle, u_int32_t channel, u_int32_t port, u_int8_t type, u_int32_t pid,
    u_int32_t tid, u_int32_t time_low, u_int32_t time_high, size_t size, void *bytes)
{
	struct logp_message message;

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
 * Sends bytes on a channel from the CP's node: 0, or -1.
 */
int
logp_send(int handle, int destination, unsigned int channel, const void *bytes, int size,
    u_int16_t port, u_int32_t pid, u_int32_t tid, u_int32_t time_low, u_int32_t time_high)
{
	void *room;
	struct transport_send_buffer *buffer;
	struct logp_packet *packet;
	u_int16_t source = route_address;

	if (((size + sizeof(*packet) > PROTOCOL_PACKET_MAX) | (size > PROTOCOL_PACKET_MAX)) ||
	    size < 0) {
		protocol_drop(LOGP_PROTOCOL);
		return -1;
	}
	room = NULL;
	buffer = NULL;
	if (transport_send_get(handle, size + sizeof(*packet), &room, &buffer, false) != 0)
		return -1;
	if (room == NULL)
		return -1;
	memset(room, 0, size + sizeof(*packet));
	packet = (struct logp_packet *)room;
	packet->header.size = ((size + sizeof(*packet)) & PROTOCOL_SIZE_MASK) |
	    PROTOCOL_VERSION << 24;
	packet->header.nodes = source | destination << 16;
	packet->header.protocol = LOGP_PROTOCOL + channel;
	packet->header.reserved = 1;
	packet->port = port;
	packet->pid = pid;
	packet->tid = tid;
	packet->time[0] = time_low;
	packet->time[1] = time_high;
	packet->size = size;
	memcpy(packet->bytes, bytes, size);
	transport_send_put(handle, buffer);
	return 0;
}

int
logp_init(void)
{
	handler = NULL;
	protocol_register(LOGP_PROTOCOL, logp_receive, NULL);
	return 0;
}

static int
logp_receive(int handle, int channel, int reserved, struct protocol_header *packet,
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
	return logp_deliver(handle, channel, port, type, pid, tid, time_low, time_high, length,
	    &words[7]);
}
