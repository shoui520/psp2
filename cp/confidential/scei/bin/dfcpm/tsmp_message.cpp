/*
 * TSMP's messages: the keys they list written one by one, given the prefix of their
 * domain or stripped of it, and taken apart; the bodies checked and the handlers'
 * records filled from them.
 */

#include <stdlib.h>
#include <string.h>

#include "tsmp.h"

/* the prefix a key's name has outside the CP, by its domain */
const char *tsmp_prefixes[TSMP_DOMAINS + 1] = {
	"none:", "kernel:", "registry:", "cp:", "bootparam:", NULL
};

static char prefixed_name[TSMP_NAME_ROOM];

/* the value of a key, after its name */
static inline struct tsmp_value *
tsmp_key_value(u_int32_t *key)
{
	return (struct tsmp_value *)tsmp_word_at(key,
	    ((key[KEY_NAME_SIZE] + 3) & ~3) + KEY_VALUE_WORD * sizeof(key[0]));
}

/* the domain whose prefix a name of `size' bytes starts with, and the prefix's length */
static inline unsigned int
tsmp_domain_of(const void *name, size_t size, size_t *prefix_length)
{
	unsigned int domain;
	size_t length;

	for (domain = 1; tsmp_prefixes[domain] != NULL; domain++) {
		length = strlen(tsmp_prefixes[domain]);
		if (size > length && memcmp(name, tsmp_prefixes[domain], length) == 0) {
			*prefix_length = length;
			return domain;
		}
	}
	return TSMP_DOMAIN_NONE;
}

/* the count a body of keys has in its first word: 0 is one key */
static inline unsigned int
tsmp_keys_count(struct tsmp_counted_body *body)
{
	unsigned int count = *(u_int32_t *)body & 0xffff;

	if (count == 0)
		count = 1;
	return count;
}

/* whether the keys a body lists are within its `size' */
static inline int
tsmp_keys_within(struct tsmp_counted_body *body, size_t size)
{
	u_int32_t *key;
	u_int32_t *end;
	unsigned int count;
	unsigned int i;

	if (size < sizeof(*body))
		return 0;
	key = body->entries;
	end = tsmp_word_at((u_int32_t *)body, size);
	count = tsmp_keys_count(body);
	if (key > end)
		return 0;
	i = 0;
	while (count > ++i) {
		key = tsmp_word_at(key, key[KEY_SIZE]);
		if (end < key)
			return 0;
	}
	return 1;
}

/* the sizes of `count' keys together, each with `extra' bytes after it; 0 past `room' */
static inline size_t
tsmp_keys_size(u_int32_t *key, unsigned int count, size_t room, size_t extra)
{
	size_t size = key[KEY_SIZE] + extra;
	unsigned int i;

	if (size > room)
		return 0;
	key = tsmp_word_at(key, size);
	for (i = 1; i < count; i++) {
		size_t each = key[KEY_SIZE] + extra;

		size += each;
		key = tsmp_word_at(key, each);
		if (size > room)
			return 0;
	}
	return size;
}

/*
 * The four that follow write one key each, and give its size. After the name come the
 * value's word and the value: KEY_VALUE_WORD and KEY_VALUE count from the name's end.
 */
size_t
tsmp_key_put_none(u_int32_t *key, const char *name)
{
	size_t padded = tsmp_key_name(key, name);
	size_t size = padded + (KEY_VALUE + 1) * sizeof(key[0]);

	key[KEY_SIZE] = size;
	tsmp_key_value_word(key, padded, sizeof(key[0]), TSMP_VALUE_NONE);
	*tsmp_word_at(key, padded + KEY_VALUE * sizeof(key[0])) = 0;
	return size;
}

size_t
tsmp_key_put_bytes(u_int32_t *key, const char *name, const void *bytes, size_t size)
{
	size_t bytes_padded = (size + 3) & ~3;
	size_t padded = tsmp_key_name(key, name);
	size_t value = padded + KEY_VALUE * sizeof(key[0]);
	size_t total = bytes_padded + KEY_VALUE * sizeof(key[0]) + padded;

	key[KEY_SIZE] = total;
	tsmp_key_value_word(key, padded, size, TSMP_VALUE_BYTES);
	if (bytes_padded != 0) {
		tsmp_word_at(key, value + bytes_padded)[-1] = 0;
		memcpy(tsmp_word_at(key, value), bytes, size);
	}
	return total;
}

