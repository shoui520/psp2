/*
 * mkfifo(): a FIFO is the special file mknod() makes for S_IFIFO.
 */

#include <sys/types.h>
#include <sys/stat.h>

#include <sysdep.h>

int
mkfifo(const char *path, mode_t mode)
{

	return INLINE_SYSCALL(mknod, 3, path, mode | S_IFIFO, 0);
}
