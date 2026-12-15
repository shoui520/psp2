/*
 * np_ranking_internal.h: internal structures, IPC wire payloads, and prototypes
 * for SceNpScore (vs0:sys/external/np_ranking.suprx).
 */
#ifndef NP_RANKING_INTERNAL_H
#define NP_RANKING_INTERNAL_H

#include <stddef.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <kernel/sysmem/memblock.h>
#include <libkernel/libkernel.h>
#include "../../../../../lowlayer/src/blocking_ipc/blocking_ipc_client.h"
#include <np/np_common.h>
#include <np/np_error.h>
#include <np/np_manager.h>
#include <np/np_ranking.h>

#define NP_SCORE_MEM_POOL_SIZE		0x10000u
#define NP_SCORE_MEM_BLOCK_TYPE		0x0C20D060u
#define NP_SCORE_WORKER_STACK_SIZE	0x4000u
#define NP_SCORE_WORK_QUEUE_DEPTH	32
#define NP_SCORE_DEFAULT_TIMEOUT_USEC	60000000
#define NP_SCORE_MIN_RESOLVE_USEC	1000000
#define NP_SCORE_MIN_TRANSFER_USEC	10000000
#define NP_SCORE_TITLE_CTX_ID_BASE	0x10000000
#define NP_SCORE_TITLE_CTX_ID_LIMIT	0x1FFFFFFF
#define NP_SCORE_GAME_DATA_CHUNK_SIZE	2048u

#define NP_SCORE_SDK_VER_310		0x03100000u
#define NP_SCORE_SDK_VER_330		0x03300000u
#define NP_SCORE_SDK_VER_350		0x03500000u

#define NP_SCORE_IPMI_ERR_BUSY		(-2147351167)	/* 0x80020581 */
#define NP_SCORE_IPMI_ERR_UNAVAILABLE	(-2147351165)	/* 0x80020583 */
#define NP_SCORE_IPMI_ERR_NOT_CONNECTED	(-2147351286)	/* 0x8002050A */

#define NP_SCORE_IPC_METHOD_OPEN		0x10010000u
#define NP_SCORE_IPC_METHOD_CLOSE		0x10010001u
#define NP_SCORE_IPC_METHOD_NOTIFY_TITLE	0x10010002u
#define NP_SCORE_IPC_METHOD_SET_TIMEOUT		0x10010003u
#define NP_SCORE_IPC_METHOD_CHANGE_BIND_MODE	0x10010004u
#define NP_SCORE_IPC_METHOD_ENQUEUE_WORK	0x10010005u
#define NP_SCORE_IPC_METHOD_GET_RESULT		0x10010006u
#define NP_SCORE_IPC_METHOD_GET_RESULT_RANGE	0x10010007u

enum NpScoreWorkOp {
	NP_SCORE_WORK_GET_BOARD_INFO		= 0,
	NP_SCORE_WORK_RECORD_SCORE		= 1,
	NP_SCORE_WORK_RECORD_GAME_DATA		= 2,
	NP_SCORE_WORK_GET_GAME_DATA		= 3,
	NP_SCORE_WORK_GET_RANKING_BY_NPID	= 4,
	NP_SCORE_WORK_GET_RANKING_BY_RANGE	= 5,
	NP_SCORE_WORK_FILTER_COMMENT		= 6,
	NP_SCORE_WORK_QUIT			= 7
};

enum NpScoreListKind {
	NP_SCORE_LIST_TITLE_CTX	= 0,
	NP_SCORE_LIST_REQUEST	= 1
};

struct NpScoreTimeoutConfig {
	SceInt32 resolveRetry;
	SceInt32 resolveTimeout;
	SceInt32 connTimeout;
	SceInt32 sendTimeout;
	SceInt32 recvTimeout;
};

struct NpScoreAllocNode {
	void *ptr;
	NpScoreAllocNode *next;
};