size_t
tsmp_key_put_string(u_int32_t *key, const char *name, const char *string)
{
	size_t length = tsmp_length(string);
	size_t string_padded = tsmp_padded(length);
	size_t padded = tsmp_key_name(key, name);
	size_t value = padded + KEY_VALUE * sizeof(key[0]);
	size_t size = value + string_padded;

	key[KEY_SIZE] = size;
	tsmp_key_value_word(key, padded, length + 1, TSMP_VALUE_STRING);
	tsmp_word_at(key, value + string_padded)[-1] = 0;
	memcpy(tsmp_word_at(key, value), string, length + 1);
	return size;
}

size_t
tsmp_key_put_integer(u_int32_t *key, const char *name, u_int32_t integer)
{
	size_t padded = tsmp_key_name(key, name);
	size_t size = padded + (KEY_VALUE + 1) * sizeof(key[0]);

	key[KEY_SIZE] = size;
	tsmp_key_value_word(key, padded, sizeof(integer), TSMP_VALUE_INTEGER);
	*tsmp_word_at(key, padded + KEY_VALUE * sizeof(key[0])) = integer;
	return size;
}

/*
 * A key written again under another name, with the value it has: its size.
 */
size_t
tsmp_key_put_renamed(u_int32_t *out, const char *name, u_int32_t *key)
{
	size_t size = tsmp_key_value(key)->size;
	size_t bytes_padded = (size + 3) & ~3;
	size_t padded = tsmp_key_name(out, name);
	size_t value = padded + KEY_VALUE * sizeof(out[0]);
	size_t total = bytes_padded + KEY_VALUE * sizeof(out[0]) + padded;

	out[KEY_SIZE] = total;
	tsmp_key_value_word(out, padded, size, tsmp_key_value(key)->type);
	if (bytes_padded != 0) {
		tsmp_word_at(out, value + bytes_padded)[-1] = 0;
		memcpy(tsmp_word_at(out, value), tsmp_key_value(key)->bytes, size);
	}
	return total;
}

/*
 * Writes `count' keys with their domain's prefix before their names, and with the two
 * result words that follow each when they have them: the bytes written, 0 when a name
 * gets too long or the keys pass their `size'.
 */
size_t
tsmp_keys_add_prefix(u_int32_t *out, u_int32_t *keys, size_t size, unsigned int domain,
    unsigned int count, bool with_results)
{
	u_int32_t *out_key;
	u_int32_t *key;
	unsigned int i;

	if (domain >= TSMP_DOMAINS)
		return 0;
	if (count == 0)
		return 0;
	out_key = out;
	key = keys;
	for (i = 0; i != count; i++) {
		size_t key_size = key[KEY_SIZE];
		size_t name_size = key[KEY_NAME_SIZE];

		if (domain != TSMP_DOMAIN_NONE) {
			size_t length = strlen(tsmp_prefixes[domain]);
			size_t written;

			if (name_size + length >= TSMP_NAME_ROOM)
				return 0;
			memcpy(prefixed_name, tsmp_prefixes[domain], length);
			memcpy(&prefixed_name[length], &key[KEY_NAME], name_size);
			written = tsmp_key_put_renamed(out_key, prefixed_name, key);
			key = tsmp_word_at(key, key_size);
			out_key = tsmp_word_at(out_key, written);
			if (with_results) {
				out_key[0] = key[0];
				out_key[1] = key[1];
				key += 2;
				out_key += 2;
			}
			if (key > tsmp_word_at(keys, size))
				return 0;
		} else {
			memcpy(out_key, key, key[KEY_SIZE]);
			key = tsmp_word_at(key, key_size);
			out_key = tsmp_word_at(out_key, key_size);
		}
	}
	return (char *)out_key - (char *)out;
}

