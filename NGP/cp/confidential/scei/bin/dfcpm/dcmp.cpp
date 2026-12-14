/*
 * DCMP: its messages taken apart for the handlers set for them, and built.
 */

#include <stdlib.h>
#include <string.h>

#include "dcmp.h"
#include "route.h"
#include "transport.h"

/* a protocol's status as its message has it */
struct dcmp_protocol_words {
	u_int32_t protocol;
	u_int32_t version;
	u_int32_t subversion;
	u_int16_t node;
	u_int16_t reserved;
	u_int8_t status;
};

struct dcmp_message_words {
	u_int32_t message;
	u_int32_t body[0];
};

struct dcmp_echo_words {
	u_int32_t id;
	u_int8_t bytes[0];
};

struct dcmp_bytes_words {
	u_int32_t size;
	u_int8_t bytes[0];
};

static protocol_handler_t handlers[DCMP_TYPES][DCMP_CODES];
static protocol_handler_t handler_of_others;

static int dcmp_receive(int handle, int channel, int reserved,
    struct protocol_header *packet, void *body, size_t size);

protocol_handler_t
dcmp_get_handler(unsigned int type, unsigned int code)
{
	return handlers[type][code];
}

/*
 * Whether `size' bytes fit in a packet's body beside `used' others.
 */
bool
dcmp_fits(size_t size, size_t used)
{
	return size <= PROTOCOL_PACKET_MAX - sizeof(struct dcmp_packet) - used;
}

void
dcmp_term(void)
{
}

/*
 * Sets the handler of a type's code, or with DCMP_ANY the one of all the messages
 * without a handler: the handler there was.
 */
protocol_handler_t
dcmp_set_handler(unsigned int type, unsigned int code, protocol_handler_t handler)
{
	protocol_handler_t old;
	protocol_handler_t *place;

	if (code == DCMP_ANY) {
		old = handler_of_others;
		handler_of_others = handler;
		return old;
	}
	old = NULL;
	if (type < DCMP_TYPES) {
		place = &handlers[type][code];
		if (code < DCMP_CODES) {
			old = *place;
			*place = handler;
		}
	}
	return old;
}

/*
 * An echo for the target, written where the caller has room for it.
 */
void
dcmp_make_echo(struct dcmp_packet *packet, int source, int destination, size_t size,
    const void *bytes)
{
	size_t total = size + sizeof(*packet);

	packet->header.nodes = source | destination << 16;
	packet->header.protocol = DCMP_PROTOCOL;
	packet->header.size = (total & PROTOCOL_SIZE_MASK) | PROTOCOL_VERSION << 24;
	packet->header.reserved = 0;
	if (total >= size + sizeof(packet->message)) {
		packet->message = DCMP_ECHO | DCMP_ECHO_TARGET << 8;
		if (bytes != NULL)
			memcpy(packet->body, bytes, size);
	}
}

/*
 * Tells the protocol of a packet that came back what went wrong with it.
 */
int
dcmp_report_error(int handle, int code, struct protocol_header *packet, size_t size)
{
	protocol_error_t error;

	error = protocol_get_error(packet->protocol & ~PROTOCOL_CHANNEL_MASK);
	if (error != NULL)
		return error(handle, code, (u_int32_t *)(packet + 1), size - sizeof(*packet));
	return 0;
}

int
dcmp_init(void)
{
	unsigned int i;

	for (i = 0; i < DCMP_TYPES * DCMP_CODES; i++)
		handlers[0][i] = NULL;
	handler_of_others = NULL;
	protocol_register(DCMP_PROTOCOL, dcmp_receive, NULL);
	return 0;
}

void
dcmp_notify(u_int32_t protocol, int event)
{
	protocol_notify_t notify = protocol_get_notify();

	if (notify != NULL)
		notify(protocol, event);
}

/*
 * Sends a message from the CP's node: 0, or -1.
 */
int
dcmp_send(int handle, int destination, int type, int code, const void *body, int size)
{
	void *bytes;
	struct transport_send_buffer *buffer;
	struct dcmp_packet *packet;
	u_int16_t source = route_address;
	int result;

	if ((size > PROTOCOL_PACKET_MAX) | (size + sizeof(*packet) > PROTOCOL_PACKET_MAX)) {
		protocol_drop(DCMP_PROTOCOL);
		return -1;
	}
	result = transport_send_get(handle, size + sizeof(*packet), &bytes, &buffer, false);
	if (result != 0)
		return -1;
	if (bytes == NULL)
		return -1;
	packet = (struct dcmp_packet *)bytes;
	packet->header.size = ((size + sizeof(*packet)) & PROTOCOL_SIZE_MASK) |
	    PROTOCOL_VERSION << 24;
	packet->header.protocol = DCMP_PROTOCOL;
	packet->header.nodes = source | destination << 16;
	packet->message = type | code << 8;
	packet->header.reserved = 0;
	if (body != NULL)
		memcpy(packet->body, body, size);
	transport_send_put(handle, buffer);
	return 0;
}

/*
 * Sends a protocol's bytes as a status, to node 0: 0, or -1.
 */
