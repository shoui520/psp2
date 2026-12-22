/*
 * np_signaling_internal.h: internal types, constants, and declarations for
 * SceNpSignaling (vs0:sys/external/np_signaling.suprx).
 */
#ifndef NP_SIGNALING_INTERNAL_H
#define NP_SIGNALING_INTERNAL_H

#include <stddef.h>
#include <scetypes.h>
#include <kernel/sysmem.h>
#include <kernel/threadmgr.h>
#include <kernel/processmgr.h>
#include <libkernel/libkernel.h>
#include <net.h>
#include <libnetctl.h>
#include <libhmac.h>
#include <libsha1.h>
#include <np.h>
#include <np/np_common.h>
#include <np/np_error.h>
#include <np/np_manager.h>
#include <np/np_signaling.h>
#include <vsh/app/common/include/np_common/np_common.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void *SceClibMspace;

/* Internal error codes */
#define NP_SIG_ERR_IMPS_INVALID_ARG		(-2141874687)	/* 0x80559601 */
#define NP_SIG_ERR_IMPS_MSG_TOO_LARGE		(-2141874686)	/* 0x80559602 */
#define NP_SIG_ERR_IMPS_INVALID_TYPE		(-2141874685)	/* 0x80559603 */
#define NP_SIG_ERR_CTX_REF_NOT_FOUND		(-2141874684)	/* 0x80559604 */
#define NP_SIG_ERR_MEM_STATE			(-2141874680)	/* 0x80559608 */

#define NP_IMPS_RAW_ERR_INVALID_ARG		(-2141873663)	/* 0x80559A01 */
#define NP_IMPS_RAW_ERR_INVALID_MSG		(-2141873657)	/* 0x80559A07 */
#define NP_IMPS_RAW_ERR_NO_SEQ			(-2141873656)	/* 0x80559A08 */
#define NP_IMPS_RAW_ERR_OUT_OF_MEMORY		(-2141906175)	/* 0x80551B01 */
#define NP_IMPS_RAW_ERR_ALREADY_CREATED		(-2141906173)	/* 0x80551B03 */
#define NP_IMPS_RAW_ERR_NOT_CREATED		(-2141906172)	/* 0x80551B04 */
#define NP_IMPS_RAW_ERR_MSPACE			(-2141906167)	/* 0x80551B09 */
#define NP_IPMI_ERR_NO_MSG			(-2147351295)	/* 0x80020501 */

#define NET_STUN_ERR_ALREADY_INIT		(-2143214591)	/* 0x80412401 */
#define NET_STUN_ERR_NOT_INIT			(-2143214590)	/* 0x80412402 */
#define NET_STUN_ERR_TIMEOUT			(-2143214589)	/* 0x80412403 */
#define NET_STUN_ERR_BAD_PACKET			(-2143214588)	/* 0x80412404 */
#define NET_STUN_ERR_MISSING_ATTR		(-2143214587)	/* 0x80412405 */
#define NET_STUN_ERR_BUF_TOO_SMALL		(-2143214586)	/* 0x80412406 */
#define NET_STUN_ERR_BAD_HMAC			(-2143214585)	/* 0x80412407 */
#define NET_STUN_ERR_TOO_MANY_CTX		(-2143214583)	/* 0x80412409 */
#define NET_STUN_ERR_INVALID_ARG		(-2143214582)	/* 0x8041240A */
#define NET_STUN_ERR_CUSTOM_LEN			(-2143214581)	/* 0x8041240B */
#define NET_STUN_ERR_CUSTOM_DATA		(-2143214580)	/* 0x8041240C */
#define NET_STUN_ERR_OUT_OF_MEMORY		(-2143214579)	/* 0x8041240D */
#define NET_STUN_ERR_PTON			(-2143214578)	/* 0x8041240E */
#define NET_STUN_ERR_RESOLVER			(-2143214577)	/* 0x8041240F */
#define NET_STUN_ERR_MSPACE			(-2143214576)	/* 0x80412410 */
#define NET_STUN_ERR_UPNP_MAP			(-2143214574)	/* 0x80412412 */

