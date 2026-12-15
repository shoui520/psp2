#include "second_screen.h"
#include <std/string.h>
#include <common/string_util.h>

using paf::Url;
using paf::string;

static bool StartsWith(const string &str, const char *prefix)
{
	string p(prefix);
	string sub = str.substr(0, p.size());
	return sub == p;
}

static WebBridgeTask *HandleSetSleepPrevention(const string &mode)
{
	if (sce_paf_strcmp(mode.c_str(), string("0").c_str()) == 0)
		g_pageManager->SetKeepOledOn(false);
	else if (sce_paf_strcmp(mode.c_str(), string("1").c_str()) == 0)
		g_pageManager->SetKeepOledOn(true);
	return NULL;
}

WebBridge::WebBridge()
	: m_activeTask(NULL), m_initTask(NULL)
{
}

WebBridge::~WebBridge()
{
}

void WebBridge::SetBaseUrl(const Url &url)
{
	m_baseUrl = url.GetBaseUrlString();
	m_url = url;
}

void WebBridge::Reset()
{
	if (m_activeTask != NULL)
		m_activeTask->Cancel(false);
	if (m_initTask != NULL)
		m_initTask->Cancel(false);
	m_baseUrl.assign(NULL, 0);
	m_url = Url(string(""));
}

bool WebBridge::HasActiveTask() const
{
	return m_activeTask != NULL || m_initTask != NULL;
}

void WebBridge::SetUrl(const Url &url)
{
	m_url = url;
}

Url WebBridge::GetUrl() const
{
	return m_url;
}

void WebBridge::HandleRequest(paf::ui::WebView *view, const Url &url)
{
	string urlStr = url.GetUrlString();
	if (m_activeTask != NULL || m_initTask != NULL) {
		if (m_initTask != NULL)
			return;
		if (!StartsWith(urlStr, "scepsapp2ndscreenex://initialize"))
			return;
	}
	if (StartsWith(urlStr, "scepsapp2ndscreenex://setSleepPrevention?mode=")) {
		string prefix("scepsapp2ndscreenex://setSleepPrevention?mode=");
		string mode = urlStr.substr(prefix.size(), string::npos);
		m_activeTask = HandleSetSleepPrevention(mode);
	}
}

void WebBridge::FinishTask(bool isInitTask)
{
	if (isInitTask) {
		delete m_initTask;
		m_initTask = NULL;
	} else {
		delete m_activeTask;
		m_activeTask = NULL;
	}
}
