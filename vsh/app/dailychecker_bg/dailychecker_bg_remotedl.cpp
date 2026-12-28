/*
 * dailychecker_bg_remotedl.cpp: SceRemoteDownloadJob and Swordfish REST client
 * (0x8100C490..0x81010E74).
 */
#include "dailychecker_bg.h"
#include <vsh/app/shell/src/download_plugin/src/podl_temp_file.h>

#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include <std/list>
#include <std/vector>
PAF_VECTOR_INLINE_DTOR(const char *)
#include <buffer/buffer.h>
#include <common/string_util.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <kernel/appmgr.h>
#include <kernel/iofilemgr.h>
#include <kernel/threadmgr.h>
#include <http/http.h>
#include <libbase64.h>
#include <libhttp.h>
#include <libsha256.h>
#include <vshbridge.h>
#include <vsh/app/common/src/np/np_community/np_community.h>
#include <vsh/app/shell/src/download_plugin/src/download_service.h>
#include <vsh/app/shell/src/livespace_db/appinfo_sclient_g.h>
#include <vsh/app/store/checkout/checkout_drm.h>
#include <vsh/cdlg/src/npprofile2_dialog/npp2_flbl_json.h>

extern "C" {
int sceAppMgrCheckRifGD(const char *path, void *outInfo);
int sceNpCommonGetNpEnviroment(char *env);
int sceNpAuthInit(void);
int sceNpAuthTerm(void);
int sceNpAuthCreateStartRequest(const void *param);
int sceNpAuthAbortRequest(SceInt32 reqId);
int sceNpAuthGetTicket(SceInt32 reqId, void *buf, SceSize size);
int sceNpManagerGetNpId(SceNpId *npId);
int SceNpManager_B24FC028(SceInt32 *outSignedIn);
int SceNetCtl_E8E8DF18(SceInt32 *outState);
int sceKernelGetOpenPsId(void *outOpenPsId);
int sceNpDrmInstallGetPkgInfo(void *outInfo, const void *buf, SceSize size);
int SceNpCommerce2_D5E21C19(void *res, SceUInt32 index, void *outEntry);
int dcGetCurrentNetworkTick(SceUInt64 *outTick);
}

extern int Bgdl_8113CCF6(const char *url, const char *path, const SceUInt64 *maxSize);
extern int Bgdl_8113D5CC(paf::string *path);
extern int Bgdl_8113D6F8(const char *path, void *buf, SceSize size);
extern int Bgdl_8113D8C2(const char *path, const void *buf, SceSize size,
			 SceUInt32 flags, SceUInt32 mode);

#define SF_API_BASE			"/kamaji/api/swordfish/00_09_000"
#define SF_RESP_BUF_SIZE		0x6000u
#define SF_RESP_MAX_READ		0x5FFFu
#define SF_AUTH_TICKET_SERVICE_ID	"IP9100-NPIA00031_00"
#define SF_AUTH_CLIENT_USER		"ps3downloadclient01"
#define SF_AUTH_CLIENT_PASS		"B:d>+q.$?prw1oyabIu5"
#define SF_USER_AGENT			"Vita-RemoteDl"

#define SF_ERR_ALREADY_INIT		((SceInt32)0x80559B01)
#define SF_ERR_NOT_INIT			((SceInt32)0x80559B02)
#define SF_ERR_BUF_SMALL		((SceInt32)0x80559B03)
#define SF_ERR_RESP_TOO_LARGE		((SceInt32)0x80559B04)
#define SF_ERR_JSON_PARSE		((SceInt32)0x80559B05)
#define SF_ERR_INVALID_ARG		((SceInt32)0x80559B06)
#define SF_ERR_NO_MEMORY		((SceInt32)0x80559B07)
#define SF_ERR_HTTP_STATUS		((SceInt32)0x80559B08)
#define SF_ERR_BAD_CONTEXT		((SceInt32)0x80559B09)
#define SF_ERR_ABORTED			((SceInt32)0x80559B0A)

#define SF_HTTP_ERR_CHUNK_ENC		((SceInt32)0x80431072)
#define SF_HTTP_ERR_NO_CONTENT_LENGTH	((SceInt32)0x80431071)
#define NP_ERR_ALREADY_EXISTS		((SceInt32)0x80558355)
#define BGDL_ERR_NO_FREE_SPACE		((SceInt32)0x80103A01)
#define HTTP_ERR_NOT_FOUND		((SceInt32)0x80AF50B4)

#define RD_TEMP_RIF_PATH		"ur0:temp/podl/rif.tmp"
#define RD_TEMP_ICON_PATH		"ur0:temp/podl/icon.tmp"

enum SfNotifStatus {
	SF_STATUS_UNKNOWN = 0,
	SF_STATUS_NOT_STARTED = 1,
	SF_STATUS_STARTED = 2,
	SF_STATUS_STOPPED = 3,
	SF_STATUS_PAUSED = 4,
	SF_STATUS_WAIT_FOR_DL = 5,
	SF_STATUS_COMPLETED = 6,
	SF_STATUS_USER_CANCELLED = 7
};

struct SfAllocator {
	void *(*allocFn)(SceSize size, void *user);
	void (*freeFn)(void *ptr, void *user);
	void *user;
};

struct SfRequestCtx {
	SfRequestCtx *self;
	SceInt32 connId;
	SceInt32 reqId;
	SceInt32 aborted;
};

struct SfErrorHeader {
	SceInt32 statusCode;
	char *messageKey;
	char *details;
	SceUInt32 reserved;
};
typedef char SfErrorHeaderSize[sizeof(SfErrorHeader) == 0x10 ? 1 : -1];

enum SfHeaderResponse {
	SF_LOGIN_RESPONSE,
	SF_LOGOUT_RESPONSE,
	SF_UPDATE_STATUS_RESPONSE,
	SF_DELETE_NOTIFICATION_RESPONSE
};

struct SfAccountNotif {
	char acctId[64];
	SceUInt32 reserved;
	SceUInt32 count;
};
typedef char SfAccountNotifSize[sizeof(SfAccountNotif) == 72 ? 1 : -1];

struct SfPollResponse {
	SfErrorHeader header;
	SceUInt8 notificationsEnabled;
	SceUInt8 reserved[3];
	SceInt32 notificationType;
	SceInt32 start;
	SceInt32 totalResults;
	SceInt32 pollingInterval;
	SfAccountNotif *notifications;
	SceUInt32 count;
};
typedef char SfPollResponseSize[sizeof(SfPollResponse) == 44 ? 1 : -1];

struct SfDlNotifItem {
	char contentId[64];
	char createdTime[32];
	SceInt32 downloadOrder;
	SceInt32 notificationId;
	SceInt32 notificationType;
	char skuId[64];
	SceInt32 status;
};
typedef char SfDlNotifItemSize[sizeof(SfDlNotifItem) == 176 ? 1 : -1];

struct SfDlListResponse {
	SfErrorHeader header;
	SceInt32 start;
	SceInt32 totalResults;
	SfDlNotifItem *notifications;
	SceUInt32 count;
};
typedef char SfDlListResponseSize[sizeof(SfDlListResponse) == 32 ? 1 : -1];

struct SfStatusUpdateItem {
	SceInt32 notificationId;
	SceInt32 status;
	SceInt32 reasonCode;
};

struct SfStatusUpdateList {
	const SfStatusUpdateItem *items;
	SceUInt32 count;
};

struct SfQueryParam {
	SceInt32 maxCount;
	SceInt32 start;
	SceInt32 size;
	SceInt32 reserved;
};

struct SfClientState {
	bool initialized;
	bool sessionOpen;
	SfPollResponse *lastPoll;
	SfDlListResponse *lastList;
	SfRequestCtx *activeReq;
	SceUInt32 consumedCount;
};

struct SfNpTicketState {
	SceInt32 result;
	paf::common::SharedPtr<paf::MallocBuffer> ticketBuf;
	paf::thread::Mutex mutex;
	paf::thread::Cond cond;
	SceInt32 reqId;

	SfNpTicketState()
		: result(0),
		  ticketBuf(),
		  mutex("SceRemoteDownloadGetNpTicket", 0),
		  cond(mutex, "SceRemoteDownloadGetNpTicket", 0),
		  reqId(-1)
	{
		sceNpAuthInit();
	}

	~SfNpTicketState()
	{
		sceNpAuthTerm();
	}
};

struct SfNpLookupState {
	bool initialized;
	SceInt32 reqId;
};

struct SfStatusFileState {
	bool disabled;
	struct {
		SceUInt64 lastTick;
		SceInt32 pendingCount;
		SceInt32 pollingInterval;
	} data;
};

struct RdStatusGuard {
	explicit RdStatusGuard(bool reset);
	~RdStatusGuard();

	int Save(int pendingCount, int pollingInterval);
	int GetPendingCount() const;
	int SetDisabled();
};

static SfClientState *s_sfClient;
static SfNpTicketState *s_sfTicket;
static SfNpLookupState *s_sfLookup;
static SfStatusFileState *s_sfStatus;

static SceInt32 s_sfInit;
static SceInt32 s_sfHttpTpl;
static char *s_sfRespBuf;
static SceUInt32 s_sfRespLen;
static SceInt32 s_sfHttpStatus;
static SceInt32 s_sfJsonErr;
static SceUID s_sfMutex;
static SfAllocator s_sfAlloc;
static char s_sfHost[64];

static void *sfDefaultAlloc(SceSize size, void *user)
{
	(void)user;
	return sce_paf_malloc(size);
}

static void sfDefaultFree(void *ptr, void *user)
{
	(void)user;
	sce_paf_free(ptr);
}

__attribute__((noinline)) static void sfSetAllocator(const SfAllocator *alloc)
{
	s_sfAlloc.allocFn = alloc->allocFn;
	s_sfAlloc.freeFn = alloc->freeFn;
	s_sfAlloc.user = alloc->user;
}

static void *sfAlloc(SceSize size)
{
	return s_sfAlloc.allocFn(size, s_sfAlloc.user);
}

static void sfFree(void *ptr)
{
	s_sfAlloc.freeFn(ptr, s_sfAlloc.user);
}

static int sfMutexInit(void)
{
	SceUID id = sceKernelCreateMutex("SceNpRemoteDl", 2u, 0, NULL);
	if (id >= 0) {
		s_sfMutex = id;
		return 0;
	}
	return id;
}

static void sfMutexTerm(void)
{
	if (s_sfMutex > 0)
		sceKernelDeleteMutex(s_sfMutex);
	s_sfMutex = 0;
}

static void sfLock(void)
{
	sceKernelLockMutex(s_sfMutex, 1, NULL);
}

static void sfUnlock(void)
{
	sceKernelUnlockMutex(s_sfMutex, 1);
}

static int sfCookieCallback(void)
{
	return 0;
}

static int sfAuthCallback(int tplId, SceHttpAuthType authType, const char *realm,
			  char *username, char *password, SceBool needEntity,
			  SceUChar8 **entityBody, SceSize *entitySize,
			  SceBool *save, void *userArg)
{
	(void)tplId;
	(void)realm;
	(void)needEntity;
	(void)entityBody;
	(void)entitySize;
	(void)userArg;
	if (authType != 0) {
		char path[128];
		sceClibMemset(path, 0, sizeof(path));
		sceClibSnprintf(path, sizeof(path), "%s%s", SF_API_BASE, "/notification/download");
		if (username != NULL)
			sceClibStrncpy(username, SF_AUTH_CLIENT_USER, 0x100u);
		if (password != NULL)
			sceClibStrncpy(password, SF_AUTH_CLIENT_PASS, 0x100u);
		if (save != NULL)
			*save = 0;
		return 0;
	}
	return -1;
}

