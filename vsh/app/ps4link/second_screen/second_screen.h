#ifndef SCE_SECOND_SCREEN_H
#define SCE_SECOND_SCREEN_H

#include <scetypes.h>
#include <stdint.h>
#include <std/list>
#include <std/map>
#include <std/string>
#include <versatileparam/idparam.h>
#include <url/url.h>
#include <plugin.h>
#include <webview/web_view.h>
#include <job/job.h>

namespace paf {
class Plugin;
namespace graph {
class SurfacePool;
}
namespace ui {
class Widget;
}
}

class SecondScreenSurfacePool {
public:
	SecondScreenSurfacePool();
	~SecondScreenSurfacePool();
	paf::graph::SurfacePool *Initialize();
	void Terminate();
	paf::graph::SurfacePool *GetSurfacePool() const;

private:
	void *m_memory;
	paf::graph::SurfacePool *m_pool;
};

struct SecondScreenEventEntry {
	uint32_t data[5];
};

class SecondScreenEventManager {
public:
	SecondScreenEventManager();
	virtual ~SecondScreenEventManager();

	paf::map<uint32_t, SecondScreenEventEntry> m_handlers;
	paf::list<SecondScreenEventEntry> m_queue;
};

class SecondScreenPageBase {
public:
	SecondScreenPageBase(paf::Plugin *plugin, const paf::IDParam &pageId)
		: m_userdata(NULL), m_plugin(plugin), m_pageId(pageId),
		  m_initialized(false), m_root(NULL)
	{
	}

	virtual void OnCreate() {}
	virtual void OnDestroy() {}
	virtual void SetPlugin(paf::Plugin *plugin) { m_plugin = plugin; }
	virtual void OnInit(paf::ui::Widget *root);
	virtual void OnOpen() {}
	virtual void OnClose() {}
	virtual void OnActivate() {}
	virtual void OnDeactivate() {}
	virtual void OnFocusIn() {}
	virtual void OnFocusOut() {}
	virtual void OnBack() {}
	virtual void OnUpdate() {}
	virtual ~SecondScreenPageBase() {}

	void *m_userdata;
	paf::Plugin *m_plugin;
	paf::IDParam m_pageId;
	bool m_initialized;
	paf::ui::Widget *m_root;
};

class WebBridgeJobItem : public paf::job::JobItem {
public:
	typedef void (*FinishCallback)(WebBridgeJobItem *job, void *userdata, int result);

	WebBridgeJobItem(const char *name, FinishCallback cb, void *userdata);
	virtual ~WebBridgeJobItem();
	virtual void Finish(int result);

	FinishCallback m_finishCallback;
	void *m_userdata;
};

class WebBridgeMemBlock {
public:
	WebBridgeMemBlock(const char *name, int type, size_t size);
	static WebBridgeMemBlock *Create(const char *name, int type, size_t size);
	static void Destroy(WebBridgeMemBlock *block);

	paf::string m_name;
	int m_type;
	SceUID m_uid;
	void *m_base;
	size_t m_size;
};

class WebBridge;

class WebBridgeTask {
public:
	WebBridgeTask(WebBridge *bridge, paf::ui::WebView *view);
	virtual ~WebBridgeTask();
	virtual void Cancel(bool abort);

	bool IsCanceled() const;
	void Finish(bool isInit);
	static int SendError(paf::ui::WebView *view, const paf::string &callback, int errCode);

	WebBridge *m_bridge;
	paf::ui::WebView *m_view;
};

class WebBridge {
public:
	WebBridge();
	~WebBridge();

	void SetBaseUrl(const paf::Url &url);
	void Reset();
	bool HasActiveTask() const;
	void SetUrl(const paf::Url &url);
	paf::Url GetUrl() const;
	void HandleRequest(paf::ui::WebView *view, const paf::Url &url);
	int CheckAccess();
	void FinishTask(bool isInitTask);

	paf::string m_baseUrl;
	paf::Url m_url;
	WebBridgeTask *m_activeTask;
	WebBridgeTask *m_initTask;
};

class WebViewController : public paf::ui::WebViewPageListener {
public:
	WebViewController();
	virtual ~WebViewController();

