/*
 * BECore's HTTP stream: a random-access stream over SimpleVITAHttp, reporting read errors to the
 * listener it was opened with.
 */
#include <libhttp/libhttp_error.h>
#include "be_os.h"
#include "be_stream.h"
#include "ls_plugin.h"
#include "simple_vita_http.h"

BeHttpStream::BeHttpStream()
{
	m_opened = false;
	m_option.listenerId = 0;
	m_option.listener = 0;
	m_option.httpConfig = 0;
	m_http = 0;
}

void BeHttpStream::Close()
{
	if (m_opened) {
		m_opened = false;
		if (m_http != 0) {
			delete m_http;
			m_http = 0;
		}
	}
}

BeHttpStream::~BeHttpStream()
{
	Close();
	if (m_http != 0) {
		delete m_http;
		m_http = 0;
	}
}

bool BeHttpStream::Open(const char *url, int perm, const BeStreamOption *option)
{
	if (m_opened)
		return false;
	if (option != 0) {
		g_beOsClib.memcpy(&m_option, option, sizeof(m_option));
	} else {
		m_option.listenerId = 0;
		m_option.listener = 0;
		m_option.httpConfig = 0;
	}
	if (perm != BE_STREAM_PERM_READ)
		return false;
	if (g_beOsClib.strncasecmp(url, "http://", 7) != 0 && g_beOsClib.strncasecmp(url, "https://", 8) != 0)
		return false;
	m_http = new SimpleVITAHttp();
	if (m_http != 0) {
		m_opened = m_http->Open(url, m_option.listener, m_option.listenerId, m_option.httpConfig);
		if (m_opened) {
			m_openMode = BE_STREAM_RANDOM_ACCESS | BE_STREAM_READ;
			g_beOsClib.strncpy(m_url, url, sizeof(m_url));
			return true;
		}
		if (m_http != 0) {
			delete m_http;
			m_http = 0;
		}
	}
	return false;
}

SceInt64 BeHttpStream::Read(void *buffer, SceUInt32 size)
{
	LsEvent event;
	int ret;

	ret = 0;
	if (m_opened && m_http != 0) {
		ret = m_http->Read(buffer, size);
		if (ret < 0 && m_option.listener != 0) {
			event.id = m_option.listenerId;
			event.type = LS_EVENT_ERROR;
			event.code = ret;
			m_option.listener->OnEvent(&event);
		}
	}
	return ret;
}

SceInt64 BeHttpStream::GetSize()
{
	if (m_opened && m_http != 0)
		return m_http->GetContentLength();
	return -1;
}

SceInt64 BeHttpStream::GetPosition()
{
	if (m_opened && m_http != 0)
		return m_http->GetPosition();
	return 0;
}

SceInt64 BeHttpStream::Seek(SceInt64 offset, int whence)
{
	SceInt64 ret;

	if (m_opened && m_http != 0) {
		ret = m_http->Seek(offset, whence);
		if (ret == SCE_HTTP_ERROR_TIMEOUT)
			ret = m_http->Seek(offset, whence);
	} else {
		ret = -1;
	}
	return ret;
}

SceInt64 BeHttpStream::ReadAt(void *buffer, SceUInt32 size, SceInt64 offset)
{
	if (m_opened && m_http != 0 && offset >= 0 && m_http->Seek(offset, BE_STREAM_SEEK_SET) == offset)
		return m_http->Read(buffer, size);
	return -1;
}

BeHttpStream *BeHttpStream::Create(const char *url)
{
	if (g_beOsClib.strncasecmp(url, "http://", 7) == 0 || g_beOsClib.strncasecmp(url, "https://", 8) == 0)
		return new BeHttpStream();
	return 0;
}
