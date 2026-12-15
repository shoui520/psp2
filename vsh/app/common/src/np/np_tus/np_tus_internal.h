/*
 * np_tus_internal.h: internal structures, IPC wire payloads, and prototypes
 * for SceNpTus (vs0:sys/external/np_tus.suprx).
 */
#ifndef NP_TUS_INTERNAL_H
#define NP_TUS_INTERNAL_H

#include <stddef.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <kernel/sysmem/memblock.h>
#include <libkernel/libkernel.h>
#include "../../../../../lowlayer/src/blocking_ipc/blocking_ipc_client.h"
#include <np/np_common.h>
#include <np/np_error.h>
#include <np/np_manager.h>
#include <np/np_tus.h>
#include <np/np_tss.h>

#define NP_TUS_MEM_POOL_SIZE		0x10000u
#define NP_TUS_MEM_BLOCK_TYPE		0x0C20D060u
#define NP_TUS_WORKER_STACK_SIZE	0x4000u
#define NP_TUS_WORK_QUEUE_DEPTH		32
#define NP_TUS_DEFAULT_TIMEOUT_USEC	60000000
#define NP_TUS_MIN_RESOLVE_USEC		1000000
#define NP_TUS_MIN_TRANSFER_USEC	10000000
#define NP_TUS_TITLE_CTX_ID_BASE	0x10000000
#define NP_TUS_TITLE_CTX_ID_LIMIT	0x1FFFFFFF
#define NP_TUS_DATA_CHUNK_SIZE		3072u
#define NP_TUS_IPC_BUF_SIZE		55296u

#define NP_TUS_SDK_VER_250		0x02500000
#define NP_TUS_SDK_VER_320		0x03200000
#define NP_TUS_SDK_VER_330		0x03300000

#define NP_TUS_IPMI_ERR_BUSY		(-2147351167)	/* 0x80020581 */
#define NP_TUS_IPMI_ERR_UNAVAILABLE	(-2147351165)	/* 0x80020583 */
#define NP_TUS_IPMI_ERR_NOT_CONNECTED	(-2147351286)	/* 0x8002050A */

#define NP_TUS_IPC_METHOD_OPEN		0x10020000u
#define NP_TUS_IPC_METHOD_CLOSE		0x10020001u
#define NP_TUS_IPC_METHOD_NOTIFY_TITLE	0x10020002u
#define NP_TUS_IPC_METHOD_SET_TIMEOUT	0x10020003u
#define NP_TUS_IPC_METHOD_BIND_MODE	0x10020004u
#define NP_TUS_IPC_METHOD_WORK		0x10020006u

enum NpTusWorkOp {
	NP_TUS_WORK_QUIT			= 0,
	NP_TUS_WORK_GET_MULTI_USER_VAR		= 1,
	NP_TUS_WORK_GET_MULTI_SLOT_VAR		= 2,
	NP_TUS_WORK_GET_MULTI_USER_STATUS	= 3,
	NP_TUS_WORK_GET_MULTI_SLOT_STATUS	= 4,
	NP_TUS_WORK_DELETE_MULTI_SLOT_VAR	= 5,
	NP_TUS_WORK_DELETE_MULTI_SLOT_DATA	= 6,
	NP_TUS_WORK_SET_MULTI_SLOT_VAR		= 7,
	NP_TUS_WORK_ADD_AND_GET_VAR		= 8,
	NP_TUS_WORK_TRY_AND_SET_VAR		= 9,
	NP_TUS_WORK_SET_DATA			= 10,
	NP_TUS_WORK_GET_DATA			= 11,
	NP_TUS_WORK_TSS_GET_DATA		= 12
};

enum NpTusListKind {
	NP_TUS_LIST_TITLE_CTX	= 0,
	NP_TUS_LIST_REQUEST	= 1
};

enum NpTusUserQueryMode {
	NP_TUS_USER_MODE_NPID		= 0,
	NP_TUS_USER_MODE_VUSER		= 1,
	NP_TUS_USER_MODE_FRIENDS	= 2,
	NP_TUS_USER_MODE_FRIENDS_SELF	= 3
};

struct NpTusTimeoutConfig {
	SceInt32 resolveRetry;
	SceInt32 resolveTimeout;
	SceInt32 connTimeout;
	SceInt32 sendTimeout;
	SceInt32 recvTimeout;
};

struct NpTusAllocNode {
	void *ptr;
	NpTusAllocNode *next;
};