#define NP_SIG_IOCTL_CLEAR_KEYS			0x802450C8u	/* -2145103672 */
#define NP_SIG_IOCTL_ADD_PEER_KEY		0x802450CBu	/* -2145103669 */
#define NP_SIG_IOCTL_DEL_PEER_KEY		0x802450CCu	/* -2145103668 */
#define NP_SIG_IOCTL_GET_LOCAL_KEY		0xC02450CAu	/* -1071361846 */

/*
 * What the peer key ioctls of SceNetInternal_333F9CB3 take (0x24 bytes): the peer's address, its
 * key, the local port, the lookup flags (bit 0 read by the kernel's delete) and the key type the
 * kernel compares against the stored entry
 */
typedef struct NpSigKeyIoctlArg {
	SceNetSockaddrIn peer;
	SceUInt8 key[16];
	SceNetInPort_t localPort;
	SceUInt8 flags;
	SceUInt8 keyType;
} NpSigKeyIoctlArg;
/* the key type signaling adds and deletes */
#define NP_SIG_KEY_TYPE_PEER			2

#define NP_SIG_SDK_V200				0x02000000u
#define NP_SIG_CONN_MAX				64u
#define NP_SIG_DEFAULT_PORT			0x245Au		/* 9306 */
#define NP_SIG_NP_PORT				0x0E4Au		/* 3658 */
#define NP_SIG_STUN_PORT			3478u
#define NP_SIG_ECHO_VPORT			0xFFFDu
#define NP_SIG_ECHO_VPORT_PS3			0xFFFEu

/* Internal message pipe event codes */
#define NP_SIG_MSG_EXIT				1u
#define NP_SIG_MSG_ACTIVATE			5u
#define NP_SIG_MSG_DEACTIVATE			6u
#define NP_SIG_MSG_STUN_MAPPED_OK		7u
#define NP_SIG_MSG_STUN_MAPPED_ERR		8u
#define NP_SIG_MSG_IMPS_ACK			9u
#define NP_SIG_MSG_IMPS_ERR			10u
#define NP_SIG_MSG_PEER_OFFER			11u
#define NP_SIG_MSG_PEER_SELECT			12u
#define NP_SIG_MSG_PEER_TERM			13u
#define NP_SIG_MSG_CONN_TIMEOUT			14u
#define NP_SIG_MSG_ECHO_TIMER			15u
#define NP_SIG_MSG_ECHO_REQ			16u
#define NP_SIG_MSG_ECHO_REP			17u
#define NP_SIG_MSG_CTX_DESTROYED		20u
#define NP_SIG_MSG_STUN_READY			21u
#define NP_SIG_MSG_TERMINATE			22u
#define NP_SIG_MSG_BW_PROBE			24u
#define NP_SIG_MSG_RETRY_HANDSHAKE		25u
#define NP_SIG_MSG_POLL_IMPS			26u
#define NP_SIG_MSG_CONN_STUN_OK			30u
#define NP_SIG_MSG_CONN_STUN_ERR		31u
#define NP_SIG_MSG_CONN_STALE			32u
#define NP_SIG_MSG_PEER_ACTIVATED		33u
#define NP_SIG_MSG_PEER_DEACTIVATED		34u
#define NP_SIG_MSG_START_NAT_CHECK		35u
#define NP_SIG_MSG_NAT_INFO_OK			36u
#define NP_SIG_MSG_NAT_INFO_ERR			37u

/* Connection state machine values */
#define NP_SIG_STATE_DEAD			0
#define NP_SIG_STATE_INIT			1
#define NP_SIG_STATE_WAIT_RETRY			2
#define NP_SIG_STATE_WAIT_GLOBAL_STUN		3
#define NP_SIG_STATE_WAIT_CONN_STUN		4
#define NP_SIG_STATE_OFFER_SENT			5
#define NP_SIG_STATE_WAIT_OFFER			6
#define NP_SIG_STATE_PROBING			7
#define NP_SIG_STATE_SELECT_SENT		8
#define NP_SIG_STATE_WAIT_SELECT		9
#define NP_SIG_STATE_ESTABLISHED		10

/* how many ports past the connection's mapped port are offered as predicted candidates */
#define NP_SIG_PREDICTED_PORT_COUNT		1