	virtual void OnPageReset(paf::ui::WebView *view);
	virtual void OnLoadFinished(paf::ui::WebView *view, int state);
	virtual void OnLoadFailed(paf::ui::WebView *view, int error, const paf::common::String &url);
	virtual void OnPageLayout(paf::ui::WebView *view);
	virtual void OnTitleChanged(paf::ui::WebView *view, const paf::common::String &title);
	virtual void OnUrlChanged(paf::ui::WebView *view, const paf::Url &url);
	virtual void OnEvent8(paf::ui::WebView *view, int arg);
	virtual void OnCreateWindow(paf::ui::WebView *view, const paf::Url &url,
				    int width, int height, paf::ui::WebView **window, bool *handled);
	virtual void OnEvent12(paf::ui::WebView *view, const paf::Url &url);
	virtual void OnHistoryChanged(paf::ui::WebView *view, bool canBack, bool canForward);
	virtual void OnConfirm(paf::ui::WebView *view, const paf::common::String &msg);

	bool IsOtherAppRunning();
	bool IsLoaded() const;
	void SetLoaded();
	void ClearLoaded();
	void SetBaseUrl(const paf::Url &url);
	bool IsBusy() const;
	bool ShowAppLaunchDialog(SceUID appId, uint32_t msgId);
	void ShowWaitDialog();
	bool QuitOtherApp();
	void StopLoading();
	void StartLoadPoll();
	static void OnLoadPoll(void *userdata);
	static void OnAppDialogPoll(void *userdata);
	static void OnWaitDialogPoll(void *userdata);
	static void SetAppDialogCallback(void *cb);

	WebBridge m_bridge;
	bool m_loaded;
	bool m_polling;
	uint32_t m_pollCount;
};

struct TouchPadController {
	paf::ui::Widget *m_root;
	int32_t m_activeDir;
	int32_t m_padX;
	int32_t m_padY;
	int32_t m_padW;
	int32_t m_padH;
	int32_t m_touchId;
	int32_t m_lastX;
	int32_t m_lastY;
	int32_t m_gestureState;
	int32_t m_swipeDir;
	int32_t m_padAlign;
	uint64_t m_startTimeMs;
	uint64_t m_elapsedMs;
	int32_t m_anchorX;
	int32_t m_anchorY;
	uint8_t m_dirAnimDone[4][2];
	uint8_t m_longPressActive;
	uint8_t m_longPressAnimDone;
	uint8_t m_longPressReleasePending;
	uint8_t m_reserved;

	paf::ui::Widget *FindDirGlow(int dir);
	void Init(paf::ui::Widget *root);
	void Term();
	bool OnTouchDown(int x, int y);
	void SetDirection(int dir);
	void ShowLongPressRing(int x, int y);
	void OnTouchMove(int x, int y);
	void ShowTapRing(int x, int y);
	void OnTouchUp(int x, int y);
	static void OnMainThreadUpdate(void *userdata);
	static void OnDirAnimFinish(paf::Timer *t, paf::ui::AnimListener *listener,
				    void *tickCtx, void *userCtx, void *extraCtx);
	static void OnTapRingFinish(paf::Timer *t, paf::ui::AnimListener *listener,
				    void *tickCtx, void *userCtx, void *extraCtx);
	static void OnLongPressRingFinish(paf::Timer *t, paf::ui::AnimListener *listener,
					  void *tickCtx, void *userCtx, void *extraCtx);
};

struct TouchButtonController {
	paf::ui::Widget *m_root;
	int32_t m_padAlign;
	uint64_t m_startTimeMs;
	uint64_t m_elapsedMs;
	uint8_t m_sent;
	uint8_t m_outOfBounds;
	uint8_t m_reserved[2];
	uint32_t m_buttonHash;
	int32_t m_centerX;
	int32_t m_centerY;
	int32_t m_hitW;
	int32_t m_hitH;
	int32_t m_touchId;
	int32_t m_lastX;
	int32_t m_lastY;

	paf::ui::Widget *FindButtonGlow(uint32_t hash);
	void Init(paf::ui::Widget *root);
	void SendButton();
	bool OnTouchDown(uint32_t hash, int x, int y, int cx, int cy, int w, int h);
	void OnTouchMove(int x, int y);
	void OnTouchUp();
};

class TopMenuPage : public SecondScreenPageBase {
public:
	TopMenuPage(paf::Plugin *plugin, const paf::IDParam &pageId);
	virtual ~TopMenuPage();

	virtual void OnCreate() {}
	virtual void OnDestroy() {}
	virtual void OnInit(paf::ui::Widget *root);
	virtual void OnOpen() {}
	virtual void OnClose() {}
	virtual void OnActivate() {}
	virtual void OnDeactivate() {}
	virtual void OnFocusIn() {}
	virtual void OnFocusOut() {}
	virtual void OnBack() {}
	virtual void OnUpdate();

