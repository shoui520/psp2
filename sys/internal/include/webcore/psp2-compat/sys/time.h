#ifndef PSP2_COMPAT_SYS_TIME_H
#define PSP2_COMPAT_SYS_TIME_H

#include <sys/types.h>
#include <time.h>

struct timeval {
	long tv_sec;
	long tv_usec;
};

struct timezone {
	int tz_minuteswest;
	int tz_dsttime;
};

#ifndef _PSP2_COMPAT_TIMESPEC_DEFINED
#define _PSP2_COMPAT_TIMESPEC_DEFINED
struct timespec {
	time_t tv_sec;
	long tv_nsec;
};
#endif

#ifdef __cplusplus
extern "C" {
#endif

int gettimeofday(struct timeval *tv, void *tz);

#ifdef __cplusplus
}
#endif

#endif /* PSP2_COMPAT_SYS_TIME_H */