struct NpTusTitleCtx {
	SceInt32 id;				/* +0x00 */
	SceInt32 refCount;			/* +0x04 */
	SceInt32 removed;			/* +0x08 */
	NpTusTitleCtx *next;			/* +0x0C */
	NpTusTitleCtx *prev;			/* +0x10 */
	SceNpCommunicationId commId;		/* +0x14 */
	SceNpCommunicationPassphrase passphrase;/* +0x20 */
	SceNpId selfNpId;			/* +0xA0 */
	NpTusTimeoutConfig timeout;		/* +0xC4 */
	SceInt32 bindMode;			/* +0xD8 */
};

struct NpTusStreamHeader {
	SceInt32 state;				/* +0x00 */
	SceSize transferred;			/* +0x04 */
	SceSize remaining;			/* +0x08 */
	SceInt32 callCount;			/* +0x0C */
	void *firstDataBuf;			/* +0x10 */
};

struct NpTusDataStreamState {
	NpTusStreamHeader hdr;			/* +0x00 (20 B) */
	SceUInt32 padBeforeStatus;		/* +0x14 */
	SceNpTusDataStatus status;		/* +0x18 (488 B) */
};

struct NpTssStreamState {
	NpTusStreamHeader hdr;			/* +0x00 (20 B) */
	SceSize *contentLengthOut;		/* +0x14 */
	SceNpTssDataStatus status;		/* +0x18 (16 B) */
};

struct NpTusRequestCtx {
	SceInt32 id;				/* +0x00 */
	SceInt32 refCount;			/* +0x04 */
	SceInt32 removed;			/* +0x08 */
	NpTusRequestCtx *next;			/* +0x0C */
	NpTusRequestCtx *prev;			/* +0x10 */
	SceInt32 aborted;			/* +0x14 */
	SceInt32 inProgress;			/* +0x18 */
	NpTusAllocNode *allocList;		/* +0x1C */
	NpTusTitleCtx titleCtx;			/* +0x20 (0xDC B) */
	SceInt32 asyncResult;			/* +0xFC */
	SceUID workSemaId;			/* +0x100 */
	SceUInt32 padBeforeMutex;		/* +0x104 */
	SceKernelLwMutexWork deleteMutex;	/* +0x108 (32 B) */
	void *inBuf0;				/* +0x128 */
	SceSize inSize0;			/* +0x12C */
	void *inBuf1;				/* +0x130 */
	SceSize inSize1;			/* +0x134 */
	void *inBuf2;				/* +0x138 */
	SceSize inSize2;			/* +0x13C */
	void *outBuf0;				/* +0x140 */
	SceSize outSize0;			/* +0x144 */
	void *outBuf1;				/* +0x148 */
	SceSize outSize1;			/* +0x14C */
	void *streamState;			/* +0x150 */
	SceInt32 completed;			/* +0x154 */
	SceUInt64 startTick;			/* +0x158 */
};

struct NpTusTitleNotifyParam {
	SceNpCommunicationId commId;
	SceNpCommunicationPassphrase passphrase;
};

struct NpTusCreateRequestParam {
	SceUID processId;
	SceNpId selfNpId;
	SceNpCommunicationId commId;
	SceNpCommunicationPassphrase passphrase;
	NpTusTimeoutConfig timeout;
	SceInt32 bindMode;
};

struct NpTusVarOutWrapper {
	SceInt32 reservedWord;
	SceNpTusVariable *variableArray;
	SceInt32 reservedTail;
};

struct NpTusSetMultiSlotVarPayload {
	SceInt32 reqId;				/* +0x00 */
	SceNpId selfNpId;			/* +0x04 */
	SceNpId targetNpId;			/* +0x28 */
	SceInt32 isVirtualUser;			/* +0x4C */
	SceNpCommunicationId commId;		/* +0x50 */
	SceNpTusSlotId *slotIdArray;		/* +0x5C */
	SceInt64 *variableArray;		/* +0x60 */
	SceInt32 arrayNum;			/* +0x64 */
};

struct NpTusMultiSlotPayload {
	SceInt32 reqId;				/* +0x00 */
	SceNpId selfNpId;			/* +0x04 */
	SceNpId targetNpId;			/* +0x28 */
	SceInt32 isVirtualUser;			/* +0x4C */
	SceNpCommunicationId commId;		/* +0x50 */
	SceNpTusSlotId *slotIdArray;		/* +0x5C */
	SceInt32 arrayNum;			/* +0x60 */
};

