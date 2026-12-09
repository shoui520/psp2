/*
 * npp2_flbl_wrapper.cpp: SceNpFLBLWebApiWrapper request handle registry and
 * friendList / blockList WebAPI operations (0x81021368..0x81021cf0,
 * 0x8105fc18..0x810602f0).
 */
#include "npp2_common.h"
#include "npp2_flbl_json.h"

#include <std/set>
#include <std/stdio.h>
#include <std/string.h>

extern "C" {
int SceNpBasic_A1C1A8E2(int listKind);
}

namespace npp2 {

namespace {

enum {
	kErrFlblNotFound       = (int)0x8055A002,
	kErrFlblNoMem          = (int)0x8055A003,
	kErrFlblAlreadyUsed    = (int)0x8055A004,
	kErrFlblMessageTooLong = (int)0x8055A005
};

/* 32B: Per-handle WebAPI request context (vtable 0x8108BAA0) */
class FlblRequestContext {
public:
	FlblRequestContext(int webApiCtxId, paf::thread::RMutex *mutex)
		: m_mutex(mutex),
		  m_webApiCtxId(webApiCtxId),
		  m_requestId(0),
		  m_inUse(false)
	{
	}

	virtual ~FlblRequestContext() {}

	/* 0x81021c50 */
	__attribute__((noinline))
	static int Create(FlblRequestContext **outCtx, int webApiCtxId,
			  paf::thread::RMutex *mutex)
	{
		FlblRequestContext *ctx = new FlblRequestContext(webApiCtxId, mutex);
		*outCtx = ctx;
		if (ctx == NULL)
			return kErrFlblNoMem;
		return SCE_OK;
	}

	/* 0x81021c9a */
	__attribute__((noinline))
	static void Destroy(FlblRequestContext *ctx)
	{
		if (ctx != NULL)
			delete ctx;
	}

	/* 0x81021caa */
	__attribute__((noinline)) int GetWebApiCtxId() const { return m_webApiCtxId; }

	/* 0x81021cae */
	__attribute__((noinline)) void SetRequestId(SceInt64 reqId)
	{
		m_requestId = reqId;
		m_inUse = true;
	}

	/* 0x81021cb8 */
	__attribute__((noinline)) SceInt64 GetRequestId() const { return m_requestId; }

	/* 0x81021cbe */
	__attribute__((noinline)) void ClearRequestId() { m_requestId = 0; }

	/* 0x81021cc8 */
	__attribute__((noinline)) bool IsInUse() const { return m_inUse; }

	paf::thread::RMutex *m_mutex;
	int m_webApiCtxId;
	SceInt64 m_requestId;
	bool m_inUse;
};

typedef char FlblRequestContextSizeCheck[sizeof(FlblRequestContext) == 32 ? 1 : -1];

struct FlblHandleRegistry {
	FlblHandleRegistry()
		: handles(),
		  mutex("SceNpFLBLWebApiWrapper", 0)
	{
	}

	~FlblHandleRegistry() {}

