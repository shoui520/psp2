/*
 * np_ranking_list.cpp: refcounted title-context and request-context lists for SceNpScore.
 */
#include "np_ranking_internal.h"

struct NpScoreCtxNode {
	SceInt32 id;
	SceInt32 refCount;
	SceInt32 removed;
	NpScoreCtxNode *next;
	NpScoreCtxNode *prev;
};

struct NpScoreListCounter {
	SceInt32 nextId;
	SceInt32 count;
};

static NpScoreCtxNode *s_scoreTitleListHead = NULL;
static NpScoreCtxNode *s_scoreReqListHead = NULL;
static NpScoreListCounter s_scoreTitleCounter;
static NpScoreListCounter s_scoreReqCounter;
static SceKernelLwMutexWork s_scoreListMutex;

int scoreListInit(void)
{
	int ret = sceKernelCreateLwMutex(&s_scoreListMutex, "SceNpScoreList", 2u, 0, NULL);
	if (ret < 0)
		return ret;

	s_scoreTitleListHead = NULL;
	s_scoreTitleCounter.count = 0;
	s_scoreTitleCounter.nextId = NP_SCORE_TITLE_CTX_ID_BASE;
	s_scoreReqListHead = NULL;
	s_scoreReqCounter.nextId = 0;
	s_scoreReqCounter.count = 0;
	return 0;
}

int scoreReleaseTitleCtx(NpScoreTitleCtx *ctx)
{
	int ret = sceKernelLockLwMutex(&s_scoreListMutex, 1, NULL);
	if (ret >= 0) {
		SceInt32 refs = ctx->refCount - 1;
		SceInt32 removed = ctx->removed;
		ctx->refCount = refs;
		if (removed == 1 && refs == 0) {
			sceClibMspaceFree(g_scoreMspace, ctx);
			s_scoreTitleCounter.count--;
		}
		sceKernelUnlockLwMutex(&s_scoreListMutex, 1);
	}
	return ret;
}

int scoreFindCtx(void **ctxOut, SceInt32 id, SceUInt32 listKind, int removeFlag)
{
	NpScoreCtxNode *node = NULL;
	int ret = sceKernelLockLwMutex(&s_scoreListMutex, 1, NULL);
	if (ret < 0)
		return ret;

	if (listKind == NP_SCORE_LIST_TITLE_CTX)
		node = s_scoreTitleListHead;
	else if (listKind == NP_SCORE_LIST_REQUEST)
		node = s_scoreReqListHead;

	while (node != NULL && node->id != id)
		node = node->next;

	if (node != NULL) {
		if (removeFlag == 1) {
			node->removed = 1;
			if (listKind == NP_SCORE_LIST_REQUEST && (SceUInt32)node->refCount > 1u)
				scoreIpcAbortRequest(id);

			NpScoreCtxNode *prev = node->prev;
			NpScoreCtxNode *next = node->next;
			if (prev != NULL) {
				prev->next = next;
			} else if (listKind != NP_SCORE_LIST_TITLE_CTX) {
				s_scoreReqListHead = next;
			} else {
				s_scoreTitleListHead = next;
			}
			if (next != NULL)
				next->prev = prev;
		}
		ret = 0;
		node->refCount++;
		*ctxOut = node;
	}

	sceKernelUnlockLwMutex(&s_scoreListMutex, 1);
	if (node == NULL)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ID;
	return ret;
}

int scoreRemoveCtx(void **ctxOut, SceInt32 id, SceUInt32 listKind)
{
	return scoreFindCtx(ctxOut, id, listKind, 1);
}

__attribute__((noinline)) int scoreReleaseRequest(NpScoreRequestCtx *ctx)
{
	int ret = sceKernelLockLwMutex(&s_scoreListMutex, 1, NULL);
	if (ret < 0)
		return ret;

	SceInt32 refs = ctx->refCount - 1;
	SceInt32 removed = ctx->removed;
	ctx->refCount = refs;
	if (removed == 1 && refs == 0) {
		ret = scoreIpcDestroyRequest(ctx->id);
		if (ret < 0)
			return ret;

		NpScoreAllocNode *allocNode = ctx->allocList;
		ctx->allocList = NULL;
		while (allocNode != NULL) {
			NpScoreAllocNode *nextAlloc = allocNode->next;
			sceClibMspaceFree(g_scoreMspace, allocNode->ptr);
			sceClibMspaceFree(g_scoreMspace, allocNode);
			allocNode = nextAlloc;
		}
		sceKernelDeleteSema(ctx->workSemaId);
		sceKernelDeleteLwMutex(&ctx->deleteMutex);
		sceClibMspaceFree(g_scoreMspace, ctx);
		s_scoreReqCounter.count--;
	}

	sceKernelUnlockLwMutex(&s_scoreListMutex, 1);
	return ret;
}

int scoreListTerm(void)
{
	SceInt32 targetId = 0;

	for (;;) {
		int ret = sceKernelLockLwMutex(&s_scoreListMutex, 1, NULL);
		if (ret < 0)
			return ret;

		NpScoreCtxNode *head = s_scoreReqListHead;
		if (head != NULL)
			targetId = head->id;
		sceKernelUnlockLwMutex(&s_scoreListMutex, 1);

		if (head == NULL)
			break;

		void *req = NULL;
		scoreFindCtx(&req, targetId, NP_SCORE_LIST_REQUEST, 1);
		scoreReleaseRequest((NpScoreRequestCtx *)req);
	}

	for (;;) {
		int ret = sceKernelLockLwMutex(&s_scoreListMutex, 1, NULL);
		if (ret < 0)
			return ret;

		NpScoreCtxNode *head = s_scoreTitleListHead;
		if (head != NULL)
			targetId = head->id;
		sceKernelUnlockLwMutex(&s_scoreListMutex, 1);

		if (head == NULL) {
			ret = sceKernelDeleteLwMutex(&s_scoreListMutex);
			return (ret >= 0) ? 0 : ret;
		}

		void *titleCtx = NULL;
		scoreFindCtx(&titleCtx, targetId, NP_SCORE_LIST_TITLE_CTX, 1);
		scoreReleaseTitleCtx((NpScoreTitleCtx *)titleCtx);
	}
}

