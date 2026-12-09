/*
 * strchrnul(): where a character first is in a string, or the string's end.
 */

#define _GNU_SOURCE

#include <string.h>

char *
strchrnul(const char *s, int c)
{
	const char ch = c;

	while (*s != ch) {
		if (*s == '\0')
			break;
		s++;
	}
	return (char *)s;
}
