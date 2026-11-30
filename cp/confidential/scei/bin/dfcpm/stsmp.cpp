/*
 * STSMP: its messages taken apart for the handlers set for them or for whoever waits
 * for one, and built; the parameters a message lists, written one by one.
 */

#include <stdlib.h>
#include <string.h>

#include "route.h"
#include "stsmp.h"
#include "transport.h"

/* a message after the packet's header */
struct stsmp_message_words {
	u_int32_t message;	/* its type, its code 8 bits up, 16 bits of its own above */
	u_int32_t id[2];
	u_int32_t body[0];
};

struct stsmp_packet {
	struct protocol_header header;
	struct stsmp_message_words words;
};

/* the body of STSMP_BOOT_PARAM_SET */
struct stsmp_parameter_words {
	u_int16_t count;	/* 0 counts as 1 */
	u_int16_t reserved;
	u_int32_t parameters[0];
};

/* the words of a parameter before its name */
#define PARAMETER_SIZE		0
#define PARAMETER_NAME_SIZE	1
#define PARAMETER_NAME		2
#define PARAMETER_VALUE_WORD	2
#define PARAMETER_VALUE		3

struct stsmp_parameters_body {
	u_int32_t count;
	u_int8_t parameters[0];
};

static protocol_handler_t handlers[STSMP_TYPES][STSMP_CODES];
static protocol_handler_t handler_of_others;

static int stsmp_error(int handle, int code, u_int32_t *body, size_t size);
static int stsmp_receive(int handle, int channel, int reserved,
    struct protocol_header *packet, void *body, size_t size);

/* a string's length, counted no further than STSMP_NAME_MAX */
static inline size_t
stsmp_length(const char *string)
{
	size_t length = 0;

	if (string[0] != '\0') {
		do {
			length++;
		} while (string[length] != '\0' && length < STSMP_NAME_MAX);
	}
	return length;
}

/* a string's size with its NUL, in whole words */
static inline size_t
stsmp_padded(size_t length)
{
	return (length + 1 + 3) & ~3;
}

static inline u_int32_t *
stsmp_word_at(u_int32_t *words, size_t offset)
{
	return (u_int32_t *)((char *)words + offset);
}

/* the sizes of `count' parameters together, 0 when they pass `room' */
static inline size_t
stsmp_parameters_size(u_int32_t *parameter, unsigned int count, size_t room)
{
	size_t size = parameter[PARAMETER_SIZE];
	unsigned int i;

	if (size > room)
		return 0;
	parameter = stsmp_word_at(parameter, size);
	for (i = 1; i < count; i++) {
		size += parameter[PARAMETER_SIZE];
		parameter = stsmp_word_at(parameter, parameter[PARAMETER_SIZE]);
		if (size > room)
			return 0;
	}
	return size;
}

protocol_handler_t
stsmp_get_handler(unsigned int type, unsigned int code)
{
	return handlers[type][code];
}

/*
 * Whether `size' bytes fit in a packet's body beside `used' others.
 */
bool
stsmp_fits(size_t size, size_t used)
{
	return size <= PROTOCOL_PACKET_MAX - sizeof(struct stsmp_packet) - used;
}

void
stsmp_term(void)
{
}

/*
 * Sets the handler of a type's code, or with STSMP_ANY the one of all the messages
 * without a handler: the handler there was.
 */
protocol_handler_t
stsmp_set_handler(unsigned int type, unsigned int code, protocol_handler_t handler)
{
	protocol_handler_t old;
	protocol_handler_t *place;

	if (code == STSMP_ANY) {
		old = handler_of_others;
		handler_of_others = handler;
		return old;
	}
	old = NULL;
	if (type < STSMP_TYPES) {
		place = &handlers[type][code];
		if (code < STSMP_CODES) {
			old = *place;
			*place = handler;
		}
	}
	return old;
}

/*
 * The number of parameters, at the head of the body that lists them.
 */
u_int32_t *
stsmp_put_count(u_int32_t *body, u_int32_t count)
{
	body[0] = count;
	return body;
}

/*
 * The word before a parameter's value, after its name of `name_size' bytes.
 */
