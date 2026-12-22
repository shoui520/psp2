/*
 * SceNpMatching2: signaling's connection protocol (file name ours): what the main thread does
 * with the connection messages on the event queue.
 */

#include "signaling.h"

/* the reflexive ports guessed past the one the connection's STUN saw */
#define NP_MATCHING2_SIG_PREDICTED_PORTS	1

/* our candidates, offered to the peer with our session and key */
static int npMatching2SigSendCandidateOffer(struct NpMatching2SigGlobal *g, NpSigConn *conn)
{
	NpSigCandidate *list = NULL;
	NpSigCandidate *node;
	SceNetInAddr localIp;
	NpSigPeerPayload payload;
	int ret;

	conn->localSessionId = (SceUInt16)conn->connId;
	sceClibMemcpy_safe(conn->localKey, g->localKey, sizeof(conn->localKey));

	node = (NpSigCandidate *)npMatching2Malloc(sizeof(*node));
	if (node == NULL) {
		ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
		goto fail;
	}
	sceClibMemset(node, 0, sizeof(*node));
	node->type = 1u;
	ret = _sce_net_i5_signaling_get_local_addr(&localIp);
	if (ret < 0)
		goto fail;
	list = node;
	node->addr = localIp;
	node->port = g->localPort;

	if (g->stunState == NP_SIG_STUN_FAILED || g->stunState == NP_SIG_STUN_NAT_CHECKING ||
	    g->natStatus == SCE_NP_MATCHING2_SIGNALING_NETINFO_NAT_STATUS_TYPE)
		goto send;
	if ((g->upnpFlags & 2u) != 0 &&
	    _sce_net_i5_signaling_search_clist(list, g->upnpExtAddr, g->localPort) == NULL) {
		node = (NpSigCandidate *)npMatching2Malloc(sizeof(*node));
		if (node == NULL) {
			ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
			goto fail;
		}
		sceClibMemset(node, 0, sizeof(*node));
		node->type = 4u;
		node->addr = g->upnpExtAddr;
		node->port = g->localPort;
		node->next = list;
		list = node;
	}
	if (_sce_net_i5_signaling_search_clist(list, g->natMappedAddr, g->localPort) == NULL) {
		node = (NpSigCandidate *)npMatching2Malloc(sizeof(*node));
		if (node == NULL) {
			ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
			goto fail;
		}
		sceClibMemset(node, 0, sizeof(*node));
		node->type = 4u;
		node->addr = g->natMappedAddr;
		node->port = g->localPort;
		node->next = list;
		list = node;
	}
	if ((conn->flags & NP_SIG_CONN_FLAG_SKIP_REFLEXIVE) != 0)
		goto send;
	if (conn->echoSock < 0) {
		/* the global STUN's mapping */
		if (g->stunState == NP_SIG_STUN_MAPPED &&
		    _sce_net_i5_signaling_search_clist(list, g->mappedAddr, g->mappedPort) == NULL) {
			node = (NpSigCandidate *)npMatching2Malloc(sizeof(*node));
			if (node == NULL) {
				ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
				goto fail;
			}
			sceClibMemset(node, 0, sizeof(*node));
			node->type = 3u;
			node->addr = g->mappedAddr;
			node->port = g->mappedPort;
			node->next = list;
			list = node;
		}
		goto send;
	}
	if (conn->connMappedPort != 0) {
		/* the connection's own mapping, and the ports the NAT is likely to give next */
		SceNetInPort_t mappedPort = conn->connMappedPort;

		if (_sce_net_i5_signaling_search_clist(list, g->natMappedAddr, mappedPort) == NULL) {
			node = (NpSigCandidate *)npMatching2Malloc(sizeof(*node));
			if (node == NULL) {
				ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
				goto fail;
			}
			sceClibMemset(node, 0, sizeof(*node));
			node->type = 3u;
			node->addr = g->natMappedAddr;
			node->port = mappedPort;
			node->next = list;
			list = node;
		}
		for (int i = NP_MATCHING2_SIG_PREDICTED_PORTS; i > 0; --i) {
			SceNetInPort_t predPort = sceNetHtons((SceUInt16)(sceNetNtohs(conn->connMappedPort) +
				i * g->natPortDelta));

			if (_sce_net_i5_signaling_search_clist(list, g->natMappedAddr, predPort) == NULL) {
				node = (NpSigCandidate *)npMatching2Malloc(sizeof(*node));
				if (node == NULL) {
					ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
					goto fail;
				}
				sceClibMemset(node, 0, sizeof(*node));
				node->type = 3u;
				node->addr = g->natMappedAddr;
				node->port = predPort;
				node->next = list;
				list = node;
			}
		}
		goto send;
	}
	if (_sce_net_i5_signaling_search_clist(list, g->natMappedAddr, conn->connLocalPort) == NULL) {
		/* a port-preserving NAT */
		node = (NpSigCandidate *)npMatching2Malloc(sizeof(*node));
		if (node == NULL) {
			ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
			goto fail;
		}
		sceClibMemset(node, 0, sizeof(*node));
		node->type = 3u;
		node->addr = g->natMappedAddr;
		node->port = conn->connLocalPort;
		node->next = list;
		list = node;
	}

send:
	sceClibMemset(&payload, 0, sizeof(payload));
	payload.sessionId1 = conn->localSessionId;
	payload.sessionId2 = conn->peerSessionId;
	sceClibMemcpy_safe(payload.key, conn->localKey, sizeof(payload.key));
	payload.natStatus = g->natStatus;
	payload.candidates = list;
	ret = npMatching2SigSendPeerMsg(conn, NP_MATCHING2_SIG_PEER_MSG_OFFER, &payload);
	if (ret >= 0)
		npMatching2SigConnSetState(conn, NP_SIG_STATE_OFFER_SENT);
	goto out;

fail:
	if (node != NULL)
		npMatching2Free(node);
out:
	if (list != NULL)
		_sce_net_i5_signaling_free_clist(list);
	return ret;
}

