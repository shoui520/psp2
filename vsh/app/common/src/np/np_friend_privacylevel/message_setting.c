/*
 * message_setting.c: SceNpFriendPrivacyLevel message-setting endpoints
 * (/friend_list_view/sec/get_message_setting and /friend_list_update/sec/set_message_setting).
 */
#include "np_friend_privacylevel_internal.h"

typedef struct NpFmsXmlState {
	NpXmlParser parser;			/* +0x000 (0x248 B) */
	int *resultCodeOut;			/* +0x248 */
	NpFplMessageSetting *settingOut;	/* +0x24C */
	int currentSettingType;			/* +0x250 */
	SceUInt32 parsedFlags;			/* +0x254 */
} NpFmsXmlState;

static int s_fmsInitialized = 0;
static SceUInt8 s_fmsAccountLoaded = 0;
static SceUInt8 s_fmsEnvLoaded = 0;
static NpFplAllocator s_fmsAlloc;
static NpFplAccountInfo s_fmsAccountInfo;
static NpFplStatusCache s_fmsStatusCache;
static SceKernelLwMutexWork s_fmsCtxMutex;
static SceKernelLwMutexWork s_fmsTransMutex;
static NpFplContext s_fmsCtxTable[NP_FPL_MAX_CTX];
static NpFmsXmlState s_fmsXmlState;
static char s_fmsNpEnv[17];
static char s_fmsSysVer[15];

static const NpXmlElement s_fmsLevel0Elems[] = {
	{ "message-setting", 0 },
	{ "", 1 }
};
static const NpXmlElement s_fmsLevel1Elems[] = {
	{ "setting", 1 },
	{ "", 1 }
};
static const NpXmlElement *const s_fmsGetLevels[] = {
	s_fmsLevel0Elems,
	s_fmsLevel1Elems
};
static const NpXmlElement *const s_fmsSetLevels[] = {
	s_fmsLevel0Elems
};
static const NpXmlSchema s_fmsGetSchema = { s_fmsGetLevels, 2 };
static const NpXmlSchema s_fmsSetSchema = { s_fmsSetLevels, 1 };

static int fmsAllocInit(const NpFplAllocator *alloc);
static void fmsAllocTerm(void);
static void *fmsAlloc(SceSize size);
static void fmsFree(void *ptr);
static void fmsResetContext(NpFplContext *ctx);
static int fmsCreateContext(void);
static int fmsAcquireTransLock(NpFplContext *ctx);
static int fmsFetchTicketBase64(int ctxId, char **ticketOut);
static int fmsCtxInit(void);
static int fmsCtxTerm(void);
static int fmsRefreshServiceStatus(NpFplAccountInfo *accountInfo, NpFplContext *ctx);
static int fmsSendXmlPost(int ctxId, const char *path, void *postData,
			  SceSize postLen, int mode);
static void fmsFreeTicket(char *ticket);
static int fmsReadResponseChunk(int ctxId, void *buf, SceSize bufSize,
				SceUInt8 *doneOut);
static int fmsDeleteContext(int ctxId);
static int fmsAbortContext(int ctxId);
static int fmsReadAndParseXml(int ctxId, void *buf, SceSize bufSize);
static int fmsPrepareXmlParser(int *resultCodeOut, NpFplMessageSetting *settingOut, int mode);
static int fmsXmlCallback(NpXmlParser *parser, int event, SceUInt32 depth, SceUInt32 index,
			  const char *name, const char *value, void *arg);
static const char *fmsGetNpEnv(void);
static int fmsEnvInit(void);
static void fmsEnvTerm(void);
static int fmsBuildGetXml(const char *ticket, const NpFplMessageSetting *setting, char *dst,
			  size_t *outLen);
static int fmsBuildSetXml(const char *ticket, const NpFplMessageSetting *setting, char *dst,
			  size_t *outLen);

int SceNpFriendPrivacyLevel_930AE1C5(const NpFplAllocator *alloc)
{
	int ret;

	if (s_fmsInitialized != 0)
		return 0;

	ret = fmsAllocInit(alloc);
	if (ret < 0)
		return ret;

	ret = fmsEnvInit();
	if (ret < 0) {
		fmsAllocTerm();
		return ret;
	}

	ret = fmsCtxInit();
	if (ret < 0) {
		fmsEnvTerm();
		fmsAllocTerm();
		return ret;
	}

	ret = statusClientInit(alloc);
	if (ret < 0) {
		fmsCtxTerm();
		fmsEnvTerm();
		fmsAllocTerm();
		return ret;
	}

	s_fmsInitialized = 1;
	return 0;
}

int SceNpFriendPrivacyLevel_2084754C(int *ctxIdOut)
{
	*ctxIdOut = fmsCreateContext();
	return 0;
}

int SceNpFriendPrivacyLevel_7329E546(int ctxId)
{
	int ret = fmsDeleteContext((unsigned int)ctxId);
	if (ret >= 0)
		return 0;
	return ret;
}

int SceNpFriendPrivacyLevel_CA5CCFC3(int ctxId)
{
	int ret = fmsAbortContext((unsigned int)ctxId);
	if (ret >= 0)
		return 0;
	return ret;
}

