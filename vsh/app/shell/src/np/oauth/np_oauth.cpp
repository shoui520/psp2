/*
 * np_oauth.cpp
 * SceNpOAuth VSH server lifecycle, request list, token cache, and callbacks
 * (3.650.011-CEX: 0x813A72A8..0x813A759D, 0x813A9598..0x813A96E5, 0x813A991E..0x813A99E7).
 */
#include "np_oauth_internal.h"
#include <libhttp.h>
#include <rtc.h>

extern "C" {
extern NpOAuthAllocatorVtbl *SceNpCommonPs4_53484B79(void);
extern int SceNpCommonPs4_32155BF8(const char *str, char **endptr, int base);
extern int SceNpCommon_0624AE44(char *outBuf);
extern int sceNpCommonGetNpEnviroment(char *outEnv);
extern int sceHttpsEnableOptionPrivate(int tmplId, int opt);
extern int sceHttpsDisableOptionPrivate(int tmplId, int opt);
}

class NpOAuthScopedLock {
public:
	__attribute__((noinline)) explicit NpOAuthScopedLock(const NpOAuthRequest *req)
	{
		m_mutex = req->mutex;
		sceKernelLockLwMutex(m_mutex, 1, NULL);
	}
	__attribute__((noinline)) virtual ~NpOAuthScopedLock()
	{
		sceKernelUnlockLwMutex(m_mutex, 1);
	}

private:
	SceKernelLwMutexWork *m_mutex;
};

extern int npOAuthConsoleTokenInit(void *alloc);
extern int npOAuthConsoleTokenTerm(void);
extern int npOAuthConsoleTokenCreate(int *outHandle);
extern int npOAuthConsoleTokenDestroy(int handle);
extern int npOAuthConsoleTokenGet(int handle, void *outBuf, bool forceRefresh);

namespace IPMI {
class Session;
}

extern int npAccountRegisterNetCallback(void (*cb)(int, void *), void *userData);
extern int npAccountUnregisterNetCallback(int cbId);
extern int npAccountRegisterCallback(int (*cb)(int, IPMI::Session *), IPMI::Session *session);

#define NP_OAUTH_TOKEN_EXPIRY_MARGIN	300000000ULL	/* 0x11E1A300 (300s in microseconds) */
#define NP_OAUTH_MAX_REQ_ID		0xEFFFFFFFU
#define NP_OAUTH_TOKEN_CACHE_SIZE	0x108U
#define NP_OAUTH_CONSOLE_TOKEN_SIZE	0x411U

struct NpOAuthTokenCache {
	SceUInt8 data[NP_OAUTH_TOKEN_CACHE_SIZE - 8];	/* +0x000 */
	SceUInt64 expireTick;				/* +0x100 */
};

static NpOAuthContext s_oauthCtx;
static SceUInt8 s_consoleToken[NP_OAUTH_CONSOLE_TOKEN_SIZE];
static SceUInt32 s_issuerId = 0;
static NpOAuthTokenCache s_tokenCache;
static NpOAuthRequest *s_reqList = NULL;
static SceUInt32 s_nextReqId = 0;

static void clearTokenCacheLocked(void)
{
	SceKernelLwMutexWork *mutex = s_oauthCtx.mutex;
	sceKernelLockLwMutex(mutex, 1, NULL);
	sceClibMemset(&s_tokenCache, 0, NP_OAUTH_TOKEN_CACHE_SIZE);
	sceKernelUnlockLwMutex(mutex, 1);
}

static void clearConsoleTokenLocked(void)
{
	SceKernelLwMutexWork *mutex = s_oauthCtx.mutex;
	sceKernelLockLwMutex(mutex, 1, NULL);
	sceClibMemset(s_consoleToken, 0, NP_OAUTH_CONSOLE_TOKEN_SIZE);
	s_consoleToken[0] = 0;
	sceClibMemset(&s_issuerId, 0, sizeof(s_issuerId));
	sceKernelUnlockLwMutex(mutex, 1);
}

static void onNetEvent(int event, void *userData)
{
	(void)userData;
	if (event == 1) {
		clearTokenCacheLocked();
		clearConsoleTokenLocked();
		npOAuthConsoleTokenTerm();
	}
}

static int onAccountEvent(int event, IPMI::Session *session)
{
	(void)session;
	if (event == 1) {
		clearTokenCacheLocked();
		clearConsoleTokenLocked();
	}
	return 0;
}

NpOAuthContext *npOAuthGetContext(void)
{
	return &s_oauthCtx;
}

int npOAuthInit(void)
{
	int tmplId = 0;
	NpOAuthAllocatorVtbl *alloc = SceNpCommonPs4_53484B79();
	if (alloc == NULL) {
		return NP_OAUTH_ERROR_NOT_INITIALIZED;
	}

	int ret = npOAuthConsoleTokenInit(alloc);
	if (ret < 0) {
		return ret;
	}

	char userAgent[32];
	char fwVer[8];
	sceClibMemset(fwVer, 0, sizeof(fwVer));
	SceNpCommon_0624AE44(fwVer);

	sceClibMemset(userAgent, 0, sizeof(userAgent));
	sceClibSnprintf(userAgent, sizeof(userAgent), "NpOAuthVsh/%s", fwVer);

	ret = sceHttpCreateTemplate(userAgent, 2, 0);
	if (ret >= 0) {
		tmplId = ret;
	}
	if (ret < 0) {
		return ret;
	}

	s_oauthCtx.alloc = alloc;
	s_oauthCtx.httpTmplId = tmplId;
	s_oauthCtx.clientId = "c397a7a8-2b14-402c-b71c-ff9b5dcd5994";

	char env[20];
	sceNpCommonGetNpEnviroment(env);
	const char *secret;
	if (sceClibStrncmp(env, "np", 16) != 0 &&
	    sceClibStrncmp(env, "sp-int", 16) != 0 &&
	    sceClibStrncmp(env, "prod-qa", 16) != 0 &&
	    sceClibStrncmp(env, "mgmt", 16) != 0) {
		secret = "NiO7r2Zruu7qikHs";
	} else {
		secret = "fY9JfNg7pijD74oE";
	}
	s_oauthCtx.clientSecret = secret;

	int enableRet = sceHttpsEnableOptionPrivate(s_oauthCtx.httpTmplId, 357);
	ret = enableRet | sceHttpsDisableOptionPrivate(s_oauthCtx.httpTmplId, 24);
	if (ret < 0) {
		return ret;
	}

	SceKernelLwMutexWork *mutex = static_cast<SceKernelLwMutexWork *>(
		s_oauthCtx.alloc->alloc(sizeof(SceKernelLwMutexWork), s_oauthCtx.alloc->userCtx));
	s_oauthCtx.mutex = mutex;
	if (mutex == NULL) {
		return NP_OAUTH_ERROR_OUT_OF_MEMORY;
	}

	ret = sceKernelCreateLwMutex(mutex, "SceNpOAuthVshMutex",
				     SCE_KERNEL_LW_MUTEX_ATTR_RECURSIVE, 0, NULL);
	if (ret >= 0) {
		ret = npAccountRegisterNetCallback(onNetEvent, NULL);
		if (ret >= 0) {
			s_oauthCtx.netCallbackId = ret;
			ret = npAccountRegisterCallback(onAccountEvent, NULL);
			if (ret >= 0) {
				s_oauthCtx.accountCallbackId = ret;
				return 0;
			}
			npAccountUnregisterNetCallback(s_oauthCtx.netCallbackId);
		}
		if (s_oauthCtx.mutex != NULL) {
			sceKernelDeleteLwMutex(s_oauthCtx.mutex);
		}
	}
	if (s_oauthCtx.mutex != NULL) {
		s_oauthCtx.alloc->free(s_oauthCtx.mutex, s_oauthCtx.alloc->userCtx);
		s_oauthCtx.mutex = NULL;
	}
	return ret;
}

int npOAuthCreateRequest(int *outReqHandle)
{
	NpOAuthRequest **outReq = reinterpret_cast<NpOAuthRequest **>(outReqHandle);
	int ret = npOAuthReqCreate(outReq);
	if (ret >= 0) {
		NpOAuthRequest *req = *outReq;
		SceKernelLwMutexWork *mutex = s_oauthCtx.mutex;
		sceKernelLockLwMutex(mutex, 1, NULL);
		SceUInt32 id = s_nextReqId + 1;
		s_nextReqId = id;
		if (id > NP_OAUTH_MAX_REQ_ID) {
			id = 1;
			s_nextReqId = 1;
		}
		req->id = id;
		if (s_reqList != NULL) {
			req->next = s_reqList;
		}
		s_reqList = req;
		sceKernelUnlockLwMutex(mutex, 1);
	}
	return ret;
}

