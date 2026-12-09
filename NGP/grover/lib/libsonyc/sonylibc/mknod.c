/*
 * mknod(): a special file.
 */

#include <sys/types.h>
#include <sys/stat.h>

#include <sysdep.h>

int
mknod(const char *path, mode_t mode, dev_t dev)
{

	return INLINE_SYSCALL(mknod, 3, path, mode, dev);
}
