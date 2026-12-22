/*
 * np_signaling_core.c: core state management, lists, callbacks, STUN callback, and main thread.
 */
#include "np_signaling_internal.h"

extern NpSigGlobal g_sigGlobal;

static SceUInt32 s_lastCtxId = SCE_NP_SIGNALING_CTX_MAX;
static SceUInt32 s_lastReqId;
static SceUInt32 s_lastConnId;

static int _sce_net_i5_signaling_event_main(SceSize args, void *argp);
static int _sce_net_i5_signaling_add_new_ctx(NpSigGlobal *g, NpSigCtx *ctx, SceUInt32 *ctxIdOut);
static void _sce_net_i5_signaling_destroy_ctx_internal(NpSigGlobal *g, SceUInt32 ctxId);
static int sigReqLookupInternal(NpSigGlobal *g, SceUInt32 key, NpSigReq **reqOut, int mode);
static void _sce_net_i5_signaling_delete_req_internal(NpSigGlobal *g, SceUInt32 key, int mode);
static int sigConnLookupInternal(NpSigGlobal *g, SceUInt32 key, NpSigConn **connOut, int mode,
				 int includeStale);

static void sigHandleNatInfoMsg(NpSigGlobal *g, NpSigPipeMsg msg)
{
	if (msg.type == NP_SIG_MSG_NAT_INFO_OK) {
		SceNetInAddr localIp;
		g->stunState = NP_SIG_STUN_NAT_DONE;
		g->natMappingType = (SceInt32)((msg.id >> 24) & 0xFFu);
		g->natPortPreserve = (SceInt32)((msg.id >> 16) & 0xFFu);
		g->natPortDelta = (SceInt32)((msg.id >> 8) & 0xFFu);
		g->upnpFlags = msg.id & 0xFFu;
		g->upnpExtAddr.s_addr = msg.extra;
		g->natMappedAddr.s_addr = msg.value;
		sceClibMemset(&localIp, 0, sizeof(localIp));
		_sce_net_i5_signaling_get_local_addr(&localIp);
		if (localIp.s_addr == g->natMappedAddr.s_addr) {
			g->natStatus = SCE_NP_SIGNALING_NETINFO_NAT_STATUS_TYPE1;
		} else if (((g->upnpFlags & 2u) != 0 &&
			    g->upnpExtAddr.s_addr == g->natMappedAddr.s_addr) ||
			   g->natMappingType == 0) {
			g->natStatus = SCE_NP_SIGNALING_NETINFO_NAT_STATUS_TYPE2;
		} else {
			g->natStatus = SCE_NP_SIGNALING_NETINFO_NAT_STATUS_TYPE3;
		}
	} else if (msg.type == NP_SIG_MSG_NAT_INFO_ERR) {
		int netState = -1;
		SceNetCtl_E8E8DF18(&netState);
		if (netState == -1 || netState == 4) {
			if (msg.value != 4u) {
				if ((g->stunFlags & 1u) != 0)
					g->stunState = NP_SIG_STUN_FAILED;
				else
					g->stunFlags |= 2u;
			}
		} else {
			g->echoRestartFlag = 1;
		}
	}
}

static void sigHandleCoreMsg(NpSigGlobal *g, NpSigPipeMsg msg)
{
	SceUInt8 drainBuf[2048];
	SceNpServiceState svcState;
	SceNetEpollEvent ev;

	switch (msg.type) {
	case NP_SIG_MSG_CTX_DESTROYED: {
		int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
		NpSigConn *conn = g->connList;
		while (conn != NULL) {
			++conn->refCount;
			NpSigConn *nextConn = conn->next;
			NpSigCtxRef *ref = conn->ctxRefs;
			NpSigCtxRef *prevRef = NULL;
			while (ref != NULL) {
				if (ref->ctxId == msg.extra) {
					if (prevRef != NULL)
						prevRef->next = ref->next;
					else
						conn->ctxRefs = ref->next;
					sigMemFree(ref);
					if (conn->ctxRefs == NULL)
						_sce_net_i5_signaling_conn_terminate_proc(g, conn,
								 SCE_NP_SIGNALING_ERROR_TERMINATED_BY_PEER, 1);
					break;
				}
				prevRef = ref;
				ref = ref->next;
			}
			_sce_net_i5_signaling_release_conn(g, conn);
			conn = nextConn;
		}

		NpSigReq *req = g->reqList;
		while (req != NULL) {
			++req->refCount;
			NpSigReq *nextReq = req->next;
			if (req->ctxId == msg.extra && (req->reqId & 0x41000000u) == 0x41000000u)
				sigReqRemoveById(g, req->reqId);
			_sce_net_i5_signaling_release_req(g, req);
			req = nextReq;
		}

		if (locked == 0)
			sceKernelUnlockLwMutex(&g->lock, 1);
		break;
	}
	case NP_SIG_MSG_POLL_IMPS: {
		if (sceNpGetServiceState(&svcState) == 0)
			g->serviceState = svcState;

		int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
		int eid = -1;
		for (NpSigConn *c = g->echoConnList; c != NULL; c = c->echoNext) {
			if (c->dummySock >= 0 && (c->flags & NP_SIG_CONN_FLAG_STUN_IN_FLIGHT) == 0) {
				int e = sceNetEpollCreate("SceNpSignalingMain", 0);
				if (e >= 0) {
					eid = e;
					sceClibMemset(&ev, 0, sizeof(ev));
					ev.events = SCE_NET_EPOLLIN;
					ev.data.fd = c->dummySock;
					if (sceNetEpollControl(eid, SCE_NET_EPOLL_CTL_ADD,
							       c->dummySock, &ev) >= 0) {
						while (sceNetEpollWait(eid, &ev, 1, 0) > 0 &&
						       sceNetRecvfrom(c->dummySock, drainBuf,
								      sizeof(drainBuf), 0, NULL,
								      NULL) >= 0)
							;
					}
				}
				if (eid >= 0) {
					sceNetEpollDestroy(eid);
					eid = -1;
				}
			}
		}
		if (locked == 0)
			sceKernelUnlockLwMutex(&g->lock, 1);

		sigImpsPoll();
		SceNpCommon_40724BEA(&g->calloutCtx, &g->pollCallout, 200000ULL,
				     sigCalloutPollImps, NULL);
		break;
	}
	case NP_SIG_MSG_START_NAT_CHECK:
		if (_sce_net_stun_test_request_with_socket(g->stunNatCtxId, g->stunSock, 0) >= 0)
			g->stunState = NP_SIG_STUN_NAT_CHECKING;
		else
			g->stunState = NP_SIG_STUN_FAILED;
		break;
	case NP_SIG_MSG_NAT_INFO_OK:
	case NP_SIG_MSG_NAT_INFO_ERR:
		sigHandleNatInfoMsg(g, msg);
		break;
	default:
		break;
	}
}

