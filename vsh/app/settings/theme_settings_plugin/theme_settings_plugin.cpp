/*
 * theme_settings_plugin core lifecycle, plugin base, page base, dialog manager,
 * job queue manager, and shell-util lock (0x8110dfb6..0x8110e63e, 0x81112250..0x81112f04,
 * 0x81113de0..0x8111402c, 0x81119760..0x81119944).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/stdlib.h>
#include <kernel/processmgr.h>
#include <kernel/sysmodule.h>
#include <power.h>
#include <screenshot.h>
#include <vsh/lowlayer/src/shell_svc/shell_util.h>
#include "theme_settings_plugin.h"

using namespace paf;

/* --------------------------------------------------------------------------
 * ThemeDialogManager (0x81112250..0x81112b88)
 * -------------------------------------------------------------------------- */
namespace {

class ThemeDialogHandler : public CommonGuiDialogHandler {
public:
	ThemeDialogHandler(void (*fn)(int, int, void *), void *userData)
		: m_fn(fn), m_userData(userData)
	{
	}

	virtual ~ThemeDialogHandler() {}

	virtual void operator()(SceInt32 result, SceInt32 eventType)
	{
		if (m_fn != NULL)
			m_fn(result, eventType, m_userData);
	}

	void (*m_fn)(int, int, void *);
	void *m_userData;
};

} /* namespace */

ThemeDialogManager *ThemeDialogManager::Instance()
{
	static ThemeDialogManager s_instance;
	return &s_instance;
}

int ThemeDialogManager::OpenWaitDialog(Plugin *plugin)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = plugin;
	const wchar_t *msg = plugin->GetString(IDParam("", 0x632B6733u));
	param.text = msg;
	param.layout = SceCommonGuiDialog_2A68B4A4;
	m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	return m_dialogId;
}

int ThemeDialogManager::OpenThemePreviewDialog(Plugin *plugin,
					       intrusive_ptr<graph::Surface> &surface,
					       const wstring &title, const wstring &msg,
					       EventCallback cb, void *userData)
{
	m_callback = cb;
	m_userData = userData;

	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = plugin;
	param.text = L"";
	param.handler = new ThemeDialogHandler(OnDialogEvent, this);
	m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	if (m_dialogId != -1) {
		ui::Widget *root = SceCommonGuiDialog_8947FC23(m_dialogId, 1);
		if (root != NULL) {
			Plugin::TemplateOpenParam tplParam;
			plugin->TemplateOpen(root, IDParam("", 0x2E7D4D80u), tplParam);

			ui::Widget *plane = root->FindChild(IDParam("", 0x9C61D25Bu), 0);
			if (plane != NULL && plane->IsInherit(ui::Plane::TypeName()))
				plane->SetTexture(surface);

			ui::Widget *titleText = root->FindChild(IDParam("", 0x5F62EDDFu), 0);
			if (titleText != NULL && titleText->IsInherit(ui::Text::TypeName()))
				titleText->SetString(title);

			ui::Widget *bodyText = root->FindChild(IDParam("", 0xCE3BA39Cu), 0);
			if (bodyText != NULL && bodyText->IsInherit(ui::Text::TypeName()))
				bodyText->SetString(msg);
		}
	}
	return m_dialogId;
}

int ThemeDialogManager::OpenMessageDialog(Plugin *plugin, int errorCode, const wstring &msg,
					  bool isError, EventCallback cb, void *userData)
{
	m_callback = cb;
	m_userData = userData;

	CommonGuiMessageDialogParam param(errorCode);
	param.resourcePlugin = plugin;
	if (isError) {
		param.buttonCount = 1;
		param.defaultButton = 2;
	}
	param.message = msg;
	param.handler = new ThemeDialogHandler(OnDialogEvent, this);
	m_dialogId = SceCommonGuiDialog_20B141F1(&param);
	return m_dialogId;
}

