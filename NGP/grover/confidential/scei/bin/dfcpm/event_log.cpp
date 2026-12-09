/*
 * The event log's records, the last EVENT_LOG_RECORDS of them.
 */

#include <sys/time.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

#include "event_log.h"

#define MICROSECONDS	1000000

static const char event_log_name[] = "/DEVENV/TOOL/event_log";

static bool enabled;
static unsigned int read_index;
static unsigned int write_index;
static struct event_log_record *records;
static bool time_set;
/* the target's time less the CP's, in microseconds */
static int64_t time_offset;
static pthread_mutex_t mutex;

/*
 * The times put in a record: the CP's, and the target's once it is known (-1 until then).
 */
int
event_log_stamp(struct event_log_record *record)
{
	int result = -1;

	if (record != NULL) {
		struct timeval now = { 0, 0 };

		gettimeofday(&now, NULL);
		record->cp_seconds = now.tv_sec;
		record->cp_seconds_upper = 0;
		if (!time_set) {
			record->target_seconds = 0;
			record->target_seconds_upper = 0;
			result = -1;
		} else {
			int64_t seconds = ((int64_t)now.tv_sec * MICROSECONDS + now.tv_usec
			    + time_offset) / MICROSECONDS;

			result = 0;
			record->target_seconds = seconds;
			record->target_seconds_upper = seconds >> 32;
		}
	}
	return result;
}

int
event_log_term(void)
{
	enabled = false;
	free(records);
	records = NULL;
	return pthread_mutex_destroy(&mutex);
}

int
event_log_init(void)
{
	int result = -1;

	records = (struct event_log_record *)malloc(EVENT_LOG_RECORDS * sizeof(*records));
	if (records != NULL) {
		pthread_mutex_init(&mutex, NULL);
		enabled = true;
		read_index = 0;
		result = 0;
		write_index = 0;
		time_set = false;
	}
	return result;
}

/* the records not sent yet, each in a TSMP_NOTIFY_LIST message */
void
event_log_send(int handle, u_int32_t id)
{
	pthread_mutex_lock(&mutex);
	while (read_index != write_index) {
		struct event_log_record *record = &records[read_index];

		unsigned int next;

		tsmp_send_notify_list(handle, id, 0, 1, (record->size + 3) & ~3, record);
		next = read_index + 1;
		if (next == EVENT_LOG_RECORDS)
			next = 0;
		read_index = next;
	}
	pthread_mutex_unlock(&mutex);
}

/* the target's time now, in seconds */
void
event_log_set_time(u_int32_t seconds, u_int32_t seconds_upper)
{
	struct timeval now = { 0, 0 };
	u_int64_t target;
	long cp_seconds;
	long cp_microseconds;

	gettimeofday(&now, NULL);
	cp_seconds = now.tv_sec;
	cp_microseconds = now.tv_usec;
	pthread_mutex_lock(&mutex);
	target = ((u_int64_t)seconds_upper << 32) + seconds;
	time_offset = target * MICROSECONDS
	    - ((int64_t)cp_seconds * MICROSECONDS + cp_microseconds);
	pthread_mutex_unlock(&mutex);
	time_set = true;
}

/*
 * The settings cache's filter: the event log's key is taken as a record (0, and the
 * cache does not keep it); -1 for any other key.
 */
int
event_log_filter(struct tsmp_key *keys)
{
	struct event_log_record *record;
	struct tsmp_value *value;
	u_int32_t *key;
	size_t size;

	if (!enabled || memcmp(event_log_name, keys->name + 1, sizeof(event_log_name)) != 0)
		return -1;
	key = keys->key;
	pthread_mutex_lock(&mutex);
	record = &records[write_index];
	memset(record, 0, sizeof(*record));
	value = tsmp_key_value(key);
	size = value->size;
	if (size >= sizeof(*record))
		size = sizeof(*record);
	memcpy(record, value->bytes, size);
	event_log_stamp(record);
	write_index++;
	if (write_index == EVENT_LOG_RECORDS)
		write_index -= EVENT_LOG_RECORDS;
	/* full: the oldest record goes */
	if (write_index == read_index) {
		read_index = write_index + 1;
		if (write_index == EVENT_LOG_RECORDS - 1)
			read_index = 0;
	}
	pthread_mutex_unlock(&mutex);
	return 0;
}
