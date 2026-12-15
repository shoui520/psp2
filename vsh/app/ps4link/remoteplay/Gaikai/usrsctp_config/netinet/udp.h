#ifndef GAIKAI_USRSCTP_NETINET_UDP_H
#define GAIKAI_USRSCTP_NETINET_UDP_H

#include <sys/types.h>

struct udphdr {
	uint16_t uh_sport;
	uint16_t uh_dport;
	uint16_t uh_ulen;
	uint16_t uh_sum;
};

#endif
