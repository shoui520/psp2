#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"

/*
 * The last component of a path: "." for none.
 */
char *
basename(path)
	const char *path;
{
	static char dot[] = ".";
	const char *cp, *base;

	if (path == NULL)
		return (dot);
	base = path;
	for (cp = path; *cp != '\0'; )
		if (*cp++ == '/')
			base = cp;
	if (*base == '\0')
		return (dot);
	return ((char *)base);
}

/*
 * Whether `name' ends in `suffix' (0), as strncmp() tells; -1 when it is not longer than it.
 */
int
suffixcmp(name, suffix)
	const char *name, *suffix;
{
	int len, slen;

	if (name == NULL)
		return (-1);
	if (suffix == NULL)
		return (-1);
	len = strlen(name);
	slen = strlen(suffix);
	if (len < slen + 1)
		return (-1);
	return (strncmp(name + len - slen, suffix, slen));
}