/*
 * The same into a new buffer, which the caller frees: NULL when it cannot be done.
 */
u_int32_t *
tsmp_keys_with_prefix(unsigned int count, u_int32_t *keys, size_t size,
    unsigned int domain, size_t *out_size, bool with_results)
{
	u_int32_t *out;
	size_t written;

	out = (u_int32_t *)protocol_malloc(count * 18 + size);
	if (out == NULL)
		return NULL;
	written = tsmp_keys_add_prefix(out, keys, size, domain, count, with_results);
	if (written != 0) {
		if (out_size != NULL)
			*out_size = written;
	} else {
		free(out);
		return NULL;
	}
	return out;
}

/*
 * Writes `count' keys without the prefixes of their names, each one's domain in the top
 * byte of its size: the bytes written. A key without a known prefix is left out; with
 * `rejected' it is copied there, TSMP_RESULT_NOT_FOUND after it, while the room there
 * (`*rejected_size', then the bytes used) lasts.
 */
size_t
tsmp_keys_strip_prefix(u_int32_t *out, u_int32_t *keys, unsigned int count,
    unsigned int *rejected_count, void *rejected, size_t *rejected_size)
{
	size_t room = rejected_size != NULL ? *rejected_size : 0;
	unsigned int rejects;
	size_t used;
	size_t written;

	if (count != 0) {
		u_int32_t *out_key = out;
		u_int32_t *key = keys;
		char *reject = (char *)rejected;
		unsigned int i;

		rejects = 0;
		used = 0;
		for (i = 0; i != count; i++) {
			size_t key_size = key[KEY_SIZE];
			size_t length;
			unsigned int domain;

			domain = tsmp_domain_of(&key[KEY_NAME], key[KEY_NAME_SIZE], &length);
			if (domain != TSMP_DOMAIN_NONE) {
				size_t renamed = tsmp_key_put_renamed(out_key,
				    (char *)&key[KEY_NAME] + length, key);

				key = tsmp_word_at(key, key_size);
				out_key[KEY_SIZE] |= domain << 24;
				out_key = tsmp_word_at(out_key, renamed);
			} else {
				if (rejected != NULL && room > key_size + 8 + used) {
					u_int32_t *result;

					memcpy(reject, key, key_size);
					result = (u_int32_t *)(reject + key_size);
					result[0] = TSMP_RESULT_NOT_FOUND;
					rejects++;
					used += key_size + 8;
					reject += key_size + 8;
					result[1] = 0;
				}
				key = tsmp_word_at(key, key_size);
			}
		}
		written = (char *)out_key - (char *)out;
	} else {
		rejects = 0;
		used = 0;
		written = 0;
	}
	if (rejected_size != NULL)
		*rejected_size = used;
	if (rejected_count != NULL)
		*rejected_count = rejects;
	return written;
}

/*
 * Takes `count' keys apart into a list, which tsmp_keys_free frees. Keys of the domain
 * none are the host's, their names with prefixes: they are written again without them
 * into `*translated' first (tsmp_keys_strip_prefix), and each one's domain is the one of
 * its prefix. NULL when the keys pass their `size' or without memory.
 */
