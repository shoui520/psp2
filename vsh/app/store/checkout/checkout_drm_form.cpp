#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <rtc.h>
#include <vshbridge.h>
#include <libhttp.h>
#include <libhttp/https.h>
#include <libhttp/libhttp_url.h>

#include "checkout_drm_form.h"

extern "C" {
int sceNpCommonGetNpEnviroment(char *environment);
int SceNpManager_DDF30B0E(char *loginId, void *password, void *reserved);
int sceHttpsEnableOptionPrivate(int id, SceUInt32 sslFlags);
int sceHttpsDisableOptionPrivate(int id, SceUInt32 sslFlags);
}

#define CHECKOUT_DRM_ERROR_NO_MEMORY        ((int)0x80104F01)
#define CHECKOUT_DRM_ERROR_INVALID_ARG      ((int)0x80104F02)
#define CHECKOUT_DRM_ERROR_BUFFER_TOO_SMALL ((int)0x80104F03)
#define CHECKOUT_DRM_ERROR_BUSY             ((int)0x80104F04)
#define CHECKOUT_DRM_ERROR_BAD_RESPONSE     ((int)0x80104F05)
#define CHECKOUT_DRM_ERROR_BAD_REASON       ((int)0x80104F06)
#define CHECKOUT_DRM_ERROR_REFUSED          ((int)0x80104F08)
#define CHECKOUT_DRM_ERROR_BAD_STATUS_CODE  ((int)0x80104F09)
#define CHECKOUT_DRM_ERROR_SSL_UNTRUSTED    ((int)0x80104F23)
#define CHECKOUT_DRM_ERROR_SSL_EXPIRED      ((int)0x80104F24)
#define CHECKOUT_DRM_ERROR_SSL_NAME         ((int)0x80104F25)
#define CHECKOUT_DRM_ERROR_SSL_UNKNOWN_CA   ((int)0x80104F26)
#define CHECKOUT_DRM_ERROR_SSL_BAD_CERT     ((int)0x80104F27)
#define CHECKOUT_DRM_ERROR_SERVER_BASE      ((int)0x80105000)

enum {
	CHECKOUT_DRM_PARAM_LOGINID,
	CHECKOUT_DRM_PARAM_PASSWORD,
	CHECKOUT_DRM_PARAM_EPASSWORD,
	CHECKOUT_DRM_PARAM_CONSOLEID,
	CHECKOUT_DRM_PARAM_PRODUCTID,
	CHECKOUT_DRM_PARAM_PLATFORM,
	CHECKOUT_DRM_PARAM_C1,
	CHECKOUT_DRM_PARAM_ENABLEFLAG,
	CHECKOUT_DRM_NUM_PARAMS
};

enum {
	CHECKOUT_DRM_TYPE_START,
	CHECKOUT_DRM_TYPE_FINISH,
	CHECKOUT_DRM_TYPE_SET
};

struct CheckoutDrmParamDesc {
	SceSize length;
	const char *pName;
};

struct CheckoutDrmHeaderField {
	const char *pName;
	const char *pValue;
};

struct CheckoutDrmParam {
	CheckoutDrmParam *pNext;
	const CheckoutDrmParamDesc *pDesc;
	SceSize size;
	char value[1];
};

struct CheckoutDrmParamList {
	CheckoutDrmParam *pHead;
	CheckoutDrmParam *pTail;
	SceUInt32 mask;
};

struct CheckoutDrmRequest {
	SceInt32 connectionId;
	SceInt32 requestId;
	CheckoutDrmParamList params;
	SceUInt32 flags;
	char *pBody;
	SceSize bodySize;
	SceUInt32 reserved[2];
	int reason;
	int refused;
};

struct CheckoutDrmKeyRequest {
	SceUInt8 type;
	SceUInt8 reserved[31];
};

