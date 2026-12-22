/*
 * np_signaling_echo.c: UDP echo sockets, echo/RTT/bandwidth probing, and echo thread.
 */
#include "np_signaling_internal.h"

static const SceUInt8 s_sigStunHmacKey[20] = {
	0xA0, 0x07, 0x0E, 0x61, 0xAD, 0x3F, 0xCA, 0x50,
	0x6D, 0xB5, 0xAD, 0x3D, 0x57, 0x13, 0x32, 0xCE,
	0xA7, 0x32, 0x0D, 0x9E
};

static int sigSelectCandidate(NpSigGlobal *g, NpSigConn *conn, NpSigCandidate *cand,
			      SceUInt64 now);
static void sigHandleEchoTimeout(NpSigGlobal *g, NpSigPipeMsg pipeMsg);
static int sigRecvEchoPacket(NpSigGlobal *g, int sock);

int _sce_net_i5_signaling_create_echo_socket(NpSigGlobal *g, NpSigConn *conn)
{
	SceNetSockaddrIn sa;
	SceNetSocklen_t namelen;
	int optval;
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	int ret;

	int sock = sceNetSocket("SceNpSignalingConnDummy", SCE_NET_AF_INET, SCE_NET_SOCK_DGRAM, 0);
	ret = sock;
	if (sock >= 0) {
		conn->dummySock = sock;
		sceClibMemset(&sa, 0, sizeof(sa));
		sa.sin_family = SCE_NET_AF_INET;
		sa.sin_port = 0;
		sa.sin_addr.s_addr = 0;
		ret = sceNetBind(conn->dummySock, (const SceNetSockaddr *)&sa, sizeof(sa));
		if (ret >= 0) {
			namelen = sizeof(sa);
			ret = sceNetGetsockname(conn->dummySock, (SceNetSockaddr *)&sa, &namelen);
			if (ret >= 0) {
				SceNetInPort_t boundPort = sa.sin_port;
				int echo = sceNetSocket("SceNpSignalingConnEcho", SCE_NET_AF_INET,
							6, 0);
				ret = echo;
				if (echo >= 0) {
					conn->echoSock = echo;
					optval = 1;
					ret = sceNetSetsockopt(echo, SCE_NET_SOL_SOCKET, 0x100000,
							       &optval, sizeof(optval));
					if (ret >= 0) {
						optval = 1;
						ret = sceNetSetsockopt(conn->echoSock,
								       SCE_NET_SOL_SOCKET, 4865,
								       &optval, sizeof(optval));
						if (ret >= 0) {
							sceClibMemset(&sa, 0, sizeof(sa));
							sa.sin_family = SCE_NET_AF_INET;
							sa.sin_port = boundPort;
							sa.sin_addr.s_addr = 0;
							*(SceNetInPort_t *)sa.sin_zero =
								sceNetHtons(NP_SIG_ECHO_VPORT);
							ret = sceNetBind(conn->echoSock,
									 (const SceNetSockaddr *)&sa,
									 sizeof(sa));
							if (ret >= 0) {
								conn->connLocalPort = boundPort;
								conn->echoNext = g->echoConnList;
								g->echoConnList = conn;
								if (locked == 0)
									sceKernelUnlockLwMutex(
										&g->lock, 1);
								return ret;
							}
						}
					}
				}
			}
		}
	}

	if (conn->echoSock >= 0)
		conn->echoSock = -1;
	if (conn->dummySock >= 0) {
		sceNetSocketClose(conn->dummySock);
		conn->dummySock = -1;
	}
	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
	return ret;
}

int sigSendPeerEmptyMsg(NpSigConn *conn, int msgType)
{
	NpSigPeerPayload payload;
	sceClibMemset(&payload, 0, sizeof(payload));
	payload.sessionId1 = conn->localSessionId;
	payload.sessionId2 = conn->peerSessionId;
	return sigSendPeerMsg(conn, msgType, &payload);
}