/* the offer once our address is known: STUN first where the NAT needs it, or a retry later */
static int npMatching2SigStartHandshake(struct NpMatching2SigGlobal *g, NpSigConn *conn)
{
	int ret = 0;

	if (g->stunState == NP_SIG_STUN_NAT_CHECKING) {
		npMatching2SigConnSetState(conn, NP_SIG_STATE_WAIT_RETRY);
		if (conn->remainingTimeoutUs < 100000)
			return SCE_NP_MATCHING2_SIGNALING_ERROR_TIMEOUT;
	} else if (g->stunState == NP_SIG_STUN_FAILED) {
		ret = npMatching2SigSendCandidateOffer(g, conn);
		if (ret < 0)
			return ret;
	} else if (g->natStatus == SCE_NP_MATCHING2_SIGNALING_NETINFO_NAT_STATUS_TYPE) {
		ret = npMatching2SigSendCandidateOffer(g, conn);
		if (ret < 0)
			return ret;
	} else if (g->natStatus == SCE_NP_MATCHING2_SIGNALING_NETINFO_NAT_STATUS_TYPE2 &&
		   g->stunMappedCtxId != 0 && g->stunSock >= 0) {
		SceUInt64 now = sceKernelGetProcessTimeWide();

		if (g->stunState == NP_SIG_STUN_MAPPED && now < g->mappedExpireTime) {
			ret = npMatching2SigSendCandidateOffer(g, conn);
			if (ret < 0)
				return ret;
		} else {
			if (g->stunState != NP_SIG_STUN_MAPPING) {
				ret = _sce_net_stun_binding_request_with_socket(g->stunMappedCtxId, g->stunSock, 0);
				if (ret < 0)
					return ret;
				g->stunState = NP_SIG_STUN_MAPPING;
			}
			npMatching2SigConnSetState(conn, NP_SIG_STATE_WAIT_GLOBAL_STUN);
		}
	} else if (g->natPortPreserve == 1) {
		_sce_net_i5_signaling_create_echo_socket(g, conn);
		ret = npMatching2SigSendCandidateOffer(g, conn);
		if (ret < 0)
			return ret;
	} else if (g->connStunBusy == 1) {
		/* another connection's STUN runs: go without ours if the peer is behind our NAT */
		if ((conn->flags & NP_SIG_CONN_FLAG_PEER_OFFERED) != 0 &&
		    _sce_net_i5_signaling_search_clist(conn->candidates, g->natMappedAddr, 0) != NULL) {
			conn->flags |= NP_SIG_CONN_FLAG_SKIP_REFLEXIVE;
			ret = npMatching2SigSendCandidateOffer(g, conn);
			if (ret < 0)
				return ret;
		} else {
			npMatching2SigConnSetState(conn, NP_SIG_STATE_WAIT_RETRY);
			if (conn->remainingTimeoutUs < 100000)
				return SCE_NP_MATCHING2_SIGNALING_ERROR_TIMEOUT;
		}
	} else {
		conn->flags |= NP_SIG_CONN_FLAG_STUN_IN_FLIGHT;
		_sce_net_i5_signaling_create_echo_socket(g, conn);
		ret = _sce_net_stun_binding_request_with_socket(g->stunMappedCtxId, conn->dummySock, conn->connId);
		if (ret >= 0) {
			npMatching2SigConnSetState(conn, NP_SIG_STATE_WAIT_CONN_STUN);
			g->connStunBusy = 1;
			conn->flags |= NP_SIG_CONN_FLAG_OWNS_STUN_LOCK;
		} else {
			_sce_net_i5_signaling_destroy_echo_socket(g, conn);
			conn->flags &= ~NP_SIG_CONN_FLAG_STUN_IN_FLIGHT;
			ret = npMatching2SigSendCandidateOffer(g, conn);
			if (ret < 0)
				return ret;
		}
	}

	if (conn->state == NP_SIG_STATE_WAIT_RETRY) {
		SceNpCommon_40724BEA(&g->calloutCtx, &conn->timeoutCallout, 100000ULL,
			_sce_net_i5_signaling_short_timer_handler, (void *)conn->connId);
		conn->remainingTimeoutUs -= 100000;
	} else {
		SceNpCommon_40724BEA(&g->calloutCtx, &conn->timeoutCallout,
			(SceUInt64)(SceInt64)conn->remainingTimeoutUs, _sce_net_i5_signaling_timeout_handler,
			(void *)conn->connId);
	}
	return ret;
}

