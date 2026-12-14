/*
 * tcdrain(): wait until all output written to a terminal has been transmitted.
 */

#include <sys/types.h>
#include <sys/ioctl.h>

#include <errno.h>
#include <termios.h>

int
tcdrain(int fd)
{

	if (fd < 0) {
		errno = EBADF;
		return -1;
	}
	return ioctl(fd, TCSBRK, 1);
}
