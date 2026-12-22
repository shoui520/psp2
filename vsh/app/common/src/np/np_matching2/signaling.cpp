/*
 * SceNpMatching2: signaling between the members of a room. The library carries its own copy of
 * SceNpSignaling's core: a main thread working an event queue, callouts, and an echo thread
 * that runs the STUN checks and answers the peers' echo packets.
 */

#include <skeleton.h>
#include <appmgr.h>
#include "signaling.h"

static SceInt32 s_initialized = 0;
static int s_option = 0;
static SceUShort16 s_port = NP_MATCHING2_SIG_DEFAULT_PORT;
static NpMatching2PingCallback s_pingCallback = NULL;
static SceUInt32 s_lastCtxId = SCE_NP_SIGNALING_CTX_MAX;
static SceUInt32 s_lastReqId = 0;
static SceUInt32 s_lastPingId = 0;
static SceUInt32 s_lastConnId = 0;
static SceUInt32 s_lastSeqId = 0;

static struct NpMatching2SigGlobal s_global;


int SceNpMatching2_B096B7A9(SceUShort16 port)
{
	npMatching2SigSetPort(port);
	return 0;
}

int _sce_net_i5_signaling_matching2_init(SceInt32 threadPriority, SceInt32 cpuAffinityMask)
{
	char titleId[10];
	int ret;

	if (s_initialized > 0)
		return SCE_NP_MATCHING2_SIGNALING_ERROR_ALREADY_INITIALIZED;

	sceClibMemset(titleId, 0, sizeof(titleId));
	ret = sceAppMgrAppParamGetString(sceKernelGetProcessId(), 12, titleId, sizeof(titleId));
	if (ret >= 0) {
		/* titles that shipped on the port the PS3 versions used */
		if (sceClibStrncmp(titleId, "PCSC00045", 9) == 0 ||
		    sceClibStrncmp(titleId, "PCSD00071", 9) == 0 ||
		    sceClibStrncmp(titleId, "PCSF00403", 9) == 0 ||
		    sceClibStrncmp(titleId, "PCSA00107", 9) == 0 ||
		    sceClibStrncmp(titleId, "PCSF00243", 9) == 0)
			npMatching2SigSetPort(NP_MATCHING2_SIG_TITLE_PORT);
		ret = _sce_net_i5_signaling_init(threadPriority, cpuAffinityMask,
			NP_MATCHING2_SIG_STACK_SIZE);
		if (ret >= 0) {
			ret = npMatching2SigAttach();
			if (ret >= 0) {
				ret = npMatching2SigStartEchoThread();
				if (ret >= 0)
					s_initialized = 1;
			}
		}
	}
	return ret;
}

int _sce_net_i5_signaling_matching2_term(void)
{
	int ret;

	if (s_initialized == 0)
		return SCE_NP_MATCHING2_SIGNALING_ERROR_NOT_INITIALIZED;

	npMatching2SigDetach();
	ret = _sce_net_i5_signaling_term();
	if (ret >= 0) {
		npMatching2SigResetPort();
		s_initialized = 0;
	}
	return ret;
}

int _sce_net_i5_signaling_matching2_create_context(const SceNpId *npId, SceNpMatching2ContextId ctxId)
{
	SceNpId localId;
	int ret;

	if (s_initialized == 0)
		return SCE_NP_MATCHING2_SIGNALING_ERROR_NOT_INITIALIZED;

	sceClibMemcpy_safe(&localId, npId, sizeof(localId));
	ret = SceNpCommon_256670D6(&localId, 0);
	if (ret >= 0)
		ret = npMatching2SigCreateContext(&localId, ctxId);
	return ret;
}

int _sce_net_i5_signaling_matching2_destroy_context(SceNpMatching2ContextId ctxId)
{
	if (s_initialized == 0)
		return SCE_NP_MATCHING2_SIGNALING_ERROR_NOT_INITIALIZED;
	return npMatching2SigDestroyContext(ctxId);
}

int npMatching2SignalingSetOption(int option)
{
	int current = npMatching2SigGetOption();

	if ((option | NP_MATCHING2_SIG_OPTION_MASK) != NP_MATCHING2_SIG_OPTION_MASK)
		return SCE_NP_SIGNALING_ERROR_INVALID_ARGUMENT;
	npMatching2SigSetOption(current | option);
	return 0;
}

int SceNpMatching2_40585786(SceUShort16 *port)
{
	if (port == NULL)
		return SCE_NP_MATCHING2_SIGNALING_ERROR_INVALID_ARGUMENT;
	*port = npMatching2SigGetPort();
	return 0;
}

int npMatching2SignalingGetPort(SceUShort16 *port)
{
	if (port == NULL)
		return SCE_NP_MATCHING2_SIGNALING_ERROR_INVALID_ARGUMENT;
	return npMatching2SigGetNatPort(port);
}

int sceNpMatching2SignalingGetConnectionStatus(SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomId roomId, SceNpMatching2RoomMemberId memberId, int *connStatus,
	SceNetInAddr *peerAddr, SceUShort16 *peerPort)
{
	if (s_initialized == 0)
		return SCE_NP_MATCHING2_SIGNALING_ERROR_NOT_INITIALIZED;
	return npMatching2SigGetConnectionStatus(ctxId, roomId, memberId, connStatus, peerAddr,
		peerPort);
}

int sceNpMatching2SignalingGetConnectionInfo(SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomId roomId, SceNpMatching2RoomMemberId memberId, int code,
	SceNpMatching2SignalingConnectionInfo *info)
{
	if (s_initialized == 0)
		return SCE_NP_MATCHING2_SIGNALING_ERROR_NOT_INITIALIZED;
	return npMatching2SigGetConnectionInfo(ctxId, roomId, memberId, code, info);
}

int sceNpMatching2SignalingGetLocalNetInfo(SceNpMatching2SignalingNetInfo *netinfo)
{
	if (s_initialized == 0)
		return SCE_NP_MATCHING2_SIGNALING_ERROR_NOT_INITIALIZED;
	return npMatching2SigGetLocalNetInfo(netinfo);
}

int sceNpMatching2SignalingGetPeerNetInfo(SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomId roomId, SceNpMatching2RoomMemberId memberId,
	SceNpMatching2SignalingRequestId *reqId)
{
	if (s_initialized == 0)
		return SCE_NP_MATCHING2_SIGNALING_ERROR_NOT_INITIALIZED;
	if (reqId == NULL)
		return SCE_NP_MATCHING2_SIGNALING_ERROR_INVALID_ARGUMENT;
	return npMatching2SigGetPeerNetInfo(ctxId, roomId, memberId, reqId);
}

int sceNpMatching2SignalingCancelPeerNetInfo(SceNpMatching2ContextId ctxId,
	SceNpMatching2SignalingRequestId reqId)
{
	if (s_initialized == 0)
		return SCE_NP_MATCHING2_SIGNALING_ERROR_NOT_INITIALIZED;
	return npMatching2SigCancelPeerNetInfo(ctxId, reqId);
}

int sceNpMatching2SignalingGetPeerNetInfoResult(SceNpMatching2ContextId ctxId,
	SceNpMatching2SignalingRequestId reqId, SceNpMatching2SignalingNetInfo *netinfo)
{
	if (s_initialized == 0)
		return SCE_NP_MATCHING2_SIGNALING_ERROR_NOT_INITIALIZED;
	return npMatching2SigGetPeerNetInfoResult(ctxId, reqId, netinfo);
}

int npMatching2SignalingPing(SceNpMatching2ContextId ctxId, SceNetInAddr addr,
	SceNetInPort_t port, SceNetInAddr mappedAddr, SceNetInPort_t mappedPort, void *arg,
	SceUInt32 *rtt)
{
	if (s_initialized == 0)
		return SCE_NP_SIGNALING_ERROR_NOT_INITIALIZED;
	return npMatching2SigPing(ctxId, addr, port, mappedAddr, mappedPort, arg, rtt);
}

struct NpMatching2SigGlobal *npMatching2SigGetGlobal(void)
{
	return &s_global;
}

int npMatching2SigGetOption(void)
{
	return s_option;
}

void npMatching2SigSetOption(int option)
{
	s_option = option;
}

SceUShort16 npMatching2SigGetPort(void)
{
	return s_port;
}

void npMatching2SigSetPort(SceUShort16 port)
{
	s_port = port;
}

void npMatching2SigResetPort(void)
{
	s_port = NP_MATCHING2_SIG_DEFAULT_PORT;
}

int npMatching2SigGetNatPort(SceUShort16 *port)
{
	if (port != NULL) {
		if (s_global.natStatus == SCE_NP_SIGNALING_NETINFO_NAT_STATUS_TYPE1 ||
		    ((s_global.upnpFlags & 2) != 0 &&
		     s_global.upnpExtAddr.s_addr == s_global.natMappedAddr.s_addr))
			*port = s_global.localPort;
		else
			*port = 0;
	}
	return 0;
}

static void npMatching2SigHandleNatInfoMsg(struct NpMatching2SigGlobal *g,
	struct NpMatching2SigMsg msg)
{
	switch (msg.type) {
	case NP_SIG_MSG_NAT_INFO_OK: {
		SceNetInAddr localIp;
		g->stunState = NP_SIG_STUN_NAT_DONE;
		g->natMappingType = (SceInt32)((msg.subject >> 24) & 0xFFu);
		g->natPortPreserve = (SceInt32)((msg.subject >> 16) & 0xFFu);
		g->natPortDelta = (SceInt32)((msg.subject >> 8) & 0xFFu);
		g->upnpFlags = msg.subject & 0xFFu;
		g->upnpExtAddr.s_addr = msg.data[1];
		g->natMappedAddr.s_addr = msg.data[0];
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
		break;
	}
	case NP_SIG_MSG_NAT_INFO_ERR: {
		int netState = -1;
		SceNetCtl_E8E8DF18(&netState);
		if (netState != -1 && netState != 4) {
			g->echoRestartFlag = 1;
		} else if (msg.data[0] != 4u) {
			if ((g->stunFlags & 1u) != 0)
				g->stunState = NP_SIG_STUN_FAILED;
			else
				g->stunFlags |= 2u;
		}
		break;
	}
	}
}

