/*
 * keyctl(): an operation on the kernel's key management, with up to four arguments of
 * its own.
 */

#include <stdarg.h>
#include <sysdep.h>

long keyctl(int, ...);

long
keyctl(int command, ...)
{
	va_list ap;
	unsigned long second, third, fourth, fifth;

	va_start(ap, command);
	second = va_arg(ap, unsigned long);
	third = va_arg(ap, unsigned long);
	fourth = va_arg(ap, unsigned long);
	fifth = va_arg(ap, unsigned long);
	va_end(ap);

	return INLINE_SYSCALL(keyctl, 5, command, second, third, fourth, fifth);
}
