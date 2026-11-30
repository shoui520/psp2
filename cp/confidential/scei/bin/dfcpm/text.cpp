/*
 * Text taken apart.
 */

#include <string.h>

#include "text.h"

int tcp_entry(const struct transport **transport, const struct transport_host *manager);
int usb_entry(const struct transport **transport, const struct transport_host *manager);
int sdio_entry(const struct transport **transport, const struct transport_host *manager);
int serial_entry(const struct transport **transport, const struct transport_host *manager);

static inline const int &
smaller(const int &first, const int &second)
{
	return first <= second ? first : second;
}

/*
 * Where a transport connects: TCP keeps the host and port it had unless the text names
 * them. -1 for a transport that is not known, 0 otherwise (and for text that is too
 * long, which changes nothing).
 */
int
text_parse_transport(char *text, struct text_transport *transport)
{
	int length;
	int result;

	if (text == NULL || transport == NULL)
		return 0;
	length = 0;
	if (text[0] != '\0') {
		unsigned int count = 0;

		do {
			count++;
		} while (text[count] != '\0' && count <= TEXT_NAME_ROOM - 1);
		length = count;
		if (count > TEXT_NAME_ROOM - 1)
			return 0;
	}
	if (strncmp(text, "tcp", 3) == 0) {
		transport->kind = TRANSPORT_TCP;
		transport->entry = tcp_entry;
		if (text[3] == ':' && text[4] != '\0')
			text_parse_host(text + 4, transport->name, TEXT_NAME_ROOM,
			    &transport->port, NULL, transport->port);
		return 0;
	}
	if (strncmp(text, "uart", 4) == 0) {
		transport->entry = serial_entry;
		transport->port = 0;
		transport->kind = TRANSPORT_SERIAL;
		memset(transport->name, 0, sizeof(transport->name));
		if (length > 5 && text[4] == ':' && text[5] != '\0') {
			int size = smaller(length - 5, TEXT_NAME_ROOM - 1);

			if ((unsigned int)size - 1 <= TEXT_NAME_ROOM - 1)
				memcpy(transport->name, text + 5, size);
		}
		return 0;
	}
	if (strncmp(text, "usb", 3) == 0) {
		result = 0;
		transport->kind = TRANSPORT_USB;
		transport->entry = usb_entry;
		transport->port = 0;
		transport->name[0] = '\0';
	} else if (strncmp(text, "sdio", 4) == 0) {
		transport->kind = TRANSPORT_SDIO;
		transport->entry = sdio_entry;
		if (text[4] == ':' && text[5] != '\0')
			memcpy(transport->name, text + 5, smaller(length - 4, TEXT_NAME_ROOM));
		else
			transport->name[0] = '\0';
		result = 0;
		transport->port = 0;
	} else {
		result = -1;
		transport->entry = NULL;
		transport->kind = 0;
		transport->name[0] = '\0';
		transport->port = 0;
	}
	return result;
}

/*
 * Text copied with its line ends changed to the output's: the bytes written, -1 when
 * they do not fit; `taken' gets what was read of the input.
 */
int
text_convert_lines(struct text_lines *in, struct text_lines *out, size_t *taken)
{
	u_int8_t *from = in->bytes;
	u_int8_t *to = out->bytes;
	size_t left = in->size;
	size_t i;

	if (in->line_end == TEXT_CR_LF) {
		if (left != 0) {
			i = 0;
			for (;;) {
				u_int8_t byte;

				/* a CR is looked past only when a byte follows it */
				left--;
				byte = *from;
				if (left > i) {
					if (byte == '\r') {
						u_int8_t next = from[1];

						i++;
						from += 2;
						if (next != '\n')
							break;
						*to++ = out->line_end;
					} else {
						from++;
						*to++ = byte;
					}
				} else {
					if (byte == '\r')
						break;
					from++;
					*to++ = byte;
				}
				i++;
				if (to >= out->bytes + out->size)
					return -1;
				left = in->size;
				if (left <= i)
					break;
			}
		}
		*taken = left;
		return to - out->bytes;
	}
	if (out->line_end == TEXT_CR_LF) {
		for (i = 0; i < left; i++) {
			u_int8_t byte = *from++;

			if (byte == (u_int8_t)in->line_end) {
				*to = '\r';
				if (to + 1 >= out->bytes + out->size)
					return -1;
				to[1] = '\n';
				to += 2;
			} else {
				*to++ = byte;
			}
			if (to >= out->bytes + out->size)
				return -1;
			left = in->size;
		}
		*taken = left;
		return to - out->bytes;
	}
	if (out->size < left)
		return -1;
	for (i = 0; i < left; i++) {
		u_int8_t byte = *from++;

		if (byte == (u_int8_t)in->line_end)
			byte = out->line_end;
		*to++ = byte;
		left = in->size;
	}
	*taken = left;
	return in->size;
}

/* a decimal number read: the text after it and the character that ends it */
const char *
text_number(const char *text, int *number)
{
	int value = 0;
	char character = *text;

	while ((u_int8_t)(character - '0') <= 9) {
		value = (character - '0') + 10 * value;
		character = *++text;
	}
	*number = value;
	if (*text != '0')
		text++;
	return text;
}

/* whether text is a number: its first character is all that is looked at */
int
text_is_number(const char *text)
{
	size_t length = strlen(text);
	size_t i = 0;

	while (i++ != length) {
		if ((unsigned int)(u_int8_t)text[0] - '0' > 9)
			return 0;
	}
	return 1;
}

/* what follows the second colon: NULL when there is none or nothing follows it */
const char *
text_after_second_colon(const char *text)
{
	size_t length = strlen(text);
	int colons = 0;
	const char *rest;
	size_t i;

	for (i = 0; i != length; i++) {
		if (text[i] == ':')
			colons++;
		if (colons == 2)
			break;
	}
	if (i == length)
		return NULL;
	rest = &text[i + 1];
	if (strlen(rest) == 0)
		return NULL;
	return rest;
}

/*
 * "host:port" or "host/number" (the port is then `port_base' and the number), and a
 * second number after it when `number' is given: -1 when the host does not fit.
 */
__attribute__((noinline)) int
text_parse_host(const char *text, char *host, int room, int *port, int *number,
    int port_base)
{
	u_int8_t character;
	size_t length;

	host[0] = '\0';
	*port = port_base;
	if (number != NULL)
		*number = -1;
	if (text == NULL)
		return 0;
	character = *text;
	if (character == '\0')
		return 0;
	while (character != ':') {
		if (character == '/' || room <= 0)
			break;
		*host++ = character;
		character = *++text;
		room--;
		if (character == '\0')
			break;
	}
	if (room == 0)
		return -1;
	*host = '\0';
	if (*text == '\0')
		return 0;
	if (*text != '/')
		port_base = 0;
	if (text[1] == ':') {
		text += 2;
	} else {
		int value;

		text = text_number(text + 1, &value);
		*port = port_base + value;
	}
	if (*text == '\0' || number == NULL)
		return 0;
	length = strlen(text);
	if ((u_int8_t)(*text - '0') <= 9) {
		int value = 0;

		do {
			value = (*text - '0') + 10 * value;
			text++;
		} while ((u_int8_t)(*text - '0') <= 9);
		*number = value;
	} else if (length == 0) {
		*number = 0;
	} else {
		*number = -1;
	}
	return 0;
}
