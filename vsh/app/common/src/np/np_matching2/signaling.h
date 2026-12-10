/*
 * SceNpMatching2: signaling's internals (file name ours). The library carries its own copy of
 * SceNpSignaling's core (thread, event queue, callouts, connections, echo) under its own names,
 * with a larger global block; the types the two copies share come from SceNpSignaling's header,
 * and the STUN client is SceNpSignaling's net_stun.c itself.
 */
#ifndef NP_MATCHING2_SIGNALING_H
#define NP_MATCHING2_SIGNALING_H

#include "np_matching2_internal.h"
#include "../np_signaling/np_signaling_internal.h"

/* the port signaling binds by default, and the one a few titles were given (0x81013a40) */
#define NP_MATCHING2_SIG_DEFAULT_PORT		9305
#define NP_MATCHING2_SIG_TITLE_PORT		10070

/* the option bits npMatching2SignalingSetOption takes */
#define NP_MATCHING2_SIG_OPTION_MASK		0x00000001

#define NP_MATCHING2_SIG_STACK_SIZE		0x4000
#define NP_MATCHING2_SIG_STUN_POOL_SIZE		0x4000
#define NP_MATCHING2_SIG_POLL_INTERVAL		200000

/*
 * signaling's state (0x81038870): SceNpSignaling's NpSigGlobal with an ICMP socket after the
 * echo sockets and a list of ping requests after the echo connections
 */
struct NpMatching2SigGlobal {
	char npEnv[12];
	SceInt32 threadPriority;
	SceInt32 cpuAffinityMask;
	SceKernelLwMutexWork lock;
	SceUID mainThreadId;
	SceUID echoThreadId;
	SceUID eventPipeId;
	NpSigCalloutCtx calloutCtx;
	SceUInt8 localKey[16];
	SceUInt32 stunMappedCtxId;
	SceUInt32 stunNatCtxId;
	SceUInt64 mappedExpireTime;
	SceNetInAddr mappedAddr;
	SceNetInPort_t mappedPort;
	SceUInt8 reserved[10];		/* no access in the signaling code */
	SceUInt16 stunState;
	SceUInt16 connStunBusy;
	SceInt32 echoStopFlag;
	SceInt32 echoRestartFlag;
	SceNetInPort_t localPort;
	SceUInt16 natStatus;
	int stunSock;
	int echoSock;
	int echoNpportSock;
	int icmpSock;
	SceUInt32 connCount;
	NpSigCallout pollCallout;
	NpSigCtx *ctxList;
	NpSigReq *reqList;
	NpSigConn *connList;
	NpSigNetInfoResult *resultList;
	NpSigConn *echoConnList;
	struct NpMatching2SigPing *pingList;
	SceNpServiceState serviceState;
	SceInt32 natMappingType;
	SceInt32 natPortPreserve;
	SceInt32 natPortDelta;
	SceUInt32 upnpFlags;
	SceNetInAddr upnpExtAddr;
	SceNetInAddr natMappedAddr;
	SceUInt32 stunFlags;
	SceUInt32 sdkVersion;
};

/*
 * a message on signaling's event queue (names ours): its type, the connection, request or
 * ping it is about, and two words that depend on the type
 */
struct NpMatching2SigMsg {
	SceUInt32 type;
	SceUInt32 subject;
	SceUInt32 data[2];
};

/* the message an ICMP echo reply posts: the ping's id with this flag, then the round trip */
#define NP_MATCHING2_SIG_MSG_PING_REPLY		29u
#define NP_MATCHING2_SIG_PING_ID_FLAG		0x60000000u

/*
 * the callbacks signaling hands the library (0x81038980, names ours): the callback and argument
 * its own requests default to (0x810222a8), the room event and room message callbacks
 * (0x81022382, 0x810223b8), and the argument the request trace passes (0x810223f8)
 */
struct NpMatching2SignalingHandlers {
	SceNpMatching2RequestCallback requestCallback;
	void *requestCallbackArg;
	SceNpMatching2RoomEventCallback roomEventCallback;
	void *roomEventCallbackArg;
	SceNpMatching2RoomMessageCallback roomMessageCallback;
	void *roomMessageCallbackArg;
	SceUInt32 reserved[3];
	void *traceArg;
};

/* signaling_handler.cpp (file name ours): sets and clears the callbacks */
int npMatching2SetSignalingHandlers(const struct NpMatching2SignalingHandlers *handlers);
int npMatching2ClearSignalingHandlers(void);