int ThemeDialogManager::Close()
{
	int id = m_dialogId;
	if (id != -1) {
		SceCommonGuiDialog_BC311DC0(id);
		m_dialogId = -1;
		return -1;
	}
	return id;
}

void ThemeDialogManager::OnDialogEvent(int result, int eventType, void *userData)
{
	ThemeDialogManager *self = static_cast<ThemeDialogManager *>(userData);
	if (self == NULL)
		return;
	if (self->m_dialogId != -1) {
		SceCommonGuiDialog_BC311DC0(self->m_dialogId);
		self->m_dialogId = -1;
	}
	if (self->m_callback != NULL) {
		self->m_callback(result, eventType, self->m_userData);
		self->m_callback = NULL;
		self->m_userData = NULL;
	}
}

/* --------------------------------------------------------------------------
 * ThemeJobQueueManager (0x81113de0..0x8111402c)
 * -------------------------------------------------------------------------- */
ThemeJobQueueManager *ThemeJobQueueManager::Instance()
{
	static ThemeJobQueueManager s_instance;
	return &s_instance;
}

void ThemeJobQueueManager::Initialize()
{
	m_queues.resize(QUEUE_COUNT, NULL);
	CreateQueues();
}

void ThemeJobQueueManager::CreateQueues()
{
	for (unsigned int i = 0; i < m_queues.size(); i++) {
		if (m_queues[i] == NULL) {
			string name;
			job::JobQueue::Option opt;
			opt.numThreads = 1;
			opt.stackSize = 0x2000;
			const thread::Priority *prio = thread::GetPriority();
			if (i == QUEUE_NORMAL) {
				opt.priority = prio->normal;
				name = "SceThemeSettingsNormalJobQueue";
			} else if (i == QUEUE_FAST) {
				opt.priority = prio->high;
				name = "SceThemeSettingsFastJobQueue";
			} else if (i == QUEUE_SLOW) {
				opt.priority = prio->low;
				name = "SceThemeSettingsSlowJobQueue";
			}
			if (name.size() != 0)
				m_queues[i] = new job::JobQueue(name.c_str(), &opt);
		}
	}
}

void ThemeJobQueueManager::DestroyQueues()
{
	for (unsigned int i = 0; i < m_queues.size(); i++) {
		if (m_queues[i] != NULL) {
			m_queues[i]->CancelAllItems();
			m_queues[i]->WaitEmpty();
			delete m_queues[i];
			m_queues[i] = NULL;
		}
	}
}

void ThemeJobQueueManager::Finalize()
{
	DestroyQueues();
	m_queues.clear();
}

job::JobQueue *ThemeJobQueueManager::GetQueue(unsigned int index)
{
	if (index >= m_queues.size())
		return NULL;
	return m_queues[index];
}

/* --------------------------------------------------------------------------
 * ThemeShellUtilLock (0x811197f4..0x81119944)
 * -------------------------------------------------------------------------- */
ThemeShellUtilLock::ThemeShellUtilLock()
	: m_lockType(0),
	  m_pad(0),
	  m_mutex("SceThemeSettingsShellUtilMutex", 0),
	  m_cond(m_mutex, "SceThemeSettingsShellUtilCond", 0),
	  m_result(0)
{
}

ThemeShellUtilLock::~ThemeShellUtilLock()
{
}

ThemeShellUtilLock *ThemeShellUtilLock::Instance()
{
	static ThemeShellUtilLock s_instance;
	return &s_instance;
}

int ThemeShellUtilLock::PowerLock()
{
	return sceKernelPowerLock(SCE_KERNEL_POWER_TICK_DEFAULT);
}

int ThemeShellUtilLock::PowerUnlock()
{
	scePowerCancelRequest();
	return sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
}

