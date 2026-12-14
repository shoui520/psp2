/*
 * SceComboPlay UI controller, error dialog handler, and background jobs
 * (0x81000000..0x8100205F).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/new>
#include <std/string>
#include <std/string.h>
#include <std/stdio.h>
#include <common/main_thread_call_list.h>
#include <common/shared_ptr.h>
#include <common/string_util.h>
#include <file/httpfile.h>
#include <file/localfile.h>
#include <framework.h>
#include <graphics/surface/surface.h>
#include <job/job.h>
#include <plugin.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <widget/w_progress_bar.h>
#include <widget/w_scroll_view_base.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <kernel/sysmodule.h>
#include <livespace_db/appinfo_sclient_g.h>
#include "comboplay.h"

struct SceAppMgrAppEvent {
	SceInt32 event;
	SceUID appId;
	SceUInt8 param[56];
};

extern "C" {
int sceAppMgrReceiveEventNum(int *eventNum);
int sceAppMgrReceiveEvent(SceAppMgrAppEvent *event);
int sceAppMgrLaunchAppByName(uint32_t flags, const char *name, const char *param);
int sceAppMgrWorkDirMount(int id, char *mountPoint);
int sceAppMgrUmount(const char *mountPoint);
}

extern void shellSizeText(paf::wstring *text, SceUInt64 size);
extern void shellSizeTextKb(paf::wstring *text, SceUInt32 sizeKb);

using namespace paf;

namespace {

/* Page and widget resource hashes in comboplay_plugin.rco */
enum {
	PAGE_ID_WELCOME        = 0x447FE432U,
	PAGE_ID_SEARCHING      = 0x6D297DB3U,
	PAGE_ID_READY          = 0x7DD2DA45U,
	PAGE_ID_CONNECTING     = 0xD108CABBU,
	PAGE_ID_DOWNLOADING    = 0x3A27E109U,
	PAGE_ID_COMPLETE       = 0x8AD15087U,

	WIDGET_ID_SCROLL_MAIN  = 0xB46393D5U,
	WIDGET_ID_SCROLL_SUB   = 0x59E22123U,
	WIDGET_ID_BTN_START    = 0x01F17C40U,
	WIDGET_ID_BTN_BACK     = 0xDF5E7FAEU,
	WIDGET_ID_BTN_LAUNCH   = 0x56E39050U,
	WIDGET_ID_BTN_ROOT     = 0x3B07260CU,
	WIDGET_ID_PROGRESS     = 0x34CFA36FU,
	WIDGET_ID_FADE_ICON    = 0x65947876U,
	WIDGET_ID_TITLE_TEXT   = 0xA5BA7273U,
	WIDGET_ID_TITLE_ICON   = 0x7502AA0AU,

	MSG_ID_NO_MEMCARD      = 0xE9FB03BCU,
	MSG_ID_NO_SPACE        = 0x14CAE26FU,
	MSG_ID_BGDL_NO_MEMCARD = 0xD86752E2U,
	MSG_ID_QUEUE_FULL      = 0x162E8F16U,
	MSG_ID_NEED_SYS_UPDATE = 0x6578516FU,
	MSG_ID_PEER_UNAVAIL    = 0x103D29BCU,
	MSG_ID_GENERIC_ERROR   = 0xC51AA4A4U,

	APPMGR_EVENT_QUIT      = 0x20000001,
	TIMER_ID_POLL          = 0x02000000,
	EVENT_TYPE_TERM        = 0x00100002,
	EVENT_TYPE_UNFOCUS     = 0x00100008,
	EVENT_TYPE_DECIDE      = 0x10000008,
	WORK_DIR_CHECKOUT_TEMP = 204,
	HTTP_MAX_ASSET_BYTES   = 0x8000,
	HTTP_READ_CHUNK_BYTES  = 10240,
	BGDL_TYPE_COMBOPLAY    = 4,
	DIALOG_BTN_UPDATE      = 4,
	DIALOG_BTN_CANCEL      = 5
};

