/*
 * clock(): the processor time the process has used, from times(), in CLOCKS_PER_SEC
 * units whatever the kernel's tick is.
 */

#include <sys/types.h>
#include <sys/times.h>

#include <time.h>
#include <unistd.h>

clock_t
clock(void)
{
	struct tms tms;
	long ticks_per_sec;

	times(&tms);
	ticks_per_sec = sysconf(_SC_CLK_TCK);
	if (ticks_per_sec == -1)
		return (clock_t)-1;
	return (ticks_per_sec <= CLOCKS_PER_SEC) ?
	    (long)(tms.tms_utime + tms.tms_stime) * (CLOCKS_PER_SEC / ticks_per_sec) :
	    (long)(tms.tms_utime + tms.tms_stime) / (ticks_per_sec / CLOCKS_PER_SEC);
}
