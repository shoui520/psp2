/*
 * The settings cache: one per target, found by its id.
 */

#include <stdlib.h>
#include <string.h>

#include "settings_cache.h"

static pthread_mutex_t caches_mutex;
static settings_filter_t filter;
static settings_cache *caches;
/* the information's blocks, written after its keys */
static char blocks[2 * sizeof(struct settings_file_block)];

/* an object made where it is told */
inline void *
operator new(__typeof__(sizeof(int)) size, void *place) throw()
{
	return place;
}

/* the last byte's word, cleared before a copy that does not fill it */
static inline void
clear_padding(char *bytes, size_t size)
{
	*(size_t *)(bytes + ((size - 1) & ~3)) = 0;
}

/*
 * The room the first keys of a table take, each rounded to whole words: counted until
 * as many as asked are passed, or another of the last one's size would not fit. Nothing
 * calls it.
 */
size_t
settings_table_keys_size(const struct settings_entry *table, int *count, size_t room)
{
	size_t total = 0;
	int keys = 0;
	int index;

	for (index = 0; index < SETTINGS_ENTRIES; index++) {
		if (table[index].used) {
			size_t size = (table[index].size + 3) & ~3;

			keys++;
			total += size;
			if (keys >= *count || size + total > room)
				break;
		}
	}
	*count = keys;
	return total;
}

/* the room a table takes in a file: its entries' words and keys. Nothing calls it. */
size_t
settings_table_file_size(const struct settings_entry *table)
{
	size_t total = 0;
	int index;

	for (index = 0; index < SETTINGS_ENTRIES; index++) {
		if (table[index].used)
			total += table[index].size + sizeof(struct settings_entry);
	}
	return total;
}

settings_cache *
settings_cache_find(int id)
{
	settings_cache *cache = caches;

	while (cache != NULL) {
		if (cache->id == id)
			return cache;
		cache = cache->next;
	}
	return NULL;
}

u_int32_t *
settings_get_word(u_int32_t *word, u_int32_t *from, u_int32_t *end)
{
	u_int32_t *next = from + 1;

	if (next > end)
		return NULL;
	*word = *from;
	return next;
}

u_int32_t *
settings_put_word(u_int32_t word, u_int32_t *to)
{
	*to = word;
	return to + 1;
}

int
settings_cache_empty(void)
{
	return 0;
}

int
settings_cache::clear_event_logs(void)
{
	memset(event_logs, 0, sizeof(event_logs));
	return 0;
}

/*
 * The event logs there are, copied out: SETTINGS_UNREADY while the registry is not there.
 */
int
settings_cache::list_event_logs(unsigned int *count, struct settings_event_log *logs,
    size_t size)
{
	struct settings_event_log *end = (struct settings_event_log *)((char *)logs + size);
	struct settings_event_log *log = logs;
	struct settings_event_log *kept = event_logs;
	unsigned int found = 0;
	unsigned int i;

	*count = 0;
	if (unready != 0 || loading != 0)
		return SETTINGS_UNREADY;
	for (i = 0; i != SETTINGS_EVENT_LOGS; i++) {
		if (event_logs[i].words[0] != 0) {
			found++;
			if (log + 1 > end)
				return SETTINGS_NO_ROOM;
			memcpy(log, kept, sizeof(*log));
			log++;
		}
		kept++;
	}
	*count = found;
	return SETTINGS_OK;
}

/* a block written with its size before it, when it is no longer than a file's */
void
settings_block_write(struct settings_block *block, size_t *out)
{
	if (block->size <= sizeof(struct settings_file_block)) {
		out[0] = block->size;
		memcpy(out + 1, block->bytes, (block->size + 3) & ~3);
	}
}

int
settings_block_set(struct settings_block *block, const void *bytes, size_t size)
{
	int result = SETTINGS_NO_ROOM;

	if (size <= SETTINGS_BLOCK_MAX) {
		clear_padding(block->bytes, size);
		memcpy(block->bytes, bytes, size);
		result = SETTINGS_OK;
		block->size = size;
	}
	return result;
}

/* a table's entries written one after the other: where the last one ends */
char *
settings_table_save(struct settings_entry *table, char *out)
{
	unsigned int i;

	for (i = 0; i != SETTINGS_ENTRIES; i++) {
		struct settings_entry *entry = &table[i];

		if (entry->used != 0) {
			struct settings_entry *saved = (struct settings_entry *)out;

			memcpy(saved, entry, sizeof(*saved));
			saved->key = (u_int32_t *)-1;
			out += sizeof(*saved);
			memcpy(out, entry->key, entry->size);
			out += entry->size;
		}
	}
	return out;
}

int
settings_cache::free_ui_file(void)
{
	if (ui_file != NULL) {
		free(ui_file);
		ui_file = NULL;
	}
	ui_file_size = 0;
	return 0;
}

int
settings_table_clear(struct settings_entry *table)
{
	unsigned int i;

	for (i = 0; i != SETTINGS_ENTRIES; i++) {
		if (table[i].used != 0) {
			if (table[i].key != NULL) {
				free(table[i].key);
				table[i].key = NULL;
			}
			table[i].used = 0;
		}
	}
	return 0;
}

/*
 * A table's keys copied one after the other, each padded to a word, and freed when
 * told to.
 */