struct NpTusMultiUserPayload {
	SceInt32 reqId;				/* +0x00 */
	SceNpId selfNpId;			/* +0x04 */
	SceNpId *targetNpIdArray;		/* +0x28 */
	SceInt32 userQueryMode;			/* +0x2C */
	SceInt32 sortType;			/* +0x30 */
	SceNpCommunicationId commId;		/* +0x34 */
	SceNpTusSlotId slotId;			/* +0x40 */
	SceInt32 arrayNum;			/* +0x44 */
	SceUInt32 startSerialRank;		/* +0x48 */
};

struct NpTusAddAndGetVarPayload {
	SceInt32 reqId;				/* +0x00 */
	SceNpId selfNpId;			/* +0x04 */
	SceNpId targetNpId;			/* +0x28 */
	SceInt32 isVirtualUser;			/* +0x4C */
	SceNpCommunicationId commId;		/* +0x50 */
	SceNpTusSlotId slotId;			/* +0x5C */
	SceInt64 inVariable;			/* +0x60 */
	SceNpId isLastChangedAuthor;		/* +0x68 */
	SceUInt32 padBeforeDate;		/* +0x8C */
	SceRtcTick isLastChangedDate;		/* +0x90 */
	SceInt32 hasAuthor;			/* +0x98 */
	SceInt32 hasDate;			/* +0x9C */
};

struct NpTusTryAndSetVarPayload {
	SceInt32 reqId;				/* +0x00 */
	SceNpId selfNpId;			/* +0x04 */
	SceNpId targetNpId;			/* +0x28 */
	SceInt32 isVirtualUser;			/* +0x4C */
	SceNpCommunicationId commId;		/* +0x50 */
	SceNpTusSlotId slotId;			/* +0x5C */
	SceInt32 opeType;			/* +0x60 */
	SceUInt32 padBeforeVar;			/* +0x64 */
	SceInt64 variable;			/* +0x68 */
	SceInt64 compareValue;			/* +0x70 */
	SceNpId isLastChangedAuthor;		/* +0x78 */
	SceUInt32 padBeforeDate;		/* +0x9C */
	SceRtcTick isLastChangedDate;		/* +0xA0 */
	SceInt32 hasCompareValue;		/* +0xA8 */
	SceInt32 hasAuthor;			/* +0xAC */
	SceInt32 hasDate;			/* +0xB0 */
	SceUInt32 padTail;			/* +0xB4 */
};

struct NpTusSetDataPayload {
	SceInt32 reqId;				/* +0x00 */
	SceNpId selfNpId;			/* +0x04 */
	SceNpId targetNpId;			/* +0x28 */
	SceInt32 isVirtualUser;			/* +0x4C */
	SceNpCommunicationId commId;		/* +0x50 */
	SceNpTusSlotId slotId;			/* +0x5C */
	SceNpId isLastChangedAuthor;		/* +0x60 */
	SceUInt32 padBeforeDate;		/* +0x84 */
	SceRtcTick isLastChangedDate;		/* +0x88 */
	SceInt32 hasAuthor;			/* +0x90 */
	SceInt32 hasDate;			/* +0x94 */
	SceNpTusDataInfo info;			/* +0x98 */
	SceSize totalSize;			/* +0x220 */
	SceSize sendSize;			/* +0x224 */
	const void *data;			/* +0x228 */
	SceUInt32 padTail;			/* +0x22C */
};

struct NpTusGetDataPayload {
	SceInt32 reqId;				/* +0x00 */
	SceNpId selfNpId;			/* +0x04 */
	SceNpId targetNpId;			/* +0x28 */
	SceInt32 isVirtualUser;			/* +0x4C */
	SceNpCommunicationId commId;		/* +0x50 */
	SceNpTusSlotId slotId;			/* +0x5C */
	SceSize recvSize;			/* +0x60 */
};

struct NpTssGetDataPayload {
	SceInt32 reqId;				/* +0x00 */
	SceNpId selfNpId;			/* +0x04 */
	SceNpCommunicationId commId;		/* +0x28 */
	SceNpTssSlotId slotId;			/* +0x34 */
	SceSize maxSize;			/* +0x38 */
	SceSize recvSize;			/* +0x3C */
	SceNpTssIfModifiedSinceParam ifParam;	/* +0x40 */
	SceInt32 hasIfParam;			/* +0x50 */
	SceUInt32 padBeforeOffset;		/* +0x54 */
	SceOff offset;				/* +0x58 */
	SceInt32 hasOffset;			/* +0x60 */
	SceUInt32 padBeforeLastByte;		/* +0x64 */
	SceOff lastByte;			/* +0x68 */
	SceInt32 hasLastByte;			/* +0x70 */
	SceInt32 isSmallStorage;		/* +0x74 */
};