static const char *sfStatusToString(int status)
{
	switch (status) {
	case SF_STATUS_NOT_STARTED:    return "notstarted";
	case SF_STATUS_STARTED:        return "started";
	case SF_STATUS_STOPPED:        return "stopped";
	case SF_STATUS_PAUSED:         return "paused";
	case SF_STATUS_WAIT_FOR_DL:    return "waitfordownload";
	case SF_STATUS_COMPLETED:      return "completed";
	case SF_STATUS_USER_CANCELLED: return "usercancelled";
	default:                       return "";
	}
}

static int sfStringToStatus(const char *str)
{
	if (str == NULL)
		return SF_STATUS_UNKNOWN;
	if (sceClibStrncmp(str, "notstarted", sceClibStrnlen("notstarted", 0x7FFFFFFFu)) == 0)
		return SF_STATUS_NOT_STARTED;
	if (sceClibStrncmp(str, "started", sceClibStrnlen("started", 0x7FFFFFFFu)) == 0)
		return SF_STATUS_STARTED;
	if (sceClibStrncmp(str, "stopped", sceClibStrnlen("stopped", 0x7FFFFFFFu)) == 0)
		return SF_STATUS_STOPPED;
	if (sceClibStrncmp(str, "paused", sceClibStrnlen("paused", 0x7FFFFFFFu)) == 0)
		return SF_STATUS_PAUSED;
	if (sceClibStrncmp(str, "waitfordownload", sceClibStrnlen("waitfordownload", 0x7FFFFFFFu)) == 0)
		return SF_STATUS_WAIT_FOR_DL;
	if (sceClibStrncmp(str, "completed", sceClibStrnlen("completed", 0x7FFFFFFFu)) == 0)
		return SF_STATUS_COMPLETED;
	if (sceClibStrncmp(str, "usercancelled", sceClibStrnlen("usercancelled", 0x7FFFFFFFu)) == 0)
		return SF_STATUS_USER_CANCELLED;
	return SF_STATUS_UNKNOWN;
}

template<SfHeaderResponse Response>
static void sfFreeErrorHeader(SfErrorHeader *hdr)
{
	if (hdr == NULL)
		return;
	if (hdr->messageKey != NULL) {
		s_sfAlloc.freeFn(hdr->messageKey, s_sfAlloc.user);
		hdr->messageKey = NULL;
	}
	if (hdr->details != NULL) {
		s_sfAlloc.freeFn(hdr->details, s_sfAlloc.user);
		hdr->details = NULL;
	}
}

static void sfFreePollResponse(SfPollResponse *resp)
{
	if (resp == NULL)
		return;
	if (resp->header.messageKey != NULL) {
		sfFree(resp->header.messageKey);
		resp->header.messageKey = NULL;
	}
	if (resp->header.details != NULL) {
		sfFree(resp->header.details);
		resp->header.details = NULL;
	}
	if (resp->notifications != NULL) {
		sfFree(resp->notifications);
		resp->notifications = NULL;
	}
}

static void sfFreeListResponse(SfDlListResponse *resp)
{
	if (resp == NULL)
		return;
	if (resp->header.messageKey != NULL) {
		sfFree(resp->header.messageKey);
		resp->header.messageKey = NULL;
	}
	if (resp->header.details != NULL) {
		sfFree(resp->header.details);
		resp->header.details = NULL;
	}
	if (resp->notifications != NULL) {
		sfFree(resp->notifications);
		resp->notifications = NULL;
	}
}

static int sfInitHost(void)
{
	char env[16];
	sceClibMemset(env, 0, sizeof(env));
	int ret = sceNpCommonGetNpEnviroment(env);
	if (ret >= 0) {
		sceClibMemset(s_sfHost, 0, sizeof(s_sfHost));
		if (sceClibStrncmp(env, "d1-np", sceClibStrnlen("d1-np", 0x7FFFFFFFu)) == 0) {
			sceClibStrncpy(s_sfHost,
				       "d1-np.swordfish.store.sonyentertainmentnetwork.com", 0x3Fu);
		} else if (sceClibStrncmp(env, "e1-np", sceClibStrnlen("e1-np", 0x7FFFFFFFu)) == 0) {
			sceClibStrncpy(s_sfHost,
				       "sf.e1-np.sonyentertainmentnetwork.com", 0x3Fu);
		} else if (sceClibStrncmp(env, "mgmt", sceClibStrnlen("mgmt", 0x7FFFFFFFu)) == 0) {
			sceClibStrncpy(s_sfHost,
				       "sf.mgmt.sonyentertainmentnetwork.com", 0x3Fu);
		} else if (sceClibStrncmp(env, "np", sceClibStrnlen("np", 0x7FFFFFFFu)) == 0) {
			sceClibStrncpy(s_sfHost,
				       "sf.prod.sonyentertainmentnetwork.com", 0x3Fu);
		} else {
			sceClibSnprintf(s_sfHost, 0x3Fu,
					"sf.%s.sonyentertainmentnetwork.com", env);
		}
	}
	return ret;
}

static int sfHttpInit(const SfAllocator *alloc)
{
	if (s_sfInit != 0)
		return SF_ERR_ALREADY_INIT;
	if (alloc == NULL)
		return SF_ERR_INVALID_ARG;

	sfSetAllocator(alloc);
	int ret = sfInitHost();
	if (ret < 0)
		return ret;

	s_sfRespBuf = static_cast<char *>(sfAlloc(SF_RESP_BUF_SIZE));
	if (s_sfRespBuf == NULL)
		return SF_ERR_NO_MEMORY;
	sceClibMemset(s_sfRespBuf, 0, SF_RESP_BUF_SIZE);

	SceInt32 tpl = sceHttpCreateTemplate(SF_USER_AGENT, 2, 1);
	ret = tpl;
	if (tpl >= 0) {
		s_sfHttpTpl = tpl;
		ret = sceHttpSetCookieEnabled(tpl, 1);
		if (ret >= 0) {
			ret = sceHttpSetCookieSendCallback(s_sfHttpTpl,
							   reinterpret_cast<SceHttpCookieSendCallback>(sfCookieCallback),
							   NULL);
			if (ret >= 0) {
				ret = sceHttpSetAuthInfoCallback(s_sfHttpTpl,
								 reinterpret_cast<SceHttpAuthInfoCallback>(sfAuthCallback),
								 NULL);
				if (ret >= 0) {
					ret = sfMutexInit();
					if (ret >= 0) {
						s_sfInit = 1;
						return ret;
					}
				}
			}
		}
	}
	if (s_sfHttpTpl > 0) {
		sceHttpDeleteTemplate(s_sfHttpTpl);
		s_sfHttpTpl = 0;
	}
	if (s_sfRespBuf != NULL) {
		sfFree(s_sfRespBuf);
		s_sfRespBuf = NULL;
	}
	return ret;
}

static int sfHttpTerm(void)
{
	if (s_sfInit == 0)
		return SF_ERR_NOT_INIT;
	sfMutexTerm();
	sceHttpSetCookieSendCallback(s_sfHttpTpl, NULL, NULL);
	int ret = sceHttpCookieFlush();
	if (s_sfHttpTpl > 0) {
		sceHttpDeleteTemplate(s_sfHttpTpl);
		s_sfHttpTpl = 0;
	}
	if (s_sfRespBuf != NULL) {
		sfFree(s_sfRespBuf);
		s_sfRespBuf = NULL;
	}
	s_sfInit = 0;
	return ret;
}

static int sfCreateRequest(SfRequestCtx **outCtx)
{
	SfRequestCtx *ctx = static_cast<SfRequestCtx *>(sfAlloc(sizeof(SfRequestCtx)));
	if (ctx == NULL)
		return SF_ERR_NO_MEMORY;
	sceClibMemset(ctx, 0, sizeof(*ctx));
	ctx->self = ctx;
	if (outCtx != NULL)
		*outCtx = ctx;
	return 0;
}

static int sfDestroyRequest(SfRequestCtx *ctx)
{
	if (ctx == NULL || ctx->self != ctx)
		return SF_ERR_BAD_CONTEXT;
	sfFree(ctx);
	return 0;
}

static int sfAbortRequest(SfRequestCtx *ctx)
{
	if (ctx == NULL || ctx->self != ctx)
		return SF_ERR_BAD_CONTEXT;
	int ret = 0;
	sfLock();
	SceInt32 reqId = ctx->reqId;
	ctx->aborted = 1;
	if (reqId > 0)
		ret = sceHttpAbortRequest(reqId);
	sfUnlock();
	return ret;
}

static int sfPerformHttp(SfRequestCtx *ctx, const char *url, int method,
			 const void *body, SceSize bodyLen)
{
	SceUInt64 contentLength = 0;
	bool hasLen = true;
	int ret = sceHttpCreateConnectionWithURL(s_sfHttpTpl, url, 0);
	if (ret >= 0) {
		ctx->connId = ret;
		SceUInt64 sendLen = (body != NULL && bodyLen != 0) ? bodyLen : 0;
		ret = sceHttpCreateRequestWithURL(ctx->connId, method, url, sendLen);
		if (ret >= 0) {
			sfLock();
			ctx->reqId = ret;
			if (ctx->aborted != 0) {
				sfUnlock();
				ret = SF_ERR_ABORTED;
			} else {
				sfUnlock();
				if (body != NULL && bodyLen != 0) {
					ret = sceHttpAddRequestHeader(ctx->reqId, "Content-Type",
								      "application/json", 0);
				}
				if (ret >= 0) {
					sfLock();
					if (ctx->aborted != 0) {
						sfUnlock();
						ret = SF_ERR_ABORTED;
					} else {
						sfUnlock();
						sceHttpSendRequest(ctx->reqId, body, bodyLen);
						ret = sceHttpGetStatusCode(ctx->reqId,
									   &s_sfHttpStatus);
						if (ret >= 0) {
							ret = sceHttpGetResponseContentLength(
								ctx->reqId, &contentLength);
							if (ret < 0) {
								if (ret == SF_HTTP_ERR_CHUNK_ENC ||
								    ret == SF_HTTP_ERR_NO_CONTENT_LENGTH) {
									hasLen = false;
									ret = 0;
								}
							}
							if (ret >= 0) {
								sfLock();
								if (ctx->aborted != 0) {
									sfUnlock();
									ret = SF_ERR_ABORTED;
								} else {
									sfUnlock();
									s_sfRespLen = 0;
									while (!hasLen ||
									       s_sfRespLen < contentLength) {
										if (s_sfRespLen >= SF_RESP_MAX_READ) {
											ret = SF_ERR_RESP_TOO_LARGE;
											break;
										}
										int n = sceHttpReadData(
											ctx->reqId,
											s_sfRespBuf + s_sfRespLen,
											SF_RESP_MAX_READ - s_sfRespLen);
										if (n < 0) {
											ret = n;
											break;
										}
										if (n == 0) {
											ret = 0;
											break;
										}
										s_sfRespLen += (SceUInt32)n;
										s_sfRespBuf[s_sfRespLen] = '\0';
									}
								}
							}
						}
					}
				}
			}
		}
	}
	sfLock();
	if (ctx->reqId > 0) {
		sceHttpDeleteRequest(ctx->reqId);
		ctx->reqId = 0;
	}
	if (ctx->connId > 0) {
		sceHttpDeleteConnection(ctx->connId);
		ctx->connId = 0;
	}
	sfUnlock();
	return ret;
}