int ThemeShellUtilLock::Lock()
{
	m_mutex.Lock();
	m_lockType = 0x01 | 0x02 | 0x04 | 0x08 | 0x10;
	sceShellUtilRegisterEventHandler(OnShellUtilEvent, this);
	sceShellUtilLock(m_lockType);
	m_cond.Wait(0);
	sceShellUtilRegisterEventHandler(NULL, NULL);
	if (m_result != 0) {
		m_mutex.Unlock();
		return m_result;
	}
	m_mutex.Unlock();
	sceSysmoduleLoadModule(SCE_SYSMODULE_SCREEN_SHOT);
	sceScreenShotDisable();
	sceSysmoduleUnloadModule(SCE_SYSMODULE_SCREEN_SHOT);
	return 0;
}

int ThemeShellUtilLock::Unlock()
{
	sceShellUtilUnlock(m_lockType);
	sceSysmoduleLoadModule(SCE_SYSMODULE_SCREEN_SHOT);
	sceScreenShotEnable();
	return sceSysmoduleUnloadModule(SCE_SYSMODULE_SCREEN_SHOT);
}

void ThemeShellUtilLock::OnShellUtilEvent(int result, int mode, int type, void *userData)
{
	(void)type;
	ThemeShellUtilLock *self = static_cast<ThemeShellUtilLock *>(userData);
	if (self == NULL)
		return;
	if (mode == 1) {
		self->m_mutex.Lock();
		self->m_result = result;
		self->m_cond.NotifyAll();
		self->m_mutex.Unlock();
	} else if (mode == 2) {
		SceShellUtil_BB54D049(5, 0, 0);
	}
}

/* --------------------------------------------------------------------------
 * ThemePageInterface & ThemePageBase (0x81112b88, 0x81119760..0x811197d8)
 * -------------------------------------------------------------------------- */
ThemePageInterface::~ThemePageInterface()
{
}

ThemePageBase::ThemePageBase()
	: m_plugin(NULL)
{
}

ThemePageBase::~ThemePageBase()
{
}

int ThemePageBase::OnInit(Plugin *plugin)
{
	m_plugin = plugin;
	return 0;
}

SceInt32 ThemePageBase::OnCheckVisible(const char *elementId, bool *visible)
{
	(void)elementId;
	*visible = true;
	return 0;
}

void ThemePageBase::OnTerm(SceInt32 *event)
{
	if (*event == 0x10000003) {
		StartScreenProvider *prov =
			static_cast<StartScreenProvider *>(ThemeModel::Instance()->GetProvider(1));
		prov->RequestUpdate(OnStartScreenUpdateCb, this);
	}
}

void ThemePageBase::OnStartScreenUpdateCb(int result, void *userData)
{
	ThemePageBase *self = static_cast<ThemePageBase *>(userData);
	if (self != NULL)
		self->OnStartScreenUpdated(result);
}

/* --------------------------------------------------------------------------
 * ThemePluginBase (0x81112b98..0x81112f04)
 * -------------------------------------------------------------------------- */
static ThemePluginBase *s_pluginBaseInstance = NULL;

static UIManagerCallbacks s_themeCallbacks = {
	ThemePluginBase::OnStartPageTransitionCb,
	ThemePluginBase::OnPageActivateCb,
	ThemePluginBase::OnPageDeactivateCb,
	ThemePluginBase::OnCheckVisibleCb,
	ThemePluginBase::OnPreCreateCb,
	ThemePluginBase::OnPostCreateCb,
	ThemePluginBase::OnPressCb,
	ThemePluginBase::OnPress2Cb,
	NULL,
	ThemePluginBase::OnTermCb,
	NULL,
	NULL,
};

ThemePluginBase::ThemePluginBase(uint16_t initialIndex)
	: m_pad(0), m_activeIndex(initialIndex)
{
	s_pluginBaseInstance = this;
}

ThemePluginBase::~ThemePluginBase()
{
	s_pluginBaseInstance = NULL;
}