int SceNpFriendPrivacyLevel_A6A29020(int ctxId, NpFplMessageSetting *settingOut)
{
	char *ticket = NULL;
	size_t xmlLen = 0;
	int resultCode = 0;
	char reqXml[NP_FPL_XML_REQ_BUF_SIZE];
	char respBuf[NP_FPL_XML_RESP_BUF_SIZE];
	int ret;

	ret = fmsFetchTicketBase64((unsigned int)ctxId, &ticket);
	if (ret < 0)
		return ret;

	ret = fmsBuildGetXml(ticket, settingOut, reqXml, &xmlLen);
	if (ret >= 0) {
		ret = fmsSendXmlPost((unsigned int)ctxId,
				     "/friend_list_view/sec/get_message_setting",
				     reqXml, xmlLen, 0);
		if (ret >= 0) {
			ret = fmsPrepareXmlParser(&resultCode, settingOut, 0);
			if (ret >= 0)
				ret = fmsReadAndParseXml((unsigned int)ctxId, respBuf,
							 sizeof(respBuf));
		}
	}

	if (ticket != NULL)
		fmsFreeTicket(ticket);

	if (ret >= 0)
		return 0;
	return ret;
}

int SceNpFriendPrivacyLevel_E1CBA890(int ctxId, const NpFplMessageSetting *setting)
{
	char *ticket = NULL;
	size_t xmlLen = 0;
	int resultCode = 0;
	char reqXml[NP_FPL_XML_REQ_BUF_SIZE];
	char respBuf[NP_FPL_XML_RESP_BUF_SIZE];
	SceUInt8 mask = setting->fieldMask;
	int ret;

	if (((mask & 1u) != 0 && (SceUInt32)setting->type1Val > 1u) ||
	    ((mask & 2u) != 0 && (SceUInt32)setting->type2Val > 1u) ||
	    ((mask & 4u) != 0 && setting->type10Val != 1 && setting->type10Val != 10 &&
	     setting->type10Val != 99) ||
	    ((mask & 8u) != 0 && setting->type11Val != 1 && setting->type11Val != 20 &&
	     setting->type11Val != 99))
		return NP_FMS_ERR_INVALID_SETTING;

	ret = fmsFetchTicketBase64((unsigned int)ctxId, &ticket);
	if (ret >= 0) {
		ret = fmsBuildSetXml(ticket, setting, reqXml, &xmlLen);
		if (ret >= 0) {
			ret = fmsSendXmlPost((unsigned int)ctxId,
					     "/friend_list_update/sec/set_message_setting",
					     reqXml, xmlLen, 1);
			if (ret >= 0) {
				ret = fmsPrepareXmlParser(&resultCode, NULL, 1);
				if (ret >= 0)
					ret = fmsReadAndParseXml((unsigned int)ctxId, respBuf,
								 sizeof(respBuf));
			}
		}
		if (ticket != NULL)
			fmsFreeTicket(ticket);
	}
	return ret;
}

int SceNpFriendPrivacyLevel_5F889D6B(void)
{
	fmsEnvTerm();
	fmsCtxTerm();
	statusClientTerm();
	fmsAllocTerm();
	s_fmsInitialized = 0;
	return 0;
}

int SceNpFriendPrivacyLevel_FBD597C5(int *isInitOut)
{
	if (isInitOut != NULL)
		*isInitOut = s_fmsInitialized;
	return 0;
}

static int fmsAllocInit(const NpFplAllocator *alloc)
{
	if (alloc == NULL)
		return NP_FMS_ERR_INVALID_ARGUMENT;
	s_fmsAlloc.allocFunc = alloc->allocFunc;
	s_fmsAlloc.freeFunc = alloc->freeFunc;
	return 0;
}

static void fmsAllocTerm(void)
{
	s_fmsAlloc.allocFunc = NULL;
	s_fmsAlloc.freeFunc = NULL;
}

static void *fmsAlloc(SceSize size)
{
	return s_fmsAlloc.allocFunc(size);
}

static void fmsFree(void *ptr)
{
	s_fmsAlloc.freeFunc(ptr);
}

static void fmsResetContext(NpFplContext *ctx)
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

static int fmsCreateContext(void)
{
	int i;
	int ret;

	if (sceKernelLockLwMutex(&s_fmsCtxMutex, 1, NULL) < 0)
		return NP_FMS_ERR_INTERNAL;

	for (i = 0; i < NP_FPL_MAX_CTX; ++i) {
		if (s_fmsCtxTable[i].inUse == 0)
			break;
	}

	if (i == NP_FPL_MAX_CTX) {
		ret = NP_FMS_ERR_CTX_MAX;
	} else {
		NpFplContext *ctx = &s_fmsCtxTable[i];
		int tmpl = sceHttpCreateTemplate("PSP2", SCE_HTTP_VERSION_1_1, SCE_TRUE);
		ret = tmpl;
		if (tmpl >= 0) {
			ctx->httpTemplateId = tmpl;
			ctx->inUse = 1;
			sceKernelUnlockLwMutex(&s_fmsCtxMutex, 1);
			return i;
		}
		fmsResetContext(ctx);
	}

	sceKernelUnlockLwMutex(&s_fmsCtxMutex, 1);
	return ret;
}

static int fmsAcquireTransLock(NpFplContext *ctx)
{
	int locked = 0;

	if (ctx == NULL)
		return NP_FMS_ERR_INVALID_ARGUMENT;

	do {
		int ret = sceKernelTryLockLwMutex(&s_fmsTransMutex, 1);
		switch (ret) {
		case 0:
			locked = 1;
			break;
		case NP_FPL_KERNEL_ERR_LW_MUTEX_BUSY: {
			sceKernelLockLwMutex(&s_fmsCtxMutex, 1, NULL);
			SceUInt8 aborted = ctx->aborted;
			sceKernelUnlockLwMutex(&s_fmsCtxMutex, 1);
			if (aborted != 0)
				return NP_FMS_ERR_ABORTED;
			sceKernelDelayThread(NP_FPL_LOCK_RETRY_DELAY_USEC);
			break;
		}
		default:
			return NP_FMS_ERR_INTERNAL;
		}
	} while (locked == 0);

	return 0;
}