int _sce_net_i5_signaling_init(SceInt32 priority, SceInt32 affinity, SceSize stackSize)
{
	NpSigGlobal *argp = &g_sigGlobal;
	SceKernelLwMutexOptParam mtxOpt;
	SceKernelThreadOptParam thrOpt;
	NpSigKeyIoctlArg keyArg;
	int ret;

	sceClibMemset(&g_sigGlobal, 0, sizeof(g_sigGlobal));
	g_sigGlobal.eventPipeId = -1;
	g_sigGlobal.sdkVersion = SceLibKernel_9F793F84();

	mtxOpt.size = sizeof(mtxOpt);
	ret = sceKernelCreateLwMutex(&g_sigGlobal.lock, "SceNpSignalingLock", 2u, 0, &mtxOpt);
	if (ret < 0)
		return ret;

	SceUID pipeId = sceKernelCreateMsgPipe("SceNpSignalingEventQueue", 64, 12, 0x400u, NULL);
	ret = pipeId;
	if (pipeId < 0)
		goto fail;
	argp->eventPipeId = pipeId;

	ret = SceNpCommon_9AEF645B(&argp->calloutCtx, "SceNpSignalingCallout", 0x4000u,
				   priority, affinity);
	if (ret < 0)
		goto fail;

	int ioctlSock = sceNetSocket("SceNpSignalingIoctl", SCE_NET_AF_INET, 6, 0);
	ret = ioctlSock;
	if (ioctlSock < 0)
		goto fail;
	sceClibMemset(&keyArg, 0, sizeof(keyArg));
	keyArg.keyType = NP_SIG_KEY_TYPE_PEER;
	ret = SceNetInternal_333F9CB3(ioctlSock, NP_SIG_IOCTL_CLEAR_KEYS, &keyArg);
	sceNetSocketClose(ioctlSock);
	if (ret < 0)
		goto fail;

	ret = _sce_net_stun_init(0x4000u, _sce_net_i5_signaling_random);
	if (ret < 0)
		goto fail;

	sceNpCommonGetNpEnviroment(argp->npEnv);
	argp->threadPriority = priority;
	argp->cpuAffinityMask = affinity;

	sceClibMemset(&thrOpt, 0, 8u);
	thrOpt.size = 8u;
	SceUID mainThr = sceKernelCreateThread("SceNpSignalingMain", _sce_net_i5_signaling_event_main,
					       priority, stackSize, 0, affinity, &thrOpt);
	ret = mainThr;
	if (mainThr < 0)
		goto fail;
	argp->mainThreadId = mainThr;

	sceClibMemset(&thrOpt, 0, 8u);
	thrOpt.size = 8u;
	SceUID echoThr = sceKernelCreateThread("SceNpSignalingEcho", _sce_net_i5_signaling_echo_thread,
					       priority, 0x4000u, 0, affinity, &thrOpt);
	ret = echoThr;
	if (echoThr < 0)
		return ret;
	argp->echoThreadId = echoThr;

	ret = sceKernelStartThread(argp->mainThreadId, sizeof(argp), &argp);
	if (ret >= 0) {
		SceNpCommon_40724BEA(&argp->calloutCtx, &argp->pollCallout, 200000ULL,
				     sigCalloutPollImps, NULL);
		return ret;
	}

fail: {
	int stat = 0;
	if (argp->echoThreadId > 0) {
		argp->echoStopFlag = 1;
		sceKernelWaitThreadEnd(argp->echoThreadId, &stat, NULL);
		sceKernelDeleteThread(argp->echoThreadId);
	}
	argp->echoThreadId = 0;

	int exitStat = 0;
	if (argp->eventPipeId >= 0) {
		NpSigPipeMsg msg;
		SceSize sent;
		msg.type = NP_SIG_MSG_EXIT;
		exitStat = sceKernelSendMsgPipe(argp->eventPipeId, &msg, sizeof(msg), 1, &sent,
						NULL);
	}
	if (argp->mainThreadId > 0) {
		sceKernelWaitThreadEnd(argp->mainThreadId, &exitStat, NULL);
		sceKernelDeleteThread(argp->mainThreadId);
		argp->mainThreadId = 0;
	}
	_sce_net_stun_term();
	SceNpCommon_48314C6E(&argp->calloutCtx);
	if (argp->eventPipeId >= 0) {
		sceKernelDeleteMsgPipe(argp->eventPipeId);
		argp->eventPipeId = 0;
	}
	sceKernelDeleteLwMutex(&argp->lock);
	return ret;
}
}

int _sce_net_i5_signaling_term(void)
{
	int stat = 0;
	int exitStat = 0;
	SceSize sent;
	NpSigPipeMsg msg;
	NpSigKeyIoctlArg keyArg;

	SceNpCommon_BDCD318E(&g_sigGlobal.calloutCtx, &g_sigGlobal.pollCallout, NULL);
	if (g_sigGlobal.echoThreadId > 0) {
		g_sigGlobal.echoStopFlag = 1;
		sceKernelWaitThreadEnd(g_sigGlobal.echoThreadId, &stat, NULL);
		sceKernelDeleteThread(g_sigGlobal.echoThreadId);
	}
	g_sigGlobal.echoThreadId = 0;

	if (g_sigGlobal.eventPipeId >= 0) {
		msg.type = NP_SIG_MSG_EXIT;
		exitStat = sceKernelSendMsgPipe(g_sigGlobal.eventPipeId, &msg, sizeof(msg), 1,
						&sent, NULL);
	}
	if (g_sigGlobal.mainThreadId > 0) {
		sceKernelWaitThreadEnd(g_sigGlobal.mainThreadId, &exitStat, NULL);
		sceKernelDeleteThread(g_sigGlobal.mainThreadId);
		g_sigGlobal.mainThreadId = 0;
	}

	NpSigCtx *ctx = g_sigGlobal.ctxList;
	while (ctx != NULL) {
		NpSigCtx *next = ctx->next;
		sigMemFree(ctx);
		ctx = next;
	}

	NpSigConn *conn = g_sigGlobal.connList;
	while (conn != NULL) {
		NpSigConn *next = conn->next;
		if (conn->candidates != NULL)
			_sce_net_i5_signaling_free_clist(conn->candidates);
		if (conn->ctxRefs != NULL)
			_sce_net_i5_signaling_free_ctx_entry(conn->ctxRefs);
		sigMemFree(conn);
		conn = next;
	}

	NpSigReq *req = g_sigGlobal.reqList;
	while (req != NULL) {
		NpSigReq *next = req->next;
		sigMemFree(req);
		req = next;
	}

	NpSigNetInfoResult *res = g_sigGlobal.resultList;
	while (res != NULL) {
		NpSigNetInfoResult *next = res->next;
		sigMemFree(res);
		res = next;
	}

	_sce_net_stun_term();

	int ioctlSock = sceNetSocket("SceNpSignalingIoctl", SCE_NET_AF_INET, 6, 0);
	if (ioctlSock >= 0) {
		sceClibMemset(&keyArg, 0, sizeof(keyArg));
		keyArg.keyType = NP_SIG_KEY_TYPE_PEER;
		SceNetInternal_333F9CB3(ioctlSock, NP_SIG_IOCTL_CLEAR_KEYS, &keyArg);
		sceNetSocketClose(ioctlSock);
	}

	SceNpCommon_48314C6E(&g_sigGlobal.calloutCtx);
	if (g_sigGlobal.eventPipeId >= 0) {
		sceKernelDeleteMsgPipe(g_sigGlobal.eventPipeId);
		g_sigGlobal.eventPipeId = -1;
	}
	sceKernelDeleteLwMutex(&g_sigGlobal.lock);
	return 0;
}

int _sce_net_i5_signaling_create_ctx(const SceNpId *npId, SceNpSignalingHandler handler, void *arg,
		     SceUInt32 *ctxIdOut)
{
	NpSigCtx *ctx = (NpSigCtx *)sigMemAlloc(sizeof(NpSigCtx));
	int ret;

	if (ctx != NULL) {
		sceClibMemset(ctx, 0, sizeof(*ctx));
		sceClibMemcpy_safe(&ctx->npId, npId, sizeof(SceNpId));
		ctx->handler = handler;
		ctx->arg = arg;
		ctx->flags = 2u;
		ret = _sce_net_i5_signaling_add_new_ctx(&g_sigGlobal, ctx, ctxIdOut);
		if (ret >= 0)
			return ret;
	} else {
		ret = SCE_NP_SIGNALING_ERROR_OUT_OF_MEMORY;
	}

	if (ctx != NULL)
		sigMemFree(ctx);
	return ret;
}

int _sce_net_i5_signaling_destroy_ctx(SceUInt32 ctxId)
{
	_sce_net_i5_signaling_clear_netinfo_result(&g_sigGlobal, ctxId);
	_sce_net_i5_signaling_destroy_ctx_internal(&g_sigGlobal, ctxId);
	return 0;
}

