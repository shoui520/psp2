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
	bool IsLoaded() const { return m_loaded; }
	void StopLoading();
	void StartLoadPoll();
	static void OnLoadPoll(void *userdata);

	WebBridge m_bridge;
	bool m_loaded;
	bool m_polling;
	uint32_t m_pollCount;
};

class TopMenuPage : public SecondScreenPageBase {
public:
	TopMenuPage(paf::Plugin *plugin, const paf::IDParam &pageId);
	virtual ~TopMenuPage();

	paf::ui::WebView *FindWebView();
	static paf::ui::WebView *GetWebView();
	static bool IsBusy();

	int32_t m_sessionId;
	int32_t m_mode;
	int32_t m_subState;
	uint8_t m_connected;
	uint16_t m_port;
	uint8_t m_hasHost;
	uint16_t m_hostPort;
	uint8_t m_audioEnabled;
	uint8_t m_videoEnabled;
	int32_t m_errorCode;
	uint8_t m_dialogOpen;
	int32_t m_dialogState;
	uint8_t m_sessionData[0x98];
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
extern int32_t g_dialogStatus;

int GetCompanionSystemParam(int *language, unsigned int *dateFormat, int *timeFormat,
			    int *timeZone, int *summerTime);
int GetDialogStatus();
bool IsDialogIdle();
bool IsDialogOpen();
paf::common::SharedPtr<paf::job::JobItem> EnqueueWebBridgeJob(paf::job::JobItem *item);
paf::string BuildErrorJs(const paf::string &callback, int errCode);
int SendErrorJs(paf::ui::WebView *view, const paf::string &callback, int errCode);
paf::string BuildBoolJs(const paf::string &callback, bool value);
int SendBoolJs(paf::ui::WebView *view, const paf::string &callback, bool value);

#endif
