/*
 * np_tus_list.cpp: linked-list management for TUS title and request contexts.
 */
#include "np_tus_internal.h"

struct NpTusCtxNode {
	SceInt32 id;
	SceInt32 refCount;
	SceInt32 removed;
	NpTusCtxNode *next;
	NpTusCtxNode *prev;
};

struct NpTusListCounter {
	SceInt32 nextId;
	SceInt32 count;
};

static NpTusCtxNode *s_tusTitleCtxHead = NULL;
static NpTusCtxNode *s_tusRequestHead = NULL;
static NpTusListCounter s_tusTitleCounter;
static NpTusListCounter s_tusRequestCounter;
SceKernelLwMutexWork g_tusListMutex;

int tusListInit(void)
{
	int ret = sceKernelCreateLwMutex(&g_tusListMutex, "SceNpTusList", 2u, 0, NULL);
	if (ret >= 0) {
		s_tusTitleCtxHead = NULL;
		s_tusTitleCounter.count = 0;
		s_tusTitleCounter.nextId = NP_TUS_TITLE_CTX_ID_BASE;
		s_tusRequestHead = NULL;
		s_tusRequestCounter.nextId = 0;
		s_tusRequestCounter.count = 0;
		return 0;
	}
	return ret;
}

int tusReleaseTitleCtx(NpTusTitleCtx *ctx)
{
	int ret = sceKernelLockLwMutex(&g_tusListMutex, 1, NULL);
	if (ret >= 0) {
		SceInt32 refs = ctx->refCount - 1;
		SceInt32 removed = ctx->removed;
		ctx->refCount = refs;
		if (removed == 1 && refs == 0) {
			sceClibMspaceFree(g_tusMspace, ctx);
			--s_tusTitleCounter.count;
		}
		sceKernelUnlockLwMutex(&g_tusListMutex, 1);
	}
	return ret;
}

int tusFindCtx(void **ctxOut, SceInt32 id, SceUInt32 listKind, int removeFlag)
{
	NpTusCtxNode *node = NULL;
	int ret = sceKernelLockLwMutex(&g_tusListMutex, 1, NULL);
	if (ret < 0)
		return ret;

	switch (listKind) {
	case NP_TUS_LIST_TITLE_CTX:
		node = s_tusTitleCtxHead;
		break;
	case NP_TUS_LIST_REQUEST:
		node = s_tusRequestHead;
		break;
	default:
		goto unlock;
	}

	while (node != NULL) {
		if (node->id == id) {
			if (removeFlag == 1) {
				node->removed = 1;
				if (listKind == NP_TUS_LIST_REQUEST &&
				    (SceUInt32)node->refCount > 1u)
					tusIpcAbortRequest(id);

				if (node->prev != NULL) {
					node->prev->next = node->next;
				} else {
					switch (listKind) {
					case NP_TUS_LIST_TITLE_CTX:
						s_tusTitleCtxHead = node->next;
						break;
					case NP_TUS_LIST_REQUEST:
						s_tusRequestHead = node->next;
						break;
					default:
						break;
					}
				}
				if (node->next != NULL)
					node->next->prev = node->prev;
			}
			ret = 0;
			++node->refCount;
			*ctxOut = node;
			break;
		}
		node = node->next;
	}

unlock:
	sceKernelUnlockLwMutex(&g_tusListMutex, 1);
	if (node == NULL)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ID;
	return ret;
}

int tusRemoveCtx(void **ctxOut, SceInt32 id, SceUInt32 listKind)
{
	return tusFindCtx(ctxOut, id, listKind, 1);
}

__attribute__((noinline)) int tusReleaseRequest(NpTusRequestCtx *req)
{
	int ret = sceKernelLockLwMutex(&g_tusListMutex, 1, NULL);
	if (ret < 0)
		return ret;

	SceInt32 refs = req->refCount - 1;
	SceInt32 removed = req->removed;
	req->refCount = refs;
	if (removed == 1 && refs == 0) {
		ret = tusIpcDestroyRequest(req->id);
		if (ret < 0)
			return ret;

		NpTusAllocNode *node = req->allocList;
		req->allocList = NULL;
		while (node != NULL) {
			NpTusAllocNode *next = node->next;
			sceClibMspaceFree(g_tusMspace, node->ptr);
			sceClibMspaceFree(g_tusMspace, node);
			node = next;
		}
		sceKernelDeleteSema(req->workSemaId);
		sceKernelDeleteLwMutex(&req->deleteMutex);
		sceClibMspaceFree(g_tusMspace, req);
		--s_tusRequestCounter.count;
	}
	sceKernelUnlockLwMutex(&g_tusListMutex, 1);
	return ret;
}

int tusListTerm(void)
{
	SceInt32 id = 0;
	int ret;

	for (;;) {
		ret = sceKernelLockLwMutex(&g_tusListMutex, 1, NULL);
		if (ret < 0)
			return ret;
		NpTusCtxNode *head = s_tusRequestHead;
		if (head != NULL)
			id = head->id;
		sceKernelUnlockLwMutex(&g_tusListMutex, 1);
		if (head == NULL)
			break;

		void *req;
		tusFindCtx(&req, id, NP_TUS_LIST_REQUEST, 1);
		tusReleaseRequest((NpTusRequestCtx *)req);
	}

	for (;;) {
		ret = sceKernelLockLwMutex(&g_tusListMutex, 1, NULL);
		if (ret < 0)
			return ret;
		NpTusCtxNode *head = s_tusTitleCtxHead;
		if (head != NULL)
			id = head->id;
		sceKernelUnlockLwMutex(&g_tusListMutex, 1);
		if (head == NULL)
			break;

		void *ctx;
		tusFindCtx(&ctx, id, NP_TUS_LIST_TITLE_CTX, 1);
		tusReleaseTitleCtx((NpTusTitleCtx *)ctx);
	}

	ret = sceKernelDeleteLwMutex(&g_tusListMutex);
	if (ret >= 0)
		ret = 0;
	return ret;
}

