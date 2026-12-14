/*
 * stpcpy(): a string copied, with the place of the copy's end returned.
 */

#define _GNU_SOURCE

#include <string.h>

char *
stpcpy(char *dst, const char *src)
{

	while ((*dst++ = *src++) != '\0')
		continue;
	return dst - 1;
}
