/*
 * seteuid(): the effective user ID alone, by setresuid().
 */

#include <sys/types.h>

#include <errno.h>
#include <unistd.h>

#include "sys/syscall.h"

int
seteuid(uid_t uid)
{

	if (uid == (uid_t)-1) {
		errno = EINVAL;
		return -1;
	}

	return __syscall_setresuid((uid_t)-1, uid, (uid_t)-1);
}