static int sfFormatDuid(char *out, SceSize outSize)
{
	SceUInt8 psid[16];
	sceClibMemset(psid, 0, sizeof(psid));
	int ret = sceKernelGetOpenPsId(psid);
	if (ret >= 0) {
		for (int i = 0; i < 16; ++i)
			sceClibSnprintf(out + i * 2, 3u, "%02x", psid[i]);
		sceClibSnprintf(out + 32, outSize - 32, "%016llx%016llx", 0ULL, 0ULL);
		if (ret >= (int)outSize)
			ret = SF_ERR_BUF_SMALL;
	}
	return ret;
}

static int sfInitNpTicket(void)
{
	if (s_sfTicket == NULL)
		s_sfTicket = new SfNpTicketState;
	return 0;
}

static void sfTermNpTicket(void)
{
	SfNpTicketState *st = s_sfTicket;
	if (st != NULL) {
		delete st;
		s_sfTicket = NULL;
	}
}

static const void *sfGetNpTicketAddr(void)
{
	if (s_sfTicket != NULL && s_sfTicket->ticketBuf.get() != NULL)
		return s_sfTicket->ticketBuf->GetAddr();
	return NULL;
}

static SceSize sfGetNpTicketSize(void)
{
	if (s_sfTicket != NULL && s_sfTicket->ticketBuf.get() != NULL)
		return s_sfTicket->ticketBuf->GetSize();
	return 0;
}

static int sfDownloadNpTicket(SceInt32 reqId, SceInt32 size)
{
	SfNpTicketState *st = s_sfTicket;
	st->ticketBuf = paf::MallocBuffer::Allocate(static_cast<size_t>(size));
	if (st->ticketBuf.get() == NULL)
		return DAILYCHECKER_ERROR_NO_MEMORY;
	int r = sceNpAuthGetTicket(reqId, st->ticketBuf->GetAddr(), static_cast<SceSize>(size));
	return (r >= 0) ? 0 : r;
}

static int sfTicketCallback(SceInt32 reqId, SceInt32 result)
{
	SfNpTicketState *st = s_sfTicket;
	if (st == NULL)
		return 1;
	if (result > 0)
		result = sfDownloadNpTicket(reqId, result);
	st->result = result;
	st->cond.NotifyAll();
	return 1;
}

static int sfFetchNpTicket(void)
{
	SfNpTicketState *st = s_sfTicket;
	if (st == NULL)
		return DAILYCHECKER_ERROR_RD_NOT_INIT;

	struct {
		SceSize size;
		SceInt32 version;
		SceUInt32 options;
		const char *serviceId;
		const void *cookie;
		SceSize cookieSize;
		const char *entitlementId;
		SceUInt32 consumedCount;
		int (*callback)(SceInt32, SceInt32);
		void *arg;
	} param;
	sceClibMemset(&param, 0, sizeof(param));
	param.size = 36;
	param.version = 4;
	param.serviceId = SF_AUTH_TICKET_SERVICE_ID;
	param.callback = sfTicketCallback;

	st->mutex.Lock();
	SceInt32 reqId = sceNpAuthCreateStartRequest(&param);
	if (reqId >= 0) {
		st->reqId = reqId;
		st->cond.Wait(0);
		st->mutex.Unlock();
		st->reqId = -1;
		return st->result;
	}
	st->mutex.Unlock();
	return reqId;
}

static void sfAbortNpTicket(void)
{
	if (s_sfTicket != NULL && s_sfTicket->reqId != -1)
		sceNpAuthAbortRequest(s_sfTicket->reqId);
}

static int sfGetHashedAccountId(paf::string *outHash)
{
	SceUInt64 acctId = dcGetAccountId(false);
	size_t saltLen = sce_paf_strlen("co4l3sc3");
	char buf[64];
	sce_paf_snprintf(buf, saltLen + 22, "%lluco4l3sc3", acctId);
	SceUInt8 digest[32];
	int ret = sceSha256Digest(buf, sce_paf_strlen(buf), digest);
	if (ret >= 0) {
		paf::string hex = paf::common::string_util::ToString(digest, sizeof(digest));
		*outHash = hex;
		return 0;
	}
	return ret;
}

static int sfParseErrorHeader(const npp2::FlblJsonValue *root, SfErrorHeader *dst)
{
	if (root == NULL || dst == NULL)
		return SF_ERR_INVALID_ARG;
	sceClibMemset(dst, 0, sizeof(*dst));

	const npp2::FlblJsonValue &statusValue = (*root)["header"]["status_code"];
	paf::string statusCode;
	if (statusValue.m_type == npp2::FlblJsonValue::TYPE_STRING)
		statusCode.assign(*statusValue.m_value.strVal);
	dst->statusCode = static_cast<SceInt32>(sce_paf_strtol(statusCode.c_str(), NULL, 16));

	const npp2::FlblJsonValue &keyValue = (*root)["header"]["message_key"];
	paf::string messageKey;
	if (keyValue.m_type == npp2::FlblJsonValue::TYPE_STRING)
		messageKey.assign(*keyValue.m_value.strVal);
	if (!messageKey.empty()) {
		size_t len = messageKey.size();
		dst->messageKey = static_cast<char *>(sfAlloc(len + 1));
		if (dst->messageKey == NULL)
			return SF_ERR_NO_MEMORY;
		sceClibMemset(dst->messageKey, 0, len + 1);
		sceClibStrncpy(dst->messageKey, messageKey.c_str(), len);
	}

	const npp2::FlblJsonValue &detailsValue = (*root)["header"]["details"];
	paf::string details;
	if (detailsValue.m_type == npp2::FlblJsonValue::TYPE_STRING)
		details.assign(*detailsValue.m_value.strVal);
	if (!details.empty()) {
		size_t len = details.size();
		dst->details = static_cast<char *>(sfAlloc(len + 1));
		if (dst->details == NULL)
			return SF_ERR_NO_MEMORY;
		sceClibMemset(dst->details, 0, len + 1);
		sceClibStrncpy(dst->details, details.c_str(), len);
	}
	return 0;
}

static const npp2::FlblJsonValue &sfGetArrayElement(const npp2::FlblJsonValue &array, size_t index)
{
	return array[index];
}

static int sfParsePollBody(const npp2::FlblJsonValue &root, SfPollResponse *resp)
{
	if (resp == NULL)
		return SF_ERR_INVALID_ARG;
	const npp2::FlblJsonValue &enabled = root["data"]["notificationsEnabled"];
	resp->notificationsEnabled =
		(enabled.m_type == npp2::FlblJsonValue::TYPE_BOOL) ? enabled.m_value.boolVal : 0;
	const npp2::FlblJsonValue &interval = root["data"]["pollingInterval"];
	resp->pollingInterval = (interval.m_type == npp2::FlblJsonValue::TYPE_UINT64)
					? static_cast<SceInt32>(interval.m_value.uintVal)
					: 0;
	npp2::FlblJsonValue first = sfGetArrayElement(root["data"]["results"], 0);
	const npp2::FlblJsonValue &typeVal = first["notificationType"];
	paf::string typeStr;
	if (typeVal.m_type == npp2::FlblJsonValue::TYPE_STRING && typeVal.m_value.strVal != NULL)
		typeStr = *typeVal.m_value.strVal;
	if (!typeStr.empty()) {
		resp->notificationType =
			(sceClibStrncmp(typeStr.c_str(), "download", typeStr.size()) == 0) ? 1 : 2;
	}
	const npp2::FlblJsonValue &startVal = first["start"];
	resp->start = (startVal.m_type == npp2::FlblJsonValue::TYPE_INT64)
			      ? static_cast<SceInt32>(startVal.m_value.intVal)
			      : 0;
	const npp2::FlblJsonValue &totalVal = first["totalResults"];
	resp->totalResults = (totalVal.m_type == npp2::FlblJsonValue::TYPE_UINT64)
				     ? static_cast<SceInt32>(totalVal.m_value.uintVal)
				     : 0;
	const npp2::FlblJsonValue &listVal = first["notifications"];
	npp2::FlblJsonValue::List items;
	if (listVal.m_type == npp2::FlblJsonValue::TYPE_LIST && listVal.m_value.listVal != NULL)
		items = *listVal.m_value.listVal;
	size_t byteSize = items.size() * sizeof(SfAccountNotif);
	resp->notifications = static_cast<SfAccountNotif *>(sfAlloc(byteSize));
	if (resp->notifications == NULL)
		return SF_ERR_NO_MEMORY;
	sceClibMemset(resp->notifications, 0, byteSize);
	SceUInt32 idx = 0;
	for (npp2::FlblJsonValue::List::iterator it = items.begin(); it != items.end();
	     ++it, ++idx) {
		npp2::FlblJsonValue item(*it);
		const npp2::FlblJsonValue &acctVal = item["acctId"];
		if (acctVal.m_type == npp2::FlblJsonValue::TYPE_STRING &&
		    acctVal.m_value.strVal != NULL) {
			sceClibStrncpy(resp->notifications[idx].acctId,
				       acctVal.m_value.strVal->c_str(), 0x40u);
		}
		const npp2::FlblJsonValue &cntVal = item["count"];
		resp->notifications[idx].count =
			(cntVal.m_type == npp2::FlblJsonValue::TYPE_UINT64)
				? static_cast<SceUInt32>(cntVal.m_value.uintVal)
				: 0;
	}
	resp->count = static_cast<SceUInt32>(items.size());
	return 0;
}

static int sfParsePollResponse(const char *buf, SceUInt32 len, SfPollResponse *resp)
{
	npp2::FlblJsonValue json;
	int ret = json.Parse(buf, len);
	if (ret != 0) {
		s_sfJsonErr = ret;
		ret = SF_ERR_JSON_PARSE;
	} else {
		sceClibMemset(resp, 0, sizeof(*resp));
		ret = sfParseErrorHeader(&json, &resp->header);
		if (ret >= 0 && resp->header.statusCode == 0)
			ret = sfParsePollBody(json, resp);
	}
	json.SetType(npp2::FlblJsonValue::TYPE_NULL);
	return ret;
}

