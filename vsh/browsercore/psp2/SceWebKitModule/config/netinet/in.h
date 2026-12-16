#ifndef WEBKIT_CONFIG_NETINET_IN_H
#define WEBKIT_CONFIG_NETINET_IN_H

#include <sys/socket.h>
#include <stdint.h>

typedef uint16_t in_port_t;
typedef uint32_t in_addr_t;

#define IPPROTO_IP   0
#define IPPROTO_ICMP 1
#define IPPROTO_IGMP 2
#define IPPROTO_TCP  6
#define IPPROTO_UDP  17

#define INADDR_ANY       ((in_addr_t)0x00000000)
#define INADDR_BROADCAST ((in_addr_t)0xFFFFFFFF)
#define INADDR_LOOPBACK  ((in_addr_t)0x7F000001)
#define INADDR_NONE      ((in_addr_t)0xFFFFFFFF)

#define INET_ADDRSTRLEN 16

struct in_addr {
	in_addr_t s_addr;
};

struct sockaddr_in {
	uint8_t sin_len;
	sa_family_t sin_family;
	in_port_t sin_port;
	struct in_addr sin_addr;
	char sin_zero[8];
};

#ifdef __cplusplus
extern "C" {
#endif

uint16_t sceNetHtons(uint16_t hostshort);
uint16_t sceNetNtohs(uint16_t netshort);
uint32_t sceNetHtonl(uint32_t hostlong);
uint32_t sceNetNtohl(uint32_t netlong);

#ifdef __cplusplus
}
#endif

static __inline uint16_t htons(uint16_t v)
{
	return sceNetHtons(v);
}

static __inline uint16_t ntohs(uint16_t v)
{
	return sceNetNtohs(v);
}

static __inline uint32_t htonl(uint32_t v)
{
	return sceNetHtonl(v);
}

static __inline uint32_t ntohl(uint32_t v)
{
	return sceNetNtohl(v);
}

#endif /* WEBKIT_CONFIG_NETINET_IN_H */