extern "C" int vshRtcGetCurrentSecureTick(SceRtcTick *tick);
extern "C" int vshSblGcAuthMgrMlnpsnlAuth1(const CheckoutDrmKeyRequest *request,
					    const SceRtcTick *tick,
					    SceUInt8 *key, char *out);

static const CheckoutDrmParamDesc s_paramDescs[CHECKOUT_DRM_NUM_PARAMS] = {
	{ 8, "loginid=" },
	{ 10, "&password=" },
	{ 11, "&epassword=" },
	{ 11, "&consoleid=" },
	{ 11, "&productid=" },
	{ 10, "&platform=" },
	{ 4, "&c1=" },
	{ 12, "&enableflag=" },
};

static const CheckoutDrmHeaderField s_requestHeaders[3] = {
	{ "Content-Type", "application/x-www-form-urlencoded" },
	{ "User-Agent", "My heart leaps up when I behold A rainbow in the sky" },
	{ "X-I-5-DL-Version", "1.0" },
};

static const CheckoutDrmHeaderField s_versionHeader[1] = {
	{ "X-I-5-DL-Version", "1.0" },
};

static const CheckoutDrmHeaderField s_contentHeader[1] = {
	{ "Content-Type", "application/x-i-5-drm" },
};

static CheckoutDrmRequest *s_request;
static SceInt32 s_template;

static int DrmCreateTemplate(void);
static int DrmDeleteTemplate(void);
static int DrmCreateRequest(CheckoutDrmRequest **ppRequest, const char *pUrl);
static int DrmDeleteRequest(CheckoutDrmRequest *pRequest);
static int DrmAddLoginId(CheckoutDrmRequest *pRequest, const char *pLoginId);
static int DrmAddProductId(CheckoutDrmRequest *pRequest, const char *pProductId);
static int DrmAddConsoleKey(CheckoutDrmRequest *pRequest, const SceUInt8 *pKey);
static int DrmSend(CheckoutDrmRequest *pRequest, const char *pUrl);

__attribute__((noinline)) static int DrmGetUrl(int type, char **ppUrl)
{
	char environment[16];
	const char *pFormat;
	SceSize length;
	int ret;

	ret = sceNpCommonGetNpEnviroment(environment);
	if (ret < 0)
		return ret;
	if (type > 0) {
		if (type <= CHECKOUT_DRM_TYPE_FINISH) {
			pFormat = "https://account.%s.ac.playstation.net/ecomm/ingame/finishDownloadDRM";
		} else {
			if (type > CHECKOUT_DRM_TYPE_SET)
				return CHECKOUT_DRM_ERROR_INVALID_ARG;
			pFormat = "https://account.%s.ac.playstation.net/ecomm/ingame/setDownloadDRM";
		}
	} else {
		if (type < 0)
			return CHECKOUT_DRM_ERROR_INVALID_ARG;
		pFormat = "https://account.%s.ac.playstation.net/ecomm/ingame/startDownloadDRM";
	}
	length = sce_paf_strlen(pFormat);
	*ppUrl = (char *)sce_paf_malloc(length + 17);
	if (*ppUrl == NULL)
		return CHECKOUT_DRM_ERROR_NO_MEMORY;
	sce_paf_memset(*ppUrl, 0, length + 17);
	sce_paf_snprintf(*ppUrl, length + 16, pFormat, environment);
	return 0;
}