__attribute__((noinline)) int tusAddCtx(void *ctx, SceUInt32 listKind)
{
	NpTusCtxNode *node = (NpTusCtxNode *)ctx;
	NpTusListCounter *counter = NULL;
	int ret = sceKernelLockLwMutex(&g_tusListMutex, 1, NULL);
	if (ret < 0)
		return ret;

	switch (listKind) {
	case NP_TUS_LIST_TITLE_CTX:
		node->next = s_tusTitleCtxHead;
		counter = &s_tusTitleCounter;
		if ((SceInt32)SceLibKernel_9F793F84() >= NP_TUS_SDK_VER_330 &&
		    s_tusTitleCounter.count >= SCE_NP_TUS_MAX_CTX_NUM) {
			ret = SCE_NP_COMMUNITY_ERROR_TOO_MANY_OBJECTS;
		} else {
			if (s_tusTitleCtxHead != NULL)
				s_tusTitleCtxHead->prev = node;
			s_tusTitleCtxHead = node;
			if (s_tusTitleCounter.nextId > NP_TUS_TITLE_CTX_ID_LIMIT)
				s_tusTitleCounter.nextId = NP_TUS_TITLE_CTX_ID_BASE + 1;
			node->id = s_tusTitleCounter.nextId + 1;
		}
		break;
	case NP_TUS_LIST_REQUEST:
		counter = &s_tusRequestCounter;
		node->next = s_tusRequestHead;
		if (s_tusRequestHead != NULL)
			s_tusRequestHead->prev = node;
		s_tusRequestHead = node;
		ret = 0;
		break;
	default:
		break;
	}

	if (ret >= 0) {
		++counter->nextId;
		++counter->count;
	}

	sceKernelUnlockLwMutex(&g_tusListMutex, 1);
	return ret;
}

int tusLookupTitleCtx(NpTusTitleCtx **ctxOut, SceInt32 id)
{
	return tusFindCtx((void **)ctxOut, id, NP_TUS_LIST_TITLE_CTX, 0);
}

int tusLookupRequest(NpTusRequestCtx **ctxOut, SceInt32 id)
{
	return tusFindCtx((void **)ctxOut, id, NP_TUS_LIST_REQUEST, 0);
}

int tusCreateRequestInternal(SceInt32 titleCtxId)
{
	int semaCreated = 0;
	int mutexCreated = 0;
	void *titleRaw = NULL;
	NpTusRequestCtx *req = NULL;
	int reqId;
	NpTusCreateRequestParam param;
	int ret;

	ret = tusFindCtx(&titleRaw, titleCtxId, NP_TUS_LIST_TITLE_CTX, 0);
	if (ret >= 0) {
		NpTusTitleCtx *title = (NpTusTitleCtx *)titleRaw;
		req = (NpTusRequestCtx *)sceClibMspaceMalloc(g_tusMspace, sizeof(NpTusRequestCtx));
		if (req != NULL) {
			sceClibMemset(req, 0, sizeof(NpTusRequestCtx));
			sceClibMemcpy_safe(&req->titleCtx, title, sizeof(NpTusTitleCtx));
			SceUID sema = sceKernelCreateSema("SceNpTusAsyncWork", 0, 0, 1, NULL);
			ret = sema;
			if (sema >= 0) {
				req->workSemaId = sema;
				semaCreated = 1;
				ret = sceKernelCreateLwMutex(&req->deleteMutex,
							     "SceNpTusDeleteLock", 2u, 0, NULL);
				if (ret >= 0) {
					mutexCreated = 1;
					sceClibMemcpy_safe(&param.commId, &title->commId,
							   sizeof(param.commId));
					sceClibMemcpy_safe(&param.passphrase, &title->passphrase,
							   sizeof(param.passphrase));
					sceClibMemcpy_safe(&param.selfNpId, &title->selfNpId,
							   sizeof(param.selfNpId));
					sceClibMemcpy_safe(&param.timeout, &title->timeout,
							   sizeof(param.timeout));
					param.bindMode = title->bindMode;

					tusReleaseTitleCtx(title);
					titleRaw = NULL;

					param.processId = sceKernelGetProcessId();
					ret = tusIpcCreateRequest(&reqId, &param);
					if (ret >= 0) {
						req->id = reqId;
						ret = tusAddCtx(req, NP_TUS_LIST_REQUEST);
						if (ret >= 0)
							return reqId;
					}
				}
			}
		} else {
			ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		}
	}

	if (titleRaw != NULL)
		tusReleaseTitleCtx((NpTusTitleCtx *)titleRaw);
	if (req != NULL) {
		if (semaCreated == 1)
			sceKernelDeleteSema(req->workSemaId);
		if (mutexCreated == 1)
			sceKernelDeleteLwMutex(&req->deleteMutex);
		sceClibMspaceFree(g_tusMspace, req);
	}
	return ret;
}