static int fmsFetchTicketBase64(int ctxId, char **ticketOut)
{
	SceSize ticketSize = 0;
	SceUInt8 ticketBuf[NP_FPL_TICKET_BUF_SIZE];
	NpFplContext *ctx = NULL;
	int ret;

	if (ticketOut == NULL)
		return NP_FMS_ERR_INVALID_ARGUMENT;

	sce_paf_memset(ticketBuf, 0, sizeof(ticketBuf));

	if (ctxId >= 0 && ctxId < NP_FPL_MAX_CTX &&
	    sceKernelLockLwMutex(&s_fmsCtxMutex, 1, NULL) >= 0) {
		if (s_fmsCtxTable[ctxId].inUse != 0) {
			ctx = &s_fmsCtxTable[ctxId];
			++ctx->refCount;
		}
		sceKernelUnlockLwMutex(&s_fmsCtxMutex, 1);
	}
	if (ctx == NULL)
		return NP_FMS_ERR_INVALID_ID;
	if (ctx->aborted == 1)
		return NP_FMS_ERR_ABORTED;

	ret = fmsAcquireTransLock(ctx);
	if (ret >= 0) {
		int reqId = SceNpManager_8D7981D4();
		ret = reqId;
		if (reqId >= 0) {
			if (sceKernelLockLwMutex(&s_fmsCtxMutex, 1, NULL) >= 0) {
				if (ctx->aborted == 1) {
					ret = NP_FMS_ERR_ABORTED;
				} else {
					ctx->npTicketReqId = reqId;
					ret = 0;
				}
				sceKernelUnlockLwMutex(&s_fmsCtxMutex, 1);
			} else {
				ret = NP_FMS_ERR_INTERNAL;
			}

			if (ret >= 0) {
				ret = SceNpManager_7CE94530(reqId, NULL, &ticketSize);
				if (ret < 0)
					goto release_ctx;
				ret = SceNpManager_7CE94530(reqId, ticketBuf, &ticketSize);
				if (ret < 0)
					goto release_ctx;
				if (sceKernelLockLwMutex(&s_fmsCtxMutex, 1, NULL) >= 0) {
					ctx->npTicketReqId = -1;
					sceKernelUnlockLwMutex(&s_fmsCtxMutex, 1);
				}
			}
			SceNpManager_80036A44(reqId);
		}
		sceKernelUnlockLwMutex(&s_fmsTransMutex, 1);
	}

release_ctx:
	if (sceKernelLockLwMutex(&s_fmsCtxMutex, 1, NULL) >= 0) {
		if (ctx->inUse != 0)
			--ctx->refCount;
		sceKernelUnlockLwMutex(&s_fmsCtxMutex, 1);
	}
	if (ret < 0)
		return ret;

	SceSize ticketBase64Size = 4 * ((ticketSize + 2) / 3u) + 1;
	char *ticketBase64 = (char *)fmsAlloc(ticketBase64Size);
	if (ticketBase64 == NULL)
		return NP_FMS_ERR_OUT_OF_MEMORY;

	int encLen = (int)sceNpCommonBase64Encode(ticketBuf, ticketBase64, ticketSize);
	if (encLen >= 0) {
		if ((int)ticketBase64Size >= encLen) {
			ticketBase64[encLen] = '\0';
			*ticketOut = ticketBase64;
			return encLen;
		}
		ret = NP_FMS_ERR_OUT_OF_MEMORY;
	} else {
		ret = encLen;
	}
	fmsFree(ticketBase64);
	return ret;
}

static int fmsCtxInit(void)
{
	int ret;

	for (int i = 0; i < NP_FPL_MAX_CTX; ++i) {
		NpFplContext *ctx = &s_fmsCtxTable[i];
		sceClibMemset(ctx, 0, sizeof(*ctx));
		ctx->httpConnId = 0;
		ctx->httpReqId = 0;
		ctx->httpTemplateId = 0;
		ctx->npTicketReqId = -1;
	}

	ret = sceKernelCreateLwMutex(&s_fmsCtxMutex, "SceNpFriendMessageSettingContext",
				     2u, 0, NULL);
	if (ret >= 0)
		ret = sceKernelCreateLwMutex(&s_fmsTransMutex,
					     "SceNpFriendMessageSettingTransaction", 2u, 0, NULL);
	if (ret >= 0) {
		sceClibMemset(&s_fmsAccountInfo, 0, sizeof(s_fmsAccountInfo));
		s_fmsAccountLoaded = 0;
		sceClibMemset(&s_fmsStatusCache, 0, sizeof(s_fmsStatusCache));
		return 0;
	}
	return ret;
}

static int fmsCtxTerm(void)
{
	int ret = sceKernelDeleteLwMutex(&s_fmsTransMutex);
	if (ret >= 0)
		return sceKernelDeleteLwMutex(&s_fmsCtxMutex);
	return ret;
}

