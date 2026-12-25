/*
 * privacy_level.c: SceNpFriendPrivacyLevel privacy-level endpoints
 * (/friend_list_view/sec/get_privacy_level and /friend_list_update/sec/set_privacy_level).
 */
#include "np_friend_privacylevel_internal.h"

typedef struct NpFplPrivacyXmlState {
	NpXmlParser parser;			/* +0x000 (0x248 B) */
	int *resultCodeOut;			/* +0x248 */
	int *levelOut;				/* +0x24C */
	SceUInt32 parsedFlags;			/* +0x250 */
} NpFplPrivacyXmlState;

static int s_fplInitialized = 0;
static SceUInt8 s_fplAccountLoaded = 0;
static SceUInt8 s_fplEnvLoaded = 0;
static NpFplAllocator s_fplAlloc;
static NpFplAccountInfo s_fplAccountInfo;
static NpFplStatusCache s_fplStatusCache;
static SceKernelLwMutexWork s_fplCtxMutex;
static SceKernelLwMutexWork s_fplTransMutex;
static NpFplContext s_fplCtxTable[NP_FPL_MAX_CTX];
static NpFplPrivacyXmlState s_fplXmlState;
static char s_fplNpEnv[17];
static char s_fplSysVer[15];

static const NpXmlElement s_fplLevel0Elems[] = {
	{ "friendlist", 0 },
	{ "", 1 }
};
static const NpXmlElement s_fplLevel1Elems[] = {
	{ "level", 1 },
	{ "", 1 }
};
static const NpXmlElement *const s_fplGetLevels[] = {
	s_fplLevel0Elems,
	s_fplLevel1Elems
};
static const NpXmlElement *const s_fplSetLevels[] = {
	s_fplLevel0Elems
};
static const NpXmlSchema s_fplGetSchema = { s_fplGetLevels, 2 };
static const NpXmlSchema s_fplSetSchema = { s_fplSetLevels, 1 };

static int fplAllocInit(const NpFplAllocator *alloc);
static void fplAllocTerm(void);
static void *fplAlloc(SceSize size);
static void fplFree(void *ptr);
static void fplResetContext(NpFplContext *ctx);
static int fplCreateContext(void);
static int fplAcquireTransLock(NpFplContext *ctx);
static int fplFetchTicketBase64(int ctxId, char **ticketOut);
static int fplCtxInit(void);
static int fplCtxTerm(void);
static int fplRefreshServiceStatus(NpFplAccountInfo *accountInfo, NpFplContext *ctx);
static int fplSendXmlPost(int ctxId, const char *path, void *postData,
			  SceSize postLen, int mode);
static void fplFreeTicket(char *ticket);
static int fplReadResponseChunk(int ctxId, void *buf, SceSize bufSize,
				SceUInt8 *doneOut);
static int fplDeleteContext(int ctxId);
static int fplAbortContext(int ctxId);
static int fplReadAndParseXml(int ctxId, void *buf, SceSize bufSize);
static int fplPrepareXmlParser(int *resultCodeOut, int *levelOut, int mode);
static int fplXmlCallback(NpXmlParser *parser, int event, SceUInt32 depth, SceUInt32 index,
			  const char *name, const char *value, void *arg);
static const char *fplGetNpEnv(void);
static int fplEnvInit(void);
static void fplEnvTerm(void);
static int fplBuildGetXml(const char *ticket, char *dst, size_t *outLen);
static int fplBuildSetXml(const char *ticket, const char *levelStr, char *dst, size_t *outLen);

int SceNpFriendPrivacyLevel_9AB5E611(const NpFplAllocator *alloc)
{
	int ret;

	if (s_fplInitialized != 0)
		return 0;

	ret = fplAllocInit(alloc);
	if (ret < 0)
		return ret;

	ret = fplEnvInit();
	if (ret < 0) {
		fplAllocTerm();
		return ret;
	}

	ret = fplCtxInit();
	if (ret < 0) {
		fplEnvTerm();
		fplAllocTerm();
		return ret;
	}

	ret = statusClientInit(alloc);
	if (ret < 0) {
		fplCtxTerm();
		fplEnvTerm();
		fplAllocTerm();
		return ret;
	}

	s_fplInitialized = 1;
	return 0;
}

int SceNpFriendPrivacyLevel_553802EA(int *ctxIdOut)
{
	*ctxIdOut = fplCreateContext();
	return 0;
}

int SceNpFriendPrivacyLevel_0DBE63D7(int ctxId)
{
	int ret = fplDeleteContext((unsigned int)ctxId);
	if (ret >= 0)
		return 0;
	return ret;
}

int SceNpFriendPrivacyLevel_75AD3F62(int ctxId)
{
	int ret = fplAbortContext((unsigned int)ctxId);
	if (ret >= 0)
		return 0;
	return ret;
}