int npOAuthDestroyRequest(int reqHandle)
{
	NpOAuthRequest *req = reinterpret_cast<NpOAuthRequest *>(reqHandle);
	SceKernelLwMutexWork *mutex = s_oauthCtx.mutex;
	sceKernelLockLwMutex(mutex, 1, NULL);

	NpOAuthRequest *cur = s_reqList;
	NpOAuthRequest *prev = NULL;
	while (cur != NULL) {
		if (cur->id == req->id && cur == req) {
			break;
		}
		prev = cur;
		cur = cur->next;
	}
	if (cur == NULL) {
		sceKernelUnlockLwMutex(mutex, 1);
		return 0;
	}
	if (prev != NULL) {
		prev->next = cur->next;
	} else {
		s_reqList = cur->next;
	}
	sceKernelUnlockLwMutex(mutex, 1);
	return npOAuthReqDestroy(req);
}

int npOAuthAbortRequest(int reqHandle)
{
	return npOAuthReqAbort(reinterpret_cast<NpOAuthRequest *>(reqHandle));
}

int npOAuthClearAccessTokenCache(void)
{
	SceKernelLwMutexWork *mutex = s_oauthCtx.mutex;
	sceKernelLockLwMutex(mutex, 1, NULL);
	sceClibMemset(&s_tokenCache, 0, NP_OAUTH_TOKEN_CACHE_SIZE);
	return sceKernelUnlockLwMutex(mutex, 1);
}

int npOAuthGetCachedAccessToken(void *outToken, bool *outValid)
{
	SceUInt8 zeroBuf[NP_OAUTH_TOKEN_CACHE_SIZE];
	sceClibMemset(zeroBuf, 0, sizeof(zeroBuf));

	SceKernelLwMutexWork *mutex = s_oauthCtx.mutex;
	sceKernelLockLwMutex(mutex, 1, NULL);
	if (sceClibMemcmp(&s_tokenCache, zeroBuf, NP_OAUTH_TOKEN_CACHE_SIZE) != 0) {
		SceRtcTick tick;
		bool invalid = (sceRtcGetCurrentNetworkTick(&tick) < 0);
		SceKernelLwMutexWork *innerMutex = s_oauthCtx.mutex;
		sceKernelLockLwMutex(innerMutex, 1, NULL);
		if (s_tokenCache.expireTick != 0 &&
		    s_tokenCache.expireTick >= tick.tick &&
		    (s_tokenCache.expireTick - tick.tick) >= NP_OAUTH_TOKEN_EXPIRY_MARGIN) {
			if (outToken != NULL) {
				sceClibMemcpy_safe(outToken, &s_tokenCache, NP_OAUTH_TOKEN_CACHE_SIZE);
			}
		} else {
			invalid = true;
		}
		sceKernelUnlockLwMutex(innerMutex, 1);
		*outValid = !invalid;
	} else {
		*outValid = false;
	}
	sceKernelUnlockLwMutex(mutex, 1);
	return 0;
}

extern "C" {
extern int sceHttpUriEscape(char *out, SceSize *required, SceSize outSize, const char *in);
extern int sceHttpCreateConnectionWithURL(int tmplId, const char *url, int enableKeepalive);
extern int sceHttpCreateRequestWithURL(int connId, int method, const char *url, SceUInt64 contentLength);
extern int sceHttpSetAutoRedirect(int id, int enable);
extern int sceHttpAddRequestHeader(int id, const char *name, const char *value, unsigned int mode);
extern int sceHttpSendRequest(int reqId, const void *postData, unsigned int size);
extern int sceHttpsGetSslError(int id, int *errNum, unsigned int *detail);
extern int sceHttpGetStatusCode(int reqId, int *statusCode);
extern int sceHttpGetResponseContentLength(int reqId, SceUInt64 *contentLength);
}

#define NP_OAUTH_ERROR_BUFFER_TOO_SMALL		(-2141873148)	/* 0x80559C04 */
#define NP_HTTP_ERROR_CHUNK_ENC			(-2143088526)	/* 0x80431072 */
#define NP_HTTP_ERROR_NO_CONTENT_LENGTH		(-2143088527)	/* 0x80431071 */
#define NP_HTTP_ERROR_SSL			(-2143088523)	/* 0x80431075 */
#define NP_HTTP_ERROR_NO_DATA			(-2143088535)	/* 0x80431069 */
#define NP_OAUTH_SCRATCH_SIZE			2048U

static __attribute__((always_inline)) int findAndHoldRequest(NpOAuthRequest *req, NpOAuthRequest **outReq)
{
	SceKernelLwMutexWork *mutex = s_oauthCtx.mutex;
	sceKernelLockLwMutex(mutex, 1, NULL);
	NpOAuthRequest *cur = s_reqList;
	int ret = 0;
	while (cur != NULL) {
		if (cur->id == req->id && cur == req) {
			ret = npOAuthReqAddRef(req, outReq);
			if (ret < 0) {
				sceKernelUnlockLwMutex(mutex, 1);
				return ret;
			}
			break;
		}
		cur = cur->next;
	}
	if (cur == NULL) {
		sceKernelUnlockLwMutex(mutex, 1);
		return NP_OAUTH_ERROR_INVALID_HANDLE;
	}
	sceKernelUnlockLwMutex(mutex, 1);
	return ret;
}

static __attribute__((always_inline)) void appendRaw(char *dst, int *remaining, const char *str)
{
	SceSize count = (*remaining > 0) ? static_cast<SceSize>(*remaining) : 0;
	sceClibStrncat(dst, str, count);
	*remaining -= static_cast<int>(sceClibStrnlen(str, 0x7FFFFFFFU));
}

static __attribute__((always_inline)) int appendCapped(char *dst, SceSize dstSize, const char *str)
{
	SceSize curLen = sceClibStrnlen(dst, 0x7FFFFFFFU);
	if (curLen + sceClibStrnlen(str, 0x7FFFFFFFU) >= dstSize) {
		return NP_OAUTH_ERROR_BUFFER_TOO_SMALL;
	}
	SceSize addLen = sceClibStrnlen(str, 0x7FFFFFFFU);
	sceClibStrncat(dst, str, addLen);
	return 0;
}

static __attribute__((always_inline)) int appendEscapedParam(char *dst, int *remaining, const char *key,
							     const char *val, char *scratch, int addAmp)
{
	sceClibMemset(scratch, 0, NP_OAUTH_SCRATCH_SIZE);
	int ret = sceHttpUriEscape(scratch, NULL, NP_OAUTH_SCRATCH_SIZE, val);
	if (ret < 0) {
		return ret;
	}
	appendRaw(dst, remaining, key);
	appendRaw(dst, remaining, "=");
	appendRaw(dst, remaining, scratch);
	if (addAmp != 0) {
		appendRaw(dst, remaining, "&");
	}
	return 0;
}

int npOAuthBuildUrl(char *dst, SceSize dstSize, const char *scheme,
		    const char *path, const char *query)
{
	char host[128];
	char env[20];
	sceClibMemset(host, 0, sizeof(host));
	sceClibMemset(env, 0, 17);

	int ret = sceNpCommonGetNpEnviroment(env);
	if (ret >= 0) {
		ret = sceClibSnprintf(host, 127, "%s%s%s",
				      "auth.api.", env, ".ac.playstation.net");
		if (ret < 0) {
			ret = NP_OAUTH_ERROR_NOT_INITIALIZED;
		}
	}
	if (ret < 0) {
		return ret;
	}
	if (appendCapped(dst, dstSize, scheme) < 0) {
		return NP_OAUTH_ERROR_BUFFER_TOO_SMALL;
	}
	if (appendCapped(dst, dstSize, host) < 0) {
		return NP_OAUTH_ERROR_BUFFER_TOO_SMALL;
	}
	if (appendCapped(dst, dstSize, path) < 0) {
		return NP_OAUTH_ERROR_BUFFER_TOO_SMALL;
	}
	if (query != NULL) {
		if (appendCapped(dst, dstSize, "?") < 0) {
			return NP_OAUTH_ERROR_BUFFER_TOO_SMALL;
		}
		if (appendCapped(dst, dstSize, query) < 0) {
			return NP_OAUTH_ERROR_BUFFER_TOO_SMALL;
		}
	}
	return ret;
}

