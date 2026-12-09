/*
 * readv(): reads into several buffers; a cancellation point. Where the kernel refuses
 * the count of buffers, the data is read into one buffer and handed out from it.
 */

#include <sys/types.h>
#include <sys/param.h>
#include <sys/uio.h>

#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sysdep.h>

#include "sys/cancel.h"

#define UIO_FASTIOV	8	/* the buffers the kernel takes without allocating */

ssize_t
readv(int fd, const struct iovec *vector, int count)
{
	ssize_t result;
	int oldtype;

	LIBC_CANCEL_ASYNC(oldtype);

	result = INLINE_SYSCALL(readv, 3, fd, vector, count);
	if (result < 0 && errno == EINVAL && count > UIO_FASTIOV) {
		char *buffer;
		ssize_t bytes_read;
		ssize_t total;
		size_t bytes;
		size_t copy;
		int i;

		/* the bytes all buffers hold */
		total = 0;
		for (i = 0; i < count; i++) {
			total += vector[i].iov_len;
			if (total < 0) {
				errno = EINVAL;
				return -1;
			}
		}

		buffer = malloc(total);
		if (buffer == NULL)
			return -1;

		bytes_read = read(fd, buffer, total);
		if (bytes_read <= 0)
			return -1;

		bytes = bytes_read;
		for (i = 0; i < count; i++) {
			copy = MIN(vector[i].iov_len, bytes);
			memcpy(vector[i].iov_base, buffer, copy);
			buffer += copy;
			bytes -= copy;
			if (bytes == 0)
				break;
		}

		LIBC_CANCEL_RESET(oldtype);
		return bytes_read;
	}

	LIBC_CANCEL_RESET(oldtype);
	return result;
}
