/*
 * sigprocmask(): reads and changes the mask of blocked signals.
 */

#include <signal.h>
#include <sysdep.h>

int
sigprocmask(int how, const sigset_t *set, sigset_t *oset)
{

	return INLINE_SYSCALL(rt_sigprocmask, 4, how, set, oset, _NSIG / 8);
}
