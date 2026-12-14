/*
 * reboot(): Linux wants its two magic numbers before the command.
 */

#include <sysdep.h>

int reboot(int);

int
reboot(int howto)
{

	return INLINE_SYSCALL(reboot, 3, (int)0xfee1dead, 672274793, howto);
}
