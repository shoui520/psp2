/*
 * ttyname() and ttyname_r(): the name of the terminal a descriptor is open on, which is
 * what the kernel's link /proc/self/fd/<descriptor> points to. The method is the first
 * the GNU C library's ttyname() for Linux tries.
 */

#include <sys/types.h>

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define PROC_SELF_FD	"/proc/self/fd/"
#define PROCNAME_SIZE	32
#define TTYNAME_SIZE	4096

extern const char _itoa_lower_digits[];
extern const char _itoa_upper_digits[];

void	ttyname_free_mem(void);

static char	*_fitoa_word(unsigned long, char *, unsigned int, int);

/* ttyname()'s answer, allocated at its first call */
static char *ttyname_buf;

int
ttyname_r(int fd, char *buf, size_t buflen)
{
	char procname[PROCNAME_SIZE];
	ssize_t len;

	if (fd < 0) {
		errno = EBADF;
		return EBADF;
	}
	if (!isatty(fd)) {
		errno = ENOTTY;
		return ENOTTY;
	}

	strcpy(procname, PROC_SELF_FD);
	*_fitoa_word(fd, procname + sizeof(PROC_SELF_FD) - 1, 10, 0) = '\0';

	len = readlink(procname, buf, buflen - 1);
	if (len < 0) {
		if (errno == ENAMETOOLONG) {
			errno = ERANGE;
			return ERANGE;
		}
		return 0;
	}
	buf[len] = '\0';
	return 0;
}

char *
ttyname(int fd)
{
	static short allocated;
	char procname[PROCNAME_SIZE];
	ssize_t len;

	if (fd < 0) {
		errno = EBADF;
		return NULL;
	}
	if (!isatty(fd)) {
		errno = ENOTTY;
		return NULL;
	}

	if (!allocated) {
		ttyname_buf = malloc(TTYNAME_SIZE);
		if (ttyname_buf == NULL)
			return NULL;
		allocated = 1;
	}

	strcpy(procname, PROC_SELF_FD);
	*_fitoa_word(fd, procname + sizeof(PROC_SELF_FD) - 1, 10, 0) = '\0';

	len = readlink(procname, ttyname_buf, TTYNAME_SIZE - 1);
	if (len < 0)
		return NULL;
	if (len <= TTYNAME_SIZE - 2) {
		ttyname_buf[len] = '\0';
		return ttyname_buf;
	}
	return NULL;
}

/* ttyname()'s buffer given back; nothing in the library calls it */
void
ttyname_free_mem(void)
{

	if (ttyname_buf != NULL)
		free(ttyname_buf);
}

/*
 * A number written in a base from 2 to 16 at a place in a text. Returns the place after
 * its last digit, or NULL for another base.
 */
static char *
_fitoa_word(unsigned long value, char *buf, unsigned int base, int upper_case)
{
	const char *digits = upper_case ? _itoa_upper_digits : _itoa_lower_digits;
	char tmpbuf[sizeof(value) * 4];
	char *cp;

	if (base < 2 || base > 16)
		return NULL;

	cp = tmpbuf + sizeof(tmpbuf);
	do {
		*--cp = digits[value % base];
		value /= base;
	} while (value != 0);

	while (cp < tmpbuf + sizeof(tmpbuf))
		*buf++ = *cp++;
	return buf;
}
