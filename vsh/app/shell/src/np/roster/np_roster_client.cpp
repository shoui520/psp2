/*
 * np_roster_client.cpp
 * SceNpRoster public API, allocator, transaction pool, and HTTP client
 * (3.650.011-CEX: 0x813083AC..0x81309AD5).
 */
#include "np_roster.h"
#include <kernel/threadmgr.h>
#include <libkernel/libkernel.h>
#include <libhttp.h>
#include <np/np_common.h>
#include <rtc.h>

extern "C" {
extern int sceNpCommonBase64Encode(const void *src, char *dst, SceSize srcLen);
}

/* Real internal error codes observed in 3.650.011-CEX binary */
#define NP_ROSTER_ERR_INTERNAL_ARG	(-2141880063)	/* 0x80558101 */
#define NP_ROSTER_ERR_BUFFER_TOO_SMALL	(-2141880060)	/* 0x80558104 */
#define NP_ROSTER_ERR_INTERNAL_FAIL	(-2141880059)	/* 0x80558105 */
#define NP_ROSTER_ERR_HTTP_ABORTED	(-2143088512)	/* 0x80431080 */

#define NP_ROSTER_MAX_REQUESTS		4
#define NP_ROSTER_TICKET_BUF_SIZE	0x600
#define NP_ROSTER_RESP_BUF_SIZE		0x1000
#define NP_ROSTER_SERVER_CACHE_US	0x11E1A300ULL	/* 300 seconds in ticks */

#define NP_ROSTER_HOST_PREFIX		"https://"
#define NP_ROSTER_HOST_VIEW		"friend-list-view."
#define NP_ROSTER_HOST_UPDATE		"friend-list-update.ww."
#define NP_ROSTER_HOST_DOT		"."
#define NP_ROSTER_HOST_SUFFIX		".communication.playstation.net"

struct NpRosterRequest {
	SceUInt8 used;			/* +0x00 */
	int refCount;			/* +0x04 */
	int httpTmplId;			/* +0x08 */
	int httpConnId;			/* +0x0C */
	int httpReqId;			/* +0x10 */
	SceUInt64 contentLength;	/* +0x18 */
	SceUInt32 readBytes;		/* +0x20 */
	SceUInt32 reserved;		/* +0x24 */
	int accountReqId;		/* +0x28 */
	int profileReqId;		/* +0x2C */
	SceUInt8 aborted;		/* +0x30 */
};					/* sizeof == 0x38 */

struct NpRosterServerStatus {
	int updateStatus;		/* +0x00 */
	int viewStatus;			/* +0x04 */
	SceUInt64 tick;			/* +0x08 */
};					/* sizeof == 0x10 */

static SceUInt8 s_initialized = 0;
static SceUInt8 s_accountCached = 0;

static void *(*s_allocFn)(SceSize size) = NULL;
static void (*s_freeFn)(void *ptr) = NULL;

static SceUInt8 s_responseBuf[NP_ROSTER_RESP_BUF_SIZE];
static NpAuthAccountCache s_accountCache;
static NpRosterServerStatus s_serverStatus;
static SceUInt8 s_ticketBuf[NP_ROSTER_TICKET_BUF_SIZE];

static SceKernelLwMutexWork s_ctxMutex;
static SceKernelLwMutexWork s_txMutex;
static NpRosterRequest s_requests[NP_ROSTER_MAX_REQUESTS];

/* ============================================================================
 * Allocator (0x81308B08..0x81308B57)
 * ============================================================================ */

__attribute__((noinline)) int npRosterAllocatorInit(const NpRosterInitParam *param)
{
	if (param == NULL)
		return NP_ROSTER_ERR_INTERNAL_ARG;
	s_allocFn = param->allocFn;
	s_freeFn = param->freeFn;
	return 0;
}

__attribute__((noinline)) void npRosterAllocatorTerm(void)
{
	s_allocFn = NULL;
	s_freeFn = NULL;
}

__attribute__((noinline)) void *npRosterMalloc(SceSize size)
{
	return s_allocFn(size);
}

__attribute__((noinline)) void npRosterFree(void *ptr)
{
	s_freeFn(ptr);
}

/* ============================================================================
 * Context & Transaction Pool (0x81308B58..0x81308F57)
 * ============================================================================ */

static void resetRequestSlot(NpRosterRequest *req)
{
	sceClibMemset(req, 0, sizeof(NpRosterRequest));
	req->httpConnId = 0;
	req->httpReqId = 0;
	req->httpTmplId = 0;
	req->accountReqId = -1;
	req->profileReqId = -1;
}