static int fmsRefreshServiceStatus(NpFplAccountInfo *accountInfo, NpFplContext *ctx)
{
	SceRtcTick now;
	char envBuf[17];
	SceUInt8 needRefresh;
	NpFplStatusNode *statusList;
	int transId = 0;
	int ret;

	if (accountInfo == NULL || ctx == NULL)
		return NP_FMS_ERR_INVALID_ARGUMENT;

	ret = fmsAcquireTransLock(ctx);
	if (ret < 0)
		return ret;

	needRefresh = 1;
	sceRtcGetCurrentTick(&now);
	sceKernelLockLwMutex(&s_fmsCtxMutex, 1, NULL);
	if (s_fmsStatusCache.lastCheckedTick.tick != 0 &&
	    now.tick - s_fmsStatusCache.lastCheckedTick.tick < NP_FPL_STATUS_CACHE_USEC)
		needRefresh = 0;
	sceKernelUnlockLwMutex(&s_fmsCtxMutex, 1);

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

		if (sceKernelLockLwMutex(&s_fmsCtxMutex, 1, NULL) >= 0) {
			if (ctx->aborted == 1) {
				ret = NP_FMS_ERR_ABORTED;
			} else {
				ctx->statusTransId = transId;
				ret = 0;
			}
			sceKernelUnlockLwMutex(&s_fmsCtxMutex, 1);
		} else {
			ret = NP_FMS_ERR_INTERNAL;
		}

		if (ret >= 0) {
			ret = statusClientFetchFriendListStatus(transId, &statusList);
			if (sceKernelLockLwMutex(&s_fmsCtxMutex, 1, NULL) >= 0) {
				ctx->statusTransId = -1;
				sceKernelUnlockLwMutex(&s_fmsCtxMutex, 1);
			}
			if (ret >= 0) {
				NpFplStatusNode *node = statusList;
				for (int i = 0; i < 2; ++i) {
					if (node == NULL) {
						ret = NP_FMS_ERR_INTERNAL;
						goto destroy_trans;
					}
					if (node->kind == 0) {
						sceKernelLockLwMutex(&s_fmsCtxMutex, 1, NULL);
						s_fmsStatusCache.updateStatus = node->status;
						sceKernelUnlockLwMutex(&s_fmsCtxMutex, 1);
					} else if (node->kind == 1) {
						sceKernelLockLwMutex(&s_fmsCtxMutex, 1, NULL);
						s_fmsStatusCache.viewStatus = node->status;
						sceKernelUnlockLwMutex(&s_fmsCtxMutex, 1);
					} else {
						ret = NP_FMS_ERR_INTERNAL;
						goto destroy_trans;
					}
					node = node->next;
				}
				sceKernelLockLwMutex(&s_fmsCtxMutex, 1, NULL);
				sceRtcGetCurrentTick(&s_fmsStatusCache.lastCheckedTick);
				sceKernelUnlockLwMutex(&s_fmsCtxMutex, 1);
			}
		}
	}

destroy_trans:
	statusClientDestroyTransaction(transId);
unlock_trans:
	sceKernelUnlockLwMutex(&s_fmsTransMutex, 1);
	return ret;
}

