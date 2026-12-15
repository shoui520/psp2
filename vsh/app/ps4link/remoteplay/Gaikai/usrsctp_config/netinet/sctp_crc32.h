#ifndef _NETINET_SCTP_CRC32_H_
#define _NETINET_SCTP_CRC32_H_

#include <stdint.h>

struct mbuf;
static inline uint32_t sctp_calculate_cksum(struct mbuf *m, uint32_t offset)
{
	(void)m;
	(void)offset;
	return 0;
}

#endif
