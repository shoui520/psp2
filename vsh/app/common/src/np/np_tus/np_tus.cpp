/*
 * np_tus.cpp: public SceNpTus / SceNpTss APIs and background async worker thread.
 */
#include "np_tus_internal.h"

struct NpTusWorkQueueEntry {
	SceInt32 opCode;
	SceInt32 reqId;
};

static SceInt32 s_tusInitialized = 0;
static SceUID s_tusWorkerThreadId = 0;
static SceUID s_tusWorkSemaId = -1;
static SceInt32 s_tusQueueHead = 0;
static SceInt32 s_tusQueueTail = 0;
static NpTusWorkQueueEntry s_tusWorkQueue[NP_TUS_WORK_QUEUE_DEPTH];
static SceKernelLwMutexWork s_tusWorkMutex;

static int tusWorkerThread(SceSize argSize, void *argBlock);

static int tusEnqueueWork(SceInt32 opCode, NpTusRequestCtx *req)
{
	int ret = sceKernelLockLwMutex(&s_tusWorkMutex, 1, NULL);
	if (ret >= 0) {
		sceKernelSignalSema(s_tusWorkSemaId, 1);
		s_tusWorkQueue[s_tusQueueHead].opCode = opCode;
		if (req != NULL)
			s_tusWorkQueue[s_tusQueueHead].reqId = req->id;
		++s_tusQueueHead;
		if (s_tusQueueHead == NP_TUS_WORK_QUEUE_DEPTH)
			s_tusQueueHead = 0;
		sceKernelUnlockLwMutex(&s_tusWorkMutex, 1);
		return 0;
	}
	return ret;
}

static int tusFinishDispatch(NpTusRequestCtx *req, int isAsync)
{
	if (isAsync != 0) {
		req->startTick = sceKernelGetProcessTimeWide();
		return 0;
	}

	int ret = sceKernelWaitSema(req->workSemaId, 1, NULL);
	if (ret >= 0)
		ret = req->asyncResult;
	return ret;
}

int sceNpTusInit(SceInt32 threadPriority, SceInt32 cpuAffinityMask, void *option)
{
	(void)option;
	int mutexCreated = 0;
	int ipcOpened = 0;
	int ret;

	if (s_tusInitialized == 1) {
		ret = SCE_NP_COMMUNITY_ERROR_ALREADY_INITIALIZED;
	} else {
		ret = tusMemInit(NP_TUS_MEM_POOL_SIZE);
		if (ret >= 0) {
			ret = tusListInit();
			if (ret >= 0) {
				SceUID sema = sceKernelCreateSema("SceNpTusGame", 0, 0,
								  NP_TUS_WORK_QUEUE_DEPTH, NULL);
				ret = sema;
				if (sema >= 0) {
					s_tusWorkSemaId = sema;
					ret = sceKernelCreateLwMutex(&s_tusWorkMutex, "SceNpTus",
								     2, 0, NULL);
					if (ret >= 0) {
						mutexCreated = 1;
						SceUID pid = sceKernelGetProcessId();
						ret = tusIpcOpen(&pid);
						if (ret >= 0) {
							ipcOpened = 1;
							SceUID tid = sceKernelCreateThread(
								"SceNpTusWorker", tusWorkerThread,
								threadPriority,
								NP_TUS_WORKER_STACK_SIZE, 0,
								cpuAffinityMask, NULL);
							ret = tid;
							if (tid >= 0) {
								s_tusWorkerThreadId = tid;
								ret = sceKernelStartThread(tid, 0,
											   NULL);
								if (ret >= 0) {
									s_tusInitialized = 1;
									return 0;
								}
							}
						}
					}
				}
			}
		}
	}

	if (ret != SCE_NP_COMMUNITY_ERROR_ALREADY_INITIALIZED) {
		if (s_tusWorkerThreadId != 0) {
			sceKernelDeleteThread(s_tusWorkerThreadId);
			s_tusWorkerThreadId = 0;
		}
		if (s_tusWorkSemaId != -1) {
			sceKernelDeleteSema(s_tusWorkSemaId);
			s_tusWorkSemaId = -1;
		}
		if (ipcOpened == 1)
			tusIpcClose();
		if (mutexCreated == 1)
			sceKernelDeleteLwMutex(&s_tusWorkMutex);
		tusMemTerm();
	}
	return ret;
}

