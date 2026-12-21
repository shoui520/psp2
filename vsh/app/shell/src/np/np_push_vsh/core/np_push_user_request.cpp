/*
 * np_push_user_request.cpp
 * User request list state management for np_push_vsh.
 */
#include "../np_push_internal.h"

namespace sce {
namespace Np {
namespace Push {

static const char *const kNpPushUserReqFile =
	"W:\\Build\\" NP_PUSH_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_push_vsh\\core\\np_push_user_request.cpp";

struct UserRequestList;

struct UserRequestNode {
	void **vtable;               /* +0x00 */
	int refCount;                /* +0x04 */
	void *mutex;                 /* +0x08 */
	int type;                    /* +0x0C */
	int resultFlags;             /* +0x10 */
	int resultArg;               /* +0x14 */
	int reservedData[4];         /* +0x18..0x27 */
	int reqId;                   /* +0x28 */
	int state;                   /* +0x2C: 0=registered, 1=running, 2=finished */
	int errCode;                 /* +0x30 */
	void (*callback)(int *, int, int, void *); /* +0x34 */
	void *userdata;              /* +0x38 */
	UserRequestNode *listPrev;   /* +0x3C */
	UserRequestNode *listNext;   /* +0x40 */
	UserRequestList *ownerList;  /* +0x44 */
	UserRequestNode *ctxPrev;    /* +0x48 */
	UserRequestNode *ctxNext;    /* +0x4C */
	void *ownerCtx;              /* +0x50 */
};

struct RegListNode {
	RegListNode *prev;
	RegListNode *next;
	UserRequestNode *req;
};

struct UserRequestList {
	void *mutex;                  /* +0x00 */
	RegListNode *regHead;         /* +0x04 */
	SceUInt32 regSize;            /* +0x08 */
	void *allocator;              /* +0x0C */
	UserRequestNode *runHead;     /* +0x10 */
	UserRequestNode *runTail;     /* +0x14 */
	UserRequestNode *finHead;     /* +0x18 */
	UserRequestNode *finTail;     /* +0x1C */
};

extern "C" {
extern void *sub_814511A4_placeholder;
}

static void ListEraseRegNode(void *outIter, void *listPtr, RegListNode **nodePtr)
{
	RegListNode *node = *nodePtr;
	RegListNode *prev = node->prev;
	RegListNode *next = node->next;
	prev->next = next;
	next->prev = prev;
	UserRequestList *list = (UserRequestList *)((unsigned char *)listPtr - 4);
	if (list->allocator != NULL)
		SceNpCommonPs4_6B428829(list->allocator, node);
	list->regSize--;
	*(RegListNode **)outIter = next;
}

static void UnlinkFromStateList(UserRequestList *list, UserRequestNode *req)
{
	int st = req->state;
	if (st == 1) {
		if (req->listPrev != NULL)
			req->listPrev->listNext = req->listNext;
		else
			list->runTail = req->listNext;
		if (req->listNext != NULL)
			req->listNext->listPrev = req->listPrev;
		else
			list->runHead = req->listPrev;
		req->listPrev = NULL;
		req->listNext = NULL;
		req->state = 0;
	} else if (st == 2) {
		if (req->listPrev != NULL)
			req->listPrev->listNext = req->listNext;
		else
			list->finTail = req->listNext;
		if (req->listNext != NULL)
			req->listNext->listPrev = req->listPrev;
		else
			list->finHead = req->listPrev;
		req->listPrev = NULL;
		req->listNext = NULL;
		req->state = 0;
	}
}

static __attribute__((noinline)) int SetRunningImpl(UserRequestList *list, UserRequestNode *req)
{
	void *mtx = list->mutex;
	SceNpCommonPs4_A2A8493B(mtx);
	if (req->state != 0) {
		if (req->state != 1 && req->state != 2) {
			SceNpCommonPs4_F50BD96A(sceClibPrintf(
				"Assertion in %s(%s:%d): %s(%s)\n",
				"SetRunning", kNpPushUserReqFile, 330,
				"ASSERT", "req->m_state == UserRequest::STATE_RUNNING || req->m_state == UserRequest::STATE_FINISHED"));
		}
		SceNpCommonPs4_6BA5A164(mtx);
		return 0;
	}
	UnlinkFromStateList(list, req);
	UserRequestNode *tail = list->runTail;
	UserRequestNode *head = list->runHead;
	req->listPrev = NULL;
	req->listNext = tail;
	if (tail != NULL)
		tail->listPrev = req;
	if (head == NULL)
		list->runHead = req;
	list->runTail = req;
	req->state = 1;
	SceNpCommonPs4_6BA5A164(mtx);
	return 1;
}

void UserRequestAttachContext(UserRequestNode *req, unsigned char *ctx, bool *outAttached)
{
	void *mtx = req->mutex;
	SceNpCommonPs4_A2A8493B(mtx);
	if (SetRunningImpl(req->ownerList, req)) {
		UserRequestNode **ctxHead = (UserRequestNode **)(ctx + 0x58);
		UserRequestNode **ctxTail = (UserRequestNode **)(ctx + 0x5C);
		req->ctxPrev = NULL;
		req->ctxNext = *ctxTail;
		if (*ctxTail != NULL)
			(*ctxTail)->ctxPrev = req;
		if (*ctxHead == NULL)
			*ctxHead = req;
		*ctxTail = req;
		req->ownerCtx = ctx;
		*outAttached = true;
	} else {
		*outAttached = false;
	}
	SceNpCommonPs4_6BA5A164(mtx);
}

static int SetFinishedImpl(UserRequestList *list, UserRequestNode *req, int errCode)
{
	unsigned int st = (unsigned int)req->state;
	if (st > 1) {
		if (st != 2) {
			SceNpCommonPs4_F50BD96A(sceClibPrintf(
				"Assertion in %s(%s:%d): %s(%s)\n",
				"SetFinishedImpl", kNpPushUserReqFile, 369,
				"ASSERT", "req->m_state == UserRequest::STATE_FINISHED"));
		}
		return 0;
	}
	UnlinkFromStateList(list, req);
	UserRequestNode *tail = list->finTail;
	UserRequestNode *head = list->finHead;
	req->listPrev = NULL;
	req->listNext = tail;
	if (tail != NULL)
		tail->listPrev = req;
	if (head == NULL)
		list->finHead = req;
	list->finTail = req;
	req->state = 2;
	if (errCode == (int)0x8055A212u)
		errCode = (int)0x8055A223u;
	req->errCode = errCode;

	unsigned char *ctx = (unsigned char *)req->ownerCtx;
	if (ctx != NULL) {
		UserRequestNode **ctxHead = (UserRequestNode **)(ctx + 0x58);
		UserRequestNode **ctxTail = (UserRequestNode **)(ctx + 0x5C);
		if (req->ctxPrev != NULL)
			req->ctxPrev->ctxNext = req->ctxNext;
		else
			*ctxTail = req->ctxNext;
		if (req->ctxNext != NULL)
			req->ctxNext->ctxPrev = req->ctxPrev;
		else
			*ctxHead = req->ctxPrev;
		req->ctxPrev = NULL;
		req->ctxNext = NULL;
		req->ownerCtx = NULL;
	}
	return 1;
}

void UserRequestListSetResult(UserRequestNode *req, int errCode)
{
	void *reqMtx = req->mutex;
	SceNpCommonPs4_A2A8493B(reqMtx);
	UserRequestList *list = req->ownerList;
	void *listMtx = list->mutex;
	SceNpCommonPs4_A2A8493B(listMtx);
	SetFinishedImpl(list, req, errCode);
	SceNpCommonPs4_6BA5A164(listMtx);
	SceNpCommonPs4_6BA5A164(reqMtx);
}

UserRequestList *UserRequestListInit(UserRequestList *list, void *mutex)
{
	list->mutex = mutex;
	list->allocator = GetAllocator();
	list->regHead = NULL;
	list->regSize = 0;
	list->runHead = NULL;
	list->runTail = NULL;
	list->finHead = NULL;
	list->finTail = NULL;
	return list;
}

void UserRequestListTerm(UserRequestList *list)
{
	if (list->regSize != 0) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"~UserRequestList", kNpPushUserReqFile, 186,
			"ASSERT", "m_registered.size() == 0"));
	}
	if (list->runHead != NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"~UserRequestList", kNpPushUserReqFile, 187,
			"ASSERT", "((this)->m_running.head) == 0"));
	}
	if (list->finHead != NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"~UserRequestList", kNpPushUserReqFile, 188,
			"ASSERT", "((this)->m_finished.head) == 0"));
	}
	RegListNode *head = list->regHead;
	if (head != NULL) {
		RegListNode *cur = head->next;
		while (cur != head) {
			RegListNode *next = cur->next;
			if (list->allocator != NULL) {
				if (cur->req != NULL)
					SceNpCommonPs4_93C97239(cur->req);
				SceNpCommonPs4_6B428829(list->allocator, cur);
			}
			cur = next;
		}
		if (list->allocator != NULL) {
			if (cur->req != NULL)
				SceNpCommonPs4_93C97239(cur->req);
			SceNpCommonPs4_6B428829(list->allocator, cur);
		}
	}
}

