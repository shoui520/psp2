/*
 * sigsuspend(): waits for a signal with another mask of blocked signals.
 */

#include <signal.h>
#include <sysdep.h>

int
sigsuspend(const sigset_t *set)
{

	return INLINE_SYSCALL(rt_sigsuspend, 2, set, _NSIG / 8);
}