struct tsmp_key *
tsmp_keys_parse(unsigned int count, u_int32_t *keys, size_t size, unsigned int domain,
    u_int32_t **translated, bool with_results, unsigned int *rejected_count,
    void *rejected, size_t *rejected_size)
{
	struct tsmp_key *list;
	struct tsmp_key *entry;
	u_int32_t *key;
	u_int32_t *end;
	unsigned int key_domain;
	unsigned int i;

	list = (struct tsmp_key *)protocol_malloc(count * sizeof(*list));
	if (list == NULL)
		return NULL;
	if (domain != TSMP_DOMAIN_NONE) {
		key = keys;
		*translated = NULL;
	} else {
		*translated = (u_int32_t *)protocol_malloc(size);
		if (*translated == NULL)
			return NULL;
		size = tsmp_keys_strip_prefix(*translated, keys, count, rejected_count,
		    rejected, rejected_size);
		key = *translated;
	}
	entry = list;
	end = tsmp_word_at(key, size);
	key_domain = domain;
	for (i = 0; i != count; i++) {
		size_t key_size = key[KEY_SIZE];

		if (*translated != NULL && key_size >> 24 != 0) {
			key_domain = key_size >> 24;
			key_size &= 0xffffff;
			key[KEY_SIZE] = key_size;
		}
		if (tsmp_word_at(key, key_size) > end) {
			free(list);
			if (*translated != NULL) {
				free(*translated);
				*translated = NULL;
			}
			return NULL;
		}
		entry->name_size = key[KEY_NAME_SIZE];
		entry->name = &key[KEY_NAME_SIZE];
		entry->size = key[KEY_SIZE];
		entry->result = 0;
		entry->domain = key_domain;
		entry->key = key;
		if (with_results) {
			entry->result = *tsmp_word_at(key, entry->size & ~3);
			entry->result_upper = *tsmp_word_at(key, (entry->size + 4) & ~3);
			key = tsmp_word_at(key, ((key_size + 3) & ~3) + 8);
		} else {
			key = tsmp_word_at(key, (key_size + 3) & ~3);
		}
		entry++;
	}
	return list;
}

u_int32_t
tsmp_result_keys_count(struct tsmp_result_keys_body *body)
{
	return body->count;
}

u_int32_t
tsmp_names_count(struct tsmp_counted_body *body)
{
	return body->count;
}

u_int32_t
tsmp_target_word(u_int32_t *body)
{
	return body[0];
}

u_int32_t
tsmp_notify_status(u_int32_t *body)
{
	return body[0];
}

u_int32_t
tsmp_notify_received(u_int32_t *body)
{
	return body[0];
}

struct tsmp_result_keys *
tsmp_cp_info_fill(struct tsmp_result_keys *info, u_int32_t id_first, u_int32_t id_second,
    struct tsmp_result_keys_body *body, size_t size)
{
	info->id[0] = id_first;
	info->id[1] = id_second;
	info->result = body->result;
	info->size = size - sizeof(*body);
	info->count = body->count;
	info->keys = body->keys;
	return info;
}

struct tsmp_sized *
tsmp_cp_set_info_fill(struct tsmp_sized *sized, u_int32_t id_first, u_int32_t id_second,
    struct tsmp_sized_body *body)
{
	sized->id[0] = id_first;
	sized->id[1] = id_second;
	sized->bytes = body->bytes;
	sized->size = body->size;
	return sized;
}

struct tsmp_names *
tsmp_cp_get_sw_info_fill(struct tsmp_names *names, u_int32_t id_first,
    u_int32_t id_second, struct tsmp_counted_body *body, size_t size)
{
	names->id[0] = id_first;
	names->id[1] = id_second;
	names->size = size - sizeof(*body);
	names->count = body->count;
	names->names = body->entries;
	return names;
}

struct tsmp_result_keys *
tsmp_cp_sw_info_fill(struct tsmp_result_keys *info, u_int32_t id_first,
    u_int32_t id_second, struct tsmp_result_keys_body *body, size_t size)
{
	info->id[0] = id_first;
	info->id[1] = id_second;
	info->result = body->result;
	info->size = size - sizeof(*body);
	info->count = body->count;
	info->keys = body->keys;
	return info;
}

struct tsmp_words *
tsmp_cp_expiry_fill(struct tsmp_words *words, u_int32_t id_first, u_int32_t id_second,
    u_int32_t *body)
{
	words->id[0] = id_first;
	words->id[1] = id_second;
	words->first = body[0];
	words->second = body[1];
	return words;
}

struct tsmp_cp_blocks *
tsmp_cp_blocks_fill(struct tsmp_cp_blocks *blocks, u_int32_t id_first,
    u_int32_t id_second, struct tsmp_cp_blocks_body *body)
{
	blocks->id[0] = id_first;
	blocks->id[1] = id_second;
	blocks->result = body->result;
	blocks->first = body->first;
	blocks->second = body->second;
	return blocks;
}