int npOAuthBuildTokenBody(int reqHandle, const char *clientId, const char *clientSecret,
			  const char *username, const char *password, char *outBuf, int outSize)
{
	int rem = outSize - 1;
	if (reqHandle == 0 || username == NULL || password == NULL) {
		return NP_OAUTH_ERROR_INVALID_STATE;
	}
	char *scratch = static_cast<char *>(
		s_oauthCtx.alloc->alloc(NP_OAUTH_SCRATCH_SIZE, s_oauthCtx.alloc->userCtx));
	if (scratch == NULL) {
		return NP_OAUTH_ERROR_OUT_OF_MEMORY;
	}
	sceClibMemset(scratch, 0, NP_OAUTH_SCRATCH_SIZE);

	appendRaw(outBuf, &rem, "grant_type");
	appendRaw(outBuf, &rem, "=");
	appendRaw(outBuf, &rem, "password");
	appendRaw(outBuf, &rem, "&");

	int ret = appendEscapedParam(outBuf, &rem, "client_id", clientId, scratch, 1);
	if (ret >= 0) {
		ret = appendEscapedParam(outBuf, &rem, "client_secret", clientSecret, scratch, 1);
		if (ret >= 0) {
			appendRaw(outBuf, &rem, "scope");
			appendRaw(outBuf, &rem, "=");
			appendRaw(outBuf, &rem, "openid");
			appendRaw(outBuf, &rem, "&");
			ret = appendEscapedParam(outBuf, &rem, "username", username, scratch, 1);
			if (ret >= 0) {
				ret = appendEscapedParam(outBuf, &rem, "password", password, scratch, 0);
			}
		}
	}
	s_oauthCtx.alloc->free(scratch, s_oauthCtx.alloc->userCtx);
	return ret;
}

int npOAuthBuildAuthQuery(const char *clientId, const char *redirectUri,
			  const char *scope, char *outBuf, int outSize)
{
	int rem = outSize - 1;
	if (redirectUri == NULL || scope == NULL) {
		return NP_OAUTH_ERROR_INVALID_STATE;
	}
	char *scratch = static_cast<char *>(
		s_oauthCtx.alloc->alloc(NP_OAUTH_SCRATCH_SIZE, s_oauthCtx.alloc->userCtx));
	if (scratch == NULL) {
		return NP_OAUTH_ERROR_OUT_OF_MEMORY;
	}

	int ret = appendEscapedParam(outBuf, &rem, "client_id", clientId, scratch, 1);
	if (ret >= 0) {
		ret = appendEscapedParam(outBuf, &rem, "redirect_uri", redirectUri, scratch, 1);
		if (ret >= 0) {
			ret = appendEscapedParam(outBuf, &rem, "scope", scope, scratch, 1);
			if (ret >= 0) {
				appendRaw(outBuf, &rem, "response_type");
				appendRaw(outBuf, &rem, "=");
				appendRaw(outBuf, &rem, "code");
				appendRaw(outBuf, &rem, "&");
				appendRaw(outBuf, &rem, "prompt");
				appendRaw(outBuf, &rem, "=");
				appendRaw(outBuf, &rem, "none");
			}
		}
	}
	s_oauthCtx.alloc->free(scratch, s_oauthCtx.alloc->userCtx);
	return ret;
}

int npOAuthBuildAuthCodeBody(int reqHandle, const char *code, char *outBuf, int outSize)
{
	int rem = outSize - 1;
	if (reqHandle == 0) {
		return NP_OAUTH_ERROR_INVALID_STATE;
	}
	char *scratch = static_cast<char *>(
		s_oauthCtx.alloc->alloc(NP_OAUTH_SCRATCH_SIZE, s_oauthCtx.alloc->userCtx));
	if (scratch == NULL) {
		return NP_OAUTH_ERROR_OUT_OF_MEMORY;
	}
	sceClibMemset(scratch, 0, NP_OAUTH_SCRATCH_SIZE);

	appendRaw(outBuf, &rem, "grant_type");
	appendRaw(outBuf, &rem, "=");
	appendRaw(outBuf, &rem, "authorization_code");
	appendRaw(outBuf, &rem, "&");

	int ret = appendEscapedParam(outBuf, &rem, "client_id", s_oauthCtx.clientId, scratch, 1);
	if (ret >= 0) {
		ret = appendEscapedParam(outBuf, &rem, "client_secret", s_oauthCtx.clientSecret, scratch, 1);
		if (ret >= 0) {
			ret = appendEscapedParam(outBuf, &rem, "redirect_uri", "psvita://local/vsh", scratch, 1);
			if (ret >= 0) {
				ret = appendEscapedParam(outBuf, &rem, "code", code, scratch, 0);
			}
		}
	}
	s_oauthCtx.alloc->free(scratch, s_oauthCtx.alloc->userCtx);
	return ret;
}

__attribute__((noinline)) int npOAuthCheckAborted(NpOAuthRequest *req)
{
	if (req == NULL) {
		return NP_OAUTH_ERROR_INVALID_STATE;
	}
	NpOAuthRequest *held = NULL;
	int ret = findAndHoldRequest(req, &held);
	if (ret >= 0) {
		SceKernelLwMutexWork *mutex = held->mutex;
		sceKernelLockLwMutex(mutex, 1, NULL);
		if (held->aborted != 0) {
			ret = NP_OAUTH_ERROR_ABORTED;
		}
		sceKernelUnlockLwMutex(mutex, 1);
	}
	if (held != NULL) {
		npOAuthReqRelease(req);
	}
	return ret;
}

int npOAuthSendHttpRequest(NpOAuthRequest *req, int reqHandle, int method,
			   const char *url, const void *postData, unsigned int postSize,
			   int headerCount, const char **headerNames, const char **headerValues,
			   int enableKeepalive, int *outReqId, int *outConnId,
			   int *outStatusCode, SceUInt64 *outContentLen, int *outChunked)
{
	if (req == NULL || reqHandle == 0 || url == NULL ||
	    outStatusCode == NULL || outContentLen == NULL || outChunked == NULL) {
		return NP_OAUTH_ERROR_INVALID_ARGUMENT;
	}

	int connId = sceHttpCreateConnectionWithURL(s_oauthCtx.httpTmplId, url, enableKeepalive);
	if (connId <= 0) {
		return connId;
	}
	*outConnId = connId;

	int httpReqId = sceHttpCreateRequestWithURL(connId, method, url, postSize);
	if (httpReqId <= 0) {
		return httpReqId;
	}
	*outReqId = httpReqId;

	int ret = npOAuthReqSetHttpReqId(req, httpReqId);
	if (ret < 0) {
		return ret;
	}
	ret = npOAuthCheckAborted(req);
	if (ret < 0) {
		return ret;
	}
	ret = sceHttpSetAutoRedirect(*outReqId, 0);
	if (ret < 0) {
		return ret;
	}
	for (int i = 0; i < headerCount; ++i) {
		if (headerNames[i] != NULL && headerValues[i] != NULL) {
			ret = sceHttpAddRequestHeader(*outReqId, headerNames[i], headerValues[i], 0);
			if (ret < 0) {
				return ret;
			}
		}
	}
	if (postData != NULL) {
		ret = sceHttpAddRequestHeader(*outReqId, "Content-Type",
					      "application/x-www-form-urlencoded", 0);
		if (ret < 0) {
			return ret;
		}
	}
	ret = sceHttpSendRequest(*outReqId, postData, postSize);
	if (ret != NP_HTTP_ERROR_NO_DATA && ret < 0) {
		if (ret == NP_HTTP_ERROR_SSL) {
			int errNum = 0;
			unsigned int detail = 0;
			sceHttpsGetSslError(*outReqId, &errNum, &detail);
		}
		return ret;
	}
	ret = sceHttpGetStatusCode(*outReqId, outStatusCode);
	if (ret < 0) {
		return ret;
	}
	ret = sceHttpGetResponseContentLength(*outReqId, outContentLen);
	if (ret == 0) {
		*outChunked = 0;
		return 0;
	}
	if (ret == NP_HTTP_ERROR_NO_CONTENT_LENGTH || ret == NP_HTTP_ERROR_CHUNK_ENC) {
		*outChunked = 1;
		return 0;
	}
	*outChunked = 1;
	return ret;
}

extern "C" {
extern int sceHttpDeleteRequest(int reqId);
extern int sceHttpDeleteConnection(int connId);
extern int sceHttpReadData(int reqId, void *data, unsigned int size);
extern int sceHttpGetAllResponseHeaders(int reqId, char **header, unsigned int *headerSize);
extern int sceHttpParseResponseHeader(const char *header, unsigned int headerSize,
				      const char *fieldStr, const char **fieldValue,
				      unsigned int *valueLen);
extern int sce_paf_strtol(const char *nptr, char **endptr, int base);
extern int SceNpCommonPs4_2E65CBA6(const char *src, SceSize srcLen, int *outPadding);
extern int SceNpCommonPs4_4A7DB2EF(const char *src, SceSize srcLen, void *dst, SceSize dstSize);
extern int SceNpCommonPs4_738FF77D(void *parser, const void *schema, void *cb, void *userData);
extern int SceNpCommonPs4_6C941C30(void *parser, const char *json, SceSize len);
extern int SceNpCommonPs4_CAFD09C2(void *parser, const void *table, char *keyBuf, int keySize,
				   void *valBuf, int valSize,
				   int (*cb)(void *, int, int, int, const char *, const void *,
					     int, void *),
				   void *userData);
extern int SceNpCommonPs4_D7AB56B8(void *parser, const void *data, unsigned int len);
}

