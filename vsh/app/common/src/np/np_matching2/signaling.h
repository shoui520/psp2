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

/* the error SceNpMatching2's copy returns when a connection has no reference for the context */
#define NP_MATCHING2_SIG_ERROR_CTX_REF_NOT_FOUND	(-2141873919)	/* 0x80559901 */

/* the signaling event the core sends a context that did not activate the connection itself */
#define NP_MATCHING2_SIG_EVENT_PEER_ACTIVATED	0x5104
/* and the ones for the peer's activation of the connection */
#define NP_MATCHING2_SIG_EVENT_PEER_DEACTIVATED	0x5105
#define NP_MATCHING2_SIG_EVENT_MUTUAL_ACTIVATED	0x5106

/* the SDK from which the signaling flag of a room is honoured */
#define NP_MATCHING2_SIG_SDK_MANUAL_MODE	0x03500000u

/*
 * what SceNetCtl_F30365D6 fills (0x28 bytes): SceNetCtlNatInfo's words and more; signaling reads
 * the STUN status and the address the NAT maps us to (word indexes ours)
 */
#define NP_MATCHING2_SIG_NAT_INFO_WORDS		10
#define NP_MATCHING2_SIG_NAT_INFO_STUN_STATUS	1
#define NP_MATCHING2_SIG_NAT_INFO_GLOBAL_ADDR	5
extern "C" int SceNetCtl_F30365D6(SceSize *info);

/*
 * a signaling context (0x44 bytes): SceNpSignaling's NpSigCtx, with the SceNpMatching2 context
 * it belongs to and the rooms that context is in
 */
struct NpMatching2SigCtx {
	struct NpMatching2SigCtx *next;
	SceUInt32 ctxId;
	SceNpId npId;
	SceNpSignalingHandler handler;
	void *arg;
	SceInt32 refCount;
	SceUInt32 flags;
	SceNpMatching2ContextId contextId;
	struct NpMatching2SigRoom *roomList;
};

/* a room member's slot (0x38 bytes): its connection, and its id after it left */
struct NpMatching2SigRoomMember {
	SceNpMatching2RoomMemberId memberId;
	SceNpId npId;
	SceUInt32 connId;
	SceInt32 connState;
	int errorCode;
	SceNpMatching2RoomMemberId leftMemberId;
};

/* the states of a member's connection */
#define NP_MATCHING2_SIG_MEMBER_CONN_NONE	0
#define NP_MATCHING2_SIG_MEMBER_CONN_PENDING	1
#define NP_MATCHING2_SIG_MEMBER_CONN_ACTIVE	2

/* a room the context is in (0x28 bytes): a slot for every other member */
struct NpMatching2SigRoom {
	struct NpMatching2SigRoom *next;
	SceNpMatching2RoomId roomId;
	SceNpMatching2RoomMemberId myMemberId;
	SceNpMatching2RoomMemberId ownerMemberId;
	SceInt32 memberSlotNum;
	SceNpMatching2SignalingOptParam optParam;
	struct NpMatching2SigRoomMember *members;
};

/*
 * what the peer key ioctls of SceNetInternal_333F9CB3 take (0x24 bytes, names ours): the peer's
 * address, its key and what to do with it; signaling leaves the option bytes zero
 */
struct NpMatching2SigKeyIoctlArg {
	SceNetSockaddrIn peer;
	SceUInt8 key[16];
	SceNetInPort_t localPort;
	SceUInt8 reserved;
	SceUInt8 keyType;
};
/* the one key type signaling adds and deletes */
#define NP_MATCHING2_SIG_KEY_TYPE_PEER		1

/* a ping on its way (0x40 bytes): its id, the peer, the round trip and the retry callout */
struct NpMatching2SigPing {
	struct NpMatching2SigPing *next;
	SceUInt32 ctxId;
	SceUInt32 pingId;
	void *arg;
	SceNetInAddr addr;
	SceNetInPort_t port;
	SceUInt8 sentCount;
	SceUInt8 refCount;
	SceUInt32 rtt;
	NpSigCallout callout;
	SceUInt32 flags;
};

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
	struct NpMatching2SigCtx *ctxList;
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
#define NP_MATCHING2_SIG_MSG_PING		28u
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
/* signaling's room messages, sent as its own requests with its request callback by default */
int npMatching2SignalingSendRoomMessage(SceNpMatching2ContextId ctxId,
	const SceNpMatching2SendRoomMessageRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId);