static int sfParseListBody(const npp2::FlblJsonValue &root, SfDlListResponse *resp)
{
	if (resp == NULL)
		return SF_ERR_INVALID_ARG;
	const npp2::FlblJsonValue &startVal = root["data"]["start"];
	resp->start = (startVal.m_type == npp2::FlblJsonValue::TYPE_UINT64)
			      ? static_cast<SceInt32>(startVal.m_value.uintVal)
			      : 0;
	const npp2::FlblJsonValue &totalVal = root["data"]["totalResults"];
	resp->totalResults = (totalVal.m_type == npp2::FlblJsonValue::TYPE_UINT64)
				     ? static_cast<SceInt32>(totalVal.m_value.uintVal)
				     : 0;
	const npp2::FlblJsonValue &listVal = root["data"]["notifications"];
	npp2::FlblJsonValue::List items;
	if (listVal.m_type == npp2::FlblJsonValue::TYPE_LIST && listVal.m_value.listVal != NULL)
		items = *listVal.m_value.listVal;
	if (items.size() != 0) {
		size_t byteSize = items.size() * sizeof(SfDlNotifItem);
		resp->notifications = static_cast<SfDlNotifItem *>(sfAlloc(byteSize));
		if (resp->notifications == NULL)
			return SF_ERR_NO_MEMORY;
		sceClibMemset(resp->notifications, 0, byteSize);
		SceUInt32 idx = 0;
		for (npp2::FlblJsonValue::List::iterator it = items.begin(); it != items.end();
		     ++it, ++idx) {
			npp2::FlblJsonValue item(*it);
			SfDlNotifItem &dst = resp->notifications[idx];
			const npp2::FlblJsonValue &cidVal = item["contentId"];
			if (cidVal.m_type == npp2::FlblJsonValue::TYPE_STRING &&
			    cidVal.m_value.strVal != NULL) {
				sceClibStrncpy(dst.contentId, cidVal.m_value.strVal->c_str(),
					       0x40u);
			}
			const npp2::FlblJsonValue &ctVal = item["createdTime"];
			if (ctVal.m_type == npp2::FlblJsonValue::TYPE_STRING &&
			    ctVal.m_value.strVal != NULL) {
				sceClibStrncpy(dst.createdTime, ctVal.m_value.strVal->c_str(),
					       0x20u);
			}
			const npp2::FlblJsonValue &ordVal = item["downloadOrder"];
			dst.downloadOrder = (ordVal.m_type == npp2::FlblJsonValue::TYPE_UINT64)
						    ? static_cast<SceInt32>(ordVal.m_value.uintVal)
						    : 0;
			const npp2::FlblJsonValue &nidVal = item["notificationId"];
			dst.notificationId = (nidVal.m_type == npp2::FlblJsonValue::TYPE_UINT64)
						     ? static_cast<SceInt32>(nidVal.m_value.uintVal)
						     : 0;
			const npp2::FlblJsonValue &ntVal = item["notificationType"];
			paf::string ntStr;
			if (ntVal.m_type == npp2::FlblJsonValue::TYPE_STRING &&
			    ntVal.m_value.strVal != NULL) {
				ntStr = *ntVal.m_value.strVal;
			}
			if (!ntStr.empty()) {
				dst.notificationType =
					(sceClibStrncmp(ntStr.c_str(), "download",
							sceClibStrnlen("download", 0x7FFFFFFFu)) == 0)
						? 1
						: 2;
			}
			const npp2::FlblJsonValue &skuVal = item["skuId"];
			if (skuVal.m_type == npp2::FlblJsonValue::TYPE_STRING &&
			    skuVal.m_value.strVal != NULL) {
				sceClibStrncpy(dst.skuId, skuVal.m_value.strVal->c_str(), 0x40u);
			}
			const npp2::FlblJsonValue &stVal = item["status"];
			paf::string stStr;
			if (stVal.m_type == npp2::FlblJsonValue::TYPE_STRING &&
			    stVal.m_value.strVal != NULL) {
				stStr = *stVal.m_value.strVal;
			}
			if (!stStr.empty())
				dst.status = sfStringToStatus(stStr.c_str());
		}
		resp->count = static_cast<SceUInt32>(items.size());
	}
	return 0;
}

static int sfParseListResponse(const char *buf, SceUInt32 len, SfDlListResponse *resp)
{
	npp2::FlblJsonValue json;
	int ret = json.Parse(buf, len);
	if (ret != 0) {
		s_sfJsonErr = ret;
		ret = SF_ERR_JSON_PARSE;
	} else {
		sceClibMemset(resp, 0, sizeof(*resp));
		ret = sfParseErrorHeader(&json, &resp->header);
		if (ret >= 0 && resp->header.statusCode == 0)
			ret = sfParseListBody(json, resp);
	}
	json.SetType(npp2::FlblJsonValue::TYPE_NULL);
	return ret;
}

template<SfHeaderResponse Response>
static int sfParseErrorResponse(const char *buf, SceUInt32 len, SfErrorHeader *hdr)
{
	npp2::FlblJsonValue json;
	int ret = json.Parse(buf, len);
	if (ret != 0) {
		s_sfJsonErr = ret;
		ret = SF_ERR_JSON_PARSE;
	} else {
		sceClibMemset(hdr, 0, sizeof(*hdr));
		ret = sfParseErrorHeader(&json, hdr);
	}
	json.SetType(npp2::FlblJsonValue::TYPE_NULL);
	return ret;
}

static int sfPollNotifications(SfRequestCtx *ctx, const SfQueryParam *query,
			       SfPollResponse **outResp)
{
	if (s_sfInit == 0)
		return SF_ERR_NOT_INIT;
	if (ctx == NULL || ctx->self != ctx)
		return SF_ERR_BAD_CONTEXT;

	char duid[0x41];
	sceClibMemset(duid, 0, sizeof(duid));
	int ret = sfFormatDuid(duid, sizeof(duid));
	SfPollResponse *resp = NULL;
	if (ret >= 0) {
		char url[0x100];
		sceClibMemset(url, 0, sizeof(url));
		int pos = sceClibSnprintf(url, 0xFFu, "%s://%s%s%s?duid=%s&status=%s",
					  "https", s_sfHost, SF_API_BASE,
					  "/notification/download", duid,
					  sfStatusToString(SF_STATUS_NOT_STARTED));
		ret = pos;
		if (ret >= 0 && query != NULL) {
			if (query->maxCount != 0) {
				int n = sceClibSnprintf(url + pos, 256 - pos, "&maxCount=%d",
							query->maxCount);
				if (n < 0)
					ret = n;
				else
					pos += n;
			}
			if (ret >= 0 && query->start != 0) {
				int n = sceClibSnprintf(url + pos, 256 - pos, "&start=%d",
							query->start);
				if (n < 0)
					ret = n;
				else
					pos += n;
			}
			if (ret >= 0 && query->size != 0) {
				int n = sceClibSnprintf(url + pos, 256 - pos, "&size=%d",
							query->size);
				if (n < 0)
					ret = n;
			}
		}
		if (ret >= 0) {
			ret = sfPerformHttp(ctx, url, 0, NULL, 0);
			if (ret >= 0 && outResp != NULL) {
				resp = static_cast<SfPollResponse *>(sfAlloc(sizeof(SfPollResponse)));
				if (resp == NULL) {
					ret = SF_ERR_NO_MEMORY;
				} else {
					sceClibMemset(resp, 0, sizeof(*resp));
					ret = sfParsePollResponse(s_sfRespBuf, s_sfRespLen, resp);
					if (ret >= 0)
						*outResp = resp;
				}
			}
			if (ret >= 0 && s_sfHttpStatus != 200 && resp != NULL &&
			    resp->header.statusCode == 0) {
				sfFreePollResponse(resp);
				if (outResp != NULL)
					*outResp = NULL;
				ret = SF_ERR_HTTP_STATUS;
			}
		}
	}
	sfLock();
	if (ctx->aborted != 0)
		ret = SF_ERR_ABORTED;
	sfUnlock();
	if (ret != 0) {
		if (resp != NULL)
			sfFree(resp);
		if (outResp != NULL)
			*outResp = NULL;
	}
	return ret;
}

static void sfBuildStatusUpdateJson(const SfStatusUpdateItem *items, SceUInt32 count,
				    paf::string *out)
{
	npp2::FlblJsonValue root;
	npp2::FlblJsonValue::List arr;
	npp2::FlblJsonValue::Map obj;
	for (SceUInt32 i = 0; i < count; ++i) {
		obj.clear();
		obj[paf::string("notificationId")] = npp2::FlblJsonValue(
			(uint64_t)(SceUInt32)items[i].notificationId);
		obj[paf::string("status")] = npp2::FlblJsonValue(
			paf::string(sfStatusToString(items[i].status)));
		if (items[i].reasonCode != 0) {
			char rcBuf[8];
			sceClibMemset(rcBuf, 0, sizeof(rcBuf));
			sceClibSnprintf(rcBuf, sizeof(rcBuf), "%02x", items[i].reasonCode);
			obj[paf::string("reasonCode")] = npp2::FlblJsonValue(paf::string(rcBuf));
		}
		npp2::FlblJsonValue elem;
		elem.SetObject(obj);
		arr.push_back(elem);
	}
	root.SetArray(arr);
	root.ToString(out);
}

static int sfListDownloads(SfRequestCtx *ctx, const SfQueryParam *query,
			   SfDlListResponse **outResp)
{
	if (s_sfInit == 0)
		return SF_ERR_NOT_INIT;
	if (ctx == NULL || ctx->self != ctx)
		return SF_ERR_BAD_CONTEXT;

	char duid[0x41];
	sceClibMemset(duid, 0, sizeof(duid));
	int ret = sfFormatDuid(duid, sizeof(duid));
	SfDlListResponse *resp = NULL;
	if (ret >= 0) {
		char url[0x100];
		sceClibMemset(url, 0, sizeof(url));
		int pos = sceClibSnprintf(url, 0xFFu, "%s://%s%s%s?duid=%s&status=%s",
					  "https", s_sfHost, SF_API_BASE,
					  "/user/notification/download", duid,
					  sfStatusToString(SF_STATUS_NOT_STARTED));
		ret = pos;
		if (ret >= 0 && query != NULL) {
			if (query->maxCount != 0) {
				int n = sceClibSnprintf(url + pos, 256 - pos, "&maxCount=%d",
							query->maxCount);
				if (n < 0)
					ret = n;
				else
					pos += n;
			}
			if (ret >= 0 && query->start != 0) {
				int n = sceClibSnprintf(url + pos, 256 - pos, "&start=%d",
							query->start);
				if (n < 0)
					ret = n;
				else
					pos += n;
			}
			if (ret >= 0 && query->size != 0) {
				int n = sceClibSnprintf(url + pos, 256 - pos, "&size=%d",
							query->size);
				if (n < 0)
					ret = n;
			}
		}
		if (ret >= 0) {
			ret = sfPerformHttp(ctx, url, 0, NULL, 0);
			if (ret >= 0 && outResp != NULL) {
				resp = static_cast<SfDlListResponse *>(
					sfAlloc(sizeof(SfDlListResponse)));
				if (resp == NULL) {
					ret = SF_ERR_NO_MEMORY;
				} else {
					sceClibMemset(resp, 0, sizeof(*resp));
					ret = sfParseListResponse(s_sfRespBuf, s_sfRespLen, resp);
					if (ret >= 0)
						*outResp = resp;
				}
			}
			if (ret >= 0 && s_sfHttpStatus != 200 && resp != NULL &&
			    resp->header.statusCode == 0) {
				sfFreeListResponse(resp);
				if (outResp != NULL)
					*outResp = NULL;
				ret = SF_ERR_HTTP_STATUS;
			}
		}
	}
	sfLock();
	if (ctx->aborted != 0)
		ret = SF_ERR_ABORTED;
	sfUnlock();
	if (ret != 0) {
		if (resp != NULL)
			sfFree(resp);
		if (outResp != NULL)
			*outResp = NULL;
	}
	return ret;
}