void sigBuildEchoPacket(char *buf, SceUInt8 pktType, NpSigConn *conn, SceUInt32 tsHigh,
			SceUInt32 tsLow, SceUInt32 peerAddr, SceNetInPort_t peerPort)
{
	SceUInt16 net16;
	SceUInt32 net32;

	sceClibMemset(buf, 0, 88u);
	sceClibMemcpy_safe(buf, &pktType, 1u);
	sceClibStrncpy(buf + 4, conn->localNpId.handle.data, 16u);
	sceClibMemcpy_safe(buf + 20, conn->localNpId.opt, 8u);
	sceClibMemcpy_safe(buf + 28, conn->localNpId.reserved, 8u);
	sceClibStrncpy(buf + 36, conn->peerNpId.handle.data, 16u);
	sceClibMemcpy_safe(buf + 52, conn->peerNpId.opt, 8u);
	sceClibMemcpy_safe(buf + 60, conn->peerNpId.reserved, 8u);

	net16 = sceNetHtons(conn->localSessionId);
	sceClibMemcpy_safe(buf + 68, &net16, 2u);
	net16 = sceNetHtons(conn->peerSessionId);
	sceClibMemcpy_safe(buf + 70, &net16, 2u);
	net32 = sceNetHtonl(tsHigh);
	sceClibMemcpy_safe(buf + 72, &net32, 4u);
	net32 = sceNetHtonl(tsLow);
	sceClibMemcpy_safe(buf + 76, &net32, 4u);

	if (pktType == 2u) {
		SceUInt32 mask = sceNetHtonl(((SceUInt32)conn->localSessionId << 16) |
					     conn->peerSessionId);
		net32 = peerAddr ^ mask;
		sceClibMemcpy_safe(buf + 80, &net32, 4u);
		net16 = sceNetHtons(conn->localSessionId) ^ peerPort;
		sceClibMemcpy_safe(buf + 84, &net16, 2u);
	} else if (pktType == 3u) {
		SceUInt32 sorted[8];
		int count = 0;

		sceClibMemset(sorted, 0, sizeof(sorted));
		for (int i = 0; i < 8; ++i) {
			SceUInt32 sample = conn->bwSamples[i];
			if (sample == 0)
				break;
			int pos = 0;
			while (pos < 8) {
				if (sorted[pos] == 0 || sorted[pos] > sample)
					break;
				++pos;
			}
			if (pos < 8) {
				for (int j = count; j > pos; --j)
					sorted[j] = sorted[j - 1];
				sorted[pos] = sample;
			}
			++count;
		}

		SceUInt32 bw = 0;
		if (count != 0) {
			SceUInt32 median;
			if ((count % 2) != 0)
				median = sorted[(count - 1) / 2];
			else
				median = (sorted[count / 2 - 1] + sorted[count / 2]) >> 1;
			bw = (SceUInt32)(9184000000ULL / (SceUInt64)median);
		}
		net32 = sceNetHtonl(bw);
		sceClibMemcpy_safe(buf + 80, &net32, 4u);
	}
}

int _sce_net_i5_signaling_send_pp_probe(NpSigGlobal *g, NpSigConn *conn)
{
	int disabled = 0;
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);

	for (NpSigCtx *ctx = g->ctxList; ctx != NULL; ctx = ctx->next) {
		if ((ctx->flags & 2u) == 0) {
			disabled = 1;
			break;
		}
	}
	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);

	if (disabled != 0)
		return 0;

	SceUInt64 now = sceKernelGetProcessTimeWide();
	char pkt[88 + 1024];
	sigBuildEchoPacket(pkt, 3u, conn, (SceUInt32)(now >> 32), (SceUInt32)now, 0, 0);

	int off = 0;
	int rem = 1024;
	while (off < 1024) {
		SceInt64 rnd = (SceInt64)(SceInt32)_sce_net_i5_signaling_random();
		SceSize chunk = (rem < 8) ? (SceSize)rem : 8u;
		sceClibMemcpy_safe(pkt + 88 + off, &rnd, chunk);
		off += 8;
		rem -= 8;
	}

	SceNetSockaddrIn to;
	sceClibMemset(&to, 0, sizeof(to));
	to.sin_family = SCE_NET_AF_INET;
	to.sin_addr = conn->peerAddr;
	to.sin_port = conn->peerPort;
	*(SceNetInPort_t *)to.sin_zero = sceNetHtons(NP_SIG_ECHO_VPORT);

	int ret = 0;
	for (int i = 0; i < 2; ++i) {
		ret = sceNetSendto(conn->activeEchoSock, pkt, sizeof(pkt), 0,
				   (const SceNetSockaddr *)&to, sizeof(to));
		if (ret < 0)
			return ret;
	}

	if (conn->bwBurstCount >= 8u) {
		SceUInt32 jitter = _sce_net_i5_signaling_random() / 0x6Cu;
		SceNpCommon_40724BEA(&g->calloutCtx, &conn->bwCallout,
				     (SceUInt64)(jitter + 50000000u), _sce_net_i5_signaling_pp_probe_timer,
				     (void *)(SceUIntPtr)conn->connId);
	} else {
		SceNpCommon_40724BEA(&g->calloutCtx, &conn->bwCallout, 500000ULL,
				     _sce_net_i5_signaling_pp_probe_timer, (void *)(SceUIntPtr)conn->connId);
		++conn->bwBurstCount;
	}
	return ret;
}