struct NpScoreTitleCtx {
	SceInt32 id;				/* +0x00 */
	SceInt32 refCount;			/* +0x04 */
	SceInt32 removed;			/* +0x08 */
	NpScoreTitleCtx *next;			/* +0x0C */
	NpScoreTitleCtx *prev;			/* +0x10 */
	SceNpCommunicationId commId;		/* +0x14 */
	SceNpCommunicationPassphrase passphrase;/* +0x20 */
	SceNpId selfNpId;			/* +0xA0 */
	SceNpScorePcId pcId;			/* +0xC4 */
	NpScoreTimeoutConfig timeout;		/* +0xC8 */
	SceInt32 bindMode;			/* +0xDC */
};

struct NpScoreRequestCtx {
	SceInt32 id;				/* +0x00 */
	SceInt32 refCount;			/* +0x04 */
	SceInt32 removed;			/* +0x08 */
	NpScoreRequestCtx *next;		/* +0x0C */
	NpScoreRequestCtx *prev;		/* +0x10 */
	SceInt32 aborted;			/* +0x14 */
	SceInt32 reservedWord;			/* +0x18 */
	NpScoreAllocNode *allocList;		/* +0x1C */
	NpScoreTitleCtx titleCtx;		/* +0x20 (0xE0 bytes) */
	SceInt32 asyncResult;			/* +0x100 */
	SceUID workSemaId;			/* +0x104 */
	SceKernelLwMutexWork deleteMutex;	/* +0x108 */
	SceInt32 completed;			/* +0x128 */
	void *payload;				/* +0x12C */
	union {
		SceNpScoreBoardInfo *boardInfo;
		SceNpScoreRankNumber *tmpRank;
		const void *uploadData;
		struct {
			void *data;
			SceSize *totalSize;
		} getGameData;
		struct {
			void *rankArray;
			SceNpScoreComment *commentArray;
			SceNpScoreGameInfo *infoArray;
			SceNpScoreRankNumber *totalRecord;
			SceRtcTick *lastSortDate;
			SceNpScoreRankNumber *hits;
		} ranking;
		struct {
			char *sanitizedComment;
			SceSize commentLen;
		} sanitize;
	} out;					/* +0x130..+0x147 */
};

struct NpScoreTitleNotifyParam {
	SceNpCommunicationId commId;
	SceNpCommunicationPassphrase passphrase;
};

struct NpScoreCreateRequestParam {
	SceNpId selfNpId;
	SceNpCommunicationId commId;
	SceNpCommunicationPassphrase passphrase;
	NpScoreTimeoutConfig timeout;
	SceInt32 bindMode;
};

struct NpScoreBoardInfoPayload {
	SceInt32 reqId;
	SceNpId selfNpId;
	SceNpCommunicationId commId;
	SceNpScoreBoardId boardId;
	SceUInt8 padTail[8];
};

struct NpScoreRecordScorePayload {
	SceInt32 reqId;
	SceNpId selfNpId;
	SceNpCommunicationId commId;
	SceNpScoreBoardId boardId;
	SceNpScorePcId pcId;
	SceUInt32 padBeforeScore;
	SceNpScoreValue scoreValue;
	SceNpScoreComment comment;
	SceNpScoreGameInfo gameInfo;
	SceInt32 hasTmpRank;
	SceUInt32 padBeforeCompareDate;
	SceRtcTick compareDate;
	SceInt32 hasCompareDate;
	SceUInt32 padTail;
};

struct NpScoreRecordScoreResult {
	SceInt32 reqId;
	SceNpScoreRankNumber tmpRank;
};

struct NpScoreRecordGameDataPayload {
	SceInt32 reqId;
	SceNpId selfNpId;
	SceNpCommunicationId commId;
	SceNpScoreBoardId boardId;
	SceNpScorePcId pcId;
	SceUInt32 padBeforeScore;
	SceNpScoreValue scoreValue;
	SceSize totalSize;
	SceSize sendSize;
	SceUInt8 chunkBytes[NP_SCORE_GAME_DATA_CHUNK_SIZE];
};

