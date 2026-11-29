#include <sys/param.h>
#include <sys/socket.h>
#include <lib/libkern/libkern.h>
#include <net/if.h>
#include <net/if_ether.h>
#include <netinet/in.h>
#include <netinet/in_systm.h>
#include <netinet/ip.h>
#include <netinet/ip_var.h>
#include <netinet/ip_icmp.h>

#include "stand.h"
#include "net.h"
#include "netif.h"
#include "nbl_mach.h"

/*
 * ICMP echo, as udp.c's sendudp() and readudp() do UDP: the caller's buffers leave room in
 * front of the ICMP message for its IP header and the Ethernet header (aligning the IP header).
 */
#define	PING_HEADROOM	(2 + ETHER_SIZE + sizeof(struct ip))
#define	PING_BUFSIZE	256	/* what is sent and read */
#define	PING_MAXDATA	212	/* the data an echo carries at most */
#define	PING_TIMEOUT	800	/* ms an echo is waited for */

/*
 * Send the ICMP message `pkt' (`len' bytes) to d->destip: its length, or -1.
 */
static ssize_t
sendicmp(d, pkt, len)
	struct iodesc *d;
	void *pkt;
	size_t len;
{
	ssize_t cc;
	struct ip *ip;
	u_char *ea;
	int index = d->io_netif->nif_index;

	ip = (struct ip *)pkt - 1;
	len += sizeof(*ip);

	memset(ip, 0, sizeof(*ip));

	ip->ip_v = IPVERSION;			/* half-char */
	ip->ip_hl = sizeof(*ip) >> 2;		/* half-char */
	ip->ip_len = htons(len);
	ip->ip_p = IPPROTO_ICMP;		/* char */
	ip->ip_ttl = IPDEFTTL;			/* char */
	memcpy(&ip->ip_src, &d->myip, sizeof(ip->ip_src));
	memcpy(&ip->ip_dst, &d->destip, sizeof(ip->ip_dst));
	ip->ip_sum = in_cksum(ip, sizeof(*ip));	 /* short, but special */

	if (ip->ip_dst.s_addr == INADDR_BROADCAST || ip->ip_src.s_addr == 0 ||
	    netmask[index] == 0 || SAMENET(ip->ip_src, ip->ip_dst, netmask[index]))
		ea = arpwhohas(d, ip->ip_dst);
	else
		ea = arpwhohas(d, gateip[index]);
	if (ea == NULL) {
		printf("sendicmp: destination host unreachable\n");
		return (-1);
	}

	cc = sendether(d, ip, len, ea, ETHERTYPE_IP);
	if (cc == -1)
		return (-1);
	if (cc != len)
		panic("sendicmp: bad write (%d != %d)", cc, len);
	return (cc - sizeof(*ip));
}

/*
 * Receive an ICMP message into `pkt' (`len' bytes), waiting `tleft' seconds: its length, or
 * -1. ARP requests are answered.
 */
static ssize_t
readicmp(d, pkt, len, tleft)
	struct iodesc *d;
	void *pkt;
	size_t len;
	time_t tleft;
{
	ssize_t n;
	size_t hlen;
	struct ip *ip;
	u_int16_t etype;	/* host order */

	ip = (struct ip *)pkt - 1;

	n = readether(d, ip, len + sizeof(*ip), tleft, &etype);
	if (n == -1 || n < sizeof(*ip))
		return (-1);

	/* Need to respond to ARP requests. */
	if (etype == ETHERTYPE_ARP) {
		struct arphdr *ah = (void *)ip;
		if (ah->ar_op == htons(ARPOP_REQUEST)) {
			/* Send ARP reply */
			arp_reply(d, ah);
		}
		return (-1);
	}

	if (etype != ETHERTYPE_IP)
		return (-1);

	/* Check ip header */
	if (ip->ip_v != IPVERSION || ip->ip_p != IPPROTO_ICMP)
		return (-1);

	hlen = ip->ip_hl << 2;
	if (hlen < sizeof(*ip) || in_cksum(ip, hlen) != 0)
		return (-1);
	if (n < ntohs(ip->ip_len))
		return (-1);
	if (d->myip.s_addr && ip->ip_dst.s_addr != d->myip.s_addr)
		return (-1);

	/* If there were ip options, make them go away */
	if (hlen != sizeof(*ip)) {
		bcopy(((u_char *)ip) + hlen, pkt, len - hlen);
		ip->ip_len = htons(sizeof(*ip));
		n -= hlen - sizeof(*ip);
	}

	n -= sizeof(*ip);
	if (in_cksum(pkt, n) != 0)
		return (-1);
	return (n);
}

/*
 * Send d->destip an echo request (`id', `seq', `len' bytes of data) and wait PING_TIMEOUT ms
 * for its reply: 0 and the reply's data length in `rlen', -1 when `len' is too large, or -2.
 */
int
ping(struct iodesc *d, u_short id, u_short seq, size_t len, int *rlen)
{
	u_char sbuf[PING_BUFSIZE];
	u_char rbuf[PING_BUFSIZE + 8];	/* (Sony's: 8 bytes no reply reaches) */
	struct icmp *icmp, *reply;
	u_char *data;
	u_short sid, sseq;
	u_int start;
	ssize_t n;
	int i;

	if (len > PING_MAXDATA) {
		printf("Error: packet size %d is too large. Maximum is %d\n", len,
		    PING_MAXDATA);
		return (-1);
	}
	memset(sbuf, 0, sizeof(sbuf));
	memset(rbuf, 0, PING_BUFSIZE);

	icmp = (struct icmp *)&sbuf[PING_HEADROOM];
	icmp->icmp_type = ICMP_ECHO;
	icmp->icmp_code = 0;
	icmp->icmp_id = sid = htons(id);
	icmp->icmp_seq = sseq = htons(seq);
	data = icmp->icmp_data;
	for (i = 0; i < len; i++)
		data[i] = (i & 0x3f) + ' ';
	icmp->icmp_cksum = in_cksum(icmp, ICMP_MINLEN + len);

	start = get_msec();
	if ((n = sendicmp(d, icmp, ICMP_MINLEN + len)) == -1)
		return (-2);

	reply = (struct icmp *)&rbuf[PING_HEADROOM];
	while (get_msec() - start < PING_TIMEOUT) {
		n = readicmp(d, reply, PING_BUFSIZE - PING_HEADROOM, 2);
		if (n == -1)
			continue;
		if (reply->icmp_id == sid && reply->icmp_seq == sseq)
			break;
		n = -1;
	}
	if (n == -1)
		return (-2);
	*rlen = n - ICMP_MINLEN;
	return (0);
}
