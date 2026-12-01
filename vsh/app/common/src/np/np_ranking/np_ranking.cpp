/*
 * np_ranking.cpp: SceNpScore public API and asynchronous worker thread.
 */
#include "np_ranking_internal.h"

struct NpScoreWorkItem {
	SceInt32 opCode;
	SceInt32 reqId;
};

static int s_scoreInitialized = 0;
static SceUID s_scoreWorkerThreadId = 0;
static SceUID s_scoreWorkSemaId = -1;
static int s_scoreWorkWriteIdx = 0;
static int s_scoreWorkReadIdx = 0;
static NpScoreWorkItem s_scoreWorkQueue[NP_SCORE_WORK_QUEUE_DEPTH];
static SceKernelLwMutexWork s_scoreWorkMutex;

static int scoreWorkerThread(SceSize args, void *argp);

static inline int scoreEnqueueWork(SceInt32 opCode, const NpScoreRequestCtx *req)
{
	int ret = sceKernelLockLwMutex(&s_scoreWorkMutex, 1, NULL);
	if (ret < 0)
		return ret;

	sceKernelSignalSema(s_scoreWorkSemaId, 1);
	s_scoreWorkQueue[s_scoreWorkWriteIdx].opCode = opCode;
	if (req != NULL)
		s_scoreWorkQueue[s_scoreWorkWriteIdx].reqId = req->id;
	s_scoreWorkWriteIdx++;
	if (s_scoreWorkWriteIdx == NP_SCORE_WORK_QUEUE_DEPTH)
		s_scoreWorkWriteIdx = 0;
	sceKernelUnlockLwMutex(&s_scoreWorkMutex, 1);
	return 0;
}

extern "C" int sceNpScoreInit(SceInt32 threadPriority, SceInt32 cpuAffinityMask, void *option)
{
	(void)option;
	SceUInt32 ipcInitFlag;
	int ret;

	if (s_scoreInitialized == 1) {
		ret = SCE_NP_COMMUNITY_ERROR_ALREADY_INITIALIZED;
	} else {
		ret = scoreMemInit(NP_SCORE_MEM_POOL_SIZE);
		if (ret >= 0) {
			ret = scoreListInit();
			if (ret >= 0) {
				SceUID semaId = sceKernelCreateSema("SceNpScoreGame", 0, 0,
								    NP_SCORE_WORK_QUEUE_DEPTH,
								    NULL);
				ret = semaId;
				if (semaId >= 0) {
					s_scoreWorkSemaId = semaId;
					ret = sceKernelCreateLwMutex(&s_scoreWorkMutex,
								     "SceNpScore", 2u, 0, NULL);
					if (ret >= 0) {
						ret = scoreIpcOpen(&ipcInitFlag);
						if (ret >= 0) {
							SceUID threadId = sceKernelCreateThread(
								"SceNpScoreWorker",
								scoreWorkerThread, threadPriority,
								NP_SCORE_WORKER_STACK_SIZE, 0,
								cpuAffinityMask, NULL);
							ret = threadId;
							if (threadId >= 0) {
								s_scoreWorkerThreadId = threadId;
								ret = sceKernelStartThread(
									threadId, 0, NULL);
								if (ret >= 0) {
									s_scoreInitialized = 1;
									return 0;
								}
							}
							scoreIpcClose();
						}
					}
				}
			}
		}
	}

	if (ret != SCE_NP_COMMUNITY_ERROR_ALREADY_INITIALIZED) {
		if (s_scoreWorkSemaId != -1) {
			sceKernelDeleteSema(s_scoreWorkSemaId);
			s_scoreWorkSemaId = -1;
		}
		if (s_scoreWorkerThreadId != 0) {
			sceKernelDeleteThread(s_scoreWorkerThreadId);
			s_scoreWorkerThreadId = 0;
		}
	}
	return ret;
}