static __attribute__((noinline)) int initClientContext(void)
{
	for (int i = 0; i < NP_ROSTER_MAX_REQUESTS; i++) {
		resetRequestSlot(&s_requests[i]);
	}
	int ret = sceKernelCreateLwMutex(&s_ctxMutex, "SceNpRosterContext", 2u, 0, NULL);
	if (ret >= 0) {
		ret = sceKernelCreateLwMutex(&s_txMutex, "SceNpRosterTransaction", 2u, 0, NULL);
	}
	if (ret >= 0) {
		sceClibMemset(&s_accountCache, 0, sizeof(s_accountCache));
		s_accountCached = 0;
		sceClibMemset(&s_serverStatus, 0, sizeof(s_serverStatus));
		return 0;
	}
	return ret;
}

static __attribute__((noinline)) int termClientContext(void)
{
	int ret = sceKernelDeleteLwMutex(&s_txMutex);
	if (ret >= 0) {
		ret = sceKernelDeleteLwMutex(&s_ctxMutex);
	}
	return ret;
}

static __attribute__((noinline)) void releaseRequestSlot(NpRosterRequest *req)
{
	if (req == NULL)
		return;
	if (req->httpReqId != 0)
		sceHttpDeleteRequest(req->httpReqId);
	if (req->httpConnId != 0)
		sceHttpDeleteConnection(req->httpConnId);
	if (req->httpTmplId != 0)
		sceHttpDeleteTemplate(req->httpTmplId);
	if (req->accountReqId != -1)
		npAccountDestroyRequest(req->accountReqId);
	if (req->profileReqId != -1)
		npProfileDestroyRequest(req->profileReqId);
	resetRequestSlot(req);
}

static NpRosterRequest *acquireRequest(int reqId)
{
	if (reqId < 0 || reqId >= NP_ROSTER_MAX_REQUESTS)
		return NULL;
	NpRosterRequest *req = &s_requests[reqId];
	if (sceKernelLockLwMutex(&s_ctxMutex, 1, NULL) < 0)
		return NULL;
	if (req->used != 0)
		req->refCount++;
	else
		req = NULL;
	sceKernelUnlockLwMutex(&s_ctxMutex, 1);
	return req;
}

static void unrefRequest(NpRosterRequest *req)
{
	if (sceKernelLockLwMutex(&s_ctxMutex, 1, NULL) >= 0) {
		if (req->used != 0)
			req->refCount--;
		sceKernelUnlockLwMutex(&s_ctxMutex, 1);
	}
}

static __attribute__((noinline)) int createClientRequest(void)
{
	if (sceKernelLockLwMutex(&s_ctxMutex, 1, NULL) < 0)
		return NP_ROSTER_ERR_INTERNAL_FAIL;
	int i;
	for (i = 0; i < NP_ROSTER_MAX_REQUESTS; i++) {
		if (s_requests[i].used == 0)
			break;
	}
	int ret;
	if (i == NP_ROSTER_MAX_REQUESTS) {
		ret = NP_ROSTER_ERROR_TOO_MANY_REQUESTS;
	} else {
		NpRosterRequest *req = &s_requests[i];
		ret = sceHttpCreateTemplate("PSP2", 2, 1);
		if (ret >= 0) {
			req->httpTmplId = ret;
			req->used = 1;
			sceKernelUnlockLwMutex(&s_ctxMutex, 1);
			return i;
		}
		releaseRequestSlot(req);
	}
	sceKernelUnlockLwMutex(&s_ctxMutex, 1);
	return ret;
}

static __attribute__((noinline)) int destroyClientRequest(int reqId)
{
	if (reqId < 0 || reqId >= NP_ROSTER_MAX_REQUESTS)
		return NP_ROSTER_ERROR_INVALID_ID;
	if (sceKernelLockLwMutex(&s_ctxMutex, 1, NULL) < 0)
		return NP_ROSTER_ERR_INTERNAL_FAIL;
	if (s_requests[reqId].used != 0)
		releaseRequestSlot(&s_requests[reqId]);
	sceKernelUnlockLwMutex(&s_ctxMutex, 1);
	return 0;
}

static __attribute__((noinline)) void destroyAllClientRequests(void)
{
	for (int i = 0; i < NP_ROSTER_MAX_REQUESTS; i++) {
		if (s_requests[i].used == 1) {
			if (sceKernelLockLwMutex(&s_ctxMutex, 1, NULL) >= 0) {
				if (s_requests[i].used != 0)
					releaseRequestSlot(&s_requests[i]);
				sceKernelUnlockLwMutex(&s_ctxMutex, 1);
			}
		}
	}
}