/* pass the room events and messages the library sees to signaling */
void npMatching2SignalingNotifyRoomEvent(SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomId roomId, SceNpMatching2Event event, const void *data);
void npMatching2SignalingNotifyRoomMessage(SceUInt32 source, SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomId roomId, SceNpMatching2RoomMemberId srcMemberId,
	SceNpMatching2Event event, const void *data);

/* the core's pipe message handlers and signaling's callbacks */
void npMatching2SigHandleCoreMsg(struct NpMatching2SigGlobal *g, struct NpMatching2SigMsg msg);
void _sce_net_i5_signaling_event_conn(struct NpMatching2SigGlobal *g, struct NpMatching2SigMsg msg);
/*
 * the echo packets (0x58 bytes, offsets ours): the type, both NP ids and session ids, our
 * timestamp, then the address the reply saw us at (masked) or a bandwidth probe's result
 */
#define NP_MATCHING2_SIG_ECHO_PKT_REQUEST	1
#define NP_MATCHING2_SIG_ECHO_PKT_REPLY		2
#define NP_MATCHING2_SIG_ECHO_PKT_BW_PROBE	3
#define NP_MATCHING2_SIG_ECHO_PKT_PING		4
#define NP_MATCHING2_SIG_ECHO_PKT_PING_REPLY	5
#define NP_MATCHING2_SIG_ECHO_PKT_SIZE		0x58
#define NP_MATCHING2_SIG_ECHO_OFF_TYPE		0
#define NP_MATCHING2_SIG_ECHO_OFF_LOCAL_HANDLE	4
#define NP_MATCHING2_SIG_ECHO_OFF_LOCAL_OPT	20
#define NP_MATCHING2_SIG_ECHO_OFF_LOCAL_RSV	28
#define NP_MATCHING2_SIG_ECHO_OFF_PEER_HANDLE	36
#define NP_MATCHING2_SIG_ECHO_OFF_PEER_OPT	52
#define NP_MATCHING2_SIG_ECHO_OFF_PEER_RSV	60
#define NP_MATCHING2_SIG_ECHO_OFF_LOCAL_SESSION	68
#define NP_MATCHING2_SIG_ECHO_OFF_PEER_SESSION	70
#define NP_MATCHING2_SIG_ECHO_OFF_TIME_HIGH	72
#define NP_MATCHING2_SIG_ECHO_OFF_TIME_LOW	76
#define NP_MATCHING2_SIG_ECHO_OFF_ADDR		80
#define NP_MATCHING2_SIG_ECHO_OFF_PORT		84
/* a bandwidth probe carries this much random filler, and the median of up to 8 samples */
#define NP_MATCHING2_SIG_BW_PROBE_FILL		1024
#define NP_MATCHING2_SIG_BW_SAMPLES		8
#define NP_MATCHING2_SIG_BW_PROBE_BURST		8
#define NP_MATCHING2_SIG_RTT_HISTORY		6
/* a ping over the echo socket (0x10 bytes): the type, the ping id and try, our timestamp */
#define NP_MATCHING2_SIG_PING_PKT_SIZE		0x10
#define NP_MATCHING2_SIG_PING_OFF_ID		4
#define NP_MATCHING2_SIG_PING_OFF_SEQ		6
#define NP_MATCHING2_SIG_PING_OFF_TIME_HIGH	8
#define NP_MATCHING2_SIG_PING_OFF_TIME_LOW	12
/* a ping is retried until it was sent this many times more than once */
#define NP_MATCHING2_SIG_PING_RETRY_MAX		5
/* an ICMP echo request: the header, then our timestamp */
#define NP_MATCHING2_SIG_ICMP_ECHO_REQUEST	8
struct NpMatching2SigIcmpHeader {
	SceUInt8 type;
	SceUInt8 code;
	SceUInt16 checksum;
	SceUInt16 id;
	SceUInt16 seq;
};
union NpMatching2SigIcmpPacket {
	SceUInt8 bytes[16];
	SceUInt16 words[8];
};
#define NP_MATCHING2_SIG_ICMP_OFF_TIME_HIGH	8
#define NP_MATCHING2_SIG_ICMP_OFF_TIME_LOW	12
/* why a connection is terminated (ConnTerminate does not read it) */
#define NP_MATCHING2_SIG_TERM_REASON_NONE	0
#define NP_MATCHING2_SIG_TERM_REASON_FAILED	3
/* a received echo packet, read out of the wire's layout (a ping's id and try sit in the sessions) */
struct NpMatching2SigEchoPacketInfo {
	SceNpId srcNpId;			/* +0x00 */
	SceNpId dstNpId;			/* +0x24 */
	SceUInt16 srcSessionId;			/* +0x48 */
	SceUInt16 dstSessionId;			/* +0x4A */
	SceUInt32 timeHigh;			/* +0x4C */
	SceUInt32 timeLow;			/* +0x50 */
	SceUInt32 mappedAddr;			/* +0x54 */
	SceNetInPort_t mappedPort;		/* +0x58 */
	SceUInt8 type;				/* +0x5A */
	SceUInt32 bandwidth;			/* +0x5C */
};
void npMatching2SigBuildEchoPacket(SceUInt8 *buf, SceUInt8 pktType, NpSigConn *conn,
	SceUInt32 timeHigh, SceUInt32 timeLow, SceUInt32 peerAddr, SceNetInPort_t peerPort);