/* Global STUN states */
#define NP_SIG_STUN_IDLE			0
#define NP_SIG_STUN_MAPPING			1
#define NP_SIG_STUN_MAPPED			2
#define NP_SIG_STUN_NAT_CHECKING		3
#define NP_SIG_STUN_NAT_DONE			4
#define NP_SIG_STUN_FAILED			5

/* Connection flags */
#define NP_SIG_CONN_FLAG_REMOVED		0x001u
#define NP_SIG_CONN_FLAG_PEER_OFFERED		0x002u
#define NP_SIG_CONN_FLAG_PEER_SELECTED		0x004u
#define NP_SIG_CONN_FLAG_STUN_IN_FLIGHT		0x008u
#define NP_SIG_CONN_FLAG_OWNS_STUN_LOCK		0x010u
#define NP_SIG_CONN_FLAG_STALE			0x020u
#define NP_SIG_CONN_FLAG_NOTIFIED_ACTIVE	0x040u
#define NP_SIG_CONN_FLAG_PEER_ACTIVE		0x080u
#define NP_SIG_CONN_FLAG_SKIP_REFLEXIVE		0x100u

/* SceNpCommon callout types (matching vsh/app/common/src/np/np_common/np_common_internal.h) */
typedef struct NpSigCallout {
	struct NpSigCallout *next;		/* +0x00 */
	void (*func)(void *arg);		/* +0x04 */
	SceUInt64 time;				/* +0x08 */
	void *arg;				/* +0x10 */
	SceUInt32 reserved;			/* +0x14 */
} NpSigCallout;

typedef struct NpSigCalloutCtx {
	SceUID thread;				/* +0x00 */
	SceUID mutex;				/* +0x04 */
	SceUID cond;				/* +0x08 */
	int initialized;			/* +0x0C */
	int stop;				/* +0x10 */
	NpSigCallout *list;			/* +0x14 */
} NpSigCalloutCtx;

/*
 * A message on the signaling event pipe: its type, the connection, sequence or packed NAT
 * word it is about, its value (a payload, an error or an address) and an extra word (a context
 * id, a port or the UPnP external address)
 */
typedef struct NpSigPipeMsg {
	SceUInt32 type;
	SceUInt32 id;
	SceUInt32 value;
	SceUInt32 extra;
} NpSigPipeMsg;

typedef struct NpSigCtx {
	struct NpSigCtx *next;			/* +0x00 */
	SceUInt32 ctxId;			/* +0x04 */
	SceNpId npId;				/* +0x08..+0x2B */
	SceNpSignalingHandler handler;		/* +0x2C */
	void *arg;				/* +0x30 */
	SceInt32 refCount;			/* +0x34 */
	SceUInt32 flags;			/* +0x38: bit 0=destroyed, bit 1=bwProbe */
	SceUInt32 reserved[2];			/* +0x3C..+0x43 */
} NpSigCtx;

typedef struct NpSigReq {
	struct NpSigReq *next;			/* +0x00 */
	SceUInt32 ctxId;			/* +0x04 */
	SceUInt32 reqId;			/* +0x08 */
	SceInt32 impsSeqId;			/* +0x0C */
	SceInt32 refCount;			/* +0x10 */
	SceUInt32 flags;			/* +0x14 */
	SceUInt32 extraKey;			/* +0x18 */
} NpSigReq;

typedef struct NpSigCtxRef {
	struct NpSigCtxRef *next;		/* +0x00 */
	SceUInt32 ctxId;			/* +0x04 */
} NpSigCtxRef;

typedef struct NpSigCandidate {
	struct NpSigCandidate *next;		/* +0x00 */
	SceUInt32 type;				/* +0x04: 1=local, 2=peer-learned, 3=reflexive, 4=upnp/nat */
	SceNetInAddr addr;			/* +0x08 */
	SceNetInAddr mappedAddr;		/* +0x0C */
	SceNetInPort_t port;			/* +0x10 */
	SceNetInPort_t mappedPort;		/* +0x12 */
	SceUInt32 flags;			/* +0x14: bit 0=replied, bit 1=superseded */
	SceInt32 rtt;				/* +0x18 */
	int sock;				/* +0x1C */
	SceNetInPort_t localPort;		/* +0x20 */
	SceUInt8 sentCount;			/* +0x22 */
	SceUInt8 recvCount;			/* +0x23 */
} NpSigCandidate;

