/*
 * Additional usrsctp routines present in Sony's Gaikai Vita build
 * (older usrsctp revision delta over pristine contrib/usrsctp-9ad9077).
 */

#include <string.h>
#include <netinet/sctp_os.h>
#include <netinet/sctp_header.h>
#include <netinet/sctp_var.h>
#include <netinet/sctputil.h>
#include <user_socketvar.h>

extern int sobind(struct socket *so, struct sockaddr *nam);

struct mbuf *mbufallocfromiov(int iovcnt, const struct iovec *iov)
{
	size_t left = 0;
	size_t total;
	int resv_upfront = sizeof(struct sctp_data_chunk);
	int cancpy;
	int willcpy;
	struct mbuf *m;
	struct mbuf *head;
	int cpsz = 0;
	int i;
	int cur_iov = -1;
	size_t cur_off = 0;
	int m_off;
	const char *src = NULL;

	for (i = 0; i < iovcnt; ++i) {
		left += iov[i].iov_len;
		if (cur_iov == -1 && iov[i].iov_len != 0) {
			cur_iov = i;
			src = (const char *)iov[i].iov_base;
		}
	}
	total = left;
	head = m = sctp_get_mbuf_for_msg((int)(left + resv_upfront), 1, M_WAIT, 0, MT_DATA);
	if (m == NULL) {
		SCTP_PRINTF("%s: ENOMEN: Memory allocation failure\n", __func__);
		return NULL;
	}
	SCTP_BUF_RESV_UF(m, resv_upfront);
	cancpy = M_TRAILINGSPACE(m);
	willcpy = (int)((size_t)cancpy < left ? (size_t)cancpy : left);

	while (left > 0) {
		m_off = 0;
		while (m_off < willcpy) {
			size_t avail = iov[cur_iov].iov_len - cur_off;
			if ((size_t)cancpy < avail) {
				memcpy(mtod(m, char *) + m_off, src, (size_t)cancpy);
				src += cancpy;
				cur_off += (size_t)cancpy;
				break;
			}
			if (avail != 0) {
				memcpy(mtod(m, char *) + m_off, src, avail);
				m_off += (int)avail;
				cancpy -= (int)avail;
			}
			cur_off = 0;
			src = NULL;
			++cur_iov;
			while (cur_iov < iovcnt && iov[cur_iov].iov_len == 0)
				++cur_iov;
			if (cur_iov < iovcnt)
				src = (const char *)iov[cur_iov].iov_base;
		}
		SCTP_BUF_LEN(m) = willcpy;
		left -= (size_t)willcpy;
		cpsz += willcpy;
		if (left > 0) {
			SCTP_BUF_NEXT(m) = sctp_get_mbuf_for_msg((int)left, 0, M_WAIT, 0, MT_DATA);
			if (SCTP_BUF_NEXT(m) == NULL) {
				m_freem(head);
				SCTP_PRINTF("%s: ENOMEN: Memory allocation failure\n", __func__);
				return NULL;
			}
			m = SCTP_BUF_NEXT(m);
			cancpy = M_TRAILINGSPACE(m);
			willcpy = (int)((size_t)cancpy < left ? (size_t)cancpy : left);
		} else {
			SCTP_BUF_NEXT(m) = NULL;
		}
	}
	head->m_pkthdr.len = (int)total;
	return head;
}

int user_bind(struct socket *so, struct sockaddr *nam)
{
	return sobind(so, nam);
}

void sctp_print_address_pkt(struct ip *ip, struct sctphdr *sh)
{
	if (ip->ip_v == IPVERSION) {
		struct sockaddr_in lsa, fsa;

		memset(&lsa, 0, sizeof(lsa));
		lsa.sin_len = sizeof(struct sockaddr_in);
		lsa.sin_family = AF_INET;
		lsa.sin_addr = ip->ip_src;
		lsa.sin_port = sh->src_port;

		memset(&fsa, 0, sizeof(fsa));
		fsa.sin_len = sizeof(struct sockaddr_in);
		fsa.sin_family = AF_INET;
		fsa.sin_addr = ip->ip_dst;
		fsa.sin_port = sh->dest_port;

		SCTP_PRINTF("src: ");
		sctp_print_address((struct sockaddr *)&lsa);
		SCTP_PRINTF("dest: ");
		sctp_print_address((struct sockaddr *)&fsa);
	}
}

void sctp_asconf_get_source_ip(struct mbuf *m, struct sockaddr *sa)
{
	struct ip *iph = mtod(m, struct ip *);
	if (iph->ip_v == IPVERSION) {
		struct sockaddr_in *sin = (struct sockaddr_in *)sa;
		memset(sin, 0, sizeof(struct sockaddr_in));
		sin->sin_family = AF_INET;
		sin->sin_len = sizeof(struct sockaddr_in);
		sin->sin_port = 0;
		sin->sin_addr = iph->ip_src;
	}
}