struct NpScoreGetGameDataPayload {
	SceInt32 reqId;
	SceNpId selfNpId;
	SceNpCommunicationId commId;
	SceNpId targetNpId;
	SceNpScoreBoardId boardId;
	SceNpScorePcId pcId;
	SceSize recvSize;
};

struct NpScoreGetGameDataResult {
	SceInt32 reqId;
	SceUInt8 chunkBytes[NP_SCORE_GAME_DATA_CHUNK_SIZE];
	SceSize totalSize;
	SceSize recvSize;
};

struct NpScoreGetRankingByNpIdPayload {
	SceInt32 reqId;
	SceNpId selfNpId;
	SceNpCommunicationId commId;
	SceNpScoreBoardId boardId;
	SceNpScoreNpIdPcId targets[SCE_NP_SCORE_MAX_NPID_NUM_PER_REQUEST];
	SceInt32 wantComment;
	SceInt32 wantGameInfo;
	SceSize arrayNum;
};

struct NpScoreGetRankingByNpIdResult {
	SceInt32 reqId;
	SceUInt32 alignPad;
	SceNpScorePlayerRankData rankArray[SCE_NP_SCORE_MAX_NPID_NUM_PER_REQUEST];
	SceNpScoreComment commentArray[SCE_NP_SCORE_MAX_NPID_NUM_PER_REQUEST];
	SceNpScoreGameInfo gameInfoArray[SCE_NP_SCORE_MAX_NPID_NUM_PER_REQUEST];
	SceUInt32 padBeforeSortDate[2];
	SceRtcTick lastSortDate;
	SceNpScoreRankNumber totalRecord;
	SceUInt32 padTail;
};

struct NpScoreGetRankingByRangePayload {
	SceInt32 reqId;
	SceNpId selfNpId;
	SceNpCommunicationId commId;
	SceNpScoreBoardId boardId;
	SceNpScorePcId pcId;
	SceNpScoreRankNumber startSerialRank;
	SceInt32 wantComment;
	SceInt32 wantGameInfo;
	SceUInt32 unusedRangeWord;
	SceInt32 friendsScope;
	SceSize arrayNum;
};

struct NpScoreGetRankingByRangeResult {
	SceInt32 reqId;
	SceUInt32 alignPad;
	SceNpScoreRankData rankArray[SCE_NP_SCORE_MAX_RANGE_NUM_PER_REQUEST];
	SceNpScoreComment commentArray[SCE_NP_SCORE_MAX_RANGE_NUM_PER_REQUEST];
	SceNpScoreGameInfo gameInfoArray[SCE_NP_SCORE_MAX_RANGE_NUM_PER_REQUEST];
	SceUInt32 padBeforeSortDate[2];
	SceRtcTick lastSortDate;
	SceNpScoreRankNumber totalRecord;
	SceNpScoreRankNumber hits;
};

struct NpScoreFilterCommentPayload {
	SceInt32 reqId;
	SceNpId selfNpId;
	SceNpCommunicationId commId;
	char comment[SCE_NP_SCORE_CENSOR_COMMENT_MAXLEN + 1];
	SceInt32 isSanitize;
	SceUInt32 padTail;
};

