/*
 * np_signaling_proto.c: P2P signaling protocol state machine and IMPS message handlers.
 */
#include "np_signaling_internal.h"

typedef struct NpSigWireCandidate {
	SceUInt32 type;				/* +0x00 */
	SceNetInAddr addr;			/* +0x04 */
	SceNetInAddr mappedAddr;		/* +0x08 */
	SceNetInPort_t port;			/* +0x0C */
	SceNetInPort_t mappedPort;		/* +0x0E */
} NpSigWireCandidate;

typedef struct NpSigWireMsg {
	SceUInt16 sessionId1;			/* +0x00 */
	SceUInt16 sessionId2;			/* +0x02 */
	SceUInt8 key[16];			/* +0x04..+0x13 */
	SceUInt16 natStatus;			/* +0x14 */
	SceUInt16 pad;				/* +0x16 */
	NpSigWireCandidate candidates[8];	/* +0x18..+0x97 (128 bytes) */
} NpSigWireMsg;

static void sigHandleIncomingPeerMsg(NpSigGlobal *g, const NpSigImpsReqData *req);
static int sigSendCandidateOffer(NpSigGlobal *g, NpSigConn *conn);
static int sigStartHandshake(NpSigGlobal *g, NpSigConn *conn);
static void sigHandleStunMappedEvent(NpSigGlobal *g, NpSigPipeMsg msg);
static void sigHandleConnStunEvent(NpSigGlobal *g, NpSigPipeMsg msg);
static int sigEstablishConn(NpSigGlobal *g, NpSigConn *conn);
static void sigHandleImpsAck(NpSigGlobal *g, NpSigPipeMsg msg);
static void sigHandleConnDead(NpSigGlobal *g, NpSigPipeMsg msg);
static void sigHandlePeerActiveEvent(NpSigGlobal *g, NpSigPipeMsg msg);

int sigSendPeerMsg(NpSigConn *conn, int msgType, const NpSigPeerPayload *payload)
{
	int ret = 0;

	switch (msgType) {
	case 1:
	case 2:
	case 3: {
		NpSigWireMsg wire;
		int seqId = 0;
		sceClibMemset(&wire, 0, sizeof(wire));
		wire.sessionId1 = payload->sessionId1;
		wire.sessionId2 = payload->sessionId2;
		if (msgType == 1 || msgType == 2) {
			sceClibMemcpy_safe(wire.key, payload->key, sizeof(wire.key));
			if (msgType == 1)
				wire.natStatus = payload->natStatus;
			NpSigCandidate *c = payload->candidates;
			for (int idx = 0; idx < 8; ++idx) {
				if (c == NULL)
					break;
				wire.candidates[idx].type = c->type;
				wire.candidates[idx].addr = c->addr;
				wire.candidates[idx].port = c->port;
				if (msgType == 2) {
					wire.candidates[idx].mappedAddr = c->mappedAddr;
					wire.candidates[idx].mappedPort = c->mappedPort;
				}
				c = c->next;
			}
		}
		ret = sigImpsSendRequest(&conn->localNpId, &conn->peerNpId, msgType, &wire,
					 sizeof(wire), &seqId);
		if (ret >= 0)
			conn->impsSeqId = seqId;
		break;
	}
	case 7:
	case 8: {
		NpSigWireMsg wire;
		int seqId = 0;
		sceClibMemset(&wire, 0, sizeof(wire));
		wire.sessionId1 = payload->sessionId1;
		wire.sessionId2 = payload->sessionId2;
		ret = sigImpsSendRequest(&conn->localNpId, &conn->peerNpId, msgType, &wire,
					 sizeof(wire), &seqId);
		if (ret >= 0)
			conn->impsSeqId = seqId;
		break;
	}
	default:
		break;
	}
	return ret;
}

int sigCoreGetPeerNetInfo(SceUInt32 ctxId, const SceNpId *npId, SceUInt32 *reqIdOut)
{
	NpSigGlobal *g = sigGetGlobal();
	NpSigCtx *ctx = NULL;
	NpSigReq *req = NULL;
	SceUInt32 reqId = 0;
	int ret;

	ret = _sce_net_i5_signaling_get_ctx(g, ctxId, &ctx);
	if (ret >= 0) {
		req = (NpSigReq *)sigMemAlloc(sizeof(NpSigReq));
		if (req != NULL) {
			sceClibMemset(req, 0, sizeof(*req));
			req->ctxId = ctx->ctxId;
			ret = _sce_net_i5_signaling_add_new_req(g, req, 0x21000000u, &reqId);
			if (ret >= 0) {
				ret = sigImpsSendRequest(&ctx->npId, npId, 5, NULL, 0,
							 &req->impsSeqId);
				if (ret >= 0)
					*reqIdOut = reqId;
				else
					sigReqRemoveById(g, reqId);
				goto done;
			}
		} else {
			ret = SCE_NP_MATCHING2_SIGNALING_ERROR_OUT_OF_MEMORY;
		}
		if (req != NULL)
			sigMemFree(req);
	}

done:
	if (ctx != NULL)
		_sce_net_i5_signaling_release_ctx(g, ctx);
	return ret;
}

