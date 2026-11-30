/*
 * sigtimedwait(): waits for one of a set of signals, for a time at most; a cancellation
 * point.
 */

#include <signal.h>
#include <time.h>
#include <sysdep.h>

#include "sys/cancel.h"

int
sigtimedwait(const sigset_t *set, siginfo_t *info, const struct timespec *timeout)
{
	int result;
	int oldtype;

	LIBC_CANCEL_ASYNC(oldtype);
	result = INLINE_SYSCALL(rt_sigtimedwait, 4, set, info, timeout, _NSIG / 8);
	LIBC_CANCEL_RESET(oldtype);
	return result;
}