int SceNpFriendPrivacyLevel_0FCF5624(int ctxId, int *levelOut)
{
	char *ticket = NULL;
	size_t xmlLen = 0;
	int resultCode = 0;
	int level = -1;
	char reqXml[NP_FPL_XML_REQ_BUF_SIZE];
	char respBuf[NP_FPL_XML_RESP_BUF_SIZE];
	int ret;

	ret = fplFetchTicketBase64((unsigned int)ctxId, &ticket);
	if (ret < 0) {
		*levelOut = 100;
		return ret;
	}

	ret = fplBuildGetXml(ticket, reqXml, &xmlLen);
	if (ret >= 0) {
		ret = fplSendXmlPost((unsigned int)ctxId,
				     "/friend_list_view/sec/get_privacy_level",
				     reqXml, xmlLen, 0);
		if (ret >= 0) {
			ret = fplPrepareXmlParser(&resultCode, &level, 0);
			if (ret >= 0)
				ret = fplReadAndParseXml((unsigned int)ctxId, respBuf,
							 sizeof(respBuf));
		}
	}

	if (ticket != NULL)
		fplFreeTicket(ticket);

	if (ret >= 0) {
		if (level == 1 || level == 10 || level == 20 || level == 99 || level == 0) {
			*levelOut = level;
			return 0;
		}
		*levelOut = 100;
		return NP_FPL_ERR_UNKNOWN_LEVEL;
	}

	*levelOut = 100;
	return ret;
}

int SceNpFriendPrivacyLevel_FC331519(int ctxId, int level)
{
	char *ticket = NULL;
	size_t xmlLen = 0;
	int resultCode = 0;
	char levelBuf[8];
	char reqXml[NP_FPL_XML_REQ_BUF_SIZE];
	char respBuf[NP_FPL_XML_RESP_BUF_SIZE];
	int ret;

	if (level != 1 && level != 10 && level != 20 && level != 99)
		return NP_FPL_ERR_INVALID_LEVEL;

	ret = fplFetchTicketBase64((unsigned int)ctxId, &ticket);
	if (ret >= 0) {
		sce_paf_memset(levelBuf, 0, 3);
		sce_paf_snprintf(levelBuf, 3, "%d", level);
		ret = fplBuildSetXml(ticket, levelBuf, reqXml, &xmlLen);
		if (ret >= 0) {
			ret = fplSendXmlPost((unsigned int)ctxId,
					     "/friend_list_update/sec/set_privacy_level",
					     reqXml, xmlLen, 1);
			if (ret >= 0) {
				ret = fplPrepareXmlParser(&resultCode, NULL, 1);
				if (ret >= 0)
					ret = fplReadAndParseXml((unsigned int)ctxId, respBuf,
								 sizeof(respBuf));
			}
		}
		if (ticket != NULL)
			fplFreeTicket(ticket);
	}
	return ret;
}

int SceNpFriendPrivacyLevel_4FCC8C4F(void)
{
	fplEnvTerm();
	fplCtxTerm();
	statusClientTerm();
	fplAllocTerm();
	s_fplInitialized = 0;
	return 0;
}

int SceNpFriendPrivacyLevel_CAE56596(int *isInitOut)
{
	if (isInitOut != NULL)
		*isInitOut = s_fplInitialized;
	return 0;
}

static int fplAllocInit(const NpFplAllocator *alloc)
{
	if (alloc == NULL)
		return NP_FPL_ERR_INVALID_ARGUMENT;
	s_fplAlloc.allocFunc = alloc->allocFunc;
	s_fplAlloc.freeFunc = alloc->freeFunc;
	return 0;
}

static void fplAllocTerm(void)
{
	s_fplAlloc.allocFunc = NULL;
	s_fplAlloc.freeFunc = NULL;
}

static void *fplAlloc(SceSize size)
{
	return s_fplAlloc.allocFunc(size);
}

static void fplFree(void *ptr)
{
	s_fplAlloc.freeFunc(ptr);
}

static void fplResetContext(NpFplContext *ctx)
{
	if (ctx == NULL)
		return;
	if (ctx->httpReqId != 0)
		sceHttpDeleteRequest(ctx->httpReqId);
	if (ctx->httpConnId != 0)
		sceHttpDeleteConnection(ctx->httpConnId);
	if (ctx->httpTemplateId != 0)
		sceHttpDeleteTemplate(ctx->httpTemplateId);
	if (ctx->npTicketReqId != -1)
		SceNpManager_80036A44(ctx->npTicketReqId);
	if (ctx->statusTransId != -1)
		statusClientDestroyTransaction(ctx->statusTransId);
	sceClibMemset(ctx, 0, sizeof(*ctx));
	ctx->httpConnId = 0;
	ctx->httpReqId = 0;
	ctx->httpTemplateId = 0;
	ctx->npTicketReqId = -1;
}