extern "C" int sceNpScoreTerm(void)
{
	int stat;
	SceUInt timeout = NP_SCORE_DEFAULT_TIMEOUT_USEC;

	if (s_scoreInitialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	scoreListTerm();
	if (sceKernelLockLwMutex(&s_scoreWorkMutex, 1, NULL) >= 0) {
		sceKernelSignalSema(s_scoreWorkSemaId, 1);
		s_scoreWorkQueue[s_scoreWorkWriteIdx].opCode = NP_SCORE_WORK_QUIT;
		s_scoreWorkWriteIdx++;
		if (s_scoreWorkWriteIdx == NP_SCORE_WORK_QUEUE_DEPTH)
			s_scoreWorkWriteIdx = 0;
		sceKernelUnlockLwMutex(&s_scoreWorkMutex, 1);
	}
	sceKernelWaitThreadEnd(s_scoreWorkerThreadId, &stat, &timeout);
	sceKernelDeleteThread(s_scoreWorkerThreadId);
	s_scoreWorkerThreadId = -1;
	sceKernelDeleteSema(s_scoreWorkSemaId);
	s_scoreWorkSemaId = -1;
	sceKernelDeleteLwMutex(&s_scoreWorkMutex);
	scoreIpcClose();
	int ret = scoreMemTerm();
	s_scoreInitialized = 0;
	return ret;
}

extern "C" int sceNpScoreCreateTitleCtx(const SceNpCommunicationId *titleId,
					const SceNpCommunicationPassphrase *passphrase,
					const SceNpId *selfNpId)
{
	SceNpCommunicationConfig commConf;
	SceNpId localNpId;
	NpScoreTitleNotifyParam notifyParam;

	if (s_scoreInitialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	if (titleId == NULL || passphrase == NULL) {
		int ret = SceNpManager_96DF1B76(&commConf);
		if (ret < 0)
			return ret;
		titleId = commConf.commId;
		passphrase = commConf.commPassphrase;
		if (titleId == NULL || passphrase == NULL)
			return SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
	}

	if (selfNpId == NULL) {
		int ret = sceNpManagerGetNpId(&localNpId);
		if (ret < 0)
			return ret;
		selfNpId = &localNpId;
	}

	NpScoreTitleCtx *ctx = (NpScoreTitleCtx *)scoreMemAlloc(sizeof(NpScoreTitleCtx));
	if (ctx == NULL)
		return SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;

	sceClibMemset(ctx, 0, sizeof(NpScoreTitleCtx));
	sceClibMemcpy_safe(&ctx->commId, titleId, sizeof(ctx->commId));
	sceClibMemcpy_safe(&ctx->passphrase, passphrase, sizeof(ctx->passphrase));
	sceClibMemcpy_safe(&ctx->selfNpId, selfNpId, sizeof(ctx->selfNpId));
	ctx->timeout.sendTimeout = NP_SCORE_DEFAULT_TIMEOUT_USEC;
	ctx->timeout.recvTimeout = NP_SCORE_DEFAULT_TIMEOUT_USEC;
	ctx->bindMode = SCE_NP_SCORE_BINDMODE_DEFAULT;

	sceClibMemcpy_safe(&notifyParam.commId, titleId, sizeof(notifyParam.commId));
	sceClibMemcpy_safe(&notifyParam.passphrase, passphrase, sizeof(notifyParam.passphrase));
	int ret = scoreIpcNotifyTitle(&notifyParam);
	if (ret >= 0) {
		ret = scoreAddCtx(ctx, NP_SCORE_LIST_TITLE_CTX);
		if (ret >= 0)
			return ctx->id;
	}

	scoreMemFree(ctx);
	return ret;
}

extern "C" int sceNpScoreDeleteTitleCtx(SceInt32 titleCtxId)
{
	if (s_scoreInitialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	void *ctx = NULL;
	int ret = scoreRemoveCtx(&ctx, titleCtxId, NP_SCORE_LIST_TITLE_CTX);
	if (ctx != NULL)
		scoreReleaseTitleCtx((NpScoreTitleCtx *)ctx);
	return ret;
}

extern "C" int sceNpScoreCreateRequest(SceInt32 titleCtxId)
{
	if (s_scoreInitialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	return scoreCreateRequestInternal(titleCtxId);
}

extern "C" int sceNpScoreDeleteRequest(SceInt32 reqId)
{
	if (s_scoreInitialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	void *req = NULL;
	int ret = scoreRemoveCtx(&req, reqId, NP_SCORE_LIST_REQUEST);
	if (req != NULL)
		scoreReleaseRequest((NpScoreRequestCtx *)req);
	return ret;
}

extern "C" int sceNpScoreAbortRequest(SceInt32 reqId)
{
	if (s_scoreInitialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	NpScoreRequestCtx *req = NULL;
	int ret = scoreLookupRequest(&req, reqId);
	if (ret >= 0) {
		ret = sceKernelLockLwMutex(&req->deleteMutex, 1, NULL);
		if (ret >= 0) {
			req->aborted = 1;
			sceKernelUnlockLwMutex(&req->deleteMutex, 1);
			ret = scoreIpcAbortRequest(reqId);
		}
	}
	if (req != NULL)
		scoreReleaseRequest(req);
	return ret;
}

extern "C" int sceNpScoreSetTimeout(SceInt32 id, SceInt32 resolveRetry, SceInt32 resolveTimeout,
				    SceInt32 connTimeout, SceInt32 sendTimeout,
				    SceInt32 recvTimeout)
{
	NpScoreRequestCtx *req = NULL;
	NpScoreTitleCtx *titleCtx = NULL;
	NpScoreTimeoutConfig timeout;

	if (s_scoreInitialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	if (resolveRetry < 0 ||
	    (resolveTimeout != 0 && resolveTimeout < NP_SCORE_MIN_RESOLVE_USEC) ||
	    (connTimeout != 0 && connTimeout < NP_SCORE_MIN_TRANSFER_USEC) ||
	    (recvTimeout != 0 && recvTimeout < NP_SCORE_MIN_TRANSFER_USEC) ||
	    (sendTimeout != 0 && sendTimeout < NP_SCORE_MIN_TRANSFER_USEC))
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;

	timeout.resolveRetry = resolveRetry;
	timeout.resolveTimeout = resolveTimeout;
	timeout.connTimeout = connTimeout;
	timeout.sendTimeout = (sendTimeout == 0) ? NP_SCORE_DEFAULT_TIMEOUT_USEC : sendTimeout;
	timeout.recvTimeout = (recvTimeout == 0) ? NP_SCORE_DEFAULT_TIMEOUT_USEC : recvTimeout;

	if (id > NP_SCORE_TITLE_CTX_ID_BASE && id < NP_SCORE_TITLE_CTX_ID_LIMIT) {
		int ret = scoreLookupTitleCtx(&titleCtx, id);
		if (ret < 0)
			return ret;
		sceClibMemcpy_safe(&titleCtx->timeout, &timeout, sizeof(timeout));
		scoreReleaseTitleCtx(titleCtx);
	} else {
		int ret = scoreLookupRequest(&req, id);
		if (ret < 0)
			return ret;
		sceClibMemcpy_safe(&req->titleCtx.timeout, &timeout, sizeof(timeout));
		scoreIpcSetTimeout(id, &timeout);
		scoreReleaseRequest(req);
	}
	return 0;
}

extern "C" int sceNpScoreChangeModeForOtherSaveDataOwners(SceInt32 ctxId, SceInt32 mode)
{
	NpScoreRequestCtx *req = NULL;
	NpScoreTitleCtx *titleCtx = NULL;

	if (s_scoreInitialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	if ((mode & ~SCE_NP_SCORE_BINDMODE_RDWR) != 0)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;

	if (ctxId > NP_SCORE_TITLE_CTX_ID_BASE && ctxId < NP_SCORE_TITLE_CTX_ID_LIMIT) {
		int ret = scoreLookupTitleCtx(&titleCtx, ctxId);
		if (ret < 0)
			return ret;
		titleCtx->bindMode = mode;
		scoreReleaseTitleCtx(titleCtx);
	} else {
		int ret = scoreLookupRequest(&req, ctxId);
		if (ret < 0)
			return ret;
		req->titleCtx.bindMode = mode;
		scoreReleaseRequest(req);
		ret = scoreIpcChangeBindMode(ctxId, mode);
		if (ret < 0)
			return ret;
	}
	return 0;
}

extern "C" int sceNpScoreSetPlayerCharacterId(SceInt32 id, SceNpScorePcId pcId)
{
	NpScoreRequestCtx *req = NULL;
	NpScoreTitleCtx *titleCtx = NULL;

	if (s_scoreInitialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	if (pcId < 0)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;

	if (id > NP_SCORE_TITLE_CTX_ID_BASE && id < NP_SCORE_TITLE_CTX_ID_LIMIT) {
		int ret = scoreLookupTitleCtx(&titleCtx, id);
		if (ret < 0)
			return ret;
		titleCtx->pcId = pcId;
		scoreReleaseTitleCtx(titleCtx);
	} else {
		int ret = scoreLookupRequest(&req, id);
		if (ret < 0)
			return ret;
		req->titleCtx.pcId = pcId;
		scoreReleaseRequest(req);
	}
	return 0;
}

extern "C" int sceNpScoreWaitAsync(SceInt32 id, SceInt32 *result)
{
	if (s_scoreInitialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	NpScoreRequestCtx *req = NULL;
	int ret = scoreLookupRequest(&req, id);
	if (ret >= 0) {
		if (req->completed != 0 ||
		    (ret = sceKernelWaitSema(req->workSemaId, 1, NULL)) >= 0) {
			if (result != NULL)
				*result = req->asyncResult;
			ret = 0;
		}
	}
	if (req != NULL)
		scoreReleaseRequest(req);
	return ret;
}

extern "C" int sceNpScorePollAsync(SceInt32 reqId, SceInt32 *result)
{
	if (s_scoreInitialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	NpScoreRequestCtx *req = NULL;
	int ret = scoreLookupRequest(&req, reqId);
	if (ret >= 0) {
		if (sceKernelPollSema(req->workSemaId, 1) >= 0 || req->completed != 0) {
			if (result != NULL)
				*result = req->asyncResult;
			ret = 0;
		} else {
			ret = 1;
		}
	}
	if (req != NULL)
		scoreReleaseRequest(req);
	return ret;
}

static int scoreGetBoardInfoCommon(SceInt32 reqId, SceNpScoreBoardId boardId,
				   SceNpScoreBoardInfo *boardInfo, int isAsync, void *option)
{
	if (s_scoreInitialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
	if (option != NULL)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;

	NpScoreRequestCtx *req = NULL;
	int ret;
	if (SceLibKernel_9F793F84() >= NP_SCORE_SDK_VER_350 && boardInfo == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
	} else {
		ret = scoreLookupRequest(&req, reqId);
		if (ret >= 0) {
			NpScoreBoardInfoPayload payload;
			req->completed = 0;
			payload.reqId = reqId;
			payload.boardId = boardId;
			sceClibMemcpy_safe(&payload.selfNpId, &req->titleCtx.selfNpId,
					   sizeof(payload.selfNpId));
			sceClibMemcpy_safe(&payload.commId, &req->titleCtx.commId,
					   sizeof(payload.commId));
			req->out.boardInfo = boardInfo;

			void *heapPayload = scoreMemAlloc(sizeof(payload));
			req->payload = heapPayload;
			if (heapPayload != NULL) {
				sceClibMemcpy_safe(heapPayload, &payload, sizeof(payload));
				ret = scoreEnqueueWork(NP_SCORE_WORK_GET_BOARD_INFO, req);
			} else {
				ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
			}

			if (ret >= 0 && isAsync == 0) {
				ret = sceKernelWaitSema(req->workSemaId, 1, NULL);
				if (ret >= 0)
					ret = req->asyncResult;
			}
		}
	}

	if (req != NULL)
		scoreReleaseRequest(req);
	return ret;
}

extern "C" int sceNpScoreGetBoardInfo(SceInt32 reqId, SceNpScoreBoardId boardId,
				      SceNpScoreBoardInfo *boardInfo, void *option)
{
	return scoreGetBoardInfoCommon(reqId, boardId, boardInfo, 0, option);
}

extern "C" int sceNpScoreGetBoardInfoAsync(SceInt32 reqId, SceNpScoreBoardId boardId,
					   SceNpScoreBoardInfo *boardInfo, void *option)
{
	return scoreGetBoardInfoCommon(reqId, boardId, boardInfo, 1, option);
}

static int scoreRecordScoreCommon(SceInt32 reqId, SceNpScoreBoardId boardId, SceNpScoreValue score,
				  const SceNpScoreComment *scoreComment,
				  const SceNpScoreGameInfo *gameInfo, SceNpScoreRankNumber *tmpRank,
				  const SceRtcTick *compareDate, int isAsync, void *option)
{
	NpScoreRequestCtx *req = NULL;

	if (s_scoreInitialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
	if (option != NULL)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
	if (gameInfo != NULL && gameInfo->infoSize > SCE_NP_SCORE_GAMEINFO_MAXSIZE)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;

	int ret = scoreLookupRequest(&req, reqId);
	if (ret >= 0) {
		NpScoreRecordScorePayload payload;
		req->completed = 0;
		sceClibMemset(&payload, 0, sizeof(payload));
		payload.boardId = boardId;
		payload.scoreValue = score;
		if (scoreComment != NULL)
			payload.comment = *scoreComment;
		if (gameInfo != NULL)
			payload.gameInfo = *gameInfo;
		payload.selfNpId = req->titleCtx.selfNpId;
		payload.commId = req->titleCtx.commId;
		payload.reqId = reqId;
		payload.pcId = req->titleCtx.pcId;
		payload.hasTmpRank = (tmpRank != NULL) ? 1 : 0;
		if (compareDate != NULL) {
			payload.compareDate = *compareDate;
			payload.hasCompareDate = 1;
		}
		req->out.tmpRank = tmpRank;

		void *heapPayload = scoreMemAlloc(sizeof(payload));
		req->payload = heapPayload;
		if (heapPayload != NULL) {
			sceClibMemcpy_safe(heapPayload, &payload, sizeof(payload));
			ret = scoreEnqueueWork(NP_SCORE_WORK_RECORD_SCORE, req);
		} else {
			ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		}

		if (ret >= 0 && isAsync == 0) {
			ret = sceKernelWaitSema(req->workSemaId, 1, NULL);
			if (ret >= 0)
				ret = req->asyncResult;
		}
	}

	if (req != NULL)
		scoreReleaseRequest(req);
	return ret;
}

extern "C" int sceNpScoreRecordScore(SceInt32 reqId, SceNpScoreBoardId boardId,
				     SceNpScoreValue score, const SceNpScoreComment *scoreComment,
				     const SceNpScoreGameInfo *gameInfo,
				     SceNpScoreRankNumber *tmpRank, const SceRtcTick *compareDate,
				     void *option)
{
	return scoreRecordScoreCommon(reqId, boardId, score, scoreComment, gameInfo, tmpRank,
				      compareDate, 0, option);
}

extern "C" int sceNpScoreRecordScoreAsync(SceInt32 reqId, SceNpScoreBoardId boardId,
					  SceNpScoreValue score,
					  const SceNpScoreComment *scoreComment,
					  const SceNpScoreGameInfo *gameInfo,
					  SceNpScoreRankNumber *tmpRank,
					  const SceRtcTick *compareDate, void *option)
{
	return scoreRecordScoreCommon(reqId, boardId, score, scoreComment, gameInfo, tmpRank,
				      compareDate, 1, option);
}

static int scoreRecordGameDataCommon(SceInt32 reqId, SceNpScoreBoardId boardId,
				     SceNpScoreValue score, SceSize totalSize, SceSize sendSize,
				     const void *data, int isAsync, void *option)
{
	if (s_scoreInitialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
	if (option != NULL)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
	if (data == NULL)
		return SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;

	NpScoreRequestCtx *req = NULL;
	int ret = scoreLookupRequest(&req, reqId);
	if (ret >= 0) {
		NpScoreRecordGameDataPayload payload;
		req->completed = 0;
		payload.reqId = reqId;
		payload.boardId = boardId;
		payload.selfNpId = req->titleCtx.selfNpId;
		payload.commId = req->titleCtx.commId;
		payload.pcId = req->titleCtx.pcId;
		payload.scoreValue = score;
		payload.totalSize = totalSize;
		payload.sendSize = sendSize;
		req->out.uploadData = data;

		void *heapPayload = scoreMemAlloc(sizeof(payload));
		req->payload = heapPayload;
		if (heapPayload != NULL) {
			sceClibMemcpy_safe(heapPayload, &payload, sizeof(payload));
			ret = scoreEnqueueWork(NP_SCORE_WORK_RECORD_GAME_DATA, req);
		} else {
			ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		}

		if (ret >= 0 && isAsync == 0) {
			ret = sceKernelWaitSema(req->workSemaId, 1, NULL);
			if (ret >= 0)
				ret = req->asyncResult;
		}
	}

	if (req != NULL)
		scoreReleaseRequest(req);
	return ret;
}

extern "C" int sceNpScoreRecordGameData(SceInt32 reqId, SceNpScoreBoardId boardId,
					SceNpScoreValue score, SceSize totalSize, SceSize sendSize,
					const void *data, void *option)
{
	return scoreRecordGameDataCommon(reqId, boardId, score, totalSize, sendSize, data, 0,
					 option);
}

extern "C" int sceNpScoreRecordGameDataAsync(SceInt32 reqId, SceNpScoreBoardId boardId,
					     SceNpScoreValue score, SceSize totalSize,
					     SceSize sendSize, const void *data, void *option)
{
	return scoreRecordGameDataCommon(reqId, boardId, score, totalSize, sendSize, data, 1,
					 option);
}

static int scoreGetGameDataCommon(SceInt32 reqId, SceNpScoreBoardId boardId, const SceNpId *npId,
				  SceSize *totalSize, SceSize recvSize, void *data, int isAsync,
				  void *option)
{
	if (s_scoreInitialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
	if (npId == NULL)
		return SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
	if (option != NULL)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;

	NpScoreRequestCtx *req = NULL;
	int ret = scoreLookupRequest(&req, reqId);
	if (ret >= 0) {
		NpScoreGetGameDataPayload payload;
		req->completed = 0;
		payload.reqId = reqId;
		payload.boardId = boardId;
		payload.selfNpId = req->titleCtx.selfNpId;
		payload.commId = req->titleCtx.commId;
		payload.pcId = req->titleCtx.pcId;
		payload.targetNpId = *npId;
		payload.recvSize = recvSize;
		req->out.getGameData.data = data;
		req->out.getGameData.totalSize = totalSize;

		void *heapPayload = scoreMemAlloc(sizeof(payload));
		req->payload = heapPayload;
		if (heapPayload != NULL) {
			sceClibMemcpy_safe(heapPayload, &payload, sizeof(payload));
			ret = scoreEnqueueWork(NP_SCORE_WORK_GET_GAME_DATA, req);
		} else {
			ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		}

		if (ret >= 0 && isAsync == 0) {
			ret = sceKernelWaitSema(req->workSemaId, 1, NULL);
			if (ret >= 0)
				ret = req->asyncResult;
		}
	}

	if (req != NULL)
		scoreReleaseRequest(req);
	return ret;
}

extern "C" int sceNpScoreGetGameData(SceInt32 reqId, SceNpScoreBoardId boardId, const SceNpId *npId,
				     SceSize *totalSize, SceSize recvSize, void *data, void *option)
{
	return scoreGetGameDataCommon(reqId, boardId, npId, totalSize, recvSize, data, 0, option);
}

extern "C" int sceNpScoreGetGameDataAsync(SceInt32 reqId, SceNpScoreBoardId boardId,
					  const SceNpId *npId, SceSize *totalSize, SceSize recvSize,
					  void *data, void *option)
{
	return scoreGetGameDataCommon(reqId, boardId, npId, totalSize, recvSize, data, 1, option);
}

static int scoreGetRankingByNpIdCommon(SceInt32 reqId, SceNpScoreBoardId boardId,
				       const SceNpId *npIdArray, SceSize npIdArraySize,
				       SceNpScorePlayerRankData *rankArray, SceSize rankArraySize,
				       SceNpScoreComment *commentArray, SceSize commentArraySize,
				       SceNpScoreGameInfo *infoArray, SceSize infoArraySize,
				       SceSize arrayNum, SceRtcTick *lastSortDate,
				       SceNpScoreRankNumber *totalRecord, int isAsync, void *option)
{
	NpScoreRequestCtx *req = NULL;

	if (s_scoreInitialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
	if (option != NULL)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;

	int ret = scoreLookupRequest(&req, reqId);
	if (ret >= 0) {
		if (arrayNum > SCE_NP_SCORE_MAX_NPID_NUM_PER_REQUEST) {
			ret = SCE_NP_COMMUNITY_ERROR_TOO_MANY_NPID;
		} else if (npIdArray == NULL || rankArray == NULL) {
			ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
		} else if (npIdArraySize != sizeof(SceNpId) * arrayNum ||
			   rankArraySize != sizeof(SceNpScorePlayerRankData) * arrayNum) {
			ret = SCE_NP_COMMUNITY_ERROR_INVALID_ALIGNMENT;
		} else {
			sceClibMemset(rankArray, 0, rankArraySize);
			if (commentArray != NULL &&
			    commentArraySize != sizeof(SceNpScoreComment) * arrayNum) {
				ret = SCE_NP_COMMUNITY_ERROR_INVALID_ALIGNMENT;
			} else {
				if (commentArray != NULL)
					sceClibMemset(commentArray, 0, commentArraySize);
				if (infoArray != NULL &&
				    infoArraySize != sizeof(SceNpScoreGameInfo) * arrayNum) {
					ret = SCE_NP_COMMUNITY_ERROR_INVALID_ALIGNMENT;
				} else {
					if (infoArray != NULL)
						sceClibMemset(infoArray, 0, infoArraySize);
					if (npIdArraySize >
					    sizeof(SceNpScoreNpIdPcId) *
						    SCE_NP_SCORE_MAX_NPID_NUM_PER_REQUEST) {
						ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
					} else {
						NpScoreGetRankingByNpIdPayload payload;
						req->completed = 0;
						sceClibMemset(&payload, 0, sizeof(payload));
						payload.reqId = reqId;
						payload.boardId = boardId;
						payload.selfNpId = req->titleCtx.selfNpId;
						payload.commId = req->titleCtx.commId;
						for (SceSize idx = 0; idx < arrayNum; idx++)
							payload.targets[idx].npId = npIdArray[idx];

						req->out.ranking.rankArray = rankArray;
						if (commentArray != NULL) {
							req->out.ranking.commentArray = commentArray;
							payload.wantComment = 1;
						}
						if (infoArray != NULL) {
							req->out.ranking.infoArray = infoArray;
							payload.wantGameInfo = 1;
						}
						req->out.ranking.totalRecord = totalRecord;
						req->out.ranking.lastSortDate = lastSortDate;
						payload.arrayNum = arrayNum;

						void *heapPayload = scoreMemAlloc(sizeof(payload));
						req->payload = heapPayload;
						if (heapPayload != NULL) {
							sceClibMemcpy_safe(heapPayload, &payload,
									   sizeof(payload));
							ret = scoreEnqueueWork(
								NP_SCORE_WORK_GET_RANKING_BY_NPID,
								req);
						} else {
							ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
						}

						if (ret >= 0 && isAsync == 0) {
							ret = sceKernelWaitSema(req->workSemaId, 1,
										NULL);
							if (ret >= 0)
								ret = req->asyncResult;
						}
					}
				}
			}
		}
	}

	if (req != NULL)
		scoreReleaseRequest(req);
	return ret;
}

extern "C" int sceNpScoreGetRankingByNpId(SceInt32 reqId, SceNpScoreBoardId boardId,
					  const SceNpId *npIdArray, SceSize npIdArraySize,
					  SceNpScorePlayerRankData *rankArray,
					  SceSize rankArraySize, SceNpScoreComment *commentArray,
					  SceSize commentArraySize, SceNpScoreGameInfo *infoArray,
					  SceSize infoArraySize, SceSize arrayNum,
					  SceRtcTick *lastSortDate,
					  SceNpScoreRankNumber *totalRecord, void *option)
{
	return scoreGetRankingByNpIdCommon(reqId, boardId, npIdArray, npIdArraySize, rankArray,
					   rankArraySize, commentArray, commentArraySize, infoArray,
					   infoArraySize, arrayNum, lastSortDate, totalRecord, 0,
					   option);
}

extern "C" int sceNpScoreGetRankingByNpIdAsync(SceInt32 reqId, SceNpScoreBoardId boardId,
					       const SceNpId *npIdArray, SceSize npIdArraySize,
					       SceNpScorePlayerRankData *rankArray,
					       SceSize rankArraySize,
					       SceNpScoreComment *commentArray,
					       SceSize commentArraySize,
					       SceNpScoreGameInfo *infoArray,
					       SceSize infoArraySize, SceSize arrayNum,
					       SceRtcTick *lastSortDate,
					       SceNpScoreRankNumber *totalRecord, void *option)
{
	return scoreGetRankingByNpIdCommon(reqId, boardId, npIdArray, npIdArraySize, rankArray,
					   rankArraySize, commentArray, commentArraySize, infoArray,
					   infoArraySize, arrayNum, lastSortDate, totalRecord, 1,
					   option);
}

static int scoreGetRankingByRangeCommon(SceInt32 reqId, SceNpScoreBoardId boardId,
					SceNpScoreRankNumber startSerialRank,
					SceNpScoreRankData *rankArray, SceSize rankArraySize,
					SceNpScoreComment *commentArray, SceSize commentArraySize,
					SceNpScoreGameInfo *infoArray, SceSize infoArraySize,
					SceSize arrayNum, SceRtcTick *lastSortDate,
					SceNpScoreRankNumber *totalRecord, int isAsync,
					int friendsScope, SceNpScoreGetFriendRankingOptParam *opt)
{
	NpScoreRequestCtx *req = NULL;

	if (s_scoreInitialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	if (friendsScope != 0) {
		if (opt != NULL) {
			if (opt->size != sizeof(SceNpScoreGetFriendRankingOptParam))
				return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
			if (opt->startSerialRank != NULL)
				startSerialRank = *opt->startSerialRank;
		}
		if (arrayNum > SCE_NP_SCORE_MAX_SELECTED_FRIENDS_NUM)
			return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
	} else {
		if (opt != NULL)
			return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
		if (arrayNum > SCE_NP_SCORE_MAX_RANGE_NUM_PER_REQUEST)
			return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
	}

	if (startSerialRank == 0)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;

	if ((SceInt32)SceLibKernel_9F793F84() >= (SceInt32)NP_SCORE_SDK_VER_310 &&
	    (arrayNum == 0 || rankArray == NULL))
		return SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;

	if (rankArraySize != sizeof(SceNpScoreRankData) * arrayNum)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ALIGNMENT;

	if (rankArray != NULL)
		sceClibMemset(rankArray, 0, rankArraySize);

	if (commentArray != NULL) {
		if (commentArraySize != sizeof(SceNpScoreComment) * arrayNum)
			return SCE_NP_COMMUNITY_ERROR_INVALID_ALIGNMENT;
		sceClibMemset(commentArray, 0, commentArraySize);
	}

	if (infoArray != NULL) {
		if (infoArraySize != sizeof(SceNpScoreGameInfo) * arrayNum)
			return SCE_NP_COMMUNITY_ERROR_INVALID_ALIGNMENT;
		sceClibMemset(infoArray, 0, infoArraySize);
	}

	int ret = scoreLookupRequest(&req, reqId);
	if (ret >= 0) {
		NpScoreGetRankingByRangePayload payload;
		req->completed = 0;
		sceClibMemset(&payload, 0, sizeof(payload));
		payload.reqId = reqId;
		payload.boardId = boardId;
		payload.selfNpId = req->titleCtx.selfNpId;
		payload.commId = req->titleCtx.commId;
		payload.pcId = 0;
		payload.startSerialRank = startSerialRank;
		payload.friendsScope = friendsScope;
		req->out.ranking.rankArray = rankArray;
		if (commentArray != NULL) {
			req->out.ranking.commentArray = commentArray;
			payload.wantComment = 1;
		}
		if (infoArray != NULL) {
			req->out.ranking.infoArray = infoArray;
			payload.wantGameInfo = 1;
		}
		req->out.ranking.totalRecord = totalRecord;
		req->out.ranking.lastSortDate = lastSortDate;
		if (opt != NULL)
			req->out.ranking.hits = opt->hits;
		payload.arrayNum = arrayNum;

		void *heapPayload = scoreMemAlloc(sizeof(payload));
		req->payload = heapPayload;
		if (heapPayload != NULL) {
			sceClibMemcpy_safe(heapPayload, &payload, sizeof(payload));
			ret = scoreEnqueueWork(NP_SCORE_WORK_GET_RANKING_BY_RANGE, req);
		} else {
			ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		}

		if (ret >= 0 && isAsync == 0) {
			ret = sceKernelWaitSema(req->workSemaId, 1, NULL);
			if (ret >= 0)
				ret = req->asyncResult;
		}
	}

	if (req != NULL)
		scoreReleaseRequest(req);
	return ret;
}

extern "C" int sceNpScoreGetRankingByRange(SceInt32 reqId, SceNpScoreBoardId boardId,
					   SceNpScoreRankNumber startSerialRank,
					   SceNpScoreRankData *rankArray, SceSize rankArraySize,
					   SceNpScoreComment *commentArray,
					   SceSize commentArraySize, SceNpScoreGameInfo *infoArray,
					   SceSize infoArraySize, SceSize arrayNum,
					   SceRtcTick *lastSortDate,
					   SceNpScoreRankNumber *totalRecord, void *option)
{
	return scoreGetRankingByRangeCommon(reqId, boardId, startSerialRank, rankArray,
					    rankArraySize, commentArray, commentArraySize,
					    infoArray, infoArraySize, arrayNum, lastSortDate,
					    totalRecord, 0, 0,
					    (SceNpScoreGetFriendRankingOptParam *)option);
}

extern "C" int sceNpScoreGetRankingByRangeAsync(SceInt32 reqId, SceNpScoreBoardId boardId,
						SceNpScoreRankNumber startSerialRank,
						SceNpScoreRankData *rankArray,
						SceSize rankArraySize,
						SceNpScoreComment *commentArray,
						SceSize commentArraySize,
						SceNpScoreGameInfo *infoArray,
						SceSize infoArraySize, SceSize arrayNum,
						SceRtcTick *lastSortDate,
						SceNpScoreRankNumber *totalRecord, void *option)
{
	return scoreGetRankingByRangeCommon(reqId, boardId, startSerialRank, rankArray,
					    rankArraySize, commentArray, commentArraySize,
					    infoArray, infoArraySize, arrayNum, lastSortDate,
					    totalRecord, 1, 0,
					    (SceNpScoreGetFriendRankingOptParam *)option);
}

extern "C" int sceNpScoreGetFriendsRanking(SceInt32 reqId, SceNpScoreBoardId boardId,
					   SceBool includeSelf, SceNpScoreRankData *rankArray,
					   SceSize rankArraySize, SceNpScoreComment *commentArray,
					   SceSize commentArraySize, SceNpScoreGameInfo *infoArray,
					   SceSize infoArraySize, SceSize arrayNum,
					   SceRtcTick *lastSortDate,
					   SceNpScoreRankNumber *totalRecord,
					   SceNpScoreGetFriendRankingOptParam *option)
{
	int friendsScope = (includeSelf == SCE_FALSE) ? 1 : 2;
	return scoreGetRankingByRangeCommon(reqId, boardId, 1, rankArray, rankArraySize,
					    commentArray, commentArraySize, infoArray,
					    infoArraySize, arrayNum, lastSortDate, totalRecord, 0,
					    friendsScope, option);
}

extern "C" int sceNpScoreGetFriendsRankingAsync(SceInt32 reqId, SceNpScoreBoardId boardId,
						SceBool includeSelf, SceNpScoreRankData *rankArray,
						SceSize rankArraySize,
						SceNpScoreComment *commentArray,
						SceSize commentArraySize,
						SceNpScoreGameInfo *infoArray,
						SceSize infoArraySize, SceSize arrayNum,
						SceRtcTick *lastSortDate,
						SceNpScoreRankNumber *totalRecord,
						SceNpScoreGetFriendRankingOptParam *option)
{
	int friendsScope = (includeSelf == SCE_FALSE) ? 1 : 2;
	return scoreGetRankingByRangeCommon(reqId, boardId, 1, rankArray, rankArraySize,
					    commentArray, commentArraySize, infoArray,
					    infoArraySize, arrayNum, lastSortDate, totalRecord, 1,
					    friendsScope, option);
}

static int scoreGetRankingByNpIdPcIdCommon(SceInt32 reqId, SceNpScoreBoardId boardId,
					   const SceNpScoreNpIdPcId *idArray, SceSize idArraySize,
					   SceNpScorePlayerRankData *rankArray,
					   SceSize rankArraySize, SceNpScoreComment *commentArray,
					   SceSize commentArraySize, SceNpScoreGameInfo *infoArray,
					   SceSize infoArraySize, SceSize arrayNum,
					   SceRtcTick *lastSortDate,
					   SceNpScoreRankNumber *totalRecord, int isAsync,
					   void *option)
{
	NpScoreRequestCtx *req = NULL;

	if (s_scoreInitialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
	if (option != NULL)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
	if (idArray == NULL || rankArray == NULL)
		return SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
	if (arrayNum > SCE_NP_SCORE_MAX_NPID_NUM_PER_REQUEST)
		return SCE_NP_COMMUNITY_ERROR_TOO_MANY_NPID;
	if (idArraySize != sizeof(SceNpScoreNpIdPcId) * arrayNum ||
	    rankArraySize != sizeof(SceNpScorePlayerRankData) * arrayNum)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ALIGNMENT;
	if (commentArray != NULL && commentArraySize != sizeof(SceNpScoreComment) * arrayNum)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ALIGNMENT;
	if (infoArray != NULL && infoArraySize != sizeof(SceNpScoreGameInfo) * arrayNum)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ALIGNMENT;

	int ret = scoreLookupRequest(&req, reqId);
	if (ret >= 0) {
		if (idArraySize >
		    sizeof(SceNpScoreNpIdPcId) * SCE_NP_SCORE_MAX_NPID_NUM_PER_REQUEST) {
			ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		} else {
			NpScoreGetRankingByNpIdPayload payload;
			req->completed = 0;
			sceClibMemset(&payload, 0, sizeof(payload));
			payload.reqId = reqId;
			payload.boardId = boardId;
			payload.selfNpId = req->titleCtx.selfNpId;
			payload.commId = req->titleCtx.commId;
			for (SceSize idx = 0; idx < arrayNum; idx++)
				payload.targets[idx] = idArray[idx];

			req->out.ranking.rankArray = rankArray;
			if (commentArray != NULL) {
				req->out.ranking.commentArray = commentArray;
				payload.wantComment = 1;
			}
			if (infoArray != NULL) {
				req->out.ranking.infoArray = infoArray;
				payload.wantGameInfo = 1;
			}
			req->out.ranking.totalRecord = totalRecord;
			req->out.ranking.lastSortDate = lastSortDate;
			payload.arrayNum = arrayNum;

			void *heapPayload = scoreMemAlloc(sizeof(payload));
			req->payload = heapPayload;
			if (heapPayload != NULL) {
				sceClibMemcpy_safe(heapPayload, &payload, sizeof(payload));
				ret = scoreEnqueueWork(NP_SCORE_WORK_GET_RANKING_BY_NPID, req);
			} else {
				ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
			}

			if (ret >= 0 && isAsync == 0) {
				ret = sceKernelWaitSema(req->workSemaId, 1, NULL);
				if (ret >= 0)
					ret = req->asyncResult;
			}
		}
	}

	if (req != NULL)
		scoreReleaseRequest(req);
	return ret;
}

extern "C" int sceNpScoreGetRankingByNpIdPcId(SceInt32 reqId, SceNpScoreBoardId boardId,
					      const SceNpScoreNpIdPcId *idArray,
					      SceSize idArraySize,
					      SceNpScorePlayerRankData *rankArray,
					      SceSize rankArraySize,
					      SceNpScoreComment *commentArray,
					      SceSize commentArraySize,
					      SceNpScoreGameInfo *infoArray, SceSize infoArraySize,
					      SceSize arrayNum, SceRtcTick *lastSortDate,
					      SceNpScoreRankNumber *totalRecord, void *option)
{
	return scoreGetRankingByNpIdPcIdCommon(reqId, boardId, idArray, idArraySize, rankArray,
					       rankArraySize, commentArray, commentArraySize,
					       infoArray, infoArraySize, arrayNum, lastSortDate,
					       totalRecord, 0, option);
}

extern "C" int sceNpScoreGetRankingByNpIdPcIdAsync(SceInt32 reqId, SceNpScoreBoardId boardId,
						   const SceNpScoreNpIdPcId *idArray,
						   SceSize idArraySize,
						   SceNpScorePlayerRankData *rankArray,
						   SceSize rankArraySize,
						   SceNpScoreComment *commentArray,
						   SceSize commentArraySize,
						   SceNpScoreGameInfo *infoArray,
						   SceSize infoArraySize, SceSize arrayNum,
						   SceRtcTick *lastSortDate,
						   SceNpScoreRankNumber *totalRecord, void *option)
{
	return scoreGetRankingByNpIdPcIdCommon(reqId, boardId, idArray, idArraySize, rankArray,
					       rankArraySize, commentArray, commentArraySize,
					       infoArray, infoArraySize, arrayNum, lastSortDate,
					       totalRecord, 1, option);
}

static int scoreCensorCommentCommon(SceInt32 reqId, const char *comment, int isAsync, void *option)
{
	if (s_scoreInitialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
	if (option != NULL)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
	if (comment == NULL)
		return SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;

	NpScoreRequestCtx *req = NULL;
	int ret = scoreLookupRequest(&req, reqId);
	if (ret >= 0) {
		NpScoreFilterCommentPayload payload;
		req->completed = 0;
		payload.reqId = reqId;
		payload.isSanitize = 0;
		payload.selfNpId = req->titleCtx.selfNpId;
		payload.commId = req->titleCtx.commId;
		if (sceClibStrnlen(comment, sizeof(payload.comment)) >
		    SCE_NP_SCORE_CENSOR_COMMENT_MAXLEN) {
			ret = SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
		} else {
			sceClibStrlcpy(payload.comment, comment, sizeof(payload.comment));
			void *heapPayload = scoreMemAlloc(sizeof(payload));
			req->payload = heapPayload;
			if (heapPayload != NULL) {
				sceClibMemcpy_safe(heapPayload, &payload, sizeof(payload));
				ret = scoreEnqueueWork(NP_SCORE_WORK_FILTER_COMMENT, req);
			} else {
				ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
			}

			if (ret >= 0 && isAsync == 0) {
				ret = sceKernelWaitSema(req->workSemaId, 1, NULL);
				if (ret >= 0)
					ret = req->asyncResult;
			}
		}
	}

	if (req != NULL)
		scoreReleaseRequest(req);
	return ret;
}

extern "C" int sceNpScoreCensorComment(SceInt32 reqId, const char *comment, void *option)
{
	return scoreCensorCommentCommon(reqId, comment, 0, option);
}

extern "C" int sceNpScoreCensorCommentAsync(SceInt32 reqId, const char *comment, void *option)
{
	return scoreCensorCommentCommon(reqId, comment, 1, option);
}

static int scoreSanitizeCommentCommon(SceInt32 reqId, const char *comment, char *sanitizedComment,
				      int isAsync, void *option)
{
	if (s_scoreInitialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
	if (option != NULL)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
	if (comment == NULL)
		return SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;

	NpScoreRequestCtx *req = NULL;
	int ret = scoreLookupRequest(&req, reqId);
	if (ret >= 0) {
		NpScoreFilterCommentPayload payload;
		req->completed = 0;
		payload.reqId = reqId;
		payload.isSanitize = 1;
		payload.selfNpId = req->titleCtx.selfNpId;
		payload.commId = req->titleCtx.commId;
		SceSize len = sceClibStrnlen(comment, sizeof(payload.comment));
		if (len > SCE_NP_SCORE_SANITIZE_COMMENT_MAXLEN) {
			ret = SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
		} else {
			sceClibStrlcpy(payload.comment, comment, sizeof(payload.comment));
			req->out.sanitize.sanitizedComment = sanitizedComment;
			req->out.sanitize.commentLen = len;

			void *heapPayload = scoreMemAlloc(sizeof(payload));
			req->payload = heapPayload;
			if (heapPayload != NULL) {
				sceClibMemcpy_safe(heapPayload, &payload, sizeof(payload));
				ret = scoreEnqueueWork(NP_SCORE_WORK_FILTER_COMMENT, req);
			} else {
				ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
			}

			if (ret >= 0 && isAsync == 0) {
				ret = sceKernelWaitSema(req->workSemaId, 1, NULL);
				if (ret >= 0)
					ret = req->asyncResult;
			}
		}
	}

	if (req != NULL)
		scoreReleaseRequest(req);
	return ret;
}

extern "C" int sceNpScoreSanitizeComment(SceInt32 reqId, const char *comment,
					 char *sanitizedComment, void *option)
{
	return scoreSanitizeCommentCommon(reqId, comment, sanitizedComment, 0, option);
}

extern "C" int sceNpScoreSanitizeCommentAsync(SceInt32 reqId, const char *comment,
					      char *sanitizedComment, void *option)
{
	return scoreSanitizeCommentCommon(reqId, comment, sanitizedComment, 1, option);
}

static int scoreWorkerThread(SceSize args, void *argp)
{
	(void)args;
	(void)argp;
	void *resBuf = NULL;
	NpScoreRequestCtx *req = NULL;
	int ret;

	for (;;) {
		ret = sceKernelWaitSema(s_scoreWorkSemaId, 1, NULL);
		if (ret < 0)
			break;

		ret = sceKernelLockLwMutex(&s_scoreWorkMutex, 1, NULL);
		if (ret < 0)
			break;

		SceInt32 opCode = s_scoreWorkQueue[s_scoreWorkReadIdx].opCode;
		SceInt32 reqId = s_scoreWorkQueue[s_scoreWorkReadIdx].reqId;
		s_scoreWorkReadIdx++;
		if (s_scoreWorkReadIdx == NP_SCORE_WORK_QUEUE_DEPTH)
			s_scoreWorkReadIdx = 0;
		sceKernelUnlockLwMutex(&s_scoreWorkMutex, 1);

		if (opCode != NP_SCORE_WORK_QUIT) {
			ret = scoreLookupRequest(&req, reqId);
			if (ret < 0)
				continue;
		}

		switch (opCode) {
		case NP_SCORE_WORK_GET_BOARD_INFO: {
			SceNpScoreBoardInfo *info =
				(SceNpScoreBoardInfo *)scoreMemAlloc(sizeof(SceNpScoreBoardInfo));
			resBuf = info;
			if (info != NULL) {
				sceClibMemset(info, 0, sizeof(SceNpScoreBoardInfo));
				ret = scoreIpcGetBoardInfo(
					req->id, (const NpScoreBoardInfoPayload *)req->payload,
					info);
				if (ret >= 0 && req->out.boardInfo != NULL)
					sceClibMemcpy_safe(req->out.boardInfo, info,
							   sizeof(SceNpScoreBoardInfo));
			} else {
				ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
			}
			break;
		}
		case NP_SCORE_WORK_RECORD_SCORE: {
			NpScoreRecordScoreResult *res = (NpScoreRecordScoreResult *)scoreMemAlloc(
				sizeof(NpScoreRecordScoreResult));
			resBuf = res;
			if (res != NULL) {
				sceClibMemset(res, 0, sizeof(NpScoreRecordScoreResult));
				ret = scoreIpcRecordScore(
					req->id, (const NpScoreRecordScorePayload *)req->payload,
					res);
				if (ret >= 0 && req->out.tmpRank != NULL)
					sceClibMemcpy_safe(req->out.tmpRank, &res->tmpRank,
							   sizeof(res->tmpRank));
			} else {
				ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
			}
			break;
		}
		case NP_SCORE_WORK_RECORD_GAME_DATA: {
			SceInt32 *status = (SceInt32 *)scoreMemAlloc(sizeof(SceInt32));
			resBuf = status;
			if (status != NULL) {
				sceClibMemset(status, 0, sizeof(SceInt32));
				ret = scoreIpcRecordGameData(
					req->id, (NpScoreRecordGameDataPayload *)req->payload,
					status, req->out.uploadData);
			} else {
				ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
			}
			break;
		}
		case NP_SCORE_WORK_GET_GAME_DATA: {
			NpScoreGetGameDataResult *res = (NpScoreGetGameDataResult *)scoreMemAlloc(
				sizeof(NpScoreGetGameDataResult));
			resBuf = res;
			if (res != NULL) {
				sceClibMemset(res, 0, sizeof(NpScoreGetGameDataResult));
				ret = scoreIpcGetGameData(req->id,
							  (NpScoreGetGameDataPayload *)req->payload,
							  res, req->out.getGameData.data);
				if (ret >= 0 && req->out.getGameData.totalSize != NULL)
					sceClibMemcpy_safe(req->out.getGameData.totalSize,
							   &res->totalSize, sizeof(res->totalSize));
			} else {
				ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
			}
			break;
		}
		case NP_SCORE_WORK_GET_RANKING_BY_NPID:
			ret = scoreIpcGetRankingByNpId(
				req->id, (const NpScoreGetRankingByNpIdPayload *)req->payload,
				(SceNpScorePlayerRankData *)req->out.ranking.rankArray,
				req->out.ranking.commentArray, req->out.ranking.infoArray,
				req->out.ranking.totalRecord, req->out.ranking.lastSortDate);
			break;
		case NP_SCORE_WORK_GET_RANKING_BY_RANGE:
			ret = scoreIpcGetRankingByRange(
				req->id, (const NpScoreGetRankingByRangePayload *)req->payload,
				(SceNpScoreRankData *)req->out.ranking.rankArray,
				req->out.ranking.commentArray, req->out.ranking.infoArray,
				req->out.ranking.totalRecord, req->out.ranking.lastSortDate,
				req->out.ranking.hits);
			break;
		case NP_SCORE_WORK_FILTER_COMMENT: {
			NpScoreFilterCommentResult *res =
				(NpScoreFilterCommentResult *)scoreMemAlloc(
					sizeof(NpScoreFilterCommentResult));
			resBuf = res;
			if (res != NULL) {
				sceClibMemset(res, 0, sizeof(NpScoreFilterCommentResult));
				ret = scoreIpcFilterComment(
					req->id, (const NpScoreFilterCommentPayload *)req->payload,
					res);
				if (ret >= 0 && req->out.sanitize.sanitizedComment != NULL)
					sceClibStrlcpy(req->out.sanitize.sanitizedComment,
						       res->comment,
						       req->out.sanitize.commentLen + 1);
			} else {
				ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
			}
			break;
		}
		case NP_SCORE_WORK_QUIT:
			return ret;
		default:
			break;
		}

		if (req != NULL) {
			req->asyncResult = ret;
			if (req->payload != NULL)
				scoreMemFree(req->payload);
			if (resBuf != NULL)
				scoreMemFree(resBuf);
			resBuf = NULL;
			req->payload = NULL;
			req->completed = 1;
			sceKernelSignalSema(req->workSemaId, 1);
			scoreReleaseRequest(req);
		}
	}

	return ret;
}
