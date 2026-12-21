/*
 * Shared WebViewListener, WebViewDataListener, and tilebackend init/term
 * helpers statically linked by VSH WebView applications.
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <scetypes.h>
#include <kernel/appmgr.h>
#include <libkernel/libkernel.h>
#include <kernel/threadmgr.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include <std/new>
#include <plugin.h>
#include <common/shared_ptr.h>
#include <common/string_util.h>
#include <graphics/surface/surface_screen.h>
#include <thread/thread.h>
#include <job/job.h>
#include "tilebackend.h"
#include "app_common_webview_listener.h"

using namespace paf;
using namespace paf::ui;

extern "C" {
int sceAppMgrGetStatusByName(const char *name, void *status);
int sceAppMgrDestroyAppByAppId(SceInt32 appId);
int sceAppMgrIsGameBudgetAppPresent(void);
int SceNetCtl_777FE4C2(SceUID parentPid, SceUID childPid);

int SceWebUIPlugin_732FD74D(void *webMapView, const void *selectInfo);
int SceWebUIPlugin_C59CB476(int32_t kind, void *webMapView, const paf::string &extra);
int SceWebUIPlugin_4B574C0E(const paf::string &header, int64_t contentLen,
			    const paf::string &mimeType);
int SceWebUIPlugin_E6A8A5BC(const void *data, SceSize size);
int SceWebUIPlugin_B888A5A6(int32_t status);
}

namespace {

enum {
	WEBVIEW_LISTENER_ERROR_GENERIC = -2136014847,	/* 0x80AF0001 */
	WEBVIEW_LISTENER_ERROR_INVALID_ARG = -2136014705 /* 0x80AF008F */
};

static __attribute__((noinline)) int getTitleIdByAppId(char *outTitleId, SceSize bufSize,
						       int appId)
{
	SceAppMgrAppStatus status;

	sceClibMemset(&status, 0, sizeof(status));
	int ret = sceAppMgrGetStatusByAppId(appId, &status);
	sceClibStrncpy(outTitleId, status.appName, bufSize);
	return ret;
}

static __attribute__((noinline)) int getAppIdByName(int *outAppId, const char *name)
{
	SceAppMgrAppStatus status;

	sceClibMemset(&status, 0, sizeof(status));
	int ret = sceAppMgrGetStatusByName(name, &status);
	*outAppId = status.appId;
	return ret;
}

static __attribute__((noinline)) int getProcessIdByName(SceUID *outPid, const char *name)
{
	SceAppMgrAppStatus status;

	sceClibMemset(&status, 0, sizeof(status));
	int ret = sceAppMgrGetStatusByName(name, &status);
	*outPid = status.processId;
	return ret;
}

static __attribute__((noinline)) int destroyAppByAppId(SceInt32 appId)
{
	return sceAppMgrDestroyAppByAppId(appId);
}

class WebViewListenerProcessRestartJob : public job::JobItem {
public:
	WebViewListenerProcessRestartJob(AppCommonWebViewListener *listener)
		: job::JobItem("WebViewListenerProcessRestartJob", NULL),
		  m_listener(listener)
	{
	}

	virtual ~WebViewListenerProcessRestartJob()
	{
	}

	virtual int Run()
	{
		int appId = -1;

		if (getAppIdByName(&appId, "NPXS10083") == 0 && appId > 0) {
			destroyAppByAppId(appId);
			while (getAppIdByName(&appId, "NPXS10083") != APPMGR_ERROR_NOT_FOUND)
				thread::Sleep(100);
		}
		if (getAppIdByName(&appId, "NPXS10084") == 0 && appId > 0) {
			destroyAppByAppId(appId);
			while (getAppIdByName(&appId, "NPXS10084") != APPMGR_ERROR_NOT_FOUND)
				thread::Sleep(100);
		}
		return 0;
	}

	virtual void Finish(int result)
	{
		if (result == 0)
			m_listener->LaunchOrRestartWebCore(false);
	}

private:
	AppCommonWebViewListener *m_listener;
};

