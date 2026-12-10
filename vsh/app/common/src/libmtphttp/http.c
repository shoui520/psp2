/*
 * The sceHttp calls SceLibMtpHttp exports, from an older SceLibHttp than the one in
 * sys/external: each checks the library is set up (with no lock around the test) before it
 * goes to the template, connection, request or SSL code.
 */

#include "http_internal.h"

int g_httpInitialized = 0;

SceInt32 sceHttpInit(SceSize poolSize)
{
	int ret;

	if (g_httpInitialized == 1)
		return SCE_HTTP_ERROR_ALREADY_INITED;
	ret = _sceHttpCreateLock();
	if (ret < 0)
		return ret;
	ret = _sceHttpPoolCreate(poolSize);
	if (ret < 0)
		return ret;
	ret = _sceHttpObjectInit();
	if (ret < 0)
		return ret;
	ret = _sceHttpCookieInit(NULL, NULL);
	if (ret < 0)
		return ret;
	ret = _sceHttpAuthCacheInit();
	if (ret < 0)
		return ret;
	ret = _sceHttpRedirectCacheInit();
	if (ret < 0)
		return ret;
	ret = SceHttp_E0825488(_sceHttpDefaultMalloc, _sceHttpDefaultFree);
	if (ret < 0)
		return ret;
	_sceHttpsInit();
	_sceHttpCookieNop2();
	_sceHttpDbgInit();
	g_httpInitialized = 1;
	return ret;
}

SceInt32 sceHttpTerm(void)
{
	int ret;

	if (g_httpInitialized == 0)
		return SCE_HTTP_ERROR_BEFORE_INIT;
	_sceHttpCookieNop3();
	_sceHttpsTerm();
	ret = _sceHttpCookieTerm();
	if (ret < 0)
		return ret;
	ret = _sceHttpRedirectCacheTerm();
	if (ret < 0)
		return ret;
	ret = _sceHttpAuthCacheTerm();
	if (ret < 0)
		return ret;
	ret = SceHttp_11C9BCE8();
	if (ret < 0)
		return ret;
	_sceHttpObjectTerm();
	ret = _sceHttpPoolDestroy();
	if (ret < 0)
		return ret;
	ret = _sceHttpDeleteLock();
	if (ret < 0)
		return ret;
	g_httpInitialized = 0;
	return 0;
}

SceInt32 sceHttpGetMemoryPoolStats(SceHttpMemoryPoolStats *currentStat)
{
	if (g_httpInitialized == 0)
		return SCE_HTTP_ERROR_BEFORE_INIT;
	if (currentStat == NULL)
		return SCE_HTTP_ERROR_INVALID_VALUE;
	return _sceHttpPoolGetStats(NULL, currentStat);
}

SceInt32 sceHttpCreateTemplate(const char *userAgent, SceInt32 httpVer, SceBool autoProxyConf)
{
	if (g_httpInitialized == 0)
		return SCE_HTTP_ERROR_BEFORE_INIT;
	return _sceHttpCreateTemplate(NULL, userAgent, httpVer, autoProxyConf);
}

SceInt32 sceHttpDeleteTemplate(SceInt32 tmplId)
{
	int ret;

	if (g_httpInitialized == 0)
		return SCE_HTTP_ERROR_BEFORE_INIT;
	ret = _sceHttpDeleteTemplate(tmplId);
	if (ret < 0)
		return ret;
	return 0;
}

SceInt32 sceHttpCreateConnectionWithURL(SceInt32 tmplId, const char *url, SceBool enableKeepalive)
{
	if (g_httpInitialized == 0)
		return SCE_HTTP_ERROR_BEFORE_INIT;
	return _sceHttpCreateConnectionWithURL(NULL, tmplId, url, enableKeepalive, 0, NULL);
}

SceInt32 sceHttpDeleteConnection(SceInt32 connId)
{
	int ret;

	if (g_httpInitialized == 0)
		return SCE_HTTP_ERROR_BEFORE_INIT;
	ret = _sceHttpDeleteConnection(connId);
	if (ret < 0)
		return ret;
	return 0;
}

SceInt32 sceHttpCreateRequestWithURL(SceInt32 connId, SceInt32 method, const char *url,
				     SceULong64 contentLength)
{
	if (g_httpInitialized == 0)
		return SCE_HTTP_ERROR_BEFORE_INIT;
	return _sceHttpCreateRequestWithURL(connId, method, url, contentLength);
}