static int sfUpdateDownloadStatus(SfRequestCtx *ctx, const SfStatusUpdateList *list,
				  SfErrorHeader **outHdr)
{
	if (s_sfInit == 0)
		return SF_ERR_NOT_INIT;
	if (list == NULL)
		return SF_ERR_INVALID_ARG;
	if (ctx == NULL || ctx->self != ctx)
		return SF_ERR_BAD_CONTEXT;

	char url[0x100];
	sceClibMemset(url, 0, sizeof(url));
	sceClibSnprintf(url, 0xFFu, "%s://%s%s%s", "https", s_sfHost, SF_API_BASE,
			"/user/notification/download/status");

	paf::string body;
	if (list->items != NULL && list->count != 0)
		sfBuildStatusUpdateJson(list->items, list->count, &body);

	SfErrorHeader *hdr = NULL;
	int ret = sfPerformHttp(ctx, url, 1, body.c_str(), body.size());
	if (ret >= 0) {
		if (outHdr != NULL) {
			hdr = static_cast<SfErrorHeader *>(sfAlloc(sizeof(SfErrorHeader)));
			if (hdr == NULL) {
				ret = SF_ERR_NO_MEMORY;
			} else {
				sceClibMemset(hdr, 0, sizeof(*hdr));
				ret = sfParseErrorResponse<SF_UPDATE_STATUS_RESPONSE>(s_sfRespBuf, s_sfRespLen, hdr);
				if (ret >= 0)
					*outHdr = hdr;
			}
		}
		if (ret >= 0 && s_sfHttpStatus != 200 && hdr != NULL && hdr->statusCode == 0) {
			sfFreeErrorHeader<SF_UPDATE_STATUS_RESPONSE>(hdr);
			if (outHdr != NULL)
				*outHdr = NULL;
			ret = SF_ERR_HTTP_STATUS;
		}
	}
	sfLock();
	if (ctx->aborted != 0)
		ret = SF_ERR_ABORTED;
	sfUnlock();
	if (ret != 0) {
		if (hdr != NULL)
			sfFree(hdr);
		if (outHdr != NULL)
			*outHdr = NULL;
	}
	return ret;
}

struct SfIdList {
	const int *ids;
	int count;
};

static int sfDeleteNotification(SfRequestCtx *ctx, const SfIdList *list, SfErrorHeader **outHdr)
{
	if (s_sfInit == 0)
		return SF_ERR_NOT_INIT;
	if (list == NULL || list->ids == NULL || list->count == 0)
		return SF_ERR_INVALID_ARG;
	if (ctx == NULL || ctx->self != ctx)
		return SF_ERR_BAD_CONTEXT;

	char url[0x100];
	sceClibMemset(url, 0, sizeof(url));
	int pos = sceClibSnprintf(url, 0xFFu, "%s://%s%s%s", "https", s_sfHost, SF_API_BASE,
				  "/user/notification/download");
	int ret = pos;
	if (ret >= 0) {
		for (int i = 0; i < list->count; ++i) {
			int n = sceClibSnprintf(url + pos, 255 - pos,
						(i != 0) ? "&id=%d" : "?id=%d", list->ids[i]);
			if (n < 0) {
				ret = n;
				break;
			}
			pos += n;
		}
	}
	SfErrorHeader *hdr = NULL;
	if (ret >= 0) {
		ret = sfPerformHttp(ctx, url, 5, NULL, 0);
		if (ret >= 0) {
			if (outHdr != NULL) {
				hdr = static_cast<SfErrorHeader *>(sfAlloc(sizeof(SfErrorHeader)));
				if (hdr == NULL) {
					ret = SF_ERR_NO_MEMORY;
				} else {
					sceClibMemset(hdr, 0, sizeof(*hdr));
					ret = sfParseErrorResponse<SF_DELETE_NOTIFICATION_RESPONSE>(s_sfRespBuf, s_sfRespLen, hdr);
					if (ret >= 0)
						*outHdr = hdr;
				}
			}
			if (ret >= 0 && s_sfHttpStatus != 200 && hdr != NULL &&
			    hdr->statusCode == 0) {
				sfFreeErrorHeader<SF_DELETE_NOTIFICATION_RESPONSE>(hdr);
				if (outHdr != NULL)
					*outHdr = NULL;
				ret = SF_ERR_HTTP_STATUS;
			}
		}
	}
	sfLock();
	if (ctx->aborted != 0)
		ret = SF_ERR_ABORTED;
	sfUnlock();
	if (ret != 0) {
		if (hdr != NULL)
			sfFree(hdr);
		if (outHdr != NULL)
			*outHdr = NULL;
	}
	return ret;
}

static int sfLogin(SfRequestCtx *ctx, const char *ticket, SfErrorHeader **outHdr)
{
	if (s_sfInit == 0)
		return SF_ERR_NOT_INIT;
	if (ticket == NULL)
		return SF_ERR_INVALID_ARG;
	if (ctx == NULL || ctx->self != ctx)
		return SF_ERR_BAD_CONTEXT;

	char url[0x100];
	sceClibMemset(url, 0, sizeof(url));
	sceClibSnprintf(url, 0xFFu, "%s://%s%s%s", "https", s_sfHost, SF_API_BASE,
			"/user/session");

	char body[0x200];
	sceClibMemset(body, 0, sizeof(body));
	sceClibSnprintf(body, sizeof(body), "ticket=%s", ticket);
	SceSize bodyLen = sceClibStrnlen(body, 0x7FFFFFFFu);

	SfErrorHeader *hdr = NULL;
	int ret = sfPerformHttp(ctx, url, 1, body, bodyLen);
	if (ret >= 0) {
		if (outHdr != NULL) {
			hdr = static_cast<SfErrorHeader *>(sfAlloc(sizeof(SfErrorHeader)));
			if (hdr == NULL) {
				ret = SF_ERR_NO_MEMORY;
			} else {
				sceClibMemset(hdr, 0, sizeof(*hdr));
				ret = sfParseErrorResponse<SF_LOGIN_RESPONSE>(s_sfRespBuf, s_sfRespLen, hdr);
				if (ret >= 0)
					*outHdr = hdr;
			}
		}
		if (ret >= 0 && s_sfHttpStatus != 200 && hdr != NULL && hdr->statusCode == 0) {
			sfFreeErrorHeader<SF_LOGIN_RESPONSE>(hdr);
			if (outHdr != NULL)
				*outHdr = NULL;
			ret = SF_ERR_HTTP_STATUS;
		}
	}
	sfLock();
	if (ctx->aborted != 0)
		ret = SF_ERR_ABORTED;
	sfUnlock();
	if (ret != 0) {
		if (hdr != NULL)
			sfFree(hdr);
		if (outHdr != NULL)
			*outHdr = NULL;
	}
	return ret;
}

static int sfLogout(SfRequestCtx *ctx, SfErrorHeader **outHdr)
{
	if (s_sfInit == 0)
		return SF_ERR_NOT_INIT;
	if (ctx == NULL || ctx->self != ctx)
		return SF_ERR_BAD_CONTEXT;

	char url[0x100];
	sceClibMemset(url, 0, sizeof(url));
	sceClibSnprintf(url, 0xFFu, "%s://%s%s%s", "https", s_sfHost, SF_API_BASE,
			"/user/session");

	SfErrorHeader *hdr = NULL;
	int ret = sfPerformHttp(ctx, url, 5, NULL, 0);
	if (ret >= 0) {
		if (outHdr != NULL) {
			hdr = static_cast<SfErrorHeader *>(sfAlloc(sizeof(SfErrorHeader)));
			if (hdr == NULL) {
				ret = SF_ERR_NO_MEMORY;
			} else {
				sceClibMemset(hdr, 0, sizeof(*hdr));
				ret = sfParseErrorResponse<SF_LOGOUT_RESPONSE>(s_sfRespBuf, s_sfRespLen, hdr);
				if (ret >= 0)
					*outHdr = hdr;
			}
		}
		if (ret >= 0 && s_sfHttpStatus != 200 && hdr != NULL && hdr->statusCode == 0) {
			sfFreeErrorHeader<SF_LOGOUT_RESPONSE>(hdr);
			if (outHdr != NULL)
				*outHdr = NULL;
			ret = SF_ERR_HTTP_STATUS;
		}
	}
	sfLock();
	if (ctx->aborted != 0)
		ret = SF_ERR_ABORTED;
	sfUnlock();
	if (ret != 0) {
		if (hdr != NULL)
			sfFree(hdr);
		if (outHdr != NULL)
			*outHdr = NULL;
	}
	return ret;
}

static void sfClientInit(void)
{
	if (s_sfClient == NULL) {
		SfClientState *c = new SfClientState;
		if (c != NULL) {
			c->initialized = false;
			c->sessionOpen = false;
			c->lastPoll = NULL;
			c->lastList = NULL;
			c->activeReq = NULL;
			c->consumedCount = 0;
		}
		s_sfClient = c;
	}
}

static void sfClientTerm(void)
{
	SfClientState *c = s_sfClient;
	if (c != NULL) {
		if (c->activeReq != NULL)
			sfAbortRequest(c->activeReq);
		if (c->sessionOpen) {
			SfErrorHeader *hdr = NULL;
			c->sessionOpen = false;
			if (sfCreateRequest(&c->activeReq) >= 0) {
				int r = sfLogout(c->activeReq, &hdr);
				sfDestroyRequest(c->activeReq);
				c->activeReq = NULL;
				if (r >= 0)
					sfFreeErrorHeader<SF_LOGOUT_RESPONSE>(hdr);
			}
		}
		if (c->lastPoll != NULL && c->initialized) {
			SfPollResponse *p = c->lastPoll;
			c->lastPoll = NULL;
			sfFreePollResponse(p);
		}
		if (c->lastList != NULL && c->initialized) {
			SfDlListResponse *l = c->lastList;
			c->lastList = NULL;
			sfFreeListResponse(l);
		}
		if (c->initialized) {
			sfHttpTerm();
			c->initialized = false;
		}
		delete c;
		s_sfClient = NULL;
	}
}

static int sfClientOpenSession(SfClientState *c)
{
	if (!c->initialized) {
		SfAllocator alloc = { sfDefaultAlloc, sfDefaultFree, NULL };
		int ret = sfHttpInit(&alloc);
		if (ret < 0)
			return ret;
		c->initialized = true;
	}
	if (c->sessionOpen)
		return 0;

	paf::string encoded;
	sfInitNpTicket();
	int ret = sfFetchNpTicket();
	if (ret < 0) {
		sfTermNpTicket();
		return ret;
	}
	SceSize ticketSize = sfGetNpTicketSize();
	paf::common::SharedPtr<paf::MallocBuffer> base64Buf =
		paf::MallocBuffer::Allocate(4 * ((ticketSize + 2) / 3) + 1);
	if (base64Buf.get() == NULL) {
		sfTermNpTicket();
		return DAILYCHECKER_ERROR_NO_MEMORY;
	}
	char *base64Ticket = static_cast<char *>(base64Buf->GetAddr());
	if (sceBase64Encoder(base64Ticket, sfGetNpTicketAddr(), ticketSize) < 0) {
		sfTermNpTicket();
		return DAILYCHECKER_ERROR_NO_MEMORY;
	}
	encoded = paf::http::url::Encode(base64Ticket);
	sfTermNpTicket();

	SfErrorHeader *hdr = NULL;
	ret = sfCreateRequest(&c->activeReq);
	if (ret >= 0) {
		ret = sfLogin(c->activeReq, encoded.c_str(), &hdr);
		sfDestroyRequest(c->activeReq);
		c->activeReq = NULL;
		if (ret >= 0) {
			SceInt32 statusCode = hdr->statusCode;
			sfFreeErrorHeader<SF_LOGIN_RESPONSE>(hdr);
			if (statusCode != 0)
				ret = DAILYCHECKER_ERROR_RD_SERVER;
			else
				c->sessionOpen = true;
		}
	}
	return ret;
}