static int sigSelectCandidate(NpSigGlobal *g, NpSigConn *conn, NpSigCandidate *cand,
			      SceUInt64 now)
{
	NpSigCandidate candCopy;
	NpSigPeerPayload payload;
	int order = 0;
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
	sigSendPeerMsg(conn, 2, &payload);

	ret = sceNpCmpNpIdInOrder(&conn->localNpId, &conn->peerNpId, &order);
	if (ret >= 0) {
		if (order >= 0) {
			conn->mappedPort = cand->mappedPort;
			conn->mappedAddr = cand->mappedAddr;
			conn->peerAddr = cand->addr;
			conn->peerPort = cand->port;
			conn->activeEchoSock = cand->sock;
			conn->activeLocalPort = cand->localPort;
		}
		conn->deadlineTime = now + 60000000ULL;
		for (int i = 0; i < 6; ++i) {
			if (i < (int)cand->recvCount)
				conn->rttHistory[i] = cand->rtt;
			else if (i < (int)cand->sentCount)
				conn->rttHistory[i] = 0;
			else
				conn->rttHistory[i] = -1;
		}
		conn->rttSampleCount = cand->sentCount;
		conn->pendingRtt = -1;
		sigConnSetState(conn, NP_SIG_STATE_SELECT_SENT);
		SceNpCommon_40724BEA(&g->calloutCtx, &conn->echoCallout, 10000000ULL,
				     _sce_net_i5_signaling_echo_request_timer, (void *)(SceUIntPtr)conn->connId);
	}
	return ret;
}

static void sigHandleEchoTimeout(NpSigGlobal *g, NpSigPipeMsg pipeMsg)
{
	NpSigConn *conn = NULL;
	SceNetSockaddrIn to;
	char msg[88];
	int ret;

	ret = _sce_net_i5_signaling_get_conn(g, pipeMsg.id, &conn);
	if (ret < 0)
		goto done;

	SceUInt64 now = sceKernelGetProcessTimeWide();
	if (conn->state == NP_SIG_STATE_PROBING) {
		if (now <= conn->deadlineTime) {
			sigBuildEchoPacket(msg, 1u, conn, (SceUInt32)(now >> 32), (SceUInt32)now,
					   0, 0);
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
				if (sceNpGetPlatformType(&conn->peerNpId) == 1)
					*(SceNetInPort_t *)to.sin_zero =
						sceNetHtons(NP_SIG_ECHO_VPORT_PS3);
				else
					*(SceNetInPort_t *)to.sin_zero =
						sceNetHtons(NP_SIG_ECHO_VPORT);

				if (c->sock < 0) {
					c->sock = g->echoSock;
					c->localPort = g->localPort;
					if (conn->echoSock >= 0 && c->type != 1u) {
						c->sock = conn->echoSock;
						c->localPort = conn->connLocalPort;
					}
				}
				ret = sceNetSendto(c->sock, msg, sizeof(msg), 0,
						   (const SceNetSockaddr *)&to, sizeof(to));
				if (ret < 0)
					ret = 0;
				++c->sentCount;
			}
			SceNpCommon_40724BEA(&g->calloutCtx, &conn->echoCallout, 500000ULL,
					     _sce_net_i5_signaling_echo_request_timer,
					     (void *)(SceUIntPtr)conn->connId);
			if ((conn->flags & NP_SIG_CONN_FLAG_OWNS_STUN_LOCK) != 0) {
				g->connStunBusy = 0;
				conn->flags &= ~NP_SIG_CONN_FLAG_OWNS_STUN_LOCK;
			}
		} else {
			NpSigCandidate *best = NULL;
			for (NpSigCandidate *c = conn->candidates; c != NULL; c = c->next) {
				if ((c->flags & 1u) != 0 &&
				    (best == NULL || c->type < best->type))
					best = c;
			}
			if (best == NULL) {
				ret = SCE_NP_SIGNALING_ERROR_PEER_UNREACHABLE;
			} else {
				ret = sigSelectCandidate(g, conn, best, now);
				if (ret >= 0 &&
				    (conn->flags & NP_SIG_CONN_FLAG_OWNS_STUN_LOCK) != 0) {
					g->connStunBusy = 0;
					conn->flags &= ~NP_SIG_CONN_FLAG_OWNS_STUN_LOCK;
				}
			}
		}
	} else if (conn->state >= NP_SIG_STATE_SELECT_SENT &&
		   conn->state <= NP_SIG_STATE_ESTABLISHED) {
		if (now <= conn->deadlineTime) {
			if (conn->activeEchoSock < 0) {
				SceNpCommon_40724BEA(&g->calloutCtx, &conn->echoCallout,
						     10000000ULL, _sce_net_i5_signaling_echo_request_timer,
						     (void *)(SceUIntPtr)conn->connId);
			} else {
				sigBuildEchoPacket(msg, 1u, conn, (SceUInt32)(now >> 32),
						   (SceUInt32)now, 0, 0);
				sceClibMemset(&to, 0, sizeof(to));
				to.sin_family = SCE_NET_AF_INET;
				to.sin_addr = conn->peerAddr;
				to.sin_port = conn->peerPort;
				if (sceNpGetPlatformType(&conn->peerNpId) == 1)
					*(SceNetInPort_t *)to.sin_zero =
						sceNetHtons(NP_SIG_ECHO_VPORT_PS3);
				else
					*(SceNetInPort_t *)to.sin_zero =
						sceNetHtons(NP_SIG_ECHO_VPORT);

				ret = sceNetSendto(conn->activeEchoSock, msg, sizeof(msg), 0,
						   (const SceNetSockaddr *)&to, sizeof(to));
				if (ret >= 0) {
					SceUInt32 idx = conn->rttSampleCount;
					conn->rttSampleCount = idx + 1u;
					conn->rttHistory[idx % 6u] = conn->pendingRtt;
					conn->pendingRtt = 0;
					SceNpCommon_40724BEA(&g->calloutCtx, &conn->echoCallout,
							     10000000ULL, _sce_net_i5_signaling_echo_request_timer,
							     (void *)(SceUIntPtr)conn->connId);
				}
			}
		} else {
			ret = SCE_NP_SIGNALING_ERROR_TIMEOUT;
		}
	}

