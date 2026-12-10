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

static struct NpMatching2SigGlobal s_global;

int SceNpMatching2_B096B7A9(SceUShort16 port)
{
	npMatching2SigSetPort(port);
	return 0;
}

int npMatching2SignalingInit(SceInt32 threadPriority, SceInt32 cpuAffinityMask)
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
		ret = npMatching2SigCoreInit(threadPriority, cpuAffinityMask,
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

int npMatching2SignalingTerm(void)
{
	int ret;

	if (s_initialized == 0)
		return SCE_NP_MATCHING2_SIGNALING_ERROR_NOT_INITIALIZED;

	npMatching2SigDetach();
	ret = npMatching2SigCoreTerm();
	if (ret >= 0) {
		npMatching2SigResetPort();
		s_initialized = 0;
	}
	return ret;
}

int npMatching2SignalingCreateContext(const SceNpId *npId, SceNpMatching2ContextId ctxId)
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

int npMatching2SignalingDestroyContext(SceNpMatching2ContextId ctxId)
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

STUB_FUNC(void, npMatching2SigHandleCoreMsg, (struct NpMatching2SigGlobal *g,
	struct NpMatching2SigMsg msg))

int npMatching2SigCoreInit(SceInt32 priority, SceInt32 affinity, SceSize stackSize)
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

	ret = netStunInit(NP_MATCHING2_SIG_STUN_POOL_SIZE, npMatching2SigRandU32);
	if (ret < 0)
		goto fail;

	sceNpCommonGetNpEnviroment(argp->npEnv);
	argp->threadPriority = priority;
	argp->cpuAffinityMask = affinity;

	sceClibMemset(&thrOpt, 0, 8);
	thrOpt.size = 8;
	SceUID mainThr = sceKernelCreateThread("SceNpMatching2SignalingMain",
		npMatching2SigMainThread, priority, stackSize, 0, affinity, &thrOpt);
	ret = mainThr;
	if (mainThr < 0)
		goto fail;
	argp->mainThreadId = mainThr;

	sceClibMemset(&thrOpt, 0, 8);
	thrOpt.size = 8;
	SceUID echoThr = sceKernelCreateThread("SceNpMatching2SignalingEcho",
		npMatching2SigEchoThread, priority, NP_MATCHING2_SIG_STACK_SIZE, 0, affinity,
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
	netStunTerm();
	SceNpCommon_48314C6E(&argp->calloutCtx);
	if (argp->eventPipeId >= 0) {
		sceKernelDeleteMsgPipe(argp->eventPipeId);
		argp->eventPipeId = 0;
	}
	sceKernelDeleteLwMutex(&argp->lock);
	return ret;
}

int npMatching2SigCoreTerm(void)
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

	NpSigCtx *ctx = s_global.ctxList;
	while (ctx != NULL) {
		NpSigCtx *next = ctx->next;
		npMatching2Free(ctx);
		ctx = next;
	}

	NpSigConn *conn = s_global.connList;
	while (conn != NULL) {
		NpSigConn *next = conn->next;
		if (conn->candidates != NULL)
			npMatching2SigFreeCandidateList(conn->candidates);
		if (conn->ctxRefs != NULL)
			npMatching2SigFreeCtxRefList(conn->ctxRefs);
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

	netStunTerm();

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

STUB_FUNC(int, npMatching2SigGetLocalNetInfo, (SceNpMatching2SignalingNetInfo *netinfo))
STUB_FUNC(int, npMatching2SigCancelPeerNetInfo, (SceNpMatching2ContextId ctxId,
	SceNpMatching2SignalingRequestId reqId))
STUB_FUNC(int, npMatching2SigGetPeerNetInfoResult, (SceNpMatching2ContextId ctxId,
	SceNpMatching2SignalingRequestId reqId, SceNpMatching2SignalingNetInfo *netinfo))

void npMatching2SignalingSetPingCallback(NpMatching2PingCallback callback)
{
	s_pingCallback = callback;
}

void npMatching2SigCalloutPoll(void *arg)
{
	struct NpMatching2SigMsg msg;
	SceSize sent;

	(void)arg;
	msg.type = NP_SIG_MSG_POLL_IMPS;
	sceKernelSendMsgPipe(s_global.eventPipeId, &msg, sizeof(msg), 1, &sent, NULL);
}

void npMatching2SigStunCallback(SceUInt32 stunCtxId, SceUInt32 reqArg, int event, void *data)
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

int npMatching2SigMainThread(SceSize args, void *argp)
{
	struct NpMatching2SigGlobal *g = *(struct NpMatching2SigGlobal **)argp;
	struct NpMatching2SigMsg msg;
	SceSize recvd;

	(void)args;
	while (sceKernelReceiveMsgPipe(g->eventPipeId, &msg, sizeof(msg), 1, &recvd, NULL) >= 0 &&
	       msg.type != NP_SIG_MSG_EXIT) {
		npMatching2SigHandleCoreMsg(g, msg);
		npMatching2SigHandleConnMsg(g, msg);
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
	handlers.roomMessageCallback = npMatching2SigRoomMessageCallback;
	return npMatching2SetSignalingHandlers(&handlers);
}

int npMatching2SigDetach(void)
{
	return npMatching2ClearSignalingHandlers();
}

STUB_FUNC(int, npMatching2SigCreateContext, (const SceNpId *npId,
	SceNpMatching2ContextId ctxId))
STUB_FUNC(int, npMatching2SigDestroyContext, (SceNpMatching2ContextId ctxId))
STUB_FUNC(int, npMatching2SigGetConnectionStatus, (SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomId roomId, SceNpMatching2RoomMemberId memberId, int *connStatus,
	SceNetInAddr *peerAddr, SceUShort16 *peerPort))
STUB_FUNC(int, npMatching2SigGetConnectionInfo, (SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomId roomId, SceNpMatching2RoomMemberId memberId, int code,
	SceNpMatching2SignalingConnectionInfo *info))
STUB_FUNC(int, npMatching2SigPing, (SceNpMatching2ContextId ctxId, SceNetInAddr addr,
	SceNetInPort_t port, SceNetInAddr mappedAddr, SceNetInPort_t mappedPort, void *arg,
	SceUInt32 *rtt))
STUB_FUNC(void, npMatching2SigRequestCallback, (SceNpMatching2ContextId ctxId,
	SceNpMatching2RequestId reqId, SceNpMatching2Event event, int errorCode, const void *data,
	void *arg))
STUB_FUNC(void, npMatching2SigRoomEventCallback, (SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomId roomId, SceNpMatching2Event event, const void *data, void *arg))

SceUInt32 npMatching2SigRandU32(void)
{
	unsigned int val = 0;

	SceNetInternal_689B9D7D(&val);
	return val;
}

void npMatching2SigFreeCtxRefList(NpSigCtxRef *head)
{
	while (head != NULL) {
		NpSigCtxRef *next = head->next;
		npMatching2Free(head);
		head = next;
	}
}

void npMatching2SigFreeCandidateList(NpSigCandidate *head)
{
	while (head != NULL) {
		NpSigCandidate *next = head->next;
		npMatching2Free(head);
		head = next;
	}
}

STUB_FUNC(int, npMatching2SigGetPeerNetInfo, (SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomId roomId, SceNpMatching2RoomMemberId memberId,
	SceNpMatching2SignalingRequestId *reqId))
STUB_FUNC(void, npMatching2SigRoomMessageCallback, (SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomId roomId, SceNpMatching2RoomMemberId srcMemberId,
	SceNpMatching2Event event, const void *data, void *arg))
