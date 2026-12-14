/*
 * The event log: what the target writes to its registry key /DEVENV/TOOL/event_log, kept
 * with the time it came at until a host takes it.
 */

#ifndef EVENT_LOG_H
#define EVENT_LOG_H

#include <sys/types.h>

#include "tsmp.h"

#define EVENT_LOG_RECORDS	500
#define EVENT_LOG_RECORD_SIZE	0x800

/* a record: the key's value, the times put in it */
struct event_log_record {
	u_int32_t size;
	u_int32_t body[7];
	u_int32_t cp_seconds;
	u_int32_t cp_seconds_upper;
	u_int32_t target_seconds;	/* 0 while the target's time is not known */
	u_int32_t target_seconds_upper;
	char rest[EVENT_LOG_RECORD_SIZE - 48];
};

int event_log_stamp(struct event_log_record *record);
int event_log_term(void);
int event_log_init(void);
void event_log_send(int handle, u_int32_t id);
void event_log_set_time(u_int32_t seconds, u_int32_t seconds_upper);
int event_log_filter(struct tsmp_key *keys);

#endif /* EVENT_LOG_H */
