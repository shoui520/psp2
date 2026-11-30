/*
 * The pages of memory the system has and has free, for sysconf(): the kernel says both in
 * kilobytes, in /proc/meminfo. The functions are those of glibc's getsysstats.c, which the
 * library has in its own words.
 */

#define _GNU_SOURCE

#include "namespace.h"

#include <sys/types.h>

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define PROC_PATH	"/proc"
#define MEMINFO		"/meminfo"
#define MEMINFO_LINE	1024

long	__get_phys_pages(void) __attribute__((__visibility__("hidden")));
long	__get_avphys_pages(void) __attribute__((__visibility__("hidden")));

static long	phys_pages_info(const char *);

long
__get_phys_pages(void)
{

	return phys_pages_info("MemTotal: %ld kB");
}

long
__get_avphys_pages(void)
{

	return phys_pages_info("MemFree: %ld kB");
}

/*
 * The number a line of /proc/meminfo gives in the format, as pages; -1 with ENOSYS when
 * the file cannot be read, with EAGAIN when there is no memory for its name.
 */
static long
phys_pages_info(const char *format)
{
	char buffer[MEMINFO_LINE];
	long result = 0;
	char *proc_meminfo;
	FILE *fp;

	/* the terminator has no room, as in the library */
	proc_meminfo = malloc(strlen(PROC_PATH) + strlen(MEMINFO));
	if (proc_meminfo == NULL) {
		errno = EAGAIN;
		return -1;
	}
	strcpy(stpcpy(proc_meminfo, PROC_PATH), MEMINFO);

	fp = fopen(proc_meminfo, "r");
	if (fp != NULL) {
		flockfile(fp);
		while (fgets(buffer, sizeof(buffer), fp) != NULL) {
			if (sscanf(buffer, format, &result) == 1) {
				result = (result << 10) / getpagesize();
				break;
			}
		}
		funlockfile(fp);
		fclose(fp);
	} else {
		result = -1;
	}

	if (result < 0)
		errno = ENOSYS;

	free(proc_meminfo);
	return result;
}