extern int npAccountCreateRequest(void);
extern int npAccountDestroyRequest(int handle);
extern int npAccountGetTicket(int handle, void *outTicket, unsigned int *outSize);
extern int npManagerGetCachedCredentials(void *outUser, void *outPass, SceUInt64 *outFlags);
extern int npAccountIsSignedIn(void);

extern void npAccountClearSessionWithResult(int result);

static const int kOAuthClearSessionErrors[10] = {
	static_cast<int>(0x8055a814u),
	static_cast<int>(0x82e00014u),
	static_cast<int>(0x82e0001cu),
	static_cast<int>(0x82e0001du),
	static_cast<int>(0x82e0001bu),
	static_cast<int>(0x82e01050u),
	static_cast<int>(0x82e00064u),
	static_cast<int>(0x82e00067u),
	static_cast<int>(0x82e01042u),
	static_cast<int>(0x82e1019au)
};

static __attribute__((noinline)) void npOAuthCheckClearSession(int err)
{
	for (unsigned int i = 0; i < 10u; ++i) {
		if (err == kOAuthClearSessionErrors[i]) {
			npAccountClearSessionWithResult(err);
		}
	}
}

static __attribute__((noinline)) int npOAuthMapHttpError(int statusCode, int hasErrorCode, int errorCode)
{
	int err = static_cast<int>(0x82FFFFFFU);
	if (statusCode == 410 || statusCode == 503) {
		if (statusCode >= 100 && statusCode <= 599) {
			err = static_cast<int>(0x82E10000U | static_cast<unsigned int>(statusCode));
		}
	} else if (hasErrorCode != 0) {
		if (errorCode == -1) {
			if (statusCode >= 100 && statusCode <= 599) {
				err = static_cast<int>(0x82E10000U | static_cast<unsigned int>(statusCode));
			}
		} else if (errorCode >= 0 && errorCode < 0x10000) {
			err = static_cast<int>(0x82E00000U | static_cast<unsigned int>(errorCode));
		}
	} else if (statusCode >= 100 && statusCode <= 599) {
		err = static_cast<int>(0x82E10000U | static_cast<unsigned int>(statusCode));
	}
	npOAuthCheckClearSession(err);
	return err;
}

static __attribute__((noinline)) int npOAuthErrorJsonCallback(void *parser, int type, int depth, int arrayIdx,
				    const char *key, const void *val, int reserved, void *userData)
{
	(void)parser;
	(void)arrayIdx;
	(void)reserved;
	NpOAuthErrorInfo *err = static_cast<NpOAuthErrorInfo *>(userData);
	if (err == NULL) {
		return NP_OAUTH_ERROR_INVALID_ARGUMENT;
	}
	if (depth != 0 && static_cast<unsigned int>(depth) <= 1 && type == 6 && key != NULL && val != NULL) {
		if (sceClibStrncmp(key, "error", 0x20) == 0) {
			err->hasError = 1;
			err->hasErrorCode = 1;
		} else if (sceClibStrncmp(key, "error_description", 0x20) == 0) {
			err->hasErrorCode = 1;
			sceClibMemset(err->errorDesc, 0, sizeof(err->errorDesc));
			const char *strVal = static_cast<const char *const *>(val)[1];
			sceClibStrncpy(err->errorDesc, strVal, sizeof(err->errorDesc) - 1);
		} else if (sceClibStrncmp(key, "error_code", 0x20) == 0) {
			const char *strVal = static_cast<const char *const *>(val)[1];
			err->errorCode = sce_paf_strtol(strVal, NULL, 10);
			err->hasErrorCode = 1;
			err->hasError = 1;
		}
	}
	return 0;
}

static int npOAuthParseIdTokenClaims(const char *json, SceSize jsonLen,
				     NpOAuthIdTokenClaims *outClaims);
static int npOAuthDecodeIdToken(const char *jwt, NpOAuthIdTokenClaims *outClaims);

static __attribute__((noinline)) int npOAuthNpssoJsonCallback(void *parser, int type, int depth, int arrayIdx,
				    const char *key, const void *val, int reserved, void *userData)
{
	NpOAuthNpssoResponse *resp = static_cast<NpOAuthNpssoResponse *>(userData);
	if (resp == NULL) {
		return NP_OAUTH_ERROR_INVALID_STATE;
	}
	if (depth != 0 && static_cast<unsigned int>(depth) <= 1 && type == 6 && key != NULL && val != NULL) {
		if (sceClibStrncmp(key, "npsso_token", 0x20) == 0) {
			sceClibMemset(resp->npssoToken, 0, sizeof(resp->npssoToken));
			const char *strVal = static_cast<const char *const *>(val)[1];
			sceClibStrncpy(resp->npssoToken, strVal, sizeof(resp->npssoToken) - 1);
			resp->err.flags |= 1U;
			return 0;
		}
		if (sceClibStrncmp(key, "id_token", 0x20) == 0) {
			const char *strVal = static_cast<const char *const *>(val)[1];
			return npOAuthDecodeIdToken(strVal, &resp->idToken);
		}
		return npOAuthErrorJsonCallback(parser, type, depth, arrayIdx, key, val,
						reserved, &resp->err);
	}
	return 0;
}

extern "C" long long sce_paf_atoll(const char *str);
extern "C" int sceClibStrncasecmp(const char *lhs, const char *rhs, SceSize len);
extern "C" long long sceClibStrtoll(const char *str, char **endptr, int base);

/* 0x813AAABE */
int npOAuthAccessTokenJsonCallback(void *parser, int type, int depth, int arrayIdx,
				   const char *key, const void *val, int reserved,
				   void *userData)
{
	NpOAuthAccessTokenResponse *resp =
		static_cast<NpOAuthAccessTokenResponse *>(userData);
	if (resp == NULL) {
		return static_cast<int>(0x80559C02U);
	}
	int ret = 0;
	if (depth != 0 && static_cast<unsigned int>(depth) <= 1 && type == 6 &&
	    key != NULL && val != NULL) {
		if (sceClibStrncmp(key, "expires_in", 0x20) == 0) {
			const char *strVal = static_cast<const char *const *>(val)[1];
			long long seconds = sce_paf_atoll(strVal);
			SceRtcTick tick;
			ret = sceRtcGetCurrentNetworkTick(&tick);
			if (ret >= 0) {
				ret = sceRtcTickAddSeconds(&resp->expireTick, &tick, seconds);
			}
			resp->err.flags |= 1U;
		} else if (sceClibStrncmp(key, "token_type", 0x20) == 0) {
			resp->err.flags |= 2U;
		} else if (sceClibStrncmp(key, "access_token", 0x20) == 0) {
			sceClibMemset(resp->accessToken, 0, sizeof(resp->accessToken));
			const char *strVal = static_cast<const char *const *>(val)[1];
			sceClibStrncpy(resp->accessToken, strVal, sizeof(resp->accessToken) - 1);
			resp->err.flags |= 8U;
		} else if (sceClibStrncmp(key, "scope", 0x20) == 0) {
			resp->err.flags |= 0x10U;
		} else if (sceClibStrncmp(key, "id_token", 0x20) == 0) {
			/* accepted; claims parsed separately by npOAuthIdTokenJsonCallback */
		} else {
			return npOAuthErrorJsonCallback(parser, type, depth, arrayIdx, key, val,
							reserved, &resp->err);
		}
	}
	return ret;
}

/* 0x813AACD0 */
int npOAuthIdTokenJsonCallback(void *parser, int type, int depth, int arrayIdx,
			       const char *key, const void *val, int reserved,
			       void *userData)
{
	(void)parser;
	(void)arrayIdx;
	(void)reserved;
	NpOAuthIdTokenClaims *claims = static_cast<NpOAuthIdTokenClaims *>(userData);
	if (claims == NULL) {
		return static_cast<int>(0x80550003U);
	}
	if (depth != 0 && static_cast<unsigned int>(depth) <= 1 && type == 6 &&
	    key != NULL && val != NULL &&
	    sceClibStrncasecmp(key, "auth_time", 0x20) != 0 &&
	    sceClibStrncasecmp(key, "iat", 0x20) != 0 &&
	    sceClibStrncasecmp(key, "exp", 0x20) != 0 &&
	    sceClibStrncasecmp(key, "iss", 0x20) != 0) {
		if (sceClibStrncasecmp(key, "env_iss_id", 0x20) == 0) {
			const char *strVal = static_cast<const char *>(val) + 4;
			long long issuerId = sceClibStrtoll(strVal, NULL, 10);
			if (claims->outEnvIssuerId != NULL) {
				*claims->outEnvIssuerId = static_cast<int>(issuerId);
			}
			claims->flags |= 1U;
		} else if (sceClibStrncasecmp(key, "user_id", 0x20) != 0 &&
			   sceClibStrncasecmp(key, "aud", 0x20) != 0 &&
			   sceClibStrncasecmp(key, "acr", 0x20) != 0 &&
			   sceClibStrncasecmp(key, "acct_id", 0x20) != 0 &&
			   sceClibStrncasecmp(key, "ctry_code", 0x20) != 0 &&
			   sceClibStrncasecmp(key, "lang", 0x20) != 0 &&
			   sceClibStrncasecmp(key, "comm_domain", 0x20) != 0 &&
			   sceClibStrncasecmp(key, "online_id", 0x20) != 0 &&
			   sceClibStrncasecmp(key, "dob", 0x20) != 0) {
			sceClibStrncasecmp(key, "age", 0x20);
		}
	}
	return 0;
}

