/*
 * tcsetattr(): set terminal parameters.
 */

#include <sys/types.h>
#include <sys/ioctl.h>

#include <errno.h>
#include <termios.h>
#include <unistd.h>

int
tcsetattr(int fd, int optional_actions, const struct termios *t)
{
	unsigned long request;

	if (fd < 0) {
		errno = EBADF;
		return -1;
	}
	if (!isatty(fd)) {
		errno = ENOTTY;
		return -1;
	}

	switch (optional_actions) {
	case TCSANOW:
		request = TCSETS;
		break;
	case TCSADRAIN:
		request = TCSETSW;
		break;
	case TCSAFLUSH:
		request = TCSETSF;
		break;
	default:
		errno = EINVAL;
		return -1;
	}
	return ioctl(fd, request, t);
}
