/*
 * tcsendbreak(): transmit a continuous stream of zero-valued bits on a terminal.
 */

#include <sys/types.h>
#include <sys/ioctl.h>

#include <errno.h>
#include <termios.h>

int
tcsendbreak(int fd, int duration)
{

	if (fd < 0) {
		errno = EBADF;
		return -1;
	}
	if (duration <= 0)
		return ioctl(fd, TCSBRK, 0);
	return ioctl(fd, TCSBRKP, (duration + 99) / 100);
}