static __attribute__((noinline)) int abortClientRequest(int reqId)
{
	NpRosterRequest *req = acquireRequest(reqId);
	if (req == NULL)
		return NP_ROSTER_ERROR_INVALID_ID;
	int ret = sceKernelLockLwMutex(&s_ctxMutex, 1, NULL);
	if (ret >= 0) {
		req->aborted = 1;
		if (req->httpReqId != 0) {
			ret = sceHttpAbortRequest(req->httpReqId);
		} else if (req->accountReqId != -1) {
			ret = npAccountAbortRequest(req->accountReqId);
			req->accountReqId = -1;
		} else if (req->profileReqId != -1) {
			ret = npCommunityAbortTx(req->profileReqId);
			req->profileReqId = -1;
		}
		sceKernelUnlockLwMutex(&s_ctxMutex, 1);
	} else {
		ret = NP_ROSTER_ERR_INTERNAL_FAIL;
	}
	unrefRequest(req);
	return ret;
}

static __attribute__((noinline)) int lockTransaction(NpRosterRequest *req)
{
	if (req == NULL)
		return NP_ROSTER_ERR_INTERNAL_ARG;
	int locked = 0;
	do {
		switch (sceKernelTryLockLwMutex(&s_txMutex, 1)) {
		case 0:
			locked = 1;
			break;
		case (int)0x80010010u: {
			sceKernelLockLwMutex(&s_ctxMutex, 1, NULL);
			SceUInt8 aborted = req->aborted;
			sceKernelUnlockLwMutex(&s_ctxMutex, 1);
			if (aborted != 0)
				return NP_ROSTER_ERROR_ABORTED;
			sceKernelDelayThread(100000);
			break;
		}
		default:
			return NP_ROSTER_ERR_INTERNAL_FAIL;
		}
	} while (!locked);
	return 0;
}

/* ============================================================================
 * Server Status, Account Cache, HTTP Send/Read, Ticket (0x81308F58..0x81309AD5)
 * ============================================================================ */

static int mapServiceStatus(int statusCode)
{
	switch (statusCode) {
	case 1:
		return NP_ROSTER_ERROR_SERVICE_MAINTENANCE;
	case 2:
		return NP_ROSTER_ERROR_SERVICE_ENDED;
	case 3:
		return 0;
	case 4:
		return NP_ROSTER_ERROR_SERVICE_NOT_STARTED;
	default:
		return NP_ROSTER_ERR_INTERNAL_FAIL;
	}
}

static int mapHttpStatus(int statusCode)
{
	switch (statusCode) {
	case 400:
		return NP_ROSTER_ERROR_HTTP_400;
	case 401:
		return NP_ROSTER_ERROR_HTTP_401;
	case 403:
		return NP_ROSTER_ERROR_HTTP_403;
	case 404:
		return NP_ROSTER_ERROR_HTTP_404;
	case 405:
		return NP_ROSTER_ERROR_HTTP_405;
	case 406:
		return NP_ROSTER_ERROR_HTTP_406;
	case 408:
		return NP_ROSTER_ERROR_HTTP_408;
	default:
		return NP_ROSTER_ERROR_HTTP_BASE;
	}
}