/* Static callbacks dispatching to ComboPlayApp virtual methods (0x81000000..0x810000CB) */
void mainThreadCallback(void *userdata)
{
	static_cast<ComboPlayApp *>(userdata)->OnMainThreadUpdate();
}

void pageInitCallback(int32_t eventCode, ui::Handler *handler, ui::Event *event, void *userdata)
{
	static_cast<ComboPlayApp *>(userdata)->OnPageInit(eventCode, handler, event);
}

void pageTermCallback(int32_t eventCode, ui::Handler *handler, ui::Event *event, void *userdata)
{
	static_cast<ComboPlayApp *>(userdata)->OnPageTerm(eventCode, handler, event);
}

void searchTimerCallback(int32_t eventCode, ui::Handler *handler, ui::Event *event, void *userdata)
{
	static_cast<ComboPlayApp *>(userdata)->OnSearchTimer(eventCode, handler, event);
}

void scrollViewFocusCallback(int32_t eventCode, ui::Handler *handler, ui::Event *event,
			     void *userdata)
{
	static_cast<ComboPlayApp *>(userdata)->OnScrollViewFocus(eventCode, handler, event);
}

void scrollViewUnfocusCallback(int32_t eventCode, ui::Handler *handler, ui::Event *event,
			       void *userdata)
{
	static_cast<ComboPlayApp *>(userdata)->OnScrollViewUnfocus(eventCode, handler, event);
}

void buttonInitCallback(int32_t eventCode, ui::Handler *handler, ui::Event *event, void *userdata)
{
	static_cast<ComboPlayApp *>(userdata)->OnButtonInit(eventCode, handler, event);
}

void buttonDecideCallback(int32_t eventCode, ui::Handler *handler, ui::Event *event, void *userdata)
{
	static_cast<ComboPlayApp *>(userdata)->OnButtonDecide(eventCode, handler, event);
}

void progressInitCallback(int32_t eventCode, ui::Handler *handler, ui::Event *event, void *userdata)
{
	static_cast<ComboPlayApp *>(userdata)->OnProgressInit(eventCode, handler, event);
}

void progressTimerCallback(int32_t eventCode, ui::Handler *handler, ui::Event *event,
			   void *userdata)
{
	static_cast<ComboPlayApp *>(userdata)->OnProgressTimer(eventCode, handler, event);
}

void fadeToggleAnimCallback(Timer *timer, ui::AnimListener *listener, void *targetWidget,
			    void *userdata, void *extra)
{
	(void)timer;
	(void)listener;
	(void)extra;
	static_cast<ComboPlayApp *>(userdata)->OnFadeToggle(
		static_cast<ui::Widget *>(targetWidget));
}

struct InitCallbackSpec {
	uint32_t widgetHash;
	ui::HandlerCB callback;
};

static const InitCallbackSpec s_initCallbackSpecs[10] = {
	{ WIDGET_ID_SCROLL_MAIN, scrollViewFocusCallback },
	{ WIDGET_ID_BTN_START,   buttonInitCallback },
	{ PAGE_ID_SEARCHING,     pageInitCallback },
	{ WIDGET_ID_BTN_BACK,    buttonInitCallback },
	{ PAGE_ID_READY,         pageInitCallback },
	{ WIDGET_ID_BTN_LAUNCH,  buttonInitCallback },
	{ PAGE_ID_CONNECTING,    pageInitCallback },
	{ WIDGET_ID_BTN_ROOT,    buttonInitCallback },
	{ WIDGET_ID_PROGRESS,    progressInitCallback },
	{ WIDGET_ID_SCROLL_SUB,  scrollViewFocusCallback }
};

static const CommonGuiDialogButton s_systemUpdateButtons[] = {
	{ 12, 0x6C2B7E72U, DIALOG_BTN_UPDATE, 0x20413274U },
	{ 13, 0xADCD9ADFU, DIALOG_BTN_CANCEL, 0xC17D7980U },
	{ 0, 0, 0, 0 }
};

