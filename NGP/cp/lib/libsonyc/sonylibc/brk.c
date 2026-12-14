/*
 * brk(): the end of the data segment moved; the kernel answers with where it is now.
 */

#include <sys/cdefs.h>

#include <stddef.h>
#include <sysdep.h>
#include <unistd.h>

int __brk(void *);

__weak_alias(brk,__brk)

/* where the data segment ends, as the kernel last said */
void *__curbrk = NULL;

int
__brk(void *addr)
{
	void *newbrk;

	newbrk = (void *)INTERNAL_SYSCALL(brk, , 1, addr);
	__curbrk = newbrk;

	if (newbrk < addr) {
		errno = ENOMEM;
		return -1;
	}

	return 0;
}