__attribute__((noinline)) static int DrmOpenRequest(int type, char **ppUrl,
						    CheckoutDrmRequest **ppRequest)
{
	SceRtcTick tick;
	SceUInt8 reserved[8];
	CheckoutDrmKeyRequest keyRequest;
	SceUInt8 password[36];
	char out[64];
	char loginId[68];
	SceUInt8 consoleKey[128];
	int ret;

	sce_paf_memset(&tick, 0, sizeof(tick));
	sce_paf_memset(out, 0, sizeof(out));
	sce_paf_memset(&keyRequest, 0, sizeof(keyRequest));
	sce_paf_memset(consoleKey, 0, sizeof(consoleKey));
	ret = DrmGetUrl(type, ppUrl);
	if (ret < 0)
		return ret;
	ret = SceNpManager_DDF30B0E(loginId, password, reserved);
	if (ret < 0)
		return ret;
	if (type > 0) {
		if (type <= CHECKOUT_DRM_TYPE_FINISH) {
			keyRequest.type = 0x11;
		} else {
			if (type > CHECKOUT_DRM_TYPE_SET)
				return CHECKOUT_DRM_ERROR_INVALID_ARG;
			keyRequest.type = 0;
		}
	} else {
		if (type < 0)
			return CHECKOUT_DRM_ERROR_INVALID_ARG;
		keyRequest.type = 0x10;
	}
	ret = vshRtcGetCurrentSecureTick(&tick);
	if (ret == 0)
		ret = vshSblGcAuthMgrMlnpsnlAuth1(&keyRequest, &tick, consoleKey, out);
	if (ret != 0) {
		if (ret >= 0)
			return ret;
	} else {
		ret = DrmCreateTemplate();
		if (ret < 0)
			return ret;
		ret = DrmCreateRequest(ppRequest, *ppUrl);
		if (ret >= 0
		    && (ret = DrmAddConsoleKey(*ppRequest, consoleKey)) >= 0
		    && (ret = DrmAddLoginId(*ppRequest, loginId)) >= 0)
			return 0;
	}
	if (*ppUrl != NULL) {
		sce_paf_free(*ppUrl);
		*ppUrl = NULL;
	}
	DrmDeleteTemplate();
	return ret;
}

int CheckoutDrmStartDownload(const char *loginId, const char *productId)
{
	char *url = NULL;
	int ret;

	(void)loginId;
	ret = DrmOpenRequest(CHECKOUT_DRM_TYPE_START, &url, &s_request);
	if (ret >= 0
	    && (ret = DrmAddProductId(s_request, productId)) >= 0
	    && (ret = DrmSend(s_request, url)) >= 0)
		ret = 0;
	if (s_request != NULL) {
		DrmDeleteRequest(s_request);
		DrmDeleteTemplate();
		s_request = NULL;
	}
	if (url != NULL)
		sce_paf_free(url);
	return ret;
}

__attribute__((noinline)) static int DrmBuildBody(CheckoutDrmParamList *pList, char *pOut,
						  SceSize prepare, SceSize *pSize)
{
	const CheckoutDrmParam *pParam;
	SceSize total = 0;
	SceSize require;
	SceSize used;
	int ret;

	for (pParam = pList->pHead; pParam != NULL; pParam = pParam->pNext) {
		require = pParam->pDesc->length;
		if (pOut != NULL) {
			if (prepare <= require)
				return CHECKOUT_DRM_ERROR_BUFFER_TOO_SMALL;
			sce_paf_strncpy(pOut, pParam->pDesc->pName, require);
			pOut += require;
			prepare -= require;
		}
		used = total + require;
		ret = sceHttpUriEscape(pOut, &require, prepare, pParam->value);
		total = used + --require;
		if (ret != 0)
			return ret;
		if (pOut != NULL) {
			pOut += require;
			prepare -= require;
		}
	}
	if (pSize != NULL)
		*pSize = total + 1;
	if (pOut != NULL && prepare != 0)
		*pOut = 0;
	return 0;
}

static inline __attribute__((always_inline)) int DrmCheckHeader(const char *pHeader,
								SceSize headerSize,
								const CheckoutDrmHeaderField *pFields)
{
	const char *pValue;
	SceSize valueSize;
	int ret;
	int i;

	for (i = 0; i < 1; i++) {
		ret = sceHttpParseResponseHeader(pHeader, headerSize, pFields[i].pName, &pValue,
						 &valueSize);
		if (ret < 0)
			return ret;
		if (sce_paf_strncmp(pValue, pFields[i].pValue, sce_paf_strlen(pFields[i].pValue)) != 0)
			return CHECKOUT_DRM_ERROR_BAD_RESPONSE;
	}
	return 0;
}

