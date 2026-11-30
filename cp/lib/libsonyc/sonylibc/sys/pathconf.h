/*
 * What pathconf() and fpathconf() answer on Linux: the kernel's limits (<linux/limits.h>,
 * whose names the library's own <limits.h> gives other values) and those of the second extended
 * file system.
 */
#ifndef _SONYLIBC_SYS_PATHCONF_H_
#define _SONYLIBC_SYS_PATHCONF_H_

#include <errno.h>
#include <unistd.h>

#define __KERNEL_STRICT_NAMES
#include <linux/types.h>
#include <asm/statfs.h>
#include <linux/magic.h>

#define LINUX_LINK_MAX		127	/* links to a file */
#define LINUX_MAX_CANON		255	/* a terminal's canonical input line */
#define LINUX_MAX_INPUT		255	/* a terminal's input queue */
#define LINUX_NAME_MAX		255	/* a file name */
#define LINUX_PATH_MAX		4096	/* a path, its end included */
#define LINUX_PIPE_BUF		4096	/* an atomic write to a pipe */
#define LINUX_VDISABLE		0	/* the character that turns a terminal key off */

#define EXT2_LINK_MAX		32000	/* links to a file there */

#define FILESIZEBITS_DEFAULT	32	/* bits of a file's size */
#define FILESIZEBITS_EXT2	64

#endif /* _SONYLIBC_SYS_PATHCONF_H_ */
