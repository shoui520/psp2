/*
 * What dfcpm asks of the system it runs on.
 */

#ifndef OS_H
#define OS_H

#include <stdlib.h>

/* nothing for no bytes */
static inline void *
os_malloc(size_t size)
{
	if (size == 0)
		return NULL;
	return malloc(size);
}

int os_gets(char *line, unsigned int size);
int os_puts(const char *string, int length);

#endif /* OS_H */