static void sigHandleIncomingPeerMsg(NpSigGlobal *g, const NpSigImpsReqData *req)
{
	NpSigConn *conn = NULL;
	NpSigPeerPayload *payload = (NpSigPeerPayload *)sigMemAlloc(sizeof(NpSigPeerPayload));
	const SceNpId *fromId = (const SceNpId *)req->from;
	const SceNpId *toId = (const SceNpId *)req->to;
	SceUInt32 pipeMsgType = 0;
	int ret;

	if (payload == NULL) {
		ret = SCE_NP_SIGNALING_ERROR_OUT_OF_MEMORY;
		goto send_err;
	}

	sceClibMemset(payload, 0, sizeof(*payload));
	switch (req->msgType) {
	case 1:
		pipeMsgType = NP_SIG_MSG_PEER_OFFER;
		break;
	case 2:
		pipeMsgType = NP_SIG_MSG_PEER_SELECT;
		break;
	case 3:
		pipeMsgType = NP_SIG_MSG_PEER_TERM;
		break;
	case 7:
		pipeMsgType = NP_SIG_MSG_PEER_ACTIVATED;
		break;
	case 8:
		pipeMsgType = NP_SIG_MSG_PEER_DEACTIVATED;
		break;
	default:
		pipeMsgType = 0;
		break;
	}

	ret = 0;
	switch (req->msgType) {
	case 1:
	case 2:
	case 3: {
		if (req->bodySize != sizeof(NpSigWireMsg)) {
			ret = SCE_NP_SIGNALING_ERROR_PARSER_FAILED;
			goto send_err;
		}
		const NpSigWireMsg *wire = (const NpSigWireMsg *)req->body;
		payload->sessionId1 = wire->sessionId1;
		payload->sessionId2 = wire->sessionId2;
		if (req->msgType == 1 || req->msgType == 2) {
			sceClibMemcpy_safe(payload->key, wire->key, sizeof(payload->key));
			if (req->msgType == 1)
				payload->natStatus = wire->natStatus;
			NpSigCandidate *head = NULL;
			NpSigCandidate *tail = NULL;
			for (int i = 0; i < 8; ++i) {
				if (wire->candidates[i].type == 0)
					break;
				NpSigCandidate *c =
					(NpSigCandidate *)sigMemAlloc(sizeof(NpSigCandidate));
				if (c == NULL) {
					_sce_net_i5_signaling_free_clist(head);
					ret = SCE_NP_SIGNALING_ERROR_OUT_OF_MEMORY;
					goto send_err;
				}
				sceClibMemset(c, 0, sizeof(*c));
				c->type = wire->candidates[i].type;
				c->addr = wire->candidates[i].addr;
				c->port = wire->candidates[i].port;
				if (req->msgType == 2) {
					c->mappedAddr = wire->candidates[i].mappedAddr;
					c->mappedPort = wire->candidates[i].mappedPort;
				}
				if (head != NULL)
					tail->next = c;
				else
					head = c;
				tail = c;
			}
			payload->candidates = head;
		}
		break;
	}
	case 7:
	case 8: {
		if (req->bodySize != sizeof(NpSigWireMsg)) {
			ret = SCE_NP_SIGNALING_ERROR_PARSER_FAILED;
			goto send_err;
		}
		const NpSigWireMsg *wire = (const NpSigWireMsg *)req->body;
		payload->sessionId1 = wire->sessionId1;
		payload->sessionId2 = wire->sessionId2;
		break;
	}
	default:
		break;
	}

	switch (pipeMsgType) {
	case NP_SIG_MSG_PEER_OFFER:
		if (payload->sessionId2 != 0) {
			ret = _sce_net_i5_signaling_get_conn_by_npid(g, toId, fromId, &conn);
			if (ret < 0)
				goto send_err;
			if ((conn->peerSessionId != 0 &&
			     conn->peerSessionId != payload->sessionId1) ||
			    conn->localSessionId != payload->sessionId2) {
				ret = SCE_NP_SIGNALING_ERROR_CONN_NOT_FOUND;
				goto send_err;
			}
		} else {
			for (;;) {
				ret = _sce_net_i5_signaling_create_conn(g, toId, fromId, &conn);
				if (ret < 0)
					goto send_err;
				if (conn->peerSessionId == 0 ||
				    conn->peerSessionId == payload->sessionId1)
					break;
				int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
				conn->flags |= NP_SIG_CONN_FLAG_STALE;
				if (locked == 0)
					sceKernelUnlockLwMutex(&g->lock, 1);
				ret = sigSendPipeMsg(NP_SIG_MSG_CONN_STALE, conn->connId, 0, 0);
				if (ret < 0)
					goto send_err;
				_sce_net_i5_signaling_release_conn(g, conn);
				conn = NULL;
			}
		}
		break;
	case NP_SIG_MSG_PEER_SELECT:
	case NP_SIG_MSG_PEER_TERM:
	case NP_SIG_MSG_PEER_ACTIVATED:
	case NP_SIG_MSG_PEER_DEACTIVATED:
		ret = _sce_net_i5_signaling_get_conn_by_npid(g, toId, fromId, &conn);
		if (ret < 0)
			goto send_err;
		if (conn->peerSessionId != payload->sessionId1 ||
		    conn->localSessionId != payload->sessionId2) {
			ret = SCE_NP_MATCHING2_SIGNALING_ERROR_CONN_NOT_FOUND;
			goto send_err;
		}
		break;
	default:
		break;
	}

	sigImpsSendResponse(req->seqId, toId, fromId, 4, NULL, 0);
	if (sigSendPipeMsg(pipeMsgType, conn->connId, (SceUInt32)(SceUIntPtr)payload, 0) < 0)
		goto cleanup;
	_sce_net_i5_signaling_release_conn(g, conn);
	return;

send_err:
	sigImpsSendError(req->seqId, toId, fromId, ret);
cleanup:
	if (conn != NULL)
		_sce_net_i5_signaling_release_conn(g, conn);
	if (payload != NULL) {
		if (payload->candidates != NULL)
			_sce_net_i5_signaling_free_clist(payload->candidates);
		sigMemFree(payload);
	}
}

