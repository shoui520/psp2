#include "SctpTransport.h"
#include "ByteOrder.h"
#include "CriticalSection.h"
#include "heap.h"

#include <map>
#include <string>
#include <string.h>
#include <utility>

extern "C" {
struct mbuf {
	struct mbuf *m_next;
	struct mbuf *m_nextpkt;
	char *m_data;
	int m_len;
	int m_type;
	int m_flags;
	int m_pad;
	void *m_rcvif;
	int m_pkthdr_len;
};

struct sctp_radix_node {
	void *rn_mklist;
	void *rn_parent;
	int16_t rn_bit;
	char rn_bmask;
	uint8_t rn_flags;
	int rn_off;
	void *rn_key;
	void *rn_mask;
	void *rn_dupedkey;
};

struct sctp_rt_metrics {
	uint64_t rmx_mtu;
	uint64_t rmx_expire;
	uint64_t rmx_pksent;
};

struct sctp_rtentry {
	struct sctp_radix_node rt_nodes[2];
	void *rt_gateway;
	uint32_t rt_flags;
	void *rt_ifp;
	void *rt_ifa;
	struct sctp_rt_metrics rt_rmx;
	int32_t rt_refcnt;
	void *rt_genmask;
	void *rt_llinfo;
	void *rt_gwroute;
	void *rt_parent;
	void *rt_mtx;
};

struct sctp_ifa_hdr {
	void *next_ifa_next;
	void *next_ifa_prev;
	void *next_bucket_next;
	void *next_bucket_prev;
	void *ifn_p;
	void *ifa;
	uint8_t address[28];
	uint32_t refcount;
};

struct sctp_in4_addr {
	uint8_t sin_len;
	uint8_t sin_family;
	uint16_t sin_port;
	uint32_t sin_addr;
	uint8_t sin_zero[8];
};

struct sctp_ipv4_hdr {
	uint8_t ip_vhl;
	uint8_t ip_tos;
	uint16_t ip_len;
	uint16_t ip_id;
	uint16_t ip_off;
	uint8_t ip_ttl;
	uint8_t ip_p;
	uint16_t ip_sum;
	uint32_t ip_src;
	uint32_t ip_dst;
};

struct sctp_udp_hdr {
	uint16_t uh_sport;
	uint16_t uh_dport;
	uint16_t uh_ulen;
	uint16_t uh_sum;
};

struct sctp_common_hdr {
	uint16_t src_port;
	uint16_t dest_port;
	uint32_t v_tag;
	uint32_t checksum;
};

struct mbuf *m_pullup(struct mbuf *n, int len);
void m_adj(struct mbuf *mp, int req_len);
void m_freem(struct mbuf *m);
struct mbuf *sctp_get_mbuf_for_msg(unsigned int space_needed, int want_header, int how, int allonebuf, int type);
void sctp_input_with_port(struct mbuf *i_pak, int off, uint16_t port);
void *sctp_add_addr_to_vrf(uint32_t vrf_id, void *ifn, uint32_t ifn_index, uint32_t ifn_type, const char *if_name, void *ifa, void *addr, uint32_t ifa_flags, int dynamic_add);
void sctp_del_addr_from_vrf(uint32_t vrf_id, void *addr, uint32_t ifn_index, const char *if_name);
void sctp_free_ifa(void *sctp_ifap);
uint32_t sctp_userspace_get_mtu_from_ifn(uint32_t if_index, int af);
uint32_t sctp_get_mtu_from_ifn(void *ifn, uint32_t if_index, int af);
void recv_thread_init(void);
void recv_thread_destroy(void);
void *sctp_source_address_selection(void *inp, void *stcb, struct sctp_rtentry **ro_rt, void *net, int non_asoc_addr_ok, uint32_t vrf_id);
void sctp_gaikai_ip_output(int *result, struct mbuf *o_pak, void *ro, void *stcb, uint32_t vrf_id);
}

class SctpInterface {
public:
	SctpInterface(uint32_t vrfId, const IpAddress &ip, const std::string &name);
	~SctpInterface();

