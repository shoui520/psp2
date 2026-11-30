/*
 * fgetgrent_r(): the next entry of a group file read from a stream into the caller's
 * buffer. Empty lines and comments are passed over; the line is cut into its fields where
 * it lies. Returns 0, or the error also left in errno: ENOENT at the end of the file,
 * ERANGE for a line longer than the buffer.
 */

#define _GNU_SOURCE

#include <sys/types.h>

#include <errno.h>
#include <grp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "reentrant.h"
#include "local.h"

#define GROUP_MEMBERS_MAX	50

/* where a group's members are pointed to, the caller's group not having room */
char *group_members[GROUP_MEMBERS_MAX];

int
fgetgrent_r(FILE *stream, struct group *grbuf, char *buf, size_t buflen,
    struct group **grbufp)
{
	static char *field;
	static char *last;
	char *p;
	char ch;
	int c;
	int count;

	if (grbuf == NULL || stream == NULL || buf == NULL) {
		errno = EINVAL;
		*grbufp = NULL;
		return errno;
	}

	FLOCKFILE(stream);

	do {
		p = buf;
		c = 0;
		do {
			if (--buflen == 0 || (c = fgetc(stream)) == EOF) {
				errno = (c == EOF) ? ENOENT : ERANGE;
				*grbufp = NULL;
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
	grbuf->gr_name = field;
	field = strtok_r(NULL, ":", &last);
	grbuf->gr_passwd = field;
	field = strtok_r(NULL, ":", &last);
	grbuf->gr_gid = atoi(field);

	/*
	 * The members, in the one array the library has for them. The delimiters of the
	 * members after the first name the line's end too, which strtok_r() stops at anyway.
	 */
	grbuf->gr_mem = group_members;
	count = 0;
	field = strtok_r(NULL, ",", &last);
	grbuf->gr_mem[count++] = field;
	while (field != NULL) {
		field = strtok_r(NULL, ",\0", &last);
		grbuf->gr_mem[count++] = field;
	}
	grbuf->gr_mem[count] = NULL;

	*grbufp = grbuf;
	FUNLOCKFILE(stream);
	return 0;
}
