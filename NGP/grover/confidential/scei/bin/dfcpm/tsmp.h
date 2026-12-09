/*
 * TSMP, the protocol of the host's target manager: the keys the CP and the Vita keep
 * (registry settings, boot parameters, the kit's information), the setting UI file, the
 * event logs, the target's state and its activation. The CP answers part of it itself
 * and passes the rest between the host and the Vita.
 */

#ifndef TSMP_H
#define TSMP_H

#include <sys/types.h>
#include <string.h>

#include "protocol.h"

#define TSMP_PROTOCOL		0x2000

/*
 * Message types, and their codes. Types 0 to 2 are taken apart as the others are, but
 * nothing in dfcpm sets a handler for them or sends them.
 */
#define TSMP_CP			3	/* what the CP keeps itself */
#define TSMP_CP_GET_INFO	0
#define TSMP_CP_INFO		1
#define TSMP_CP_SET_INFO	2
#define TSMP_CP_SET_INFO_RESULT	3
#define TSMP_CP_GET_SW_INFO	4
#define TSMP_CP_SW_INFO		5
#define TSMP_CP_GET_EXPIRY	6
#define TSMP_CP_EXPIRY		7
#define TSMP_CP_GET_BLOCKS	8
#define TSMP_CP_BLOCKS		9

#define TSMP_TARGET		4	/* the target's state and its activation */
#define TSMP_TARGET_GET_STATE	0
#define TSMP_TARGET_STATE	1
#define TSMP_TARGET_CONTROL	2
#define TSMP_TARGET_CONTROL_RESULT 3
#define TSMP_TARGET_ACTIVATE	4
#define TSMP_TARGET_ACTIVATED	5
#define TSMP_TARGET_WORD	6	/* one word, and its answer of one word */
#define TSMP_TARGET_WORD_RESULT	7

#define TSMP_SETTING		5	/* the settings: keys by their names */
#define TSMP_SETTING_NAMES	0	/* and 2 */
#define TSMP_SETTING_KEYS	1	/* and 3 */
#define TSMP_SETTING_ALTERNATE	2	/* added to the two above: the same messages again */
#define TSMP_SETTING_SET	4
#define TSMP_SETTING_SET_RESULT	5
#define TSMP_SETTING_UI_FILE	6
#define TSMP_SETTING_UI_FILE_RESULT 7
#define TSMP_SETTING_GET_FILE	8
#define TSMP_SETTING_FILE	9

#define TSMP_NOTIFY		6	/* what the target tells unasked, and the answers */
#define TSMP_NOTIFY_STATUS	0
#define TSMP_NOTIFY_REGISTRY	1
#define TSMP_NOTIFY_RECEIVED	3
#define TSMP_NOTIFY_SYNC	4
#define TSMP_NOTIFY_INFO	5
#define TSMP_NOTIFY_SW_INFO	6
#define TSMP_NOTIFY_SYNC_REGISTRY 8
#define TSMP_NOTIFY_UI_FILE	9
#define TSMP_NOTIFY_TIME	10
#define TSMP_NOTIFY_BYTES	11
#define TSMP_NOTIFY_LIST	12
#define TSMP_NOTIFY_EVENT_LOG	13

#define TSMP_EVENT_LOG		7	/* the event logs the CP keeps, and its clock */
#define TSMP_EVENT_LOG_GET_TIME	0
#define TSMP_EVENT_LOG_TIME	1
#define TSMP_EVENT_LOG_GET_LIST	2
#define TSMP_EVENT_LOG_LIST	3
#define TSMP_EVENT_LOG_GET	4
#define TSMP_EVENT_LOG_BYTES	5

#define TSMP_TYPES		8
#define TSMP_CODES		14
#define TSMP_ANY		0xffffffff	/* the code of the handler of all the others */

/* TSMP_NOTIFY_STATUS's word */
#define TSMP_STATUS_NOTIFY	0x2	/* the hooks' notify is told TSMP_EVENT_STATUS */
#define TSMP_EVENT_STATUS	0x200

/* results */
#define TSMP_RESULT_NOT_FOUND	2

