#ifndef PSP2_COMPAT_POLL_H
#define PSP2_COMPAT_POLL_H

typedef unsigned int nfds_t;

#define POLLIN   0x0001
#define POLLOUT  0x0002
#define POLLERR  0x0008
#define POLLHUP  0x0010
#define POLLNVAL 0x0020
#define POLLPRI  0x0004
#define POLLRDNORM POLLIN
#define POLLWRNORM POLLOUT

struct pollfd {
	int fd;
	short events;
	short revents;
};

#ifdef __cplusplus
extern "C" {
#endif

int poll(struct pollfd *fds, nfds_t nfds, int timeout);

#ifdef __cplusplus
}
#endif

#endif /* PSP2_COMPAT_POLL_H */