struct tsmp_words *
tsmp_target_state_fill(struct tsmp_words *words, u_int32_t id_first,
    u_int32_t id_second, u_int32_t *body)
{
	words->id[0] = id_first;
	words->id[1] = id_second;
	words->first = body[0];
	words->second = body[1];
	return words;
}

struct tsmp_sized *
tsmp_activate_fill(struct tsmp_sized *sized, u_int32_t id_first, u_int32_t id_second,
    struct tsmp_sized_body *body)
{
	sized->id[0] = id_first;
	sized->id[1] = id_second;
	sized->bytes = body->bytes;
	sized->size = body->size;
	return sized;
}

struct tsmp_words *
tsmp_activated_fill(struct tsmp_words *words, u_int32_t id_first, u_int32_t id_second,
    u_int32_t *body)
{
	words->id[0] = id_first;
	words->id[1] = id_second;
	words->first = body[0];
	words->second = body[1];
	return words;
}

/*
 * Whether the names a body lists are within its `size'; a count of 0xffff is all of
 * them, and nothing to walk.
 */
int
tsmp_setting_names_check(struct tsmp_counted_body *body, size_t size)
{
	u_int32_t *end;
	u_int32_t *name;
	unsigned int count;
	unsigned int i;

	if (size >= sizeof(*body)) {
		count = body->count;
		if (count == 0xffff || count == 0)
			return 1;
		end = tsmp_word_at((u_int32_t *)body, size);
		name = body->entries;
		if (name <= end) {
			i = 0;
			while (++i != count) {
				name = tsmp_word_at(name,
				    ((name[0] + 3) & ~3) + sizeof(name[0]));
				if (end < name)
					return 0;
			}
			return 1;
		}
	}
	return 0;
}

struct tsmp_sized *
tsmp_ui_file_fill(struct tsmp_sized *sized, u_int32_t id_first, u_int32_t id_second,
    struct tsmp_sized_body *body)
{
	sized->id[0] = id_first;
	sized->id[1] = id_second;
	sized->bytes = body->bytes;
	sized->size = body->size;
	return sized;
}

struct tsmp_setting_names *
tsmp_setting_names_fill(struct tsmp_setting_names *names, u_int32_t id_first,
    u_int32_t id_second, struct tsmp_counted_body *body, size_t size)
{
	names->id[0] = id_first;
	names->id[1] = id_second;
	names->names = body->entries;
	names->count = body->count;
	names->size = size - sizeof(*body);
	return names;
}

struct tsmp_word_list *
tsmp_word_list_fill(struct tsmp_word_list *list, u_int32_t id_first, u_int32_t id_second,
    struct tsmp_result_keys_body *body)
{
	list->id = id_second;
	list->word = body->result;
	list->words = body->keys;
	list->count = body->count;
	return list;
}

bool
tsmp_activate_check(struct tsmp_sized_body *body, size_t size)
{
	bool whole = false;

	if (size >= sizeof(*body))
		whole = size >= body->size + sizeof(*body);
	return whole;
}

bool
tsmp_cp_set_info_check(struct tsmp_sized_body *body, size_t size)
{
	bool whole = false;

	if (size >= sizeof(*body))
		whole = size >= body->size + sizeof(*body);
	return whole;
}

struct tsmp_names *
tsmp_cp_get_info_fill(struct tsmp_names *names, u_int32_t id_first, u_int32_t id_second,
    struct tsmp_counted_body *body, size_t size)
{
	names->id[0] = id_first;
	names->id[1] = id_second;
	names->size = size - sizeof(*body);
	names->count = body->count;
	names->names = body->entries;
	return names;
}

/*
 * Whether the keys a body lists are within its `size'.
 */
int
tsmp_cp_info_check(struct tsmp_result_keys_body *body, size_t size)
{
	u_int32_t *end;
	u_int32_t *key;
	unsigned int count;
	unsigned int i;

	if (size >= sizeof(*body)) {
		count = body->count;
		if (count == 0)
			return 1;
		end = tsmp_word_at((u_int32_t *)body, size);
		key = body->keys;
		if (key <= end) {
			i = 0;
			while (++i != count) {
				key = tsmp_word_at(key, key[KEY_SIZE]);
				if (end < key)
					return 0;
			}
			return 1;
		}
	}
	return 0;
}