done:
	if (conn != NULL && ret < 0)
		_sce_net_i5_signaling_conn_terminate_proc(g, conn, ret, 3);
	if (conn != NULL)
		_sce_net_i5_signaling_release_conn(g, conn);
}

void sigHandleEchoMsg(NpSigGlobal *g, NpSigPipeMsg msg)
{
	char pkt[88];
	SceNetSockaddrIn to;

	if (msg.type == NP_SIG_MSG_BW_PROBE) {
		NpSigConn *conn = NULL;
		int ret = _sce_net_i5_signaling_get_conn(g, msg.id, &conn);
		if (ret >= 0 && conn->state == NP_SIG_STATE_ESTABLISHED)
			ret = _sce_net_i5_signaling_send_pp_probe(g, conn);
		if (conn != NULL && ret < 0)
			_sce_net_i5_signaling_conn_terminate_proc(g, conn, ret, 3);
		if (conn != NULL)
			_sce_net_i5_signaling_release_conn(g, conn);
		return;
	}

	if (msg.type == NP_SIG_MSG_ECHO_TIMER) {
		sigHandleEchoTimeout(g, msg);
		return;
	}

	if (msg.type == NP_SIG_MSG_ECHO_REQ) {
		NpSigEchoEventData *ev = (NpSigEchoEventData *)(SceUIntPtr)msg.value;
		NpSigConn *conn = NULL;
		int ret = _sce_net_i5_signaling_get_conn(g, msg.id, &conn);
		if (ret >= 0 && conn->state >= NP_SIG_STATE_PROBING &&
		    conn->state <= NP_SIG_STATE_ESTABLISHED) {
			if (conn->state == NP_SIG_STATE_PROBING) {
				NpSigCandidate *found = NULL;
				for (NpSigCandidate *c = conn->candidates; c != NULL; c = c->next) {
					if (c->addr.s_addr == ev->srcAddr.s_addr &&
					    c->port == ev->srcPort) {
						found = c;
						break;
					}
				}
				if (found == NULL) {
					NpSigCandidate *nc =
						(NpSigCandidate *)sigMemAlloc(sizeof(NpSigCandidate));
					if (nc == NULL) {
						ret = SCE_NP_SIGNALING_ERROR_OUT_OF_MEMORY;
						goto req_done;
					}
					sceClibMemset(nc, 0, sizeof(*nc));
					nc->type = 2u;
					nc->addr = ev->srcAddr;
					nc->port = ev->srcPort;
					nc->next = conn->candidates;
					nc->sock = ev->sock;
					nc->localPort = g->localPort;
					if (ev->sock == conn->echoSock)
						nc->localPort = conn->connLocalPort;
					conn->candidates = nc;
				}
			}

			sigBuildEchoPacket(pkt, 2u, conn, ev->tsHigh, ev->tsLow,
					   ev->srcAddr.s_addr, ev->srcPort);
			sceClibMemset(&to, 0, sizeof(to));
			to.sin_family = SCE_NET_AF_INET;
			to.sin_addr = ev->srcAddr;
			to.sin_port = ev->srcPort;
			*(SceNetInPort_t *)to.sin_zero = ev->srcVport;
			ret = sceNetSendto(ev->sock, pkt, sizeof(pkt), 0,
					   (const SceNetSockaddr *)&to, sizeof(to));
			if (ret < 0)
				ret = 0;
		}
req_done:
		if (conn != NULL && ret < 0)
			_sce_net_i5_signaling_conn_terminate_proc(g, conn, ret, 3);
		if (conn != NULL)
			_sce_net_i5_signaling_release_conn(g, conn);
		if (ev != NULL)
			sigMemFree(ev);
		return;
	}

	if (msg.type == NP_SIG_MSG_ECHO_REP) {
		NpSigEchoEventData *ev = (NpSigEchoEventData *)(SceUIntPtr)msg.value;
		NpSigConn *conn = NULL;
		if (_sce_net_i5_signaling_get_conn(g, msg.id, &conn) >= 0) {
			SceUInt64 now = sceKernelGetProcessTimeWide();
			SceInt32 rtt = (SceInt32)((SceUInt32)now - ev->tsLow);
			if (conn->state == NP_SIG_STATE_PROBING) {
				NpSigCandidate *cand = conn->candidates;
				while (cand != NULL) {
					if (cand->addr.s_addr == ev->srcAddr.s_addr &&
					    cand->port == ev->srcPort)
						break;
					cand = cand->next;
				}
				if (cand != NULL) {
					++cand->recvCount;
					if ((cand->flags & 1u) == 0) {
						cand->flags |= 1u;
						cand->mappedAddr = ev->mappedAddr;
						cand->mappedPort = ev->mappedPort;
						cand->rtt = rtt;
						for (NpSigCandidate *c = conn->candidates;
						     c != NULL; c = c->next) {
							if (c->type > cand->type)
								c->flags |= 2u;
						}
						NpSigCandidate *better = NULL;
						for (NpSigCandidate *c = conn->candidates;
						     c != NULL; c = c->next) {
							if (c->type < cand->type) {
								better = c;
								break;
							}
						}
						if (better != NULL) {
							if (conn->deadlineTime > now + 1000000ULL)
								conn->deadlineTime = now + 1000000ULL;
						} else {
							sigSelectCandidate(g, conn, cand, now);
						}
					}
				}
			} else if (conn->state >= NP_SIG_STATE_SELECT_SENT &&
				   conn->state <= NP_SIG_STATE_ESTABLISHED) {
				if (conn->peerAddr.s_addr == ev->srcAddr.s_addr &&
				    conn->peerPort == ev->srcPort) {
					conn->deadlineTime = now + 60000000ULL;
					conn->pendingRtt = rtt;
				}
			}
		}
		if (conn != NULL)
			_sce_net_i5_signaling_release_conn(g, conn);
		if (ev != NULL)
			sigMemFree(ev);
	}
}

