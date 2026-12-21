/*
 * np_oauth_req.cpp
 * Request handle allocation, refcounting, and abort helpers for SceNpOAuth
 * (3.650.011-CEX: 0x813A99E8..0x813A9CC3).
 */
#include "np_oauth_internal.h"
#include <libhttp.h>

extern int npOAuthConsoleTokenAbort(int handle);
extern "C" int SceNpManager_29C9B8A5(int handle);

int npOAuthReqCreate(NpOAuthRequest **outReq)
{
	if (outReq == NULL) {
		return NP_OAUTH_ERROR_INVALID_ARGUMENT;
	}
	*outReq = NULL;

	NpOAuthAllocatorVtbl *alloc = npOAuthGetContext()->alloc;
	NpOAuthRequest *req = static_cast<NpOAuthRequest *>(
		alloc->alloc(sizeof(NpOAuthRequest), alloc->userCtx));
	if (req == NULL) {
		return NP_OAUTH_ERROR_OUT_OF_MEMORY;
	}

	sceClibMemset(req, 0, sizeof(NpOAuthRequest));
	req->allocCtx = npOAuthGetContext()->alloc;

	alloc = npOAuthGetContext()->alloc;
	SceKernelLwMutexWork *mutex = static_cast<SceKernelLwMutexWork *>(
		alloc->alloc(sizeof(SceKernelLwMutexWork), alloc->userCtx));
	int ret;
	if (mutex != NULL) {
		ret = sceKernelCreateLwMutex(mutex, "SceNpOAuthVshReqMutex",
					     SCE_KERNEL_LW_MUTEX_ATTR_RECURSIVE, 0, NULL);
		if (ret >= 0) {
			req->mutex = mutex;
			*outReq = req;
			return ret;
		}
	} else {
		ret = NP_OAUTH_ERROR_OUT_OF_MEMORY;
	}

	if (mutex != NULL) {
		alloc = npOAuthGetContext()->alloc;
		alloc->free(mutex, alloc->userCtx);
	}
	alloc = npOAuthGetContext()->alloc;
	alloc->free(req, alloc->userCtx);
	return ret;
}

__attribute__((noinline)) void npOAuthReqRelease(NpOAuthRequest *req)
{
	if (req == NULL) {
		return;
	}

	int shouldDelete = 0;
	SceKernelLwMutexWork *mutex = req->mutex;
	sceKernelLockLwMutex(mutex, 1, NULL);
	SceUInt32 refCount = req->refCount;
	SceUInt32 destroying = req->destroying;
	if (refCount != 0) {
		refCount--;
		req->refCount = refCount;
	}
	if (destroying == 1 && refCount == 0) {
		shouldDelete = 1;
	}
	sceKernelUnlockLwMutex(mutex, 1);

	if (shouldDelete != 0 && req->mutex != NULL) {
		sceKernelDeleteLwMutex(req->mutex);
		NpOAuthAllocatorVtbl *alloc = npOAuthGetContext()->alloc;
		alloc->free(req->mutex, alloc->userCtx);
		alloc = npOAuthGetContext()->alloc;
		alloc->free(req, alloc->userCtx);
	}
}

int npOAuthReqAddRef(NpOAuthRequest *req, NpOAuthRequest **outReq)
{
	if (req == NULL || outReq == NULL) {
		return NP_OAUTH_ERROR_INVALID_STATE;
	}
	*outReq = NULL;
	SceKernelLwMutexWork *mutex = req->mutex;
	sceKernelLockLwMutex(mutex, 1, NULL);
	*outReq = req;
	req->refCount++;
	sceKernelUnlockLwMutex(mutex, 1);
	return 0;
}

__attribute__((noinline)) int npOAuthReqAbort(NpOAuthRequest *req)
{
	if (req == NULL) {
		return NP_OAUTH_ERROR_INVALID_STATE;
	}
	int ret = 0;
	SceKernelLwMutexWork *mutex = req->mutex;
	sceKernelLockLwMutex(mutex, 1, NULL);
	req->refCount++;
	sceKernelUnlockLwMutex(mutex, 1);

	mutex = req->mutex;
	sceKernelLockLwMutex(mutex, 1, NULL);
	if (req->httpReqId != 0) {
		ret = sceHttpAbortRequest(req->httpReqId);
	}
	if (req->ticketHandle != 0) {
		ret = SceNpManager_29C9B8A5(req->ticketHandle);
	}
	if (req->consoleTokenHandle != 0) {
		ret = npOAuthConsoleTokenAbort(req->consoleTokenHandle);
	}
	req->aborted = 1;
	sceKernelUnlockLwMutex(mutex, 1);

	npOAuthReqRelease(req);
	return ret;
}

int npOAuthReqDestroy(NpOAuthRequest *req)
{
	NpOAuthRequest *held = NULL;
	int ret = 0;

	if (req != NULL) {
		SceKernelLwMutexWork *mutex = req->mutex;
		sceKernelLockLwMutex(mutex, 1, NULL);
		req->refCount++;
		held = req;
		sceKernelUnlockLwMutex(mutex, 1);
	} else {
		ret = NP_OAUTH_ERROR_INVALID_STATE;
	}

	if (ret >= 0) {
		npOAuthReqAbort(req);
		SceKernelLwMutexWork *mutex = held->mutex;
		ret = 0;
		sceKernelLockLwMutex(mutex, 1, NULL);
		held->destroying = 1;
		sceKernelUnlockLwMutex(mutex, 1);
	}
	if (held != NULL) {
		npOAuthReqRelease(req);
	}
	return ret;
}