int
tsmp_cp_get_sw_info_check(struct tsmp_counted_body *body, size_t size)
{
	u_int32_t *end;
	u_int32_t *name;
	unsigned int count;
	unsigned int i;

	if (size >= sizeof(*body)) {
		count = body->count;
		if (count == 0)
			return 1;
		end = tsmp_word_at((u_int32_t *)body, size);
		name = body->entries;
		if (name <= end) {
			i = 0;
			while (++i != count) {
				name = tsmp_word_at(name,
				    ((name[0] + 3) & ~3) + sizeof(name[0]));
				if (end < name)
					return 0;
			}
			return 1;
		}
	}
	return 0;
}

int
tsmp_cp_sw_info_check(struct tsmp_result_keys_body *body, size_t size)
{
	u_int32_t *end;
	u_int32_t *key;
	unsigned int count;
	unsigned int i;

	if (size >= sizeof(*body)) {
		count = body->count;
		if (count == 0)
			return 1;
		end = tsmp_word_at((u_int32_t *)body, size);
		key = body->keys;
		if (key <= end) {
			i = 0;
			while (++i != count) {
				key = tsmp_word_at(key, key[KEY_SIZE]);
				if (end < key)
					return 0;
			}
			return 1;
		}
	}
	return 0;
}

bool
tsmp_ui_file_check(struct tsmp_sized_body *body, size_t size)
{
	bool whole = false;

	if (size >= sizeof(*body))
		whole = size >= body->size + sizeof(*body);
	return whole;
}

/*
 * The receive functions: a message's body checked, the handler's record filled from it
 * and the waiter's from the waiter's copy, and both delivered.
 */
int
tsmp_notify_word_receive(int handle, void *waiter, protocol_handler_t handler,
    struct tsmp_word *waited, u_int32_t *copied, u_int32_t id_first,
    u_int32_t id_second, u_int32_t *body, size_t size)
{
	struct tsmp_word word;
	int result = PROTOCOL_SHORT;

	if (size >= sizeof(body[0])) {
		word.id[0] = id_first;
		word.id[1] = id_second;
		word.word = body[0];
		if (waiter == NULL)
			waited = NULL;
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->word = copied[0];
		}
		result = protocol_deliver(handle, waiter, handler, &word, waited);
	}
	return result;
}

struct tsmp_keys *
tsmp_setting_set_fill(struct tsmp_keys *keys, u_int32_t id_first, u_int32_t id_second,
    struct tsmp_counted_body *body, size_t size)
{
	keys->id[0] = id_first;
	keys->id[1] = id_second;
	keys->count = body->count != 0 ? body->count : 1;
	keys->size = tsmp_keys_size(body->entries, tsmp_keys_count(body),
	    size - sizeof(*body), 0);
	keys->keys = body->entries;
	return keys;
}

/*
 * Whether the keys a body lists are within its `size'; a count of 0 is one key.
 */
int
tsmp_setting_set_check(struct tsmp_counted_body *body, size_t size)
{
	return tsmp_keys_within(body, size);
}

struct tsmp_file *
tsmp_setting_file_fill(struct tsmp_file *file, u_int32_t id_first, u_int32_t id_second,
    u_int32_t *body, size_t size)
{
	file->id[0] = id_first;
	file->id[1] = id_second;
	file->result = body[0];
	file->more = tsmp_count_of(body);
	file->bytes = &body[2];
	file->body_size = size;
	file->second = body[1];
	file->body = body;
	return file;
}