static int sigRecvEchoPacket(NpSigGlobal *g, int sock)
{
	SceNetSockaddrIn from;
	SceNetSocklen_t fromlen = sizeof(from);
	NpSigConn *conn = NULL;
	char buf[2048];
	SceNpId srcNpId;
	SceNpId dstNpId;
	SceUInt16 sess1 = 0;
	SceUInt16 sess2 = 0;
	SceUInt32 tsHigh = 0;
	SceUInt32 tsLow = 0;
	SceUInt32 mappedAddr = 0;
	SceUInt16 mappedPort = 0;
	SceUInt8 pktType = 0;
	SceUInt32 bwVal = 0;
	int ret;

	ret = sceNetRecvfrom(sock, buf, sizeof(buf), 0, (SceNetSockaddr *)&from, &fromlen);
	if (ret < 0)
		goto done;

	SceUInt64 now = sceKernelGetProcessTimeWide();
	sceClibMemset(&srcNpId, 0, sizeof(srcNpId));
	sceClibMemset(&dstNpId, 0, sizeof(dstNpId));
	sceClibMemcpy_safe(&pktType, buf, 1u);

	if (pktType >= 1u && pktType <= 3u) {
		sceClibMemcpy_safe(srcNpId.handle.data, buf + 4, 16u);
		sceClibMemcpy_safe(srcNpId.opt, buf + 20, 8u);
		sceClibMemcpy_safe(srcNpId.reserved, buf + 28, 8u);
		sceClibMemcpy_safe(dstNpId.handle.data, buf + 36, 16u);
		sceClibMemcpy_safe(dstNpId.opt, buf + 52, 8u);
		sceClibMemcpy_safe(dstNpId.reserved, buf + 60, 8u);
		sceClibMemcpy_safe(&sess1, buf + 68, 2u);
		sceClibMemcpy_safe(&sess2, buf + 70, 2u);
		sceClibMemcpy_safe(&tsHigh, buf + 72, 4u);
		sceClibMemcpy_safe(&tsLow, buf + 76, 4u);
	}

	if (pktType == 2u) {
		sceClibMemcpy_safe(&mappedAddr, buf + 80, 4u);
		SceUInt16 sessHigh = sceNetNtohs(sess1);
		SceUInt16 sessLow = sceNetNtohs(sess2);
		mappedAddr ^= sceNetHtonl(((SceUInt32)sessHigh << 16) | sessLow);
		sceClibMemcpy_safe(&mappedPort, buf + 84, 2u);
		mappedPort ^= sess1;
	} else if (pktType == 3u) {
		sceClibMemcpy_safe(&bwVal, buf + 80, 4u);
	}

	if (_sce_net_i5_signaling_get_conn_by_npid(g, &dstNpId, &srcNpId, &conn) < 0) {
		ret = 0;
		goto done;
	}

	if (conn->peerSessionId != sceNetNtohs(sess1) ||
	    conn->localSessionId != sceNetNtohs(sess2)) {
		ret = 0;
		goto done;
	}

	SceUInt32 msgType;
	if (pktType == 1u) {
		msgType = NP_SIG_MSG_ECHO_REQ;
	} else if (pktType == 2u) {
		msgType = NP_SIG_MSG_ECHO_REP;
	} else {
		if (pktType == 3u) {
			SceUInt64 stamp = ((SceUInt64)sceNetNtohl(tsHigh) << 32) |
					  (SceUInt64)sceNetNtohl(tsLow);
			if (conn->lastBwStamp == stamp) {
				SceUInt32 delta = (SceUInt32)(now - conn->lastBwRecvTime);
				SceUInt8 idx = conn->bwSampleIdx++;
				conn->bwSamples[idx] = delta;
				conn->bwSampleIdx = (SceUInt8)((int)conn->bwSampleIdx % 8);
			} else {
				conn->lastBwStamp = stamp;
				conn->lastBwRecvTime = now;
			}
			conn->bandwidth = bwVal;
		}
		ret = 0;
		goto done;
	}

	NpSigEchoEventData *ev = (NpSigEchoEventData *)sigMemAlloc(sizeof(NpSigEchoEventData));
	if (ev != NULL) {
		ev->srcAddr = from.sin_addr;
		ev->srcPort = from.sin_port;
		ev->srcVport = *(const SceNetInPort_t *)from.sin_zero;
		ev->mappedAddr.s_addr = mappedAddr;
		ev->mappedPort = mappedPort;
		ev->tsHigh = sceNetNtohl(tsHigh);
		ev->tsLow = sceNetNtohl(tsLow);
		ev->sock = sock;

		NpSigPipeMsg msg;
		SceSize sent;
		msg.type = msgType;
		msg.id = conn->connId;
		msg.value = (SceUInt32)(SceUIntPtr)ev;
		ret = sceKernelSendMsgPipe(g->eventPipeId, &msg, sizeof(msg), 1, &sent, NULL);
		if (ret < 0)
			sigMemFree(ev);
	} else {
		ret = 0;
	}

done:
	if (conn != NULL)
		_sce_net_i5_signaling_release_conn(g, conn);
	return ret;
}

