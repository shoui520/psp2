#ifndef PSP2_COMPAT_SYS_SELECT_H
#define PSP2_COMPAT_SYS_SELECT_H

#include <sys/types.h>
#include <sys/time.h>
#include <string.h>

#define FD_SETSIZE 1024

typedef struct {
	uint32_t fds_bits[FD_SETSIZE / 32];
	int extra_fd;
} fd_set;

#define FD_ZERO(set) \
	do { \
		memset((set)->fds_bits, 0, sizeof((set)->fds_bits)); \
		(set)->extra_fd = 0; \
	} while (0)

#define FD_SET(fd, set) \
	do { \
		int _fd = (fd); \
		if (_fd >= 0 && _fd < FD_SETSIZE) \
			(set)->fds_bits[(unsigned int)_fd >> 5] |= (1u << (_fd & 31)); \
		else if (_fd >= FD_SETSIZE) \
			(set)->extra_fd = _fd; \
	} while (0)

#define FD_CLR(fd, set) \
	do { \
		int _fd = (fd); \
		if (_fd >= 0 && _fd < FD_SETSIZE) \
			(set)->fds_bits[(unsigned int)_fd >> 5] &= ~(1u << (_fd & 31)); \
		else if (_fd >= FD_SETSIZE && (set)->extra_fd == _fd) \
			(set)->extra_fd = 0; \
	} while (0)

#define FD_ISSET(fd, set) \
	(((fd) >= 0 && (fd) < FD_SETSIZE) \
		? (((set)->fds_bits[(unsigned int)(fd) >> 5] & (1u << ((fd) & 31))) != 0) \
		: ((fd) >= FD_SETSIZE && (set)->extra_fd == (fd)))

#ifdef __cplusplus
extern "C" {
#endif

int select(int nfds, fd_set *readfds, fd_set *writefds, fd_set *exceptfds, struct timeval *timeout);

#ifdef __cplusplus
}
#endif

#endif /* PSP2_COMPAT_SYS_SELECT_H */
