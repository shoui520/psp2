/*
 * The lock of the utmp file: a record lock on the whole file, waited for one second at
 * most. The wait is ended by the alarm, whose handler and time the lock keeps to put
 * back. The steps are those the GNU C library's utmp file code has as macros.
 */

#include <sys/types.h>

#include <fcntl.h>
#include <signal.h>
#include <string.h>
#include <unistd.h>

#define UTMP_LOCK_TIMEOUT	1	/* seconds */

int	utmp_lock_file(int, int) __attribute__((__visibility__("hidden")));
int	utmp_unlock_file(int) __attribute__((__visibility__("hidden")));

static void	timeout_handler(int);

/* the alarm's action while the lock is waited for, the one it had, and the lock asked */
struct sigaction utmp_lock_action;
struct flock utmp_lock_request;
struct sigaction utmp_lock_old_action;

/*
 * Lock the file for reading or writing (F_RDLCK, F_WRLCK). Returns 0, or -1 when the
 * lock was not had in time: the alarm is then as it was.
 */
int
utmp_lock_file(int fd, int type)
{
	unsigned int old_timeout;

	old_timeout = alarm(0);

	utmp_lock_action.sa_handler = timeout_handler;
	sigemptyset(&utmp_lock_action.sa_mask);
	utmp_lock_action.sa_flags = 0;
	sigaction(SIGALRM, &utmp_lock_action, &utmp_lock_old_action);

	alarm(UTMP_LOCK_TIMEOUT);

	memset(&utmp_lock_request, 0, sizeof(utmp_lock_request));
	utmp_lock_request.l_type = type;
	utmp_lock_request.l_start = 0;
	utmp_lock_request.l_whence = SEEK_SET;
	if (fcntl(fd, F_SETLKW, &utmp_lock_request) < 0) {
		alarm(0);
		sigaction(SIGALRM, &utmp_lock_old_action, NULL);
		if (old_timeout != 0)
			alarm(old_timeout);
		return -1;
	}
	return 0;
}

/*
 * Unlock the file and give the alarm its action back.
 */
int
utmp_unlock_file(int fd)
{

	alarm(0);
	sigaction(SIGALRM, &utmp_lock_old_action, NULL);

	memset(&utmp_lock_request, 0, sizeof(utmp_lock_request));
	utmp_lock_request.l_start = 0;
	utmp_lock_request.l_whence = SEEK_SET;
	utmp_lock_request.l_type = F_UNLCK;
	if (fcntl(fd, F_SETLKW, &utmp_lock_request) == -1)
		return -1;
	return 0;
}

static void
timeout_handler(int signum)
{
}
