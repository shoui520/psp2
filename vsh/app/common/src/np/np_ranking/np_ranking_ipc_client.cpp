/*
 * np_ranking_ipc_client.cpp: BlockingIpc client wrapper for SceNpScore.
 */
#include "np_ranking_internal.h"

static BlockingIpc::Client *s_scoreIpcClient = NULL;
static int s_scoreIpcConnected = 0;
static int s_scoreIpcSessionId = 0;
static SceUID s_scoreIpcEventFlagId = 0;

int scoreIpcOpen(void *initFlag)
{
	if (s_scoreIpcClient != NULL)
		return SCE_NP_COMMUNITY_ERROR_ALREADY_INITIALIZED;

	BlockingIpc::Client::Config config;
	sceClibStrlcpy(config.name, "SceNpScore", 16);
	config.slotCount = 32;
	config.syncCallCount = 1;
	config.blockingIpcCount = 1;
	config.maxBlockingInSize = 49152;
	config.maxBlockingOutSize = 49152;
	config.maxSyncCallInSize = 49152;
	config.maxSyncCallOutSize = 49152;
	config.asyncCallCount = 0;
	config.maxAsyncCallInSize = 0;
	config.maxAsyncCallOutSize = 0;
	s_scoreIpcSessionId = -1;
	s_scoreIpcConnected = 0;
	config.msgQueueCount = 1;
	config.msgQueue[0].msgSize = 256;
	config.msgQueue[0].msgCount = 2;

	SceSize bufSize = SceIpmi_296D44D4(&config);
	void *mem = scoreMemAlloc(bufSize);
	if (mem == NULL)
		return SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;

	int ret = _ZN11BlockingIpc6Client6createEPPS0_PKNS0_6ConfigEPv(&s_scoreIpcClient, &config, mem);
	if (ret != 0) {
		scoreMemFree(mem);
		return ret;
	}

	ret = _ZN11BlockingIpc6Client7connectEv(s_scoreIpcClient);
	if (ret != 0) {
		switch (ret) {
		case NP_SCORE_IPMI_ERR_UNAVAILABLE:
			ret = SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
			break;
		case NP_SCORE_IPMI_ERR_BUSY:
			ret = SCE_NP_COMMUNITY_ERROR_TOO_MANY_OBJECTS;
			break;
		default:
			break;
		}
		_ZN11BlockingIpc6Client7destroyEv(s_scoreIpcClient);
		scoreMemFree(mem);
		s_scoreIpcClient = NULL;
		return ret;
	}

	ret = scoreIpcStubOpen(SceIpmi_1372C7B7(s_scoreIpcClient), initFlag);
	if (ret < 0) {
		_ZN11BlockingIpc6Client7destroyEv(s_scoreIpcClient);
		scoreMemFree(mem);
		s_scoreIpcClient = NULL;
		return ret;
	}

	SceUID pid = sceKernelGetProcessId();
	char evfName[32];
	sceClibMemset(evfName, 0, sizeof(evfName));
	sceClibSnprintf(evfName, sizeof(evfName) - 1, "%s_%08x", "SceNpScoreIpc", pid);
	SceUID evfId = sceKernelOpenEventFlag(evfName);
	if (evfId < 0) {
		_ZN11BlockingIpc6Client7destroyEv(s_scoreIpcClient);
		scoreMemFree(mem);
		s_scoreIpcClient = NULL;
		return evfId;
	}

	s_scoreIpcEventFlagId = evfId;
	return 0;
}

int scoreIpcClose(void)
{
	if (s_scoreIpcClient == NULL)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	int closeFlag = 0;
	sceKernelCloseEventFlag(s_scoreIpcEventFlagId);
	scoreIpcStubClose(SceIpmi_1372C7B7(s_scoreIpcClient), &closeFlag);
	int ret = _ZN11BlockingIpc6Client10disconnectEv(s_scoreIpcClient);
	if (ret == NP_SCORE_IPMI_ERR_NOT_CONNECTED)
		return ret;

	_ZN11BlockingIpc6Client7destroyEv(s_scoreIpcClient);
	scoreMemFree(s_scoreIpcClient);
	s_scoreIpcClient = NULL;
	return 0;
}

