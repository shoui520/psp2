/*
 * The settings cache: what the target told the CP of itself, kept for the host while the
 * target is off. Its registry keys, the keys of its information and of its software's,
 * the settings that wait for it, the file its settings are shown with and the list of its
 * event logs; saved in /work between two runs.
 */

#ifndef SETTINGS_CACHE_H
#define SETTINGS_CACHE_H

#include <sys/types.h>
#include <pthread.h>

#include "tsmp.h"

/* the kinds of what is kept */
#define SETTINGS_INFO			0	/* keys, and the two blocks after them */
#define SETTINGS_SW_INFO		1	/* keys, and the block after them */
#define SETTINGS_INFO_FIRST_BLOCK	2
#define SETTINGS_SW_INFO_BLOCK		3
#define SETTINGS_INFO_SECOND_BLOCK	4
#define SETTINGS_REGISTRY		5
#define SETTINGS_OVERRIDES		6	/* the registry, these in place of its own */
#define SETTINGS_WAITING		7	/* settings the target has not been given */
#define SETTINGS_UI_FILE		8

#define SETTINGS_OK			0
#define SETTINGS_NO_CACHE		1
#define SETTINGS_NONE			2
#define SETTINGS_NO_ROOM		3
#define SETTINGS_BAD_KIND		4
#define SETTINGS_UNREADY		5
#define SETTINGS_BAD_FILE		6
#define SETTINGS_REJECTED		0x1000000	/* a key the filter turned down */

#define SETTINGS_ENTRIES		4096
#define SETTINGS_ENTRY_MAX		0x1000
#define SETTINGS_ENTRY_SET		2
#define SETTINGS_BLOCK_MAX		0x400
#define SETTINGS_EVENT_LOGS		128
#define SETTINGS_FILE_VERSION		2

/* a key, as TSMP writes it */
struct settings_entry {
	u_int32_t *key;
	size_t size;
	int kind;
	int used;
};

/* bytes with their count before them */
struct settings_block {
	size_t size;
	char *bytes;
};

/* a block as a file holds it */
struct settings_file_block {
	size_t size;
	char bytes[SETTINGS_BLOCK_MAX];
};

struct settings_file {
	u_int32_t version;
	u_int32_t waiting;
	u_int32_t waiting_count;
	struct settings_file_block info_second_block;
	struct settings_file_block info_first_block;
	struct settings_file_block sw_info_block;
	char entries[0];	/* each one's four words, the key's place -1, then its key */
};

struct settings_event_log {
	u_int32_t words[TSMP_EVENT_LOG_ENTRY / sizeof(u_int32_t)];
};

/* whether a key may be put: 0 turns it down */
typedef int (*settings_filter_t)(struct tsmp_key *keys);

class settings_cache {
public:
	settings_cache(int id, char *info_second_bytes, char *info_first_bytes,
	    char *sw_info_bytes);
	~settings_cache();
	int clear_event_logs(void);
	int list_event_logs(unsigned int *count, struct settings_event_log *logs,
	    size_t size);
	int add_event_log(struct settings_event_log *log);
	int free_ui_file(void);
	int clear_table(struct settings_entry *table);
	int get_ui_file(void **bytes, size_t *size);
	int set_ui_file(const void *bytes, size_t size);
	int copy_ui_file(void **bytes, size_t *size);
	int take(struct settings_entry *table, unsigned int *count, void **keys,
	    size_t *size, bool free_them);
	int take_waiting(int kind, unsigned int *count, void **keys, size_t *size,
	    bool free_them);
	int set_block(int kind, const void *bytes, size_t size);
	int clear(int kind);
	int save(void **bytes, size_t *size, int info_only);
	int load(char *bytes, size_t size);
	int put_keys(struct settings_entry *table, int count, struct tsmp_key *keys);
	int put(int kind, int count, struct tsmp_key *keys, int *waiting_count_out);
	int get_overridden(struct settings_entry *first, struct settings_entry *second,
	    int count, u_int32_t *names, const void *extra, size_t extra_size, void **keys,
	    size_t *size, unsigned int *found);
	int get_table(struct settings_entry *table, int count, u_int32_t *names,
	    const void *extra, size_t extra_size, void **keys, size_t *size,
	    unsigned int *found);
	int get(int kind, int count, u_int32_t *names, void **keys, size_t *size,
	    unsigned int *found);

