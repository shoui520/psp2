/*
 * cfsetospeed(): set the output baud rate in struct termios.
 */

#include <sys/types.h>

#include <errno.h>
#include <termios.h>

#define MAX_BAUD	B4000000

int
cfsetospeed(struct termios *t, speed_t speed)
{

	if ((speed & ~CBAUD) != 0 && (speed < B57600 || speed > MAX_BAUD)) {
		errno = EINVAL;
		return -1;
	}

	t->c_cflag &= ~(CBAUD | CBAUDEX);
	t->c_cflag |= speed;
	return 0;
}