static int fplCreateContext(void)
{
	int i;
	int ret;

	if (sceKernelLockLwMutex(&s_fplCtxMutex, 1, NULL) < 0)
		return NP_FPL_ERR_INTERNAL;

	for (i = 0; i < NP_FPL_MAX_CTX; ++i) {
		if (s_fplCtxTable[i].inUse == 0)
			break;
	}

	if (i == NP_FPL_MAX_CTX) {
		ret = NP_FPL_ERR_CTX_MAX;
	} else {
		NpFplContext *ctx = &s_fplCtxTable[i];
		int tmpl = sceHttpCreateTemplate("PSP2", SCE_HTTP_VERSION_1_1, SCE_TRUE);
		ret = tmpl;
		if (tmpl >= 0) {
			ctx->httpTemplateId = tmpl;
			ctx->inUse = 1;
			sceKernelUnlockLwMutex(&s_fplCtxMutex, 1);
			return i;
		}
		fplResetContext(ctx);
	}

	sceKernelUnlockLwMutex(&s_fplCtxMutex, 1);
	return ret;
}

static int fplAcquireTransLock(NpFplContext *ctx)
{
	int locked = 0;

	if (ctx == NULL)
		return NP_FPL_ERR_INVALID_ARGUMENT;

	do {
		int ret = sceKernelTryLockLwMutex(&s_fplTransMutex, 1);
		switch (ret) {
		case 0:
			locked = 1;
			break;
		case NP_FPL_KERNEL_ERR_LW_MUTEX_BUSY: {
			sceKernelLockLwMutex(&s_fplCtxMutex, 1, NULL);
			SceUInt8 aborted = ctx->aborted;
			sceKernelUnlockLwMutex(&s_fplCtxMutex, 1);
			if (aborted != 0)
				return NP_FPL_ERR_ABORTED;
			sceKernelDelayThread(NP_FPL_LOCK_RETRY_DELAY_USEC);
			break;
		}
		default:
			return NP_FPL_ERR_INTERNAL;
		}
	} while (locked == 0);

	return 0;
}

static int fplFetchTicketBase64(int ctxId, char **ticketOut)
{
	SceSize ticketSize = 0;
	SceUInt8 ticketBuf[NP_FPL_TICKET_BUF_SIZE];
	NpFplContext *ctx = NULL;
	int ret;

	if (ticketOut == NULL)
		return NP_FPL_ERR_INVALID_ARGUMENT;

	sce_paf_memset(ticketBuf, 0, sizeof(ticketBuf));

	if (ctxId >= 0 && ctxId < NP_FPL_MAX_CTX &&
	    sceKernelLockLwMutex(&s_fplCtxMutex, 1, NULL) >= 0) {
		if (s_fplCtxTable[ctxId].inUse != 0) {
			ctx = &s_fplCtxTable[ctxId];
			++ctx->refCount;
		}
		sceKernelUnlockLwMutex(&s_fplCtxMutex, 1);
	}
	if (ctx == NULL)
		return NP_FPL_ERR_INVALID_ID;
	if (ctx->aborted == 1)
		return NP_FPL_ERR_ABORTED;

	ret = fplAcquireTransLock(ctx);
	if (ret >= 0) {
		int reqId = SceNpManager_8D7981D4();
		ret = reqId;
		if (reqId >= 0) {
			if (sceKernelLockLwMutex(&s_fplCtxMutex, 1, NULL) >= 0) {
				if (ctx->aborted == 1) {
					ret = NP_FPL_ERR_ABORTED;
				} else {
					ctx->npTicketReqId = reqId;
					ret = 0;
				}
				sceKernelUnlockLwMutex(&s_fplCtxMutex, 1);
			} else {
				ret = NP_FPL_ERR_INTERNAL;
			}

			if (ret >= 0) {
				ret = SceNpManager_7CE94530(reqId, NULL, &ticketSize);
				if (ret < 0)
					goto release_ctx;
				ret = SceNpManager_7CE94530(reqId, ticketBuf, &ticketSize);
				if (ret < 0)
					goto release_ctx;
				if (sceKernelLockLwMutex(&s_fplCtxMutex, 1, NULL) >= 0) {
					ctx->npTicketReqId = -1;
					sceKernelUnlockLwMutex(&s_fplCtxMutex, 1);
				}
			}
			SceNpManager_80036A44(reqId);
		}
		sceKernelUnlockLwMutex(&s_fplTransMutex, 1);
	}

release_ctx:
	if (sceKernelLockLwMutex(&s_fplCtxMutex, 1, NULL) >= 0) {
		if (ctx->inUse != 0)
			--ctx->refCount;
		sceKernelUnlockLwMutex(&s_fplCtxMutex, 1);
	}
	if (ret < 0)
		return ret;

	SceSize ticketBase64Size = 4 * ((ticketSize + 2) / 3u) + 1;
	char *ticketBase64 = (char *)fplAlloc(ticketBase64Size);
	if (ticketBase64 == NULL)
		return NP_FPL_ERR_OUT_OF_MEMORY;

	int encLen = (int)sceNpCommonBase64Encode(ticketBuf, ticketBase64, ticketSize);
	if (encLen >= 0) {
		if ((int)ticketBase64Size >= encLen) {
			ticketBase64[encLen] = '\0';
			*ticketOut = ticketBase64;
			return encLen;
		}
		ret = NP_FPL_ERR_OUT_OF_MEMORY;
	} else {
		ret = encLen;
	}
	fplFree(ticketBase64);
	return ret;
}

