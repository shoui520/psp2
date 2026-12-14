/*
 * The log ring: entries of 48 bytes with their time, a code and a type, written by every part
 * of dfcpm and read out for the host. A full ring drops its oldest entry.
 */

#include <sys/time.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>

#include "logbuf.h"
#include "os.h"

static struct logbuf_entry *logbuf_entries;
static unsigned int logbuf_write_index;
static unsigned int logbuf_read_index;
static unsigned int logbuf_count;
static void (*logbuf_notify)(void);
static pthread_mutex_t logbuf_mutex;

int logbuf_put(u_int32_t code, u_int32_t type, const char *data, unsigned int size);

static inline unsigned int
logbuf_next(unsigned int index)
{
	return (index == logbuf_count - 1) ? 0 : index + 1;
}

/*
 * Takes up to `count' entries out of the ring, the oldest first: how many.
 */
int
logbuf_get(struct logbuf_entry *entries, int count)
{
	struct logbuf_entry *entry;
	int taken;

	if (logbuf_entries == NULL)
		return -1;
	pthread_mutex_lock(&logbuf_mutex);
	taken = 0;
	do {
		if (logbuf_read_index == logbuf_write_index)
			break;
		entry = &logbuf_entries[logbuf_read_index];
		if (entry->type != LOGBUF_TYPE_NONE) {
			if (entries != NULL)
				*entries++ = *entry;
			else
				logbuf_entry_string(entry);
			taken++;
		}
		logbuf_read_index = logbuf_next(logbuf_read_index);
	} while (taken != count);
	pthread_mutex_unlock(&logbuf_mutex);
	return taken;
}

/*
 * `truncate': one entry at most.
 */
int
logbuf_put_binary(u_int32_t code, const void *data, int size, int truncate)
{
	int entries;

	if (logbuf_entries == NULL)
		return -1;
	if (truncate) {
		if (size > LOGBUF_DATA_SIZE)
			size = LOGBUF_DATA_SIZE;
	}
	entries = logbuf_put(code, LOGBUF_TYPE_BINARY, (const char *)data, size);
	if (logbuf_notify != NULL)
		logbuf_notify();
	return entries;
}

int
logbuf_put_string(u_int32_t code, const char *string)
{
	unsigned int size;
	int entries;

	if (logbuf_entries == NULL)
		return -1;
	for (size = 0; string[size] != '\0' && size < LOGBUF_PUT_MAX; size++)
		;
	entries = logbuf_put(code, LOGBUF_TYPE_STRING, string, size + 1);
	if (logbuf_notify != NULL)
		logbuf_notify();
	return entries;
}

/*
 * Logs `size' bytes as entries of `type': the number of entries, -1 without a ring.
 */
int
logbuf_put(u_int32_t code, u_int32_t type, const char *data, unsigned int size)
{
	struct logbuf_entry *entry;
	struct timeval now;
	unsigned int chunk;
	u_int32_t time;
	int entries;

	pthread_mutex_lock(&logbuf_mutex);
	if (logbuf_count == 0) {
		entries = -1;
	} else {
		gettimeofday(&now, NULL);
		if (size > LOGBUF_PUT_MAX)
			size = LOGBUF_PUT_MAX;
		time = now.tv_sec * 1000 + now.tv_usec / 1000;
		entries = 0;
		while (size != 0) {
			entry = &logbuf_entries[logbuf_write_index];
			if (size > LOGBUF_DATA_SIZE) {
				chunk = LOGBUF_DATA_SIZE;
				entry->time = time;
				entry->time_high = 0;
				entry->type = type | LOGBUF_TYPE_CONTINUED;
				entry->code = code;
			} else {
				chunk = size;
				entry->time = time;
				entry->time_high = 0;
				entry->type = type;
				entry->code = code;
				if (size < LOGBUF_DATA_SIZE)
					memset(entry->data, 0, LOGBUF_DATA_SIZE);
			}
			memcpy(entry->data, data, chunk);
			size -= chunk;
			logbuf_write_index = logbuf_next(logbuf_write_index);
			if (logbuf_write_index == logbuf_read_index)
				logbuf_read_index = logbuf_next(logbuf_read_index);
			entries++;
			data += chunk;
		}
	}
	pthread_mutex_unlock(&logbuf_mutex);
	return entries;
}

/*
 * A string entry's text.
 */
void
logbuf_entry_string(const struct logbuf_entry *entry)
{
	char string[LOGBUF_DATA_SIZE + 1];

	string[LOGBUF_DATA_SIZE] = '\0';
	switch (entry->type & LOGBUF_TYPE_STRING) {
	case LOGBUF_TYPE_STRING:
		memcpy(string, entry->data, LOGBUF_DATA_SIZE);
		break;
	default:
		break;
	}
}

/*
 * A ring of `count' entries; `notify' is called after each put.
 */
int
logbuf_init(unsigned int count, void (*notify)(void))
{
	unsigned int i;

	if (logbuf_entries != NULL)
		return -1;
	logbuf_entries = (struct logbuf_entry *)os_malloc(count * sizeof(struct logbuf_entry));
	if (logbuf_entries == NULL)
		return -1;
	for (i = 0; i != count; i++)
		logbuf_entries[i].type = LOGBUF_TYPE_NONE;
	logbuf_count = count;
	logbuf_notify = notify;
	pthread_mutex_init(&logbuf_mutex, NULL);
	return 0;
}

void
logbuf_term(void)
{
	if (logbuf_entries != NULL) {
		pthread_mutex_destroy(&logbuf_mutex);
		free(logbuf_entries);
		logbuf_entries = NULL;
	}
}
