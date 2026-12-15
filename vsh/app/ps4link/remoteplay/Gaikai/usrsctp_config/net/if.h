#ifndef GAIKAI_USRSCTP_NET_IF_H
#define GAIKAI_USRSCTP_NET_IF_H

#include <sys/types.h>
#include <sys/socket.h>

#define IFNAMSIZ     16
#define IFT_LOOP     0x18
#define IFF_UP       0x1
#define IFF_LOOPBACK 0x8

struct ifreq {
	char ifr_name[IFNAMSIZ];
	union {
		struct sockaddr ifru_addr;
		struct sockaddr ifru_dstaddr;
		struct sockaddr ifru_broadaddr;
		short           ifru_flags;
		int             ifru_metric;
		int             ifru_mtu;
		void           *ifru_data;
	} ifr_ifru;
};

#define ifr_addr      ifr_ifru.ifru_addr
#define ifr_dstaddr   ifr_ifru.ifru_dstaddr
#define ifr_broadaddr ifr_ifru.ifru_broadaddr
#define ifr_flags     ifr_ifru.ifru_flags
#define ifr_metric    ifr_ifru.ifru_metric
#define ifr_mtu       ifr_ifru.ifru_mtu
#define ifr_data      ifr_ifru.ifru_data

#endif
