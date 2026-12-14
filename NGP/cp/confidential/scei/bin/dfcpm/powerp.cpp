/*
 * The power board's protocol: the messages received taken apart for the handlers set for
 * them, and built.
 */

#include <stdlib.h>
#include <string.h>

#include "powerp.h"
#include "route.h"
#include "transport.h"

/* a packet: the code in the low byte of its word, the two IDs, the body */
struct powerp_message_words {
	u_int32_t code;
	u_int32_t id[2];
	u_int32_t body[0];
};

struct powerp_packet {
	struct protocol_header header;
	struct powerp_message_words words;
};

/* the body of an answer that lists values, pairs or measures */
struct powerp_answer_words {
	u_int32_t error;
	u_int32_t count;
	u_int8_t entries[0];
};

/* the body of POWERP_LIST_PARAMETERS's answer */
struct powerp_list_words {
	u_int32_t error;
	u_int32_t version;
	u_int32_t count;
	u_int8_t entries[0];
};

static protocol_handler_t handlers[POWERP_CODES];
static protocol_handler_t handler_of_others;

static int powerp_error(int handle, int code, u_int32_t *body, size_t size);
static int powerp_receive(int handle, int channel, int reserved,
    struct protocol_header *packet, void *body, size_t size);

/* the node an answer goes to: the target's, or none on a host's connection */
static inline int
powerp_answer_node(int handle)
{
	return handle < 0 ? 0 : NODE_TARGET;
}

/* the word `size' bytes after another */
static inline u_int32_t *
powerp_word_at(u_int32_t *word, size_t size)
{
	return (u_int32_t *)((u_int8_t *)word + size);
}

protocol_handler_t
powerp_get_handler(unsigned int code)
{
	return handlers[code];
}

/*
 * Whether `size' bytes fit in a packet's body beside `used' others.
 */
bool
powerp_fits(size_t size, size_t used)
{
	return size <= PROTOCOL_PACKET_MAX - sizeof(struct powerp_packet) - used;
}

void
powerp_term(void)
{
}

/*
 * Sets the handler of a code's messages, or with POWERP_ANY of all those that have none:
 * the one there was.
 */
protocol_handler_t
powerp_set_handler(unsigned int code, protocol_handler_t handler)
{
	protocol_handler_t old;

	if (code == POWERP_ANY) {
		old = handler_of_others;
		handler_of_others = handler;
		return old;
	}
	old = NULL;
	if (code < POWERP_CODES) {
		old = handlers[code];
		handlers[code] = handler;
	}
	return old;
}

/*
 * Sends a message from the CP's node: 0, or -1.
 */
int
powerp_send(int handle, int destination, int code, u_int32_t id_first, u_int32_t id_second,
    const void *body, int size)
{
	void *bytes;
	struct transport_send_buffer *buffer;
	struct powerp_packet *packet;
	u_int16_t source = route_address;
	int sent;
	int result;

	if ((size > PROTOCOL_PACKET_MAX) | (size + sizeof(*packet) > PROTOCOL_PACKET_MAX)) {
		protocol_drop(POWERP_PROTOCOL);
		return -1;
	}
	result = -1;
	sent = transport_send_get(handle, size + sizeof(*packet), &bytes, &buffer, false);
	if (sent == 0) {
		result = -1;
		if (bytes != NULL) {
			packet = (struct powerp_packet *)bytes;
			packet->header.size = ((size + sizeof(*packet)) & PROTOCOL_SIZE_MASK) |
			    PROTOCOL_VERSION << 24;
			packet->header.nodes = source | destination << 16;
			packet->header.protocol = POWERP_PROTOCOL;
			packet->words.code = code;
			packet->words.id[0] = id_first;
			packet->words.id[1] = id_second;
			packet->header.reserved = 0;
			if (size != 0)
				memcpy(packet->words.body, body, size);
			transport_send_put(handle, buffer);
			result = sent;
		}
	}
	return result;
}

int
powerp_init(void)
{
	unsigned int i;

	for (i = 0; i < POWERP_CODES; i++)
		handlers[i] = NULL;
	handler_of_others = NULL;
	protocol_register(POWERP_PROTOCOL, powerp_receive, powerp_error);
	return 0;
}

