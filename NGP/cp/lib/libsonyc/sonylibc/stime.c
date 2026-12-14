/*
 * stime(): the system's time set to a number of seconds, by settimeofday().
 */

#include <sys/time.h>

#include <errno.h>
#include <stddef.h>
#include <time.h>

int
stime(const time_t *when)
{
	struct timeval tv;

	if (when == NULL) {
		errno = EFAULT;
		return -1;
	}

	tv.tv_sec = *when;
	tv.tv_usec = 0;
	return settimeofday(&tv, NULL);
}