int sigCoreGetLocalNetInfoInternal(SceNpSignalingNetInfo *info)
{
	int ret = _sce_net_i5_signaling_get_local_addr(&info->local_addr);
	if (ret < 0)
		return ret;

	if (info->size != sizeof(SceNpSignalingNetInfo))
		return SCE_NP_SIGNALING_ERROR_INVALID_ARGUMENT;

	if (g_sigGlobal.stunState == NP_SIG_STUN_FAILED ||
	    g_sigGlobal.stunState == NP_SIG_STUN_NAT_CHECKING) {
		info->mapped_addr.s_addr = 0;
		info->nat_status = SCE_NP_SIGNALING_NETINFO_NAT_STATUS_UNKNOWN;
	} else {
		info->mapped_addr = g_sigGlobal.natMappedAddr;
		info->nat_status = g_sigGlobal.natStatus;
	}
	return ret;
}

int sigCoreGetLocalNetInfo(SceUInt32 ctxId, SceNpSignalingNetInfo *info)
{
	NpSigCtx *ctx = NULL;
	SceUInt32 sdkVer = SceLibKernel_9F793F84();
	int ret = 0;

	if (sdkVer < NP_SIG_SDK_V200 || (ret = _sce_net_i5_signaling_get_ctx(&g_sigGlobal, ctxId, &ctx)) >= 0)
		ret = sigCoreGetLocalNetInfoInternal(info);

	if (sdkVer >= NP_SIG_SDK_V200 && ctx != NULL)
		_sce_net_i5_signaling_release_ctx(&g_sigGlobal, ctx);
	return ret;
}

int sigCoreCancelPeerNetInfo(SceUInt32 ctxId, SceUInt32 reqId)
{
	NpSigCtx *ctx = NULL;
	int ret = _sce_net_i5_signaling_get_ctx(&g_sigGlobal, ctxId, &ctx);

	if (ret >= 0) {
		NpSigReq *req = NULL;
		if (_sce_net_i5_signaling_get_req(&g_sigGlobal, reqId, &req) >= 0 && req != NULL) {
			_sce_net_i5_signaling_release_req(&g_sigGlobal, req);
			sigReqRemoveById(&g_sigGlobal, reqId);
			ret = 0;
		} else {
			NpSigNetInfoResult *res = NULL;
			ret = _sce_net_i5_signaling_get_netinfo_result(&g_sigGlobal, ctx->ctxId, reqId, &res);
			if (ret >= 0)
				sigMemFree(res);
			else
				ret = SCE_NP_SIGNALING_ERROR_REQ_NOT_FOUND;
		}
	}

	if (ctx != NULL)
		_sce_net_i5_signaling_release_ctx(&g_sigGlobal, ctx);
	return ret;
}

int sigCoreGetPeerNetInfoResult(SceUInt32 ctxId, SceUInt32 reqId, SceNpSignalingNetInfo *info)
{
	NpSigCtx *ctx = NULL;
	int ret = _sce_net_i5_signaling_get_ctx(&g_sigGlobal, ctxId, &ctx);

	if (ret >= 0) {
		if (info->size == sizeof(SceNpSignalingNetInfo)) {
			NpSigNetInfoResult *res = NULL;
			ret = _sce_net_i5_signaling_get_netinfo_result(&g_sigGlobal, ctx->ctxId, reqId, &res);
			if (ret >= 0) {
				if (info->size == sizeof(SceNpSignalingNetInfo)) {
					info->local_addr = res->localAddr;
					info->mapped_addr = res->mappedAddr;
					info->nat_status = res->natStatus;
				}
				sigMemFree(res);
			}
		} else {
			ret = SCE_NP_SIGNALING_ERROR_INVALID_ARGUMENT;
		}
	}

	if (ctx != NULL)
		_sce_net_i5_signaling_release_ctx(&g_sigGlobal, ctx);
	return ret;
}

int sigCoreActivateConnection(SceUInt32 ctxId, const SceNpId *npId, SceUInt32 *connIdOut)
{
	NpSigCtx *ctx = NULL;
	NpSigConn *conn = NULL;
	int ret;

	ret = _sce_net_i5_signaling_get_ctx(&g_sigGlobal, ctxId, &ctx);
	if (ret >= 0) {
		if (sceNpCmpNpId(&ctx->npId, npId) != 0) {
			ret = _sce_net_i5_signaling_create_conn(&g_sigGlobal, &ctx->npId, npId, &conn);
			if (ret >= 0) {
				ret = _sce_net_i5_signaling_add_ctx_entry(&g_sigGlobal, conn, ctxId);
				if (ret >= 0) {
					SceUInt32 oldVal = *connIdOut;
					*connIdOut = conn->connId;
					NpSigPipeMsg msg;
					SceSize sent;
					msg.type = NP_SIG_MSG_ACTIVATE;
					msg.id = conn->connId;
					msg.extra = ctx->ctxId;
					ret = sceKernelSendMsgPipe(g_sigGlobal.eventPipeId, &msg,
								   sizeof(msg), 1, &sent, NULL);
					if (ret < 0) {
						_sce_net_i5_signaling_del_ctx_entry(&g_sigGlobal, conn, ctxId);
						*connIdOut = oldVal;
					}
				}
			}
		} else {
			ret = SCE_NP_SIGNALING_ERROR_OWN_NP_ID;
		}
	}

	if (conn != NULL)
		_sce_net_i5_signaling_release_conn(&g_sigGlobal, conn);
	if (ctx != NULL)
		_sce_net_i5_signaling_release_ctx(&g_sigGlobal, ctx);
	return ret;
}

int sigCoreDeactivateConnection(SceUInt32 ctxId, SceUInt32 connId)
{
	NpSigCtx *ctx = NULL;
	NpSigConn *conn = NULL;
	int ret;

	ret = _sce_net_i5_signaling_get_ctx(&g_sigGlobal, ctxId, &ctx);
	if (ret >= 0) {
		ret = _sce_net_i5_signaling_get_conn(&g_sigGlobal, connId, &conn);
		if (ret >= 0 && _sce_net_i5_signaling_del_ctx_entry(&g_sigGlobal, conn, ctxId) >= 0) {
			NpSigPipeMsg msg;
			SceSize sent;
			msg.type = NP_SIG_MSG_DEACTIVATE;
			msg.id = conn->connId;
			ret = sceKernelSendMsgPipe(g_sigGlobal.eventPipeId, &msg, sizeof(msg), 1,
						   &sent, NULL);
		}
	}

	if (conn != NULL)
		_sce_net_i5_signaling_release_conn(&g_sigGlobal, conn);
	if (ctx != NULL)
		_sce_net_i5_signaling_release_ctx(&g_sigGlobal, ctx);
	return ret;
}

int sigCoreGetConnectionStatus(SceUInt32 ctxId, SceUInt32 connId, int *statusOut,
			       SceNetInAddr *addrOut, SceNetInPort_t *portOut)
{
	NpSigCtx *ctx = NULL;
	int ret = 0;
	SceUInt32 sdkVer = SceLibKernel_9F793F84();
	int locked = sceKernelLockLwMutex(&g_sigGlobal.lock, 1, NULL);

	if (sdkVer < NP_SIG_SDK_V200 || (ret = _sce_net_i5_signaling_get_ctx(&g_sigGlobal, ctxId, &ctx)) >= 0) {
		NpSigConn *conn = g_sigGlobal.connList;
		while (conn != NULL) {
			if (conn->connId == connId)
				break;
			conn = conn->next;
		}
		if (conn == NULL) {
			*statusOut = SCE_NP_SIGNALING_CONN_STATUS_INACTIVE;
		} else {
			NpSigCtxRef *ref = conn->ctxRefs;
			while (ref != NULL) {
				if (ref->ctxId == ctxId)
					break;
				ref = ref->next;
			}
			if (ref == NULL) {
				*statusOut = SCE_NP_SIGNALING_CONN_STATUS_INACTIVE;
			} else if (conn->state == NP_SIG_STATE_DEAD) {
				*statusOut = SCE_NP_SIGNALING_CONN_STATUS_INACTIVE;
			} else if (conn->state == NP_SIG_STATE_ESTABLISHED) {
				*statusOut = SCE_NP_SIGNALING_CONN_STATUS_ACTIVE;
				if (addrOut != NULL)
					sceClibMemcpy_safe(addrOut, &conn->peerAddr,
							   sizeof(SceNetInAddr));
				if (portOut != NULL)
					*portOut = conn->peerPort;
			} else {
				*statusOut = SCE_NP_SIGNALING_CONN_STATUS_PENDING;
			}
		}
	}

	if (sdkVer >= NP_SIG_SDK_V200 && ctx != NULL)
		_sce_net_i5_signaling_release_ctx(&g_sigGlobal, ctx);
	if (locked == 0)
		sceKernelUnlockLwMutex(&g_sigGlobal.lock, 1);
	return ret;
}

