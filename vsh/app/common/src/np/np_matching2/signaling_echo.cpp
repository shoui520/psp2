/*
 * SceNpMatching2: signaling's echo thread (file name ours). It waits for the network, runs the
 * STUN checks, and answers the peers' echo packets and our pings' ICMP replies on its sockets.
 */

#include <skeleton.h>
#include "signaling.h"

/* the key the STUN server signs its answers with */
static const SceUInt8 s_stunHmacKey[20] = {
	0xA0, 0x07, 0x0E, 0x61, 0xAD, 0x3F, 0xCA, 0x50,
	0x6D, 0xB5, 0xAD, 0x3D, 0x57, 0x13, 0x32, 0xCE,
	0xA7, 0x32, 0x0D, 0x9E
};

void npMatching2SigBuildEchoPacket(SceUInt8 *buf, SceUInt8 pktType, NpSigConn *conn,
	SceUInt32 timeHigh, SceUInt32 timeLow, SceUInt32 peerAddr, SceNetInPort_t peerPort)
{
	SceUInt16 net16;
	SceUInt32 net32;

	sceClibMemset(buf, 0, NP_MATCHING2_SIG_ECHO_PKT_SIZE);
	sceClibMemcpy_safe(&buf[NP_MATCHING2_SIG_ECHO_OFF_TYPE], &pktType, sizeof(pktType));
	sceClibStrncpy((char *)&buf[NP_MATCHING2_SIG_ECHO_OFF_LOCAL_HANDLE],
		conn->localNpId.handle.data, SCE_NP_ONLINEID_MAX_LENGTH);
	sceClibMemcpy_safe(&buf[NP_MATCHING2_SIG_ECHO_OFF_LOCAL_OPT], conn->localNpId.opt,
		sizeof(conn->localNpId.opt));
	sceClibMemcpy_safe(&buf[NP_MATCHING2_SIG_ECHO_OFF_LOCAL_RSV], conn->localNpId.reserved,
		sizeof(conn->localNpId.reserved));
	sceClibStrncpy((char *)&buf[NP_MATCHING2_SIG_ECHO_OFF_PEER_HANDLE],
		conn->peerNpId.handle.data, SCE_NP_ONLINEID_MAX_LENGTH);
	sceClibMemcpy_safe(&buf[NP_MATCHING2_SIG_ECHO_OFF_PEER_OPT], conn->peerNpId.opt,
		sizeof(conn->peerNpId.opt));
	sceClibMemcpy_safe(&buf[NP_MATCHING2_SIG_ECHO_OFF_PEER_RSV], conn->peerNpId.reserved,
		sizeof(conn->peerNpId.reserved));
	net16 = sceNetHtons(conn->localSessionId);
	sceClibMemcpy_safe(&buf[NP_MATCHING2_SIG_ECHO_OFF_LOCAL_SESSION], &net16, sizeof(net16));
	net16 = sceNetHtons(conn->peerSessionId);
	sceClibMemcpy_safe(&buf[NP_MATCHING2_SIG_ECHO_OFF_PEER_SESSION], &net16, sizeof(net16));
	net32 = sceNetHtonl(timeHigh);
	sceClibMemcpy_safe(&buf[NP_MATCHING2_SIG_ECHO_OFF_TIME_HIGH], &net32, sizeof(net32));
	net32 = sceNetHtonl(timeLow);
	sceClibMemcpy_safe(&buf[NP_MATCHING2_SIG_ECHO_OFF_TIME_LOW], &net32, sizeof(net32));

	switch (pktType) {
	case NP_MATCHING2_SIG_ECHO_PKT_REPLY:
		/* where we saw the peer, masked with the session ids */
		net32 = peerAddr ^ sceNetHtonl(((SceUInt32)conn->localSessionId << 16) |
			conn->peerSessionId);
		sceClibMemcpy_safe(&buf[NP_MATCHING2_SIG_ECHO_OFF_ADDR], &net32, sizeof(net32));
		net16 = sceNetHtons(conn->localSessionId) ^ peerPort;
		sceClibMemcpy_safe(&buf[NP_MATCHING2_SIG_ECHO_OFF_PORT], &net16, sizeof(net16));
		break;
	case NP_MATCHING2_SIG_ECHO_PKT_BW_PROBE: {
		/* the bandwidth from the median of the probes' times */
		SceUInt32 sorted[NP_MATCHING2_SIG_BW_SAMPLES];
		SceUInt64 bandwidth;
		int i;

		sceClibMemset(sorted, 0, sizeof(sorted));
		for (i = 0; i < NP_MATCHING2_SIG_BW_SAMPLES; ++i) {
			SceUInt32 sample = conn->bwSamples[i];

			if (sample == 0)
				break;
			for (int pos = 0; pos < NP_MATCHING2_SIG_BW_SAMPLES; ++pos) {
				if (sorted[pos] == 0 || sorted[pos] > sample) {
					for (int j = i; j > pos; --j)
						sorted[j] = sorted[j - 1];
					sorted[pos] = sample;
					break;
				}
			}
		}
		if (i != 0) {
			SceUInt32 median;
			if ((i % 2) != 0)
				median = sorted[(i - 1) / 2];
			else
				median = (sorted[i / 2 - 1] + sorted[i / 2]) >> 1;
			bandwidth = 9184000000ULL / median;
		} else {
			bandwidth = 0;
		}
		net32 = sceNetHtonl((SceUInt32)bandwidth);
		sceClibMemcpy_safe(&buf[NP_MATCHING2_SIG_ECHO_OFF_ADDR], &net32, sizeof(net32));
		break;
	}
	}
}

