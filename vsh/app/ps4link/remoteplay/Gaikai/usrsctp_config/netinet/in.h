#ifndef GAIKAI_USRSCTP_NETINET_IN_H
#define GAIKAI_USRSCTP_NETINET_IN_H

#include <sys/types.h>
#include <sys/socket.h>
#include <net.h>

#define IPPROTO_IP     0
#define IPPROTO_ICMP   1
#define IPPROTO_TCP    6
#define IPPROTO_UDP    17
#define IPPROTO_IPV6   41
#define IPPROTO_SCTP   132
#define IPPROTO_RAW    255

#define INADDR_ANY        ((in_addr_t)0x00000000)
#define INADDR_BROADCAST  ((in_addr_t)0xffffffff)
#define INADDR_NONE       ((in_addr_t)0xffffffff)
#define INADDR_LOOPBACK   ((in_addr_t)0x7f000001)
#define IN_MULTICAST(a)   ((((uint32_t)(a)) & 0xf0000000U) == 0xe0000000U)
#define IN_EXPERIMENTAL(a) ((((uint32_t)(a)) & 0xf0000000U) == 0xf0000000U)
#define IN_CLASSD(a)      IN_MULTICAST(a)

#define IPPORT_RESERVED   1024
#define INET_ADDRSTRLEN   16
#define INET6_ADDRSTRLEN  46

#define IP_TOS            3
#define IP_TTL            4
#define IP_HDRINCL        2
#define IP_RECVDSTADDR    7
#define IP_PKTINFO        26
#define IP_DONTFRAG       67

struct in_addr {
	in_addr_t s_addr;
};

struct in6_addr {
	union {
		uint8_t  __u6_addr8[16];
		uint16_t __u6_addr16[8];
		uint32_t __u6_addr32[4];
	} __u6_addr;
};
#define s6_addr   __u6_addr.__u6_addr8
#define s6_addr16 __u6_addr.__u6_addr16
#define s6_addr32 __u6_addr.__u6_addr32

struct sockaddr_in {
	uint8_t        sin_len;
	sa_family_t    sin_family;
	in_port_t      sin_port;
	struct in_addr sin_addr;
	char           sin_zero[8];
};

struct sockaddr_in6 {
	uint8_t         sin6_len;
	sa_family_t     sin6_family;
	in_port_t       sin6_port;
	uint32_t        sin6_flowinfo;
	struct in6_addr sin6_addr;
	uint32_t        sin6_scope_id;
};

struct in_pktinfo {
	int            ipi_ifindex;
	struct in_addr ipi_spec_dst;
	struct in_addr ipi_addr;
};

#define htons(x) sceNetHtons(x)
#define htonl(x) sceNetHtonl(x)
#define ntohs(x) sceNetNtohs(x)
#define ntohl(x) sceNetNtohl(x)

#endif