int sigCoreGetConnectionInfo(SceUInt32 ctxId, SceUInt32 connId, int code,
			     SceNpSignalingConnectionInfo *info)
{
	NpSigCtx *ctx = NULL;
	int ret = 0;
	SceUInt32 sdkVer = SceLibKernel_9F793F84();
	int locked = sceKernelLockLwMutex(&g_sigGlobal.lock, 1, NULL);

	if (sdkVer < NP_SIG_SDK_V200 || (ret = _sce_net_i5_signaling_get_ctx(&g_sigGlobal, ctxId, &ctx)) >= 0) {
		NpSigConn *conn = g_sigGlobal.connList;
		while (conn != NULL) {
			if (conn->connId == connId)
				break;
			conn = conn->next;
		}
		if (conn != NULL) {
			switch (code) {
			case SCE_NP_SIGNALING_CONN_INFO_RTT:
				if (conn->state == NP_SIG_STATE_ESTABLISHED) {
					SceUInt32 sum = 0;
					SceUInt32 count = 0;
					SceUInt32 avg = 0;
					for (int i = 0; i < 6; ++i) {
						SceInt32 val = conn->rttHistory[i];
						if (val != 0 && val != -1) {
							sum += (SceUInt32)val;
							++count;
						}
					}
					if (count != 0)
						avg = sum / count;
					info->rtt = avg;
				} else {
					ret = SCE_NP_SIGNALING_ERROR_CONN_IN_PROGRESS;
				}
				break;
			case SCE_NP_SIGNALING_CONN_INFO_BANDWIDTH:
				if (conn->state == NP_SIG_STATE_ESTABLISHED)
					info->bandwidth = conn->bandwidth;
				else
					ret = SCE_NP_SIGNALING_ERROR_CONN_IN_PROGRESS;
				break;
			case SCE_NP_SIGNALING_CONN_INFO_PEER_NPID:
				sceClibMemcpy_safe(&info->npId, &conn->peerNpId, sizeof(SceNpId));
				break;
			case SCE_NP_SIGNALING_CONN_INFO_PEER_ADDRESS:
				if (conn->state == NP_SIG_STATE_ESTABLISHED) {
					info->address.addr = conn->peerAddr;
					info->address.port = conn->peerPort;
				} else {
					ret = SCE_NP_SIGNALING_ERROR_CONN_IN_PROGRESS;
				}
				break;
			case SCE_NP_SIGNALING_CONN_INFO_MAPPED_ADDRESS:
				if (conn->state == NP_SIG_STATE_ESTABLISHED) {
					info->address.addr = conn->mappedAddr;
					info->address.port = conn->mappedPort;
				} else {
					ret = SCE_NP_SIGNALING_ERROR_CONN_IN_PROGRESS;
				}
				break;
			case SCE_NP_SIGNALING_CONN_INFO_PACKET_LOSS:
				if (conn->state == NP_SIG_STATE_ESTABLISHED) {
					int total = 0;
					int lost = 0;
					for (int i = 0; i < 6; ++i) {
						SceInt32 val = conn->rttHistory[i];
						if (val != -1) {
							++total;
							if (val == 0)
								++lost;
						}
					}
					info->packet_loss = (SceUInt32)((100 * lost) / total);
				} else {
					ret = SCE_NP_SIGNALING_ERROR_CONN_IN_PROGRESS;
				}
				break;
			default:
				ret = SCE_NP_SIGNALING_ERROR_INVALID_ARGUMENT;
				break;
			}
		} else {
			ret = SCE_NP_SIGNALING_ERROR_CONN_NOT_FOUND;
		}
	}

	if (sdkVer >= NP_SIG_SDK_V200 && ctx != NULL)
		_sce_net_i5_signaling_release_ctx(&g_sigGlobal, ctx);
	if (locked == 0)
		sceKernelUnlockLwMutex(&g_sigGlobal.lock, 1);
	return ret;
}

int _sce_net_i5_signaling_terminate_connection(SceUInt32 ctxId, SceUInt32 connId)
{
	NpSigCtx *ctx = NULL;
	NpSigConn *conn = NULL;
	int ret;

	ret = _sce_net_i5_signaling_get_ctx(&g_sigGlobal, ctxId, &ctx);
	if (ret >= 0) {
		ret = _sce_net_i5_signaling_get_conn(&g_sigGlobal, connId, &conn);
		if (ret >= 0) {
			_sce_net_i5_signaling_del_ctx_entry(&g_sigGlobal, conn, ctxId);
			NpSigPipeMsg msg;
			SceSize sent;
			msg.type = NP_SIG_MSG_TERMINATE;
			msg.id = conn->connId;
			ret = sceKernelSendMsgPipe(g_sigGlobal.eventPipeId, &msg, sizeof(msg), 1,
						   &sent, NULL);
		}
	}

	if (conn != NULL)
		_sce_net_i5_signaling_release_conn(&g_sigGlobal, conn);
	if (ctx != NULL)
		_sce_net_i5_signaling_release_ctx(&g_sigGlobal, ctx);
	return ret;
}

int sigCoreGetConnectionFromNpId(SceUInt32 ctxId, const SceNpId *npId, SceUInt32 *connIdOut)
{
	NpSigCtx *ctx = NULL;
	NpSigConn *conn = NULL;
	int ret;

	ret = _sce_net_i5_signaling_get_ctx(&g_sigGlobal, ctxId, &ctx);
	if (ret >= 0) {
		ret = _sce_net_i5_signaling_get_conn_by_npid(&g_sigGlobal, &ctx->npId, npId, &conn);
		if (ret >= 0)
			*connIdOut = conn->connId;
	}

	if (conn != NULL)
		_sce_net_i5_signaling_release_conn(&g_sigGlobal, conn);
	if (ctx != NULL)
		_sce_net_i5_signaling_release_ctx(&g_sigGlobal, ctx);
	return ret;
}

int sigCoreGetConnectionFromPeerAddr(SceUInt32 ctxId, SceNetInAddr addr, SceNetInPort_t port,
				     SceUInt32 *connIdOut)
{
	NpSigCtx *ctx = NULL;
	NpSigConn *conn = NULL;
	int ret;

	ret = _sce_net_i5_signaling_get_ctx(&g_sigGlobal, ctxId, &ctx);
	if (ret >= 0) {
		ret = sigConnLookupByPeerAddr(&g_sigGlobal, addr, port, &conn);
		if (ret >= 0)
			*connIdOut = conn->connId;
	}

	if (conn != NULL)
		_sce_net_i5_signaling_release_conn(&g_sigGlobal, conn);
	if (ctx != NULL)
		_sce_net_i5_signaling_release_ctx(&g_sigGlobal, ctx);
	return ret;
}