int
settings_table_copy(struct settings_entry *table, char *out, size_t size, bool free_them)
{
	char *end = out + size;
	unsigned int i;

	for (i = 0; i != SETTINGS_ENTRIES; i++) {
		struct settings_entry *entry = &table[i];

		if (entry->used == 0)
			continue;
		if (out + ((entry->size + 3) & ~3) > end)
			return SETTINGS_NO_ROOM;
		clear_padding(out, entry->size);
		memcpy(out, entry->key, entry->size);
		out += (entry->size + 3) & ~3;
		if (free_them) {
			if (entry->key != NULL) {
				free(entry->key);
				entry->key = NULL;
			}
			entry->used = 0;
		}
	}
	return SETTINGS_OK;
}

settings_cache::~settings_cache()
{
	unsigned int i;

	/* the overrides and the waiting settings keep their keys */
	for (i = 0; i != SETTINGS_ENTRIES; i++) {
		if (registry[i].key != NULL) {
			free(registry[i].key);
			registry[i].key = NULL;
		}
	}
	for (i = 0; i != SETTINGS_ENTRIES; i++) {
		if (info[i].key != NULL) {
			free(info[i].key);
			info[i].key = NULL;
		}
	}
	for (i = 0; i != SETTINGS_ENTRIES; i++) {
		if (sw_info[i].key != NULL) {
			free(sw_info[i].key);
			sw_info[i].key = NULL;
		}
	}
	if (ui_file != NULL) {
		free(ui_file);
		ui_file = NULL;
	}
	pthread_mutex_destroy(&mutex);
}

int
settings_cache_term(void)
{
	return pthread_mutex_destroy(&caches_mutex);
}

int
settings_cache_init(settings_filter_t key_filter)
{
	pthread_mutex_init(&caches_mutex, NULL);
	filter = key_filter;
	return 0;
}

/*
 * An event log added to the list, unless it is there: SETTINGS_NO_ROOM when the list is
 * full.
 */
int
settings_cache::add_event_log(struct settings_event_log *log)
{
	int free_index = -1;
	int i = 0;
	int result;

	do {
		if (free_index == -1 && event_logs[i].words[0] == 0)
			free_index = i;
		/* with no free one seen yet, the bytes before the list */
		result = memcmp(&event_logs[free_index], log, sizeof(*log));
		i++;
		if (result == 0)
			return result;
	} while (i != SETTINGS_EVENT_LOGS);
	if (free_index == -1)
		return SETTINGS_NO_ROOM;
	memcpy(&event_logs[free_index], log, sizeof(*log));
	return SETTINGS_OK;
}

/*
 * The entry whose key has the name (its size, then its bytes), or the first free one
 * without a name: its index, -1 when there is none.
 */
int
settings_table_find(struct settings_entry *table, u_int32_t *name)
{
	int free_index;
	int i;

	if (name != NULL) {
		size_t length = name[0];
		u_int32_t *bytes = name + 1;

		for (i = 0; i != SETTINGS_ENTRIES; i++) {
			if (table[i].used != 0 && length == table[i].key[KEY_NAME_SIZE]
			    && memcmp(&table[i].key[KEY_NAME], bytes, length) == 0)
				return i;
		}
		return -1;
	}
	for (free_index = 0; free_index != SETTINGS_ENTRIES; free_index++) {
		if (table[free_index].used == 0)
			return free_index;
	}
	return -1;
}

/*
 * The target asks for its settings, or has them: the cache is ready when both the
 * files' load and this are over.
 */
int
settings_cache_set_syncing(int id, int syncing)
{
	settings_cache *cache = settings_cache_find(id);

	if (cache == NULL)
		return SETTINGS_NO_CACHE;
	if (cache->ready_after_sync == 1 && syncing == 0) {
		cache->ready_after_sync = 0;
		cache->unready = cache->loading;
	}
	cache->syncing = syncing != 0;
	return SETTINGS_OK;
}

int
settings_cache_set_loading(int id, int loading)
{
	settings_cache *cache = settings_cache_find(id);

	if (cache == NULL)
		return SETTINGS_NO_CACHE;
	if (cache->loading == 1) {
		if (loading == 0) {
			if (cache->syncing != 0)
				cache->ready_after_sync = 1;
			else
				cache->unready = 0;
		}
	}
	cache->loading = loading;
	return SETTINGS_OK;
}

bool
settings_cache_is_dirty(int id)
{
	settings_cache *cache = settings_cache_find(id);

	if (cache == NULL)
		return true;
	return cache->dirty != 0;
}

bool
settings_cache_is_unready(int id)
{
	settings_cache *cache = settings_cache_find(id);

	if (cache == NULL)
		return true;
	return cache->unready != 0;
}

unsigned int
settings_cache_waiting_count(int id)
{
	settings_cache *cache;
	unsigned int count;

	pthread_mutex_lock(&caches_mutex);
	cache = settings_cache_find(id);
	if (cache == NULL) {
		pthread_mutex_unlock(&caches_mutex);
		return SETTINGS_NO_CACHE;
	}
	count = cache->waiting_count;
	pthread_mutex_unlock(&caches_mutex);
	return count;
}

int
settings_cache_destroy(int id)
{
	settings_cache *cache;
	char *info_first;
	char *info_second;
	char *sw_info;

	pthread_mutex_lock(&caches_mutex);
	cache = settings_cache_find(id);
	if (cache == NULL) {
		pthread_mutex_unlock(&caches_mutex);
		return SETTINGS_NO_CACHE;
	}
	info_first = cache->info_first_block.bytes;
	info_second = cache->info_second_block.bytes;
	if (cache->previous != NULL)
		cache->previous->next = cache->next;
	sw_info = cache->sw_info_block.bytes;
	cache->~settings_cache();
	free(info_second);
	free(info_first);
	free(sw_info);
	free(cache);
	if (cache == caches)
		caches = NULL;
	pthread_mutex_unlock(&caches_mutex);
	return SETTINGS_OK;
}