	paf::ui::WebView *FindWebView();
	static paf::ui::WebView *GetWebView();
	static bool IsBusy();
	static void OnAppDialogClosed();

	void CloseCurrentTemplate();
	void ShowBusyTemplate();
	void StartCompanion();
	void RestoreInfobarAndFadeOut();
	void CloseControllerOverlay(bool keepSending);
	void HideWebView();
	void ShowWebView();
	void ShowAppErrorTemplate();
	void UpdateWebViewState();
	void OpenControllerOverlay();
	void SetupMainScreen();
	void UpdateCompanionDialog();
	void UpdateNetCheckDialog();
	void OpenRemoteOsk();
	void OnCompanionEvent(uint16_t event, void *data);

	static void OnRetryButton(int32_t type, paf::ui::Handler *self,
				  paf::ui::Event *event, void *userdata);
	static void OnToolbarButton(int32_t type, paf::ui::Handler *self,
				    paf::ui::Event *event, void *userdata);
	static void OnCompanionSystemCallback(int event);
	static void OnCompanionCallback(uint16_t event, void *data);
	static void OnKillWebCoreFinished(WebBridgeJobItem *job, void *userdata, int result);

	SceUID m_companionMemBlock;
	int32_t m_subState;
	uint32_t m_templateId;
	uint8_t m_connected;
	uint16_t m_sysEvent;
	uint8_t m_disconnected;
	uint16_t m_companionState;
	uint8_t m_hasSecondScreen;
	uint8_t m_hasWebApp;
	int32_t m_webAppPort;
	uint8_t m_webViewVisible;
	int32_t m_dialogState;
	TouchPadController m_touchPad;
	TouchButtonController m_touchBtn;
	WebViewController m_webView;
	bool m_closing;
};

class SecondScreenPageManager {
public:
	SecondScreenPageManager(void *userdata);
	~SecondScreenPageManager();

	int OpenPage(paf::Plugin *plugin, const paf::IDParam &pageId,
		     const paf::Plugin::PageOpenParam &openParam);
	int RegisterPage(uint32_t pageHash, SecondScreenPageBase *page);
	void Update();
	void SetKeepOledOn(bool enable);

	void *m_userdata;
	paf::map<uint32_t, SecondScreenPageBase *> m_pages;
	bool m_keepOledOn;
};

class SecondScreenPluginManager {
public:
	SecondScreenPluginManager(void *userdata);
	~SecondScreenPluginManager();

	void Terminate();
	int CreateTopPage(paf::Plugin *plugin);
	int RegisterPlugin(int tableIndex, paf::Plugin *plugin);
	static void OnTopMenuInit(int32_t type, paf::ui::Handler *self,
				  paf::ui::Event *event, void *userdata);

	void *m_userdata;
	TopMenuPage *m_topPage;
	paf::map<uint32_t, paf::Plugin *> m_plugins;
};

class SecondScreen {
public:
	enum State {
		Idle, Initializing, Loading, Active, Closing, Unloading, Finished
	};

	SecondScreen();
	virtual ~SecondScreen();

	static int Create(const unsigned char *address, unsigned short port);
	int Initialize();
	void LoadPlugin();
	void OpenTopPage(paf::Plugin *plugin);
	void Update();
	static void OnMainThreadCall(void *userdata);

	static void OnWebUIUnload(void *userdata);
	static void OnUnload(void *userdata);
	static void OnInit(paf::Plugin *plugin);
	static void OnStart(paf::Plugin *plugin);
	static void OnStop(paf::Plugin *plugin);
	static void OnExit(paf::Plugin *plugin);

	void SetAddress(const unsigned char *address, unsigned short port);
	paf::graph::SurfacePool *GetSurfacePool() const;
	bool IsAbortRequested() const;

	SecondScreenSurfacePool m_surfacePool;
	State m_state;
	SceUID m_companionModule;
	SecondScreenEventManager *m_eventManager;
	struct {
		unsigned char address[4];
		unsigned short port;
		unsigned short reserved;
	} m_peer;
	bool m_abortRequested;
};

extern SecondScreen *g_secondScreen;
extern SecondScreenPluginManager *g_pluginManager;
extern SecondScreenPageManager *g_pageManager;
extern SecondScreenEventManager *g_eventManager;
extern TopMenuPage *g_topMenuPage;
extern uint32_t g_companionSystemParam;
extern int32_t g_dialogId;
extern int32_t g_dialogStatus;

struct CommonGuiDialogLayout;

struct ImageExportInfo {
	int format;
	uint32_t orientation;
	uint32_t width;
	uint32_t height;
};

