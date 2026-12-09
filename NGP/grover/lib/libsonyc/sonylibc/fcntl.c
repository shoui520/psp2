/*
 * fcntl(): the command and its argument, whatever it is, handed to the kernel's call
 * with 64-bit file locks.
 */

#include <stdarg.h>
#include <sysdep.h>

int slibc_fcntl(int, int, ...);

__weak_alias(fcntl,slibc_fcntl)

int
slibc_fcntl(int fd, int command, ...)
{
	va_list ap;
	void *arg;

	va_start(ap, command);
	arg = va_arg(ap, void *);
	va_end(ap);

	return INLINE_SYSCALL(fcntl64, 3, fd, command, arg);
}
