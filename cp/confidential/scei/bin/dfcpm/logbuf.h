/*
 * The log ring: what dfcpm reports about itself, kept until the host reads it.
 */

#ifndef LOGBUF_H
#define LOGBUF_H

#include <sys/types.h>

#define LOGBUF_DATA_SIZE	48
#define LOGBUF_PUT_MAX		0x20000		/* the most one call logs */

/* an entry's type */
#define LOGBUF_TYPE_CONTINUED	0x00000001	/* the next entry carries on */
#define LOGBUF_TYPE_BINARY	0x10000000
#define LOGBUF_TYPE_STRING	0x20000000
#define LOGBUF_TYPE_NONE	0xffffffff	/* never written */

struct logbuf_entry {
	u_int32_t time;				/* milliseconds */
	u_int32_t time_high;
	u_int32_t type;
	u_int32_t code;
	u_int32_t data[LOGBUF_DATA_SIZE / sizeof(u_int32_t)];
};

void logbuf_term(void);
int logbuf_init(unsigned int count, void (*notify)(void));
void logbuf_entry_string(const struct logbuf_entry *entry);
int logbuf_put_string(u_int32_t code, const char *string);
int logbuf_put_binary(u_int32_t code, const void *data, int size, int truncate);
int logbuf_get(struct logbuf_entry *entries, int count);

#endif /* LOGBUF_H */
