/*
 * sigfillset(): add all signals to a signal set.
 */

#include <errno.h>
#include <signal.h>
#include <stddef.h>

#undef sigfillset

int
sigfillset(sigset_t *set)
{
	if (set == NULL) {
		errno = EINVAL;
		return -1;
	}
	__sigfillset(set);
	return 0;
}
