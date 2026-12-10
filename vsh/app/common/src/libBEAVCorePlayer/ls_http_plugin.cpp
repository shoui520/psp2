/*
 * The stream library's HTTP transport over SceHttp: one request per open handle, read with a
 * deadline, SceHttp errors turned into the library's codes and reported to the host's listener.
 */
#include <kernel/processmgr.h>
#include <libhttp.h>
#include <net/errno.h>
#include "be_os.h"
#include "ls_plugin.h"

#define LS_HTTP_PLUGIN_VERSION		2
#define LS_HTTP_USER_AGENT_SIZE		128
#define LS_HTTP_RANGE_SIZE		1024

/* An SSL I/O error with this detail is the request being torn down, not a failure to report. */
#define LS_HTTP_SSL_IO_DETAIL_CLOSED	4

/* Opens that fail in a row before the listener hears of it. */
#define LS_HTTP_FAILURES_REPORTED	2

#define LS_HTTP_LOG_INFO	1

static int s_failureCount = 0;
static LsEventListener *s_eventListener = 0;
static const LsHttpPlugin *s_customPlugin = 0;
static SceUInt32 s_resolveTimeoutMs = 0;
static SceUInt32 s_resolveRetry = 0;
static LsHttpPlugin s_httpPlugin = {
	lsHttpOpen,
	lsHttpGetContentLength,
	lsHttpRead,
	lsHttpAbort,
	lsHttpClose,
	lsHttpGetLastError,
};
static char s_userAgent[LS_HTTP_USER_AGENT_SIZE];
static LsHttpPluginConfig s_config;

static SceInt32 lsHttpSslCallback(unsigned int verifyErr, SceSslCert * const sslCert[], int certNum, void *userArg);

static void lsHttpDeleteRequest(LsHttpHandle *handle)
{
	if (handle->requestId > 0) {
		sceHttpDeleteRequest(handle->requestId);
		handle->requestId = 0;
	}
	if (handle->connectionId > 0) {
		sceHttpDeleteConnection(handle->connectionId);
		handle->connectionId = 0;
	}
	if (handle->templateId > 0) {
		sceHttpDeleteTemplate(handle->templateId);
		handle->templateId = 0;
	}
}

__attribute__((noinline)) void lsHttpSetTimeout(LsHttpHandle *handle, SceUInt32 timeoutMs)
{
	SceUInt32 timeout = timeoutMs * 1000;
	SceUInt32 resolveTimeout = timeout;

	if (s_resolveTimeoutMs != 0)
		resolveTimeout = s_resolveTimeoutMs * 1000;
	sceHttpSetRecvTimeOut(handle->templateId, timeout);
	sceHttpSetSendTimeOut(handle->templateId, timeout);
	sceHttpSetConnectTimeOut(handle->templateId, timeout);
	sceHttpSetResolveTimeOut(handle->templateId, resolveTimeout);
	if (s_resolveRetry != 0)
		sceHttpSetResolveRetry(handle->templateId, s_resolveRetry);
	else
		sceHttpSetResolveRetry(handle->templateId, 1);
}

