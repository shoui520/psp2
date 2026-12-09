/*
 * fgetspent_r(): the next entry of a shadow password file read from a stream into the caller's
 * buffer. Empty lines and comments are passed over; the line is cut into its fields where
 * it lies. Returns 0, or the error also left in errno: ENOENT at the end of the file,
 * ERANGE for a line longer than the buffer.
 */

#define _GNU_SOURCE

#include <sys/types.h>

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "reentrant.h"
#include "local.h"

#include "sys/shadow.h"

int
fgetspent_r(FILE *stream, struct spwd *spbuf, char *buf, size_t buflen,
    struct spwd **spbufp)
{
	static char *field;
	static char *last;
	char *p;
	char ch;
	int c;

	if (spbuf == NULL || stream == NULL || buf == NULL) {
		errno = EINVAL;
		*spbufp = NULL;
		return errno;
	}

	FLOCKFILE(stream);

	do {
		p = buf;
		c = 0;
		do {
			if (--buflen == 0 || (c = fgetc(stream)) == EOF) {
				errno = (c == EOF) ? ENOENT : ERANGE;
				*spbufp = NULL;
				FUNLOCKFILE(stream);
				return errno;
			}
			ch = c;
			*p++ = ch;
		} while (ch != '\n');
		p[-1] = '\0';
		field = buf + strspn(buf, " \t");
	} while (*field == '\0' || *field == '#');

	last = NULL;
	field = strtok_r(field, ":", &last);
	spbuf->sp_namp = field;
	field = strtok_r(NULL, ":", &last);
	spbuf->sp_pwdp = field;
	field = strtok_r(NULL, ":", &last);
	spbuf->sp_lstchg = strtol(field, NULL, 10);
	field = strtok_r(NULL, ":", &last);
	spbuf->sp_min = strtol(field, NULL, 10);
	field = strtok_r(NULL, ":", &last);
	spbuf->sp_max = strtol(field, NULL, 10);
	field = strtok_r(NULL, ":", &last);
	spbuf->sp_warn = strtol(field, NULL, 10);
	field = strtok_r(NULL, ":", &last);
	spbuf->sp_inact = strtol(field, NULL, 10);
	field = strtok_r(NULL, ":", &last);
	spbuf->sp_expire = strtol(field, NULL, 10);
	/* the last field runs to the line's end: no delimiter but the end itself */
	field = strtok_r(NULL, "\0", &last);
	spbuf->sp_flag = strtol(field, NULL, 10);

	*spbufp = spbuf;
	FUNLOCKFILE(stream);
	return 0;
}
