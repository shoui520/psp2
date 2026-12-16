#ifndef PSP2_COMPAT_FCNTL_H
#define PSP2_COMPAT_FCNTL_H

#include <sys/types.h>

#define O_ACCMODE 0x0003
#define O_RDONLY  0x0000
#define O_WRONLY  0x0001
#define O_RDWR    0x0002
#define O_CREAT   0x0040
#define O_EXCL    0x0080
#define O_TRUNC   0x0200
#define O_APPEND  0x0400
#define O_NONBLOCK 0x0800
#define O_BINARY  0

#define F_DUPFD 0
#define F_GETFD 1
#define F_SETFD 2
#define F_GETFL 3
#define F_SETFL 4

#ifdef __cplusplus
extern "C" {
#endif

int open(const char *pathname, int flags, ...);

#ifdef __cplusplus
}
#endif

#endif /* PSP2_COMPAT_FCNTL_H */
