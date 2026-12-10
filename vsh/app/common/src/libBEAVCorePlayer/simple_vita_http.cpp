/*
 * SimpleVITAHttp: one seekable HTTP resource over SceHttp.
 */
#include "simple_vita_http.h"

#define SIMPLE_VITA_HTTP_RESOLVE_TIMEOUT	1000000
#define SIMPLE_VITA_HTTP_RESOLVE_RETRY		3
#define SIMPLE_VITA_HTTP_RANGE_SIZE		30

/* The SSL error detail after which a read is retried. */
#define SIMPLE_VITA_HTTP_SSL_DETAIL_RETRY	54

#define SIMPLE_VITA_HTTP_SEEK_SET	0
#define SIMPLE_VITA_HTTP_SEEK_CUR	1
#define SIMPLE_VITA_HTTP_SEEK_END	2

SimpleVITAHttp::SimpleVITAHttp()
{
	ResetConfig();
	m_templateId = 0;
	m_connectionId = 0;
	m_requestId = 0;
	m_url = 0;
	m_opened = false;
	m_contentLength = (SceUInt64)-1;
	m_position = 0;
	m_mutex = beOsMutexCreate();
}

void SimpleVITAHttp::Unlock()
{
	beOsMutexUnlock(m_mutex);
}

void SimpleVITAHttp::Lock()
{
	beOsMutexLock(m_mutex);
}

void SimpleVITAHttp::CloseConnection()
{
	Lock();
	DeleteHandles();
	Unlock();
}

void SimpleVITAHttp::Close()
{
	CloseConnection();
	Lock();
	if (m_url != 0) {
		delete[] m_url;
		m_url = 0;
	}
	if (m_postData != 0)
		delete[] m_postData;
	if (m_contentType != 0)
		delete[] m_contentType;
	ResetConfig();
	m_opened = false;
	Unlock();
}

SimpleVITAHttp::~SimpleVITAHttp()
{
	Close();
	beOsMutexDelete(m_mutex);
}

bool SimpleVITAHttp::SetupTemplate()
{
	return sceHttpSetAutoRedirect(m_templateId, m_autoRedirect) >= 0
		&& sceHttpSetCookieEnabled(m_templateId, m_cookieEnabled) >= 0
		&& sceHttpSetRecvTimeOut(m_templateId, m_recvTimeout) >= 0
		&& sceHttpSetSendTimeOut(m_templateId, m_sendTimeout) >= 0
		&& sceHttpSetConnectTimeOut(m_templateId, m_connectTimeout) >= 0
		&& sceHttpSetResolveTimeOut(m_templateId, SIMPLE_VITA_HTTP_RESOLVE_TIMEOUT) >= 0
		&& sceHttpSetResolveRetry(m_templateId, SIMPLE_VITA_HTTP_RESOLVE_RETRY) >= 0;
}