int sceNpTusTerm(void)
{
	int stat;
	SceUInt timeout = NP_TUS_DEFAULT_TIMEOUT_USEC;

	if (s_tusInitialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	tusListTerm();
	tusEnqueueWork(NP_TUS_WORK_QUIT, NULL);
	sceKernelWaitThreadEnd(s_tusWorkerThreadId, &stat, &timeout);
	sceKernelDeleteThread(s_tusWorkerThreadId);
	s_tusWorkerThreadId = -1;
	sceKernelDeleteSema(s_tusWorkSemaId);
	s_tusWorkSemaId = -1;
	sceKernelDeleteLwMutex(&s_tusWorkMutex);
	tusIpcClose();
	int ret = tusMemTerm();
	s_tusInitialized = 0;
	return ret;
}

int sceNpTusCreateTitleCtx(const SceNpCommunicationId *communicationId,
			   const SceNpCommunicationPassphrase *passphrase,
			   const SceNpId *selfNpId)
{
	SceNpCommunicationConfig commConf;
	SceNpId localNpId;
	NpTusTitleNotifyParam notifyParam;
	NpTusTitleCtx *ctx = NULL;
	int ret;

	if (s_tusInitialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	if (communicationId == NULL || passphrase == NULL) {
		ret = SceNpManager_96DF1B76(&commConf);
		if (ret < 0)
			return ret;
		communicationId = commConf.commId;
		passphrase = commConf.commPassphrase;
		if (communicationId == NULL || passphrase == NULL)
			return SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
	}

	if (selfNpId == NULL) {
		ret = sceNpManagerGetNpId(&localNpId);
		if (ret < 0)
			return ret;
		selfNpId = &localNpId;
	}

	ctx = (NpTusTitleCtx *)tusMemAlloc(sizeof(NpTusTitleCtx));
	if (ctx != NULL) {
		sceClibMemset(ctx, 0, sizeof(NpTusTitleCtx));
		sceClibMemcpy_safe(&ctx->commId, communicationId, sizeof(ctx->commId));
		sceClibMemcpy_safe(&ctx->passphrase, passphrase, sizeof(ctx->passphrase));
		sceClibMemcpy_safe(&ctx->selfNpId, selfNpId, sizeof(ctx->selfNpId));
		ctx->timeout.sendTimeout = NP_TUS_DEFAULT_TIMEOUT_USEC;
		ctx->timeout.recvTimeout = NP_TUS_DEFAULT_TIMEOUT_USEC;
		ctx->bindMode = SCE_NP_TUS_BINDMODE_DEFAULT;

		sceClibMemcpy_safe(&notifyParam.commId, communicationId,
				   sizeof(notifyParam.commId));
		sceClibMemcpy_safe(&notifyParam.passphrase, passphrase,
				   sizeof(notifyParam.passphrase));
		ret = tusIpcNotifyTitle(&notifyParam);
		if (ret >= 0) {
			ret = tusAddCtx(ctx, NP_TUS_LIST_TITLE_CTX);
			if (ret >= 0)
				return ctx->id;
		}
	} else {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
	}

	if (ctx != NULL)
		tusMemFree(ctx);
	return ret;
}

int sceNpTusDeleteTitleCtx(SceInt32 titleCtxId)
{
	if (s_tusInitialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	void *ctx = NULL;
	int ret = tusRemoveCtx(&ctx, titleCtxId, NP_TUS_LIST_TITLE_CTX);
	if (ctx != NULL)
		tusReleaseTitleCtx((NpTusTitleCtx *)ctx);
	return ret;
}

int sceNpTusCreateRequest(SceInt32 titleCtxId)
{
	if (s_tusInitialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
	return tusCreateRequestInternal(titleCtxId);
}

int sceNpTusDeleteRequest(SceInt32 reqId)
{
	if (s_tusInitialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	void *req = NULL;
	int ret = tusRemoveCtx(&req, reqId, NP_TUS_LIST_REQUEST);
	if (req != NULL)
		tusReleaseRequest((NpTusRequestCtx *)req);
	return ret;
}

int sceNpTusAbortRequest(SceInt32 reqId)
{
	if (s_tusInitialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
	return tusIpcAbortRequest(reqId);
}

int sceNpTusSetTimeout(SceInt32 ctxId, SceInt32 resolveRetry, SceInt32 resolveTimeout,
		       SceInt32 connTimeout, SceInt32 sendTimeout, SceInt32 recvTimeout)
{
	NpTusRequestCtx *req = NULL;
	NpTusTitleCtx *title = NULL;
	NpTusTimeoutConfig cfg;
	int ret;

	if (s_tusInitialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	if (resolveRetry < 0 ||
	    (resolveTimeout != 0 && resolveTimeout < NP_TUS_MIN_RESOLVE_USEC) ||
	    (connTimeout != 0 && connTimeout < NP_TUS_MIN_TRANSFER_USEC) ||
	    (recvTimeout != 0 && recvTimeout < NP_TUS_MIN_TRANSFER_USEC) ||
	    (sendTimeout != 0 && sendTimeout < NP_TUS_MIN_TRANSFER_USEC))
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;

	if (recvTimeout == 0)
		recvTimeout = NP_TUS_DEFAULT_TIMEOUT_USEC;
	if (sendTimeout == 0)
		sendTimeout = NP_TUS_DEFAULT_TIMEOUT_USEC;

	cfg.resolveRetry = resolveRetry;
	cfg.resolveTimeout = resolveTimeout;
	cfg.connTimeout = connTimeout;
	cfg.sendTimeout = sendTimeout;
	cfg.recvTimeout = recvTimeout;

	if (ctxId > NP_TUS_TITLE_CTX_ID_BASE && ctxId < NP_TUS_TITLE_CTX_ID_LIMIT) {
		ret = tusLookupTitleCtx(&title, ctxId);
		if (ret < 0)
			return ret;
		sceClibMemcpy_safe(&title->timeout, &cfg, sizeof(cfg));
		tusReleaseTitleCtx(title);
	} else {
		ret = tusLookupRequest(&req, ctxId);
		if (ret < 0)
			return ret;
		sceClibMemcpy_safe(&req->titleCtx.timeout, &cfg, sizeof(cfg));
		tusIpcSetTimeout(ctxId, &cfg);
		tusReleaseRequest(req);
	}
	return 0;
}

int sceNpTusChangeModeForOtherSaveDataOwners(SceInt32 ctxId, SceInt32 mode)
{
	NpTusRequestCtx *req = NULL;
	NpTusTitleCtx *title = NULL;
	int ret;

	if (s_tusInitialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	if ((mode & ~SCE_NP_TUS_BINDMODE_RDWR) != 0)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;

	if (ctxId > NP_TUS_TITLE_CTX_ID_BASE && ctxId < NP_TUS_TITLE_CTX_ID_LIMIT) {
		ret = tusLookupTitleCtx(&title, ctxId);
		if (ret < 0)
			return ret;
		title->bindMode = mode;
		tusReleaseTitleCtx(title);
	} else {
		ret = tusLookupRequest(&req, ctxId);
		if (ret < 0)
			return ret;
		req->titleCtx.bindMode = mode;
		tusReleaseRequest(req);
		ret = tusIpcChangeBindMode(ctxId, mode);
		if (ret < 0)
			return ret;
	}
	return 0;
}

int sceNpTusWaitAsync(SceInt32 reqId, SceInt32 *result)
{
	if (s_tusInitialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	NpTusRequestCtx *req = NULL;
	int ret = tusLookupRequest(&req, reqId);
	if (ret >= 0) {
		if (req->completed != 0 ||
		    (ret = sceKernelWaitSema(req->workSemaId, 1, NULL)) >= 0) {
			if (result != NULL)
				*result = req->asyncResult;
			ret = 0;
		}
	}
	if (req != NULL)
		tusReleaseRequest(req);
	return ret;
}

int sceNpTusPollAsync(SceInt32 reqId, SceInt32 *result)
{
	if (s_tusInitialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	NpTusRequestCtx *req = NULL;
	int ret = tusLookupRequest(&req, reqId);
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
		tusReleaseRequest(req);
	return ret;
}

static int tusSetMultiSlotVariableCommon(SceInt32 reqId, const SceNpId *targetNpId,
					 const SceNpTusVirtualUserId *targetVUser,
					 int isVirtualUser, const SceNpTusSlotId *slotIdArray,
					 const SceInt64 *variableArray, SceInt32 arrayNum,
					 int isAsync, void *option)
{
	NpTusRequestCtx *req = NULL;
	int ret;

	if (slotIdArray == NULL || variableArray == NULL)
		return SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
	if (arrayNum == 0 || option != NULL)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
	if (arrayNum > SCE_NP_TUS_MAX_SLOT_NUM_PER_REQUEST)
		return SCE_NP_COMMUNITY_ERROR_TOO_MANY_SLOTID;

	for (SceInt32 i = 0; i < arrayNum; ++i) {
		if (slotIdArray[i] < 0)
			return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
	}

	ret = tusLookupRequest(&req, reqId);
	if (ret < 0)
		return ret;

	NpTusSetMultiSlotVarPayload *payload =
		(NpTusSetMultiSlotVarPayload *)tusMemAlloc(sizeof(NpTusSetMultiSlotVarPayload));
	if (payload == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		goto done;
	}
	sceClibMemset(payload, 0, sizeof(*payload));
	ret = tusTrackAlloc(req, payload);
	if (ret < 0) {
		tusMemFree(payload);
		goto done;
	}

	SceSize slotBytes = (SceSize)(4 * arrayNum);
	payload->slotIdArray = (SceNpTusSlotId *)tusMemAlloc(slotBytes);
	if (payload->slotIdArray == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		goto done;
	}
	sceClibMemcpy_safe(payload->slotIdArray, slotIdArray, slotBytes);
	ret = tusTrackAlloc(req, payload->slotIdArray);
	if (ret < 0) {
		tusMemFree(payload->slotIdArray);
		payload->slotIdArray = NULL;
		goto done;
	}

	SceSize varBytes = (SceSize)(8 * arrayNum);
	payload->variableArray = (SceInt64 *)tusMemAlloc(varBytes);
	if (payload->variableArray == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		goto done;
	}
	sceClibMemcpy_safe(payload->variableArray, variableArray, varBytes);
	ret = tusTrackAlloc(req, payload->variableArray);
	if (ret < 0) {
		tusMemFree(payload->variableArray);
		payload->variableArray = NULL;
		goto done;
	}

	if (isVirtualUser != 0) {
		if (targetVUser == NULL) {
			ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
			goto done;
		}
		sceClibMemcpy_safe(&payload->targetNpId, targetVUser,
				   sizeof(SceNpTusVirtualUserId));
	} else {
		if (targetNpId == NULL) {
			ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
			goto done;
		}
		payload->targetNpId = *targetNpId;
	}

	payload->reqId = reqId;
	payload->selfNpId = req->titleCtx.selfNpId;
	payload->isVirtualUser = isVirtualUser;
	payload->commId = req->titleCtx.commId;
	payload->arrayNum = arrayNum;

	req->inBuf0 = payload;
	req->inSize0 = sizeof(*payload);
	req->inBuf1 = payload->slotIdArray;
	req->inSize1 = slotBytes;
	req->inBuf2 = payload->variableArray;
	req->inSize2 = varBytes;

	ret = tusEnqueueWork(NP_TUS_WORK_SET_MULTI_SLOT_VAR, req);
	if (ret >= 0)
		ret = tusFinishDispatch(req, isAsync);

done:
	if (req != NULL)
		tusReleaseRequest(req);
	return ret;
}

int sceNpTusSetMultiSlotVariable(SceInt32 reqId, const SceNpId *targetNpId,
				 const SceNpTusSlotId slotIdArray[],
				 const SceInt64 variableArray[], SceInt32 arrayNum, void *option)
{
	return tusSetMultiSlotVariableCommon(reqId, targetNpId, NULL, 0, slotIdArray,
					     variableArray, arrayNum, 0, option);
}

int sceNpTusSetMultiSlotVariableVUser(SceInt32 reqId,
				      const SceNpTusVirtualUserId *targetVirtualUserId,
				      const SceNpTusSlotId slotIdArray[],
				      const SceInt64 variableArray[], SceInt32 arrayNum,
				      void *option)
{
	return tusSetMultiSlotVariableCommon(reqId, NULL, targetVirtualUserId, 1, slotIdArray,
					     variableArray, arrayNum, 0, option);
}

int sceNpTusSetMultiSlotVariableAsync(SceInt32 reqId, const SceNpId *targetNpId,
				      const SceNpTusSlotId slotIdArray[],
				      const SceInt64 variableArray[], SceInt32 arrayNum,
				      void *option)
{
	return tusSetMultiSlotVariableCommon(reqId, targetNpId, NULL, 0, slotIdArray,
					     variableArray, arrayNum, 1, option);
}

int sceNpTusSetMultiSlotVariableVUserAsync(SceInt32 reqId,
					   const SceNpTusVirtualUserId *targetVirtualUserId,
					   const SceNpTusSlotId slotIdArray[],
					   const SceInt64 variableArray[], SceInt32 arrayNum,
					   void *option)
{
	return tusSetMultiSlotVariableCommon(reqId, NULL, targetVirtualUserId, 1, slotIdArray,
					     variableArray, arrayNum, 1, option);
}

static int tusGetMultiSlotVariableCommon(SceInt32 reqId, const SceNpId *targetNpId,
					 const SceNpTusVirtualUserId *targetVUser,
					 int isVirtualUser, const SceNpTusSlotId *slotIdArray,
					 SceNpTusVariable *variableArray, SceSize variableArraySize,
					 SceInt32 arrayNum, int isAsync, void *option)
{
	NpTusRequestCtx *req = NULL;
	int ret;

	if (slotIdArray == NULL || variableArray == NULL)
		return SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
	if (arrayNum == 0 || option != NULL)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;

	SceSize expectedSize = (SceSize)(sizeof(SceNpTusVariable) * arrayNum);
	if (variableArraySize != expectedSize)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ALIGNMENT;
	if (arrayNum > SCE_NP_TUS_MAX_SLOT_NUM_PER_REQUEST)
		return SCE_NP_COMMUNITY_ERROR_TOO_MANY_SLOTID;

	for (SceInt32 i = 0; i < arrayNum; ++i) {
		if (slotIdArray[i] < 0)
			return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
	}

	ret = tusLookupRequest(&req, reqId);
	if (ret < 0)
		return ret;

	NpTusMultiSlotPayload *payload =
		(NpTusMultiSlotPayload *)tusMemAlloc(sizeof(NpTusMultiSlotPayload));
	if (payload == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		goto done;
	}
	sceClibMemset(payload, 0, sizeof(*payload));
	ret = tusTrackAlloc(req, payload);
	if (ret < 0) {
		tusMemFree(payload);
		goto done;
	}

	SceSize slotBytes = (SceSize)(4 * arrayNum);
	payload->slotIdArray = (SceNpTusSlotId *)tusMemAlloc(slotBytes);
	if (payload->slotIdArray == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		goto done;
	}
	sceClibMemcpy_safe(payload->slotIdArray, slotIdArray, slotBytes);
	ret = tusTrackAlloc(req, payload->slotIdArray);
	if (ret < 0) {
		tusMemFree(payload->slotIdArray);
		payload->slotIdArray = NULL;
		goto done;
	}

	NpTusVarOutWrapper *outWrap = (NpTusVarOutWrapper *)tusMemAlloc(sizeof(NpTusVarOutWrapper));
	if (outWrap == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		goto done;
	}
	sceClibMemset(outWrap, 0, sizeof(*outWrap));
	ret = tusTrackAlloc(req, outWrap);
	if (ret < 0) {
		tusMemFree(outWrap);
		goto done;
	}

	if (isVirtualUser != 0) {
		if (targetVUser == NULL) {
			ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
			goto done;
		}
		sceClibMemcpy_safe(&payload->targetNpId, targetVUser,
				   sizeof(SceNpTusVirtualUserId));
	} else {
		if (targetNpId == NULL) {
			ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
			goto done;
		}
		payload->targetNpId = *targetNpId;
	}

	payload->reqId = reqId;
	payload->selfNpId = req->titleCtx.selfNpId;
	payload->isVirtualUser = isVirtualUser;
	payload->commId = req->titleCtx.commId;
	payload->arrayNum = arrayNum;

	outWrap->variableArray = variableArray;
	req->inBuf0 = payload;
	req->inSize0 = sizeof(*payload);
	req->inBuf1 = payload->slotIdArray;
	req->inSize1 = slotBytes;
	req->outBuf0 = outWrap->variableArray;
	req->outSize0 = expectedSize;

	ret = tusEnqueueWork(NP_TUS_WORK_GET_MULTI_SLOT_VAR, req);
	if (ret >= 0)
		ret = tusFinishDispatch(req, isAsync);

done:
	if (req != NULL)
		tusReleaseRequest(req);
	return ret;
}

int sceNpTusGetMultiSlotVariable(SceInt32 reqId, const SceNpId *targetNpId,
				 const SceNpTusSlotId slotIdArray[],
				 SceNpTusVariable variableArray[], SceSize variableArraySize,
				 SceInt32 arrayNum, void *option)
{
	return tusGetMultiSlotVariableCommon(reqId, targetNpId, NULL, 0, slotIdArray,
					     variableArray, variableArraySize, arrayNum, 0, option);
}

int sceNpTusGetMultiSlotVariableVUser(SceInt32 reqId,
				      const SceNpTusVirtualUserId *targetVirtualUserId,
				      const SceNpTusSlotId slotIdArray[],
				      SceNpTusVariable variableArray[], SceSize variableArraySize,
				      SceInt32 arrayNum, void *option)
{
	return tusGetMultiSlotVariableCommon(reqId, NULL, targetVirtualUserId, 1, slotIdArray,
					     variableArray, variableArraySize, arrayNum, 0, option);
}

int sceNpTusGetMultiSlotVariableAsync(SceInt32 reqId, const SceNpId *targetNpId,
				      const SceNpTusSlotId slotIdArray[],
				      SceNpTusVariable variableArray[], SceSize variableArraySize,
				      SceInt32 arrayNum, void *option)
{
	return tusGetMultiSlotVariableCommon(reqId, targetNpId, NULL, 0, slotIdArray,
					     variableArray, variableArraySize, arrayNum, 1, option);
}

int sceNpTusGetMultiSlotVariableVUserAsync(SceInt32 reqId,
					   const SceNpTusVirtualUserId *targetVirtualUserId,
					   const SceNpTusSlotId slotIdArray[],
					   SceNpTusVariable variableArray[],
					   SceSize variableArraySize, SceInt32 arrayNum,
					   void *option)
{
	return tusGetMultiSlotVariableCommon(reqId, NULL, targetVirtualUserId, 1, slotIdArray,
					     variableArray, variableArraySize, arrayNum, 1, option);
}

static int tusGetMultiUserVariableCommon(SceInt32 reqId, const SceNpId *targetNpIdArray,
					 const SceNpTusVirtualUserId *targetVUserArray,
					 SceInt32 userQueryMode, SceInt32 sortType,
					 SceNpTusSlotId slotId, SceNpTusVariable *variableArray,
					 SceSize variableArraySize, SceInt32 arrayNum,
					 int isAsync, SceNpTusGetFriendsVariableOptParam *option)
{
	NpTusRequestCtx *req = NULL;
	SceUInt32 startSerialRank = 1;
	int ret;

	if (variableArray == NULL)
		return SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
	if (arrayNum == 0)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;

	if ((SceInt32)SceLibKernel_9F793F84() < NP_TUS_SDK_VER_320 &&
	    (userQueryMode == NP_TUS_USER_MODE_FRIENDS_SELF ||
	     userQueryMode == NP_TUS_USER_MODE_FRIENDS)) {
		userQueryMode = NP_TUS_USER_MODE_FRIENDS_SELF;
	}

	if (userQueryMode == NP_TUS_USER_MODE_FRIENDS_SELF ||
	    userQueryMode == NP_TUS_USER_MODE_FRIENDS) {
		if (option != NULL) {
			if (option->size != sizeof(SceNpTusGetFriendsVariableOptParam))
				return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
			if (option->startSerialRank != NULL)
				startSerialRank = *option->startSerialRank;
		}
		switch (sortType) {
		case SCE_NP_TUS_VARIABLE_SORTTYPE_DESCENDING_DATE:
		case SCE_NP_TUS_VARIABLE_SORTTYPE_ASCENDING_DATE:
		case SCE_NP_TUS_VARIABLE_SORTTYPE_DESCENDING_VALUE:
		case SCE_NP_TUS_VARIABLE_SORTTYPE_ASCENDING_VALUE:
			break;
		default:
			return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
		}
	} else if (option != NULL) {
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
	}

	if ((userQueryMode == NP_TUS_USER_MODE_VUSER &&
	     arrayNum > SCE_NP_TUS_MAX_USER_NUM_PER_REQUEST) ||
	    (userQueryMode == NP_TUS_USER_MODE_NPID &&
	     arrayNum > SCE_NP_TUS_MAX_USER_NUM_PER_REQUEST) ||
	    (userQueryMode == NP_TUS_USER_MODE_FRIENDS_SELF &&
	     arrayNum > SCE_NP_TUS_MAX_SELECTED_FRIENDS_NUM) ||
	    (userQueryMode == NP_TUS_USER_MODE_FRIENDS &&
	     arrayNum > SCE_NP_TUS_MAX_SELECTED_FRIENDS_NUM))
		return SCE_NP_COMMUNITY_ERROR_TOO_MANY_NPID;

	SceSize expectedSize = (SceSize)(sizeof(SceNpTusVariable) * arrayNum);
	if (variableArraySize != expectedSize)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ALIGNMENT;
	if (slotId < 0)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;

	ret = tusLookupRequest(&req, reqId);
	if (ret < 0)
		return ret;

	NpTusMultiUserPayload *payload =
		(NpTusMultiUserPayload *)tusMemAlloc(sizeof(NpTusMultiUserPayload));
	if (payload == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		goto done;
	}
	sceClibMemset(payload, 0, sizeof(*payload));
	payload->slotId = slotId;
	ret = tusTrackAlloc(req, payload);
	if (ret < 0) {
		tusMemFree(payload);
		goto done;
	}

	SceSize targetBytes = (SceSize)(sizeof(SceNpId) * arrayNum);
	payload->targetNpIdArray = (SceNpId *)tusMemAlloc(targetBytes);
	if (payload->targetNpIdArray == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		goto done;
	}
	sceClibMemset(payload->targetNpIdArray, 0, targetBytes);
	ret = tusTrackAlloc(req, payload->targetNpIdArray);
	if (ret < 0) {
		tusMemFree(payload->targetNpIdArray);
		payload->targetNpIdArray = NULL;
		goto done;
	}

	if (userQueryMode == NP_TUS_USER_MODE_NPID) {
		if (targetNpIdArray == NULL) {
			ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
			goto done;
		}
		for (SceInt32 i = 0; i < arrayNum; ++i)
			payload->targetNpIdArray[i] = targetNpIdArray[i];
	} else if (userQueryMode == NP_TUS_USER_MODE_VUSER) {
		if (targetVUserArray == NULL) {
			ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
			goto done;
		}
		for (SceInt32 i = 0; i < arrayNum; ++i) {
			sceClibMemcpy_safe(&payload->targetNpIdArray[i], &targetVUserArray[i],
					   sizeof(SceNpTusVirtualUserId));
		}
	}

	NpTusVarOutWrapper *outWrap = (NpTusVarOutWrapper *)tusMemAlloc(sizeof(NpTusVarOutWrapper));
	if (outWrap == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		goto done;
	}
	sceClibMemset(outWrap, 0, sizeof(*outWrap));
	ret = tusTrackAlloc(req, outWrap);
	if (ret < 0) {
		tusMemFree(outWrap);
		goto done;
	}

	payload->reqId = reqId;
	payload->selfNpId = req->titleCtx.selfNpId;
	payload->userQueryMode = userQueryMode;
	payload->sortType = sortType;
	payload->commId = req->titleCtx.commId;
	payload->arrayNum = arrayNum;
	payload->startSerialRank = startSerialRank;

	outWrap->variableArray = variableArray;
	req->inBuf0 = payload;
	req->inSize0 = sizeof(NpTusMultiSlotPayload);
	req->inBuf1 = payload->targetNpIdArray;
	req->inSize1 = targetBytes;
	req->outBuf0 = outWrap->variableArray;
	req->outSize0 = expectedSize;
	if (option != NULL && option->hits != NULL) {
		req->outBuf1 = option->hits;
		req->outSize1 = sizeof(SceUInt32);
	}

	ret = tusEnqueueWork(NP_TUS_WORK_GET_MULTI_USER_VAR, req);
	if (ret >= 0)
		ret = tusFinishDispatch(req, isAsync);

done:
	if (req != NULL)
		tusReleaseRequest(req);
	return ret;
}

int sceNpTusGetMultiUserVariable(SceInt32 reqId, const SceNpId targetNpIdArray[],
				 SceNpTusSlotId slotId, SceNpTusVariable variableArray[],
				 SceSize variableArraySize, SceInt32 arrayNum, void *option)
{
	return tusGetMultiUserVariableCommon(reqId, targetNpIdArray, NULL, NP_TUS_USER_MODE_NPID,
					     0, slotId, variableArray, variableArraySize, arrayNum,
					     0, (SceNpTusGetFriendsVariableOptParam *)option);
}

int sceNpTusGetMultiUserVariableVUser(SceInt32 reqId,
				      const SceNpTusVirtualUserId targetVirtualUserIdArray[],
				      SceNpTusSlotId slotId, SceNpTusVariable variableArray[],
				      SceSize variableArraySize, SceInt32 arrayNum, void *option)
{
	return tusGetMultiUserVariableCommon(reqId, NULL, targetVirtualUserIdArray,
					     NP_TUS_USER_MODE_VUSER, 0, slotId, variableArray,
					     variableArraySize, arrayNum, 0,
					     (SceNpTusGetFriendsVariableOptParam *)option);
}

int sceNpTusGetMultiUserVariableAsync(SceInt32 reqId, const SceNpId targetNpIdArray[],
				      SceNpTusSlotId slotId, SceNpTusVariable variableArray[],
				      SceSize variableArraySize, SceInt32 arrayNum, void *option)
{
	return tusGetMultiUserVariableCommon(reqId, targetNpIdArray, NULL, NP_TUS_USER_MODE_NPID,
					     0, slotId, variableArray, variableArraySize, arrayNum,
					     1, (SceNpTusGetFriendsVariableOptParam *)option);
}

int sceNpTusGetMultiUserVariableVUserAsync(SceInt32 reqId,
					   const SceNpTusVirtualUserId targetVirtualUserIdArray[],
					   SceNpTusSlotId slotId, SceNpTusVariable variableArray[],
					   SceSize variableArraySize, SceInt32 arrayNum,
					   void *option)
{
	return tusGetMultiUserVariableCommon(reqId, NULL, targetVirtualUserIdArray,
					     NP_TUS_USER_MODE_VUSER, 0, slotId, variableArray,
					     variableArraySize, arrayNum, 1,
					     (SceNpTusGetFriendsVariableOptParam *)option);
}

int sceNpTusGetFriendsVariable(SceInt32 reqId, SceNpTusSlotId slotId, SceBool includeSelf,
			       SceInt32 sortType, SceNpTusVariable variableArray[],
			       SceSize variableArraySize, SceInt32 arrayNum,
			       SceNpTusGetFriendsVariableOptParam *option)
{
	SceInt32 mode = (includeSelf != 0) ? NP_TUS_USER_MODE_FRIENDS_SELF
					   : NP_TUS_USER_MODE_FRIENDS;
	return tusGetMultiUserVariableCommon(reqId, NULL, NULL, mode, sortType, slotId,
					     variableArray, variableArraySize, arrayNum, 0, option);
}

int sceNpTusGetFriendsVariableAsync(SceInt32 reqId, SceNpTusSlotId slotId, SceBool includeSelf,
				    SceInt32 sortType, SceNpTusVariable variableArray[],
				    SceSize variableArraySize, SceInt32 arrayNum,
				    SceNpTusGetFriendsVariableOptParam *option)
{
	SceInt32 mode = (includeSelf != 0) ? NP_TUS_USER_MODE_FRIENDS_SELF
					   : NP_TUS_USER_MODE_FRIENDS;
	return tusGetMultiUserVariableCommon(reqId, NULL, NULL, mode, sortType, slotId,
					     variableArray, variableArraySize, arrayNum, 1, option);
}

static int tusAddAndGetVariableCommon(SceInt32 reqId, const SceNpId *targetNpId,
				      const SceNpTusVirtualUserId *targetVUser, int isVirtualUser,
				      SceNpTusSlotId slotId, SceInt64 inVariable,
				      const SceNpId *isLastChangedAuthor,
				      const SceRtcTick *isLastChangedDate,
				      SceNpTusVariable *outVariable, SceSize outVariableSize,
				      int isAsync, void *option)
{
	NpTusRequestCtx *req = NULL;
	int ret;

	if (s_tusInitialized != 1)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
	if (option != NULL || slotId < 0)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
	if (outVariableSize != sizeof(SceNpTusVariable))
		return SCE_NP_COMMUNITY_ERROR_INVALID_ALIGNMENT;

	ret = tusLookupRequest(&req, reqId);
	if (ret < 0)
		return ret;

	NpTusAddAndGetVarPayload *payload =
		(NpTusAddAndGetVarPayload *)tusMemAlloc(sizeof(NpTusAddAndGetVarPayload));
	if (payload == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		goto done;
	}
	sceClibMemset(payload, 0, sizeof(*payload));
	ret = tusTrackAlloc(req, payload);
	if (ret < 0) {
		tusMemFree(payload);
		goto done;
	}

	NpTusVarOutWrapper *outWrap = (NpTusVarOutWrapper *)tusMemAlloc(sizeof(NpTusVarOutWrapper));
	if (outWrap == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		goto done;
	}
	sceClibMemset(outWrap, 0, sizeof(*outWrap));
	ret = tusTrackAlloc(req, outWrap);
	if (ret < 0) {
		tusMemFree(outWrap);
		goto done;
	}

	if (isVirtualUser != 0) {
		if (targetVUser == NULL) {
			ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
			goto done;
		}
		sceClibMemcpy_safe(&payload->targetNpId, targetVUser,
				   sizeof(SceNpTusVirtualUserId));
	} else {
		if (targetNpId == NULL) {
			ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
			goto done;
		}
		payload->targetNpId = *targetNpId;
	}

	payload->reqId = reqId;
	payload->selfNpId = req->titleCtx.selfNpId;
	payload->isVirtualUser = isVirtualUser;
	payload->commId = req->titleCtx.commId;
	payload->inVariable = inVariable;
	payload->slotId = slotId;

	outWrap->variableArray = outVariable;
	if (isLastChangedAuthor != NULL) {
		payload->hasAuthor = 1;
		payload->isLastChangedAuthor = *isLastChangedAuthor;
	}
	if (isLastChangedDate != NULL) {
		payload->hasDate = 1;
		payload->isLastChangedDate = *isLastChangedDate;
	}

	req->inBuf0 = payload;
	req->inSize0 = sizeof(*payload);
	req->outBuf0 = outVariable;
	req->outSize0 = outVariableSize;

	ret = tusEnqueueWork(NP_TUS_WORK_ADD_AND_GET_VAR, req);
	if (ret >= 0)
		ret = tusFinishDispatch(req, isAsync);

done:
	if (req != NULL)
		tusReleaseRequest(req);
	return ret;
}

int sceNpTusAddAndGetVariable(SceInt32 reqId, const SceNpId *targetNpId, SceNpTusSlotId slotId,
			      SceInt64 inVariable, const SceNpId *isLastChangedAuthor,
			      const SceRtcTick *isLastChangedDate, SceNpTusVariable *outVariable,
			      SceSize outVariableSize, void *option)
{
	return tusAddAndGetVariableCommon(reqId, targetNpId, NULL, 0, slotId, inVariable,
					  isLastChangedAuthor, isLastChangedDate, outVariable,
					  outVariableSize, 0, option);
}

int sceNpTusAddAndGetVariableVUser(SceInt32 reqId,
				   const SceNpTusVirtualUserId *targetVirtualUserId,
				   SceNpTusSlotId slotId, SceInt64 inVariable,
				   const SceNpId *isLastChangedAuthor,
				   const SceRtcTick *isLastChangedDate,
				   SceNpTusVariable *outVariable, SceSize outVariableSize,
				   void *option)
{
	return tusAddAndGetVariableCommon(reqId, NULL, targetVirtualUserId, 1, slotId, inVariable,
					  isLastChangedAuthor, isLastChangedDate, outVariable,
					  outVariableSize, 0, option);
}

int sceNpTusAddAndGetVariableAsync(SceInt32 reqId, const SceNpId *targetNpId, SceNpTusSlotId slotId,
				   SceInt64 inVariable, const SceNpId *isLastChangedAuthor,
				   const SceRtcTick *isLastChangedDate,
				   SceNpTusVariable *outVariable, SceSize outVariableSize,
				   void *option)
{
	return tusAddAndGetVariableCommon(reqId, targetNpId, NULL, 0, slotId, inVariable,
					  isLastChangedAuthor, isLastChangedDate, outVariable,
					  outVariableSize, 1, option);
}

int sceNpTusAddAndGetVariableVUserAsync(SceInt32 reqId,
					const SceNpTusVirtualUserId *targetVirtualUserId,
					SceNpTusSlotId slotId, SceInt64 inVariable,
					const SceNpId *isLastChangedAuthor,
					const SceRtcTick *isLastChangedDate,
					SceNpTusVariable *outVariable, SceSize outVariableSize,
					void *option)
{
	return tusAddAndGetVariableCommon(reqId, NULL, targetVirtualUserId, 1, slotId, inVariable,
					  isLastChangedAuthor, isLastChangedDate, outVariable,
					  outVariableSize, 1, option);
}

static int tusTryAndSetVariableCommon(SceInt32 reqId, const SceNpId *targetNpId,
				      const SceNpTusVirtualUserId *targetVUser, int isVirtualUser,
				      SceNpTusSlotId slotId, SceInt32 opeType, SceInt64 variable,
				      const SceInt64 *compareValue,
				      const SceNpId *isLastChangedAuthor,
				      const SceRtcTick *isLastChangedDate,
				      SceNpTusVariable *resultVariable, SceSize resultVariableSize,
				      int isAsync, void *option)
{
	NpTusRequestCtx *req = NULL;
	int ret;

	if (s_tusInitialized != 1)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
	if (resultVariable == NULL)
		return SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
	if (option != NULL || slotId < 0)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
	if (resultVariableSize != sizeof(SceNpTusVariable))
		return SCE_NP_COMMUNITY_ERROR_INVALID_ALIGNMENT;

	ret = tusLookupRequest(&req, reqId);
	if (ret < 0)
		return ret;

	NpTusTryAndSetVarPayload *payload =
		(NpTusTryAndSetVarPayload *)tusMemAlloc(sizeof(NpTusTryAndSetVarPayload));
	if (payload == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		goto done;
	}
	sceClibMemset(payload, 0, sizeof(*payload));
	ret = tusTrackAlloc(req, payload);
	if (ret < 0) {
		tusMemFree(payload);
		goto done;
	}

	if (isVirtualUser != 0) {
		if (targetVUser == NULL) {
			ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
			goto done;
		}
		sceClibMemcpy_safe(&payload->targetNpId, targetVUser,
				   sizeof(SceNpTusVirtualUserId));
	} else {
		if (targetNpId == NULL) {
			ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
			goto done;
		}
		payload->targetNpId = *targetNpId;
	}

	payload->reqId = reqId;
	payload->selfNpId = req->titleCtx.selfNpId;
	payload->isVirtualUser = isVirtualUser;
	payload->commId = req->titleCtx.commId;
	payload->slotId = slotId;
	payload->opeType = opeType;
	payload->variable = variable;

	if (compareValue != NULL) {
		payload->hasCompareValue = 1;
		payload->compareValue = *compareValue;
	}
	if (isLastChangedAuthor != NULL) {
		payload->hasAuthor = 1;
		payload->isLastChangedAuthor = *isLastChangedAuthor;
	}
	if (isLastChangedDate != NULL) {
		payload->hasDate = 1;
		payload->isLastChangedDate = *isLastChangedDate;
	}

	req->inBuf0 = payload;
	req->inSize0 = sizeof(*payload);
	req->outBuf0 = resultVariable;
	req->outSize0 = resultVariableSize;

	ret = tusEnqueueWork(NP_TUS_WORK_TRY_AND_SET_VAR, req);
	if (ret >= 0)
		ret = tusFinishDispatch(req, isAsync);

done:
	if (req != NULL)
		tusReleaseRequest(req);
	return ret;
}

int sceNpTusTryAndSetVariable(SceInt32 reqId, const SceNpId *targetNpId, SceNpTusSlotId slotId,
			      SceInt32 opeType, SceInt64 variable, const SceInt64 *compareValue,
			      const SceNpId *isLastChangedAuthor,
			      const SceRtcTick *isLastChangedDate, SceNpTusVariable *resultVariable,
			      SceSize resultVariableSize, void *option)
{
	return tusTryAndSetVariableCommon(reqId, targetNpId, NULL, 0, slotId, opeType, variable,
					  compareValue, isLastChangedAuthor, isLastChangedDate,
					  resultVariable, resultVariableSize, 0, option);
}

int sceNpTusTryAndSetVariableVUser(SceInt32 reqId,
				   const SceNpTusVirtualUserId *targetVirtualUserId,
				   SceNpTusSlotId slotId, SceInt32 opeType, SceInt64 variable,
				   const SceInt64 *compareValue,
				   const SceNpId *isLastChangedAuthor,
				   const SceRtcTick *isLastChangedDate,
				   SceNpTusVariable *resultVariable, SceSize resultVariableSize,
				   void *option)
{
	return tusTryAndSetVariableCommon(reqId, NULL, targetVirtualUserId, 1, slotId, opeType,
					  variable, compareValue, isLastChangedAuthor,
					  isLastChangedDate, resultVariable, resultVariableSize, 0,
					  option);
}

int sceNpTusTryAndSetVariableAsync(SceInt32 reqId, const SceNpId *targetNpId, SceNpTusSlotId slotId,
				   SceInt32 opeType, SceInt64 variable,
				   const SceInt64 *compareValue,
				   const SceNpId *isLastChangedAuthor,
				   const SceRtcTick *isLastChangedDate,
				   SceNpTusVariable *resultVariable, SceSize resultVariableSize,
				   void *option)
{
	return tusTryAndSetVariableCommon(reqId, targetNpId, NULL, 0, slotId, opeType, variable,
					  compareValue, isLastChangedAuthor, isLastChangedDate,
					  resultVariable, resultVariableSize, 1, option);
}

int sceNpTusTryAndSetVariableVUserAsync(SceInt32 reqId,
					const SceNpTusVirtualUserId *targetVirtualUserId,
					SceNpTusSlotId slotId, SceInt32 opeType, SceInt64 variable,
					const SceInt64 *compareValue,
					const SceNpId *isLastChangedAuthor,
					const SceRtcTick *isLastChangedDate,
					SceNpTusVariable *resultVariable,
					SceSize resultVariableSize, void *option)
{
	return tusTryAndSetVariableCommon(reqId, NULL, targetVirtualUserId, 1, slotId, opeType,
					  variable, compareValue, isLastChangedAuthor,
					  isLastChangedDate, resultVariable, resultVariableSize, 1,
					  option);
}

static int tusDeleteMultiSlotCommon(SceInt32 reqId, const SceNpId *targetNpId,
				    const SceNpTusVirtualUserId *targetVUser, int isVirtualUser,
				    const SceNpTusSlotId *slotIdArray, SceInt32 arrayNum,
				    int isAsync, SceInt32 opCode, void *option)
{
	NpTusRequestCtx *req = NULL;
	int ret;

	if (s_tusInitialized != 1)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
	if (slotIdArray == NULL || arrayNum == 0)
		return SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
	if (option != NULL)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
	if (arrayNum > SCE_NP_TUS_MAX_SLOT_NUM_PER_REQUEST)
		return SCE_NP_COMMUNITY_ERROR_TOO_MANY_SLOTID;

	for (SceInt32 i = 0; i < arrayNum; ++i) {
		if (slotIdArray[i] < 0)
			return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
	}

	ret = tusLookupRequest(&req, reqId);
	if (ret < 0)
		return ret;

	NpTusMultiSlotPayload *payload =
		(NpTusMultiSlotPayload *)tusMemAlloc(sizeof(NpTusMultiSlotPayload));
	if (payload == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		goto done;
	}
	sceClibMemset(payload, 0, sizeof(*payload));
	ret = tusTrackAlloc(req, payload);
	if (ret < 0) {
		tusMemFree(payload);
		goto done;
	}

	SceSize slotBytes = (SceSize)(4 * arrayNum);
	payload->slotIdArray = (SceNpTusSlotId *)tusMemAlloc(slotBytes);
	if (payload->slotIdArray == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		goto done;
	}
	sceClibMemcpy_safe(payload->slotIdArray, slotIdArray, slotBytes);
	ret = tusTrackAlloc(req, payload->slotIdArray);
	if (ret < 0) {
		tusMemFree(payload->slotIdArray);
		payload->slotIdArray = NULL;
		goto done;
	}

	if (isVirtualUser != 0) {
		if (targetVUser == NULL) {
			ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
			goto done;
		}
		sceClibMemcpy_safe(&payload->targetNpId, targetVUser,
				   sizeof(SceNpTusVirtualUserId));
	} else {
		if (targetNpId == NULL) {
			ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
			goto done;
		}
		payload->targetNpId = *targetNpId;
	}

	payload->reqId = reqId;
	payload->selfNpId = req->titleCtx.selfNpId;
	payload->isVirtualUser = isVirtualUser;
	payload->commId = req->titleCtx.commId;
	payload->arrayNum = arrayNum;

	req->inBuf0 = payload;
	req->inSize0 = sizeof(*payload);
	req->inBuf1 = payload->slotIdArray;
	req->inSize1 = slotBytes;
	req->outBuf0 = NULL;
	req->outSize0 = 0;

	ret = tusEnqueueWork(opCode, req);
	if (ret >= 0)
		ret = tusFinishDispatch(req, isAsync);

done:
	if (req != NULL)
		tusReleaseRequest(req);
	return ret;
}

int sceNpTusDeleteMultiSlotVariable(SceInt32 reqId, const SceNpId *targetNpId,
				    const SceNpTusSlotId slotIdArray[], SceInt32 arrayNum,
				    void *option)
{
	return tusDeleteMultiSlotCommon(reqId, targetNpId, NULL, 0, slotIdArray, arrayNum, 0,
					NP_TUS_WORK_DELETE_MULTI_SLOT_VAR, option);
}

int sceNpTusDeleteMultiSlotVariableVUser(SceInt32 reqId,
					 const SceNpTusVirtualUserId *targetVirtualUserId,
					 const SceNpTusSlotId slotIdArray[], SceInt32 arrayNum,
					 void *option)
{
	return tusDeleteMultiSlotCommon(reqId, NULL, targetVirtualUserId, 1, slotIdArray, arrayNum,
					0, NP_TUS_WORK_DELETE_MULTI_SLOT_VAR, option);
}

int sceNpTusDeleteMultiSlotVariableAsync(SceInt32 reqId, const SceNpId *targetNpId,
					 const SceNpTusSlotId slotIdArray[], SceInt32 arrayNum,
					 void *option)
{
	return tusDeleteMultiSlotCommon(reqId, targetNpId, NULL, 0, slotIdArray, arrayNum, 1,
					NP_TUS_WORK_DELETE_MULTI_SLOT_VAR, option);
}

int sceNpTusDeleteMultiSlotVariableVUserAsync(SceInt32 reqId,
					      const SceNpTusVirtualUserId *targetVirtualUserId,
					      const SceNpTusSlotId slotIdArray[], SceInt32 arrayNum,
					      void *option)
{
	return tusDeleteMultiSlotCommon(reqId, NULL, targetVirtualUserId, 1, slotIdArray, arrayNum,
					1, NP_TUS_WORK_DELETE_MULTI_SLOT_VAR, option);
}

int sceNpTusDeleteMultiSlotData(SceInt32 reqId, const SceNpId *targetNpId,
				const SceNpTusSlotId slotIdArray[], SceInt32 arrayNum,
				void *option)
{
	return tusDeleteMultiSlotCommon(reqId, targetNpId, NULL, 0, slotIdArray, arrayNum, 0,
					NP_TUS_WORK_DELETE_MULTI_SLOT_DATA, option);
}

int sceNpTusDeleteMultiSlotDataVUser(SceInt32 reqId,
				     const SceNpTusVirtualUserId *targetVirtualUserId,
				     const SceNpTusSlotId slotIdArray[], SceInt32 arrayNum,
				     void *option)
{
	return tusDeleteMultiSlotCommon(reqId, NULL, targetVirtualUserId, 1, slotIdArray, arrayNum,
					0, NP_TUS_WORK_DELETE_MULTI_SLOT_DATA, option);
}

int sceNpTusDeleteMultiSlotDataAsync(SceInt32 reqId, const SceNpId *targetNpId,
				     const SceNpTusSlotId slotIdArray[], SceInt32 arrayNum,
				     void *option)
{
	return tusDeleteMultiSlotCommon(reqId, targetNpId, NULL, 0, slotIdArray, arrayNum, 1,
					NP_TUS_WORK_DELETE_MULTI_SLOT_DATA, option);
}

int sceNpTusDeleteMultiSlotDataVUserAsync(SceInt32 reqId,
					  const SceNpTusVirtualUserId *targetVirtualUserId,
					  const SceNpTusSlotId slotIdArray[], SceInt32 arrayNum,
					  void *option)
{
	return tusDeleteMultiSlotCommon(reqId, NULL, targetVirtualUserId, 1, slotIdArray, arrayNum,
					1, NP_TUS_WORK_DELETE_MULTI_SLOT_DATA, option);
}

static int tusSetDataCommon(SceInt32 reqId, const SceNpId *targetNpId,
			    const SceNpTusVirtualUserId *targetVUser, int isVirtualUser,
			    SceNpTusSlotId slotId, SceSize totalSize, SceSize sendSize,
			    const void *data, const SceNpTusDataInfo *info, SceSize infoStructSize,
			    const SceNpId *isLastChangedAuthor, const SceRtcTick *isLastChangedDate,
			    int isAsync, void *option)
{
	NpTusRequestCtx *req = NULL;
	NpTusSetDataPayload *payload = NULL;
	int ret;

	if (s_tusInitialized != 1)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
	if (data == NULL || totalSize == 0)
		return SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
	if (slotId < 0 || option != NULL)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
	if (info != NULL) {
		if (infoStructSize != sizeof(SceNpTusDataInfo))
			return SCE_NP_COMMUNITY_ERROR_INVALID_ALIGNMENT;
		if (info->infoSize > SCE_NP_TUS_DATA_INFO_MAX_SIZE)
			return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
	}

	ret = tusLookupRequest(&req, reqId);
	if (ret < 0)
		return ret;

	NpTusDataStreamState *st = (NpTusDataStreamState *)req->streamState;
	if (st == NULL) {
		req->streamState = tusMemAlloc(sizeof(NpTusDataStreamState));
		if (req->streamState == NULL) {
			ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
			goto done;
		}
		ret = tusTrackAlloc(req, req->streamState);
		if (ret < 0) {
			tusMemFree(req->streamState);
			req->streamState = NULL;
			goto done;
		}

		payload = (NpTusSetDataPayload *)tusMemAlloc(sizeof(NpTusSetDataPayload));
		if (payload == NULL) {
			ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
			goto done;
		}
		sceClibMemset(payload, 0, sizeof(*payload));
		ret = tusTrackAlloc(req, payload);
		if (ret < 0) {
			tusMemFree(payload);
			goto done;
		}

		sceClibMemset(req->streamState, 0, sizeof(NpTusDataStreamState));
		st = (NpTusDataStreamState *)req->streamState;
		st->hdr.state = 1;
	}

	if (st->hdr.state == 1) {
		if (st->status.data == NULL) {
			if (info != NULL)
				st->status.info = *info;
			st->status.dataSize = totalSize;
		}

		if (payload == NULL)
			payload = (NpTusSetDataPayload *)req->inBuf0;

		st->hdr.remaining = sendSize;
		payload->slotId = slotId;

		if (isVirtualUser != 0) {
			if (targetVUser == NULL) {
				ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
				goto done;
			}
			sceClibMemcpy_safe(&payload->targetNpId, targetVUser,
					   sizeof(SceNpTusVirtualUserId));
		} else {
			if (targetNpId == NULL) {
				ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
				goto done;
			}
			payload->targetNpId = *targetNpId;
		}

		payload->reqId = reqId;
		payload->selfNpId = req->titleCtx.selfNpId;
		payload->isVirtualUser = isVirtualUser;
		payload->commId = req->titleCtx.commId;
		payload->totalSize = totalSize;
		payload->sendSize = sendSize;
		payload->info = st->status.info;
		payload->data = data;

		if (isLastChangedAuthor != NULL) {
			payload->hasAuthor = 1;
			payload->isLastChangedAuthor = *isLastChangedAuthor;
		}
		if (isLastChangedDate != NULL) {
			payload->hasDate = 1;
			payload->isLastChangedDate = *isLastChangedDate;
		}

		req->inBuf0 = payload;
		req->inSize0 = sizeof(*payload);
		req->inBuf1 = (void *)data;
		req->inSize1 = sendSize;
		req->outBuf0 = NULL;
		req->outSize0 = 0;
		req->completed = 0;

		ret = tusEnqueueWork(NP_TUS_WORK_SET_DATA, req);
		if (ret >= 0)
			ret = tusFinishDispatch(req, isAsync);
	} else if (st->hdr.state == 2) {
		ret = 0;
	} else if (st->hdr.state == 3) {
		ret = req->asyncResult;
	}

done:
	if (req != NULL)
		tusReleaseRequest(req);
	return ret;
}

int sceNpTusSetData(SceInt32 reqId, const SceNpId *targetNpId, SceNpTusSlotId slotId,
		    SceSize totalSize, SceSize sendSize, const void *data,
		    const SceNpTusDataInfo *info, SceSize infoStructSize,
		    const SceNpId *isLastChangedAuthor, const SceRtcTick *isLastChangedDate,
		    void *option)
{
	return tusSetDataCommon(reqId, targetNpId, NULL, 0, slotId, totalSize, sendSize, data,
				info, infoStructSize, isLastChangedAuthor, isLastChangedDate, 0,
				option);
}

int sceNpTusSetDataVUser(SceInt32 reqId, const SceNpTusVirtualUserId *targetVirtualUserId,
			 SceNpTusSlotId slotId, SceSize totalSize, SceSize sendSize,
			 const void *data, const SceNpTusDataInfo *info, SceSize infoStructSize,
			 const SceNpId *isLastChangedAuthor, const SceRtcTick *isLastChangedDate,
			 void *option)
{
	return tusSetDataCommon(reqId, NULL, targetVirtualUserId, 1, slotId, totalSize, sendSize,
				data, info, infoStructSize, isLastChangedAuthor, isLastChangedDate,
				0, option);
}

int sceNpTusSetDataAsync(SceInt32 reqId, const SceNpId *targetNpId, SceNpTusSlotId slotId,
			 SceSize totalSize, SceSize sendSize, const void *data,
			 const SceNpTusDataInfo *info, SceSize infoStructSize,
			 const SceNpId *isLastChangedAuthor, const SceRtcTick *isLastChangedDate,
			 void *option)
{
	return tusSetDataCommon(reqId, targetNpId, NULL, 0, slotId, totalSize, sendSize, data,
				info, infoStructSize, isLastChangedAuthor, isLastChangedDate, 1,
				option);
}

int sceNpTusSetDataVUserAsync(SceInt32 reqId, const SceNpTusVirtualUserId *targetVirtualUserId,
			      SceNpTusSlotId slotId, SceSize totalSize, SceSize sendSize,
			      const void *data, const SceNpTusDataInfo *info,
			      SceSize infoStructSize, const SceNpId *isLastChangedAuthor,
			      const SceRtcTick *isLastChangedDate, void *option)
{
	return tusSetDataCommon(reqId, NULL, targetVirtualUserId, 1, slotId, totalSize, sendSize,
				data, info, infoStructSize, isLastChangedAuthor, isLastChangedDate,
				1, option);
}

static int tusGetDataCommon(SceInt32 reqId, const SceNpId *targetNpId,
			    const SceNpTusVirtualUserId *targetVUser, int isVirtualUser,
			    SceNpTusSlotId slotId, SceNpTusDataStatus *dataStatus,
			    SceSize dataStatusSize, void *data, SceSize recvSize, int isAsync,
			    void *option)
{
	NpTusRequestCtx *req = NULL;
	NpTusGetDataPayload *payload = NULL;
	int ret;

	if (s_tusInitialized != 1)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
	if (targetNpId == NULL && targetVUser == NULL)
		return SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
	if (option != NULL || slotId < 0)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
	if (dataStatusSize != sizeof(SceNpTusDataStatus))
		return SCE_NP_COMMUNITY_ERROR_INVALID_ALIGNMENT;

	ret = tusLookupRequest(&req, reqId);
	if (ret < 0)
		return ret;

	NpTusDataStreamState *st = (NpTusDataStreamState *)req->streamState;
	if (st == NULL) {
		req->streamState = tusMemAlloc(sizeof(NpTusDataStreamState));
		if (req->streamState == NULL) {
			ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
			goto done;
		}
		sceClibMemset(req->streamState, 0, sizeof(NpTusDataStreamState));
		ret = tusTrackAlloc(req, req->streamState);
		if (ret < 0) {
			tusMemFree(req->streamState);
			req->streamState = NULL;
			goto done;
		}

		payload = (NpTusGetDataPayload *)tusMemAlloc(sizeof(NpTusGetDataPayload));
		if (payload == NULL) {
			ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
			goto done;
		}
		sceClibMemset(payload, 0, sizeof(*payload));
		ret = tusTrackAlloc(req, payload);
		if (ret < 0) {
			tusMemFree(payload);
			goto done;
		}

		st = (NpTusDataStreamState *)req->streamState;
		st->hdr.state = 1;
	}

	if (st->hdr.state == 1) {
		if (payload == NULL)
			payload = (NpTusGetDataPayload *)req->inBuf0;

		if (st->hdr.firstDataBuf == NULL && data != NULL)
			st->hdr.firstDataBuf = data;

		payload->slotId = slotId;
		if (isVirtualUser != 0) {
			if (targetVUser == NULL) {
				ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
				goto done;
			}
			sceClibMemcpy_safe(&payload->targetNpId, targetVUser,
					   sizeof(SceNpTusVirtualUserId));
		} else {
			if (targetNpId == NULL) {
				ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
				goto done;
			}
			payload->targetNpId = *targetNpId;
		}

		st->hdr.remaining = recvSize;
		++st->hdr.callCount;

		payload->reqId = reqId;
		payload->selfNpId = req->titleCtx.selfNpId;
		payload->isVirtualUser = isVirtualUser;
		payload->commId = req->titleCtx.commId;
		payload->recvSize = recvSize;

		req->inBuf0 = payload;
		req->inSize0 = sizeof(*payload);
		req->outBuf0 = dataStatus;
		req->outSize0 = dataStatusSize;
		req->outBuf1 = data;
		req->outSize1 = recvSize;
		req->completed = 0;

		ret = tusEnqueueWork(NP_TUS_WORK_GET_DATA, req);
		if (ret < 0)
			goto done;
	}

	ret = tusFinishDispatch(req, isAsync);

done:
	if (req != NULL)
		tusReleaseRequest(req);
	return ret;
}

int sceNpTusGetData(SceInt32 reqId, const SceNpId *targetNpId, SceNpTusSlotId slotId,
		    SceNpTusDataStatus *dataStatus, SceSize dataStatusSize, void *data,
		    SceSize recvSize, void *option)
{
	return tusGetDataCommon(reqId, targetNpId, NULL, 0, slotId, dataStatus, dataStatusSize,
				data, recvSize, 0, option);
}

int sceNpTusGetDataVUser(SceInt32 reqId, const SceNpTusVirtualUserId *targetVirtualUserId,
			 SceNpTusSlotId slotId, SceNpTusDataStatus *dataStatus,
			 SceSize dataStatusSize, void *data, SceSize recvSize, void *option)
{
	return tusGetDataCommon(reqId, NULL, targetVirtualUserId, 1, slotId, dataStatus,
				dataStatusSize, data, recvSize, 0, option);
}

int sceNpTusGetDataAsync(SceInt32 reqId, const SceNpId *targetNpId, SceNpTusSlotId slotId,
			 SceNpTusDataStatus *dataStatus, SceSize dataStatusSize, void *data,
			 SceSize recvSize, void *option)
{
	return tusGetDataCommon(reqId, targetNpId, NULL, 0, slotId, dataStatus, dataStatusSize,
				data, recvSize, 1, option);
}

int sceNpTusGetDataVUserAsync(SceInt32 reqId, const SceNpTusVirtualUserId *targetVirtualUserId,
			      SceNpTusSlotId slotId, SceNpTusDataStatus *dataStatus,
			      SceSize dataStatusSize, void *data, SceSize recvSize, void *option)
{
	return tusGetDataCommon(reqId, NULL, targetVirtualUserId, 1, slotId, dataStatus,
				dataStatusSize, data, recvSize, 1, option);
}

static int tusGetMultiSlotDataStatusCommon(SceInt32 reqId, const SceNpId *targetNpId,
					   const SceNpTusVirtualUserId *targetVUser,
					   int isVirtualUser, const SceNpTusSlotId *slotIdArray,
					   SceNpTusDataStatus *statusArray, SceSize statusArraySize,
					   SceInt32 arrayNum, int isAsync, void *option)
{
	NpTusRequestCtx *req = NULL;
	int ret;

	if (s_tusInitialized != 1)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
	if (slotIdArray == NULL || statusArray == NULL)
		return SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
	if (arrayNum == 0 || option != NULL)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
	if (statusArraySize != (SceSize)(sizeof(SceNpTusDataStatus) * arrayNum))
		return SCE_NP_COMMUNITY_ERROR_INVALID_ALIGNMENT;
	if (arrayNum > SCE_NP_TUS_MAX_SLOT_NUM_PER_REQUEST)
		return SCE_NP_COMMUNITY_ERROR_TOO_MANY_SLOTID;

	for (SceInt32 i = 0; i < arrayNum; ++i) {
		if (slotIdArray[i] < 0)
			return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
	}

	ret = tusLookupRequest(&req, reqId);
	if (ret < 0)
		return ret;

	NpTusMultiSlotPayload *payload =
		(NpTusMultiSlotPayload *)tusMemAlloc(sizeof(NpTusMultiSlotPayload));
	if (payload == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		goto done;
	}
	sceClibMemset(payload, 0, sizeof(*payload));
	ret = tusTrackAlloc(req, payload);
	if (ret < 0) {
		tusMemFree(payload);
		goto done;
	}

	SceSize slotBytes = (SceSize)(4 * arrayNum);
	payload->slotIdArray = (SceNpTusSlotId *)tusMemAlloc(slotBytes);
	if (payload->slotIdArray == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		goto done;
	}
	sceClibMemcpy_safe(payload->slotIdArray, slotIdArray, slotBytes);
	ret = tusTrackAlloc(req, payload->slotIdArray);
	if (ret < 0) {
		tusMemFree(payload->slotIdArray);
		payload->slotIdArray = NULL;
		goto done;
	}

	if (isVirtualUser != 0) {
		if (targetVUser == NULL) {
			ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
			goto done;
		}
		sceClibMemcpy_safe(&payload->targetNpId, targetVUser,
				   sizeof(SceNpTusVirtualUserId));
	} else {
		if (targetNpId == NULL) {
			ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
			goto done;
		}
		payload->targetNpId = *targetNpId;
	}

	payload->reqId = reqId;
	payload->selfNpId = req->titleCtx.selfNpId;
	payload->isVirtualUser = isVirtualUser;
	payload->commId = req->titleCtx.commId;
	payload->arrayNum = arrayNum;

	req->inBuf0 = payload;
	req->inSize0 = sizeof(*payload);
	req->inBuf1 = payload->slotIdArray;
	req->inSize1 = slotBytes;
	req->outBuf0 = statusArray;
	req->outSize0 = statusArraySize;

	ret = tusEnqueueWork(NP_TUS_WORK_GET_MULTI_SLOT_STATUS, req);
	if (ret >= 0)
		ret = tusFinishDispatch(req, isAsync);

done:
	if (req != NULL)
		tusReleaseRequest(req);
	return ret;
}

int sceNpTusGetMultiSlotDataStatus(SceInt32 reqId, const SceNpId *targetNpId,
				   const SceNpTusSlotId slotIdArray[],
				   SceNpTusDataStatus statusArray[], SceSize statusArraySize,
				   SceInt32 arrayNum, void *option)
{
	return tusGetMultiSlotDataStatusCommon(reqId, targetNpId, NULL, 0, slotIdArray, statusArray,
					       statusArraySize, arrayNum, 0, option);
}

int sceNpTusGetMultiSlotDataStatusVUser(SceInt32 reqId,
					const SceNpTusVirtualUserId *targetVirtualUserId,
					const SceNpTusSlotId slotIdArray[],
					SceNpTusDataStatus statusArray[], SceSize statusArraySize,
					SceInt32 arrayNum, void *option)
{
	return tusGetMultiSlotDataStatusCommon(reqId, NULL, targetVirtualUserId, 1, slotIdArray,
					       statusArray, statusArraySize, arrayNum, 0, option);
}

int sceNpTusGetMultiSlotDataStatusAsync(SceInt32 reqId, const SceNpId *targetNpId,
					const SceNpTusSlotId slotIdArray[],
					SceNpTusDataStatus statusArray[], SceSize statusArraySize,
					SceInt32 arrayNum, void *option)
{
	return tusGetMultiSlotDataStatusCommon(reqId, targetNpId, NULL, 0, slotIdArray, statusArray,
					       statusArraySize, arrayNum, 1, option);
}

int sceNpTusGetMultiSlotDataStatusVUserAsync(SceInt32 reqId,
					     const SceNpTusVirtualUserId *targetVirtualUserId,
					     const SceNpTusSlotId slotIdArray[],
					     SceNpTusDataStatus statusArray[],
					     SceSize statusArraySize, SceInt32 arrayNum,
					     void *option)
{
	return tusGetMultiSlotDataStatusCommon(reqId, NULL, targetVirtualUserId, 1, slotIdArray,
					       statusArray, statusArraySize, arrayNum, 1, option);
}

static int tusGetMultiUserDataStatusCommon(SceInt32 reqId, const SceNpId *targetNpIdArray,
					   const SceNpTusVirtualUserId *targetVUserArray,
					   SceInt32 userQueryMode, SceInt32 sortType,
					   SceNpTusSlotId slotId, SceNpTusDataStatus *statusArray,
					   SceSize statusArraySize, SceInt32 arrayNum, int isAsync,
					   SceNpTusGetFriendsDataStatusOptParam *option)
{
	NpTusRequestCtx *req = NULL;
	SceUInt32 startSerialRank = 1;
	int ret;

	if (s_tusInitialized != 1)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
	if ((targetNpIdArray == NULL && targetVUserArray == NULL &&
	     userQueryMode != NP_TUS_USER_MODE_FRIENDS &&
	     userQueryMode != NP_TUS_USER_MODE_FRIENDS_SELF) ||
	    statusArray == NULL)
		return SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
	if (arrayNum == 0)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;

	if ((SceInt32)SceLibKernel_9F793F84() < NP_TUS_SDK_VER_320 &&
	    (userQueryMode == NP_TUS_USER_MODE_FRIENDS_SELF ||
	     userQueryMode == NP_TUS_USER_MODE_FRIENDS)) {
		userQueryMode = NP_TUS_USER_MODE_FRIENDS_SELF;
	}

	if (userQueryMode == NP_TUS_USER_MODE_FRIENDS_SELF ||
	    userQueryMode == NP_TUS_USER_MODE_FRIENDS) {
		if (option != NULL) {
			if (option->size != sizeof(SceNpTusGetFriendsDataStatusOptParam))
				return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
			if (option->startSerialRank != NULL)
				startSerialRank = *option->startSerialRank;
		}
		if (sortType < SCE_NP_TUS_DATASTATUS_SORTTYPE_DESCENDING_DATE ||
		    sortType > SCE_NP_TUS_DATASTATUS_SORTTYPE_ASCENDING_DATE)
			return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
	} else if (option != NULL) {
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
	}

	if ((userQueryMode == NP_TUS_USER_MODE_VUSER &&
	     arrayNum > SCE_NP_TUS_MAX_USER_NUM_PER_REQUEST) ||
	    (userQueryMode == NP_TUS_USER_MODE_NPID &&
	     arrayNum > SCE_NP_TUS_MAX_USER_NUM_PER_REQUEST) ||
	    (userQueryMode == NP_TUS_USER_MODE_FRIENDS_SELF &&
	     arrayNum > SCE_NP_TUS_MAX_SELECTED_FRIENDS_NUM) ||
	    (userQueryMode == NP_TUS_USER_MODE_FRIENDS &&
	     arrayNum > SCE_NP_TUS_MAX_SELECTED_FRIENDS_NUM))
		return SCE_NP_COMMUNITY_ERROR_TOO_MANY_NPID;

	if (statusArraySize != (SceSize)(sizeof(SceNpTusDataStatus) * arrayNum))
		return SCE_NP_COMMUNITY_ERROR_INVALID_ALIGNMENT;
	if (slotId < 0)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;

	ret = tusLookupRequest(&req, reqId);
	if (ret < 0)
		return ret;

	NpTusMultiUserPayload *payload =
		(NpTusMultiUserPayload *)tusMemAlloc(sizeof(NpTusMultiUserPayload));
	if (payload == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		goto done;
	}
	sceClibMemset(payload, 0, sizeof(*payload));
	ret = tusTrackAlloc(req, payload);
	if (ret < 0) {
		tusMemFree(payload);
		goto done;
	}

	payload->slotId = slotId;
	SceSize targetBytes = (SceSize)(sizeof(SceNpId) * arrayNum);
	payload->targetNpIdArray = (SceNpId *)tusMemAlloc(targetBytes);
	if (payload->targetNpIdArray == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		goto done;
	}
	sceClibMemset(payload->targetNpIdArray, 0, targetBytes);
	ret = tusTrackAlloc(req, payload->targetNpIdArray);
	if (ret < 0) {
		tusMemFree(payload->targetNpIdArray);
		payload->targetNpIdArray = NULL;
		goto done;
	}

	if (userQueryMode == NP_TUS_USER_MODE_NPID) {
		if (targetNpIdArray == NULL) {
			ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
			goto done;
		}
		for (SceInt32 i = 0; i < arrayNum; ++i)
			payload->targetNpIdArray[i] = targetNpIdArray[i];
	} else if (userQueryMode == NP_TUS_USER_MODE_VUSER) {
		if (targetVUserArray == NULL) {
			ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
			goto done;
		}
		for (SceInt32 i = 0; i < arrayNum; ++i) {
			sceClibMemcpy_safe(&payload->targetNpIdArray[i], &targetVUserArray[i],
					   sizeof(SceNpTusVirtualUserId));
		}
	}

	payload->reqId = reqId;
	payload->selfNpId = req->titleCtx.selfNpId;
	payload->userQueryMode = userQueryMode;
	payload->sortType = sortType;
	payload->commId = req->titleCtx.commId;
	payload->arrayNum = arrayNum;
	payload->startSerialRank = startSerialRank;

	req->inBuf0 = payload;
	req->inSize0 = sizeof(NpTusMultiSlotPayload);
	req->inBuf1 = payload->targetNpIdArray;
	req->inSize1 = targetBytes;
	req->outBuf0 = statusArray;
	req->outSize0 = statusArraySize;
	if (option != NULL && option->hits != NULL) {
		req->outBuf1 = option->hits;
		req->outSize1 = sizeof(SceUInt32);
	}

	ret = tusEnqueueWork(NP_TUS_WORK_GET_MULTI_USER_STATUS, req);
	if (ret >= 0)
		ret = tusFinishDispatch(req, isAsync);

done:
	if (req != NULL)
		tusReleaseRequest(req);
	return ret;
}

int sceNpTusGetMultiUserDataStatus(SceInt32 reqId, const SceNpId targetNpIdArray[],
				   SceNpTusSlotId slotId, SceNpTusDataStatus statusArray[],
				   SceSize statusArraySize, SceInt32 arrayNum, void *option)
{
	return tusGetMultiUserDataStatusCommon(reqId, targetNpIdArray, NULL, NP_TUS_USER_MODE_NPID,
					       0, slotId, statusArray, statusArraySize, arrayNum,
					       0, (SceNpTusGetFriendsDataStatusOptParam *)option);
}

int sceNpTusGetMultiUserDataStatusVUser(SceInt32 reqId,
					const SceNpTusVirtualUserId targetVirtualUserIdArray[],
					SceNpTusSlotId slotId, SceNpTusDataStatus statusArray[],
					SceSize statusArraySize, SceInt32 arrayNum, void *option)
{
	return tusGetMultiUserDataStatusCommon(reqId, NULL, targetVirtualUserIdArray,
					       NP_TUS_USER_MODE_VUSER, 0, slotId, statusArray,
					       statusArraySize, arrayNum, 0,
					       (SceNpTusGetFriendsDataStatusOptParam *)option);
}

int sceNpTusGetMultiUserDataStatusAsync(SceInt32 reqId, const SceNpId targetNpIdArray[],
					SceNpTusSlotId slotId, SceNpTusDataStatus statusArray[],
					size_t statusArraySize, SceInt32 arrayNum, void *option)
{
	return tusGetMultiUserDataStatusCommon(reqId, targetNpIdArray, NULL, NP_TUS_USER_MODE_NPID,
					       0, slotId, statusArray, statusArraySize, arrayNum,
					       1, (SceNpTusGetFriendsDataStatusOptParam *)option);
}

int sceNpTusGetMultiUserDataStatusVUserAsync(SceInt32 reqId,
					     const SceNpTusVirtualUserId targetVirtualUserIdArray[],
					     SceNpTusSlotId slotId,
					     SceNpTusDataStatus statusArray[],
					     size_t statusArraySize, SceInt32 arrayNum,
					     void *option)
{
	return tusGetMultiUserDataStatusCommon(reqId, NULL, targetVirtualUserIdArray,
					       NP_TUS_USER_MODE_VUSER, 0, slotId, statusArray,
					       statusArraySize, arrayNum, 1,
					       (SceNpTusGetFriendsDataStatusOptParam *)option);
}

int sceNpTusGetFriendsDataStatus(SceInt32 reqId, SceNpTusSlotId slotId, SceBool includeSelf,
				 SceInt32 sortType, SceNpTusDataStatus statusArray[],
				 SceSize statusArraySize, SceInt32 arrayNum,
				 SceNpTusGetFriendsDataStatusOptParam *option)
{
	SceInt32 mode = (includeSelf != 0) ? NP_TUS_USER_MODE_FRIENDS_SELF
					   : NP_TUS_USER_MODE_FRIENDS;
	return tusGetMultiUserDataStatusCommon(reqId, NULL, NULL, mode, sortType, slotId,
					       statusArray, statusArraySize, arrayNum, 0, option);
}

int sceNpTusGetFriendsDataStatusAsync(SceInt32 reqId, SceNpTusSlotId slotId, SceBool includeSelf,
				      SceInt32 sortType, SceNpTusDataStatus statusArray[],
				      SceSize statusArraySize, SceInt32 arrayNum,
				      SceNpTusGetFriendsDataStatusOptParam *option)
{
	SceInt32 mode = (includeSelf != 0) ? NP_TUS_USER_MODE_FRIENDS_SELF
					   : NP_TUS_USER_MODE_FRIENDS;
	return tusGetMultiUserDataStatusCommon(reqId, NULL, NULL, mode, sortType, slotId,
					       statusArray, statusArraySize, arrayNum, 1, option);
}

static int tusTssGetDataCommon(SceInt32 reqId, SceNpTssSlotId slotId, void *data, SceSize recvSize,
			       SceSize maxSize, SceSize *contentLength, int isAsync,
			       SceInt32 isSmallStorage, SceNpTssDataStatus *dataStatus,
			       SceSize dataStatusSize, SceNpTssGetDataOptParam *option)
{
	NpTusRequestCtx *req = NULL;
	NpTssGetDataPayload *payload = NULL;
	int ret;

	if (s_tusInitialized != 1)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
	if (option != NULL && option->size != sizeof(SceNpTssGetDataOptParam))
		return SCE_NP_COMMUNITY_ERROR_INVALID_ALIGNMENT;
	if (dataStatus != NULL && dataStatusSize != sizeof(SceNpTssDataStatus))
		return SCE_NP_COMMUNITY_ERROR_INVALID_ALIGNMENT;
	if (slotId < 0)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;

	if (isSmallStorage != 0) {
		SceInt32 sdkVer = (SceInt32)SceLibKernel_9F793F84();
		if (slotId > 15)
			return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
		if (slotId == 0) {
			if (sdkVer < NP_TUS_SDK_VER_250 &&
			    (maxSize == 0 || maxSize > SCE_NP_TSS_MAX_SIZE)) {
				maxSize = SCE_NP_TSS_MAX_SIZE;
				recvSize = SCE_NP_TSS_MAX_SIZE;
			} else if (maxSize > SCE_NP_TSS_MAX_SIZE) {
				return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
			}
		} else {
			if (maxSize > SCE_NP_TSS_EXTRA_SLOT_MAX_SIZE)
				return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
		}
	}

	ret = tusLookupRequest(&req, reqId);
	if (ret < 0)
		return ret;

	NpTssStreamState *st = (NpTssStreamState *)req->streamState;
	if (st == NULL) {
		req->streamState = tusMemAlloc(sizeof(NpTssStreamState));
		if (req->streamState == NULL) {
			ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
			goto done;
		}
		sceClibMemset(req->streamState, 0, sizeof(NpTssStreamState));
		ret = tusTrackAlloc(req, req->streamState);
		if (ret < 0) {
			tusMemFree(req->streamState);
			req->streamState = NULL;
			goto done;
		}

		payload = (NpTssGetDataPayload *)tusMemAlloc(sizeof(NpTssGetDataPayload));
		if (payload == NULL) {
			ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
			goto done;
		}
		sceClibMemset(payload, 0, sizeof(*payload));
		ret = tusTrackAlloc(req, payload);
		if (ret < 0) {
			tusMemFree(payload);
			goto done;
		}

		st = (NpTssStreamState *)req->streamState;
		st->hdr.state = 1;
	}

	if (st->hdr.state == 1) {
		if (payload == NULL)
			payload = (NpTssGetDataPayload *)req->inBuf0;

		if (st->hdr.firstDataBuf == NULL && data != NULL)
			st->hdr.firstDataBuf = data;

		payload->slotId = slotId;
		st->hdr.remaining = recvSize;
		++st->hdr.callCount;
		st->contentLengthOut = contentLength;

		payload->reqId = reqId;
		payload->selfNpId = req->titleCtx.selfNpId;
		payload->commId = req->titleCtx.commId;
		payload->maxSize = maxSize;
		payload->recvSize = recvSize;
		payload->isSmallStorage = isSmallStorage;

		if (option != NULL) {
			if (option->offset != NULL) {
				payload->hasOffset = 1;
				payload->offset = *option->offset;
			}
			if (option->lastByte != NULL) {
				payload->hasLastByte = 1;
				payload->lastByte = *option->lastByte;
			}
			if (option->ifParam != NULL) {
				payload->hasIfParam = 1;
				sceClibMemcpy_safe(&payload->ifParam, option->ifParam,
						   sizeof(SceNpTssIfModifiedSinceParam));
			}
		}

		req->inBuf0 = payload;
		req->inSize0 = sizeof(*payload);
		req->outBuf0 = dataStatus;
		req->outSize0 = (dataStatus != NULL) ? sizeof(SceNpTssDataStatus) : 0;
		req->outBuf1 = data;
		req->outSize1 = maxSize;
		req->completed = 0;

		ret = tusEnqueueWork(NP_TUS_WORK_TSS_GET_DATA, req);
		if (ret < 0)
			goto done;
	}

	ret = tusFinishDispatch(req, isAsync);

done:
	if (req != NULL)
		tusReleaseRequest(req);
	return ret;
}

SceInt32 sceNpTssGetSmallStorage(SceInt32 reqId, void *data, SceSize maxSize,
				 SceSize *contentLength, void *option)
{
	return tusTssGetDataCommon(reqId, 0, data, maxSize, maxSize, contentLength, 0, 1, NULL, 0,
				   (SceNpTssGetDataOptParam *)option);
}

SceInt32 sceNpTssGetSmallStorageAsync(SceInt32 reqId, void *data, SceSize maxSize,
				      SceSize *contentLength, void *option)
{
	return tusTssGetDataCommon(reqId, 0, data, maxSize, maxSize, contentLength, 1, 1, NULL, 0,
				   (SceNpTssGetDataOptParam *)option);
}

SceInt32 sceNpTssGetStorage(SceInt32 reqId, SceNpTssSlotId slotId, void *data, SceSize maxSize,
			    SceSize *contentLength, void *option)
{
	return tusTssGetDataCommon(reqId, slotId, data, maxSize, maxSize, contentLength, 0, 0,
				   NULL, 0, (SceNpTssGetDataOptParam *)option);
}

SceInt32 sceNpTssGetStorageAsync(SceInt32 reqId, SceNpTssSlotId slotId, void *data, SceSize maxSize,
				 SceSize *contentLength, void *option)
{
	return tusTssGetDataCommon(reqId, slotId, data, maxSize, maxSize, contentLength, 1, 0,
				   NULL, 0, (SceNpTssGetDataOptParam *)option);
}

SceInt32 sceNpTssGetData(SceInt32 reqId, SceNpTssSlotId slotId, SceNpTssDataStatus *dataStatus,
			 SceSize dataStatusSize, void *data, SceSize recvSize,
			 SceNpTssGetDataOptParam *option)
{
	SceSize maxSize = (slotId == 0) ? SCE_NP_TSS_MAX_SIZE : SCE_NP_TSS_EXTRA_SLOT_MAX_SIZE;
	return tusTssGetDataCommon(reqId, slotId, data, recvSize, maxSize, NULL, 0, 1, dataStatus,
				   dataStatusSize, option);
}

SceInt32 sceNpTssGetDataAsync(SceInt32 reqId, SceNpTssSlotId slotId, SceNpTssDataStatus *dataStatus,
			      SceSize dataStatusSize, void *data, SceSize recvSize,
			      SceNpTssGetDataOptParam *option)
{
	SceSize maxSize = (slotId == 0) ? SCE_NP_TSS_MAX_SIZE : SCE_NP_TSS_EXTRA_SLOT_MAX_SIZE;
	return tusTssGetDataCommon(reqId, slotId, data, recvSize, maxSize, NULL, 1, 1, dataStatus,
				   dataStatusSize, option);
}

SceInt32 sceNpTssGetDataNoLimit(SceInt32 reqId, SceNpTssSlotId slotId,
				SceNpTssDataStatus *dataStatus, SceSize dataStatusSize, void *data,
				SceSize recvSize, SceNpTssGetDataOptParam *option)
{
	return tusTssGetDataCommon(reqId, slotId, data, recvSize, 0x7FFFFFFFu, NULL, 0, 0,
				   dataStatus, dataStatusSize, option);
}

SceInt32 sceNpTssGetDataNoLimitAsync(SceInt32 reqId, SceNpTssSlotId slotId,
				     SceNpTssDataStatus *dataStatus, SceSize dataStatusSize,
				     void *data, SceSize recvSize, SceNpTssGetDataOptParam *option)
{
	return tusTssGetDataCommon(reqId, slotId, data, recvSize, 0x7FFFFFFFu, NULL, 1, 0,
				   dataStatus, dataStatusSize, option);
}

static int tusWorkerThread(SceSize argSize, void *argBlock)
{
	(void)argSize;
	(void)argBlock;
	NpTusRequestCtx *req = NULL;
	int ret;

	for (;;) {
		ret = sceKernelWaitSema(s_tusWorkSemaId, 1, NULL);
		if (ret < 0)
			break;
		ret = sceKernelLockLwMutex(&s_tusWorkMutex, 1, NULL);
		if (ret < 0)
			break;

		SceInt32 opCode = s_tusWorkQueue[s_tusQueueTail].opCode;
		SceInt32 reqId = s_tusWorkQueue[s_tusQueueTail].reqId;
		++s_tusQueueTail;
		if (s_tusQueueTail == NP_TUS_WORK_QUEUE_DEPTH)
			s_tusQueueTail = 0;
		sceKernelUnlockLwMutex(&s_tusWorkMutex, 1);

		if (opCode != NP_TUS_WORK_QUIT) {
			ret = tusLookupRequest(&req, reqId);
			if (ret < 0)
				continue;
		}

		for (;;) {
			switch (opCode) {
			case NP_TUS_WORK_QUIT:
				return ret;

			case NP_TUS_WORK_GET_MULTI_USER_VAR:
			case NP_TUS_WORK_GET_MULTI_SLOT_VAR:
			case NP_TUS_WORK_GET_MULTI_USER_STATUS:
			case NP_TUS_WORK_GET_MULTI_SLOT_STATUS:
			case NP_TUS_WORK_DELETE_MULTI_SLOT_VAR:
			case NP_TUS_WORK_DELETE_MULTI_SLOT_DATA:
			case NP_TUS_WORK_SET_MULTI_SLOT_VAR:
			case NP_TUS_WORK_ADD_AND_GET_VAR:
			case NP_TUS_WORK_TRY_AND_SET_VAR:
				if (sceKernelLockLwMutex(&req->deleteMutex, 1, NULL) < 0)
					goto finish_req;
				if (req->aborted != 1)
					req->inProgress = 1;
				sceKernelUnlockLwMutex(&req->deleteMutex, 1);
				if (req->aborted == 1) {
					req->asyncResult = SCE_NP_COMMUNITY_ERROR_ABORTED;
					goto finish_req;
				}
				ret = tusIpcDispatchWork(opCode, req->id,
							 req->inBuf0, req->inSize0,
							 req->inBuf1, req->inSize1,
							 req->inBuf2, req->inSize2);
				req->asyncResult = ret;
				if (ret < 0)
					goto finish_req;
				break;

			case NP_TUS_WORK_SET_DATA: {
				NpTusStreamHeader *hdr = (NpTusStreamHeader *)req->streamState;
				SceSize chunk = hdr->remaining;
				if (chunk > NP_TUS_DATA_CHUNK_SIZE)
					chunk = NP_TUS_DATA_CHUNK_SIZE;
				((NpTusSetDataPayload *)req->inBuf0)->sendSize = chunk;
				req->inSize1 = chunk;
				if (hdr->transferred != 0)
					req->inBuf1 = (SceUInt8 *)req->inBuf1 +
						      NP_TUS_DATA_CHUNK_SIZE;

				if (sceKernelLockLwMutex(&req->deleteMutex, 1, NULL) < 0)
					goto finish_req;
				if (req->aborted != 1)
					req->inProgress = 1;
				sceKernelUnlockLwMutex(&req->deleteMutex, 1);
				if (req->aborted == 1) {
					req->asyncResult = SCE_NP_COMMUNITY_ERROR_ABORTED;
					goto finish_req;
				}
				ret = tusIpcDispatchWork(opCode, req->id,
							 req->inBuf0, req->inSize0,
							 req->inBuf1, req->inSize1,
							 req->inBuf2, req->inSize2);
				if (ret < 0) {
					req->asyncResult = ret;
					goto finish_req;
				}
				break;
			}

			case NP_TUS_WORK_GET_DATA: {
				NpTusStreamHeader *hdr = (NpTusStreamHeader *)req->streamState;
				SceSize chunk = hdr->remaining;
				if (chunk > NP_TUS_DATA_CHUNK_SIZE)
					chunk = NP_TUS_DATA_CHUNK_SIZE;
				((NpTusGetDataPayload *)req->inBuf0)->recvSize = chunk;
				req->outSize1 = chunk;

				if (sceKernelLockLwMutex(&req->deleteMutex, 1, NULL) < 0)
					goto finish_req;
				if (req->aborted != 1)
					req->inProgress = 1;
				sceKernelUnlockLwMutex(&req->deleteMutex, 1);
				if (req->aborted == 1) {
					req->asyncResult = SCE_NP_COMMUNITY_ERROR_ABORTED;
					goto finish_req;
				}
				ret = tusIpcDispatchWork(opCode, req->id,
							 req->inBuf0, req->inSize0,
							 NULL, 0, NULL, 0);
				if (ret < 0) {
					req->asyncResult = ret;
					goto finish_req;
				}
				break;
			}

			case NP_TUS_WORK_TSS_GET_DATA: {
				NpTusStreamHeader *hdr = (NpTusStreamHeader *)req->streamState;
				SceSize chunk = hdr->remaining;
				if (chunk > NP_TUS_DATA_CHUNK_SIZE)
					chunk = NP_TUS_DATA_CHUNK_SIZE;
				((NpTssGetDataPayload *)req->inBuf0)->recvSize = chunk;
				req->outSize1 = chunk;

				if (sceKernelLockLwMutex(&req->deleteMutex, 1, NULL) < 0)
					goto finish_req;
				if (req->aborted != 1)
					req->inProgress = 1;
				sceKernelUnlockLwMutex(&req->deleteMutex, 1);
				if (req->aborted == 1) {
					req->asyncResult = SCE_NP_COMMUNITY_ERROR_ABORTED;
					goto finish_req;
				}
				ret = tusIpcDispatchWork(opCode, req->id,
							 req->inBuf0, req->inSize0,
							 NULL, 0, NULL, 0);
				if (ret < 0) {
					req->asyncResult = ret;
					goto finish_req;
				}
				break;
			}

			default:
				ret = SCE_NP_COMMUNITY_ERROR_INVALID_ID;
				break;
			}

			if (opCode == NP_TUS_WORK_GET_DATA || opCode == NP_TUS_WORK_SET_DATA ||
			    opCode == NP_TUS_WORK_TSS_GET_DATA) {
				SceInt32 chunkRes = req->asyncResult;
				NpTusStreamHeader *hdr = (NpTusStreamHeader *)req->streamState;
				if (chunkRes > 0) {
					hdr->transferred += (SceSize)chunkRes;
					hdr->remaining -= (SceSize)chunkRes;
					if (hdr->remaining == 0 ||
					    (SceSize)chunkRes != NP_TUS_DATA_CHUNK_SIZE) {
						req->asyncResult =
							(opCode == NP_TUS_WORK_GET_DATA)
								? (SceInt32)hdr->transferred
								: 0;
						hdr->transferred = 0;
						goto finish_req;
					}
					continue;
				}
				if (chunkRes == 0) {
					req->asyncResult = (SceInt32)hdr->transferred;
					hdr->transferred = 0;
				}
			}

finish_req:
			if (req != NULL) {
				req->completed = 1;
				sceKernelSignalSema(req->workSemaId, 1);
				tusReleaseRequest(req);
				req = NULL;
			}
			break;
		}
	}

	return ret;
}
