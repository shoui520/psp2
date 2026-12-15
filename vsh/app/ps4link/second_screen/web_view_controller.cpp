#include "second_screen.h"
#include <appmgr.h>
#include <std/string.h>
#include <common/main_thread_call_list.h>

using paf::Url;
using paf::ui::WebView;
using paf::common::MainThreadCallList;

struct AppMgrStatusBuf {
	uint8_t header[0x0C];
	char titleId[0x20];
	uint8_t rest[0x54];
};

bool WebViewController::IsOtherAppRunning()
{
	char titleId[32] = { 0 };
	AppMgrStatusBuf status;

	sce_paf_memset(&status, 0, sizeof(status));

	int res = sceAppMgrGetStatusByAppId(-3, &status);
	sce_paf_memcpy(titleId, status.titleId, sizeof(titleId));

	if (res == (int)0x80802010 || res == (int)0x80802012)
		return false;
	if (res != 0)
		return true;
	if (sce_paf_strcmp(titleId, "NPXS10083") == 0 ||
	    sce_paf_strcmp(titleId, "NPXS10017") == 0)
		return false;
	return true;
}

void WebViewController::StopLoading()
{
	m_bridge.Reset();
	if (m_polling) {
		MainThreadCallList::Unregister(WebViewController::OnLoadPoll, this);
		m_polling = false;
	}
}

void WebViewController::OnLoadPoll(void *userdata)
{
	WebViewController *self = static_cast<WebViewController *>(userdata);
	if (++self->m_pollCount < 60)
		return;
	self->m_pollCount = 0;

	WebView *view = TopMenuPage::GetWebView();
	if (view == NULL)
		return;

	if (self->IsOtherAppRunning()) {
		self->m_bridge.Reset();
		if (self->m_polling) {
			MainThreadCallList::Unregister(WebViewController::OnLoadPoll, self);
			self->m_polling = false;
		}
		self->m_loaded = true;
	} else {
		view->Start();
	}
}

WebViewController::WebViewController()
	: m_loaded(false), m_polling(false), m_pollCount(0)
{
}

WebViewController::~WebViewController()
{
}

void WebViewController::OnPageReset(WebView *)
{
	if (m_polling) {
		MainThreadCallList::Unregister(WebViewController::OnLoadPoll, this);
		m_polling = false;
	}
}

void WebViewController::StartLoadPoll()
{
	m_polling = true;
	m_pollCount = 0;
	MainThreadCallList::Register(WebViewController::OnLoadPoll, this);
}

void WebViewController::OnLoadFinished(WebView *view, int state)
{
	if (m_polling) {
		MainThreadCallList::Unregister(WebViewController::OnLoadPoll, this);
		m_polling = false;
	}

	switch (state) {
	case 1:
		m_loaded = true;
		break;
	case 4:
		m_bridge.Reset();
		if (m_polling) {
			MainThreadCallList::Unregister(WebViewController::OnLoadPoll, this);
			m_polling = false;
		}
		m_loaded = true;
		break;
	case 5:
		if (IsOtherAppRunning()) {
			m_bridge.Reset();
			if (m_polling) {
				MainThreadCallList::Unregister(WebViewController::OnLoadPoll, this);
				m_polling = false;
			}
			m_loaded = true;
		} else {
			Url url = m_bridge.GetUrl();
			view->LoadUrl(url);
			m_polling = true;
			m_pollCount = 0;
			MainThreadCallList::Register(WebViewController::OnLoadPoll, this);
		}
		break;
	default:
		break;
	}
}

void WebViewController::OnLoadFailed(WebView *, int, const paf::common::String &)
{
}

void WebViewController::OnPageLayout(WebView *)
{
}

void WebViewController::OnTitleChanged(WebView *, const paf::common::String &)
{
}

void WebViewController::OnUrlChanged(WebView *, const Url &url)
{
	m_bridge.SetUrl(url);
}

void WebViewController::OnEvent8(WebView *, int)
{
}

void WebViewController::OnCreateWindow(WebView *, const Url &, int, int, WebView **, bool *)
{
}

void WebViewController::OnEvent12(WebView *view, const Url &url)
{
	m_bridge.HandleRequest(view, url);
}

uint32_t g_companionSystemParam;
int32_t g_dialogStatus;

int GetCompanionSystemParam(int *language, unsigned int *dateFormat, int *timeFormat,
			    int *timeZone, int *summerTime)
{
	*language = 0;
	*dateFormat = 0;
	*timeFormat = 0;
	*timeZone = 0;
	*summerTime = 0;

	uint32_t param = g_companionSystemParam;
	if ((param & 0x100) == 0)
		return 0;

	*language = (uint8_t)param >> 2;
	*dateFormat = (param >> 11) & 3;
	*timeFormat = (param & 0x200) != 0;
	*timeZone = (int)((((param >> 13) & 0x7FF) << 21)) >> 21;
	*summerTime = (param & 0x400) != 0;
	return 1;
}

int GetDialogStatus()
{
	return g_dialogStatus;
}

bool IsDialogIdle()
{
	return g_dialogStatus == 0;
}

bool IsDialogOpen()
{
	return g_dialogStatus > 1 && g_dialogStatus <= 3;
}

void WebViewController::OnHistoryChanged(WebView *, bool, bool)
{
}

void WebViewController::OnConfirm(WebView *, const paf::common::String &)
{
}