bool SimpleVITAHttp::Open(const char *url, LsEventListener *listener, int listenerId,
	const SimpleVITAHttpConfig *config)
{
	int ret;
	int statusCode;
	LsEvent statusEvent;
	LsEvent errorEvent;

	if (config != 0) {
		g_beOsClib.memcpy(m_userAgent, config->userAgent, sizeof(m_userAgent));
		m_recvTimeout = config->recvTimeout;
		m_sendTimeout = config->sendTimeout;
		m_connectTimeout = config->connectTimeout;
		m_method = config->method;
		m_autoRedirect = config->autoRedirect;
		m_cookieEnabled = config->cookieEnabled;
		m_expectedStatus = config->expectedStatus;
		if (config->postData != 0) {
			m_postData = new char[config->postDataSize + 1];
			g_beOsClib.memset(m_postData, 0, config->postDataSize + 1);
			g_beOsClib.memcpy(m_postData, config->postData, config->postDataSize);
			m_postDataSize = config->postDataSize;
		}
		if (config->contentType != 0) {
			m_contentType = new char[g_beOsClib.strlen(config->contentType) + 1];
			g_beOsClib.strncpy(m_contentType, config->contentType, g_beOsClib.strlen(config->contentType) + 1);
		}
	} else {
		ResetConfig();
	}
	if (m_url != 0) {
		delete[] m_url;
		m_url = 0;
	}
	m_url = new char[g_beOsClib.strlen(url) + 1];
	if (m_url == 0)
		return false;
	g_beOsClib.memset(m_url, 0, g_beOsClib.strlen(url) + 1);
	g_beOsClib.memcpy(m_url, url, g_beOsClib.strlen(url));
	Lock();
	do {
		ret = sceHttpCreateTemplate(m_userAgent, SCE_HTTP_VERSION_1_1, SCE_TRUE);
		if (ret < 0)
			break;
		m_templateId = ret;
		if (!SetupTemplate())
			break;
		ret = sceHttpCreateConnectionWithURL(m_templateId, m_url, SCE_TRUE);
		if (ret < 0)
			break;
		m_connectionId = ret;
		ret = sceHttpCreateRequestWithURL(ret, m_method, m_url, 0);
		if (ret < 0)
			break;
		m_requestId = ret;
		if (m_contentType != 0) {
			ret = sceHttpAddRequestHeader(m_requestId, "Content-Type", m_contentType, SCE_HTTP_HEADER_OVERWRITE);
			if (ret < 0)
				break;
		}
		if (m_postData != 0 && m_postDataSize != 0) {
			ret = sceHttpSetRequestContentLength(m_requestId, m_postDataSize);
			if (ret < 0)
				break;
		}
		ret = sceHttpSendRequest(m_requestId, m_postData, m_postDataSize);
		if (ret < 0)
			break;
		ret = sceHttpGetStatusCode(m_requestId, &statusCode);
		if (ret < 0)
			break;
		if (statusCode != m_expectedStatus && statusCode != 200 && statusCode != 0) {
			if (listener != 0) {
				statusEvent.id = listenerId;
				statusEvent.type = LS_EVENT_HTTP_STATUS;
				statusEvent.code = statusCode;
				listener->OnEvent(&statusEvent);
			}
			break;
		}
		ret = sceHttpGetResponseContentLength(m_requestId, &m_contentLength);
		if (ret < 0) {
			if (ret != SCE_HTTP_ERROR_NO_CONTENT_LENGTH && ret != SCE_HTTP_ERROR_CHUNK_ENC)
				break;
			m_contentLength = (SceUInt64)-1;
		}
		m_position = 0;
		m_opened = true;
		Unlock();
		return true;
	} while (0);
	Unlock();
	Close();
	if (listener != 0 && ret < 0) {
		errorEvent.id = listenerId;
		errorEvent.type = LS_EVENT_ERROR;
		errorEvent.code = ret;
		listener->OnEvent(&errorEvent);
	}
	return false;
}

SceInt64 SimpleVITAHttp::Seek(SceInt64 offset, int whence)
{
	SceUInt64 target;
	int ret;
	int statusCode;
	char range[SIMPLE_VITA_HTTP_RANGE_SIZE];

	if (!m_opened)
		return -1;
	Lock();
	target = 0;
	switch (whence) {
	case SIMPLE_VITA_HTTP_SEEK_SET:
		target = offset;
		break;
	case SIMPLE_VITA_HTTP_SEEK_CUR:
		target = m_position + offset;
		break;
	case SIMPLE_VITA_HTTP_SEEK_END:
		target = m_contentLength - offset;
		break;
	}
	if (target == m_position) {
		Unlock();
		return m_position;
	}
	DeleteHandles();
	ret = sceHttpCreateTemplate(m_userAgent, SCE_HTTP_VERSION_1_1, SCE_TRUE);
	if (ret < 0) {
		Unlock();
		CloseConnection();
		return ret;
	}
	m_templateId = ret;
	if (!SetupTemplate()) {
		Unlock();
		CloseConnection();
		return ret;
	}
	ret = sceHttpCreateConnectionWithURL(m_templateId, m_url, SCE_TRUE);
	if (ret < 0) {
		Unlock();
		CloseConnection();
		return ret;
	}
	m_connectionId = ret;
	ret = sceHttpCreateRequestWithURL(ret, m_method, m_url, 0);
	if (ret < 0) {
		Unlock();
		CloseConnection();
		return ret;
	}
	m_requestId = ret;
	g_beOsClib.snprintf(range, sizeof(range), "bytes=%llu-", target);
	ret = sceHttpAddRequestHeader(m_requestId, "Range", range, SCE_HTTP_HEADER_OVERWRITE);
	if (ret < 0) {
		Unlock();
		CloseConnection();
		return ret;
	}
	if (m_contentType != 0) {
		ret = sceHttpAddRequestHeader(m_requestId, "Content-Type", m_contentType, SCE_HTTP_HEADER_OVERWRITE);
		if (ret < 0) {
			Unlock();
			CloseConnection();
			return ret;
		}
	}
	if (m_postData != 0 && m_postDataSize != 0) {
		ret = sceHttpSetRequestContentLength(m_requestId, m_postDataSize);
		if (ret < 0) {
			Unlock();
			CloseConnection();
			return ret;
		}
	}
	ret = sceHttpSendRequest(m_requestId, m_postData, m_postDataSize);
	if (ret < 0) {
		if (ret == SCE_HTTP_ERROR_TIMEOUT) {
			m_position = target;
			Unlock();
			return ret;
		}
		Unlock();
		CloseConnection();
		return ret;
	}
	ret = sceHttpGetStatusCode(m_requestId, &statusCode);
	if (ret < 0) {
		Unlock();
		CloseConnection();
		return ret;
	}
	if (statusCode == m_expectedStatus || statusCode == 206 || statusCode == 200 || statusCode == 416) {
		m_position = target;
		Unlock();
		return m_position;
	}
	Unlock();
	CloseConnection();
	return -1;
}

