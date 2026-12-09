/*
 * libsonyc: <net/route.h>, the routing table entry and flags of Linux's SIOCADDRT and
 * SIOCDELRT.
 */
#ifndef _NET_ROUTE_H_
#define _NET_ROUTE_H_

#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>

struct rtentry {
	unsigned long	 :32;
	struct sockaddr	 rt_dst;	/* the target */
	struct sockaddr	 rt_gateway;	/* the gateway (RTF_GATEWAY) */
	struct sockaddr	 rt_genmask;	/* the target's network mask */
	unsigned short	 rt_flags;
	short		 :16;
	unsigned long	 :32;
	unsigned char	 rt_tos;
	unsigned char	 rt_class;
	short		 :16;
	short		 rt_metric;	/* the metric, plus one */
	char		*rt_dev;	/* the interface's name */
	unsigned long	 rt_mtu;	/* the route's MTU */
	unsigned long	 rt_window;	/* TCP's window clamp */
	unsigned short	 rt_irtt;	/* the initial round trip time */
};
#define rt_mss	rt_mtu

#define RTF_UP		0x0001		/* the route is usable */
#define RTF_GATEWAY	0x0002		/* the destination is a gateway */
#define RTF_HOST	0x0004		/* a host entry (a network one otherwise) */
#define RTF_REINSTATE	0x0008		/* reinstated after a timeout */
#define RTF_DYNAMIC	0x0010		/* made by a redirect */
#define RTF_MODIFIED	0x0020		/* changed by a redirect */
#define RTF_MTU		0x0040		/* its own MTU */
#define RTF_MSS		RTF_MTU
#define RTF_WINDOW	0x0080		/* its own window clamp */
#define RTF_IRTT	0x0100		/* its own initial round trip time */
#define RTF_REJECT	0x0200		/* rejects packets */

/* IPv6's entry, and its flags */
struct in6_rtmsg {
	struct in6_addr	rtmsg_dst;
	struct in6_addr	rtmsg_src;
	struct in6_addr	rtmsg_gateway;
	u_int32_t	rtmsg_type;
	u_int16_t	rtmsg_dst_len;
	u_int16_t	rtmsg_src_len;
	u_int32_t	rtmsg_metric;
	unsigned long	rtmsg_info;
	u_int32_t	rtmsg_flags;
	int		rtmsg_ifindex;
};

#define RTF_DEFAULT	0x00010000	/* the default, learned by neighbour discovery */
#define RTF_ALLONLINK	0x00020000	/* a fallback: every destination is on the link */
#define RTF_ADDRCONF	0x00040000	/* made by address configuration */
#define RTF_NONEXTHOP	0x00200000	/* without a next hop */
#define RTF_EXPIRES	0x00400000
#define RTF_CACHE	0x01000000	/* a cache entry */
#define RTF_FLOW	0x02000000	/* a flow's route */
#define RTF_POLICY	0x04000000	/* a policy route */

#endif /* _NET_ROUTE_H_ */