SceInt32 sceHttpDeleteRequest(SceInt32 reqId)
{
	int ret;

	if (g_httpInitialized == 0)
		return SCE_HTTP_ERROR_BEFORE_INIT;
	ret = _sceHttpDeleteRequest(reqId);
	if (ret < 0)
		return ret;
	return 0;
}

SceInt32 sceHttpAbortRequest(SceInt32 reqId)
{
	int ret;

	if (g_httpInitialized == 0)
		return SCE_HTTP_ERROR_BEFORE_INIT;
	ret = _sceHttpAbortRequest(reqId, 0);
	if (ret < 0)
		return ret;
	return 0;
}

SceInt32 sceHttpSendRequest(SceInt32 reqId, const void *postData, SceSize size)
{
	int ret;

	if (g_httpInitialized == 0)
		return SCE_HTTP_ERROR_BEFORE_INIT;
	ret = _sceHttpSendRequest(reqId, postData, size);
	if (ret < 0)
		return ret;
	return 0;
}

SceInt32 sceHttpReadData(SceInt32 reqId, void *data, SceSize size)
{
	if (g_httpInitialized == 0)
		return SCE_HTTP_ERROR_BEFORE_INIT;
	if (data == NULL)
		return SCE_HTTP_ERROR_INVALID_VALUE;
	return _sceHttpReadData(reqId, data, size);
}

SceInt32 sceHttpGetResponseContentLength(SceInt32 reqId, SceULong64 *contentLength)
{
	HttpRequest *req = NULL;
	int ret;

	if (g_httpInitialized == 0) {
		ret = SCE_HTTP_ERROR_BEFORE_INIT;
		goto out;
	}
	if (contentLength == NULL) {
		ret = SCE_HTTP_ERROR_INVALID_VALUE;
		goto out;
	}
	ret = _sceHttpGetRequest(&req, reqId);
	if (ret < 0)
		goto release;
	ret = sceKernelLockLwMutex(&req->lock, 1, NULL);
	if (ret < 0)
		goto release;

	if (req->state == 0) {
		ret = SCE_HTTP_ERROR_BEFORE_SEND;
	} else if (req->state == 19) {
		ret = req->lastError;
	} else if (req->response.contentLengthKnown && req->gzipEncoded != 1) {
		ret = 0;
		*contentLength = req->response.contentLength;
	} else {
		ret = SCE_HTTP_ERROR_NO_CONTENT_LENGTH;
		if (req->response.chunked == 1)
			ret = SCE_HTTP_ERROR_CHUNK_ENC;
	}

	if (req != NULL)
		sceKernelUnlockLwMutex(&req->lock, 1);
release:
	if (req != NULL)
		_sceHttpRequestRelease(req);
out:
	return ret;
}

SceInt32 sceHttpGetStatusCode(SceInt32 reqId, SceInt32 *statusCode)
{
	HttpRequest *req = NULL;
	int ret;

	if (g_httpInitialized == 0) {
		ret = SCE_HTTP_ERROR_BEFORE_INIT;
		goto out;
	}
	if (statusCode == NULL) {
		ret = SCE_HTTP_ERROR_INVALID_VALUE;
		goto out;
	}
	ret = _sceHttpGetRequest(&req, reqId);
	if (ret < 0)
		goto release;
	ret = sceKernelLockLwMutex(&req->lock, 1, NULL);
	if (ret < 0)
		goto release;

	if (req->state < 15) {
		ret = SCE_HTTP_ERROR_BEFORE_SEND;
	} else if (req->state == 19) {
		ret = req->lastError;
	} else {
		ret = 0;
		*statusCode = req->response.statusCode;
	}

	if (req == NULL)
		goto out;
	sceKernelUnlockLwMutex(&req->lock, 1);
release:
	if (req != NULL)
		_sceHttpRequestRelease(req);
out:
	return ret;
}

SceInt32 sceHttpAddRequestHeader(SceInt32 id, const char *name, const char *value, SceUInt32 mode)
{
	if (g_httpInitialized == 0)
		return SCE_HTTP_ERROR_BEFORE_INIT;
	if (mode != SCE_HTTP_HEADER_OVERWRITE && mode != SCE_HTTP_HEADER_ADD)
		return SCE_HTTP_ERROR_INVALID_VALUE;
	return _sceHttpAddRequestHeader(id, name, value, mode);
}