typedef struct NpSigNetInfoResult {
	struct NpSigNetInfoResult *next;	/* +0x00 */
	SceUInt32 ctxId;			/* +0x04 */
	SceUInt32 reqId;			/* +0x08 */
	SceUInt32 reserved;			/* +0x0C */
	SceNetInAddr localAddr;			/* +0x10 */
	SceNetInAddr mappedAddr;		/* +0x14 */
	SceInt32 natStatus;			/* +0x18 */
} NpSigNetInfoResult;

typedef struct NpSigConn {
	struct NpSigConn *next;			/* +0x00 */
	struct NpSigConn *echoNext;		/* +0x04 */
	SceUInt32 state;			/* +0x08 */
	SceUInt32 connId;			/* +0x0C */
	SceNpId localNpId;			/* +0x10..+0x33 */
	SceNpId peerNpId;			/* +0x34..+0x57 */
	SceUInt16 localSessionId;		/* +0x58 */
	SceUInt16 peerSessionId;		/* +0x5A */
	SceUInt8 localKey[16];			/* +0x5C..+0x6B */
	SceUInt8 peerKey[16];			/* +0x6C..+0x7B */
	SceNetInAddr mappedAddr;		/* +0x7C */
	SceNetInAddr peerAddr;			/* +0x80 */
	SceNetInPort_t mappedPort;		/* +0x84 */
	SceNetInPort_t peerPort;		/* +0x86 */
	SceInt32 impsSeqId;			/* +0x88 */
	NpSigCallout timeoutCallout;		/* +0x90..+0xA7 */
	NpSigCallout echoCallout;		/* +0xA8..+0xBF */
	NpSigCallout bwCallout;			/* +0xC0..+0xD7 */
	SceUInt64 deadlineTime;			/* +0xD8 */
	SceUInt64 lastBwStamp;			/* +0xE0 */
	SceUInt64 lastBwRecvTime;		/* +0xE8 */
	NpSigCandidate *candidates;		/* +0xF0 */
	NpSigCtxRef *ctxRefs;			/* +0xF4 */
	SceUInt16 peerNatStatus;		/* +0xF8 */
	SceUInt16 refCount;			/* +0xFA */
	SceUInt32 bandwidth;			/* +0xFC */
	SceUInt32 flags;			/* +0x100 */
	int dummySock;				/* +0x104 */
	int echoSock;				/* +0x108 */
	SceNetInPort_t connLocalPort;		/* +0x10C */
	SceNetInPort_t connMappedPort;		/* +0x10E */
	int activeEchoSock;			/* +0x110 */
	SceNetInPort_t activeLocalPort;		/* +0x114 */
	SceUInt8 bwBurstCount;			/* +0x116 */
	SceUInt8 bwSampleIdx;			/* +0x117 */
	SceUInt32 bwSamples[8];			/* +0x118..+0x137 */
	SceUInt32 rttSampleCount;		/* +0x138 */
	SceInt32 pendingRtt;			/* +0x13C */
	SceInt32 rttHistory[6];			/* +0x140..+0x157 */
	SceInt32 remainingTimeoutUs;		/* +0x158 */
} NpSigConn;
typedef char NpSigConnSizeCheck[sizeof(NpSigConn) == 0x160 ? 1 : -1];

/* what a STUN context's callback gets with its mapped address and NAT type events */
typedef struct NetStunMappedResult {
	SceNetInAddr mappedAddr;		/* +0x00 */
	SceUInt16 mappedPort;			/* +0x04 */
	SceUInt16 pad;				/* +0x06 */
	int upnpFlags;				/* +0x08 */
	SceNetInAddr upnpExtAddr;		/* +0x0C */
} NetStunMappedResult;