void sigOnImpsEvent(NpSigImpsEvent *ev)
{
	NpSigGlobal *g = sigGetGlobal();

	if (ev->kind == 1) {
		switch (ev->data.msgType) {
		case 1:
		case 2:
		case 3:
		case 7:
		case 8:
			sigHandleIncomingPeerMsg(g, &ev->data);
			break;
		case 5: {
			SceNpSignalingNetInfo netInfo;
			sceClibMemset(&netInfo, 0, sizeof(netInfo));
			netInfo.size = sizeof(netInfo);
			if (sigCoreGetLocalNetInfoInternal(&netInfo) >= 0) {
				SceUInt32 body[3];
				body[0] = netInfo.local_addr.s_addr;
				body[1] = netInfo.mapped_addr.s_addr;
				body[2] = (SceUInt32)netInfo.nat_status;
				sigImpsSendResponse(ev->data.seqId, (const SceNpId *)ev->data.to,
						    (const SceNpId *)ev->data.from, 6, body,
						    sizeof(body));
			}
			break;
		}
		default:
			break;
		}
	} else if (ev->kind == 2) {
		if (ev->data.msgType == 4) {
			sigSendPipeMsg(NP_SIG_MSG_IMPS_ACK, (SceUInt32)ev->data.seqId, 0, 0);
		} else if (ev->data.msgType == 6) {
			NpSigReq *req = NULL;
			NpSigCtx *ctx = NULL;
			SceUInt32 reqId = 0;

			if (ev->data.bodySize == 12u) {
				const SceUInt32 *body = (const SceUInt32 *)ev->data.body;
				NpSigNetInfoResult *res =
					(NpSigNetInfoResult *)sigMemAlloc(sizeof(NpSigNetInfoResult));
				if (res != NULL) {
					sceClibMemset(res, 0, sizeof(*res));
					res->localAddr.s_addr = body[0];
					res->mappedAddr.s_addr = body[1];
					res->natStatus = (SceInt32)body[2];
					if (sigReqLookupBySeq(g, ev->data.seqId, &req) < 0 ||
					    _sce_net_i5_signaling_get_ctx(g, req->ctxId, &ctx) < 0) {
						sigMemFree(res);
					} else {
						reqId = req->reqId;
						res->ctxId = ctx->ctxId;
						res->reqId = reqId;
						_sce_net_i5_signaling_add_netinfo_result(g, res);
						_sce_net_i5_signaling_call_handler(ctx, reqId,
							     SCE_NP_SIGNALING_EVENT_NETINFO_RESULT,
							     0);
					}
				}
			}
			if (req != NULL) {
				_sce_net_i5_signaling_release_req(g, req);
				sigReqRemoveById(g, reqId);
			}
			if (ctx != NULL)
				_sce_net_i5_signaling_release_ctx(g, ctx);
		}
	} else if (ev->kind == 3) {
		NpSigReq *req = NULL;
		NpSigCtx *ctx = NULL;
		int errCode = (int)(SceIntPtr)ev->data.from;
		if (sigReqLookupBySeq(g, ev->data.seqId, &req) >= 0) {
			if (_sce_net_i5_signaling_get_ctx(g, req->ctxId, &ctx) >= 0)
				_sce_net_i5_signaling_call_handler(ctx, req->reqId,
					     SCE_NP_SIGNALING_EVENT_NETINFO_ERROR, errCode);
			_sce_net_i5_signaling_release_req(g, req);
			sigReqRemoveById(g, req->reqId);
			if (ctx != NULL)
				_sce_net_i5_signaling_release_ctx(g, ctx);
		} else {
			sigSendPipeMsg(NP_SIG_MSG_IMPS_ERR, (SceUInt32)ev->data.seqId,
				       (SceUInt32)errCode, 0);
		}
	}
}