int _sce_net_i5_signaling_send_pp_probe(struct NpMatching2SigGlobal *g, NpSigConn *conn);
int npMatching2SigSelectCandidate(struct NpMatching2SigGlobal *g, NpSigConn *conn,
	const NpSigCandidate *cand, SceUInt64 now);
void npMatching2SigHandleEchoTimeout(struct NpMatching2SigGlobal *g, struct NpMatching2SigMsg msg);
void npMatching2SigSendPing(struct NpMatching2SigGlobal *g, struct NpMatching2SigMsg msg);
void npMatching2SigHandleEchoMsg(struct NpMatching2SigGlobal *g, struct NpMatching2SigMsg msg);
int npMatching2SigRecvEchoPacket(struct NpMatching2SigGlobal *g, int sock);
void _sce_net_i5_signaling_stun_handler(SceUInt32 stunCtxId, SceUInt32 reqArg, int event, void *data);
void npMatching2SigRequestCallback(SceNpMatching2ContextId ctxId, SceNpMatching2RequestId reqId,
	SceNpMatching2Event event, int errorCode, const void *data, void *arg);
void npMatching2SigRoomEventCallback(SceNpMatching2ContextId ctxId, SceNpMatching2RoomId roomId,
	SceNpMatching2Event event, const void *data, void *arg);
void _sce_net_i5_signaling_matching2_room_msg_handler(SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomId roomId, SceNpMatching2RoomMemberId srcMemberId,
	SceNpMatching2Event event, const void *data, void *arg);
/* the handler every signaling context of the library gets: tracks its room members' connections */
void npMatching2SigCtxHandler(SceUInt32 ctxId, SceUInt32 connId, int event, int errorCode,
	void *arg);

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
int _sce_net_i5_signaling_init(SceInt32 priority, SceInt32 affinity, SceSize stackSize);
int _sce_net_i5_signaling_term(void);
int _sce_net_i5_signaling_create_ctx(const SceNpId *npId, SceNpSignalingHandler handler, void *arg,
	SceUInt32 *ctxIdOut);
int _sce_net_i5_signaling_destroy_ctx(SceUInt32 ctxId);
int npMatching2SigCoreActivateConnection(SceUInt32 ctxId, const SceNpId *npId,
	SceUInt32 *connIdOut);
int npMatching2SigCoreGetConnectionStatus(SceUInt32 ctxId, SceUInt32 connId, int *statusOut,
	SceNetInAddr *addrOut, SceNetInPort_t *portOut);
