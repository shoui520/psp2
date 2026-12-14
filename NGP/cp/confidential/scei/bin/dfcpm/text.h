/*
 * Text taken apart: where a transport connects, as the command line names it, the
 * numbers in it, and line ends changed from one convention to another.
 */

#ifndef TEXT_H
#define TEXT_H

#include <sys/types.h>

#include "transport.h"

#define TEXT_NAME_ROOM		64
#define TEXT_CR_LF		0x0d0a	/* a line end of two characters */

typedef int (*text_transport_entry_t)(const struct transport **transport,
    const struct transport_host *manager);

/* "tcp:host:port", "uart:device", "usb" or "sdio:device" */
struct text_transport {
	int kind;
	char name[TEXT_NAME_ROOM];
	int port;
	text_transport_entry_t entry;
};

/* text and its line end: a character, or TEXT_CR_LF */
struct text_lines {
	u_int8_t *bytes;
	size_t size;
	unsigned int line_end;
};

int text_parse_transport(char *text, struct text_transport *transport);
int text_convert_lines(struct text_lines *in, struct text_lines *out, size_t *taken);
const char *text_number(const char *text, int *number);
int text_is_number(const char *text);
const char *text_after_second_colon(const char *text);
int text_parse_host(const char *text, char *host, int room, int *port, int *number,
    int port_base);

#endif /* TEXT_H */