static int sigSendCandidateOffer(NpSigGlobal *g, NpSigConn *conn)
{
	NpSigCandidate *list = NULL;
	NpSigCandidate *node;
	SceNetInAddr localIp;
	NpSigPeerPayload payload;
	int ret;

	conn->localSessionId = (SceUInt16)conn->connId;
	sceClibMemcpy_safe(conn->localKey, g->localKey, sizeof(conn->localKey));

	node = (NpSigCandidate *)sigMemAlloc(sizeof(NpSigCandidate));
	if (node == NULL) {
		ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
		goto error;
	}
	sceClibMemset(node, 0, sizeof(*node));
	node->type = 1u;
	ret = _sce_net_i5_signaling_get_local_addr(&localIp);
	if (ret < 0)
		goto error;
	list = node;
	node->addr = localIp;
	node->port = g->localPort;

	if (g->stunState != NP_SIG_STUN_FAILED && g->stunState != NP_SIG_STUN_NAT_CHECKING &&
	    g->natStatus != SCE_NP_SIGNALING_NETINFO_NAT_STATUS_TYPE1) {
		if ((g->upnpFlags & 2u) != 0 &&
		    _sce_net_i5_signaling_search_clist(list, g->upnpExtAddr, g->localPort) == NULL) {
			node = (NpSigCandidate *)sigMemAlloc(sizeof(NpSigCandidate));
			if (node == NULL) {
				ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
				goto error;
			}
			sceClibMemset(node, 0, sizeof(*node));
			node->type = 4u;
			node->addr = g->upnpExtAddr;
			node->port = g->localPort;
			node->next = list;
			list = node;
		}
		if (_sce_net_i5_signaling_search_clist(list, g->natMappedAddr, g->localPort) == NULL) {
			node = (NpSigCandidate *)sigMemAlloc(sizeof(NpSigCandidate));
			if (node == NULL) {
				ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
				goto error;
			}
			sceClibMemset(node, 0, sizeof(*node));
			node->type = 4u;
			node->addr = g->natMappedAddr;
			node->port = g->localPort;
			node->next = list;
			list = node;
		}
		if ((conn->flags & NP_SIG_CONN_FLAG_SKIP_REFLEXIVE) == 0) {
			if (conn->echoSock >= 0) {
				SceNetInPort_t connMappedPort = conn->connMappedPort;
				if (connMappedPort == 0) {
					if (_sce_net_i5_signaling_search_clist(list, g->natMappedAddr,
							     conn->connLocalPort) == NULL) {
						node = (NpSigCandidate *)sigMemAlloc(sizeof(NpSigCandidate));
						if (node == NULL) {
							ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
							goto error;
						}
						sceClibMemset(node, 0, sizeof(*node));
						node->type = 3u;
						node->addr = g->natMappedAddr;
						node->port = conn->connLocalPort;
						node->next = list;
						list = node;
					}
				} else {
					if (_sce_net_i5_signaling_search_clist(list, g->natMappedAddr,
							     connMappedPort) == NULL) {
						node = (NpSigCandidate *)sigMemAlloc(sizeof(NpSigCandidate));
						if (node == NULL) {
							ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
							goto error;
						}
						sceClibMemset(node, 0, sizeof(*node));
						node->type = 3u;
						node->addr = g->natMappedAddr;
						node->port = connMappedPort;
						node->next = list;
						list = node;
					}
					for (int step = NP_SIG_PREDICTED_PORT_COUNT; step > 0; step--) {
						SceNetInPort_t predPort = sceNetHtons(
							(SceUInt16)(sceNetNtohs(conn->connMappedPort) +
								    step * g->natPortDelta));
						if (_sce_net_i5_signaling_search_clist(list, g->natMappedAddr, predPort) != NULL)
							continue;
						node = (NpSigCandidate *)sigMemAlloc(sizeof(NpSigCandidate));
						if (node == NULL) {
							ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
							goto error;
						}
						sceClibMemset(node, 0, sizeof(*node));
						node->type = 3u;
						node->addr = g->natMappedAddr;
						node->port = predPort;
						node->next = list;
						list = node;
					}
				}
			} else {
				if (g->stunState == NP_SIG_STUN_MAPPED &&
				    _sce_net_i5_signaling_search_clist(list, g->mapped.mappedAddr, g->mapped.mappedPort) == NULL) {
					node = (NpSigCandidate *)sigMemAlloc(sizeof(NpSigCandidate));
					if (node == NULL) {
						ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
						goto error;
					}
					sceClibMemset(node, 0, sizeof(*node));
					node->type = 3u;
					node->addr = g->mapped.mappedAddr;
					node->port = g->mapped.mappedPort;
					node->next = list;
					list = node;
				}
			}
		}
	}

	sceClibMemset(&payload, 0, sizeof(payload));
	payload.sessionId1 = conn->localSessionId;
	payload.sessionId2 = conn->peerSessionId;
	sceClibMemcpy_safe(payload.key, conn->localKey, sizeof(payload.key));
	payload.natStatus = g->natStatus;
	payload.candidates = list;
	ret = sigSendPeerMsg(conn, 1, &payload);
	if (ret >= 0)
		sigConnSetState(conn, NP_SIG_STATE_OFFER_SENT);
	goto out;

error:
	if (node != NULL)
		sigMemFree(node);
out:
	if (list != NULL)
		_sce_net_i5_signaling_free_clist(list);
	return ret;
}