SceInt32 sceHttpRemoveRequestHeader(SceInt32 id, const char *name)
{
	if (g_httpInitialized == 0)
		return SCE_HTTP_ERROR_BEFORE_INIT;
	return _sceHttpRemoveRequestHeader(id, name);
}

SceInt32 sceHttpSetAuthInfoCallback(SceInt32 id, SceHttpAuthInfoCallback cbfunc, void *userArg)
{
	if (g_httpInitialized == 0)
		return SCE_HTTP_ERROR_BEFORE_INIT;
	return _sceHttpSetAuthInfoCallback(id, cbfunc, userArg);
}

SceInt32 sceHttpSetConnectTimeOut(SceInt32 id, SceUInt32 usec)
{
	if (g_httpInitialized == 0)
		return SCE_HTTP_ERROR_BEFORE_INIT;
	return _sceHttpSetOption(id, 4, (const void *)usec, 4, NULL, 0);
}

SceInt32 sceHttpSetSendTimeOut(SceInt32 id, SceUInt32 usec)
{
	if (g_httpInitialized == 0)
		return SCE_HTTP_ERROR_BEFORE_INIT;
	return _sceHttpSetOption(id, 5, (const void *)usec, 4, NULL, 0);
}

SceInt32 sceHttpSetRecvTimeOut(SceInt32 id, SceUInt32 usec)
{
	if (g_httpInitialized == 0)
		return SCE_HTTP_ERROR_BEFORE_INIT;
	return _sceHttpSetOption(id, 6, (const void *)usec, 4, NULL, 0);
}

int sceHttpsEnableOptionPrivate(int id, SceUInt32 sslFlags)
{
	SceUInt32 flags;
	int ret;

	if (g_httpInitialized == 0)
		return SCE_HTTP_ERROR_BEFORE_INIT;
	if ((sslFlags & HTTPS_FLAGS_PRIVATE) != sslFlags)
		return SCE_HTTP_ERROR_INVALID_VALUE;
	ret = _sceHttpGetOption(id, 13, &flags, 4, NULL, 0);
	if (ret < 0)
		return ret;
	flags |= sslFlags | HTTPS_FLAGS_SET;
	return _sceHttpSetOption(id, 13, &flags, 4, NULL, 0);
}

/*
 * The server checks are turned off for a game only through a system module, and only when
 * the system parameter allows it.
 */
int sceHttpsDisableOptionPrivate(int id, SceUInt32 sslFlags)
{
	SceUInt32 flags;
	int value;
	int ret;

	if (g_httpInitialized == 0)
		return SCE_HTTP_ERROR_BEFORE_INIT;
	if ((sslFlags & HTTPS_FLAGS_PRIVATE) != sslFlags)
		return SCE_HTTP_ERROR_INVALID_VALUE;
	if ((sceAppMgrIsGameProgram() == 0 ||
	     sceKernelIsCalledFromSysModule(__builtin_return_address(0)) != 0) &&
	    (sslFlags & HTTPS_FLAGS_SERVER_CHECKS) != 0) {
		ret = sceRegMgrSystemParamGetInt(HTTP_REGMGR_SSL_VERIFY_DISABLE, &value);
		if (ret != 0)
			return ret;
		if (value == 0)
			return HTTPS_ERROR_DISABLE_OPTION_NOT_ALLOWED;
	}
	ret = _sceHttpGetOption(id, 13, &flags, 4, NULL, 0);
	if (ret < 0)
		return ret;
	flags = (flags & ~sslFlags) | HTTPS_FLAGS_SET;
	return _sceHttpSetOption(id, 13, &flags, 4, NULL, 0);
}

/* the proxy: on or off, and the server and port */
int SceHttp_53B722F2(int id, SceBool enable, int mode, const char *server, SceUShort16 port)
{
	int ret;

	if (g_httpInitialized == 0)
		return SCE_HTTP_ERROR_BEFORE_INIT;
	if (server == NULL)
		return SCE_HTTP_ERROR_INVALID_VALUE;
	ret = _sceHttpSetOption(id, 17, &enable, 4, &mode, 4);
	if (ret < 0)
		return ret;
	return _sceHttpSetOption(id, 18, server, sceClibStrnlen(server, 0xffffffff), &port, 2);
}