static inline __attribute__((always_inline)) int npOAuthParseJsonHttpBody(NpOAuthRequest *req, int statusCode, int chunked,
				    SceUInt64 contentLen, const void *schemaTable,
				    void *valBuf, int valBufSize,
				    int (*cb)(void *, int, int, int, const char *, const void *,
					      int, void *),
				    NpOAuthErrorInfo *errInfo)
{
	char keyBuf[128];
	SceUInt8 parser[208];
	char chunk[512];
	SceUInt32 remaining = chunked ? 512U : static_cast<SceUInt32>(contentLen);

	sceClibMemset(keyBuf, 0, sizeof(keyBuf));
	int ret = SceNpCommonPs4_CAFD09C2(parser, schemaTable, keyBuf, sizeof(keyBuf),
					  valBuf, valBufSize, cb, errInfo);
	if (ret < 0) {
		return ret;
	}
	do {
		if (req->aborted != 0) {
			return NP_OAUTH_ERROR_ABORTED;
		}
		unsigned int toRead = (remaining > sizeof(chunk)) ? sizeof(chunk) : remaining;
		int readBytes = sceHttpReadData(req->httpReqId, chunk, toRead);
		ret = readBytes;
		if (readBytes < 0) {
			if (readBytes == NP_HTTP_ERROR_SSL) {
				int errNum = 0;
				unsigned int detail = 0;
				sceHttpsGetSslError(req->httpReqId, &errNum, &detail);
			}
			return readBytes;
		}
		if (readBytes == 0) {
			break;
		}
		if (!chunked) {
			remaining -= static_cast<SceUInt32>(readBytes);
		}
		int parseRet = SceNpCommonPs4_D7AB56B8(parser, chunk,
						       static_cast<unsigned int>(readBytes));
		if (parseRet < 0) {
			return parseRet;
		}
	} while ((chunked || remaining != 0) && ret >= 0);

	if (!chunked && remaining != 0) {
		return NP_OAUTH_ERROR_INVALID_RESPONSE;
	}
	if (errInfo->hasError != 0) {
		return npOAuthMapHttpError(statusCode, errInfo->hasErrorCode, errInfo->errorCode);
	}
	if ((errInfo->flags & 1U) == 0) {
		return NP_OAUTH_ERROR_INVALID_RESPONSE;
	}
	return (ret >= 0) ? 0 : ret;
}

/* 0x813AA8A4 */
static __attribute__((noinline)) int npOAuthParseIdTokenClaims(
	const char *json, SceSize jsonLen, NpOAuthIdTokenClaims *outClaims)
{
	static const char *const kIdTokenKeys[2] = { "\x01", "\x01" };
	static const struct {
		const char *const *keys;
		SceSize count;
	} kIdTokenSchema = { kIdTokenKeys, 2 };

	unsigned char parser[0x740];
	int ret = SceNpCommonPs4_738FF77D(
		parser, &kIdTokenSchema,
		reinterpret_cast<void *>(&npOAuthIdTokenJsonCallback), outClaims);
	if (ret >= 0) {
		ret = SceNpCommonPs4_6C941C30(parser, json, jsonLen);
		if (ret >= 0 && (outClaims->flags & 1U) == 0) {
			return static_cast<int>(0x80559C05U);
		}
	}
	return ret;
}

/* 0x813AAE74 */
static __attribute__((noinline)) int npOAuthDecodeIdToken(
	const char *jwt, NpOAuthIdTokenClaims *outClaims)
{
	const SceSize kMaxPayload = 0x1001U;
	NpOAuthAllocatorVtbl *alloc = s_oauthCtx.alloc;
	char *encoded = static_cast<char *>(alloc->alloc(kMaxPayload, alloc->userCtx));
	if (encoded == NULL) {
		return static_cast<int>(0x80559C03U);
	}
	sceClibMemset(encoded, 0, kMaxPayload);

	int ret = static_cast<int>(0x80559C03U);
	char *decoded = static_cast<char *>(alloc->alloc(kMaxPayload, alloc->userCtx));
	if (decoded != NULL) {
		sceClibMemset(decoded, 0, kMaxPayload);
		NpOAuthIdTokenClaims claims;
		sceClibMemset(&claims, 0, sizeof(claims));
		(void)outClaims;

		if (jwt == NULL) {
			ret = NP_OAUTH_ERROR_INVALID_ARGUMENT;
		} else {
			ret = 0;
			int dotCount = 0;
			SceSize outLen = 0;
			for (SceSize idx = 0; idx < kMaxPayload && jwt[idx] != '\0'; ++idx) {
				char ch = jwt[idx];
				if (ch == '.') {
					++dotCount;
				} else if (dotCount == 1) {
					encoded[outLen++] = ch;
					if (outLen >= kMaxPayload - 1U) {
						ret = static_cast<int>(0x80559C03U);
						break;
					}
				} else if (dotCount == 2) {
					break;
				} else if (dotCount > 2 || dotCount < 0) {
					ret = static_cast<int>(0x80559C02U);
				}
			}
		}

		if (ret >= 0) {
			SceSize encLen = sceClibStrnlen(encoded, kMaxPayload);
			int padding = 0;
			int decSize = SceNpCommonPs4_2E65CBA6(encoded, encLen, &padding);
			if (static_cast<SceSize>(decSize) <= kMaxPayload) {
				sceClibMemset(decoded, 0, static_cast<SceSize>(decSize));
				int decLen = SceNpCommonPs4_4A7DB2EF(encoded, encLen, decoded, kMaxPayload);
				if (decLen >= 0) {
					alloc->free(encoded, alloc->userCtx);
					encoded = NULL;
					ret = npOAuthParseIdTokenClaims(
						decoded, static_cast<SceSize>(decLen), &claims);
				} else {
					ret = decLen;
				}
			} else {
				ret = static_cast<int>(0x80559C02U);
			}
		}
		alloc->free(decoded, alloc->userCtx);
	}
	if (encoded != NULL) {
		alloc->free(encoded, alloc->userCtx);
	}
	return ret;
}

/* 0x813A9F60 */
static __attribute__((noinline)) int npOAuthParseAccessTokenResponse(
	NpOAuthRequest *req, int statusCode, int chunked, SceUInt64 contentLen,
	NpOAuthAccessTokenResponse *outResp)
{
	SceUInt8 keyBuf[0x80];
	SceUInt8 valBuf[0x600];

	sceClibMemset(keyBuf, 0, sizeof(keyBuf));
	sceClibMemset(valBuf, 0, sizeof(valBuf));
	outResp->err.statusCode = statusCode;
	if (statusCode < 200 || statusCode > 207) {
		outResp->err.hasError = 1;
	}
	int ret = npOAuthParseJsonHttpBody(req, statusCode, chunked, contentLen, NULL,
					   valBuf, sizeof(valBuf),
					   npOAuthAccessTokenJsonCallback, &outResp->err);
	if (ret >= 0 && outResp->err.hasError == 0) {
		SceUInt32 flags = outResp->err.flags;
		if ((flags & 1U) == 0 || (flags & 2U) == 0 ||
		    (flags & 8U) == 0 || (flags & 0x10U) == 0) {
			ret = static_cast<int>(0x80559C05U);
		}
	}
	return ret;
}

static __attribute__((noinline)) int npOAuthParseNpssoResponse(NpOAuthRequest *req, int statusCode, int chunked,
				     SceUInt64 contentLen, NpOAuthNpssoResponse *outResp)
{
	NpOAuthAllocatorVtbl *alloc = s_oauthCtx.alloc;
	void *valBuf = alloc->alloc(0x1001, alloc->userCtx);
	if (valBuf == NULL) {
		return NP_OAUTH_ERROR_OUT_OF_MEMORY;
	}
	sceClibMemset(valBuf, 0, 0x1001);
	outResp->err.statusCode = statusCode;
	if (statusCode < 200 || statusCode > 207) {
		outResp->err.hasError = 1;
	}
	int ret = npOAuthParseJsonHttpBody(req, statusCode, chunked, contentLen, NULL,
					   valBuf, 0x1001, npOAuthNpssoJsonCallback,
					   &outResp->err);
	alloc->free(valBuf, alloc->userCtx);
	return ret;
}

