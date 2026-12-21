/*
 * Shared WebViewListener, WebViewDataListener, and tilebackend init/term
 * helpers statically linked by VSH WebView applications (tel_reg_main,
 * initialsetup, webbrowser, remoteplay, ...).
 */
#ifndef VSH_APP_COMMON_WEBVIEW_APP_COMMON_WEBVIEW_LISTENER_H
#define VSH_APP_COMMON_WEBVIEW_APP_COMMON_WEBVIEW_LISTENER_H

#include <stdint.h>
#include <scetypes.h>
#include <kernel/sysmem/memblock.h>
#include <job/job.h>
#include "web_view.h"

class AppCommonWebViewListener : public paf::ui::WebViewListener {
public:
	AppCommonWebViewListener();
	virtual ~AppCommonWebViewListener();

	virtual int Initialize(paf::ui::WebView *view);
	virtual int Terminate(paf::ui::WebView *view);
	virtual bool IsRestartRequired();
	virtual bool IsMiniWebCoreForGame();
	virtual int DestroyWebCore(int mode);
	virtual int DestroyRunningWebCore();

	void SetMemorySize(uint32_t size);
	void SetMiniWebCore();

	int LaunchOrRestartWebCore(bool forceRestart);
	void OnWebCoreWatcherResult(bool running);

private:
	static int OnWebCoreWatcher(int notifyId, int notifyCount, int notifyArg, void *common);
	static int OnWebCoreMiniWatcher(int notifyId, int notifyCount, int notifyArg, void *common);
	static paf::string BuildWebCoreLaunchParam();

	paf::job::JobQueue *m_jobQueue;
	/* SetMemorySize's, never stored: the constructor leaves it */
	uint32_t m_memorySize;
	bool m_initialized;
	/* only ever false here */
	bool m_restartRequired;
	bool m_forceMini;
	bool m_isMiniRunning;
	/* cleared at each WebKit process launch */
	bool m_restartPending;
	SceUID m_webCorePid;
	paf::ui::WebView *m_webView;
};

class AppCommonWebViewDataListener : public paf::ui::WebViewDataListener {
public:
	AppCommonWebViewDataListener();
	virtual ~AppCommonWebViewDataListener();

	virtual int OnSelect(paf::ui::WebView *view, const paf::ui::WebViewSelectInfo &info);
	virtual int OnChooseFile(paf::ui::WebView *view);
	virtual int OnFileChooserClosed();
	virtual int OnData(paf::ui::WebViewDataEvent event, paf::ui::WebView *view);

private:
	paf::ui::WebView *m_webView;
};

int appCommonTilebackendInit(const char *name, SceSize poolSize,
			     int32_t width, int32_t height,
			     SceKernelMemBlockType poolType);
int appCommonTilebackendTerm(void);

#endif