struct WebExporterParam {
	paf::ui::WebView *view;
	paf::string callback;
	int format;
	size_t totalSize;
};

class WebExporter {
public:
	WebExporter(const WebExporterParam &param);
	~WebExporter();

	uint32_t GetChunkCount() const;
	int SendFinish(int errCode);
	int WriteChunk(const void *data, size_t size);

	static WebExporter *Start(const WebExporterParam &param);
	static int Finish(WebExporter *exp, int errCode);
	static int Write(WebExporter *exp, const void *data, size_t size);

	paf::ui::WebView *m_view;
	paf::string m_callback;
	int m_format;
	size_t m_totalSize;
	WebBridgeMemBlock *m_workBuf;
	size_t m_written;
	int m_chunkIndex;
};

class CommonDialogBase {
public:
	typedef void (*DialogCallback)(void *userdata, int result);

	CommonDialogBase();
	virtual ~CommonDialogBase();
	virtual void Abort();
	virtual bool OnUpdate() = 0;
	virtual int OnOpen(DialogCallback cb, void *userdata) = 0;
	virtual void OnFinish() = 0;

	int Open(DialogCallback cb, void *userdata);
	static void OnMainThreadUpdate(void *userdata);

	bool m_abortRequested;
	DialogCallback m_callback;
	void *m_userdata;
};

class WebBridgeDialogTask : public WebBridgeTask {
public:
	WebBridgeDialogTask(WebBridge *bridge, paf::ui::WebView *view, const char *callbackName);
	virtual ~WebBridgeDialogTask();
	virtual void Cancel(bool abort);
	virtual CommonDialogBase *CreateDialog() = 0;
	virtual void OnDialogSuccess() = 0;

	bool Start();
	void FinishWithError(int errCode);
	void HandleDialogResult(int result);
	static void OnDialogFinished(void *userdata, int result);

	CommonDialogBase *m_dialog;
	paf::string m_callback;
};

int GetCompanionSystemParam(int *language, unsigned int *dateFormat, int *timeFormat,
			    int *timeZone, int *summerTime);
int GetDialogStatus();
bool IsDialogIdle();
bool IsDialogOpen();
int OpenCommonDialog(const wchar_t *text, const CommonGuiDialogLayout *layout);
int OpenCommonDialogById(paf::Plugin *plugin, uint32_t stringId, const CommonGuiDialogLayout *layout);
int OpenAppDialog(paf::Plugin *plugin, uint32_t stringId, paf::graph::Surface *icon, const wchar_t *appTitle);
int SetProgressBarRange(int minVal, int maxVal);
int SetProgressBarValue(int value);
int ClearDialogState();
int CloseCommonDialog();
bool IsWaitDialogCanceled();
int OpenWaitCancelDialog();
int CloseWaitDialog();
int OpenProgressDialog(int minVal, int maxVal);
int UpdateProgressDialog(int value);
paf::common::SharedPtr<paf::job::JobItem> EnqueueKillWebCoreJob(WebBridgeJobItem::FinishCallback cb, void *userdata);
size_t GetWebExporterChunkSize();
paf::common::SharedPtr<paf::job::JobItem> EnqueueExportFileJob(
	const paf::string &path, const ImageExportInfo &info,
	bool reduction, uint32_t maxSize,
	paf::ui::WebView *view, const paf::string &callback,
	WebBridgeJobItem::FinishCallback cb, void *userdata);
paf::common::SharedPtr<paf::job::JobItem> EnqueueExportMemJob(
	WebBridgeMemBlock *memBlock, SceSize size, const ImageExportInfo &info,
	bool reduction, uint32_t maxSize,
	paf::ui::WebView *view, const paf::string &callback,
	WebBridgeJobItem::FinishCallback cb, void *userdata);
WebBridgeTask *CreateTakePictureTask(WebBridge *bridge, paf::ui::WebView *view, bool reduction, int maxSize);
WebBridgeTask *CreateSelectPhotoTask(WebBridge *bridge, paf::ui::WebView *view, bool reduction, int maxSize);
paf::common::SharedPtr<paf::job::JobItem> EnqueueWebBridgeJob(paf::job::JobItem *item);
paf::string BuildErrorJs(const paf::string &callback, int errCode);
int SendErrorJs(paf::ui::WebView *view, const paf::string &callback, int errCode);
paf::string BuildBoolJs(const paf::string &callback, bool value);
int SendBoolJs(paf::ui::WebView *view, const paf::string &callback, bool value);

#endif
