/*
 * prctl(): an operation on the process, with up to four arguments of its own.
 */

#include <stdarg.h>
#include <sysdep.h>

int prctl(int, ...);

int
prctl(int option, ...)
{
	va_list ap;
	unsigned long second, third, fourth, fifth;

	va_start(ap, option);
	second = va_arg(ap, unsigned long);
	third = va_arg(ap, unsigned long);
	fourth = va_arg(ap, unsigned long);
	fifth = va_arg(ap, unsigned long);
	va_end(ap);

	return INLINE_SYSCALL(prctl, 5, option, second, third, fourth, fifth);
}