int scoreIpcCreateRequest(int *reqIdOut, const NpScoreCreateRequestParam *param)
{
	if (s_scoreIpcClient == NULL)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	int ret = _ZN11BlockingIpc6Client13createRequestEPiPKvj(s_scoreIpcClient, reqIdOut, param, sizeof(*param));
	if (ret == BLOCKING_IPC_ERROR_NO_FREE_REQUEST)
		return SCE_NP_COMMUNITY_ERROR_TOO_MANY_OBJECTS;
	return ret;
}

int scoreIpcDestroyRequest(int reqId)
{
	if (s_scoreIpcClient == NULL)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	int ret = _ZN11BlockingIpc6Client14destroyRequestEi(s_scoreIpcClient, reqId);
	switch (ret) {
	case BLOCKING_IPC_ERROR_REQUEST_NOT_FOUND:
	case BLOCKING_IPC_ERROR_REQUEST_BUSY:
		ret = SCE_NP_COMMUNITY_ERROR_INVALID_ID;
		break;
	default:
		break;
	}
	return ret;
}

int scoreIpcAbortRequest(int reqId)
{
	if (s_scoreIpcClient == NULL)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	int ret = _ZN11BlockingIpc6Client12abortRequestEi(s_scoreIpcClient, reqId);
	if (ret == BLOCKING_IPC_ERROR_REQUEST_NOT_FOUND)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ID;
	return ret;
}

int scoreIpcNotifyTitle(const NpScoreTitleNotifyParam *param)
{
	if (s_scoreIpcClient == NULL)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	return scoreIpcStubNotifyTitle(SceIpmi_1372C7B7(s_scoreIpcClient), param);
}

int scoreIpcChangeBindMode(int reqId, SceInt32 bindMode)
{
	if (s_scoreIpcClient == NULL)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	return scoreIpcStubChangeBindMode(SceIpmi_1372C7B7(s_scoreIpcClient), reqId, bindMode);
}

int scoreIpcSetTimeout(int reqId, const NpScoreTimeoutConfig *timeout)
{
	if (s_scoreIpcClient == NULL)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	return scoreIpcStubSetTimeout(SceIpmi_1372C7B7(s_scoreIpcClient), reqId, timeout);
}

__attribute__((noinline)) int scoreIpcCallSimple(SceInt32 opCode, int reqId, const void *inBuf,
						 SceSize inSize, void *outBuf, SceSize outSize)
{
	if (s_scoreIpcClient == NULL)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	NpScoreRequestCtx *req = NULL;
	unsigned int outBits;
	int ret = scoreIpcStubEnqueueWork(SceIpmi_1372C7B7(s_scoreIpcClient), reqId, opCode,
					  inSize, inSize, inBuf);
	if (ret >= 0) {
		ret = sceKernelWaitEventFlag(s_scoreIpcEventFlagId, 1u, 5u, &outBits, NULL);
		if (ret >= 0) {
			ret = scoreLookupRequest(&req, reqId);
			if (ret >= 0) {
				ret = sceKernelLockLwMutex(&req->deleteMutex, 1, NULL);
				if (ret >= 0) {
					if (req->aborted == 1) {
						ret = SCE_NP_COMMUNITY_ERROR_ABORTED;
					} else {
						ret = scoreIpcStubGetResult(
							SceIpmi_1372C7B7(s_scoreIpcClient), reqId,
							outSize, &outSize, outBuf);
					}
					sceKernelUnlockLwMutex(&req->deleteMutex, 1);
				}
			}
		}
	}

	if (req != NULL)
		scoreReleaseRequest(req);
	return ret;
}

