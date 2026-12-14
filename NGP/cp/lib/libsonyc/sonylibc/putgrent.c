/*
 * putgrent(): a group written to a stream as a line of its file. Returns 0, or -1
 * when the line could not be written whole; without an entry or a stream, -1 with EINVAL.
 */

#define _GNU_SOURCE

#include "namespace.h"

#include <sys/types.h>

#include <errno.h>
#include <grp.h>
#include <stdio.h>

#include "reentrant.h"
#include "local.h"

int
putgrent(const struct group *grp, FILE *stream)
{
	int written;
	int i;

	if (grp == NULL || stream == NULL) {
		errno = EINVAL;
		return -1;
	}

	FLOCKFILE(stream);

	do {
		if (fprintf(stream, "%s", grp->gr_name) < 0)
			break;
		if (grp->gr_passwd != NULL) {
			if (fprintf(stream, ":%s", grp->gr_passwd) < 0)
				break;
		} else if (fprintf(stream, ":%s", "") < 0) {
			break;
		}
		if (fprintf(stream, ":%d", grp->gr_gid) < 0)
			break;

		/* the members: the first after a colon, the others after commas */
		written = 0;
		if (grp->gr_mem != NULL) {
			for (i = 0; grp->gr_mem[i] != NULL; i++) {
				written = fprintf(stream, i == 0 ? ":%s" : ",%s",
				    grp->gr_mem[i]);
				if (written < 0)
					break;
			}
		}
		if (written < 0)
			break;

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