int
tsmp_notify_bytes_receive(int handle, void *waiter, protocol_handler_t handler,
    struct tsmp_notify_bytes *waited, void *copied, u_int32_t id_first,
    u_int32_t id_second, void *body, size_t size)
{
	struct tsmp_notify_bytes bytes;
	int result = PROTOCOL_SHORT;

	if (size >= 0x18) {
		bytes.id[0] = id_first;
		bytes.id[1] = id_second;
		bytes.more = tsmp_count_of(body);
		bytes.bytes = body;
		bytes.size = size;
		bytes.body = body;
		if (waiter == NULL)
			waited = NULL;
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->more = tsmp_count_of(copied);
			waited->body = copied;
			waited->bytes = copied;
			waited->size = size;
		}
		result = protocol_deliver(handle, waiter, handler, &bytes, waited);
	}
	return result;
}

struct tsmp_setting_keys *
tsmp_setting_keys_fill(struct tsmp_setting_keys *keys, u_int32_t id_first,
    u_int32_t id_second, struct tsmp_result_keys_body *body, size_t size)
{
	keys->id[0] = id_first;
	keys->id[1] = id_second;
	keys->more = tsmp_count_of(body);
	keys->result = body->result;
	keys->body_size = size;
	keys->count = body->count;
	keys->size = size - sizeof(*body);
	keys->keys = body->keys;
	keys->body = body;
	return keys;
}

int
tsmp_notify_time_receive(int handle, void *waiter, protocol_handler_t handler,
    struct tsmp_words *waited, u_int32_t *copied, u_int32_t id_first,
    u_int32_t id_second, u_int32_t *body, size_t size)
{
	struct tsmp_words words;
	int result = PROTOCOL_SHORT;

	if (size >= 2 * sizeof(body[0])) {
		words.id[0] = id_first;
		words.id[1] = id_second;
		words.first = body[0];
		words.second = body[1];
		if (waiter == NULL)
			waited = NULL;
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->first = copied[0];
			waited->second = copied[1];
		}
		result = protocol_deliver(handle, waiter, handler, &words, waited);
	}
	return result;
}

int
tsmp_event_logs_receive(int handle, void *waiter, protocol_handler_t handler,
    struct tsmp_event_logs *waited, struct tsmp_event_logs_body *copied,
    u_int32_t id_first, u_int32_t id_second, struct tsmp_event_logs_body *body,
    size_t size)
{
	struct tsmp_event_logs logs;

	if (size < sizeof(*body)
	    || size < body->count * TSMP_EVENT_LOG_ENTRY + sizeof(*body))
		return PROTOCOL_SHORT;
	logs.id[0] = id_first;
	logs.id[1] = id_second;
	logs.result = body->result;
	logs.count = body->count;
	logs.entries = body->entries;
	if (waiter == NULL)
		waited = NULL;
	if (waited != NULL) {
		waited->id[0] = id_first;
		waited->id[1] = id_second;
		waited->entries = copied->entries;
		waited->result = copied->result;
		waited->count = copied->count;
	}
	return protocol_deliver(handle, waiter, handler, &logs, waited);
}

/*
 * Keys, each with two result words after it; a count of 0 is one key.
 */
int
tsmp_notify_keys_receive(int handle, void *waiter, protocol_handler_t handler,
    struct tsmp_keys *waited, struct tsmp_counted_body *copied, u_int32_t id_first,
    u_int32_t id_second, struct tsmp_counted_body *body, size_t size)
{
	struct tsmp_keys keys;

	if (tsmp_keys_within(body, size) == 0)
		return PROTOCOL_SHORT;
	keys.id[0] = id_first;
	keys.id[1] = id_second;
	keys.count = body->count != 0 ? body->count : 1;
	keys.size = tsmp_keys_size(body->entries, tsmp_keys_count(body),
	    size - sizeof(*body), 2 * sizeof(body->entries[0]));
	keys.keys = body->entries;
	if (waiter == NULL)
		waited = NULL;
	if (waited != NULL) {
		waited->id[0] = id_first;
		waited->id[1] = id_second;
		waited->count = copied->count != 0 ? copied->count : 1;
		waited->keys = copied->entries;
		waited->size = tsmp_keys_size(copied->entries, tsmp_keys_count(copied),
		    size - sizeof(*body), 2 * sizeof(body->entries[0]));
	}
	return protocol_deliver(handle, waiter, handler, &keys, waited);
}

