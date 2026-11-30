/*
 * DCMP, DECI's manager protocol: connections, echoes, the status of the protocols, of
 * the power and of the system, and the errors of the packets sent.
 */

#ifndef DCMP_H
#define DCMP_H

#include <sys/types.h>

#include "protocol.h"

#define DCMP_PROTOCOL		0x00000100

/* message types, and their codes */
#define DCMP_CONNECT		0
#define DCMP_CONNECT_UP		0
#define DCMP_CONNECT_DOWN	1	/* 2 and 3 carry nothing either */
#define DCMP_CONNECT_START	4	/* a protocol */
#define DCMP_CONNECT_STOP	5
#define DCMP_CONNECT_PAIR	6	/* two bytes */
#define DCMP_ECHO		1
#define DCMP_ECHO_HOST		0	/* the code of an echo for the host, */
#define DCMP_ECHO_TARGET	1	/* and of one for the target */
#define DCMP_STATUS		2
#define DCMP_STATUS_CONNECTION	0
#define DCMP_STATUS_PROTOCOL	1
#define DCMP_STATUS_ALIAS	2
#define DCMP_STATUS_SPACE	3
#define DCMP_STATUS_POWER	4
#define DCMP_STATUS_BYTES	5	/* bytes for everyone */
#define DCMP_STATUS_PROTOCOL_BYTES 6	/* bytes for a protocol */
#define DCMP_STATUS_SYSTEM_ERROR 7
#define DCMP_ERROR		3
#define DCMP_ERROR_CODES	5
#define DCMP_TYPES		4
#define DCMP_CODES		13
#define DCMP_ANY		0xffffffff	/* the code of the handler of all the others */

#define DCMP_ECHO_SIZE		32	/* the least an echo carries */

/* the two kinds of power status told on, in their state DCMP_POWER_STATE_TOLD */
#define DCMP_POWER_KIND_FIRST	0x80
#define DCMP_POWER_KIND_SECOND	0x81
#define DCMP_POWER_STATE_TOLD	1

/* what DCMP tells protocol_get_notify()'s function */
#define DCMP_EVENT_BYTES	1
#define DCMP_EVENT_PROTOCOL	2	/* a protocol with status 0, or its bytes */
#define DCMP_EVENT_POWER_FIRST	0x300
#define DCMP_EVENT_POWER_SECOND	0x400

/* the records the handlers get */
struct dcmp_pair {
	u_int32_t first;
	u_int32_t second;
};

struct dcmp_echo {
	u_int16_t id;
	u_int16_t sequence;
	void *bytes;
	size_t size;
};

struct dcmp_protocol_status {
	u_int32_t protocol;
	u_int32_t version;
	u_int32_t subversion;
	u_int32_t node;
	u_int32_t status;
};

struct dcmp_alias_status {
	u_int32_t protocol;
	u_int32_t alias;
};

struct dcmp_power_status {
	u_int8_t kind;
	u_int8_t state;
	u_int8_t parameters[2];
};

struct dcmp_bytes {
	size_t size;
	void *bytes;
};

struct dcmp_protocol_bytes {
	u_int32_t protocol;
	size_t size;
	void *bytes;
};

struct dcmp_system_error {
	u_int32_t type;
	size_t size;
	void *bytes;
};

/* an error: the packet it is about comes back after the message's first word */
struct dcmp_error {
	u_int32_t code;
	struct protocol_header *packet;
	size_t size;
};

/* a message no handler is set for */
struct dcmp_message {
	unsigned int type;
	unsigned int code;
	u_int32_t *body;
	size_t size;
};

struct dcmp_packet {
	struct protocol_header header;
	u_int32_t message;		/* its type, and its code 8 bits up */
	u_int32_t body[0];
};

protocol_handler_t dcmp_get_handler(unsigned int type, unsigned int code);
bool dcmp_fits(size_t size, size_t used);
void dcmp_term(void);
protocol_handler_t dcmp_set_handler(unsigned int type, unsigned int code,
    protocol_handler_t handler);
void dcmp_make_echo(struct dcmp_packet *packet, int source, int destination, size_t size,
    const void *bytes);
int dcmp_report_error(int handle, int code, struct protocol_header *packet, size_t size);
int dcmp_init(void);
void dcmp_notify(u_int32_t protocol, int event);
int dcmp_send(int handle, int destination, int type, int code, const void *body, int size);
int dcmp_send_protocol_bytes(int handle, u_int32_t protocol, int size, const void *bytes);
int dcmp_send_bytes(int handle, int size, const void *bytes);
int dcmp_send_alias(int handle, u_int32_t protocol, u_int32_t alias);
int dcmp_send_protocol_status(int handle, u_int32_t protocol, u_int32_t version,
    u_int32_t subversion, u_int32_t node, u_int32_t status);
int dcmp_send_echo(int handle, int id, int sequence, const void *bytes, int size,
    bool to_target);
int dcmp_send_word(int handle, int destination, u_int32_t word, int type, u_int8_t code);
int dcmp_receive_message(int handle, unsigned int type, unsigned int code, u_int32_t *body,
    size_t size);

#endif /* DCMP_H */
