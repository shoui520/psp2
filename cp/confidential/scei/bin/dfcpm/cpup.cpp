/*
 * CPUP: the messages received taken apart for the handlers set for them, and built.
 */

#include <stdlib.h>
#include <string.h>

#include "cpup.h"
#include "route.h"
#include "transport.h"

/* a packet: the code in the low byte of its word, the two IDs, the body */
struct cpup_message_words {
	u_int32_t code;
	u_int32_t id[2];
	u_int32_t body[0];
};

struct cpup_packet {
	struct protocol_header header;
	struct cpup_message_words words;
};

/* the body of CPUP_GET_SERIAL_ID's answer */
struct cpup_serial_id_words {
	u_int32_t error;
	u_int32_t size;
	u_int8_t bytes[0];
};

/* the body of CPUP_TRANSFER_PACKAGE */
struct cpup_package_words {
	u_int32_t context;
	u_int32_t offset;
	u_int32_t size;
	u_int8_t bytes[0];
};

static protocol_handler_t handlers[CPUP_CODES];
static protocol_handler_t handler_of_others;

static int cpup_error(int handle, int code, u_int32_t *body, size_t size);
static int cpup_receive(int handle, int channel, int reserved,
    struct protocol_header *packet, void *body, size_t size);

/* the node an answer goes to: the target's, or none on a host's connection */
static inline int
cpup_answer_node(int handle)
{
	return handle < 0 ? 0 : NODE_TARGET;
}

protocol_handler_t
cpup_get_handler(unsigned int code)
{
	return handlers[code];
}

/*
 * Whether `size' bytes fit in a packet's body beside `used' others.
 */
bool
cpup_fits(size_t size, size_t used)
{
	return size <= PROTOCOL_PACKET_MAX - sizeof(struct cpup_packet) - used;
}

void
cpup_term(void)
{
}

/*
 * Sets the handler of a code's messages, or with CPUP_ANY of all those that have none:
 * the one there was.
 */
protocol_handler_t
cpup_set_handler(unsigned int code, protocol_handler_t handler)
{
	protocol_handler_t old;

	if (code == CPUP_ANY) {
		old = handler_of_others;
		handler_of_others = handler;
		return old;
	}
	old = NULL;
	if (code < CPUP_CODES) {
		old = handlers[code];
		handlers[code] = handler;
	}
	return old;
}

/*
 * Sends a message from the CP's node: 0, or -1.
 */
