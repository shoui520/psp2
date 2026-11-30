/*
 * putpwent(): a password entry written to a stream as a line of its file. Returns 0, or -1
 * when the line could not be written whole; without an entry or a stream, -1 with EINVAL.
 */

#define _GNU_SOURCE

#include "namespace.h"

#include <sys/types.h>

#include <errno.h>
#include <pwd.h>
#include <stdio.h>

#include "reentrant.h"
#include "local.h"

int
putpwent(const struct passwd *pw, FILE *stream)
{

	if (pw == NULL || stream == NULL) {
		errno = EINVAL;
		return -1;
	}

	FLOCKFILE(stream);

	if (fprintf(stream, "%s", pw->pw_name) < 0) {
		FUNLOCKFILE(stream);
		return -1;
	}

	do {
		if (pw->pw_passwd != NULL) {
			if (fprintf(stream, ":%s", pw->pw_passwd) < 0)
				break;
		} else if (fputc(':', stream) == EOF) {
			break;
		}
		if (pw->pw_uid != (uid_t)-1) {
			if (fprintf(stream, ":%u", pw->pw_uid) < 0)
				break;
		} else if (fputc(':', stream) == EOF) {
			break;
		}
		if (pw->pw_gid != (gid_t)-1) {
			if (fprintf(stream, ":%u", pw->pw_gid) < 0)
				break;
		} else if (fputc(':', stream) == EOF) {
			break;
		}
		if (pw->pw_gecos != NULL) {
			if (fprintf(stream, ":%s", pw->pw_gecos) < 0)
				break;
		} else if (fputc(':', stream) == EOF) {
			break;
		}
		if (pw->pw_dir != NULL) {
			if (fprintf(stream, ":%s", pw->pw_dir) < 0)
				break;
		} else if (fputc(':', stream) == EOF) {
			break;
		}
		if (pw->pw_shell != NULL) {
			if (fprintf(stream, ":%s", pw->pw_shell) < 0)
				break;
		}

		if (fputc('\n', stream) == EOF)
			break;

		FUNLOCKFILE(stream);
		return 0;
	} while (0);

	/* a line that failed is ended where it is */
	fputc('\n', stream);
	FUNLOCKFILE(stream);
	return -1;
}
