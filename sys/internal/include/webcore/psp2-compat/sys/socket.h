#ifndef PSP2_COMPAT_SYS_SOCKET_H
#define PSP2_COMPAT_SYS_SOCKET_H

#include <sys/types.h>
#include <sys/select.h>

typedef uint8_t sa_family_t;

#define AF_UNSPEC 0
#define AF_UNIX   1
#define AF_INET   2
#define AF_INET6  28

#define PF_UNSPEC AF_UNSPEC
#define PF_UNIX   AF_UNIX
#define PF_INET   AF_INET
#define PF_INET6  AF_INET6

#define SOCK_STREAM 1
#define SOCK_DGRAM  2
#define SOCK_RAW    3

#define SOL_SOCKET   0xFFFF

#define SO_REUSEADDR 0x00000004
#define SO_KEEPALIVE 0x00000008
#define SO_BROADCAST 0x00000020
#define SO_LINGER    0x00000080
#define SO_OOBINLINE 0x00000100
#define SO_REUSEPORT 0x00000200
#define SO_ONESBCAST 0x00000800
#define SO_USECRYPTO 0x00001000
#define SO_USESIGNATURE 0x00002000
#define SO_SNDBUF    0x00001001
#define SO_RCVBUF    0x00001002
#define SO_SNDLOWAT  0x00001003
#define SO_RCVLOWAT  0x00001004
#define SO_SNDTIMEO  0x00001005
#define SO_RCVTIMEO  0x00001006
#define SO_ERROR     0x00001007
#define SO_TYPE      0x00001008
#define SO_NBIO      0x00001100
#define SO_TPPOLICY  0x00001101
#define SO_NAME      0x00001102

#define SHUT_RD   0
#define SHUT_WR   1
#define SHUT_RDWR 2

#define MSG_PEEK      0x00000002
#define MSG_WAITALL   0x00000040
#define MSG_DONTWAIT  0x00000080
#define MSG_USECRYPTO 0x00000400
#define MSG_USESIGNATURE 0x00000800
#define MSG_NOSIGNAL  0

struct sockaddr {
	uint8_t sa_len;
	sa_family_t sa_family;
	char sa_data[14];
};

struct sockaddr_storage {
	uint8_t ss_len;
	sa_family_t ss_family;
	char __ss_pad[126];
};

struct linger {
	int l_onoff;
	int l_linger;
};

#ifdef __cplusplus
extern "C" {
#endif

int socket(int domain, int type, int protocol);
int closesocket(int s);
int setsockopt(int s, int level, int optname, const void *optval, socklen_t optlen);
int getsockopt(int s, int level, int optname, void *optval, socklen_t *optlen);
int getsockname(int s, struct sockaddr *name, socklen_t *namelen);
static __inline int getpeername(int s, struct sockaddr *name, socklen_t *namelen)
{
	(void)s;
	(void)name;
	(void)namelen;
	return 0;
}
int connect(int s, const struct sockaddr *name, socklen_t namelen);
int shutdown(int s, int how);
int accept(int s, struct sockaddr *addr, socklen_t *addrlen);
int bind(int s, const struct sockaddr *addr, socklen_t addrlen);
int listen(int s, int backlog);
ssize_t recv(int s, void *buf, size_t len, int flags);
ssize_t recvfrom(int s, void *buf, size_t len, int flags, struct sockaddr *from, socklen_t *fromlen);
ssize_t send(int s, const void *buf, size_t len, int flags);
ssize_t sendto(int s, const void *buf, size_t len, int flags, const struct sockaddr *to, socklen_t tolen);

int psp2_get_socket_errno(void);
void psp2_set_socket_errno(int err);

#ifdef __cplusplus
}
#endif

#endif /* PSP2_COMPAT_SYS_SOCKET_H */