/* the domains of the keys, by the prefix of their names */
#define TSMP_DOMAIN_NONE	0
#define TSMP_DOMAINS		5

/* the types of a key's value, in its word's upper half over the value's size */
#define TSMP_VALUE_INTEGER	0x0000
#define TSMP_VALUE_BYTES	0x0001
#define TSMP_VALUE_STRING	0x0002
#define TSMP_VALUE_NONE		0x00ff

#define TSMP_NAME_MAX		1023
#define TSMP_NAME_ROOM		0x400

/* the most a message's body carries, and the most of the pieces of a longer one */
#define TSMP_BODY_MAX		(PROTOCOL_PACKET_MAX - 0x1c)
#define TSMP_CHUNK_MAX		TSMP_BODY_MAX
#define TSMP_EVENT_LOG_ENTRY	16	/* an event log's name in TSMP_EVENT_LOG_LIST */
#define TSMP_CP_BLOCK		44

/* a message after the packet's header */
struct tsmp_message_words {
	u_int8_t type;
	u_int8_t code;
	u_int16_t count;	/* the message's own: whether more of it follows, ... */
	u_int32_t id[2];
	u_int32_t body[0];
};

/*
 * A key: its size, its name's size with the NUL, the name padded to words (the last one
 * cleared first), the value's type and size, the value. A name is a key's first part
 * alone, counted from its size word.
 */
#define KEY_SIZE		0
#define KEY_NAME_SIZE		1
#define KEY_NAME		2
#define KEY_VALUE_WORD		2	/* this and the next from the name's end */
#define KEY_VALUE		3

struct tsmp_value {
	u_int16_t size;
	u_int16_t type;
	u_int32_t bytes[0];
};

/* the bodies */
struct tsmp_counted_body {	/* names, keys */
	u_int16_t count;
	u_int16_t reserved;
	u_int32_t entries[0];
};

struct tsmp_result_keys_body {
	u_int32_t result;
	u_int16_t count;
	u_int16_t reserved;
	u_int32_t keys[0];
};

struct tsmp_sized_body {
	u_int32_t size;
	u_int32_t bytes[0];
};

struct tsmp_word_bytes_body {
	u_int32_t word;
	u_int8_t bytes[0];
};

struct tsmp_words_bytes_body {
	u_int32_t first;
	u_int32_t second;
	u_int8_t bytes[0];
};

struct tsmp_cp_blocks_body {
	u_int32_t result;
	u_int8_t first[TSMP_CP_BLOCK];
	u_int8_t second[TSMP_CP_BLOCK];
};

struct tsmp_chunk_body {
	u_int32_t result;
	u_int32_t offset;	/* of this chunk in the file */
	u_int32_t size;		/* of this chunk */
	u_int32_t total;	/* of the file */
	u_int8_t bytes[0];
};

struct tsmp_event_logs_body {
	u_int32_t result;
	u_int32_t count;
	u_int8_t entries[0][TSMP_EVENT_LOG_ENTRY];
};

/* the records the handlers get; id: the request's, sent back with its answer */
struct tsmp_request {
	u_int32_t id[2];
};

struct tsmp_word {
	u_int32_t id[2];
	u_int32_t word;
};

struct tsmp_words {
	u_int32_t id[2];
	u_int32_t first;
	u_int32_t second;
};

struct tsmp_sized {
	u_int32_t id[2];
	size_t size;
	void *bytes;
};

struct tsmp_names {
	u_int32_t id[2];
	u_int32_t count;
	u_int32_t *names;
	size_t size;
};

struct tsmp_setting_names {
	u_int32_t id[2];
	u_int32_t count;
	size_t size;
	u_int32_t *names;
};

struct tsmp_result_keys {
	u_int32_t id[2];
	u_int32_t result;
	u_int32_t count;
	u_int32_t *keys;
	size_t size;
};

struct tsmp_word_list {
	u_int32_t id;
	u_int32_t word;
	u_int32_t count;
	u_int32_t *words;
};

struct tsmp_cp_blocks {
	u_int32_t id[2];
	u_int32_t result;
	void *first;
	void *second;
};