int npMatching2SigCoreGetConnectionInfo(SceUInt32 ctxId, SceUInt32 connId, int code,
	SceNpMatching2SignalingConnectionInfo *info);
int _sce_net_i5_signaling_terminate_connection(SceUInt32 ctxId, SceUInt32 connId);
void npMatching2SigNotifyPing(int result, const SceUInt32 *rtt, void *arg);
int npMatching2SigCorePing(SceUInt32 ctxId, SceNetInAddr addr, SceNetInPort_t port,
	SceUInt32 *pingIdOut, void *arg);
void _sce_net_i5_signaling_timeout_handler(void *arg);
void _sce_net_i5_signaling_short_timer_handler(void *arg);
void npMatching2SigCalloutPoll(void *arg);
void _sce_net_i5_signaling_echo_request_timer(void *arg);
void _sce_net_i5_signaling_pp_probe_timer(void *arg);
void npMatching2SigCalloutPing(void *arg);
void _sce_net_i5_signaling_call_handler(struct NpMatching2SigCtx *ctx, SceUInt32 subjectId, SceUInt16 event,
	int errorCode);
void _sce_net_i5_signaling_call_handler_all(NpSigConn *conn, SceUInt16 event, int errorCode);
int npMatching2SigSendPipeMsg(struct NpMatching2SigMsg msg);
int _sce_net_i5_signaling_event_main(SceSize args, void *argp);
int _sce_net_i5_signaling_echo_thread(SceSize args, void *argp);
/* hooks signaling into the context manager, and unhooks it */
int npMatching2SigAttach(void);
int npMatching2SigDetach(void);
int npMatching2SigStartEchoThread(void);

/* the rooms the contexts are in, and the connections to their members */
int npMatching2SigFindRoomMember(struct NpMatching2SigGlobal *g, const SceNpId *localNpId,
	const SceNpId *peerNpId, SceNpMatching2ContextId *ctxIdOut,
	SceNpMatching2RoomId *roomIdOut, SceNpMatching2RoomMemberId *memberIdOut,
	SceUInt32 connId);
void npMatching2SigUpdateRoomConnections(struct NpMatching2SigGlobal *g,
	struct NpMatching2SigCtx *ctx, struct NpMatching2SigRoom *room);
void npMatching2SigAddRoom(struct NpMatching2SigGlobal *g, struct NpMatching2SigCtx *ctx,
	const SceNpMatching2RoomDataInternal *roomData);
void npMatching2SigRemoveRoom(struct NpMatching2SigGlobal *g, struct NpMatching2SigCtx *ctx,
	SceNpMatching2RoomId roomId);
/* the signaling context of a SceNpMatching2 context, referenced */
int npMatching2SigLookupContext(struct NpMatching2SigGlobal *g, SceNpMatching2ContextId ctxId,
	struct NpMatching2SigCtx **ctxOut);

/* the context, request, connection, result and ping lists */
int npMatching2SigCtxRefLocked(struct NpMatching2SigGlobal *g, SceUInt32 ctxId,
	struct NpMatching2SigCtx **ctxOut);
int _sce_net_i5_signaling_get_ctx(struct NpMatching2SigGlobal *g, SceUInt32 ctxId,
	struct NpMatching2SigCtx **ctxOut);
void _sce_net_i5_signaling_release_ctx(struct NpMatching2SigGlobal *g, struct NpMatching2SigCtx *ctx);
int _sce_net_i5_signaling_add_new_ctx(struct NpMatching2SigGlobal *g, struct NpMatching2SigCtx *ctx,
	SceUInt32 *ctxIdOut);
void _sce_net_i5_signaling_destroy_ctx_internal(struct NpMatching2SigGlobal *g, SceUInt32 ctxId);
int _sce_net_i5_signaling_get_req(struct NpMatching2SigGlobal *g, SceUInt32 reqId, NpSigReq **reqOut);
void _sce_net_i5_signaling_release_req(struct NpMatching2SigGlobal *g, NpSigReq *req);
int _sce_net_i5_signaling_add_new_req(struct NpMatching2SigGlobal *g, NpSigReq *req, SceUInt32 prefix,
	SceUInt32 *reqIdOut);
