/*
 * SDCMP: its messages taken apart for the handlers set for them, and built.
 */

#include <stdlib.h>
#include <string.h>

#include "route.h"
#include "sdcmp.h"
#include "transport.h"

/* a message's first word after the packet's header: its type, and its code 8 bits up */
struct sdcmp_message_words {
	u_int32_t message;
	u_int32_t body[0];
};

/* a protocol's status as its message has it */
struct sdcmp_protocol_words {
	u_int32_t protocol;
	u_int32_t version;
	u_int32_t subversion;
	u_int16_t node;
	u_int16_t reserved;
	u_int8_t status;
};

struct sdcmp_packet {
	struct protocol_header header;
	u_int32_t message;
	u_int32_t body[0];
};

struct sdcmp_echo_words {
	u_int32_t id;
	u_int8_t bytes[0];
};

static protocol_handler_t handlers[SDCMP_TYPES][SDCMP_CODES];
static protocol_handler_t handler_of_others;

static int sdcmp_receive(int handle, int channel, int reserved,
    struct protocol_header *packet, void *body, size_t size);

protocol_handler_t
sdcmp_get_handler(unsigned int type, unsigned int code)
{
	return handlers[type][code];
}

/*
 * Whether `size' bytes fit in a packet's body beside `used' others.
 */
bool
sdcmp_fits(size_t size, size_t used)
{
	return size <= PROTOCOL_PACKET_MAX - sizeof(struct sdcmp_packet) - used;
}

void
sdcmp_term(void)
{
}

/*
 * Sets the handler of a type's code, or with SDCMP_ANY the one of all the messages
 * without a handler: the handler there was.
 */
protocol_handler_t
sdcmp_set_handler(unsigned int type, unsigned int code, protocol_handler_t handler)
{
	protocol_handler_t old;
	protocol_handler_t *place;

	if (code == SDCMP_ANY) {
		old = handler_of_others;
		handler_of_others = handler;
		return old;
	}
	old = NULL;
	if (type < SDCMP_TYPES) {
		place = &handlers[type][code];
		if (code < SDCMP_CODES) {
			old = *place;
			*place = handler;
		}
	}
	return old;
}

int
sdcmp_receive_message(int handle, unsigned int type, unsigned int code, u_int32_t *body,
    size_t size)
{
	struct sdcmp_power_status power;
	u_int32_t operation;
	u_int32_t result;
	struct sdcmp_echo target_echo;
	struct sdcmp_echo host_echo;
	struct sdcmp_message message;
	struct sdcmp_protocol_status protocol;
	protocol_handler_t handler;

	if (code >= SDCMP_CODES || type >= SDCMP_TYPES ||
	    (handler = handlers[type][code]) == NULL) {
		if (handler_of_others == NULL)
			return PROTOCOL_PASSED;
		message.type = type;
		message.code = code;
		message.body = body;
		message.size = size;
		return handler_of_others(handle, &message);
	}

	switch (type) {
	case SDCMP_CONNECT:
		switch (code) {
		case SDCMP_CONNECT_UP:
			return handler(handle, NULL);
		case SDCMP_CONNECT_DOWN:
			return handler(handle, NULL);
		}
		break;
	case SDCMP_ECHO:
		switch (code) {
		case SDCMP_ECHO_TARGET:
			target_echo.id = body[0];
			target_echo.sequence = body[0] >> 16;
			target_echo.bytes = &body[1];
			target_echo.size = size - sizeof(body[0]);
			return handler(handle, &target_echo);
		case SDCMP_ECHO_HOST:
			host_echo.id = body[0];
			host_echo.sequence = body[0] >> 16;
			host_echo.bytes = &body[1];
			host_echo.size = size - sizeof(body[0]);
			return handler(handle, &host_echo);
		}
		break;
	case SDCMP_STATUS:
		switch (code) {
		case SDCMP_STATUS_CONNECTION:
			return handler(handle, NULL);
		case SDCMP_STATUS_PROTOCOL: {
			struct sdcmp_protocol_words *words;

			words = (struct sdcmp_protocol_words *)body;
			protocol.protocol = words->protocol;
			protocol.version = words->version;
			protocol.subversion = words->subversion;
			protocol.node = words->node;
			protocol.status = words->status;
			return handler(handle, &protocol);
		}
		case SDCMP_STATUS_POWER:
			power.kind = body[0];
			power.state = body[0] >> 8;
			power.parameters[0] = body[0] >> 16;
			power.parameters[1] = body[0] >> 24;
			return handler(handle, &power);
		}
		break;
	case SDCMP_CONTROL:
		switch (code) {
		case SDCMP_CONTROL_POWER:
			operation = body[0];
			return handler(handle, &operation);
		case SDCMP_CONTROL_RESULT:
			result = body[0];
			return handler(handle, &result);
		}
		break;
	}
	return PROTOCOL_PASSED;
}