int
tsmp_time_receive(int handle, void *waiter, protocol_handler_t handler,
    struct tsmp_time *waited, u_int32_t *copied, u_int32_t id_first,
    u_int32_t id_second, u_int32_t *body, size_t size)
{
	struct tsmp_time time;
	int result = PROTOCOL_SHORT;

	if (size >= sizeof(time.words)) {
		time.id[0] = id_first;
		time.id[1] = id_second;
		time.words[0] = body[0];
		time.words[1] = body[1];
		time.words[2] = body[2];
		if (waiter == NULL)
			waited = NULL;
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->words[0] = copied[0];
			waited->words[1] = copied[1];
			waited->words[2] = copied[2];
		}
		result = protocol_deliver(handle, waiter, handler, &time, waited);
	}
	return result;
}

int
tsmp_event_log_receive(int handle, void *waiter, protocol_handler_t handler,
    struct tsmp_file *waited, u_int32_t *copied, u_int32_t id_first,
    u_int32_t id_second, u_int32_t *body, size_t size)
{
	struct tsmp_file file;
	int result = PROTOCOL_SHORT;

	if (size >= 2 * sizeof(body[0])) {
		file.id[0] = id_first;
		file.id[1] = id_second;
		file.result = body[0];
		file.more = tsmp_count_of(body);
		file.second = body[1];
		file.bytes = &body[2];
		file.body_size = size;
		file.body = body;
		if (waiter == NULL)
			waited = NULL;
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->bytes = &copied[2];
			waited->result = copied[0];
			waited->body = copied;
			waited->more = tsmp_count_of(copied);
			waited->second = copied[1];
			waited->body_size = size;
		}
		result = protocol_deliver(handle, waiter, handler, &file, waited);
	}
	return result;
}

int
tsmp_notify_list_receive(int handle, void *waiter, protocol_handler_t handler,
    struct tsmp_notify_list *waited, u_int32_t *copied, u_int32_t id_first,
    u_int32_t id_second, u_int32_t *body, size_t size)
{
	struct tsmp_notify_list list;
	int result = PROTOCOL_SHORT;

	if (size >= sizeof(body[0])) {
		list.id[0] = id_first;
		list.id[1] = id_second;
		list.word = body[0];
		list.more = tsmp_count_of(body);
		list.count = body[0] & 0xffff;
		list.entries = &body[1];
		list.size = size - sizeof(body[0]);
		list.body_size = size;
		list.body = body;
		if (waiter == NULL)
			waited = NULL;
		if (waited != NULL) {
			waited->id[0] = id_first;
			waited->id[1] = id_second;
			waited->word = copied[0];
			waited->body = copied;
			waited->more = tsmp_count_of(copied);
			waited->size = size - sizeof(body[0]);
			waited->count = copied[0] & 0xffff;
			waited->entries = &copied[1];
			waited->body_size = size;
		}
		result = protocol_deliver(handle, waiter, handler, &list, waited);
	}
	return result;
}

/*
 * A chunk of a file the target sends: the setting UI file, an event log.
 */
int
tsmp_notify_chunk_receive(int handle, void *waiter, protocol_handler_t handler,
    struct tsmp_chunk *waited, struct tsmp_chunk_body *copied, u_int32_t id_first,
    u_int32_t id_second, struct tsmp_chunk_body *body, size_t size)
{
	struct tsmp_chunk chunk;

	if (size < sizeof(*body) || size < body->size + sizeof(*body))
		return PROTOCOL_SHORT;
	chunk.id[0] = id_first;
	chunk.id[1] = id_second;
	chunk.result = body->result;
	chunk.offset = body->offset;
	chunk.size = body->size;
	chunk.total = body->total;
	chunk.bytes = body->bytes;
	if (waiter == NULL)
		waited = NULL;
	if (waited != NULL) {
		waited->id[0] = id_first;
		waited->id[1] = id_second;
		waited->bytes = copied->bytes;
		waited->result = copied->result;
		waited->offset = copied->offset;
		waited->size = copied->size;
		waited->total = copied->total;
	}
	return protocol_deliver(handle, waiter, handler, &chunk, waited);
}