class WebViewListenerSilkCoreRestartJob : public job::JobItem {
public:
	WebViewListenerSilkCoreRestartJob(AppCommonWebViewListener *listener)
		: job::JobItem("WebViewListenerSilkCoreRestartJob", NULL),
		  m_listener(listener)
	{
	}

	virtual ~WebViewListenerSilkCoreRestartJob()
	{
	}

	virtual int Run()
	{
		int appId = -1;

		if (getAppIdByName(&appId, "NPXS10017") == 0 && appId > 0) {
			destroyAppByAppId(appId);
			while (getAppIdByName(&appId, "NPXS10017") != APPMGR_ERROR_NOT_FOUND)
				thread::Sleep(100);
		}
		if (getAppIdByName(&appId, "NPXS10037") == 0 && appId > 0) {
			destroyAppByAppId(appId);
			while (getAppIdByName(&appId, "NPXS10037") != APPMGR_ERROR_NOT_FOUND)
				thread::Sleep(100);
		}
		return 0;
	}

	virtual void Finish(int result)
	{
		if (result == 0)
			m_listener->LaunchOrRestartWebCore(false);
	}

private:
	AppCommonWebViewListener *m_listener;
};

} /* namespace */

/* ========================================================================= */
/* AppCommonWebViewListener                                                  */
/* ========================================================================= */

AppCommonWebViewListener::AppCommonWebViewListener()
	: m_jobQueue(NULL),
	  m_initialized(false),
	  m_restartRequired(false),
	  m_forceMini(false),
	  m_isMiniRunning(false),
	  m_restartPending(false),
	  m_webCorePid(-1),
	  m_webView(NULL)
{
	job::JobQueue::Option opt;
	opt.priority = 0x10000100;
	m_jobQueue = new job::JobQueue("SceAppCommonWebViewListenerJob", &opt);
}

AppCommonWebViewListener::~AppCommonWebViewListener()
{
	if (m_jobQueue != NULL) {
		delete m_jobQueue;
		m_jobQueue = NULL;
	}
}

string AppCommonWebViewListener::BuildWebCoreLaunchParam()
{
	int parentAppId = -1;
	SceAppMgrAppStatus status;

	sce_paf_memset(&status, 0, sizeof(status));
	if (sceAppMgrGetStatusByAppId(-2, &status) == 0)
		parentAppId = status.appId;

	string param;
	param.append("Parent_app_id");
	param.append(":");
	char numBuf[64];
	sce_paf_snprintf(numBuf, sizeof(numBuf), "%lld", (long long)parentAppId);
	param.append(string(numBuf));
	param.append(",");

	char postfixBuf[12];
	sce_paf_snprintf(postfixBuf, 9, "%08x", (unsigned int)status.processId);
	param.append("CONNECTION_POSTFIX");
	param.append(":");
	param.append(postfixBuf);
	param.append(",");

	sceAppMgrGetStatusByName("NPXS10013", &status);
	uint16_t inspectorPort = (status.processRunRequested != 0) ? 860 : 0;
	param.append("MANX_INSPECTOR_SERVER_PORT");
	param.append(":");
	char portBuf[64];
	sce_paf_snprintf(portBuf, sizeof(portBuf), "%lld", (long long)inspectorPort);
	param.append(string(portBuf));

	if (sceAppMgrGetStatusByAppId(-3, &status) == 0 && status.appId != -1) {
		char gameTitleId[16];
		memset(gameTitleId, 0, sizeof(gameTitleId));
		getTitleIdByAppId(gameTitleId, sizeof(gameTitleId), status.appId);
		param.append(",");
		param.append("Game_app_id");
		param.append(":");
		param.append(gameTitleId);
	}

	return param;
}