static int sfClientPollNotifications(SfPollResponse **outResp, int start, int size, int maxCount)
{
	SfClientState *c = s_sfClient;
	SfQueryParam query;
	query.maxCount = maxCount;
	query.start = start;
	query.size = size;
	query.reserved = 0;
	*outResp = NULL;
	if (c == NULL)
		return DAILYCHECKER_ERROR_RD_NOT_INIT;
	if (!c->initialized) {
		SfAllocator alloc = { sfDefaultAlloc, sfDefaultFree, NULL };
		int ret = sfHttpInit(&alloc);
		if (ret < 0)
			return ret;
		c->initialized = true;
	}
	if (c->lastPoll != NULL && c->initialized) {
		sfFreePollResponse(c->lastPoll);
		c->lastPoll = NULL;
	}
	int ret = sfCreateRequest(&c->activeReq);
	if (ret < 0)
		return ret;
	ret = sfPollNotifications(c->activeReq, &query, outResp);
	sfDestroyRequest(c->activeReq);
	c->activeReq = NULL;
	if (ret < 0)
		return ret;
	c->lastPoll = *outResp;
	if ((*outResp)->header.statusCode != 0)
		return DAILYCHECKER_ERROR_RD_SERVER;
	return 0;
}

static int sfClientListDownloads(SfDlListResponse **outResp, int start, int size, int maxCount)
{
	SfClientState *c = s_sfClient;
	SfQueryParam query;
	query.maxCount = maxCount;
	query.start = start;
	query.size = size;
	query.reserved = 0;
	*outResp = NULL;
	if (c == NULL)
		return DAILYCHECKER_ERROR_RD_NOT_INIT;
	if (!c->sessionOpen) {
		int ret = sfClientOpenSession(c);
		if (ret < 0)
			return ret;
	}
	if (c->lastList != NULL && c->initialized) {
		sfFreeListResponse(c->lastList);
		c->lastList = NULL;
	}
	int ret = sfCreateRequest(&c->activeReq);
	if (ret < 0)
		return ret;
	ret = sfListDownloads(c->activeReq, &query, outResp);
	sfDestroyRequest(c->activeReq);
	c->activeReq = NULL;
	if (ret < 0)
		return ret;
	c->lastList = *outResp;
	if ((*outResp)->header.statusCode != 0)
		return DAILYCHECKER_ERROR_RD_SERVER;
	return 0;
}

static bool sfClientHasMoreItems(SceUInt32 *outIndex)
{
	SfClientState *c = s_sfClient;
	if (c == NULL)
		return true;
	SfDlListResponse *list = c->lastList;
	if (list == NULL)
		return false;
	*outIndex = list->start;
	if (list->count > c->consumedCount)
		*outIndex = list->start + list->count - c->consumedCount;
	return (SceUInt32)list->start + list->count < (SceUInt32)list->totalResults;
}

static int sfClientUpdateStatus(const SfStatusUpdateItem *items, SceUInt32 count)
{
	SfClientState *c = s_sfClient;
	if (c == NULL)
		return DAILYCHECKER_ERROR_RD_NOT_INIT;
	if (!c->sessionOpen) {
		int ret = sfClientOpenSession(c);
		if (ret < 0)
			return ret;
	}
	SfStatusUpdateList list;
	list.items = items;
	list.count = count;
	SfErrorHeader *hdr = NULL;
	int ret = sfCreateRequest(&c->activeReq);
	if (ret < 0)
		return ret;
	ret = sfUpdateDownloadStatus(c->activeReq, &list, &hdr);
	sfDestroyRequest(c->activeReq);
	c->activeReq = NULL;
	if (ret < 0)
		return ret;
	SceInt32 statusCode = hdr->statusCode;
	sfFreeErrorHeader<SF_UPDATE_STATUS_RESPONSE>(hdr);
	if (statusCode != 0)
		return DAILYCHECKER_ERROR_RD_SERVER;
	if (list.items != NULL && list.count != 0) {
		for (SceUInt32 i = 0; i < list.count; ++i) {
			if (list.items[i].status != SF_STATUS_NOT_STARTED)
				++c->consumedCount;
		}
	}
	return 0;
}

static int sfClientDeleteNotification(const int *ids, int count)
{
	SfClientState *c = s_sfClient;
	if (c == NULL)
		return DAILYCHECKER_ERROR_RD_NOT_INIT;
	if (!c->sessionOpen) {
		int ret = sfClientOpenSession(c);
		if (ret < 0)
			return ret;
	}
	SfIdList list;
	list.ids = ids;
	list.count = count;
	SfErrorHeader *hdr = NULL;
	int ret = sfCreateRequest(&c->activeReq);
	if (ret < 0)
		return ret;
	ret = sfDeleteNotification(c->activeReq, &list, &hdr);
	sfDestroyRequest(c->activeReq);
	c->activeReq = NULL;
	if (ret < 0)
		return ret;
	SceInt32 statusCode = hdr->statusCode;
	sfFreeErrorHeader<SF_DELETE_NOTIFICATION_RESPONSE>(hdr);
	if (statusCode != 0)
		return DAILYCHECKER_ERROR_RD_SERVER;
	++c->consumedCount;
	return 0;
}

static int sfClientReportStatus(int notificationId, int err)
{
	switch (err) {
	case DAILYCHECKER_ERROR_RD_UNSUPPORTED:
	case DAILYCHECKER_ERROR_RD_LOW_SPACE:
		return 0;
	case DAILYCHECKER_ERROR_RD_DUPLICATE:
	case DAILYCHECKER_ERROR_RD_INSTALLED:
	{
		int ret = sfClientDeleteNotification(&notificationId, 1);
		return ret < 0 ? ret : 0;
	}
	default:
		break;
	}
	int reason;
	switch (err) {
	case DAILYCHECKER_ERROR_RD_INVALID_DATA:   reason = 3; break;
	case DAILYCHECKER_ERROR_RD_NO_SPACE:       reason = 2; break;
	case DAILYCHECKER_ERROR_RD_BGDL_FULL:      reason = 4; break;
	case DAILYCHECKER_ERROR_RD_NO_NET:         reason = 5; break;
	case DAILYCHECKER_ERROR_RD_NET_FAIL:       reason = 5; break;
	case DAILYCHECKER_ERROR_RD_NO_FLAG:        reason = 3; break;
	case DAILYCHECKER_ERROR_RD_ALREADY_EXISTS: reason = 6; break;
	default:                                   reason = 5; break;
	}
	SfStatusUpdateItem item;
	item.notificationId = notificationId;
	item.status = SF_STATUS_STOPPED;
	item.reasonCode = reason;
	int ret = sfClientUpdateStatus(&item, 1u);
	return (ret >= 0) ? 0 : ret;
}

static bool rdIsRecoverableError(int err)
{
	switch (err) {
	case DAILYCHECKER_ERROR_RD_NO_SPACE:
	case DAILYCHECKER_ERROR_RD_BGDL_FULL:
	case DAILYCHECKER_ERROR_RD_NO_NET:
	case DAILYCHECKER_ERROR_RD_UNSUPPORTED:
	case DAILYCHECKER_ERROR_RD_NET_FAIL:
	case DAILYCHECKER_ERROR_RD_DUPLICATE:
	case DAILYCHECKER_ERROR_RD_INSTALLED:
	case DAILYCHECKER_ERROR_RD_INVALID_DATA:
	case DAILYCHECKER_ERROR_RD_LOW_SPACE:
	case DAILYCHECKER_ERROR_RD_NO_FLAG:
	case DAILYCHECKER_ERROR_RD_ALREADY_EXISTS:
	case DAILYCHECKER_ERROR_RD_RIF_WRITE:
		return true;
	default:
		return false;
	}
}

RdStatusGuard::RdStatusGuard(bool reset)
{
	SfStatusFileState *st = new SfStatusFileState;
	if (st == NULL) {
		s_sfStatus = NULL;
		return;
	}
	st->disabled = false;
	sce_paf_memset(&st->data, 0, sizeof(st->data));

	paf::string path("/remotedownload");
	SceUID fd = -1;
	if (Bgdl_8113D5CC(&path) >= 0) {
		path += "/status.dat";
		fd = sceIoOpen(path.c_str(), 514, 6);
		if (fd >= 0)
			vshIoFlock(fd, 2);
	}

	const char *target = (fd >= 0) ? path.c_str() : NULL;
	if (reset)
		Bgdl_8113D8C2(target, &st->data, sizeof(st->data), 1538, 6);
	else
		Bgdl_8113D6F8(target, &st->data, sizeof(st->data));

	if (fd >= 0) {
		vshIoFlock(fd, 16);
		sceIoClose(fd);
	}
	if (st->data.pollingInterval == 0)
		st->data.pollingInterval = 86400;
	s_sfStatus = st;
}

__attribute__((noinline)) static int rdGetNetworkTick(SceUInt64 *outTick)
{
	return sceRtcGetCurrentNetworkTick(reinterpret_cast<SceRtcTick *>(outTick));
}

int RdStatusGuard::Save(int pendingCount, int pollingInterval)
{
	SfStatusFileState *st = s_sfStatus;
	if (st == NULL)
		return DAILYCHECKER_ERROR_RD_NOT_INIT;
	st->data.pendingCount = pendingCount;
	if (pollingInterval != 0)
		st->data.pollingInterval = pollingInterval;
	int ret = rdGetNetworkTick(&st->data.lastTick);
	if (ret < 0)
		return ret;

	paf::string path("/remotedownload");
	SceUID fd = -1;
	if (Bgdl_8113D5CC(&path) >= 0) {
		path += "/status.dat";
		fd = sceIoOpen(path.c_str(), 514, 6);
		if (fd >= 0)
			vshIoFlock(fd, 2);
	}
	ret = Bgdl_8113D8C2((fd >= 0) ? path.c_str() : NULL, &st->data, sizeof(st->data),
			   1538, 6);
	if (fd >= 0) {
		vshIoFlock(fd, 16);
		sceIoClose(fd);
	}
	return (ret >= 0) ? 0 : ret;
}

static int rdPollRemoteCount(int *outPollingInterval)
{
	SceInt32 signedIn = 0;
	int ret = SceNpManager_B24FC028(&signedIn);
	if (ret < 0)
		return ret;
	if (signedIn == 0)
		return DAILYCHECKER_ERROR_RD_NOT_SIGNED_IN;
	if (!dcIsNpSignedIn())
		return DAILYCHECKER_ERROR_RD_NET_FAIL;

	SceInt32 state = 0;
	int waited = 0;
	for (;;) {
		ret = SceNetCtl_E8E8DF18(&state);
		if (ret < 0)
			return ret;
		if (state >= 4)
			break;
		paf::thread::Sleep(17);
		waited += 17;
		if (waited >= 30000)
			break;
	}
	if (state < 4)
		return DAILYCHECKER_ERROR_RD_NET_TIMEOUT;

	paf::string acctHash;
	int start = 0;
	int totalForAccount = 0;
	SfQueryParam query;
	query.maxCount = 64;
	query.size = 64;
	query.reserved = 0;
	int totalResults = 0;
	do {
		SfPollResponse *resp = NULL;
		ret = sfClientPollNotifications(&resp, start, 64, 64);
		if (ret == SF_ERR_ABORTED)
			return DAILYCHECKER_ERROR_RD_CANCELED;
		if (ret < 0)
			return ret;
		if (resp == NULL)
			return DAILYCHECKER_ERROR_RD_NOT_INIT;
		if (resp->notificationsEnabled == 0)
			return DAILYCHECKER_ERROR_RD_DISABLED;
		*outPollingInterval = resp->pollingInterval;
		if (resp->count == 0)
			break;
		if (resp->notifications == NULL)
			return DAILYCHECKER_ERROR_RD_NOT_INIT;
		if (acctHash.empty()) {
			ret = sfGetHashedAccountId(&acctHash);
			if (ret < 0)
				return ret;
		}
		for (SceUInt32 i = 0; i < resp->count; ++i) {
			if (sce_paf_strncasecmp(acctHash.c_str(),
						resp->notifications[i].acctId,
						acctHash.size()) == 0) {
				totalForAccount = resp->notifications[i].count;
				break;
			}
		}
		start = resp->start + (int)resp->count;
		totalResults = resp->totalResults;
	} while (start < totalResults);
	return totalForAccount;
}