/* the global STUN's answer: wake the connections waiting for it */
static void npMatching2SigHandleStunMapped(struct NpMatching2SigGlobal *g,
	struct NpMatching2SigMsg msg)
{
	SceSize sent;

	switch (msg.type) {
	case NP_SIG_MSG_STUN_MAPPED_OK:
		g->mappedAddr.s_addr = msg.data[0];
		g->mappedPort = (SceNetInPort_t)msg.data[1];
		g->mappedExpireTime = sceKernelGetProcessTimeWide() + 30000000ULL;
		g->stunState = NP_SIG_STUN_MAPPED;
		break;
	case NP_SIG_MSG_STUN_MAPPED_ERR:
		if (g->stunState == NP_SIG_STUN_NAT_CHECKING)
			g->stunState = NP_SIG_STUN_FAILED;
		else
			g->stunState = NP_SIG_STUN_IDLE;
		break;
	}

	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	for (NpSigConn *c = g->connList; c != NULL; c = c->next) {
		if (c->state == NP_SIG_STATE_WAIT_GLOBAL_STUN) {
			msg.type = NP_SIG_MSG_STUN_READY;
			msg.subject = c->connId;
			if (sceKernelSendMsgPipe(g->eventPipeId, &msg, sizeof(msg), 1, &sent, NULL) < 0)
				break;
		}
	}
	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
}

/* a connection's own STUN answered */
static void npMatching2SigHandleConnStun(struct NpMatching2SigGlobal *g,
	struct NpMatching2SigMsg msg)
{
	NpSigConn *conn = NULL;
	SceSize sent;

	if (_sce_net_i5_signaling_get_conn(g, msg.subject, &conn) >= 0) {
		switch (msg.type) {
		case NP_SIG_MSG_CONN_STUN_OK:
			conn->flags &= ~NP_SIG_CONN_FLAG_STUN_IN_FLIGHT;
			conn->connMappedPort = (SceNetInPort_t)msg.data[1];
			break;
		case NP_SIG_MSG_CONN_STUN_ERR:
			conn->flags &= ~NP_SIG_CONN_FLAG_STUN_IN_FLIGHT;
			_sce_net_i5_signaling_destroy_echo_socket(g, conn);
			break;
		}
		if (conn->state == NP_SIG_STATE_WAIT_CONN_STUN) {
			msg.type = NP_SIG_MSG_STUN_READY;
			msg.subject = conn->connId;
			sceKernelSendMsgPipe(g->eventPipeId, &msg, sizeof(msg), 1, &sent, NULL);
		}
	}
	if (conn != NULL)
		_sce_net_i5_signaling_release_conn(g, conn);
}