static __attribute__((noinline)) int updateServerStatus(const void *accountData, NpRosterRequest *req)
{
	if (accountData == NULL || req == NULL)
		return NP_ROSTER_ERR_INTERNAL_ARG;
	int ret = lockTransaction(req);
	if (ret < 0)
		return ret;

	SceUInt8 needRefresh = 1;
	SceRtcTick now;
	sceRtcGetCurrentTick(&now);
	sceKernelLockLwMutex(&s_ctxMutex, 1, NULL);
	if (s_serverStatus.tick != 0 && (now.tick - s_serverStatus.tick) < NP_ROSTER_SERVER_CACHE_US)
		needRefresh = 0;
	sceKernelUnlockLwMutex(&s_ctxMutex, 1);

	if (needRefresh != 0) {
		int profileReq = npProfileCreateRequest(accountData, 34, NULL);
		ret = profileReq;
		if (profileReq >= 0) {
			if (sceKernelLockLwMutex(&s_ctxMutex, 1, NULL) >= 0) {
				if (req->aborted == 1) {
					ret = NP_ROSTER_ERROR_ABORTED;
				} else {
					ret = 0;
					req->profileReqId = profileReq;
				}
				sceKernelUnlockLwMutex(&s_ctxMutex, 1);
			} else {
				ret = NP_ROSTER_ERR_INTERNAL_FAIL;
			}
			if (ret >= 0) {
				NpCommunityServerNode *node = NULL;
				ret = npTusBackendGetServerList(profileReq, &node);
				if (sceKernelLockLwMutex(&s_ctxMutex, 1, NULL) >= 0) {
					req->profileReqId = -1;
					sceKernelUnlockLwMutex(&s_ctxMutex, 1);
				}
				if (ret >= 0) {
					for (int i = 0; i < 2; i++) {
						if (node == NULL) {
							ret = NP_ROSTER_ERR_INTERNAL_FAIL;
							break;
						}
						const NpServiceStatusNode *st = reinterpret_cast<const NpServiceStatusNode *>(node);
						if (st->serviceIndex == 0) {
							sceKernelLockLwMutex(&s_ctxMutex, 1, NULL);
							s_serverStatus.updateStatus = st->statusCode;
							sceKernelUnlockLwMutex(&s_ctxMutex, 1);
						} else if (st->serviceIndex == 1) {
							sceKernelLockLwMutex(&s_ctxMutex, 1, NULL);
							s_serverStatus.viewStatus = st->statusCode;
							sceKernelUnlockLwMutex(&s_ctxMutex, 1);
						} else {
							ret = NP_ROSTER_ERR_INTERNAL_FAIL;
							break;
						}
						node = reinterpret_cast<NpCommunityServerNode *>(st->next);
					}
					if (ret >= 0) {
						sceKernelLockLwMutex(&s_ctxMutex, 1, NULL);
						sceRtcGetCurrentTick(reinterpret_cast<SceRtcTick *>(&s_serverStatus.tick));
						sceKernelUnlockLwMutex(&s_ctxMutex, 1);
					}
				}
			}
			npProfileDestroyRequest(profileReq);
		}
	}

	sceKernelUnlockLwMutex(&s_txMutex, 1);
	return ret;
}