static int sigStartHandshake(NpSigGlobal *g, NpSigConn *conn)
{
	int ret = 0;

	if (g->stunState == NP_SIG_STUN_NAT_CHECKING) {
		sigConnSetState(conn, NP_SIG_STATE_WAIT_RETRY);
		if (conn->remainingTimeoutUs < 100000)
			return SCE_NP_MATCHING2_SIGNALING_ERROR_TIMEOUT;
	} else if (g->stunState == NP_SIG_STUN_FAILED) {
		ret = sigSendCandidateOffer(g, conn);
		if (ret < 0)
			return ret;
	} else if (g->natStatus == SCE_NP_SIGNALING_NETINFO_NAT_STATUS_TYPE1) {
		ret = sigSendCandidateOffer(g, conn);
		if (ret < 0)
			return ret;
	} else if (g->natStatus == SCE_NP_SIGNALING_NETINFO_NAT_STATUS_TYPE2 &&
		   g->stunMappedCtxId != 0 && g->stunSock >= 0) {
		SceUInt64 now = sceKernelGetProcessTimeWide();
		if (g->stunState == NP_SIG_STUN_MAPPED && now < g->mappedExpireTime) {
			ret = sigSendCandidateOffer(g, conn);
			if (ret < 0)
				return ret;
		} else {
			if (g->stunState != NP_SIG_STUN_MAPPING) {
				ret = _sce_net_stun_binding_request_with_socket(g->stunMappedCtxId, g->stunSock, 0);
				if (ret < 0)
					return ret;
				g->stunState = NP_SIG_STUN_MAPPING;
			}
			sigConnSetState(conn, NP_SIG_STATE_WAIT_GLOBAL_STUN);
		}
	} else if (g->natPortPreserve == 1) {
		_sce_net_i5_signaling_create_echo_socket(g, conn);
		ret = sigSendCandidateOffer(g, conn);
		if (ret < 0)
			return ret;
	} else if (g->connStunBusy == 1) {
		if ((conn->flags & NP_SIG_CONN_FLAG_PEER_OFFERED) != 0 &&
		    _sce_net_i5_signaling_search_clist(conn->candidates, g->natMappedAddr, 0) != NULL) {
			conn->flags |= NP_SIG_CONN_FLAG_SKIP_REFLEXIVE;
			ret = sigSendCandidateOffer(g, conn);
			if (ret < 0)
				return ret;
		} else {
			sigConnSetState(conn, NP_SIG_STATE_WAIT_RETRY);
			if (conn->remainingTimeoutUs < 100000)
				return SCE_NP_MATCHING2_SIGNALING_ERROR_TIMEOUT;
		}
	} else {
		conn->flags |= NP_SIG_CONN_FLAG_STUN_IN_FLIGHT;
		_sce_net_i5_signaling_create_echo_socket(g, conn);
		ret = _sce_net_stun_binding_request_with_socket(g->stunMappedCtxId, conn->dummySock, conn->connId);
		if (ret >= 0) {
			sigConnSetState(conn, NP_SIG_STATE_WAIT_CONN_STUN);
			g->connStunBusy = 1;
			conn->flags |= NP_SIG_CONN_FLAG_OWNS_STUN_LOCK;
		} else {
			_sce_net_i5_signaling_destroy_echo_socket(g, conn);
			conn->flags &= ~NP_SIG_CONN_FLAG_STUN_IN_FLIGHT;
			ret = sigSendCandidateOffer(g, conn);
			if (ret < 0)
				return ret;
		}
	}

	if (conn->state == NP_SIG_STATE_WAIT_RETRY) {
		SceNpCommon_40724BEA(&g->calloutCtx, &conn->timeoutCallout, 100000ULL,
				     _sce_net_i5_signaling_short_timer_handler, (void *)(SceUIntPtr)conn->connId);
		conn->remainingTimeoutUs -= 100000;
	} else {
		SceNpCommon_40724BEA(&g->calloutCtx, &conn->timeoutCallout,
				     (SceUInt64)(SceInt64)conn->remainingTimeoutUs,
				     _sce_net_i5_signaling_timeout_handler, (void *)(SceUIntPtr)conn->connId);
	}
	return ret;
}

static void sigHandleStunMappedEvent(NpSigGlobal *g, NpSigPipeMsg pipeMsg)
{
	switch (pipeMsg.type) {
	case NP_SIG_MSG_STUN_MAPPED_OK:
		g->mapped.mappedAddr.s_addr = pipeMsg.value;
		g->mapped.mappedPort = (SceNetInPort_t)pipeMsg.extra;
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
			SceSize sent;
			pipeMsg.type = NP_SIG_MSG_STUN_READY;
			pipeMsg.id = c->connId;
			if (sceKernelSendMsgPipe(g->eventPipeId, &pipeMsg, sizeof(pipeMsg), 1,
						 &sent, NULL) < 0)
				break;
		}
	}
	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
}

static void sigHandleConnStunEvent(NpSigGlobal *g, NpSigPipeMsg pipeMsg)
{
	NpSigConn *conn = NULL;
	if (_sce_net_i5_signaling_get_conn(g, pipeMsg.id, &conn) >= 0) {
		switch (pipeMsg.type) {
		case NP_SIG_MSG_CONN_STUN_OK:
			conn->flags &= ~NP_SIG_CONN_FLAG_STUN_IN_FLIGHT;
			conn->connMappedPort = (SceNetInPort_t)pipeMsg.extra;
			break;
		case NP_SIG_MSG_CONN_STUN_ERR:
			conn->flags &= ~NP_SIG_CONN_FLAG_STUN_IN_FLIGHT;
			_sce_net_i5_signaling_destroy_echo_socket(g, conn);
			break;
		}
		if (conn->state == NP_SIG_STATE_WAIT_CONN_STUN) {
			SceSize sent;
			pipeMsg.type = NP_SIG_MSG_STUN_READY;
			pipeMsg.id = conn->connId;
			sceKernelSendMsgPipe(g->eventPipeId, &pipeMsg, sizeof(pipeMsg), 1, &sent,
					     NULL);
		}
	}
	if (conn != NULL)
		_sce_net_i5_signaling_release_conn(g, conn);
}

