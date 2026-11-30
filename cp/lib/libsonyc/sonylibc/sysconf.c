/*
 * sysconf(): the value of a system variable, with getdtablesize() and the clock's ticks.
 * Most values are the library's constants; -1 alone says the system does not have the
 * thing, -1 with EINVAL that the library does not know the variable.
 */

#include "namespace.h"

#include <sys/types.h>
#include <sys/resource.h>

#include <errno.h>
#include <limits.h>
#include <unistd.h>

#define OPEN_MAX_DEFAULT	256	/* where the limit cannot be asked */
#define POSIX_OPTION		200112L	/* an option of POSIX.1-2001 the system has */

long	__get_phys_pages(void) __attribute__((__visibility__("hidden")));
long	__get_avphys_pages(void) __attribute__((__visibility__("hidden")));
int	__getclktck(void) __attribute__((__visibility__("hidden")));

long
sysconf(int name)
{

	switch (name) {
	case _SC_ARG_MAX:
		return 131072;
	case _SC_CHILD_MAX:
		return 999;
	case _SC_CLK_TCK:
		return __getclktck();
	case _SC_NGROUPS_MAX:
		return 65536;
	case _SC_OPEN_MAX:
		return getdtablesize();
	case _SC_STREAM_MAX:
		return 20;
	case _SC_TZNAME_MAX:
		return 6;
	case _SC_JOB_CONTROL:
	case _SC_SAVED_IDS:
	case _SC_REALTIME_SIGNALS:
	case _SC_PRIORITY_SCHEDULING:
	case _SC_ASYNCHRONOUS_IO:
	case _SC_MAPPED_FILES:
	case _SC_NPROCESSORS_CONF:
	case _SC_NPROCESSORS_ONLN:
		return 1;
	case _SC_PRIORITIZED_IO:
	case _SC_SYNCHRONIZED_IO:
	case _SC_FSYNC:
	case _SC_MEMLOCK:
	case _SC_THREADS:
	case _SC_THREAD_ATTR_STACKADDR:
	case 120:		/* a variable whose name is not known */
		return POSIX_OPTION;
	case _SC_VERSION:
		return 199009L;
	case _SC_PAGESIZE:
		return getpagesize();
	case _SC_BC_BASE_MAX:
	case _SC_BC_SCALE_MAX:
		return 99;
	case _SC_BC_STRING_MAX:
		return 1000;
	case _SC_COLL_WEIGHTS_MAX:
		return 255;
	case _SC_RTSIG_MAX:
	case _SC_EXPR_NEST_MAX:
		return 32;
	case _SC_BC_DIM_MAX:
	case _SC_LINE_MAX:
		return 2048;
	case _SC_RE_DUP_MAX:
		return 32767;
	case _SC_2_VERSION:
		return 199212L;
	case _SC_LOGIN_NAME_MAX:
		return 9;
	case _SC_THREAD_DESTRUCTOR_ITERATIONS:
		return 4;
	case _SC_THREAD_STACK_MIN:
		return 16384;
	case _SC_PHYS_PAGES:
		return __get_phys_pages();
	case _SC_AVPHYS_PAGES:
		return __get_avphys_pages();
	case _SC_ATEXIT_MAX:
		return INT_MAX;
	case _SC_GETPW_R_SIZE_MAX:
	case _SC_THREAD_KEYS_MAX:
	case _SC_THREAD_THREADS_MAX:
	case _SC_PASS_MAX:
		return 1024;
	case _SC_TIMERS:
	case _SC_SEM_NSEMS_MAX:
	case _SC_SEM_VALUE_MAX:
	case _SC_2_C_BIND:
	case _SC_2_C_DEV:
	case _SC_2_FORT_DEV:
	case _SC_2_FORT_RUN:
	case _SC_2_SW_DEV:
	case _SC_2_LOCALEDEF:
	case _SC_THREAD_SAFE_FUNCTIONS:
	case _SC_GETGR_R_SIZE_MAX:
	case _SC_XOPEN_VERSION:
	case _SC_XOPEN_XCU_VERSION:
	case 67:		/* variables whose names are not known */
	case 68:
	case 115:
	case 117:
		return -1;
	case 124:		/* a variable whose name is not known */
		return 200912L;
	default:
		errno = EINVAL;
		return -1;
	}
}

int
getdtablesize(void)
{
	struct rlimit limit;

	if (getrlimit(RLIMIT_NOFILE, &limit) < 0)
		return OPEN_MAX_DEFAULT;
	return limit.rlim_cur;
}

/* The ticks of clock_t in a second. */
int
__getclktck(void)
{

	return 100;
}
