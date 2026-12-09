/*
 * CPUP, the CP's own protocol with the Vita and the host: the CP's version, its update
 * package sent to it and installed, its commands, its clock and its serial ID. A request
 * has an even code, its answer the code after it.
 */

#ifndef CPUP_H
#define CPUP_H

#include <sys/types.h>

#include "protocol.h"

#define CPUP_PROTOCOL		0x3000

/* the requests; an answer's first word is its error, 0 for none */
#define CPUP_INQUIRE_VERSION	0x00
#define CPUP_ENTER_UPDATE	0x02
#define CPUP_TRANSFER_PACKAGE	0x04
#define CPUP_ABORT_UPDATE	0x06
#define CPUP_TRIGGER_UPDATE	0x08
#define CPUP_GET_PROGRESS	0x0a
#define CPUP_START_UPDATE	0x0c
#define CPUP_EXEC_COMMAND	0x0e
#define CPUP_GET_RTC		0x10
#define CPUP_SET_RTC		0x12
#define CPUP_GET_SERIAL_ID	0x14
#define CPUP_ANSWER		1	/* added to a request's code */
#define CPUP_CODES		0x16
#define CPUP_ANY		0xffffffff	/* the code of the handler of all the others */

#define CPUP_KEY_WORDS		5	/* the activation key CPUP_SET_RTC may carry */

/* the records the handlers get: all start with the two IDs of the message */
struct cpup_request {
	u_int32_t id[2];
};

/* a request with one word (a context, a command, flags), or an answer's error */
struct cpup_word {
	u_int32_t id[2];
	u_int32_t word;
};

struct cpup_version {
	u_int32_t id[2];
	u_int32_t error;
	u_int32_t protocol_version;
	u_int32_t package_version;
	u_int32_t board_version;
	u_int32_t additional[2];	/* 0 in an answer without them */
};

struct cpup_enter_update {
	u_int32_t id[2];
	u_int32_t reserved;
	u_int32_t package_size;
	u_int32_t options;		/* 0 in a request without them */
};

struct cpup_update_context {
	u_int32_t id[2];
	u_int32_t error;
	u_int32_t context;
};

struct cpup_package {
	u_int32_t id[2];
	u_int32_t context;
	u_int32_t offset;
	u_int32_t size;
	void *bytes;
};

struct cpup_progress {
	u_int32_t id[2];
	u_int32_t error;
	u_int32_t progress[3];
};

struct cpup_rtc {
	u_int32_t id[2];
	u_int32_t error;
	u_int32_t rtc;
	u_int32_t reserved;
};

#define CPUP_RTC_PHYSICAL	1	/* cpup_set_rtc's flags, and CPUP_GET_RTC's word */
#define CPUP_RTC_KEY		2	/* the activation key follows */

struct cpup_set_rtc {
	u_int32_t id[2];
	u_int32_t flags;
	u_int32_t rtc;
	u_int32_t reserved;
	u_int32_t key[CPUP_KEY_WORDS];	/* 0 in a request without it */
};

struct cpup_serial_id {
	u_int32_t id[2];
	u_int32_t size;
	void *bytes;
};

/* a message no handler is set for */
struct cpup_message {
	unsigned int code;
	u_int32_t id[2];
	u_int32_t *body;
	size_t size;
};

protocol_handler_t cpup_get_handler(unsigned int code);
bool cpup_fits(size_t size, size_t used);
void cpup_term(void);
protocol_handler_t cpup_set_handler(unsigned int code, protocol_handler_t handler);
int cpup_send(int handle, int destination, int code, u_int32_t id_first,
    u_int32_t id_second, const void *body, int size);
int cpup_init(void);
int cpup_send_word(int handle, int destination, u_int32_t word, int code,
    u_int32_t id_first, u_int32_t id_second);
int cpup_send_serial_id(int handle, u_int32_t id_first, u_int32_t id_second, size_t size,
    const void *bytes);
int cpup_send_set_rtc(int handle, u_int32_t id_first, u_int32_t id_second, u_int32_t flags,
    u_int32_t rtc, u_int32_t reserved);
int cpup_send_rtc(int handle, u_int32_t id_first, u_int32_t id_second, u_int32_t error,
    u_int32_t rtc, u_int32_t reserved);
int cpup_send_progress(int handle, u_int32_t id_first, u_int32_t id_second, u_int32_t error,
    u_int32_t progress, u_int32_t progress_second, u_int32_t progress_third);
int cpup_send_version(int handle, u_int32_t id_first, u_int32_t id_second, u_int32_t error,
    u_int32_t protocol_version, u_int32_t package_version, u_int32_t board_version,
    u_int32_t additional, u_int32_t additional_second);
int cpup_send_words(int handle, int destination, u_int32_t first, u_int32_t second,
    u_int8_t code, u_int32_t id_first, u_int32_t id_second);
int cpup_send_package(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t context, u_int32_t offset, size_t size, const void *bytes);
int cpup_receive_message(int handle, unsigned int code, u_int32_t id_first,
    u_int32_t id_second, u_int32_t *body, size_t size);

#endif /* CPUP_H */
