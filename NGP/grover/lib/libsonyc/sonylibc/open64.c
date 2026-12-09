/*
 * open64(): open() for files whose size may need 64 bits.
 */

#include <sys/types.h>

#include <fcntl.h>
#include <stdarg.h>

int slibc_open(const char *, int, ...);
int slibc_open64(const char *, int, ...);

__weak_alias(open64,slibc_open64)

int
slibc_open64(const char *path, int oflag, ...)
{
	va_list ap;
	int mode = 0;

	if (oflag & O_CREAT) {
		va_start(ap, oflag);
		mode = va_arg(ap, int);
		va_end(ap);
	}
	return slibc_open(path, oflag | O_LARGEFILE, mode);
}
