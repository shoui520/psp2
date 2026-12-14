/*
 * TSMP: its messages taken apart for the handlers set for them or for whoever waits
 * for one, and sent; the long ones sent in pieces.
 */

#include <stdlib.h>
#include <string.h>

#include "route.h"
#include "transport.h"
#include "tsmp.h"

/* a message after the packet's header, as it is written */
struct tsmp_head {
	u_int32_t message;	/* its type, its code 8 bits up, its count above */
	u_int32_t id[2];
	u_int32_t body[0];
};

struct tsmp_packet {
	struct protocol_header header;
	struct tsmp_head words;
};

static protocol_handler_t handlers[TSMP_TYPES][TSMP_CODES];
static protocol_handler_t handler_of_others;

static int tsmp_error(int handle, int code, u_int32_t *body, size_t size);
static int tsmp_receive(int handle, int channel, int reserved,
    struct protocol_header *packet, void *body, size_t size);

/* a node, or 0 when the CP is that node itself */
static inline int
tsmp_node(int node)
{
	return route_address == node ? 0 : node;
}

/* the node an answer goes to: the target on a link to it, else whoever asked */
static inline int
tsmp_answer_node(int handle)
{
	return handle < 0 ? 0 : NODE_TARGET;
}

protocol_handler_t
tsmp_get_handler(unsigned int type, unsigned int code)
{
	return handlers[type][code];
}

/*
 * Whether `size' bytes fit in a packet's body beside `used' others.
 */
bool
tsmp_fits(size_t size, size_t used)
{
	return size <= PROTOCOL_PACKET_MAX - sizeof(struct tsmp_packet) - used;
}

void
tsmp_term(void)
{
}

/*
 * Sets the handler of a type's code, or with TSMP_ANY the one of all the messages
 * without a handler: the handler there was.
 */
protocol_handler_t
tsmp_set_handler(unsigned int type, unsigned int code, protocol_handler_t handler)
{
	protocol_handler_t old;
	protocol_handler_t *place;

	if (code == TSMP_ANY) {
		old = handler_of_others;
		handler_of_others = handler;
		return old;
	}
	old = NULL;
	if (type < TSMP_TYPES) {
		place = &handlers[type][code];
		if (code < TSMP_CODES) {
			old = *place;
			*place = handler;
		}
	}
	return old;
}

/*
 * The number of keys, at the head of the body that lists them.
 */
u_int32_t *
tsmp_put_count(u_int32_t *body, u_int32_t count)
{
	body[0] = count;
	return body;
}

u_int32_t *
tsmp_put_value_word(u_int32_t *key, size_t name_size, int size, int type)
{
	tsmp_key_value_word(key, name_size, size, type);
	return key;
}

size_t
tsmp_put_name(u_int32_t *key, const char *name)
{
	return tsmp_key_name(key, name);
}

/*
 * A message written where the caller has `room' for it: 0, or -1 without the room.
 */
int
tsmp_make_message(u_int32_t *message, size_t room, int type, int code, u_int16_t count,
    u_int32_t id_first, u_int32_t id_second, size_t size, const void *bytes)
{
	struct tsmp_head *words = (struct tsmp_head *)message;

	if (size + sizeof(*words) > room)
		return -1;
	words->message = type | code << 8 | count << 16;
	words->id[0] = id_first;
	words->id[1] = id_second;
	if (size != 0)
		memcpy(words->body, bytes, size);
	return 0;
}

/*
 * Writes `count' names, each its size and its bytes padded to words, without the
 * prefixes of their domains: the bytes written, 0 when the names pass their `size'.
 */
size_t
tsmp_names_strip_prefix(u_int32_t *out, u_int32_t *names, size_t size, unsigned int count)
{
	u_int32_t *end = tsmp_word_at(names, size);
	u_int32_t *out_name = out;
	u_int32_t *name = names;
	unsigned int i;

	if (count == 0)
		return 0;
	i = 0;
	while (tsmp_word_at(name, name[0] + sizeof(name[0])) <= end) {
		size_t length = name[0];
		const char *bytes = (const char *)&name[1];
		unsigned int domain;
		size_t prefix = 0;

		for (domain = 1; tsmp_prefixes[domain] != NULL; domain++) {
			prefix = strlen(tsmp_prefixes[domain]);
			if (prefix < length && memcmp(bytes, tsmp_prefixes[domain],
			    prefix) == 0)
				break;
		}
		if (tsmp_prefixes[domain] != NULL) {
			out_name[0] = length - prefix;
			memcpy(&out_name[1], bytes + prefix, length - prefix);
			out_name = tsmp_word_at(out_name,
			    (length - prefix + sizeof(name[0]) + 3) & ~3);
			name = tsmp_word_at(name, (length + sizeof(name[0]) + 3) & ~3);
		} else {
			/* the size word is not stepped over */
			out_name[0] = length;
			memcpy(&out_name[1], bytes, length);
			name = tsmp_word_at(name, (length + 3) & ~3);
			out_name = tsmp_word_at(out_name, (length + 3) & ~3);
		}
		if (name > end)
			break;
		if (++i == count)
			return (char *)out_name - (char *)out;
	}
	return 0;
}

int
tsmp_init(void)
{
	unsigned int i;

	for (i = 0; i < TSMP_TYPES * TSMP_CODES; i++)
		handlers[0][i] = NULL;
	handler_of_others = NULL;
	protocol_register(TSMP_PROTOCOL, tsmp_receive, tsmp_error);
	return 0;
}

void
tsmp_notify(u_int32_t protocol, int event)
{
	protocol_notify_t notify = protocol_get_notify();

	if (notify != NULL)
		notify(protocol, event);
}

/*
 * DCMP says a message sent did not get there: whoever waits for its answer is told.
 */
static int
tsmp_error(int handle, int code, u_int32_t *body, size_t size)
{
	struct tsmp_head *words = (struct tsmp_head *)body;
	protocol_match_t match;
	protocol_wake_t wake;
	void *waiter;

	match = protocol_get_match();
	if (match != NULL) {
		waiter = match(TSMP_PROTOCOL, words->message & 0xff,
		    words->message >> 8 & 0xff, words->id[1], NULL, NULL, NULL, 0);
		if (waiter != NULL) {
			wake = protocol_get_wake();
			if (wake != NULL)
				wake(waiter, code);
		}
	}
	return 0;
}

/*
 * Frees what tsmp_keys_parse gave.
 */
void
tsmp_keys_free(struct tsmp_key *keys, void *translated)
{
	free(keys);
	if (translated != NULL)
		free(translated);
}

/*
 * Copies `count' keys into a new buffer of a packet's size, each with two words after
 * it, 0 and `result': 0 and the buffer, which the caller frees, or -1.
 */
int
tsmp_keys_with_result(u_int32_t *keys, unsigned int count, void **out, size_t *out_size,
    u_int8_t result)
{
	char *buffer;
	char *place;
	unsigned int i;

	buffer = (char *)malloc(PROTOCOL_PACKET_MAX);
	if (buffer == NULL)
		return -1;
	memset(buffer, 0, PROTOCOL_PACKET_MAX);
	place = buffer;
	for (i = 0; i != count; i++) {
		size_t key_size = keys[KEY_SIZE];
		u_int32_t *words = (u_int32_t *)(place + key_size);

		if ((char *)&words[2] > buffer + PROTOCOL_PACKET_MAX) {
			free(buffer);
			*out = NULL;
			return -1;
		}
		memcpy(place, keys, key_size);
		keys = tsmp_word_at(keys, key_size);
		words[0] = 0;
		words[1] = result;
		place = (char *)&words[2];
	}
	*out = buffer;
	*out_size = place - buffer;
	return 0;
}

