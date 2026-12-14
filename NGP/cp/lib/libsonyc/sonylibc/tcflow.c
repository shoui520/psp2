/*
 * tcflow(): suspend or restart transmission or reception on a terminal.
 */

#include <sys/types.h>
#include <sys/ioctl.h>

#include <errno.h>
#include <termios.h>

int
tcflow(int fd, int action)
{

	if (fd < 0) {
		errno = EBADF;
		return -1;
	}
	if ((unsigned int)action > TCION) {
		errno = EINVAL;
		return -1;
	}
	return ioctl(fd, TCXONC, action);
}