int _sce_net_i5_signaling_echo_thread(SceSize args, void *argp)
{
	(void)args;
	NpSigGlobal *g = *(NpSigGlobal **)argp;
	int restart;

	do {
		for (;;) {
			SceNetCtlNatInfo natInfo;
			for (;;) {
				int netState = 0;
				if (g->echoStopFlag != 0 || SceNetCtl_E8E8DF18(&netState) < 0) {
					restart = 0;
					goto cleanup;
				}
				sceClibMemset(&natInfo, 0, sizeof(natInfo));
				natInfo.size = sizeof(natInfo);
				if (sceNetCtlGetNatInfo(&natInfo) < 0) {
					restart = 0;
					goto cleanup;
				}
				if (netState == 4 && natInfo.stun_status != 0)
					break;
				sceKernelDelayThread(100000);
			}

			int stunSock = sceNetSocket("SceNpSignalingStun", SCE_NET_AF_INET,
						    SCE_NET_SOCK_DGRAM, 0);
			if (stunSock < 0) {
				restart = 0;
				goto cleanup;
			}
			int optval = 1;
			if (sceNetSetsockopt(stunSock, SCE_NET_SOL_SOCKET, 4865, &optval,
					     sizeof(optval)) < 0) {
				restart = 0;
				goto cleanup;
			}

			SceNetSockaddrIn addr;
			sceClibMemset(&addr, 0, sizeof(addr));
			addr.sin_family = SCE_NET_AF_INET;
			if ((g->stunFlags & 1u) != 0)
				addr.sin_port = 0;
			else
				addr.sin_port = sceNetHtons(sigGetDefaultPort());
			addr.sin_addr.s_addr = 0;

			SceNetSocklen_t namelen = sizeof(addr);
			if (sceNetBind(stunSock, (const SceNetSockaddr *)&addr, sizeof(addr)) < 0 ||
			    sceNetGetsockname(stunSock, (SceNetSockaddr *)&addr, &namelen) < 0) {
				sceNetSocketClose(stunSock);
				restart = 0;
				goto cleanup;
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
			sceClibMemcpy_safe(stunOpt.hmacKey, s_sigStunHmacKey,
					   sizeof(stunOpt.hmacKey));

			if (_sce_net_stun_create_context(g->threadPriority, g->cpuAffinityMask, stunHost,
					     NP_SIG_STUN_PORT, &stunOpt, _sce_net_i5_signaling_stun_handler,
					     &g->stunMappedCtxId) < 0) {
				restart = 0;
				goto cleanup;
			}

			stunOpt.upnpMode = ((g->stunFlags & 1u) != 0) ? 1u : 3u;
			if (_sce_net_stun_create_context(g->threadPriority, g->cpuAffinityMask, stunHost,
					     NP_SIG_STUN_PORT, &stunOpt, _sce_net_i5_signaling_stun_handler,
					     &g->stunNatCtxId) < 0) {
				restart = 0;
				goto cleanup;
			}

			NpSigPipeMsg msg;
			SceSize sent;
			msg.type = NP_SIG_MSG_START_NAT_CHECK;
			sceKernelSendMsgPipe(g->eventPipeId, &msg, sizeof(msg), 1, &sent, NULL);

			int echoSock = sceNetSocket("SceNpSignalingEcho", SCE_NET_AF_INET, 6, 0);
			if (echoSock < 0) {
				restart = 0;
				goto cleanup;
			}
			g->echoSock = echoSock;
			if (sceNetSetsockopt(echoSock, SCE_NET_SOL_SOCKET, 0x100000, &optval,
					     sizeof(optval)) < 0) {
				restart = 0;
				goto cleanup;
			}
			optval = 1;
			if (sceNetSetsockopt(g->echoSock, SCE_NET_SOL_SOCKET, 4865, &optval,
					     sizeof(optval)) < 0) {
				restart = 0;
				goto cleanup;
			}
			sceClibMemset(&addr, 0, sizeof(addr));
			addr.sin_family = SCE_NET_AF_INET;
			addr.sin_addr.s_addr = 0;
			addr.sin_port = g->localPort;
			*(SceNetInPort_t *)addr.sin_zero = sceNetHtons(NP_SIG_ECHO_VPORT);
			if (sceNetBind(g->echoSock, (const SceNetSockaddr *)&addr, sizeof(addr)) < 0) {
				restart = 0;
				goto cleanup;
			}

			int npSock = sceNetSocket("SceNpSignalingEchoNpport", SCE_NET_AF_INET,
						  6, 0);
			if (npSock < 0) {
				restart = 0;
				goto cleanup;
			}
			g->echoNpportSock = npSock;
			optval = 1;
			if (sceNetSetsockopt(g->echoNpportSock, SCE_NET_SOL_SOCKET, 0x100000,
					     &optval, sizeof(optval)) < 0) {
				restart = 0;
				goto cleanup;
			}
			optval = 1;
			if (sceNetSetsockopt(g->echoNpportSock, SCE_NET_SOL_SOCKET, 4865, &optval,
					     sizeof(optval)) < 0) {
				restart = 0;
				goto cleanup;
			}
			sceClibMemset(&addr, 0, sizeof(addr));
			addr.sin_family = SCE_NET_AF_INET;
			addr.sin_addr.s_addr = 0;
			addr.sin_port = sceNetHtons(NP_SIG_NP_PORT);
			*(SceNetInPort_t *)addr.sin_zero = sceNetHtons(NP_SIG_ECHO_VPORT);
			if (sceNetBind(g->echoNpportSock, (const SceNetSockaddr *)&addr,
				       sizeof(addr)) < 0) {
				restart = 0;
				goto cleanup;
			}

			for (;;) {
				if (g->echoStopFlag != 0) {
					restart = 0;
					goto cleanup;
				}
				if (g->echoRestartFlag != 0) {
					restart = 1;
					g->echoRestartFlag = 0;
					goto cleanup;
				}
				if ((g->stunFlags & 2u) != 0) {
					g->stunFlags &= ~2u;
					sceNetSocketClose(g->echoSock);
					g->echoSock = -1;
					sceNetSocketClose(g->echoNpportSock);
					g->echoNpportSock = -1;
					_sce_net_stun_destroy_context(g->stunMappedCtxId);
					g->stunMappedCtxId = 0;
					_sce_net_stun_destroy_context(g->stunNatCtxId);
					g->stunNatCtxId = 0;
					sceNetSocketClose(g->stunSock);
					g->stunSock = -1;
					g->stunFlags |= 1u;
					break;
				}

				int eid = sceNetEpollCreate("SceNpSignalingEcho", 0);
				if (eid < 0) {
					restart = 0;
					goto cleanup;
				}

				SceNetEpollEvent ev;
				sceClibMemset(&ev, 0, sizeof(ev));
				ev.events = SCE_NET_EPOLLIN;
				ev.data.fd = g->echoSock;
				if (sceNetEpollControl(eid, SCE_NET_EPOLL_CTL_ADD, ev.data.fd,
						       &ev) < 0) {
					restart = 1;
					goto cleanup;
				}
				ev.data.fd = g->echoNpportSock;
				if (sceNetEpollControl(eid, SCE_NET_EPOLL_CTL_ADD, ev.data.fd,
						       &ev) < 0) {
					restart = 1;
					goto cleanup;
				}

				int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
				for (NpSigConn *c = g->echoConnList; c != NULL; c = c->echoNext) {
					ev.data.fd = c->echoSock;
					if (sceNetEpollControl(eid, SCE_NET_EPOLL_CTL_ADD,
							       ev.data.fd, &ev) < 0) {
						if (locked == 0)
							sceKernelUnlockLwMutex(&g->lock, 1);
						restart = 1;
						goto cleanup;
					}
				}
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
						goto cleanup;
					}
					if (ev.data.fd == g->echoSock) {
						int r = sigRecvEchoPacket(g, g->echoSock);
						if (r == -2147418108) {
							restart = 0;
							goto cleanup;
						}
						if (r < 0) {
							restart = 1;
							goto cleanup;
						}
					} else if (ev.data.fd == g->echoNpportSock) {
						int r = sigRecvEchoPacket(g, g->echoNpportSock);
						if (r == -2147418108) {
							restart = 0;
							goto cleanup;
						}
						if (r < 0) {
							restart = 1;
							goto cleanup;
						}
					} else {
						int lck = sceKernelLockLwMutex(&g->lock, 1, NULL);
						NpSigConn *c = g->echoConnList;
						while (c != NULL) {
							if (ev.data.fd == c->echoSock &&
							    sigRecvEchoPacket(g, c->echoSock) ==
								    -2147418108) {
								if (lck == 0)
									sceKernelUnlockLwMutex(
										&g->lock, 1);
								restart = 0;
								goto cleanup;
							}
							c = c->echoNext;
						}
						if (lck == 0)
							sceKernelUnlockLwMutex(&g->lock, 1);
					}
				}
			}
		}

cleanup:
		if (g->echoSock >= 0) {
			sceNetSocketClose(g->echoSock);
			g->echoSock = -1;
		}
		if (g->echoNpportSock >= 0) {
			sceNetSocketClose(g->echoNpportSock);
			g->echoNpportSock = -1;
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
		g->natStatus = 0;
		g->stunFlags = 0;
	} while (restart != 0);

	return 0;
}