/* 0x813AA28E */
static __attribute__((noinline)) int npOAuthParseRedirectLocation(
	int unusedArg, const void *uri, SceSize uriLen,
	int *outHasErrorCode, int *outErrorCode,
	int *outHasError, char *outError, SceSize outErrorLen,
	char *outErrorDesc, SceSize outErrorDescLen,
	int *outHasState, char *outState, SceSize outStateLen)
{
	(void)unusedArg;
	SceSize require = 0;
	SceSize parsedSize = 0;
	SceHttpUriElement elem;
	char valBuf[256];

	NpOAuthAllocatorVtbl *alloc = npOAuthGetContext()->alloc;
	if (outHasErrorCode == NULL || outErrorCode == NULL || outHasError == NULL ||
	    outError == NULL || outHasState == NULL || outState == NULL) {
		return NP_OAUTH_ERROR_INVALID_ARGUMENT;
	}
	if (uriLen == 0 || uriLen > 0x2000U) {
		return NP_OAUTH_ERROR_INVALID_STATE;
	}

	*outHasErrorCode = 0;
	*outErrorCode = 0;
	*outHasError = 0;
	*outHasState = 0;

	char *uriCopy = static_cast<char *>(alloc->alloc(uriLen + 1U, alloc->userCtx));
	if (uriCopy == NULL) {
		return NP_OAUTH_ERROR_OUT_OF_MEMORY;
	}
	sceClibMemset(uriCopy, 0, uriLen + 1U);
	sceClibMemcpy_safe(uriCopy, uri, uriLen);

	void *parsePool = NULL;
	int ret = sceHttpUriParse(NULL, uriCopy, NULL, &require, 0);
	if (ret >= 0) {
		parsePool = alloc->alloc(require, alloc->userCtx);
		if (parsePool == NULL) {
			ret = NP_OAUTH_ERROR_OUT_OF_MEMORY;
		} else {
			ret = sceHttpUriParse(&elem, uriCopy, parsePool, &parsedSize, require);
			if (ret >= 0 && elem.query != NULL) {
				SceSize queryLen = sceClibStrnlen(elem.query, uriLen);
				for (SceSize i = 0; i < queryLen && elem.query[i] != '\0'; ++i) {
					char ch = elem.query[i];
					if (ch == '?' || ch == '&') {
						continue;
					}
					if (sceClibStrncmp(&elem.query[i], "code=", 5U) == 0) {
						i += 5U;
						int n = 0;
						while (elem.query[i] != '&' && elem.query[i] != '\0') {
							valBuf[n++] = elem.query[i++];
							if (n >= 256) {
								ret = NP_OAUTH_ERROR_BUFFER_TOO_SMALL;
								break;
							}
						}
						if (ret < 0) {
							break;
						}
						valBuf[n] = '\0';
					}
					if (sceClibStrncmp(&elem.query[i], "error=", 6U) == 0) {
						i += 6U;
						int n = 0;
						while (elem.query[i] != '&' && elem.query[i] != '\0') {
							valBuf[n++] = elem.query[i++];
							if (n >= 256) {
								ret = NP_OAUTH_ERROR_BUFFER_TOO_SMALL;
								break;
							}
						}
						if (ret < 0) {
							break;
						}
						valBuf[n] = '\0';
						*outHasError = 1;
						sceClibStrncpy(outError, valBuf, outErrorLen);
					}
					if (sceClibStrncmp(&elem.query[i], "error_code=", 11U) == 0) {
						i += 11U;
						int n = 0;
						while (elem.query[i] != '&' && elem.query[i] != '\0') {
							valBuf[n++] = elem.query[i++];
							if (n >= 256) {
								ret = NP_OAUTH_ERROR_BUFFER_TOO_SMALL;
								break;
							}
						}
						if (ret < 0) {
							break;
						}
						valBuf[n] = '\0';
						*outHasErrorCode = 1;
						*outErrorCode = SceNpCommonPs4_32155BF8(valBuf, NULL, 10);
					}
					if (sceClibStrncmp(&elem.query[i], "error_description=", 18U) == 0) {
						i += 18U;
						int n = 0;
						while (elem.query[i] != '&' && elem.query[i] != '\0') {
							valBuf[n++] = elem.query[i++];
							if (n >= 256) {
								ret = NP_OAUTH_ERROR_BUFFER_TOO_SMALL;
								break;
							}
						}
						if (ret < 0) {
							break;
						}
						valBuf[n] = '\0';
						sceClibStrncpy(outErrorDesc, valBuf, outErrorDescLen);
					}
					if (sceClibStrncmp(&elem.query[i], "state=", 6U) == 0) {
						i += 6U;
						int n = 0;
						while (elem.query[i] != '&' && elem.query[i] != '\0') {
							valBuf[n++] = elem.query[i++];
							if (n >= 256) {
								ret = NP_OAUTH_ERROR_BUFFER_TOO_SMALL;
								break;
							}
						}
						if (ret < 0) {
							break;
						}
						valBuf[n] = '\0';
						*outHasState = 1;
						sceClibStrncpy(outState, valBuf, outStateLen - 1U);
					}
				}
			}
		}
		if (parsePool != NULL) {
			alloc->free(parsePool, alloc->userCtx);
		}
	}
	alloc->free(uriCopy, alloc->userCtx);
	return ret;
}

/* 0x813AA916 */
static __attribute__((noinline)) int npOAuthParseAccessTokenWrapper(
	NpOAuthRequest *req, int statusCode, int chunked, SceUInt64 contentLen,
	NpOAuthAccessTokenResponse *outResp)
{
	NpOAuthAccessTokenResponse localResp;
	sceClibMemset(&localResp, 0, sizeof(localResp));
	int ret = npOAuthParseAccessTokenResponse(req, statusCode, chunked, contentLen, &localResp);
	if (ret >= 0) {
		*outResp = localResp;
	}
	return ret;
}

static __attribute__((noinline)) int npOAuthParseAuthorizeResponse(NpOAuthRequest *req, int statusCode, int chunked,
					 SceUInt64 contentLen, NpOAuthAuthorizeResponse *outResp)
{
	char *headers = NULL;
	unsigned int headerSize = 0;
	const char *location = NULL;
	unsigned int locationLen = 0;
	const char *grantCode = NULL;
	unsigned int grantCodeLen = 0;

	outResp->err.statusCode = statusCode;
	if (statusCode != 302) {
		outResp->err.hasError = 1;
	}
	int ret = sceHttpGetAllResponseHeaders(req->httpReqId, &headers, &headerSize);
	if (ret < 0) {
		return ret;
	}
	ret = sceHttpParseResponseHeader(headers, headerSize, "Location", &location, &locationLen);
	if (ret >= 0) {
		int hasState = 0;
		char stateBuf[128];
		sceClibMemset(stateBuf, 0, sizeof(stateBuf));
		npOAuthParseRedirectLocation(
			0, location, locationLen,
			&outResp->err.hasErrorCode, &outResp->err.errorCode,
			&outResp->err.hasError, outResp->err.padding, sizeof(outResp->err.padding),
			outResp->err.errorDesc, sizeof(outResp->err.errorDesc),
			&hasState, stateBuf, sizeof(stateBuf));
		if (sceHttpParseResponseHeader(headers, headerSize, "X-NP-GRANT-CODE",
					       &grantCode, &grantCodeLen) >= 0) {
			if (grantCodeLen > 0x80) {
				return NP_OAUTH_ERROR_BUFFER_TOO_SMALL;
			}
			sceClibStrncpy(outResp->grantCode, grantCode, grantCodeLen);
			return 0;
		}
		if (outResp->err.hasError != 0) {
			return npOAuthMapHttpError(statusCode, outResp->err.hasErrorCode,
						   outResp->err.errorCode);
		}
		return NP_OAUTH_ERROR_INVALID_RESPONSE;
	}
	if (outResp->err.hasError != 0) {
		char valBuf[1536];
		sceClibMemset(valBuf, 0, sizeof(valBuf));
		return npOAuthParseJsonHttpBody(req, statusCode, chunked, contentLen, NULL,
						valBuf, sizeof(valBuf), npOAuthErrorJsonCallback,
						&outResp->err);
	}
	return ret;
}

static int npOAuthEnsureTicket(NpOAuthRequest *req)
{
	if (npAccountIsSignedIn() == 0) {
		return NP_OAUTH_ERROR_SIGNED_OUT;
	}
	NpOAuthRequest *held = NULL;
	unsigned int ticketSize = 0;
	int ret = findAndHoldRequest(req, &held);
	if (ret < 0) {
		return ret;
	}
	int ticketHandle = npAccountCreateRequest();
	ret = ticketHandle;
	if (ticketHandle >= 0) {
		ret = npOAuthReqSetTicketHandle(req, ticketHandle);
		if (ret >= 0) {
			ret = npAccountGetTicket(ticketHandle, NULL, &ticketSize);
		}
	} else {
		ticketHandle = 0;
	}
	npOAuthReqClearTicketHandle(req);
	if (ticketHandle != 0) {
		npAccountDestroyRequest(ticketHandle);
	}
	npOAuthReqRelease(req);
	return ret;
}