extern "C" {
int SceNpManager_96DF1B76(SceNpCommunicationConfig *commConf);

SceSize SceIpmi_296D44D4(const BlockingIpc::Client::Config *config);
int _ZN11BlockingIpc6Client6createEPPS0_PKNS0_6ConfigEPv(BlockingIpc::Client **clientOut, const BlockingIpc::Client::Config *config,
		     void *memory);
int _ZN11BlockingIpc6Client7connectEv(BlockingIpc::Client *client);
int _ZN11BlockingIpc6Client10disconnectEv(BlockingIpc::Client *client);
int _ZN11BlockingIpc6Client7destroyEv(BlockingIpc::Client *client);
IPMI::Client *SceIpmi_1372C7B7(BlockingIpc::Client *client);
int _ZN11BlockingIpc6Client13createRequestEPiPKvj(BlockingIpc::Client *client, int *reqIdOut, const void *param,
		     SceSize paramSize);
int _ZN11BlockingIpc6Client14destroyRequestEi(BlockingIpc::Client *client, int reqId);
int _ZN11BlockingIpc6Client12abortRequestEi(BlockingIpc::Client *client, int reqId);
}

/* np_tus_memory.cpp */
extern void *g_tusMspace;
int tusMemInit(SceSize size);
int tusMemTerm(void);
void *tusMemAlloc(SceSize size);
void tusMemFree(void *ptr);
int tusTrackAlloc(NpTusRequestCtx *req, void *ptr);

/* np_tus_list.cpp */
extern SceKernelLwMutexWork g_tusListMutex;
int tusListInit(void);
int tusListTerm(void);
int tusAddCtx(void *ctx, SceUInt32 listKind);
int tusFindCtx(void **ctxOut, SceInt32 id, SceUInt32 listKind, int removeFlag);
int tusRemoveCtx(void **ctxOut, SceInt32 id, SceUInt32 listKind);
int tusLookupTitleCtx(NpTusTitleCtx **ctxOut, SceInt32 id);
int tusLookupRequest(NpTusRequestCtx **ctxOut, SceInt32 id);
int tusReleaseTitleCtx(NpTusTitleCtx *ctx);
int tusReleaseRequest(NpTusRequestCtx *ctx);
int tusCreateRequestInternal(SceInt32 titleCtxId);

/* np_tus_ipc_client.cpp */
int tusIpcOpen(const SceUID *processId);
int tusIpcClose(void);
int tusIpcCreateRequest(int *reqIdOut, const NpTusCreateRequestParam *param);
int tusIpcDestroyRequest(int reqId);
int tusIpcAbortRequest(int reqId);
int tusIpcChangeBindMode(int reqId, SceInt32 bindMode);
int tusIpcSetTimeout(int reqId, const NpTusTimeoutConfig *timeout);
int tusIpcNotifyTitle(const NpTusTitleNotifyParam *param);
int tusIpcDispatchWork(SceInt32 opCode, int reqId, const void *inBuf0, SceSize inSize0,
		       const void *inBuf1, SceSize inSize1, const void *inBuf2, SceSize inSize2);

/* np_tus_ipc_stub.cpp */
int tusIpcStubOpen(IPMI::Client *client, const SceUID *processId);
int tusIpcStubClose(IPMI::Client *client, const SceUID *processId);
int tusIpcStubNotifyTitle(IPMI::Client *client, const NpTusTitleNotifyParam *param);
int tusIpcStubSetTimeout(IPMI::Client *client, int reqId, const NpTusTimeoutConfig *timeout);
int tusIpcStubChangeBindMode(IPMI::Client *client, int reqId, SceInt32 bindMode);
int tusIpcStubWork(IPMI::Client *client, SceUID processId, int reqId, SceInt32 stage,
		   SceInt32 opCode, SceSize inSize0A, SceSize inSize0B, const void *inBuf0,
		   SceSize inSize1A, SceSize inSize1B, const void *inBuf1,
		   SceSize inSize2A, SceSize inSize2B, const void *inBuf2,
		   SceSize outSize0Max, SceSize *outSize0Actual, void *outBuf0,
		   SceSize outSize1Max, SceSize *outSize1Actual, void *outBuf1);

#endif /* NP_TUS_INTERNAL_H */