static int sigEstablishConn(NpSigGlobal *g, NpSigConn *conn)
{
	NpSigKeyIoctlArg keyArg;
	int ret;

	SceNpCommon_BDCD318E(&g->calloutCtx, &conn->timeoutCallout, NULL);

	sceClibMemset(&keyArg, 0, sizeof(keyArg));
	keyArg.peer.sin_addr = conn->peerAddr;
	keyArg.peer.sin_port = conn->peerPort;
	keyArg.localPort = conn->activeLocalPort;
	sceClibMemcpy_safe(keyArg.key, conn->peerKey, sizeof(conn->peerKey));
	keyArg.keyType = NP_SIG_KEY_TYPE_PEER;

	int s = sceNetSocket("SceNpSignalingIoctl", SCE_NET_AF_INET, 6, 0);
	ret = s;
	if (s < 0)
		return ret;
	ret = SceNetInternal_333F9CB3(s, NP_SIG_IOCTL_ADD_PEER_KEY, &keyArg);
	sceNetSocketClose(s);
	if (ret < 0)
		return ret;

	sigConnSetState(conn, NP_SIG_STATE_ESTABLISHED);
	_sce_net_i5_signaling_call_handler_all(conn, SCE_NP_SIGNALING_EVENT_ESTABLISHED, 0);

	if (conn->ctxRefs != NULL) {
		if ((conn->flags & NP_SIG_CONN_FLAG_NOTIFIED_ACTIVE) == 0) {
			ret = sigSendPeerEmptyMsg(conn, 7);
			if (ret < 0)
				return ret;
			conn->flags |= NP_SIG_CONN_FLAG_NOTIFIED_ACTIVE;
		}
	} else {
		SceNpCommon_40724BEA(&g->calloutCtx, &conn->timeoutCallout, 60000000ULL,
				     _sce_net_i5_signaling_timeout_handler, (void *)(SceUIntPtr)conn->connId);
	}

	if ((conn->flags & NP_SIG_CONN_FLAG_PEER_ACTIVE) != 0)
		_sce_net_i5_signaling_call_handler_all(conn, SCE_NP_SIGNALING_EVENT_MUTUAL_ACTIVATED, 0);

	return _sce_net_i5_signaling_send_pp_probe(g, conn);
}

static void sigHandleImpsAck(NpSigGlobal *g, NpSigPipeMsg pipeMsg)
{
	NpSigConn *conn = NULL;
	int ret = sigConnLookupBySeq(g, (SceInt32)pipeMsg.id, &conn);

	if (ret >= 0) {
		conn->impsSeqId = 0;
		switch (pipeMsg.type) {
		case NP_SIG_MSG_IMPS_ACK:
			switch (conn->state) {
			case NP_SIG_STATE_OFFER_SENT:
				if ((conn->flags & NP_SIG_CONN_FLAG_PEER_OFFERED) != 0) {
					SceSize sent;
					sigConnSetState(conn, NP_SIG_STATE_PROBING);
					conn->deadlineTime =
						sceKernelGetProcessTimeWide() + 10000000ULL;
					/* the handled message is reused as the echo timer request */
					pipeMsg.type = NP_SIG_MSG_ECHO_TIMER;
					pipeMsg.id = conn->connId;
					ret = sceKernelSendMsgPipe(g->eventPipeId, &pipeMsg,
								   sizeof(pipeMsg), 1, &sent, NULL);
				} else {
					sigConnSetState(conn, NP_SIG_STATE_WAIT_OFFER);
				}
				break;
			case NP_SIG_STATE_SELECT_SENT:
				if ((conn->flags & NP_SIG_CONN_FLAG_PEER_SELECTED) != 0)
					ret = sigEstablishConn(g, conn);
				else
					sigConnSetState(conn, NP_SIG_STATE_WAIT_SELECT);
				break;
			}
			break;
		case NP_SIG_MSG_IMPS_ERR:
			switch (conn->state) {
			case NP_SIG_STATE_OFFER_SENT:
			case NP_SIG_STATE_SELECT_SENT:
				ret = (int)pipeMsg.value;
				break;
			}
			break;
		}
	}

	if (conn != NULL && ret < 0)
		_sce_net_i5_signaling_conn_terminate_proc(g, conn, ret, 3);
	if (conn != NULL)
		_sce_net_i5_signaling_release_conn(g, conn);
}

static void sigHandleConnDead(NpSigGlobal *g, NpSigPipeMsg pipeMsg)
{
	NpSigConn *conn = NULL;
	NpSigPeerPayload *payload = (NpSigPeerPayload *)(SceUIntPtr)pipeMsg.value;
	int ret = 0;

	switch (pipeMsg.type) {
	case NP_SIG_MSG_PEER_TERM:
		ret = _sce_net_i5_signaling_get_conn(g, pipeMsg.id, &conn);
		break;
	case NP_SIG_MSG_CONN_STALE:
		ret = sigConnLookupByIdAny(g, pipeMsg.id, &conn);
		break;
	}
	if (ret >= 0)
		ret = SCE_NP_SIGNALING_ERROR_TERMINATED_BY_PEER;

	if (conn != NULL && ret < 0)
		_sce_net_i5_signaling_conn_terminate_proc(g, conn, ret, 3);
	if (conn != NULL)
		_sce_net_i5_signaling_release_conn(g, conn);
	if (payload != NULL) {
		if (payload->candidates != NULL)
			_sce_net_i5_signaling_free_clist(payload->candidates);
		sigMemFree(payload);
	}
}

static void sigHandlePeerActiveEvent(NpSigGlobal *g, NpSigPipeMsg pipeMsg)
{
	NpSigConn *conn = NULL;
	NpSigPeerPayload *payload = (NpSigPeerPayload *)(SceUIntPtr)pipeMsg.value;
	int ret = _sce_net_i5_signaling_get_conn(g, pipeMsg.id, &conn);

	if (ret >= 0) {
		switch (pipeMsg.type) {
		case NP_SIG_MSG_PEER_ACTIVATED:
			conn->flags |= NP_SIG_CONN_FLAG_PEER_ACTIVE;
			if (conn->state == NP_SIG_STATE_ESTABLISHED) {
				_sce_net_i5_signaling_call_handler_all(conn, SCE_NP_SIGNALING_EVENT_PEER_ACTIVATED, 0);
				_sce_net_i5_signaling_call_handler_all(conn, SCE_NP_SIGNALING_EVENT_MUTUAL_ACTIVATED, 0);
			}
			break;
		case NP_SIG_MSG_PEER_DEACTIVATED:
			conn->flags &= ~NP_SIG_CONN_FLAG_PEER_ACTIVE;
			if (conn->state == NP_SIG_STATE_ESTABLISHED)
				_sce_net_i5_signaling_call_handler_all(conn, SCE_NP_SIGNALING_EVENT_PEER_DEACTIVATED, 0);
			break;
		}
	}

	if (conn != NULL && ret < 0)
		_sce_net_i5_signaling_conn_terminate_proc(g, conn, ret, 3);
	if (conn != NULL)
		_sce_net_i5_signaling_release_conn(g, conn);
	if (payload != NULL) {
		if (payload->candidates != NULL)
			_sce_net_i5_signaling_free_clist(payload->candidates);
		sigMemFree(payload);
	}
}