__attribute__((noinline)) static int DrmSendRequest(CheckoutDrmRequest *pRequest, const char *pUrl)
{
	char *pHeader;
	SceSize headerSize;
	const char *pStatus;
	SceSize statusSize;
	char *pEnd;
	char *pValue;
	SceUInt64 contentLength;
	SceSize bodySize;
	char reasonText[16];
	int statusCode;
	int ret;
	int i;

	if (pRequest->pBody != NULL)
		return CHECKOUT_DRM_ERROR_BUSY;
	ret = DrmBuildBody(&pRequest->params, NULL, 0, &bodySize);
	if (ret >= 0) {
		pRequest->bodySize = (bodySize > 0x400) ? bodySize : 0x400;
		pRequest->pBody = (char *)sce_paf_malloc(pRequest->bodySize + 1);
		if (pRequest->pBody == NULL)
			return CHECKOUT_DRM_ERROR_NO_MEMORY;
		sce_paf_memset(pRequest->pBody, 0, pRequest->bodySize + 1);
		ret = DrmBuildBody(&pRequest->params, pRequest->pBody, pRequest->bodySize, &bodySize);
		if (ret >= 0) {
			ret = sceHttpCreateRequestWithURL(pRequest->connectionId, 1, pUrl,
							  (SceUInt64)bodySize - 1);
			if (ret >= 0) {
				pRequest->requestId = ret;
				bool headerFailed = false;
				for (i = 0; i < 3; i++) {
					ret = sceHttpAddRequestHeader(pRequest->requestId,
								      s_requestHeaders[i].pName,
								      s_requestHeaders[i].pValue, 0);
					if (ret < 0) {
						headerFailed = true;
						break;
					}
				}
				if (!headerFailed) {
					ret = sceHttpSendRequest(pRequest->requestId, pRequest->pBody,
								 bodySize - 1);
					if (ret < 0) {
						if (ret == (int)0x80431075) {
							SceUInt32 detail;
							int errNum;

							ret = sceHttpsGetSslError(pRequest->requestId, &errNum,
										  &detail);
							if (ret >= 0) {
								ret = errNum;
								if (errNum == (int)0x80435060) {
									ret = CHECKOUT_DRM_ERROR_SSL_UNTRUSTED;
									if ((detail & 4) == 0) {
										ret = CHECKOUT_DRM_ERROR_SSL_EXPIRED;
										if ((detail & 0x20) == 0) {
											ret = CHECKOUT_DRM_ERROR_SSL_NAME;
											if ((detail & 2) == 0) {
												ret = CHECKOUT_DRM_ERROR_SSL_BAD_CERT;
												if ((detail & 1) != 0)
													ret = CHECKOUT_DRM_ERROR_SSL_UNKNOWN_CA;
											}
										}
									}
								}
							}
						}
					} else {
						do {
							ret = sceHttpGetStatusCode(pRequest->requestId, &statusCode);
							if (ret < 0)
								break;
							if (statusCode != 200) {
								ret = CHECKOUT_DRM_ERROR_BAD_STATUS_CODE;
								break;
							}
							ret = sceHttpGetAllResponseHeaders(pRequest->requestId, &pHeader,
											   &headerSize);
							if (ret < 0)
								break;
							ret = DrmCheckHeader(pHeader, headerSize, s_versionHeader);
							if (ret < 0)
								break;
							if (sceHttpParseResponseHeader(pHeader, headerSize, "X-I-5-DL-Status",
										       &pStatus, &statusSize) < 0) {
								ret = CHECKOUT_DRM_ERROR_BAD_RESPONSE;
								break;
							}
							pEnd = sce_paf_private_strtok(pStatus, "\r\n");
							ret = 0;
							if (sce_paf_strncmp("OK", pStatus, 2) != 0) {
								SceSize length;
								char *pSemicolon;

								pRequest->refused = 1;
								pValue = sce_paf_private_strtok(pStatus, "reason=");
								if (pValue == NULL) {
									ret = CHECKOUT_DRM_ERROR_BAD_REASON;
								} else {
									pValue += 7;
									pSemicolon = sce_paf_strchr(pValue, ';');
									if (pSemicolon != NULL)
										pEnd = pSemicolon;
									length = pEnd - pValue;
									if (length > 15
									    || (sce_paf_memcpy(reasonText, pValue, length),
										reasonText[length] = 0,
										pRequest->reason = sce_paf_strtol(reasonText, NULL, 16),
										pRequest->reason == (int)0x80000000)
									    || pRequest->reason == 0x7FFFFFFF) {
										ret = CHECKOUT_DRM_ERROR_BAD_REASON;
									}
								}
							} else {
								pRequest->refused = 0;
							}
							if (ret < 0)
								break;
							if (pRequest->refused == 0) {
								ret = sceHttpGetResponseContentLength(pRequest->requestId,
												      &contentLength);
								if (ret >= 0) {
									if (contentLength == 0)
										return 0;
									ret = DrmCheckHeader(pHeader, headerSize, s_contentHeader);
									if (ret >= 0)
										return 0;
								}
								break;
							}
							if (pRequest->reason > 255) {
								ret = CHECKOUT_DRM_ERROR_REFUSED;
								break;
							}
							ret = pRequest->reason | CHECKOUT_DRM_ERROR_SERVER_BASE;
						} while (0);
					}
				}
			}
		}
		if (ret < 0 && pRequest->requestId > 0) {
			sceHttpDeleteRequest(pRequest->requestId);
			pRequest->requestId = 0;
		}
		if (pRequest->pBody != NULL) {
			sce_paf_free(pRequest->pBody);
			pRequest->pBody = NULL;
			pRequest->bodySize = 0;
		}
	}
	return ret;
}

