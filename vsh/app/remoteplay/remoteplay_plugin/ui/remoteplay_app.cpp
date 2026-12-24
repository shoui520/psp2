/* The application: its settings, its threads and the wizard its pages are in. */
#include <apputil.h>
#include <common_dialog.h>
#include <kernel/modulemgr.h>
#include <libhttp.h>
#include <libssl.h>
#include <livearea.h>
#include <np.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <allocator/heap_allocator.h>
#include <common/main_thread_call_list.h>
#include <file/memfile.h>
#include <framework.h>
#include <graphics/gutil.h>
#include <graphics/surface/surface_pool.h>
#include <job/job.h>
#include <kernel/appmgr.h>
#include <kernel/sysmodule.h>
#include <netcheck_dialog.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <vsh/app/common/src/bXCe/bxce_internal.h>
#include "../precli/sa.h"
#include "../remoteplay_plugin.h"
#include "remoteplay_app.h"
#include "remoteplay_ui.h"
#include "resource_id.h"

using namespace paf;

#define SETTINGS_PLUGIN_PRIORITY	150
#define WIZARD_BG_PRIORITY		152

#define LIVEAREA_CONTENTS		"vs0:app/NPXS10012/sce_sys/livearea/contents"
#define LIVEAREA_FRAME			"frame3"

/* what AppSettings::getInstance (SceAppSettings_984AF519) takes */
struct AppSettingsParam {
	common::SharedPtr<File> xmlFile;
	void *(*alloc)(SceSize size);
	void *(*realloc)(void *ptr, SceSize size);
	void (*free)(void *ptr);
	SceUInt32 safeMemoryOffset;
	SceSize safeMemorySize;
};

/* what checks the network and signs in, before a session over the Internet */
struct NetCheckOption {
	SceUInt16 enabled[2];
	SceUInt16 useAgeRestriction;
	SceUInt16 cleared[2];
	SceUInt8 reserved[122];
};

extern "C" {
memory::HeapAllocator *GetGlobalHeapAllocator(void);
int sceAppMgrSetInfobarState(int visibility, int color, int transparency);
void SceAppSettings_2CE1780F(Plugin *plugin);
void SceAppSettings_B3935DD3(Plugin::InitParam2 *param);
void SceAppSettings_D58DE5C7(Plugin *plugin);
void SceAppSettings_D906433B(Plugin *plugin);
void SceAppSettings_ED46CAFD(Plugin *plugin);
int SceAppSettings_1C135375(AppSettings *settings);
int SceAppSettings_984AF519(const AppSettingsParam *param, AppSettings **settings);
int SceCommonDialog_243D6A36(SceNetCheckDialogParam *param, NetCheckOption *option);
int SceLiveAreaUtil_009CD8E2(const char *version, const char *frame, SceSize size,
			     const char *contentsDir, int flags, const char *titleId);
int ScebXCe_EB4E6C8D(bXCe::MemAllocator *allocator, void *option);
}

static int s_error;

static InitEventFunctionEntry s_initEventTable[] = {
	{ IDParam(RID_READY_PAGE), OnReadyPage },
	{ IDParam(RID_CONFIRM_PAGE), OnConfirmPage },
	{ IDParam(RID_CONNECTING_PAGE), OnConnectingPage },
	{ IDParam(RID_CONNECT_PAGE), OnConnectPage },
	{ IDParam(RID_CONFIG_PAD_PAGE), OnConfigPadPage },
	{ IDParam(RID_CONFIG_INIT_SETTING_PAGE), OnConfigInitSettingPage },
	{ IDParam(RID_DEVREG_OPENING_PAGE), OnDevregOpeningPage },
	{ IDParam(RID_DEVREG_FROMMENU_PAGE), OnDevregFromMenuPage },
	{ IDParam(RID_DEVREG_INPUT_PAGE), OnDevregInputPage },
	{ IDParam(RID_DEVREG_REGISTERING_PAGE), OnDevregRegisteringPage },
	{ IDParam(RID_DEVREG_REGISTERED_PAGE), OnDevregRegisteredPage },
	{ IDParam(static_cast<uint32_t>(0)), NULL }
};