int AppCommonWebViewListener::LaunchOrRestartWebCore(bool forceRestart)
{
	int appId = -1;
	int silkRet = getAppIdByName(&appId, "NPXS10017");
	int silkMiniRet = getAppIdByName(&appId, "NPXS10037");

	if (silkRet == 0 || silkMiniRet == 0) {
		common::SharedPtr<job::JobItem> item(new WebViewListenerSilkCoreRestartJob(this));
		m_jobQueue->Enqueue(item);
		return 0;
	}

	int hasFull = 0;
	int hasMini = 0;
	bool gameBudgetPresent = false;

	int ret = getAppIdByName(&appId, "NPXS10083");
	if (ret == 0 && appId > 0) {
		hasFull = 1;
	} else {
		if (ret != APPMGR_ERROR_NOT_FOUND)
			return ret;
		ret = getAppIdByName(&appId, "NPXS10084");
		if (ret != 0) {
			if (ret != APPMGR_ERROR_NOT_FOUND)
				return ret;
		} else {
			hasMini = 1;
		}
		gameBudgetPresent = (sceAppMgrIsGameBudgetAppPresent() != 0);
	}

	bool pidMismatch = false;
	if (hasFull != 0) {
		SceUID pid = -1;
		getProcessIdByName(&pid, "NPXS10083");
		pidMismatch = (m_webCorePid != pid);
	}
	if (hasMini != 0) {
		SceUID pid = -1;
		getProcessIdByName(&pid, "NPXS10084");
		if (m_webCorePid != pid)
			pidMismatch = true;
	}

	if ((forceRestart && (hasFull | hasMini) != 0) || pidMismatch) {
		common::SharedPtr<job::JobItem> item(new WebViewListenerProcessRestartJob(this));
		m_jobQueue->Enqueue(item);
		return 0;
	}

	if (m_forceMini) {
		m_restartPending = false;
		AppmgrLaunchAppByNameOption opt;
		sce_paf_memset(&opt, 0, sizeof(opt));
		opt.size = sizeof(opt);
		opt.launchMode = 0x20000;
		opt.launchCallbackId = sceKernelCreateCallback("SceWebCoreProcessWatcherMini", 0,
							       OnWebCoreMiniWatcher, this);
		string param = BuildWebCoreLaunchParam();
		return sceAppMgrLaunchAppByName2("NPXS10084", param.c_str(), &opt);
	}

	if (hasFull != 0) {
		m_restartPending = false;
		AppmgrLaunchAppByNameOption opt;
		sce_paf_memset(&opt, 0, sizeof(opt));
		opt.size = sizeof(opt);
		opt.launchMode = 0x20000;
		opt.launchCallbackId = sceKernelCreateCallback("SceWebCoreProcessWatcher", 0,
							       OnWebCoreWatcher, this);
		string param = BuildWebCoreLaunchParam();
		return sceAppMgrLaunchAppByName2("NPXS10083", param.c_str(), &opt);
	}

	if (hasMini != 0) {
		if (gameBudgetPresent) {
			m_restartPending = false;
			AppmgrLaunchAppByNameOption opt;
			sce_paf_memset(&opt, 0, sizeof(opt));
			opt.size = sizeof(opt);
			opt.launchMode = 0x20000;
			opt.launchCallbackId = sceKernelCreateCallback("SceWebCoreProcessWatcherMini", 0,
								       OnWebCoreMiniWatcher, this);
			string param = BuildWebCoreLaunchParam();
			return sceAppMgrLaunchAppByName2("NPXS10084", param.c_str(), &opt);
		}
		common::SharedPtr<job::JobItem> item(new WebViewListenerProcessRestartJob(this));
		m_jobQueue->Enqueue(item);
		return 0;
	}

	if (gameBudgetPresent) {
		m_restartPending = false;
		AppmgrLaunchAppByNameOption opt;
		sce_paf_memset(&opt, 0, sizeof(opt));
		opt.size = sizeof(opt);
		opt.launchMode = 0x20000;
		opt.launchCallbackId = sceKernelCreateCallback("SceWebCoreProcessWatcherMini", 0,
							       OnWebCoreMiniWatcher, this);
		string param = BuildWebCoreLaunchParam();
		return sceAppMgrLaunchAppByName2("NPXS10084", param.c_str(), &opt);
	}

	m_restartPending = false;
	AppmgrLaunchAppByNameOption opt;
	sce_paf_memset(&opt, 0, sizeof(opt));
	opt.size = sizeof(opt);
	opt.launchMode = 0x20000;
	opt.launchCallbackId = sceKernelCreateCallback("SceWebCoreProcessWatcher", 0,
						       OnWebCoreWatcher, this);
	string param = BuildWebCoreLaunchParam();
	return sceAppMgrLaunchAppByName2("NPXS10083", param.c_str(), &opt);
}