	struct sctp_ifa_hdr *getIfa();
	struct sctp_ifa_hdr *registerIfa(uint32_t vrfId);
	bool addPeerSender(SctpPacketSender *sender, const IpAddress &ip, uint16_t port);
	bool addPortSender(SctpPacketSender *sender, uint16_t port);
	bool removeSender(SctpPacketSender *sender);
	SctpPacketSender *findSender(const IpAddress &ip, uint16_t dstPort, uint16_t srcPort);

	const IpAddress &getLocalIp() const { return m_localIp; }

private:
	uint32_t m_vrfId;
	struct sctp_in4_addr m_sockaddr;
	struct sctp_ifa_hdr *m_ifa;
	IpAddress m_localIp;
	std::string m_name;
	std::map<std::pair<IpAddress, uint16_t>, SctpPacketSender *> m_peerSenders;
	std::map<uint16_t, SctpPacketSender *> m_portSenders;
};

static CriticalSection g_sctpLock;
static SctpInterface *g_sctpInterface = 0;
static int g_sctpRecvRunning = 0;

SctpInterface::SctpInterface(uint32_t vrfId, const IpAddress &ip, const std::string &name)
	: m_vrfId(vrfId),
	  m_ifa(0),
	  m_localIp(ip),
	  m_name(name),
	  m_peerSenders(),
	  m_portSenders()
{
	memset(&m_sockaddr, 0, sizeof(m_sockaddr));
	if (ip.getFamily() != 0 || ip.isZero()) {
		m_sockaddr.sin_len = sizeof(m_sockaddr);
		m_sockaddr.sin_family = 2;
		m_sockaddr.sin_addr = *static_cast<const uint32_t *>(m_localIp.getAddr());
	}
}

SctpInterface::~SctpInterface()
{
	if (m_ifa != 0) {
		sctp_del_addr_from_vrf(0, &m_sockaddr, m_vrfId, m_name.c_str());
		__sync_fetch_and_sub(&m_ifa->refcount, 1);
		sctp_free_ifa(m_ifa);
	}
}

struct sctp_ifa_hdr *SctpInterface::getIfa()
{
	struct sctp_ifa_hdr *ifa = m_ifa;
	__sync_fetch_and_add(&ifa->refcount, 1);
	return ifa;
}

struct sctp_ifa_hdr *SctpInterface::registerIfa(uint32_t vrfId)
{
	if (m_sockaddr.sin_family == 2) {
		m_ifa = static_cast<struct sctp_ifa_hdr *>(
			sctp_add_addr_to_vrf(vrfId, 0, m_vrfId, 0, m_name.c_str(), 0, &m_sockaddr, 0, 0));
		if (m_ifa != 0)
			__sync_fetch_and_add(&m_ifa->refcount, 1);
	}
	return m_ifa;
}

bool SctpInterface::addPeerSender(SctpPacketSender *sender, const IpAddress &ip, uint16_t port)
{
	if (sender == 0)
		return false;

	std::pair<IpAddress, uint16_t> key(ip, gk_hton16(port));
	if (m_peerSenders.find(key) != m_peerSenders.end())
		return false;

	m_peerSenders[key] = sender;
	return true;
}

bool SctpInterface::addPortSender(SctpPacketSender *sender, uint16_t port)
{
	if (sender == 0)
		return false;

	if (m_portSenders.find(port) != m_portSenders.end())
		return false;

	m_portSenders[gk_hton16(port)] = sender;
	return true;
}

bool SctpInterface::removeSender(SctpPacketSender *sender)
{
	for (std::map<std::pair<IpAddress, uint16_t>, SctpPacketSender *>::iterator it = m_peerSenders.begin();
		it != m_peerSenders.end();) {
		if (it->second == sender)
			m_peerSenders.erase(it++);
		else
			++it;
	}

	for (std::map<uint16_t, SctpPacketSender *>::iterator it = m_portSenders.begin();
		it != m_portSenders.end(); ++it) {
		if (it->second == sender) {
			m_portSenders.erase(it++);
			return true;
		}
	}

	return false;
}