/* the XML library's memory */
class XmlAllocator : public bXCe::MemAllocator {
public:
	virtual ~XmlAllocator()
	{
	}

	virtual void *allocate(size_t size, void *userData)
	{
		return sce_paf_malloc(size);
	}

	virtual void deallocate(void *ptr, void *userData)
	{
		sce_paf_free(ptr);
	}
};

static XmlAllocator *s_xmlAllocator;
static AppSettings *s_appSettings;

/* the free memory last seen, in KiB */
static uint32_t s_freeHeap;
static uint32_t s_freeSurface;

/* ends the application once the user has seen its error */
class ErrorDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~ErrorDialogHandler()
	{
	}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		RequestShutdown();
	}
};

/* shows the PS3's nickname in the LiveArea */
class UpdateLiveAreaJob : public job::JobItem {
public:
	UpdateLiveAreaJob() : JobItem("RemotePlayAppJobUpdateLiveArea", NULL)
	{
	}

	virtual ~UpdateLiveAreaJob()
	{
	}

	virtual int Run()
	{
		sceKernelWaitEventFlag(g_app->m_moduleLoadThread->m_event,
				       ModuleLoadThread::MODULE_LIVEAREA, SCE_KERNEL_EVF_WAITMODE_AND,
				       NULL, NULL);
		return UpdateLiveAreaFrame();
	}

	virtual void Finish(int result)
	{
	}
};

void RemotePlayApp::Update()
{
	SaNetCheckCallback();

	if (m_netCheckActive &&
	    sceNetCheckDialogGetStatus() == SCE_COMMON_DIALOG_STATUS_FINISHED) {
		SceNetCheckDialogResult result;

		m_netCheckActive = false;
		int ret = sceNetCheckDialogGetResult(&result);
		if (ret < 0)
			m_clientCallback(PRECLI_EVENT_NONE, ret, m_clientCallbackArg);
		ret = sceNetCheckDialogTerm();
		if (ret < 0)
			m_clientCallback(PRECLI_EVENT_NONE, ret, m_clientCallbackArg);

		if (result.result != SCE_COMMON_DIALOG_RESULT_OK) {
			m_clientCallback(PRECLI_EVENT_NONE, PREMO_ERROR_ABORTED,
					 m_clientCallbackArg);
		} else {
			m_clientThread = new ClientThread(m_settings, m_clientCallback,
							  m_clientCallbackArg);
			if (m_clientThread != NULL)
				m_clientThread->Start();
		}
	}
}

/* what is free of the memory, kept where a debugger finds it */
void CheckMemory(const char *file, int line)
{
	uint32_t heap = GetGlobalHeapAllocator()->GetFreeSize() / 1024;
	uint32_t surface = gutil::GetDefaultSurfacePool()->GetFreeSize() / 1024;

	if (s_freeHeap != heap || s_freeSurface != surface) {
		s_freeHeap = heap;
		s_freeSurface = surface;
	}
}

ModuleLoadThread::~ModuleLoadThread()
{
	sceKernelDeleteEventFlag(m_event);
}

void ModuleLoadThread::WaitAsync(uint32_t modules, Callback callback, void *arg)
{
	SceKernelEventFlagInfo info;

	info.size = sizeof(info);
	sceKernelGetEventFlagInfo(m_event, &info);
	if (info.currentPattern & modules) {
		callback(arg);
	} else {
		m_callback = callback;
		m_modules = modules;
		m_callbackArg = arg;
		common::MainThreadCallList::Register(Poll, this);
	}
}

static void *AllocSettingsMemory(SceSize size);
static void *ReallocSettingsMemory(void *ptr, SceSize size);
static void FreeSettingsMemory(void *ptr);

