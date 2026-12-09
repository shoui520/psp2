/*
 * setegid(): the effective group ID alone, by setresgid().
 */

#include <sys/types.h>

#include <errno.h>
#include <unistd.h>

#include "sys/syscall.h"

int
setegid(gid_t gid)
{

	if (gid == (gid_t)-1) {
		errno = EINVAL;
		return -1;
	}

	return __syscall_setresgid((gid_t)-1, gid, (gid_t)-1);
}