int
powerp_send_words(int handle, int destination, u_int32_t first, u_int32_t second,
    u_int8_t code, u_int32_t id_first, u_int32_t id_second)
{
	u_int32_t body[2];

	body[0] = first;
	body[1] = second;
	return powerp_send(handle, destination, code, id_first, id_second, body, sizeof(body));
}

/*
 * DCMP says a message sent did not get there: whoever waits for its answer is told.
 */
static int
powerp_error(int handle, int code, u_int32_t *body, size_t size)
{
	struct powerp_message_words *words = (struct powerp_message_words *)body;
	protocol_match_t match;
	protocol_wake_t wake;
	void *waiter;

	match = protocol_get_match();
	if (match != NULL) {
		waiter = match(POWERP_PROTOCOL, 0, words->code & 0xff, words->id[1], NULL, NULL,
		    NULL, 0);
		if (waiter != NULL) {
			wake = protocol_get_wake();
			if (wake != NULL)
				wake(waiter, code);
		}
	}
	return 0;
}

int
powerp_send_word(int handle, int destination, u_int32_t word, int code, u_int32_t id_first,
    u_int32_t id_second)
{
	return powerp_send(handle, destination, code, id_first, id_second, &word,
	    sizeof(word));
}

/*
 * Asks for the values of `count' parameters. A body that cannot be allocated is not
 * looked for.
 */
int
powerp_send_get_parameters(int handle, u_int32_t id_first, u_int32_t id_second,
    const void *parameters, int count)
{
	u_int32_t *body;
	int size = count * sizeof(*body);
	int result = -1;

	if (powerp_fits(size, sizeof(*body))) {
		body = (u_int32_t *)protocol_malloc(size + sizeof(*body));
		memset(body, 0, size + sizeof(*body));
		body[0] = count;
		if (parameters != NULL)
			memcpy(&body[1], parameters, size);
		result = powerp_send(handle, powerp_answer_node(handle), POWERP_GET_PARAMETERS,
		    id_first, id_second, body, size + sizeof(*body));
		free(body);
	}
	return result;
}

/*
 * Answers POWERP_LIST_PARAMETERS.
 */
int
powerp_send_list(int handle, u_int32_t id_first, u_int32_t id_second, u_int32_t error,
    u_int32_t version, u_int32_t count, const void *entries, size_t size)
{
	struct powerp_list_words *body;
	int result;

	if (!powerp_fits(size, sizeof(*body)))
		return -1;
	body = (struct powerp_list_words *)protocol_malloc(size + sizeof(*body));
	if (body == NULL)
		return -1;
	memset(body, 0, size + sizeof(*body));
	body->error = error;
	body->version = version;
	body->count = count;
	memcpy(body->entries, entries, size);
	result = powerp_send(handle, powerp_answer_node(handle),
	    POWERP_LIST_PARAMETERS + POWERP_ANSWER, id_first, id_second, body,
	    size + sizeof(*body));
	free(body);
	return result;
}

/*
 * Answers POWERP_GET_MEASURE_STATES: 8 bytes are sent for each state.
 */
int
powerp_send_measure_states(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t error, const void *states, int count)
{
	struct powerp_answer_words *body;
	int size = count * 2 * sizeof(u_int32_t);
	int result = -1;

	if (powerp_fits(size, sizeof(*body))) {
		body = (struct powerp_answer_words *)protocol_malloc(size + sizeof(*body));
		memset(body, 0, size + sizeof(*body));
		body->error = error;
		body->count = count;
		if (states != NULL)
			memcpy(body->entries, states, size);
		result = powerp_send(handle, powerp_answer_node(handle),
		    POWERP_GET_MEASURE_STATES + POWERP_ANSWER, id_first, id_second, body,
		    size + sizeof(*body));
		free(body);
	}
	return result;
}

/*
 * Asks for parameters to be set, `all' for the kept ones too.
 */
int
powerp_send_set_parameters(int handle, u_int32_t id_first, u_int32_t id_second,
    const void *pairs, unsigned int count, bool all)
{
	u_int32_t *body;
	size_t size = count * 2 * sizeof(*body);
	int code = all ? POWERP_SET_ALL_PARAMETERS : POWERP_SET_PARAMETERS;
	int result = -1;

	if (powerp_fits(size, sizeof(*body))) {
		body = (u_int32_t *)protocol_malloc(size + sizeof(*body));
		memset(body, 0, size + sizeof(*body));
		body[0] = count;
		if (pairs != NULL)
			memcpy(&body[1], pairs, size);
		result = powerp_send(handle, powerp_answer_node(handle), code, id_first,
		    id_second, body, size + sizeof(*body));
		free(body);
	}
	return result;
}