int AppCommonWebViewListener::Initialize(WebView *view)
{
	int ret = WEBVIEW_LISTENER_ERROR_INVALID_ARG;

	if (view != NULL) {
		m_webView = view;
		ret = LaunchOrRestartWebCore(false);
		if (ret == 0)
			m_initialized = true;
	} else {
		ScePafStdc_D608246A();
	}
	return ret;
}

int AppCommonWebViewListener::Terminate(WebView *view)
{
	if (m_webView == view) {
		m_initialized = false;
		m_webView = NULL;
	}
	return 0;
}

__attribute__((noinline)) void AppCommonWebViewListener::SetMemorySize(uint32_t size)
{
	(void)size;
}

bool AppCommonWebViewListener::IsRestartRequired()
{
	return m_restartRequired;
}

/* initialsetup's: the mini WebCore from the start (the other applications strip it) */
void AppCommonWebViewListener::SetMiniWebCore()
{
	m_forceMini = true;
}

void AppCommonWebViewListener::OnWebCoreWatcherResult(bool running)
{
	m_isMiniRunning = false;

	if (!running) {
		LaunchOrRestartWebCore(false);
		return;
	}

	m_restartPending = false;

	SceAppMgrAppStatus status;
	int ret = sceAppMgrGetStatusByName("NPXS10083", &status);
	if (ret == APPMGR_ERROR_NOT_FOUND) {
		ret = sceAppMgrGetStatusByName("NPXS10084", &status);
		if (ret == 0)
			m_isMiniRunning = true;
	}
	if (ret == 0) {
		SceUID webCorePid = status.processId;
		if (sceAppMgrGetStatusByAppId(-2, &status) == 0)
			SceNetCtl_777FE4C2(status.processId, webCorePid);
	}

	if (m_webView == NULL && m_initialized)
		ScePafStdc_D608246A();
	if (m_webView != NULL)
		m_webView->OnWebCoreStarted();
}

bool AppCommonWebViewListener::IsMiniWebCoreForGame()
{
	bool result = false;
	SceAppMgrAppStatus status;
	int gameBudget = sceAppMgrIsGameBudgetAppPresent();
	int ret = sceAppMgrGetStatusByName("NPXS10084", &status);

	if (gameBudget != 0)
		result = (ret == 0);
	return result;
}

int AppCommonWebViewListener::DestroyWebCore(int mode)
{
	int appId = -1;
	string name;

	switch (mode) {
	case 0:
		name = string("NPXS10083");
		break;
	case 1:
		name = string("NPXS10084");
		break;
	default:
		break;
	}

	int ret = getAppIdByName(&appId, name.c_str());
	if (ret == 0 && appId > 0)
		ret = destroyAppByAppId(appId);
	return ret;
}

int AppCommonWebViewListener::DestroyRunningWebCore()
{
	int result = -1;
	int appId = -1;
	int mode = 0;

	if (getAppIdByName(&appId, "NPXS10083") == 0 && appId > 0) {
		result = 0;
	} else if (getAppIdByName(&appId, "NPXS10084") == 0 && appId > 0) {
		mode = 1;
		result = 0;
	}

	if (result == 0)
		result = DestroyWebCore(mode);
	return result;
}