u_int32_t *
stsmp_put_value_word(u_int32_t *parameter, size_t name_size, int size, int type)
{
	*stsmp_word_at(parameter, name_size + PARAMETER_VALUE_WORD * sizeof(parameter[0])) =
	    size | type << 16;
	return parameter;
}

/*
 * A parameter's name: the bytes it takes, padding and all.
 */
size_t
stsmp_put_name(u_int32_t *parameter, const char *name)
{
	size_t length = stsmp_length(name);
	size_t padded = stsmp_padded(length);

	parameter[PARAMETER_NAME_SIZE] = length + 1;
	stsmp_word_at(parameter, padded)[PARAMETER_NAME - 1] = 0;
	memcpy(&parameter[PARAMETER_NAME], name, length + 1);
	return padded;
}

/*
 * A message written where the caller has `room' for it: 0, or -1 without the room.
 */
int
stsmp_make_message(u_int32_t *message, size_t room, int type, int code, u_int16_t upper,
    u_int32_t id_first, u_int32_t id_second, size_t size, const void *bytes)
{
	struct stsmp_message_words *words = (struct stsmp_message_words *)message;

	if (size + sizeof(*words) > room)
		return -1;
	words->message = type | code << 8 | upper << 16;
	words->id[0] = id_first;
	words->id[1] = id_second;
	if (size != 0)
		memcpy(words->body, bytes, size);
	return 0;
}

int
stsmp_init(void)
{
	unsigned int i;

	for (i = 0; i < STSMP_TYPES * STSMP_CODES; i++)
		handlers[0][i] = NULL;
	handler_of_others = NULL;
	protocol_register(STSMP_PROTOCOL, stsmp_receive, stsmp_error);
	return 0;
}

/*
 * DCMP says a message sent did not get there: whoever waits for its answer is told.
 */
static int
stsmp_error(int handle, int code, u_int32_t *body, size_t size)
{
	struct stsmp_message_words *words = (struct stsmp_message_words *)body;
	protocol_match_t match;
	protocol_wake_t wake;
	void *waiter;

	match = protocol_get_match();
	if (match != NULL) {
		waiter = match(STSMP_PROTOCOL, words->message & 0xff,
		    words->message >> 8 & 0xff, words->id[1], NULL, NULL, NULL, 0);
		if (waiter != NULL) {
			wake = protocol_get_wake();
			if (wake != NULL)
				wake(waiter, code);
		}
	}
	return 0;
}