static int npOAuthEnsureConsoleToken(NpOAuthRequest *req, NpOAuthConsoleToken *outToken)
{
	NpOAuthRequest *held = NULL;
	int allocOpt = reinterpret_cast<int>(s_oauthCtx.alloc);
	int ret = findAndHoldRequest(req, &held);
	if (ret < 0) {
		return ret;
	}
	int ctHandle = npOAuthConsoleTokenCreate(&allocOpt);
	ret = ctHandle;
	if (ctHandle >= 0) {
		ret = npOAuthReqSetConsoleTokenHandle(req, ctHandle);
		if (ret >= 0) {
			ret = npOAuthConsoleTokenGet(ctHandle, outToken, false);
		}
	} else {
		ctHandle = 0;
	}
	npOAuthReqClearConsoleTokenHandle(req);
	if (ctHandle != 0) {
		npOAuthConsoleTokenDestroy(ctHandle);
	}
	npOAuthReqRelease(req);
	return ret;
}

static int npOAuthFetchNpssoToken(NpOAuthRequest *req, const char *consoleToken)
{
	NpOAuthRequest *held = NULL;
	int ret = findAndHoldRequest(req, &held);
	if (ret < 0) {
		return ret;
	}
	int httpReqId = 0;
	int connId = 0;
	int statusCode = 0;
	SceUInt64 contentLen = 0;
	int chunked = 0;
	NpOAuthAllocatorVtbl *alloc = s_oauthCtx.alloc;

	char *url = static_cast<char *>(alloc->alloc(NP_OAUTH_SCRATCH_SIZE, alloc->userCtx));
	if (url == NULL) {
		ret = NP_OAUTH_ERROR_OUT_OF_MEMORY;
	} else {
		sceClibMemset(url, 0, NP_OAUTH_SCRATCH_SIZE);
		ret = npOAuthBuildUrl(url, NP_OAUTH_SCRATCH_SIZE, "https://",
				      "/2.0/oauth/token", NULL);
		if (ret >= 0) {
			char *body = static_cast<char *>(
				alloc->alloc(NP_OAUTH_SCRATCH_SIZE, alloc->userCtx));
			if (body == NULL) {
				ret = NP_OAUTH_ERROR_OUT_OF_MEMORY;
			} else {
				sceClibMemset(body, 0, NP_OAUTH_SCRATCH_SIZE);
				char user[72];
				char pass[36];
				SceUInt64 credFlags = 0;
				ret = npManagerGetCachedCredentials(user, pass, &credFlags);
				if (ret >= 0) {
					ret = npOAuthBuildTokenBody(reinterpret_cast<int>(held),
								    s_oauthCtx.clientId,
								    s_oauthCtx.clientSecret,
								    user, pass, body,
								    NP_OAUTH_SCRATCH_SIZE);
					if (ret >= 0) {
						const char *hdrNames[1] = { "X-NP-CONSOLE-TOKEN" };
						const char *hdrVals[1] = { consoleToken };
						unsigned int bodyLen =
							sceClibStrnlen(body, 0x7FFFFFFFU);
						ret = npOAuthSendHttpRequest(
							req, reinterpret_cast<int>(held), 1, url,
							body, bodyLen, 1, hdrNames, hdrVals, 0,
							&httpReqId, &connId, &statusCode,
							&contentLen, &chunked);
						if (ret >= 0) {
							NpOAuthNpssoResponse resp;
							sceClibMemset(&resp, 0, sizeof(resp));
							ret = npOAuthParseNpssoResponse(
								held, statusCode, chunked,
								contentLen, &resp);
							if (ret >= 0) {
								SceKernelLwMutexWork *m =
									s_oauthCtx.mutex;
								sceKernelLockLwMutex(m, 1, NULL);
								sceClibMemcpy_safe(
									&s_consoleToken[1],
									resp.npssoToken, 0x410);
								s_consoleToken[0] = 1;
								sceKernelUnlockLwMutex(m, 1);
								sceKernelLockLwMutex(m, 1, NULL);
								sceClibMemcpy_safe(&s_issuerId,
										   &resp.reserved,
										   sizeof(s_issuerId));
								sceKernelUnlockLwMutex(m, 1);
							}
						}
					}
				}
				alloc->free(body, alloc->userCtx);
			}
		}
		alloc->free(url, alloc->userCtx);
	}
	npOAuthReqClearHttpReqId(req);
	if (httpReqId > 0) {
		sceHttpDeleteRequest(httpReqId);
	}
	if (connId > 0) {
		sceHttpDeleteConnection(connId);
	}
	if (held != NULL) {
		npOAuthReqRelease(req);
	}
	if (npOAuthCheckAborted(req) == NP_OAUTH_ERROR_ABORTED) {
		return NP_OAUTH_ERROR_ABORTED;
	}
	return ret;
}

static int npOAuthRequestAuthCode(NpOAuthRequest *req, const char *consoleToken,
				  const char *clientId, const char *redirectUri,
				  const char *scope, char *outGrantCode)
{
	char cookie[1044];
	SceKernelLwMutexWork *mutex = s_oauthCtx.mutex;
	sceKernelLockLwMutex(mutex, 1, NULL);
	sceClibMemcpy_safe(cookie, &s_consoleToken[1], 0x410);
	sceKernelUnlockLwMutex(mutex, 1);

	NpOAuthRequest *held = NULL;
	int ret = findAndHoldRequest(req, &held);
	if (ret < 0) {
		return ret;
	}

	int httpReqId = 0;
	int connId = 0;
	int statusCode = 0;
	SceUInt64 contentLen = 0;
	int chunked = 0;
	NpOAuthAllocatorVtbl *alloc = s_oauthCtx.alloc;

	char *url = static_cast<char *>(alloc->alloc(NP_OAUTH_SCRATCH_SIZE, alloc->userCtx));
	if (url == NULL) {
		ret = NP_OAUTH_ERROR_OUT_OF_MEMORY;
	} else {
		sceClibMemset(url, 0, NP_OAUTH_SCRATCH_SIZE);
		char *query = static_cast<char *>(
			alloc->alloc(NP_OAUTH_SCRATCH_SIZE, alloc->userCtx));
		if (query == NULL) {
			ret = NP_OAUTH_ERROR_OUT_OF_MEMORY;
		} else {
			sceClibMemset(query, 0, NP_OAUTH_SCRATCH_SIZE);
			ret = npOAuthBuildAuthQuery(clientId, redirectUri, scope,
						    query, NP_OAUTH_SCRATCH_SIZE);
			if (ret >= 0) {
				ret = npOAuthBuildUrl(url, NP_OAUTH_SCRATCH_SIZE, "https://",
						      "/2.0/oauth/authorize", query);
			}
			alloc->free(query, alloc->userCtx);
		}
		if (ret >= 0) {
			const char *hdrNames[2] = { "Cookie", "X-NP-CONSOLE-TOKEN" };
			const char *hdrVals[2] = { cookie, consoleToken };
			ret = npOAuthSendHttpRequest(req, reinterpret_cast<int>(held), 0, url,
						     NULL, 0, 2, hdrNames, hdrVals, 0,
						     &httpReqId, &connId, &statusCode,
						     &contentLen, &chunked);
			if (ret >= 0) {
				NpOAuthAuthorizeResponse resp;
				sceClibMemset(&resp, 0, sizeof(resp));
				ret = npOAuthParseAuthorizeResponse(held, statusCode, chunked,
								    contentLen, &resp);
				if (ret >= 0) {
					sceClibMemcpy_safe(outGrantCode, resp.grantCode, 0x88);
				}
			}
		}
		alloc->free(url, alloc->userCtx);
	}
	npOAuthReqClearHttpReqId(req);
	if (httpReqId > 0) {
		sceHttpDeleteRequest(httpReqId);
	}
	if (connId > 0) {
		sceHttpDeleteConnection(connId);
	}
	if (held != NULL) {
		npOAuthReqRelease(req);
	}
	if (npOAuthCheckAborted(req) == NP_OAUTH_ERROR_ABORTED) {
		return NP_OAUTH_ERROR_ABORTED;
	}
	return ret;
}

