/*
 * putspent(): a shadow password entry written to a stream as a line of its file. Returns 0,
 * or -1 when the line could not be written whole; without an entry or a stream, -1 with
 * EINVAL.
 */

#define _GNU_SOURCE

#include "namespace.h"

#include <sys/types.h>

#include <errno.h>
#include <stdio.h>

#include "reentrant.h"
#include "local.h"

#include "sys/shadow.h"

int
putspent(const struct spwd *sp, FILE *stream)
{

	if (sp == NULL || stream == NULL) {
		errno = EINVAL;
		return -1;
	}

	FLOCKFILE(stream);

	do {
		if (fprintf(stream, "%s:", sp->sp_namp) < 0)
			break;
		if (sp->sp_pwdp != NULL) {
			if (fprintf(stream, "%s:", sp->sp_pwdp) < 0)
				break;
		} else if (fprintf(stream, "%s:", "") < 0) {
			break;
		}
		if (sp->sp_lstchg != -1) {
			if (fprintf(stream, "%ld:", sp->sp_lstchg) < 0)
				break;
		} else if (fputc(':', stream) == EOF) {
			break;
		}
		if (sp->sp_min != -1) {
			if (fprintf(stream, "%ld:", sp->sp_min) < 0)
				break;
		} else if (fputc(':', stream) == EOF) {
			break;
		}
		if (sp->sp_max != -1) {
			if (fprintf(stream, "%ld:", sp->sp_max) < 0)
				break;
		} else if (fputc(':', stream) == EOF) {
			break;
		}
		if (sp->sp_warn != -1) {
			if (fprintf(stream, "%ld:", sp->sp_warn) < 0)
				break;
		} else if (fputc(':', stream) == EOF) {
			break;
		}
		if (sp->sp_inact != -1) {
			if (fprintf(stream, "%ld:", sp->sp_inact) < 0)
				break;
		} else if (fputc(':', stream) == EOF) {
			break;
		}
		if (sp->sp_expire != -1) {
			if (fprintf(stream, "%ld:", sp->sp_expire) < 0)
				break;
		} else if (fputc(':', stream) == EOF) {
			break;
		}
		if (sp->sp_flag != (unsigned long)-1) {
			if (fprintf(stream, "%ld", sp->sp_flag) < 0)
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