static __attribute__((noinline)) void UserRequestListUnregister(UserRequestList *list, UserRequestNode **reqRef)
{
	void *mtx = list->mutex;
	SceNpCommonPs4_A2A8493B(mtx);
	RegListNode *head = list->regHead;
	RegListNode *cur = (head != NULL) ? head->next : NULL;
	while (cur != head) {
		if (cur->req == *reqRef) {
			UnlinkFromStateList(list, *reqRef);
			(*reqRef)->ownerList = NULL;
			PushListNode *curNode = reinterpret_cast<PushListNode *>(cur);
			reinterpret_cast<PushRefList *>(&list->regHead)->EraseTyped<7, true>(&curNode);
			break;
		}
		cur = cur->next;
	}
	SceNpCommonPs4_6BA5A164(mtx);
}

void UserRequestListFind(void **outRef, UserRequestList *list, int reqId)
{
	void *mtx = list->mutex;
	SceNpCommonPs4_A2A8493B(mtx);
	RegListNode *head = list->regHead;
	RegListNode *cur = (head != NULL) ? head->next : NULL;
	while (cur != head) {
		UserRequestNode *req = cur->req;
		if (req->reqId == reqId) {
			*outRef = req;
			if (req != NULL)
				SceNpCommonPs4_64BAC888(req);
			SceNpCommonPs4_6BA5A164(mtx);
			return;
		}
		cur = cur->next;
	}
	*outRef = NULL;
	SceNpCommonPs4_6BA5A164(mtx);
}

