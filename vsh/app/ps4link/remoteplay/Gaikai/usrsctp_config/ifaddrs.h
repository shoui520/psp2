#ifndef GAIKAI_USRSCTP_IFADDRS_H
#define GAIKAI_USRSCTP_IFADDRS_H

#include <sys/socket.h>

struct ifaddrs {
	struct ifaddrs  *ifa_next;
	char            *ifa_name;
	unsigned int     ifa_flags;
	struct sockaddr *ifa_addr;
	struct sockaddr *ifa_netmask;
	struct sockaddr *ifa_dstaddr;
	void            *ifa_data;
};

#ifdef __cplusplus
extern "C" {
#endif
int getifaddrs(struct ifaddrs **ifap);
void freeifaddrs(struct ifaddrs *ifa);
#ifdef __cplusplus
}
#endif

#endif
