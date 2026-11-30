/*
 * SDCMP, the manager protocol of the Vita's serial DECI link (SDfCtl): connections, echoes,
 * the protocols' and the power's status, power control.
 */

#ifndef SDCMP_H
#define SDCMP_H

#include <sys/types.h>

#include "protocol.h"

#define SDCMP_PROTOCOL		0x10000100

/* message types, and their codes */
#define SDCMP_CONNECT		0
#define SDCMP_CONNECT_UP	0
#define SDCMP_CONNECT_DOWN	1
#define SDCMP_ECHO		1
#define SDCMP_ECHO_HOST		0	/* the code of an echo for the host, */
#define SDCMP_ECHO_TARGET	1	/* and of one for the target */
#define SDCMP_STATUS		2
#define SDCMP_STATUS_CONNECTION	0
#define SDCMP_STATUS_PROTOCOL	1
#define SDCMP_STATUS_POWER	4
#define SDCMP_CONTROL		4
#define SDCMP_CONTROL_POWER	2
#define SDCMP_CONTROL_RESULT	3
#define SDCMP_TYPES		5
#define SDCMP_CODES		7
#define SDCMP_ANY		0xffffffff	/* the code of the handler of all the others */

/* the records the handlers get */
struct sdcmp_echo {
	u_int16_t id;
	u_int16_t sequence;
	void *bytes;
	size_t size;
};

struct sdcmp_protocol_status {
	u_int32_t protocol;
	u_int32_t version;
	u_int32_t subversion;
	u_int32_t node;
	u_int32_t status;
};

struct sdcmp_power_status {
	u_int8_t kind;
	u_int8_t state;
	u_int8_t parameters[2];
};

/* a message no handler is set for */
struct sdcmp_message {
	unsigned int type;
	unsigned int code;
	u_int32_t *body;
	size_t size;
};

protocol_handler_t sdcmp_get_handler(unsigned int type, unsigned int code);
bool sdcmp_fits(size_t size, size_t used);
void sdcmp_term(void);
protocol_handler_t sdcmp_set_handler(unsigned int type, unsigned int code,
    protocol_handler_t handler);
int sdcmp_receive_message(int handle, unsigned int type, unsigned int code, u_int32_t *body,
    size_t size);
int sdcmp_send(int handle, int destination, int type, int code, const void *body, int size);
int sdcmp_init(void);
int sdcmp_send_word(int handle, int destination, u_int32_t word, int type, u_int8_t code);
int sdcmp_send_echo(int handle, int id, int sequence, const void *bytes, int size,
    bool to_target);

#endif /* SDCMP_H */