/* the core's pipe message handlers and signaling's callbacks */
void npMatching2SigHandleCoreMsg(struct NpMatching2SigGlobal *g, struct NpMatching2SigMsg msg);
void npMatching2SigHandleConnMsg(struct NpMatching2SigGlobal *g, struct NpMatching2SigMsg msg);
void npMatching2SigHandleEchoMsg(struct NpMatching2SigGlobal *g, struct NpMatching2SigMsg msg);
int npMatching2SigRecvEchoPacket(struct NpMatching2SigGlobal *g, int sock);
void npMatching2SigStunCallback(SceUInt32 stunCtxId, SceUInt32 reqArg, int event, void *data);
void npMatching2SigRequestCallback(SceNpMatching2ContextId ctxId, SceNpMatching2RequestId reqId,
	SceNpMatching2Event event, int errorCode, const void *data, void *arg);
void npMatching2SigRoomEventCallback(SceNpMatching2ContextId ctxId, SceNpMatching2RoomId roomId,
	SceNpMatching2Event event, const void *data, void *arg);
void npMatching2SigRoomMessageCallback(SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomId roomId, SceNpMatching2RoomMemberId srcMemberId,
	SceNpMatching2Event event, const void *data, void *arg);

/* the library's signaling state block */
struct NpMatching2SigGlobal *npMatching2SigGetGlobal(void);
/* the option bits and the port signaling binds */
int npMatching2SigGetOption(void);
void npMatching2SigSetOption(int option);
SceUShort16 npMatching2SigGetPort(void);
void npMatching2SigSetPort(SceUShort16 port);
void npMatching2SigResetPort(void);
/* the NAT port the peers reach us on: the local port when not behind a NAT, else 0 */
int npMatching2SigGetNatPort(SceUShort16 *port);

/* the core: thread, event queue, callouts and the STUN client */
int npMatching2SigCoreInit(SceInt32 priority, SceInt32 affinity, SceSize stackSize);
int npMatching2SigCoreTerm(void);
int npMatching2SigMainThread(SceSize args, void *argp);
int npMatching2SigEchoThread(SceSize args, void *argp);
void npMatching2SigCalloutPoll(void *arg);
SceUInt32 npMatching2SigRandU32(void);
void npMatching2SigFreeCtxRefList(NpSigCtxRef *head);
void npMatching2SigFreeCandidateList(NpSigCandidate *head);
/* hooks signaling into the context manager, and unhooks it */
int npMatching2SigAttach(void);
int npMatching2SigDetach(void);
int npMatching2SigStartEchoThread(void);

/* the export bodies */
int npMatching2SigCreateContext(const SceNpId *npId, SceNpMatching2ContextId ctxId);
int npMatching2SigDestroyContext(SceNpMatching2ContextId ctxId);
int npMatching2SigGetLocalNetInfo(SceNpMatching2SignalingNetInfo *netinfo);
int npMatching2SigGetConnectionStatus(SceNpMatching2ContextId ctxId, SceNpMatching2RoomId roomId,
	SceNpMatching2RoomMemberId memberId, int *connStatus, SceNetInAddr *peerAddr,
	SceUShort16 *peerPort);
int npMatching2SigGetConnectionInfo(SceNpMatching2ContextId ctxId, SceNpMatching2RoomId roomId,
	SceNpMatching2RoomMemberId memberId, int code, SceNpMatching2SignalingConnectionInfo *info);
int npMatching2SigGetPeerNetInfo(SceNpMatching2ContextId ctxId, SceNpMatching2RoomId roomId,
	SceNpMatching2RoomMemberId memberId, SceNpMatching2SignalingRequestId *reqId);
int npMatching2SigCancelPeerNetInfo(SceNpMatching2ContextId ctxId,
	SceNpMatching2SignalingRequestId reqId);
int npMatching2SigGetPeerNetInfoResult(SceNpMatching2ContextId ctxId,
	SceNpMatching2SignalingRequestId reqId, SceNpMatching2SignalingNetInfo *netinfo);
int npMatching2SigPing(SceNpMatching2ContextId ctxId, SceNetInAddr addr, SceNetInPort_t port,
	SceNetInAddr mappedAddr, SceNetInPort_t mappedPort, void *arg, SceUInt32 *rtt);

#endif /* NP_MATCHING2_SIGNALING_H */