static int InitAppSettings()
{
	int32_t ret = 0;

	s_xmlAllocator = new XmlAllocator();
	if (s_xmlAllocator == NULL)
		return PREMO_ERROR_NO_MEMORY;
	ScebXCe_EB4E6C8D(s_xmlAllocator, NULL);
	ScebXCe_EF4AF9F9(0, NULL);

	Plugin::InitParam pluginParam;
	pluginParam.name = "app_settings_plugin";
	pluginParam.resource_file = "vs0:vsh/common/app_settings_plugin.rco";
	pluginParam.caller_name = "remoteplay_plugin";
	pluginParam.init_func = SceAppSettings_D906433B;
	pluginParam.start_func = SceAppSettings_ED46CAFD;
	pluginParam.stop_func = SceAppSettings_D58DE5C7;
	pluginParam.exit_func = SceAppSettings_2CE1780F;
	pluginParam.set_param_func = SceAppSettings_B3935DD3;
	pluginParam.draw_priority = SETTINGS_PLUGIN_PRIORITY;
	Plugin::LoadSync(pluginParam, NULL, Plugin::LoadUnloadOption_None);

	static const char s_settingsXml[] =
		"<?xml version=\"1.0\" encoding=\"utf-8\"?>"
		"<application_settings version=\"1.0\">"
		"\t<setting_list id=\"remoteplay_setting\" title=\"msg_settings\">"
		"\t\t<list id=\"list_quality\" title=\"msg_image_quality\" key=\"Quality\""
		" default_value=\"3\" hint=\"msg_image_quality_info\">"
		"\t\t\t<list_item id=\"list_quality_01\" title=\"msg_plus1\" value=\"1\" />"
		"\t\t\t<list_item id=\"list_quality_02\" title=\"msg_nrml\" value=\"2\" />"
		"\t\t\t<list_item id=\"list_quality_03\" title=\"msg_minus1\" value=\"3\" />"
		"\t\t</list>"
		"\t\t<button id=\"button_pad_assign\" title=\"msg_assign_buttons\""
		" hint=\"msg_assign_buttons_info\" />"
		"\t\t<button id=\"button_devreg\" title=\"msg_change_connected_ps3\" />"
		"\t\t<button id=\"button_restore\" title=\"msg_restore_settings\" />"
		"\t</setting_list>"
		"</application_settings>";
	common::SharedPtr<MemFile> file =
		MemFile::Open(static_cast<const void *>(s_settingsXml), sizeof(s_settingsXml) - 1,
			      &ret);

	AppSettingsParam param;
	param.alloc = AllocSettingsMemory;
	param.realloc = ReallocSettingsMemory;
	param.free = FreeSettingsMemory;
	param.safeMemoryOffset = 0;
	param.safeMemorySize = 1024;
	param.xmlFile = file;
	ret = SceAppSettings_984AF519(&param, &s_appSettings);
	g_app->m_settings->m_settings = s_appSettings;
	return ret;
}

void ModuleLoadThread::EntryFunction()
{
	int ret = sceSysmoduleLoadModule(SCE_SYSMODULE_LIVEAREA);
	if (ret != 0)
		return;
	sceKernelSetEventFlag(m_event, MODULE_LIVEAREA);

	ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_BXCE);
	if (ret != 0)
		return;
	ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_INI_FILE_PROCESSOR);
	if (ret != 0)
		return;
	ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_COMMON_GUI_DIALOG);
	if (ret != 0)
		return;
	sceKernelLoadStartModule("vs0:vsh/common/app_settings.suprx", 0, NULL, 0, NULL, &ret);
	if (ret != 0)
		return;
	ret = InitAppSettings();
	if (ret < 0)
		return;
	sceKernelSetEventFlag(m_event, MODULE_SETTINGS);

	ret = sceSysmoduleLoadModule(SCE_SYSMODULE_HTTP);
	if (ret != 0)
		return;
	ret = sceSysmoduleLoadModule(SCE_SYSMODULE_SSL);
	if (ret != 0)
		return;
	ret = sceSysmoduleLoadModule(SCE_SYSMODULE_HTTPS);
	if (ret != 0)
		return;
	ret = sceSysmoduleLoadModule(SCE_SYSMODULE_NP);
	if (ret != 0)
		return;
	ret = sceHttpInit(0x10000);
	if (ret != 0)
		return;
	ret = sceSslInit(0x20000);
	if (ret != 0)
		return;
	ret = sceNpInit(NULL, NULL);
	if (ret != 0)
		return;
	sceKernelSetEventFlag(m_event, MODULE_NP);

	ret = sceSysmoduleLoadModule(SCE_SYSMODULE_SCREEN_SHOT);
	if (ret != 0)
		return;
	ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_AUDIOCODEC);
	if (ret != 0)
		return;
	sceKernelSetEventFlag(m_event, MODULE_ALL);
}