void _sce_net_i5_signaling_event_conn(NpSigGlobal *g, NpSigPipeMsg pipeMsg)
{
	switch (pipeMsg.type) {
	case NP_SIG_MSG_ACTIVATE: {
		NpSigCtx *ctx = NULL;
		NpSigConn *conn = NULL;
		int ret = _sce_net_i5_signaling_get_ctx(g, pipeMsg.extra, &ctx);
		if (ret >= 0) {
			ret = _sce_net_i5_signaling_get_conn(g, pipeMsg.id, &conn);
			if (ret >= 0) {
				if (conn->state == NP_SIG_STATE_INIT) {
					conn->remainingTimeoutUs = 30000000;
					ret = sigStartHandshake(g, conn);
				} else if (conn->state == NP_SIG_STATE_ESTABLISHED) {
					SceNpCommon_BDCD318E(&g->calloutCtx,
							     &conn->timeoutCallout, NULL);
					_sce_net_i5_signaling_call_handler(ctx, conn->connId,
						     SCE_NP_SIGNALING_EVENT_ESTABLISHED, 0);
					if ((conn->flags & NP_SIG_CONN_FLAG_NOTIFIED_ACTIVE) == 0) {
						ret = sigSendPeerEmptyMsg(conn, 7);
						if (ret < 0)
							goto act_done;
						conn->flags |= NP_SIG_CONN_FLAG_NOTIFIED_ACTIVE;
					}
					if ((conn->flags & NP_SIG_CONN_FLAG_PEER_ACTIVE) != 0)
						_sce_net_i5_signaling_call_handler(ctx, conn->connId,
							     SCE_NP_SIGNALING_EVENT_MUTUAL_ACTIVATED,
							     0);
				}
			}
		}
act_done:
		if (ctx != NULL) {
			if (conn != NULL && ret < 0)
				_sce_net_i5_signaling_conn_terminate_proc(g, conn, ret, 3);
			_sce_net_i5_signaling_release_ctx(g, ctx);
		}
		if (conn != NULL)
			_sce_net_i5_signaling_release_conn(g, conn);
		break;
	}
	case NP_SIG_MSG_DEACTIVATE: {
		NpSigConn *conn = NULL;
		int ret = _sce_net_i5_signaling_get_conn(g, pipeMsg.id, &conn);
		if (ret >= 0 && conn->state == NP_SIG_STATE_ESTABLISHED && conn->ctxRefs == NULL) {
			SceNpCommon_BDCD318E(&g->calloutCtx, &conn->timeoutCallout, NULL);
			SceNpCommon_40724BEA(&g->calloutCtx, &conn->timeoutCallout, 60000000ULL,
					     _sce_net_i5_signaling_timeout_handler,
					     (void *)(SceUIntPtr)conn->connId);
			if ((conn->flags & NP_SIG_CONN_FLAG_NOTIFIED_ACTIVE) != 0) {
				ret = sigSendPeerEmptyMsg(conn, 8);
				if (ret >= 0)
					conn->flags &= ~NP_SIG_CONN_FLAG_NOTIFIED_ACTIVE;
			}
		}
		if (conn != NULL && ret < 0)
			_sce_net_i5_signaling_conn_terminate_proc(g, conn, ret, 3);
		if (conn != NULL)
			_sce_net_i5_signaling_release_conn(g, conn);
		break;
	}
	case NP_SIG_MSG_STUN_MAPPED_OK:
	case NP_SIG_MSG_STUN_MAPPED_ERR:
		sigHandleStunMappedEvent(g, pipeMsg);
		break;
	case NP_SIG_MSG_IMPS_ACK:
	case NP_SIG_MSG_IMPS_ERR:
		sigHandleImpsAck(g, pipeMsg);
		break;
	case NP_SIG_MSG_PEER_OFFER: {
		NpSigPeerPayload *payload = (NpSigPeerPayload *)(SceUIntPtr)pipeMsg.value;
		NpSigConn *conn = NULL;
		int ret = _sce_net_i5_signaling_get_conn(g, pipeMsg.id, &conn);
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

			if (conn->state == NP_SIG_STATE_INIT) {
				conn->remainingTimeoutUs = 30000000;
				ret = sigStartHandshake(g, conn);
			} else if (conn->state == NP_SIG_STATE_WAIT_OFFER) {
				sigConnSetState(conn, NP_SIG_STATE_PROBING);
				conn->deadlineTime = sceKernelGetProcessTimeWide() + 10000000ULL;
				NpSigPipeMsg msg;
				SceSize sent;
				msg.type = NP_SIG_MSG_ECHO_TIMER;
				msg.id = conn->connId;
				ret = sceKernelSendMsgPipe(g->eventPipeId, &msg, sizeof(msg), 1,
							   &sent, NULL);
			}
		}
		if (conn != NULL && ret < 0)
			_sce_net_i5_signaling_conn_terminate_proc(g, conn, ret, 3);
		if (conn != NULL)
			_sce_net_i5_signaling_release_conn(g, conn);
		if (payload != NULL) {
			if (payload->candidates != NULL)
				_sce_net_i5_signaling_free_clist(payload->candidates);
			sigMemFree(payload);
		}
		break;
	}
	case NP_SIG_MSG_PEER_SELECT: {
		NpSigPeerPayload *payload = (NpSigPeerPayload *)(SceUIntPtr)pipeMsg.value;
		NpSigConn *conn = NULL;
		int order = 0;
		int ret = _sce_net_i5_signaling_get_conn(g, pipeMsg.id, &conn);
		if (ret >= 0) {
			ret = sceNpCmpNpIdInOrder(&conn->localNpId, &conn->peerNpId, &order);
			if (ret >= 0) {
				if (order < 0) {
					NpSigCandidate *sel = payload->candidates;
					conn->mappedPort = sel->port;
					conn->mappedAddr = sel->addr;
					conn->peerAddr = sel->mappedAddr;
					conn->peerPort = sel->mappedPort;
				}
				conn->activeEchoSock = -1;
				for (NpSigCandidate *c = conn->candidates; c != NULL; c = c->next) {
					if (c->addr.s_addr == conn->peerAddr.s_addr &&
					    c->port == conn->peerPort) {
						conn->activeEchoSock = c->sock;
						conn->activeLocalPort = c->localPort;
					}
				}
				if (conn->activeEchoSock < 0) {
					conn->activeEchoSock = g->echoSock;
					conn->activeLocalPort = g->localPort;
					if (conn->echoSock >= 0 &&
					    payload->candidates->type == 3u) {
						conn->activeEchoSock = conn->echoSock;
						conn->activeLocalPort = conn->connLocalPort;
					}
				}
				conn->flags |= NP_SIG_CONN_FLAG_PEER_SELECTED;
				if (conn->state == NP_SIG_STATE_WAIT_SELECT)
					ret = sigEstablishConn(g, conn);
			}
		}
		if (conn != NULL && ret < 0)
			_sce_net_i5_signaling_conn_terminate_proc(g, conn, ret, 3);
		if (conn != NULL)
			_sce_net_i5_signaling_release_conn(g, conn);
		if (payload != NULL) {
			if (payload->candidates != NULL)
				_sce_net_i5_signaling_free_clist(payload->candidates);
			sigMemFree(payload);
		}
		break;
	}
	case NP_SIG_MSG_PEER_TERM:
	case NP_SIG_MSG_CONN_STALE:
		sigHandleConnDead(g, pipeMsg);
		break;
	case NP_SIG_MSG_CONN_TIMEOUT: {
		NpSigConn *conn = NULL;
		int ret = _sce_net_i5_signaling_get_conn(g, pipeMsg.id, &conn);
		if (ret >= 0)
			ret = SCE_NP_SIGNALING_ERROR_TIMEOUT;
		if (conn != NULL) {
			_sce_net_i5_signaling_conn_terminate_proc(g, conn, ret, 3);
			_sce_net_i5_signaling_release_conn(g, conn);
		}
		break;
	}
	case NP_SIG_MSG_STUN_READY: {
		NpSigConn *conn = NULL;
		int ret = _sce_net_i5_signaling_get_conn(g, pipeMsg.id, &conn);
		if (ret >= 0 && (conn->state == NP_SIG_STATE_WAIT_GLOBAL_STUN ||
				 conn->state == NP_SIG_STATE_WAIT_CONN_STUN))
			ret = sigSendCandidateOffer(g, conn);
		if (conn != NULL && ret < 0)
			_sce_net_i5_signaling_conn_terminate_proc(g, conn, ret, 3);
		if (conn != NULL)
			_sce_net_i5_signaling_release_conn(g, conn);
		break;
	}
	case NP_SIG_MSG_TERMINATE: {
		NpSigConn *conn = NULL;
		int ret = _sce_net_i5_signaling_get_conn(g, pipeMsg.id, &conn);
		if (ret >= 0)
			ret = SCE_NP_SIGNALING_ERROR_TERMINATED_BY_MYSELF;
		if (conn != NULL && ret < 0)
			_sce_net_i5_signaling_conn_terminate_proc(g, conn, ret, 3);
		if (conn != NULL)
			_sce_net_i5_signaling_release_conn(g, conn);
		break;
	}
	case NP_SIG_MSG_RETRY_HANDSHAKE: {
		NpSigConn *conn = NULL;
		int ret = _sce_net_i5_signaling_get_conn(g, pipeMsg.id, &conn);
		if (ret >= 0 && conn->state == NP_SIG_STATE_WAIT_RETRY)
			ret = sigStartHandshake(g, conn);
		if (conn != NULL && ret < 0)
			_sce_net_i5_signaling_conn_terminate_proc(g, conn, ret, 3);
		if (conn != NULL)
			_sce_net_i5_signaling_release_conn(g, conn);
		break;
	}
	case NP_SIG_MSG_CONN_STUN_OK:
	case NP_SIG_MSG_CONN_STUN_ERR:
		sigHandleConnStunEvent(g, pipeMsg);
		break;
	case NP_SIG_MSG_PEER_ACTIVATED:
	case NP_SIG_MSG_PEER_DEACTIVATED:
		sigHandlePeerActiveEvent(g, pipeMsg);
		break;
	default:
		break;
	}
}
