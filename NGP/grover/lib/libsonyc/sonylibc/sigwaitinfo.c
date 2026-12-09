/*
 * sigwaitinfo(): waits for one of a set of signals; a cancellation point.
 */

#include <signal.h>
#include <time.h>

#include "sys/cancel.h"

int
sigwaitinfo(const sigset_t *set, siginfo_t *info)
{
	int result;
	int oldtype;

	LIBC_CANCEL_ASYNC(oldtype);
	result = sigtimedwait(set, info, NULL);
	LIBC_CANCEL_RESET(oldtype);
	return result;
}