/* Error dialog handler (0x81000A54..0x81000E27, 0x810018EE) */
class ComboPlayErrorDialog : public CommonGuiDialogHandler {
public:
	explicit ComboPlayErrorDialog(ComboPlayApp *app) : m_app(app) {}
	virtual ~ComboPlayErrorDialog() {}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		m_app->OnErrorDialogButton(dialogId, button);
		SceCommonGuiDialog_BC311DC0(dialogId);
	}

	__attribute__((noinline)) uint32_t MapErrorMessageId(int32_t errorCode)
	{
		switch (errorCode) {
		case COMBOPLAY_ERR_APPMGR_NO_MEMCARD:
			return MSG_ID_NO_MEMCARD;
		case COMBOPLAY_ERR_BGDL_NO_SPACE:
			return MSG_ID_NO_SPACE;
		case COMBOPLAY_ERR_BGDL_NO_MEMCARD:
			return MSG_ID_BGDL_NO_MEMCARD;
		case COMBOPLAY_ERR_BGDL_QUEUE_FULL:
			return MSG_ID_QUEUE_FULL;
		case COMBOPLAY_ERR_NEED_SYSTEM_UPDATE:
			return MSG_ID_NEED_SYS_UPDATE;
		case COMBOPLAY_ERR_PEER_UNAVAILABLE:
			return MSG_ID_PEER_UNAVAIL;
		default:
			return MSG_ID_GENERIC_ERROR;
		}
	}

	int Show(int32_t errorCode)
	{
		Plugin *plugin = m_app->m_plugin;
		if (errorCode == COMBOPLAY_ERR_NEED_SYSTEM_UPDATE) {
			CommonGuiLayoutDialogParam param;
			param.resourcePlugin = plugin;
			param.dimmerColor[0] = 0.0f;
			param.dimmerColor[1] = 0.0f;
			param.dimmerColor[2] = 0.0f;
			param.dimmerColor[3] = 0.0f;
			param.layout = SceCommonGuiDialog_22B17F2B;
			param.layout.buttons = s_systemUpdateButtons;
			param.text = plugin->GetString(IDParam("", MapErrorMessageId(errorCode)));
			param.handler = this;
			return SceCommonGuiDialog_CCFCD9A6(&param);
		}

		wstring sizeText;
		shellSizeTextKb(&sizeText,
				static_cast<SceUInt32>(m_app->m_requiredFreeSpace >> 10));

		CommonGuiMessageDialogParam param;
		param.resourcePlugin = plugin;
		param.dimmerColor[0] = 0.0f;
		param.dimmerColor[1] = 0.0f;
		param.dimmerColor[2] = 0.0f;
		param.dimmerColor[3] = 0.0f;
		param.type = errorCode;
		param.title.format = plugin->GetString(IDParam("", MapErrorMessageId(errorCode)));
		param.title.args.push_back(sizeText);
		param.handler = this;
		return SceCommonGuiDialog_20B141F1(&param);
	}

	ComboPlayApp *m_app;
};

/* Base background job item (0x81001904) */
class ComboPlayJob : public job::JobItem {
public:
	ComboPlayJob(const char *name, int32_t nextStep, ComboPlayApp *app)
		: job::JobItem(name, NULL), m_nextStep(nextStep), m_app(app)
	{
	}

	virtual ~ComboPlayJob() {}

	virtual void Finish(int32_t result)
	{
		if (result >= 0) {
			m_app->OnJobComplete(m_nextStep, result);
		} else {
			ComboPlayErrorDialog *dlg = new ComboPlayErrorDialog(m_app);
			dlg->Show(result);
		}
	}

	int32_t m_nextStep;
	ComboPlayApp *m_app;
};

/* Check if the companion title is already installed via AppDB (0x81001944) */
class ComboPlayBootJob : public ComboPlayJob {
public:
	ComboPlayBootJob(int32_t nextStep, ComboPlayApp *app, bool requireInstalled)
		: ComboPlayJob("comboplay::boot", nextStep, app),
		  m_requireInstalled(requireInstalled)
	{
	}