static void *sfSimpleAlloc(SceSize size)
{
	return sce_paf_malloc(size);
}

static void sfSimpleFree(void *ptr)
{
	sce_paf_free(ptr);
}

static void rdLookupInit(void)
{
	if (s_sfLookup == NULL) {
		s_sfLookup = new SfNpLookupState;
		if (s_sfLookup != NULL) {
			s_sfLookup->initialized = false;
			s_sfLookup->reqId = -1;
		}
	}
}

static void rdLookupTerm(void)
{
	if (s_sfLookup != NULL) {
		if (s_sfLookup->reqId != -1)
			npCommunityAbortRequest(s_sfLookup->reqId);
		if (s_sfLookup->initialized) {
			npCommunityTerm();
			s_sfLookup->initialized = false;
		}
		delete s_sfLookup;
		s_sfLookup = NULL;
	}
}

static int rdFetchTitleInfo(const char *npTitleId, NpCommunityTitleInfo *outInfo)
{
	SfNpLookupState *st = s_sfLookup;
	if (st == NULL)
		return DAILYCHECKER_ERROR_RD_NOT_INIT;
	if (!st->initialized) {
		int ret = npCommunityInitWithAllocator(sfSimpleAlloc, sfSimpleFree);
		if (ret < 0)
			return ret;
		st->initialized = true;
	}
	SceNpId npId;
	int ret = sceNpManagerGetNpId(&npId);
	if (ret < 0)
		return ret;
	SceInt32 titleCtx = npCommunityCreateTitleCtx(NULL, &npId);
	if (titleCtx < 0)
		return titleCtx;
	SceInt32 reqId = npCommunityCreateRequest(titleCtx);
	if (reqId >= 0) {
		st->reqId = reqId;
		ret = npCommunityGetTitleInfo(reqId, npTitleId, dcGetSystemLanguage(), outInfo);
		npCommunityDeleteRequest(st->reqId);
		st->reqId = -1;
	} else {
		ret = reqId;
	}
	npCommunityDeleteTitleCtx(titleCtx);
	return ret;
}

struct RdPendingEntry {
	SceUInt32 order;
	SceUInt32 notificationId;
	char contentId[0x40];
	char pkgUrl[0x104];
	char iconUrl[0x104];
	char acctId[0x40];
	char title[0x104];
	SceUInt32 isStandalone;
	SceUInt8 rifData[0x200];
	SceSize rifSize;
	SceUInt32 reserved;
};
typedef char RdPendingEntrySize[sizeof(RdPendingEntry) == 0x5A0 ? 1 : -1];
PAF_LIST_INLINE_DTOR(RdPendingEntry)

struct RdPkgInfo {
	SceUInt32 version;
	SceUInt32 contentType;
	SceUInt32 flags;
	SceUInt8 reserved[112];
};

int RdStatusGuard::GetPendingCount() const
{
	if (s_sfStatus == NULL || s_sfStatus->disabled)
		return 0;
	return s_sfStatus->data.pendingCount;
}

int RdStatusGuard::SetDisabled()
{
	if (s_sfStatus == NULL)
		return DAILYCHECKER_ERROR_RD_NOT_INIT;
	s_sfStatus->disabled = true;
	return 0;
}

static const char *rdDownloadTempIcon(const char *iconUrl)
{
	SceUInt64 maxSize = 0x80000;
	if (Bgdl_8113CCF6(iconUrl, RD_TEMP_ICON_PATH, &maxSize) < 0)
		return NULL;
	return RD_TEMP_ICON_PATH;
}

static int rdNotifyError(const char *contentId, const char *iconPath, const char *iconUrl,
			 const char *title, int err)
{
	switch (err) {
	case DAILYCHECKER_ERROR_RD_INVALID_DATA:
	case DAILYCHECKER_ERROR_RD_DUPLICATE:
	case DAILYCHECKER_ERROR_RD_INSTALLED:
	case (SceInt32)0x8010736A:
	case (SceInt32)0x8010736B:
		return 0;
	default:
		break;
	}
	if ((iconPath == NULL || iconPath[0] == '\0') && iconUrl != NULL && iconUrl[0] != '\0')
		iconPath = rdDownloadTempIcon(iconUrl);
	int ret = dcSendPreorderNotification(contentId, iconPath, title, err, false);
	return (ret >= 0) ? 0 : ret;
}

static int rdInsertPendingEntry(paf::list<RdPendingEntry> *list,
				const DcDrmContentEntry *drmEntry,
				const SfDlNotifItem *dlItem,
				const void *rifData, SceSize rifSize,
				SceUInt32 isStandalone)
{
	RdPendingEntry pending;
	sce_paf_memset(&pending, 0, sizeof(pending));
	pending.order = (SceUInt32)dlItem->downloadOrder;
	pending.notificationId = (SceUInt32)dlItem->notificationId;
	sce_paf_strncpy(pending.pkgUrl, drmEntry->textF, 0x103u);
	sce_paf_strncpy(pending.iconUrl, drmEntry->textE, 0x103u);
	sce_paf_strncpy(pending.contentId, drmEntry->recordId, 0x3Fu);
	sce_paf_strncpy(pending.acctId, dlItem->skuId, 0x3Fu);
	sce_paf_strncpy(pending.title, dcDrmEntryGetValue(drmEntry), 0x103u);
	pending.isStandalone = isStandalone;
	pending.rifSize = rifSize;
	sce_paf_memcpy(pending.rifData, rifData, rifSize);

	paf::list<RdPendingEntry>::iterator it = list->begin();
	while (it != list->end()) {
		if (it->order > pending.order)
			break;
		++it;
	}
	list->insert(it, pending);

	while (list->size() > 32u) {
		RdPendingEntry &front = list->front();
		rdNotifyError(front.contentId, NULL, front.iconUrl, front.title,
			      DAILYCHECKER_ERROR_RD_BGDL_FULL);
		sfClientReportStatus((int)front.notificationId,
				     DAILYCHECKER_ERROR_RD_BGDL_FULL);
		list->pop_front();
	}
	return 0;
}

static inline __attribute__((always_inline)) int rdCheckQueueEligible(const char *contentId, paf::list<RdPendingEntry> *pending)
{
	if (contentId == NULL || contentId[0] == '\0')
		return DAILYCHECKER_ERROR_RD_INVALID_DATA;
	if (!dcIsUx0Mounted())
		return DAILYCHECKER_ERROR_RD_NO_SPACE;
	for (paf::list<RdPendingEntry>::iterator it = pending->begin();
	     it != pending->end(); ++it) {
		if (sce_paf_strncmp(it->contentId, contentId, 0x104u) == 0)
			return DAILYCHECKER_ERROR_RD_DUPLICATE;
	}
	int ret = dcBgdlCheckFreeSlots();
	if (ret < 0)
		return (ret == DAILYCHECKER_ERROR_NO_JOB) ? DAILYCHECKER_ERROR_RD_BGDL_FULL : ret;
	ret = dcBgdlCheckDuplicate(contentId);
	if (ret < 0)
		return (ret == DAILYCHECKER_ERROR_DUPLICATE) ? DAILYCHECKER_ERROR_RD_DUPLICATE : ret;
	return 0;
}

static int rdResolveTitleMetadata(const char *contentId)
{
	paf::string titleId;
	int ret = dcExtractTitleIdFromContentId(contentId, &titleId);
	if (ret < 0)
		return ret;
	paf::string npTitleId = titleId + "_00";
	NpCommunityTitleInfo info;
	sceClibMemset(&info, 0, sizeof(info));
	return rdFetchTitleInfo(npTitleId.c_str(), &info);
}

static int rdCheckAlreadyInstalled(const DcDrmContentEntry *entry, const RdPkgInfo *pkgInfo)
{
	if (pkgInfo->contentType == 31 || pkgInfo->contentType == 22 || pkgInfo->contentType == 7)
		return 0;
	if (entry->valueE == 1 && entry->kind == 1)
		return 0;
	if ((pkgInfo->flags & 0x1000u) != 0)
		return 0;
	paf::string titleId;
	int ret = dcExtractTitleIdFromContentId(entry->recordId, &titleId);
	if (ret < 0)
		return ret;
	AppInfoSClientG client;
	ret = client.Initialize();
	if (ret < 0)
		return ret;
	if (!client.HasAppInfo(&titleId))
		return 0;
	SceUInt8 rifInfo[0x70];
	sce_paf_memset(rifInfo, 0, sizeof(rifInfo));
	char appPath[32];
	sce_paf_snprintf(appPath, sizeof(appPath), "ux0:app/%s", titleId.c_str());
	SceUInt64 expireTime = 0;
	if (sceAppMgrCheckRifGD(appPath, rifInfo) < 0)
		return 0;
	sce_paf_memcpy(&expireTime, rifInfo + 0x60, sizeof(expireTime));
	if (expireTime != 0x7FFFFFFFFFFFFFFFull)
		return 0;
	const char *iconPath = rdDownloadTempIcon(entry->textE);
	ret = dcBgdlCheckTitle(titleId.c_str(), entry->recordId,
			       iconPath, dcDrmEntryGetValue(entry));
	if (ret >= 0)
		return DAILYCHECKER_ERROR_RD_INSTALLED;
	return ret;
}

static int rdValidateAndCheckPkg(DcDrmContentEntry *entry)
{
	if (entry->textF == NULL || entry->textF[0] == '\0')
		return DAILYCHECKER_ERROR_RD_INVALID_DATA;
	const char *title = dcDrmEntryGetValue(entry);
	if (title == NULL || title[0] == '\0')
		return DAILYCHECKER_ERROR_RD_INVALID_DATA;
	if ((entry->valueC & 0x8000000u) == 0)
		return (SceInt32)0x8010736B;
	if (entry->dateD != 0) {
		SceUInt64 nowTick = 0;
		int ret = dcGetCurrentNetworkTick(&nowTick);
		if (ret < 0)
			return ret;
		if (nowTick < entry->dateD)
			return (SceInt32)0x8010736A;
	}
	if (entry->valueD != 1)
		return DAILYCHECKER_ERROR_RD_INVALID_DATA;

	paf::common::SharedPtr<paf::MallocBuffer> buf = paf::MallocBuffer::Allocate(32784u);
	if (buf.get() == NULL)
		return DAILYCHECKER_ERROR_NO_MEMORY;

	SceInt64 pkgSize = 0;
	int ret = dcHttpFetch(entry->textF, buf->GetAddr(), buf->GetSize(), &pkgSize);
	if (ret == HTTP_ERR_NOT_FOUND)
		return DAILYCHECKER_ERROR_RD_INVALID_DATA;
	if (ret < 0)
		return ret;

	RdPkgInfo pkgInfo;
	sce_paf_memset(&pkgInfo, 0, sizeof(pkgInfo));
	ret = sceNpDrmInstallGetPkgInfo(&pkgInfo, buf->GetAddr(), buf->GetSize());
	if (ret < 0)
		return ret;

	entry->rawA = (SceUInt64)pkgSize;
	SceUInt64 need = (SceUInt64)pkgSize + 0x2000000ull;
	if (dcGetUx0FreeSpace() < need)
		return DAILYCHECKER_ERROR_RD_NO_SPACE;
	if (pkgInfo.contentType == 23 || pkgInfo.contentType == 17 || pkgInfo.contentType == 9)
		return DAILYCHECKER_ERROR_RD_INVALID_DATA;
	return rdCheckAlreadyInstalled(entry, &pkgInfo);
}