/* both sides chose: give the network the peer's key and tell the contexts */
static int npMatching2SigEstablishConn(struct NpMatching2SigGlobal *g, NpSigConn *conn)
{
	struct NpMatching2SigKeyIoctlArg keyArg;
	int ret;

	SceNpCommon_BDCD318E(&g->calloutCtx, &conn->timeoutCallout, NULL);
	sceClibMemset(&keyArg, 0, sizeof(keyArg));
	keyArg.peer.sin_addr = conn->peerAddr;
	keyArg.peer.sin_port = conn->peerPort;
	keyArg.localPort = conn->activeLocalPort;
	sceClibMemcpy_safe(keyArg.key, conn->peerKey, sizeof(conn->peerKey));
	keyArg.keyType = NP_MATCHING2_SIG_KEY_TYPE_PEER;
	int ioctlSock = sceNetSocket("SceNpMatching2SignalingIoctl", SCE_NET_AF_INET, 6, 0);
	ret = ioctlSock;
	if (ioctlSock < 0)
		return ret;
	ret = SceNetInternal_333F9CB3(ioctlSock, NP_SIG_IOCTL_ADD_PEER_KEY, &keyArg);
	sceNetSocketClose(ioctlSock);
	if (ret < 0)
		return ret;

	npMatching2SigConnSetState(conn, NP_SIG_STATE_ESTABLISHED);
	_sce_net_i5_signaling_call_handler_all(conn, SCE_NP_MATCHING2_SIGNALING_EVENT_ESTABLISHED, 0);
	if (conn->ctxRefs != NULL) {
		if ((conn->flags & NP_SIG_CONN_FLAG_NOTIFIED_ACTIVE) == 0) {
			ret = npMatching2SigSendPeerEmptyMsg(conn, NP_MATCHING2_SIG_PEER_MSG_ACTIVATED);
			if (ret < 0)
				return ret;
			conn->flags |= NP_SIG_CONN_FLAG_NOTIFIED_ACTIVE;
		}
	} else {
		/* nobody uses it yet */
		SceNpCommon_40724BEA(&g->calloutCtx, &conn->timeoutCallout, 60000000ULL,
			_sce_net_i5_signaling_timeout_handler, (void *)conn->connId);
	}
	if ((conn->flags & NP_SIG_CONN_FLAG_PEER_ACTIVE) != 0)
		_sce_net_i5_signaling_call_handler_all(conn, NP_MATCHING2_SIG_EVENT_MUTUAL_ACTIVATED, 0);
	return _sce_net_i5_signaling_send_pp_probe(g, conn);
}

/* the peer's answer to our offer or selection */
static void npMatching2SigHandleImpsAck(struct NpMatching2SigGlobal *g,
	struct NpMatching2SigMsg msg)
{
	NpSigConn *conn = NULL;
	SceSize sent;
	int ret = npMatching2SigConnLookupBySeq(g, (SceInt32)msg.subject, &conn);

	if (ret >= 0) {
		conn->impsSeqId = 0;
		switch (msg.type) {
		case NP_SIG_MSG_IMPS_ACK:
			switch (conn->state) {
			case NP_SIG_STATE_OFFER_SENT:
				if ((conn->flags & NP_SIG_CONN_FLAG_PEER_OFFERED) != 0) {
					npMatching2SigConnSetState(conn, NP_SIG_STATE_PROBING);
					conn->deadlineTime = sceKernelGetProcessTimeWide() + 10000000ULL;
					msg.type = NP_SIG_MSG_ECHO_TIMER;
					msg.subject = conn->connId;
					ret = sceKernelSendMsgPipe(g->eventPipeId, &msg, sizeof(msg), 1, &sent,
						NULL);
				} else {
					npMatching2SigConnSetState(conn, NP_SIG_STATE_WAIT_OFFER);
				}
				break;
			case NP_SIG_STATE_SELECT_SENT:
				if ((conn->flags & NP_SIG_CONN_FLAG_PEER_SELECTED) != 0)
					ret = npMatching2SigEstablishConn(g, conn);
				else
					npMatching2SigConnSetState(conn, NP_SIG_STATE_WAIT_SELECT);
				break;
			}
			break;
		case NP_SIG_MSG_IMPS_ERR:
			switch (conn->state) {
			case NP_SIG_STATE_OFFER_SENT:
			case NP_SIG_STATE_SELECT_SENT:
				ret = (int)msg.data[0];
				break;
			}
			break;
		}
	}
	if (conn != NULL) {
		if (ret < 0)
			_sce_net_i5_signaling_conn_terminate_proc(g, conn, ret, NP_MATCHING2_SIG_TERM_REASON_FAILED);
		if (conn != NULL)
			_sce_net_i5_signaling_release_conn(g, conn);
	}
}

