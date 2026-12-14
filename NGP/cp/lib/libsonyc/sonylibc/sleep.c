/*
 * sleep(): the process sleeps for a number of seconds, or until a signal. The kernel's
 * nanosleep() is woken by SIGCHLD also where the signal is ignored: while it is ignored
 * and not blocked, it is blocked for the time of the sleep. Returns the seconds left,
 * rounded. The steps are those of the GNU C library's sleep() for Linux.
 */

#include <sys/types.h>

#include <errno.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>

unsigned int	sleep(unsigned int) __attribute__((__weak__));
/* NetBSD's sources in the library call it by its internal name */
__strong_alias(_sleep,sleep)

unsigned int
sleep(unsigned int seconds)
{
	struct timespec ts = { (time_t)seconds, 0 };
	struct sigaction oact;
	sigset_t set;
	sigset_t oset;
	unsigned int result;

	if (seconds == 0)
		return 0;

	if (sigprocmask(SIG_BLOCK, NULL, &oset) != 0)
		return -1;

	if (sigaction(SIGCHLD, NULL, &oact) < 0) {
		/* the error number is kept over nothing, as in the library */
		errno = errno;
		return -1;
	}

	if (!sigismember(&oset, SIGCHLD) && oact.sa_handler == SIG_IGN) {
		if (sigemptyset(&set) < 0 || sigaddset(&set, SIGCHLD) < 0 ||
		    sigprocmask(SIG_BLOCK, &set, &oset) != 0)
			return -1;

		result = nanosleep(&ts, &ts);

		errno = errno;
		sigprocmask(SIG_SETMASK, &oset, NULL);
	} else {
		result = nanosleep(&ts, &ts);
	}

	if (result != 0)
		result = (unsigned int)ts.tv_sec + (ts.tv_nsec >= 500000000L);

	return result;
}
