#include "second_screen.h"
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <kernel/appmgr.h>
#include <livespace_db/appinfo_sclient_g.h>
#include <livespace_db/livespace_db_internal.h>
#include <std/string.h>
#include <common/main_thread_call_list.h>
#include <common/string_util.h>
#include <image/image.h>
#include <graphics/gutil.h>
#include <kernel/sysmodule_ids.h>

extern "C" {
int sceAppMgrQuitApp(SceUID appId);
int sceSysmoduleLoadModuleInternal(uint32_t id);
int sceSysmoduleUnloadModuleInternal(uint32_t id);
}

using paf::Plugin;
using paf::Url;
using paf::string;
using paf::wstring;
using paf::ui::WebView;
using paf::common::MainThreadCallList;
using paf::common::SharedPtr;
using paf::common::Utf8ToUtf16;
using paf::graph::Surface;
using paf::graph::SurfacePool;
using paf::image::Image;
using paf::image::ImageBuffer;
using paf::image::ImageExtent;

static void *g_appDialogCallback = NULL;
static int32_t g_waitRunningCount = 0;
static int32_t g_waitStoppedCount = 0;

bool WebViewController::IsOtherAppRunning()
{
	char titleId[32] = { 0 };
	SceAppMgrAppStatus status;

	sce_paf_memset(&status, 0, sizeof(status));

	int res = sceAppMgrGetStatusByAppId(-3, &status);
	sce_paf_memcpy(titleId, status.appName, sizeof(titleId));

	if (res == (int)0x80802010 || res == (int)0x80802012)
		return false;
	if (res != 0)
		return true;
	if (sce_paf_strcmp(titleId, "NPXS10083") == 0 ||
	    sce_paf_strcmp(titleId, "NPXS10017") == 0)
		return false;
	return true;
}

void WebViewController::SetLoaded()
{
	m_loaded = true;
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

bool WebViewController::IsLoaded() const
{
	return m_loaded;
}

void WebViewController::ClearLoaded()
{
	m_loaded = false;
}

void WebViewController::SetBaseUrl(const Url &url)
{
	m_bridge.SetBaseUrl(url);
}

bool WebViewController::IsBusy() const
{
	if (m_bridge.HasActiveTask() || !IsDialogIdle())
		return true;
	return false;
}

static int QueryAppIconAndTitle(Plugin *plugin, SceUID appId,
				Surface **outIcon, string *outTitle)
{
	static const uint32_t kTitleLangKeys[20] = {
		0xCF222A72u, 0xD0222C05u, 0xCD22274Cu, 0xCE2228DFu,
		0xCB222426u, 0xCC2225B9u, 0xC9222100u, 0xCA222293u,
		0xD722370Au, 0xD822389Du, 0x55253BFBu, 0x54253A68u,
		0x57253F21u, 0x56253D8Eu, 0x59254247u, 0x582540B4u,
		0x5B25456Du, 0x5A2543DAu, 0x4D252F63u, 0x4C252DD0u
	};

	char titleId[32] = { 0 };
	SceAppMgrAppStatus status;

	sce_paf_memset(&status, 0, sizeof(status));
	int ret = sceAppMgrGetStatusByAppId(appId, &status);
	sce_paf_memcpy(titleId, status.appName, sizeof(titleId));
	if (ret != 0)
		return (int)0x80AF0025;

	AppInfoSClientG client;
	if (client.Initialize() != 0)
		return (int)0x80AF0021;

	SharedPtr<LsdbIcon> icon(new LsdbIcon());
	string titleIdStr(titleId);
	if (client.FindTitleIcon(&titleIdStr, &icon, false) != 0)
		return (int)0x80AF0021;

	const char *titleText = icon->title.c_str();
	LsdbAppInfoPtr appInfo(new LsdbAppInfo());
	if (client.GetAppInfo(&titleIdStr, &appInfo) != 0)
		return (int)0x80AF0021;

	if (SceLsdb_41019D89(&appInfo))
		return (int)0x80AF0004;

	const char *defaultTitle = LsdbValueText((*appInfo)[LSDB_KEY_TITLE]);
	if (defaultTitle != NULL)
		titleText = defaultTitle;

	uint32_t langKey = kTitleLangKeys[plugin->m_locale];
	LsdbAppInfo::iterator it = appInfo->find(langKey);
	if (it == appInfo->end())
		it = appInfo->find(LSDB_KEY_TITLE);
	if (it != appInfo->end())
		titleText = LsdbValueText(it->second);

	string resolvedTitle(titleText != NULL ? titleText : "");
	*outTitle = resolvedTitle;

	SharedPtr<Image> img = Image::Open(icon->iconPath.c_str(), NULL, paf::image::ImageFormat_None, 0, 0);
	SurfacePool *pool = paf::gutil::GetDefaultSurfacePool();
	if (img.get() != NULL) {
		ImageExtent ext = img->GetExtent();
		if (ext.w <= 0 || ext.h <= 0)
			return (int)0x80AF0022;

		SharedPtr<Image> converted = img->ConvertMode(ImageMode_RGBA8888);
		converted->Load(true);
		img = converted;

		Surface *surf = new Surface(pool, ext.w, ext.h,
					    ImageMode_RGBA8888,
					    ImageOrder_Linear,
					    1, 1, 0);
		if (surf != NULL)
			surf->AddRef();
		if (surf != *outIcon) {
			if (*outIcon != NULL)
				(*outIcon)->Release();
			*outIcon = surf;
			if (surf != NULL)
				surf->AddRef();
		}
		if (surf != NULL)
			surf->Release();

		if (*outIcon != NULL && (*outIcon)->GetMemory() != NULL) {
			ImageBuffer buf = img->ToBuffer(true);
			(*outIcon)->Copy(0, buf.buff, ImageOrder_Linear, 0, -1);
		}
		client.Terminate();
		return 0;
	}

	client.Terminate();
	return (int)0x80AF0022;
}

bool WebViewController::ShowAppLaunchDialog(SceUID appId, uint32_t msgId)
{
	if (m_bridge.HasActiveTask())
		return true;
	if (TopMenuPage::IsBusy())
		return true;

	Plugin *plugin = Plugin::Find("second_screen");
	if (sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_SQLITE_VSH) != 0 ||
	    sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_DBUTIL) != 0)
		return true;

	string appTitle;
	Surface *icon = NULL;
	int ret = QueryAppIconAndTitle(plugin, appId, &icon, &appTitle);
	if (ret == (int)0x80AF0004) {
		if (sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_DBUTIL) == 0)
			sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_SQLITE_VSH);
		if (icon != NULL)
			icon->Release();
		return false;
	}

	if (ret != 0) {
		if (sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_DBUTIL) == 0)
			sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_SQLITE_VSH);
		if (icon != NULL)
			icon->Release();
		return true;
	}

	if (sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_DBUTIL) != 0 ||
	    sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_SQLITE_VSH) != 0) {
		if (icon != NULL)
			icon->Release();
		return true;
	}

	wstring wideTitle;
	Utf8ToUtf16(appTitle, &wideTitle, 0);
	if (OpenAppDialog(plugin, msgId, icon, wideTitle.c_str()) == 0)
		MainThreadCallList::Register(WebViewController::OnAppDialogPoll, this);

	if (icon != NULL)
		icon->Release();
	return true;
}