	virtual ~ComboPlayBootJob() {}

	virtual int32_t Run()
	{
		AppInfoSClientG client;
		int ret = client.Initialize();
		if (ret < 0)
			return ret;

		LsdbIconPtr icon(new LsdbIcon());
		ret = client.FindTitleIcon(&m_app->m_discovery.m_titleId, &icon, false);
		if (ret < 0)
			return m_requireInstalled ? ret : 1;

		m_app->m_iconPath = icon->iconPath;
		return 0;
	}

	bool m_requireInstalled;
};

/* Download comboplay.sig / comboplay.png into checkout temp workdir (0x81001ADA) */
class ComboPlayHttpJob : public ComboPlayJob {
public:
	ComboPlayHttpJob(int32_t nextStep, ComboPlayApp *app, const string &url,
			 const string &filename)
		: ComboPlayJob("comboplay::http", nextStep, app),
		  m_url(url), m_filename(filename)
	{
	}

	virtual ~ComboPlayHttpJob() {}

	virtual int32_t Run()
	{
		char mountPoint[20];
		int ret = sceAppMgrWorkDirMount(WORK_DIR_CHECKOUT_TEMP, mountPoint);
		if (ret < 0)
			return ret;

		string outPath(mountPoint);
		outPath.append(m_filename);

		HttpFile::OpenArg httpArg;
		ret = httpArg.ParseUrl(m_url.c_str());
		if (ret >= 0) {
			HttpFile httpFile;
			uint16_t statusCode = 0;
			ret = httpFile.Open(&httpArg);
			if (ret >= 0) {
				ret = httpFile.GetResponseCode(statusCode);
				if (ret >= 0) {
					if (statusCode == 200) {
						LocalFile::OpenArg localArg;
						localArg.file_type = File::Type_Local;
						localArg.filename = outPath.c_str();
						localArg.flag = 0x602;
						localArg.mode = 0606;

						LocalFile localFile;
						ret = localFile.Open(&localArg);
						if (ret >= 0) {
							uint8_t buf[HTTP_READ_CHUNK_BYTES];
							uint32_t total = 0;
							for (;;) {
								int n = httpFile.Read(buf, sizeof(buf));
								ret = n;
								if (n <= 0)
									break;
								total += static_cast<uint32_t>(n);
								if (total > HTTP_MAX_ASSET_BYTES) {
									ret = COMBOPLAY_ERR_HTTP_TOO_LARGE;
									break;
								}
								localFile.Write(buf, static_cast<size_t>(n));
							}
						}
					} else {
						ret = COMBOPLAY_ERR_HTTP_BAD_STATUS;
					}
				}
			}
		}

		sceAppMgrUmount(mountPoint);
		return (ret < 0) ? ret : 0;
	}

	string m_url;
	string m_filename;
};

/* Decode the installed title's icon PNG into a PAF Surface (0x81001D2E) */
class ComboPlayDecodeJob : public ComboPlayJob {
public:
	ComboPlayDecodeJob(int32_t nextStep, ComboPlayApp *app, const string &iconPath)
		: ComboPlayJob("comboplay::http::decode", nextStep, app), m_iconPath(iconPath)
	{
	}

	virtual ~ComboPlayDecodeJob() {}

	virtual int32_t Run()
	{
		int32_t err;
		common::SharedPtr<File> file =
			LocalFile::Open(m_iconPath.c_str(), 1, 0xF000, &err);
		if (file.get() != NULL) {
			graph::Surface::LoadOption opt;
			opt.decode_heap = m_app->m_plugin->m_private_heap;
			opt.data_load_heap = m_app->m_plugin->m_private_heap;
			opt.direct_load = true;
			m_app->m_iconSurface = graph::Surface::Load(
				m_app->m_plugin->m_surface_pool, file, &opt);
		}
		return 0;
	}

	string m_iconPath;
};

/* Submit the package download task to SceDownload via IPMI (0x81001ECA) */
class ComboPlayBgdlJob : public ComboPlayJob {
public:
	ComboPlayBgdlJob(int32_t nextStep, ComboPlayApp *app)
		: ComboPlayJob("comboplay::bgdl", nextStep, app)
	{
	}