static int fplCtxInit(void)
{
	int ret;

	for (int i = 0; i < NP_FPL_MAX_CTX; ++i) {
		NpFplContext *ctx = &s_fplCtxTable[i];
		sceClibMemset(ctx, 0, sizeof(*ctx));
		ctx->httpConnId = 0;
		ctx->httpReqId = 0;
		ctx->httpTemplateId = 0;
		ctx->npTicketReqId = -1;
	}

	ret = sceKernelCreateLwMutex(&s_fplCtxMutex, "SceNpFriendPrivacyLevelContext", 2u, 0, NULL);
	if (ret >= 0)
		ret = sceKernelCreateLwMutex(&s_fplTransMutex,
					     "SceNpFriendPrivacyLevelTransaction", 2u, 0, NULL);
	if (ret >= 0) {
		sceClibMemset(&s_fplAccountInfo, 0, sizeof(s_fplAccountInfo));
		s_fplAccountLoaded = 0;
		sceClibMemset(&s_fplStatusCache, 0, sizeof(s_fplStatusCache));
		return 0;
	}
	return ret;
}

static int fplCtxTerm(void)
{
	int ret = sceKernelDeleteLwMutex(&s_fplTransMutex);
	if (ret >= 0)
		return sceKernelDeleteLwMutex(&s_fplCtxMutex);
	return ret;
}

static int fplRefreshServiceStatus(NpFplAccountInfo *accountInfo, NpFplContext *ctx)
{
	SceRtcTick now;
	char envBuf[17];
	SceUInt8 needRefresh;
	NpFplStatusNode *statusList;
	int transId = 0;
	int ret;

	if (accountInfo == NULL || ctx == NULL)
		return NP_FPL_ERR_INVALID_ARGUMENT;

	ret = fplAcquireTransLock(ctx);
	if (ret < 0)
		return ret;

	needRefresh = 1;
	sceRtcGetCurrentTick(&now);
	sceKernelLockLwMutex(&s_fplCtxMutex, 1, NULL);
	if (s_fplStatusCache.lastCheckedTick.tick != 0 &&
	    now.tick - s_fplStatusCache.lastCheckedTick.tick < NP_FPL_STATUS_CACHE_USEC)
		needRefresh = 0;
	sceKernelUnlockLwMutex(&s_fplCtxMutex, 1);

	statusList = NULL;
	if (needRefresh == 0)
		goto unlock_trans;

	statusClientCreate(accountInfo);
	sceNpCommonGetNpEnviroment(envBuf);
	ret = statusClientSetEnvAndCountry(accountInfo, envBuf, accountInfo->countryCode);
	if (ret >= 0) {
		transId = statusClientCreateTransaction(accountInfo, 34, NULL);
		ret = transId;
		if (transId < 0)
			goto unlock_trans;

		if (sceKernelLockLwMutex(&s_fplCtxMutex, 1, NULL) >= 0) {
			if (ctx->aborted == 1) {
				ret = NP_FPL_ERR_ABORTED;
			} else {
				ctx->statusTransId = transId;
				ret = 0;
			}
			sceKernelUnlockLwMutex(&s_fplCtxMutex, 1);
		} else {
			ret = NP_FPL_ERR_INTERNAL;
		}

		if (ret >= 0) {
			ret = statusClientFetchFriendListStatus(transId, &statusList);
			if (sceKernelLockLwMutex(&s_fplCtxMutex, 1, NULL) >= 0) {
				ctx->statusTransId = -1;
				sceKernelUnlockLwMutex(&s_fplCtxMutex, 1);
			}
			if (ret >= 0) {
				NpFplStatusNode *node = statusList;
				for (int i = 0; i < 2; ++i) {
					if (node == NULL) {
						ret = NP_FPL_ERR_INTERNAL;
						goto destroy_trans;
					}
					if (node->kind == 0) {
						sceKernelLockLwMutex(&s_fplCtxMutex, 1, NULL);
						s_fplStatusCache.updateStatus = node->status;
						sceKernelUnlockLwMutex(&s_fplCtxMutex, 1);
					} else if (node->kind == 1) {
						sceKernelLockLwMutex(&s_fplCtxMutex, 1, NULL);
						s_fplStatusCache.viewStatus = node->status;
						sceKernelUnlockLwMutex(&s_fplCtxMutex, 1);
					} else {
						ret = NP_FPL_ERR_INTERNAL;
						goto destroy_trans;
					}
					node = node->next;
				}
				sceKernelLockLwMutex(&s_fplCtxMutex, 1, NULL);
				sceRtcGetCurrentTick(&s_fplStatusCache.lastCheckedTick);
				sceKernelUnlockLwMutex(&s_fplCtxMutex, 1);
			}
		}
	}

destroy_trans:
	statusClientDestroyTransaction(transId);
unlock_trans:
	sceKernelUnlockLwMutex(&s_fplTransMutex, 1);
	return ret;
}