void ThemePluginBase::Init(Plugin *plugin, int ifaceId)
{
	OnInit(plugin);
	plugin->SetInterface(ifaceId, &s_themeCallbacks);
	CreatePages(m_pages);
	for (vector<common::SharedPtr<ThemePageInterface> >::iterator it = m_pages.begin();
	     it != m_pages.end(); ++it) {
		(*it)->OnInit(plugin);
	}
}

void ThemePluginBase::Start(Plugin *plugin)
{
	OnStart(plugin);
}

void ThemePluginBase::Stop(Plugin *plugin)
{
	OnStop(plugin);
}

void ThemePluginBase::Exit(Plugin *plugin)
{
	for (vector<common::SharedPtr<ThemePageInterface> >::iterator it = m_pages.begin();
	     it != m_pages.end(); ++it) {
		if (it->get() != NULL)
			(*it)->OnExit(plugin);
	}
	m_pages.clear();
	OnExit(plugin);
}

ThemePageInterface *ThemePluginBase::GetActivePage()
{
	return m_pages[m_activeIndex].get();
}

void ThemePluginBase::OnStartPageTransitionCb(const char *pageId, SceInt32 type, ui::Scene *page)
{
	ThemePluginBase *inst = s_pluginBaseInstance;
	if (inst != NULL) {
		inst->m_activeIndex = (uint16_t)inst->GetPageIndex(pageId);
		inst->m_pages[inst->m_activeIndex]->OnStartPageTransition(pageId, type, page);
	}
}

void ThemePluginBase::OnPageActivateCb(const char *pageId, SceInt32 type, ui::Scene *page)
{
	ThemePluginBase *inst = s_pluginBaseInstance;
	if (inst != NULL)
		inst->m_pages[inst->m_activeIndex]->OnPageActivate(pageId, type, page);
}

void ThemePluginBase::OnPageDeactivateCb(const char *pageId, SceInt32 type, ui::Scene *page)
{
	ThemePluginBase *inst = s_pluginBaseInstance;
	if (inst != NULL)
		inst->m_pages[inst->m_activeIndex]->OnPageDeactivate(pageId, type, page);
}

SceInt32 ThemePluginBase::OnCheckVisibleCb(const char *elementId, bool *visible)
{
	ThemePluginBase *inst = s_pluginBaseInstance;
	if (inst != NULL)
		return inst->m_pages[inst->m_activeIndex]->OnCheckVisible(elementId, visible);
	return 0;
}

SceInt32 ThemePluginBase::OnPreCreateCb(const char *elementId, Element *element)
{
	ThemePluginBase *inst = s_pluginBaseInstance;
	if (inst != NULL)
		return inst->m_pages[inst->m_activeIndex]->OnPreCreate(elementId, element);
	return 0;
}

SceInt32 ThemePluginBase::OnPostCreateCb(const char *elementId, ui::Widget *widget)
{
	ThemePluginBase *inst = s_pluginBaseInstance;
	if (inst != NULL)
		return inst->m_pages[inst->m_activeIndex]->OnPostCreate(elementId, widget);
	return 0;
}

SceInt32 ThemePluginBase::OnPressCb(const char *elementId, const char *newValue, ui::Widget *widget)
{
	ThemePluginBase *inst = s_pluginBaseInstance;
	if (inst != NULL)
		return inst->m_pages[inst->m_activeIndex]->OnPress(elementId, newValue, widget);
	return 0;
}

SceInt32 ThemePluginBase::OnPress2Cb(const char *elementId, const char *newValue, ui::Widget *widget)
{
	ThemePluginBase *inst = s_pluginBaseInstance;
	if (inst != NULL)
		return inst->m_pages[inst->m_activeIndex]->OnPress2(elementId, newValue, widget);
	return 0;
}

void ThemePluginBase::OnTermCb(SceInt32 event)
{
	ThemePluginBase *inst = s_pluginBaseInstance;
	if (inst != NULL)
		inst->m_pages[inst->m_activeIndex]->OnTerm(&event);
}