typedef struct NpSigGlobal {
	char npEnv[12];				/* +0x00 */
	SceInt32 threadPriority;		/* +0x0C */
	SceInt32 cpuAffinityMask;		/* +0x10 */
	SceKernelLwMutexWork lock;		/* +0x18..+0x37 */
	SceUID mainThreadId;			/* +0x38 */
	SceUID echoThreadId;			/* +0x3C */
	SceUID eventPipeId;			/* +0x40 */
	NpSigCalloutCtx calloutCtx;		/* +0x44..+0x5B */
	SceUInt8 localKey[16];			/* +0x5C..+0x6B */
	SceUInt32 stunMappedCtxId;		/* +0x6C */
	SceUInt32 stunNatCtxId;			/* +0x70 */
	SceUInt64 mappedExpireTime;		/* +0x78 */
	/* +0x80..+0x8F: the global STUN context's mapped result; only its address and port are kept */
	NetStunMappedResult mapped;
	SceUInt16 stunState;			/* +0x90 */
	SceUInt16 connStunBusy;			/* +0x92 */
	SceInt32 echoStopFlag;			/* +0x94 */
	SceInt32 echoRestartFlag;		/* +0x98 */
	SceNetInPort_t localPort;		/* +0x9C */
	SceUInt16 natStatus;			/* +0x9E */
	int stunSock;				/* +0xA0 */
	int echoSock;				/* +0xA4 */
	int echoNpportSock;			/* +0xA8 */
	SceUInt32 connCount;			/* +0xAC */
	NpSigCallout pollCallout;		/* +0xB0..+0xC7 */
	NpSigCtx *ctxList;			/* +0xC8 */
	NpSigReq *reqList;			/* +0xCC */
	NpSigConn *connList;			/* +0xD0 */
	NpSigNetInfoResult *resultList;		/* +0xD4 */
	NpSigConn *echoConnList;		/* +0xD8 */
	SceNpServiceState serviceState;		/* +0xDC */
	SceInt32 natMappingType;		/* +0xE0 */
	SceInt32 natPortPreserve;		/* +0xE4 */
	SceInt32 natPortDelta;			/* +0xE8 */
	SceUInt32 upnpFlags;			/* +0xEC */
	SceNetInAddr upnpExtAddr;		/* +0xF0 */
	SceNetInAddr natMappedAddr;		/* +0xF4 */
	SceUInt32 stunFlags;			/* +0xF8 */
	SceUInt32 sdkVersion;			/* +0xFC */
} NpSigGlobal;
typedef char NpSigGlobalSizeCheck[sizeof(NpSigGlobal) == 0x100 &&
				  offsetof(NpSigGlobal, stunState) == 0x90 ? 1 : -1];

typedef struct NpSigPeerPayload {
	SceUInt16 sessionId1;			/* +0x00 */
	SceUInt16 sessionId2;			/* +0x02 */
	SceUInt8 key[16];			/* +0x04..+0x13 */
	SceUInt16 natStatus;			/* +0x14 */
	SceUInt16 pad;				/* +0x16 */
	NpSigCandidate *candidates;		/* +0x18 */
} NpSigPeerPayload;

typedef struct NpSigEchoEventData {
	SceNetInAddr srcAddr;			/* +0x00 */
	SceNetInAddr mappedAddr;		/* +0x04 */
	SceNetInPort_t srcPort;			/* +0x08 */
	SceNetInPort_t srcVport;		/* +0x0A */
	SceNetInPort_t mappedPort;		/* +0x0C */
	SceUInt16 pad;				/* +0x0E */
	SceUInt32 tsHigh;			/* +0x10 */
	SceUInt32 tsLow;			/* +0x14 */
	int sock;				/* +0x18 */
} NpSigEchoEventData;

typedef struct NpSigImpsReqData {
	SceInt32 seqId;				/* +0x00 (+0x04 in NpSigImpsEvent) */
	void *from;				/* +0x04: fromNpId, or an error event's code */
	void *to;				/* +0x08: toNpId */
	SceInt32 msgType;			/* +0x0C */
	void *body;				/* +0x10 */
	SceSize bodySize;			/* +0x14 */
} NpSigImpsReqData;

typedef struct NpSigImpsEvent {
	SceInt32 kind;				/* +0x00: 1=req, 2=resp, 3=err */
	NpSigImpsReqData data;			/* +0x04..+0x1B */
} NpSigImpsEvent;

