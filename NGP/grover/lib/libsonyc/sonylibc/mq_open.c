/*
 * mq_open(): opens a message queue. The kernel's names have no leading slash.
 */

#include <sys/types.h>

#include <fcntl.h>
#include <stdarg.h>
#include <stddef.h>
#include <sysdep.h>

#include "sys/mqueue.h"

mqd_t
mq_open(const char *name, int oflag, ...)
{
	va_list ap;
	mode_t mode = 0;
	struct mq_attr *attr = NULL;

	if (name[0] != '/') {
		errno = EINVAL;
		return -1;
	}

	if (oflag & O_CREAT) {
		va_start(ap, oflag);
		mode = va_arg(ap, mode_t);
		attr = va_arg(ap, struct mq_attr *);
		va_end(ap);
	}

	return INLINE_SYSCALL(mq_open, 4, name + 1, oflag, mode, attr);
}