struct tsmp_keys {
	u_int32_t id[2];
	u_int32_t count;
	size_t size;
	u_int32_t *keys;
};

struct tsmp_setting_keys {
	u_int32_t id[2];
	u_int32_t more;		/* the message's count word */
	u_int32_t result;
	u_int32_t count;
	size_t size;
	u_int32_t *keys;
	size_t body_size;
	void *body;
};

struct tsmp_file {
	u_int32_t id[2];
	u_int32_t result;
	u_int32_t more;
	u_int32_t second;	/* the body's second word: a size, a flag */
	void *bytes;
	size_t body_size;
	void *body;
};

struct tsmp_chunk {
	u_int32_t id[2];
	u_int32_t result;
	u_int32_t offset;
	u_int32_t size;
	u_int32_t total;
	void *bytes;
};

struct tsmp_notify_bytes {
	u_int32_t id[2];
	u_int32_t more;
	void *bytes;
	size_t size;
	void *body;
};

struct tsmp_notify_list {
	u_int32_t id[2];
	u_int32_t word;
	u_int32_t more;
	u_int32_t count;
	u_int32_t *entries;
	size_t size;
	size_t body_size;
	void *body;
};

struct tsmp_time {
	u_int32_t id[2];
	u_int32_t words[3];
};

struct tsmp_event_logs {
	u_int32_t id[2];
	u_int32_t result;
	u_int32_t count;
	void *entries;
};

struct tsmp_event_log_request {
	u_int32_t id[2];
	void *body;
};

/* a message no handler is set for */
struct tsmp_message {
	unsigned int type;
	unsigned int code;
	u_int32_t id[2];
	u_int32_t *body;
	size_t size;
};

/* a key of a list taken apart */
struct tsmp_key {
	size_t name_size;
	size_t size;
	u_int32_t *name;	/* the name's size word, the name after it */
	u_int32_t *key;
	u_int32_t result;	/* the two words after the key, in the lists that have them */
	u_int32_t result_upper;
	unsigned int domain;
};

/* a string's length, counted no further than TSMP_NAME_MAX */
static inline size_t
tsmp_length(const char *string)
{
	size_t length = 0;

	if (string[0] != '\0') {
		do {
			length++;
		} while (string[length] != '\0' && length < TSMP_NAME_MAX);
	}
	return length;
}

/* a string's size with its NUL, in whole words */
static inline size_t
tsmp_padded(size_t length)
{
	return (length + 1 + 3) & ~3;
}

static inline u_int32_t *
tsmp_word_at(u_int32_t *words, size_t offset)
{
	return (u_int32_t *)((char *)words + offset);
}

/* the message's count word, from its body */
static inline u_int32_t
tsmp_count_of(void *body)
{
	return ((struct tsmp_message_words *)body - 1)->count;
}

/* the word before a key's value, after its name of `name_size' bytes */
static inline void
tsmp_key_value_word(u_int32_t *key, size_t name_size, int size, int type)
{
	*tsmp_word_at(key, name_size + KEY_VALUE_WORD * sizeof(key[0])) = size | type << 16;
}

/* a key's name: the bytes it takes, padding and all */
static inline size_t
tsmp_key_name(u_int32_t *key, const char *name)
{
	size_t length = tsmp_length(name);
	size_t padded = tsmp_padded(length);

	key[KEY_NAME_SIZE] = length + 1;
	tsmp_word_at(key, padded)[KEY_NAME - 1] = 0;
	memcpy(&key[KEY_NAME], name, length + 1);
	return padded;
}

/* tsmp.cpp */
protocol_handler_t tsmp_get_handler(unsigned int type, unsigned int code);
bool tsmp_fits(size_t size, size_t used);
void tsmp_term(void);
protocol_handler_t tsmp_set_handler(unsigned int type, unsigned int code,
    protocol_handler_t handler);
u_int32_t *tsmp_put_count(u_int32_t *body, u_int32_t count);
u_int32_t *tsmp_put_value_word(u_int32_t *key, size_t name_size, int size, int type);
size_t tsmp_put_name(u_int32_t *key, const char *name);
int tsmp_make_message(u_int32_t *message, size_t room, int type, int code,
    u_int16_t count, u_int32_t id_first, u_int32_t id_second, size_t size,
    const void *bytes);