int _sce_net_i5_signaling_send_pp_probe(struct NpMatching2SigGlobal *g, NpSigConn *conn)
{
	SceUInt64 now = sceKernelGetProcessTimeWide();
	SceUInt8 pkt[NP_MATCHING2_SIG_ECHO_PKT_SIZE + NP_MATCHING2_SIG_BW_PROBE_FILL];
	SceNetSockaddrIn to;
	int off = 0;
	int rem = NP_MATCHING2_SIG_BW_PROBE_FILL;
	int ret;

	npMatching2SigBuildEchoPacket(pkt, NP_MATCHING2_SIG_ECHO_PKT_BW_PROBE, conn,
		(SceUInt32)(now >> 32), (SceUInt32)now, 0, 0);
	while (off < NP_MATCHING2_SIG_BW_PROBE_FILL) {
		SceInt64 filler = (SceInt32)_sce_net_i5_signaling_random();
		sceClibMemcpy_safe(&pkt[NP_MATCHING2_SIG_ECHO_PKT_SIZE + off], &filler,
			rem < (int)sizeof(filler) ? rem : sizeof(filler));
		off += sizeof(filler);
		rem -= sizeof(filler);
	}

	sceClibMemset(&to, 0, sizeof(to));
	to.sin_family = SCE_NET_AF_INET;
	to.sin_addr = conn->peerAddr;
	to.sin_port = conn->peerPort;
	to.sin_vport = sceNetHtons(NP_SIG_ECHO_VPORT_PS3);
	for (int i = 0; i < 2; ++i) {
		ret = sceNetSendto(conn->activeEchoSock, pkt, sizeof(pkt), 0,
			(const SceNetSockaddr *)&to, sizeof(to));
		if (ret < 0)
			return ret;
	}

	/* a burst first, then one every 50 s or so */
	if (conn->bwBurstCount >= NP_MATCHING2_SIG_BW_PROBE_BURST) {
		SceNpCommon_40724BEA(&g->calloutCtx, &conn->bwCallout,
			_sce_net_i5_signaling_random() / 108 + 50000000u, _sce_net_i5_signaling_pp_probe_timer,
			(void *)conn->connId);
	} else {
		SceNpCommon_40724BEA(&g->calloutCtx, &conn->bwCallout, 500000ULL,
			_sce_net_i5_signaling_pp_probe_timer, (void *)conn->connId);
		++conn->bwBurstCount;
	}
	return ret;
}

/* tells the peer the candidate that answered first and starts the established echoes */
int npMatching2SigSelectCandidate(struct NpMatching2SigGlobal *g, NpSigConn *conn,
	const NpSigCandidate *cand, SceUInt64 now)
{
	NpSigCandidate candCopy;
	NpSigPeerPayload payload;
	int order;
	int ret;

	SceNpCommon_BDCD318E(&g->calloutCtx, &conn->echoCallout, NULL);
	sceClibMemset(&candCopy, 0, sizeof(candCopy));
	sceClibMemcpy_safe(&candCopy, cand, sizeof(candCopy));
	candCopy.next = NULL;
	sceClibMemset(&payload, 0, sizeof(payload));
	payload.sessionId1 = conn->localSessionId;
	payload.sessionId2 = conn->peerSessionId;
	sceClibMemcpy_safe(payload.key, conn->localKey, sizeof(payload.key));
	payload.candidates = &candCopy;
	ret = npMatching2SigSendPeerMsg(conn, NP_MATCHING2_SIG_PEER_MSG_SELECT, &payload);
	if (ret >= 0) {
		ret = sceNpCmpNpIdInOrder(&conn->localNpId, &conn->peerNpId, &order);
		if (ret >= 0) {
			/* the lower NP id's choice wins */
			if (order >= 0) {
				conn->mappedPort = cand->mappedPort;
				conn->mappedAddr = cand->mappedAddr;
				conn->peerAddr = cand->addr;
				conn->peerPort = cand->port;
				conn->activeEchoSock = cand->sock;
				conn->activeLocalPort = cand->localPort;
			}
			conn->deadlineTime = now + 60000000ULL;
			for (int i = 0; i < NP_MATCHING2_SIG_RTT_HISTORY; ++i) {
				if (i < cand->recvCount)
					conn->rttHistory[i] = cand->rtt;
				else if (i < cand->sentCount)
					conn->rttHistory[i] = 0;
				else
					conn->rttHistory[i] = -1;
			}
			conn->rttSampleCount = cand->sentCount;
			conn->pendingRtt = -1;
			npMatching2SigConnSetState(conn, NP_SIG_STATE_SELECT_SENT);
			SceNpCommon_40724BEA(&g->calloutCtx, &conn->echoCallout, 10000000ULL,
				_sce_net_i5_signaling_echo_request_timer, (void *)conn->connId);
		}
	}
	return ret;
}

/* the echo timer: probe the candidates, pick one, or keep the chosen one alive */
void npMatching2SigHandleEchoTimeout(struct NpMatching2SigGlobal *g, struct NpMatching2SigMsg msg)
{
	NpSigConn *conn = NULL;
	SceNetSockaddrIn to;
	SceUInt8 pkt[NP_MATCHING2_SIG_ECHO_PKT_SIZE];
	int ret;

	ret = _sce_net_i5_signaling_get_conn(g, msg.subject, &conn);
	if (ret < 0)
		goto out;

	{
		SceUInt64 now = sceKernelGetProcessTimeWide();
		switch ((SceUInt32)conn->state) {
		case NP_SIG_STATE_PROBING:
			if (now > conn->deadlineTime) {
				NpSigCandidate *best = NULL;
				for (NpSigCandidate *c = conn->candidates; c != NULL; c = c->next) {
					if ((c->flags & 1u) != 0 &&
					    (best == NULL ||
					     (SceInt32)c->type < (SceInt32)best->type))
						best = c;
				}
				if (best == NULL) {
					ret = SCE_NP_MATCHING2_SIGNALING_ERROR_PEER_UNREACHABLE;
					goto out;
				}
				ret = npMatching2SigSelectCandidate(g, conn, best, now);
				if (ret < 0)
					goto out;
			} else {
				npMatching2SigBuildEchoPacket(pkt, NP_MATCHING2_SIG_ECHO_PKT_REQUEST, conn,
					(SceUInt32)(now >> 32), (SceUInt32)now, 0, 0);
				sceClibMemset(&to, 0, sizeof(to));
				to.sin_family = SCE_NET_AF_INET;
				for (NpSigCandidate *c = conn->candidates; c != NULL; c = c->next) {
					if ((c->flags & 2u) != 0)
						continue;
					if ((conn->flags & NP_SIG_CONN_FLAG_SKIP_REFLEXIVE) != 0 &&
					    c->type == 3u)
						continue;
					to.sin_addr = c->addr;
					to.sin_port = c->port;
					to.sin_vport = sceNetHtons(NP_SIG_ECHO_VPORT_PS3);
					if (c->sock < 0) {
						c->sock = g->echoSock;
						c->localPort = g->localPort;
						if (conn->echoSock >= 0 && c->type != 1u) {
							c->sock = conn->echoSock;
							c->localPort = conn->connLocalPort;
						}
					}
					ret = sceNetSendto(c->sock, pkt, sizeof(pkt), 0,
						(const SceNetSockaddr *)&to, sizeof(to));
					if (ret < 0)
						ret = 0;
					++c->sentCount;
				}
				SceNpCommon_40724BEA(&g->calloutCtx, &conn->echoCallout, 500000ULL,
					_sce_net_i5_signaling_echo_request_timer, (void *)conn->connId);
			}
			if ((conn->flags & NP_SIG_CONN_FLAG_OWNS_STUN_LOCK) != 0) {
				g->connStunBusy = 0;
				conn->flags &= ~NP_SIG_CONN_FLAG_OWNS_STUN_LOCK;
			}
			break;
		case NP_SIG_STATE_SELECT_SENT:
		case NP_SIG_STATE_WAIT_SELECT:
		case NP_SIG_STATE_ESTABLISHED:
			if (now <= conn->deadlineTime) {
				if (conn->activeEchoSock >= 0) {
					npMatching2SigBuildEchoPacket(pkt, NP_MATCHING2_SIG_ECHO_PKT_REQUEST, conn,
						(SceUInt32)(now >> 32), (SceUInt32)now, 0, 0);
					sceClibMemset(&to, 0, sizeof(to));
					to.sin_family = SCE_NET_AF_INET;
					to.sin_addr = conn->peerAddr;
					to.sin_port = conn->peerPort;
					to.sin_vport = sceNetHtons(NP_SIG_ECHO_VPORT_PS3);
					ret = sceNetSendto(conn->activeEchoSock, pkt, sizeof(pkt), 0,
						(const SceNetSockaddr *)&to, sizeof(to));
					if (ret >= 0) {
						SceUInt32 idx = conn->rttSampleCount;
						conn->rttSampleCount = idx + 1;
						conn->rttHistory[idx % NP_MATCHING2_SIG_RTT_HISTORY] =
							conn->pendingRtt;
						conn->pendingRtt = 0;
						SceNpCommon_40724BEA(&g->calloutCtx, &conn->echoCallout,
							10000000ULL, _sce_net_i5_signaling_echo_request_timer,
							(void *)conn->connId);
					}
				} else {
					SceNpCommon_40724BEA(&g->calloutCtx, &conn->echoCallout, 10000000ULL,
						_sce_net_i5_signaling_echo_request_timer, (void *)conn->connId);
				}
			} else {
				ret = SCE_NP_MATCHING2_SIGNALING_ERROR_TIMEOUT;
			}
			break;
		}
	}

out:
	if (conn != NULL) {
		if (ret < 0)
			_sce_net_i5_signaling_conn_terminate_proc(g, conn, ret, NP_MATCHING2_SIG_TERM_REASON_FAILED);
		if (conn != NULL)
			_sce_net_i5_signaling_release_conn(g, conn);
	}
}

