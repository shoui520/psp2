/*
 * TTYP, the consoles' protocol: the Vita's output on its eight channels and the CP's own
 * channels, with the port, process and thread it comes from.
 */

#ifndef TTYP_H
#define TTYP_H

#include <sys/types.h>

#include "protocol.h"

#define TTYP_PROTOCOL		0x80030000
#define TTYP_CHANNELS		8	/* TTYP_PROTOCOL + channel */

/* the channels beyond the eight, and their protocol numbers */
#define TTYP_CHANNEL_FIRST	0x10	/* four: 0x80030090 .. 0x80030093 */
#define TTYP_CHANNEL_LAST	0x13
#define TTYP_CHANNEL_CP		0x14	/* the CP's own output: 0x80030081 */
#define TTYP_CHANNEL_OTHER	0x15	/* 0x800300c0 */

/* the record the handler gets */
struct ttyp_message {
	u_int32_t channel;
	u_int32_t port;
	u_int8_t type;
	u_int32_t pid;
	u_int32_t tid;
	u_int32_t time[2];
	size_t size;
	void *bytes;
};

/* a packet: Sony's TtypHeader, the bytes after it */
struct ttyp_packet {
	struct protocol_header header;
	u_int16_t port;
	u_int8_t type;
	u_int8_t reserved;
	u_int32_t pid;
	u_int32_t tid;
	u_int32_t tag;
	u_int32_t time[2];
	u_int32_t size;
	u_int8_t bytes[0];
};

void ttyp_term(void);
protocol_handler_t ttyp_set_handler(protocol_handler_t handler);
int ttyp_deliver(int handle, u_int32_t channel, u_int32_t port, u_int8_t type, u_int32_t pid,
    u_int32_t tid, u_int32_t time_low, u_int32_t time_high, size_t size, void *bytes);
u_int32_t ttyp_protocol(unsigned int channel);
void ttyp_make(struct ttyp_packet *packet, int destination, unsigned int channel,
    const void *bytes, size_t size, u_int16_t port, u_int32_t pid, u_int32_t tid,
    u_int32_t time_low, u_int32_t time_high, u_int8_t type);
int ttyp_init(void);
int ttyp_send(int handle, int destination, unsigned int channel, const void *bytes,
    int size, u_int16_t port, u_int32_t pid, u_int32_t tid, u_int32_t time_low,
    u_int32_t time_high, u_int8_t type);

#endif /* TTYP_H */