ClientThread::~ClientThread()
{
	precliTerm(&m_precli);
}

void ClientThread::EntryFunction()
{
	char types[4];
	int num;

	sceKernelWaitEventFlag(g_app->m_moduleLoadThread->m_event, ModuleLoadThread::MODULE_ALL,
			       SCE_KERNEL_EVF_WAITMODE_AND, NULL, NULL);
	precliInit(&m_precli, &m_settings->m_record, PRECLI_CLIENT_VITA, m_callback, m_callbackArg);
	precliSetBitrate(&m_precli, m_settings->GetQuality() - 1);
	precliSetAudioDelay(&m_precli, 0);
	precliSetHdEnabled(&m_precli, 1);

	switch (m_settings->m_connectMode) {
	case RemotePlaySettings::CONNECT_INTERNET:
		types[0] = PRECLI_CONNECT_INTERNET;
		num = 1;
		break;
	case RemotePlaySettings::CONNECT_INTERNET_GUEST:
		types[0] = PRECLI_CONNECT_INTERNET_GUEST;
		num = 1;
		break;
	default:
		types[0] = PRECLI_CONNECT_DIRECT;
		types[1] = PRECLI_CONNECT_ACCESS_POINT;
		num = 2;
		break;
	}
	precliRun(&m_precli, types, num);
}

RegisterThread::~RegisterThread()
{
}

void RegisterThread::EntryFunction()
{
	uint8_t mac[6];
	PrecliRecord record;

	sce_paf_memset(&record, 0, sizeof(record));
	sceKernelWaitEventFlag(g_app->m_moduleLoadThread->m_event, ModuleLoadThread::MODULE_ALL,
			       SCE_KERNEL_EVF_WAITMODE_AND, NULL, NULL);
	precliRegistInit(&m_regist, PRECLI_CLIENT_VITA);
	int ret = precliRegist(&m_regist, m_pin, &record, mac);
	m_callback(ret, &record, mac);
	precliRegistTerm(&m_regist);
}

RemotePlayApp::RemotePlayApp()
	: m_plugin(NULL), m_mutex("SceRemotePlayApp", 0), m_pin(0), m_registerThread(NULL),
	  m_clientThread(NULL), m_settings(NULL), m_moduleLoadThread(NULL), m_state(1),
	  m_netCheckActive(false), m_settingsCallback(NULL), m_padLocked(false), m_padActive(false),
	  m_readyShown(false), m_wizard(NULL), m_wizardOpened(false)
{
	for (int i = 0; i < REMOTEPLAY_PAGE_NUM; i++)
		m_pages[i] = NULL;
}

RemotePlayApp::~RemotePlayApp()
{
	while (m_clientThread != NULL)
		thread::Sleep(16);
	while (m_registerThread != NULL)
		thread::Sleep(16);
}

void RemotePlayApp::OnSetParam(Plugin::InitParam2 *param)
{
	param->draw_priority = REMOTEPLAY_PAGE_PRIORITY;
	CheckMemory(__FILE__, __LINE__);
}

static void UpdateApp(void *userdata);