size_t tsmp_names_strip_prefix(u_int32_t *out, u_int32_t *names, size_t size,
    unsigned int count);
int tsmp_init(void);
void tsmp_notify(u_int32_t protocol, int event);
void tsmp_keys_free(struct tsmp_key *keys, void *translated);
int tsmp_keys_with_result(u_int32_t *keys, unsigned int count, void **out,
    size_t *out_size, u_int8_t result);
u_int32_t *tsmp_names_without_prefix(unsigned int count, u_int32_t *names, size_t size,
    size_t *out_size);
int tsmp_send(int handle, int destination, int type, int code, u_int32_t id_first,
    u_int32_t id_second, const void *body, size_t size, u_int8_t count);
int tsmp_send_event_log(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t result, u_int32_t second, const void *bytes, size_t size);
int tsmp_send_event_log_chunks(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t result, u_int32_t second, const char *bytes, size_t size);
int tsmp_send_get_event_log(int handle, u_int32_t id_first, u_int32_t id_second,
    const void *entry);
int tsmp_send_event_logs(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t result, u_int32_t count, const void *entries);
int tsmp_send_time(int handle, u_int32_t id_first, u_int32_t id_second, u_int32_t first,
    u_int32_t second, u_int32_t third);
int tsmp_send_notify_bytes(int handle, u_int32_t id_first, u_int32_t id_second,
    const void *bytes, size_t size);
int tsmp_send_notify_bytes_chunks(int handle, u_int32_t id_first, u_int32_t id_second,
    const char *bytes, size_t size);
int tsmp_send_notify_list(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t word, size_t size, const void *entries);
int tsmp_send_setting_file(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t result, size_t size, const void *bytes);
int tsmp_send_setting_file_chunks(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t result, size_t size, const char *bytes);
int tsmp_send_setting_keys(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t result, u_int32_t count, size_t size, const void *keys, bool alternate);
int tsmp_send_setting_keys_chunks(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t result, u_int32_t count, size_t size, const char *keys, int unused,
    bool alternate);
int tsmp_send_setting_names(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t word, size_t size, const void *names, bool alternate);
int tsmp_send_cp_get_sw_info(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t word, const void *names, size_t size);
int tsmp_send_activate(int handle, u_int32_t id_first, u_int32_t id_second, size_t size,
    const void *bytes);
int tsmp_send_word_list(int handle, u_int32_t id_second, u_int32_t first,
    u_int32_t second, const void *words, size_t size);
int tsmp_send_words(int handle, int destination, u_int32_t first, u_int32_t second,
    u_int8_t type, u_int8_t code, u_int32_t id_first, u_int32_t id_second);
int tsmp_send_word(int handle, int destination, u_int32_t word, int type, u_int8_t code,
    u_int32_t id_first, u_int32_t id_second);
int tsmp_send_cp_set_info(int handle, u_int32_t id_first, u_int32_t id_second,
    size_t size, const void *bytes);
int tsmp_send_setting_set(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t word, size_t size, const void *keys);
int tsmp_send_cp_get_info(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t word, const void *names, size_t size);
int tsmp_send_cp_blocks(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t result, size_t size, const void *blocks);
int tsmp_send_ui_file(int handle, u_int32_t id_first, u_int32_t id_second, size_t size,
    const void *bytes);
int tsmp_send_cp_info(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t result, u_int32_t count, const void *keys, size_t size);
int tsmp_send_word_bytes(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t word, size_t size, const void *bytes, u_int8_t type, u_int8_t code);
int tsmp_send_cp_sw_info(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t result, u_int32_t count, const void *keys, size_t size);
/* the value of a key, after its name */
static inline struct tsmp_value *
tsmp_key_value(u_int32_t *key)
{
	return (struct tsmp_value *)tsmp_word_at(key,
	    ((key[KEY_NAME_SIZE] + 3) & ~3) + KEY_VALUE_WORD * sizeof(key[0]));
}

