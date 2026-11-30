/*
 * vdprintf(), dprintf(): a formatted text written to a file descriptor. The text is made
 * whole in new memory first, then written with one write(). Returns what write() returns,
 * or -1 when the text could not be made.
 */

#define _GNU_SOURCE

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int
vdprintf(int fd, const char *format, va_list ap)
{
	char *text;
	int len;

	len = vasprintf(&text, format, ap);
	if (len != -1) {
		len = write(fd, text, len);
		free(text);
	}
	return len;
}

int
dprintf(int fd, const char *format, ...)
{
	va_list ap;
	char *text;
	int len;

	va_start(ap, format);
	len = vasprintf(&text, format, ap);
	if (len != -1) {
		len = write(fd, text, len);
		free(text);
	}
	return len;
}