void RemotePlayApp::OnInit(Plugin *plugin)
{
	s_error = SaNetInit();
	if (s_error != 0)
		return;
	SaNetSetPowerSave(0);

	m_plugin = plugin;
	plugin->SetInitEventHandler(s_initEventTable);

	m_settings = new RemotePlaySettings();
	if (m_settings == NULL) {
		s_error = PREMO_ERROR_NO_MEMORY;
		return;
	}

	SaWindowParam param;
	param.maxWidth = 960;
	param.maxHeight = 544;
	s_error = SaWindowInit(&param);
	if (s_error == 0)
		common::MainThreadCallList::Register(UpdateApp, NULL);
}

void RemotePlayApp::UpdateLiveArea()
{
	common::SharedPtr<job::JobItem> item(new UpdateLiveAreaJob());

	job::JobQueue::default_queue->Enqueue(item);
}

/* the first page is opened without a transition, whatever is asked for */
void RemotePlayApp::OpenWizard(const IDParam &pageId, int32_t transitionKind)
{
	if (m_wizard != NULL) {
		PageWizard::InitParam param;

		{
			string id("wizard_bg_page");

			param.backgroundPageId.m_id = id;
			param.backgroundPageId.m_idhash = param.backgroundPageId.ID2IDHash(id);
		}
		param.backgroundPriority = WIZARD_BG_PRIORITY;
		m_wizard->Initialize(m_plugin, param);
		m_wizard->PushPage(pageId, PageWizard::TRANSITION_INSTANT);
		m_wizardOpened = true;
	}
}

void RemotePlayApp::CreatePages()
{
	if (m_wizard != NULL)
		return;

	Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = REMOTEPLAY_PAGE_PRIORITY;

	m_pages[0] = new WizardPage(m_plugin, IDParam(RID_READY_PAGE), openParam);
	m_pages[1] = new WizardPage(m_plugin, IDParam(RID_CONFIRM_PAGE), openParam);
	m_pages[2] = new WizardPage(m_plugin, IDParam(RID_CONNECTING_PAGE), openParam);
	m_pages[3] = new WizardPage(m_plugin, IDParam(RID_DEVREG_OPENING_PAGE), openParam);
	m_pages[4] = new WizardPage(m_plugin, IDParam(RID_DEVREG_FROMMENU_PAGE), openParam);
	m_pages[5] = new WizardPage(m_plugin, IDParam(RID_DEVREG_INPUT_PAGE), openParam);
	m_pages[6] = new WizardPage(m_plugin, IDParam(RID_DEVREG_REGISTERING_PAGE), openParam);
	m_pages[7] = new WizardPage(m_plugin, IDParam(RID_DEVREG_REGISTERED_PAGE), openParam);

	m_wizard = PageWizard::GetInstance();
	for (int i = 0; i < REMOTEPLAY_PAGE_NUM; i++) {
		if (m_pages[i] != NULL)
			m_wizard->RegisterPage(m_pages[i]);
	}
}

ModuleLoadThread::ModuleLoadThread()
	: Thread(SCE_KERNEL_DEFAULT_PRIORITY_USER, 0x4000, "SceRemotePlayModuleLoad", NULL)
{
	m_event = sceKernelCreateEventFlag("SceRemotePlayModuleLoad",
					   SCE_KERNEL_EVF_ATTR_TH_PRIO | SCE_KERNEL_EVF_ATTR_MULTI, 0, NULL);
}

