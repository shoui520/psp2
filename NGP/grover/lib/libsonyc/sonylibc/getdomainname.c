/*
 * getdomainname(): the NIS domain name, which the kernel gives with the system's names.
 */

#include <sys/types.h>
#include <sys/utsname.h>

#include <string.h>
#include <unistd.h>

int getdomainname(char *, size_t) __attribute__((__weak__));
/* NetBSD's sources in the library call it by its internal name */
__strong_alias(_getdomainname,getdomainname)

int
getdomainname(char *name, size_t len)
{
	struct utsname uts;

	if (uname(&uts) == -1)
		return -1;
	memcpy(name, uts.domainname, len);
	return 0;
}