/* a ping's try: an ICMP echo request, or our ping packet when the peer has an echo port */
void npMatching2SigSendPing(struct NpMatching2SigGlobal *g, struct NpMatching2SigMsg msg)
{
	struct NpMatching2SigPing *ping = NULL;
	struct NpMatching2SigCtx *ctx = NULL;
	int ret;

	ret = npMatching2SigPingLookup(g, msg.subject, &ping);
	if (ret >= 0) {
		if (ping->sentCount > NP_MATCHING2_SIG_PING_RETRY_MAX) {
			ret = SCE_NP_MATCHING2_SIGNALING_ERROR_TIMEOUT;
		} else if (ping->port == 0) {
			union NpMatching2SigIcmpPacket pkt;
			struct NpMatching2SigIcmpHeader hdr;
			SceNetSockaddrIn to;
			SceUInt64 now = sceKernelGetProcessTimeWide();
			SceUInt32 timeHigh;
			SceUInt32 timeLow;
			int sum = 0;

			sceClibMemset(&pkt, 0, sizeof(pkt));
			sceClibMemset(&hdr, 0, sizeof(hdr));
			hdr.type = NP_MATCHING2_SIG_ICMP_ECHO_REQUEST;
			hdr.code = 0;
			hdr.id = sceNetHtons(ping->pingId);
			hdr.seq = sceNetHtons(ping->sentCount);
			sceClibMemcpy_safe(&pkt, &hdr, sizeof(hdr));
			timeHigh = sceNetHtonl((SceUInt32)(now >> 32));
			timeLow = sceNetHtonl((SceUInt32)now);
			sceClibMemcpy_safe(&pkt.bytes[NP_MATCHING2_SIG_ICMP_OFF_TIME_HIGH], &timeHigh,
				sizeof(timeHigh));
			sceClibMemcpy_safe(&pkt.bytes[NP_MATCHING2_SIG_ICMP_OFF_TIME_LOW], &timeLow,
				sizeof(timeLow));
			const SceUInt16 *word = pkt.words;
			for (int len = sizeof(pkt); len > 1; len -= sizeof(*word))
				sum += *word++;
			sum = (sum & 0xFFFF) + (sum >> 16);
			sum += sum >> 16;
			hdr.checksum = ~sum;
			sceClibMemcpy_safe(&pkt, &hdr, sizeof(hdr));
			to.sin_family = SCE_NET_AF_INET;
			to.sin_addr = ping->addr;
			ret = sceNetSendto(g->icmpSock, &pkt, sizeof(pkt), 0, (const SceNetSockaddr *)&to,
				sizeof(to));
			if (ret >= 0)
				++ping->sentCount;
		} else {
			SceUInt8 pkt[NP_MATCHING2_SIG_PING_PKT_SIZE];
			SceUInt8 pktType;
			SceUInt16 net16;
			SceUInt32 timeHigh;
			SceUInt32 timeLow;
			SceUInt64 now;
			SceNetSockaddrIn to;

			sceClibMemset(pkt, 0, sizeof(pkt));
			pktType = NP_MATCHING2_SIG_ECHO_PKT_PING;
			sceClibMemcpy_safe(pkt, &pktType, sizeof(pktType));
			net16 = sceNetHtons(ping->pingId);
			sceClibMemcpy_safe(&pkt[NP_MATCHING2_SIG_PING_OFF_ID], &net16, sizeof(net16));
			net16 = sceNetHtons(ping->sentCount);
			sceClibMemcpy_safe(&pkt[NP_MATCHING2_SIG_PING_OFF_SEQ], &net16, sizeof(net16));
			now = sceKernelGetProcessTimeWide();
			timeHigh = sceNetHtonl((SceUInt32)(now >> 32));
			timeLow = sceNetHtonl((SceUInt32)now);
			sceClibMemcpy_safe(&pkt[NP_MATCHING2_SIG_PING_OFF_TIME_HIGH], &timeHigh,
				sizeof(timeHigh));
			sceClibMemcpy_safe(&pkt[NP_MATCHING2_SIG_PING_OFF_TIME_LOW], &timeLow,
				sizeof(timeLow));
			to.sin_family = SCE_NET_AF_INET;
			to.sin_addr = ping->addr;
			to.sin_port = sceNetHtons(ping->port);
			to.sin_vport = sceNetHtons(NP_SIG_ECHO_VPORT_PS3);
			ret = sceNetSendto(g->echoSock, pkt, sizeof(pkt), 0, (const SceNetSockaddr *)&to,
				sizeof(to));
			if (ret >= 0)
				++ping->sentCount;
		}
	}
	if (ret >= 0) {
		/* the next try in a second */
		SceNpCommon_40724BEA(&g->calloutCtx, &ping->callout, 1000000ULL,
			npMatching2SigCalloutPing, (void *)ping->pingId);
		npMatching2SigPingRelease(g, ping);
	} else if (ping != NULL) {
		if (_sce_net_i5_signaling_get_ctx(g, ping->ctxId, &ctx) == 0) {
			npMatching2SigNotifyPing(ret, NULL, ping->arg);
			_sce_net_i5_signaling_release_ctx(g, ctx);
		}
		npMatching2SigPingRelease(g, ping);
		npMatching2SigPingRemove(g, msg.subject);
	}
}