SctpPacketSender *SctpInterface::findSender(const IpAddress &ip, uint16_t dstPort, uint16_t srcPort)
{
	if (!m_peerSenders.empty()) {
		std::pair<IpAddress, uint16_t> key(ip, dstPort);
		std::map<std::pair<IpAddress, uint16_t>, SctpPacketSender *>::iterator it = m_peerSenders.find(key);
		if (it != m_peerSenders.end())
			return it->second;
	}

	if (!m_portSenders.empty()) {
		std::map<uint16_t, SctpPacketSender *>::iterator it = m_portSenders.find(srcPort);
		if (it != m_portSenders.end())
			return it->second;
	}

	return 0;
}

extern "C" uint32_t sctp_userspace_get_mtu_from_ifn(uint32_t if_index, int af)
{
	(void)if_index;
	(void)af;
	return 1454;
}

extern "C" void *sctp_source_address_selection(void *inp, void *stcb, struct sctp_rtentry **ro_rt, void *net, int non_asoc_addr_ok, uint32_t vrf_id)
{
	(void)inp;
	(void)stcb;
	(void)net;
	(void)non_asoc_addr_ok;
	(void)vrf_id;
	if (*ro_rt == 0) {
		if (*ro_rt != 0) {
			(*ro_rt)->rt_refcnt++;
		} else {
			*ro_rt = static_cast<struct sctp_rtentry *>(gk_malloc(sizeof(struct sctp_rtentry)));
			if (*ro_rt != 0) {
				memset(*ro_rt, 0, sizeof(struct sctp_rtentry));
				(*ro_rt)->rt_refcnt = 1;
				(*ro_rt)->rt_rmx.rmx_mtu = 1500;
			}
		}
	}

	AutoLock lock(&g_sctpLock);
	return g_sctpInterface->getIfa();
}

extern "C" uint32_t sctp_get_mtu_from_ifn(void *ifn, uint32_t if_index, int af)
{
	(void)ifn;
	return sctp_userspace_get_mtu_from_ifn(if_index, af);
}

extern "C" void recv_thread_init(void)
{
}

extern "C" void recv_thread_destroy(void)
{
	AutoLock lock(&g_sctpLock);
	g_sctpRecvRunning = 0;
	delete g_sctpInterface;
	g_sctpInterface = 0;
}

extern "C" void sctp_gaikai_ip_output(int *result, struct mbuf *o_pak, void *ro, void *stcb, uint32_t vrf_id)
{
	(void)ro;
	(void)stcb;
	(void)vrf_id;

	IpAddress dstIp;
	uint16_t dstPort = gk_hton16(0);
	*result = 0;

	struct mbuf *m = o_pak;
	int hdrLen = sizeof(struct sctp_ipv4_hdr);
	if (m->m_len < hdrLen) {
		m = m_pullup(m, hdrLen);
		if (m == 0)
			return;
	}

	struct sctp_ipv4_hdr *ipHdr = reinterpret_cast<struct sctp_ipv4_hdr *>(m->m_data);
	bool isUdp = (ipHdr->ip_p == 17);
	SceNetInAddr inAddr;
	inAddr.s_addr = ipHdr->ip_dst;
	dstIp = inAddr;

	if (isUdp) {
		hdrLen = sizeof(struct sctp_ipv4_hdr) + sizeof(struct sctp_udp_hdr);
		if (m->m_len < hdrLen) {
			m = m_pullup(m, hdrLen);
			if (m == 0)
				return;
			ipHdr = reinterpret_cast<struct sctp_ipv4_hdr *>(m->m_data);
		}
		struct sctp_udp_hdr *udpHdr = reinterpret_cast<struct sctp_udp_hdr *>(ipHdr + 1);
		dstPort = udpHdr->uh_dport;
	}

	m_adj(m, hdrLen);
	if (m->m_len < static_cast<int>(sizeof(struct sctp_common_hdr))) {
		m = m_pullup(m, sizeof(struct sctp_common_hdr));
		if (m == 0)
			return;
	}

	int totalLen = m->m_pkthdr_len;
	NetBuffer buf;
	for (struct mbuf *cur = m; cur != 0; cur = cur->m_next)
		buf.append(cur->m_data, cur->m_len);

	if (static_cast<int>(buf.m_totalSize) == totalLen) {
		struct sctp_common_hdr *sctpHdr = reinterpret_cast<struct sctp_common_hdr *>(m->m_data);
		AutoLock lock(&g_sctpLock);
		if (g_sctpInterface != 0) {
			SctpPacketSender *sender = g_sctpInterface->findSender(dstIp, dstPort, sctpHdr->src_port);
			if (sender != 0) {
				uint16_t overridePort = sender->getDestPort();
				if (overridePort != 0)
					sctpHdr->dest_port = overridePort;
				sender->sendSctpPacket(result, buf, dstIp, dstPort, 0);
			} else {
				*result = 1021;
			}
		}
	}

	m_freem(o_pak);
}

