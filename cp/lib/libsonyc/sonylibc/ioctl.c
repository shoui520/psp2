/*
 * ioctl(): the request's argument, whatever it is, handed to the kernel.
 */

#include <sys/ioctl.h>

#include <stdarg.h>
#include <sysdep.h>

int
ioctl(int fd, unsigned long request, ...)
{
	va_list ap;
	void *arg;

	va_start(ap, request);
	arg = va_arg(ap, void *);
	va_end(ap);

	return INLINE_SYSCALL(ioctl, 3, fd, request, arg);
}