/* the peer ended the connection, or a new offer made it stale */
static void npMatching2SigHandleConnDead(struct NpMatching2SigGlobal *g,
	struct NpMatching2SigMsg msg)
{
	NpSigConn *conn = NULL;
	NpSigPeerPayload *payload = (NpSigPeerPayload *)msg.data[0];
	int ret = 0;

	switch (msg.type) {
	case NP_SIG_MSG_PEER_TERM:
		ret = _sce_net_i5_signaling_get_conn(g, msg.subject, &conn);
		break;
	case NP_SIG_MSG_CONN_STALE:
		ret = npMatching2SigConnLookupByIdAny(g, msg.subject, &conn);
		break;
	}
	if (ret >= 0)
		ret = SCE_NP_MATCHING2_SIGNALING_ERROR_TERMINATED_BY_PEER;
	if (conn != NULL) {
		if (ret < 0)
			_sce_net_i5_signaling_conn_terminate_proc(g, conn, ret, NP_MATCHING2_SIG_TERM_REASON_FAILED);
		if (conn != NULL)
			_sce_net_i5_signaling_release_conn(g, conn);
	}
	if (payload != NULL) {
		if (payload->candidates != NULL)
			_sce_net_i5_signaling_free_clist(payload->candidates);
		npMatching2Free(payload);
	}
}

/* the peer started or stopped using the connection */
static void npMatching2SigHandlePeerActive(struct NpMatching2SigGlobal *g,
	struct NpMatching2SigMsg msg)
{
	NpSigConn *conn = NULL;
	NpSigPeerPayload *payload = (NpSigPeerPayload *)msg.data[0];
	int ret = _sce_net_i5_signaling_get_conn(g, msg.subject, &conn);

	if (ret >= 0) {
		switch (msg.type) {
		case NP_SIG_MSG_PEER_ACTIVATED:
			conn->flags |= NP_SIG_CONN_FLAG_PEER_ACTIVE;
			if (conn->state == NP_SIG_STATE_ESTABLISHED) {
				_sce_net_i5_signaling_call_handler_all(conn, NP_MATCHING2_SIG_EVENT_PEER_ACTIVATED, 0);
				_sce_net_i5_signaling_call_handler_all(conn, NP_MATCHING2_SIG_EVENT_MUTUAL_ACTIVATED, 0);
			}
			break;
		case NP_SIG_MSG_PEER_DEACTIVATED:
			conn->flags &= ~NP_SIG_CONN_FLAG_PEER_ACTIVE;
			if (conn->state == NP_SIG_STATE_ESTABLISHED)
				_sce_net_i5_signaling_call_handler_all(conn, NP_MATCHING2_SIG_EVENT_PEER_DEACTIVATED, 0);
			break;
		}
	}
	if (conn != NULL) {
		if (ret < 0)
			_sce_net_i5_signaling_conn_terminate_proc(g, conn, ret, NP_MATCHING2_SIG_TERM_REASON_FAILED);
		if (conn != NULL)
			_sce_net_i5_signaling_release_conn(g, conn);
	}
	if (payload != NULL) {
		if (payload->candidates != NULL)
			_sce_net_i5_signaling_free_clist(payload->candidates);
		npMatching2Free(payload);
	}
}

/* a context activates the connection: start it, or tell the context it already runs */
static inline void npMatching2SigHandleActivate(struct NpMatching2SigGlobal *g,
	struct NpMatching2SigMsg msg)
{
	struct NpMatching2SigCtx *ctx = NULL;
	NpSigConn *conn = NULL;
	int ret = _sce_net_i5_signaling_get_ctx(g, msg.data[1], &ctx);