void npMatching2SigHandleCoreMsg(struct NpMatching2SigGlobal *g, struct NpMatching2SigMsg msg)
{
	switch (msg.type) {
	case NP_SIG_MSG_CTX_DESTROYED: {
		SceUInt32 ctxId = msg.data[1];
		int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
		NpSigConn *conn = g->connList;
		while (conn != NULL) {
			++conn->refCount;
			NpSigConn *nextConn = conn->next;
			NpSigCtxRef *ref = conn->ctxRefs;
			NpSigCtxRef *prevRef = NULL;
			while (ref != NULL) {
				if (ref->ctxId == ctxId) {
					if (prevRef == NULL)
						conn->ctxRefs = ref->next;
					else
						prevRef->next = ref->next;
					npMatching2Free(ref);
					if (conn->ctxRefs == NULL)
						_sce_net_i5_signaling_conn_terminate_proc(g, conn,
							SCE_NP_MATCHING2_SIGNALING_ERROR_TERMINATED_BY_PEER,
							NP_MATCHING2_SIG_TERM_REASON_CTX_DESTROYED);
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
			if (req->ctxId == ctxId && (req->reqId & NP_MATCHING2_SIG_REQ_PEER_NET_INFO) ==
			    NP_MATCHING2_SIG_REQ_PEER_NET_INFO)
				npMatching2SigReqRemoveById(g, req->reqId);
			_sce_net_i5_signaling_release_req(g, req);
			req = nextReq;
		}

		struct NpMatching2SigPing *ping = g->pingList;
		while (ping != NULL) {
			++ping->refCount;
			struct NpMatching2SigPing *nextPing = ping->next;
			if (ping->ctxId == ctxId) {
				SceNpCommon_BDCD318E(&g->calloutCtx, &ping->callout, NULL);
				npMatching2SigPingRemove(g, ping->pingId);
			}
			npMatching2SigPingRelease(g, ping);
			ping = nextPing;
		}

		if (locked == 0)
			sceKernelUnlockLwMutex(&g->lock, 1);
		break;
	}
	case NP_SIG_MSG_POLL_IMPS: {
		SceUInt8 drainBuf[2048];
		SceNpServiceState svcState;
		SceNetEpollEvent ev;
		int eid = -1;
		if (sceNpGetServiceState(&svcState) == 0)
			g->serviceState = svcState;

		/* what the STUN socket got while no check was running */
		if (g->stunMappedCtxId != 0 && g->stunSock >= 0 &&
		    g->stunState != NP_SIG_STUN_MAPPING && g->stunState != NP_SIG_STUN_NAT_CHECKING) {
			eid = sceNetEpollCreate("SceNpMatching2SignalingMain", 0);
			if (eid >= 0) {
				sceClibMemset(&ev, 0, sizeof(ev));
				ev.data.fd = g->stunSock;
				ev.events = SCE_NET_EPOLLIN;
				if (sceNetEpollControl(eid, SCE_NET_EPOLL_CTL_ADD, ev.data.fd, &ev) >= 0) {
					while (sceNetEpollWait(eid, &ev, 1, 0) > 0 &&
					       sceNetRecvfrom(g->stunSock, drainBuf, sizeof(drainBuf), 0,
						       NULL, NULL) >= 0)
						;
				}
			}
			if (eid >= 0) {
				sceNetEpollDestroy(eid);
				eid = -1;
			}
		}

		int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
		for (NpSigConn *c = g->echoConnList; c != NULL; c = c->echoNext) {
			if (c->dummySock >= 0 && (c->flags & NP_SIG_CONN_FLAG_STUN_IN_FLIGHT) == 0) {
				int e = sceNetEpollCreate("SceNpMatching2SignalingMain", 0);
				if (e >= 0) {
					eid = e;
					sceClibMemset(&ev, 0, sizeof(ev));
					ev.events = SCE_NET_EPOLLIN;
					ev.data.fd = c->dummySock;
					if (sceNetEpollControl(eid, SCE_NET_EPOLL_CTL_ADD, c->dummySock,
						&ev) >= 0) {
						while (sceNetEpollWait(eid, &ev, 1, 0) > 0 &&
						       sceNetRecvfrom(c->dummySock, drainBuf,
							       sizeof(drainBuf), 0, NULL, NULL) >= 0)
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

		SceNpCommon_40724BEA(&g->calloutCtx, &g->pollCallout, NP_MATCHING2_SIG_POLL_INTERVAL,
			npMatching2SigCalloutPoll, NULL);
		break;
	}
	case NP_SIG_MSG_START_NAT_CHECK:
		if (_sce_net_stun_test_request_with_socket(g->stunNatCtxId, g->stunSock, 0) < 0)
			g->stunState = NP_SIG_STUN_FAILED;
		else
			g->stunState = NP_SIG_STUN_NAT_CHECKING;
		break;
	case NP_SIG_MSG_NAT_INFO_OK:
		npMatching2SigHandleNatInfoMsg(g, msg);
		break;
	case NP_SIG_MSG_NAT_INFO_ERR:
		npMatching2SigHandleNatInfoMsg(g, msg);
		break;
	default:
		break;
	}
}

int _sce_net_i5_signaling_init(SceInt32 priority, SceInt32 affinity, SceSize stackSize)
{
	struct NpMatching2SigGlobal *argp = &s_global;
	SceKernelLwMutexOptParam mtxOpt;
	SceKernelThreadOptParam thrOpt;
	SceUInt8 ioctlBuf[0x24];
	int ret;

	sceClibMemset(argp, 0, sizeof(*argp));
	argp->eventPipeId = -1;
	argp->sdkVersion = SceLibKernel_9F793F84();

	mtxOpt.size = sizeof(mtxOpt);
	ret = sceKernelCreateLwMutex(&argp->lock, "SceNpMatching2SignalingLock", 2, 0, &mtxOpt);
	if (ret < 0)
		return ret;

	SceUID pipeId = sceKernelCreateMsgPipe("SceNpMatching2SignalingEventQueue", 64, 12, 0x400,
		NULL);
	ret = pipeId;
	if (pipeId < 0)
		goto fail;
	argp->eventPipeId = pipeId;

	ret = SceNpCommon_9AEF645B(&argp->calloutCtx, "SceNpMatching2SignalingCallout",
		NP_MATCHING2_SIG_STACK_SIZE, priority, affinity);
	if (ret < 0)
		goto fail;

	int ioctlSock = sceNetSocket("SceNpMatching2SignalingIoctl", SCE_NET_AF_INET, 6, 0);
	ret = ioctlSock;
	if (ioctlSock < 0)
		goto fail;
	sceClibMemset(ioctlBuf, 0, sizeof(ioctlBuf));
	ioctlBuf[35] = 1;
	ret = SceNetInternal_333F9CB3(ioctlSock, NP_SIG_IOCTL_CLEAR_KEYS, ioctlBuf);
	sceNetSocketClose(ioctlSock);
	if (ret < 0)
		goto fail;

	ret = _sce_net_stun_init(NP_MATCHING2_SIG_STUN_POOL_SIZE, _sce_net_i5_signaling_random);
	if (ret < 0)
		goto fail;

	sceNpCommonGetNpEnviroment(argp->npEnv);
	argp->threadPriority = priority;
	argp->cpuAffinityMask = affinity;

	sceClibMemset(&thrOpt, 0, 8);
	thrOpt.size = 8;
	SceUID mainThr = sceKernelCreateThread("SceNpMatching2SignalingMain",
		_sce_net_i5_signaling_event_main, priority, stackSize, 0, affinity, &thrOpt);
	ret = mainThr;
	if (mainThr < 0)
		goto fail;
	argp->mainThreadId = mainThr;

	sceClibMemset(&thrOpt, 0, 8);
	thrOpt.size = 8;
	SceUID echoThr = sceKernelCreateThread("SceNpMatching2SignalingEcho",
		_sce_net_i5_signaling_echo_thread, priority, NP_MATCHING2_SIG_STACK_SIZE, 0, affinity,
		&thrOpt);
	ret = echoThr;
	if (echoThr < 0)
		return ret;
	argp->echoThreadId = echoThr;

	ret = sceKernelStartThread(argp->mainThreadId, sizeof(argp), &argp);
	if (ret >= 0) {
		SceNpCommon_40724BEA(&argp->calloutCtx, &argp->pollCallout,
			NP_MATCHING2_SIG_POLL_INTERVAL, npMatching2SigCalloutPoll, NULL);
		return ret;
	}

fail:
	{
		/* stop the echo thread */
		struct NpMatching2SigGlobal *g = argp;
		int stat = 0;
		if (g->echoThreadId > 0) {
			g->echoStopFlag = 1;
			sceKernelWaitThreadEnd(g->echoThreadId, &stat, NULL);
			sceKernelDeleteThread(g->echoThreadId);
		}
		g->echoThreadId = 0;
	}
	{
		/* and the main thread */
		struct NpMatching2SigGlobal *g = argp;
		int exitStat = 0;
		if (g->eventPipeId >= 0) {
			struct NpMatching2SigMsg msg;
			SceSize sent;
			msg.type = NP_SIG_MSG_EXIT;
			exitStat = sceKernelSendMsgPipe(g->eventPipeId, &msg, sizeof(msg), 1, &sent,
				NULL);
		}
		if (g->mainThreadId > 0) {
			sceKernelWaitThreadEnd(g->mainThreadId, &exitStat, NULL);
			sceKernelDeleteThread(g->mainThreadId);
			g->mainThreadId = 0;
		}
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

int _sce_net_i5_signaling_term(void)
{
	int stat = 0;
	int exitStat = 0;
	SceSize sent;
	struct NpMatching2SigMsg msg;
	SceUInt8 ioctlBuf[0x24];

	SceNpCommon_BDCD318E(&s_global.calloutCtx, &s_global.pollCallout, NULL);
	if (s_global.echoThreadId > 0) {
		s_global.echoStopFlag = 1;
		sceKernelWaitThreadEnd(s_global.echoThreadId, &stat, NULL);
		sceKernelDeleteThread(s_global.echoThreadId);
	}
	s_global.echoThreadId = 0;

	if (s_global.eventPipeId >= 0) {
		msg.type = NP_SIG_MSG_EXIT;
		exitStat = sceKernelSendMsgPipe(s_global.eventPipeId, &msg, sizeof(msg), 1, &sent,
			NULL);
	}
	if (s_global.mainThreadId > 0) {
		sceKernelWaitThreadEnd(s_global.mainThreadId, &exitStat, NULL);
		sceKernelDeleteThread(s_global.mainThreadId);
		s_global.mainThreadId = 0;
	}

	struct NpMatching2SigCtx *ctx = s_global.ctxList;
	while (ctx != NULL) {
		struct NpMatching2SigCtx *next = ctx->next;
		npMatching2Free(ctx);
		ctx = next;
	}

	NpSigConn *conn = s_global.connList;
	while (conn != NULL) {
		NpSigConn *next = conn->next;
		if (conn->candidates != NULL)
			_sce_net_i5_signaling_free_clist(conn->candidates);
		if (conn->ctxRefs != NULL)
			_sce_net_i5_signaling_free_ctx_entry(conn->ctxRefs);
		npMatching2Free(conn);
		conn = next;
	}

	NpSigReq *req = s_global.reqList;
	while (req != NULL) {
		NpSigReq *next = req->next;
		npMatching2Free(req);
		req = next;
	}

	NpSigNetInfoResult *res = s_global.resultList;
	while (res != NULL) {
		NpSigNetInfoResult *next = res->next;
		npMatching2Free(res);
		res = next;
	}

	_sce_net_stun_term();

	int ioctlSock = sceNetSocket("SceNpMatching2SignalingIoctl", SCE_NET_AF_INET, 6, 0);
	if (ioctlSock >= 0) {
		sceClibMemset(ioctlBuf, 0, sizeof(ioctlBuf));
		ioctlBuf[35] = 1;
		SceNetInternal_333F9CB3(ioctlSock, NP_SIG_IOCTL_CLEAR_KEYS, ioctlBuf);
		sceNetSocketClose(ioctlSock);
	}

	SceNpCommon_48314C6E(&s_global.calloutCtx);
	if (s_global.eventPipeId >= 0) {
		sceKernelDeleteMsgPipe(s_global.eventPipeId);
		s_global.eventPipeId = -1;
	}
	sceKernelDeleteLwMutex(&s_global.lock);
	return 0;
}

int _sce_net_i5_signaling_create_ctx(const SceNpId *npId, SceNpSignalingHandler handler, void *arg,
	SceUInt32 *ctxIdOut)
{
	struct NpMatching2SigCtx *ctx =
		(struct NpMatching2SigCtx *)npMatching2Malloc(sizeof(struct NpMatching2SigCtx));
	int ret;

	if (ctx != NULL) {
		sceClibMemset(ctx, 0, sizeof(*ctx));
		sceClibMemcpy_safe(&ctx->npId, npId, sizeof(SceNpId));
		ctx->handler = handler;
		ctx->arg = arg;
		ctx->flags = 2u;
		ret = _sce_net_i5_signaling_add_new_ctx(&s_global, ctx, ctxIdOut);
		if (ret >= 0)
			return ret;
	} else {
		ret = SCE_NP_MATCHING2_SIGNALING_ERROR_OUT_OF_MEMORY;
	}

	if (ctx != NULL)
		npMatching2Free(ctx);
	return ret;
}

int _sce_net_i5_signaling_destroy_ctx(SceUInt32 ctxId)
{
	_sce_net_i5_signaling_clear_netinfo_result(&s_global, ctxId);
	_sce_net_i5_signaling_destroy_ctx_internal(&s_global, ctxId);
	return 0;
}

int npMatching2SigGetLocalNetInfo(SceNpMatching2SignalingNetInfo *netinfo)
{
	int ret = _sce_net_i5_signaling_get_local_addr(&netinfo->localAddr);
	if (ret < 0)
		return ret;

	if (netinfo->size != sizeof(SceNpMatching2SignalingNetInfo))
		return SCE_NP_MATCHING2_SIGNALING_ERROR_INVALID_ARGUMENT;

	if (s_global.stunState == NP_SIG_STUN_FAILED ||
	    s_global.stunState == NP_SIG_STUN_NAT_CHECKING) {
		netinfo->mappedAddr.s_addr = 0;
		netinfo->natStatus = SCE_NP_MATCHING2_SIGNALING_NETINFO_NAT_STATUS_UNKNOWN;
	} else {
		netinfo->mappedAddr = s_global.natMappedAddr;
		netinfo->natStatus = s_global.natStatus;
	}
	return ret;
}

int npMatching2SigCancelPeerNetInfo(SceNpMatching2ContextId ctxId,
	SceNpMatching2SignalingRequestId reqId)
{
	struct NpMatching2SigCtx *ctx = NULL;
	int ret = npMatching2SigLookupContext(&s_global, ctxId, &ctx);

	if (ret >= 0) {
		NpSigReq *req = NULL;
		if (_sce_net_i5_signaling_get_req(&s_global, reqId, &req) >= 0 && req != NULL) {
			_sce_net_i5_signaling_release_req(&s_global, req);
			npMatching2SigReqRemoveById(&s_global, reqId);
			ret = 0;
		} else {
			NpSigNetInfoResult *res;
			int popRet = _sce_net_i5_signaling_get_netinfo_result(&s_global, ctx->ctxId, reqId, &res);
			if (popRet < 0)
				popRet = SCE_NP_MATCHING2_SIGNALING_ERROR_REQ_NOT_FOUND;
			else
				npMatching2Free(res);
			ret = popRet;
		}
	}

	if (ctx != NULL)
		_sce_net_i5_signaling_release_ctx(&s_global, ctx);
	return ret;
}

int npMatching2SigGetPeerNetInfoResult(SceNpMatching2ContextId ctxId,
	SceNpMatching2SignalingRequestId reqId, SceNpMatching2SignalingNetInfo *netinfo)
{
	struct NpMatching2SigCtx *ctx = NULL;
	int ret = npMatching2SigLookupContext(&s_global, ctxId, &ctx);

	if (ret >= 0) {
		if (netinfo->size == sizeof(SceNpMatching2SignalingNetInfo)) {
			NpSigNetInfoResult *res;
			ret = _sce_net_i5_signaling_get_netinfo_result(&s_global, ctx->ctxId, reqId, &res);
			if (ret >= 0) {
				if (netinfo->size == sizeof(SceNpMatching2SignalingNetInfo)) {
					netinfo->localAddr = res->localAddr;
					netinfo->mappedAddr = res->mappedAddr;
					netinfo->natStatus = res->natStatus;
				}
				npMatching2Free(res);
			}
		} else {
			ret = SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
		}
	}

	if (ctx != NULL)
		_sce_net_i5_signaling_release_ctx(&s_global, ctx);
	return ret;
}

int npMatching2SigCoreActivateConnection(SceUInt32 ctxId, const SceNpId *npId,
	SceUInt32 *connIdOut)
{
	struct NpMatching2SigCtx *ctx = NULL;
	NpSigConn *conn = NULL;
	int ret;

	ret = _sce_net_i5_signaling_get_ctx(&s_global, ctxId, &ctx);
	if (ret >= 0) {
		if (sceNpCmpNpId(&ctx->npId, npId) != 0) {
			ret = _sce_net_i5_signaling_create_conn(&s_global, &ctx->npId, npId, &conn);
			if (ret >= 0) {
				ret = _sce_net_i5_signaling_add_ctx_entry(&s_global, conn, ctxId);
				if (ret >= 0) {
					SceUInt32 oldVal = *connIdOut;
					*connIdOut = conn->connId;
					struct NpMatching2SigMsg msg;
					SceSize sent;
					msg.type = NP_SIG_MSG_ACTIVATE;
					msg.subject = conn->connId;
					msg.data[1] = ctx->ctxId;
					ret = sceKernelSendMsgPipe(s_global.eventPipeId, &msg, sizeof(msg),
						1, &sent, NULL);
					if (ret < 0) {
						_sce_net_i5_signaling_del_ctx_entry(&s_global, conn, ctxId);
						*connIdOut = oldVal;
					}
				}
			}
		} else {
			ret = SCE_NP_MATCHING2_SIGNALING_ERROR_OWN_NP_ID;
		}
	}

	if (conn != NULL)
		_sce_net_i5_signaling_release_conn(&s_global, conn);
	if (ctx != NULL)
		_sce_net_i5_signaling_release_ctx(&s_global, ctx);
	return ret;
}

int npMatching2SigCoreGetConnectionStatus(SceUInt32 ctxId, SceUInt32 connId, int *statusOut,
	SceNetInAddr *addrOut, SceNetInPort_t *portOut)
{
	struct NpMatching2SigCtx *ctx = NULL;
	int ret = 0;
	SceUInt32 sdkVer = SceLibKernel_9F793F84();
	int locked = sceKernelLockLwMutex(&s_global.lock, 1, NULL);

	if (sdkVer < NP_SIG_SDK_V200 || (ret = _sce_net_i5_signaling_get_ctx(&s_global, ctxId, &ctx)) >= 0) {
		NpSigConn *conn = s_global.connList;
		while (conn != NULL) {
			if (conn->connId == connId)
				break;
			conn = conn->next;
		}
		if (conn == NULL) {
			*statusOut = SCE_NP_MATCHING2_SIGNALING_CONN_STATUS_INACTIVE;
		} else {
			NpSigCtxRef *ref = conn->ctxRefs;
			while (ref != NULL) {
				if (ref->ctxId == ctxId)
					break;
				ref = ref->next;
			}
			if (ref == NULL) {
				*statusOut = SCE_NP_MATCHING2_SIGNALING_CONN_STATUS_INACTIVE;
			} else {
				switch ((SceUInt32)conn->state) {
				case NP_SIG_STATE_DEAD:
					*statusOut = SCE_NP_MATCHING2_SIGNALING_CONN_STATUS_INACTIVE;
					break;
				case NP_SIG_STATE_ESTABLISHED:
					*statusOut = SCE_NP_MATCHING2_SIGNALING_CONN_STATUS_ACTIVE;
					if (addrOut != NULL)
						sceClibMemcpy_safe(addrOut, &conn->peerAddr,
							sizeof(SceNetInAddr));
					if (portOut != NULL)
						*portOut = conn->peerPort;
					break;
				default:
					*statusOut = SCE_NP_MATCHING2_SIGNALING_CONN_STATUS_PENDING;
					break;
				}
			}
		}
	}

	if (sdkVer >= NP_SIG_SDK_V200 && ctx != NULL)
		_sce_net_i5_signaling_release_ctx(&s_global, ctx);
	if (locked == 0)
		sceKernelUnlockLwMutex(&s_global.lock, 1);
	return ret;
}

int npMatching2SigCoreGetConnectionInfo(SceUInt32 ctxId, SceUInt32 connId, int code,
	SceNpMatching2SignalingConnectionInfo *info)
{
	struct NpMatching2SigCtx *ctx = NULL;
	int ret = 0;
	SceUInt32 sdkVer = SceLibKernel_9F793F84();
	int locked = sceKernelLockLwMutex(&s_global.lock, 1, NULL);

	if (sdkVer < NP_SIG_SDK_V200 || (ret = _sce_net_i5_signaling_get_ctx(&s_global, ctxId, &ctx)) >= 0) {
		NpSigConn *conn = s_global.connList;
		while (conn != NULL) {
			if (conn->connId == connId)
				break;
			conn = conn->next;
		}
		if (conn == NULL) {
			ret = SCE_NP_MATCHING2_SIGNALING_ERROR_CONN_NOT_FOUND;
		} else {
			switch (code) {
			case SCE_NP_MATCHING2_SIGNALING_CONN_INFO_RTT:
				if (conn->state != NP_SIG_STATE_ESTABLISHED) {
					ret = SCE_NP_MATCHING2_SIGNALING_ERROR_CONN_IN_PROGRESS;
				} else {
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
				}
				break;
			case SCE_NP_MATCHING2_SIGNALING_CONN_INFO_BANDWIDTH:
				if (conn->state != NP_SIG_STATE_ESTABLISHED)
					ret = SCE_NP_MATCHING2_SIGNALING_ERROR_CONN_IN_PROGRESS;
				else
					info->bandwidth = conn->bandwidth;
				break;
			case SCE_NP_MATCHING2_SIGNALING_CONN_INFO_PEER_NP_ID:
				sceClibMemcpy_safe(&info->npId, &conn->peerNpId, sizeof(SceNpId));
				break;
			case SCE_NP_MATCHING2_SIGNALING_CONN_INFO_PEER_ADDRESS:
				if (conn->state != NP_SIG_STATE_ESTABLISHED) {
					ret = SCE_NP_MATCHING2_SIGNALING_ERROR_CONN_IN_PROGRESS;
				} else {
					info->address.addr = conn->peerAddr;
					info->address.port = conn->peerPort;
				}
				break;
			case SCE_NP_MATCHING2_SIGNALING_CONN_INFO_MAPPED_ADDRESS:
				if (conn->state != NP_SIG_STATE_ESTABLISHED) {
					ret = SCE_NP_MATCHING2_SIGNALING_ERROR_CONN_IN_PROGRESS;
				} else {
					info->address.addr = conn->mappedAddr;
					info->address.port = conn->mappedPort;
				}
				break;
			case SCE_NP_MATCHING2_SIGNALING_CONN_INFO_PACKET_LOSS:
				if (conn->state != NP_SIG_STATE_ESTABLISHED) {
					ret = SCE_NP_MATCHING2_SIGNALING_ERROR_CONN_IN_PROGRESS;
				} else {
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
					info->packetLoss = (SceUInt32)((100 * lost) / total);
				}
				break;
			default:
				ret = SCE_NP_MATCHING2_SIGNALING_ERROR_INVALID_ARGUMENT;
				break;
			}
		}
	}

	if (sdkVer >= NP_SIG_SDK_V200 && ctx != NULL)
		_sce_net_i5_signaling_release_ctx(&s_global, ctx);
	if (locked == 0)
		sceKernelUnlockLwMutex(&s_global.lock, 1);
	return ret;
}

int _sce_net_i5_signaling_terminate_connection(SceUInt32 ctxId, SceUInt32 connId)
{
	struct NpMatching2SigCtx *ctx = NULL;
	NpSigConn *conn = NULL;
	int ret;

	ret = _sce_net_i5_signaling_get_ctx(&s_global, ctxId, &ctx);
	if (ret >= 0) {
		ret = _sce_net_i5_signaling_get_conn(&s_global, connId, &conn);
		if (ret >= 0) {
			_sce_net_i5_signaling_del_ctx_entry(&s_global, conn, ctxId);
			struct NpMatching2SigMsg msg;
			SceSize sent;
			msg.type = NP_SIG_MSG_TERMINATE;
			msg.subject = conn->connId;
			ret = sceKernelSendMsgPipe(s_global.eventPipeId, &msg, sizeof(msg), 1, &sent,
				NULL);
		}
	}

	if (conn != NULL)
		_sce_net_i5_signaling_release_conn(&s_global, conn);
	if (ctx != NULL)
		_sce_net_i5_signaling_release_ctx(&s_global, ctx);
	return ret;
}

void npMatching2SignalingSetPingCallback(NpMatching2PingCallback callback)
{
	s_pingCallback = callback;
}

void npMatching2SigNotifyPing(int result, const SceUInt32 *rtt, void *arg)
{
	s_pingCallback(result, rtt, arg);
}

int npMatching2SigCorePing(SceUInt32 ctxId, SceNetInAddr addr, SceNetInPort_t port,
	SceUInt32 *pingIdOut, void *arg)
{
	struct NpMatching2SigCtx *ctx = NULL;
	int ret = _sce_net_i5_signaling_get_ctx(&s_global, ctxId, &ctx);

	if (ret >= 0) {
		struct NpMatching2SigPing *ping =
			(struct NpMatching2SigPing *)npMatching2Malloc(sizeof(struct NpMatching2SigPing));
		if (ping != NULL) {
			sceClibMemset(ping, 0, sizeof(*ping));
			ping->ctxId = ctx->ctxId;
			ping->addr = addr;
			ping->port = port;
			SceUInt32 oldVal = *pingIdOut;
			ping->arg = arg;
			ret = npMatching2SigPingAdd(&s_global, ping, pingIdOut);
			if (ret >= 0) {
				struct NpMatching2SigMsg msg;
				SceSize sent;
				msg.type = NP_MATCHING2_SIG_MSG_PING;
				msg.subject = *pingIdOut;
				ret = sceKernelSendMsgPipe(s_global.eventPipeId, &msg, sizeof(msg), 1,
					&sent, NULL);
				if (ret < 0) {
					npMatching2SigPingRemove(&s_global, *pingIdOut);
					*pingIdOut = oldVal;
				}
			}
		} else {
			ret = SCE_NP_MATCHING2_SIGNALING_ERROR_OUT_OF_MEMORY;
		}
	}

	if (ctx != NULL)
		_sce_net_i5_signaling_release_ctx(&s_global, ctx);
	return ret;
}

void _sce_net_i5_signaling_timeout_handler(void *arg)
{
	struct NpMatching2SigMsg msg;
	SceSize sent;
	msg.type = NP_SIG_MSG_CONN_TIMEOUT;
	msg.subject = (SceUInt32)arg;
	sceKernelSendMsgPipe(s_global.eventPipeId, &msg, sizeof(msg), 1, &sent, NULL);
}

void _sce_net_i5_signaling_short_timer_handler(void *arg)
{
	struct NpMatching2SigMsg msg;
	SceSize sent;
	msg.type = NP_SIG_MSG_RETRY_HANDSHAKE;
	msg.subject = (SceUInt32)arg;
	sceKernelSendMsgPipe(s_global.eventPipeId, &msg, sizeof(msg), 1, &sent, NULL);
}

void npMatching2SigCalloutPoll(void *arg)
{
	struct NpMatching2SigMsg msg;
	SceSize sent;

	(void)arg;
	msg.type = NP_SIG_MSG_POLL_IMPS;
	sceKernelSendMsgPipe(s_global.eventPipeId, &msg, sizeof(msg), 1, &sent, NULL);
}

void _sce_net_i5_signaling_echo_request_timer(void *arg)
{
	struct NpMatching2SigMsg msg;
	SceSize sent;
	msg.type = NP_SIG_MSG_ECHO_TIMER;
	msg.subject = (SceUInt32)arg;
	sceKernelSendMsgPipe(s_global.eventPipeId, &msg, sizeof(msg), 1, &sent, NULL);
}

void _sce_net_i5_signaling_pp_probe_timer(void *arg)
{
	struct NpMatching2SigMsg msg;
	SceSize sent;
	msg.type = NP_SIG_MSG_BW_PROBE;
	msg.subject = (SceUInt32)arg;
	sceKernelSendMsgPipe(s_global.eventPipeId, &msg, sizeof(msg), 1, &sent, NULL);
}

void _sce_net_i5_signaling_call_handler(struct NpMatching2SigCtx *ctx, SceUInt32 subjectId, SceUInt16 event,
	int errorCode)
{
	int locked = sceKernelLockLwMutex(&s_global.lock, 1, NULL);
	if (ctx->handler != NULL)
		ctx->handler(ctx->ctxId, subjectId, (int)event, errorCode, ctx->arg);
	if (locked == 0)
		sceKernelUnlockLwMutex(&s_global.lock, 1);
}

void _sce_net_i5_signaling_call_handler_all(NpSigConn *conn, SceUInt16 event, int errorCode)
{
	struct NpMatching2SigCtx *ctx = NULL;
	int locked = sceKernelLockLwMutex(&s_global.lock, 1, NULL);

	if (event != NP_MATCHING2_SIG_EVENT_PEER_ACTIVATED) {
		SceUInt32 ctxIds[SCE_NP_SIGNALING_CTX_MAX];
		sceClibMemset(ctxIds, 0, sizeof(ctxIds));
		NpSigCtxRef *ref = conn->ctxRefs;
		for (int count = 0; count < SCE_NP_SIGNALING_CTX_MAX;) {
			if (ref == NULL)
				break;
			ctxIds[count++] = ref->ctxId;
			ref = ref->next;
		}
		for (int i = 0; ctxIds[i] != 0; ++i) {
			if (_sce_net_i5_signaling_get_ctx(&s_global, ctxIds[i], &ctx) >= 0) {
				if (ctx->handler != NULL)
					ctx->handler(ctx->ctxId, conn->connId, (int)event, errorCode,
						ctx->arg);
				_sce_net_i5_signaling_release_ctx(&s_global, ctx);
			}
		}
	} else {
		/* the contexts of the same user that did not activate the connection */
		for (ctx = s_global.ctxList; ctx != NULL; ctx = ctx->next) {
			if (ctx->handler != NULL &&
			    sceNpCmpNpId(&ctx->npId, &conn->localNpId) == 0 &&
			    _sce_net_i5_signaling_get_ctx_entry(conn, ctx->ctxId) == NULL) {
				ctx->handler(ctx->ctxId, conn->connId,
					NP_MATCHING2_SIG_EVENT_PEER_ACTIVATED, 0, ctx->arg);
			}
		}
	}

	if (locked == 0)
		sceKernelUnlockLwMutex(&s_global.lock, 1);
}

int npMatching2SigSendPipeMsg(struct NpMatching2SigMsg msg)
{
	SceSize sent;
	return sceKernelSendMsgPipe(s_global.eventPipeId, &msg, sizeof(msg), 1, &sent, NULL);
}

void _sce_net_i5_signaling_stun_handler(SceUInt32 stunCtxId, SceUInt32 reqArg, int event, void *data)
{
	struct NpMatching2SigMsg msg;
	SceSize sent;

	if (stunCtxId != s_global.stunMappedCtxId && stunCtxId != s_global.stunNatCtxId)
		return;

	switch (event) {
	case 5:
		/* a partial mapped address */
		break;
	case 1: {
		/* the NAT type */
		const NetStunNatResult *nat = (const NetStunNatResult *)data;
		int upnpFlags = nat->upnpFlags;
		msg.type = NP_SIG_MSG_NAT_INFO_OK;
		msg.subject = (((SceUInt8)nat->mappingType) << 24) |
			      (((SceUInt8)nat->portPreserve) << 16) |
			      (((SceUInt8)nat->portDelta) << 8) |
			      ((upnpFlags & 2) != 0 ? 1u : 0u) |
			      ((upnpFlags & 4) != 0 ? 2u : 0u);
		msg.data[0] = nat->mappedAddr.s_addr;
		msg.data[1] = nat->upnpExtAddr.s_addr;
		sceKernelSendMsgPipe(s_global.eventPipeId, &msg, sizeof(msg), 1, &sent, NULL);
		break;
	}
	case 2: {
		/* the mapped address */
		const NetStunMappedResult *mapped = (const NetStunMappedResult *)data;
		if (reqArg != 0) {
			msg.type = NP_SIG_MSG_CONN_STUN_OK;
			msg.subject = reqArg;
			msg.data[0] = mapped->mappedAddr.s_addr;
			msg.data[1] = sceNetHtons(mapped->mappedPort);
		} else {
			msg.type = NP_SIG_MSG_STUN_MAPPED_OK;
			msg.data[0] = mapped->mappedAddr.s_addr;
			msg.data[1] = sceNetHtons(mapped->mappedPort);
		}
		sceKernelSendMsgPipe(s_global.eventPipeId, &msg, sizeof(msg), 1, &sent, NULL);
		break;
	}
	default:
		if (reqArg != 0) {
			msg.type = NP_SIG_MSG_CONN_STUN_ERR;
			msg.subject = reqArg;
		} else if (stunCtxId == s_global.stunNatCtxId) {
			msg.type = NP_SIG_MSG_NAT_INFO_ERR;
		} else {
			msg.type = NP_SIG_MSG_STUN_MAPPED_ERR;
		}
		msg.data[0] = (SceUInt32)event;
		sceKernelSendMsgPipe(s_global.eventPipeId, &msg, sizeof(msg), 1, &sent, NULL);
		break;
	}
}

void npMatching2SigCalloutPing(void *arg)
{
	struct NpMatching2SigMsg msg;
	SceSize sent;
	msg.type = NP_MATCHING2_SIG_MSG_PING;
	msg.subject = (SceUInt32)arg;
	sceKernelSendMsgPipe(s_global.eventPipeId, &msg, sizeof(msg), 1, &sent, NULL);
}

int npMatching2SigStartEchoThread(void)
{
	struct NpMatching2SigGlobal *argp = &s_global;
	SceUInt8 ioctlBuf[0x24];
	int sock = sceNetSocket("SceNpMatching2SignalingIoctl", SCE_NET_AF_INET, 6, 0);
	if (sock < 0)
		return sock;

	sceClibMemset(ioctlBuf, 0, sizeof(ioctlBuf));
	int ret = SceNetInternal_333F9CB3(sock, NP_SIG_IOCTL_GET_LOCAL_KEY, ioctlBuf);
	sceNetSocketClose(sock);
	if (ret >= 0)
		sceClibMemcpy_safe(argp->localKey, ioctlBuf + 16, sizeof(argp->localKey));

	argp->stunSock = -1;
	argp->echoSock = -1;
	argp->echoNpportSock = -1;
	argp->icmpSock = -1;
	argp->echoStopFlag = 0;
	argp->echoRestartFlag = 0;
	return sceKernelStartThread(argp->echoThreadId, sizeof(argp), &argp);
}

int _sce_net_i5_signaling_event_main(SceSize args, void *argp)
{
	struct NpMatching2SigGlobal *g = *(struct NpMatching2SigGlobal **)argp;
	struct NpMatching2SigMsg msg;
	SceSize recvd;

	(void)args;
	while (sceKernelReceiveMsgPipe(g->eventPipeId, &msg, sizeof(msg), 1, &recvd, NULL) >= 0 &&
	       msg.type != NP_SIG_MSG_EXIT) {
		npMatching2SigHandleCoreMsg(g, msg);
		_sce_net_i5_signaling_event_conn(g, msg);
		npMatching2SigHandleEchoMsg(g, msg);
	}
	return 0;
}

int npMatching2SigAttach(void)
{
	struct NpMatching2SignalingHandlers handlers;

	sceClibMemset(&handlers, 0, sizeof(handlers));
	handlers.requestCallback = npMatching2SigRequestCallback;
	handlers.roomEventCallback = npMatching2SigRoomEventCallback;
	handlers.roomMessageCallback = _sce_net_i5_signaling_matching2_room_msg_handler;
	return npMatching2SetSignalingHandlers(&handlers);
}

int npMatching2SigDetach(void)
{
	return npMatching2ClearSignalingHandlers();
}

int npMatching2SigCreateContext(const SceNpId *npId, SceNpMatching2ContextId ctxId)
{
	struct NpMatching2SigGlobal *g = npMatching2SigGetGlobal();
	SceUInt32 sigCtxId = 0;
	struct NpMatching2SigCtx *ctx = NULL;
	int ret = _sce_net_i5_signaling_create_ctx(npId, npMatching2SigCtxHandler, NULL, &sigCtxId);

	if (ret >= 0) {
		ret = _sce_net_i5_signaling_get_ctx(g, sigCtxId, &ctx);
		if (ret >= 0)
			ctx->contextId = ctxId;
	}
	if (ctx != NULL)
		_sce_net_i5_signaling_release_ctx(g, ctx);
	if (sigCtxId != 0 && ret < 0)
		_sce_net_i5_signaling_destroy_ctx(sigCtxId);
	return ret;
}

/* the signaling context of a SceNpMatching2 context, referenced */
static inline int npMatching2SigFindContext(struct NpMatching2SigGlobal *g,
	SceNpMatching2ContextId ctxId, struct NpMatching2SigCtx **ctxOut)
{
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	struct NpMatching2SigCtx *ctx;
	int ret;

	for (ctx = g->ctxList; ctx != NULL; ctx = ctx->next) {
		if (ctx->contextId == ctxId)
			break;
	}
	ret = SCE_NP_MATCHING2_SIGNALING_ERROR_CTX_NOT_FOUND;
	if (ctx != NULL)
		ret = npMatching2SigCtxRefLocked(g, ctx->ctxId, ctxOut);
	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
	return ret;
}

int npMatching2SigLookupContext(struct NpMatching2SigGlobal *g, SceNpMatching2ContextId ctxId,
	struct NpMatching2SigCtx **ctxOut)
{
	return npMatching2SigFindContext(g, ctxId, ctxOut);
}

int npMatching2SigDestroyContext(SceNpMatching2ContextId ctxId)
{
	struct NpMatching2SigGlobal *g = npMatching2SigGetGlobal();
	struct NpMatching2SigCtx *ctx = NULL;
	int ret = npMatching2SigFindContext(g, ctxId, &ctx);

	if (ret >= 0)
		_sce_net_i5_signaling_destroy_ctx(ctx->ctxId);
	if (ctx != NULL)
		_sce_net_i5_signaling_release_ctx(g, ctx);
	return ret;
}

int npMatching2SigGetConnectionStatus(SceNpMatching2ContextId ctxId, SceNpMatching2RoomId roomId,
	SceNpMatching2RoomMemberId memberId, int *connStatus, SceNetInAddr *peerAddr,
	SceUShort16 *peerPort)
{
	struct NpMatching2SigGlobal *g = npMatching2SigGetGlobal();
	struct NpMatching2SigCtx *ctx = NULL;
	int ret = npMatching2SigFindContext(g, ctxId, &ctx);

	if (ret >= 0) {
		int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
		for (struct NpMatching2SigRoom *room = ctx->roomList; room != NULL; room = room->next) {
			if (room->roomId != roomId)
				continue;
			for (int i = 0; i < room->memberSlotNum; ++i) {
				if (room->members[i].memberId == memberId) {
					ret = npMatching2SigCoreGetConnectionStatus(ctx->ctxId, room->members[i].connId,
						connStatus, peerAddr, peerPort);
					goto unlock;
				}
			}
		}
		ret = SCE_NP_MATCHING2_SIGNALING_ERROR_MATCHING2_PEER_NOT_FOUND;
unlock:
		if (locked == 0)
			sceKernelUnlockLwMutex(&g->lock, 1);
	}
	if (ctx != NULL)
		_sce_net_i5_signaling_release_ctx(g, ctx);
	return ret;
}

int npMatching2SigGetConnectionInfo(SceNpMatching2ContextId ctxId, SceNpMatching2RoomId roomId,
	SceNpMatching2RoomMemberId memberId, int code, SceNpMatching2SignalingConnectionInfo *info)
{
	struct NpMatching2SigGlobal *g = npMatching2SigGetGlobal();
	struct NpMatching2SigCtx *ctx = NULL;
	int ret = npMatching2SigFindContext(g, ctxId, &ctx);

	if (ret >= 0) {
		int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
		for (struct NpMatching2SigRoom *room = ctx->roomList; room != NULL; room = room->next) {
			if (room->roomId != roomId)
				continue;
			for (int i = 0; i < room->memberSlotNum; ++i) {
				if (room->members[i].memberId == memberId) {
					ret = npMatching2SigCoreGetConnectionInfo(ctx->ctxId, room->members[i].connId, code,
						info);
					goto unlock;
				}
			}
		}
		ret = SCE_NP_MATCHING2_SIGNALING_ERROR_MATCHING2_PEER_NOT_FOUND;
unlock:
		if (locked == 0)
			sceKernelUnlockLwMutex(&g->lock, 1);
	}
	if (ctx != NULL)
		_sce_net_i5_signaling_release_ctx(g, ctx);
	return ret;
}

int npMatching2SigFindRoomMember(struct NpMatching2SigGlobal *g, const SceNpId *localNpId,
	const SceNpId *peerNpId, SceNpMatching2ContextId *ctxIdOut,
	SceNpMatching2RoomId *roomIdOut, SceNpMatching2RoomMemberId *memberIdOut,
	SceUInt32 connId)
{
	int ret = 0;
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);

	for (struct NpMatching2SigCtx *ctx = g->ctxList; ctx != NULL; ctx = ctx->next) {
		if (ctx->contextId == 0 || sceNpCmpNpId(&ctx->npId, localNpId) != 0)
			continue;
		for (struct NpMatching2SigRoom *room = ctx->roomList; room != NULL;
		     room = room->next) {
			if (room->optParam.type == SCE_NP_MATCHING2_SIGNALING_TYPE_NONE)
				continue;
			for (int i = 0; i < room->memberSlotNum; ++i) {
				if (room->members[i].memberId == 0 ||
				    sceNpCmpNpId(&room->members[i].npId, peerNpId) != 0 ||
				    (connId != 0 && connId != room->members[i].connId))
					continue;
				if (ctxIdOut != NULL)
					*ctxIdOut = ctx->contextId;
				if (roomIdOut != NULL)
					*roomIdOut = room->roomId;
				if (memberIdOut != NULL)
					*memberIdOut = room->members[i].memberId;
				goto out;
			}
		}
	}
	ret = SCE_NP_MATCHING2_SIGNALING_ERROR_MATCHING2_PEER_NOT_FOUND;

out:
	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
	return ret;
}

int npMatching2SigPing(SceNpMatching2ContextId ctxId, SceNetInAddr addr, SceNetInPort_t port,
	SceNetInAddr localAddr, SceNetInPort_t localPort, void *arg, SceUInt32 *pingIdOut)
{
	struct NpMatching2SigGlobal *g = npMatching2SigGetGlobal();
	struct NpMatching2SigCtx *ctx = NULL;
	SceSize natInfo[NP_MATCHING2_SIG_NAT_INFO_WORDS];
	int ret;

	sceClibMemset(natInfo, 0, sizeof(natInfo));
	natInfo[0] = sizeof(natInfo);
	SceNetCtl_F30365D6(natInfo);
	ret = npMatching2SigFindContext(g, ctxId, &ctx);
	if (ret >= 0) {
		/* a peer behind our own NAT is pinged on its local address */
		if (natInfo[NP_MATCHING2_SIG_NAT_INFO_STUN_STATUS] == SCE_NET_CTL_NATINFO_STUN_OK &&
		    addr.s_addr == natInfo[NP_MATCHING2_SIG_NAT_INFO_GLOBAL_ADDR] &&
		    localAddr.s_addr != 0)
			ret = npMatching2SigCorePing(ctx->ctxId, localAddr, localPort, pingIdOut, arg);
		else
			ret = npMatching2SigCorePing(ctx->ctxId, addr, port, pingIdOut, arg);
	}
	if (ctx != NULL)
		_sce_net_i5_signaling_release_ctx(g, ctx);
	return ret;
}

/* whether we keep a connection to the member: mesh rooms connect everyone, star rooms the hub */
static inline int npMatching2SigWantsConnection(const struct NpMatching2SigRoom *room,
	const struct NpMatching2SigRoomMember *member)
{
	if (member->memberId == 0)
		return 0;
	if (npMatching2SigGetGlobal()->sdkVersion >= NP_MATCHING2_SIG_SDK_MANUAL_MODE &&
	    (room->optParam.flag & SCE_NP_MATCHING2_SIGNALING_FLAG_MANUAL_MODE) != 0)
		return 0;
	switch (room->optParam.type) {
	case SCE_NP_MATCHING2_SIGNALING_TYPE_MESH:
		return 1;
	case SCE_NP_MATCHING2_SIGNALING_TYPE_STAR: {
		SceNpMatching2RoomMemberId hub = room->optParam.hubMemberId;
		if (hub == 0)
			hub = room->ownerMemberId;
		if (hub == member->memberId || hub == room->myMemberId)
			return 1;
		break;
	}
	}
	return 0;
}

void npMatching2SigUpdateRoomConnections(struct NpMatching2SigGlobal *g,
	struct NpMatching2SigCtx *ctx, struct NpMatching2SigRoom *room)
{
	for (int i = 0; i < room->memberSlotNum; ++i) {
		struct NpMatching2SigRoomMember *member = &room->members[i];

		if (npMatching2SigWantsConnection(room, member)) {
			if (member->connId == 0 && member->connState == NP_MATCHING2_SIG_MEMBER_CONN_NONE &&
			    member->errorCode == 0) {
				int ret = npMatching2SigCoreActivateConnection(ctx->ctxId, &member->npId,
					&member->connId);
				if (ret < 0) {
					member->errorCode = ret;
					npMatching2PostSignalingEvent(ctx->contextId, room->roomId,
						member->memberId, SCE_NP_MATCHING2_SIGNALING_EVENT_DEAD, ret);
				} else {
					member->connState = NP_MATCHING2_SIG_MEMBER_CONN_PENDING;
				}
			}
		} else {
			SceUInt32 connId = member->connId;
			if (connId != 0 && member->connState > NP_MATCHING2_SIG_MEMBER_CONN_NONE) {
				member->connId = 0;
				member->connState = NP_MATCHING2_SIG_MEMBER_CONN_NONE;
				/* another room may still want the connection */
				if (npMatching2SigFindRoomMember(g, &ctx->npId, &member->npId, NULL, NULL,
					NULL, connId) ==
				    SCE_NP_MATCHING2_SIGNALING_ERROR_MATCHING2_PEER_NOT_FOUND)
					_sce_net_i5_signaling_terminate_connection(ctx->ctxId, connId);
				if (member->memberId != 0) {
					npMatching2PostSignalingEvent(ctx->contextId, room->roomId,
						member->memberId, SCE_NP_MATCHING2_SIGNALING_EVENT_DEAD,
						SCE_NP_MATCHING2_SIGNALING_ERROR_TERMINATED_BY_MYSELF);
				} else if (member->leftMemberId != 0) {
					npMatching2PostSignalingEvent(ctx->contextId, room->roomId,
						member->leftMemberId, SCE_NP_MATCHING2_SIGNALING_EVENT_DEAD,
						SCE_NP_MATCHING2_SIGNALING_ERROR_TERMINATED_BY_MYSELF);
					member->leftMemberId = 0;
				}
			}
		}
	}
}

/* a free slot of the room takes the member */
static inline void npMatching2SigRoomAddMember(struct NpMatching2SigRoom *room,
	const SceNpMatching2RoomMemberDataInternal *memberData)
{
	int i;

	for (i = 0; i < room->memberSlotNum; ++i) {
		if (room->members[i].memberId == 0)
			break;
	}
	if (i != room->memberSlotNum) {
		sceClibMemset(&room->members[i], 0, sizeof(struct NpMatching2SigRoomMember));
		room->members[i].memberId = memberData->memberId;
		sceClibMemcpy_safe(&room->members[i].npId, &memberData->npId, sizeof(SceNpId));
	}
}

void npMatching2SigAddRoom(struct NpMatching2SigGlobal *g, struct NpMatching2SigCtx *ctx,
	const SceNpMatching2RoomDataInternal *roomData)
{
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	struct NpMatching2SigRoom *room =
		(struct NpMatching2SigRoom *)npMatching2Malloc(sizeof(struct NpMatching2SigRoom));

	if (room == NULL)
		goto out;
	sceClibMemset(room, 0, sizeof(*room));
	room->roomId = roomData->roomId;
	room->myMemberId = roomData->memberList.me->memberId;
	room->ownerMemberId = roomData->memberList.owner->memberId;
	room->memberSlotNum = roomData->maxSlot - 1;
	sceNpMatching2GetSignalingOptParamLocal(ctx->contextId, room->roomId, &room->optParam);
	if (room->memberSlotNum != 0) {
		room->members = (struct NpMatching2SigRoomMember *)npMatching2Malloc(
			sizeof(struct NpMatching2SigRoomMember) * room->memberSlotNum);
		if (room->members == NULL) {
			npMatching2Free(room);
			goto out;
		}
		sceClibMemset(room->members, 0,
			sizeof(struct NpMatching2SigRoomMember) * room->memberSlotNum);
		for (const SceNpMatching2RoomMemberDataInternal *memberData =
			roomData->memberList.members; memberData != NULL; memberData = memberData->next) {
			if (sceNpCmpNpId(&memberData->npId, &ctx->npId) != 0)
				npMatching2SigRoomAddMember(room, memberData);
		}
	}
	npMatching2SigUpdateRoomConnections(g, ctx, room);
	room->next = ctx->roomList;
	ctx->roomList = room;
out:
	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
}

/* the member's slot is emptied; its id is kept for the event its connection's end sends */
static inline void npMatching2SigRoomRemoveMember(struct NpMatching2SigRoom *room,
	SceNpMatching2RoomMemberId memberId)
{
	for (int i = 0; i < room->memberSlotNum; ++i) {
		if (room->members[i].memberId == memberId) {
			room->members[i].leftMemberId = memberId;
			room->members[i].memberId = 0;
			break;
		}
	}
}

void npMatching2SigRemoveRoom(struct NpMatching2SigGlobal *g, struct NpMatching2SigCtx *ctx,
	SceNpMatching2RoomId roomId)
{
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	struct NpMatching2SigRoom *room = ctx->roomList;
	struct NpMatching2SigRoom *prev = NULL;

	while (room != NULL) {
		if (room->roomId == roomId) {
			if (prev != NULL)
				prev->next = room->next;
			else
				ctx->roomList = room->next;
			room->next = NULL;
			for (int i = 0; i < room->memberSlotNum; ++i) {
				if (room->members[i].memberId != 0)
					npMatching2SigRoomRemoveMember(room, room->members[i].memberId);
			}
			npMatching2SigUpdateRoomConnections(g, ctx, room);
			if (room->members != NULL)
				npMatching2Free(room->members);
			npMatching2Free(room);
			break;
		}
		prev = room;
		room = room->next;
	}
	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
}

void npMatching2SigRequestCallback(SceNpMatching2ContextId ctxId, SceNpMatching2RequestId reqId,
	SceNpMatching2Event event, int errorCode, const void *data, void *arg)
{
	struct NpMatching2SigGlobal *g = npMatching2SigGetGlobal();
	struct NpMatching2SigCtx *ctx = NULL;
	int ret = npMatching2SigFindContext(g, ctxId, &ctx);

	if (ret >= 0) {
		if (errorCode < 0)
			goto out;
		switch (event) {
		case SCE_NP_MATCHING2_REQUEST_EVENT_CREATE_JOIN_ROOM:
			npMatching2SigAddRoom(g, ctx,
				((const SceNpMatching2CreateJoinRoomResponse *)data)->roomDataInternal);
			break;
		case SCE_NP_MATCHING2_REQUEST_EVENT_JOIN_ROOM:
			npMatching2SigAddRoom(g, ctx,
				((const SceNpMatching2JoinRoomResponse *)data)->roomDataInternal);
			break;
		case SCE_NP_MATCHING2_REQUEST_EVENT_LEAVE_ROOM:
			npMatching2SigRemoveRoom(g, ctx,
				((const SceNpMatching2LeaveRoomResponse *)data)->roomId);
			break;
		}
	}
out:
	if (ctx != NULL)
		_sce_net_i5_signaling_release_ctx(g, ctx);
}

/* the context's room with the id */
static inline struct NpMatching2SigRoom *npMatching2SigFindRoom(struct NpMatching2SigCtx *ctx,
	SceNpMatching2RoomId roomId)
{
	struct NpMatching2SigRoom *room;

	for (room = ctx->roomList; room != NULL; room = room->next) {
		if (room->roomId == roomId)
			break;
	}
	return room;
}

void npMatching2SigRoomEventCallback(SceNpMatching2ContextId ctxId, SceNpMatching2RoomId roomId,
	SceNpMatching2Event event, const void *data, void *arg)
{
	struct NpMatching2SigGlobal *g = npMatching2SigGetGlobal();
	struct NpMatching2SigCtx *ctx = NULL;
	int ret = npMatching2SigFindContext(g, ctxId, &ctx);

	if (ret >= 0) {
		switch (event) {
		case SCE_NP_MATCHING2_ROOM_EVENT_MEMBER_JOINED: {
			const SceNpMatching2RoomMemberDataInternal *memberData =
				((const SceNpMatching2RoomMemberUpdateInfo *)data)->roomMemberDataInternal;
			int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
			struct NpMatching2SigRoom *room = npMatching2SigFindRoom(ctx, roomId);
			if (room != NULL) {
				npMatching2SigRoomAddMember(room, memberData);
				npMatching2SigUpdateRoomConnections(g, ctx, room);
			}
			if (locked == 0)
				sceKernelUnlockLwMutex(&g->lock, 1);
			break;
		}
		case SCE_NP_MATCHING2_ROOM_EVENT_MEMBER_LEFT: {
			const SceNpMatching2RoomMemberDataInternal *memberData =
				((const SceNpMatching2RoomMemberUpdateInfo *)data)->roomMemberDataInternal;
			int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
			struct NpMatching2SigRoom *room = npMatching2SigFindRoom(ctx, roomId);
			if (room != NULL) {
				npMatching2SigRoomRemoveMember(room, memberData->memberId);
				npMatching2SigUpdateRoomConnections(g, ctx, room);
			}
			if (locked == 0)
				sceKernelUnlockLwMutex(&g->lock, 1);
			break;
		}
		case SCE_NP_MATCHING2_ROOM_EVENT_KICKEDOUT:
			npMatching2SigRemoveRoom(g, ctx, roomId);
			break;
		case SCE_NP_MATCHING2_ROOM_EVENT_ROOM_DESTROYED:
			npMatching2SigRemoveRoom(g, ctx, roomId);
			break;
		case SCE_NP_MATCHING2_ROOM_EVENT_ROOM_OWNER_CHANGED: {
			SceNpMatching2RoomMemberId newOwner =
				((const SceNpMatching2RoomOwnerUpdateInfo *)data)->newOwner;
			int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
			struct NpMatching2SigRoom *room = npMatching2SigFindRoom(ctx, roomId);
			if (room != NULL) {
				room->ownerMemberId = newOwner;
				npMatching2SigUpdateRoomConnections(g, ctx, room);
			}
			if (locked == 0)
				sceKernelUnlockLwMutex(&g->lock, 1);
			break;
		}
		case SCE_NP_MATCHING2_ROOM_EVENT_UPDATED_ROOM_DATA_INTERNAL:
		case SCE_NP_MATCHING2_ROOM_EVENT_UPDATED_ROOM_MEMBER_DATA_INTERNAL:
			break;
		case SCE_NP_MATCHING2_ROOM_EVENT_UPDATED_SIGNALING_OPT_PARAM: {
			int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
			struct NpMatching2SigRoom *room = npMatching2SigFindRoom(ctx, roomId);
			if (room != NULL) {
				sceClibMemcpy_safe(&room->optParam, data,
					sizeof(SceNpMatching2SignalingOptParam));
				npMatching2SigUpdateRoomConnections(g, ctx, room);
			}
			if (locked == 0)
				sceKernelUnlockLwMutex(&g->lock, 1);
			break;
		}
		}
	}
	if (ctx != NULL)
		_sce_net_i5_signaling_release_ctx(g, ctx);
}

void npMatching2SigCtxHandler(SceUInt32 ctxId, SceUInt32 connId, int event, int errorCode,
	void *arg)
{
	struct NpMatching2SigGlobal *g = npMatching2SigGetGlobal();
	struct NpMatching2SigCtx *ctx = NULL;

	if (_sce_net_i5_signaling_get_ctx(g, ctxId, &ctx) >= 0) {
		int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
		for (struct NpMatching2SigRoom *room = ctx->roomList; room != NULL; room = room->next) {
			for (int i = 0; i < room->memberSlotNum; ++i) {
				struct NpMatching2SigRoomMember *member = &room->members[i];
				if (member->memberId == 0 || member->connId != connId)
					continue;
				switch (event) {
				case SCE_NP_MATCHING2_SIGNALING_EVENT_DEAD:
					member->connId = 0;
					member->connState = NP_MATCHING2_SIG_MEMBER_CONN_NONE;
					member->errorCode = errorCode;
					npMatching2PostSignalingEvent(ctx->contextId, room->roomId,
						member->memberId, SCE_NP_MATCHING2_SIGNALING_EVENT_DEAD,
						errorCode);
					break;
				case SCE_NP_MATCHING2_SIGNALING_EVENT_ESTABLISHED:
					member->connState = NP_MATCHING2_SIG_MEMBER_CONN_ACTIVE;
					npMatching2PostSignalingEvent(ctx->contextId, room->roomId,
						member->memberId,
						SCE_NP_MATCHING2_SIGNALING_EVENT_ESTABLISHED, 0);
					break;
				}
			}
		}
		if (locked == 0)
			sceKernelUnlockLwMutex(&g->lock, 1);
	}
	if (ctx != NULL)
		_sce_net_i5_signaling_release_ctx(g, ctx);
}

int npMatching2SigCtxRefLocked(struct NpMatching2SigGlobal *g, SceUInt32 ctxId,
	struct NpMatching2SigCtx **ctxOut)
{
	int ret = 0;
	struct NpMatching2SigCtx *ctx;

	for (ctx = g->ctxList; ctx != NULL; ctx = ctx->next) {
		if (ctx->ctxId == ctxId)
			break;
	}
	if (ctx == NULL)
		return SCE_NP_MATCHING2_SIGNALING_ERROR_CTX_NOT_FOUND;
	if (ctxOut != NULL) {
		*ctxOut = ctx;
		++ctx->refCount;
	}
	return ret;
}

int _sce_net_i5_signaling_get_ctx(struct NpMatching2SigGlobal *g, SceUInt32 ctxId,
	struct NpMatching2SigCtx **ctxOut)
{
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	struct NpMatching2SigCtx *ctx = g->ctxList;
	int ret = 0;

	while (ctx != NULL) {
		if (ctx->ctxId == ctxId)
			break;
		ctx = ctx->next;
	}
	if (ctx == NULL) {
		ret = SCE_NP_MATCHING2_SIGNALING_ERROR_CTX_NOT_FOUND;
	} else if (ctxOut != NULL) {
		*ctxOut = ctx;
		++ctx->refCount;
	}

	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
	return ret;
}

void _sce_net_i5_signaling_release_ctx(struct NpMatching2SigGlobal *g, struct NpMatching2SigCtx *ctx)
{
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	SceInt32 prev = ctx->refCount;
	ctx->refCount = prev - 1;
	if (prev == 1 && (ctx->flags & 1u) != 0)
		npMatching2Free(ctx);
	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
}

int _sce_net_i5_signaling_add_new_ctx(struct NpMatching2SigGlobal *g, struct NpMatching2SigCtx *ctx,
	SceUInt32 *ctxIdOut)
{
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	SceUInt32 id = (s_lastCtxId != SCE_NP_SIGNALING_CTX_MAX) ? (s_lastCtxId + 1u) : 1u;
	int ret;

	while (id != s_lastCtxId) {
		struct NpMatching2SigCtx *p = g->ctxList;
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
		ret = SCE_NP_MATCHING2_SIGNALING_ERROR_CTXID_NOT_AVAILABLE;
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

void _sce_net_i5_signaling_destroy_ctx_internal(struct NpMatching2SigGlobal *g, SceUInt32 ctxId)
{
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	struct NpMatching2SigMsg msg;
	SceSize sent;

	msg.type = NP_SIG_MSG_CTX_DESTROYED;
	msg.data[1] = ctxId;
	sceKernelSendMsgPipe(g->eventPipeId, &msg, sizeof(msg), 1, &sent, NULL);

	struct NpMatching2SigCtx *cur = g->ctxList;
	struct NpMatching2SigCtx *prev = NULL;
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
				npMatching2Free(cur);
			break;
		}
		prev = cur;
		cur = cur->next;
	}

	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
}

static int npMatching2SigReqLookupInternal(struct NpMatching2SigGlobal *g, SceUInt32 key,
	NpSigReq **reqOut, int mode)
{
	int ret = 0;
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	NpSigReq *cur;

	for (cur = g->reqList; cur != NULL; cur = cur->next) {
		switch (mode) {
		case 0:
			if (cur->reqId != key)
				continue;
			break;
		case 1:
			if ((SceUInt32)cur->impsSeqId != key)
				continue;
			break;
		case 3:
			if (cur->extraKey != key)
				continue;
			break;
		default:
			ret = SCE_NP_MATCHING2_SIGNALING_ERROR_REQ_NOT_FOUND;
			goto unlock;
		}
		break;
	}

	if (cur == NULL) {
		ret = SCE_NP_MATCHING2_SIGNALING_ERROR_REQ_NOT_FOUND;
	} else if (reqOut != NULL) {
		*reqOut = cur;
		++cur->refCount;
	}

unlock:
	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
	return ret;
}

int _sce_net_i5_signaling_get_req(struct NpMatching2SigGlobal *g, SceUInt32 reqId, NpSigReq **reqOut)
{
	return npMatching2SigReqLookupInternal(g, reqId, reqOut, 0);
}

void _sce_net_i5_signaling_release_req(struct NpMatching2SigGlobal *g, NpSigReq *req)
{
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	SceInt32 prev = req->refCount;
	req->refCount = prev - 1;
	if (prev == 1 && (req->flags & 1u) != 0)
		npMatching2Free(req);
	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
}

int _sce_net_i5_signaling_add_new_req(struct NpMatching2SigGlobal *g, NpSigReq *req, SceUInt32 prefix,
	SceUInt32 *reqIdOut)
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
		ret = SCE_NP_MATCHING2_SIGNALING_ERROR_REQID_NOT_AVAILABLE;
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

static void _sce_net_i5_signaling_delete_req_internal(struct NpMatching2SigGlobal *g, SceUInt32 key, int mode)
{
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	NpSigReq *cur = g->reqList;
	NpSigReq *prev = NULL;

	if (cur == NULL)
		return;

	for (; cur != NULL; prev = cur, cur = cur->next) {
		switch (mode) {
		case 0:
			if (cur->reqId != key)
				continue;
			break;
		case 1:
			if ((SceUInt32)cur->impsSeqId != key)
				continue;
			break;
		case 3:
			if (cur->extraKey == key)
				goto unlock;
			continue;
		default:
			goto unlock;
		}
		if (prev != NULL)
			prev->next = cur->next;
		else
			g->reqList = cur->next;
		cur->next = NULL;
		break;
	}

	if (cur == NULL)
		return;

	cur->flags |= 1u;
	if (cur->refCount == 0)
		npMatching2Free(cur);

unlock:
	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
}

void npMatching2SigReqRemoveById(struct NpMatching2SigGlobal *g, SceUInt32 reqId)
{
	_sce_net_i5_signaling_delete_req_internal(g, reqId, 0);
}

static int npMatching2SigConnLookupInternal(struct NpMatching2SigGlobal *g, SceUInt32 key,
	NpSigConn **connOut, int mode, int includeStale)
{
	int ret = 0;
	NpSigConn *cur;

	for (cur = g->connList; cur != NULL; cur = cur->next) {
		if (includeStale == 0 && (cur->flags & NP_SIG_CONN_FLAG_STALE) != 0)
			continue;
		switch (mode) {
		case 2:
			if (cur->connId != key)
				continue;
			break;
		case 0:
			if ((SceUInt32)cur->impsSeqId != key)
				continue;
			break;
		default:
			return SCE_NP_MATCHING2_SIGNALING_ERROR_CONN_NOT_FOUND;
		}
		break;
	}

	if (cur == NULL)
		return SCE_NP_MATCHING2_SIGNALING_ERROR_CONN_NOT_FOUND;
	if (connOut != NULL) {
		*connOut = cur;
		++cur->refCount;
	}
	return ret;
}

int _sce_net_i5_signaling_get_conn(struct NpMatching2SigGlobal *g, SceUInt32 connId,
	NpSigConn **connOut)
{
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	int ret = npMatching2SigConnLookupInternal(g, connId, connOut, 2, 0);
	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
	return ret;
}

int npMatching2SigConnLookupByIdAny(struct NpMatching2SigGlobal *g, SceUInt32 connId,
	NpSigConn **connOut)
{
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	int ret = npMatching2SigConnLookupInternal(g, connId, connOut, 2, 1);
	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
	return ret;
}

int npMatching2SigConnLookupBySeq(struct NpMatching2SigGlobal *g, SceInt32 seqId,
	NpSigConn **connOut)
{
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	int ret = npMatching2SigConnLookupInternal(g, (SceUInt32)seqId, connOut, 0, 0);
	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
	return ret;
}

int _sce_net_i5_signaling_get_conn_by_npid(struct NpMatching2SigGlobal *g, const SceNpId *localId,
	const SceNpId *peerId, NpSigConn **connOut)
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

	if (cur == NULL) {
		ret = SCE_NP_MATCHING2_SIGNALING_ERROR_CONN_NOT_FOUND;
	} else if (connOut != NULL) {
		*connOut = cur;
		++cur->refCount;
	}

	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
	return ret;
}

void npMatching2SigConnSetState(NpSigConn *conn, SceInt32 state)
{
	conn->state = state;
}

SceUInt32 _sce_net_i5_signaling_random(void)
{
	unsigned int val = 0;

	SceNetInternal_689B9D7D(&val);
	return val;
}

int _sce_net_i5_signaling_create_conn(struct NpMatching2SigGlobal *g, const SceNpId *localId,
	const SceNpId *peerId, NpSigConn **connOut)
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
			if (npMatching2SigConnLookupInternal(g, id, NULL, 2, ret) < 0)
				break;
			id = (id != 0xFFFFu) ? (id + 1u) : 1u;
		}

		if (id == s_lastConnId) {
			ret = SCE_NP_MATCHING2_SIGNALING_ERROR_CONNID_NOT_AVAILABLE;
		} else {
			if (g->connCount >= NP_SIG_CONN_MAX)
				ret = SCE_NP_MATCHING2_SIGNALING_ERROR_TOO_MANY_CONN;
			NpSigConn *conn = (NpSigConn *)npMatching2Malloc(sizeof(NpSigConn));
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
				ret = SCE_NP_MATCHING2_SIGNALING_ERROR_OUT_OF_MEMORY;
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
		npMatching2Free(head);
		head = next;
	}
}

void _sce_net_i5_signaling_free_clist(NpSigCandidate *head)
{
	while (head != NULL) {
		NpSigCandidate *next = head->next;
		npMatching2Free(head);
		head = next;
	}
}

void _sce_net_i5_signaling_release_conn(struct NpMatching2SigGlobal *g, NpSigConn *conn)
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
			npMatching2Free(cand);
			cand = next;
		}
		NpSigCtxRef *ref = conn->ctxRefs;
		while (ref != NULL) {
			NpSigCtxRef *next = ref->next;
			npMatching2Free(ref);
			ref = next;
		}
		npMatching2Free(conn);
		--g->connCount;
	}

	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
}

NpSigCandidate *_sce_net_i5_signaling_search_clist(NpSigCandidate *head, SceNetInAddr addr,
	SceNetInPort_t port)
{
	while (head != NULL) {
		if (head->addr.s_addr == addr.s_addr && (head->port == port || port == 0))
			break;
		head = head->next;
	}
	return head;
}

void _sce_net_i5_signaling_destroy_echo_socket(struct NpMatching2SigGlobal *g, NpSigConn *conn)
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

void _sce_net_i5_signaling_conn_terminate_proc(struct NpMatching2SigGlobal *g, NpSigConn *conn, int errorCode,
	int reason)
{
	int removed;
	NpSigPeerPayload payload;
	struct NpMatching2SigKeyIoctlArg keyArg;

	if (conn->state >= NP_SIG_STATE_WAIT_RETRY)
		SceNpCommon_BDCD318E(&g->calloutCtx, &conn->timeoutCallout, &removed);
	if (conn->state >= NP_SIG_STATE_PROBING)
		SceNpCommon_BDCD318E(&g->calloutCtx, &conn->echoCallout, &removed);
	if (conn->state >= NP_SIG_STATE_OFFER_SENT) {
		sceClibMemset(&payload, 0, sizeof(payload));
		payload.sessionId1 = conn->localSessionId;
		payload.sessionId2 = conn->peerSessionId;
		sceClibMemcpy_safe(payload.key, conn->localKey, sizeof(payload.key));
		npMatching2SigSendPeerMsg(conn, NP_MATCHING2_SIG_PEER_MSG_TERMINATE, &payload);
	}
	if (conn->state >= NP_SIG_STATE_ESTABLISHED) {
		SceNpCommon_BDCD318E(&g->calloutCtx, &conn->bwCallout, &removed);
		sceClibMemset(&keyArg, 0, sizeof(keyArg));
		keyArg.peer.sin_port = conn->peerPort;
		keyArg.peer.sin_addr = conn->peerAddr;
		sceClibMemcpy_safe(keyArg.key, conn->peerKey, sizeof(conn->peerKey));
		keyArg.keyType = NP_MATCHING2_SIG_KEY_TYPE_PEER;
		int ioctlSock = sceNetSocket("SceNpMatching2SignalingIoctl", SCE_NET_AF_INET, 6, 0);
		if (ioctlSock >= 0) {
			SceNetInternal_333F9CB3(ioctlSock, NP_SIG_IOCTL_DEL_PEER_KEY, &keyArg);
			sceNetSocketClose(ioctlSock);
		}
	}

	_sce_net_i5_signaling_destroy_echo_socket(g, conn);
	if ((conn->flags & NP_SIG_CONN_FLAG_OWNS_STUN_LOCK) != 0) {
		g->connStunBusy = 0;
		conn->flags &= ~NP_SIG_CONN_FLAG_OWNS_STUN_LOCK;
	}
	if (conn->state != NP_SIG_STATE_DEAD) {
		conn->state = NP_SIG_STATE_DEAD;
		_sce_net_i5_signaling_call_handler_all(conn, SCE_NP_MATCHING2_SIGNALING_EVENT_DEAD, errorCode);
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

int _sce_net_i5_signaling_add_ctx_entry(struct NpMatching2SigGlobal *g, NpSigConn *conn, SceUInt32 ctxId)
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
		NpSigCtxRef *node = (NpSigCtxRef *)npMatching2Malloc(sizeof(NpSigCtxRef));
		if (node != NULL) {
			sceClibMemset(node, 0, sizeof(*node));
			node->ctxId = ctxId;
			node->next = conn->ctxRefs;
			conn->ctxRefs = node;
		} else {
			ret = SCE_NP_MATCHING2_SIGNALING_ERROR_OUT_OF_MEMORY;
		}
	}

	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
	return ret;
}

int _sce_net_i5_signaling_del_ctx_entry(struct NpMatching2SigGlobal *g, NpSigConn *conn,
	SceUInt32 ctxId)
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
			npMatching2Free(cur);
			goto unlock;
		}
		prev = cur;
		cur = cur->next;
	}
	ret = NP_MATCHING2_SIG_ERROR_CTX_REF_NOT_FOUND;