	paf::set<FlblRequestContext *> handles;
	paf::thread::RMutex mutex;
};

static FlblHandleRegistry s_flblRegistry;

/* 0x81021b9a: Validate UTF-8 request message length (<= 512 code points, <= 3073 bytes) */
__attribute__((noinline))
static int FlblValidateUtf8Message(const char *msg)
{
	if (msg == NULL)
		return kErrFlblInvalidArg;

	const char *cur = msg;
	int charCount = 0;

	do {
		signed char lead = *cur;
		if (lead == 0)
			break;
		int step;
		if ((lead & 0xC0) == 0x80) {
			step = 1;
		} else if (lead < 0) {
			unsigned char ulead = static_cast<unsigned char>(lead);
			if ((lead & 0xE0) == 0xC0 && ulead >= 0xC2u)
				step = 2;
			else if ((lead & 0xF0) == 0xE0)
				step = 3;
			else if ((lead & 0xF8) == 0xF0)
				step = 4;
			else if ((lead & 0xFC) == 0xF8)
				step = 5;
			else if ((lead & 0xFE) == 0xFC)
				step = 6;
			else
				break;
		} else {
			step = 1;
		}
		++charCount;
		if ((msg - cur) + 3073 < step)
			break;
		cur += step;
	} while (static_cast<unsigned int>(cur - msg) <= 0xC01u);

	if (charCount > 512)
		return kErrFlblMessageTooLong;
	return SCE_OK;
}

/* 0x81021578: Check HTTP status and convert non-200/204 response body to SceNpWebApi error */
__attribute__((noinline))
static int FlblReadHttpError(SceInt64 reqId)
{
	int statusCode = 0;
	int ret = sceNpWebApiGetHttpStatusCode(reqId, &statusCode);
	if (ret >= 0 && statusCode != 200 && statusCode != 204) {
		paf::string body("");
		char chunk[128];
		do {
			sce_paf_memset(chunk, 0, sizeof(chunk));
			ret = sceNpWebApiReadData(reqId, chunk, sizeof(chunk) - 1);
			if (ret < 0)
				return ret;
			body.append(chunk);
		} while (ret > 0);
		ret = sceNpWebApiGetErrorCode(statusCode, body.c_str(), body.size());
	}
	return ret;
}

/* 0x81021a20: Build {"requestMessage":"..."} JSON body via FlblJsonValue */
__attribute__((noinline))
static int FlblBuildRequestMessageJsonInternal(paf::string *outJson, const char *requestMessage)
{
	FlblJsonValue root;
	FlblJsonValue::Map fields;

	if (requestMessage != NULL) {
		paf::string key("requestMessage");
		FlblJsonValue &slot = fields[key];
		paf::string valStr(requestMessage);
		FlblJsonValue val(valStr);
		slot = val;
	}

	root.SetObject(fields);
	root.ToString(outJson);
	return SCE_OK;
}

/* 0x81021684: Execute friendList WebAPI request (POST/PUT/DELETE) */
__attribute__((noinline))
static int FlblSendFriendOpInternal(FlblRequestContext *ctx, const char *targetOnlineId,
				    int method, const char *requestMessage, void *option)
{
	struct ContentParam {
		SceSize contentLength;
		const char *contentType;
		uint32_t reserved[4];
	};

	paf::string payload;
	SceInt64 reqId = 0;
	ContentParam contentParam;
	SceNpId selfId;
	char path[256];
	ContentParam *contentParamPtr = NULL;

	sce_paf_memset(&selfId, 0, sizeof(selfId));
	sce_paf_memset(path, 0, sizeof(path));
	sce_paf_memset(&contentParam, 0, sizeof(contentParam));

	int ret = SCE_OK;
	if (ctx == NULL || targetOnlineId == NULL ||
	    (requestMessage != NULL && method != 1) ||
	    (method != 1 && method != 2 && method != 3)) {
		ret = kErrFlblInvalidArg;
	} else {
		ret = sceNpManagerGetNpId(&selfId);
		if (ret >= 0) {
			sce_paf_snprintf(path, sizeof(path), "/v1/users/%s/friendList/%s",
					 selfId.handle.data, targetOnlineId);

			if (method == 1) {
				if (requestMessage != NULL && sce_paf_strlen(requestMessage) != 0)
					ret = FlblValidateUtf8Message(requestMessage);
				if (ret >= 0) {
					ret = FlblBuildRequestMessageJsonInternal(&payload, requestMessage);
					if (ret >= 0) {
						contentParam.contentLength = payload.size();
						contentParam.contentType = "application/json; charset=utf-8";
						contentParamPtr = &contentParam;
					}
				}
			}

			if (ret >= 0) {
				s_flblRegistry.mutex.Lock();
				if (ctx->IsInUse()) {
					ret = kErrFlblAlreadyUsed;
					s_flblRegistry.mutex.Unlock();
				} else {
					int webApiCtx = ctx->GetWebApiCtxId();
					ret = SceNpWebApi_0D910413(webApiCtx, "userProfile", path, method,
								   contentParamPtr, option, &reqId);
					if (ret >= 0) {
						ctx->SetRequestId(reqId);
						s_flblRegistry.mutex.Unlock();
						if (method == 1)
							ret = sceNpWebApiSendRequest(reqId, payload.c_str(), payload.size());
						else
							ret = sceNpWebApiSendRequest(reqId, NULL, 0);
						if (ret >= 0)
							ret = FlblReadHttpError(reqId);
					} else {
						s_flblRegistry.mutex.Unlock();
					}
				}
			}
		}
	}

	if (reqId != 0) {
		sceNpWebApiDeleteRequest(reqId);
		reqId = 0;
	}
	if (ret == 0)
		SceNpBasic_A1C1A8E2(1);
	return ret;
}

/* 0x8102186a: Execute blockList WebAPI request (POST/DELETE) */
__attribute__((noinline))
static int FlblSendBlockOpInternal(FlblRequestContext *ctx, const char *targetOnlineId,
				   int method, void *option)
{
	SceInt64 reqId = 0;
	SceNpId selfId;
	char path[256];

	sce_paf_memset(&selfId, 0, sizeof(selfId));
	sce_paf_memset(path, 0, sizeof(path));

	int ret;
	if (ctx == NULL || targetOnlineId == NULL || (method != 1 && method != 3)) {
		ret = kErrFlblInvalidArg;
	} else {
		ret = sceNpManagerGetNpId(&selfId);
		if (ret >= 0) {
			sce_paf_snprintf(path, sizeof(path), "/v1/users/%s/blockList/%s",
					 selfId.handle.data, targetOnlineId);
			s_flblRegistry.mutex.Lock();
			if (ctx->IsInUse()) {
				ret = kErrFlblAlreadyUsed;
				s_flblRegistry.mutex.Unlock();
			} else {
				int webApiCtx = ctx->GetWebApiCtxId();
				ret = SceNpWebApi_0D910413(webApiCtx, "userProfile", path, method,
							   NULL, option, &reqId);
				if (ret >= 0) {
					ctx->SetRequestId(reqId);
					s_flblRegistry.mutex.Unlock();
					ret = sceNpWebApiSendRequest(reqId, NULL, 0);
					if (ret >= 0)
						ret = FlblReadHttpError(reqId);
				} else {
					s_flblRegistry.mutex.Unlock();
				}
			}
		}
	}

	if (reqId != 0) {
		sceNpWebApiDeleteRequest(reqId);
		reqId = 0;
	}
	if (ret == 0)
		SceNpBasic_A1C1A8E2(2);
	return ret;
}

} /* anonymous namespace */

/* 0x81021368 */
__attribute__((noinline))
int FlblCreateHandle(int webApiCtxId, int32_t *outHandle)
{
	s_flblRegistry.mutex.Lock();
	FlblRequestContext *ctx = NULL;
	int ret = FlblRequestContext::Create(&ctx, webApiCtxId, &s_flblRegistry.mutex);
	if (ret >= 0) {
		s_flblRegistry.mutex.Lock();
		s_flblRegistry.handles.insert(ctx);
		s_flblRegistry.mutex.Unlock();
		*outHandle = static_cast<int32_t>(reinterpret_cast<uintptr_t>(ctx));
	}
	s_flblRegistry.mutex.Unlock();
	return ret;
}

/* 0x810213dc */
__attribute__((noinline))
int FlblDestroyHandle(int32_t handle)
{
	s_flblRegistry.mutex.Lock();
	int ret;
	FlblRequestContext *ctx =
		reinterpret_cast<FlblRequestContext *>(static_cast<uintptr_t>(handle));
	if (ctx != NULL) {
		ret = SCE_OK;
		s_flblRegistry.mutex.Lock();
		s_flblRegistry.mutex.Lock();
		paf::set<FlblRequestContext *>::iterator check = s_flblRegistry.handles.find(ctx);
		if (check == s_flblRegistry.handles.end()) {
			s_flblRegistry.mutex.Unlock();
			ret = kErrFlblNotFound;
		} else {
			s_flblRegistry.mutex.Unlock();
			s_flblRegistry.handles.erase(ctx);
		}
		s_flblRegistry.mutex.Unlock();
		if (ret >= 0)
			FlblRequestContext::Destroy(ctx);
	} else {
		ret = kErrFlblInvalidArg;
	}
	s_flblRegistry.mutex.Unlock();
	return ret;
}

/* 0x810214cc */
__attribute__((noinline))
int FlblAbortHandle(int32_t handle)
{
	int ret = SCE_OK;
	s_flblRegistry.mutex.Lock();
	FlblRequestContext *ctx =
		reinterpret_cast<FlblRequestContext *>(static_cast<uintptr_t>(handle));
	if (ctx != NULL) {
		s_flblRegistry.mutex.Lock();
		paf::set<FlblRequestContext *>::iterator it = s_flblRegistry.handles.find(ctx);
		if (it == s_flblRegistry.handles.end()) {
			s_flblRegistry.mutex.Unlock();
			ret = kErrFlblNotFound;
		} else {
			s_flblRegistry.mutex.Unlock();
			SceInt64 reqId = ctx->GetRequestId();
			if (reqId != 0) {
				ret = sceNpWebApiAbortRequest(reqId);
				ctx->ClearRequestId();
			}
		}
	} else {
		ret = kErrFlblInvalidArg;
	}
	s_flblRegistry.mutex.Unlock();
	return ret;
}

/* 0x810219a2 */
__attribute__((noinline))
int FlblSendFriendRequest(int32_t handle, const SceNpId *target, const char *msg)
{
	FlblRequestContext *ctx =
		reinterpret_cast<FlblRequestContext *>(static_cast<uintptr_t>(handle));
	return FlblSendFriendOpInternal(ctx, target->handle.data, 1, msg, NULL);
}

/* 0x810219b6 */
__attribute__((noinline))
int FlblAcceptFriendRequest(int32_t handle, const SceNpId *target)
{
	FlblRequestContext *ctx =
		reinterpret_cast<FlblRequestContext *>(static_cast<uintptr_t>(handle));
	return FlblSendFriendOpInternal(ctx, target->handle.data, 2, NULL, NULL);
}

/* 0x810219ca */
__attribute__((noinline))
int FlblDeleteFriend(int32_t handle, const SceNpId *target)
{
	FlblRequestContext *ctx =
		reinterpret_cast<FlblRequestContext *>(static_cast<uintptr_t>(handle));
	return FlblSendFriendOpInternal(ctx, target->handle.data, 3, NULL, NULL);
}

/* 0x810219de */
__attribute__((noinline))
int FlblBlockUser(int32_t handle, const SceNpId *target)
{
	FlblRequestContext *ctx =
		reinterpret_cast<FlblRequestContext *>(static_cast<uintptr_t>(handle));
	return FlblSendBlockOpInternal(ctx, target->handle.data, 1, NULL);
}

/* 0x810219ea */
__attribute__((noinline))
int FlblUnblockUser(int32_t handle, const SceNpId *target)
{
	FlblRequestContext *ctx =
		reinterpret_cast<FlblRequestContext *>(static_cast<uintptr_t>(handle));
	return FlblSendBlockOpInternal(ctx, target->handle.data, 3, NULL);
}

} /* namespace npp2 */
