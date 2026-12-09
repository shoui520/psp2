/*
 * cfgetospeed(): read the output baud rate from struct termios.
 */

#include <sys/types.h>

#include <termios.h>

speed_t
cfgetospeed(const struct termios *t)
{

	return t->c_cflag & (CBAUD | CBAUDEX);
}