static __attribute__((noinline)) int sendHttpRequest(int reqId, const char *path,
						     const void *postData, SceSize postSize,
						     int serviceType)
{
	if (postData == NULL || path == NULL)
		return NP_ROSTER_ERR_INTERNAL_ARG;
	NpRosterRequest *req = acquireRequest(reqId);
	if (req == NULL)
		return NP_ROSTER_ERROR_INVALID_ID;

	char *url = NULL;
	int ret = lockTransaction(req);
	if (ret >= 0) {
		int accReq = -1;
		if (s_accountCached != 1) {
			accReq = npAccountCreateRequest();
			ret = accReq;
			if (accReq >= 0) {
				if (sceKernelLockLwMutex(&s_ctxMutex, 1, NULL) >= 0) {
					if (req->aborted == 1)
						ret = NP_ROSTER_ERROR_ABORTED;
					else {
						req->accountReqId = accReq;
						ret = 0;
					}
					sceKernelUnlockLwMutex(&s_ctxMutex, 1);
				} else {
					ret = NP_ROSTER_ERR_INTERNAL_FAIL;
				}
				if (ret >= 0) {
					ret = npAccountGetProfileAndMeta(accReq, &s_accountCache, NULL);
					if (sceKernelLockLwMutex(&s_ctxMutex, 1, NULL) >= 0) {
						req->accountReqId = -1;
						sceKernelUnlockLwMutex(&s_ctxMutex, 1);
					}
					if (ret >= 0)
						s_accountCached = 1;
				}
				npAccountDestroyRequest(accReq);
			}
		}
		sceKernelUnlockLwMutex(&s_txMutex, 1);
	}

	if (ret >= 0)
		ret = updateServerStatus(&s_accountCache, req);

	if (ret >= 0) {
		if (serviceType == 0) {
			sceKernelLockLwMutex(&s_ctxMutex, 1, NULL);
			ret = mapServiceStatus(s_serverStatus.viewStatus);
			sceKernelUnlockLwMutex(&s_ctxMutex, 1);
		} else if (serviceType == 1) {
			sceKernelLockLwMutex(&s_ctxMutex, 1, NULL);
			ret = mapServiceStatus(s_serverStatus.updateStatus);
			sceKernelUnlockLwMutex(&s_ctxMutex, 1);
		} else {
			ret = NP_ROSTER_ERR_INTERNAL_FAIL;
		}
	}

	if (ret >= 0) {
		const char *env = npRosterGetEnvironment();
		SceSize urlLen;
		if (serviceType == 0) {
			urlLen = sceClibStrnlen(NP_ROSTER_HOST_SUFFIX, 0x7FFFFFFFu)
				+ sceClibStrnlen(env, 0x7FFFFFFFu)
				+ sceClibStrnlen(NP_ROSTER_HOST_DOT, 0x7FFFFFFFu)
				+ sceClibStrnlen(s_accountCache.regionCode, 0x7FFFFFFFu)
				+ sceClibStrnlen(NP_ROSTER_HOST_PREFIX, 0x7FFFFFFFu)
				+ sceClibStrnlen(NP_ROSTER_HOST_VIEW, 0x7FFFFFFFu)
				+ 1;
		} else {
			urlLen = sceClibStrnlen(NP_ROSTER_HOST_SUFFIX, 0x7FFFFFFFu)
				+ sceClibStrnlen(env, 0x7FFFFFFFu)
				+ sceClibStrnlen(NP_ROSTER_HOST_PREFIX, 0x7FFFFFFFu)
				+ sceClibStrnlen(NP_ROSTER_HOST_UPDATE, 0x7FFFFFFFu)
				+ 1;
		}
		url = static_cast<char *>(npRosterMalloc(urlLen));
		if (url == NULL) {
			ret = NP_ROSTER_ERROR_OUT_OF_MEMORY;
		} else {
			if (serviceType > 0) {
				sceClibSnprintf(url, urlLen, "%s%s%s%s",
						NP_ROSTER_HOST_PREFIX,
						NP_ROSTER_HOST_UPDATE,
						env,
						NP_ROSTER_HOST_SUFFIX);
			} else {
				sceClibSnprintf(url, urlLen, "%s%s%s.%s%s",
						NP_ROSTER_HOST_PREFIX,
						NP_ROSTER_HOST_VIEW,
						s_accountCache.regionCode,
						env,
						NP_ROSTER_HOST_SUFFIX);
			}
			ret = sceHttpCreateConnectionWithURL(req->httpTmplId, url, 0);
			npRosterFree(url);
			url = NULL;
		}
	}

	if (ret >= 0) {
		req->httpConnId = ret;
		ret = sceHttpCreateRequest(ret, 1, path, static_cast<SceUInt64>(postSize));
	}
	if (ret >= 0) {
		int lockRet = sceKernelLockLwMutex(&s_ctxMutex, 1, NULL);
		if (lockRet >= 0) {
			req->httpReqId = ret;
			ret = (req->aborted == 1) ? NP_ROSTER_ERROR_ABORTED : 0;
			sceKernelUnlockLwMutex(&s_ctxMutex, 1);
		} else {
			ret = NP_ROSTER_ERR_INTERNAL_FAIL;
		}
	}
	if (ret >= 0)
		ret = sceHttpSendRequest(req->httpReqId, postData, postSize);
	int statusCode = 0;
	if (ret >= 0)
		ret = sceHttpGetStatusCode(req->httpReqId, &statusCode);
	if (ret >= 0 && statusCode != 200)
		ret = mapHttpStatus(statusCode);
	if (ret >= 0)
		ret = sceHttpGetResponseContentLength(req->httpReqId, &req->contentLength);

	if (ret >= 0) {
		req->readBytes = 0;
		unrefRequest(req);
		return 0;
	}

	if (req->httpReqId != 0) {
		sceHttpDeleteRequest(req->httpReqId);
		if (sceKernelLockLwMutex(&s_ctxMutex, 1, NULL) >= 0) {
			req->httpReqId = 0;
			sceKernelUnlockLwMutex(&s_ctxMutex, 1);
		}
	}
	if (req->httpConnId != 0) {
		sceHttpDeleteConnection(req->httpConnId);
		req->httpConnId = 0;
	}
	unrefRequest(req);
	if (url != NULL)
		npRosterFree(url);
	return ret;
}