/* --------------------------------------------------------------------------
 * ThemeSettingsPlugin (0x8110dfb6..0x8110e624)
 * -------------------------------------------------------------------------- */
static ThemeSettingsPlugin *s_themeSettingsPlugin = NULL;

ThemeSettingsPlugin::ThemeSettingsPlugin()
	: ThemePluginBase(0)
{
}

ThemeSettingsPlugin::~ThemeSettingsPlugin()
{
}

ThemeSettingsPlugin *ThemeSettingsPlugin::Instance()
{
	if (s_themeSettingsPlugin == NULL)
		s_themeSettingsPlugin = new ThemeSettingsPlugin();
	return s_themeSettingsPlugin;
}

void ThemeSettingsPlugin::Release()
{
	if (s_themeSettingsPlugin != NULL) {
		delete s_themeSettingsPlugin;
		s_themeSettingsPlugin = NULL;
	}
}

void ThemeSettingsPlugin::OnInit(Plugin *plugin)
{
	ThemeJobQueueManager::Instance()->Initialize();
	ThemeModel::Instance()->Initialize(plugin);
	ui::filelist::Manager::InitParam initParam(string(""));
	ui::filelist::Manager::Initialize(initParam);
}

void ThemeSettingsPlugin::OnExit(Plugin *plugin)
{
	(void)plugin;
	ui::filelist::Manager::Finalize();
	ThemeModel::Instance()->Terminate();
	ThemeModel::Release();
	ThemeJobQueueManager::Instance()->Finalize();
}

void ThemeSettingsPlugin::CreatePages(vector<common::SharedPtr<ThemePageInterface> > &pages)
{
	pages.push_back(common::SharedPtr<ThemePageInterface>(new ThemeMainPage()));
	pages.push_back(common::SharedPtr<ThemePageInterface>(new CustomThemesPage()));
	pages.push_back(common::SharedPtr<ThemePageInterface>(new CustomThemeDetailPage()));
	pages.push_back(common::SharedPtr<ThemePageInterface>(new CustomThemeInfoPage()));
	pages.push_back(common::SharedPtr<ThemePageInterface>(new StartScreenPage()));
	pages.push_back(common::SharedPtr<ThemePageInterface>(new StartScreenConfirmPage()));
	pages.push_back(common::SharedPtr<ThemePageInterface>(new HomeScreenPage()));
}

int ThemeSettingsPlugin::GetPageIndex(const char *pageId)
{
	if (sce_paf_strcmp(pageId, "theme_settings") == 0)
		return 0;
	if (sce_paf_strcmp(pageId, "setting_list_custom_themes") == 0)
		return 1;
	if (sce_paf_strcmp(pageId, "setting_list_custom_theme_detail") == 0)
		return 2;
	if (sce_paf_strcmp(pageId, "setting_list_custom_theme_information") == 0)
		return 3;
	if (sce_paf_strcmp(pageId, "setting_list_start_screen") == 0)
		return 4;
	if (sce_paf_strcmp(pageId, "setting_list_start_screen_confirm") == 0)
		return 5;
	if (sce_paf_strcmp(pageId, "setting_list_home_screen") == 0)
		return 6;
	return 0;
}

/* --------------------------------------------------------------------------
 * Plugin Entry Points (0x8110dfb6..0x8110dffb)
 * -------------------------------------------------------------------------- */
void themeSettingsPluginInit(Plugin *plugin)
{
	ThemeSettingsPlugin::Instance()->Init(plugin, 1);
}

void themeSettingsPluginStart(Plugin *plugin)
{
	ThemeSettingsPlugin::Instance()->Start(plugin);
}

void themeSettingsPluginStop(Plugin *plugin)
{
	ThemeSettingsPlugin::Instance()->Stop(plugin);
}

void themeSettingsPluginExit(Plugin *plugin)
{
	ThemeSettingsPlugin::Instance()->Exit(plugin);
	ThemeSettingsPlugin::Release();
}