void WebViewController::ShowWaitDialog()
{
	if (m_bridge.HasActiveTask())
		return;
	if (TopMenuPage::IsBusy())
		return;

	Plugin *plugin = Plugin::Find("second_screen");
	if (OpenCommonDialogById(plugin, 0x632B6733u, &SceCommonGuiDialog_2A68B4A4) == 0) {
		g_waitRunningCount = 0;
		g_waitStoppedCount = 0;
		MainThreadCallList::Register(WebViewController::OnWaitDialogPoll, this);
	}
}

bool WebViewController::QuitOtherApp()
{
	SceAppMgrAppStatus status;

	sce_paf_memset(&status, 0, sizeof(status));
	return sceAppMgrGetStatusByAppId(-3, &status) == 0 &&
	       sceAppMgrQuitApp(status.appId) == 0;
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

void WebViewController::OnHistoryChanged(WebView *, bool, bool)
{
}

void WebViewController::OnConfirm(WebView *, const paf::common::String &)
{
}

void WebViewController::OnAppDialogPoll(void *userdata)
{
	if (IsDialogOpen()) {
		ClearDialogState();
		MainThreadCallList::Unregister(WebViewController::OnAppDialogPoll, userdata);
		TopMenuPage::OnAppDialogClosed();
	}
}

void WebViewController::OnWaitDialogPoll(void *userdata)
{
	WebViewController *self = static_cast<WebViewController *>(userdata);
	if (self->IsOtherAppRunning()) {
		g_waitStoppedCount = 0;
		if (++g_waitRunningCount < 180)
			return;
	} else {
		g_waitRunningCount = 0;
		if (++g_waitStoppedCount < 20)
			return;
	}
	CloseCommonDialog();
	MainThreadCallList::Unregister(WebViewController::OnWaitDialogPoll, userdata);
	TopMenuPage::OnAppDialogClosed();
}

void WebViewController::SetAppDialogCallback(void *cb)
{
	g_appDialogCallback = cb;
}

uint32_t g_companionSystemParam;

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
