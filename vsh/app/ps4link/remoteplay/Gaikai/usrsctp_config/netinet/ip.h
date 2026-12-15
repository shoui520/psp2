#ifndef GAIKAI_USRSCTP_NETINET_IP_H
#define GAIKAI_USRSCTP_NETINET_IP_H

#include <sys/types.h>
#include <netinet/in.h>

#define IPVERSION 4
#define MAXTTL    255
#define IPDEFTTL  64

#define IP_RF      0x8000
#define IP_DF      0x4000
#define IP_MF      0x2000
#define IP_OFFMASK 0x1fff

#define IPTOS_ECN_NOTECT 0x00
#define IPTOS_ECN_ECT1   0x01
#define IPTOS_ECN_ECT0   0x02
#define IPTOS_ECN_CE     0x03
#define IPTOS_ECN_MASK   0x03

struct ip {
	u_char         ip_hl:4, ip_v:4;
	u_char         ip_tos;
	u_short        ip_len;
	u_short        ip_id;
	u_short        ip_off;
	u_char         ip_ttl;
	u_char         ip_p;
	u_short        ip_sum;
	struct in_addr ip_src, ip_dst;
};

#endif