static int fplSendXmlPost(int ctxId, const char *path, void *postData,
			  SceSize postLen, int mode)
{
	NpFplContext *ctx = NULL;
	char *url = NULL;
	int statusCode;
	int ret;

	if (postData == NULL || path == NULL)
		return NP_FPL_ERR_INVALID_ARGUMENT;

	if (ctxId >= 0 && ctxId < NP_FPL_MAX_CTX &&
	    sceKernelLockLwMutex(&s_fplCtxMutex, 1, NULL) >= 0) {
		if (s_fplCtxTable[ctxId].inUse != 0) {
			ctx = &s_fplCtxTable[ctxId];
			++ctx->refCount;
		}
		sceKernelUnlockLwMutex(&s_fplCtxMutex, 1);
	}
	if (ctx == NULL)
		return NP_FPL_ERR_INVALID_ID;
	if (ctx->aborted == 1)
		return NP_FPL_ERR_ABORTED;

	ret = fplAcquireTransLock(ctx);
	if (ret >= 0) {
		if (s_fplAccountLoaded != 1) {
			int reqId = SceNpManager_8D7981D4();
			ret = reqId;
			if (reqId >= 0) {
				if (sceKernelLockLwMutex(&s_fplCtxMutex, 1, NULL) >= 0) {
					if (ctx->aborted == 1)
						ret = NP_FPL_ERR_ABORTED;
					else
						ctx->npTicketReqId = reqId;
					sceKernelUnlockLwMutex(&s_fplCtxMutex, 1);
				} else {
					ret = NP_FPL_ERR_INTERNAL;
				}
				if (ret >= 0) {
					ret = SceNpManager_2FE3625C(reqId, &s_fplAccountInfo, NULL);
					if (sceKernelLockLwMutex(&s_fplCtxMutex, 1, NULL) >= 0) {
						ctx->npTicketReqId = -1;
						sceKernelUnlockLwMutex(&s_fplCtxMutex, 1);
					}
					if (ret >= 0)
						s_fplAccountLoaded = 1;
				}
				SceNpManager_80036A44(reqId);
			}
		} else {
			ret = 0;
		}
		sceKernelUnlockLwMutex(&s_fplTransMutex, 1);
	}
	if (ret < 0)
		goto fail;
	if (ctx->aborted == 1) {
		ret = NP_FPL_ERR_ABORTED;
		goto fail;
	}

	ret = fplRefreshServiceStatus(&s_fplAccountInfo, ctx);
	if (ret < 0)
		goto fail;
	if (ctx->aborted == 1) {
		ret = NP_FPL_ERR_ABORTED;
		goto fail;
	}

	SceSize urlSize;
	switch (mode) {
	case 0:
		sceKernelLockLwMutex(&s_fplCtxMutex, 1, NULL);
		switch (s_fplStatusCache.viewStatus) {
		case 1:
			ret = NP_FPL_ERR_BEFORE_SERVICE;
			break;
		case 2:
			ret = NP_FPL_ERR_END_OF_SERVICE;
			break;
		case 3:
			ret = 0;
			break;
		case 4:
			ret = NP_FPL_ERR_MAINTENANCE;
			break;
		default:
			ret = NP_FPL_ERR_INTERNAL;
			break;
		}
		sceKernelUnlockLwMutex(&s_fplCtxMutex, 1);
		if (ret < 0)
			goto fail;
		urlSize = sceClibStrnlen("https://", 0x7FFFFFFFu) +
			  sceClibStrnlen("friend-list-view.", 0x7FFFFFFFu) +
			  sceClibStrnlen(s_fplAccountInfo.serviceDomain, 0x7FFFFFFFu) +
			  sceClibStrnlen(".", 0x7FFFFFFFu) +
			  sceClibStrnlen(fplGetNpEnv(), 0x7FFFFFFFu) +
			  sceClibStrnlen(".communication.playstation.net", 0x7FFFFFFFu) + 1;
		break;
	case 1:
		sceKernelLockLwMutex(&s_fplCtxMutex, 1, NULL);
		switch (s_fplStatusCache.viewStatus) {
		case 1:
			ret = NP_FPL_ERR_BEFORE_SERVICE;
			break;
		case 2:
			ret = NP_FPL_ERR_END_OF_SERVICE;
			break;
		case 3:
			ret = 0;
			break;
		case 4:
			ret = NP_FPL_ERR_MAINTENANCE;
			break;
		default:
			ret = NP_FPL_ERR_INTERNAL;
			break;
		}
		sceKernelUnlockLwMutex(&s_fplCtxMutex, 1);
		if (ret < 0)
			goto fail;
		urlSize = sceClibStrnlen("https://", 0x7FFFFFFFu) +
			  sceClibStrnlen("friend-list-update.ww.", 0x7FFFFFFFu) +
			  sceClibStrnlen(fplGetNpEnv(), 0x7FFFFFFFu) +
			  sceClibStrnlen(".communication.playstation.net", 0x7FFFFFFFu) + 1;
		break;
	default:
		ret = NP_FPL_ERR_INTERNAL;
		goto fail;
	}

	if (ctx->aborted == 1) {
		ret = NP_FPL_ERR_ABORTED;
		goto fail;
	}

	url = (char *)fplAlloc(urlSize);
	if (url == NULL) {
		ret = NP_FPL_ERR_OUT_OF_MEMORY;
		goto fail;
	}

	if (mode > 0) {
		sceClibSnprintf(url, urlSize, "%s%s%s%s", "https://", "friend-list-update.ww.",
				fplGetNpEnv(), ".communication.playstation.net");
	} else {
		sceClibSnprintf(url, urlSize, "%s%s%s.%s%s", "https://", "friend-list-view.",
				s_fplAccountInfo.serviceDomain, fplGetNpEnv(),
				".communication.playstation.net");
	}

	ret = sceHttpCreateConnectionWithURL(ctx->httpTemplateId, url, SCE_FALSE);
	fplFree(url);
	url = NULL;
	if (ret < 0)
		goto fail;

	ctx->httpConnId = ret;
	if (ctx->aborted == 1) {
		ret = NP_FPL_ERR_ABORTED;
		goto fail;
	}

	ret = sceHttpCreateRequest(ctx->httpConnId, SCE_HTTP_METHOD_POST, path,
				   (SceULong64)postLen);
	if (ret < 0)
		goto fail;

	if (sceKernelLockLwMutex(&s_fplCtxMutex, 1, NULL) >= 0) {
		ctx->httpReqId = ret;
		ret = (ctx->aborted == 1) ? NP_FPL_ERR_ABORTED : 0;
		sceKernelUnlockLwMutex(&s_fplCtxMutex, 1);
	} else {
		ret = NP_FPL_ERR_INTERNAL;
	}
	if (ret < 0)
		goto fail;
	if (ctx->aborted == 1) {
		ret = NP_FPL_ERR_ABORTED;
		goto fail;
	}

	ret = sceHttpSendRequest(ctx->httpReqId, postData, postLen);
	if (ret < 0)
		goto fail;
	if (ctx->aborted == 1) {
		ret = NP_FPL_ERR_ABORTED;
		goto fail;
	}

	ret = sceHttpGetStatusCode(ctx->httpReqId, &statusCode);
	if (ret < 0)
		goto fail;
	if (statusCode != 200) {
		switch (statusCode) {
		case 400:
			ret = NP_FPL_ERR_HTTP_400;
			break;
		case 401:
			ret = NP_FPL_ERR_HTTP_401;
			break;
		case 403:
			ret = NP_FPL_ERR_HTTP_403;
			break;
		case 404:
			ret = NP_FPL_ERR_HTTP_404;
			break;
		case 405:
			ret = NP_FPL_ERR_HTTP_405;
			break;
		case 406:
			ret = NP_FPL_ERR_HTTP_406;
			break;
		default:
			ret = NP_FPL_ERR_HTTP_OTHER;
			break;
		}
		goto fail;
	}

	if (ctx->aborted == 1) {
		ret = NP_FPL_ERR_ABORTED;
		goto fail;
	}

	ret = sceHttpGetResponseContentLength(ctx->httpReqId, &ctx->contentLength);
	if (ret < 0)
		goto fail;

	ctx->bytesRead = 0;
	if (sceKernelLockLwMutex(&s_fplCtxMutex, 1, NULL) >= 0) {
		if (ctx->inUse != 0)
			--ctx->refCount;
		sceKernelUnlockLwMutex(&s_fplCtxMutex, 1);
	}
	return 0;

fail:
	if (ctx->httpReqId != 0) {
		sceHttpDeleteRequest(ctx->httpReqId);
		if (sceKernelLockLwMutex(&s_fplCtxMutex, 1, NULL) >= 0) {
			ctx->httpReqId = 0;
			sceKernelUnlockLwMutex(&s_fplCtxMutex, 1);
		}
	}
	if (ctx->httpConnId != 0) {
		sceHttpDeleteConnection(ctx->httpConnId);
		ctx->httpConnId = 0;
	}
	if (sceKernelLockLwMutex(&s_fplCtxMutex, 1, NULL) >= 0) {
		if (ctx->inUse != 0)
			--ctx->refCount;
		sceKernelUnlockLwMutex(&s_fplCtxMutex, 1);
	}
	if (url != NULL)
		fplFree(url);
	return ret;
}