void UserRequestListCleanup(UserRequestList *list)
{
	UserRequestNode *req = NULL;
	for (;;) {
		void *mtx = list->mutex;
		SceNpCommonPs4_A2A8493B(mtx);
		UserRequestNode *fin = list->finHead;
		if (fin != NULL)
			SceNpCommonPs4_64BAC888(fin);
		SceNpCommonPs4_6BA5A164(mtx);

		if (fin != req) {
			if (req != NULL)
				SceNpCommonPs4_93C97239(req);
			req = fin;
			if (fin != NULL)
				SceNpCommonPs4_64BAC888(fin);
		}
		if (fin != NULL)
			SceNpCommonPs4_93C97239(fin);
		if (req == NULL)
			break;

		UserRequestNode *ref = req;
		SceNpCommonPs4_64BAC888(req);
		UserRequestListUnregister(list, &ref);
		if (ref != NULL)
			SceNpCommonPs4_93C97239(ref);

		req->callback(&req->resultArg, req->reqId, req->errCode, req->userdata);
	}
}

void UserRequestListFailAll(UserRequestList *list, int errCode)
{
	void *mtx = list->mutex;
	SceNpCommonPs4_A2A8493B(mtx);
	RegListNode *head = list->regHead;
	RegListNode *cur = (head != NULL) ? head->next : NULL;
	while (cur != head) {
		SetFinishedImpl(list, cur->req, errCode);
		cur = cur->next;
	}
	SceNpCommonPs4_6BA5A164(mtx);
}

struct UserRequestBase;
void UserRequestListSetResult(UserRequestBase *req, int errCode)
{
	UserRequestListSetResult(reinterpret_cast<UserRequestNode *>(req), errCode);
}

void UserRequestSetError(void *req, int errCode)
{
	UserRequestListSetResult(reinterpret_cast<UserRequestNode *>(req), errCode);
}

int UserRequestEnqueue(void *req, void *ctx, bool *outFirst)
{
	UserRequestAttachContext(
		reinterpret_cast<UserRequestNode *>(req),
		reinterpret_cast<unsigned char *>(ctx),
		outFirst);
	return 0;
}

} /* namespace Push */
} /* namespace Np */
} /* namespace sce */
