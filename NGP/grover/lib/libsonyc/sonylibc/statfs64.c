/*
 * statfs64(): a file system's status with 64-bit counts. The kernel is told the size of
 * the structure.
 */

#include <sys/types.h>

#include <sysdep.h>

#define __KERNEL_STRICT_NAMES
#include <linux/types.h>
#include <asm/statfs.h>

int statfs64(const char *, struct statfs64 *);

int
statfs64(const char *path, struct statfs64 *buf)
{

	return INLINE_SYSCALL(statfs64, 3, path, sizeof(*buf), buf);
}