typedef void (*NpSigImpsCallback)(NpSigImpsEvent *ev);

typedef struct NetStunAuthOpt {
	SceInt32 useXorMapped;			/* +0x00 */
	SceUInt32 username;			/* +0x04 */
	SceUInt8 hmacKey[20];			/* +0x08..+0x1B */
	SceUInt32 customFlag;			/* +0x1C */
	const void *customData;			/* +0x20 */
	SceSize customLen;			/* +0x24 */
	SceUInt32 upnpMode;			/* +0x28 */
} NetStunAuthOpt;

typedef void (*NetStunCallback)(SceUInt32 stunCtxId, SceUInt32 reqArg, int event, void *data);

typedef struct NetStunNatResult {
	SceNetInAddr mappedAddr;		/* +0x00 */
	int mappingType;			/* +0x04 */
	int portPreserve;			/* +0x08 */
	int portDelta;				/* +0x0C */
	int upnpFlags;				/* +0x10 */
	SceNetInAddr upnpExtAddr;		/* +0x14 */
} NetStunNatResult;

/* Internal imports not in standard SDK headers */
extern int SceNetInternal_333F9CB3(int sock, unsigned int request, void *arg);
extern int SceNetInternal_689B9D7D(unsigned int *out);
extern int SceNetCtl_E8E8DF18(int *state);
extern int SceNetCtl_68C081D1(void *upnp);
extern int SceNetCtl_743E9FCE(void *upnp);
extern int SceNetCtl_9B678FEE(void *upnp);
extern int SceNetCtl_9CB6FEE1(void *upnp, int proto, SceUInt16 intPort, SceUInt16 extPort,
			      char **extIpOut, int *statusOut, int *flagsOut);
extern int SceNpCommon_256670D6(SceNpId *npId, int clear);
extern int SceNpCommon_9AEF645B(NpSigCalloutCtx *ctx, const char *name, SceSize stackSize,
				SceInt32 priority, SceInt32 affinity);
extern int SceNpCommon_48314C6E(NpSigCalloutCtx *ctx);
extern int SceNpCommon_40724BEA(NpSigCalloutCtx *ctx, NpSigCallout *callout, SceUInt64 delay,
				void (*func)(void *arg), void *arg);
extern int SceNpCommon_BDCD318E(NpSigCalloutCtx *ctx, NpSigCallout *callout, int *removed);
extern int SceThreadmgrCoredumpTime_sceKernelExitThread(int status);

/* np_signaling_api.c */
int sigMemGetInfo(SceNpSignalingMemoryInfo *memInfo);
int sigMemInit(SceSize size);
int sigMemTerm(void);
void *sigMemAlloc(SceSize size);
void sigMemFree(void *ptr);
NpSigGlobal *sigGetGlobal(void);
SceUInt16 sigGetDefaultPort(void);

/* np_signaling_core.c */
int _sce_net_i5_signaling_init(SceInt32 priority, SceInt32 affinity, SceSize stackSize);
int _sce_net_i5_signaling_term(void);
int _sce_net_i5_signaling_create_ctx(const SceNpId *npId, SceNpSignalingHandler handler, void *arg,
		     SceUInt32 *ctxIdOut);
int _sce_net_i5_signaling_destroy_ctx(SceUInt32 ctxId);
int sigCoreGetLocalNetInfoInternal(SceNpSignalingNetInfo *info);
int sigCoreGetLocalNetInfo(SceUInt32 ctxId, SceNpSignalingNetInfo *info);
int sigCoreCancelPeerNetInfo(SceUInt32 ctxId, SceUInt32 reqId);
int sigCoreGetPeerNetInfoResult(SceUInt32 ctxId, SceUInt32 reqId, SceNpSignalingNetInfo *info);
int sigCoreActivateConnection(SceUInt32 ctxId, const SceNpId *npId, SceUInt32 *connIdOut);
int sigCoreDeactivateConnection(SceUInt32 ctxId, SceUInt32 connId);
int sigCoreGetConnectionStatus(SceUInt32 ctxId, SceUInt32 connId, int *statusOut,
			       SceNetInAddr *addrOut, SceNetInPort_t *portOut);
