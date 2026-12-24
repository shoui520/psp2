/* The application: its settings, its threads and the wizard its pages are in. */
#ifndef REMOTEPLAY_UI_REMOTEPLAY_APP_H
#define REMOTEPLAY_UI_REMOTEPLAY_APP_H

#include <appmgr.h>
#include <plugin.h>
#include <thread/thread.h>
#include <thread/thread.h>
#include <versatileparam/idparam.h>
#include <vsh/app/common/src/page_wizard/page_wizard.h>
#include "../precli/precli.h"
#include "../remoteplay_settings.h"

#define REMOTEPLAY_PAGE_PRIORITY	151
#define REMOTEPLAY_PAGE_NUM		8

/* a plugin's application, which the plugin's functions call */
class PluginApp {
public:
	virtual ~PluginApp()
	{
	}

	virtual void OnSetParam(paf::Plugin::InitParam2 *param) = 0;
	virtual void OnInit(paf::Plugin *plugin) = 0;
	virtual void OnStart(paf::Plugin *plugin) = 0;
	virtual void OnStop(paf::Plugin *plugin) = 0;
	virtual void OnExit(paf::Plugin *plugin) = 0;
	virtual void OnAppEvent(const SceAppMgrAppEvent *event) = 0;
};

/* loads the libraries the application needs; WaitAsync tells when some are there */
class ModuleLoadThread : public paf::thread::Thread {
public:
	enum {
		MODULE_SETTINGS = 0x01,
		MODULE_LIVEAREA = 0x02,
		MODULE_NP = 0x04,
		MODULE_ALL = 0x08
	};

	typedef void (*Callback)(void *arg);

	ModuleLoadThread();
	virtual ~ModuleLoadThread();
	virtual void EntryFunction();

	void WaitAsync(uint32_t modules, Callback callback, void *arg);

	SceUID m_event;

private:
	static void Poll(void *userdata);

	Callback m_callback;
	uint32_t m_modules;
	void *m_callbackArg;
};

/* runs a session */
class ClientThread : public paf::thread::Thread {
public:
	ClientThread(RemotePlaySettings *settings, PrecliCallback callback, void *arg)
		: Thread(SCE_KERNEL_DEFAULT_PRIORITY_USER + 4, 0x4000, "SceRemotePlayClient", NULL),
		  m_settings(settings), m_callback(callback), m_callbackArg(arg)
	{
	}

	virtual ~ClientThread();
	virtual void EntryFunction();

	Precli m_precli;

private:
	RemotePlaySettings *m_settings;
	PrecliCallback m_callback;
	void *m_callbackArg;
};

/* registers a PS3 */
class RegisterThread : public paf::thread::Thread {
public:
	typedef void (*Callback)(int result, const PrecliRecord *record, const uint8_t *mac);

	RegisterThread(uint32_t pin, Callback callback)
		: Thread(SCE_KERNEL_DEFAULT_PRIORITY_USER + 4, 0x4000, "SceRemotePlayDeviceRegister",
			 NULL),
		  m_pin(pin), m_callback(callback)
	{
	}

	virtual ~RegisterThread();
	virtual void EntryFunction();

private:
	uint32_t m_pin;
	Callback m_callback;

public:
	PrecliRegist m_regist;
};

class RemotePlayApp : public PluginApp {
public:
	typedef void (*SettingsCallback)(void *arg);

	RemotePlayApp();
	virtual ~RemotePlayApp();

	virtual void OnSetParam(paf::Plugin::InitParam2 *param);
	virtual void OnInit(paf::Plugin *plugin);
	virtual void OnStart(paf::Plugin *plugin);
	virtual void OnStop(paf::Plugin *plugin);
	virtual void OnExit(paf::Plugin *plugin);
	virtual void OnAppEvent(const SceAppMgrAppEvent *event);

	void Update();
	void UpdateLiveArea();

	void OpenWizard(const paf::IDParam &pageId, int32_t transitionKind);
	void CreatePages();
	int CloseWizard();
	/* false while a transition runs, or without the wizard */
	bool PushPage(const paf::IDParam &pageId, int32_t transitionKind = 0);
	bool PopPage(int32_t transitionKind);
	void ClosePages();
	bool IsTransitioning();

	int StartClient(PrecliCallback callback, void *arg);
	void AbortClient();
	void JoinClient();
	void SendPad(const PrecliPadData *data);
	void SetQuality(int quality);
	void GetClientInfo(unsigned int *width, unsigned int *height, const char **nickname,
			   uint8_t *touchEnabled);
	/* the pad's reports stop while the settings are open over the session */
	void LockPad();
	void UnlockPad();

	void StartRegister(RegisterThread::Callback callback);
	void AbortRegister();
	void JoinRegister();

	void ShowInfobar();
	void HideInfobar();

	/* what is called once the settings have closed */
	void SetSettingsCallback(SettingsCallback callback, void *arg);
	void GetSettingsCallback(SettingsCallback *callback, void **arg);

	paf::Plugin *m_plugin;
	paf::thread::Mutex m_mutex;
	/* the number the user reads off the PS3's screen */
	uint32_t m_pin;
	RegisterThread *m_registerThread;
	ClientThread *m_clientThread;
	RemotePlaySettings *m_settings;
	ModuleLoadThread *m_moduleLoadThread;
	int m_state;
	bool m_netCheckActive;
	PrecliCallback m_clientCallback;
	void *m_clientCallbackArg;
	SettingsCallback m_settingsCallback;
	void *m_settingsCallbackArg;
	char m_padLocked;
	char m_padActive;
	/* the ready page has been shown once */
	char m_readyShown;
	WizardPage *m_pages[REMOTEPLAY_PAGE_NUM];
	PageWizard *m_wizard;
	bool m_wizardOpened;
};

extern RemotePlayApp *g_app;

#endif /* REMOTEPLAY_UI_REMOTEPLAY_APP_H */