static __attribute__((noinline)) int readHttpData(int reqId, void *buf, SceSize bufSize, SceUInt8 *outEof)
{
	if (buf == NULL || outEof == NULL)
		return NP_ROSTER_ERR_INTERNAL_ARG;
	NpRosterRequest *req = acquireRequest(reqId);
	int ret;
	if (req == NULL) {
		ret = NP_ROSTER_ERROR_INVALID_ID;
	} else {
		ret = sceHttpReadData(req->httpReqId, buf, bufSize);
		if (ret == 0) {
			ret = NP_ROSTER_ERROR_EMPTY_RESPONSE;
		} else if (ret > 0) {
			req->readBytes += static_cast<SceUInt32>(ret);
			if (static_cast<SceUInt64>(req->readBytes) == req->contentLength) {
				*outEof = 1;
			} else {
				*outEof = 0;
				unrefRequest(req);
				return ret;
			}
		}
		if (req->httpReqId != 0) {
			sceHttpDeleteRequest(req->httpReqId);
			if (sceKernelLockLwMutex(&s_ctxMutex, 1, NULL) >= 0) {
				req->httpReqId = 0;
				sceKernelUnlockLwMutex(&s_ctxMutex, 1);
			}
		}
		if (req->httpConnId != 0) {
			sceHttpDeleteConnection(req->httpConnId);
			req->httpConnId = 0;
		}
		unrefRequest(req);
	}
	return ret;
}

static __attribute__((noinline)) int getRawTicket(int reqId, void *buf, SceSize bufSize, SceSize *outSize)
{
	if (buf == NULL || outSize == NULL)
		return NP_ROSTER_ERR_INTERNAL_ARG;
	NpRosterRequest *req = acquireRequest(reqId);
	if (req == NULL)
		return NP_ROSTER_ERROR_INVALID_ID;
	int ret;
	if (bufSize < NP_ROSTER_TICKET_BUF_SIZE) {
		ret = NP_ROSTER_ERR_BUFFER_TOO_SMALL;
	} else {
		SceSize ioSize = bufSize;
		ret = lockTransaction(req);
		if (ret >= 0) {
			int accReq = npAccountCreateRequest();
			ret = accReq;
			if (accReq >= 0) {
				if (sceKernelLockLwMutex(&s_ctxMutex, 1, NULL) >= 0) {
					if (req->aborted == 1)
						ret = NP_ROSTER_ERROR_ABORTED;
					else {
						req->accountReqId = accReq;
						ret = 0;
					}
					sceKernelUnlockLwMutex(&s_ctxMutex, 1);
				} else {
					ret = NP_ROSTER_ERR_INTERNAL_FAIL;
				}
				if (ret >= 0) {
					ret = npAccountGetTicket(accReq, buf, &ioSize);
					if (sceKernelLockLwMutex(&s_ctxMutex, 1, NULL) >= 0) {
						req->accountReqId = -1;
						sceKernelUnlockLwMutex(&s_ctxMutex, 1);
					}
					if (ret >= 0)
						*outSize = ioSize;
				}
				npAccountDestroyRequest(accReq);
			}
			sceKernelUnlockLwMutex(&s_txMutex, 1);
		}
	}
	unrefRequest(req);
	return ret;
}

static __attribute__((noinline)) int getTicketBase64(int reqId, char **outB64)
{
	if (outB64 == NULL)
		return NP_ROSTER_ERR_INTERNAL_ARG;
	SceSize rawLen = 0;
	int ret = getRawTicket(reqId, s_ticketBuf, sizeof(s_ticketBuf), &rawLen);
	if (ret < 0)
		return ret;
	SceSize b64Cap = ((rawLen + 2u) / 3u) * 4u + 1u;
	char *encodedTicket = static_cast<char *>(npRosterMalloc(b64Cap));
	if (encodedTicket == NULL)
		return NP_ROSTER_ERROR_OUT_OF_MEMORY;
	ret = sceNpCommonBase64Encode(s_ticketBuf, encodedTicket, rawLen);
	if (ret < 0) {
		npRosterFree(encodedTicket);
		return ret;
	}
	encodedTicket[ret] = '\0';
	*outB64 = encodedTicket;
	return ret;
}

static __attribute__((noinline)) void freeTicketBase64(char *encodedTicket)
{
	if (encodedTicket != NULL)
		npRosterFree(encodedTicket);
}

static int receiveAndParseResponse(int reqId)
{
	SceUInt8 eof = 0;
	int ret;
	do {
		ret = readHttpData(reqId, s_responseBuf, sizeof(s_responseBuf), &eof);
		if (ret < 0) {
			if (ret == NP_ROSTER_ERR_HTTP_ABORTED)
				ret = NP_ROSTER_ERROR_ABORTED;
			break;
		}
		ret = npRosterXmlParseChunk(s_responseBuf, static_cast<SceSize>(ret), eof);
		if (ret < 0)
			break;
	} while (eof == 0);
	return ret;
}