int sigCoreSetCtxOpt(SceUInt32 ctxId, int optname, int optval)
{
	int ret = 0;
	int locked = sceKernelLockLwMutex(&g_sigGlobal.lock, 1, NULL);
	NpSigCtx *ctx = g_sigGlobal.ctxList;

	while (ctx != NULL) {
		if (ctx->ctxId == ctxId)
			break;
		ctx = ctx->next;
	}
	if (ctx != NULL) {
		if (optname == SCE_NP_SIGNALING_CTX_OPT_BANDWIDTH_PROBE) {
			if (optval == SCE_NP_SIGNALING_CTX_OPT_BANDWIDTH_PROBE_ENABLE)
				ctx->flags |= 2u;
			else if (optval == SCE_NP_SIGNALING_CTX_OPT_BANDWIDTH_PROBE_DISABLE)
				ctx->flags &= ~2u;
			else
				ret = SCE_NP_SIGNALING_ERROR_INVALID_ARGUMENT;
		} else {
			ret = SCE_NP_SIGNALING_ERROR_INVALID_ARGUMENT;
		}
	} else {
		ret = SCE_NP_SIGNALING_ERROR_CTX_NOT_FOUND;
	}

	if (locked == 0)
		sceKernelUnlockLwMutex(&g_sigGlobal.lock, 1);
	return ret;
}

int sigCoreGetCtxOpt(SceUInt32 ctxId, int optname, int *optval)
{
	int ret = 0;
	int locked = sceKernelLockLwMutex(&g_sigGlobal.lock, 1, NULL);
	NpSigCtx *ctx = g_sigGlobal.ctxList;

	while (ctx != NULL) {
		if (ctx->ctxId == ctxId)
			break;
		ctx = ctx->next;
	}
	if (ctx != NULL) {
		if (optname == SCE_NP_SIGNALING_CTX_OPT_BANDWIDTH_PROBE)
			*optval = ((ctx->flags & 2u) != 0) ? 1 : 0;
		else
			ret = SCE_NP_SIGNALING_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SCE_NP_SIGNALING_ERROR_CTX_NOT_FOUND;
	}

	if (locked == 0)
		sceKernelUnlockLwMutex(&g_sigGlobal.lock, 1);
	return ret;
}

void _sce_net_i5_signaling_timeout_handler(void *arg)
{
	NpSigPipeMsg msg;
	SceSize sent;
	msg.type = NP_SIG_MSG_CONN_TIMEOUT;
	msg.id = (SceUInt32)(SceUIntPtr)arg;
	sceKernelSendMsgPipe(g_sigGlobal.eventPipeId, &msg, sizeof(msg), 1, &sent, NULL);
}

void _sce_net_i5_signaling_short_timer_handler(void *arg)
{
	NpSigPipeMsg msg;
	SceSize sent;
	msg.type = NP_SIG_MSG_RETRY_HANDSHAKE;
	msg.id = (SceUInt32)(SceUIntPtr)arg;
	sceKernelSendMsgPipe(g_sigGlobal.eventPipeId, &msg, sizeof(msg), 1, &sent, NULL);
}

void sigCalloutPollImps(void *arg)
{
	(void)arg;
	NpSigPipeMsg msg;
	SceSize sent;
	msg.type = NP_SIG_MSG_POLL_IMPS;
	sceKernelSendMsgPipe(g_sigGlobal.eventPipeId, &msg, sizeof(msg), 1, &sent, NULL);
}

void _sce_net_i5_signaling_echo_request_timer(void *arg)
{
	NpSigPipeMsg msg;
	SceSize sent;
	msg.type = NP_SIG_MSG_ECHO_TIMER;
	msg.id = (SceUInt32)(SceUIntPtr)arg;
	sceKernelSendMsgPipe(g_sigGlobal.eventPipeId, &msg, sizeof(msg), 1, &sent, NULL);
}

void _sce_net_i5_signaling_pp_probe_timer(void *arg)
{
	NpSigPipeMsg msg;
	SceSize sent;
	msg.type = NP_SIG_MSG_BW_PROBE;
	msg.id = (SceUInt32)(SceUIntPtr)arg;
	sceKernelSendMsgPipe(g_sigGlobal.eventPipeId, &msg, sizeof(msg), 1, &sent, NULL);
}

void _sce_net_i5_signaling_call_handler(NpSigCtx *ctx, SceUInt32 subjectId, SceUInt16 event, int errorCode)
{
	int locked = sceKernelLockLwMutex(&g_sigGlobal.lock, 1, NULL);
	if (ctx->handler != NULL)
		ctx->handler(ctx->ctxId, subjectId, (int)event, errorCode, ctx->arg);
	if (locked == 0)
		sceKernelUnlockLwMutex(&g_sigGlobal.lock, 1);
}

void _sce_net_i5_signaling_call_handler_all(NpSigConn *conn, SceUInt16 event, int errorCode)
{
	int locked = sceKernelLockLwMutex(&g_sigGlobal.lock, 1, NULL);

	if (event == SCE_NP_SIGNALING_EVENT_PEER_ACTIVATED) {
		for (NpSigCtx *ctx = g_sigGlobal.ctxList; ctx != NULL; ctx = ctx->next) {
			if (ctx->handler != NULL &&
			    sceNpCmpNpId(&ctx->npId, &conn->localNpId) == 0 &&
			    _sce_net_i5_signaling_get_ctx_entry(conn, ctx->ctxId) == NULL) {
				ctx->handler(ctx->ctxId, conn->connId,
					     SCE_NP_SIGNALING_EVENT_PEER_ACTIVATED, 0, ctx->arg);
			}
		}
	} else {
		SceUInt32 ctxIds[SCE_NP_SIGNALING_CTX_MAX];
		sceClibMemset(ctxIds, 0, sizeof(ctxIds));
		NpSigCtxRef *ref = conn->ctxRefs;
		int count = 0;
		while (ref != NULL && count < SCE_NP_SIGNALING_CTX_MAX) {
			ctxIds[count++] = ref->ctxId;
			ref = ref->next;
		}
		for (int i = 0; ctxIds[i] != 0; ++i) {
			NpSigCtx *ctx = NULL;
			if (_sce_net_i5_signaling_get_ctx(&g_sigGlobal, ctxIds[i], &ctx) >= 0) {
				if (ctx->handler != NULL)
					ctx->handler(ctx->ctxId, conn->connId, (int)event,
						     errorCode, ctx->arg);
				_sce_net_i5_signaling_release_ctx(&g_sigGlobal, ctx);
			}
		}
	}

	if (locked == 0)
		sceKernelUnlockLwMutex(&g_sigGlobal.lock, 1);
}

int sigSendPipeMsg(SceUInt32 type, SceUInt32 id, SceUInt32 value, SceUInt32 extra)
{
	NpSigPipeMsg msg;
	SceSize sent;
	msg.type = type;
	msg.id = id;
	msg.value = value;
	msg.extra = extra;
	return sceKernelSendMsgPipe(g_sigGlobal.eventPipeId, &msg, sizeof(msg), 1, &sent, NULL);
}

void _sce_net_i5_signaling_stun_handler(SceUInt32 stunCtxId, SceUInt32 reqArg, int event, void *data)
{
	NpSigPipeMsg msg;
	SceSize sent;

	if (stunCtxId != g_sigGlobal.stunMappedCtxId && stunCtxId != g_sigGlobal.stunNatCtxId)
		return;

	if (event == 5)
		return;

	if (event == 1) {
		const NetStunNatResult *nat = (const NetStunNatResult *)data;
		int upnpFlags = nat->upnpFlags;
		SceUInt32 packed = (((SceUInt8)nat->mappingType) << 24) |
				   (((SceUInt8)nat->portPreserve) << 16) |
				   (((SceUInt8)nat->portDelta) << 8) |
				   ((upnpFlags & 2) != 0 ? 1u : 0u) |
				   ((upnpFlags & 4) != 0 ? 2u : 0u);
		msg.type = NP_SIG_MSG_NAT_INFO_OK;
		msg.id = packed;
		msg.value = nat->mappedAddr.s_addr;
		msg.extra = nat->upnpExtAddr.s_addr;
		sceKernelSendMsgPipe(g_sigGlobal.eventPipeId, &msg, sizeof(msg), 1, &sent, NULL);
		return;
	}

	if (event == 2) {
		const NetStunMappedResult *mapped = (const NetStunMappedResult *)data;
		SceUInt16 hostPort = mapped->mappedPort;
		if (reqArg != 0) {
			msg.type = NP_SIG_MSG_CONN_STUN_OK;
			msg.id = reqArg;
		} else {
			msg.type = NP_SIG_MSG_STUN_MAPPED_OK;
		}
		msg.value = mapped->mappedAddr.s_addr;
		msg.extra = sceNetHtons(hostPort);
		sceKernelSendMsgPipe(g_sigGlobal.eventPipeId, &msg, sizeof(msg), 1, &sent, NULL);
		return;
	}

	if (reqArg != 0) {
		msg.type = NP_SIG_MSG_CONN_STUN_ERR;
		msg.id = reqArg;
	} else if (stunCtxId == g_sigGlobal.stunNatCtxId) {
		msg.type = NP_SIG_MSG_NAT_INFO_ERR;
	} else {
		msg.type = NP_SIG_MSG_STUN_MAPPED_ERR;
	}
	msg.value = (SceUInt32)event;
	sceKernelSendMsgPipe(g_sigGlobal.eventPipeId, &msg, sizeof(msg), 1, &sent, NULL);
}