int
dcmp_send_protocol_bytes(int handle, u_int32_t protocol, int size, const void *bytes)
{
	u_int32_t *body;
	int result;

	if (!dcmp_fits(size, 2 * sizeof(*body)))
		return -1;
	body = (u_int32_t *)protocol_malloc(size + 2 * sizeof(*body));
	if (body == NULL)
		return -1;
	memset(body, 0, size + 2 * sizeof(*body));
	body[0] = protocol;
	body[1] = size;
	memcpy(&body[2], bytes, size);
	result = dcmp_send(handle, 0, DCMP_STATUS, DCMP_STATUS_PROTOCOL_BYTES,
	    body, size + 2 * sizeof(*body));
	free(body);
	return result;
}

/*
 * Sends bytes as a status, to node 0: 0, or -1.
 */
int
dcmp_send_bytes(int handle, int size, const void *bytes)
{
	struct dcmp_bytes_words *body;
	int result;

	if (!dcmp_fits(size, sizeof(*body)))
		return -1;
	body = (struct dcmp_bytes_words *)protocol_malloc(size + sizeof(*body));
	if (body == NULL)
		return -1;
	memset(body, 0, size + sizeof(*body));
	body->size = size;
	memcpy(body->bytes, bytes, size);
	result = dcmp_send(handle, 0, DCMP_STATUS, DCMP_STATUS_BYTES, body,
	    size + sizeof(*body));
	free(body);
	return result;
}

int
dcmp_send_alias(int handle, u_int32_t protocol, u_int32_t alias)
{
	struct dcmp_alias_status status;

	status.alias = alias;
	status.protocol = protocol;
	return dcmp_send(handle, NODE_HOST, DCMP_STATUS, DCMP_STATUS_ALIAS, &status,
	    sizeof(status));
}

int
dcmp_send_protocol_status(int handle, u_int32_t protocol, u_int32_t version,
    u_int32_t subversion, u_int32_t node, u_int32_t status)
{
	struct dcmp_protocol_status words;

	words.protocol = protocol;
	words.version = version;
	words.subversion = subversion;
	words.node = node;
	words.status = status;
	return dcmp_send(handle, NODE_HOST, DCMP_STATUS, DCMP_STATUS_PROTOCOL, &words,
	    sizeof(words));
}

/*
 * Sends an echo, to the target or to the host: 0, or -1.
 */
int
dcmp_send_echo(int handle, int id, int sequence, const void *bytes, int size, bool to_host)
{
	struct dcmp_echo_words *body;
	int result;

	if (!dcmp_fits(size, sizeof(*body)))
		return -1;
	body = (struct dcmp_echo_words *)protocol_malloc(size + sizeof(*body));
	if (body == NULL)
		return -1;
	memset(body, 0, size + sizeof(*body));
	body->id = id | sequence << 16;
	memcpy(body->bytes, bytes, size);
	result = dcmp_send(handle, to_host ? NODE_HOST : NODE_TARGET,
	    DCMP_ECHO, to_host ? DCMP_ECHO_HOST : DCMP_ECHO_TARGET, body,
	    size + sizeof(*body));
	free(body);
	return result;
}

int
dcmp_send_word(int handle, int destination, u_int32_t word, int type, u_int8_t code)
{
	u_int32_t body = word;

	return dcmp_send(handle, destination, type, code, &body, sizeof(body));
}