__attribute__((noinline)) static int DrmCreateTemplate(void)
{
	int ret;
	int err;

	ret = sceHttpCreateTemplate("L'essentiel est invisible pour les yeux", 1, 0);
	s_template = ret;
	if (ret < 0)
		return ret;
	err = sceHttpSetConnectTimeOut(ret, 20000000);
	if (err < 0
	    || (err = sceHttpSetSendTimeOut(s_template, 20000000)) < 0
	    || (err = sceHttpSetRecvTimeOut(s_template, 60000000)) < 0
	    || (err = sceHttpsEnableOptionPrivate(s_template, 229)) < 0
	    || (err = sceHttpsDisableOptionPrivate(s_template, 26)) < 0) {
		if (s_template > 0) {
			sceHttpDeleteTemplate(s_template);
			s_template = -1;
		}
		return err;
	}
	return 0;
}

__attribute__((noinline)) static int DrmDeleteTemplate(void)
{
	int ret;

	if (s_template > 0) {
		ret = sceHttpDeleteTemplate(s_template);
		if (ret < 0)
			return ret;
		s_template = -1;
	}
	return 0;
}

__attribute__((noinline)) static int DrmCreateRequest(CheckoutDrmRequest **ppRequest,
						      const char *pUrl)
{
	CheckoutDrmRequest *pRequest;
	int ret;

	pRequest = (CheckoutDrmRequest *)sce_paf_malloc(sizeof(CheckoutDrmRequest));
	*ppRequest = pRequest;
	if (pRequest == NULL)
		return CHECKOUT_DRM_ERROR_NO_MEMORY;
	sce_paf_memset(pRequest, 0, sizeof(CheckoutDrmRequest));
	pRequest->params.pHead = NULL;
	pRequest->params.pTail = NULL;
	pRequest->params.mask = 0;
	ret = sceHttpCreateConnectionWithURL(s_template, pUrl, 1);
	if (ret >= 0) {
		pRequest->connectionId = ret;
		ret = 0;
		pRequest->pBody = NULL;
	}
	if (ret >= 0)
		return 0;
	return ret;
}

