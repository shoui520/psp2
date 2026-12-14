/*
 * gethostname(): the host name, which the kernel gives with the system's names. A name
 * longer than the buffer is cut, with ENAMETOOLONG.
 */

#include <sys/types.h>
#include <sys/utsname.h>

#include <errno.h>
#include <string.h>
#include <unistd.h>

int gethostname(char *, size_t) __attribute__((__weak__));
/* NetBSD's sources in the library call it by its internal name */
__strong_alias(_gethostname,gethostname)

int
gethostname(char *name, size_t len)
{
	struct utsname uts;
	size_t size;

	if (uname(&uts) != 0)
		return -1;

	size = strlen(uts.nodename) + 1;
	if (size > len) {
		memcpy(name, uts.nodename, len);
		errno = ENAMETOOLONG;
		return -1;
	}
	memcpy(name, uts.nodename, size);
	return 0;
}
