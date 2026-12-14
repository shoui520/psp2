/*
 * fgetpwent_r(): the next entry of a password file read from a stream into the caller's
 * buffer. Empty lines and comments are passed over; the line is cut into its fields where
 * it lies. Returns 0, or the error also left in errno: ENOENT at the end of the file,
 * ERANGE for a line longer than the buffer.
 */

#define _GNU_SOURCE

#include <sys/types.h>

#include <errno.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "reentrant.h"
#include "local.h"

int
fgetpwent_r(FILE *stream, struct passwd *pwbuf, char *buf, size_t buflen,
    struct passwd **pwbufp)
{
	static char *field;
	static char *last;
	char *p;
	char ch;
	int c;

	if (pwbuf == NULL || stream == NULL || buf == NULL) {
		errno = EINVAL;
		*pwbufp = NULL;
		return errno;
	}

	FLOCKFILE(stream);

	do {
		p = buf;
		c = 0;
		do {
			if (--buflen == 0 || (c = getc(stream)) == EOF) {
				errno = (c == EOF) ? ENOENT : ERANGE;
				*pwbufp = NULL;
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
	pwbuf->pw_name = field;
	field = strtok_r(NULL, ":", &last);
	pwbuf->pw_passwd = field;
	field = strtok_r(NULL, ":", &last);
	pwbuf->pw_uid = atoi(field);
	field = strtok_r(NULL, ":", &last);
	pwbuf->pw_gid = atoi(field);
	field = strtok_r(NULL, ":", &last);
	pwbuf->pw_gecos = field;
	field = strtok_r(NULL, ":", &last);
	pwbuf->pw_dir = field;
	/* the last field runs to the line's end: no delimiter but the end itself */
	field = strtok_r(NULL, "\0", &last);
	pwbuf->pw_shell = field;

	*pwbufp = pwbuf;
	FUNLOCKFILE(stream);
	return 0;
}