int sigCoreStartEchoThread(void)
{
	NpSigGlobal *argp = &g_sigGlobal;
	NpSigKeyIoctlArg keyArg;
	int sock = sceNetSocket("SceNpSignalingIoctl", SCE_NET_AF_INET, 6, 0);
	if (sock < 0)
		return sock;

	sceClibMemset(&keyArg, 0, sizeof(keyArg));
	int ret = SceNetInternal_333F9CB3(sock, NP_SIG_IOCTL_GET_LOCAL_KEY, &keyArg);
	sceNetSocketClose(sock);
	if (ret >= 0)
		sceClibMemcpy_safe(argp->localKey, keyArg.key, sizeof(argp->localKey));

	argp->stunSock = -1;
	argp->echoSock = -1;
	argp->echoNpportSock = -1;
	argp->echoStopFlag = 0;
	argp->echoRestartFlag = 0;
	return sceKernelStartThread(argp->echoThreadId, sizeof(argp), &argp);
}

static int _sce_net_i5_signaling_event_main(SceSize args, void *argp)
{
	(void)args;
	NpSigGlobal *g = *(NpSigGlobal **)argp;
	NpSigPipeMsg msg;
	SceSize recvd;

	while (sceKernelReceiveMsgPipe(g->eventPipeId, &msg, sizeof(msg), 1, &recvd, NULL) >= 0 &&
	       msg.type != NP_SIG_MSG_EXIT) {
		sigHandleCoreMsg(g, msg);
		_sce_net_i5_signaling_event_conn(g, msg);
		sigHandleEchoMsg(g, msg);
	}
	return 0;
}

int _sce_net_i5_signaling_get_ctx(NpSigGlobal *g, SceUInt32 ctxId, NpSigCtx **ctxOut)
{
	int ret = 0;
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	NpSigCtx *ctx = g->ctxList;

	while (ctx != NULL) {
		if (ctx->ctxId == ctxId)
			break;
		ctx = ctx->next;
	}
	if (ctx != NULL) {
		if (ctxOut != NULL) {
			*ctxOut = ctx;
			++ctx->refCount;
		}
	} else {
		ret = SCE_NP_SIGNALING_ERROR_CTX_NOT_FOUND;
	}

	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
	return ret;
}

void _sce_net_i5_signaling_release_ctx(NpSigGlobal *g, NpSigCtx *ctx)
{
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	SceInt32 prev = ctx->refCount;
	ctx->refCount = prev - 1;
	if (prev == 1 && (ctx->flags & 1u) != 0)
		sigMemFree(ctx);
	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
}

static int _sce_net_i5_signaling_add_new_ctx(NpSigGlobal *g, NpSigCtx *ctx, SceUInt32 *ctxIdOut)
{
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	SceUInt32 id = (s_lastCtxId != SCE_NP_SIGNALING_CTX_MAX) ? (s_lastCtxId + 1u) : 1u;
	int ret;

	while (id != s_lastCtxId) {
		NpSigCtx *p = g->ctxList;
		while (p != NULL) {
			if (p->ctxId == id)
				break;
			p = p->next;
		}
		if (p == NULL)
			break;
		id = (id != SCE_NP_SIGNALING_CTX_MAX) ? (id + 1u) : 1u;
	}

	if (id == s_lastCtxId) {
		ret = SCE_NP_SIGNALING_ERROR_CTXID_NOT_AVAILABLE;
	} else {
		ctx->ctxId = id;
		*ctxIdOut = id;
		ctx->next = g->ctxList;
		g->ctxList = ctx;
		s_lastCtxId = id;
		ret = 0;
	}

	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
	return ret;
}

static void _sce_net_i5_signaling_destroy_ctx_internal(NpSigGlobal *g, SceUInt32 ctxId)
{
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	NpSigPipeMsg msg;
	SceSize sent;

	msg.type = NP_SIG_MSG_CTX_DESTROYED;
	msg.extra = ctxId;
	sceKernelSendMsgPipe(g->eventPipeId, &msg, sizeof(msg), 1, &sent, NULL);

	NpSigCtx *cur = g->ctxList;
	NpSigCtx *prev = NULL;
	while (cur != NULL) {
		if (cur->ctxId == ctxId) {
			if (prev != NULL)
				prev->next = cur->next;
			else
				g->ctxList = cur->next;
			cur->next = NULL;
			cur->flags |= 1u;
			cur->handler = NULL;
			cur->arg = NULL;
			if (cur->refCount == 0)
				sigMemFree(cur);
			break;
		}
		prev = cur;
		cur = cur->next;
	}

	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
}

static int sigReqLookupInternal(NpSigGlobal *g, SceUInt32 key, NpSigReq **reqOut, int mode)
{
	int ret = 0;
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	NpSigReq *cur = g->reqList;

	while (cur != NULL) {
		if (mode == 0) {
			if (cur->reqId == key)
				break;
		} else if (mode == 1) {
			if ((SceUInt32)cur->impsSeqId == key)
				break;
		} else if (mode == 3) {
			if (cur->extraKey == key)
				break;
		} else {
			ret = SCE_NP_SIGNALING_ERROR_REQ_NOT_FOUND;
			goto unlock;
		}
		cur = cur->next;
	}

	if (cur != NULL) {
		if (reqOut != NULL) {
			*reqOut = cur;
			++cur->refCount;
		}
	} else {
		ret = SCE_NP_SIGNALING_ERROR_REQ_NOT_FOUND;
	}

unlock:
	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
	return ret;
}

int _sce_net_i5_signaling_get_req(NpSigGlobal *g, SceUInt32 reqId, NpSigReq **reqOut)
{
	return sigReqLookupInternal(g, reqId, reqOut, 0);
}

int sigReqLookupBySeq(NpSigGlobal *g, SceInt32 seqId, NpSigReq **reqOut)
{
	return sigReqLookupInternal(g, (SceUInt32)seqId, reqOut, 1);
}

void _sce_net_i5_signaling_release_req(NpSigGlobal *g, NpSigReq *req)
{
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	SceInt32 prev = req->refCount;
	req->refCount = prev - 1;
	if (prev == 1 && (req->flags & 1u) != 0)
		sigMemFree(req);
	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
}

int _sce_net_i5_signaling_add_new_req(NpSigGlobal *g, NpSigReq *req, SceUInt32 prefix, SceUInt32 *reqIdOut)
{
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	SceUInt32 id = (s_lastReqId != 0xFFFFu) ? (s_lastReqId + 1u) : 1u;
	int ret;

	while (id != s_lastReqId) {
		NpSigReq *p = g->reqList;
		while (p != NULL) {
			if ((p->reqId & 0xFFFFu) == id)
				break;
			p = p->next;
		}
		if (p == NULL)
			break;
		id = (id != 0xFFFFu) ? (id + 1u) : 1u;
	}

	if (id == s_lastReqId) {
		ret = SCE_NP_SIGNALING_ERROR_REQID_NOT_AVAILABLE;
	} else {
		req->reqId = prefix | id;
		*reqIdOut = prefix | id;
		req->next = g->reqList;
		g->reqList = req;
		s_lastReqId = id;
		ret = 0;
	}

	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
	return ret;
}