/* a copy of the UI file, the caller's to free: SETTINGS_NONE when there is none */
int
settings_cache::get_ui_file(void **bytes, size_t *size)
{
	int result;
	void *copy;

	pthread_mutex_lock(&mutex);
	if (bytes == NULL || size == NULL) {
		result = SETTINGS_NO_ROOM;
	} else if (ui_file == NULL) {
		result = SETTINGS_NONE;
	} else if (ui_file_size != 0 && (copy = malloc(ui_file_size)) != NULL) {
		result = SETTINGS_OK;
		memcpy(copy, ui_file, ui_file_size);
		*bytes = copy;
		*size = ui_file_size;
	} else {
		result = SETTINGS_NO_ROOM;
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

int
settings_cache::set_ui_file(const void *bytes, size_t size)
{
	int result = SETTINGS_NO_ROOM;

	pthread_mutex_lock(&mutex);
	if (ui_file != NULL) {
		free(ui_file);
		ui_file = NULL;
	}
	if (size != 0) {
		ui_file = malloc(size);
		result = SETTINGS_NO_ROOM;
		if (ui_file != NULL) {
			memcpy(ui_file, bytes, size);
			result = SETTINGS_OK;
			ui_file_size = size;
		}
	} else {
		ui_file = NULL;
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

int
settings_cache_set_ui_file(int id, const void *bytes, size_t size)
{
	settings_cache *cache = settings_cache_find(id);

	if (cache == NULL)
		return SETTINGS_NO_CACHE;
	return cache->set_ui_file(bytes, size);
}

/* a copy of the UI file once the cache is ready */
int
settings_cache::copy_ui_file(void **bytes, size_t *size)
{
	void *copy;

	if (unready != 0)
		return SETTINGS_UNREADY;
	if (loading != 0)
		return SETTINGS_UNREADY;
	if (ui_file == NULL)
		return SETTINGS_UNREADY;
	if (ui_file_size == 0)
		return SETTINGS_NO_ROOM;
	copy = malloc(ui_file_size);
	if (copy == NULL)
		return SETTINGS_NO_ROOM;
	memcpy(copy, ui_file, ui_file_size);
	*bytes = copy;
	*size = ui_file_size;
	return SETTINGS_OK;
}

/* an entry given a copy of a key: where the key ends, NULL when it is not kept */
char *
settings_entry_set(struct settings_entry *entry, size_t size, int kind, int used,
    char *key)
{
	if (size > SETTINGS_ENTRY_MAX)
		return NULL;
	if (entry->key != NULL)
		free(entry->key);
	if (size == 0) {
		entry->key = NULL;
		return NULL;
	}
	entry->key = (u_int32_t *)malloc(size);
	if (entry->key == NULL)
		return NULL;
	entry->size = size;
	entry->kind = kind;
	entry->used = used;
	memcpy(entry->key, key, size);
	return key + entry->size;
}

/*
 * A table's keys taken out into one buffer, the caller's to free: no more of them than
 * `count' and than fit in `size', which get what was taken.
 */
int
settings_cache::take(struct settings_entry *table, unsigned int *count, void **keys,
    size_t *size, bool free_them)
{
	size_t room = *size;
	size_t total = 0;
	int found = 0;
	unsigned int i;
	int result;

	for (i = 0; i != SETTINGS_ENTRIES; i++) {
		if (table[i].used != 0) {
			size_t padded = (table[i].size + 3) & ~3;

			found++;
			total += padded;
			if (found >= (int)*count || room < padded + total)
				break;
		}
	}
	*count = found;
	*keys = NULL;
	*size = 0;
	if (total == 0) {
		result = SETTINGS_OK;
		*count = waiting_count;
		return result;
	}
	*keys = malloc(total);
	if (*keys == NULL)
		return SETTINGS_NO_ROOM;
	result = settings_table_copy(table, (char *)*keys, total, free_them);
	if (result < 0) {
		free(*keys);
		*keys = NULL;
	} else {
		result = SETTINGS_OK;
		*size = total;
	}
	return result;
}

int
settings_cache::take_waiting(int kind, unsigned int *count, void **keys, size_t *size,
    bool free_them)
{
	int result = SETTINGS_BAD_KIND;

	pthread_mutex_lock(&mutex);
	dirty = 1;
	if (kind == SETTINGS_WAITING) {
		result = take(waiting_keys, count, keys, size, free_them);
		if (result == SETTINGS_OK) {
			waiting_count -= *count;
			if (waiting_count == 0)
				waiting = 0;
		}
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

settings_cache::settings_cache(int cache_id, char *info_second_bytes,
    char *info_first_bytes, char *sw_info_bytes)
{
	unsigned int i;

	info_second_block.size = 1;
	waiting = 0;
	info_second_block.bytes = info_second_bytes;
	info_second_bytes[0] = '\0';
	info_first_block.size = 1;
	info_first_block.bytes = info_first_bytes;
	info_first_bytes[0] = '\0';
	sw_info_block.size = 1;
	sw_info_bytes[0] = '\0';
	id = cache_id;
	unready = 1;
	waiting_count = 0;
	ready_after_sync = 0;
	dirty = 0;
	ui_file_size = 0;
	previous = NULL;
	next = NULL;
	sw_info_block.bytes = sw_info_bytes;
	loading = 0;
	ui_file = NULL;
	syncing = 0;
	pthread_mutex_init(&mutex, NULL);
	for (i = 0; i != SETTINGS_ENTRIES; i++) {
		registry[i].key = NULL;
		registry[i].size = 0;
		registry[i].used = 0;
		registry[i].kind = SETTINGS_REGISTRY;
		overrides[i].key = NULL;
		overrides[i].size = 0;
		overrides[i].used = 0;
		overrides[i].kind = SETTINGS_OVERRIDES;
		waiting_keys[i].key = NULL;
		waiting_keys[i].size = 0;
		waiting_keys[i].used = 0;
		waiting_keys[i].kind = SETTINGS_WAITING;
	}
	for (i = 0; i != SETTINGS_ENTRIES; i++) {
		info[i].key = NULL;
		info[i].size = 0;
		info[i].used = 0;
		info[i].kind = SETTINGS_INFO;
	}
	for (i = 0; i != SETTINGS_ENTRIES; i++) {
		sw_info[i].key = NULL;
		sw_info[i].size = 0;
		sw_info[i].used = 0;
		sw_info[i].kind = SETTINGS_SW_INFO;
	}
	memset(event_logs, 0, sizeof(event_logs));
}

int
settings_cache_clear_event_logs(int id)
{
	settings_cache *cache = settings_cache_find(id);

	if (cache == NULL)
		return SETTINGS_NO_CACHE;
	memset(cache->event_logs, 0, sizeof(cache->event_logs));
	return SETTINGS_OK;
}

int
settings_cache_list_event_logs(int id, unsigned int *count,
    struct settings_event_log *logs, size_t size)
{
	settings_cache *cache = settings_cache_find(id);

	if (cache == NULL)
		return SETTINGS_NO_CACHE;
	return cache->list_event_logs(count, logs, size);
}

int
settings_cache_add_event_log(int id, struct settings_event_log *log)
{
	settings_cache *cache = settings_cache_find(id);

	if (cache == NULL)
		return SETTINGS_NO_CACHE;
	return cache->add_event_log(log);
}

/* a block read from a file's: where the file's block ends, NULL past the file's end */
u_int32_t *
settings_block_read(struct settings_block *block, u_int32_t *from, u_int32_t *end)
{
	struct settings_file_block *saved = (struct settings_file_block *)from;
	u_int32_t *next = (u_int32_t *)(saved + 1);
	size_t size;

	if (next > end)
		return NULL;
	size = saved->size;
	if (size > SETTINGS_BLOCK_MAX)
		return next;
	clear_padding(block->bytes, size);
	memcpy(block->bytes, saved->bytes, size);
	block->size = size;
	return next;
}

int
settings_cache::set_block(int kind, const void *bytes, size_t size)
{
	int result;

	pthread_mutex_lock(&mutex);
	dirty = 1;
	switch (kind) {
	case SETTINGS_SW_INFO_BLOCK:
		result = settings_block_set(&sw_info_block, bytes, size);
		break;
	case SETTINGS_INFO_SECOND_BLOCK:
		result = settings_block_set(&info_second_block, bytes, size);
		break;
	case SETTINGS_INFO_FIRST_BLOCK:
		result = settings_block_set(&info_first_block, bytes, size);
		break;
	default:
		result = SETTINGS_BAD_KIND;
		break;
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

int
settings_cache_set_block(int id, int kind, const void *bytes, size_t size)
{
	settings_cache *cache;
	int result;

	pthread_mutex_lock(&caches_mutex);
	cache = settings_cache_find(id);
	if (cache != NULL)
		result = cache->set_block(kind, bytes, size);
	else
		result = SETTINGS_NO_CACHE;
	pthread_mutex_unlock(&caches_mutex);
	return result;
}

/* a block as a file holds it, the room it does not fill zero: where it ends */
char *
settings_block_save(struct settings_block *block, char *out)
{
	struct settings_file_block *saved = (struct settings_file_block *)out;

	memset(saved, 0, sizeof(*saved));
	if (block->size <= sizeof(*saved)) {
		saved->size = block->size;
		memcpy(saved->bytes, block->bytes, (block->size + 3) & ~3);
	}
	return (char *)(saved + 1);
}

int
settings_cache_take(int id, int kind, unsigned int *count, void **keys, size_t *size,
    bool free_them)
{
	settings_cache *cache;
	int result;

	pthread_mutex_lock(&caches_mutex);
	cache = settings_cache_find(id);
	if (cache == NULL) {
		result = SETTINGS_NO_CACHE;
	} else {
		result = cache->take_waiting(kind, count, keys, size, free_them);
	}
	pthread_mutex_unlock(&caches_mutex);
	return result;
}

int
settings_cache_get_ui_file(int id, void **bytes, size_t *size)
{
	settings_cache *cache = settings_cache_find(id);

	if (cache == NULL)
		return SETTINGS_NO_CACHE;
	return cache->get_ui_file(bytes, size);
}

/* a cache for an id, put after the others */
int
settings_cache_create(int id)
{
	settings_cache *cache;
	settings_cache *last;
	char *info_second;
	char *info_first;
	char *sw_info;
	int result;

	pthread_mutex_lock(&caches_mutex);
	cache = (settings_cache *)malloc(sizeof(*cache));
	info_second = (char *)malloc(SETTINGS_BLOCK_MAX);
	info_first = (char *)malloc(SETTINGS_BLOCK_MAX);
	sw_info = (char *)malloc(SETTINGS_BLOCK_MAX);
	if (info_second == NULL || cache == NULL || sw_info == NULL || info_first == NULL) {
		free(cache);
		free(info_second);
		free(info_first);
		free(sw_info);
		result = SETTINGS_NO_ROOM;
	} else {
		new (cache) settings_cache(id, info_second, info_first, sw_info);
		if (caches != NULL) {
			for (last = caches; last->next != NULL; last = last->next)
				;
			result = SETTINGS_OK;
			cache->previous = last;
			last->next = cache;
		} else {
			result = SETTINGS_OK;
			caches = cache;
		}
	}
	pthread_mutex_unlock(&caches_mutex);
	return result;
}

int
settings_cache::clear_table(struct settings_entry *table)
{
	unsigned int i;

	for (i = 0; i != SETTINGS_ENTRIES; i++) {
		if (table[i].used != 0) {
			if (table[i].key != NULL) {
				free(table[i].key);
				table[i].key = NULL;
			}
			table[i].used = 0;
		}
	}
	return 0;
}

/* a kind forgotten, and the cache as it was made: not ready, nothing waiting */
int
settings_cache::clear(int kind)
{
	int result;

	pthread_mutex_lock(&mutex);
	unready = 1;
	syncing = 0;
	waiting_count = 0;
	dirty = 0;
	loading = 0;
	waiting = 0;
	switch (kind) {
	case SETTINGS_INFO:
		clear_table(info);
		result = SETTINGS_OK;
		break;
	case SETTINGS_SW_INFO:
		clear_table(sw_info);
		result = SETTINGS_OK;
		break;
	case SETTINGS_REGISTRY:
		clear_table(registry);
		result = SETTINGS_OK;
		break;
	case SETTINGS_OVERRIDES:
		clear_table(overrides);
		result = SETTINGS_OK;
		break;
	case SETTINGS_UI_FILE:
		if (ui_file != NULL) {
			free(ui_file);
			ui_file = NULL;
		}
		result = SETTINGS_OK;
		ui_file_size = 0;
		break;
	default:
		result = SETTINGS_BAD_KIND;
		break;
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

int
settings_cache_clear(int id, int kind)
{
	settings_cache *cache;
	int result;

	pthread_mutex_lock(&caches_mutex);
	cache = settings_cache_find(id);
	if (cache != NULL)
		result = cache->clear(kind);
	else
		result = SETTINGS_NO_CACHE;
	pthread_mutex_unlock(&caches_mutex);
	return result;
}

/* what a table's used entries take in a file */
static inline size_t
settings_table_saved_size(struct settings_entry *table)
{
	size_t size = 0;
	unsigned int i;

	for (i = 0; i != SETTINGS_ENTRIES; i++) {
		if (table[i].used != 0)
			size += table[i].size + sizeof(table[i]);
	}
	return size;
}

/*
 * The cache as a file holds it, in a buffer that is the caller's to free: all of it, or
 * the information's keys alone; no longer dirty.
 */
int
settings_cache::save(void **bytes, size_t *size, int info_only)
{
	struct settings_file *file;
	size_t total;
	char *out;
	int result;

	pthread_mutex_lock(&mutex);
	if (info_only != 0) {
		total = sizeof(*file);
	} else {
		total = settings_table_saved_size(registry);
		total = settings_table_saved_size(overrides) + sizeof(*file) + total
		    + settings_table_saved_size(waiting_keys);
	}
	total = total + settings_table_saved_size(info) + settings_table_saved_size(sw_info);
	*size = total;
	if (total == 0) {
		result = SETTINGS_NO_ROOM;
		*bytes = NULL;
	} else {
		file = (struct settings_file *)malloc(total);
		*bytes = file;
		if (file == NULL) {
			result = SETTINGS_NO_ROOM;
		} else {
			file->version = SETTINGS_FILE_VERSION;
			file->waiting = waiting;
			file->waiting_count = waiting_count;
			settings_block_save(&info_second_block,
			    (char *)&file->info_second_block);
			settings_block_save(&info_first_block, (char *)&file->info_first_block);
			out = settings_block_save(&sw_info_block, (char *)&file->sw_info_block);
			if (info_only == 0) {
				out = settings_table_save(registry, out);
				out = settings_table_save(overrides, out);
				out = settings_table_save(waiting_keys, out);
			}
			out = settings_table_save(info, out);
			settings_table_save(sw_info, out);
			result = SETTINGS_OK;
			dirty = 0;
		}
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

int
settings_cache_save_info(int id, void **bytes, size_t *size)
{
	settings_cache *cache = settings_cache_find(id);

	if (cache == NULL)
		return SETTINGS_NO_CACHE;
	return cache->save(bytes, size, 1);
}

int
settings_cache_save(int id, void **bytes, size_t *size)
{
	settings_cache *cache = settings_cache_find(id);

	if (cache == NULL)
		return SETTINGS_NO_CACHE;
	return cache->save(bytes, size, 0);
}

/* an entry's size padded to a word, as its key is copied out */
static inline size_t
settings_entry_padded(struct settings_entry *entry)
{
	return (entry->size + 3) & ~3;
}

/* the name after one in a list of names */
static inline u_int32_t *
settings_next_name(u_int32_t *name)
{
	return (u_int32_t *)((char *)name + ((name[0] + 7) & ~3));
}

/*
 * A file's buffer taken in: SETTINGS_BAD_FILE for one that is cut short or of another
 * version, SETTINGS_NO_ROOM for an entry that cannot be kept; the cache is not ready
 * after either.
 */
int
settings_cache::load(char *bytes, size_t size)
{
	u_int32_t *end = (u_int32_t *)(bytes + size);
	u_int32_t *from = (u_int32_t *)bytes;
	unsigned int sw_info_count = 0;
	unsigned int info_count = 0;
	unsigned int overrides_count = 0;
	unsigned int registry_count = 0;
	unsigned int waiting_keys_count = 0;
	u_int32_t version;
	int result;

	pthread_mutex_lock(&mutex);
	result = SETTINGS_BAD_FILE;
	from = settings_get_word(&version, from, end);
	if (from != NULL && version == SETTINGS_FILE_VERSION
	    && (from = settings_get_word(&waiting, from, end)) != NULL
	    && (from = settings_get_word(&waiting_count, from, end)) != NULL) {
		/* what waited when the file was written is not kept */
		waiting_count = 0;
		waiting = 0;
		if ((from = settings_block_read(&info_second_block, from, end)) != NULL
		    && (from = settings_block_read(&info_first_block, from, end)) != NULL
		    && (from = settings_block_read(&sw_info_block, from, end)) != NULL) {
			result = SETTINGS_OK;
			while (from < end) {
				struct settings_entry *saved = (struct settings_entry *)from;
				char *key = (char *)(saved + 1);
				size_t key_size = saved->size;
				int used = saved->used;

				if ((char *)end < key + key_size) {
					result = SETTINGS_BAD_FILE;
					break;
				}
				switch (saved->kind) {
				case SETTINGS_INFO:
					key = settings_entry_set(&info[info_count++], key_size,
					    SETTINGS_INFO, used, key);
					break;
				case SETTINGS_SW_INFO:
					key = settings_entry_set(&sw_info[sw_info_count++],
					    key_size, SETTINGS_SW_INFO, used, key);
					break;
				case SETTINGS_REGISTRY:
					key = settings_entry_set(&registry[registry_count++],
					    key_size, SETTINGS_REGISTRY, used, key);
					break;
				case SETTINGS_OVERRIDES:
					key = settings_entry_set(&overrides[overrides_count++],
					    key_size, SETTINGS_OVERRIDES, used, key);
					break;
				case SETTINGS_WAITING:
					key = settings_entry_set(
					    &waiting_keys[waiting_keys_count++], key_size,
					    SETTINGS_WAITING, used, key);
					break;
				default:
					key = NULL;
					break;
				}
				if (key == NULL) {
					result = SETTINGS_NO_ROOM;
					break;
				}
				from = (u_int32_t *)key;
			}
		}
	}
	if (result == SETTINGS_OK)
		dirty = 0;
	else
		unready = 1;
	pthread_mutex_unlock(&mutex);
	return result;
}

int
settings_cache_load(int id, char *bytes, size_t size)
{
	settings_cache *cache = settings_cache_find(id);

	if (cache == NULL)
		return SETTINGS_NO_CACHE;
	return cache->load(bytes, size);
}

/* the same, for the file that holds the information alone */
int
settings_cache_load_info(int id, char *bytes, size_t size)
{
	settings_cache *cache = settings_cache_find(id);

	if (cache == NULL)
		return SETTINGS_NO_CACHE;
	return cache->load(bytes, size);
}

/*
 * The keys of a table copied one after the other, each padded to a word: all of them, or
 * those the names list.
 */
int
settings_table_copy_named(struct settings_entry *table, int count, u_int32_t *names,
    char *out, size_t size)
{
	char *end = out + size;
	u_int32_t *name = names;
	int i;

	if (count == 0) {
		for (i = 0; i != SETTINGS_ENTRIES; i++) {
			struct settings_entry *entry = &table[i];

			if (entry->used != 0) {
				if (out + settings_entry_padded(entry) > end)
					return SETTINGS_NO_ROOM;
				clear_padding(out, entry->size);
				memcpy(out, entry->key, entry->size);
				out += settings_entry_padded(entry);
			}
		}
		return SETTINGS_OK;
	}
	for (i = 0; i < count; i++) {
		int index = settings_table_find(table, name);

		if (index >= 0) {
			struct settings_entry *entry = &table[index];

			if (out + settings_entry_padded(entry) > end)
				return SETTINGS_NO_ROOM;
			clear_padding(out, entry->size);
			memcpy(out, entry->key, entry->size);
			out += settings_entry_padded(entry);
		}
		name = settings_next_name(name);
	}
	return SETTINGS_OK;
}

/* what settings_table_copy_named would write, and how many keys */
size_t
settings_table_size_named(struct settings_entry *table, int count, u_int32_t *names,
    unsigned int *found)
{
	u_int32_t *name = names;
	size_t total = 0;
	int i;

	*found = 0;
	if (count == 0) {
		for (i = 0; i != SETTINGS_ENTRIES; i++) {
			if (table[i].used != 0) {
				total += settings_entry_padded(&table[i]);
				++*found;
			}
		}
		return total;
	}
	for (i = 0; i < count; i++) {
		int index = settings_table_find(table, name);

		if (index >= 0) {
			total += settings_entry_padded(&table[index]);
			++*found;
		}
		name = settings_next_name(name);
	}
	return total;
}

/*
 * Parsed keys put in a table, each in the place of the one of its name or in a free
 * place: SETTINGS_REJECTED when the filter turned one down.
 */
int
settings_table_put(struct settings_entry *table, int count, struct tsmp_key *keys)
{
	int result = 0;
	int i;

	for (i = 0; i < count; i++) {
		struct tsmp_key *key = &keys[i];

		if (key->result != 0)
			continue;
		/* the filter is given the first key whichever one is put */
		if (filter == NULL || filter(keys) != 0) {
			size_t size = key->size;
			int index = settings_table_find(table, key->name);
			u_int32_t *copy;

			if (index < 0) {
				index = settings_table_find(table, NULL);
				if (index < 0)
					return SETTINGS_NO_ROOM;
			}
			if (size == 0)
				return SETTINGS_NO_ROOM;
			copy = (u_int32_t *)malloc(size);
			if (copy == NULL)
				return SETTINGS_NO_ROOM;
			memcpy(copy, key->key, size);
			table[index].key = copy;
			table[index].used = SETTINGS_ENTRY_SET;
			table[index].size = size;
		} else {
			result = SETTINGS_REJECTED;
		}
	}
	return result;
}

/*
 * Keys put: the registry's make the cache ready unless the target is being asked for
 * them; those that wait are counted, and `waiting_count' gets how many wait (asked with
 * no keys), or how many were put when none waited before.
 */
int
settings_cache::put(int kind, int count, struct tsmp_key *keys, int *waiting_count_out)
{
	int result;

	pthread_mutex_lock(&mutex);
	if (waiting_count_out != NULL)
		*waiting_count_out = 0;
	if (keys != NULL)
		dirty = 1;
	switch (kind) {
	case SETTINGS_INFO:
		result = settings_table_put(info, count, keys);
		break;
	case SETTINGS_SW_INFO:
		result = settings_table_put(sw_info, count, keys);
		break;
	case SETTINGS_REGISTRY:
		if (syncing == 0)
			unready = 0;
		result = settings_table_put(registry, count, keys);
		break;
	case SETTINGS_WAITING:
		if (count != 0) {
			result = settings_table_put(waiting_keys, count, keys);
			if (result == SETTINGS_OK) {
				if (waiting_count_out != NULL && waiting != 1)
					*waiting_count_out = count;
				waiting = 1;
				waiting_count += count;
			}
		} else if (waiting_count_out != NULL) {
			result = SETTINGS_OK;
			*waiting_count_out = waiting == 1 ? waiting_count : 0;
		} else {
			result = SETTINGS_BAD_KIND;
		}
		break;
	default:
		result = SETTINGS_BAD_KIND;
		break;
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

int
settings_cache_put(int id, int kind, int count, struct tsmp_key *keys, int *waiting_count)
{
	settings_cache *cache;
	int result;

	pthread_mutex_lock(&caches_mutex);
	cache = settings_cache_find(id);
	if (cache != NULL)
		result = cache->put(kind, count, keys, waiting_count);
	else
		result = SETTINGS_NO_CACHE;
	pthread_mutex_unlock(&caches_mutex);
	return result;
}

int
settings_cache::put_keys(struct settings_entry *table, int count, struct tsmp_key *keys)
{
	return settings_table_put(table, count, keys);
}

/* the entry of a name in the first table, else in the second: NULL when in neither */
static inline struct settings_entry *
settings_tables_find(struct settings_entry *first, struct settings_entry *second,
    u_int32_t *name)
{
	int index = settings_table_find(first, name);

	if (index < 0) {
		index = settings_table_find(second, name);
		if (index < 0)
			return NULL;
		return &second[index];
	}
	return &first[index];
}

/*
 * The keys of two tables copied one after the other, the first table's in place of the
 * second's of the same name: those the names list, or all of them, which
 * settings_tables_size_named listed.
 */
int
settings_tables_copy_named(struct settings_entry *first, struct settings_entry *second,
    int count, u_int32_t *names, char *out, size_t size, struct settings_entry **list)
{
	char *end = out + size;
	u_int32_t *name = names;
	struct settings_entry *entry;
	int i;

	if (count == 0) {
		if (list == NULL)
			return SETTINGS_BAD_KIND;
		for (entry = *list; entry != NULL; entry = *++list) {
			if (out + settings_entry_padded(entry) > end)
				return SETTINGS_NO_ROOM;
			clear_padding(out, entry->size);
			memcpy(out, entry->key, entry->size);
			out += settings_entry_padded(entry);
		}
		return SETTINGS_OK;
	}
	for (i = 0; i < count; i++) {
		entry = settings_tables_find(first, second, name);
		if (entry != NULL) {
			if (out + settings_entry_padded(entry) > end)
				return SETTINGS_NO_ROOM;
			clear_padding(out, entry->size);
			memcpy(out, entry->key, entry->size);
			out += settings_entry_padded(entry);
		}
		name = settings_next_name(name);
	}
	return SETTINGS_OK;
}

/*
 * What settings_tables_copy_named would write, and how many keys; with no names, the
 * entries it is to copy are listed too, a NULL after the last.
 */
size_t
settings_tables_size_named(struct settings_entry *first, struct settings_entry *second,
    int count, u_int32_t *names, unsigned int *found, struct settings_entry **list)
{
	u_int32_t *name = names;
	unsigned int listed = 0;
	unsigned int of_first;
	size_t total = 0;
	unsigned int i;
	unsigned int j;

	*found = 0;
	if (count != 0) {
		int n;

		for (n = 0; n < count; n++) {
			struct settings_entry *entry = settings_tables_find(first, second,
			    name);

			if (entry != NULL) {
				total += settings_entry_padded(entry);
				++*found;
			}
			name = settings_next_name(name);
		}
		return total;
	}
	for (i = 0; i != SETTINGS_ENTRIES; i++) {
		if (first[i].used != 0)
			list[listed++] = &first[i];
	}
	of_first = listed;
	*found = listed;
	for (i = 0; i != SETTINGS_ENTRIES; i++) {
		struct settings_entry *entry = &second[i];

		if (entry->used == 0)
			continue;
		for (j = 0; j != of_first; j++) {
			u_int32_t *key = list[j]->key;

			if (entry->key[KEY_NAME_SIZE] == key[KEY_NAME_SIZE]
			    && memcmp(&key[KEY_NAME], &entry->key[KEY_NAME],
			    entry->key[KEY_NAME_SIZE]) == 0)
				break;
		}
		if (j == of_first) {
			list[listed++] = entry;
			*found = listed;
		}
	}
	list[listed] = NULL;
	for (i = 0; list[i] != NULL; i++)
		total += settings_entry_padded(list[i]);
	return total;
}

/*
 * The keys of the registry with the overrides in a new buffer, `extra' after them:
 * SETTINGS_NONE when a listed name has no key.
 */
int
settings_cache::get_overridden(struct settings_entry *first, struct settings_entry *second,
    int count, u_int32_t *names, const void *extra, size_t extra_size, void **keys,
    size_t *size, unsigned int *found)
{
	struct settings_entry *list[SETTINGS_ENTRIES * 2 + 1];
	size_t keys_size;
	size_t total;
	int result;

	*size = 0;
	*keys = NULL;
	keys_size = settings_tables_size_named(first, second, count, names, found, list);
	if (count != 0 && (unsigned int)count != *found)
		return SETTINGS_NONE;
	total = keys_size + extra_size;
	if (total == 0) {
		result = SETTINGS_NO_ROOM;
		*keys = NULL;
		return result;
	}
	*keys = malloc(total);
	if (*keys == NULL)
		return SETTINGS_NO_ROOM;
	result = settings_tables_copy_named(first, second, count, names, (char *)*keys,
	    total, list);
	if (result < 0) {
		free(*keys);
		*keys = NULL;
	} else {
		if (extra_size != 0)
			memcpy((char *)*keys + keys_size, extra, extra_size);
		result = SETTINGS_OK;
		*size = total;
	}
	return result;
}

/* the keys of a table in a new buffer, `extra' after them */
int
settings_cache::get_table(struct settings_entry *table, int count, u_int32_t *names,
    const void *extra, size_t extra_size, void **keys, size_t *size, unsigned int *found)
{
	size_t keys_size;
	size_t total;
	int result;

	*size = 0;
	*keys = NULL;
	keys_size = settings_table_size_named(table, count, names, found);
	if (count != 0) {
		if (count <= 0)
			return SETTINGS_NONE;
		if ((unsigned int)count != *found)
			return SETTINGS_NONE;
	}
	total = keys_size + extra_size;
	if (total == 0) {
		result = SETTINGS_NO_ROOM;
		*keys = NULL;
		return result;
	}
	*keys = malloc(total);
	if (*keys == NULL)
		return SETTINGS_NO_ROOM;
	result = settings_table_copy_named(table, count, names, (char *)*keys, total);
	if (result < 0) {
		free(*keys);
		*keys = NULL;
	} else {
		if (extra_size != 0)
			memcpy((char *)*keys + keys_size, extra, extra_size);
		result = SETTINGS_OK;
		*size = total;
	}
	return result;
}

/*
 * A kind's keys, all or those the names list, in a buffer that is the caller's to free;
 * the information's have their blocks after them.
 */
int
settings_cache::get(int kind, int count, u_int32_t *names, void **keys, size_t *size,
    unsigned int *found)
{
	size_t blocks_size;
	int result;

	pthread_mutex_lock(&mutex);
	switch (kind) {
	case SETTINGS_INFO:
		blocks_size = ((info_first_block.size + 3) & ~3) + sizeof(size_t);
		settings_block_write(&info_first_block, (size_t *)blocks);
		settings_block_write(&info_second_block, (size_t *)(blocks + blocks_size));
		blocks_size += ((info_second_block.size + 3) & ~3) + sizeof(size_t);
		result = get_table(info, count, names, blocks, blocks_size, keys, size, found);
		break;
	case SETTINGS_SW_INFO:
		settings_block_write(&sw_info_block, (size_t *)blocks);
		blocks_size = ((sw_info_block.size + 3) & ~3) + sizeof(size_t);
		result = get_table(sw_info, count, names, blocks, blocks_size, keys, size,
		    found);
		break;
	case SETTINGS_REGISTRY:
		if (unready != 0 || loading != 0)
			result = SETTINGS_UNREADY;
		else
			result = get_table(registry, count, names, NULL, 0, keys, size, found);
		break;
	case SETTINGS_OVERRIDES:
		if (unready != 0 || loading != 0)
			result = SETTINGS_UNREADY;
		else
			result = get_overridden(overrides, registry, count, names, NULL, 0,
			    keys,
			    size, found);
		break;
	case SETTINGS_UI_FILE:
		result = copy_ui_file(keys, size);
		break;
	default:
		result = SETTINGS_BAD_KIND;
		break;
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

int
settings_cache_get(int id, int kind, int count, u_int32_t *names, void **keys, size_t *size,
    unsigned int *found)
{
	settings_cache *cache;
	int result;

	pthread_mutex_lock(&caches_mutex);
	cache = settings_cache_find(id);
	if (cache != NULL)
		result = cache->get(kind, count, names, keys, size, found);
	else
		result = SETTINGS_NO_CACHE;
	pthread_mutex_unlock(&caches_mutex);
	return result;
}