int AppCommonWebViewListener::OnWebCoreWatcher(int notifyId, int notifyCount,
					       int notifyArg, void *common)
{
	(void)notifyId;
	(void)notifyCount;
	(void)notifyArg;

	AppCommonWebViewListener *self = static_cast<AppCommonWebViewListener *>(common);
	SceAppMgrAppStatus status;
	bool running = false;

	if (sceAppMgrGetStatusByName("NPXS10083", &status) == 0) {
		running = true;
		self->m_webCorePid = status.processId;
	}
	self->OnWebCoreWatcherResult(running);
	return 1;
}

int AppCommonWebViewListener::OnWebCoreMiniWatcher(int notifyId, int notifyCount,
						   int notifyArg, void *common)
{
	(void)notifyId;
	(void)notifyCount;
	(void)notifyArg;

	AppCommonWebViewListener *self = static_cast<AppCommonWebViewListener *>(common);
	SceAppMgrAppStatus status;
	bool running = false;

	if (sceAppMgrGetStatusByName("NPXS10084", &status) == 0) {
		running = true;
		self->m_webCorePid = status.processId;
	}
	self->OnWebCoreWatcherResult(running);
	return 1;
}

/* ========================================================================= */
/* AppCommonWebViewDataListener                                              */
/* ========================================================================= */

AppCommonWebViewDataListener::AppCommonWebViewDataListener()
{
}

AppCommonWebViewDataListener::~AppCommonWebViewDataListener()
{
}

int AppCommonWebViewDataListener::OnSelect(WebView *view, const WebViewSelectInfo &info)
{
	if (Plugin::Find("web_ui_plugin") != NULL && view != NULL) {
		SceWebUIPlugin_732FD74D(view, &info);
		return 0;
	}
	return WEBVIEW_LISTENER_ERROR_GENERIC;
}

int AppCommonWebViewDataListener::OnChooseFile(WebView *view)
{
	m_webView = view;
	if (view != NULL) {
		if (Plugin::Find("web_ui_plugin") != NULL) {
			string empty;
			SceWebUIPlugin_C59CB476(0, view, empty);
		} else {
			view->SetChosenFile(common::String(""), common::String(""));
		}
	}
	return 0;
}

int AppCommonWebViewDataListener::OnFileChooserClosed()
{
	return 0;
}

int AppCommonWebViewDataListener::OnData(WebViewDataEvent event, WebView *view)
{
	if (view == NULL)
		return WEBVIEW_LISTENER_ERROR_INVALID_ARG;
	if (Plugin::Find("web_ui_plugin") == NULL)
		return WEBVIEW_LISTENER_ERROR_GENERIC;

	switch (event.m_type) {
	case WebViewDataEvent::TYPE_START:
		SceWebUIPlugin_4B574C0E(event.m_mimeType, event.m_length, event.m_reserved);
		break;
	case WebViewDataEvent::TYPE_DATA:
		SceWebUIPlugin_E6A8A5BC(event.m_data, event.m_size);
		break;
	case WebViewDataEvent::TYPE_END:
		SceWebUIPlugin_B888A5A6(event.m_result);
		break;
	default:
		break;
	}
	return 0;
}

/* ========================================================================= */
/* Tilebackend setup & teardown                                              */
/* ========================================================================= */

int appCommonTilebackendInit(const char *name, SceSize poolSize,
			     int32_t width, int32_t height,
			     SceKernelMemBlockType poolType)
{
	SceGxmContext *ctx = graph::ScreenSurface::GetRawContext();
	ScePafWebMapView_DE7C5CBE(name, poolSize, poolType, TilebackendTileSize(256, 256));
	TilebackendParam *param = ScePafWebMapView_C2581D7F();
	ScePafWebMapView_6E0719FB(param);
	ScePafWebMapView_273F200C(param);
	struct {
		SceGxmContext *context;
		int32_t width;
		int32_t height;
	} renderParam = { ctx, width, height };
	return ScePafWebMapView_EE99BD02(&renderParam.context);
}

int appCommonTilebackendTerm(void)
{
	TilebackendParam *param = ScePafWebMapView_C2581D7F();
	ScePafWebMapView_DF9BB931();
	ScePafWebMapView_46215CAD();
	ScePafWebMapView_047488BB(param);
	return 0;
}
