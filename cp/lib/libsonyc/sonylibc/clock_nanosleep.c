/*
 * clock_nanosleep(): a sleep on one of the kernel's clocks. The error is the value
 * returned; errno is left as it was.
 */

#include <sys/time.h>

#include <time.h>
#include <sysdep.h>

int slibc_clock_nanosleep(clockid_t, int, const struct timespec *, struct timespec *);

__weak_alias(clock_nanosleep,slibc_clock_nanosleep)

int
slibc_clock_nanosleep(clockid_t clock_id, int flags, const struct timespec *rqtp,
    struct timespec *rmtp)
{
	int saved_errno = errno;
	int error;

	error = INLINE_SYSCALL(clock_nanosleep, 4, clock_id, flags, rqtp, rmtp);
	if (error != 0) {
		error = errno;
		errno = saved_errno;
	}
	return error;
}
