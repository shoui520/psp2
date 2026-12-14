/*
 * sigpending(): the signals that are blocked and waiting.
 */

#include <signal.h>
#include <sysdep.h>

int
sigpending(sigset_t *set)
{

	return INLINE_SYSCALL(rt_sigpending, 2, set, _NSIG / 8);
}