	if (ret >= 0) {
		ret = _sce_net_i5_signaling_get_conn(g, msg.subject, &conn);
		if (ret >= 0) {
			switch ((SceUInt32)conn->state) {
			case NP_SIG_STATE_INIT:
				conn->remainingTimeoutUs = 30000000;
				ret = npMatching2SigStartHandshake(g, conn);
				break;
			case NP_SIG_STATE_ESTABLISHED:
				SceNpCommon_BDCD318E(&g->calloutCtx, &conn->timeoutCallout, NULL);
				_sce_net_i5_signaling_call_handler(ctx, conn->connId,
					SCE_NP_MATCHING2_SIGNALING_EVENT_ESTABLISHED, 0);
				if ((conn->flags & NP_SIG_CONN_FLAG_NOTIFIED_ACTIVE) == 0) {
					ret = npMatching2SigSendPeerEmptyMsg(conn,
						NP_MATCHING2_SIG_PEER_MSG_ACTIVATED);
					if (ret < 0)
						break;
					conn->flags |= NP_SIG_CONN_FLAG_NOTIFIED_ACTIVE;
				}
				if ((conn->flags & NP_SIG_CONN_FLAG_PEER_ACTIVE) != 0)
					_sce_net_i5_signaling_call_handler(ctx, conn->connId,
						NP_MATCHING2_SIG_EVENT_MUTUAL_ACTIVATED, 0);
				break;
			}
		}
	}
	if (ctx != NULL) {
		if (conn != NULL && ret < 0)
			_sce_net_i5_signaling_conn_terminate_proc(g, conn, ret, NP_MATCHING2_SIG_TERM_REASON_FAILED);
		if (ctx != NULL)
			_sce_net_i5_signaling_release_ctx(g, ctx);
	}
	if (conn != NULL)
		_sce_net_i5_signaling_release_conn(g, conn);
}

/* the last context stopped using the connection: tell the peer and let it time out */
static inline void npMatching2SigHandleDeactivate(struct NpMatching2SigGlobal *g,
	struct NpMatching2SigMsg msg)
{
	NpSigConn *conn = NULL;
	int ret = _sce_net_i5_signaling_get_conn(g, msg.subject, &conn);

	if (ret >= 0 && conn->state == NP_SIG_STATE_ESTABLISHED && conn->ctxRefs == NULL) {
		SceNpCommon_BDCD318E(&g->calloutCtx, &conn->timeoutCallout, NULL);
		SceNpCommon_40724BEA(&g->calloutCtx, &conn->timeoutCallout, 60000000ULL,
			_sce_net_i5_signaling_timeout_handler, (void *)conn->connId);
		if ((conn->flags & NP_SIG_CONN_FLAG_NOTIFIED_ACTIVE) != 0) {
			ret = npMatching2SigSendPeerEmptyMsg(conn, NP_MATCHING2_SIG_PEER_MSG_DEACTIVATED);
			if (ret >= 0)
				conn->flags &= ~NP_SIG_CONN_FLAG_NOTIFIED_ACTIVE;
		}
	}
	if (conn != NULL) {
		if (ret < 0)
			_sce_net_i5_signaling_conn_terminate_proc(g, conn, ret, NP_MATCHING2_SIG_TERM_REASON_FAILED);
		if (conn != NULL)
			_sce_net_i5_signaling_release_conn(g, conn);
	}
}

/* the peer's offer: its session, key and candidates */
static inline void npMatching2SigHandlePeerOffer(struct NpMatching2SigGlobal *g,
	struct NpMatching2SigMsg msg)
{
	NpSigPeerPayload *payload = (NpSigPeerPayload *)msg.data[0];
	NpSigConn *conn = NULL;
	SceSize sent;
	int ret = _sce_net_i5_signaling_get_conn(g, msg.subject, &conn);