int scoreIpcGetBoardInfo(int reqId, const NpScoreBoardInfoPayload *payload,
			 SceNpScoreBoardInfo *boardInfo)
{
	if (s_scoreIpcClient == NULL)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	SceNpScoreBoardInfo localInfo;
	int ret = scoreIpcCallSimple(NP_SCORE_WORK_GET_BOARD_INFO, reqId, payload, sizeof(*payload),
				     &localInfo, sizeof(localInfo));
	if (ret == 0)
		sceClibMemcpy_safe(boardInfo, &localInfo, sizeof(localInfo));
	return ret;
}

int scoreIpcRecordScore(int reqId, const NpScoreRecordScorePayload *payload,
			NpScoreRecordScoreResult *res)
{
	if (s_scoreIpcClient == NULL)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	return scoreIpcCallSimple(NP_SCORE_WORK_RECORD_SCORE, reqId, payload, sizeof(*payload), res,
				  sizeof(*res));
}

int scoreIpcFilterComment(int reqId, const NpScoreFilterCommentPayload *payload,
			  NpScoreFilterCommentResult *res)
{
	if (s_scoreIpcClient == NULL)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	return scoreIpcCallSimple(NP_SCORE_WORK_FILTER_COMMENT, reqId, payload, sizeof(*payload),
				  res, sizeof(*res));
}

int scoreIpcGetRankingByRange(int reqId, const NpScoreGetRankingByRangePayload *payload,
			      SceNpScoreRankData *rankArray, SceNpScoreComment *commentArray,
			      SceNpScoreGameInfo *infoArray, SceNpScoreRankNumber *totalRecord,
			      SceRtcTick *lastSortDate, SceNpScoreRankNumber *hits)
{
	if (s_scoreIpcClient == NULL)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	NpScoreRequestCtx *req = NULL;
	unsigned int outBits;
	SceSize actualReadSize;
	SceUInt32 probeBuf;

	int ret = scoreIpcStubEnqueueWork(SceIpmi_1372C7B7(s_scoreIpcClient), reqId,
					  NP_SCORE_WORK_GET_RANKING_BY_RANGE, sizeof(*payload),
					  sizeof(*payload), payload);
	if (ret >= 0) {
		ret = sceKernelWaitEventFlag(s_scoreIpcEventFlagId, 1u, 5u, &outBits, NULL);
		if (ret >= 0) {
			if (scoreLookupRequest(&req, reqId) >= 0) {
				ret = sceKernelLockLwMutex(&req->deleteMutex, 1, NULL);
				if (ret >= 0) {
					if (req->aborted == 1) {
						ret = SCE_NP_COMMUNITY_ERROR_ABORTED;
					} else {
						int count = scoreIpcStubGetResultRange(
							SceIpmi_1372C7B7(s_scoreIpcClient), reqId,
							0, 0, 0, &actualReadSize, &probeBuf);
						int readRet = count;
						if (count > 0) {
							if (rankArray != NULL)
								readRet = scoreIpcStubGetResultRange(
									SceIpmi_1372C7B7(
										s_scoreIpcClient),
									reqId,
									offsetof(
										NpScoreGetRankingByRangeResult,
										rankArray),
									0,
									sizeof(SceNpScoreRankData) *
										(SceSize)count,
									&actualReadSize, rankArray);
							if (count > 0) {
								if (commentArray != NULL)
									readRet = scoreIpcStubGetResultRange(
										SceIpmi_1372C7B7(
											s_scoreIpcClient),
										reqId,
										offsetof(
											NpScoreGetRankingByRangeResult,
											commentArray),
										0,
										sizeof(SceNpScoreComment) *
											(SceSize)count,
										&actualReadSize,
										commentArray);
								if (infoArray != NULL)
									readRet = scoreIpcStubGetResultRange(
										SceIpmi_1372C7B7(
											s_scoreIpcClient),
										reqId,
										offsetof(
											NpScoreGetRankingByRangeResult,
											gameInfoArray),
										0,
										sizeof(SceNpScoreGameInfo) *
											(SceSize)count,
										&actualReadSize, infoArray);
							}
						}
						if (readRet >= 0) {
							if (lastSortDate != NULL)
								readRet = scoreIpcStubGetResultRange(
									SceIpmi_1372C7B7(
										s_scoreIpcClient),
									reqId,
									offsetof(
										NpScoreGetRankingByRangeResult,
										lastSortDate),
									0, sizeof(SceRtcTick),
									&actualReadSize,
									lastSortDate);
							if (readRet >= 0) {
								if (totalRecord != NULL)
									readRet = scoreIpcStubGetResultRange(
										SceIpmi_1372C7B7(
											s_scoreIpcClient),
										reqId,
										offsetof(
											NpScoreGetRankingByRangeResult,
											totalRecord),
										0,
										sizeof(SceNpScoreRankNumber),
										&actualReadSize,
										totalRecord);
								if (readRet >= 0 && hits != NULL)
									scoreIpcStubGetResultRange(
										SceIpmi_1372C7B7(
											s_scoreIpcClient),
										reqId,
										offsetof(
											NpScoreGetRankingByRangeResult,
											hits),
										0,
										sizeof(SceNpScoreRankNumber),
										&actualReadSize,
										hits);
							}
						}
						ret = scoreIpcStubGetResultRange(
							SceIpmi_1372C7B7(s_scoreIpcClient), reqId,
							0, 1, 0, &actualReadSize, &probeBuf);
					}
					sceKernelUnlockLwMutex(&req->deleteMutex, 1);
				}
			} else {
				ret = SCE_NP_COMMUNITY_ERROR_ABORTED;
			}
		}
	}

	if (req != NULL)
		scoreReleaseRequest(req);
	return ret;
}