void RemotePlayApp::OnStart(Plugin *plugin)
{
	if (s_error != 0) {
		CommonGuiMessageDialogParam param(s_error);

		param.messageId = RID_MSG_ERROR_OCCURRED;
		param.defaultButton = 1;
		SceCommonGuiDialog_A6422883(plugin, &param, new ErrorDialogHandler(), NULL);
		return;
	}

	uint8_t mac[6];
	SaNetGetMacAddr(mac);
	CreatePages();

	IDParam pageId;
	if (m_settings != NULL && m_settings->IsRegistered() &&
	    sce_paf_memcmp(mac, m_settings->m_mac, sizeof(mac)) == 0) {
		pageId = IDParam(RID_READY_PAGE);
	} else {
		/* the registration does not hold on another system */
		uint8_t noMac[6] = { 0, 0, 0, 0, 0, 0 };
		PrecliRecord record;

		sce_paf_memset(&record, 0, sizeof(record));
		m_settings->SetRecord(&record, noMac, false);
		pageId = IDParam(RID_DEVREG_OPENING_PAGE);
	}
	OpenWizard(pageId, PageWizard::TRANSITION_INSTANT);

	m_moduleLoadThread = new ModuleLoadThread();
	m_moduleLoadThread->Start();
	UpdateLiveArea();
}

int RemotePlayApp::CloseWizard()
{
	if (m_wizard == NULL)
		return 0;
	m_wizard->Finalize();
	m_wizardOpened = false;
	return 0;
}

void RemotePlayApp::OnStop(Plugin *plugin)
{
	if (s_error != 0)
		return;

	if (m_wizard != NULL) {
		m_wizard->Finalize();
		m_wizardOpened = false;
	}
	if (m_moduleLoadThread != NULL) {
		m_moduleLoadThread->Join();
		delete m_moduleLoadThread;
		m_moduleLoadThread = NULL;
	}
}

void RemotePlayApp::OnExit(Plugin *plugin)
{
	if (s_error != 0)
		return;

	if (m_wizard != NULL) {
		m_wizard->ClearPages();
		for (int i = 0; i < REMOTEPLAY_PAGE_NUM; i++) {
			if (m_pages[i] != NULL) {
				delete m_pages[i];
				m_pages[i] = NULL;
			}
		}
		PageWizard::DestroyInstance();
		m_wizard = NULL;
	}

	common::MainThreadCallList::Unregister(UpdateApp, NULL);
	SaWindowTerm();
	delete m_settings;

	if (s_appSettings != NULL) {
		SceAppSettings_1C135375(s_appSettings);
		s_appSettings = NULL;
	}
	if (s_xmlAllocator != NULL) {
		ScebXCe_2ECC8276();
		ScebXCe_EB4E6C8D(NULL, NULL);
		delete s_xmlAllocator;
		s_xmlAllocator = NULL;
	}
	SaNetTerm();
}

void RemotePlayApp::OnAppEvent(const SceAppMgrAppEvent *event)
{
}

int RemotePlayApp::StartClient(PrecliCallback callback, void *arg)
{
	thread::MutexLock lock(&m_mutex);
	int ret;

	if (m_clientThread != NULL)
		return PREMO_ERROR_NOT_SUPPORTED;

	m_clientCallback = callback;
	m_clientCallbackArg = arg;
	if (m_settings->m_connectMode == RemotePlaySettings::CONNECT_INTERNET) {
		SceNetCheckDialogParam param;
		sceNetCheckDialogParamInit(&param);

		NetCheckOption option;
		sceClibMemset(&option, 0, sizeof(option));
		option.enabled[0] = 1;
		option.enabled[1] = 1;
		option.useAgeRestriction = 0;
		option.cleared[0] = 0;
		option.cleared[1] = 0;
		param.mode = SCE_NETCHECK_DIALOG_MODE_PSN;
		ret = SceCommonDialog_243D6A36(&param, &option);
		if (ret < 0)
			return ret;
		m_netCheckActive = true;
	} else {
		m_clientThread = new ClientThread(m_settings, m_clientCallback, m_clientCallbackArg);
		ret = PREMO_ERROR_NO_MEMORY;
		if (m_clientThread != NULL) {
			m_clientThread->Start();
			ret = 0;
		}
	}
	return ret;
}

void RemotePlayApp::AbortClient()
{
	thread::MutexLock lock(&m_mutex);

	if (m_clientThread != NULL)
		precliAbort(&m_clientThread->m_precli);
}