static int rdProcessSingleEntry(DcDrmContentInfoResult *res,
				const SfDlListResponse *listResp,
				paf::list<RdPendingEntry> *pending)
{
	int lastErr = 0;
	for (SceUInt32 i = 0; i < res->count; ++i) {
		DcDrmContentEntry entry;
		sce_paf_memset(&entry, 0, sizeof(entry));
		SceNpCommerce2_D5E21C19(res, i, &entry);
		const char *contentId = entry.textA;
		if (contentId == NULL || contentId[0] == '\0')
			continue;
		SfDlNotifItem *match = NULL;
		for (SceUInt32 j = 0; j < listResp->count; ++j) {
			if (sce_paf_strncmp(listResp->notifications[j].contentId,
					    contentId, 0x40u) == 0) {
				match = &listResp->notifications[j];
				break;
			}
		}
		if (match == NULL)
			continue;

		paf::common::SharedPtr<paf::MallocBuffer> rifBuf;
		SceSize rifSize = 0;
		SceUInt32 isStandalone = 0;
		int err = rdCheckQueueEligible(entry.recordId, pending);
		if (err >= 0) {
			err = rdValidateAndCheckPkg(&entry);
			if (err >= 0) {
				if (entry.valueE == 1 && entry.kind == 1) {
					isStandalone = 1;
					rifBuf = paf::MallocBuffer::Allocate(0x50u);
					rifSize = 0x50u;
					void *raw = rifBuf->GetAddr();
					sce_paf_memset(raw, 0, rifBuf->GetSize());
					SceUInt8 *out = static_cast<SceUInt8 *>(raw);
					SceUInt64 acct = dcGetAccountId(false);
					sce_paf_memcpy(out, &acct, sizeof(acct));
					sce_paf_memcpy(out + 8, contentId, 0x2Fu);
					sce_paf_memcpy(out + 56, &entry.dateA, sizeof(entry.dateA));
					sce_paf_memcpy(out + 64, &entry.dateB, sizeof(entry.dateB));
					sce_paf_memcpy(out + 72, &entry.flagA, sizeof(entry.flagA));
					err = 0;
				} else {
					int sz = dcCommerceGetDrmContentSize(contentId, &rifBuf, true);
					if (sz < 0) {
						if (sz == NP_ERR_ALREADY_EXISTS)
							err = DAILYCHECKER_ERROR_RD_ALREADY_EXISTS;
						else if (dcIsActivated(0))
							err = DAILYCHECKER_ERROR_RD_NO_NET;
						else
							err = DAILYCHECKER_ERROR_RD_NET_FAIL;
					} else {
						rifSize = (SceSize)sz;
						err = 0;
					}
				}
				if (err >= 0) {
					err = rdInsertPendingEntry(pending, &entry, match,
								   rifBuf->GetAddr(), rifSize,
								   isStandalone);
				}
			}
		}
		match->contentId[0] = '\0';
		if (err < 0) {
			rdNotifyError(contentId, NULL, entry.textE, dcDrmEntryGetValue(&entry), err);
			sfClientReportStatus((int)match->notificationId, err);
			if (!rdIsRecoverableError(err))
				return err;
			lastErr = err;
		}
	}
	return lastErr;
}

static int rdProcessDownloadList(paf::list<RdPendingEntry> *pending)
{
	SceUInt32 start = 0;
	for (;;) {
		SfDlListResponse *listResp = NULL;
		int ret = sfClientListDownloads(&listResp, (int)start, 64, 0);
		if (ret < 0)
			return ret;
		if (listResp->count == 0)
			return 0;

		paf::vector<const char *> acctIds;
		for (SceUInt32 i = 0; i < listResp->count; ++i) {
			const char *acct = listResp->notifications[i].skuId;
			if (acct == NULL || acct[0] == '\0') {
				acctIds.clear();
				break;
			}
			bool found = false;
			for (paf::vector<const char *>::iterator it = acctIds.begin();
			     it != acctIds.end(); ++it) {
				if (sce_paf_strncmp(*it, acct, 0x40u) == 0) {
					found = true;
					break;
				}
			}
			if (!found)
				acctIds.push_back(acct);
		}

		int offset = 0;
		for (;;) {
			DcDrmContentInfoResult res;
			sce_paf_memset(&res, 0, sizeof(res));
			ret = dcCommerceGetDrmContentInfo(
				&res,
				reinterpret_cast<const void *>(static_cast<uintptr_t>(offset)),
				reinterpret_cast<int>(acctIds.empty() ? NULL : &acctIds[0]),
				(int)acctIds.size(),
				false, 0, 0, 30, 1);
			if (ret < 0)
				return ret;
			ret = rdProcessSingleEntry(&res, listResp, pending);
			if (ret < 0)
				return ret;
			offset += (int)res.count;
			if (offset >= 30)
				break;
		}

		for (SceUInt32 i = 0; i < listResp->count; ++i) {
			if (listResp->notifications[i].contentId[0] != '\0')
				sfClientReportStatus((int)listResp->notifications[i].notificationId,
						     DAILYCHECKER_ERROR_RD_INVALID_DATA);
		}
		if (!sfClientHasMoreItems(&start))
			return 0;
	}
}

static int rdEnqueuePendingEntry(RdPendingEntry *entry)
{
	paf::string dir = paf::common::StripFilename(paf::string(RD_TEMP_RIF_PATH),
						     paf::string("P"));
	if (!dir.empty() && !paf::Dir::IsExist(dir.c_str())) {
		int ret = paf::Dir::CreateRecursive(dir.c_str(), 6);
		if (ret < 0)
			return ret;
	}

	const char *iconPath = NULL;
	bool isStandalone = false;
	if (entry->isStandalone == 1) {
		isStandalone = true;
		paf::string titleId;
		if (dcExtractTitleIdFromContentId(entry->contentId, &titleId) >= 0) {
			paf::string npTitleId = titleId + "_00";
			NpCommunityTitleInfo info;
			sce_paf_memset(&info, 0, sizeof(info));
			if (rdFetchTitleInfo(npTitleId.c_str(), &info) >= 0)
				iconPath = rdDownloadTempIcon(info.iconUrl);
		}
		paf::common::SharedPtr<paf::File> iconFile;
		if (iconPath != NULL)
			iconFile = paf::LocalFile::Open(iconPath, 1, 0, NULL);
		int ret = CheckoutRfttWriteFile(paf::string(RD_TEMP_RIF_PATH),
						entry->rifData, iconFile);
		if (ret < 0)
			return DAILYCHECKER_ERROR_RD_RIF_WRITE;
	} else {
		int ret = Bgdl_8113D8C2(RD_TEMP_RIF_PATH, entry->rifData,
					entry->rifSize, 1538, 6);
		if (ret < 0)
			return ret;
		iconPath = rdDownloadTempIcon(entry->iconUrl);
	}

	int ret = dcBgdlRequestDownload(entry->pkgUrl, entry->contentId, iconPath,
					RD_TEMP_RIF_PATH, entry->title, isStandalone);
	if (ret >= 0)
		return 0;
	if (ret == BGDL_ERR_NO_FREE_SPACE)
		return DAILYCHECKER_ERROR_RD_NO_SPACE;
	return ret;
}

static int rdEnqueueAllPending(paf::list<RdPendingEntry> *pending)
{
	int lastErr = 0;
	for (paf::list<RdPendingEntry>::iterator it = pending->begin();
	     it != pending->end(); ++it) {
		int ret = rdEnqueuePendingEntry(&(*it));
		lastErr = ret;
		if (ret >= 0) {
			SfStatusUpdateItem item;
			item.notificationId = it->notificationId;
			item.status = SF_STATUS_STARTED;
			item.reasonCode = 5;
			sfClientUpdateStatus(&item, 1u);
		} else {
			rdNotifyError(it->contentId, RD_TEMP_ICON_PATH, NULL, it->title, ret);
			sfClientReportStatus((int)it->notificationId, ret);
			if (!rdIsRecoverableError(ret))
				break;
		}
	}
	return lastErr;
}

static int rdRunPollAndProcess(RdStatusGuard &status)
{
	int pollingInterval = 0;
	int count = rdPollRemoteCount(&pollingInterval);
	if (count < 0) {
		if (count == DAILYCHECKER_ERROR_RD_CANCELED ||
		    count == DAILYCHECKER_ERROR_RD_NET_TIMEOUT)
			return count;
		if (count == DAILYCHECKER_ERROR_RD_DISABLED)
			status.SetDisabled();
		pollingInterval = 0;
	}
	int sret = status.Save(count < 0 ? 0 : count, pollingInterval);
	if (sret < 0)
		return sret;
	return count;
}

static void rdCancelAll(void)
{
	if (s_sfClient != NULL) {
		sfAbortNpTicket();
		if (s_sfClient->activeReq != NULL)
			sfAbortRequest(s_sfClient->activeReq);
	}
}

RemoteDownloadJob::RemoteDownloadJob()
	: DailyCheckerJobBase("SceRemoteDownloadJob", NULL)
{
}

RemoteDownloadJob::~RemoteDownloadJob()
{
}

void RemoteDownloadJob::Cancel(void)
{
	DailyCheckerJobBase::Cancel();
	dcCommerceAbort();
	rdCancelAll();
}

static int rdRunSession(void)
{
	DcDownloadSessionGuard session;
	DcBgdlClientGuard bgdl;
	DcCommerceGuard commerce;
	rdLookupInit();

	sfClientInit();
	int ret;
	{
		paf::list<RdPendingEntry> pending;
		PodlTempFile rifGuard(RD_TEMP_RIF_PATH);
		PodlTempFile iconGuard(RD_TEMP_ICON_PATH);
		ret = rdProcessDownloadList(&pending);
		if (ret >= 0)
			ret = rdEnqueueAllPending(&pending);
	}
	sfClientTerm();

	rdLookupTerm();
	return (ret >= 0) ? 0 : ret;
}

RdStatusGuard::~RdStatusGuard()
{
	if (s_sfStatus != NULL) {
		delete s_sfStatus;
		s_sfStatus = NULL;
	}
}

int RemoteDownloadJob::Run(void)
{
	RdStatusGuard status(false);
	int ret = rdRunPollAndProcess(status);
	if (ret >= 0 && status.GetPendingCount() > 0)
		ret = rdRunSession();
	return (ret >= 0) ? 0 : ret;
}

void RemoteDownloadJob::Finish(int result)
{
	(void)result;
}