int sigCoreGetConnectionInfo(SceUInt32 ctxId, SceUInt32 connId, int code,
			     SceNpSignalingConnectionInfo *info);
int _sce_net_i5_signaling_terminate_connection(SceUInt32 ctxId, SceUInt32 connId);
int sigCoreGetConnectionFromNpId(SceUInt32 ctxId, const SceNpId *npId, SceUInt32 *connIdOut);
int sigCoreGetConnectionFromPeerAddr(SceUInt32 ctxId, SceNetInAddr addr, SceNetInPort_t port,
				     SceUInt32 *connIdOut);
int sigCoreSetCtxOpt(SceUInt32 ctxId, int optname, int optval);
int sigCoreGetCtxOpt(SceUInt32 ctxId, int optname, int *optval);
void _sce_net_i5_signaling_timeout_handler(void *arg);
void _sce_net_i5_signaling_short_timer_handler(void *arg);
void sigCalloutPollImps(void *arg);
void _sce_net_i5_signaling_echo_request_timer(void *arg);
void _sce_net_i5_signaling_pp_probe_timer(void *arg);
void _sce_net_i5_signaling_call_handler(NpSigCtx *ctx, SceUInt32 subjectId, SceUInt16 event, int errorCode);
void _sce_net_i5_signaling_call_handler_all(NpSigConn *conn, SceUInt16 event, int errorCode);
int sigSendPipeMsg(SceUInt32 type, SceUInt32 id, SceUInt32 value, SceUInt32 extra);
void _sce_net_i5_signaling_stun_handler(SceUInt32 stunCtxId, SceUInt32 reqArg, int event, void *data);
int sigCoreStartEchoThread(void);
int _sce_net_i5_signaling_get_ctx(NpSigGlobal *g, SceUInt32 ctxId, NpSigCtx **ctxOut);
void _sce_net_i5_signaling_release_ctx(NpSigGlobal *g, NpSigCtx *ctx);
int _sce_net_i5_signaling_get_req(NpSigGlobal *g, SceUInt32 reqId, NpSigReq **reqOut);
int sigReqLookupBySeq(NpSigGlobal *g, SceInt32 seqId, NpSigReq **reqOut);
void _sce_net_i5_signaling_release_req(NpSigGlobal *g, NpSigReq *req);
int _sce_net_i5_signaling_add_new_req(NpSigGlobal *g, NpSigReq *req, SceUInt32 prefix, SceUInt32 *reqIdOut);
void sigReqRemoveById(NpSigGlobal *g, SceUInt32 reqId);
int _sce_net_i5_signaling_get_conn(NpSigGlobal *g, SceUInt32 connId, NpSigConn **connOut);
int sigConnLookupByIdAny(NpSigGlobal *g, SceUInt32 connId, NpSigConn **connOut);
int sigConnLookupBySeq(NpSigGlobal *g, SceInt32 seqId, NpSigConn **connOut);
int _sce_net_i5_signaling_get_conn_by_npid(NpSigGlobal *g, const SceNpId *localId, const SceNpId *peerId,
			NpSigConn **connOut);
int sigConnLookupByPeerAddr(NpSigGlobal *g, SceNetInAddr addr, SceNetInPort_t port,
			    NpSigConn **connOut);
void sigConnSetState(NpSigConn *conn, SceInt32 state);
SceUInt32 _sce_net_i5_signaling_random(void);
int _sce_net_i5_signaling_create_conn(NpSigGlobal *g, const SceNpId *localId, const SceNpId *peerId,
			NpSigConn **connOut);
void _sce_net_i5_signaling_free_ctx_entry(NpSigCtxRef *head);
void _sce_net_i5_signaling_free_clist(NpSigCandidate *head);
void _sce_net_i5_signaling_release_conn(NpSigGlobal *g, NpSigConn *conn);
NpSigCandidate *_sce_net_i5_signaling_search_clist(NpSigCandidate *head, SceNetInAddr addr, SceNetInPort_t port);
void _sce_net_i5_signaling_destroy_echo_socket(NpSigGlobal *g, NpSigConn *conn);
/* reason: 1 from the core's context release, 3 from the protocol and echo handlers; the body
 * never reads it */