void npMatching2SigReqRemoveById(struct NpMatching2SigGlobal *g, SceUInt32 reqId);
int _sce_net_i5_signaling_get_conn(struct NpMatching2SigGlobal *g, SceUInt32 connId,
	NpSigConn **connOut);
int npMatching2SigConnLookupByIdAny(struct NpMatching2SigGlobal *g, SceUInt32 connId,
	NpSigConn **connOut);
int npMatching2SigConnLookupBySeq(struct NpMatching2SigGlobal *g, SceInt32 seqId,
	NpSigConn **connOut);
int _sce_net_i5_signaling_get_conn_by_npid(struct NpMatching2SigGlobal *g, const SceNpId *localId,
	const SceNpId *peerId, NpSigConn **connOut);
void npMatching2SigConnSetState(NpSigConn *conn, SceInt32 state);
SceUInt32 _sce_net_i5_signaling_random(void);
int _sce_net_i5_signaling_create_conn(struct NpMatching2SigGlobal *g, const SceNpId *localId,
	const SceNpId *peerId, NpSigConn **connOut);
void _sce_net_i5_signaling_free_ctx_entry(NpSigCtxRef *head);
void _sce_net_i5_signaling_free_clist(NpSigCandidate *head);
void _sce_net_i5_signaling_release_conn(struct NpMatching2SigGlobal *g, NpSigConn *conn);
NpSigCandidate *_sce_net_i5_signaling_search_clist(NpSigCandidate *head, SceNetInAddr addr,
	SceNetInPort_t port);
void _sce_net_i5_signaling_destroy_echo_socket(struct NpMatching2SigGlobal *g, NpSigConn *conn);
/* the reason is for the debug log only (values ours: what each caller ends the connection for) */
#define NP_MATCHING2_SIG_TERM_REASON_CTX_DESTROYED	1
void _sce_net_i5_signaling_conn_terminate_proc(struct NpMatching2SigGlobal *g, NpSigConn *conn, int errorCode,
	int reason);
NpSigCtxRef *_sce_net_i5_signaling_get_ctx_entry(NpSigConn *conn, SceUInt32 ctxId);
int _sce_net_i5_signaling_add_ctx_entry(struct NpMatching2SigGlobal *g, NpSigConn *conn, SceUInt32 ctxId);
int _sce_net_i5_signaling_del_ctx_entry(struct NpMatching2SigGlobal *g, NpSigConn *conn,
	SceUInt32 ctxId);
void _sce_net_i5_signaling_add_netinfo_result(struct NpMatching2SigGlobal *g, NpSigNetInfoResult *res);
int _sce_net_i5_signaling_get_netinfo_result(struct NpMatching2SigGlobal *g, SceUInt32 ctxId, SceUInt32 reqId,
	NpSigNetInfoResult **resOut);
void _sce_net_i5_signaling_clear_netinfo_result(struct NpMatching2SigGlobal *g, SceUInt32 ctxId);
int _sce_net_i5_signaling_get_local_addr(SceNetInAddr *addrOut);
int _sce_net_i5_signaling_create_echo_socket(struct NpMatching2SigGlobal *g, NpSigConn *conn);
void npMatching2SigPingRelease(struct NpMatching2SigGlobal *g, struct NpMatching2SigPing *ping);
void npMatching2SigPingRemove(struct NpMatching2SigGlobal *g, SceUInt32 pingId);
int npMatching2SigPingAdd(struct NpMatching2SigGlobal *g, struct NpMatching2SigPing *ping,
	SceUInt32 *pingIdOut);
int npMatching2SigPingLookup(struct NpMatching2SigGlobal *g, SceUInt32 pingId,
	struct NpMatching2SigPing **pingOut);

/*
 * the peer protocol: signaling's messages to a peer travel as room messages, a list of
 * big-endian attributes (16-bit id, 16-bit length, value); ids and message types ours
 */