	virtual ~ComboPlayBgdlJob() {}

	virtual int32_t Run()
	{
		ComboPlayBgdlRequest req;
		sce_paf_memset(&req, 0, sizeof(req));
		req.type = BGDL_TYPE_COMBOPLAY;
		sce_paf_strncpy(req.url, m_app->m_discovery.m_pkgUrl.c_str(), sizeof(req.url));
		sce_paf_strncpy(req.iconPath, "ur0:temp/checkout/comboplay.png",
				sizeof(req.iconPath));
		sce_paf_strncpy(req.titleName, m_app->m_discovery.m_titleName.c_str(),
				sizeof(req.titleName));
		sce_paf_strncpy(req.sigPath, "ur0:temp/checkout/comboplay.sig",
				sizeof(req.sigPath));

		ComboPlayBgdlContentInfo info;
		sce_paf_memset(&info, 0, sizeof(info));

		SceInt32 taskId = 0;
		int ret = ComboPlayBgdlRequestDownload(&req, &info, &taskId);
		if (ret >= 0) {
			m_app->m_bgdlTaskId = taskId;
			m_app->m_totalSize = info.totalSize;
			m_app->m_downloadedSize = 0;
		}
		m_app->m_requiredFreeSpace = info.requiredFreeSpace;
		return ret;
	}
};

/* Poll download progress from SceDownload (0x81001F9C) */
class ComboPlayBgdlProgressJob : public ComboPlayJob {
public:
	ComboPlayBgdlProgressJob(int32_t nextStep, ComboPlayApp *app)
		: ComboPlayJob("comboplay::bgdl::progress", nextStep, app)
	{
	}

	virtual ~ComboPlayBgdlProgressJob() {}

	virtual int32_t Run()
	{
		ComboPlayBgdlProgress prog;
		int ret = ComboPlayBgdlGetProgress(m_app->m_bgdlTaskId, &prog);
		if (ret < 0) {
			if (ret == COMBOPLAY_ERR_BGDL_NOT_FOUND) {
				m_app->m_bgdlTaskId = -1;
				return 0;
			}
			return ret;
		}
		m_app->m_downloadedSize = prog.downloadedBytes;
		return ret;
	}
};

} /* namespace */

/* 0x810000CC */
InitEventFunctionEntry2 *ComboPlayApp::BuildInitCallbacks()
{
	m_initCallbacks = new InitEventFunctionEntry2[11];
	for (int i = 0; i < 10; i++) {
		m_initCallbacks[i].id.m_idhash = s_initCallbackSpecs[i].widgetHash;
		m_initCallbacks[i].func = s_initCallbackSpecs[i].callback;
		m_initCallbacks[i].userdata = this;
	}
	m_initCallbacks[10].id = IDParam("", 0);
	m_initCallbacks[10].func = NULL;
	m_initCallbacks[10].userdata = NULL;
	return m_initCallbacks;
}

/* 0x810001EC */
int ComboPlayApp::OnLoad(Plugin *plugin)
{
	(void)plugin;
	int ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_COMMON_GUI_DIALOG);
	if (ret != 0)
		return ret;
	ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_SQLITE_VSH);
	if (ret != 0)
		return ret;
	ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_DBUTIL);
	if (ret != 0)
		return ret;
	ret = sceSysmoduleLoadModule(SCE_SYSMODULE_NET);
	if (ret != 0)
		return ret;
	ret = sceSysmoduleLoadModule(SCE_SYSMODULE_HTTP);
	if (ret != 0)
		return ret;
	return ComboPlayServiceInit();
}