bool sctpTransportAddPeerSender(SctpPacketSender *sender, const IpAddress &ip, uint16_t port)
{
	AutoLock lock(&g_sctpLock);
	if (g_sctpInterface != 0)
		return g_sctpInterface->addPeerSender(sender, ip, port);
	return false;
}

bool sctpTransportAddPortSender(SctpPacketSender *sender, uint16_t port)
{
	AutoLock lock(&g_sctpLock);
	if (g_sctpInterface != 0)
		return g_sctpInterface->addPortSender(sender, port);
	return false;
}

bool sctpTransportRemoveSender(SctpPacketSender *sender)
{
	AutoLock lock(&g_sctpLock);
	if (g_sctpInterface != 0)
		return g_sctpInterface->removeSender(sender);
	return false;
}

bool sctpTransportInit(const IpAddress &localIp)
{
	AutoLock lock(&g_sctpLock);
	if (g_sctpInterface != 0)
		return false;

	g_sctpInterface = new SctpInterface(0, localIp, std::string("GaikaiSocket"));
	g_sctpInterface->registerIfa(0);
	return true;
}

void sctpTransportReceive(const void *data, size_t len, const IpAddress &srcIp, uint16_t srcPort, bool rewritePort)
{
	IpAddress localIp;
	{
		AutoLock lock(&g_sctpLock);
		if (g_sctpInterface == 0)
			return;
		localIp = g_sctpInterface->getLocalIp();
	}

	const size_t ipHdrSize = sizeof(struct sctp_ipv4_hdr);
	size_t firstChunkTotal = (len + ipHdrSize <= 2048) ? (len + ipHdrSize) : 2048;
	size_t firstPayload = firstChunkTotal - ipHdrSize;

	struct mbuf *head = sctp_get_mbuf_for_msg(firstChunkTotal, 1, 1, 1, 1);
	if (head == 0)
		return;

	const char *bytes = static_cast<const char *>(data);
	memcpy(head->m_data + ipHdrSize, bytes, firstPayload);
	head->m_len = static_cast<int>(firstChunkTotal);
	head->m_pkthdr_len = static_cast<int>(len + ipHdrSize);

	struct mbuf *tail = head;
	size_t offset = firstPayload;
	while (offset < len) {
		size_t chunk = (len - offset <= 2048) ? (len - offset) : 2048;
		struct mbuf *next = sctp_get_mbuf_for_msg(chunk, 0, 1, 1, 1);
		if (next == 0) {
			m_freem(head);
			return;
		}
		memcpy(next->m_data, bytes + offset, chunk);
		next->m_len = static_cast<int>(chunk);
		tail->m_next = next;
		tail = next;
		offset += 2048;
	}

	if (rewritePort && head->m_len >= static_cast<int>(ipHdrSize + sizeof(struct sctp_common_hdr))) {
		struct sctp_common_hdr *sctpHdr = reinterpret_cast<struct sctp_common_hdr *>(head->m_data + ipHdrSize);
		sctpHdr->src_port = srcPort;
	}

	struct sctp_ipv4_hdr *ipHdr = reinterpret_cast<struct sctp_ipv4_hdr *>(head->m_data);
	memset(ipHdr, 0, ipHdrSize);
	ipHdr->ip_vhl = (ipHdr->ip_vhl & 0x0f) | 0x40;
	ipHdr->ip_len = static_cast<uint16_t>(len);
	ipHdr->ip_src = *static_cast<const uint32_t *>(srcIp.getAddr());
	ipHdr->ip_dst = *static_cast<const uint32_t *>(localIp.getAddr());

	sctp_input_with_port(head, static_cast<int>(ipHdrSize), srcPort);
}