void npMatching2SigHandleEchoMsg(struct NpMatching2SigGlobal *g, struct NpMatching2SigMsg msg)
{
	SceUInt8 pkt[NP_MATCHING2_SIG_ECHO_PKT_SIZE];

	switch (msg.type) {
	case NP_SIG_MSG_ECHO_TIMER:
		npMatching2SigHandleEchoTimeout(g, msg);
		break;
	case NP_SIG_MSG_ECHO_REQ: {
		/* a peer's echo request: learn its address as a candidate and answer it */
		NpSigEchoEventData *ev = (NpSigEchoEventData *)msg.data[0];
		NpSigConn *conn = NULL;
		SceNetSockaddrIn to;
		int ret = _sce_net_i5_signaling_get_conn(g, msg.subject, &conn);

		if (ret >= 0) {
			switch ((SceUInt32)conn->state) {
			case NP_SIG_STATE_PROBING: {
				NpSigCandidate *c;
				for (c = conn->candidates; c != NULL; c = c->next) {
					if (c->addr.s_addr == ev->srcAddr.s_addr && c->port == ev->srcPort)
						break;
				}
				if (c == NULL) {
					c = (NpSigCandidate *)npMatching2Malloc(sizeof(*c));
					if (c == NULL) {
						ret = SCE_NP_MATCHING2_SIGNALING_ERROR_OUT_OF_MEMORY;
						break;
					}
					sceClibMemset(c, 0, sizeof(*c));
					c->type = 2u;
					c->addr = ev->srcAddr;
					c->port = ev->srcPort;
					c->next = conn->candidates;
					c->sock = ev->sock;
					c->localPort = g->localPort;
					if (conn->echoSock == ev->sock)
						c->localPort = conn->connLocalPort;
					conn->candidates = c;
				}
			}
				/* then answered like the other states */
			case NP_SIG_STATE_SELECT_SENT:
			case NP_SIG_STATE_WAIT_SELECT:
			case NP_SIG_STATE_ESTABLISHED:
				npMatching2SigBuildEchoPacket(pkt, NP_MATCHING2_SIG_ECHO_PKT_REPLY, conn,
					ev->tsHigh, ev->tsLow, ev->srcAddr.s_addr, ev->srcPort);
				sceClibMemset(&to, 0, sizeof(to));
				to.sin_family = SCE_NET_AF_INET;
				to.sin_addr = ev->srcAddr;
				to.sin_port = ev->srcPort;
				to.sin_vport = ev->srcVport;
				ret = sceNetSendto(ev->sock, pkt, sizeof(pkt), 0,
					(const SceNetSockaddr *)&to, sizeof(to));
				if (ret < 0)
					ret = 0;
				break;
			}
		}
		if (conn != NULL) {
			if (ret < 0)
				_sce_net_i5_signaling_conn_terminate_proc(g, conn, ret, NP_MATCHING2_SIG_TERM_REASON_FAILED);
			if (conn != NULL)
				_sce_net_i5_signaling_release_conn(g, conn);
		}
		if (ev != NULL)
			npMatching2Free(ev);
		break;
	}
	case NP_SIG_MSG_ECHO_REP: {
		/* the answer to our echo: the round trip, and the candidate that works */
		NpSigEchoEventData *ev = (NpSigEchoEventData *)msg.data[0];
		NpSigConn *conn = NULL;

		if (_sce_net_i5_signaling_get_conn(g, msg.subject, &conn) >= 0) {
			SceUInt64 now = sceKernelGetProcessTimeWide();
			SceUInt64 rtt = now - ev->tsLow;

			switch ((SceUInt32)conn->state) {
			case NP_SIG_STATE_PROBING: {
				NpSigCandidate *cand;
				for (cand = conn->candidates; cand != NULL; cand = cand->next) {
					if (cand->addr.s_addr == ev->srcAddr.s_addr &&
					    cand->port == ev->srcPort)
						break;
				}
				if (cand != NULL) {
					++cand->recvCount;
					if ((cand->flags & 1u) == 0) {
						cand->flags |= 1u;
						cand->mappedAddr = ev->mappedAddr;
						cand->mappedPort = ev->mappedPort;
						cand->rtt = (SceInt32)rtt;
						/* worse candidates stop being probed */
						for (NpSigCandidate *c = conn->candidates; c != NULL;
						     c = c->next) {
							if ((SceInt32)c->type > (SceInt32)cand->type)
								c->flags |= 2u;
						}
						NpSigCandidate *better;
						for (better = conn->candidates; better != NULL;
						     better = better->next) {
							if ((SceInt32)better->type < (SceInt32)cand->type)
								break;
						}
						if (better == NULL) {
							npMatching2SigSelectCandidate(g, conn, cand, now);
						} else {
							/* give the better ones a second to answer */
							if (conn->deadlineTime > now + 1000000ULL)
								conn->deadlineTime = now + 1000000ULL;
						}
					}
				}
				break;
			}
			case NP_SIG_STATE_SELECT_SENT:
			case NP_SIG_STATE_WAIT_SELECT:
			case NP_SIG_STATE_ESTABLISHED:
				if (conn->peerAddr.s_addr == ev->srcAddr.s_addr &&
				    conn->peerPort == ev->srcPort) {
					conn->deadlineTime = now + 60000000ULL;
					conn->pendingRtt = (SceInt32)rtt;
				}
				break;
			}
		}
		if (conn != NULL)
			_sce_net_i5_signaling_release_conn(g, conn);
		if (ev != NULL)
			npMatching2Free(ev);
		break;
	}
	case NP_SIG_MSG_BW_PROBE: {
		NpSigConn *conn = NULL;
		int ret = _sce_net_i5_signaling_get_conn(g, msg.subject, &conn);

		if (ret >= 0 && conn->state == NP_SIG_STATE_ESTABLISHED)
			ret = _sce_net_i5_signaling_send_pp_probe(g, conn);
		if (conn != NULL) {
			if (ret < 0)
				_sce_net_i5_signaling_conn_terminate_proc(g, conn, ret, NP_MATCHING2_SIG_TERM_REASON_FAILED);
			if (conn != NULL)
				_sce_net_i5_signaling_release_conn(g, conn);
		}
		break;
	}
	case NP_MATCHING2_SIG_MSG_PING:
		npMatching2SigSendPing(g, msg);
		break;
	case NP_MATCHING2_SIG_MSG_PING_REPLY: {
		/* the ICMP echo reply: the round trip for the title */
		struct NpMatching2SigPing *ping = NULL;
		struct NpMatching2SigCtx *ctx = NULL;
		int ret = npMatching2SigPingLookup(g, msg.subject, &ping);

		if (ret >= 0) {
			SceNpCommon_BDCD318E(&g->calloutCtx, &ping->callout, NULL);
			_sce_net_i5_signaling_get_ctx(g, ping->ctxId, &ctx);
			if (ctx != NULL) {
				ping->rtt = msg.data[0];
				npMatching2SigNotifyPing(ret, &ping->rtt, ping->arg);
				_sce_net_i5_signaling_release_ctx(g, ctx);
			}
		}
		if (ping != NULL) {
			npMatching2SigPingRelease(g, ping);
			npMatching2SigPingRemove(g, msg.subject);
		}
		break;
	}
	}
}
static void npMatching2SigParseEchoPacket(struct NpMatching2SigEchoPacketInfo *info,
	const SceUInt8 *buf)
{
	/* Sony's clear covers only the pointer's size; every field read is written below */
	sceClibMemset(info, 0, sizeof(info));
	sceClibMemcpy_safe(&info->type, &buf[NP_MATCHING2_SIG_ECHO_OFF_TYPE], sizeof(info->type));
	switch (info->type) {
	case NP_MATCHING2_SIG_ECHO_PKT_REQUEST:
	case NP_MATCHING2_SIG_ECHO_PKT_REPLY:
	case NP_MATCHING2_SIG_ECHO_PKT_BW_PROBE:
		sceClibMemcpy_safe(info->srcNpId.handle.data,
			&buf[NP_MATCHING2_SIG_ECHO_OFF_LOCAL_HANDLE], SCE_NP_ONLINEID_MAX_LENGTH);
		sceClibMemcpy_safe(info->srcNpId.opt, &buf[NP_MATCHING2_SIG_ECHO_OFF_LOCAL_OPT],
			sizeof(info->srcNpId.opt));
		sceClibMemcpy_safe(info->srcNpId.reserved, &buf[NP_MATCHING2_SIG_ECHO_OFF_LOCAL_RSV],
			sizeof(info->srcNpId.reserved));
		sceClibMemcpy_safe(info->dstNpId.handle.data,
			&buf[NP_MATCHING2_SIG_ECHO_OFF_PEER_HANDLE], SCE_NP_ONLINEID_MAX_LENGTH);
		sceClibMemcpy_safe(info->dstNpId.opt, &buf[NP_MATCHING2_SIG_ECHO_OFF_PEER_OPT],
			sizeof(info->dstNpId.opt));
		sceClibMemcpy_safe(info->dstNpId.reserved, &buf[NP_MATCHING2_SIG_ECHO_OFF_PEER_RSV],
			sizeof(info->dstNpId.reserved));
		sceClibMemcpy_safe(&info->srcSessionId, &buf[NP_MATCHING2_SIG_ECHO_OFF_LOCAL_SESSION],
			sizeof(info->srcSessionId));
		sceClibMemcpy_safe(&info->dstSessionId, &buf[NP_MATCHING2_SIG_ECHO_OFF_PEER_SESSION],
			sizeof(info->dstSessionId));
		sceClibMemcpy_safe(&info->timeHigh, &buf[NP_MATCHING2_SIG_ECHO_OFF_TIME_HIGH],
			sizeof(info->timeHigh));
		sceClibMemcpy_safe(&info->timeLow, &buf[NP_MATCHING2_SIG_ECHO_OFF_TIME_LOW],
			sizeof(info->timeLow));
		break;
	case NP_MATCHING2_SIG_ECHO_PKT_PING:
	case NP_MATCHING2_SIG_ECHO_PKT_PING_REPLY:
		sceClibMemcpy_safe(&info->srcSessionId, &buf[NP_MATCHING2_SIG_PING_OFF_ID],
			sizeof(info->srcSessionId));
		sceClibMemcpy_safe(&info->dstSessionId, &buf[NP_MATCHING2_SIG_PING_OFF_SEQ],
			sizeof(info->dstSessionId));
		sceClibMemcpy_safe(&info->timeHigh, &buf[NP_MATCHING2_SIG_PING_OFF_TIME_HIGH],
			sizeof(info->timeHigh));
		sceClibMemcpy_safe(&info->timeLow, &buf[NP_MATCHING2_SIG_PING_OFF_TIME_LOW],
			sizeof(info->timeLow));
		break;
	}
	switch (info->type) {
	case NP_MATCHING2_SIG_ECHO_PKT_REPLY:
		/* unmask where the peer saw us */
		sceClibMemcpy_safe(&info->mappedAddr, &buf[NP_MATCHING2_SIG_ECHO_OFF_ADDR],
			sizeof(info->mappedAddr));
		info->mappedAddr ^= sceNetHtonl(((SceUInt32)sceNetNtohs(info->srcSessionId) << 16) |
			sceNetNtohs(info->dstSessionId));
		sceClibMemcpy_safe(&info->mappedPort, &buf[NP_MATCHING2_SIG_ECHO_OFF_PORT],
			sizeof(info->mappedPort));
		info->mappedPort ^= info->srcSessionId;
		break;
	case NP_MATCHING2_SIG_ECHO_PKT_BW_PROBE:
		sceClibMemcpy_safe(&info->bandwidth, &buf[NP_MATCHING2_SIG_ECHO_OFF_ADDR],
			sizeof(info->bandwidth));
		break;
	}
}

