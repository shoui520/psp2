#ifndef WEBKIT_CONFIG_TIME_H
#define WEBKIT_CONFIG_TIME_H

#include <include/time.h>

#ifdef __cplusplus
using _CSTD time_t;
using _CSTD tm;
extern "C" {
#endif

#ifndef _PSP2_COMPAT_TIME_R_DECLARED
#define _PSP2_COMPAT_TIME_R_DECLARED
struct tm *localtime_r(const time_t *timep, struct tm *result);
struct tm *gmtime_r(const time_t *timep, struct tm *result);
#endif

#ifdef __cplusplus
}
#endif

#endif /* WEBKIT_CONFIG_TIME_H */