void RemotePlayApp::JoinClient()
{
	thread::MutexLock lock(&m_mutex);

	if (m_clientThread != NULL) {
		m_clientThread->Join();
		delete m_clientThread;
		m_clientThread = NULL;
	}
}

/* whether a report has anything pressed, moved or touched */
static inline bool IsPadActive(const PrecliPadData *data)
{
	if (data->buttons[0].low != 0 || data->buttons[1].low != 0)
		return true;
	if (data->sticks[0].low != 0x80 || data->sticks[1].low != 0x80 ||
	    data->sticks[2].low != 0x80 || data->sticks[3].low != 0x80)
		return true;
	return (data->touches[5].state | data->touches[4].state | data->touches[0].state |
		data->touches[1].state | data->touches[2].state | data->touches[3].state) != 0;
}

void RemotePlayApp::SendPad(const PrecliPadData *data)
{
	thread::MutexLock lock(&m_mutex);

	if (IsPadActive(data))
		m_padActive = 1;
	else
		m_padActive = 0;
	if (m_clientThread != NULL && !m_padLocked)
		precliSendPad(&m_clientThread->m_precli, data);
}

void RemotePlayApp::SetQuality(int quality)
{
	thread::MutexLock lock(&m_mutex);

	if (m_clientThread != NULL)
		precliSetBitrate(&m_clientThread->m_precli, quality - 1);
}

void RemotePlayApp::GetClientInfo(unsigned int *width, unsigned int *height, const char **nickname,
				  uint8_t *touchEnabled)
{
	thread::MutexLock lock(&m_mutex);

	if (m_clientThread != NULL)
		precliGetInfo(&m_clientThread->m_precli, width, height, nickname, touchEnabled);
}

void RemotePlayApp::StartRegister(RegisterThread::Callback callback)
{
	thread::MutexLock lock(&m_mutex);

	if (m_registerThread == NULL) {
		m_registerThread = new RegisterThread(m_pin, callback);
		if (m_registerThread != NULL)
			m_registerThread->Start();
	}
}

void RemotePlayApp::AbortRegister()
{
	thread::MutexLock lock(&m_mutex);

	if (m_registerThread != NULL)
		precliRegistAbort(&m_registerThread->m_regist);
}

void RemotePlayApp::JoinRegister()
{
	thread::MutexLock lock(&m_mutex);

	if (m_registerThread != NULL) {
		m_registerThread->Join();
		delete m_registerThread;
		m_registerThread = NULL;
	}
}

void RemotePlayApp::ShowInfobar()
{
	sceAppMgrSetInfobarState(SCE_APPMGR_INFOBAR_VISIBILITY_VISIBLE,
				 SCE_APPMGR_INFOBAR_COLOR_BLACK,
				 SCE_APPMGR_INFOBAR_TRANSPARENCY_OPAQUE);
}

void RemotePlayApp::HideInfobar()
{
	sceAppMgrSetInfobarState(SCE_APPMGR_INFOBAR_VISIBILITY_INVISIBLE,
				 SCE_APPMGR_INFOBAR_COLOR_BLACK,
				 SCE_APPMGR_INFOBAR_TRANSPARENCY_OPAQUE);
}

void RemotePlayApp::SetSettingsCallback(SettingsCallback callback, void *arg)
{
	thread::MutexLock lock(&m_mutex);

	m_settingsCallback = callback;
	m_settingsCallbackArg = arg;
}

void RemotePlayApp::GetSettingsCallback(SettingsCallback *callback, void **arg)
{
	thread::MutexLock lock(&m_mutex);

	*callback = m_settingsCallback;
	*arg = m_settingsCallbackArg;
}

