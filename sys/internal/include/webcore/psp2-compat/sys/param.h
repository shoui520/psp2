#ifndef PSP2_COMPAT_SYS_PARAM_H
#define PSP2_COMPAT_SYS_PARAM_H

#include <sys/types.h>
#include <limits.h>

#ifndef MAXPATHLEN
#define MAXPATHLEN 1024
#endif

#ifndef PATH_MAX
#define PATH_MAX 1024
#endif

#ifndef MIN
#define MIN(a, b) (((a) < (b)) ? (a) : (b))
#endif

#ifndef MAX
#define MAX(a, b) (((a) > (b)) ? (a) : (b))
#endif

#endif /* PSP2_COMPAT_SYS_PARAM_H */