/*
 * tsmp_names_strip_prefix into a new buffer, which the caller frees: NULL when it
 * cannot be done.
 */
u_int32_t *
tsmp_names_without_prefix(unsigned int count, u_int32_t *names, size_t size,
    size_t *out_size)
{
	u_int32_t *out;
	size_t written;

	out = (u_int32_t *)protocol_malloc(size);
	if (out == NULL)
		return NULL;
	written = tsmp_names_strip_prefix(out, names, size, count);
	if (written != 0) {
		*out_size = written;
	} else {
		free(out);
		return NULL;
	}
	return out;
}

/*
 * Sends a message from the CP's node: 0, or -1.
 */
int
tsmp_send(int handle, int destination, int type, int code, u_int32_t id_first,
    u_int32_t id_second, const void *body, size_t size, u_int8_t count)
{
	void *bytes;
	struct transport_send_buffer *buffer;
	struct tsmp_packet *packet;
	u_int16_t source = route_address;
	size_t total = size + sizeof(*packet);
	int sent;
	int result;

	if (size > PROTOCOL_PACKET_MAX || total > PROTOCOL_PACKET_MAX) {
		protocol_drop(TSMP_PROTOCOL);
		return -1;
	}
	bytes = NULL;
	buffer = NULL;
	result = -1;
	sent = transport_send_get(handle, total, &bytes, &buffer, false);
	if (sent == 0) {
		result = -1;
		if (bytes != NULL) {
			packet = (struct tsmp_packet *)bytes;
			packet->header.size = (total & PROTOCOL_SIZE_MASK) |
			    PROTOCOL_VERSION << 24;
			packet->header.nodes = source | destination << 16;
			packet->header.protocol = TSMP_PROTOCOL;
			packet->words.message = type | code << 8 | count << 16;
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
/*
 * An event log, or its first piece: 0, or -1.
 */
int
tsmp_send_event_log(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t result_word, u_int32_t second, const void *bytes, size_t size)
{
	struct tsmp_words_bytes_body *body;
	size_t padded = (size + sizeof(*body) + 3) & ~3;
	int destination;
	int result = -1;

	if (tsmp_fits(size, sizeof(*body))) {
		result = -1;
		destination = tsmp_node(NODE_HOST);
		body = (struct tsmp_words_bytes_body *)protocol_malloc(padded);
		if (body != NULL) {
			memset(body, 0, padded);
			body->first = result_word;
			body->second = second;
			memcpy(body->bytes, bytes, size);
			result = tsmp_send(handle, destination, TSMP_EVENT_LOG,
			    TSMP_EVENT_LOG_BYTES, id_first, id_second, body, padded, 0);
			free(body);
		}
	}
	return result;
}

/*
 * An event log of any size, in pieces when it does not fit in a message; the count of
 * each piece says whether another follows.
 */
int
tsmp_send_event_log_chunks(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t result, u_int32_t second, const char *bytes, size_t size)
{
	struct tsmp_words_bytes_body *body;
	int destination;
	u_int32_t *words;
	size_t left;
	size_t sent;

	if (tsmp_fits(size, sizeof(*body)))
		return tsmp_send_event_log(handle, id_first, id_second, result, second,
		    bytes, size);
	destination = tsmp_node(NODE_HOST);
	body = (struct tsmp_words_bytes_body *)malloc(PROTOCOL_PACKET_MAX);
	if (body == NULL)
		return -1;
	memset(body, 0, PROTOCOL_PACKET_MAX);
	words = (u_int32_t *)body;
	left = size;
	sent = 0;
	do {
		size_t chunk = left == size ? TSMP_CHUNK_MAX - sizeof(*body) : TSMP_CHUNK_MAX;
		size_t piece = left < chunk ? left : chunk;
		bool more = piece != left;

		/* the padding of the piece before */
		if (tsmp_padded(sent) != sent)
			words[tsmp_padded(sent) / sizeof(u_int32_t) - 1] = 0;
		if (left == size) {
			body->first = result;
			body->second = second;
			memcpy(body->bytes, bytes, piece);
			sent = piece + sizeof(*body);
		} else {
			memcpy(body, bytes, piece);
			sent = piece;
		}
		tsmp_send(handle, destination, TSMP_EVENT_LOG, TSMP_EVENT_LOG_BYTES, id_first,
		    id_second, body, (sent + 3) & ~3, more);
		left -= piece;
		bytes += piece;
	} while (left != 0);
	free(body);
	return 0;
}

/*
 * Asks the CP's node for the event log an entry of the list names.
 */
int
tsmp_send_get_event_log(int handle, u_int32_t id_first, u_int32_t id_second,
    const void *entry)
{
	u_int8_t body[TSMP_EVENT_LOG_ENTRY];

	memcpy(body, entry, sizeof(body));
	return tsmp_send(handle, NODE_CP, TSMP_EVENT_LOG, TSMP_EVENT_LOG_GET, id_first,
	    id_second, body, sizeof(body), 0);
}

/*
 * The list of the event logs. Sony's does not free the body.
 */
int
tsmp_send_event_logs(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t result, u_int32_t count, const void *entries)
{
	struct tsmp_event_logs_body *body;
	size_t size = count * TSMP_EVENT_LOG_ENTRY;
	int destination;

	if (!tsmp_fits(size, sizeof(*body)))
		return -1;
	destination = tsmp_node(NODE_CP);
	body = (struct tsmp_event_logs_body *)protocol_malloc(size + sizeof(*body));
	if (body == NULL)
		return -1;
	memset(body, 0, size + sizeof(*body));
	body->result = result;
	body->count = count;
	memcpy(body->entries, entries, size);
	return tsmp_send(handle, destination, TSMP_EVENT_LOG, TSMP_EVENT_LOG_LIST, id_first,
	    id_second, body, size + sizeof(*body), 0);
}

int
tsmp_send_time(int handle, u_int32_t id_first, u_int32_t id_second, u_int32_t first,
    u_int32_t second, u_int32_t third)
{
	u_int32_t body[3];

	body[1] = second;
	body[0] = first;
	body[2] = third;
	return tsmp_send(handle, tsmp_node(NODE_CP), TSMP_EVENT_LOG, TSMP_EVENT_LOG_TIME,
	    id_first, id_second, body, sizeof(body), 0);
}

/*
 * TSMP_NOTIFY_BYTES, or its first piece: 0, or -1.
 */
int
tsmp_send_notify_bytes(int handle, u_int32_t id_first, u_int32_t id_second,
    const void *bytes, size_t size)
{
	size_t padded = (size + 3) & ~3;
	char *body;
	int result;

	body = (char *)protocol_malloc(padded);
	if (body == NULL)
		return -1;
	if (size != padded)
		*(u_int32_t *)(body + padded - sizeof(u_int32_t)) = 0;
	memcpy(body, bytes, size);
	result = tsmp_send(handle, tsmp_node(NODE_CP), TSMP_NOTIFY, TSMP_NOTIFY_BYTES,
	    id_first, id_second, body, padded, 0);
	free(body);
	return result;
}

int
tsmp_send_notify_bytes_chunks(int handle, u_int32_t id_first, u_int32_t id_second,
    const char *bytes, size_t size)
{
	char *body;
	int destination;
	size_t left;

	if (size <= TSMP_CHUNK_MAX - 0x18)
		return tsmp_send_notify_bytes(handle, id_first, id_second, bytes, size);
	destination = tsmp_node(NODE_CP);
	body = (char *)malloc(PROTOCOL_PACKET_MAX);
	if (body == NULL)
		return -1;
	memset(body, 0, PROTOCOL_PACKET_MAX);
	left = size;
	do {
		size_t piece = TSMP_CHUNK_MAX;

		if (left < TSMP_CHUNK_MAX)
			piece = left;
		memcpy(body, bytes, piece);
		tsmp_send(handle, destination, TSMP_NOTIFY, TSMP_NOTIFY_BYTES, id_first,
		    id_second, body, piece, piece != left);
		left -= piece;
		bytes += piece;
	} while (left != 0);
	free(body);
	return 0;
}

int
tsmp_send_notify_list(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t word, size_t size, const void *entries)
{
	struct tsmp_word_bytes_body *body;
	int destination;
	int result = -1;

	if (tsmp_fits(size, sizeof(*body))) {
		destination = tsmp_answer_node(handle);
		result = -1;
		body = (struct tsmp_word_bytes_body *)protocol_malloc(size + sizeof(*body));
		if (body != NULL) {
			memset(body, 0, size + sizeof(*body));
			body->word = word;
			memcpy(body->bytes, entries, size);
			result = tsmp_send(handle, destination, TSMP_NOTIFY,
			    TSMP_NOTIFY_LIST, id_first, id_second, body, size + sizeof(*body),
			    0);
			free(body);
		}
	}
	return result;
}

/*
 * The settings' file, or its first piece: 0, or -1.
 */
int
tsmp_send_setting_file(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t result_word, size_t size, const void *bytes)
{
	struct tsmp_words_bytes_body *body;
	int destination;
	int result = -1;

	if (tsmp_fits(size, sizeof(*body))) {
		result = -1;
		destination = tsmp_node(NODE_HOST);
		body = (struct tsmp_words_bytes_body *)protocol_malloc(size + sizeof(*body));
		if (body != NULL) {
			memset(body, 0, size + sizeof(*body));
			body->first = result_word;
			body->second = size;
			memcpy(body->bytes, bytes, size);
			result = tsmp_send(handle, destination, TSMP_SETTING,
			    TSMP_SETTING_FILE, id_first, id_second, body, size + sizeof(*body),
			    0);
			free(body);
		}
	}
	return result;
}

int
tsmp_send_setting_file_chunks(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t result, size_t size, const char *bytes)
{
	struct tsmp_words_bytes_body *body;
	int destination;
	size_t left;
	size_t sent;

	if (tsmp_fits(size, sizeof(*body)))
		return tsmp_send_setting_file(handle, id_first, id_second, result, size,
		    bytes);
	destination = tsmp_node(NODE_HOST);
	body = (struct tsmp_words_bytes_body *)malloc(PROTOCOL_PACKET_MAX);
	if (body == NULL)
		return -1;
	memset(body, 0, PROTOCOL_PACKET_MAX);
	left = size;
	do {
		size_t chunk = left == size ? TSMP_CHUNK_MAX - sizeof(*body) : TSMP_CHUNK_MAX;
		size_t piece = left < chunk ? left : chunk;
		bool more = piece != left;

		if (left == size) {
			body->first = result;
			body->second = size;
			memcpy(body->bytes, bytes, piece);
			sent = piece + sizeof(*body);
		} else {
			memcpy(body, bytes, piece);
			sent = piece;
		}
		tsmp_send(handle, destination, TSMP_SETTING, TSMP_SETTING_FILE, id_first,
		    id_second, body, sent, more);
		left -= piece;
		bytes += piece;
	} while (left != 0);
	free(body);
	return 0;
}

/*
 * Keys toward the target, or their first piece: 0, or -1.
 */
int
tsmp_send_setting_keys(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t result_word, u_int32_t count, size_t size, const void *keys,
    bool alternate)
{
	struct tsmp_words_bytes_body *body;
	int code;
	int destination;
	int result = -1;

	if (tsmp_fits(size, sizeof(*body))) {
		code = alternate ? TSMP_SETTING_KEYS + TSMP_SETTING_ALTERNATE :
		    TSMP_SETTING_KEYS;
		destination = tsmp_answer_node(handle);
		result = -1;
		body = (struct tsmp_words_bytes_body *)protocol_malloc(size + sizeof(*body));
		if (body != NULL) {
			memset(body, 0, size + sizeof(*body));
			body->first = result_word;
			body->second = count;
			memcpy(body->bytes, keys, size);
			result = tsmp_send(handle, destination, TSMP_SETTING,
			    code, id_first, id_second, body, size + sizeof(*body), 0);
			free(body);
		}
	}
	return result;
}

int
tsmp_send_setting_keys_chunks(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t result, u_int32_t count, size_t size, const char *keys, int unused,
    bool alternate)
{
	struct tsmp_words_bytes_body *body;
	int code;
	int destination;
	size_t chunk;
	size_t left;
	size_t sent;

	if (tsmp_fits(size, sizeof(*body)))
		return tsmp_send_setting_keys(handle, id_first, id_second, result, count,
		    size, keys, alternate);
	code = alternate ? TSMP_SETTING_KEYS + TSMP_SETTING_ALTERNATE : TSMP_SETTING_KEYS;
	body = (struct tsmp_words_bytes_body *)malloc(PROTOCOL_PACKET_MAX);
	destination = tsmp_answer_node(handle);
	if (body == NULL)
		return -1;
	memset(body, 0, PROTOCOL_PACKET_MAX);
	chunk = TSMP_CHUNK_MAX - sizeof(*body);
	left = size;
	do {
		size_t piece = chunk >= left ? left : chunk;

		if (left == size) {
			body->first = result;
			body->second = count;
			memcpy(body->bytes, keys, piece);
			sent = piece + sizeof(*body);
		} else {
			memcpy(body, keys, piece);
			sent = piece;
		}
		tsmp_send(handle, destination, TSMP_SETTING, code, id_first, id_second, body,
		    sent, piece != left);
		left -= piece;
		keys += piece;
		chunk = TSMP_CHUNK_MAX;
	} while (left != 0);
	free(body);
	return 0;
}

/*
 * Names of settings toward the CP's node, or the host's when the CP has no node yet.
 */
int
tsmp_send_setting_names(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t word, size_t size, const void *names, bool alternate)
{
	struct tsmp_word_bytes_body *body;
	int code;
	int destination;
	int result = -1;

	if (tsmp_fits(size, sizeof(*body))) {
		code = alternate ? TSMP_SETTING_NAMES + TSMP_SETTING_ALTERNATE :
		    TSMP_SETTING_NAMES;
		destination = route_address != 0 ? NODE_CP : NODE_HOST;
		body = (struct tsmp_word_bytes_body *)protocol_malloc(size + sizeof(*body));
		if (body == NULL)
			return -1;
		memset(body, 0, size + sizeof(*body));
		body->word = word;
		memcpy(body->bytes, names, size);
		result = tsmp_send(handle, destination, TSMP_SETTING, code, id_first,
		    id_second, body, size + sizeof(*body), 0);
		free(body);
	}
	return result;
}

int
tsmp_send_cp_get_sw_info(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t word, const void *names, size_t size)
{
	struct tsmp_word_bytes_body *body;
	int result = -1;

	if (tsmp_fits(size, sizeof(*body))) {
		result = -1;
		body = (struct tsmp_word_bytes_body *)protocol_malloc(size + sizeof(*body));
		if (body != NULL) {
			memset(body, 0, size + sizeof(*body));
			body->word = word;
			memcpy(body->bytes, names, size);
			result = tsmp_send(handle, NODE_HOST, TSMP_CP,
			    TSMP_CP_GET_SW_INFO, id_first, id_second, body,
			    size + sizeof(*body), 0);
			free(body);
		}
	}
	return result;
}

/*
 * The kit's activation, toward whichever of the host's node and the CP's is the other.
 */
int
tsmp_send_activate(int handle, u_int32_t id_first, u_int32_t id_second, size_t size,
    const void *bytes)
{
	struct tsmp_sized_body *body;
	size_t padded = (size + 3) & ~3;
	int destination;
	int result = -1;

	if (tsmp_fits(size, sizeof(*body))) {
		result = -1;
		destination = route_address == NODE_HOST ? NODE_CP : NODE_HOST;
		body = (struct tsmp_sized_body *)protocol_malloc(padded + sizeof(*body));
		if (body != NULL) {
			memset(body, 0, padded + sizeof(*body));
			body->size = size;
			memcpy(body->bytes, bytes, size);
			result = tsmp_send(handle, destination, TSMP_TARGET,
			    TSMP_TARGET_ACTIVATE, id_first, id_second, body,
			    padded + sizeof(*body),
			    0);
			free(body);
		}
	}
	return result;
}

/*
 * A list of words, in a message of type 1 with code 1.
 */
int
tsmp_send_word_list(int handle, u_int32_t id_second, u_int32_t first, u_int32_t second,
    const void *words, size_t size)
{
	struct tsmp_words_bytes_body *body;
	int result = -1;

	if (tsmp_fits(size, sizeof(*body))) {
		result = -1;
		body = (struct tsmp_words_bytes_body *)protocol_malloc(size + sizeof(*body));
		if (body != NULL) {
			memset(body, 0, size + sizeof(*body));
			body->first = first;
			body->second = second;
			memcpy(body->bytes, words, size);
			result = tsmp_send(handle, 0, 1, 1, 0, id_second, body,
			    size + sizeof(*body), 0);
			free(body);
		}
	}
	return result;
}

int
tsmp_send_words(int handle, int destination, u_int32_t first, u_int32_t second,
    u_int8_t type, u_int8_t code, u_int32_t id_first, u_int32_t id_second)
{
	u_int32_t body[2];

	body[0] = first;
	body[1] = second;
	return tsmp_send(handle, destination, type, code, id_first, id_second, body,
	    sizeof(body), 0);
}

int
tsmp_send_word(int handle, int destination, u_int32_t word, int type, u_int8_t code,
    u_int32_t id_first, u_int32_t id_second)
{
	u_int32_t body = word;

	return tsmp_send(handle, destination, type, code, id_first, id_second, &body,
	    sizeof(body), 0);
}

int
tsmp_send_cp_set_info(int handle, u_int32_t id_first, u_int32_t id_second, size_t size,
    const void *bytes)
{
	struct tsmp_sized_body *body;
	int result = -1;

	if (tsmp_fits(size, sizeof(*body))) {
		result = -1;
		body = (struct tsmp_sized_body *)protocol_malloc(size + sizeof(*body));
		if (body != NULL) {
			memset(body, 0, size + sizeof(*body));
			body->size = size;
			memcpy(body->bytes, bytes, size);
			result = tsmp_send(handle, NODE_HOST, TSMP_CP,
			    TSMP_CP_SET_INFO, id_first, id_second, body, size + sizeof(*body),
			    0);
			free(body);
		}
	}
	return result;
}

int
tsmp_send_setting_set(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t word, size_t size, const void *keys)
{
	struct tsmp_word_bytes_body *body;
	int result = -1;

	if (tsmp_fits(size, sizeof(*body))) {
		result = -1;
		body = (struct tsmp_word_bytes_body *)protocol_malloc(size + sizeof(*body));
		if (body != NULL) {
			memset(body, 0, size + sizeof(*body));
			body->word = word;
			memcpy(body->bytes, keys, size);
			result = tsmp_send(handle, NODE_HOST, TSMP_SETTING,
			    TSMP_SETTING_SET, id_first, id_second, body, size + sizeof(*body),
			    0);
			free(body);
		}
	}
	return result;
}

int
tsmp_send_cp_get_info(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t word, const void *names, size_t size)
{
	struct tsmp_word_bytes_body *body;
	int result = -1;

	if (tsmp_fits(size, sizeof(*body))) {
		result = -1;
		body = (struct tsmp_word_bytes_body *)protocol_malloc(size + sizeof(*body));
		if (body != NULL) {
			memset(body, 0, size + sizeof(*body));
			body->word = word;
			memcpy(body->bytes, names, size);
			result = tsmp_send(handle, NODE_HOST, TSMP_CP,
			    TSMP_CP_GET_INFO, id_first, id_second, body, size + sizeof(*body),
			    0);
			free(body);
		}
	}
	return result;
}

/*
 * The CP's two blocks; `size' bytes of them are the caller's.
 */
int
tsmp_send_cp_blocks(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t result_word, size_t size, const void *blocks)
{
	struct tsmp_cp_blocks_body *body;
	int result = -1;

	if (tsmp_fits(size, sizeof(*body))) {
		body = (struct tsmp_cp_blocks_body *)protocol_malloc(sizeof(*body));
		result = -1;
		if (body != NULL) {
			memset(body, 0, sizeof(*body));
			body->result = result_word;
			memcpy(body->first, blocks, size);
			result = tsmp_send(handle, NODE_HOST, TSMP_CP,
			    TSMP_CP_BLOCKS, id_first, id_second, body, sizeof(*body), 0);
			free(body);
		}
	}
	return result;
}

int
tsmp_send_ui_file(int handle, u_int32_t id_first, u_int32_t id_second, size_t size,
    const void *bytes)
{
	struct tsmp_sized_body *body;
	size_t padded = (size + 3) & ~3;
	int destination;
	int result = -1;

	if (tsmp_fits(size, sizeof(*body))) {
		result = -1;
		destination = route_address == NODE_HOST ? NODE_CP : NODE_HOST;
		body = (struct tsmp_sized_body *)protocol_malloc(padded + sizeof(*body));
		if (body != NULL) {
			memset(body, 0, padded + sizeof(*body));
			body->size = size;
			memcpy(body->bytes, bytes, size);
			result = tsmp_send(handle, destination, TSMP_SETTING,
			    TSMP_SETTING_UI_FILE, id_first, id_second, body,
			    padded + sizeof(*body),
			    0);
			free(body);
		}
	}
	return result;
}

int
tsmp_send_cp_info(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t result_word, u_int32_t count, const void *keys, size_t size)
{
	struct tsmp_words_bytes_body *body;
	int result = -1;

	if (tsmp_fits(size, sizeof(*body))) {
		result = -1;
		body = (struct tsmp_words_bytes_body *)protocol_malloc(size + sizeof(*body));
		if (body != NULL) {
			memset(body, 0, size + sizeof(*body));
			body->first = result_word;
			body->second = count;
			memcpy(body->bytes, keys, size);
			result = tsmp_send(handle, 0, TSMP_CP,
			    TSMP_CP_INFO, id_first, id_second, body, size + sizeof(*body), 0);
			free(body);
		}
	}
	return result;
}

/*
 * A word and bytes in a message of any type, toward whichever of the CP's node and the
 * host's is the other.
 */
int
tsmp_send_word_bytes(int handle, u_int32_t id_first, u_int32_t id_second, u_int32_t word,
    size_t size, const void *bytes, u_int8_t type, u_int8_t code)
{
	struct tsmp_word_bytes_body *body;
	int destination;
	int result = -1;

	if (tsmp_fits(size, sizeof(*body))) {
		result = -1;
		destination = route_address == NODE_CP ? NODE_HOST : NODE_CP;
		body = (struct tsmp_word_bytes_body *)protocol_malloc(size + sizeof(*body));
		if (body != NULL) {
			memset(body, 0, size + sizeof(*body));
			body->word = word;
			memcpy(body->bytes, bytes, size);
			result = tsmp_send(handle, destination, type, code, id_first,
			    id_second, body, size + sizeof(*body), 0);
			free(body);
		}
	}
	return result;
}

int
tsmp_send_cp_sw_info(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t result_word, u_int32_t count, const void *keys, size_t size)
{
	struct tsmp_words_bytes_body *body;
	int result = -1;

	if (tsmp_fits(size, sizeof(*body))) {
		result = -1;
		body = (struct tsmp_words_bytes_body *)protocol_malloc(size + sizeof(*body));
		if (body != NULL) {
			memset(body, 0, size + sizeof(*body));
			body->first = result_word;
			body->second = count;
			memcpy(body->bytes, keys, size);
			result = tsmp_send(handle, 0, TSMP_CP,
			    TSMP_CP_SW_INFO, id_first, id_second, body, size + sizeof(*body),
			    0);
			free(body);
		}
	}
	return result;
}

/*
 * A message taken apart: the record its handler gets is filled from the body, the
 * record of whoever waits for it from the waiter's copy of the body, and both are
 * delivered. Each kind of message has its own record.
 */
int
tsmp_receive_message(int handle, unsigned int type, unsigned int code, u_int32_t id_first,
    u_int32_t id_second, u_int32_t *body, size_t size)
{
	struct tsmp_message message;
	struct tsmp_word word;
	u_int32_t id;
	struct tsmp_word_list list;
	struct tsmp_request request;
	struct tsmp_word answer;
	struct tsmp_request other_request;
	struct tsmp_word other_answer;
	struct tsmp_names cp_get_info;
	struct tsmp_result_keys cp_info;
	struct tsmp_sized cp_set_info;
	struct tsmp_word cp_set_info_result;
	struct tsmp_names cp_get_sw_info;
	struct tsmp_result_keys cp_sw_info;
	struct tsmp_request cp_get_expiry;
	struct tsmp_words cp_expiry;
	struct tsmp_request cp_get_blocks;
	struct tsmp_cp_blocks cp_blocks;
	struct tsmp_request target_get_state;
	struct tsmp_words target_state;
	struct tsmp_word target_control;
	struct tsmp_word target_control_result;
	struct tsmp_sized activate;
	struct tsmp_words activated;
	struct tsmp_word target_word;
	struct tsmp_word target_word_result;
	struct tsmp_setting_names setting_names;
	struct tsmp_setting_keys setting_keys;
	struct tsmp_keys setting_set;
	struct tsmp_word setting_set_result;
	struct tsmp_sized ui_file;
	struct tsmp_word ui_file_result;
	struct tsmp_request setting_get_file;
	struct tsmp_file setting_file;
	struct tsmp_word notify_received;
	struct tsmp_request notify_sync;
	struct tsmp_request get_time;
	struct tsmp_request get_event_logs;
	struct tsmp_event_log_request get_event_log;
	protocol_handler_t handler;
	protocol_match_t match;
	void *waiter;
	void *record;
	void *copy;
	size_t *copy_size;

	if (type >= TSMP_TYPES || code >= TSMP_CODES)
		handler = NULL;
	else
		handler = handlers[type][code];

	if (type == TSMP_NOTIFY && code == TSMP_NOTIFY_STATUS
	    && (tsmp_notify_status(body) & TSMP_STATUS_NOTIFY) != 0)
		tsmp_notify(PROTOCOL_ALL, TSMP_EVENT_STATUS);

	copy = NULL;
	record = NULL;
	waiter = NULL;
	match = protocol_get_match();
	if (match != NULL) {
		waiter = match(TSMP_PROTOCOL, type, code, id_second, &record, &copy,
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

	switch (type) {
	case 0:
		if (code != 0)
			return PROTOCOL_PASSED;
	{
		struct tsmp_word *waited = (struct tsmp_word *)record;
		u_int32_t *copied = (u_int32_t *)copy;

		if (size < sizeof(body[0]))
			return PROTOCOL_SHORT;
		word.word = body[0];
		word.id[0] = id_first;
		word.id[1] = id_second;
		if (waiter == NULL)
			waited = NULL;
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->word = copied[0];
		}
		return protocol_deliver(handle, waiter, handler, &word, waited);
	}
	case 1:
		if (code == 0) {
			u_int32_t *waited = (u_int32_t *)record;

			id = id_second;
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL)
				*waited = id_second;
			return protocol_deliver(handle, waiter, handler, &id, waited);
		}
		if (code != 1)
			return PROTOCOL_PASSED;
	{
		struct tsmp_word_list *waited = (struct tsmp_word_list *)record;

		if (size < sizeof(struct tsmp_result_keys_body)
		    || size < tsmp_result_keys_count((struct tsmp_result_keys_body *)body)
		    * sizeof(body[0]) + sizeof(struct tsmp_result_keys_body))
			return PROTOCOL_SHORT;
		tsmp_word_list_fill(&list, id_first, id_second,
		    (struct tsmp_result_keys_body *)body);
		if (waiter == NULL)
			waited = NULL;
		if (waited != NULL)
			tsmp_word_list_fill(waited, id_first, id_second,
			    (struct tsmp_result_keys_body *)copy);
		return protocol_deliver(handle, waiter, handler, &list, waited);
	}
	case 2:
		switch (code) {
		case 0:
		{
			struct tsmp_request *waited = (struct tsmp_request *)record;

			request.id[0] = id_first;
			request.id[1] = id_second;
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL) {
				waited->id[0] = id_first;
				waited->id[1] = id_second;
			}
			return protocol_deliver(handle, waiter, handler, &request, waited);
		}
		case 1:
		{
			struct tsmp_word *waited = (struct tsmp_word *)record;
			u_int32_t *copied = (u_int32_t *)copy;

			if (size < sizeof(body[0]))
				return PROTOCOL_SHORT;
			answer.word = body[0];
			answer.id[0] = id_first;
			answer.id[1] = id_second;
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL) {
				waited->id[0] = id_first;
				waited->id[1] = id_second;
				waited->word = copied[0];
			}
			return protocol_deliver(handle, waiter, handler, &answer, waited);
		}
		case 2:
		{
			struct tsmp_request *waited = (struct tsmp_request *)record;

			other_request.id[0] = id_first;
			other_request.id[1] = id_second;
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL) {
				waited->id[0] = id_first;
				waited->id[1] = id_second;
			}
			return protocol_deliver(handle, waiter, handler, &other_request,
			    waited);
		}
		case 3:
		{
			struct tsmp_word *waited = (struct tsmp_word *)record;
			u_int32_t *copied = (u_int32_t *)copy;

			if (size < sizeof(body[0]))
				return PROTOCOL_SHORT;
			other_answer.word = body[0];
			other_answer.id[0] = id_first;
			other_answer.id[1] = id_second;
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL) {
				waited->id[0] = id_first;
				waited->id[1] = id_second;
				waited->word = copied[0];
			}
			return protocol_deliver(handle, waiter, handler, &other_answer, waited);
		}
		default:
			return PROTOCOL_PASSED;
		}
	case TSMP_CP:
		switch (code) {
		case TSMP_CP_GET_INFO:
		{
			struct tsmp_names *waited = (struct tsmp_names *)record;
			struct tsmp_counted_body *names = (struct tsmp_counted_body *)body;
			u_int32_t *end = tsmp_word_at(body, size);
			u_int32_t *name;
			unsigned int count;
			unsigned int i;

			if (size < sizeof(*names))
				return PROTOCOL_SHORT;
			count = tsmp_names_count(names);
			if (count != 0) {
				name = names->entries;
				if (name > end)
					return PROTOCOL_SHORT;
				i = 0;
				while (count != ++i) {
					name = tsmp_word_at(name,
					    ((name[0] + 3) & ~3) + sizeof(name[0]));
					if (end < name)
						return PROTOCOL_SHORT;
				}
			}
			tsmp_cp_get_info_fill(&cp_get_info, id_first, id_second, names, size);
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL)
				tsmp_cp_get_info_fill(waited, id_first, id_second,
				    (struct tsmp_counted_body *)copy, size);
			return protocol_deliver(handle, waiter, handler, &cp_get_info, waited);
		}
		case TSMP_CP_INFO:
		{
			struct tsmp_result_keys *waited = (struct tsmp_result_keys *)record;

			if (tsmp_cp_info_check((struct tsmp_result_keys_body *)body, size) == 0)
				return PROTOCOL_SHORT;
			tsmp_cp_info_fill(&cp_info, id_first, id_second,
			    (struct tsmp_result_keys_body *)body, size);
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL)
				tsmp_cp_info_fill(waited, id_first, id_second,
				    (struct tsmp_result_keys_body *)copy, size);
			return protocol_deliver(handle, waiter, handler, &cp_info, waited);
		}
		case TSMP_CP_SET_INFO:
		{
			struct tsmp_sized *waited = (struct tsmp_sized *)record;

			if (!tsmp_cp_set_info_check((struct tsmp_sized_body *)body, size))
				return PROTOCOL_SHORT;
			tsmp_cp_set_info_fill(&cp_set_info, id_first, id_second,
			    (struct tsmp_sized_body *)body);
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL)
				tsmp_cp_set_info_fill(waited, id_first, id_second,
				    (struct tsmp_sized_body *)copy);
			return protocol_deliver(handle, waiter, handler, &cp_set_info, waited);
		}
		case TSMP_CP_SET_INFO_RESULT:
		{
			struct tsmp_word *waited = (struct tsmp_word *)record;
			u_int32_t *copied = (u_int32_t *)copy;

			if (size < sizeof(body[0]))
				return PROTOCOL_SHORT;
			cp_set_info_result.word = body[0];
			cp_set_info_result.id[0] = id_first;
			cp_set_info_result.id[1] = id_second;
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL) {
				waited->id[0] = id_first;
				waited->id[1] = id_second;
				waited->word = copied[0];
			}
			return protocol_deliver(handle, waiter, handler, &cp_set_info_result,
			    waited);
		}
		case TSMP_CP_GET_SW_INFO:
		{
			struct tsmp_names *waited = (struct tsmp_names *)record;

			if (tsmp_cp_get_sw_info_check((struct tsmp_counted_body *)body,
			    size) == 0)
				return PROTOCOL_SHORT;
			tsmp_cp_get_sw_info_fill(&cp_get_sw_info, id_first, id_second,
			    (struct tsmp_counted_body *)body, size);
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL)
				tsmp_cp_get_sw_info_fill(waited, id_first, id_second,
				    (struct tsmp_counted_body *)copy, size);
			return protocol_deliver(handle, waiter, handler, &cp_get_sw_info,
			    waited);
		}
		case TSMP_CP_SW_INFO:
		{
			struct tsmp_result_keys *waited = (struct tsmp_result_keys *)record;

			if (tsmp_cp_sw_info_check((struct tsmp_result_keys_body *)body,
			    size) == 0)
				return PROTOCOL_SHORT;
			tsmp_cp_sw_info_fill(&cp_sw_info, id_first, id_second,
			    (struct tsmp_result_keys_body *)body, size);
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL)
				tsmp_cp_sw_info_fill(waited, id_first, id_second,
				    (struct tsmp_result_keys_body *)copy, size);
			return protocol_deliver(handle, waiter, handler, &cp_sw_info, waited);
		}
		case TSMP_CP_GET_EXPIRY:
		{
			struct tsmp_request *waited = (struct tsmp_request *)record;

			cp_get_expiry.id[0] = id_first;
			cp_get_expiry.id[1] = id_second;
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL) {
				waited->id[0] = id_first;
				waited->id[1] = id_second;
			}
			return protocol_deliver(handle, waiter, handler, &cp_get_expiry,
			    waited);
		}
		case TSMP_CP_EXPIRY:
		{
			struct tsmp_words *waited = (struct tsmp_words *)record;

			if (size < 2 * sizeof(body[0]))
				return PROTOCOL_SHORT;
			tsmp_cp_expiry_fill(&cp_expiry, id_first, id_second, (u_int32_t *)body);
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL)
				tsmp_cp_expiry_fill(waited, id_first, id_second,
				    (u_int32_t *)copy);
			return protocol_deliver(handle, waiter, handler, &cp_expiry, waited);
		}
		case TSMP_CP_GET_BLOCKS:
		{
			struct tsmp_request *waited = (struct tsmp_request *)record;

			cp_get_blocks.id[0] = id_first;
			cp_get_blocks.id[1] = id_second;
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL) {
				waited->id[0] = id_first;
				waited->id[1] = id_second;
			}
			return protocol_deliver(handle, waiter, handler, &cp_get_blocks,
			    waited);
		}
		case TSMP_CP_BLOCKS:
		{
			struct tsmp_cp_blocks *waited = (struct tsmp_cp_blocks *)record;

			if (size < sizeof(struct tsmp_cp_blocks_body))
				return PROTOCOL_SHORT;
			tsmp_cp_blocks_fill(&cp_blocks, id_first, id_second,
			    (struct tsmp_cp_blocks_body *)body);
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL)
				tsmp_cp_blocks_fill(waited, id_first, id_second,
				    (struct tsmp_cp_blocks_body *)copy);
			return protocol_deliver(handle, waiter, handler, &cp_blocks, waited);
		}
		default:
			return PROTOCOL_PASSED;
		}
	case TSMP_TARGET:
		switch (code) {
		case TSMP_TARGET_GET_STATE:
		{
			struct tsmp_request *waited = (struct tsmp_request *)record;

			target_get_state.id[0] = id_first;
			target_get_state.id[1] = id_second;
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL) {
				waited->id[0] = id_first;
				waited->id[1] = id_second;
			}
			return protocol_deliver(handle, waiter, handler, &target_get_state,
			    waited);
		}
		case TSMP_TARGET_STATE:
		{
			struct tsmp_words *waited = (struct tsmp_words *)record;

			if (size < 2 * sizeof(body[0]))
				return PROTOCOL_SHORT;
			tsmp_target_state_fill(&target_state, id_first, id_second,
			    (u_int32_t *)body);
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL)
				tsmp_target_state_fill(waited, id_first, id_second,
				    (u_int32_t *)copy);
			return protocol_deliver(handle, waiter, handler, &target_state, waited);
		}
		case TSMP_TARGET_CONTROL:
		{
			struct tsmp_word *waited = (struct tsmp_word *)record;
			u_int32_t *copied = (u_int32_t *)copy;

			if (size < sizeof(body[0]))
				return PROTOCOL_SHORT;
			target_control.id[0] = id_first;
			target_control.id[1] = id_second;
			target_control.word = tsmp_target_word(body);
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL) {
				waited->id[0] = id_first;
				waited->id[1] = id_second;
				waited->word = tsmp_target_word(copied);
			}
			return protocol_deliver(handle, waiter, handler, &target_control,
			    waited);
		}
		case TSMP_TARGET_CONTROL_RESULT:
		{
			struct tsmp_word *waited = (struct tsmp_word *)record;
			u_int32_t *copied = (u_int32_t *)copy;

			if (size < sizeof(body[0]))
				return PROTOCOL_SHORT;
			target_control_result.word = body[0];
			target_control_result.id[0] = id_first;
			target_control_result.id[1] = id_second;
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL) {
				waited->id[0] = id_first;
				waited->id[1] = id_second;
				waited->word = copied[0];
			}
			return protocol_deliver(handle, waiter, handler, &target_control_result,
			    waited);
		}
		case TSMP_TARGET_ACTIVATE:
		{
			struct tsmp_sized *waited = (struct tsmp_sized *)record;

			if (!tsmp_activate_check((struct tsmp_sized_body *)body, size))
				return PROTOCOL_SHORT;
			tsmp_activate_fill(&activate, id_first, id_second,
			    (struct tsmp_sized_body *)body);
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL)
				tsmp_activate_fill(waited, id_first, id_second,
				    (struct tsmp_sized_body *)copy);
			return protocol_deliver(handle, waiter, handler, &activate, waited);
		}
		case TSMP_TARGET_ACTIVATED:
		{
			struct tsmp_words *waited = (struct tsmp_words *)record;

			if (size < 2 * sizeof(body[0]))
				return PROTOCOL_SHORT;
			tsmp_activated_fill(&activated, id_first, id_second, (u_int32_t *)body);
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL)
				tsmp_activated_fill(waited, id_first, id_second,
				    (u_int32_t *)copy);
			return protocol_deliver(handle, waiter, handler, &activated, waited);
		}
		case TSMP_TARGET_WORD:
		{
			struct tsmp_word *waited = (struct tsmp_word *)record;
			u_int32_t *copied = (u_int32_t *)copy;

			if (size < sizeof(body[0]))
				return PROTOCOL_SHORT;
			target_word.id[0] = id_first;
			target_word.id[1] = id_second;
			target_word.word = tsmp_target_word(body);
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL) {
				waited->id[0] = id_first;
				waited->id[1] = id_second;
				waited->word = tsmp_target_word(copied);
			}
			return protocol_deliver(handle, waiter, handler, &target_word, waited);
		}
		case TSMP_TARGET_WORD_RESULT:
		{
			struct tsmp_word *waited = (struct tsmp_word *)record;
			u_int32_t *copied = (u_int32_t *)copy;

			if (size < sizeof(body[0]))
				return PROTOCOL_SHORT;
			target_word_result.word = body[0];
			target_word_result.id[0] = id_first;
			target_word_result.id[1] = id_second;
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL) {
				waited->id[0] = id_first;
				waited->id[1] = id_second;
				waited->word = copied[0];
			}
			return protocol_deliver(handle, waiter, handler, &target_word_result,
			    waited);
		}
		default:
			return PROTOCOL_PASSED;
		}
	case TSMP_SETTING:
		switch (code) {
		case TSMP_SETTING_NAMES:
		case TSMP_SETTING_NAMES + TSMP_SETTING_ALTERNATE:
		{
			struct tsmp_setting_names *waited = (struct tsmp_setting_names *)record;

			if (tsmp_setting_names_check((struct tsmp_counted_body *)body,
			    size) == 0)
				return PROTOCOL_SHORT;
			tsmp_setting_names_fill(&setting_names, id_first, id_second,
			    (struct tsmp_counted_body *)body, size);
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL)
				tsmp_setting_names_fill(waited, id_first, id_second,
				    (struct tsmp_counted_body *)copy, size);
			return protocol_deliver(handle, waiter, handler, &setting_names,
			    waited);
		}
		case TSMP_SETTING_KEYS:
		case TSMP_SETTING_KEYS + TSMP_SETTING_ALTERNATE:
		{
			struct tsmp_setting_keys *waited = (struct tsmp_setting_keys *)record;

			if (size < sizeof(struct tsmp_result_keys_body))
				return PROTOCOL_SHORT;
			tsmp_setting_keys_fill(&setting_keys, id_first, id_second,
			    (struct tsmp_result_keys_body *)body, size);
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL)
				tsmp_setting_keys_fill(waited, id_first, id_second,
				    (struct tsmp_result_keys_body *)copy, size);
			return protocol_deliver(handle, waiter, handler, &setting_keys, waited);
		}
		case TSMP_SETTING_SET:
		{
			struct tsmp_keys *waited = (struct tsmp_keys *)record;

			if (tsmp_setting_set_check((struct tsmp_counted_body *)body, size) == 0)
				return PROTOCOL_SHORT;
			tsmp_setting_set_fill(&setting_set, id_first, id_second,
			    (struct tsmp_counted_body *)body, size);
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL)
				tsmp_setting_set_fill(waited, id_first, id_second,
				    (struct tsmp_counted_body *)copy, size);
			return protocol_deliver(handle, waiter, handler, &setting_set, waited);
		}
		case TSMP_SETTING_SET_RESULT:
		{
			struct tsmp_word *waited = (struct tsmp_word *)record;
			u_int32_t *copied = (u_int32_t *)copy;

			if (size < sizeof(body[0]))
				return PROTOCOL_SHORT;
			setting_set_result.word = body[0];
			setting_set_result.id[0] = id_first;
			setting_set_result.id[1] = id_second;
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL) {
				waited->id[0] = id_first;
				waited->id[1] = id_second;
				waited->word = copied[0];
			}
			return protocol_deliver(handle, waiter, handler, &setting_set_result,
			    waited);
		}
		case TSMP_SETTING_UI_FILE:
		{
			struct tsmp_sized *waited = (struct tsmp_sized *)record;

			if (!tsmp_ui_file_check((struct tsmp_sized_body *)body, size))
				return PROTOCOL_SHORT;
			tsmp_ui_file_fill(&ui_file, id_first, id_second,
			    (struct tsmp_sized_body *)body);
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL)
				tsmp_ui_file_fill(waited, id_first, id_second,
				    (struct tsmp_sized_body *)copy);
			return protocol_deliver(handle, waiter, handler, &ui_file, waited);
		}
		case TSMP_SETTING_UI_FILE_RESULT:
		{
			struct tsmp_word *waited = (struct tsmp_word *)record;
			u_int32_t *copied = (u_int32_t *)copy;

			if (size < sizeof(body[0]))
				return PROTOCOL_SHORT;
			ui_file_result.word = body[0];
			ui_file_result.id[0] = id_first;
			ui_file_result.id[1] = id_second;
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL) {
				waited->id[0] = id_first;
				waited->id[1] = id_second;
				waited->word = copied[0];
			}
			return protocol_deliver(handle, waiter, handler, &ui_file_result,
			    waited);
		}
		case TSMP_SETTING_GET_FILE:
		{
			struct tsmp_request *waited = (struct tsmp_request *)record;

			setting_get_file.id[0] = id_first;
			setting_get_file.id[1] = id_second;
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL) {
				waited->id[0] = id_first;
				waited->id[1] = id_second;
			}
			return protocol_deliver(handle, waiter, handler, &setting_get_file,
			    waited);
		}
		case TSMP_SETTING_FILE:
		{
			struct tsmp_file *waited = (struct tsmp_file *)record;

			if (size < 2 * sizeof(body[0]))
				return PROTOCOL_SHORT;
			tsmp_setting_file_fill(&setting_file, id_first, id_second,
			    (u_int32_t *)body, size);
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL)
				tsmp_setting_file_fill(waited, id_first, id_second,
				    (u_int32_t *)copy, size);
			return protocol_deliver(handle, waiter, handler, &setting_file, waited);
		}
		default:
			return PROTOCOL_PASSED;
		}
	case TSMP_NOTIFY:
		switch (code) {
		case TSMP_NOTIFY_STATUS:
		case TSMP_NOTIFY_SYNC_REGISTRY:
			return tsmp_notify_word_receive(handle, waiter, handler,
			    (struct tsmp_word *)record, (u_int32_t *)copy, id_first, id_second,
			    (u_int32_t *)body, size);
		case TSMP_NOTIFY_REGISTRY:
		case TSMP_NOTIFY_INFO:
		case TSMP_NOTIFY_SW_INFO:
			return tsmp_notify_keys_receive(handle, waiter, handler,
			    (struct tsmp_keys *)record, (struct tsmp_counted_body *)copy,
			    id_first, id_second,
			    (struct tsmp_counted_body *)body, size);
		case TSMP_NOTIFY_RECEIVED:
		{
			struct tsmp_word *waited = (struct tsmp_word *)record;
			u_int32_t *copied = (u_int32_t *)copy;

			if (size < sizeof(body[0]))
				return PROTOCOL_SHORT;
			notify_received.id[0] = id_first;
			notify_received.id[1] = id_second;
			notify_received.word = tsmp_notify_received(body);
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL) {
				waited->id[0] = id_first;
				waited->id[1] = id_second;
				waited->word = tsmp_notify_received(copied);
			}
			return protocol_deliver(handle, waiter, handler, &notify_received,
			    waited);
		}
		case TSMP_NOTIFY_SYNC:
		{
			struct tsmp_request *waited = (struct tsmp_request *)record;

			notify_sync.id[0] = id_first;
			notify_sync.id[1] = id_second;
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL) {
				waited->id[0] = id_first;
				waited->id[1] = id_second;
			}
			return protocol_deliver(handle, waiter, handler, &notify_sync, waited);
		}
		case TSMP_NOTIFY_UI_FILE:
		case TSMP_NOTIFY_EVENT_LOG:
			return tsmp_notify_chunk_receive(handle, waiter, handler,
			    (struct tsmp_chunk *)record, (struct tsmp_chunk_body *)copy,
			    id_first, id_second,
			    (struct tsmp_chunk_body *)body, size);
		case TSMP_NOTIFY_TIME:
			return tsmp_notify_time_receive(handle, waiter, handler,
			    (struct tsmp_words *)record, (u_int32_t *)copy, id_first, id_second,
			    (u_int32_t *)body, size);
		case TSMP_NOTIFY_BYTES:
			return tsmp_notify_bytes_receive(handle, waiter, handler,
			    (struct tsmp_notify_bytes *)record, copy, id_first, id_second, body,
			    size);
		case TSMP_NOTIFY_LIST:
			return tsmp_notify_list_receive(handle, waiter, handler,
			    (struct tsmp_notify_list *)record, (u_int32_t *)copy, id_first,
			    id_second,
			    (u_int32_t *)body, size);
		default:
			return PROTOCOL_PASSED;
		}
	case TSMP_EVENT_LOG:
		switch (code) {
		case TSMP_EVENT_LOG_GET_TIME:
		{
			struct tsmp_request *waited = (struct tsmp_request *)record;

			get_time.id[0] = id_first;
			get_time.id[1] = id_second;
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL) {
				waited->id[0] = id_first;
				waited->id[1] = id_second;
			}
			return protocol_deliver(handle, waiter, handler, &get_time, waited);
		}
		case TSMP_EVENT_LOG_TIME:
			return tsmp_time_receive(handle, waiter, handler,
			    (struct tsmp_time *)record, (u_int32_t *)copy, id_first, id_second,
			    (u_int32_t *)body, size);
		case TSMP_EVENT_LOG_GET_LIST:
		{
			struct tsmp_request *waited = (struct tsmp_request *)record;

			get_event_logs.id[0] = id_first;
			get_event_logs.id[1] = id_second;
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL) {
				waited->id[0] = id_first;
				waited->id[1] = id_second;
			}
			return protocol_deliver(handle, waiter, handler, &get_event_logs,
			    waited);
		}
		case TSMP_EVENT_LOG_LIST:
			return tsmp_event_logs_receive(handle, waiter, handler,
			    (struct tsmp_event_logs *)record,
			    (struct tsmp_event_logs_body *)copy, id_first, id_second,
			    (struct tsmp_event_logs_body *)body, size);
		case TSMP_EVENT_LOG_GET:
		{
			struct tsmp_event_log_request *waited =
			    (struct tsmp_event_log_request *)record;

			if (size < TSMP_EVENT_LOG_ENTRY)
				return PROTOCOL_SHORT;
			get_event_log.body = body;
			get_event_log.id[0] = id_first;
			get_event_log.id[1] = id_second;
			if (waiter == NULL)
				waited = NULL;
			if (waited != NULL) {
				waited->id[0] = id_first;
				waited->id[1] = id_second;
				waited->body = copy;
			}
			return protocol_deliver(handle, waiter, handler, &get_event_log,
			    waited);
		}
		case TSMP_EVENT_LOG_BYTES:
			return tsmp_event_log_receive(handle, waiter, handler,
			    (struct tsmp_file *)record, (u_int32_t *)copy, id_first, id_second,
			    (u_int32_t *)body, size);
		default:
			return PROTOCOL_PASSED;
		}
	default:
		return PROTOCOL_PASSED;
	}
}

static int
tsmp_receive(int handle, int channel, int reserved, struct protocol_header *packet,
    void *body, size_t size)
{
	struct tsmp_head *words = (struct tsmp_head *)body;

	if (size < sizeof(*words))
		return PROTOCOL_SHORT;
	return tsmp_receive_message(handle, words->message & 0xff,
	    words->message >> 8 & 0xff, words->id[0], words->id[1], words->body,
	    size - sizeof(*words));
}