unlock:
	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
	return ret;
}

void _sce_net_i5_signaling_add_netinfo_result(struct NpMatching2SigGlobal *g, NpSigNetInfoResult *res)
{
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	res->next = g->resultList;
	g->resultList = res;
	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
}

int _sce_net_i5_signaling_get_netinfo_result(struct NpMatching2SigGlobal *g, SceUInt32 ctxId, SceUInt32 reqId,
	NpSigNetInfoResult **resOut)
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
		ret = SCE_NP_MATCHING2_SIGNALING_ERROR_RESULT_NOT_FOUND;

	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
	return ret;
}

void _sce_net_i5_signaling_clear_netinfo_result(struct NpMatching2SigGlobal *g, SceUInt32 ctxId)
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
			npMatching2Free(cur);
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

int _sce_net_i5_signaling_create_echo_socket(struct NpMatching2SigGlobal *g, NpSigConn *conn)
{
	SceNetSockaddrIn sa;
	SceNetSocklen_t namelen;
	int optval;
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	int ret;

	int dummySock = sceNetSocket("SceNpMatching2SignalingConnDummy", SCE_NET_AF_INET,
		SCE_NET_SOCK_DGRAM, 0);
	ret = dummySock;
	if (dummySock >= 0) {
		conn->dummySock = dummySock;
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
				int echo = sceNetSocket("SceNpMatching2SignalingConnEcho", SCE_NET_AF_INET,
					6, 0);
				ret = echo;
				if (echo >= 0) {
					conn->echoSock = echo;
					optval = 1;
					ret = sceNetSetsockopt(echo, SCE_NET_SOL_SOCKET, 0x100000, &optval,
						sizeof(optval));
					if (ret >= 0) {
						optval = 1;
						ret = sceNetSetsockopt(conn->echoSock, SCE_NET_SOL_SOCKET, 4865,
							&optval, sizeof(optval));
						if (ret >= 0) {
							if ((npMatching2SigGetOption() &
							     NP_MATCHING2_SIG_OPTION_MASK) != 0)
								sceNetSetsockopt(conn->echoSock,
									SCE_NET_SOL_SOCKET, 32, &optval,
									sizeof(optval));
							sceClibMemset(&sa, 0, sizeof(sa));
							sa.sin_port = boundPort;
							sa.sin_family = SCE_NET_AF_INET;
							sa.sin_addr.s_addr = 0;
							sa.sin_vport =
								sceNetHtons(NP_SIG_ECHO_VPORT_PS3);
							ret = sceNetBind(conn->echoSock,
								(const SceNetSockaddr *)&sa, sizeof(sa));
							if (ret >= 0) {
								conn->connLocalPort = boundPort;
								conn->echoNext = g->echoConnList;
								g->echoConnList = conn;
								if (locked == 0)
									sceKernelUnlockLwMutex(&g->lock,
										1);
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

void npMatching2SigPingRelease(struct NpMatching2SigGlobal *g, struct NpMatching2SigPing *ping)
{
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	if (--ping->refCount == 0 && (ping->flags & 1u) != 0)
		npMatching2Free(ping);
	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
}

void npMatching2SigPingRemove(struct NpMatching2SigGlobal *g, SceUInt32 pingId)
{
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	struct NpMatching2SigPing *cur = g->pingList;
	struct NpMatching2SigPing *prev = NULL;

	for (; cur != NULL; prev = cur, cur = cur->next) {
		if (cur->pingId == pingId) {
			if (prev != NULL)
				prev->next = cur->next;
			else
				g->pingList = cur->next;
			cur->next = NULL;
			break;
		}
	}
	if (cur == NULL)
		goto unlock;
	cur->flags |= 1u;
	if (cur->refCount == 0)
		npMatching2Free(cur);

unlock:
	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
}

int npMatching2SigPingAdd(struct NpMatching2SigGlobal *g, struct NpMatching2SigPing *ping,
	SceUInt32 *pingIdOut)
{
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	SceUInt32 id = (s_lastPingId != 0xFFFFu) ? (s_lastPingId + 1u) : 1u;
	int ret = 0;

	while (id != s_lastPingId) {
		struct NpMatching2SigPing *p = g->pingList;
		while (p != NULL) {
			if ((p->pingId & 0xFFFFu) == id)
				break;
			p = p->next;
		}
		if (p == NULL)
			break;
		id = (id != 0xFFFFu) ? (id + 1u) : 1u;
	}

	if (id == s_lastPingId) {
		ret = SCE_NP_MATCHING2_SIGNALING_ERROR_REQID_NOT_AVAILABLE;
	} else {
		ping->pingId = id | NP_MATCHING2_SIG_PING_ID_FLAG;
		*pingIdOut = id | NP_MATCHING2_SIG_PING_ID_FLAG;
		ping->next = g->pingList;
		g->pingList = ping;
		s_lastPingId = id;
	}

	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
	return ret;
}

int npMatching2SigPingLookup(struct NpMatching2SigGlobal *g, SceUInt32 pingId,
	struct NpMatching2SigPing **pingOut)
{
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	struct NpMatching2SigPing *ping;
	int ret = 0;

	for (ping = g->pingList; ping != NULL; ping = ping->next) {
		if (ping->pingId == pingId)
			break;
	}
	if (ping == NULL) {
		ret = SCE_NP_MATCHING2_SIGNALING_ERROR_REQ_NOT_FOUND;
	} else if (pingOut != NULL) {
		*pingOut = ping;
		++ping->refCount;
	}

	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
	return ret;
}

int npMatching2SigSendPeerEmptyMsg(NpSigConn *conn, int msgType)
{
	NpSigPeerPayload payload;

	sceClibMemset(&payload, 0, sizeof(payload));
	payload.sessionId1 = conn->localSessionId;
	payload.sessionId2 = conn->peerSessionId;
	return npMatching2SigSendPeerMsg(conn, msgType, &payload);
}

/* the attribute writers only measure when there is no buffer */
static int npMatching2SigPutAttrU32(SceUInt8 *buf, SceSize size, SceSize *offset,
	SceUInt16 attrId, SceUInt32 value)
{
	if (buf != NULL) {
		SceUInt16 word;

		if (size < *offset + NP_MATCHING2_SIG_ATTR_HEADER_SIZE + sizeof(value))
			return SCE_NP_MATCHING2_SIGNALING_ERROR_PARSER_CREATE_FAILED;
		word = sceNetHtons(attrId);
		sceClibMemcpy_safe(&buf[*offset], &word, sizeof(word));
		word = sceNetHtons(sizeof(value));
		sceClibMemcpy_safe(&buf[*offset + 2], &word, sizeof(word));
		value = sceNetHtonl(value);
		sceClibMemcpy_safe(&buf[*offset + NP_MATCHING2_SIG_ATTR_HEADER_SIZE], &value,
			sizeof(value));
	}
	*offset += NP_MATCHING2_SIG_ATTR_HEADER_SIZE + sizeof(value);
	return 0;
}

static int npMatching2SigPutAttrU16(SceUInt8 *buf, SceSize size, SceSize *offset,
	SceUInt16 attrId, SceUInt16 value)
{
	if (buf != NULL) {
		SceUInt16 word;

		if (size < *offset + NP_MATCHING2_SIG_ATTR_HEADER_SIZE + sizeof(value))
			return SCE_NP_MATCHING2_SIGNALING_ERROR_PARSER_CREATE_FAILED;
		word = sceNetHtons(attrId);
		sceClibMemcpy_safe(&buf[*offset], &word, sizeof(word));
		word = sceNetHtons(sizeof(value));
		sceClibMemcpy_safe(&buf[*offset + 2], &word, sizeof(word));
		value = sceNetHtons(value);
		sceClibMemcpy_safe(&buf[*offset + NP_MATCHING2_SIG_ATTR_HEADER_SIZE], &value,
			sizeof(value));
	}
	*offset += NP_MATCHING2_SIG_ATTR_HEADER_SIZE + sizeof(value);
	return 0;
}

/* the value is copied as it is; no value reserves the room for a container's length */
static int npMatching2SigPutAttr(SceUInt8 *buf, SceSize size, SceSize *offset,
	SceUInt16 attrId, const void *value, SceUInt16 len)
{
	if (buf != NULL) {
		SceUInt16 word;

		if (size < *offset + len + NP_MATCHING2_SIG_ATTR_HEADER_SIZE)
			return SCE_NP_MATCHING2_SIGNALING_ERROR_PARSER_CREATE_FAILED;
		word = sceNetHtons(attrId);
		sceClibMemcpy_safe(&buf[*offset], &word, sizeof(word));
		word = sceNetHtons(len);
		sceClibMemcpy_safe(&buf[*offset + 2], &word, sizeof(word));
		if (value != NULL)
			sceClibMemcpy_safe(&buf[*offset + NP_MATCHING2_SIG_ATTR_HEADER_SIZE], value,
				len);
	}
	*offset += len + NP_MATCHING2_SIG_ATTR_HEADER_SIZE;
	return 0;
}

int npMatching2SigEncodePeerMsg(SceUInt8 *buf, SceSize size, SceUInt32 msgType,
	const NpSigPeerPayload *payload, SceInt32 *seqIdOut, SceSize *sizeOut)
{
	SceSize offset = 0;
	SceSize candStart;
	const NpSigCandidate *cand;
	SceUInt32 seqId;
	int ret;

	ret = npMatching2SigPutAttrU32(buf, size, &offset, NP_MATCHING2_SIG_ATTR_MSG_TYPE, msgType);
	if (ret < 0)
		return ret;
	if (s_lastSeqId == NP_MATCHING2_SIG_SEQ_ID_MAX)
		s_lastSeqId = 1;
	else
		++s_lastSeqId;
	seqId = s_lastSeqId | NP_MATCHING2_SIG_SEQ_ID_FLAG;
	ret = npMatching2SigPutAttrU32(buf, size, &offset, NP_MATCHING2_SIG_ATTR_SEQ_ID, seqId);
	if (ret < 0)
		return ret;
	ret = npMatching2SigPutAttrU16(buf, size, &offset, NP_MATCHING2_SIG_ATTR_SESSION_ID1,
		payload->sessionId1);
	if (ret < 0)
		return ret;
	ret = npMatching2SigPutAttrU16(buf, size, &offset, NP_MATCHING2_SIG_ATTR_SESSION_ID2,
		payload->sessionId2);
	if (ret < 0)
		return ret;
	if (msgType == NP_MATCHING2_SIG_PEER_MSG_OFFER || msgType == NP_MATCHING2_SIG_PEER_MSG_SELECT) {
		ret = npMatching2SigPutAttr(buf, size, &offset, NP_MATCHING2_SIG_ATTR_KEY, payload->key,
			sizeof(payload->key));
		if (ret < 0)
			return ret;
	}
	if (msgType == NP_MATCHING2_SIG_PEER_MSG_OFFER) {
		ret = npMatching2SigPutAttrU16(buf, size, &offset, NP_MATCHING2_SIG_ATTR_NAT_STATUS,
			payload->natStatus);
		if (ret < 0)
			return ret;
	}
	if (msgType == NP_MATCHING2_SIG_PEER_MSG_OFFER || msgType == NP_MATCHING2_SIG_PEER_MSG_SELECT) {
		for (cand = payload->candidates; cand != NULL; cand = cand->next) {
			/* a container: its length is filled in once its attributes are written */
			candStart = offset;
			ret = npMatching2SigPutAttr(buf, size, &offset, NP_MATCHING2_SIG_ATTR_CANDIDATE,
				NULL, 0);
			if (ret < 0)
				return ret;
			ret = npMatching2SigPutAttrU32(buf, size, &offset,
				NP_MATCHING2_SIG_ATTR_CAND_TYPE, cand->type);
			if (ret < 0)
				return ret;
			ret = npMatching2SigPutAttr(buf, size, &offset, NP_MATCHING2_SIG_ATTR_CAND_ADDR,
				&cand->addr, sizeof(cand->addr));
			if (ret < 0)
				return ret;
			ret = npMatching2SigPutAttr(buf, size, &offset, NP_MATCHING2_SIG_ATTR_CAND_PORT,
				&cand->port, sizeof(cand->port));
			if (ret < 0)
				return ret;
			if (msgType == NP_MATCHING2_SIG_PEER_MSG_SELECT) {
				ret = npMatching2SigPutAttr(buf, size, &offset,
					NP_MATCHING2_SIG_ATTR_CAND_MAPPED_ADDR, &cand->mappedAddr,
					sizeof(cand->mappedAddr));
				if (ret < 0)
					return ret;
				ret = npMatching2SigPutAttr(buf, size, &offset,
					NP_MATCHING2_SIG_ATTR_CAND_MAPPED_PORT, &cand->mappedPort,
					sizeof(cand->mappedPort));
				if (ret < 0)
					return ret;
			}
			ret = npMatching2SigPutAttr(buf, size, &candStart,
				NP_MATCHING2_SIG_ATTR_CANDIDATE, NULL,
				offset - candStart - NP_MATCHING2_SIG_ATTR_HEADER_SIZE);
			if (ret < 0)
				return ret;
		}
	}
	if (seqIdOut != NULL)
		*seqIdOut = seqId;
	if (sizeOut != NULL)
		*sizeOut = offset;
	return 0;
}

/* to a peer in one of our rooms, as a unicast room message */
int npMatching2SigSendPeerMsg(NpSigConn *conn, SceUInt32 msgType, const NpSigPeerPayload *payload)
{
	SceNpMatching2ContextId ctxId;
	SceNpMatching2RoomMemberId memberId;
	SceSize size;
	SceNpMatching2RequestId reqId;
	SceNpMatching2RoomId roomId;
	SceNpMatching2SendRoomMessageRequest req;
	int ret;

	ret = npMatching2SigFindRoomMember(npMatching2SigGetGlobal(), &conn->localNpId,
		&conn->peerNpId, &ctxId, &roomId, &memberId, 0);
	if (ret >= 0) {
		ret = npMatching2SigEncodePeerMsg(NULL, 0, msgType, payload, NULL, &size);
		if (ret >= 0) {
			SceUInt8 *buf = (SceUInt8 *)npMatching2Malloc(size);
			if (buf != NULL) {
				ret = npMatching2SigEncodePeerMsg(buf, size, msgType, payload,
					&conn->impsSeqId, NULL);
				if (ret >= 0) {
					sceClibMemset(&req, 0, sizeof(req));
					req.roomId = roomId;
					req.castType = SCE_NP_MATCHING2_CASTTYPE_UNICAST;
					req.dst.unicastTarget = memberId;
					req.msg = buf;
					req.msgLen = size;
					ret = npMatching2SignalingSendRoomMessage(ctxId, &req, NULL,
						&reqId);
				}
			} else {
				ret = SCE_NP_MATCHING2_SIGNALING_ERROR_OUT_OF_MEMORY;
			}
			if (buf != NULL)
				npMatching2Free(buf);
		}
	}
	return ret;
}

static inline int npMatching2SigEncodeNetInfoReq(SceUInt8 *buf, SceSize size, SceUInt32 reqId,
	SceSize *sizeOut)
{
	SceSize offset = 0;
	int ret;

	ret = npMatching2SigPutAttrU32(buf, size, &offset, NP_MATCHING2_SIG_ATTR_MSG_TYPE,
		NP_MATCHING2_SIG_PEER_MSG_NET_INFO_REQ);
	if (ret < 0)
		return ret;
	ret = npMatching2SigPutAttrU32(buf, size, &offset, NP_MATCHING2_SIG_ATTR_REQ_ID, reqId);
	if (ret < 0)
		return ret;
	if (sizeOut != NULL)
		*sizeOut = offset;
	return 0;
}

/* asks the member for its addresses; the answer arrives as a room message */
int npMatching2SigGetPeerNetInfo(SceNpMatching2ContextId ctxId, SceNpMatching2RoomId roomId,
	SceNpMatching2RoomMemberId memberId, SceNpMatching2SignalingRequestId *reqIdOut)
{
	struct NpMatching2SigGlobal *g = npMatching2SigGetGlobal();
	SceNpMatching2RequestId msgReqId;
	SceUInt32 reqId;
	struct NpMatching2SigCtx *ctx = NULL;
	SceSize size;
	SceNpMatching2SendRoomMessageRequest msgReq;
	NpSigReq *req;
	int ret;

	ret = npMatching2SigLookupContext(g, ctxId, &ctx);
	if (ret >= 0) {
		req = (NpSigReq *)npMatching2Malloc(sizeof(*req));
		if (req == NULL) {
			ret = SCE_NP_MATCHING2_SIGNALING_ERROR_OUT_OF_MEMORY;
		} else {
			sceClibMemset(req, 0, sizeof(*req));
			req->ctxId = ctx->ctxId;
			ret = _sce_net_i5_signaling_add_new_req(g, req, NP_MATCHING2_SIG_REQ_PEER_NET_INFO, &reqId);
			if (ret >= 0) {
				ret = npMatching2SigEncodeNetInfoReq(NULL, 0, 0, &size);
				if (ret >= 0) {
					SceUInt8 *buf = (SceUInt8 *)npMatching2Malloc(size);
					if (buf != NULL) {
						ret = npMatching2SigEncodeNetInfoReq(buf, size, reqId, NULL);
						if (ret >= 0) {
							sceClibMemset(&msgReq, 0, sizeof(msgReq));
							msgReq.roomId = roomId;
							msgReq.castType = SCE_NP_MATCHING2_CASTTYPE_UNICAST;
							msgReq.dst.unicastTarget = memberId;
							msgReq.msg = buf;
							msgReq.msgLen = size;
							ret = npMatching2SignalingSendRoomMessage(ctxId, &msgReq,
								NULL, &msgReqId);
							if (ret >= 0)
								*reqIdOut = reqId;
							else
								npMatching2SigReqRemoveById(g, reqId);
						} else {
							npMatching2SigReqRemoveById(g, reqId);
						}
					} else {
						ret = SCE_NP_MATCHING2_SIGNALING_ERROR_OUT_OF_MEMORY;
						npMatching2SigReqRemoveById(g, reqId);
					}
					if (buf != NULL)
						npMatching2Free(buf);
				} else {
					npMatching2SigReqRemoveById(g, reqId);
				}
				goto out;
			}
		}
		if (req != NULL)
			npMatching2Free(req);
	}
out:
	if (ctx != NULL)
		_sce_net_i5_signaling_release_ctx(g, ctx);
	return ret;
}
/*
 * the attribute readers search from the offset for the attribute; the number readers leave the
 * offset at the attribute's length plus its header, not past it
 */
static int npMatching2SigGetAttrU32(const SceUInt8 *buf, SceSize size, SceSize *offset,
	SceUInt16 attrId, SceUInt32 *value)
{
	SceUInt16 id;
	SceUInt16 len;
	SceUInt32 word;

	while (*offset < size) {
		if (size < *offset + NP_MATCHING2_SIG_ATTR_HEADER_SIZE)
			break;
		sceClibMemcpy_safe(&id, &buf[*offset], sizeof(id));
		sceClibMemcpy_safe(&len, &buf[*offset + 2], sizeof(len));
		id = sceNetNtohs(id);
		len = sceNetNtohs(len);
		if (size < *offset + len + NP_MATCHING2_SIG_ATTR_HEADER_SIZE)
			break;
		if (id == attrId) {
			if (value != NULL) {
				if (len != sizeof(*value))
					return SCE_NP_MATCHING2_SIGNALING_ERROR_PARSER_FAILED;
				sceClibMemcpy_safe(&word, &buf[*offset + NP_MATCHING2_SIG_ATTR_HEADER_SIZE],
					sizeof(word));
				*value = sceNetNtohl(word);
			}
			*offset = len + NP_MATCHING2_SIG_ATTR_HEADER_SIZE;
			return 0;
		}
		*offset += len + NP_MATCHING2_SIG_ATTR_HEADER_SIZE;
	}
	return SCE_NP_MATCHING2_SIGNALING_ERROR_PARSER_FAILED;
}

static int npMatching2SigGetAttrU16(const SceUInt8 *buf, SceSize size, SceSize *offset,
	SceUInt16 attrId, SceUInt16 *value)
{
	SceUInt16 id;
	SceUInt16 len;
	SceUInt16 word;

	while (*offset < size) {
		if (size < *offset + NP_MATCHING2_SIG_ATTR_HEADER_SIZE)
			break;
		sceClibMemcpy_safe(&id, &buf[*offset], sizeof(id));
		sceClibMemcpy_safe(&len, &buf[*offset + 2], sizeof(len));
		id = sceNetNtohs(id);
		len = sceNetNtohs(len);
		if (size < *offset + len + NP_MATCHING2_SIG_ATTR_HEADER_SIZE)
			break;
		if (id == attrId) {
			if (value != NULL) {
				if (len != sizeof(*value))
					return SCE_NP_MATCHING2_SIGNALING_ERROR_PARSER_FAILED;
				sceClibMemcpy_safe(&word, &buf[*offset + NP_MATCHING2_SIG_ATTR_HEADER_SIZE],
					sizeof(word));
				*value = sceNetNtohs(word);
			}
			*offset = len + NP_MATCHING2_SIG_ATTR_HEADER_SIZE;
			return 0;
		}
		*offset += len + NP_MATCHING2_SIG_ATTR_HEADER_SIZE;
	}
	return SCE_NP_MATCHING2_SIGNALING_ERROR_PARSER_FAILED;
}

/* copies a value of exactly that length, or hands back where the value is and its length */
static int npMatching2SigGetAttr(const SceUInt8 *buf, SceSize size, SceSize *offset,
	SceUInt16 attrId, void *value, SceSize valueLen, const SceUInt8 **dataOut, SceSize *lenOut)
{
	SceUInt16 id;
	SceUInt16 len;

	while (*offset < size) {
		if (size < *offset + NP_MATCHING2_SIG_ATTR_HEADER_SIZE)
			break;
		sceClibMemcpy_safe(&id, &buf[*offset], sizeof(id));
		sceClibMemcpy_safe(&len, &buf[*offset + 2], sizeof(len));
		id = sceNetNtohs(id);
		len = sceNetNtohs(len);
		if (size < *offset + len + NP_MATCHING2_SIG_ATTR_HEADER_SIZE)
			break;
		if (id == attrId) {
			if (value != NULL) {
				if (len != valueLen)
					return SCE_NP_MATCHING2_SIGNALING_ERROR_PARSER_FAILED;
				sceClibMemcpy_safe(value, &buf[*offset + NP_MATCHING2_SIG_ATTR_HEADER_SIZE],
					len);
			}
			if (dataOut != NULL)
				*dataOut = &buf[*offset + NP_MATCHING2_SIG_ATTR_HEADER_SIZE];
			if (lenOut != NULL)
				*lenOut = len;
			*offset += len + NP_MATCHING2_SIG_ATTR_HEADER_SIZE;
			return 0;
		}
		*offset += len + NP_MATCHING2_SIG_ATTR_HEADER_SIZE;
	}
	return SCE_NP_MATCHING2_SIGNALING_ERROR_PARSER_FAILED;
}

/* a peer message into the payload and the event-queue message type it posts */
static int npMatching2SigDecodePeerMsg(const SceUInt8 *buf, SceSize size,
	NpSigPeerPayload *payload, SceUInt32 *msgType, SceUInt32 *seqId)
{
	SceUInt32 peerMsgType;
	SceSize offset = 0;
	SceSize candOffset = 0;
	const SceUInt8 *candBuf;
	SceSize candSize;
	NpSigCandidate *head = NULL;
	NpSigCandidate *tail = NULL;
	NpSigCandidate *cand;
	NpSigCandidate *next;
	int ret;

	ret = npMatching2SigGetAttrU32(buf, size, &offset, NP_MATCHING2_SIG_ATTR_MSG_TYPE,
		&peerMsgType);
	if (ret < 0)
		goto fail;
	if (peerMsgType == NP_MATCHING2_SIG_PEER_MSG_OFFER) {
		*msgType = NP_SIG_MSG_PEER_OFFER;
	} else if (peerMsgType == NP_MATCHING2_SIG_PEER_MSG_SELECT) {
		*msgType = NP_SIG_MSG_PEER_SELECT;
	} else if (peerMsgType == NP_MATCHING2_SIG_PEER_MSG_TERMINATE) {
		*msgType = NP_SIG_MSG_PEER_TERM;
	} else if (peerMsgType == NP_MATCHING2_SIG_PEER_MSG_ACTIVATED) {
		*msgType = NP_SIG_MSG_PEER_ACTIVATED;
	} else if (peerMsgType == NP_MATCHING2_SIG_PEER_MSG_DEACTIVATED) {
		*msgType = NP_SIG_MSG_PEER_DEACTIVATED;
	} else {
		ret = SCE_NP_MATCHING2_SIGNALING_ERROR_PARSER_FAILED;
		goto fail;
	}
	offset = 0;
	ret = npMatching2SigGetAttrU32(buf, size, &offset, NP_MATCHING2_SIG_ATTR_SEQ_ID, seqId);
	if (ret < 0)
		goto fail;
	offset = 0;
	ret = npMatching2SigGetAttrU16(buf, size, &offset, NP_MATCHING2_SIG_ATTR_SESSION_ID1,
		&payload->sessionId1);
	if (ret < 0)
		goto fail;
	offset = 0;
	ret = npMatching2SigGetAttrU16(buf, size, &offset, NP_MATCHING2_SIG_ATTR_SESSION_ID2,
		&payload->sessionId2);
	if (ret < 0)
		goto fail;
	if (*msgType == NP_SIG_MSG_PEER_OFFER || *msgType == NP_SIG_MSG_PEER_SELECT) {
		offset = 0;
		ret = npMatching2SigGetAttr(buf, size, &offset, NP_MATCHING2_SIG_ATTR_KEY, payload->key,
			sizeof(payload->key), NULL, NULL);
		if (ret < 0)
			goto fail;
	}
	if (*msgType == NP_SIG_MSG_PEER_OFFER) {
		offset = 0;
		if (npMatching2SigGetAttrU16(buf, size, &offset, NP_MATCHING2_SIG_ATTR_NAT_STATUS,
			&payload->natStatus) < 0)
			payload->natStatus = 0;
	}
	if (*msgType == NP_SIG_MSG_PEER_OFFER || *msgType == NP_SIG_MSG_PEER_SELECT) {
		offset = 0;
		for (;;) {
			ret = npMatching2SigGetAttr(buf, size, &offset, NP_MATCHING2_SIG_ATTR_CANDIDATE,
				NULL, 0, &candBuf, &candSize);
			if (ret < 0)
				break;
			cand = (NpSigCandidate *)npMatching2Malloc(sizeof(*cand));
			if (cand == NULL) {
				ret = SCE_NP_MATCHING2_SIGNALING_ERROR_OUT_OF_MEMORY;
				goto fail_cand;
			}
			sceClibMemset(cand, 0, sizeof(*cand));
			candOffset = 0;
			ret = npMatching2SigGetAttrU32(candBuf, candSize, &candOffset,
				NP_MATCHING2_SIG_ATTR_CAND_TYPE, &cand->type);
			if (ret < 0)
				goto fail_cand;
			candOffset = 0;
			ret = npMatching2SigGetAttr(candBuf, candSize, &candOffset,
				NP_MATCHING2_SIG_ATTR_CAND_ADDR, &cand->addr, sizeof(cand->addr), NULL, NULL);
			if (ret < 0)
				goto fail_cand;
			candOffset = 0;
			ret = npMatching2SigGetAttr(candBuf, candSize, &candOffset,
				NP_MATCHING2_SIG_ATTR_CAND_PORT, &cand->port, sizeof(cand->port), NULL, NULL);
			if (ret < 0)
				goto fail_cand;
			if (*msgType == NP_SIG_MSG_PEER_SELECT) {
				candOffset = 0;
				ret = npMatching2SigGetAttr(candBuf, candSize, &candOffset,
					NP_MATCHING2_SIG_ATTR_CAND_MAPPED_ADDR, &cand->mappedAddr,
					sizeof(cand->mappedAddr), NULL, NULL);
				if (ret < 0)
					goto fail_cand;
				candOffset = 0;
				ret = npMatching2SigGetAttr(candBuf, candSize, &candOffset,
					NP_MATCHING2_SIG_ATTR_CAND_MAPPED_PORT, &cand->mappedPort,
					sizeof(cand->mappedPort), NULL, NULL);
				if (ret < 0)
					goto fail_cand;
			}
			if (head != NULL)
				tail->next = cand;
			else
				head = cand;
			tail = cand;
		}
		/* an offer or a selection without a candidate is malformed */
		if (head == NULL)
			goto fail;
	}
	payload->candidates = head;
	return 0;

fail_cand:
	if (cand != NULL)
		npMatching2Free(cand);
fail:
	while (head != NULL) {
		next = head->next;
		npMatching2Free(head);
		head = next;
	}
	return ret;
}

/* the answer to a peer message: its sequence id and a result the peer does not get to see */
static inline int npMatching2SigEncodeAck(SceUInt8 *buf, SceSize size, SceUInt32 seqId,
	SceUInt8 result, SceSize *sizeOut)
{
	SceSize offset = 0;
	int ret;

	ret = npMatching2SigPutAttrU32(buf, size, &offset, NP_MATCHING2_SIG_ATTR_MSG_TYPE,
		NP_MATCHING2_SIG_PEER_MSG_ACK);
	if (ret < 0)
		return ret;
	ret = npMatching2SigPutAttrU32(buf, size, &offset, NP_MATCHING2_SIG_ATTR_SEQ_ID, seqId);
	if (ret < 0)
		return ret;
	ret = npMatching2SigPutAttrU32(buf, size, &offset, NP_MATCHING2_SIG_ATTR_RESULT, result);
	if (ret < 0)
		return ret;
	if (sizeOut != NULL)
		*sizeOut = offset;
	return 0;
}

static inline void npMatching2SigSendToMember(const struct NpMatching2SigCtx *ctx,
	const struct NpMatching2SigRoom *room, const struct NpMatching2SigRoomMember *member,
	const SceUInt8 *buf, SceSize size)
{
	SceNpMatching2SendRoomMessageRequest req;
	SceNpMatching2RequestId reqId;

	sceClibMemset(&req, 0, sizeof(req));
	req.roomId = room->roomId;
	req.castType = SCE_NP_MATCHING2_CASTTYPE_UNICAST;
	req.dst.unicastTarget = member->memberId;
	req.msg = buf;
	req.msgLen = size;
	npMatching2SignalingSendRoomMessage(ctx->contextId, &req, NULL, &reqId);
}

/* the connection a peer message is for, found or (for a new offer) made */
static inline int npMatching2SigPeerMsgConn(struct NpMatching2SigGlobal *g,
	const struct NpMatching2SigCtx *ctx, const struct NpMatching2SigRoomMember *member,
	SceUInt32 msgType, const NpSigPeerPayload *payload, NpSigConn **connOut)
{
	struct NpMatching2SigMsg msg;
	int ret;

	switch (msgType) {
	case NP_SIG_MSG_PEER_OFFER:
		if (payload->sessionId2 == 0) {
			/* a new offer: a connection left from an earlier session goes stale */
			for (;;) {
				ret = _sce_net_i5_signaling_create_conn(g, &ctx->npId, &member->npId, connOut);
				if (ret < 0)
					return ret;
				if ((*connOut)->peerSessionId == 0 ||
				    (*connOut)->peerSessionId == payload->sessionId1)
					break;
				int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
				(*connOut)->flags |= NP_SIG_CONN_FLAG_STALE;
				if (locked == 0)
					sceKernelUnlockLwMutex(&g->lock, 1);
				sceClibMemset(&msg, 0, sizeof(msg));
				msg.type = NP_SIG_MSG_CONN_STALE;
				msg.subject = (*connOut)->connId;
				ret = npMatching2SigSendPipeMsg(msg);
				if (ret < 0)
					return ret;
				_sce_net_i5_signaling_release_conn(g, *connOut);
				*connOut = NULL;
			}
		} else {
			ret = _sce_net_i5_signaling_get_conn_by_npid(g, &ctx->npId, &member->npId, connOut);
			if (ret < 0)
				return ret;
			if (((*connOut)->peerSessionId != 0 &&
			     (*connOut)->peerSessionId != payload->sessionId1) ||
			    (*connOut)->localSessionId != payload->sessionId2)
				return SCE_NP_MATCHING2_SIGNALING_ERROR_CONN_NOT_FOUND;
		}
		break;
	case NP_SIG_MSG_PEER_SELECT:
	case NP_SIG_MSG_PEER_TERM:
	case NP_SIG_MSG_PEER_ACTIVATED:
	case NP_SIG_MSG_PEER_DEACTIVATED:
		ret = _sce_net_i5_signaling_get_conn_by_npid(g, &ctx->npId, &member->npId, connOut);
		if (ret < 0)
			return ret;
		if ((*connOut)->peerSessionId != payload->sessionId1 ||
		    (*connOut)->localSessionId != payload->sessionId2)
			return SCE_NP_MATCHING2_SIGNALING_ERROR_CONN_NOT_FOUND;
		break;
	}
	return 0;
}

/* a peer message from a room member: acknowledge it and queue it for the main thread */
static void npMatching2SigHandlePeerMsg(struct NpMatching2SigGlobal *g,
	const struct NpMatching2SigCtx *ctx, const struct NpMatching2SigRoom *room,
	const struct NpMatching2SigRoomMember *member, const SceUInt8 *data, SceSize dataSize)
{
	SceUInt32 msgType = 0;
	SceUInt32 seqId = 0;
	NpSigConn *conn = NULL;
	SceSize size;
	SceUInt8 *buf = NULL;
	struct NpMatching2SigMsg msg;
	int ret;
	NpSigPeerPayload *payload = (NpSigPeerPayload *)npMatching2Malloc(sizeof(*payload));

	if (payload == NULL) {
		ret = SCE_NP_MATCHING2_SIGNALING_ERROR_OUT_OF_MEMORY;
	} else {
		sceClibMemset(payload, 0, sizeof(*payload));
		ret = npMatching2SigDecodePeerMsg(data, dataSize, payload, &msgType, &seqId);
		if (ret >= 0)
			ret = npMatching2SigPeerMsgConn(g, ctx, member, msgType, payload, &conn);
	}
	if (ret >= 0) {
		ret = npMatching2SigEncodeAck(NULL, 0, seqId, 0, &size);
		if (ret >= 0) {
			buf = (SceUInt8 *)npMatching2Malloc(size);
			if (buf != NULL && npMatching2SigEncodeAck(buf, size, seqId, 0, NULL) >= 0) {
				npMatching2SigSendToMember(ctx, room, member, buf, size);
				npMatching2Free(buf);
				buf = NULL;
				sceClibMemset(&msg, 0, sizeof(msg));
				msg.type = msgType;
				msg.subject = conn->connId;
				msg.data[0] = (SceUInt32)payload;
				if (npMatching2SigSendPipeMsg(msg) >= 0) {
					_sce_net_i5_signaling_release_conn(g, conn);
					return;
				}
			}
		}
	}
	if (ret < 0) {
		/* the measuring's result replaces the failure, so the answer always says 0 */
		ret = npMatching2SigEncodeAck(NULL, 0, seqId, (SceUInt8)ret, &size);
		if (ret >= 0) {
			buf = (SceUInt8 *)npMatching2Malloc(size);
			if (buf != NULL &&
			    npMatching2SigEncodeAck(buf, size, seqId, (SceUInt8)ret, NULL) >= 0)
				npMatching2SigSendToMember(ctx, room, member, buf, size);
		}
	}
	if (buf != NULL)
		npMatching2Free(buf);
	if (conn != NULL)
		_sce_net_i5_signaling_release_conn(g, conn);
	if (payload != NULL) {
		if (payload->candidates != NULL)
			_sce_net_i5_signaling_free_clist(payload->candidates);
		npMatching2Free(payload);
	}
}

/* our addresses, the answer to a peer's net info request */
static int npMatching2SigEncodeNetInfoReply(const SceNpMatching2SignalingNetInfo *netinfo,
	SceUInt8 *buf, SceSize size, SceSize *sizeOut, SceUInt32 reqId)
{
	SceSize offset = 0;
	int ret;

	ret = npMatching2SigPutAttrU32(buf, size, &offset, NP_MATCHING2_SIG_ATTR_MSG_TYPE,
		NP_MATCHING2_SIG_PEER_MSG_NET_INFO_REPLY);
	if (ret < 0)
		return ret;
	ret = npMatching2SigPutAttr(buf, size, &offset, NP_MATCHING2_SIG_ATTR_LOCAL_ADDR,
		&netinfo->localAddr, sizeof(netinfo->localAddr));
	if (ret < 0)
		return ret;
	ret = npMatching2SigPutAttr(buf, size, &offset, NP_MATCHING2_SIG_ATTR_MAPPED_ADDR,
		&netinfo->mappedAddr, sizeof(netinfo->mappedAddr));
	if (ret < 0)
		return ret;
	ret = npMatching2SigPutAttrU32(buf, size, &offset, NP_MATCHING2_SIG_ATTR_UPNP_STATUS,
		NP_MATCHING2_SIG_UPNP_STATUS_INVALID);
	if (ret < 0)
		return ret;
	ret = npMatching2SigPutAttrU32(buf, size, &offset, NP_MATCHING2_SIG_ATTR_NAT_TYPE,
		netinfo->natStatus);
	if (ret < 0)
		return ret;
	ret = npMatching2SigPutAttrU32(buf, size, &offset, NP_MATCHING2_SIG_ATTR_NPPORT_STATUS, 0);
	if (ret < 0)
		return ret;
	ret = npMatching2SigPutAttrU16(buf, size, &offset, NP_MATCHING2_SIG_ATTR_NPPORT, 0);
	if (ret < 0)
		return ret;
	ret = npMatching2SigPutAttrU32(buf, size, &offset, NP_MATCHING2_SIG_ATTR_REQ_ID, reqId);
	if (ret < 0)
		return ret;
	if (sizeOut != NULL)
		*sizeOut = offset;
	return 0;
}

/* a peer's answer to one of our peer messages: queued for the main thread by its sequence id */
static inline void npMatching2SigHandleAckMsg(const SceUInt8 *data, SceSize dataSize)
{
	SceSize offset;
	SceUInt32 peerMsgType;
	SceUInt32 seqId;
	SceUInt32 result;
	struct NpMatching2SigMsg msg;

	offset = 0;
	if (npMatching2SigGetAttrU32(data, dataSize, &offset, NP_MATCHING2_SIG_ATTR_MSG_TYPE,
		&peerMsgType) < 0)
		return;
	if (peerMsgType != NP_MATCHING2_SIG_PEER_MSG_ACK)
		return;
	offset = 0;
	if (npMatching2SigGetAttrU32(data, dataSize, &offset, NP_MATCHING2_SIG_ATTR_SEQ_ID,
		&seqId) < 0)
		return;
	offset = 0;
	if (npMatching2SigGetAttrU32(data, dataSize, &offset, NP_MATCHING2_SIG_ATTR_RESULT,
		&result) < 0)
		return;
	sceClibMemset(&msg, 0, sizeof(msg));
	if (result != 0) {
		msg.type = NP_SIG_MSG_IMPS_ERR;
		msg.data[0] = result | NP_MATCHING2_SIG_PEER_ERROR_BASE;
	} else {
		msg.type = NP_SIG_MSG_IMPS_ACK;
	}
	msg.subject = seqId;
	npMatching2SigSendPipeMsg(msg);
}

/* a member asks for our addresses */
static inline void npMatching2SigHandleNetInfoReq(const struct NpMatching2SigCtx *ctx,
	const struct NpMatching2SigRoom *room, const struct NpMatching2SigRoomMember *member,
	const SceUInt8 *data, SceSize dataSize)
{
	SceUInt32 reqId;
	SceSize offset = 0;
	SceSize size;
	SceNpMatching2SignalingNetInfo netinfo;

	if (npMatching2SigGetAttrU32(data, dataSize, &offset, NP_MATCHING2_SIG_ATTR_REQ_ID,
		&reqId) < 0)
		return;
	sceClibMemset(&netinfo, 0, sizeof(netinfo));
	netinfo.size = sizeof(netinfo);
	if (npMatching2SigGetLocalNetInfo(&netinfo) < 0)
		return;
	if (npMatching2SigEncodeNetInfoReply(&netinfo, NULL, 0, &size, 0) < 0)
		return;
	SceUInt8 *buf = (SceUInt8 *)npMatching2Malloc(size);
	if (buf != NULL && npMatching2SigEncodeNetInfoReply(&netinfo, buf, size, NULL, reqId) >= 0)
		npMatching2SigSendToMember(ctx, room, member, buf, size);
	if (buf != NULL)
		npMatching2Free(buf);
}

/* a member's answer to our net info request: kept until the title asks for the result */
static inline void npMatching2SigHandleNetInfoReply(struct NpMatching2SigGlobal *g,
	const struct NpMatching2SigCtx *ctx, const struct NpMatching2SigRoom *room,
	const struct NpMatching2SigRoomMember *member, const SceUInt8 *data, SceSize dataSize)
{
	SceUInt32 reqId;
	NpSigReq *req = NULL;
	SceSize offset;
	SceUInt32 peerMsgType;
	NpSigNetInfoResult *res = (NpSigNetInfoResult *)npMatching2Malloc(sizeof(*res));

	if (res == NULL)
		return;
	sceClibMemset(res, 0, sizeof(*res));
	offset = 0;
	if (npMatching2SigGetAttrU32(data, dataSize, &offset, NP_MATCHING2_SIG_ATTR_MSG_TYPE,
		&peerMsgType) >= 0 &&
	    peerMsgType == NP_MATCHING2_SIG_PEER_MSG_NET_INFO_REPLY &&
	    (offset = 0, npMatching2SigGetAttr(data, dataSize, &offset,
		NP_MATCHING2_SIG_ATTR_LOCAL_ADDR, &res->localAddr, sizeof(res->localAddr), NULL,
		NULL) >= 0) &&
	    (offset = 0, npMatching2SigGetAttr(data, dataSize, &offset,
		NP_MATCHING2_SIG_ATTR_MAPPED_ADDR, &res->mappedAddr, sizeof(res->mappedAddr), NULL,
		NULL) >= 0) &&
	    (offset = 0, npMatching2SigGetAttrU32(data, dataSize, &offset,
		NP_MATCHING2_SIG_ATTR_NAT_TYPE, (SceUInt32 *)&res->natStatus) >= 0) &&
	    (offset = 0, npMatching2SigGetAttrU32(data, dataSize, &offset,
		NP_MATCHING2_SIG_ATTR_REQ_ID, &reqId) >= 0)) {
		if (_sce_net_i5_signaling_get_req(g, reqId, &req) >= 0) {
			res->ctxId = ctx->ctxId;
			res->reqId = reqId;
			_sce_net_i5_signaling_add_netinfo_result(g, res);
			npMatching2PostSignalingEvent(ctx->contextId, room->roomId, member->memberId,
				SCE_NP_MATCHING2_SIGNALING_EVENT_NETINFO_RESULT, 0);
			_sce_net_i5_signaling_release_req(g, req);
			npMatching2SigReqRemoveById(g, reqId);
		} else {
			npMatching2Free(res);
		}
	} else {
		npMatching2Free(res);
	}
}

/* signaling's messages to us arrive as room messages from the members */
void _sce_net_i5_signaling_matching2_room_msg_handler(SceNpMatching2ContextId ctxId, SceNpMatching2RoomId roomId,
	SceNpMatching2RoomMemberId srcMemberId, SceNpMatching2Event event, const void *data,
	void *arg)
{
	struct NpMatching2SigCtx *ctx = NULL;
	SceSize offset = 0;
	struct NpMatching2SigGlobal *g = npMatching2SigGetGlobal();
	SceUInt32 peerMsgType = 0;

	(void)arg;
	if (npMatching2SigLookupContext(g, ctxId, &ctx) < 0)
		return;
	int locked = sceKernelLockLwMutex(&g->lock, 1, NULL);
	struct NpMatching2SigRoom *room = npMatching2SigFindRoom(ctx, roomId);
	if (room != NULL) {
		int i;
		for (i = 0; i < room->memberSlotNum; ++i) {
			if (room->members[i].memberId == srcMemberId)
				break;
		}
		if (i != room->memberSlotNum && event == SCE_NP_MATCHING2_ROOM_MSG_EVENT_MESSAGE) {
			const SceNpMatching2RoomMessageInfo *info =
				(const SceNpMatching2RoomMessageInfo *)data;
			if (npMatching2SigGetAttrU32((const SceUInt8 *)info->msg, info->msgLen, &offset,
				NP_MATCHING2_SIG_ATTR_MSG_TYPE, &peerMsgType) >= 0) {
				const SceUInt8 *msg = (const SceUInt8 *)info->msg;
				SceSize msgLen = info->msgLen;
				switch (peerMsgType) {
				case NP_MATCHING2_SIG_PEER_MSG_OFFER:
				case NP_MATCHING2_SIG_PEER_MSG_SELECT:
				case NP_MATCHING2_SIG_PEER_MSG_TERMINATE:
				case NP_MATCHING2_SIG_PEER_MSG_ACTIVATED:
				case NP_MATCHING2_SIG_PEER_MSG_DEACTIVATED:
					npMatching2SigHandlePeerMsg(g, ctx, room, &room->members[i], msg,
						msgLen);
					break;
				case NP_MATCHING2_SIG_PEER_MSG_NET_INFO_REQ:
					npMatching2SigHandleNetInfoReq(ctx, room, &room->members[i], msg,
						msgLen);
					break;
				case NP_MATCHING2_SIG_PEER_MSG_ACK:
					npMatching2SigHandleAckMsg(msg, msgLen);
					break;
				case NP_MATCHING2_SIG_PEER_MSG_NET_INFO_REPLY:
					npMatching2SigHandleNetInfoReply(g, ctx, room, &room->members[i],
						msg, msgLen);
					break;
				}
			}
		}
	}
	if (locked == 0)
		sceKernelUnlockLwMutex(&g->lock, 1);
	if (ctx != NULL)
		_sce_net_i5_signaling_release_ctx(g, ctx);
}
