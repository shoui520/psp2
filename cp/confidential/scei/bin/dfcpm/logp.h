/*
 * The protocol dfcpm's log goes to the host on (0x80001100 + channel): packets shaped
 * like TTYP's.
 */

#ifndef LOGP_H
#define LOGP_H

#include <sys/types.h>

#include "protocol.h"

#define LOGP_PROTOCOL		0x80001100

/* the record the handler gets */
struct logp_message {
	u_int32_t channel;
	u_int32_t port;
	u_int8_t type;
	u_int32_t pid;
	u_int32_t tid;
	u_int32_t time[2];
	size_t size;
	void *bytes;
};

void logp_term(void);
protocol_handler_t logp_set_handler(protocol_handler_t handler);
int logp_deliver(int handle, u_int32_t channel, u_int32_t port, u_int8_t type, u_int32_t pid,
    u_int32_t tid, u_int32_t time_low, u_int32_t time_high, size_t size, void *bytes);
int logp_send(int handle, int destination, unsigned int channel, const void *bytes,
    int size, u_int16_t port, u_int32_t pid, u_int32_t tid, u_int32_t time_low,
    u_int32_t time_high);
int logp_init(void);

#endif /* LOGP_H */