int scoreAddCtx(void *ctx, SceUInt32 listKind)
{
	NpScoreCtxNode *node = (NpScoreCtxNode *)ctx;
	NpScoreListCounter *counter = NULL;
	int ret = sceKernelLockLwMutex(&s_scoreListMutex, 1, NULL);
	if (ret < 0)
		return ret;

	if (listKind == NP_SCORE_LIST_TITLE_CTX) {
		counter = &s_scoreTitleCounter;
		if ((SceInt32)SceLibKernel_9F793F84() >= (SceInt32)NP_SCORE_SDK_VER_330 &&
		    s_scoreTitleCounter.count >= SCE_NP_SCORE_MAX_CTX_NUM) {
			ret = SCE_NP_COMMUNITY_ERROR_TOO_MANY_OBJECTS;
		} else {
			NpScoreCtxNode *head = s_scoreTitleListHead;
			node->next = head;
			if (head != NULL)
				head->prev = node;
			s_scoreTitleListHead = node;
			if (s_scoreTitleCounter.nextId > NP_SCORE_TITLE_CTX_ID_LIMIT)
				s_scoreTitleCounter.nextId = NP_SCORE_TITLE_CTX_ID_BASE + 1;
			node->id = s_scoreTitleCounter.nextId + 1;
		}
	} else if (listKind == NP_SCORE_LIST_REQUEST) {
		counter = &s_scoreReqCounter;
		NpScoreCtxNode *head = s_scoreReqListHead;
		node->next = head;
		if (head != NULL)
			head->prev = node;
		s_scoreReqListHead = node;
		ret = 0;
	}

	if (ret >= 0) {
		counter->nextId++;
		counter->count++;
	}

	sceKernelUnlockLwMutex(&s_scoreListMutex, 1);
	return ret;
}

int scoreLookupTitleCtx(NpScoreTitleCtx **ctxOut, SceInt32 id)
{
	return scoreFindCtx((void **)ctxOut, id, NP_SCORE_LIST_TITLE_CTX, 0);
}

int scoreLookupRequest(NpScoreRequestCtx **ctxOut, SceInt32 id)
{
	return scoreFindCtx((void **)ctxOut, id, NP_SCORE_LIST_REQUEST, 0);
}

int scoreCreateRequestInternal(SceInt32 titleCtxId)
{
	int hasSema = 0;
	int hasMutex = 0;
	void *titleVoid = NULL;
	NpScoreRequestCtx *req = NULL;
	NpScoreCreateRequestParam createParam;
	int serverReqId = 0;

	int ret = scoreFindCtx(&titleVoid, titleCtxId, NP_SCORE_LIST_TITLE_CTX, 0);
	if (ret >= 0) {
		NpScoreTitleCtx *titleCtx = (NpScoreTitleCtx *)titleVoid;
		req = (NpScoreRequestCtx *)sceClibMspaceMalloc(g_scoreMspace,
							       sizeof(NpScoreRequestCtx));
		if (req == NULL) {
			ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		} else {
			sceClibMemset(req, 0, sizeof(NpScoreRequestCtx));
			sceClibMemcpy_safe(&req->titleCtx, titleCtx, sizeof(NpScoreTitleCtx));

			SceUID semaId = sceKernelCreateSema("SceNpScoreAsyncWork", 0, 0, 1, NULL);
			ret = semaId;
			if (semaId >= 0) {
				req->workSemaId = semaId;
				hasSema = 1;
				ret = sceKernelCreateLwMutex(&req->deleteMutex,
							     "SceNpScoreDeleteLock", 2u, 0, NULL);
				if (ret >= 0) {
					hasMutex = 1;
					sceClibMemcpy_safe(&createParam.commId, &titleCtx->commId,
							   sizeof(createParam.commId));
					sceClibMemcpy_safe(&createParam.passphrase,
							   &titleCtx->passphrase,
							   sizeof(createParam.passphrase));
					sceClibMemcpy_safe(&createParam.selfNpId,
							   &titleCtx->selfNpId,
							   sizeof(createParam.selfNpId));
					sceClibMemcpy_safe(&createParam.timeout, &titleCtx->timeout,
							   sizeof(createParam.timeout));
					createParam.bindMode = titleCtx->bindMode;

					ret = scoreIpcCreateRequest(&serverReqId, &createParam);
					if (ret >= 0) {
						req->id = serverReqId;
						ret = scoreAddCtx(req, NP_SCORE_LIST_REQUEST);
						if (ret >= 0) {
							scoreReleaseTitleCtx(titleCtx);
							return serverReqId;
						}
					}
				}
			}

			if (hasSema == 1)
				sceKernelDeleteSema(req->workSemaId);
			if (hasMutex == 1)
				sceKernelDeleteLwMutex(&req->deleteMutex);
			sceClibMspaceFree(g_scoreMspace, req);
		}
	}

	if (titleVoid != NULL)
		scoreReleaseTitleCtx((NpScoreTitleCtx *)titleVoid);
	return ret;
}
