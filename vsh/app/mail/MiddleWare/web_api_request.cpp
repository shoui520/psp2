/* A request to the message servers, by way of NP's Web API. */
#include <stdarg.h>
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string>
#include <std/string.h>
#include "directory_util.h"
#include "mw_buffer.h"
#include "mw_util.h"
#include "np_web_api.h"
#include "web_api_request.h"

namespace msgmw {

#define MIN(a, b)	((a) < (b) ? (a) : (b))

WebApiRequest::WebApiRequest() : m_aborted(false), m_requestId(-1)
{
	m_progressMutex.Create("SceMsgMwProgress");
}

WebApiRequest::~WebApiRequest()
{
	if (m_requestId >= 0)
		sceNpWebApiDeleteRequest(m_requestId);
}

int WebApiRequest::Abort()
{
	{
		ScopedLock lock(&m_progressMutex);

		/* all but the end was sent: the server has the message */
		if (m_sendProgress.done != m_sendProgress.total &&
		    m_sendProgress.done == m_sendProgress.total - 1)
			return MSG_ERROR_INIT_FAILED;
	}
	m_aborted = true;
	return sceNpWebApiAbortRequest(m_requestId);
}

SceUInt32 WebApiRequest::GetProgress(SceUInt32 rate, int direction)
{
	Progress progress;

	{
		ScopedLock lock(&m_progressMutex);

		switch (direction) {
		case DIRECTION_SEND:
			progress = m_sendProgress;
			break;
		case DIRECTION_RECEIVE:
			progress = m_receiveProgress;
			break;
		default:
			return 0;
		}
	}

	double done = (double)progress.done / progress.total;

	if (done > 0.3f)
		rate = (SceUInt32)(progress.done /
			((progress.lastTime - progress.startTime) / 1000000.0) * 0.8f);
	if (progress.total == 0)
		return 0;

	double part = (double)progress.chunk / progress.total;
	double chunkDone = rate * ((GetCurrentTick() - progress.lastTime) / 1000000.0) /
		progress.chunk;

	return (SceUInt32)(MIN(done + part * MIN(chunkDone, 1.0), 1.0) * 97.0 + 1.0);
}

int WebApiRequest::Send()
{
	return Write(NULL, 0);
}

int WebApiRequest::Receive()
{
	return 0;
}

int WebApiRequest::Create(int context)
{
	int method = GetMethod();
	const char *apiGroup;

	switch (GetApiGroup()) {
	case API_GROUP_MESSAGING:
		apiGroup = "groupMessaging";
		break;
	case API_GROUP_GAME_CUSTOM_DATA:
		apiGroup = "gameCustomData";
		break;
	case API_GROUP_SESSION_INVITATION:
		apiGroup = "sessionInvitation";
		break;
	default:
		return MSG_ERROR_INVALID_TEXT;
	}

	SceInt64 requestId = 0;
	NpWebApiContentParameter content;

	sce_paf_memset(&content, 0, sizeof(content));
	content.contentLength = GetContentLength();
	m_sendProgress.total = content.contentLength;
	content.contentType = GetContentType();

	int err = SceNpWebApi_0D910413(context, apiGroup, GetPath(), method, &content, NULL,
				       &requestId);

	if (err < 0)
		return err;
	m_requestId = requestId;
	return 0;
}

int WebApiRequest::GetStatusCode(int *status)
{
	return sceNpWebApiGetHttpStatusCode(m_requestId, status);
}

int WebApiRequest::GetResponseLength(SceUInt32 *length)
{
	SceSize size = 0;
	int err = sceNpWebApiGetHttpResponseHeaderValueLength(m_requestId, "Content-Length", &size);

	if (err >= 0) {
		Buffer buffer(size + 1);
		char *value = (char *)buffer.m_data;

		err = sceNpWebApiGetHttpResponseHeaderValue(m_requestId, "Content-Length", value,
							    size);
		if (err >= 0)
			*length = sce_paf_atoi(value);
	}
	return err;
}

int WebApiRequest::GetResponseType(paf::string *type)
{
	SceSize size = 0;

	if (sceNpWebApiGetHttpResponseHeaderValueLength(m_requestId, "Content-Type", &size) >= 0) {
		Buffer buffer(size + 1);
		char *value = (char *)buffer.m_data;

		if (sceNpWebApiGetHttpResponseHeaderValue(m_requestId, "Content-Type", value,
							  size) >= 0)
			*type = value;
	}
	return 0;
}

int WebApiRequest::Read(void *buf, SceSize size)
{
	int result = GetResponseLength(&m_receiveProgress.total);

	{
		ScopedLock lock(&m_progressMutex);

		m_receiveProgress.total = result > 0 ? m_receiveProgress.total : 0x100000;
		m_receiveProgress.lastTime = GetCurrentTick();
		m_receiveProgress.chunk = size;
	}
	result = sceNpWebApiReadData(m_requestId, buf, size);
	if (result >= 0) {
		ScopedLock lock(&m_progressMutex);

		m_receiveProgress.done += size;
	}
	return result;
}

int WebApiRequest::Write(const void *buf, SceSize size)
{
	{
		ScopedLock lock(&m_progressMutex);

		m_sendProgress.lastTime = GetCurrentTick();
		m_sendProgress.chunk = size;
	}

	int result = sceNpWebApiSendRequest(m_requestId, buf, size);

	if (result >= 0) {
		ScopedLock lock(&m_progressMutex);

		m_sendProgress.done += size;
	}
	return result;
}

void WebApiRequest::SetPath(const char *fmt, ...)
{
	va_list args;

	va_start(args, fmt);

	int length = sce_paf_vsnprintf(NULL, 0, fmt, args);
	char path[length + 1];

	sce_paf_vsnprintf(path, length + 1, fmt, args);
	va_end(args);
	m_path = path;
	if (NeedsLanguage()) {
		int separator = '?';

		if (m_path.find('?') != paf::string::npos)
			separator = '&';
		m_path.append(FormatString("%cnpLanguage=%s", separator, GetLanguageCode()));
	}
}

}
