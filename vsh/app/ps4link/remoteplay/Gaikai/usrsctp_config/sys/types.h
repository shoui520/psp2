#ifndef GAIKAI_USRSCTP_SYS_TYPES_H
#define GAIKAI_USRSCTP_SYS_TYPES_H

#include <stddef.h>
#include <stdint.h>

typedef unsigned char      u_char;
typedef unsigned short     u_short;
typedef unsigned int       u_int;
typedef unsigned long      u_long;
typedef uint8_t            u_int8_t;
typedef uint16_t           u_int16_t;
typedef uint32_t           u_int32_t;
typedef uint64_t           u_int64_t;
typedef uint64_t           u_quad_t;
typedef int64_t            quad_t;
typedef char *             caddr_t;
typedef int                ssize_t;
typedef uint16_t           n_short;
typedef uint32_t           n_long;
typedef uint32_t           n_time;
typedef uint8_t            sa_family_t;
typedef uint32_t           socklen_t;
typedef uint32_t           in_addr_t;
typedef uint16_t           in_port_t;
typedef int                pid_t;
typedef int                uid_t;
typedef int                gid_t;
typedef long               off_t;

#ifndef LITTLE_ENDIAN
#define LITTLE_ENDIAN 1234
#define BIG_ENDIAN    4321
#define BYTE_ORDER    LITTLE_ENDIAN
#endif

#ifndef __LITTLE_ENDIAN
#define __LITTLE_ENDIAN LITTLE_ENDIAN
#define __BIG_ENDIAN    BIG_ENDIAN
#define __BYTE_ORDER    BYTE_ORDER
#endif

#endif
