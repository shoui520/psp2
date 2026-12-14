/*
 * sbrk(): the data segment grown or shrunk by a number of bytes.
 */

#include <sys/cdefs.h>

#include <stddef.h>
#include <stdint.h>
#include <unistd.h>

void *__sbrk(intptr_t);

__weak_alias(sbrk,__sbrk)

extern void *__curbrk;
int __brk(void *);

void *
__sbrk(intptr_t increment)
{
	void *oldbrk;

	/* the first call asks the kernel where the segment ends */
	if (__curbrk == NULL) {
		if (__brk(NULL) < 0)
			return (void *)-1;
	}

	if (increment == 0)
		return __curbrk;

	oldbrk = __curbrk;
	if (__brk(increment + (char *)oldbrk) < 0)
		return (void *)-1;

	return oldbrk;
}