static int fmsSendXmlPost(int ctxId, const char *path, void *postData,
			  SceSize postLen, int mode)
{
	NpFplContext *ctx = NULL;
	char *url = NULL;
	int statusCode;
	int ret;

	if (postData == NULL || path == NULL)
		return NP_FMS_ERR_INVALID_ARGUMENT;

	if (ctxId >= 0 && ctxId < NP_FPL_MAX_CTX &&
	    sceKernelLockLwMutex(&s_fmsCtxMutex, 1, NULL) >= 0) {
		if (s_fmsCtxTable[ctxId].inUse != 0) {
			ctx = &s_fmsCtxTable[ctxId];
			++ctx->refCount;
		}
		sceKernelUnlockLwMutex(&s_fmsCtxMutex, 1);
	}
	if (ctx == NULL)
		return NP_FMS_ERR_INVALID_ID;
	if (ctx->aborted == 1)
		return NP_FMS_ERR_ABORTED;

	ret = fmsAcquireTransLock(ctx);
	if (ret >= 0) {
		if (s_fmsAccountLoaded != 1) {
			int reqId = SceNpManager_8D7981D4();
			ret = reqId;
			if (reqId >= 0) {
				if (sceKernelLockLwMutex(&s_fmsCtxMutex, 1, NULL) >= 0) {
					if (ctx->aborted == 1)
						ret = NP_FMS_ERR_ABORTED;
					else
						ctx->npTicketReqId = reqId;
					sceKernelUnlockLwMutex(&s_fmsCtxMutex, 1);
				} else {
					ret = NP_FMS_ERR_INTERNAL;
				}
				if (ret >= 0) {
					ret = SceNpManager_2FE3625C(reqId, &s_fmsAccountInfo, NULL);
					if (sceKernelLockLwMutex(&s_fmsCtxMutex, 1, NULL) >= 0) {
						ctx->npTicketReqId = -1;
						sceKernelUnlockLwMutex(&s_fmsCtxMutex, 1);
					}
					if (ret >= 0)
						s_fmsAccountLoaded = 1;
				}
				SceNpManager_80036A44(reqId);
			}
		} else {
			ret = 0;
		}
		sceKernelUnlockLwMutex(&s_fmsTransMutex, 1);
	}
	if (ret < 0)
		goto fail;
	if (ctx->aborted == 1) {
		ret = NP_FMS_ERR_ABORTED;
		goto fail;
	}

	ret = fmsRefreshServiceStatus(&s_fmsAccountInfo, ctx);
	if (ret < 0)
		goto fail;
	if (ctx->aborted == 1) {
		ret = NP_FMS_ERR_ABORTED;
		goto fail;
	}

	SceSize urlSize;
	switch (mode) {
	case 0:
		sceKernelLockLwMutex(&s_fmsCtxMutex, 1, NULL);
		switch (s_fmsStatusCache.viewStatus) {
		case 1:
			ret = NP_FMS_ERR_BEFORE_SERVICE;
			break;
		case 2:
			ret = NP_FMS_ERR_END_OF_SERVICE;
			break;
		case 3:
			ret = 0;
			break;
		case 4:
			ret = NP_FMS_ERR_MAINTENANCE;
			break;
		default:
			ret = NP_FMS_ERR_INTERNAL;
			break;
		}
		sceKernelUnlockLwMutex(&s_fmsCtxMutex, 1);
		if (ret < 0)
			goto fail;
		urlSize = sceClibStrnlen("https://", 0x7FFFFFFFu) +
			  sceClibStrnlen("friend-list-view.", 0x7FFFFFFFu) +
			  sceClibStrnlen(s_fmsAccountInfo.serviceDomain, 0x7FFFFFFFu) +
			  sceClibStrnlen(".", 0x7FFFFFFFu) +
			  sceClibStrnlen(fmsGetNpEnv(), 0x7FFFFFFFu) +
			  sceClibStrnlen(".communication.playstation.net", 0x7FFFFFFFu) + 1;
		break;
	case 1:
		sceKernelLockLwMutex(&s_fmsCtxMutex, 1, NULL);
		switch (s_fmsStatusCache.viewStatus) {
		case 1:
			ret = NP_FMS_ERR_BEFORE_SERVICE;
			break;
		case 2:
			ret = NP_FMS_ERR_END_OF_SERVICE;
			break;
		case 3:
			ret = 0;
			break;
		case 4:
			ret = NP_FMS_ERR_MAINTENANCE;
			break;
		default:
			ret = NP_FMS_ERR_INTERNAL;
			break;
		}
		sceKernelUnlockLwMutex(&s_fmsCtxMutex, 1);
		if (ret < 0)
			goto fail;
		urlSize = sceClibStrnlen("https://", 0x7FFFFFFFu) +
			  sceClibStrnlen("friend-list-update.ww.", 0x7FFFFFFFu) +
			  sceClibStrnlen(fmsGetNpEnv(), 0x7FFFFFFFu) +
			  sceClibStrnlen(".communication.playstation.net", 0x7FFFFFFFu) + 1;
		break;
	default:
		ret = NP_FMS_ERR_INTERNAL;
		goto fail;
	}

	if (ctx->aborted == 1) {
		ret = NP_FMS_ERR_ABORTED;
		goto fail;
	}

	url = (char *)fmsAlloc(urlSize);
	if (url == NULL) {
		ret = NP_FMS_ERR_OUT_OF_MEMORY;
		goto fail;
	}

	if (mode > 0) {
		sceClibSnprintf(url, urlSize, "%s%s%s%s", "https://", "friend-list-update.ww.",
				fmsGetNpEnv(), ".communication.playstation.net");
	} else {
		sceClibSnprintf(url, urlSize, "%s%s%s.%s%s", "https://", "friend-list-view.",
				s_fmsAccountInfo.serviceDomain, fmsGetNpEnv(),
				".communication.playstation.net");
	}

	ret = sceHttpCreateConnectionWithURL(ctx->httpTemplateId, url, SCE_FALSE);
	fmsFree(url);
	url = NULL;
	if (ret < 0)
		goto fail;

	ctx->httpConnId = ret;
	if (ctx->aborted == 1) {
		ret = NP_FMS_ERR_ABORTED;
		goto fail;
	}

	ret = sceHttpCreateRequest(ctx->httpConnId, SCE_HTTP_METHOD_POST, path,
				   (SceULong64)postLen);
	if (ret < 0)
		goto fail;

	if (sceKernelLockLwMutex(&s_fmsCtxMutex, 1, NULL) >= 0) {
		ctx->httpReqId = ret;
		ret = (ctx->aborted == 1) ? NP_FMS_ERR_ABORTED : 0;
		sceKernelUnlockLwMutex(&s_fmsCtxMutex, 1);
	} else {
		ret = NP_FMS_ERR_INTERNAL;
	}
	if (ret < 0)
		goto fail;
	if (ctx->aborted == 1) {
		ret = NP_FMS_ERR_ABORTED;
		goto fail;
	}

	ret = sceHttpSendRequest(ctx->httpReqId, postData, postLen);
	if (ret < 0)
		goto fail;
	if (ctx->aborted == 1) {
		ret = NP_FMS_ERR_ABORTED;
		goto fail;
	}

	ret = sceHttpGetStatusCode(ctx->httpReqId, &statusCode);
	if (ret < 0)
		goto fail;
	if (statusCode != 200) {
		switch (statusCode) {
		case 400:
			ret = NP_FMS_ERR_HTTP_400;
			break;
		case 401:
			ret = NP_FMS_ERR_HTTP_401;
			break;
		case 403:
			ret = NP_FMS_ERR_HTTP_403;
			break;
		case 404:
			ret = NP_FMS_ERR_HTTP_404;
			break;
		case 405:
			ret = NP_FMS_ERR_HTTP_405;
			break;
		case 406:
			ret = NP_FMS_ERR_HTTP_406;
			break;
		default:
			ret = NP_FMS_ERR_HTTP_OTHER;
			break;
		}
		goto fail;
	}

	if (ctx->aborted == 1) {
		ret = NP_FMS_ERR_ABORTED;
		goto fail;
	}

	ret = sceHttpGetResponseContentLength(ctx->httpReqId, &ctx->contentLength);
	if (ret < 0)
		goto fail;

	ctx->bytesRead = 0;
	if (sceKernelLockLwMutex(&s_fmsCtxMutex, 1, NULL) >= 0) {
		if (ctx->inUse != 0)
			--ctx->refCount;
		sceKernelUnlockLwMutex(&s_fmsCtxMutex, 1);
	}
	return 0;

fail:
	if (ctx->httpReqId != 0) {
		sceHttpDeleteRequest(ctx->httpReqId);
		if (sceKernelLockLwMutex(&s_fmsCtxMutex, 1, NULL) >= 0) {
			ctx->httpReqId = 0;
			sceKernelUnlockLwMutex(&s_fmsCtxMutex, 1);
		}
	}
	if (ctx->httpConnId != 0) {
		sceHttpDeleteConnection(ctx->httpConnId);
		ctx->httpConnId = 0;
	}
	if (sceKernelLockLwMutex(&s_fmsCtxMutex, 1, NULL) >= 0) {
		if (ctx->inUse != 0)
			--ctx->refCount;
		sceKernelUnlockLwMutex(&s_fmsCtxMutex, 1);
	}
	if (url != NULL)
		fmsFree(url);
	return ret;
}