static void fplFreeTicket(char *ticket)
{
	if (ticket != NULL)
		fplFree(ticket);
}

static int fplReadResponseChunk(int ctxId, void *buf, SceSize bufSize,
				SceUInt8 *doneOut)
{
	NpFplContext *ctx = NULL;
	int ret;

	if (buf == NULL || doneOut == NULL)
		return NP_FPL_ERR_INVALID_ARGUMENT;

	if (ctxId >= 0 && ctxId < NP_FPL_MAX_CTX &&
	    sceKernelLockLwMutex(&s_fplCtxMutex, 1, NULL) >= 0) {
		if (s_fplCtxTable[ctxId].inUse != 0) {
			ctx = &s_fplCtxTable[ctxId];
			++ctx->refCount;
		}
		sceKernelUnlockLwMutex(&s_fplCtxMutex, 1);
	}
	if (ctx == NULL)
		return NP_FPL_ERR_INVALID_ID;
	if (ctx->aborted == 1)
		return NP_FPL_ERR_ABORTED;

	ret = sceHttpReadData(ctx->httpReqId, buf, bufSize);
	if (ret < 0)
		goto close_conn;
	if (ret == 0) {
		ret = NP_FPL_ERR_HTTP_EOF;
		goto close_conn;
	}

	ctx->bytesRead += (SceSize)ret;
	if ((SceUInt64)ctx->bytesRead == ctx->contentLength) {
		*doneOut = 1;
		goto close_conn;
	}

	*doneOut = 0;
	if (sceKernelLockLwMutex(&s_fplCtxMutex, 1, NULL) >= 0) {
		if (ctx->inUse != 0)
			--ctx->refCount;
		sceKernelUnlockLwMutex(&s_fplCtxMutex, 1);
	}
	return ret;

close_conn:
	if (ctx->httpReqId != 0) {
		sceHttpDeleteRequest(ctx->httpReqId);
		if (sceKernelLockLwMutex(&s_fplCtxMutex, 1, NULL) >= 0) {
			ctx->httpReqId = 0;
			sceKernelUnlockLwMutex(&s_fplCtxMutex, 1);
		}
	}
	if (ctx->httpConnId != 0) {
		sceHttpDeleteConnection(ctx->httpConnId);
		ctx->httpConnId = 0;
	}
	if (sceKernelLockLwMutex(&s_fplCtxMutex, 1, NULL) >= 0) {
		if (ctx->inUse != 0)
			--ctx->refCount;
		sceKernelUnlockLwMutex(&s_fplCtxMutex, 1);
	}
	return ret;
}

