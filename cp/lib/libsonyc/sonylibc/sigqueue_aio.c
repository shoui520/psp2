/*
 * sigqueue_aio(): sigqueue() for the completion of asynchronous input and output.
 */

#include <sys/types.h>

#include <signal.h>
#include <string.h>
#include <unistd.h>
#include <sysdep.h>

int sigqueue_aio(pid_t, int, const union sigval);

int
sigqueue_aio(pid_t pid, int sig, const union sigval value)
{
	siginfo_t info;

	/* nothing of the stack goes to the other process */
	memset(&info, 0, sizeof(info));

	info.si_signo = sig;
	info.si_code = SI_ASYNCIO;
	info.si_pid = getpid();
	info.si_uid = getuid();
	info.si_sigval = value;

	return INLINE_SYSCALL(rt_sigqueueinfo, 3, pid, sig, &info);
}