int SimpleVITAHttp::Read(void *buffer, SceUInt32 size)
{
	SceInt32 errNum;
	SceUInt32 detail;
	SceInt64 position;
	int ret;
	int retry;

	Lock();
	ret = sceHttpReadData(m_requestId, buffer, size);
	if (ret == 0 || ret == SCE_HTTP_ERROR_TIMEOUT) {
		Unlock();
		position = m_position;
		m_position = 0;
		ret = Seek(position, SIMPLE_VITA_HTTP_SEEK_SET);
		if (ret == position) {
			Lock();
			ret = sceHttpReadData(m_requestId, buffer, size);
		} else {
			m_position = position;
			if (ret != SCE_HTTP_ERROR_INVALID_ID)
				return ret;
			Lock();
		}
	}
	retry = 0;
	if (ret == SCE_HTTP_ERROR_INVALID_ID) {
		do {
			if (retry >= RETRY_MAX || !m_opened)
				break;
			ret = Reconnect(buffer, size, SIMPLE_VITA_HTTP_SEEK_SET);
			retry++;
		} while (ret < 0);
	}
	if (ret == SCE_HTTP_ERROR_SSL) {
		g_beOsClib.printf("SimpleVITAHttp::Read SCE_HTTP_ERROR_SSL\n");
		errNum = 0;
		detail = 0;
		if (sceHttpsGetSslError(m_requestId, &errNum, &detail) == 0) {
			g_beOsClib.printf("SimpleVITAHttp::Read ssl_error(0x%x),detail(0x%x)\n", errNum, detail);
			if (detail == SIMPLE_VITA_HTTP_SSL_DETAIL_RETRY) {
				for (retry = 0; ret < 0 && retry < RETRY_MAX && m_opened; retry++)
					ret = Reconnect(buffer, size, SIMPLE_VITA_HTTP_SEEK_SET);
			}
		}
	}
	if (ret < 0) {
		Unlock();
		return ret;
	}
	m_position += ret;
	Unlock();
	return ret;
}

SceUInt64 SimpleVITAHttp::GetContentLength()
{
	return m_contentLength;
}

SceUInt64 SimpleVITAHttp::GetPosition()
{
	return m_position;
}

bool SimpleVITAHttp::IsConnected()
{
	return m_templateId > 0 && m_connectionId > 0;
}

int SimpleVITAHttp::GetResponseHeader(char *buffer, SceSize size, const char *name)
{
	char *header;
	const char *value;
	SceSize headerSize;
	SceSize length;
	int result = -1;

	Lock();
	if (IsConnected() && sceHttpGetAllResponseHeaders(m_requestId, &header, &headerSize) >= 0
		&& sceHttpParseResponseHeader(header, headerSize, name, &value, &length) >= 0 && length + 1 < size) {
		g_beOsClib.strncpy(buffer, value, length);
		result = length;
		buffer[length] = '\0';
	}
	Unlock();
	return result;
}