static int fplDeleteContext(int ctxId)
{
	int ret;

	if (ctxId >= NP_FPL_MAX_CTX || ctxId < 0)
		return NP_FPL_ERR_INVALID_ID;

	ret = sceKernelLockLwMutex(&s_fplCtxMutex, 1, NULL);
	if (ret < 0)
		return NP_FPL_ERR_INTERNAL;

	if (s_fplCtxTable[ctxId].inUse != 0)
		fplResetContext(&s_fplCtxTable[ctxId]);
	else
		ret = NP_FPL_ERR_INVALID_ID;

	sceKernelUnlockLwMutex(&s_fplCtxMutex, 1);
	return ret;
}

static int fplAbortContext(int ctxId)
{
	NpFplContext *ctx = NULL;
	int ret;

	if (ctxId >= NP_FPL_MAX_CTX || ctxId < 0)
		return NP_FPL_ERR_INVALID_ID;

	if (sceKernelLockLwMutex(&s_fplCtxMutex, 1, NULL) < 0)
		return NP_FPL_ERR_INVALID_ID;
	if (s_fplCtxTable[ctxId].inUse != 0) {
		ctx = &s_fplCtxTable[ctxId];
		++ctx->refCount;
	}
	sceKernelUnlockLwMutex(&s_fplCtxMutex, 1);

	if (ctx == NULL)
		return NP_FPL_ERR_INVALID_ID;
	if (ctx->aborted == 1)
		return NP_FPL_ERR_ABORTED;

	ret = sceKernelLockLwMutex(&s_fplCtxMutex, 1, NULL);
	if (ret >= 0) {
		ctx->aborted = 1;
		if (ctx->httpReqId != 0)
			ret = sceHttpAbortRequest(ctx->httpReqId);
		if (ctx->npTicketReqId != -1)
			ret = SceNpManager_29C9B8A5(ctx->npTicketReqId);
		if (ctx->statusTransId != -1)
			ret = statusClientAbortTransaction(ctx->statusTransId);
		sceKernelUnlockLwMutex(&s_fplCtxMutex, 1);
	} else {
		ret = NP_FPL_ERR_INTERNAL;
	}

	if (sceKernelLockLwMutex(&s_fplCtxMutex, 1, NULL) >= 0) {
		if (ctx->inUse != 0)
			--ctx->refCount;
		sceKernelUnlockLwMutex(&s_fplCtxMutex, 1);
	}
	return ret;
}

static int fplReadAndParseXml(int ctxId, void *buf, SceSize bufSize)
{
	SceUInt8 done = 0;
	int ret;

	do {
		ret = fplReadResponseChunk(ctxId, buf, bufSize, &done);
		if (ret < 0) {
			if (ret == NP_FPL_HTTP_ERR_ABORTED)
				ret = NP_FPL_ERR_HTTP_ABORTED_MAPPED;
			return ret;
		}
		ret = SceNpCommon_88B18A5B(&s_fplXmlState.parser, (const char *)buf, ret);
		if (ret < 0)
			return ret;
	} while (done == 0);

	if ((s_fplXmlState.parsedFlags & 4u) == 0)
		return NP_FPL_ERR_BAD_RESPONSE;
	return 0;
}