	if (ret >= 0) {
		conn->peerSessionId = payload->sessionId1;
		sceClibMemcpy_safe(conn->peerKey, payload->key, sizeof(conn->peerKey));
		conn->peerNatStatus = payload->natStatus;
		if (conn->candidates != NULL)
			_sce_net_i5_signaling_free_clist(conn->candidates);
		conn->candidates = payload->candidates;
		payload->candidates = NULL;
		conn->flags |= NP_SIG_CONN_FLAG_PEER_OFFERED;
		for (NpSigCandidate *c = conn->candidates; c != NULL; c = c->next)
			c->sock = -1;
		switch ((SceUInt32)conn->state) {
		case NP_SIG_STATE_INIT:
			conn->remainingTimeoutUs = 30000000;
			ret = npMatching2SigStartHandshake(g, conn);
			break;
		case NP_SIG_STATE_WAIT_OFFER:
			npMatching2SigConnSetState(conn, NP_SIG_STATE_PROBING);
			conn->deadlineTime = sceKernelGetProcessTimeWide() + 10000000ULL;
			msg.type = NP_SIG_MSG_ECHO_TIMER;
			msg.subject = conn->connId;
			ret = sceKernelSendMsgPipe(g->eventPipeId, &msg, sizeof(msg), 1, &sent, NULL);
			break;
		}
	}
	if (conn != NULL) {
		if (ret < 0)
			_sce_net_i5_signaling_conn_terminate_proc(g, conn, ret, NP_MATCHING2_SIG_TERM_REASON_FAILED);
		if (conn != NULL)
			_sce_net_i5_signaling_release_conn(g, conn);
	}
	if (payload != NULL) {
		if (payload->candidates != NULL)
			_sce_net_i5_signaling_free_clist(payload->candidates);
		npMatching2Free(payload);
	}
}

/* the peer's selection: the address to use, which the lower NP id's side decides */
static inline void npMatching2SigHandlePeerSelect(struct NpMatching2SigGlobal *g,
	struct NpMatching2SigMsg msg)
{
	NpSigPeerPayload *payload = (NpSigPeerPayload *)msg.data[0];
	int order;
	NpSigConn *conn = NULL;
	int ret = _sce_net_i5_signaling_get_conn(g, msg.subject, &conn);

	if (ret >= 0) {
		ret = sceNpCmpNpIdInOrder(&conn->localNpId, &conn->peerNpId, &order);
		if (ret >= 0) {
			NpSigCandidate *c = conn->candidates;

			if (order < 0) {
				const NpSigCandidate *sel = payload->candidates;

				conn->mappedPort = sel->port;
				conn->mappedAddr = sel->addr;
				conn->peerAddr = sel->mappedAddr;
				conn->peerPort = sel->mappedPort;
			}
			conn->activeEchoSock = -1;
			for (; c != NULL; c = c->next) {
				if (c->addr.s_addr == conn->peerAddr.s_addr && c->port == conn->peerPort) {
					conn->activeEchoSock = c->sock;
					conn->activeLocalPort = c->localPort;
				}
			}
			if (conn->activeEchoSock < 0) {
				conn->activeEchoSock = g->echoSock;
				conn->activeLocalPort = g->localPort;
				if (conn->echoSock >= 0 && payload->candidates->type == 3u) {
					conn->activeEchoSock = conn->echoSock;
					conn->activeLocalPort = conn->connLocalPort;
				}
			}
			conn->flags |= NP_SIG_CONN_FLAG_PEER_SELECTED;
			if (conn->state == NP_SIG_STATE_WAIT_SELECT)
				ret = npMatching2SigEstablishConn(g, conn);
		}
	}
	if (conn != NULL) {
		if (ret < 0)
			_sce_net_i5_signaling_conn_terminate_proc(g, conn, ret, NP_MATCHING2_SIG_TERM_REASON_FAILED);
		if (conn != NULL)
			_sce_net_i5_signaling_release_conn(g, conn);
	}
	if (payload != NULL) {
		if (payload->candidates != NULL)
			_sce_net_i5_signaling_free_clist(payload->candidates);
		npMatching2Free(payload);
	}
}

/* we end the connection ourselves */
static inline void npMatching2SigHandleTerminate(struct NpMatching2SigGlobal *g,
	struct NpMatching2SigMsg msg)
{
	NpSigConn *conn = NULL;
	int ret = _sce_net_i5_signaling_get_conn(g, msg.subject, &conn);

	if (ret >= 0 && msg.type == NP_SIG_MSG_TERMINATE)
		ret = SCE_NP_MATCHING2_SIGNALING_ERROR_TERMINATED_BY_MYSELF;
	if (conn != NULL) {
		if (ret < 0) {
			if (msg.type == NP_SIG_MSG_TERMINATE)
				_sce_net_i5_signaling_conn_terminate_proc(g, conn, ret,
					NP_MATCHING2_SIG_TERM_REASON_FAILED);
			else
				_sce_net_i5_signaling_conn_terminate_proc(g, conn, ret, NP_MATCHING2_SIG_TERM_REASON_NONE);
		}
		if (conn != NULL)
			_sce_net_i5_signaling_release_conn(g, conn);
	}
}

