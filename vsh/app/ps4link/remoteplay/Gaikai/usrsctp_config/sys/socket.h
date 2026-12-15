#ifndef GAIKAI_USRSCTP_SYS_SOCKET_H
#define GAIKAI_USRSCTP_SYS_SOCKET_H

#include <sys/types.h>
#include <sys/uio.h>

#define AF_UNSPEC     0
#define AF_INET       2
#define AF_INET6      28
#define AF_CONN       123
#define PF_INET       AF_INET
#define PF_INET6      AF_INET6
#define PF_CONN       AF_CONN

#define SOCK_STREAM    1
#define SOCK_DGRAM     2
#define SOCK_RAW       3
#define SOCK_SEQPACKET 5

#define SOL_SOCKET     0xffff
#define SO_DEBUG       0x0001
#define SO_REUSEADDR   0x0004
#define SO_KEEPALIVE   0x0008
#define SO_DONTROUTE   0x0010
#define SO_BROADCAST   0x0020
#define SO_LINGER      0x0080
#define SO_OOBINLINE   0x0100
#define SO_REUSEPORT   0x0200
#define SO_SNDBUF      0x1001
#define SO_RCVBUF      0x1002
#define SO_SNDLOWAT    0x1003
#define SO_RCVLOWAT    0x1004
#define SO_SNDTIMEO    0x1005
#define SO_RCVTIMEO    0x1006
#define SO_ERROR       0x1007
#define SO_TYPE        0x1008

#define MSG_OOB        0x1
#define MSG_PEEK       0x2
#define MSG_DONTROUTE  0x4
#define MSG_EOR        0x8
#define MSG_TRUNC      0x10
#define MSG_CTRUNC     0x20
#define MSG_WAITALL    0x40
#define MSG_DONTWAIT   0x80
#define MSG_EOF        0x100
#define MSG_NOTIFICATION 0x2000

#define SHUT_RD   0
#define SHUT_WR   1
#define SHUT_RDWR 2

#define SOMAXCONN 128

struct sockaddr {
	uint8_t     sa_len;
	sa_family_t sa_family;
	char        sa_data[14];
};

struct sockaddr_storage {
	uint8_t     ss_len;
	sa_family_t ss_family;
	char        __ss_reserved_head[6];
	int64_t     __ss_align;
	char        __ss_reserved_tail[112];
};

struct msghdr {
	void         *msg_name;
	socklen_t     msg_namelen;
	struct iovec *msg_iov;
	int           msg_iovlen;
	void         *msg_control;
	socklen_t     msg_controllen;
	int           msg_flags;
};

struct cmsghdr {
	socklen_t cmsg_len;
	int       cmsg_level;
	int       cmsg_type;
};

struct linger {
	int l_onoff;
	int l_linger;
};

#define CMSG_ALIGN(n) (((n) + sizeof(size_t) - 1) & ~(sizeof(size_t) - 1))
#define CMSG_DATA(cmsg) ((unsigned char *)((struct cmsghdr *)(cmsg) + 1))
#define CMSG_SPACE(l) (CMSG_ALIGN(sizeof(struct cmsghdr)) + CMSG_ALIGN(l))
#define CMSG_LEN(l)   (CMSG_ALIGN(sizeof(struct cmsghdr)) + (l))
#define CMSG_FIRSTHDR(mhdr) \
	((mhdr)->msg_controllen >= sizeof(struct cmsghdr) ? \
	 (struct cmsghdr *)(mhdr)->msg_control : (struct cmsghdr *)0)
#define CMSG_NXTHDR(mhdr, cmsg) \
	(((cmsg) == 0) ? CMSG_FIRSTHDR(mhdr) : \
	 (((unsigned char *)(cmsg) + CMSG_ALIGN((cmsg)->cmsg_len) + \
	   CMSG_ALIGN(sizeof(struct cmsghdr)) > \
	   (unsigned char *)(mhdr)->msg_control + (mhdr)->msg_controllen) ? \
	  (struct cmsghdr *)0 : \
	  (struct cmsghdr *)((unsigned char *)(cmsg) + CMSG_ALIGN((cmsg)->cmsg_len))))

#ifndef ERESTART
#define ERESTART (-1)
#endif

#include <pthread.h>

#endif