static void fmsFreeTicket(char *ticket)
{
	if (ticket != NULL)
		fmsFree(ticket);
}

static int fmsReadResponseChunk(int ctxId, void *buf, SceSize bufSize,
				SceUInt8 *doneOut)
{
	NpFplContext *ctx = NULL;
	int ret;

	if (buf == NULL || doneOut == NULL)
		return NP_FMS_ERR_INVALID_ARGUMENT;

	if (ctxId >= 0 && ctxId < NP_FPL_MAX_CTX &&
	    sceKernelLockLwMutex(&s_fmsCtxMutex, 1, NULL) >= 0) {
		if (s_fmsCtxTable[ctxId].inUse != 0) {
			ctx = &s_fmsCtxTable[ctxId];
			++ctx->refCount;
		}
		sceKernelUnlockLwMutex(&s_fmsCtxMutex, 1);
	}
	if (ctx == NULL)
		return NP_FMS_ERR_INVALID_ID;
	if (ctx->aborted == 1)
		return NP_FMS_ERR_ABORTED;

	ret = sceHttpReadData(ctx->httpReqId, buf, bufSize);
	if (ret < 0)
		goto close_conn;
	if (ret == 0) {
		ret = NP_FMS_ERR_HTTP_EOF;
		goto close_conn;
	}

	ctx->bytesRead += (SceSize)ret;
	if ((SceUInt64)ctx->bytesRead == ctx->contentLength) {
		*doneOut = 1;
		goto close_conn;
	}

	*doneOut = 0;
	if (sceKernelLockLwMutex(&s_fmsCtxMutex, 1, NULL) >= 0) {
		if (ctx->inUse != 0)
			--ctx->refCount;
		sceKernelUnlockLwMutex(&s_fmsCtxMutex, 1);
	}
	return ret;

close_conn:
	if (ctx->httpReqId != 0) {
		sceHttpDeleteRequest(ctx->httpReqId);
		if (sceKernelLockLwMutex(&s_fmsCtxMutex, 1, NULL) >= 0) {
			ctx->httpReqId = 0;
			sceKernelUnlockLwMutex(&s_fmsCtxMutex, 1);
		}
	}
	if (ctx->httpConnId != 0) {
		sceHttpDeleteConnection(ctx->httpConnId);
		ctx->httpConnId = 0;
	}
	if (sceKernelLockLwMutex(&s_fmsCtxMutex, 1, NULL) >= 0) {
		if (ctx->inUse != 0)
			--ctx->refCount;
		sceKernelUnlockLwMutex(&s_fmsCtxMutex, 1);
	}
	return ret;
}

static int fmsDeleteContext(int ctxId)
{
	int ret;

	if (ctxId >= NP_FPL_MAX_CTX || ctxId < 0)
		return NP_FMS_ERR_INVALID_ID;

	ret = sceKernelLockLwMutex(&s_fmsCtxMutex, 1, NULL);
	if (ret < 0)
		return NP_FMS_ERR_INTERNAL;

	if (s_fmsCtxTable[ctxId].inUse != 0)
		fmsResetContext(&s_fmsCtxTable[ctxId]);
	else
		ret = NP_FMS_ERR_INVALID_ID;

	sceKernelUnlockLwMutex(&s_fmsCtxMutex, 1);
	return ret;
}

static int fmsAbortContext(int ctxId)
{
	NpFplContext *ctx = NULL;
	int ret;

	if (ctxId >= NP_FPL_MAX_CTX || ctxId < 0)
		return NP_FMS_ERR_INVALID_ID;

	if (sceKernelLockLwMutex(&s_fmsCtxMutex, 1, NULL) < 0)
		return NP_FMS_ERR_INVALID_ID;
	if (s_fmsCtxTable[ctxId].inUse != 0) {
		ctx = &s_fmsCtxTable[ctxId];
		++ctx->refCount;
	}
	sceKernelUnlockLwMutex(&s_fmsCtxMutex, 1);

	if (ctx == NULL)
		return NP_FMS_ERR_INVALID_ID;
	if (ctx->aborted == 1)
		return NP_FMS_ERR_ABORTED;

	ret = sceKernelLockLwMutex(&s_fmsCtxMutex, 1, NULL);
	if (ret >= 0) {
		ctx->aborted = 1;
		if (ctx->httpReqId != 0)
			ret = sceHttpAbortRequest(ctx->httpReqId);
		if (ctx->npTicketReqId != -1)
			ret = SceNpManager_29C9B8A5(ctx->npTicketReqId);
		if (ctx->statusTransId != -1)
			ret = statusClientAbortTransaction(ctx->statusTransId);
		sceKernelUnlockLwMutex(&s_fmsCtxMutex, 1);
	} else {
		ret = NP_FMS_ERR_INTERNAL;
	}

	if (sceKernelLockLwMutex(&s_fmsCtxMutex, 1, NULL) >= 0) {
		if (ctx->inUse != 0)
			--ctx->refCount;
		sceKernelUnlockLwMutex(&s_fmsCtxMutex, 1);
	}
	return ret;
}