static void _sce_net_i5_signaling_delete_req_internal(NpSigGlobal *g, SceUInt32 key, int mode)
{
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	NpSigReq *cur = g->reqList;
	NpSigReq *prev = NULL;

	if (cur == NULL)
		return;

	while (cur != NULL) {
		if (mode == 0) {
			if (cur->reqId == key)
				break;
		} else if (mode == 1) {
			if ((SceUInt32)cur->impsSeqId == key)
				break;
		} else if (mode == 3) {
			if (cur->extraKey == key)
				goto unlock;
		} else {
			goto unlock;
		}
		prev = cur;
		cur = cur->next;
	}

	if (cur == NULL)
		return;

	if (prev != NULL)
		prev->next = cur->next;
	else
		g->reqList = cur->next;
	cur->next = NULL;

	cur->flags |= 1u;
	if (cur->refCount == 0)
		sigMemFree(cur);

unlock:
	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
}

void sigReqRemoveById(NpSigGlobal *g, SceUInt32 reqId)
{
	_sce_net_i5_signaling_delete_req_internal(g, reqId, 0);
}

static int sigConnLookupInternal(NpSigGlobal *g, SceUInt32 key, NpSigConn **connOut, int mode,
				 int includeStale)
{
	NpSigConn *cur = g->connList;

	while (cur != NULL) {
		if (includeStale != 0 || (cur->flags & NP_SIG_CONN_FLAG_STALE) == 0) {
			if (mode == 2) {
				if (cur->connId == key)
					break;
			} else if (mode == 0) {
				if ((SceUInt32)cur->impsSeqId == key)
					break;
			} else {
				return SCE_NP_SIGNALING_ERROR_CONN_NOT_FOUND;
			}
		}
		cur = cur->next;
	}

	if (cur == NULL)
		return SCE_NP_SIGNALING_ERROR_CONN_NOT_FOUND;

	if (connOut != NULL) {
		*connOut = cur;
		++cur->refCount;
	}
	return 0;
}

int _sce_net_i5_signaling_get_conn(NpSigGlobal *g, SceUInt32 connId, NpSigConn **connOut)
{
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	int ret = sigConnLookupInternal(g, connId, connOut, 2, 0);
	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
	return ret;
}

int sigConnLookupByIdAny(NpSigGlobal *g, SceUInt32 connId, NpSigConn **connOut)
{
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	int ret = sigConnLookupInternal(g, connId, connOut, 2, 1);
	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
	return ret;
}

int sigConnLookupBySeq(NpSigGlobal *g, SceInt32 seqId, NpSigConn **connOut)
{
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	int ret = sigConnLookupInternal(g, (SceUInt32)seqId, connOut, 0, 0);
	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
	return ret;
}

int _sce_net_i5_signaling_get_conn_by_npid(NpSigGlobal *g, const SceNpId *localId, const SceNpId *peerId,
			NpSigConn **connOut)
{
	int ret = 0;
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	NpSigConn *cur = g->connList;

	while (cur != NULL) {
		if ((cur->flags & NP_SIG_CONN_FLAG_STALE) == 0 &&
		    sceNpCmpNpId(localId, &cur->localNpId) == 0 &&
		    sceNpCmpNpId(peerId, &cur->peerNpId) == 0)
			break;
		cur = cur->next;
	}

	if (cur != NULL) {
		if (connOut != NULL) {
			*connOut = cur;
			++cur->refCount;
		}
	} else {
		ret = SCE_NP_SIGNALING_ERROR_CONN_NOT_FOUND;
	}

	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
	return ret;
}

int sigConnLookupByPeerAddr(NpSigGlobal *g, SceNetInAddr addr, SceNetInPort_t port,
			    NpSigConn **connOut)
{
	int ret = 0;
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	NpSigConn *cur = g->connList;

	while (cur != NULL) {
		if ((cur->flags & NP_SIG_CONN_FLAG_STALE) == 0 &&
		    cur->state == NP_SIG_STATE_ESTABLISHED &&
		    cur->peerAddr.s_addr == addr.s_addr &&
		    cur->peerPort == port)
			break;
		cur = cur->next;
	}

	if (cur != NULL) {
		if (connOut != NULL) {
			*connOut = cur;
			++cur->refCount;
		}
	} else {
		ret = SCE_NP_SIGNALING_ERROR_CONN_NOT_FOUND;
	}

	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
	return ret;
}

void sigConnSetState(NpSigConn *conn, SceInt32 state)
{
	conn->state = state;
}

SceUInt32 _sce_net_i5_signaling_random(void)
{
	unsigned int val = 0;
	SceNetInternal_689B9D7D(&val);
	return val;
}

int _sce_net_i5_signaling_create_conn(NpSigGlobal *g, const SceNpId *localId, const SceNpId *peerId,
			NpSigConn **connOut)
{
	int ret = 0;
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);

	if (s_lastConnId == 0) {
		unsigned int rnd = 0;
		SceNetInternal_689B9D7D(&rnd);
		s_lastConnId = rnd / 0x8001u;
	}

	if (_sce_net_i5_signaling_get_conn_by_npid(g, localId, peerId, connOut) < 0) {
		SceUInt32 id = (s_lastConnId != 0xFFFFu) ? (s_lastConnId + 1u) : 1u;
		while (id != s_lastConnId) {
			if (sigConnLookupInternal(g, id, NULL, 2, 0) < 0)
				break;
			id = (id != 0xFFFFu) ? (id + 1u) : 1u;
		}

		if (id == s_lastConnId) {
			ret = SCE_NP_SIGNALING_ERROR_CONNID_NOT_AVAILABLE;
		} else {
			if (g->connCount >= NP_SIG_CONN_MAX)
				ret = SCE_NP_SIGNALING_ERROR_TOO_MANY_CONN;
			NpSigConn *conn = (NpSigConn *)sigMemAlloc(sizeof(NpSigConn));
			if (conn != NULL) {
				sceClibMemset(conn, 0, sizeof(*conn));
				conn->state = NP_SIG_STATE_INIT;
				conn->connId = id;
				sceClibMemcpy_safe(&conn->localNpId, localId, sizeof(SceNpId));
				sceClibMemcpy_safe(&conn->peerNpId, peerId, sizeof(SceNpId));
				conn->dummySock = -1;
				conn->echoSock = -1;
				conn->activeEchoSock = -1;
				conn->next = g->connList;
				g->connList = conn;
				*connOut = conn;
				++conn->refCount;
				s_lastConnId = id;
				++g->connCount;
			} else {
				ret = SCE_NP_SIGNALING_ERROR_OUT_OF_MEMORY;
			}
		}
	}

	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
	return ret;
}

void _sce_net_i5_signaling_free_ctx_entry(NpSigCtxRef *head)
{
	while (head != NULL) {
		NpSigCtxRef *next = head->next;
		sigMemFree(head);
		head = next;
	}
}

void _sce_net_i5_signaling_free_clist(NpSigCandidate *head)
{
	while (head != NULL) {
		NpSigCandidate *next = head->next;
		sigMemFree(head);
		head = next;
	}
}

void _sce_net_i5_signaling_release_conn(NpSigGlobal *g, NpSigConn *conn)
{
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);

	if (conn->state == NP_SIG_STATE_DEAD) {
		NpSigConn *cur = g->connList;
		NpSigConn *prev = NULL;
		while (cur != NULL) {
			if (cur == conn) {
				if (prev != NULL)
					prev->next = cur->next;
				else
					g->connList = cur->next;
				cur->next = NULL;
				break;
			}
			prev = cur;
			cur = cur->next;
		}
		conn->flags |= NP_SIG_CONN_FLAG_REMOVED;
	}

	--conn->refCount;
	if (conn->refCount == 0 && (conn->flags & NP_SIG_CONN_FLAG_REMOVED) != 0) {
		NpSigCandidate *cand = conn->candidates;
		while (cand != NULL) {
			NpSigCandidate *next = cand->next;
			sigMemFree(cand);
			cand = next;
		}
		NpSigCtxRef *ref = conn->ctxRefs;
		while (ref != NULL) {
			NpSigCtxRef *next = ref->next;
			sigMemFree(ref);
			ref = next;
		}
		sigMemFree(conn);
		--g->connCount;
	}

	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
}