/*
 * Sends a message from the CP's node: 0, or -1.
 */
int
sdcmp_send(int handle, int destination, int type, int code, const void *body, int size)
{
	void *bytes;
	struct transport_send_buffer *buffer;
	struct sdcmp_packet *packet;
	u_int16_t source = route_address;
	int result;

	if ((size > PROTOCOL_PACKET_MAX) | (size + sizeof(*packet) > PROTOCOL_PACKET_MAX)) {
		protocol_drop(SDCMP_PROTOCOL);
		return -1;
	}
	result = transport_send_get(handle, size + sizeof(*packet), &bytes, &buffer, false);
	if (result != 0)
		return -1;
	if (bytes == NULL)
		return -1;
	packet = (struct sdcmp_packet *)bytes;
	packet->header.size = ((size + sizeof(*packet)) & PROTOCOL_SIZE_MASK) |
	    PROTOCOL_VERSION << 24;
	packet->header.protocol = SDCMP_PROTOCOL;
	packet->header.nodes = source | destination << 16;
	packet->message = type | code << 8;
	packet->header.reserved = 0;
	if (body != NULL)
		memcpy(packet->body, body, size);
	transport_send_put(handle, buffer);
	return 0;
}

int
sdcmp_init(void)
{
	unsigned int i;

	for (i = 0; i < SDCMP_TYPES * SDCMP_CODES; i++)
		handlers[0][i] = NULL;
	handler_of_others = NULL;
	protocol_register(SDCMP_PROTOCOL, sdcmp_receive, NULL);
	return 0;
}

int
sdcmp_send_word(int handle, int destination, u_int32_t word, int type, u_int8_t code)
{
	u_int32_t body = word;

	return sdcmp_send(handle, destination, type, code, &body, sizeof(body));
}

static int
sdcmp_receive(int handle, int channel, int reserved, struct protocol_header *packet,
    void *body, size_t size)
{
	struct sdcmp_message_words *words = (struct sdcmp_message_words *)body;

	return sdcmp_receive_message(handle, words->message & 0xff,
	    words->message >> 8 & 0xff, words->body, size - sizeof(words->message));
}

/*
 * Sends an echo, to the target or to the host: 0, or -1.
 */
int
sdcmp_send_echo(int handle, int id, int sequence, const void *bytes, int size,
    bool to_host)
{
	struct sdcmp_echo_words *body;
	int result;

	if (!sdcmp_fits(size, sizeof(*body)))
		return -1;
	body = (struct sdcmp_echo_words *)protocol_malloc(size + sizeof(*body));
	if (body == NULL)
		return -1;
	memset(body, 0, size + sizeof(*body));
	body->id = id | sequence << 16;
	memcpy(body->bytes, bytes, size);
	result = sdcmp_send(handle, to_host ? NODE_HOST : NODE_TARGET,
	    SDCMP_ECHO, to_host ? SDCMP_ECHO_HOST : SDCMP_ECHO_TARGET, body,
	    size + sizeof(*body));
	free(body);
	return result;
}