static int fmsReadAndParseXml(int ctxId, void *buf, SceSize bufSize)
{
	SceUInt8 done = 0;
	int ret;

	do {
		ret = fmsReadResponseChunk(ctxId, buf, bufSize, &done);
		if (ret < 0) {
			if (ret == NP_FPL_HTTP_ERR_ABORTED)
				ret = NP_FPL_ERR_HTTP_ABORTED_MAPPED;
			return ret;
		}
		ret = SceNpCommon_88B18A5B(&s_fmsXmlState.parser, (const char *)buf, ret);
		if (ret < 0)
			return ret;
	} while (done == 0);

	if ((s_fmsXmlState.parsedFlags & 4u) == 0)
		return NP_FMS_ERR_BAD_RESPONSE;
	return 0;
}

static int fmsPrepareXmlParser(int *resultCodeOut, NpFplMessageSetting *settingOut, int mode)
{
	int ret = 0;

	sce_paf_memset(&s_fmsXmlState, 0, sizeof(s_fmsXmlState));
	switch (mode) {
	case 0:
		ret = SceNpCommon_650D111B(&s_fmsXmlState.parser, &s_fmsGetSchema,
					   fmsXmlCallback, NULL);
		if (ret >= 0) {
			s_fmsXmlState.resultCodeOut = resultCodeOut;
			s_fmsXmlState.settingOut = settingOut;
		}
		break;
	case 1:
		ret = SceNpCommon_650D111B(&s_fmsXmlState.parser, &s_fmsSetSchema,
					   fmsXmlCallback, NULL);
		if (ret >= 0) {
			s_fmsXmlState.resultCodeOut = resultCodeOut;
			s_fmsXmlState.parsedFlags |= 2u;
		}
		break;
	default:
		break;
	}
	return ret;
}

static int fmsXmlCallback(NpXmlParser *parser, int event, SceUInt32 depth, SceUInt32 index,
			  const char *name, const char *value, void *arg)
{
	(void)parser;
	(void)arg;
	int val = 0;

	if (event == NP_XML_EVENT_ATTRIBUTE && depth == 0 && index == 0 &&
	    sce_paf_strcmp("result", name) == 0) {
		if (value == NULL || sce_paf_strlen(value) != 2)
			return NP_FMS_ERR_BAD_RESPONSE;
		val = (int)sce_paf_strtoll(value, NULL, 16);
		if (val < 0 || val > 255)
			return NP_FMS_ERR_BAD_RESPONSE;
		*s_fmsXmlState.resultCodeOut = val;
		s_fmsXmlState.parsedFlags |= 1u;
	} else if (event == NP_XML_EVENT_ATTRIBUTE && depth == 1 && index == 0 &&
		   sce_paf_strcmp("type", name) == 0) {
		if (value == NULL)
			return NP_FMS_ERR_BAD_RESPONSE;
		val = sce_paf_atoi(value);
		if (val != 1 && val != 2 && val != 10 && val != 11)
			return NP_FMS_ERR_BAD_RESPONSE;
		s_fmsXmlState.currentSettingType = val;
	}

	if (event == NP_XML_EVENT_TEXT && depth == 1 && index == 0) {
		if (name == NULL)
			return NP_FMS_ERR_BAD_RESPONSE;
		val = sce_paf_atoi(name);
		if (val != 0 && val != 1 && val != 10 && val != 20 && val != 99)
			return NP_FMS_ERR_BAD_RESPONSE;
		switch (s_fmsXmlState.currentSettingType) {
		case 1:
			s_fmsXmlState.settingOut->type2Val = val;
			break;
		case 2:
			s_fmsXmlState.settingOut->type1Val = val;
			break;
		case 10:
			s_fmsXmlState.settingOut->type10Val = val;
			break;
		case 11:
			s_fmsXmlState.settingOut->type11Val = val;
			break;
		default:
			return val;
		}
		s_fmsXmlState.currentSettingType = 0;
		s_fmsXmlState.parsedFlags |= 2u;
	} else if (event == NP_XML_EVENT_END && depth == 0 && index == 0) {
		if ((s_fmsXmlState.parsedFlags & 1u) != 0 &&
		    (s_fmsXmlState.parsedFlags & 2u) != 0) {
			s_fmsXmlState.currentSettingType = 0;
			s_fmsXmlState.parsedFlags |= 4u;
		} else {
			return NP_FMS_ERR_BAD_RESPONSE;
		}
	}
	return val;
}

static const char *fmsGetNpEnv(void)
{
	return s_fmsNpEnv;
}

static int fmsEnvInit(void)
{
	int ret;

	if (s_fmsEnvLoaded == 1)
		return NP_FMS_ERR_ALREADY_INITIALIZED;

	ret = sceNpCommonGetNpEnviroment(s_fmsNpEnv);
	if (ret >= 0) {
		SceNpCommon_0624AE44(s_fmsSysVer);
		s_fmsEnvLoaded = 1;
	}
	return ret;
}