void _sce_net_i5_signaling_event_conn(struct NpMatching2SigGlobal *g, struct NpMatching2SigMsg msg)
{
	switch (msg.type) {
	case NP_SIG_MSG_ACTIVATE:
		npMatching2SigHandleActivate(g, msg);
		break;
	case NP_SIG_MSG_STUN_MAPPED_OK:
		npMatching2SigHandleStunMapped(g, msg);
		break;
	case NP_SIG_MSG_STUN_MAPPED_ERR:
		npMatching2SigHandleStunMapped(g, msg);
		break;
	case NP_SIG_MSG_CONN_STUN_OK:
		npMatching2SigHandleConnStun(g, msg);
		break;
	case NP_SIG_MSG_CONN_STUN_ERR:
		npMatching2SigHandleConnStun(g, msg);
		break;
	case NP_SIG_MSG_STUN_READY: {
		NpSigConn *conn = NULL;
		int ret = _sce_net_i5_signaling_get_conn(g, msg.subject, &conn);

		if (ret >= 0 && (conn->state == NP_SIG_STATE_WAIT_GLOBAL_STUN ||
				 conn->state == NP_SIG_STATE_WAIT_CONN_STUN))
			ret = npMatching2SigSendCandidateOffer(g, conn);
		if (conn != NULL) {
			if (ret < 0)
				_sce_net_i5_signaling_conn_terminate_proc(g, conn, ret,
					NP_MATCHING2_SIG_TERM_REASON_FAILED);
			if (conn != NULL)
				_sce_net_i5_signaling_release_conn(g, conn);
		}
		break;
	}
	case NP_SIG_MSG_IMPS_ACK:
		npMatching2SigHandleImpsAck(g, msg);
		break;
	case NP_SIG_MSG_IMPS_ERR:
		npMatching2SigHandleImpsAck(g, msg);
		break;
	case NP_SIG_MSG_PEER_OFFER:
		npMatching2SigHandlePeerOffer(g, msg);
		break;
	case NP_SIG_MSG_PEER_SELECT:
		npMatching2SigHandlePeerSelect(g, msg);
		break;
	case NP_SIG_MSG_PEER_TERM:
		npMatching2SigHandleConnDead(g, msg);
		break;
	case NP_SIG_MSG_CONN_TIMEOUT: {
		NpSigConn *conn = NULL;
		int ret = _sce_net_i5_signaling_get_conn(g, msg.subject, &conn);

		if (ret >= 0)
			ret = SCE_NP_MATCHING2_SIGNALING_ERROR_TIMEOUT;
		if (conn != NULL) {
			if (ret < 0)
				_sce_net_i5_signaling_conn_terminate_proc(g, conn, ret,
					NP_MATCHING2_SIG_TERM_REASON_FAILED);
			if (conn != NULL)
				_sce_net_i5_signaling_release_conn(g, conn);
		}
		break;
	}
	case NP_SIG_MSG_DEACTIVATE:
		npMatching2SigHandleDeactivate(g, msg);
		break;
	case NP_SIG_MSG_TERMINATE:
		npMatching2SigHandleTerminate(g, msg);
		break;
	case NP_SIG_MSG_RETRY_HANDSHAKE: {
		NpSigConn *conn = NULL;
		int ret = _sce_net_i5_signaling_get_conn(g, msg.subject, &conn);

		if (ret >= 0 && conn->state == NP_SIG_STATE_WAIT_RETRY)
			ret = npMatching2SigStartHandshake(g, conn);
		if (conn != NULL) {
			if (ret < 0)
				_sce_net_i5_signaling_conn_terminate_proc(g, conn, ret,
					NP_MATCHING2_SIG_TERM_REASON_FAILED);
			if (conn != NULL)
				_sce_net_i5_signaling_release_conn(g, conn);
		}
		break;
	}
	case NP_SIG_MSG_CONN_STALE:
		npMatching2SigHandleConnDead(g, msg);
		break;
	case NP_SIG_MSG_PEER_ACTIVATED:
		npMatching2SigHandlePeerActive(g, msg);
		break;
	case NP_SIG_MSG_PEER_DEACTIVATED:
		npMatching2SigHandlePeerActive(g, msg);
		break;
	}
}
