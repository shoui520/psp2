/*
 * cfsetispeed(): set the input baud rate in struct termios.
 * An input speed of 0 (matching the output speed) sets IBAUD0 in c_iflag.
 */

#include <sys/types.h>

#include <errno.h>
#include <termios.h>

#define IBAUD0		020000000000	/* the input speed is the output speed */
#define MAX_BAUD	B4000000

int
cfsetispeed(struct termios *t, speed_t speed)
{

	if ((speed & ~CBAUD) != 0 && (speed < B57600 || speed > MAX_BAUD)) {
		errno = EINVAL;
		return -1;
	}

	if (speed == 0) {
		t->c_iflag |= IBAUD0;
	} else {
		t->c_iflag &= ~IBAUD0;
		t->c_cflag = (t->c_cflag & ~(CBAUD | CBAUDEX)) | speed;
	}
	return 0;
}