/* 0x81000232 */
void ComboPlayApp::OnStart(Plugin *plugin)
{
	Plugin::PageOpenParam pageParam;
	pageParam.event_handler_table = BuildInitCallbacks();
	pageParam.overwrite_draw_priority = 151;

	m_wizard = PageWizard::GetInstance();
	m_wizard->RegisterPage(new WizardPage(plugin, IDParam("", PAGE_ID_WELCOME), pageParam));
	m_wizard->RegisterPage(new WizardPage(plugin, IDParam("", PAGE_ID_SEARCHING), pageParam));
	m_wizard->RegisterPage(new WizardPage(plugin, IDParam("", PAGE_ID_READY), pageParam));
	m_wizard->RegisterPage(new WizardPage(plugin, IDParam("", PAGE_ID_CONNECTING), pageParam));
	m_wizard->RegisterPage(new WizardPage(plugin, IDParam("", PAGE_ID_DOWNLOADING), pageParam));
	m_wizard->RegisterPage(new WizardPage(plugin, IDParam("", PAGE_ID_COMPLETE), pageParam));

	PageWizard::InitParam wizParam;
	wizParam.backgroundPageId = IDParam("bg_page");
	wizParam.backgroundPriority = 152;
	m_wizard->Initialize(plugin, wizParam);
	m_wizard->PushPage(IDParam("", PAGE_ID_WELCOME), PageWizard::TRANSITION_INSTANT);

	common::MainThreadCallList::Register(mainThreadCallback, this);
}

/* 0x810006E0 */
void ComboPlayApp::OnStop(Plugin *plugin)
{
	(void)plugin;
	common::MainThreadCallList::Unregister(mainThreadCallback, this);
	PageWizard::DestroyInstance();
	delete[] m_initCallbacks;
}

/* 0x81000742 */
int ComboPlayApp::OnExit(Plugin *plugin)
{
	(void)plugin;
	return ComboPlayServiceTerm();
}

/* 0x8100074A */
void ComboPlayApp::OnMainThreadUpdate()
{
	int eventNum = 0;
	sceAppMgrReceiveEventNum(&eventNum);
	if (eventNum > 0) {
		for (int i = 0; i < eventNum; i++) {
			SceAppMgrAppEvent ev;
			sceAppMgrReceiveEvent(&ev);
			if (ev.event == APPMGR_EVENT_QUIT)
				Framework::Instance()->RequestShutdown();
		}
	}
}

/* 0x810007AA */
void ComboPlayApp::OnPageInit(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
	(void)eventCode;
	(void)event;
	ui::Widget *page = static_cast<ui::Widget *>(handler);

	switch (page->m_name.m_idhash) {
	case PAGE_ID_CONNECTING: {
		ui::Widget *icon = page->FindChild(IDParam("", WIDGET_ID_FADE_ICON), 0);
		OnFadeToggle(icon);
		OnJobComplete(JOB_STEP_FETCH_SIG, 0);
		break;
	}
	case PAGE_ID_READY: {
		ui::Widget *titleText = page->FindChild(IDParam("", WIDGET_ID_TITLE_TEXT), 0);
		common::String name(m_discovery.m_titleName);
		titleText->SetString(name.GetWString());

		ui::Widget *titleIcon = page->FindChild(IDParam("", WIDGET_ID_TITLE_ICON), 0);
		titleIcon->SetTexture(m_iconSurface);
		break;
	}
	case PAGE_ID_SEARCHING:
		m_discovery.Open();
		page->AddEventListener(EVENT_TYPE_TERM,
				       new ui::EventCBListener(pageTermCallback, this), false);
		page->SetTimerListener(TIMER_ID_POLL, 500.0f,
				       new ui::EventCBListener(searchTimerCallback, this));
		break;
	default:
		break;
	}
}

/* 0x81000A3A */
void ComboPlayApp::OnPageTerm(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
	(void)eventCode;
	(void)event;
	ui::Widget *page = static_cast<ui::Widget *>(handler);
	if (page->m_name.m_idhash == PAGE_ID_SEARCHING)
		m_discovery.Close();
}

