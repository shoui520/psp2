/*
 * The protocol of the CP's power board (0x4000; no name of Sony's is known): the parameters
 * of the battery the CP stands in for, listed, read and set, the emulation switched, and
 * the supplies' measures. A request has an even code, its answer the code after it.
 */

#ifndef POWERP_H
#define POWERP_H

#include <sys/types.h>

#include "protocol.h"

#define POWERP_PROTOCOL		0x4000

/* the requests; an answer's first word is its error, 0 for none */
#define POWERP_LIST_PARAMETERS	0x00	/* the parameters' names and limits */
#define POWERP_GET_MEASURES	0x02	/* the supplies' measures, 16 bits each */
#define POWERP_GET_PARAMETERS	0x04	/* the values of the parameters asked for */
#define POWERP_SET_PARAMETERS	0x06	/* pairs of a parameter and its value */
#define POWERP_SET_EMULATION	0x08	/* the battery's emulation on or off */
#define POWERP_SET_ALL_PARAMETERS 0x0a	/* as POWERP_SET_PARAMETERS, the kept ones too */
#define POWERP_GET_EMULATION	0x0c
#define POWERP_SET_MODE		0x0e	/* the emulated battery's mode */
#define POWERP_GET_MODE		0x10
#define POWERP_GET_MEASURE_STATES 0x12	/* the measures, each with its state */
#define POWERP_ANSWER		1	/* added to a request's code */
#define POWERP_CODES		0x14
#define POWERP_ANY		0xffffffff	/* the code of the handler of all the others */

/* the answers' errors */
#define POWERP_ERROR_NOT_READY	0x4001
#define POWERP_ERROR_BUSY	0x4002
#define POWERP_ERROR_LOCKED	0x4003

/* the records the handlers get: all start with the two IDs of the message */
struct powerp_request {
	u_int32_t id[2];
};

/* a request's word, or an answer's error */
struct powerp_word {
	u_int32_t id[2];
	u_int32_t word;
};

/* an answer with one value */
struct powerp_value {
	u_int32_t id[2];
	u_int32_t error;
	u_int32_t value;
};

/* a request that lists parameters, or pairs of a parameter and its value */
struct powerp_array {
	u_int32_t id[2];
	u_int32_t count;
	void *entries;
};

/* an answer that lists values, pairs or measures */
struct powerp_answer_array {
	u_int32_t id[2];
	u_int32_t error;
	u_int32_t count;
	void *entries;
};

/* POWERP_LIST_PARAMETERS's answer: each entry starts with its own size */
struct powerp_list {
	u_int32_t id[2];
	u_int32_t error;
	u_int32_t count;
	u_int32_t version;
	void *entries;
};

/* a message no handler is set for */
struct powerp_message {
	unsigned int code;
	u_int32_t id[2];
	u_int32_t *body;
	size_t size;
};

protocol_handler_t powerp_get_handler(unsigned int code);
bool powerp_fits(size_t size, size_t used);
void powerp_term(void);
protocol_handler_t powerp_set_handler(unsigned int code, protocol_handler_t handler);
int powerp_send(int handle, int destination, int code, u_int32_t id_first,
    u_int32_t id_second, const void *body, int size);
int powerp_init(void);
int powerp_send_words(int handle, int destination, u_int32_t first, u_int32_t second,
    u_int8_t code, u_int32_t id_first, u_int32_t id_second);
int powerp_send_word(int handle, int destination, u_int32_t word, int code,
    u_int32_t id_first, u_int32_t id_second);
int powerp_send_get_parameters(int handle, u_int32_t id_first, u_int32_t id_second,
    const void *parameters, int count);
int powerp_send_list(int handle, u_int32_t id_first, u_int32_t id_second, u_int32_t error,
    u_int32_t version, u_int32_t count, const void *entries, size_t size);
int powerp_send_measure_states(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t error, const void *states, int count);
int powerp_send_set_parameters(int handle, u_int32_t id_first, u_int32_t id_second,
    const void *pairs, unsigned int count, bool all);
int powerp_send_parameters(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t error, const void *pairs, int count);
int powerp_send_measures(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t error, const void *measures, int count);
int powerp_receive_message(int handle, unsigned int code, u_int32_t id_first,
    u_int32_t id_second, u_int32_t *body, size_t size);

#endif /* POWERP_H */