static __attribute__((always_inline)) int npOAuthGetAuthCodeCommon(int reqHandle, const char *clientId, const char *scope,
				    const char *redirectUri, void *outCode, int *outIssuerId)
{
	NpOAuthRequest *req = reinterpret_cast<NpOAuthRequest *>(reqHandle);
	if (req == NULL || clientId == NULL || outCode == NULL || outIssuerId == NULL) {
		return NP_OAUTH_ERROR_INVALID_STATE;
	}
	NpOAuthConsoleToken consoleToken;
	sceClibMemset(&consoleToken, 0, sizeof(consoleToken));

	NpOAuthRequest *held = NULL;
	int ret = findAndHoldRequest(req, &held);
	if (ret < 0) {
		return ret;
	}
	{
		NpOAuthScopedLock reqLock(req);
		if (npOAuthReqIsRunning(req) != 0) {
			npOAuthReqRelease(req);
			return NP_OAUTH_ERROR_INVALID_STATE;
		}
		npOAuthReqSetRunning(req);
	}

	ret = npOAuthEnsureTicket(req);
	if (ret >= 0) {
		ret = npOAuthEnsureConsoleToken(req, &consoleToken);
		if (ret >= 0) {
			SceKernelLwMutexWork *mutex = s_oauthCtx.mutex;
			sceKernelLockLwMutex(mutex, 1, NULL);
			int hasNpsso = s_consoleToken[0];
			sceKernelUnlockLwMutex(mutex, 1);
			if (hasNpsso == 0) {
				ret = npOAuthFetchNpssoToken(req, consoleToken.token);
			}
			if (ret >= 0) {
				ret = npOAuthRequestAuthCode(req, consoleToken.token, clientId,
							     redirectUri, scope,
							     static_cast<char *>(outCode));
				if (ret == NP_OAUTH_ERROR_INVALID_TOKEN) {
					clearConsoleTokenLocked();
					ret = npOAuthFetchNpssoToken(req, consoleToken.token);
					if (ret >= 0) {
						ret = npOAuthRequestAuthCode(
							req, consoleToken.token, clientId,
							redirectUri, scope,
							static_cast<char *>(outCode));
					}
				}
				if (ret >= 0) {
					sceKernelLockLwMutex(mutex, 1, NULL);
					*outIssuerId = static_cast<int>(s_issuerId);
					sceKernelUnlockLwMutex(mutex, 1);
					if (npAccountIsSignedIn() == 0) {
						ret = NP_OAUTH_ERROR_SIGNED_OUT;
					}
				}
			}
		}
	}
	npOAuthReqRelease(req);
	return ret;
}

int npOAuthGetAuthorizationCode(int reqHandle, const NpOAuthAuthCodeRequest *authReq,
				struct SceNpAuthorizationCode *outCode, int *outIssuerId)
{
	if (authReq == NULL) {
		return NP_OAUTH_ERROR_INVALID_STATE;
	}
	return npOAuthGetAuthCodeCommon(reqHandle, authReq->clientId, authReq->scope,
					"orbis://games", outCode, outIssuerId);
}

int npOAuthGetAuthorizationCodeWithRedirect(int reqHandle,
					    const NpOAuthAuthCodeWithRedirectRequest *authReq,
					    struct SceNpAuthorizationCode *outCode,
					    int *outIssuerId)
{
	if (authReq == NULL) {
		return NP_OAUTH_ERROR_INVALID_STATE;
	}
	return npOAuthGetAuthCodeCommon(reqHandle, authReq->clientId, authReq->scope,
					authReq->redirectUri, outCode, outIssuerId);
}

int npOAuthGetAccessToken(int reqHandle, void *outToken)
{
	NpOAuthRequest *req = reinterpret_cast<NpOAuthRequest *>(reqHandle);
	if (req == NULL || outToken == NULL) {
		return NP_OAUTH_ERROR_INVALID_STATE;
	}
	NpOAuthConsoleToken consoleToken;
	char grantCode[136];
	sceClibMemset(&consoleToken, 0, sizeof(consoleToken));
	sceClibMemset(grantCode, 0, sizeof(grantCode));

	NpOAuthRequest *held = NULL;
	int ret = findAndHoldRequest(req, &held);
	if (ret < 0) {
		return ret;
	}
	{
		NpOAuthScopedLock reqLock(req);
		if (npOAuthReqIsRunning(req) != 0) {
			npOAuthReqRelease(req);
			return NP_OAUTH_ERROR_INVALID_STATE;
		}
		npOAuthReqSetRunning(req);
	}

	ret = npOAuthEnsureTicket(req);
	if (ret >= 0) {
		SceRtcTick tick;
		bool needRefresh = (sceRtcGetCurrentNetworkTick(&tick) < 0);
		SceKernelLwMutexWork *mutex = s_oauthCtx.mutex;
		sceKernelLockLwMutex(mutex, 1, NULL);
		if (s_tokenCache.expireTick != 0 &&
		    s_tokenCache.expireTick >= tick.tick &&
		    (s_tokenCache.expireTick - tick.tick) >= NP_OAUTH_TOKEN_EXPIRY_MARGIN) {
			sceClibMemcpy_safe(outToken, &s_tokenCache, NP_OAUTH_TOKEN_CACHE_SIZE);
		} else {
			needRefresh = true;
		}
		sceKernelUnlockLwMutex(mutex, 1);

		if (needRefresh) {
			ret = npOAuthEnsureConsoleToken(req, &consoleToken);
			if (ret >= 0) {
				sceKernelLockLwMutex(mutex, 1, NULL);
				int hasNpsso = s_consoleToken[0];
				sceKernelUnlockLwMutex(mutex, 1);
				if (hasNpsso == 0) {
					ret = npOAuthFetchNpssoToken(req, consoleToken.token);
				}
				if (ret >= 0) {
					ret = npOAuthRequestAuthCode(
						req, consoleToken.token,
						"c397a7a8-2b14-402c-b71c-ff9b5dcd5994",
						"psvita://local/vsh",
						"openid,kamaji:social_get_graph,"
						"kamaji:get_account_hash,"
						"user:account.identityMapper",
						grantCode);
					if (ret == NP_OAUTH_ERROR_INVALID_TOKEN) {
						clearConsoleTokenLocked();
						ret = npOAuthFetchNpssoToken(req, consoleToken.token);
						if (ret >= 0) {
							ret = npOAuthRequestAuthCode(
								req, consoleToken.token,
								"c397a7a8-2b14-402c-b71c-ff9b5dcd5994",
								"psvita://local/vsh", "openid",
								grantCode);
						}
					}
				}
			}
			if (ret >= 0) {
				NpOAuthRequest *innerHeld = NULL;
				ret = findAndHoldRequest(req, &innerHeld);
				if (ret >= 0) {
					int httpReqId = 0;
					int connId = 0;
					int statusCode = 0;
					SceUInt64 contentLen = 0;
					int chunked = 0;
					NpOAuthAllocatorVtbl *alloc = s_oauthCtx.alloc;
					char *url = static_cast<char *>(
						alloc->alloc(NP_OAUTH_SCRATCH_SIZE, alloc->userCtx));
					if (url == NULL) {
						ret = NP_OAUTH_ERROR_OUT_OF_MEMORY;
					} else {
						sceClibMemset(url, 0, NP_OAUTH_SCRATCH_SIZE);
						ret = npOAuthBuildUrl(url, NP_OAUTH_SCRATCH_SIZE,
								      "https://", "/2.0/oauth/token",
								      NULL);
						if (ret >= 0) {
							char *body = static_cast<char *>(
								alloc->alloc(NP_OAUTH_SCRATCH_SIZE,
									     alloc->userCtx));
							if (body == NULL) {
								ret = NP_OAUTH_ERROR_OUT_OF_MEMORY;
							} else {
								sceClibMemset(body, 0,
									      NP_OAUTH_SCRATCH_SIZE);
								ret = npOAuthBuildAuthCodeBody(
									reinterpret_cast<int>(
										innerHeld),
									grantCode, body,
									NP_OAUTH_SCRATCH_SIZE);
								if (ret >= 0) {
									unsigned int bodyLen =
										sceClibStrnlen(
											body,
											0x7FFFFFFFU);
									ret = npOAuthSendHttpRequest(
										req,
										reinterpret_cast<int>(
											innerHeld),
										1, url, body,
										bodyLen, 0, NULL,
										NULL, 0, &httpReqId,
										&connId,
										&statusCode,
										&contentLen,
										&chunked);
									if (ret >= 0) {
										NpOAuthAccessTokenResponse tokenResp;
										sceClibMemset(&tokenResp, 0, sizeof(tokenResp));
										ret = npOAuthParseAccessTokenWrapper(
											innerHeld, statusCode, chunked,
											contentLen, &tokenResp);
									}
								}
								alloc->free(body, alloc->userCtx);
							}
						}
						alloc->free(url, alloc->userCtx);
					}
					npOAuthReqClearHttpReqId(req);
					if (httpReqId > 0) {
						sceHttpDeleteRequest(httpReqId);
					}
					if (connId > 0) {
						sceHttpDeleteConnection(connId);
					}
					if (innerHeld != NULL) {
						npOAuthReqRelease(req);
					}
					if (npOAuthCheckAborted(req) == NP_OAUTH_ERROR_ABORTED) {
						ret = NP_OAUTH_ERROR_ABORTED;
					}
				}
			}
		}
		if (ret >= 0 && npAccountIsSignedIn() == 0) {
			ret = NP_OAUTH_ERROR_SIGNED_OUT;
		}
	}
	npOAuthReqRelease(req);
	return ret;
}
