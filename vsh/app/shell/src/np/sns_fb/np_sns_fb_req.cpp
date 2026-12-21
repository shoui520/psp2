/*
 * np_sns_fb_req.cpp
 * Request/context pool for SceNpSnsFb HTTP/account operations
 * (3.650.011-CEX: 0x8133B51C..0x8133B969).
 */
#include "np_sns_fb_internal.h"

extern int npSnsFbAbortRequest(int reqId);
extern int npSnsFbAbortSubA(int handle);
extern int npSnsFbAbortSubB(int handle);
extern int npSnsFbAbortSubC(void *handle);
extern int npSnsFbAbortSubD(int handle);

#define NP_SNS_FB_ERROR_TOO_MANY_REQS	(-2141875195)	/* 0x80559405 */
#define NP_SNS_FB_CTX_ID_BASE		0x10000000
#define NP_SNS_FB_CTX_ID_MAX		0x1FFFFFFF

struct SnsFbUtilReq {
	int refCount;			/* +0x00 */
	int destroyed;			/* +0x04 */
	int reqStateA;			/* +0x08 */
	int reqStateB;			/* +0x0C */
	int reqStateC;			/* +0x10 */
	int ctxId;			/* +0x14 */
	int accountReqId;		/* +0x18 */
	int httpReqId;			/* +0x1C */
	int httpConnId;			/* +0x20 */
	int jsonParserHandle;		/* +0x24 */
	int extraState;			/* +0x28 */
	sce::Np::SnsFb::SnsFbMutex *mutex; /* +0x2C */
	SnsFbUtilReq *next;		/* +0x30 */
	SnsFbUtilReq *prev;		/* +0x34 */
};					/* sizeof == 0x38 */

static int s_reqListInit = 0;
static sce::Np::SnsFb::SnsFbMutex *s_reqListMutex = NULL;
static SnsFbUtilReq s_reqListHead;

int npSnsFbSubInitB(void)
{
	if (s_reqListInit != 0) {
		return NP_SNS_FB_ERROR_ALREADY_INITIALIZED;
	}
	sceClibMemset(&s_reqListHead, 0, sizeof(s_reqListHead));
	s_reqListHead.ctxId = NP_SNS_FB_CTX_ID_BASE;
	s_reqListMutex = new sce::Np::SnsFb::SnsFbMutex("SceNpSnsFbUtilReqList");
	if (s_reqListMutex == NULL) {
		return NP_SNS_FB_ERROR_OUT_OF_MEMORY;
	}
	s_reqListInit = 1;
	return 0;
}

void npSnsFbReqRelease(SnsFbUtilReq *req)
{
	if (req == NULL) {
		return;
	}
	sce::Np::SnsFb::SnsFbLockGuard lock(s_reqListMutex);
	if (req->refCount != 0) {
		req->refCount--;
	}
	if (req->destroyed == 1 && req->refCount == 0) {
		if (req->mutex != NULL) {
			{
				sce::Np::SnsFb::SnsFbLockGuard reqLock(req->mutex);
				req->accountReqId = 0;
				req->httpReqId = 0;
				req->httpConnId = 0;
				req->jsonParserHandle = 0;
				req->extraState = 0;
			}
			delete req->mutex;
			req->mutex = NULL;
		}
		{
			sce::Np::SnsFb::SnsFbLockGuard innerLock(s_reqListMutex);
		}
		sce::Np::SnsFb::snsFbFree(req);
	}
}

int npSnsFbReqAcquire(int ctxId, SnsFbUtilReq **outReq)
{
	int ret = 0;
	if (outReq == NULL) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	*outReq = NULL;
	if (ctxId == 0) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	SnsFbUtilReq *cur = s_reqListHead.next;
	{
		sce::Np::SnsFb::SnsFbLockGuard lock(s_reqListMutex);
		while (cur != NULL) {
			if (cur->ctxId == ctxId) {
				cur->refCount++;
				*outReq = cur;
				break;
			}
			if (cur->ctxId > ctxId) {
				ret = NP_SNS_FB_ERROR_INVALID_ARGUMENT;
				*outReq = NULL;
				break;
			}
			cur = cur->next;
		}
	}
	if (cur == NULL) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	return ret;
}