struct NpScoreFilterCommentResult {
	SceInt32 reqId;
	char comment[SCE_NP_SCORE_SANITIZE_COMMENT_MAXLEN + 1];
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

/* np_ranking_memory.cpp */
extern void *g_scoreMspace;
int scoreMemInit(SceSize size);
int scoreMemTerm(void);
void *scoreMemAlloc(SceSize size);
void scoreMemFree(void *ptr);

/* np_ranking_list.cpp */
int scoreListInit(void);
int scoreListTerm(void);
int scoreAddCtx(void *ctx, SceUInt32 listKind);
int scoreFindCtx(void **ctxOut, SceInt32 id, SceUInt32 listKind, int removeFlag);
int scoreRemoveCtx(void **ctxOut, SceInt32 id, SceUInt32 listKind);
int scoreLookupTitleCtx(NpScoreTitleCtx **ctxOut, SceInt32 id);
int scoreLookupRequest(NpScoreRequestCtx **ctxOut, SceInt32 id);
int scoreReleaseTitleCtx(NpScoreTitleCtx *ctx);
int scoreReleaseRequest(NpScoreRequestCtx *ctx);
int scoreCreateRequestInternal(SceInt32 titleCtxId);

/* np_ranking_ipc_client.cpp */
int scoreIpcOpen(void *initFlag);
int scoreIpcClose(void);
int scoreIpcCreateRequest(int *reqIdOut, const NpScoreCreateRequestParam *param);
int scoreIpcDestroyRequest(int reqId);
int scoreIpcAbortRequest(int reqId);
int scoreIpcNotifyTitle(const NpScoreTitleNotifyParam *param);
int scoreIpcChangeBindMode(int reqId, SceInt32 bindMode);
int scoreIpcSetTimeout(int reqId, const NpScoreTimeoutConfig *timeout);
int scoreIpcCallSimple(SceInt32 opCode, int reqId, const void *inBuf, SceSize inSize,
		       void *outBuf, SceSize outSize);
int scoreIpcGetBoardInfo(int reqId, const NpScoreBoardInfoPayload *payload,
			 SceNpScoreBoardInfo *boardInfo);
int scoreIpcRecordScore(int reqId, const NpScoreRecordScorePayload *payload,
			NpScoreRecordScoreResult *res);
int scoreIpcFilterComment(int reqId, const NpScoreFilterCommentPayload *payload,
			  NpScoreFilterCommentResult *res);
int scoreIpcGetRankingByRange(int reqId, const NpScoreGetRankingByRangePayload *payload,
			      SceNpScoreRankData *rankArray, SceNpScoreComment *commentArray,
			      SceNpScoreGameInfo *infoArray, SceNpScoreRankNumber *totalRecord,
			      SceRtcTick *lastSortDate, SceNpScoreRankNumber *hits);
int scoreIpcGetRankingByNpId(int reqId, const NpScoreGetRankingByNpIdPayload *payload,
			     SceNpScorePlayerRankData *rankArray, SceNpScoreComment *commentArray,
			     SceNpScoreGameInfo *infoArray, SceNpScoreRankNumber *totalRecord,
			     SceRtcTick *lastSortDate);
int scoreIpcRecordGameData(int reqId, NpScoreRecordGameDataPayload *payload, void *resBuf,
			   const void *data);
int scoreIpcGetGameData(int reqId, NpScoreGetGameDataPayload *payload,
			NpScoreGetGameDataResult *res, void *data);

/* np_ranking_ipc_stub.cpp */
int scoreIpcStubOpen(IPMI::Client *client, const void *initFlag);
int scoreIpcStubClose(IPMI::Client *client, const void *closeFlag);
int scoreIpcStubNotifyTitle(IPMI::Client *client, const NpScoreTitleNotifyParam *param);
int scoreIpcStubSetTimeout(IPMI::Client *client, int reqId, const NpScoreTimeoutConfig *timeout);
int scoreIpcStubChangeBindMode(IPMI::Client *client, int reqId, SceInt32 bindMode);
int scoreIpcStubEnqueueWork(IPMI::Client *client, int reqId, SceInt32 opCode, SceSize opSize,
			    SceSize payloadSize, const void *payload);
int scoreIpcStubGetResult(IPMI::Client *client, int reqId, SceSize maxReadSize,
			  SceSize *actualReadSize, void *outBuf);
int scoreIpcStubGetResultRange(IPMI::Client *client, int reqId, SceUInt32 readOffset,
			       SceInt32 clearAfterRead, SceSize maxReadSize,
			       SceSize *actualReadSize, void *outBuf);

#endif /* NP_RANKING_INTERNAL_H */