NpSigCandidate *_sce_net_i5_signaling_search_clist(NpSigCandidate *head, SceNetInAddr addr, SceNetInPort_t port)
{
	while (head != NULL) {
		if (head->addr.s_addr == addr.s_addr && (head->port == port || port == 0))
			break;
		head = head->next;
	}
	return head;
}

void _sce_net_i5_signaling_destroy_echo_socket(NpSigGlobal *g, NpSigConn *conn)
{
	int echoSock = -1;
	int dummySock = -1;
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);

	if (conn->echoSock >= 0) {
		NpSigConn *cur = g->echoConnList;
		NpSigConn *prev = NULL;
		while (cur != NULL) {
			if (cur == conn) {
				if (prev != NULL)
					prev->echoNext = cur->echoNext;
				else
					g->echoConnList = cur->echoNext;
				cur->echoNext = NULL;
				break;
			}
			prev = cur;
			cur = cur->echoNext;
		}
		echoSock = conn->echoSock;
		conn->echoSock = -1;
		if (conn->dummySock >= 0) {
			dummySock = conn->dummySock;
			conn->dummySock = -1;
		}
	}

	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);

	if ((echoSock & dummySock) >= 0) {
		if (echoSock >= 0)
			sceNetSocketClose(echoSock);
		if (dummySock >= 0)
			sceNetSocketClose(dummySock);
	}
}

void _sce_net_i5_signaling_conn_terminate_proc(NpSigGlobal *g, NpSigConn *conn, int errorCode, int reason)
{
	(void)reason;
	int removed;
	NpSigPeerPayload payload;
	NpSigKeyIoctlArg keyArg;

	if (conn->state >= NP_SIG_STATE_WAIT_RETRY)
		SceNpCommon_BDCD318E(&g->calloutCtx, &conn->timeoutCallout, &removed);
	if (conn->state >= NP_SIG_STATE_PROBING)
		SceNpCommon_BDCD318E(&g->calloutCtx, &conn->echoCallout, &removed);
	if (conn->state >= NP_SIG_STATE_OFFER_SENT) {
		sceClibMemset(&payload, 0, sizeof(payload));
		payload.sessionId1 = conn->localSessionId;
		payload.sessionId2 = conn->peerSessionId;
		sceClibMemcpy_safe(payload.key, conn->localKey, sizeof(payload.key));
		sigSendPeerMsg(conn, 3, &payload);
	}
	if (conn->state >= NP_SIG_STATE_ESTABLISHED) {
		SceNpCommon_BDCD318E(&g->calloutCtx, &conn->bwCallout, &removed);
		sceClibMemset(&keyArg, 0, sizeof(keyArg));
		keyArg.peer.sin_port = conn->peerPort;
		keyArg.peer.sin_addr = conn->peerAddr;
		sceClibMemcpy_safe(keyArg.key, conn->peerKey, sizeof(conn->peerKey));
		keyArg.keyType = NP_SIG_KEY_TYPE_PEER;
		int s = sceNetSocket("SceNpSignalingIoctl", SCE_NET_AF_INET, 6, 0);
		if (s >= 0) {
			SceNetInternal_333F9CB3(s, NP_SIG_IOCTL_DEL_PEER_KEY, &keyArg);
			sceNetSocketClose(s);
		}
	}

	_sce_net_i5_signaling_destroy_echo_socket(g, conn);
	if ((conn->flags & NP_SIG_CONN_FLAG_OWNS_STUN_LOCK) != 0) {
		g->connStunBusy = 0;
		conn->flags &= ~NP_SIG_CONN_FLAG_OWNS_STUN_LOCK;
	}
	if (conn->state != NP_SIG_STATE_DEAD) {
		conn->state = NP_SIG_STATE_DEAD;
		_sce_net_i5_signaling_call_handler_all(conn, SCE_NP_SIGNALING_EVENT_DEAD, errorCode);
	}
}

NpSigCtxRef *_sce_net_i5_signaling_get_ctx_entry(NpSigConn *conn, SceUInt32 ctxId)
{
	NpSigCtxRef *ref = conn->ctxRefs;
	while (ref != NULL) {
		if (ref->ctxId == ctxId)
			break;
		ref = ref->next;
	}
	return ref;
}

int _sce_net_i5_signaling_add_ctx_entry(NpSigGlobal *g, NpSigConn *conn, SceUInt32 ctxId)
{
	int ret = 0;
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	NpSigCtxRef *ref = conn->ctxRefs;

	while (ref != NULL) {
		if (ref->ctxId == ctxId)
			break;
		ref = ref->next;
	}
	if (ref == NULL) {
		NpSigCtxRef *node = (NpSigCtxRef *)sigMemAlloc(sizeof(NpSigCtxRef));
		if (node != NULL) {
			sceClibMemset(node, 0, sizeof(*node));
			node->ctxId = ctxId;
			node->next = conn->ctxRefs;
			conn->ctxRefs = node;
		} else {
			ret = SCE_NP_SIGNALING_ERROR_OUT_OF_MEMORY;
		}
	}

	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
	return ret;
}

int _sce_net_i5_signaling_del_ctx_entry(NpSigGlobal *g, NpSigConn *conn, SceUInt32 ctxId)
{
	int ret = 0;
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	NpSigCtxRef *cur = conn->ctxRefs;
	NpSigCtxRef *prev = NULL;

	while (cur != NULL) {
		if (cur->ctxId == ctxId) {
			if (prev != NULL)
				prev->next = cur->next;
			else
				conn->ctxRefs = cur->next;
			cur->next = NULL;
			sigMemFree(cur);
			goto unlock;
		}
		prev = cur;
		cur = cur->next;
	}
	ret = NP_SIG_ERR_CTX_REF_NOT_FOUND;

unlock:
	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
	return ret;
}

void _sce_net_i5_signaling_add_netinfo_result(NpSigGlobal *g, NpSigNetInfoResult *res)
{
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	res->next = g->resultList;
	g->resultList = res;
	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
}

int _sce_net_i5_signaling_get_netinfo_result(NpSigGlobal *g, SceUInt32 ctxId, SceUInt32 reqId, NpSigNetInfoResult **resOut)
{
	int ret = 0;
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	NpSigNetInfoResult *cur = g->resultList;
	NpSigNetInfoResult *prev = NULL;

	while (cur != NULL) {
		if (cur->ctxId == ctxId && cur->reqId == reqId) {
			if (prev != NULL)
				prev->next = cur->next;
			else
				g->resultList = cur->next;
			cur->next = NULL;
			*resOut = cur;
			break;
		}
		prev = cur;
		cur = cur->next;
	}

	if (cur == NULL)
		ret = SCE_NP_SIGNALING_ERROR_RESULT_NOT_FOUND;

	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
	return ret;
}

void _sce_net_i5_signaling_clear_netinfo_result(NpSigGlobal *g, SceUInt32 ctxId)
{
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	NpSigNetInfoResult *cur = g->resultList;
	NpSigNetInfoResult *prev = NULL;

	while (cur != NULL) {
		NpSigNetInfoResult *next = cur->next;
		if (cur->ctxId == ctxId) {
			if (prev != NULL)
				prev->next = next;
			else
				g->resultList = next;
			sigMemFree(cur);
		} else {
			prev = cur;
		}
		cur = next;
	}

	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
}

int _sce_net_i5_signaling_get_local_addr(SceNetInAddr *addrOut)
{
	SceNetCtlInfo info;
	int ret = sceNetCtlInetGetInfo(SCE_NET_CTL_INFO_IP_ADDRESS, &info);
	if (ret >= 0)
		sceNetInetPton(SCE_NET_AF_INET, info.ip_address, addrOut);
	return ret;
}
