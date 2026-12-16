#ifndef STITCH_SYS_TIME_COMPAT_H
#define STITCH_SYS_TIME_COMPAT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct timeval {
	long tv_sec;
	long tv_usec;
};

struct timezone {
	int tz_minuteswest;
	int tz_dsttime;
};

int sceKernelLibcGettimeofday(struct timeval *tv, struct timezone *tz);

static inline int gettimeofday(struct timeval *tv, struct timezone *tz)
{
	return sceKernelLibcGettimeofday(tv, tz);
}

static inline char *getenv(const char *name)
{
	(void)name;
	return (char *)0;
}

static inline int mkstemp(char *tmpl)
{
	(void)tmpl;
	return -1;
}

static inline int close(int fd)
{
	(void)fd;
	return -1;
}

#ifdef __cplusplus
}
#endif

#endif /* STITCH_SYS_TIME_COMPAT_H */