/*
 * Answers POWERP_GET_PARAMETERS.
 */
int
powerp_send_parameters(int handle, u_int32_t id_first, u_int32_t id_second, u_int32_t error,
    const void *pairs, int count)
{
	struct powerp_answer_words *body;
	int size = count * 2 * sizeof(u_int32_t);
	int result = -1;

	if (powerp_fits(size, sizeof(*body))) {
		body = (struct powerp_answer_words *)protocol_malloc(size + sizeof(*body));
		memset(body, 0, size + sizeof(*body));
		body->error = error;
		body->count = count;
		if (pairs != NULL)
			memcpy(body->entries, pairs, size);
		result = powerp_send(handle, powerp_answer_node(handle),
		    POWERP_GET_PARAMETERS + POWERP_ANSWER, id_first, id_second, body,
		    size + sizeof(*body));
		free(body);
	}
	return result;
}

/*
 * Answers POWERP_GET_MEASURES.
 */
int
powerp_send_measures(int handle, u_int32_t id_first, u_int32_t id_second, u_int32_t error,
    const void *measures, int count)
{
	struct powerp_answer_words *body;
	int size = count * sizeof(u_int16_t);
	int result = -1;

	if (powerp_fits(size, sizeof(*body))) {
		body = (struct powerp_answer_words *)protocol_malloc(size + sizeof(*body));
		memset(body, 0, size + sizeof(*body));
		body->error = error;
		body->count = count;
		if (measures != NULL)
			memcpy(body->entries, measures, size);
		result = powerp_send(handle, powerp_answer_node(handle),
		    POWERP_GET_MEASURES + POWERP_ANSWER, id_first, id_second, body,
		    size + sizeof(*body));
		free(body);
	}
	return result;
}

/*
 * A message received: whoever waits for it gets its bytes, and the record made of it
 * goes to them and to the code's handler. PROTOCOL_SHORT for one too short.
 */