int
dcmp_receive_message(int handle, unsigned int type, unsigned int code, u_int32_t *body,
    size_t size)
{
	u_int32_t started;
	u_int32_t stopped;
	u_int32_t space;
	struct dcmp_power_status power;
	struct dcmp_pair pair;
	struct dcmp_alias_status alias;
	struct dcmp_bytes bytes;
	struct dcmp_echo target_echo;
	struct dcmp_echo host_echo;
	struct dcmp_protocol_bytes protocol_bytes;
	struct dcmp_system_error system_error;
	struct dcmp_error error;
	struct dcmp_message message;
	struct dcmp_protocol_status protocol;
	protocol_handler_t handler;
	protocol_notify_t notify;

	if (type == DCMP_ERROR) {
		if (code < DCMP_ERROR_CODES) {
			protocol_error_t report;

			report = protocol_get_error(body[2] & ~PROTOCOL_CHANNEL_MASK);
			if (report != NULL)
				report(handle, code, &body[4],
				    size - sizeof(struct protocol_header));
		}
	}

	if (code >= DCMP_CODES || type >= DCMP_TYPES ||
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
	case DCMP_CONNECT:
		switch (code) {
		case DCMP_CONNECT_UP:
		case DCMP_CONNECT_DOWN:
		case 2:
		case 3:
			return handler(handle, NULL);
		case DCMP_CONNECT_START:
			if (size < sizeof(started))
				return PROTOCOL_SHORT;
			started = body[0];
			return handler(handle, &started);
		case DCMP_CONNECT_STOP:
			if (size < sizeof(stopped))
				return PROTOCOL_SHORT;
			stopped = body[0];
			return handler(handle, &stopped);
		case DCMP_CONNECT_PAIR:
			if (size < sizeof(body[0]))
				return PROTOCOL_SHORT;
			pair.first = body[0] & 0xff;
			pair.second = body[0] >> 8 & 0xff;
			return handler(handle, &pair);
		}
		break;
	case DCMP_ECHO:
		switch (code) {
		case DCMP_ECHO_TARGET:
			if (size < sizeof(body[0]) + DCMP_ECHO_SIZE)
				return PROTOCOL_SHORT;
			target_echo.id = body[0];
			target_echo.sequence = body[0] >> 16;
			target_echo.bytes = &body[1];
			target_echo.size = size - sizeof(body[0]);
			return handler(handle, &target_echo);
		case DCMP_ECHO_HOST:
			if (size < sizeof(body[0]) + DCMP_ECHO_SIZE)
				return PROTOCOL_SHORT;
			host_echo.id = body[0];
			host_echo.sequence = body[0] >> 16;
			host_echo.bytes = &body[1];
			host_echo.size = size - sizeof(body[0]);
			return handler(handle, &host_echo);
		}
		break;
	case DCMP_STATUS:
		switch (code) {
		case DCMP_STATUS_CONNECTION:
			return handler(handle, NULL);
		case DCMP_STATUS_PROTOCOL: {
			struct dcmp_protocol_words *words;

			if (size < sizeof(protocol))
				return PROTOCOL_SHORT;
			words = (struct dcmp_protocol_words *)body;
			protocol.protocol = words->protocol;
			protocol.version = words->version;
			protocol.subversion = words->subversion;
			protocol.node = words->node;
			protocol.status = words->status;
			if (protocol.status == 0) {
				notify = protocol_get_notify();
				if (notify != NULL)
					notify(protocol.protocol, DCMP_EVENT_PROTOCOL);
			}
			return handler(handle, &protocol);
		}
		case DCMP_STATUS_ALIAS:
			if (size < sizeof(alias))
				return PROTOCOL_SHORT;
			alias.protocol = body[0];
			alias.alias = body[1];
			return handler(handle, &alias);
		case DCMP_STATUS_SPACE:
			space = body[0];
			return handler(handle, &space);
		case DCMP_STATUS_POWER:
			if (size < sizeof(power))
				return PROTOCOL_SHORT;
			power.kind = body[0];
			power.state = body[0] >> 8;
			power.parameters[0] = body[0] >> 16;
			power.parameters[1] = body[0] >> 24;
			if (power.state == DCMP_POWER_STATE_TOLD) {
				if (power.kind == DCMP_POWER_KIND_FIRST) {
					notify = protocol_get_notify();
					if (notify != NULL)
						notify(PROTOCOL_ALL, DCMP_EVENT_POWER_FIRST);
				} else if (power.kind == DCMP_POWER_KIND_SECOND) {
					notify = protocol_get_notify();
					if (notify != NULL)
						notify(PROTOCOL_ALL, DCMP_EVENT_POWER_SECOND);
				}
			}
			return handler(handle, &power);
		case DCMP_STATUS_BYTES:
			if (size < sizeof(body[0]) || size < body[0] + sizeof(body[0]))
				return PROTOCOL_SHORT;
			bytes.size = body[0];
			bytes.bytes = &body[1];
			notify = protocol_get_notify();
			if (notify != NULL)
				notify(PROTOCOL_ALL, DCMP_EVENT_BYTES);
			return handler(handle, &bytes);
		case DCMP_STATUS_PROTOCOL_BYTES:
			if (size < 2 * sizeof(body[0]) || size < body[1] + 2 * sizeof(body[0]))
				return PROTOCOL_SHORT;
			protocol_bytes.protocol = body[0];
			protocol_bytes.size = body[1];
			protocol_bytes.bytes = &body[2];
			notify = protocol_get_notify();
			if (notify != NULL)
				notify(protocol_bytes.protocol, DCMP_EVENT_PROTOCOL);
			return handler(handle, &protocol_bytes);
		case DCMP_STATUS_SYSTEM_ERROR:
			if (size < 2 * sizeof(body[0]) || size < body[1] + 2 * sizeof(body[0]))
				return PROTOCOL_SHORT;
			system_error.type = body[0];
			system_error.size = body[1];
			system_error.bytes = &body[2];
			return handler(handle, &system_error);
		}
		break;
	case DCMP_ERROR:
		switch (code) {
		case 0:
		case 1:
		case 2:
		case 3:
		case 4:
			error.code = code & 0xff;
			error.packet = (struct protocol_header *)body;
			error.size = size;
			return handler(handle, &error);
		}
		break;
	}
	return PROTOCOL_PASSED;
}

static int
dcmp_receive(int handle, int channel, int reserved, struct protocol_header *packet,
    void *body, size_t size)
{
	struct dcmp_message_words *words = (struct dcmp_message_words *)body;

	if (size < sizeof(words->message))
		return PROTOCOL_SHORT;
	return dcmp_receive_message(handle, words->message & 0xff,
	    words->message >> 8 & 0xff, words->body, size - sizeof(words->message));
}