int tsmp_receive_message(int handle, unsigned int type, unsigned int code,
    u_int32_t id_first, u_int32_t id_second, u_int32_t *body, size_t size);

/* tsmp_message.cpp */
extern const char *tsmp_prefixes[TSMP_DOMAINS + 1];

size_t tsmp_key_put_none(u_int32_t *key, const char *name);
size_t tsmp_key_put_bytes(u_int32_t *key, const char *name, const void *bytes,
    size_t size);
size_t tsmp_key_put_string(u_int32_t *key, const char *name, const char *string);
size_t tsmp_key_put_integer(u_int32_t *key, const char *name, u_int32_t integer);
size_t tsmp_key_put_renamed(u_int32_t *out, const char *name, u_int32_t *key);
size_t tsmp_keys_add_prefix(u_int32_t *out, u_int32_t *keys, size_t size,
    unsigned int domain, unsigned int count, bool with_results);
u_int32_t *tsmp_keys_with_prefix(unsigned int count, u_int32_t *keys, size_t size,
    unsigned int domain, size_t *out_size, bool with_results);
size_t tsmp_keys_strip_prefix(u_int32_t *out, u_int32_t *keys, unsigned int count,
    unsigned int *rejected_count, void *rejected, size_t *rejected_size);
struct tsmp_key *tsmp_keys_parse(unsigned int count, u_int32_t *keys, size_t size,
    unsigned int domain, u_int32_t **translated, bool with_results,
    unsigned int *rejected_count, void *rejected, size_t *rejected_size);

/*
 * What follows is called through its address by the function that takes the messages
 * apart (Sony's loads each one from its literal pool), and by nothing else.
 */
#pragma long_calls
u_int32_t tsmp_result_keys_count(struct tsmp_result_keys_body *body);
u_int32_t tsmp_names_count(struct tsmp_counted_body *body);
u_int32_t tsmp_target_word(u_int32_t *body);
u_int32_t tsmp_notify_status(u_int32_t *body);
u_int32_t tsmp_notify_received(u_int32_t *body);
struct tsmp_result_keys *tsmp_cp_info_fill(struct tsmp_result_keys *info,
    u_int32_t id_first, u_int32_t id_second, struct tsmp_result_keys_body *body,
    size_t size);
struct tsmp_sized *tsmp_cp_set_info_fill(struct tsmp_sized *sized, u_int32_t id_first,
    u_int32_t id_second, struct tsmp_sized_body *body);
struct tsmp_names *tsmp_cp_get_sw_info_fill(struct tsmp_names *names,
    u_int32_t id_first, u_int32_t id_second, struct tsmp_counted_body *body,
    size_t size);
struct tsmp_result_keys *tsmp_cp_sw_info_fill(struct tsmp_result_keys *info,
    u_int32_t id_first, u_int32_t id_second, struct tsmp_result_keys_body *body,
    size_t size);
struct tsmp_words *tsmp_cp_expiry_fill(struct tsmp_words *words, u_int32_t id_first,
    u_int32_t id_second, u_int32_t *body);
struct tsmp_cp_blocks *tsmp_cp_blocks_fill(struct tsmp_cp_blocks *blocks,
    u_int32_t id_first, u_int32_t id_second, struct tsmp_cp_blocks_body *body);
struct tsmp_words *tsmp_target_state_fill(struct tsmp_words *words, u_int32_t id_first,
    u_int32_t id_second, u_int32_t *body);
struct tsmp_sized *tsmp_activate_fill(struct tsmp_sized *sized, u_int32_t id_first,
    u_int32_t id_second, struct tsmp_sized_body *body);
struct tsmp_words *tsmp_activated_fill(struct tsmp_words *words, u_int32_t id_first,
    u_int32_t id_second, u_int32_t *body);
int tsmp_setting_names_check(struct tsmp_counted_body *body, size_t size);
struct tsmp_sized *tsmp_ui_file_fill(struct tsmp_sized *sized, u_int32_t id_first,
    u_int32_t id_second, struct tsmp_sized_body *body);