int scoreIpcGetRankingByNpId(int reqId, const NpScoreGetRankingByNpIdPayload *payload,
			     SceNpScorePlayerRankData *rankArray, SceNpScoreComment *commentArray,
			     SceNpScoreGameInfo *infoArray, SceNpScoreRankNumber *totalRecord,
			     SceRtcTick *lastSortDate)
{
	if (s_scoreIpcClient == NULL)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	NpScoreRequestCtx *req = NULL;
	unsigned int outBits;
	SceSize actualReadSize;
	SceUInt32 probeBuf;

	int ret = scoreIpcStubEnqueueWork(SceIpmi_1372C7B7(s_scoreIpcClient), reqId,
					  NP_SCORE_WORK_GET_RANKING_BY_NPID, sizeof(*payload),
					  sizeof(*payload), payload);
	if (ret >= 0) {
		ret = sceKernelWaitEventFlag(s_scoreIpcEventFlagId, 1u, 5u, &outBits, NULL);
		if (ret >= 0) {
			if (scoreLookupRequest(&req, reqId) >= 0) {
				ret = sceKernelLockLwMutex(&req->deleteMutex, 1, NULL);
				if (ret >= 0) {
					if (req->aborted == 1) {
						ret = SCE_NP_COMMUNITY_ERROR_ABORTED;
					} else {
						int readRet = scoreIpcStubGetResultRange(
							SceIpmi_1372C7B7(s_scoreIpcClient), reqId,
							0, 0, 0, &actualReadSize, &probeBuf);
						SceSize arrayNum = payload->arrayNum;
						if (readRet >= 0) {
							if (rankArray != NULL)
								readRet = scoreIpcStubGetResultRange(
									SceIpmi_1372C7B7(
										s_scoreIpcClient),
									reqId,
									offsetof(
										NpScoreGetRankingByNpIdResult,
										rankArray),
									0,
									sizeof(SceNpScorePlayerRankData) *
										arrayNum,
									&actualReadSize, rankArray);
							if (readRet >= 0) {
								if (commentArray != NULL)
									readRet = scoreIpcStubGetResultRange(
										SceIpmi_1372C7B7(
											s_scoreIpcClient),
										reqId,
										offsetof(
											NpScoreGetRankingByNpIdResult,
											commentArray),
										0,
										sizeof(SceNpScoreComment) *
											arrayNum,
										&actualReadSize,
										commentArray);
								if (readRet >= 0) {
									if (infoArray != NULL)
										readRet = scoreIpcStubGetResultRange(
											SceIpmi_1372C7B7(
												s_scoreIpcClient),
											reqId,
											offsetof(
												NpScoreGetRankingByNpIdResult,
												gameInfoArray),
											0,
											sizeof(SceNpScoreGameInfo) *
												arrayNum,
											&actualReadSize,
											infoArray);
									if (readRet >= 0) {
										if (lastSortDate !=
										    NULL)
											readRet = scoreIpcStubGetResultRange(
												SceIpmi_1372C7B7(
													s_scoreIpcClient),
												reqId,
												offsetof(
													NpScoreGetRankingByNpIdResult,
													lastSortDate),
												0,
												sizeof(SceRtcTick),
												&actualReadSize,
												lastSortDate);
										if (readRet >= 0 &&
										    totalRecord !=
											    NULL)
											scoreIpcStubGetResultRange(
												SceIpmi_1372C7B7(
													s_scoreIpcClient),
												reqId,
												offsetof(
													NpScoreGetRankingByNpIdResult,
													totalRecord),
												0,
												sizeof(SceNpScoreRankNumber),
												&actualReadSize,
												totalRecord);
									}
								}
							}
						}
						ret = scoreIpcStubGetResultRange(
							SceIpmi_1372C7B7(s_scoreIpcClient), reqId,
							0, 1, 0, &actualReadSize, &probeBuf);
					}
					sceKernelUnlockLwMutex(&req->deleteMutex, 1);
				}
			} else {
				ret = SCE_NP_COMMUNITY_ERROR_ABORTED;
			}
		}
	}

	if (req != NULL)
		scoreReleaseRequest(req);
	return ret;
}

