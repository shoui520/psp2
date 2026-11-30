/*
 * STSMP, the target's status on the Vita's serial DECI link: its boot parameters, named
 * values, and its status word.
 */

#ifndef STSMP_H
#define STSMP_H

#include <sys/types.h>

#include "protocol.h"

#define STSMP_PROTOCOL		0x10002000

/* message types, and their codes */
#define STSMP_WORD		0	/* a message of one word, code 0 */
#define STSMP_WORD_CODE		0
#define STSMP_BOOT_PARAM	5
#define STSMP_BOOT_PARAM_SET	4
#define STSMP_TARGET_STATUS	6
#define STSMP_TARGET_STATUS_SET	2
#define STSMP_TYPES		7
#define STSMP_CODES		10
#define STSMP_ANY		0xffffffff	/* the code of the handler of all the others */

/* the types of a parameter's value, in its word's upper half over the value's size */
#define STSMP_VALUE_INTEGER	0x0000
#define STSMP_VALUE_BYTES	0x0001
#define STSMP_VALUE_STRING	0x0002
#define STSMP_VALUE_NONE	0x00ff

#define STSMP_NAME_MAX		1023

/* the records the handlers get; id: the request's, sent back with its answer */
struct stsmp_word {
	u_int32_t id[2];
	u_int32_t word;
};

struct stsmp_target_status {
	u_int32_t id[2];
	u_int32_t status;
};

/*
 * Parameters, one after the other: each its size, its name's size with the NUL, the name
 * padded to words (the last one cleared first), the value's type and size, the value.
 */
struct stsmp_parameters {
	u_int32_t id[2];
	u_int32_t count;
	size_t size;
	u_int32_t *parameters;
};

/* a message no handler is set for */
struct stsmp_message {
	unsigned int type;
	unsigned int code;
	u_int32_t id[2];
	u_int32_t *body;
	size_t size;
};

protocol_handler_t stsmp_get_handler(unsigned int type, unsigned int code);
bool stsmp_fits(size_t size, size_t used);
void stsmp_term(void);
protocol_handler_t stsmp_set_handler(unsigned int type, unsigned int code,
    protocol_handler_t handler);
u_int32_t *stsmp_put_count(u_int32_t *body, u_int32_t count);
u_int32_t *stsmp_put_value_word(u_int32_t *parameter, size_t name_size, int size, int type);
size_t stsmp_put_name(u_int32_t *parameter, const char *name);
int stsmp_make_message(u_int32_t *message, size_t room, int type, int code,
    u_int16_t upper, u_int32_t id_first, u_int32_t id_second, size_t size, const void *bytes);
int stsmp_init(void);
int stsmp_receive_message(int handle, unsigned int type, unsigned int code,
    u_int32_t id_first, u_int32_t id_second, u_int32_t *body, size_t size);
int stsmp_send(int handle, int destination, int type, int code, u_int32_t id_first,
    u_int32_t id_second, const void *body, size_t size, u_int8_t upper);
int stsmp_send_parameters(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t count, int size, const void *parameters);
int stsmp_send_words(int handle, int destination, u_int32_t first, u_int32_t second,
    u_int8_t type, u_int8_t code, u_int32_t id_first, u_int32_t id_second);
int stsmp_send_word(int handle, int destination, u_int32_t word, int type, u_int8_t code,
    u_int32_t id_first, u_int32_t id_second);
size_t stsmp_put_none(u_int32_t *parameter, const char *name);
size_t stsmp_put_string(u_int32_t *parameter, const char *name, const char *string);
size_t stsmp_put_integer(u_int32_t *parameter, const char *name, u_int32_t integer);
size_t stsmp_put_bytes(u_int32_t *parameter, const char *name, const void *bytes,
    size_t size);

#endif /* STSMP_H */