__attribute__((noinline)) static int DrmDeleteRequest(CheckoutDrmRequest *pRequest)
{
	CheckoutDrmParam *pParam;

	if (pRequest->requestId > 0) {
		sceHttpDeleteRequest(pRequest->requestId);
		pRequest->requestId = 0;
	}
	sceHttpDeleteConnection(pRequest->connectionId);
	if (pRequest->pBody != NULL) {
		sce_paf_free(pRequest->pBody);
		pRequest->pBody = NULL;
	}
	for (pParam = pRequest->params.pHead; pParam != NULL; pParam = pRequest->params.pHead) {
		pRequest->params.pHead = pParam->pNext;
		sce_paf_free(pParam);
	}
	sce_paf_free(pRequest);
	return 0;
}

__attribute__((noinline)) static int DrmAddParam(CheckoutDrmParamList *pList, unsigned int index,
						 const void *pValue, SceSize size)
{
	CheckoutDrmParam *pParam;

	if (index >= CHECKOUT_DRM_NUM_PARAMS)
		return CHECKOUT_DRM_ERROR_INVALID_ARG;
	pParam = (CheckoutDrmParam *)sce_paf_malloc(size + 13);
	if (pParam == NULL)
		return CHECKOUT_DRM_ERROR_NO_MEMORY;
	sce_paf_memset(pParam, 0, size + 13);
	pParam->pNext = NULL;
	pParam->size = size;
	pParam->pDesc = &s_paramDescs[index];
	sce_paf_memcpy(pParam->value, pValue, size);
	if (pList->pHead != NULL) {
		if (pParam->pDesc->pName[0] == '&') {
			pList->pTail->pNext = pParam;
			pList->pTail = pParam;
			pParam->pNext = NULL;
		} else {
			pParam->pNext = pList->pHead;
			pList->pHead = pParam;
		}
	} else {
		pList->pHead = pParam;
		pList->pTail = pParam;
	}
	pList->mask |= 1 << index;
	return 0;
}

__attribute__((noinline)) static int DrmAddLoginId(CheckoutDrmRequest *pRequest,
						   const char *pLoginId)
{
	int err = DrmAddParam(&pRequest->params, CHECKOUT_DRM_PARAM_LOGINID, pLoginId,
			      sce_paf_strlen(pLoginId));
	int ret = 0;

	if (err < 0)
		return err;
	return ret;
}

__attribute__((noinline)) static int DrmAddProductId(CheckoutDrmRequest *pRequest,
						     const char *pProductId)
{
	return DrmAddParam(&pRequest->params, CHECKOUT_DRM_PARAM_PRODUCTID, pProductId,
			   sce_paf_strlen(pProductId));
}

__attribute__((noinline)) static int DrmAddConsoleKey(CheckoutDrmRequest *pRequest,
						      const SceUInt8 *pKey)
{
	char hex[257];
	char *pOut;
	int err;
	int ret;
	int i;

	sce_paf_memset(hex, 0, 0x101);
	pOut = hex;
	for (i = 128; i != 0; i--) {
		sce_paf_snprintf(pOut, 3, "%02x", *pKey++);
		pOut += 2;
	}
	err = DrmAddParam(&pRequest->params, CHECKOUT_DRM_PARAM_C1, hex, 0x100);
	ret = 0;
	if (err < 0)
		ret = err;
	return ret;
}

__attribute__((noinline)) static int DrmSend(CheckoutDrmRequest *pRequest, const char *pUrl)
{
	return DrmSendRequest(pRequest, pUrl);
}