static void fmsEnvTerm(void)
{
	s_fmsEnvLoaded = 0;
}

static int fmsBuildGetXml(const char *ticket, const NpFplMessageSetting *setting, char *dst,
			  size_t *outLen)
{
	char elemBuf[32];
	char bodyBuf[128];

	sce_paf_memset(bodyBuf, 0, sizeof(bodyBuf));
	sce_paf_memset(elemBuf, 0, sizeof(elemBuf));

	if (dst == NULL || ticket == NULL)
		return NP_FMS_ERR_INVALID_ARGUMENT;

	if ((setting->fieldMask & 1u) != 0) {
		sce_paf_snprintf(elemBuf, sizeof(elemBuf), "<%s %s=\"%s\"/>", "setting", "type",
				 "1");
		sce_paf_strncat(bodyBuf, elemBuf, sizeof(elemBuf));
		sce_paf_memset(elemBuf, 0, sizeof(elemBuf));
	}
	if ((setting->fieldMask & 2u) != 0) {
		sce_paf_snprintf(elemBuf, sizeof(elemBuf), "<%s %s=\"%s\"/>", "setting", "type",
				 "2");
		sce_paf_strncat(bodyBuf, elemBuf, sizeof(elemBuf));
		sce_paf_memset(elemBuf, 0, sizeof(elemBuf));
	}
	if ((setting->fieldMask & 4u) != 0) {
		sce_paf_snprintf(elemBuf, sizeof(elemBuf), "<%s %s=\"%s\"/>", "setting", "type",
				 "10");
		sce_paf_strncat(bodyBuf, elemBuf, sizeof(elemBuf));
		sce_paf_memset(elemBuf, 0, sizeof(elemBuf));
	}
	if ((setting->fieldMask & 8u) != 0) {
		sce_paf_snprintf(elemBuf, sizeof(elemBuf), "<%s %s=\"%s\"/>", "setting", "type",
				 "11");
		sce_paf_strncat(bodyBuf, elemBuf, sizeof(elemBuf));
		sce_paf_memset(elemBuf, 0, sizeof(elemBuf));
	}

	sce_paf_snprintf(dst, NP_FPL_XML_REQ_BUF_SIZE,
			 "%s<%s %s=\"%s\" %s=\"%s\"><%s>%s</%s><%s>%s</%s>%s</%s>",
			 "<?xml version=\"1.0\" encoding=\"utf-8\"?>",
			 "message-setting", "platform", "psp2", "sv", s_fmsSysVer,
			 "env", s_fmsNpEnv, "env",
			 "ticket", ticket, "ticket", bodyBuf, "message-setting");
	*outLen = sce_paf_strlen(dst);
	return 0;
}

static int fmsBuildSetXml(const char *ticket, const NpFplMessageSetting *setting, char *dst,
			  size_t *outLen)
{
	char elemBuf[32];
	char bodyBuf[128];

	sce_paf_memset(bodyBuf, 0, sizeof(bodyBuf));
	sce_paf_memset(elemBuf, 0, sizeof(elemBuf));

	if (dst == NULL || ticket == NULL)
		return NP_FMS_ERR_INVALID_ARGUMENT;

	if ((setting->fieldMask & 1u) != 0) {
		sce_paf_snprintf(elemBuf, sizeof(elemBuf), "<%s %s=\"%s\">%d</%s>",
				 "setting", "type", "1", setting->type1Val, "setting");
		sce_paf_strncat(bodyBuf, elemBuf, sizeof(elemBuf));
		sce_paf_memset(elemBuf, 0, sizeof(elemBuf));
	}
	if ((setting->fieldMask & 2u) != 0) {
		sce_paf_snprintf(elemBuf, sizeof(elemBuf), "<%s %s=\"%s\">%d</%s>",
				 "setting", "type", "2", setting->type2Val, "setting");
		sce_paf_strncat(bodyBuf, elemBuf, sizeof(elemBuf));
		sce_paf_memset(elemBuf, 0, sizeof(elemBuf));
	}
	if ((setting->fieldMask & 4u) != 0) {
		sce_paf_snprintf(elemBuf, sizeof(elemBuf), "<%s %s=\"%s\">%d</%s>",
				 "setting", "type", "10", setting->type10Val, "setting");
		sce_paf_strncat(bodyBuf, elemBuf, sizeof(elemBuf));
		sce_paf_memset(elemBuf, 0, sizeof(elemBuf));
	}
	if ((setting->fieldMask & 8u) != 0) {
		sce_paf_snprintf(elemBuf, sizeof(elemBuf), "<%s %s=\"%s\">%d</%s>",
				 "setting", "type", "11", setting->type11Val, "setting");
		sce_paf_strncat(bodyBuf, elemBuf, sizeof(elemBuf));
		sce_paf_memset(elemBuf, 0, sizeof(elemBuf));
	}

	sce_paf_snprintf(dst, NP_FPL_XML_REQ_BUF_SIZE,
			 "%s<%s %s=\"%s\" %s=\"%s\"><%s>%s</%s><%s>%s</%s>%s</%s>",
			 "<?xml version=\"1.0\" encoding=\"utf-8\"?>",
			 "message-setting", "platform", "psp2", "sv", s_fmsSysVer,
			 "env", s_fmsNpEnv, "env",
			 "ticket", ticket, "ticket", bodyBuf, "message-setting");
	*outLen = sce_paf_strlen(dst);
	return 0;
}