/* one packet off an echo socket: answer a ping, time a ping's reply, or post a peer's echo */
int npMatching2SigRecvEchoPacket(struct NpMatching2SigGlobal *g, int sock)
{
	SceNetSocklen_t fromlen = sizeof(SceNetSockaddrIn);
	NpSigConn *conn = NULL;
	struct NpMatching2SigPing *ping = NULL;
	SceSize sent;
	struct NpMatching2SigMsg msg;
	SceNetSockaddrIn from;
	struct NpMatching2SigEchoPacketInfo info;
	SceUInt8 buf[2048];
	int ret;

	ret = sceNetRecvfrom(sock, buf, sizeof(buf), 0, (SceNetSockaddr *)&from, &fromlen);
	if (ret >= 0) {
		SceUInt64 now = sceKernelGetProcessTimeWide();

		npMatching2SigParseEchoPacket(&info, buf);
		switch (info.type) {
		case NP_MATCHING2_SIG_ECHO_PKT_PING: {
			/* sent straight back as the reply */
			SceUInt8 pktType = NP_MATCHING2_SIG_ECHO_PKT_PING_REPLY;

			sceClibMemcpy_safe(buf, &pktType, sizeof(pktType));
			ret = sceNetSendto(sock, buf, NP_MATCHING2_SIG_PING_PKT_SIZE, 0,
				(const SceNetSockaddr *)&from, sizeof(from));
			if (ret < 0)
				break;
			return 0;
		}
		case NP_MATCHING2_SIG_ECHO_PKT_PING_REPLY:
			/* Sony looks the ping up by the reply's try, not its id */
			if (npMatching2SigPingLookup(g, sceNetNtohs(info.dstSessionId) |
				NP_MATCHING2_SIG_PING_ID_FLAG, &ping) >= 0) {
				SceUInt64 sentTime = ((SceUInt64)sceNetNtohl(info.timeHigh) << 32) |
					sceNetNtohl(info.timeLow);

				msg.type = NP_MATCHING2_SIG_MSG_PING_REPLY;
				msg.subject = ping->pingId;
				msg.data[0] = (SceUInt32)(now - sentTime);
				sceKernelSendMsgPipe(g->eventPipeId, &msg, sizeof(msg), 1, &sent, NULL);
				npMatching2SigPingRelease(g, ping);
			}
			return 0;
		default: {
			SceUInt32 msgType;
			NpSigEchoEventData *ev;

			if (_sce_net_i5_signaling_get_conn_by_npid(g, &info.dstNpId, &info.srcNpId, &conn) < 0) {
				ret = 0;
				break;
			}
			if (conn->peerSessionId != sceNetNtohs(info.srcSessionId) ||
			    conn->localSessionId != sceNetNtohs(info.dstSessionId)) {
				ret = 0;
				break;
			}
			switch (info.type) {
			case NP_MATCHING2_SIG_ECHO_PKT_REQUEST:
				msgType = NP_SIG_MSG_ECHO_REQ;
				goto post;
			case NP_MATCHING2_SIG_ECHO_PKT_REPLY:
				msgType = NP_SIG_MSG_ECHO_REP;
				goto post;
			case NP_MATCHING2_SIG_ECHO_PKT_BW_PROBE: {
				/* a burst's packets time the link; the peer reports what it measured */
				SceUInt64 stamp = ((SceUInt64)sceNetNtohl(info.timeHigh) << 32) |
					sceNetNtohl(info.timeLow);

				if (conn->lastBwStamp == stamp) {
					SceUInt32 delta = (SceUInt32)(now - conn->lastBwRecvTime);
					SceUInt8 idx = conn->bwSampleIdx++;

					conn->bwSamples[idx] = delta;
					conn->bwSampleIdx = (SceUInt8)((int)conn->bwSampleIdx %
						NP_MATCHING2_SIG_BW_SAMPLES);
				} else {
					conn->lastBwStamp = stamp;
					conn->lastBwRecvTime = now;
				}
				conn->bandwidth = info.bandwidth;
				break;
			}
			}
			ret = 0;
			break;
post:
			ev = (NpSigEchoEventData *)npMatching2Malloc(sizeof(*ev));
			if (ev != NULL) {
				ev->srcAddr = from.sin_addr;
				ev->srcPort = from.sin_port;
				ev->srcVport = from.sin_vport;
				ev->mappedAddr.s_addr = info.mappedAddr;
				ev->mappedPort = info.mappedPort;
				ev->tsHigh = sceNetNtohl(info.timeHigh);
				ev->tsLow = sceNetNtohl(info.timeLow);
				ev->sock = sock;
				msg.type = msgType;
				msg.subject = conn->connId;
				msg.data[0] = (SceUInt32)ev;
				ret = sceKernelSendMsgPipe(g->eventPipeId, &msg, sizeof(msg), 1, &sent, NULL);
				if (ret < 0)
					npMatching2Free(ev);
			} else {
				ret = 0;
			}
			break;
		}
		}
	}
	if (conn != NULL)
		_sce_net_i5_signaling_release_conn(g, conn);
	return ret;
}