int lsHttpOpenWithEncoding(const char *url, SceUInt64 offset, SceUInt32 timeoutMs, LsHttpHandle **handle,
	const char *acceptEncoding)
{
	LsHttpHandle *opened;
	int ret;
	int result = 0;
	char range[LS_HTTP_RANGE_SIZE];
	int statusCode;
	SceInt32 errNum;
	SceUInt32 detail;
	SceInt32 lastErrno;
	LsEvent errorEvent;
	LsEvent failureEvent;

	if (url == 0)
		return -1;
	if (handle == 0)
		return -2;
	*handle = 0;
	lsOsMemAlloc(8, sizeof(LsHttpHandle), (void **)handle);
	opened = *handle;
	if (opened == 0)
		return -12;
	opened->templateId = 0;
	opened->connectionId = 0;
	opened->requestId = 0;
	opened->remaining = 0;
	opened->contentLength = 0;
	opened->active = 0;
	*handle = opened;
	do {
		ret = sceHttpCreateTemplate(s_userAgent, SCE_HTTP_VERSION_1_1, SCE_TRUE);
		if (ret < 0)
			break;
		opened->templateId = ret;
		if (timeoutMs != 0)
			lsHttpSetTimeout(opened, timeoutMs);
		if (sceHttpsSetSslCallback(opened->templateId, lsHttpSslCallback, (void *)opened->templateId) < 0)
			break;
		ret = sceHttpCreateConnectionWithURL(opened->templateId, url, SCE_TRUE);
		if (ret < 0)
			break;
		opened->connectionId = ret;
		ret = sceHttpCreateRequestWithURL(ret, SCE_HTTP_METHOD_GET, url, 0);
		if (ret < 0)
			break;
		opened->requestId = ret;
		if (offset > 0) {
			g_beOsClib.snprintf(range, sizeof(range), "bytes=%lld-", offset);
			opened->lastError = sceHttpAddRequestHeader(opened->requestId, "Range", range, SCE_HTTP_HEADER_ADD);
			if (opened->lastError != 0) {
				result = -20;
				break;
			}
		}
		if (acceptEncoding != 0) {
			opened->lastError = sceHttpAddRequestHeader(opened->requestId, "Accept-Encoding", acceptEncoding,
				SCE_HTTP_HEADER_ADD);
			if (opened->lastError != 0) {
				result = -22;
				break;
			}
		}
		ret = sceHttpSendRequest(opened->requestId, 0, 0);
		if (ret >= 0)
			ret = sceHttpGetStatusCode(opened->requestId, &statusCode);
		if (ret >= 0) {
			if (statusCode >= 400) {
				opened->lastError = statusCode;
				switch (statusCode) {
				case 401:
				case 402:
				case 407:
					s_failureCount++;
					result = -23;
					break;
				case 403:
					result = -18;
					if (++s_failureCount > LS_HTTP_FAILURES_REPORTED)
						result = -23;
					break;
				case 408:
				case 409:
				case 500:
				case 503:
				case 504:
					s_failureCount++;
					result = -18;
					break;
				case 416:
					result = -18;
					if (offset > 0)
						result = -21;
					break;
				default:
					s_failureCount++;
					result = -9;
					break;
				}
				break;
			}
			opened->chunked = 0;
			ret = sceHttpGetResponseContentLength(opened->requestId, &opened->contentLength);
			if (ret == SCE_HTTP_ERROR_NO_CONTENT_LENGTH || ret == SCE_HTTP_ERROR_CHUNK_ENC) {
				opened->contentLength = offset;
				opened->remaining = 0;
				opened->chunked = 1;
				ret = 0;
			} else if (ret == 0) {
				opened->remaining = opened->contentLength;
				opened->contentLength += offset;
			}
			if (ret == 0) {
				opened->lastError = 0;
				s_failureCount = 0;
				opened->active = 1;
				return 0;
			}
		}
		if (ret < 0 && ret != SCE_NET_ERROR_EINTR
			&& !(ret == SCE_HTTP_ERROR_SSL && sceHttpsGetSslError(opened->requestId, &errNum, &detail) == 0
				&& errNum == SCE_HTTPS_ERROR_IO && detail == LS_HTTP_SSL_IO_DETAIL_CLOSED)
			&& !(ret == SCE_HTTP_ERROR_PROXY && sceHttpGetLastErrno(opened->requestId, &lastErrno) == 0
				&& lastErrno == SCE_NET_ERROR_EINTR)
			&& s_eventListener != 0) {
			errorEvent.id = 0;
			errorEvent.type = LS_EVENT_ERROR;
			errorEvent.code = ret;
			s_eventListener->OnEvent(&errorEvent);
		}
		opened->lastError = ret;
		switch (ret) {
		case SCE_HTTP_ERROR_ABORTED:
			result = -11;
			break;
		case SCE_HTTP_ERROR_TIMEOUT:
			result = -10;
			break;
		case SCE_HTTP_ERROR_NETWORK:
			result = -14;
			break;
		case SCE_HTTP_ERROR_NOT_FOUND:
			result = -9;
			break;
		case SCE_HTTP_ERROR_OUT_OF_MEMORY:
			result = -12;
			break;
		default:
			result = -18;
			break;
		}
	} while (0);
	if (s_eventListener != 0 && s_failureCount > LS_HTTP_FAILURES_REPORTED) {
		failureEvent.id = 0;
		failureEvent.type = LS_EVENT_REPEATED_FAILURE;
		failureEvent.code = opened->lastError;
		s_eventListener->OnEvent(&failureEvent);
		s_failureCount = 0;
	}
	lsHttpDeleteRequest(opened);
	return result;
}