int npSnsFbDestroyContextImpl(int ctxId)
{
	SnsFbUtilReq *found = NULL;
	int ret = 0;
	if (ctxId == 0) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	SnsFbUtilReq *cur = s_reqListHead.next;
	{
		sce::Np::SnsFb::SnsFbLockGuard lock(s_reqListMutex);
		while (cur != NULL) {
			if (cur->ctxId == ctxId) {
				ret = 0;
				cur->refCount++;
				found = cur;
				break;
			}
			if (cur->ctxId > ctxId) {
				ret = NP_SNS_FB_ERROR_INVALID_ARGUMENT;
				break;
			}
			cur = cur->next;
		}
	}
	if (cur == NULL) {
		ret = NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	} else if (ret >= 0) {
		npSnsFbAbortRequest(ctxId);
		{
			sce::Np::SnsFb::SnsFbLockGuard lock(s_reqListMutex);
			if (found->prev != NULL) {
				found->prev->next = found->next;
			}
			if (found->next != NULL) {
				found->next->prev = found->prev;
			}
			found->destroyed = 1;
		}
		{
			sce::Np::SnsFb::SnsFbLockGuard lock(s_reqListMutex);
		}
		if (found != NULL) {
			npSnsFbReqRelease(found);
		}
		return 0;
	}
	if (found != NULL) {
		npSnsFbReqRelease(found);
	}
	return ret;
}

int npSnsFbSubTermB(void)
{
	if (s_reqListInit == 0) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	SnsFbUtilReq *cur = s_reqListHead.next;
	while (cur != NULL) {
		SnsFbUtilReq *next = cur->next;
		npSnsFbDestroyContextImpl(cur->ctxId);
		cur = next;
	}
	if (s_reqListMutex != NULL) {
		delete s_reqListMutex;
		s_reqListMutex = NULL;
	}
	s_reqListInit = 0;
	return 0;
}

int npSnsFbCreateContextImpl(void)
{
	SnsFbUtilReq *req = static_cast<SnsFbUtilReq *>(
		sce::Np::SnsFb::snsFbMalloc(sizeof(SnsFbUtilReq)));
	int ret;
	if (req == NULL) {
		ret = NP_SNS_FB_ERROR_OUT_OF_MEMORY;
	} else {
		sceClibMemset(req, 0, sizeof(SnsFbUtilReq));
		req->destroyed = 0;
		req->reqStateA = 0;
		req->reqStateB = 0;
		req->reqStateC = 0;
		req->accountReqId = 0;
		req->httpReqId = 0;
		req->httpConnId = 0;
		req->jsonParserHandle = 0;
		req->extraState = 0;
		req->refCount = 0;
		req->mutex = new sce::Np::SnsFb::SnsFbMutex("SceNpSnsFbUtilReq");
		if (req->mutex == NULL) {
			ret = NP_SNS_FB_ERROR_OUT_OF_MEMORY;
		} else {
			{
				sce::Np::SnsFb::SnsFbLockGuard lock(s_reqListMutex);
				SnsFbUtilReq *prev = &s_reqListHead;
				SnsFbUtilReq *cur = s_reqListHead.next;
				int lastId = s_reqListHead.ctxId;
				while (cur != NULL) {
					if (cur->ctxId != lastId + 1) {
						break;
					}
					prev = cur;
					cur = cur->next;
					lastId = prev->ctxId;
				}
				if (lastId >= NP_SNS_FB_CTX_ID_MAX) {
					ret = NP_SNS_FB_ERROR_TOO_MANY_REQS;
				} else {
					ret = lastId + 1;
					req->prev = prev;
					req->ctxId = ret;
					req->next = prev->next;
					if (prev->next != NULL) {
						prev->next->prev = req;
					}
					prev->next = req;
				}
			}
			{
				sce::Np::SnsFb::SnsFbLockGuard lock(s_reqListMutex);
			}
			if (ret >= 0) {
				return req->ctxId;
			}
		}
	}
	if (req != NULL) {
		if (req->mutex != NULL) {
			delete req->mutex;
			req->mutex = NULL;
		}
		{
			sce::Np::SnsFb::SnsFbLockGuard lock(s_reqListMutex);
		}
		sce::Np::SnsFb::snsFbFree(req);
	}
	return ret;
}

static __attribute__((always_inline)) int reqSetField(int ctxId, int SnsFbUtilReq::*field, int val)
{
	SnsFbUtilReq *req = NULL;
	int ret = npSnsFbReqAcquire(ctxId, &req);
	if (ret >= 0) {
		sce::Np::SnsFb::SnsFbLockGuard lock(req->mutex);
		if (req->*field != 0) {
			ret = NP_SNS_FB_ERROR_INVALID_ARGUMENT;
		} else {
			req->*field = val;
		}
	}
	if (req != NULL) {
		npSnsFbReqRelease(req);
	}
	return ret;
}

static __attribute__((always_inline)) int reqClearField(int ctxId, int SnsFbUtilReq::*field)
{
	SnsFbUtilReq *req = NULL;
	int ret = npSnsFbReqAcquire(ctxId, &req);
	if (ret >= 0) {
		sce::Np::SnsFb::SnsFbLockGuard lock(req->mutex);
		req->*field = 0;
	}
	if (req != NULL) {
		npSnsFbReqRelease(req);
	}
	return ret;
}