int
cpup_send(int handle, int destination, int code, u_int32_t id_first, u_int32_t id_second,
    const void *body, int size)
{
	void *bytes;
	struct transport_send_buffer *buffer;
	struct cpup_packet *packet;
	u_int16_t source = route_address;
	int sent;
	int result;

	if ((size > PROTOCOL_PACKET_MAX) | (size + sizeof(*packet) > PROTOCOL_PACKET_MAX)) {
		protocol_drop(CPUP_PROTOCOL);
		return -1;
	}
	result = -1;
	sent = transport_send_get(handle, size + sizeof(*packet), &bytes, &buffer, false);
	if (sent == 0) {
		result = -1;
		if (bytes != NULL) {
			packet = (struct cpup_packet *)bytes;
			packet->header.size = ((size + sizeof(*packet)) & PROTOCOL_SIZE_MASK) |
			    PROTOCOL_VERSION << 24;
			packet->header.nodes = source | destination << 16;
			packet->header.protocol = CPUP_PROTOCOL;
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
cpup_init(void)
{
	unsigned int i;

	for (i = 0; i < CPUP_CODES; i++)
		handlers[i] = NULL;
	handler_of_others = NULL;
	protocol_register(CPUP_PROTOCOL, cpup_receive, cpup_error);
	return 0;
}

int
cpup_send_word(int handle, int destination, u_int32_t word, int code, u_int32_t id_first,
    u_int32_t id_second)
{
	return cpup_send(handle, destination, code, id_first, id_second, &word, sizeof(word));
}

/*
 * DCMP says a message sent did not get there: whoever waits for its answer is told.
 */
static int
cpup_error(int handle, int code, u_int32_t *body, size_t size)
{
	struct cpup_message_words *words = (struct cpup_message_words *)body;
	protocol_match_t match;
	protocol_wake_t wake;
	void *waiter;

	match = protocol_get_match();
	if (match != NULL) {
		waiter = match(CPUP_PROTOCOL, 0, words->code & 0xff, words->id[1], NULL, NULL,
		    NULL, 0);
		if (waiter != NULL) {
			wake = protocol_get_wake();
			if (wake != NULL)
				wake(waiter, code);
		}
	}
	return 0;
}

/*
 * Answers CPUP_GET_SERIAL_ID, to the CP's node: no error, the ID's size, the ID.
 */
int
cpup_send_serial_id(int handle, u_int32_t id_first, u_int32_t id_second, size_t size,
    const void *bytes)
{
	struct cpup_serial_id_words *body;
	int result;

	if (!cpup_fits(size, sizeof(*body)))
		return -1;
	body = (struct cpup_serial_id_words *)protocol_malloc(size + sizeof(*body));
	if (body == NULL)
		return -1;
	memset(body, 0, size + sizeof(*body));
	body->size = size;
	memcpy(body->bytes, bytes, size);
	result = cpup_send(handle, NODE_CP, CPUP_GET_SERIAL_ID + CPUP_ANSWER, id_first,
	    id_second, body, size + sizeof(*body));
	free(body);
	return result;
}

/*
 * Asks for the clock to be set, without an activation key.
 */
int
cpup_send_set_rtc(int handle, u_int32_t id_first, u_int32_t id_second, u_int32_t flags,
    u_int32_t rtc, u_int32_t reserved)
{
	u_int32_t body[3 + CPUP_KEY_WORDS] = { flags, rtc, reserved };

	return cpup_send(handle, cpup_answer_node(handle), CPUP_SET_RTC, id_first, id_second,
	    &body, sizeof(body));
}

/*
 * Answers CPUP_GET_RTC.
 */
int
cpup_send_rtc(int handle, u_int32_t id_first, u_int32_t id_second, u_int32_t error,
    u_int32_t rtc, u_int32_t reserved)
{
	u_int32_t body[3];

	body[0] = error;
	body[1] = rtc;
	body[2] = reserved;
	return cpup_send(handle, cpup_answer_node(handle), CPUP_GET_RTC + CPUP_ANSWER,
	    id_first, id_second, body, sizeof(body));
}

/*
 * Answers CPUP_GET_PROGRESS.
 */
int
cpup_send_progress(int handle, u_int32_t id_first, u_int32_t id_second, u_int32_t error,
    u_int32_t progress, u_int32_t progress_second, u_int32_t progress_third)
{
	u_int32_t body[4];

	body[0] = error;
	body[1] = progress;
	body[2] = progress_second;
	body[3] = progress_third;
	return cpup_send(handle, cpup_answer_node(handle), CPUP_GET_PROGRESS + CPUP_ANSWER,
	    id_first, id_second, body, sizeof(body));
}

/*
 * Answers CPUP_INQUIRE_VERSION.
 */
int
cpup_send_version(int handle, u_int32_t id_first, u_int32_t id_second, u_int32_t error,
    u_int32_t protocol_version, u_int32_t package_version, u_int32_t board_version,
    u_int32_t additional, u_int32_t additional_second)
{
	u_int32_t body[6];

	body[0] = error;
	body[1] = protocol_version;
	body[2] = package_version;
	body[3] = board_version;
	body[4] = additional;
	body[5] = additional_second;
	return cpup_send(handle, cpup_answer_node(handle), CPUP_INQUIRE_VERSION + CPUP_ANSWER,
	    id_first, id_second, body, sizeof(body));
}

int
cpup_send_words(int handle, int destination, u_int32_t first, u_int32_t second,
    u_int8_t code, u_int32_t id_first, u_int32_t id_second)
{
	u_int32_t body[2];

	body[0] = first;
	body[1] = second;
	return cpup_send(handle, destination, code, id_first, id_second, body, sizeof(body));
}

/*
 * Sends a piece of an update package to the CP's node.
 */
int
cpup_send_package(int handle, u_int32_t id_first, u_int32_t id_second, u_int32_t context,
    u_int32_t offset, size_t size, const void *bytes)
{
	struct cpup_package_words *body;
	int result;

	if (!cpup_fits(size, sizeof(*body)))
		return -1;
	body = (struct cpup_package_words *)protocol_malloc(size + sizeof(*body));
	if (body == NULL)
		return -1;
	memset(body, 0, size + sizeof(*body));
	body->context = context;
	body->offset = offset;
	body->size = size;
	memcpy(body->bytes, bytes, size);
	result = cpup_send(handle, NODE_CP, CPUP_TRANSFER_PACKAGE, id_first, id_second, body,
	    size + sizeof(*body));
	free(body);
	return result;
}

/*
 * A message received: whoever waits for it gets its bytes, and the record made of it
 * goes to them and to the code's handler. PROTOCOL_SHORT for one too short.
 */
int
cpup_receive_message(int handle, unsigned int code, u_int32_t id_first, u_int32_t id_second,
    u_int32_t *body, size_t size)
{
	struct cpup_message message;
	struct cpup_request version_request;
	struct cpup_version version;
	struct cpup_enter_update enter;
	struct cpup_update_context context;
	struct cpup_package package;
	struct cpup_word transfer_result;
	struct cpup_word abort;
	struct cpup_word abort_result;
	struct cpup_word trigger;
	struct cpup_word trigger_result;
	struct cpup_word progress_request;
	struct cpup_progress progress;
	struct cpup_word start;
	struct cpup_word start_result;
	struct cpup_word command;
	struct cpup_word command_result;
	struct cpup_word rtc_result;
	struct cpup_word rtc_request;
	struct cpup_rtc rtc;
	struct cpup_set_rtc set_rtc;
	struct cpup_request serial_request;
	struct cpup_serial_id serial;
	protocol_handler_t handler;
	protocol_match_t match;
	void *waiter;
	void *record;
	void *copy;
	size_t *copy_size;

	if (code >= CPUP_CODES)
		handler = NULL;
	else
		handler = handlers[code];

	record = NULL;
	copy = NULL;
	match = protocol_get_match();
	if (match != NULL) {
		waiter = match(CPUP_PROTOCOL, 0, code, id_second, &record, &copy, &copy_size,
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
	case CPUP_INQUIRE_VERSION: {
		struct cpup_request *waited = (struct cpup_request *)record;

		version_request.id[0] = id_first;
		version_request.id[1] = id_second;
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
		}
		return protocol_deliver(handle, waiter, handler, &version_request, waited);
	}
	case CPUP_INQUIRE_VERSION + CPUP_ANSWER: {
		struct cpup_version *waited = (struct cpup_version *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < 4 * sizeof(body[0]))
			return PROTOCOL_SHORT;
		version.id[0] = id_first;
		version.id[1] = id_second;
		version.error = body[0];
		version.protocol_version = body[1];
		version.package_version = body[2];
		version.board_version = body[3];
		version.additional[0] = 0;
		version.additional[1] = 0;
		if (size == 6 * sizeof(body[0])) {
			version.additional[0] = body[4];
			version.additional[1] = body[5];
		}
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->error = copied[0];
			waited->protocol_version = copied[1];
			waited->package_version = copied[2];
			waited->board_version = copied[3];
			waited->additional[1] = 0;
			waited->additional[0] = 0;
			if (size == 6 * sizeof(body[0])) {
				waited->additional[0] = copied[4];
				waited->additional[1] = copied[5];
			}
		}
		return protocol_deliver(handle, waiter, handler, &version, waited);
	}
	case CPUP_ENTER_UPDATE: {
		struct cpup_enter_update *waited = (struct cpup_enter_update *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < 2 * sizeof(body[0]))
			return PROTOCOL_SHORT;
		enter.id[0] = id_first;
		enter.id[1] = id_second;
		enter.reserved = body[0];
		enter.package_size = body[1];
		enter.options = 0;
		if (size == 3 * sizeof(body[0]))
			enter.options = body[2];
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->reserved = copied[0];
			waited->package_size = copied[1];
			waited->options = 0;
			if (size == 3 * sizeof(body[0]))
				waited->options = copied[2];
		}
		return protocol_deliver(handle, waiter, handler, &enter, waited);
	}
	case CPUP_ENTER_UPDATE + CPUP_ANSWER: {
		struct cpup_update_context *waited = (struct cpup_update_context *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < 2 * sizeof(body[0]))
			return PROTOCOL_SHORT;
		context.id[0] = id_first;
		context.id[1] = id_second;
		context.error = body[0];
		context.context = body[1];
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->error = copied[0];
			waited->context = copied[1];
		}
		return protocol_deliver(handle, waiter, handler, &context, waited);
	}
	case CPUP_TRANSFER_PACKAGE: {
		struct cpup_package *waited = (struct cpup_package *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < 3 * sizeof(body[0]) || size < body[2] + 3 * sizeof(body[0]))
			return PROTOCOL_SHORT;
		package.id[0] = id_first;
		package.id[1] = id_second;
		package.context = body[0];
		package.offset = body[1];
		package.size = body[2];
		package.bytes = &body[3];
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->context = copied[0];
			waited->offset = copied[1];
			waited->bytes = &copied[3];
			waited->size = copied[2];
		}
		return protocol_deliver(handle, waiter, handler, &package, waited);
	}
	case CPUP_TRANSFER_PACKAGE + CPUP_ANSWER: {
		struct cpup_word *waited = (struct cpup_word *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < sizeof(body[0]))
			return PROTOCOL_SHORT;
		transfer_result.id[0] = id_first;
		transfer_result.id[1] = id_second;
		transfer_result.word = body[0];
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->word = copied[0];
		}
		return protocol_deliver(handle, waiter, handler, &transfer_result, waited);
	}
	case CPUP_ABORT_UPDATE: {
		struct cpup_word *waited = (struct cpup_word *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < sizeof(body[0]))
			return PROTOCOL_SHORT;
		abort.id[0] = id_first;
		abort.id[1] = id_second;
		abort.word = body[0];
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->word = copied[0];
		}
		return protocol_deliver(handle, waiter, handler, &abort, waited);
	}
	case CPUP_ABORT_UPDATE + CPUP_ANSWER: {
		struct cpup_word *waited = (struct cpup_word *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < sizeof(body[0]))
			return PROTOCOL_SHORT;
		abort_result.id[0] = id_first;
		abort_result.id[1] = id_second;
		abort_result.word = body[0];
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->word = copied[0];
		}
		return protocol_deliver(handle, waiter, handler, &abort_result, waited);
	}
	case CPUP_TRIGGER_UPDATE: {
		struct cpup_word *waited = (struct cpup_word *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < sizeof(body[0]))
			return PROTOCOL_SHORT;
		trigger.id[0] = id_first;
		trigger.id[1] = id_second;
		trigger.word = body[0];
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->word = copied[0];
		}
		return protocol_deliver(handle, waiter, handler, &trigger, waited);
	}
	case CPUP_TRIGGER_UPDATE + CPUP_ANSWER: {
		struct cpup_word *waited = (struct cpup_word *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < sizeof(body[0]))
			return PROTOCOL_SHORT;
		trigger_result.id[0] = id_first;
		trigger_result.id[1] = id_second;
		trigger_result.word = body[0];
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->word = copied[0];
		}
		return protocol_deliver(handle, waiter, handler, &trigger_result, waited);
	}
	case CPUP_GET_PROGRESS: {
		struct cpup_word *waited = (struct cpup_word *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < sizeof(body[0]))
			return PROTOCOL_SHORT;
		progress_request.id[0] = id_first;
		progress_request.id[1] = id_second;
		progress_request.word = body[0];
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->word = copied[0];
		}
		return protocol_deliver(handle, waiter, handler, &progress_request, waited);
	}
	case CPUP_GET_PROGRESS + CPUP_ANSWER: {
		struct cpup_progress *waited = (struct cpup_progress *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < 4 * sizeof(body[0]))
			return PROTOCOL_SHORT;
		progress.id[0] = id_first;
		progress.id[1] = id_second;
		progress.error = body[0];
		progress.progress[0] = body[1];
		progress.progress[1] = body[2];
		progress.progress[2] = body[3];
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->error = copied[0];
			waited->progress[0] = copied[1];
			waited->progress[1] = copied[2];
			waited->progress[2] = copied[3];
		}
		return protocol_deliver(handle, waiter, handler, &progress, waited);
	}
	case CPUP_START_UPDATE: {
		struct cpup_word *waited = (struct cpup_word *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < sizeof(body[0]))
			return PROTOCOL_SHORT;
		start.id[0] = id_first;
		start.id[1] = id_second;
		start.word = body[0];
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->word = copied[0];
		}
		return protocol_deliver(handle, waiter, handler, &start, waited);
	}
	case CPUP_START_UPDATE + CPUP_ANSWER: {
		struct cpup_word *waited = (struct cpup_word *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < sizeof(body[0]))
			return PROTOCOL_SHORT;
		start_result.id[0] = id_first;
		start_result.id[1] = id_second;
		start_result.word = body[0];
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->word = copied[0];
		}
		return protocol_deliver(handle, waiter, handler, &start_result, waited);
	}
	case CPUP_EXEC_COMMAND: {
		struct cpup_word *waited = (struct cpup_word *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < sizeof(body[0]))
			return PROTOCOL_SHORT;
		command.id[0] = id_first;
		command.id[1] = id_second;
		command.word = body[0];
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->word = copied[0];
		}
		return protocol_deliver(handle, waiter, handler, &command, waited);
	}
	case CPUP_EXEC_COMMAND + CPUP_ANSWER: {
		struct cpup_word *waited = (struct cpup_word *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < sizeof(body[0]))
			return PROTOCOL_SHORT;
		command_result.id[0] = id_first;
		command_result.id[1] = id_second;
		command_result.word = body[0];
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->word = copied[0];
		}
		return protocol_deliver(handle, waiter, handler, &command_result, waited);
	}
	case CPUP_GET_RTC: {
		struct cpup_word *waited = (struct cpup_word *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < sizeof(body[0]))
			return PROTOCOL_SHORT;
		rtc_request.id[0] = id_first;
		rtc_request.id[1] = id_second;
		rtc_request.word = body[0];
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->word = copied[0];
		}
		return protocol_deliver(handle, waiter, handler, &rtc_request, waited);
	}
	case CPUP_GET_RTC + CPUP_ANSWER: {
		struct cpup_rtc *waited = (struct cpup_rtc *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < 3 * sizeof(body[0]))
			return PROTOCOL_SHORT;
		rtc.id[0] = id_first;
		rtc.id[1] = id_second;
		rtc.error = body[0];
		rtc.rtc = body[1];
		rtc.reserved = body[2];
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->error = copied[0];
			waited->rtc = copied[1];
			waited->reserved = copied[2];
		}
		return protocol_deliver(handle, waiter, handler, &rtc, waited);
	}
	case CPUP_SET_RTC: {
		struct cpup_set_rtc *waited = (struct cpup_set_rtc *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < 3 * sizeof(body[0]))
			return PROTOCOL_SHORT;
		set_rtc.id[0] = id_first;
		set_rtc.id[1] = id_second;
		set_rtc.flags = body[0];
		set_rtc.rtc = body[1];
		set_rtc.reserved = body[2];
		if (size == (3 + CPUP_KEY_WORDS) * sizeof(body[0]))
			memcpy(set_rtc.key, &body[3], sizeof(set_rtc.key));
		else
			memset(set_rtc.key, 0, sizeof(set_rtc.key));
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->flags = copied[0];
			waited->rtc = copied[1];
			waited->reserved = copied[2];
			if (size == (3 + CPUP_KEY_WORDS) * sizeof(body[0]))
				memcpy(waited->key, &copied[3], sizeof(waited->key));
			else
				memset(waited->key, 0, sizeof(waited->key));
		}
		return protocol_deliver(handle, waiter, handler, &set_rtc, waited);
	}
	case CPUP_SET_RTC + CPUP_ANSWER: {
		struct cpup_word *waited = (struct cpup_word *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < sizeof(body[0]))
			return PROTOCOL_SHORT;
		rtc_result.id[0] = id_first;
		rtc_result.id[1] = id_second;
		rtc_result.word = body[0];
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->word = copied[0];
		}
		return protocol_deliver(handle, waiter, handler, &rtc_result, waited);
	}
	case CPUP_GET_SERIAL_ID: {
		struct cpup_request *waited = (struct cpup_request *)record;

		serial_request.id[0] = id_first;
		serial_request.id[1] = id_second;
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
		}
		return protocol_deliver(handle, waiter, handler, &serial_request, waited);
	}
	case CPUP_GET_SERIAL_ID + CPUP_ANSWER: {
		struct cpup_serial_id *waited = (struct cpup_serial_id *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < 2 * sizeof(body[0]) || size < body[1] + 2 * sizeof(body[0]))
			return PROTOCOL_SHORT;
		serial.id[0] = id_first;
		serial.id[1] = id_second;
		serial.size = body[1];
		serial.bytes = &body[2];
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->size = copied[1];
			waited->bytes = &copied[2];
		}
		return protocol_deliver(handle, waiter, handler, &serial, waited);
	}
	}
	return PROTOCOL_PASSED;
}

static int
cpup_receive(int handle, int channel, int reserved, struct protocol_header *packet,
    void *body, size_t size)
{
	struct cpup_message_words *words = (struct cpup_message_words *)body;

	if (size < sizeof(*words))
		return PROTOCOL_SHORT;
	return cpup_receive_message(handle, words->code & 0xff, words->id[0], words->id[1],
	    words->body, size - sizeof(*words));
}