int lsHttpOpen(const char *url, SceUInt64 offset, SceUInt32 timeoutMs, LsHttpHandle **handle)
{
	return lsHttpOpenWithEncoding(url, offset, timeoutMs, handle, 0);
}

int lsHttpGetContentLength(LsHttpHandle *handle, SceUInt64 *length)
{
	if (handle == 0)
		return -3;
	if (length == 0)
		return -6;
	if (handle->chunked)
		return -17;
	*length = handle->contentLength;
	return 0;
}

int lsHttpRead(LsHttpHandle *handle, void *buffer, SceUInt32 size, SceUInt32 timeoutMs, SceUInt32 *readSize)
{
	SceInt32 errNum;
	SceUInt32 detail;
	SceInt32 lastErrno;
	LsEvent errorEvent;
	SceUInt64 start;
	SceUInt64 total;
	SceUInt32 count;
	int ret;
	int result;
	SceUInt8 active;

	if (handle == 0)
		return -3;
	if (buffer == 0)
		return -4;
	if (size == 0)
		return -5;
	if (readSize == 0)
		return -6;
	*readSize = 0;
	if (!handle->active)
		return -11;
	start = sceKernelGetProcessTimeWide();
	if (timeoutMs != 0)
		lsHttpSetTimeout(handle, timeoutMs);
	total = 0;
	if (handle->chunked)
		handle->remaining = size;
	for (;;) {
		ret = sceHttpReadData(handle->requestId, buffer, size);
		active = handle->active;
		if (ret < 0) {
			handle->lastError = ret;
			count = 0;
		} else {
			handle->lastError = 0;
			count = ret;
			buffer = (char *)buffer + ret;
		}
		handle->remaining -= count;
		size -= count;
		total += count;
		if (!active) {
			result = -11;
			break;
		}
		if (ret < 0) {
			switch (ret) {
			case SCE_HTTP_ERROR_OUT_OF_MEMORY:
				result = -12;
				break;
			case SCE_HTTP_ERROR_NOT_FOUND:
			case SCE_HTTP_ERROR_BROKEN:
			case SCE_HTTP_ERROR_RESOLVER_ESERVERFAILURE:
			case SCE_HTTP_ERROR_RESOLVER_ENOHOST:
			case SCE_HTTP_ERROR_RESOLVER_ESERVERREFUSED:
				result = -19;
				break;
			case SCE_HTTP_ERROR_NETWORK:
				result = -14;
				break;
			case SCE_HTTP_ERROR_TIMEOUT:
				result = -10;
				break;
			case SCE_HTTP_ERROR_ABORTED:
				result = -11;
				break;
			default:
				result = -18;
				break;
			}
			break;
		}
		if ((sceKernelGetProcessTimeWide() - start) / 1000 > timeoutMs) {
			if (total == 0) {
				result = -10;
				break;
			}
		} else if (size != 0 && handle->active && count != 0) {
			continue;
		}
		result = 0;
		if (total == 0) {
			if (handle->chunked) {
				result = -19;
				handle->chunked = 0;
				handle->remaining = 0;
			} else {
				result = -19;
				if (handle->remaining != 0)
					result = -18;
			}
		}
		break;
	}
	if (ret < 0 && ret != SCE_NET_ERROR_EINTR
		&& !(ret == SCE_HTTP_ERROR_SSL && sceHttpsGetSslError(handle->requestId, &errNum, &detail) == 0
			&& errNum == SCE_HTTPS_ERROR_IO && detail == LS_HTTP_SSL_IO_DETAIL_CLOSED)
		&& !(ret == SCE_HTTP_ERROR_PROXY && sceHttpGetLastErrno(handle->requestId, &lastErrno) == 0
			&& lastErrno == SCE_NET_ERROR_EINTR)
		&& s_eventListener != 0) {
		errorEvent.id = 0;
		errorEvent.type = LS_EVENT_ERROR;
		errorEvent.code = ret;
		s_eventListener->OnEvent(&errorEvent);
	}
	*readSize = total;
	if (handle->chunked && total != 0) {
		handle->remaining = total;
		handle->contentLength += total;
	}
	return result;
}