int npSnsFbReqSetAccountReqId(int ctxId, int id)
{
	return reqSetField(ctxId, &SnsFbUtilReq::accountReqId, id);
}

int npSnsFbReqClearAccountReqId(int ctxId)
{
	return reqClearField(ctxId, &SnsFbUtilReq::accountReqId);
}

int npSnsFbReqSetHttpReqId(int ctxId, int id)
{
	return reqSetField(ctxId, &SnsFbUtilReq::httpReqId, id);
}

int npSnsFbReqClearHttpReqId(int ctxId)
{
	return reqClearField(ctxId, &SnsFbUtilReq::httpReqId);
}

int npSnsFbReqSetHttpConnId(int ctxId, int id)
{
	return reqSetField(ctxId, &SnsFbUtilReq::httpConnId, id);
}

int npSnsFbReqClearHttpConnId(int ctxId)
{
	return reqClearField(ctxId, &SnsFbUtilReq::httpConnId);
}

int npSnsFbReqSetHttpConnAndReqId(int ctxId, int connId, int reqId)
{
	SnsFbUtilReq *req = NULL;
	int ret = npSnsFbReqAcquire(ctxId, &req);
	if (ret >= 0) {
		sce::Np::SnsFb::SnsFbLockGuard lock(req->mutex);
		if (req->extraState != 0) {
			ret = NP_SNS_FB_ERROR_INVALID_ARGUMENT;
		} else {
			req->jsonParserHandle = connId;
			req->extraState = reqId;
		}
	}
	if (req != NULL) {
		npSnsFbReqRelease(req);
	}
	return ret;
}

int npSnsFbReqClearHttpConnAndReqId(int ctxId)
{
	SnsFbUtilReq *req = NULL;
	int ret = npSnsFbReqAcquire(ctxId, &req);
	if (ret >= 0) {
		sce::Np::SnsFb::SnsFbLockGuard lock(req->mutex);
		req->jsonParserHandle = 0;
		req->extraState = 0;
	}
	if (req != NULL) {
		npSnsFbReqRelease(req);
	}
	return ret;
}

static __attribute__((noinline)) int abortOrCancelReq(int ctxId, int isCancel)
{
	SnsFbUtilReq *req = NULL;
	int ret = npSnsFbReqAcquire(ctxId, &req);
	if (ret >= 0) {
		sce::Np::SnsFb::SnsFbLockGuard lock(req->mutex);
		req->reqStateA = 1;
		if (isCancel != 0) {
			req->reqStateB = 1;
		}
		if (req->accountReqId != 0) {
			ret = npSnsFbAbortSubA(req->accountReqId);
		}
		if (req->httpReqId != 0) {
			ret = npSnsFbAbortSubB(req->httpReqId);
		}
		if (req->httpConnId != 0) {
			ret = npSnsFbAbortSubC(reinterpret_cast<void *>(req->httpConnId));
		}
		if (req->extraState != 0) {
			ret = npSnsFbAbortSubD(req->extraState);
		}
	}
	if (req != NULL) {
		npSnsFbReqRelease(req);
	}
	return ret;
}

int npSnsFbAbortRequestImpl(int ctxId)
{
	return abortOrCancelReq(ctxId, 0);
}

int npSnsFbCancelContextImpl(int ctxId)
{
	return abortOrCancelReq(ctxId, 1);
}

int npSnsFbReqCheckState(int ctxId)
{
	SnsFbUtilReq *found = NULL;
	int ret = 0;

	if (ctxId == 0) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	SnsFbUtilReq *cur = s_reqListHead.next;
	{
		sce::Np::SnsFb::SnsFbLockGuard lock(s_reqListMutex);
		while (cur != NULL) {
			if (cur->ctxId == ctxId) {
				ret = 0;
				cur->refCount++;
				found = cur;
				break;
			}
			if (cur->ctxId > ctxId) {
				ret = NP_SNS_FB_ERROR_INVALID_ARGUMENT;
				break;
			}
			cur = cur->next;
		}
	}
	if (cur == NULL) {
		ret = NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	if (ret >= 0) {
		sce::Np::SnsFb::SnsFbLockGuard reqLock(found->mutex);
		if (found->reqStateB != 0) {
			ret = -2141875183;	/* 0x80559411 */
		} else if (found->reqStateA != 0) {
			ret = NP_SNS_FB_ERROR_ABORTED;
		}
	}
	if (found != NULL) {
		npSnsFbReqRelease(found);
	}
	return ret;
}

int npSnsFbReqFilterResult(int err, int ctxId)
{
	int state = npSnsFbReqCheckState(ctxId);
	if (state == NP_SNS_FB_ERROR_ABORTED || state == -2141875183) {
		return state;
	}
	return err;
}
