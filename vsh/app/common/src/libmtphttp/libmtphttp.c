/*
 * SceLibMtpHttp: the module's start and stop, and its exports. Each export forwards to the
 * SceSsl or SceHttp call of the library's own copy that it stands for (libmtphttp.h).
 */

#include <scetypes.h>
#include <kernel/modulemgr.h>
#include <libhttp.h>
#include <libssl.h>
#include "libmtphttp.h"

/* SceHttp's private calls, not in the SDK's header */
SceInt32 sceHttpsEnableOptionPrivate(SceInt32 id, SceUInt32 sslFlags);
SceInt32 sceHttpsDisableOptionPrivate(SceInt32 id, SceUInt32 sslFlags);
SceInt32 SceHttp_53B722F2(SceInt32 id, SceBool enable, SceInt32 mode, const char *server, SceUInt16 port);

int module_start(SceSize args, const void *argp)
{
	return SCE_KERNEL_START_SUCCESS;
}

int module_stop(SceSize args, const void *argp)
{
	return SCE_KERNEL_STOP_SUCCESS;
}

SceInt32 SceLibMtpHttp_D063DA59(SceSize poolSize)
{
	return sceSslInit(poolSize);
}

SceInt32 SceLibMtpHttp_D35D8424(void)
{
	return sceSslTerm();
}

SceInt32 SceLibMtpHttp_3E17312F(SceSslMemoryPoolStats *currentStat)
{
	return sceSslGetMemoryPoolStats(currentStat);
}

SceInt32 SceLibMtpHttp_D82F7256(SceSize poolSize)
{
	return sceHttpInit(poolSize);
}

SceInt32 SceLibMtpHttp_DF9A48DA(void)
{
	return sceHttpTerm();
}

SceInt32 SceLibMtpHttp_5B31E373(SceHttpMemoryPoolStats *currentStat)
{
	return sceHttpGetMemoryPoolStats(currentStat);
}

SceInt32 SceLibMtpHttp_505331F6(const char *userAgent, SceInt32 httpVer, SceBool autoProxyConf)
{
	return sceHttpCreateTemplate(userAgent, httpVer, autoProxyConf);
}

SceInt32 SceLibMtpHttp_314CE923(SceInt32 tmplId)
{
	return sceHttpDeleteTemplate(tmplId);
}

SceInt32 SceLibMtpHttp_20FB4AF7(SceInt32 tmplId, const char *url, SceBool enableKeepalive)
{
	return sceHttpCreateConnectionWithURL(tmplId, url, enableKeepalive);
}

SceInt32 SceLibMtpHttp_54F6A581(SceInt32 connId)
{
	return sceHttpDeleteConnection(connId);
}

SceInt32 SceLibMtpHttp_6DB1F55B(SceInt32 connId, SceInt32 method, const char *url, SceULong64 contentLength)
{
	return sceHttpCreateRequestWithURL(connId, method, url, contentLength);
}

SceInt32 SceLibMtpHttp_72684CF8(SceInt32 reqId)
{
	return sceHttpDeleteRequest(reqId);
}

SceInt32 SceLibMtpHttp_D2904E5A(SceInt32 reqId, const void *postData, SceSize size)
{
	return sceHttpSendRequest(reqId, postData, size);
}

SceInt32 SceLibMtpHttp_1D6F97E9(SceInt32 reqId)
{
	return sceHttpAbortRequest(reqId);
}

SceInt32 SceLibMtpHttp_7BA117AA(SceInt32 reqId, SceULong64 *contentLength)
{
	return sceHttpGetResponseContentLength(reqId, contentLength);
}

SceInt32 SceLibMtpHttp_E6895A35(SceInt32 reqId, SceInt32 *statusCode)
{
	return sceHttpGetStatusCode(reqId, statusCode);
}

SceInt32 SceLibMtpHttp_601596DC(SceInt32 reqId, void *data, SceSize size)
{
	return sceHttpReadData(reqId, data, size);
}

SceInt32 SceLibMtpHttp_0E6897BC(SceInt32 id, const char *name, const char *value, SceUInt32 mode)
{
	return sceHttpAddRequestHeader(id, name, value, mode);
}

SceInt32 SceLibMtpHttp_6A8BF9D5(SceInt32 id, const char *name)
{
	return sceHttpRemoveRequestHeader(id, name);
}

SceInt32 SceLibMtpHttp_94B3A908(SceInt32 id, SceHttpAuthInfoCallback cbfunc, void *userArg)
{
	return sceHttpSetAuthInfoCallback(id, cbfunc, userArg);
}

SceInt32 SceLibMtpHttp_F42C62FF(SceInt32 id, SceUInt32 usec)
{
	return sceHttpSetConnectTimeOut(id, usec);
}

SceInt32 SceLibMtpHttp_CE45213C(SceInt32 id, SceUInt32 usec)
{
	return sceHttpSetSendTimeOut(id, usec);
}

SceInt32 SceLibMtpHttp_76947F49(SceInt32 id, SceUInt32 usec)
{
	return sceHttpSetRecvTimeOut(id, usec);
}

SceInt32 SceLibMtpHttp_04A1183A(SceInt32 id, SceUInt32 sslFlags)
{
	return sceHttpsEnableOptionPrivate(id, sslFlags);
}

SceInt32 SceLibMtpHttp_A6A60DCF(SceInt32 id, SceUInt32 sslFlags)
{
	return sceHttpsDisableOptionPrivate(id, sslFlags);
}

SceInt32 SceLibMtpHttp_8DF9F8BF(SceInt32 id, SceBool enable, SceInt32 mode, const char *server, SceUInt16 port)
{
	return SceHttp_53B722F2(id, enable, mode, server, port);
}