int scoreIpcRecordGameData(int reqId, NpScoreRecordGameDataPayload *payload, void *resBuf,
			   const void *data)
{
	if (s_scoreIpcClient == NULL)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	const SceUInt8 *src = (const SceUInt8 *)data;
	SceSize remaining = payload->sendSize;
	int ret = 0;

	while (remaining != 0) {
		SceSize chunk = remaining;
		if (chunk > NP_SCORE_GAME_DATA_CHUNK_SIZE)
			chunk = NP_SCORE_GAME_DATA_CHUNK_SIZE;
		payload->sendSize = chunk;
		sceClibMemcpy_safe(payload->chunkBytes, src, chunk);
		ret = scoreIpcCallSimple(NP_SCORE_WORK_RECORD_GAME_DATA, reqId, payload,
					 sizeof(*payload), resBuf, sizeof(SceInt32));
		if (ret < 0)
			break;
		remaining -= chunk;
		src += chunk;
	}
	return ret;
}

int scoreIpcGetGameData(int reqId, NpScoreGetGameDataPayload *payload,
			NpScoreGetGameDataResult *res, void *data)
{
	if (s_scoreIpcClient == NULL)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	SceUInt8 *dst = (SceUInt8 *)data;
	SceSize remaining = payload->recvSize;
	int totalReceived = 0;

	for (;;) {
		SceSize chunk = remaining;
		if (chunk > NP_SCORE_GAME_DATA_CHUNK_SIZE)
			chunk = NP_SCORE_GAME_DATA_CHUNK_SIZE;
		payload->recvSize = chunk;
		int ret = scoreIpcCallSimple(NP_SCORE_WORK_GET_GAME_DATA, reqId, payload,
					     sizeof(*payload), res, sizeof(*res));
		if (ret < 0)
			return ret;

		SceSize got = res->recvSize;
		if (got > chunk) {
			res->recvSize = chunk;
			got = chunk;
		}
		sceClibMemcpy_safe(dst, res->chunkBytes, got);
		SceSize step = res->recvSize;
		remaining -= step;
		dst += step;
		totalReceived += (int)step;
		if (remaining == 0 || step == 0)
			return totalReceived;
	}
}