/* ============================================================================
 * Public SceNpRoster API (0x813083AC..0x81308B07)
 * ============================================================================ */

int npRosterInit(const NpRosterInitParam *param)
{
	if (s_initialized == 1)
		return NP_ROSTER_ERROR_ALREADY_INITIALIZED;
	if (param == NULL)
		return NP_ROSTER_ERROR_INVALID_ARGUMENT;
	int ret = npRosterAllocatorInit(param);
	if (ret >= 0) {
		ret = npRosterXmlInit();
		if (ret >= 0) {
			ret = initClientContext();
			if (ret >= 0) {
				s_initialized = 1;
				return 0;
			}
			npRosterXmlTerm();
		}
		npRosterAllocatorTerm();
	}
	return ret;
}

int npRosterTerm(void)
{
	if (s_initialized == 0)
		return NP_ROSTER_ERROR_NOT_INITIALIZED;
	destroyAllClientRequests();
	termClientContext();
	npRosterXmlTerm();
	npRosterAllocatorTerm();
	s_initialized = 0;
	return 0;
}

int npRosterCreateRequest(void)
{
	if (s_initialized == 0)
		return NP_ROSTER_ERROR_NOT_INITIALIZED;
	return createClientRequest();
}

int npRosterDestroyRequest(int reqId)
{
	if (s_initialized == 0)
		return NP_ROSTER_ERROR_NOT_INITIALIZED;
	return destroyClientRequest(reqId);
}

int npRosterAbortRequest(int reqId)
{
	if (s_initialized == 0)
		return NP_ROSTER_ERROR_NOT_INITIALIZED;
	return abortClientRequest(reqId);
}

int npRosterRequestFriend(int reqId, const SceNpId *npId, const char *comment)
{
	if (s_initialized == 0)
		return NP_ROSTER_ERROR_NOT_INITIALIZED;
	int result = 0;
	char *ticket = NULL;
	char *xml = NULL;
	SceSize xmlLen = 0;

	int ret = getTicketBase64(reqId, &ticket);
	if (ret >= 0) {
		ret = npRosterXmlBuildRequestFriend(npId, comment, ticket, &xml, &xmlLen);
		if (ret >= 0) {
			ret = sendHttpRequest(reqId, "/friend_list_update/sec/request_friend",
					      xml, xmlLen, 1);
			if (ret >= 0) {
				ret = npRosterXmlBeginParseRequestFriend(&result);
				if (ret >= 0) {
					ret = receiveAndParseResponse(reqId);
					if (ret >= 0 && result < 0)
						ret = result;
					npRosterXmlEndParse();
				}
			}
		}
		if (xml != NULL)
			npRosterXmlFreeSerialized(xml);
		if (ticket != NULL)
			freeTicketBase64(ticket);
	}
	return ret;
}

int npRosterAcceptFriend(int reqId, const SceNpId *npId)
{
	if (s_initialized == 0)
		return NP_ROSTER_ERROR_NOT_INITIALIZED;
	int result = 0;
	char *ticket = NULL;
	char *xml = NULL;
	SceSize xmlLen = 0;

	int ret = getTicketBase64(reqId, &ticket);
	if (ret >= 0) {
		ret = npRosterXmlBuildAcceptFriend(npId, ticket, &xml, &xmlLen);
		if (ret >= 0) {
			ret = sendHttpRequest(reqId, "/friend_list_update/sec/accept_friend",
					      xml, xmlLen, 1);
			if (ret >= 0) {
				ret = npRosterXmlBeginParseAcceptFriend(&result);
				if (ret >= 0) {
					ret = receiveAndParseResponse(reqId);
					if (ret >= 0 && result < 0)
						ret = result;
					npRosterXmlEndParse();
				}
			}
		}
		if (xml != NULL)
			npRosterXmlFreeSerialized(xml);
		if (ticket != NULL)
			freeTicketBase64(ticket);
	}
	return ret;
}

int npRosterDeleteFriend(int reqId, const SceNpId *npId)
{
	if (s_initialized == 0)
		return NP_ROSTER_ERROR_NOT_INITIALIZED;
	int result = 0;
	char *ticket = NULL;
	char *xml = NULL;
	SceSize xmlLen = 0;

	int ret = getTicketBase64(reqId, &ticket);
	if (ret >= 0) {
		ret = npRosterXmlBuildDeleteFriend(npId, ticket, &xml, &xmlLen);
		if (ret >= 0) {
			ret = sendHttpRequest(reqId, "/friend_list_update/sec/delete_friend",
					      xml, xmlLen, 1);
			if (ret >= 0) {
				ret = npRosterXmlBeginParseDeleteFriend(&result);
				if (ret >= 0) {
					ret = receiveAndParseResponse(reqId);
					if (ret >= 0 && result < 0)
						ret = result;
					npRosterXmlEndParse();
				}
			}
		}
		if (xml != NULL)
			npRosterXmlFreeSerialized(xml);
		if (ticket != NULL)
			freeTicketBase64(ticket);
	}
	return ret;
}