int
stsmp_receive_message(int handle, unsigned int type, unsigned int code, u_int32_t id_first,
    u_int32_t id_second, u_int32_t *body, size_t size)
{
	struct stsmp_word word;
	struct stsmp_target_status status;
	struct stsmp_parameters parameters;
	struct stsmp_message message;
	protocol_handler_t handler;
	protocol_match_t match;
	void *waiter;
	void *record;
	void *copy;
	size_t *copy_size;

	if (type >= STSMP_TYPES || code >= STSMP_CODES)
		handler = NULL;
	else
		handler = handlers[type][code];

	copy = NULL;
	record = NULL;
	waiter = NULL;
	match = protocol_get_match();
	if (match != NULL) {
		waiter = match(STSMP_PROTOCOL, type, code, id_second, &record, &copy,
		    &copy_size, 1);
		if (waiter != NULL) {
			memcpy(copy, body, size);
			*copy_size = size;
		}
	}
	if (waiter == NULL && handler == NULL) {
		if (handler_of_others == NULL)
			return PROTOCOL_PASSED;
		message.type = type;
		message.code = code;
		message.id[0] = id_first;
		message.id[1] = id_second;
		message.body = body;
		message.size = size;
		return handler_of_others(handle, &message);
	}

	/* the waiter's record of the message, which protocol_deliver gets too */
	if (waiter == NULL)
		record = NULL;

	if (type == STSMP_BOOT_PARAM) {
		struct stsmp_parameter_words *words = (struct stsmp_parameter_words *)body;
		struct stsmp_parameter_words *copied = (struct stsmp_parameter_words *)copy;
		struct stsmp_parameters *waited = (struct stsmp_parameters *)record;
		u_int32_t *end;
		u_int32_t *parameter;
		unsigned int count;
		unsigned int i;

		if (code != STSMP_BOOT_PARAM_SET)
			return PROTOCOL_PASSED;
		if (size < sizeof(*words))
			return PROTOCOL_SHORT;
		end = stsmp_word_at(body, size);
		count = words->count != 0 ? words->count : 1;
		parameter = words->parameters;
		if (parameter > end)
			return PROTOCOL_SHORT;
		for (i = 1; i < count; i++) {
			parameter = stsmp_word_at(parameter, parameter[PARAMETER_SIZE]);
			if (parameter > end)
				return PROTOCOL_SHORT;
		}
		parameters.id[0] = id_first;
		parameters.id[1] = id_second;
		parameters.count = words->count != 0 ? words->count : 1;
		parameters.size = stsmp_parameters_size(words->parameters,
		    words->count != 0 ? words->count : 1, size - sizeof(*words));
		parameters.parameters = words->parameters;
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->count = copied->count != 0 ? copied->count : 1;
			waited->parameters = copied->parameters;
			waited->size = stsmp_parameters_size(copied->parameters,
			    copied->count != 0 ? copied->count : 1, size - sizeof(*words));
		}
		return protocol_deliver(handle, waiter, handler, &parameters, waited);
	}
	if (type == STSMP_TARGET_STATUS) {
		struct stsmp_target_status *waited = (struct stsmp_target_status *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (code != STSMP_TARGET_STATUS_SET)
			return PROTOCOL_PASSED;
		if (size < sizeof(body[0]))
			return PROTOCOL_SHORT;
		status.status = body[0];
		status.id[0] = id_first;
		status.id[1] = id_second;
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->status = copied[0];
		}
		return protocol_deliver(handle, waiter, handler, &status, waited);
	}
	if (type == STSMP_WORD && code == STSMP_WORD_CODE) {
		struct stsmp_word *waited = (struct stsmp_word *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < sizeof(body[0]))
			return PROTOCOL_SHORT;
		word.word = body[0];
		word.id[0] = id_first;
		word.id[1] = id_second;
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->word = copied[0];
		}
		return protocol_deliver(handle, waiter, handler, &word, waited);
	}
	return PROTOCOL_PASSED;
}

static int
stsmp_receive(int handle, int channel, int reserved, struct protocol_header *packet,
    void *body, size_t size)
{
	struct stsmp_message_words *words = (struct stsmp_message_words *)body;

	if (size < sizeof(*words))
		return PROTOCOL_SHORT;
	return stsmp_receive_message(handle, words->message & 0xff,
	    words->message >> 8 & 0xff, words->id[0], words->id[1], words->body,
	    size - sizeof(*words));
}

/*
 * Sends a message from the CP's node: 0, or -1.
 */
int
stsmp_send(int handle, int destination, int type, int code, u_int32_t id_first,
    u_int32_t id_second, const void *body, size_t size, u_int8_t upper)
{
	void *bytes;
	struct transport_send_buffer *buffer;
	struct stsmp_packet *packet;
	u_int16_t source = route_address;
	size_t total = size + sizeof(*packet);
	int result;

	if (size > PROTOCOL_PACKET_MAX || total > PROTOCOL_PACKET_MAX) {
		protocol_drop(STSMP_PROTOCOL);
		return -1;
	}
	bytes = NULL;
	buffer = NULL;
	result = transport_send_get(handle, total, &bytes, &buffer, false);
	if (result != 0)
		return -1;
	if (bytes == NULL)
		return -1;
	packet = (struct stsmp_packet *)bytes;
	packet->header.size = (total & PROTOCOL_SIZE_MASK) | PROTOCOL_VERSION << 24;
	packet->header.nodes = source | destination << 16;
	packet->header.protocol = STSMP_PROTOCOL;
	packet->words.message = type | code << 8 | upper << 16;
	packet->words.id[0] = id_first;
	packet->words.id[1] = id_second;
	packet->header.reserved = 0;
	if (size != 0)
		memcpy(packet->words.body, body, size);
	transport_send_put(handle, buffer);
	return 0;
}

/*
 * Sends the host's node `count' parameters, written one after the other: 0, or -1.
 */