struct tsmp_setting_names *tsmp_setting_names_fill(struct tsmp_setting_names *names,
    u_int32_t id_first, u_int32_t id_second, struct tsmp_counted_body *body,
    size_t size);
struct tsmp_word_list *tsmp_word_list_fill(struct tsmp_word_list *list,
    u_int32_t id_first, u_int32_t id_second, struct tsmp_result_keys_body *body);
bool tsmp_activate_check(struct tsmp_sized_body *body, size_t size);
bool tsmp_cp_set_info_check(struct tsmp_sized_body *body, size_t size);
struct tsmp_names *tsmp_cp_get_info_fill(struct tsmp_names *names, u_int32_t id_first,
    u_int32_t id_second, struct tsmp_counted_body *body, size_t size);
int tsmp_cp_info_check(struct tsmp_result_keys_body *body, size_t size);
int tsmp_cp_get_sw_info_check(struct tsmp_counted_body *body, size_t size);
int tsmp_cp_sw_info_check(struct tsmp_result_keys_body *body, size_t size);
bool tsmp_ui_file_check(struct tsmp_sized_body *body, size_t size);
int tsmp_notify_word_receive(int handle, void *waiter, protocol_handler_t handler,
    struct tsmp_word *waited, u_int32_t *copied, u_int32_t id_first,
    u_int32_t id_second, u_int32_t *body, size_t size);
struct tsmp_keys *tsmp_setting_set_fill(struct tsmp_keys *keys, u_int32_t id_first,
    u_int32_t id_second, struct tsmp_counted_body *body, size_t size);
int tsmp_setting_set_check(struct tsmp_counted_body *body, size_t size);
struct tsmp_file *tsmp_setting_file_fill(struct tsmp_file *file, u_int32_t id_first,
    u_int32_t id_second, u_int32_t *body, size_t size);
int tsmp_notify_bytes_receive(int handle, void *waiter, protocol_handler_t handler,
    struct tsmp_notify_bytes *waited, void *copied, u_int32_t id_first,
    u_int32_t id_second, void *body, size_t size);
struct tsmp_setting_keys *tsmp_setting_keys_fill(struct tsmp_setting_keys *keys,
    u_int32_t id_first, u_int32_t id_second, struct tsmp_result_keys_body *body,
    size_t size);
int tsmp_notify_time_receive(int handle, void *waiter, protocol_handler_t handler,
    struct tsmp_words *waited, u_int32_t *copied, u_int32_t id_first,
    u_int32_t id_second, u_int32_t *body, size_t size);
int tsmp_event_logs_receive(int handle, void *waiter, protocol_handler_t handler,
    struct tsmp_event_logs *waited, struct tsmp_event_logs_body *copied,
    u_int32_t id_first, u_int32_t id_second, struct tsmp_event_logs_body *body,
    size_t size);
int tsmp_notify_keys_receive(int handle, void *waiter, protocol_handler_t handler,
    struct tsmp_keys *waited, struct tsmp_counted_body *copied, u_int32_t id_first,
    u_int32_t id_second, struct tsmp_counted_body *body, size_t size);
int tsmp_time_receive(int handle, void *waiter, protocol_handler_t handler,
    struct tsmp_time *waited, u_int32_t *copied, u_int32_t id_first,
    u_int32_t id_second, u_int32_t *body, size_t size);
int tsmp_event_log_receive(int handle, void *waiter, protocol_handler_t handler,
    struct tsmp_file *waited, u_int32_t *copied, u_int32_t id_first,
    u_int32_t id_second, u_int32_t *body, size_t size);
int tsmp_notify_list_receive(int handle, void *waiter, protocol_handler_t handler,
    struct tsmp_notify_list *waited, u_int32_t *copied, u_int32_t id_first,
    u_int32_t id_second, u_int32_t *body, size_t size);
int tsmp_notify_chunk_receive(int handle, void *waiter, protocol_handler_t handler,
    struct tsmp_chunk *waited, struct tsmp_chunk_body *copied, u_int32_t id_first,
    u_int32_t id_second, struct tsmp_chunk_body *body, size_t size);
#pragma long_calls_off

#endif /* TSMP_H */
