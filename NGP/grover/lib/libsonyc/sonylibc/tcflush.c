/*
 * tcflush(): discard queued input or output on a terminal.
 */

#include <sys/types.h>
#include <sys/ioctl.h>

#include <errno.h>
#include <termios.h>

int
tcflush(int fd, int queue_selector)
{

	if (fd < 0) {
		errno = EBADF;
		return -1;
	}
	return ioctl(fd, TCFLSH, queue_selector);
}