int
stsmp_send_parameters(int handle, u_int32_t id_first, u_int32_t id_second, u_int32_t count,
    int size, const void *parameters)
{
	struct stsmp_parameters_body *body;
	int result;

	if (!stsmp_fits(size, sizeof(*body)))
		return -1;
	body = (struct stsmp_parameters_body *)protocol_malloc(size + sizeof(*body));
	if (body == NULL)
		return -1;
	memset(body, 0, size + sizeof(*body));
	body->count = count;
	memcpy(body->parameters, parameters, size);
	result = stsmp_send(handle, NODE_HOST, STSMP_BOOT_PARAM,
	    STSMP_BOOT_PARAM_SET, id_first, id_second, body,
	    size + sizeof(*body), 0);
	free(body);
	return result;
}

int
stsmp_send_words(int handle, int destination, u_int32_t first, u_int32_t second,
    u_int8_t type, u_int8_t code, u_int32_t id_first, u_int32_t id_second)
{
	u_int32_t body[2];

	body[0] = first;
	body[1] = second;
	return stsmp_send(handle, destination, type, code, id_first, id_second, body,
	    sizeof(body), 0);
}

int
stsmp_send_word(int handle, int destination, u_int32_t word, int type, u_int8_t code,
    u_int32_t id_first, u_int32_t id_second)
{
	u_int32_t body = word;

	return stsmp_send(handle, destination, type, code, id_first, id_second, &body,
	    sizeof(body), 0);
}

/*
 * The four that follow write one parameter each, and give its size. After the name come
 * the value's word and the value: PARAMETER_VALUE_WORD and PARAMETER_VALUE count from
 * the name's end.
 */
size_t
stsmp_put_none(u_int32_t *parameter, const char *name)
{
	size_t padded = stsmp_put_name(parameter, name);
	size_t size = padded + (PARAMETER_VALUE + 1) * sizeof(parameter[0]);

	parameter[PARAMETER_SIZE] = size;
	stsmp_put_value_word(parameter, padded, sizeof(parameter[0]), STSMP_VALUE_NONE);
	*stsmp_word_at(parameter, padded + PARAMETER_VALUE * sizeof(parameter[0])) = 0;
	return size;
}

size_t
stsmp_put_string(u_int32_t *parameter, const char *name, const char *string)
{
	size_t length = stsmp_length(string);
	size_t string_padded = stsmp_padded(length);
	size_t padded = stsmp_put_name(parameter, name);
	size_t value = padded + PARAMETER_VALUE * sizeof(parameter[0]);
	size_t size = value + string_padded;

	parameter[PARAMETER_SIZE] = size;
	stsmp_put_value_word(parameter, padded, length + 1, STSMP_VALUE_STRING);
	stsmp_word_at(parameter, value + string_padded)[-1] = 0;
	memcpy(stsmp_word_at(parameter, value), string, length + 1);
	return size;
}

size_t
stsmp_put_integer(u_int32_t *parameter, const char *name, u_int32_t integer)
{
	size_t padded = stsmp_put_name(parameter, name);
	size_t size = padded + (PARAMETER_VALUE + 1) * sizeof(parameter[0]);

	parameter[PARAMETER_SIZE] = size;
	stsmp_put_value_word(parameter, padded, sizeof(integer), STSMP_VALUE_INTEGER);
	*stsmp_word_at(parameter, padded + PARAMETER_VALUE * sizeof(parameter[0])) = integer;
	return size;
}

size_t
stsmp_put_bytes(u_int32_t *parameter, const char *name, const void *bytes, size_t size)
{
	size_t bytes_padded = (size + 3) & ~3;
	size_t padded = stsmp_put_name(parameter, name);
	size_t value = padded + PARAMETER_VALUE * sizeof(parameter[0]);
	size_t total = bytes_padded + PARAMETER_VALUE * sizeof(parameter[0]) + padded;

	parameter[PARAMETER_SIZE] = total;
	stsmp_put_value_word(parameter, padded, size, STSMP_VALUE_BYTES);
	if (bytes_padded != 0) {
		stsmp_word_at(parameter, value + bytes_padded)[-1] = 0;
		memcpy(stsmp_word_at(parameter, value), bytes, size);
	}
	return total;
}