static int fplPrepareXmlParser(int *resultCodeOut, int *levelOut, int mode)
{
	int ret = 0;

	sce_paf_memset(&s_fplXmlState, 0, sizeof(s_fplXmlState));
	switch (mode) {
	case 0:
		ret = SceNpCommon_650D111B(&s_fplXmlState.parser, &s_fplGetSchema,
					   fplXmlCallback, NULL);
		if (ret >= 0) {
			s_fplXmlState.resultCodeOut = resultCodeOut;
			s_fplXmlState.levelOut = levelOut;
		}
		break;
	case 1:
		ret = SceNpCommon_650D111B(&s_fplXmlState.parser, &s_fplSetSchema,
					   fplXmlCallback, NULL);
		if (ret >= 0) {
			s_fplXmlState.resultCodeOut = resultCodeOut;
			s_fplXmlState.parsedFlags |= 2u;
		}
		break;
	default:
		break;
	}
	return ret;
}

static int fplXmlCallback(NpXmlParser *parser, int event, SceUInt32 depth, SceUInt32 index,
			  const char *name, const char *value, void *arg)
{
	(void)parser;
	(void)arg;
	int val = 0;

	if (event == NP_XML_EVENT_ATTRIBUTE && depth == 0 && index == 0 &&
	    sce_paf_strcmp("result", name) == 0) {
		if (value == NULL || sce_paf_strlen(value) != 2)
			return NP_FPL_ERR_BAD_RESPONSE;
		val = (int)sce_paf_strtoll(value, NULL, 16);
		if (val < 0 || val > 255)
			return NP_FPL_ERR_BAD_RESPONSE;
		*s_fplXmlState.resultCodeOut = val;
		s_fplXmlState.parsedFlags |= 1u;
	} else if (event == NP_XML_EVENT_TEXT && depth == 1 && index == 0) {
		val = sce_paf_atoi(value);
		if (val < 0 || val > 99)
			return NP_FPL_ERR_BAD_RESPONSE;
		*s_fplXmlState.levelOut = val;
		s_fplXmlState.parsedFlags |= 2u;
	} else if (event == NP_XML_EVENT_END && depth == 0 && index == 0) {
		if ((s_fplXmlState.parsedFlags & 1u) != 0 &&
		    (s_fplXmlState.parsedFlags & 2u) != 0)
			s_fplXmlState.parsedFlags |= 4u;
		else
			return NP_FPL_ERR_BAD_RESPONSE;
	}
	return val;
}

static const char *fplGetNpEnv(void)
{
	return s_fplNpEnv;
}

static int fplEnvInit(void)
{
	int ret;

	if (s_fplEnvLoaded == 1)
		return NP_FPL_ERR_ALREADY_INITIALIZED;

	ret = sceNpCommonGetNpEnviroment(s_fplNpEnv);
	if (ret >= 0) {
		SceNpCommon_0624AE44(s_fplSysVer);
		s_fplEnvLoaded = 1;
	}
	return ret;
}

static void fplEnvTerm(void)
{
	s_fplEnvLoaded = 0;
}

static int fplBuildGetXml(const char *ticket, char *dst, size_t *outLen)
{
	if (dst == NULL || ticket == NULL)
		return NP_FPL_ERR_INVALID_ARGUMENT;

	sce_paf_snprintf(dst, NP_FPL_XML_REQ_BUF_SIZE,
			 "%s<%s %s=\"%s\" %s=\"%s\"><%s>%s</%s><%s>%s</%s></%s>",
			 "<?xml version=\"1.0\" encoding=\"utf-8\"?>",
			 "friendlist", "platform", "psp2", "sv", s_fplSysVer,
			 "env", s_fplNpEnv, "env",
			 "ticket", ticket, "ticket", "friendlist");
	*outLen = sce_paf_strlen(dst);
	return 0;
}

static int fplBuildSetXml(const char *ticket, const char *levelStr, char *dst, size_t *outLen)
{
	if (dst == NULL || ticket == NULL)
		return NP_FPL_ERR_INVALID_ARGUMENT;

	sce_paf_snprintf(dst, NP_FPL_XML_REQ_BUF_SIZE,
			 "%s<%s %s=\"%s\" %s=\"%s\"><%s>%s</%s><%s>%s</%s><%s>%s</%s></%s>",
			 "<?xml version=\"1.0\" encoding=\"utf-8\"?>",
			 "friendlist", "platform", "psp2", "sv", s_fplSysVer,
			 "env", s_fplNpEnv, "env",
			 "ticket", ticket, "ticket",
			 "level", levelStr, "level", "friendlist");
	*outLen = sce_paf_strlen(dst);
	return 0;
}
