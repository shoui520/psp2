/*
 * getpagesize(): the size of a page, which the run-time linker was told by the kernel.
 */

#include <sys/types.h>

#include <unistd.h>

int sony_rtld_pagesz(void);

int
getpagesize(void)
{

	return sony_rtld_pagesz();
}