	u_int32_t waiting;
	struct settings_entry registry[SETTINGS_ENTRIES];
	struct settings_entry overrides[SETTINGS_ENTRIES];
	struct settings_entry waiting_keys[SETTINGS_ENTRIES];
	struct settings_entry info[SETTINGS_ENTRIES];
	struct settings_entry sw_info[SETTINGS_ENTRIES];
	struct settings_block info_second_block;
	struct settings_block info_first_block;
	struct settings_block sw_info_block;
	pthread_mutex_t mutex;
	int id;
	unsigned int waiting_count;
	settings_cache *previous;
	settings_cache *next;
	int unready;		/* nothing of the registry yet */
	int ready_after_sync;
	int dirty;
	void *ui_file;
	size_t ui_file_size;
	struct settings_event_log event_logs[SETTINGS_EVENT_LOGS];
	int loading;
	int syncing;
};

settings_cache *settings_cache_find(int id);
u_int32_t *settings_get_word(u_int32_t *word, u_int32_t *from, u_int32_t *end);
u_int32_t *settings_put_word(u_int32_t word, u_int32_t *to);
int settings_cache_empty(void);
size_t settings_table_keys_size(const struct settings_entry *table, int *count, size_t room);
size_t settings_table_file_size(const struct settings_entry *table);
void settings_block_write(struct settings_block *block, size_t *out);
int settings_block_set(struct settings_block *block, const void *bytes, size_t size);
u_int32_t *settings_block_read(struct settings_block *block, u_int32_t *from,
    u_int32_t *end);
char *settings_block_save(struct settings_block *block, char *out);
char *settings_table_save(struct settings_entry *table, char *out);
int settings_table_clear(struct settings_entry *table);
int settings_table_copy(struct settings_entry *table, char *out, size_t size,
    bool free_them);
int settings_table_find(struct settings_entry *table, u_int32_t *name);
int settings_table_copy_named(struct settings_entry *table, int count, u_int32_t *names,
    char *out, size_t size);
size_t settings_table_size_named(struct settings_entry *table, int count,
    u_int32_t *names, unsigned int *found);
int settings_table_put(struct settings_entry *table, int count, struct tsmp_key *keys);
int settings_tables_copy_named(struct settings_entry *first,
    struct settings_entry *second, int count, u_int32_t *names, char *out, size_t size,
    struct settings_entry **list);
size_t settings_tables_size_named(struct settings_entry *first,
    struct settings_entry *second, int count, u_int32_t *names, unsigned int *found,
    struct settings_entry **list);
char *settings_entry_set(struct settings_entry *entry, size_t size, int kind, int used,
    char *key);
int settings_cache_term(void);
int settings_cache_init(settings_filter_t filter);
int settings_cache_set_syncing(int id, int syncing);
int settings_cache_set_loading(int id, int loading);
bool settings_cache_is_dirty(int id);
bool settings_cache_is_unready(int id);
unsigned int settings_cache_waiting_count(int id);
int settings_cache_destroy(int id);
int settings_cache_set_ui_file(int id, const void *bytes, size_t size);
int settings_cache_list_event_logs(int id, unsigned int *count,
    struct settings_event_log *logs, size_t size);
int settings_cache_add_event_log(int id, struct settings_event_log *log);
int settings_cache_clear_event_logs(int id);
int settings_cache_set_block(int id, int kind, const void *bytes, size_t size);
int settings_cache_take(int id, int kind, unsigned int *count, void **keys, size_t *size,
    bool free_them);
int settings_cache_get_ui_file(int id, void **bytes, size_t *size);
int settings_cache_create(int id);
int settings_cache_clear(int id, int kind);
int settings_cache_save_info(int id, void **bytes, size_t *size);
int settings_cache_save(int id, void **bytes, size_t *size);
int settings_cache_load(int id, char *bytes, size_t size);
int settings_cache_load_info(int id, char *bytes, size_t size);
int settings_cache_put(int id, int kind, int count, struct tsmp_key *keys,
    int *waiting_count);
int settings_cache_get(int id, int kind, int count, u_int32_t *names, void **keys,
    size_t *size, unsigned int *found);

#endif /* SETTINGS_CACHE_H */