#define NP_MATCHING2_SIG_PEER_MSG_OFFER		1u
#define NP_MATCHING2_SIG_PEER_MSG_SELECT	2u
#define NP_MATCHING2_SIG_PEER_MSG_TERMINATE	3u
#define NP_MATCHING2_SIG_PEER_MSG_ACK		4u
#define NP_MATCHING2_SIG_PEER_MSG_NET_INFO_REQ	5u
#define NP_MATCHING2_SIG_PEER_MSG_NET_INFO_REPLY	6u
#define NP_MATCHING2_SIG_PEER_MSG_ACTIVATED	7u
#define NP_MATCHING2_SIG_PEER_MSG_DEACTIVATED	8u
#define NP_MATCHING2_SIG_ATTR_MSG_TYPE		1
#define NP_MATCHING2_SIG_ATTR_SESSION_ID1	2
#define NP_MATCHING2_SIG_ATTR_SESSION_ID2	3
#define NP_MATCHING2_SIG_ATTR_KEY		4
#define NP_MATCHING2_SIG_ATTR_CANDIDATE		5
#define NP_MATCHING2_SIG_ATTR_CAND_TYPE		6
#define NP_MATCHING2_SIG_ATTR_CAND_ADDR		7
#define NP_MATCHING2_SIG_ATTR_CAND_PORT		8
#define NP_MATCHING2_SIG_ATTR_CAND_MAPPED_ADDR	9
#define NP_MATCHING2_SIG_ATTR_CAND_MAPPED_PORT	10
#define NP_MATCHING2_SIG_ATTR_LOCAL_ADDR	0x0B
#define NP_MATCHING2_SIG_ATTR_MAPPED_ADDR	0x0C
#define NP_MATCHING2_SIG_ATTR_UPNP_STATUS	0x0D
#define NP_MATCHING2_SIG_ATTR_NAT_TYPE		0x0E
#define NP_MATCHING2_SIG_ATTR_NPPORT_STATUS	0x0F
#define NP_MATCHING2_SIG_ATTR_NPPORT		0x10
#define NP_MATCHING2_SIG_ATTR_SEQ_ID		0x11
#define NP_MATCHING2_SIG_ATTR_RESULT		0x12
#define NP_MATCHING2_SIG_ATTR_REQ_ID		0x13
#define NP_MATCHING2_SIG_ATTR_NAT_STATUS	0x14
#define NP_MATCHING2_SIG_ATTR_HEADER_SIZE	4
/* what a net info reply says about UPnP: signaling never uses it */
#define NP_MATCHING2_SIG_UPNP_STATUS_INVALID	1
/* a failed ack's result, the low byte of the signaling error, under this base (ours) */
#define NP_MATCHING2_SIG_PEER_ERROR_BASE	0x8002AC00u
/* the requests a peer net info request registers under */
#define NP_MATCHING2_SIG_REQ_PEER_NET_INFO	0x41000000u
/* a peer message's sequence id: a 16-bit counter from 1 under this source code */
#define NP_MATCHING2_SIG_SEQ_ID_FLAG		0x42000000u
#define NP_MATCHING2_SIG_SEQ_ID_MAX		0xFFFFu
int npMatching2SigSendPeerEmptyMsg(NpSigConn *conn, int msgType);
int npMatching2SigEncodePeerMsg(SceUInt8 *buf, SceSize size, SceUInt32 msgType,
	const NpSigPeerPayload *payload, SceInt32 *seqIdOut, SceSize *sizeOut);
int npMatching2SigSendPeerMsg(NpSigConn *conn, SceUInt32 msgType, const NpSigPeerPayload *payload);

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
	SceNetInAddr localAddr, SceNetInPort_t localPort, void *arg, SceUInt32 *pingIdOut);

/* signaling_handler.cpp: queues a signaling event on the context for its signaling callback */
void npMatching2PostSignalingEvent(SceNpMatching2ContextId ctxId, SceNpMatching2RoomId roomId,
	SceNpMatching2RoomMemberId memberId, SceNpMatching2Event event, int errorCode);

#endif /* NP_MATCHING2_SIGNALING_H */