int npRosterGetBlockList(int reqId, SceUInt32 startIndex, SceNpId *outEntries,
			 SceUInt32 maxCount, SceUInt32 *outTotal)
{
	if (s_initialized == 0)
		return NP_ROSTER_ERROR_NOT_INITIALIZED;
	int result = 0;
	SceUInt32 count = 0;
	char *ticket = NULL;
	char *xml = NULL;
	SceSize xmlLen = 0;

	int ret = getTicketBase64(reqId, &ticket);
	if (ret >= 0) {
		ret = npRosterXmlBuildGetBlockList(startIndex, maxCount, ticket, &xml, &xmlLen);
		if (ret >= 0) {
			ret = sendHttpRequest(reqId, "/friend_list_view/sec/get_block_list",
					      xml, xmlLen, 0);
			if (ret >= 0) {
				ret = npRosterXmlBeginParseGetBlockList(&result, outEntries,
									maxCount, &count, outTotal);
				if (ret >= 0) {
					ret = receiveAndParseResponse(reqId);
					if (ret >= 0) {
						ret = result;
						if (ret >= 0)
							ret = static_cast<int>(count);
					}
					npRosterXmlEndParse();
				}
			}
		}
		if (xml != NULL)
			npRosterXmlFreeSerialized(xml);
		if (ticket != NULL)
			freeTicketBase64(ticket);
	}
	return ret;
}

int npRosterUpdateBlockList(int reqId, const NpRosterBlockListEntry *entries, SceSize count)
{
	if (s_initialized == 0)
		return NP_ROSTER_ERROR_NOT_INITIALIZED;
	int result = 0;
	char *ticket = NULL;
	char *xml = NULL;
	SceSize xmlLen = 0;

	int ret = getTicketBase64(reqId, &ticket);
	if (ret >= 0) {
		ret = npRosterXmlBuildUpdateBlockList(entries, count, ticket, &xml, &xmlLen);
		if (ret >= 0) {
			ret = sendHttpRequest(reqId, "/friend_list_update/sec/update_block_list",
					      xml, xmlLen, 1);
			if (ret >= 0) {
				ret = npRosterXmlBeginParseUpdateBlockList(&result);
				if (ret >= 0) {
					ret = receiveAndParseResponse(reqId);
					if (ret >= 0 && result < 0)
						ret = result;
					npRosterXmlEndParse();
				}
			}
		}
		if (xml != NULL)
			npRosterXmlFreeSerialized(xml);
		if (ticket != NULL)
			freeTicketBase64(ticket);
	}
	return ret;
}

int npRosterGetFriendList(int reqId, int optionFlags, NpRosterFriendEntry *outEntries,
			  SceUInt32 maxCount, SceUInt32 *outTotal)
{
	if (s_initialized == 0)
		return NP_ROSTER_ERROR_NOT_INITIALIZED;
	int result = 0;
	SceUInt32 count = 0;
	char *ticket = NULL;
	char *xml = NULL;
	SceSize xmlLen = 0;

	int ret = getTicketBase64(reqId, &ticket);
	if (ret >= 0) {
		ret = npRosterXmlBuildGetFriendList(maxCount, optionFlags, ticket, &xml, &xmlLen);
		if (ret >= 0) {
			ret = sendHttpRequest(reqId, "/friend_list_view/sec/get_friend_list",
					      xml, xmlLen, 0);
			if (ret >= 0) {
				ret = npRosterXmlBeginParseGetFriendList(&result, outEntries,
									 maxCount, &count, outTotal);
				if (ret >= 0) {
					ret = receiveAndParseResponse(reqId);
					if (ret >= 0) {
						ret = result;
						if (ret >= 0)
							ret = static_cast<int>(count);
					}
					npRosterXmlEndParse();
				}
			}
		}
		if (xml != NULL)
			npRosterXmlFreeSerialized(xml);
		if (ticket != NULL)
			freeTicketBase64(ticket);
	}
	return ret;
}