void RemotePlayApp::LockPad()
{
	thread::MutexLock lock(&m_mutex);

	m_padLocked = true;
	if (m_clientThread != NULL && m_padActive) {
		m_padActive = false;
		/* nothing pressed, the sticks in the middle */
		PrecliPadData data = {
			0, 0, { 0, 0x74 }, { { 0, 0 }, { 0, 0 } },
			{ { 0, 0x80 }, { 0, 0x80 }, { 0, 0x80 }, { 0, 0x80 } }
		};
		precliSendPad(&m_clientThread->m_precli, &data);
	}
}

void RemotePlayApp::UnlockPad()
{
	thread::MutexLock lock(&m_mutex);

	m_padLocked = false;
}

bool RemotePlayApp::PushPage(const IDParam &pageId, int32_t transitionKind)
{
	if (m_wizard == NULL)
		return false;
	if (m_wizardOpened) {
		if (m_wizard->IsTransitioning())
			return false;
		m_wizard->PushPage(pageId, transitionKind);
	} else {
		OpenWizard(pageId, transitionKind);
	}
	return true;
}

bool RemotePlayApp::PopPage(int32_t transitionKind)
{
	if (m_wizard == NULL || m_wizard->IsTransitioning())
		return false;
	m_wizard->PopPage(transitionKind);
	return true;
}

void RemotePlayApp::ClosePages()
{
	if (m_wizard != NULL && !m_wizard->IsTransitioning())
		m_wizard->PopAllPages();
}

bool RemotePlayApp::IsTransitioning()
{
	return m_wizard != NULL ? m_wizard->IsTransitioning() : false;
}

/* takes the PS3's nickname out of the LiveArea */
int ClearLiveAreaFrame()
{
	char frame[] = "<frame id='frame3' rev='0' multi='o' autoflip='0'></frame>";

	return SceLiveAreaUtil_009CD8E2("01.00", frame, sizeof(frame) - 1, LIVEAREA_CONTENTS, 0,
					NULL);
}

int UpdateLiveAreaFrame()
{
	uint32_t revision = g_app->m_settings->m_revision;
	SceInt64 current = 0;

	sceLiveAreaGetFrameRevision(LIVEAREA_FRAME, &current);
	if (revision == current)
		return 0;

	string name;
	const char *nickname = g_app->m_settings->m_record.ps3Nickname;
	char c;
	while ((c = *nickname++) != '\0') {
		const char *entity;

		switch (c) {
		case '&':
			entity = "&amp;";
			break;
		case '"':
			entity = "&quot;";
			break;
		case '<':
			entity = "&lt;";
			break;
		case '>':
			entity = "&gt;";
			break;
		case '\'':
			entity = "&apos;";
			break;
		default:
			name.append(1, c);
			continue;
		}
		name += entity;
	}

	char format[] =
#include "livearea_frame.inc"
		;
	char frame[sizeof(format) + 16 + name.length() * 20];
	const char *text = name.c_str();
	int size = sce_paf_snprintf(frame, sizeof(format) + 16 + name.length() * 20, format, revision,
				    text, text, text, text, text, text, text, text, text, text, text,
				    text, text, text, text, text, text, text, text, text);
	return SceLiveAreaUtil_009CD8E2("01.00", frame, size, LIVEAREA_CONTENTS, 0, NULL);
}

void ModuleLoadThread::Poll(void *userdata)
{
	ModuleLoadThread *thread = static_cast<ModuleLoadThread *>(userdata);
	SceKernelEventFlagInfo info;

	info.size = sizeof(info);
	sceKernelGetEventFlagInfo(thread->m_event, &info);
	if (thread->m_modules & info.currentPattern) {
		common::MainThreadCallList::Unregister(Poll, thread);
		thread->m_callback(thread->m_callbackArg);
	}
}

static void UpdateApp(void *userdata)
{
	g_app->Update();
}

static void *AllocSettingsMemory(SceSize size)
{
	return sce_paf_malloc(size);
}

static void *ReallocSettingsMemory(void *ptr, SceSize size)
{
	return sce_paf_realloc(ptr, size);
}

static void FreeSettingsMemory(void *ptr)
{
	sce_paf_free(ptr);
}