void _sce_net_i5_signaling_conn_terminate_proc(NpSigGlobal *g, NpSigConn *conn, int errorCode, int reason);
NpSigCtxRef *_sce_net_i5_signaling_get_ctx_entry(NpSigConn *conn, SceUInt32 ctxId);
int _sce_net_i5_signaling_add_ctx_entry(NpSigGlobal *g, NpSigConn *conn, SceUInt32 ctxId);
int _sce_net_i5_signaling_del_ctx_entry(NpSigGlobal *g, NpSigConn *conn, SceUInt32 ctxId);
void _sce_net_i5_signaling_add_netinfo_result(NpSigGlobal *g, NpSigNetInfoResult *res);
int _sce_net_i5_signaling_get_netinfo_result(NpSigGlobal *g, SceUInt32 ctxId, SceUInt32 reqId, NpSigNetInfoResult **resOut);
void _sce_net_i5_signaling_clear_netinfo_result(NpSigGlobal *g, SceUInt32 ctxId);
int _sce_net_i5_signaling_get_local_addr(SceNetInAddr *addrOut);

/* np_signaling_echo.c */
int _sce_net_i5_signaling_create_echo_socket(NpSigGlobal *g, NpSigConn *conn);
int sigSendPeerEmptyMsg(NpSigConn *conn, int msgType);
void sigBuildEchoPacket(char *buf, SceUInt8 pktType, NpSigConn *conn, SceUInt32 tsHigh,
			SceUInt32 tsLow, SceUInt32 peerAddr, SceNetInPort_t peerPort);
int _sce_net_i5_signaling_send_pp_probe(NpSigGlobal *g, NpSigConn *conn);
void sigHandleEchoMsg(NpSigGlobal *g, NpSigPipeMsg msg);
int _sce_net_i5_signaling_echo_thread(SceSize args, void *argp);

/* np_signaling_proto.c */
int sigSendPeerMsg(NpSigConn *conn, int msgType, const NpSigPeerPayload *payload);
int sigCoreGetPeerNetInfo(SceUInt32 ctxId, const SceNpId *npId, SceUInt32 *reqIdOut);
void sigOnImpsEvent(NpSigImpsEvent *ev);
void _sce_net_i5_signaling_event_conn(NpSigGlobal *g, NpSigPipeMsg msg);

/* np_signaling_imps.c */
int sigImpsInit(NpSigImpsCallback cb);
int sigImpsTerm(void);
int sigImpsSendRequest(const SceNpId *fromId, const SceNpId *toId, int msgType, const void *body,
		       SceSize bodySize, int *seqIdOut);
int sigImpsSendResponse(int seqId, const SceNpId *fromId, const SceNpId *toId, int msgType,
			const void *body, SceSize bodySize);
int sigImpsSendError(int seqId, const SceNpId *fromId, const SceNpId *toId, int errorCode);
int sigImpsPoll(void);

/* np_signaling_raw_msg.cpp */
int sigRawMsgClientCreate(int type, SceSize maxSize, int queueCount);
int sigRawMsgClientDestroy(void);
void *sigRawMsgClientGet(void);
int sigRawMsgClientReceive(void *client, void *buf, SceSize size, int *receivedOut);
int sigRawMsgClientSend(void *client, const void *msg, SceSize size);

/* net_stun.c */
int _sce_net_stun_init(SceSize poolSize, SceUInt32 (*randFunc)(void));
int _sce_net_stun_term(void);
int _sce_net_stun_create_context(SceInt32 priority, SceInt32 affinity, const char *serverHost,
		     SceUInt16 serverPort, const NetStunAuthOpt *opt, NetStunCallback cb,
		     SceUInt32 *ctxIdOut);
int _sce_net_stun_destroy_context(SceUInt32 ctxId);
int _sce_net_stun_test_request_with_socket(SceUInt32 ctxId, int sock, SceUInt32 reqArg);
int _sce_net_stun_binding_request_with_socket(SceUInt32 ctxId, int sock, SceUInt32 reqArg);

#ifdef __cplusplus
}
#endif

#endif /* NP_SIGNALING_INTERNAL_H */