int
powerp_receive_message(int handle, unsigned int code, u_int32_t id_first,
    u_int32_t id_second, u_int32_t *body, size_t size)
{
	struct powerp_message message;
	struct powerp_request list_request;
	struct powerp_list list;
	struct powerp_request measures_request;
	struct powerp_answer_array measures;
	struct powerp_array get;
	struct powerp_answer_array parameters;
	struct powerp_array set;
	struct powerp_word set_result;
	struct powerp_word emulation;
	struct powerp_word emulation_result;
	struct powerp_request emulation_request;
	struct powerp_value emulation_state;
	struct powerp_word mode;
	struct powerp_word mode_result;
	struct powerp_request mode_request;
	struct powerp_value mode_state;
	struct powerp_request states_request;
	struct powerp_answer_array states;
	protocol_handler_t handler;
	protocol_match_t match;
	void *waiter;
	void *record;
	void *copy;
	size_t *copy_size;

	if (code >= POWERP_CODES)
		handler = NULL;
	else
		handler = handlers[code];

	record = NULL;
	copy = NULL;
	match = protocol_get_match();
	if (match != NULL) {
		waiter = match(POWERP_PROTOCOL, 0, code, id_second, &record, &copy, &copy_size,
		    1);
		if (waiter != NULL) {
			memcpy(copy, body, size);
			*copy_size = size;
		}
	} else {
		waiter = NULL;
	}
	if (waiter == NULL && handler == NULL) {
		if (handler_of_others == NULL)
			return PROTOCOL_PASSED;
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

	switch (code) {
	case POWERP_LIST_PARAMETERS: {
		struct powerp_request *waited = (struct powerp_request *)record;

		list_request.id[0] = id_first;
		list_request.id[1] = id_second;
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
		}
		return protocol_deliver(handle, waiter, handler, &list_request, waited);
	}
	case POWERP_LIST_PARAMETERS + POWERP_ANSWER: {
		struct powerp_list *waited = (struct powerp_list *)record;
		u_int32_t *copied = (u_int32_t *)copy;
		u_int32_t *end;
		u_int32_t *entry;
		unsigned int count;
		unsigned int i;

		if (size < 3 * sizeof(body[0]))
			return PROTOCOL_SHORT;
		count = body[2];
		if (count != 0) {
			end = powerp_word_at(body, size);
			entry = &body[3];
			if (entry > end)
				return PROTOCOL_SHORT;
			for (i = 1; i != count; i++) {
				entry = powerp_word_at(entry, entry[0]);
				if (entry > end)
					return PROTOCOL_SHORT;
			}
		}
		list.id[0] = id_first;
		list.id[1] = id_second;
		list.error = body[0];
		list.count = body[2];
		list.version = body[1];
		list.entries = &body[3];
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->error = copied[0];
			waited->entries = &copied[3];
			waited->count = copied[2];
			waited->version = copied[1];
		}
		return protocol_deliver(handle, waiter, handler, &list, waited);
	}
	case POWERP_GET_MEASURES: {
		struct powerp_request *waited = (struct powerp_request *)record;

		measures_request.id[0] = id_first;
		measures_request.id[1] = id_second;
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
		}
		return protocol_deliver(handle, waiter, handler, &measures_request, waited);
	}
	case POWERP_GET_MEASURES + POWERP_ANSWER: {
		struct powerp_answer_array *waited = (struct powerp_answer_array *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < 2 * sizeof(body[0]))
			return PROTOCOL_SHORT;
		if (size < body[1] * sizeof(u_int16_t) + 2 * sizeof(body[0]))
			return PROTOCOL_SHORT;
		measures.id[0] = id_first;
		measures.id[1] = id_second;
		measures.error = body[0];
		measures.count = body[1];
		measures.entries = &body[2];
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->error = copied[0];
			waited->entries = &copied[2];
			waited->count = copied[1];
		}
		return protocol_deliver(handle, waiter, handler, &measures, waited);
	}
	case POWERP_GET_PARAMETERS: {
		struct powerp_array *waited = (struct powerp_array *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < sizeof(body[0]) ||
		    size < body[0] * sizeof(body[0]) + sizeof(body[0]))
			return PROTOCOL_SHORT;
		get.id[0] = id_first;
		get.id[1] = id_second;
		get.count = body[0];
		get.entries = &body[1];
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->count = copied[0];
			waited->entries = &copied[1];
		}
		return protocol_deliver(handle, waiter, handler, &get, waited);
	}
	case POWERP_GET_PARAMETERS + POWERP_ANSWER: {
		struct powerp_answer_array *waited = (struct powerp_answer_array *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < 2 * sizeof(body[0]))
			return PROTOCOL_SHORT;
		if (size < body[1] * 2 * sizeof(body[0]) + 2 * sizeof(body[0]))
			return PROTOCOL_SHORT;
		parameters.id[0] = id_first;
		parameters.id[1] = id_second;
		parameters.error = body[0];
		parameters.count = body[1];
		parameters.entries = &body[2];
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->error = copied[0];
			waited->entries = &copied[2];
			waited->count = copied[1];
		}
		return protocol_deliver(handle, waiter, handler, &parameters, waited);
	}
	case POWERP_SET_PARAMETERS:
	case POWERP_SET_ALL_PARAMETERS: {
		struct powerp_array *waited = (struct powerp_array *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < sizeof(body[0]) ||
		    size < body[0] * 2 * sizeof(body[0]) + sizeof(body[0]))
			return PROTOCOL_SHORT;
		set.id[0] = id_first;
		set.id[1] = id_second;
		set.count = body[0];
		set.entries = &body[1];
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->count = copied[0];
			waited->entries = &copied[1];
		}
		return protocol_deliver(handle, waiter, handler, &set, waited);
	}
	case POWERP_SET_PARAMETERS + POWERP_ANSWER:
	case POWERP_SET_ALL_PARAMETERS + POWERP_ANSWER: {
		struct powerp_word *waited = (struct powerp_word *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < sizeof(body[0]))
			return PROTOCOL_SHORT;
		set_result.id[0] = id_first;
		set_result.id[1] = id_second;
		set_result.word = body[0];
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->word = copied[0];
		}
		return protocol_deliver(handle, waiter, handler, &set_result, waited);
	}
	case POWERP_SET_EMULATION: {
		struct powerp_word *waited = (struct powerp_word *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < sizeof(body[0]))
			return PROTOCOL_SHORT;
		emulation.id[0] = id_first;
		emulation.id[1] = id_second;
		emulation.word = body[0];
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->word = copied[0];
		}
		return protocol_deliver(handle, waiter, handler, &emulation, waited);
	}
	case POWERP_SET_EMULATION + POWERP_ANSWER: {
		struct powerp_word *waited = (struct powerp_word *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < sizeof(body[0]))
			return PROTOCOL_SHORT;
		emulation_result.id[0] = id_first;
		emulation_result.id[1] = id_second;
		emulation_result.word = body[0];
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->word = copied[0];
		}
		return protocol_deliver(handle, waiter, handler, &emulation_result, waited);
	}
	case POWERP_GET_EMULATION: {
		struct powerp_request *waited = (struct powerp_request *)record;

		emulation_request.id[0] = id_first;
		emulation_request.id[1] = id_second;
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
		}
		return protocol_deliver(handle, waiter, handler, &emulation_request, waited);
	}
	case POWERP_GET_EMULATION + POWERP_ANSWER: {
		struct powerp_value *waited = (struct powerp_value *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < 2 * sizeof(body[0]))
			return PROTOCOL_SHORT;
		emulation_state.id[0] = id_first;
		emulation_state.id[1] = id_second;
		emulation_state.error = body[0];
		emulation_state.value = body[1];
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->error = copied[0];
			waited->value = copied[1];
		}
		return protocol_deliver(handle, waiter, handler, &emulation_state, waited);
	}
	case POWERP_SET_MODE: {
		struct powerp_word *waited = (struct powerp_word *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < sizeof(body[0]))
			return PROTOCOL_SHORT;
		mode.id[0] = id_first;
		mode.id[1] = id_second;
		mode.word = body[0];
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->word = copied[0];
		}
		return protocol_deliver(handle, waiter, handler, &mode, waited);
	}
	case POWERP_SET_MODE + POWERP_ANSWER: {
		struct powerp_word *waited = (struct powerp_word *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < sizeof(body[0]))
			return PROTOCOL_SHORT;
		mode_result.id[0] = id_first;
		mode_result.id[1] = id_second;
		mode_result.word = body[0];
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->word = copied[0];
		}
		return protocol_deliver(handle, waiter, handler, &mode_result, waited);
	}
	case POWERP_GET_MODE: {
		struct powerp_request *waited = (struct powerp_request *)record;

		mode_request.id[0] = id_first;
		mode_request.id[1] = id_second;
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
		}
		return protocol_deliver(handle, waiter, handler, &mode_request, waited);
	}
	case POWERP_GET_MODE + POWERP_ANSWER: {
		struct powerp_value *waited = (struct powerp_value *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < 2 * sizeof(body[0]))
			return PROTOCOL_SHORT;
		mode_state.id[0] = id_first;
		mode_state.id[1] = id_second;
		mode_state.error = body[0];
		mode_state.value = body[1];
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->error = copied[0];
			waited->value = copied[1];
		}
		return protocol_deliver(handle, waiter, handler, &mode_state, waited);
	}
	case POWERP_GET_MEASURE_STATES: {
		struct powerp_request *waited = (struct powerp_request *)record;

		states_request.id[0] = id_first;
		states_request.id[1] = id_second;
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
		}
		return protocol_deliver(handle, waiter, handler, &states_request, waited);
	}
	case POWERP_GET_MEASURE_STATES + POWERP_ANSWER: {
		struct powerp_answer_array *waited = (struct powerp_answer_array *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < 2 * sizeof(body[0]))
			return PROTOCOL_SHORT;
		if (size < body[1] * sizeof(u_int16_t) + 2 * sizeof(body[0]))
			return PROTOCOL_SHORT;
		states.id[0] = id_first;
		states.id[1] = id_second;
		states.error = body[0];
		states.count = body[1];
		states.entries = &body[2];
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->error = copied[0];
			waited->entries = &copied[2];
			waited->count = copied[1];
		}
		return protocol_deliver(handle, waiter, handler, &states, waited);
	}
	}
	return PROTOCOL_PASSED;
}

static int
powerp_receive(int handle, int channel, int reserved, struct protocol_header *packet,
    void *body, size_t size)
{
	struct powerp_message_words *words = (struct powerp_message_words *)body;

	if (size < sizeof(*words))
		return PROTOCOL_SHORT;
	return powerp_receive_message(handle, words->code & 0xff, words->id[0], words->id[1],
	    words->body, size - sizeof(*words));
}