int lsHttpAbort(LsHttpHandle *handle)
{
	if (handle == 0)
		return -3;
	handle->active = 0;
	if (handle->requestId != 0)
		sceHttpAbortRequest(handle->requestId);
	return 0;
}

int lsHttpClose(LsHttpHandle **handle)
{
	if (handle == 0)
		return -2;
	if (*handle == 0)
		return -3;
	lsHttpDeleteRequest(*handle);
	lsOsMemFree(*handle);
	*handle = 0;
	return 0;
}

int lsHttpGetLastError(LsHttpHandle *handle, int *error)
{
	if (handle == 0)
		return -3;
	if (error == 0)
		return -4;
	*error = handle->lastError;
	return 0;
}

int lsHttpPluginInit(int *version)
{
	if (version == 0)
		return -1;
	*version = LS_HTTP_PLUGIN_VERSION;
	g_beOsClib.memset(s_userAgent, 0, sizeof(s_userAgent));
	return 0;
}

void lsHttpPluginUnregister(void)
{
	lsIoRegisterPlugin("https:", 0);
	lsIoRegisterPlugin("http:", 0);
}

int lsHttpPluginRegister(const LsHttpPluginConfig *config)
{
	if (config == 0)
		return -1;
	s_config = *config;
	if (lsIoRegisterPlugin("http:", s_customPlugin != 0 ? s_customPlugin : &s_httpPlugin) == 0
		&& lsIoRegisterPlugin("https:", s_customPlugin != 0 ? s_customPlugin : &s_httpPlugin) == 0)
		return 0;
	lsIoRegisterPlugin("https:", 0);
	lsIoRegisterPlugin("http:", 0);
	return -1;
}

int lsHttpGetFile(const char *url, SceUInt32 maxSize, char **buffer, SceUInt32 *size, const char *acceptEncoding,
	SceUInt32 timeoutMs)
{
	LsHttpHandle *handle = 0;
	SceUInt64 length = 0;
	SceUInt32 readSize;
	bool allocated = false;
	int ret;

	*size = 0;
	ret = lsHttpOpenWithEncoding(url, 0, timeoutMs, &handle, acceptEncoding);
	if (ret != 0) {
		lsHttpClose(&handle);
		return ret;
	}
	ret = lsHttpGetContentLength(handle, &length);
	if (ret == -17) {
		length = maxSize - 1;
	} else if (ret != 0) {
		lsHttpClose(&handle);
		return ret;
	}
	if (length > maxSize) {
		lsHttpClose(&handle);
		return -16;
	}
	if (*buffer == 0) {
		lsOsMemAlloc(4, length + 1, (void **)buffer);
		if (*buffer == 0) {
			lsHttpClose(&handle);
			return -12;
		}
		allocated = true;
	}
	readSize = 0;
	ret = lsHttpRead(handle, *buffer, length, timeoutMs, &readSize);
	lsHttpClose(&handle);
	if (ret != 0) {
		if (allocated) {
			lsOsMemFree(*buffer);
			*buffer = 0;
		}
		return ret;
	}
	(*buffer)[readSize] = '\0';
	*size = readSize;
	return 0;
}

int lsHttpSetUserAgent(const char *userAgent)
{
	if (userAgent == 0 || g_beOsClib.strlen(userAgent) >= sizeof(s_userAgent))
		return 0;
	g_beOsClib.memset(s_userAgent, 0, sizeof(s_userAgent));
	g_beOsClib.memcpy(s_userAgent, userAgent, g_beOsClib.strlen(userAgent));
	return 1;
}

int lsHttpSetEventListener(LsEventListener *listener)
{
	s_eventListener = listener;
	return 1;
}

int lsHttpSetCustomPlugin(const LsHttpPlugin *plugin)
{
	s_customPlugin = plugin;
	return 1;
}

void lsHttpSetResolveConfig(SceUInt32 timeoutMs, SceUInt32 retry)
{
	beLog(LS_HTTP_LOG_INFO, "[BECore] [ls_http_plugin::%s] custom resolve config [%u ms] retry %u\n", __func__,
		timeoutMs, retry);
	s_resolveTimeoutMs = timeoutMs;
	s_resolveRetry = retry;
}

static SceInt32 lsHttpSslCallback(unsigned int verifyErr, SceSslCert * const sslCert[], int certNum, void *userArg)
{
	if (verifyErr == 0)
		return 0;
	return -1;
}
