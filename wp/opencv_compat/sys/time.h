#ifndef WP_OPENCV_COMPAT_SYS_TIME_H
#define WP_OPENCV_COMPAT_SYS_TIME_H

#include <stdint.h>
#include <time.h>

struct timeval {
	long tv_sec;
	long tv_usec;
};

struct timezone {
	int tz_minuteswest;
	int tz_dsttime;
};

#ifdef __cplusplus
extern "C" {
#endif

extern uint64_t sceKernelGetProcessTimeWide(void);

static inline int gettimeofday(struct timeval *tv, struct timezone *tz) {
	(void)tz;
	if (tv) {
		uint64_t usec = sceKernelGetProcessTimeWide();
		tv->tv_sec = (long)(usec / 1000000ULL);
		tv->tv_usec = (long)(usec % 1000000ULL);
	}
	return 0;
}

#ifdef __cplusplus
}
#endif

#endif
