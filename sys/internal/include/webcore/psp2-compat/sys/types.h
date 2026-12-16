#ifndef PSP2_COMPAT_SYS_TYPES_H
#define PSP2_COMPAT_SYS_TYPES_H

#include <stddef.h>
#include <stdint.h>
#include <time.h>

typedef int64_t off_t;
typedef int ssize_t;
typedef int pid_t;
typedef unsigned int uid_t;
typedef unsigned int gid_t;
typedef unsigned int mode_t;
typedef unsigned int dev_t;
typedef unsigned int ino_t;
typedef unsigned int nlink_t;
typedef long suseconds_t;
typedef unsigned int useconds_t;
typedef unsigned int socklen_t;
typedef char *caddr_t;

typedef unsigned char u_char;
typedef unsigned short u_short;
typedef unsigned int u_int;
typedef unsigned long u_long;
typedef unsigned int uint;

#endif /* PSP2_COMPAT_SYS_TYPES_H */
