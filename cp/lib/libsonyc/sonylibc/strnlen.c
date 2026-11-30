/*
 * strnlen(): a string's length, or the most it is looked at for.
 */

#define _GNU_SOURCE

#include <string.h>

size_t
strnlen(const char *s, size_t maxlen)
{
	size_t len;

	for (len = 0; len < maxlen && s[len] != '\0'; len++)
		continue;
	return len;
}