/* 0x81000E28 */
void ComboPlayApp::OnSearchTimer(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
	(void)eventCode;
	(void)event;
	ui::Widget *page = static_cast<ui::Widget *>(handler);
	if (page->m_name.m_idhash != PAGE_ID_SEARCHING)
		return;

	if (m_discovery.SendSearch() != 0)
		return;

	int ret = m_discovery.ReceiveResponse();
	if (ret == COMBOPLAY_ERR_NET_TRY_AGAIN)
		return;

	page->KillTimer(TIMER_ID_POLL);
	if (ret >= 0) {
		OnJobComplete(JOB_STEP_CHECK_INSTALLED, ret);
	} else {
		ComboPlayErrorDialog *dlg = new ComboPlayErrorDialog(this);
		dlg->Show(ret);
	}
}

/* 0x81000EA0 */
void ComboPlayApp::OnScrollViewFocus(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
	(void)eventCode;
	(void)event;
	ui::ScrollViewBase *sv = static_cast<ui::ScrollViewBase *>(handler);
	sv->Hide(0xFF, NULL, NULL, 0.0f);
	sv->SetSnapTime(0.0f);
	sv->AddEventListener(EVENT_TYPE_UNFOCUS,
			     new ui::EventCBListener(scrollViewUnfocusCallback, this), false);
}

/* 0x81000F40 */
void ComboPlayApp::OnScrollViewUnfocus(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
	(void)eventCode;
	(void)event;
	ui::ScrollViewBase *sv = static_cast<ui::ScrollViewBase *>(handler);
	sv->SetSnapTime(-1.0f);
	sv->Show(0xFF, NULL, NULL, 0.0f);
}

/* 0x81000F8C */
void ComboPlayApp::OnButtonInit(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
	(void)eventCode;
	(void)event;
	handler->AddEventListener(EVENT_TYPE_DECIDE,
				  new ui::EventCBListener(buttonDecideCallback, this), false);
}

/* 0x81000FDE */
void ComboPlayApp::OnButtonDecide(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
	(void)eventCode;
	(void)event;
	ui::Widget *btn = static_cast<ui::Widget *>(handler);
	switch (btn->m_name.m_idhash) {
	case WIDGET_ID_BTN_BACK:
		m_wizard->PopPage(PageWizard::TRANSITION_TURN_BACKWARD);
		break;
	case WIDGET_ID_BTN_LAUNCH:
		sceAppMgrLaunchAppByName(0x20000, m_discovery.m_titleId.c_str(), NULL);
		break;
	case WIDGET_ID_BTN_ROOT:
		m_wizard->PopToRootPage(PageWizard::TRANSITION_TURN_BACKWARD);
		break;
	case WIDGET_ID_BTN_START:
		m_wizard->PushPage(IDParam("", PAGE_ID_SEARCHING),
				   PageWizard::TRANSITION_TURN_FORWARD);
		break;
	default:
		break;
	}
}

/* 0x810010B6 */
void ComboPlayApp::OnProgressInit(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
	(void)eventCode;
	(void)event;
	ui::ProgressBar *bar = static_cast<ui::ProgressBar *>(handler);
	bar->SetMaxValue(static_cast<float>(m_totalSize));
	bar->SetTimerListener(TIMER_ID_POLL, 500.0f,
			      new ui::EventCBListener(progressTimerCallback, this));
}

/* 0x81001146 */
void ComboPlayApp::OnProgressTimer(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
	(void)eventCode;
	(void)event;
	ui::ProgressBar *bar = static_cast<ui::ProgressBar *>(handler);
	bar->SetValue(static_cast<float>(m_downloadedSize), true, ui::ProgressBar::BAR_FORE);

	ui::Widget *label = bar->GetLabelWidget();
	if (label != NULL) {
		wstring dlText;
		wstring totalText;
		shellSizeText(&dlText, m_downloadedSize);
		shellSizeText(&totalText, m_totalSize);

		wchar_t buf[60];
		sce_paf_swprintf(buf, 60, L"%s / %s", dlText.c_str(), totalText.c_str());
		wstring text(buf, sce_paf_wcslen(buf));
		label->SetString(text);
	}

	bool stillDownloading = (m_downloadedSize < m_totalSize);
	if (m_bgdlTaskId == -1 || !stillDownloading)
		bar->KillTimer(TIMER_ID_POLL);

	OnJobComplete((m_bgdlTaskId != -1) ? JOB_STEP_POLL_PROGRESS : JOB_STEP_CHECK_DONE,
		      stillDownloading ? 1 : 0);
}

