/*
 * usleep(): the process sleeps for a number of microseconds, or until a signal.
 */

#include <sys/types.h>

#include <time.h>
#include <unistd.h>

int	usleep(useconds_t) __attribute__((__weak__));
/* NetBSD's sources in the library call it by its internal name */
__strong_alias(_usleep,usleep)

int
usleep(useconds_t useconds)
{
	const struct timespec ts = {
		(time_t)(useconds / 1000000),
		(long)(useconds % 1000000) * 1000
	};

	return nanosleep(&ts, NULL);
}