int _sce_net_i5_signaling_echo_thread(SceSize args, void *argp)
{
	struct NpMatching2SigGlobal *g = *(struct NpMatching2SigGlobal **)argp;
	int restart;

	(void)args;
	do {
		int reopen;
		do {
			/* each pass opens the sockets and serves them until told to stop or reopen */
			restart = 0;
			reopen = 0;

			SceNetCtlNatInfo natInfo;
			int netReady = 0;
			for (;;) {
				int netState = 0;
				if (g->echoStopFlag != 0 || SceNetCtl_E8E8DF18(&netState) < 0)
					break;
				sceClibMemset(&natInfo, 0, sizeof(natInfo));
				natInfo.size = sizeof(natInfo);
				if (sceNetCtlGetNatInfo(&natInfo) < 0)
					break;
				if (netState == 4 && natInfo.stun_status != 0) {
					netReady = 1;
					break;
				}
				sceKernelDelayThread(100000);
			}
			if (netReady == 0)
				break;

			int stunSock = sceNetSocket("SceNpMatching2SignalingStun", SCE_NET_AF_INET,
				SCE_NET_SOCK_DGRAM, 0);
			if (stunSock < 0)
				break;
			int optval = 1;
			if (sceNetSetsockopt(stunSock, SCE_NET_SOL_SOCKET, 4865, &optval,
					sizeof(optval)) < 0)
				break;

			SceNetSockaddrIn addr;
			sceClibMemset(&addr, 0, sizeof(addr));
			addr.sin_family = SCE_NET_AF_INET;
			if ((g->stunFlags & 1u) != 0)
				addr.sin_port = 0;
			else
				addr.sin_port = sceNetHtons(npMatching2SigGetPort());
			addr.sin_addr.s_addr = 0;

			SceNetSocklen_t namelen = sizeof(addr);
			if (sceNetBind(stunSock, (const SceNetSockaddr *)&addr, sizeof(addr)) < 0) {
				sceNetSocketClose(stunSock);
				break;
			}
			if (sceNetGetsockname(stunSock, (SceNetSockaddr *)&addr, &namelen) < 0) {
				sceNetSocketClose(stunSock);
				break;
			}

			g->stunSock = stunSock;
			g->localPort = addr.sin_port;
			g->natStatus = (SceUInt16)natInfo.nat_type;

			NetStunAuthOpt stunOpt;
			char stunHost[33];
			SceNpId npId;
			sceClibMemset(&stunOpt, 0, sizeof(stunOpt));
			sceClibMemset(stunHost, 0, sizeof(stunHost));
			sceClibMemset(&npId, 0, sizeof(npId));
			if (sceNpManagerGetNpId(&npId) >= 0) {
				stunHost[0] = (char)npId.opt[2];
				stunHost[1] = (char)npId.opt[3];
			} else {
				stunHost[0] = 'u';
				stunHost[1] = 's';
			}
			sceClibStrlcat(stunHost, ".", sizeof(stunHost));
			sceClibStrlcat(stunHost, g->npEnv, sizeof(stunHost));
			sceClibStrlcat(stunHost, ".", sizeof(stunHost));
			sceClibStrncat(stunHost, "stun.playstation.net", sizeof(stunHost));

			stunOpt.useXorMapped = 1;
			stunOpt.username = sceNetHtonl(1u);
			sceClibMemcpy_safe(stunOpt.hmacKey, s_stunHmacKey, sizeof(stunOpt.hmacKey));

			if (_sce_net_stun_create_context(g->threadPriority, g->cpuAffinityMask, stunHost,
					NP_SIG_STUN_PORT, &stunOpt, _sce_net_i5_signaling_stun_handler,
					&g->stunMappedCtxId) < 0)
				break;

			stunOpt.upnpMode = ((g->stunFlags & 1u) != 0) ? 1u : 3u;
			if (_sce_net_stun_create_context(g->threadPriority, g->cpuAffinityMask, stunHost,
					NP_SIG_STUN_PORT, &stunOpt, _sce_net_i5_signaling_stun_handler,
					&g->stunNatCtxId) < 0)
				break;

			struct NpMatching2SigMsg msg;
			SceSize sent;
			msg.type = NP_SIG_MSG_START_NAT_CHECK;
			sceKernelSendMsgPipe(g->eventPipeId, &msg, sizeof(msg), 1, &sent, NULL);

			int echoSock = sceNetSocket("SceNpMatching2SignalingEcho", SCE_NET_AF_INET, 6,
				0);
			if (echoSock < 0)
				break;
			g->echoSock = echoSock;
			if (SceNetInternal_333F9CB3(echoSock, 0x800250CFu, &g->localPort) < 0)
				break;
			if (sceNetSetsockopt(g->echoSock, SCE_NET_SOL_SOCKET, 0x100000, &optval,
					sizeof(optval)) < 0)
				break;
			optval = 1;
			if (sceNetSetsockopt(g->echoSock, SCE_NET_SOL_SOCKET, 4865, &optval,
					sizeof(optval)) < 0)
				break;
			if ((npMatching2SigGetOption() & NP_MATCHING2_SIG_OPTION_MASK) != 0)
				sceNetSetsockopt(g->echoSock, SCE_NET_SOL_SOCKET, SCE_NET_SO_BROADCAST,
					&optval, sizeof(optval));
			sceClibMemset(&addr, 0, sizeof(addr));
			addr.sin_addr.s_addr = 0;
			addr.sin_family = SCE_NET_AF_INET;
			addr.sin_port = g->localPort;
			addr.sin_vport = sceNetHtons(NP_SIG_ECHO_VPORT_PS3);
			if (sceNetBind(g->echoSock, (const SceNetSockaddr *)&addr, sizeof(addr)) < 0)
				break;

			int npSock = sceNetSocket("SceNpMatching2SignalingEchoNpport",
				SCE_NET_AF_INET, 6, 0);
			if (npSock < 0)
				break;
			g->echoNpportSock = npSock;
			optval = 1;
			if (sceNetSetsockopt(g->echoNpportSock, SCE_NET_SOL_SOCKET, 0x100000, &optval,
					sizeof(optval)) < 0)
				break;
			optval = 1;
			if (sceNetSetsockopt(g->echoNpportSock, SCE_NET_SOL_SOCKET, 4865, &optval,
					sizeof(optval)) < 0)
				break;
			if ((npMatching2SigGetOption() & NP_MATCHING2_SIG_OPTION_MASK) != 0)
				sceNetSetsockopt(g->echoNpportSock, SCE_NET_SOL_SOCKET,
					SCE_NET_SO_BROADCAST, &optval, sizeof(optval));
			sceClibMemset(&addr, 0, sizeof(addr));
			addr.sin_addr.s_addr = 0;
			addr.sin_family = SCE_NET_AF_INET;
			addr.sin_port = sceNetHtons(NP_SIG_NP_PORT);
			addr.sin_vport = sceNetHtons(NP_SIG_ECHO_VPORT_PS3);
			if (sceNetBind(g->echoNpportSock, (const SceNetSockaddr *)&addr,
					sizeof(addr)) < 0)
				break;

			int icmpSock = sceNetSocket("SceNpMatching2SignalingIcmp", SCE_NET_AF_INET,
				SCE_NET_SOCK_RAW, SCE_NET_IPPROTO_ICMP);
			if (icmpSock < 0)
				break;
			g->icmpSock = icmpSock;

			int serving = 1;
			while (serving != 0) {
				if (g->echoStopFlag != 0) {
					restart = 0;
					break;
				}
				if (g->echoRestartFlag != 0) {
					restart = 1;
					g->echoRestartFlag = 0;
					break;
				}
				if ((g->stunFlags & 2u) != 0) {
					/* the STUN checks want a fresh port: close everything, open again */
					g->stunFlags &= ~2u;
					sceNetSocketClose(g->echoSock);
					g->echoSock = -1;
					sceNetSocketClose(g->echoNpportSock);
					g->echoNpportSock = -1;
					sceNetSocketClose(g->icmpSock);
					g->icmpSock = -1;
					_sce_net_stun_destroy_context(g->stunMappedCtxId);
					g->stunMappedCtxId = 0;
					_sce_net_stun_destroy_context(g->stunNatCtxId);
					g->stunNatCtxId = 0;
					sceNetSocketClose(g->stunSock);
					g->stunSock = -1;
					g->stunFlags |= 1u;
					reopen = 1;
					break;
				}

				int eid = sceNetEpollCreate("SceNpMatching2SignalingEcho", 0);
				if (eid < 0) {
					restart = 0;
					break;
				}

				SceNetEpollEvent ev;
				sceClibMemset(&ev, 0, sizeof(ev));
				restart = 1;
				ev.events = SCE_NET_EPOLLIN;
				ev.data.fd = g->echoSock;
				if (sceNetEpollControl(eid, SCE_NET_EPOLL_CTL_ADD, ev.data.fd, &ev) < 0)
					break;
				ev.data.fd = g->echoNpportSock;
				if (sceNetEpollControl(eid, SCE_NET_EPOLL_CTL_ADD, ev.data.fd, &ev) < 0)
					break;
				ev.data.fd = g->icmpSock;
				if (sceNetEpollControl(eid, SCE_NET_EPOLL_CTL_ADD, ev.data.fd, &ev) < 0)
					break;

				int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
				NpSigConn *conn;
				for (conn = g->echoConnList; conn != NULL; conn = conn->echoNext) {
					ev.data.fd = conn->echoSock;
					if (sceNetEpollControl(eid, SCE_NET_EPOLL_CTL_ADD, ev.data.fd,
							&ev) < 0) {
						if (locked == 0)
							sceKernelUnlockLwMutex(&g->lock, 1);
						break;
					}
				}
				if (conn != NULL)
					break;
				if (locked == 0)
					sceKernelUnlockLwMutex(&g->lock, 1);

				for (int timeout = 200000; ; timeout = 0) {
					int n = sceNetEpollWait(eid, &ev, 1, timeout);
					if (n == 0) {
						sceNetEpollDestroy(eid);
						break;
					}
					if (n < 0) {
						restart = 0;
						serving = 0;
						break;
					}
					int r;
					if (ev.data.fd == g->echoSock) {
						r = npMatching2SigRecvEchoPacket(g, g->echoSock);
					} else if (ev.data.fd == g->echoNpportSock) {
						r = npMatching2SigRecvEchoPacket(g, g->echoNpportSock);
					} else if (ev.data.fd == g->icmpSock) {
						/* an ICMP echo reply to one of our pings: its round trip
						 * goes to the event queue */
						SceUInt32 buf[520];
						r = sceNetRecv(g->icmpSock, buf, 0x800, 0);
						if (r >= 0) {
							SceUInt8 ipHeader[20];
							sceClibMemcpy_safe(ipHeader, buf, sizeof(ipHeader));
							int headerWords = ipHeader[0] & 0xF;
							if (r >= headerWords * 4 + 16) {
								SceUInt16 icmpHeader[4];
								sceClibMemcpy_safe(icmpHeader, &buf[headerWords],
									sizeof(icmpHeader));
								if ((SceUInt8)icmpHeader[0] == 0) {
									SceUInt64 now =
										sceKernelGetProcessTimeWide();
									SceUInt32 id = sceNetHtons(icmpHeader[2]) |
										NP_MATCHING2_SIG_PING_ID_FLAG;
									SceUInt32 sentHigh;
									SceUInt32 sentLow;
									sceClibMemcpy_safe(&sentHigh,
										&buf[headerWords + 2], 4);
									sceClibMemcpy_safe(&sentLow,
										&buf[headerWords + 3], 4);
									SceUInt64 sentTime =
										((SceUInt64)sceNetNtohl(sentHigh)
											<< 32) |
										sceNetNtohl(sentLow);
									struct NpMatching2SigMsg reply;
									SceSize replySent;
									reply.type = NP_MATCHING2_SIG_MSG_PING_REPLY;
									reply.subject = id;
									reply.data[0] = (SceUInt32)(now - sentTime);
									r = sceKernelSendMsgPipe(g->eventPipeId,
										&reply, sizeof(reply), 1,
										&replySent, NULL);
								}
							}
						}
					} else {
						/* a connection's own echo socket: only a dead socket ends
						 * the thread */
						int lck = sceKernelLockLwMutex(&g->lock, 1, NULL);
						for (conn = g->echoConnList; conn != NULL;
								conn = conn->echoNext) {
							if (ev.data.fd == conn->echoSock &&
							    npMatching2SigRecvEchoPacket(g, conn->echoSock) ==
								    SCE_ERROR_ERRNO_EINTR) {
								if (lck == 0)
									sceKernelUnlockLwMutex(&g->lock, 1);
								break;
							}
						}
						if (conn != NULL) {
							restart = 0;
							serving = 0;
							break;
						}
						if (lck == 0)
							sceKernelUnlockLwMutex(&g->lock, 1);
						continue;
					}
					if (r == SCE_ERROR_ERRNO_EINTR) {
						restart = 0;
						serving = 0;
						break;
					}
					if (r < 0) {
						restart = 1;
						serving = 0;
						break;
					}
				}
			}
		} while (reopen != 0);

		if (g->echoSock >= 0) {
			sceNetSocketClose(g->echoSock);
			g->echoSock = -1;
		}
		if (g->echoNpportSock >= 0) {
			sceNetSocketClose(g->echoNpportSock);
			g->echoNpportSock = -1;
		}
		if (g->icmpSock >= 0) {
			sceNetSocketClose(g->icmpSock);
			g->icmpSock = -1;
		}
		if (g->stunMappedCtxId != 0) {
			_sce_net_stun_destroy_context(g->stunMappedCtxId);
			g->stunMappedCtxId = 0;
		}
		if (g->stunNatCtxId != 0) {
			_sce_net_stun_destroy_context(g->stunNatCtxId);
			g->stunNatCtxId = 0;
		}
		if (g->stunSock >= 0) {
			sceNetSocketClose(g->stunSock);
			g->stunSock = -1;
		}
		g->localPort = sceNetHtons(NP_SIG_NP_PORT);
		int ioctlSock = sceNetSocket("SceNpMatching2SignalingIoctl", SCE_NET_AF_INET, 6, 0);
		if (ioctlSock >= 0) {
			SceNetInternal_333F9CB3(ioctlSock, 0x800250CFu, &g->localPort);
			sceNetSocketClose(ioctlSock);
		}
		g->natStatus = 0;
		g->stunFlags = 0;
	} while (restart != 0);

	return 0;
}