/* 0x810012C4 */
void ComboPlayApp::OnFadeToggle(ui::Widget *widget)
{
	float nextAlpha = 1.0f - widget->m_meta_alpha;
	Timer *timer = new Timer(1000.0f, Timer::FUNC_LINEAR, 0, -1, NULL);
	widget->SetMetaAlpha(nextAlpha, timer, ui::Widget::ANIM_META_ALPHA, 0, 0.0f,
			     fadeToggleAnimCallback, this);
}

/* 0x81001364 */
void ComboPlayApp::EnqueueJob(job::JobItem *job)
{
	common::SharedPtr<job::JobItem> item(job);
	job::JobQueue::default_queue->Enqueue(item);
}

/* 0x8100141A */
void ComboPlayApp::OnJobComplete(int32_t step, int32_t result)
{
	job::JobItem *nextJob = NULL;

	switch (step) {
	case JOB_STEP_CHECK_INSTALLED:
		nextJob = new ComboPlayBootJob(JOB_STEP_BOOT_DONE, this, false);
		break;
	case JOB_STEP_FETCH_SIG:
		nextJob = new ComboPlayHttpJob(JOB_STEP_FETCH_ICON, this,
					       m_discovery.m_sigUrl, "comboplay.sig");
		break;
	case JOB_STEP_POLL_PROGRESS:
		if (result != 0) {
			nextJob = new ComboPlayBgdlProgressJob(JOB_STEP_PROGRESS_STEP, this);
		} else {
			m_wizard->PushPage(IDParam("", PAGE_ID_COMPLETE),
					   PageWizard::TRANSITION_TURN_FORWARD);
		}
		break;
	case JOB_STEP_CHECK_DONE:
		nextJob = new ComboPlayBootJob(JOB_STEP_INSTALL_DONE, this, true);
		break;
	case JOB_STEP_BOOT_DONE:
		if (result != 0) {
			m_wizard->PushPage(IDParam("", PAGE_ID_CONNECTING),
					   PageWizard::TRANSITION_TURN_FORWARD);
		} else {
			nextJob = new ComboPlayDecodeJob(JOB_STEP_DECODE_DONE, this, m_iconPath);
		}
		break;
	case JOB_STEP_INSTALL_DONE:
		m_wizard->PushPage(IDParam("", PAGE_ID_COMPLETE),
				   PageWizard::TRANSITION_TURN_FORWARD);
		break;
	case JOB_STEP_FETCH_ICON:
		nextJob = new ComboPlayHttpJob(JOB_STEP_START_BGDL, this,
					       m_discovery.m_iconUrl, "comboplay.png");
		break;
	case JOB_STEP_START_BGDL:
		nextJob = new ComboPlayBgdlJob(JOB_STEP_BGDL_STARTED, this);
		break;
	case JOB_STEP_DECODE_DONE:
		m_wizard->PushPage(IDParam("", PAGE_ID_READY),
				   PageWizard::TRANSITION_TURN_FORWARD);
		break;
	case JOB_STEP_BGDL_STARTED:
		m_wizard->PushPage(IDParam("", PAGE_ID_DOWNLOADING),
				   PageWizard::TRANSITION_TURN_FORWARD);
		break;
	default:
		break;
	}

	if (nextJob != NULL)
		EnqueueJob(nextJob);
}

/* 0x810018C4 */
void ComboPlayApp::OnErrorDialogButton(int32_t dialogId, int32_t button)
{
	(void)dialogId;
	if (button == DIALOG_BTN_UPDATE)
		sceAppMgrLaunchAppByName(0x70000, "NPXS10015", "updater");
	m_wizard->PopToRootPage(PageWizard::TRANSITION_TURN_BACKWARD);
}