int npOAuthReqIsRunning(const NpOAuthRequest *req)
{
	if (req != NULL && req->running != 0) {
		return 1;
	}
	return 0;
}

void npOAuthReqSetRunning(NpOAuthRequest *req)
{
	if (req != NULL) {
		req->running = 1;
	}
}

int npOAuthReqSetHttpReqId(NpOAuthRequest *req, int httpReqId)
{
	if (req == NULL) {
		return NP_OAUTH_ERROR_INVALID_STATE;
	}
	int ret = 0;
	SceKernelLwMutexWork *mutex = req->mutex;
	sceKernelLockLwMutex(mutex, 1, NULL);
	req->refCount++;
	sceKernelUnlockLwMutex(mutex, 1);

	mutex = req->mutex;
	sceKernelLockLwMutex(mutex, 1, NULL);
	if (req->httpReqId != 0) {
		ret = NP_OAUTH_ERROR_INVALID_STATE;
	} else if (req->aborted != 0) {
		ret = NP_OAUTH_ERROR_ABORTED;
	} else {
		req->httpReqId = httpReqId;
	}
	sceKernelUnlockLwMutex(mutex, 1);

	npOAuthReqRelease(req);
	return ret;
}

int npOAuthReqClearHttpReqId(NpOAuthRequest *req)
{
	if (req == NULL) {
		return NP_OAUTH_ERROR_INVALID_STATE;
	}
	SceKernelLwMutexWork *mutex = req->mutex;
	sceKernelLockLwMutex(mutex, 1, NULL);
	req->refCount++;
	sceKernelUnlockLwMutex(mutex, 1);

	mutex = req->mutex;
	sceKernelLockLwMutex(mutex, 1, NULL);
	req->httpReqId = 0;
	sceKernelUnlockLwMutex(mutex, 1);

	npOAuthReqRelease(req);
	return 0;
}

int npOAuthReqSetTicketHandle(NpOAuthRequest *req, int ticketHandle)
{
	if (req == NULL) {
		return NP_OAUTH_ERROR_INVALID_STATE;
	}
	int ret = 0;
	SceKernelLwMutexWork *mutex = req->mutex;
	sceKernelLockLwMutex(mutex, 1, NULL);
	req->refCount++;
	sceKernelUnlockLwMutex(mutex, 1);

	mutex = req->mutex;
	sceKernelLockLwMutex(mutex, 1, NULL);
	if (req->ticketHandle != 0) {
		ret = NP_OAUTH_ERROR_INVALID_STATE;
	} else if (req->aborted != 0) {
		ret = NP_OAUTH_ERROR_ABORTED;
	} else {
		req->ticketHandle = ticketHandle;
	}
	sceKernelUnlockLwMutex(mutex, 1);

	npOAuthReqRelease(req);
	return ret;
}

int npOAuthReqClearTicketHandle(NpOAuthRequest *req)
{
	if (req == NULL) {
		return NP_OAUTH_ERROR_INVALID_STATE;
	}
	SceKernelLwMutexWork *mutex = req->mutex;
	sceKernelLockLwMutex(mutex, 1, NULL);
	req->refCount++;
	sceKernelUnlockLwMutex(mutex, 1);

	mutex = req->mutex;
	sceKernelLockLwMutex(mutex, 1, NULL);
	req->ticketHandle = 0;
	sceKernelUnlockLwMutex(mutex, 1);

	npOAuthReqRelease(req);
	return 0;
}

int npOAuthReqSetConsoleTokenHandle(NpOAuthRequest *req, int consoleTokenHandle)
{
	if (req == NULL) {
		return NP_OAUTH_ERROR_INVALID_STATE;
	}
	int ret = 0;
	SceKernelLwMutexWork *mutex = req->mutex;
	sceKernelLockLwMutex(mutex, 1, NULL);
	req->refCount++;
	sceKernelUnlockLwMutex(mutex, 1);

	mutex = req->mutex;
	sceKernelLockLwMutex(mutex, 1, NULL);
	if (req->consoleTokenHandle != 0) {
		ret = NP_OAUTH_ERROR_INVALID_STATE;
	} else if (req->aborted != 0) {
		ret = NP_OAUTH_ERROR_ABORTED;
	} else {
		req->consoleTokenHandle = consoleTokenHandle;
	}
	sceKernelUnlockLwMutex(mutex, 1);

	npOAuthReqRelease(req);
	return ret;
}

int npOAuthReqClearConsoleTokenHandle(NpOAuthRequest *req)
{
	if (req == NULL) {
		return NP_OAUTH_ERROR_INVALID_STATE;
	}
	SceKernelLwMutexWork *mutex = req->mutex;
	sceKernelLockLwMutex(mutex, 1, NULL);
	req->refCount++;
	sceKernelUnlockLwMutex(mutex, 1);

	mutex = req->mutex;
	sceKernelLockLwMutex(mutex, 1, NULL);
	req->consoleTokenHandle = 0;
	sceKernelUnlockLwMutex(mutex, 1);

	npOAuthReqRelease(req);
	return 0;
}
