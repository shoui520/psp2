/*
 * SimpleVITAHttp: one seekable HTTP resource over SceHttp. Seeking reopens the request with a
 * Range header; reads that time out or lose the request reconnect at the current position.
 */
#ifndef SIMPLE_VITA_HTTP_H
#define SIMPLE_VITA_HTTP_H

#include <scetypes.h>
#include <libhttp.h>
#include "be_os.h"
#include "ls_plugin.h"

#define SIMPLE_VITA_HTTP_USER_AGENT_SIZE	128

/* How an open request is made; a null configuration takes the defaults. */
typedef struct SimpleVITAHttpConfig {
	char userAgent[SIMPLE_VITA_HTTP_USER_AGENT_SIZE];
	SceUInt32 recvTimeout;
	SceUInt32 sendTimeout;
	SceUInt32 connectTimeout;
	SceInt32 method;
	const char *postData;
	const char *contentType;
	SceUInt32 postDataSize;
	bool autoRedirect;
	bool cookieEnabled;
	int expectedStatus;
} SimpleVITAHttpConfig;

class SimpleVITAHttp {
public:
	SimpleVITAHttp();
	~SimpleVITAHttp();
	void Unlock();
	void Lock();
	void CloseConnection();
	void Close();
	__attribute__((noinline)) bool SetupTemplate();
	bool Open(const char *url, LsEventListener *listener, int listenerId, const SimpleVITAHttpConfig *config);
	SceInt64 Seek(SceInt64 offset, int whence);
	int Read(void *buffer, SceUInt32 size);
	SceUInt64 GetContentLength();
	SceUInt64 GetPosition();
	bool IsConnected();
	int GetResponseHeader(char *buffer, SceSize size, const char *name);

private:
	void ResetConfig()
	{
		m_recvTimeout = DEFAULT_TIMEOUT;
		m_sendTimeout = DEFAULT_TIMEOUT;
		m_connectTimeout = DEFAULT_TIMEOUT;
		m_method = 0;
		g_beOsClib.memset(m_userAgent, 0, sizeof(m_userAgent));
		m_postData = 0;
		m_contentType = 0;
		m_postDataSize = 0;
		m_autoRedirect = true;
		m_cookieEnabled = false;
		m_expectedStatus = 200;
	}

	void DeleteHandles()
	{
		if (m_requestId > 0) {
			sceHttpAbortRequest(m_requestId);
			sceHttpDeleteRequest(m_requestId);
			m_requestId = 0;
		}
		if (m_connectionId > 0) {
			sceHttpDeleteConnection(m_connectionId);
			m_connectionId = 0;
		}
		if (m_templateId > 0) {
			sceHttpDeleteTemplate(m_templateId);
			m_templateId = 0;
		}
	}

	/* Reopens the request at the current position and reads again; called with the lock held. */
	int Reconnect(void *buffer, SceUInt32 size, int whence)
	{
		SceInt64 position;
		int ret;

		Unlock();
		position = m_position;
		m_position = 0;
		ret = Seek(position, whence);
		Lock();
		if (ret == position)
			ret = sceHttpReadData(m_requestId, buffer, size);
		else
			m_position = position;
		return ret;
	}

	enum {
		DEFAULT_TIMEOUT = 5000000,
		RETRY_MAX = 5,
	};

	bool m_opened;
	SceInt32 m_templateId;
	SceInt32 m_connectionId;
	SceInt32 m_requestId;
	char *m_url;
	SceUInt64 m_contentLength;
	SceUInt64 m_position;
	int m_mutex;
	char m_userAgent[SIMPLE_VITA_HTTP_USER_AGENT_SIZE];
	SceUInt32 m_recvTimeout;
	SceUInt32 m_sendTimeout;
	SceUInt32 m_connectTimeout;
	SceInt32 m_method;
	char *m_postData;
	char *m_contentType;
	SceUInt32 m_postDataSize;
	bool m_autoRedirect;
	bool m_cookieEnabled;
	int m_expectedStatus;
};

#endif
