/*
 * sigemptyset(): clear all signals from a signal set.
 */

#include <errno.h>
#include <signal.h>
#include <stddef.h>

#undef sigemptyset

int
sigemptyset(sigset_t *set)
{
	if (set == NULL) {
		errno = EINVAL;
		return -1;
	}
	__sigemptyset(set);
	return 0;
}
