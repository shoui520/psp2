/*
 * getpriority(): the kernel answers with 20 minus the nice value, so that no priority
 * looks like an error.
 */

#include <sys/resource.h>

#include <sysdep.h>

#define PZERO	20

int
getpriority(int which, id_t who)
{
	int res;

	res = INLINE_SYSCALL(getpriority, 2, which, who);
	if (res >= 0)
		res = PZERO - res;

	return res;
}
