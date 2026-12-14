/*
 * tcgetattr(): get terminal parameters.
 */

#include <sys/types.h>
#include <sys/ioctl.h>

#include <errno.h>
#include <termios.h>

int
tcgetattr(int fd, struct termios *t)
{

	if (fd < 0) {
		errno = EBADF;
		return -1;
	}
	return ioctl(fd, TCGETS, t);
}
