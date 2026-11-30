/*
 * The terminal settings' functions, as requests to the kernel's terminal driver, whose
 * struct termios is the library's. A file descriptor that cannot be one is refused with
 * EBADF before the kernel is asked. The speeds are the GNU C library's for Linux: the
 * output speed is in the control flags, and an input speed of 0 (the output's speed) is
 * a flag among the input flags.
 */

#include <sys/types.h>
#include <sys/ioctl.h>

#include <errno.h>
#include <termios.h>
#include <unistd.h>

#define IBAUD0		020000000000	/* the input speed is the output speed */
#define MAX_BAUD	B4000000

/* The settings are set: at once, after the output is written, or with the input dropped. */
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

/*
 * A break is sent: the kernel's own length for no duration, else the duration in tenths
 * of a second from milliseconds.
 */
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

/* The settings are read. */
int
tcgetattr(int fd, struct termios *t)
{

	if (fd < 0) {
		errno = EBADF;
		return -1;
	}
	return ioctl(fd, TCGETS, t);
}

/* What was received and not read, or written and not sent, is dropped. */
int
tcflush(int fd, int queue_selector)
{

	if (fd < 0) {
		errno = EBADF;
		return -1;
	}
	return ioctl(fd, TCFLSH, queue_selector);
}

/* The output or the input is stopped or started again. */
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

/* The output is waited for until it is sent. */
int
tcdrain(int fd)
{

	if (fd < 0) {
		errno = EBADF;
		return -1;
	}
	return ioctl(fd, TCSBRK, 1);
}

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

speed_t
cfgetospeed(const struct termios *t)
{

	return t->c_cflag & (CBAUD | CBAUDEX);
}
