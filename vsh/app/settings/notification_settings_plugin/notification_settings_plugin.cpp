/*
 * SceSettings notification_settings_plugin (0x8105e43a..0x810617c6 CEX/TOOL):
 * Per-application, per-function, and global notification alert settings.
 */
#include "notification_settings_plugin.h"
#include "../common/appinfo_ipc_client.h"

#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include <system/system.h>
#include <thread/thread.h>
#include <ui_manager.h>
#include <data_accessor.h>
#include <common_gui_dialog/common_gui_dialog.h>

extern "C" {
DataAccessor *SceSystemSettingsCore_51A8F9FA(void);
int32_t SceShellUtil_0E7EAD89(int32_t enabled);
int32_t vshIdStorageLookup(uint16_t leaf, uint32_t offset, void *buf, uint32_t len);
}

namespace {

enum {
	NOTIF_RCO_MAIN_PAGE_TITLE_TEXT = 0x857FDA14u,
	NOTIF_RCO_TEX_SPANNER = 0x68ECC7C3u,
	NOTIF_RCO_MSG_NOTIFICATION_ALERT = 0xF2054C58u,
	NOTIF_RCO_MSG_NO_CONTENT = 0x3C307F65u,
	NOTIF_LSDB_KEY_NOTIFICATION = 0x5142196Bu,
	NOTIF_FLAG_DISPLAY = 0x2,
	NOTIF_FLAG_SOUND = 0x4,
	NOTIF_FLAG_PS_BUTTON = 0x8,
	NOTIF_FLAG_MASK = 0xE
};

static const NotificationFuncEntry s_notificationFuncEntries[4] = {
	{ "LAUPDATE",   "msg_update_status_livearea", "tex_update_status_livearea" },
	{ "LOGSTATUS0", "msg_download_status",        "tex_download_status" },
	{ "FRIEND_ST",  "msg_online_status_friends",  "tex_friend_status_and_request" },
	{ "FRIEND_REQ", "msg_friend_requests",        "tex_friend_status_and_request" },
};

static const char *s_notificationPageIds[2] = {
	"notification_settings",
	"notification_settings_status",
};

static const char kNotificationCellSourceTypeName[] = "notification_config_cell_source";
static const char kNotificationVisualizerBaseTypeName[] = "notification_config_visualizer";
static const char kNotificationAppVisualizerTypeName[] = "notification_config_application_visualizer";
static const char kNotificationFuncVisualizerTypeName[] = "notification_config_function_visualizer";
static const char kNotificationMainSwitchVisualizerTypeName[] = "notification_config_main_switch_visualizer";

static inline int32_t getNotificationFuncConfigKey(const char *funcKey)
{
	if (sce_paf_strcmp(funcKey, "LAUPDATE") == 0)
		return 0x100;
	if (sce_paf_strcmp(funcKey, "LOGSTATUS0") == 0)
		return 0x101;
	if (sce_paf_strcmp(funcKey, "BGCPSTATUS") == 0)
		return 0x104;
	if (sce_paf_strcmp(funcKey, "FRIEND_ST") == 0)
		return 0x102;
	if (sce_paf_strcmp(funcKey, "FRIEND_REQ") == 0)
		return 0x103;
	return -1;
}

/* Plugin UIManager callbacks (0x8105e55e..0x8105e754) */

struct NotificationSettingsPluginInterface {
	void (*onPageInit)(const char *pageId, int32_t type, paf::ui::Scene *page);
	void (*onPageActivate)(const char *pageId, int32_t type, paf::ui::Scene *page);
	void (*onPageDeactivate)(const char *pageId, int32_t type, paf::ui::Scene *page);
	int32_t (*onCheckVisible)(const char *elementId, bool *visible);
	int32_t (*onPreCreate)(const char *elementId, Element *element);
	int32_t (*onPostCreate)(const char *elementId, paf::ui::Widget *widget);
	int32_t (*onPress)(const char *elementId, const char *newValue, paf::ui::Widget *widget);
	void *onPostPress;
	void (*onCustomEvent)(SceAppMgrAppEvent *event);
	void *onTerm;
	void *onGetString;
	void *onGetSurface;
};

static void onPluginPageInit(const char *pageId, int32_t type, paf::ui::Scene *page)
{
	AppConfigPageManager *mgr = NotificationSettingsContext::getInstance()->getPageManager();
	mgr->setCurrentPageId(paf::string(pageId));
	AppConfigPageBase *p = mgr->currentPage();
	if (p != NULL)
		p->onPageInit(pageId, type, page);
}

static void onPluginPageActivate(const char *pageId, int32_t type, paf::ui::Scene *page)
{
	AppConfigPageBase *p = NotificationSettingsContext::getInstance()
				       ->getPageManager()
				       ->currentPage();
	if (p != NULL)
		p->onPageActivate(pageId, type, page);
}

static void onPluginPageDeactivate(const char *pageId, int32_t type, paf::ui::Scene *page)
{
	AppConfigPageManager *mgr = NotificationSettingsContext::getInstance()->getPageManager();
	AppConfigPageBase *p = mgr->currentPage();
	if (p != NULL)
		p->onPageDeactivate(pageId, type, page);
}

static int32_t onPluginCheckVisible(const char *elementId, bool *visible)
{
	AppConfigPageBase *p = NotificationSettingsContext::getInstance()
				       ->getPageManager()
				       ->currentPage();
	if (p != NULL)
		return p->onCheckVisible(elementId, visible);
	return 0;
}

static int32_t onPluginPreCreate(const char *elementId, Element *element)
{
	AppConfigPageBase *p = NotificationSettingsContext::getInstance()
				       ->getPageManager()
				       ->currentPage();
	if (p != NULL)
		return p->onPreCreate(elementId, element);
	return 0;
}

static int32_t onPluginPostCreate(const char *elementId, paf::ui::Widget *widget)
{
	AppConfigPageBase *p = NotificationSettingsContext::getInstance()
				       ->getPageManager()
				       ->currentPage();
	if (p != NULL)
		return p->onPostCreate(elementId, widget);
	return 0;
}

static int32_t onPluginPress(const char *elementId, const char *newValue, paf::ui::Widget *widget)
{
	AppConfigPageBase *p = NotificationSettingsContext::getInstance()
				       ->getPageManager()
				       ->currentPage();
	if (p != NULL)
		return p->onPress(elementId, newValue, widget);
	return 0;
}

static void onPluginCustomEvent(SceAppMgrAppEvent *event)
{
	AppConfigPageManager *mgr = NotificationSettingsContext::getInstance()->getPageManager();
	for (int32_t i = 0; i < 2; ++i) {
		AppConfigPageBase *p = mgr->findPage(paf::string(s_notificationPageIds[i]));
		if (p != NULL)
			p->onCustomEvent(event);
	}
}

static NotificationSettingsPluginInterface s_notificationPluginInterface = {
	onPluginPageInit,
	onPluginPageActivate,
	onPluginPageDeactivate,
	onPluginCheckVisible,
	onPluginPreCreate,
	onPluginPostCreate,
	onPluginPress,
	NULL,
	onPluginCustomEvent,
	NULL,
	NULL,
	NULL,
};

} /* namespace */

/* ---- Plugin entrypoints (0x8105e43a, 0x8105e54a) ---- */

void notificationSettingsPluginInit(paf::Plugin *plugin)
{
	NotificationSettingsContext::createInstance();
	AppConfigPageManager *mgr = NotificationSettingsContext::getInstance()->getPageManager();
	mgr->registerPage(paf::string("notification_settings"),
			  new NotificationSettingsPage(plugin));
	mgr->registerPage(paf::string("notification_settings_status"),
			  new NotificationStatusPage(plugin));
	plugin->SetInterface(1, &s_notificationPluginInterface);
}

void notificationSettingsPluginExit(paf::Plugin *plugin)
{
	(void)plugin;
	NotificationSettingsContext::getInstance()->getPageManager()->clear();
	AppConfigContextBase::destroyInstance();
}

/* ---- NotificationSettingsContext (0x8105fd18..0x8105ff34) ---- */

NotificationSettingsContext::NotificationSettingsContext()
	: m_appInfoClient(NULL)
	, m_pageManager(NULL)
	, m_alertEnabled(false)
{
	m_appInfoClient = new AppInfoSClientG();
	m_appInfoClient->Initialize();
	m_pageManager = new AppConfigPageManager();
	loadParentalConfig();
}

NotificationSettingsContext::~NotificationSettingsContext()
{
	if (m_pageManager != NULL)
		delete m_pageManager;
	m_pageManager = NULL;

	if (m_appInfoClient != NULL)
		delete m_appInfoClient;
	m_appInfoClient = NULL;
}

void NotificationSettingsContext::createInstance()
{
	if (s_instance == NULL)
		s_instance = new NotificationSettingsContext();
}

NotificationSettingsContext *NotificationSettingsContext::getInstance()
{
	return static_cast<NotificationSettingsContext *>(s_instance);
}

void NotificationSettingsContext::loadParentalConfig()
{
	AppConfigContextBase::loadParentalConfig();
	DataAccessor *da = SceSystemSettingsCore_51A8F9FA();
	SceInt32 val = 1;
	da->getInt("/CONFIG/SHELL/notification", &val);
	m_alertEnabled = (val != 0);
}

bool NotificationSettingsContext::isAlertEnabled() const
{
	return m_alertEnabled;
}

void NotificationSettingsContext::setAlertEnabled(bool enabled)
{
	m_alertEnabled = enabled;
	DataAccessor *da = SceSystemSettingsCore_51A8F9FA();
	da->setInt("/CONFIG/SHELL/notification", enabled ? 1 : 0);
}

const NotificationFuncEntry *NotificationSettingsContext::getFuncEntry(int32_t index) const
{
	if (index < 0 || index >= 4)
		return NULL;
	return &s_notificationFuncEntries[index];
}

const NotificationFuncEntry *NotificationSettingsContext::findFuncEntry(
	const paf::string &key) const
{
	for (int32_t i = 0; i < 4; ++i) {
		if (key == paf::string(s_notificationFuncEntries[i].key))
			return &s_notificationFuncEntries[i];
	}
	return NULL;
}

/* ---- NotificationSettingsPage (0x8105e80c..0x8105f07e) ---- */

NotificationSettingsPage::NotificationSettingsPage(paf::Plugin *plugin)
	: AppConfigPageBase(plugin)
	, m_fileList(NULL)
	, m_needReload(true)
	, m_focusIndex(-1)
	, m_waitDialogId(-1)
{
}

NotificationSettingsPage::~NotificationSettingsPage()
{
	m_fileList = NULL;
}

void NotificationSettingsPage::onPageInit(const char *pageId, int32_t type, paf::ui::Scene *page)
{
	(void)pageId;
	(void)page;
	if (type == 0) {
		m_fileList = NULL;
		m_needReload = false;
		m_focusIndex = -1;
		m_waitDialogId = -1;
	}
}

void NotificationSettingsPage::onPageActivate(const char *pageId, int32_t type,
					      paf::ui::Scene *page)
{
	(void)pageId;
	(void)page;
	if (type == 0)
		m_focusIndex = 0;
	if (m_needReload)
		startLoadList();
}

void NotificationSettingsPage::onPageDeactivate(const char *pageId, int32_t type,
						paf::ui::Scene *page)
{
	(void)pageId;
	(void)page;
	if (type == 1 && m_fileList != NULL) {
		paf::intrusive_ptr<paf::ui::filelist::SegmentSource> segSrc(
			m_fileList->m_segment_source);
		paf::intrusive_ptr<paf::ui::filelist::CellSource> cellSrc =
			segSrc->GetCellSource(0, 0);
		AppConfigCellSource *appSrc =
			static_cast<AppConfigCellSource *>(cellSrc.get());
		if (appSrc != NULL)
			appSrc->cancelLoad();
		m_fileList = NULL;
		if (m_waitDialogId >= 0) {
			SceCommonGuiDialog_BC311DC0(m_waitDialogId);
			m_waitDialogId = -1;
		}
	}
}

int32_t NotificationSettingsPage::onPostCreate(const char *elementId, paf::ui::Widget *widget)
{
	if (sce_paf_strcmp(elementId, "list") == 0) {
		paf::Plugin::TemplateOpenParam openParam;
		m_plugin->TemplateOpen(widget, paf::IDParam(0x3F187491u), openParam);

		paf::ui::Widget *child = widget->FindChild(paf::IDParam(0x38B62BE4u), 0);
		if (child != NULL && child->IsInherit(paf::ui::FileList::TypeName()))
			m_fileList = static_cast<paf::ui::FileList *>(
				widget->FindChild(paf::IDParam(0x38B62BE4u), 0));
		else
			m_fileList = NULL;

		filelist::BasicSegmentSource *segSrc = new filelist::BasicSegmentSource();
		m_fileList->SetSegmentSource(
			paf::intrusive_ptr<paf::ui::filelist::SegmentSource>(segSrc));

		paf::intrusive_ptr<paf::ui::filelist::CellSource> cellSrc(
			new NotificationCellSource(m_plugin));
		paf::ui::filelist::SegmentListAccessor::OptionParam opt(
			(paf::ui::ListView::LayoutType)0, NULL, false, true);
		segSrc->InsertSegment(0, cellSrc, opt);
	}
	return 0;
}

int32_t NotificationSettingsPage::onPress(const char *elementId, const char *newValue,
					  paf::ui::Widget *widget)
{
	(void)newValue;
	if (sce_paf_strcmp(elementId, "main_switch") == 0 && m_fileList != NULL) {
		if (NotificationSettingsContext::getInstance()->isAlertEnabled())
			SceShellUtil_0E7EAD89(1);
		else
			SceShellUtil_0E7EAD89(0);

		if (m_fileList != NULL) {
			int32_t genNum = m_fileList->GetGeneratedNum();
			for (int32_t i = 0; i < genNum; ++i) {
				paf::ui::listview::ListPos pos = m_fileList->GetGeneratedPos(i);
				paf::ui::ListItem *item =
					m_fileList->GetListItem(pos.m_segment, pos.m_cell);
				if (item != NULL) {
					paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
						paf::ui::filelist::GetVisualizer(item);
					if (vis.get() != NULL) {
						AppConfigVisualizer *appVis =
							static_cast<AppConfigVisualizer *>(vis.get());
						appVis->updateEnabled(true);
					}
				}
			}
		}
	} else if (sce_paf_strcmp(elementId, "item") == 0) {
		if (m_fileList != NULL) {
			paf::ui::ListItem *item = NULL;
			if (widget != NULL && widget->IsInherit(paf::ui::ListItem::TypeName()))
				item = static_cast<paf::ui::ListItem *>(widget);

			AppConfigPageManager *mgr =
				NotificationSettingsContext::getInstance()->getPageManager();
			NotificationStatusPage *statusPage = static_cast<NotificationStatusPage *>(
				mgr->findPage(paf::string("notification_settings_status")));

			paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
				paf::ui::filelist::GetVisualizer(item);
			statusPage->m_selectedVisualizer =
				static_cast<NotificationVisualizerBase *>(vis.get());

			UIManager::open("notification_settings_status.xml", "", 0);
		}
	}
	return 0;
}

void NotificationSettingsPage::onCustomEvent(SceAppMgrAppEvent *event)
{
	if (m_fileList != NULL && event->eventId == 0x10000003u) {
		m_needReload = true;
		startLoadList();
	}
}

void NotificationSettingsPage::showWaitDialog(bool transparent)
{
	if (m_waitDialogId < 0) {
		paf::wstring msg(m_plugin->GetString(paf::IDParam(0x632B6733u)));
		paf::wstring emptyTitle;
		m_waitDialogId = SceCommonGuiDialog_6CE14F66(
			m_plugin, emptyTitle, msg,
			&SceCommonGuiDialog_2A68B4A4, NULL, NULL);
		if (transparent) {
			paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
			SceCommonGuiDialog_206623FF(m_waitDialogId, zero, zero);
		}
	}
}

void NotificationSettingsPage::startLoadList()
{
	if (m_fileList == NULL)
		return;
	if (NotificationSettingsContext::getInstance()->getPageManager()->currentPage() != this)
		return;

	paf::intrusive_ptr<paf::ui::filelist::SegmentSource> segSrc(
		m_fileList->m_segment_source);
	paf::intrusive_ptr<paf::ui::filelist::CellSource> cellSrc =
		segSrc->GetCellSource(0, 0);
	AppConfigCellSource *appSrc =
		static_cast<AppConfigCellSource *>(cellSrc.get());
	if (appSrc != NULL)
		appSrc->startLoad(loadListCallback, this);
	showWaitDialog(true);
}

void NotificationSettingsPage::loadListCallback(int32_t result, void *userdata)
{
	NotificationSettingsPage *self = static_cast<NotificationSettingsPage *>(userdata);
	if (self != NULL)
		self->onLoadListFinished(result);
}

void NotificationSettingsPage::onLoadListFinished(int32_t result)
{
	if (m_waitDialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(m_waitDialogId);
		m_waitDialogId = -1;
	}
	if (m_fileList == NULL)
		return;

	if (result != 0) {
		CommonGuiMessageDialogParam param(result);
		param.messageId = 0xC51AA4A4u;
		SceCommonGuiDialog_20B141F1(&param);
	} else {
		m_needReload = false;
		if (m_focusIndex >= 0) {
			m_fileList->SetFocus(0, m_focusIndex,
					     (paf::ui::ListView::FocusAlignType)0, NULL);
			m_focusIndex = -1;
		}
	}
}

/* ---- NotificationStatusPage (0x8105f07e..0x8105f4cc) ---- */

NotificationStatusPage::NotificationStatusPage(paf::Plugin *plugin)
	: AppConfigPageBase(plugin)
	, m_hasNotificationLamp(false)
	, m_selectedVisualizer()
{
	uint8_t val = 0;
	if (vshIdStorageLookup(0x11C, 0, &val, 1) >= 0) {
		if ((val & 1) != 0)
			m_hasNotificationLamp = true;
	}
}

NotificationStatusPage::~NotificationStatusPage()
{
}

void NotificationStatusPage::onPageInit(const char *pageId, int32_t type, paf::ui::Scene *page)
{
	(void)pageId;
	if (type == 0) {
		NotificationVisualizerBase *vis = m_selectedVisualizer.get();
		paf::ui::Text *text = NULL;
		if (page->FindChild(paf::IDParam(NOTIF_RCO_MAIN_PAGE_TITLE_TEXT), 0) != NULL) {
			paf::ui::Widget *w = page->FindChild(
				paf::IDParam(NOTIF_RCO_MAIN_PAGE_TITLE_TEXT), 0);
			if (w->IsInherit(paf::ui::Text::TypeName())) {
				text = static_cast<paf::ui::Text *>(page->FindChild(
					paf::IDParam(NOTIF_RCO_MAIN_PAGE_TITLE_TEXT), 0));
			}
		}
		if (text != NULL && vis != NULL) {
			paf::wstring title = vis->getTitleText();
			text->SetString(title);
		}
	}
}

void NotificationStatusPage::onPageDeactivate(const char *pageId, int32_t type,
					      paf::ui::Scene *page)
{
	(void)pageId;
	(void)page;
	if (type == 1)
		m_selectedVisualizer = NULL;
}

int32_t NotificationStatusPage::onCheckVisible(const char *elementId, bool *visible)
{
	*visible = true;
	if (sce_paf_strcmp(elementId, "notification_ps_button") == 0)
		*visible = (paf::system::Model::GetType() == 0);
	return 0;
}

int32_t NotificationStatusPage::onPreCreate(const char *elementId, Element *element)
{
	if (m_selectedVisualizer.get() == NULL)
		return 0;

	if (sce_paf_strcmp(elementId, "notification_display") == 0) {
		bool on = m_selectedVisualizer->getFlag(0);
		SceAppSettings_5FD4997E(element, "default_value", on ? "1" : "0");
	} else if (sce_paf_strcmp(elementId, "notification_ps_button") == 0) {
		bool on = m_selectedVisualizer->getFlag(1);
		SceAppSettings_5FD4997E(element, "default_value", on ? "1" : "0");
		if (m_hasNotificationLamp)
			SceAppSettings_5FD4997E(element, "title", "msg_light_up_notification_lamp");
	} else if (sce_paf_strcmp(elementId, "notification_sound") == 0) {
		bool on = m_selectedVisualizer->getFlag(2);
		SceAppSettings_5FD4997E(element, "default_value", on ? "1" : "0");
	}
	return 0;
}

int32_t NotificationStatusPage::onPress(const char *elementId, const char *newValue,
					paf::ui::Widget *widget)
{
	(void)widget;
	if (m_selectedVisualizer.get() == NULL)
		return 0;

	bool enabled = (sce_paf_strcmp(newValue, "1") == 0);
	if (sce_paf_strcmp(elementId, "notification_display") == 0)
		m_selectedVisualizer->setFlag(0, enabled);
	else if (sce_paf_strcmp(elementId, "notification_ps_button") == 0)
		m_selectedVisualizer->setFlag(1, enabled);
	else if (sce_paf_strcmp(elementId, "notification_sound") == 0)
		m_selectedVisualizer->setFlag(2, enabled);
	return 0;
}

/* ---- NotificationVisualizerFactory (0x8105f4cc..0x8105f77c) ---- */

static bool isFuncTitleId(const paf::string &titleId)
{
	return titleId.find("@Func@") == 0;
}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> NotificationVisualizerFactory::createVisualizer(
	paf::ui::Widget *parent, paf::string titleId)
{
	if (sce_paf_strcmp(titleId.c_str(), "@Main@") == 0) {
		return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(
			new NotificationMainSwitchVisualizer(parent, m_plugin, titleId));
	}
	if (isFuncTitleId(titleId)) {
		int32_t idx = sce_paf_atoi(titleId.c_str() + 6);
		const NotificationFuncEntry *entry =
			NotificationSettingsContext::getInstance()->getFuncEntry(idx);
		if (entry != NULL) {
			return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(
				new NotificationFuncVisualizer(parent, m_plugin,
							       paf::string(entry->key)));
		}
	}
	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(
		new NotificationAppVisualizer(parent, m_plugin, titleId));
}

paf::math::v4 NotificationVisualizerFactory::getVisualSize()
{
	return paf::math::v4(80.0f, 80.0f, 0.0f, 0.0f);
}

/* ---- NotificationCellSource & NotificationLoadListJob (0x8105f77c..0x8105fd18) ---- */

const char *NotificationCellSource::TypeName()
{
	return kNotificationCellSourceTypeName;
}

NotificationCellSource::NotificationCellSource(paf::Plugin *plugin)
	: AppConfigCellSource(paf::common::SharedPtr<AppConfigVisualizerFactory>(
		new NotificationVisualizerFactory(plugin)))
{
}

NotificationCellSource::~NotificationCellSource()
{
}

bool NotificationCellSource::IsInherit(const char *type) const
{
	if (type == kNotificationCellSourceTypeName)
		return true;
	return AppConfigCellSource::IsInherit(type);
}

const char *NotificationCellSource::GetTypeName() const
{
	return kNotificationCellSourceTypeName;
}

void NotificationCellSource::startLoad(AppConfigLoadListCallback cb, void *userdata)
{
	NotificationSettingsContext::getInstance()->loadParentalConfig();
	AppConfigCellSource::startLoad(cb, userdata);
}

AppConfigLoadListJob *NotificationCellSource::createLoadListJob()
{
	return new NotificationLoadListJob(this);
}

int32_t NotificationLoadListJob::Run()
{
	paf::vector<paf::string> titles;
	AppInfoSClientG client;
	if (client.Initialize() == 0) {
		LsdbQueryCondition cond;
		cond.key = NOTIF_LSDB_KEY_NOTIFICATION;
		cond.op = LSDB_QUERY_OP_BITS;
		LsdbValue val;
		val.type = LSDB_VALUE_INTEGER;
		val.integer = 1;
		cond.values.push_back(val);
		cond.mask = 1;
		cond.next = NULL;

		client.FindTitles(&cond, &titles, 0);
	}

	m_titleIds.clear();
	m_titleIds.push_back(paf::string("@Main@"));

	for (int32_t i = 0; i < 4; ++i) {
		char buf[16];
		sce_paf_snprintf(buf, sizeof(buf), "@Func@%d", i);
		m_titleIds.push_back(paf::string(buf));
	}

	for (paf::vector<paf::string>::iterator it = titles.begin(); it != titles.end(); ++it)
		m_titleIds.push_back(*it);

	paf::thread::Sleep(200);
	return 0;
}

/* ---- NotificationVisualizerBase (0x8105ff34..0x81060248) ---- */

const char *NotificationVisualizerBase::TypeName()
{
	return kNotificationVisualizerBaseTypeName;
}

NotificationVisualizerBase::NotificationVisualizerBase(paf::ui::Widget *parent,
						       paf::Plugin *plugin,
						       paf::string titleId)
	: AppConfigVisualizer(parent, plugin, titleId)
{
}

bool NotificationVisualizerBase::IsInherit(const char *type) const
{
	if (type == kNotificationVisualizerBaseTypeName)
		return true;
	return AppConfigVisualizer::IsInherit(type);
}

const char *NotificationVisualizerBase::GetTypeName() const
{
	return kNotificationVisualizerBaseTypeName;
}

void NotificationVisualizerBase::updateEnabled(bool animate)
{
	bool enabled = NotificationSettingsContext::getInstance()->isAlertEnabled();
	if (m_restricted)
		enabled = false;
	applyEnabledState(enabled, animate);
}

bool NotificationVisualizerBase::getFlag(int32_t flagIndex) const
{
	if (flagIndex == 0)
		return (m_value & NOTIF_FLAG_DISPLAY) != 0;
	if (flagIndex == 1)
		return (m_value & NOTIF_FLAG_PS_BUTTON) != 0;
	if (flagIndex == 2)
		return (m_value & NOTIF_FLAG_SOUND) != 0;
	return false;
}

void NotificationVisualizerBase::setFlag(int32_t flagIndex, bool enabled)
{
	if (flagIndex == 0) {
		if (enabled)
			m_value |= NOTIF_FLAG_DISPLAY;
		else
			m_value &= ~NOTIF_FLAG_DISPLAY;
	} else if (flagIndex == 1) {
		if (enabled)
			m_value |= NOTIF_FLAG_PS_BUTTON;
		else
			m_value &= ~NOTIF_FLAG_PS_BUTTON;
	} else if (flagIndex == 2) {
		if (enabled)
			m_value |= NOTIF_FLAG_SOUND;
		else
			m_value &= ~NOTIF_FLAG_SOUND;
	}
	enqueueSave();
}

void NotificationVisualizerBase::applyEnabledState(bool enabled, bool animate)
{
	setWidgetsEnabled(enabled, animate);
}

void NotificationVisualizerBase::onButtonPressed()
{
	AppConfigPageBase *page = NotificationSettingsContext::getInstance()
					  ->getPageManager()
					  ->findPage(paf::string("notification_settings"));
	if (page != NULL)
		page->onPress("item", "", GetListItem());
}

/* ---- NotificationAppVisualizer & Jobs (0x81060248..0x81060c50) ---- */

const char *NotificationAppVisualizer::TypeName()
{
	return kNotificationAppVisualizerTypeName;
}

NotificationAppVisualizer::NotificationAppVisualizer(paf::ui::Widget *parent,
						     paf::Plugin *plugin,
						     paf::string titleId)
	: NotificationVisualizerBase(parent, plugin, titleId)
{
	CreateOrPopCacheItem((SceUInt32)kNotificationAppVisualizerTypeName, m_parentWidget,
			     paf::IDParam(0xE80C8623u), paf::IDParam(0x63678FEEu));
}

bool NotificationAppVisualizer::IsInherit(const char *type) const
{
	if (type == kNotificationAppVisualizerTypeName)
		return true;
	return NotificationVisualizerBase::IsInherit(type);
}

const char *NotificationAppVisualizer::GetTypeName() const
{
	return kNotificationAppVisualizerTypeName;
}

void NotificationAppVisualizer::Start()
{
	m_restricted = true;
	ensureAppIconSimple(80.0f);
	paf::ui::AppIconSimple *icon = getAppIconSimple();
	paf::intrusive_ptr<paf::graph::Surface> surf =
		m_plugin->GetTexture(paf::IDParam(0x1DDD0E08u));
	static_cast<paf::ui::Widget *>(icon)->SetTexture(surf);

	initTitle(398.0f);
	bindButton();
	enqueueInfoLoad();
	AppConfigVisualizer::Start();
}

void NotificationAppVisualizer::Stop()
{
	cancelIconLoad();
	cancelInfoLoad();
	cleanupCommon();
	AppConfigVisualizer::Stop();
}

void NotificationAppVisualizer::onInfoLoaded(int32_t result, const AppConfigItemData &data)
{
	if (result == 0) {
		m_restricted = data.restricted;
		m_value = data.value;
		setTitleText(data.titleName);
		if (m_restricted) {
			paf::ui::AppIconSimple *icon = getAppIconSimple();
			paf::intrusive_ptr<paf::graph::Surface> surf =
				m_plugin->GetTexture(paf::IDParam(0x6F57E251u));
			static_cast<paf::ui::Widget *>(icon)->SetTexture(surf);
		} else if (!data.iconPath.empty()) {
			enqueueIconLoad(data.iconPath);
		}
	}
	AppConfigVisualizer::onInfoLoaded(result, data);
}

AppConfigInfoLoadJob *NotificationAppVisualizer::createInfoLoadJob()
{
	return new NotificationAppInfoLoadJob(this, m_titleId);
}

AppConfigSaveJob *NotificationAppVisualizer::createSaveJob()
{
	return new NotificationAppSaveJob(this, m_titleId, m_value);
}

int32_t NotificationAppInfoLoadJob::Run()
{
	paf::string titleId = m_data.titleId;
	AppInfoSClientG client;
	client.Initialize();

	LsdbIconPtr icon(new LsdbIcon());
	LsdbValue val;

	int32_t err = client.FindTitleIcon(&titleId, &icon, false);
	if (err != 0)
		return err;

	err = client.GetAppInfoValue(&titleId, NOTIF_LSDB_KEY_NOTIFICATION, &val);
	if (err != 0)
		return err;

	paf::wstring titleName;
	paf::common::Utf8ToUtf16(icon->title, &titleName);
	m_data.titleName = titleName;
	m_data.iconPath = icon->iconPath;
	m_data.value = (val.type == LSDB_VALUE_INTEGER ? static_cast<int32_t>(val.integer) : 0) &
		       NOTIF_FLAG_MASK;
	m_data.restricted = NotificationSettingsContext::getInstance()->isParentalRestricted(
		titleId, icon->parentalLockLv);
	return 0;
}

int32_t NotificationAppSaveJob::Run()
{
	LsdbValue val;
	val.type = LSDB_VALUE_INTEGER;
	val.integer = static_cast<uint32_t>(m_data.value);
	return appInfoIpcSetAppInfoValue(&m_data.titleId, NOTIF_LSDB_KEY_NOTIFICATION,
					 &val, NOTIF_FLAG_MASK);
}

/* ---- NotificationFuncVisualizer & Jobs (0x81060c50..0x81061322) ---- */

const char *NotificationFuncVisualizer::TypeName()
{
	return kNotificationFuncVisualizerTypeName;
}

NotificationFuncVisualizer::NotificationFuncVisualizer(paf::ui::Widget *parent,
						       paf::Plugin *plugin,
						       paf::string funcKey)
	: NotificationVisualizerBase(parent, plugin, funcKey)
{
	CreateOrPopCacheItem((SceUInt32)kNotificationFuncVisualizerTypeName, m_parentWidget,
			     paf::IDParam(0xE80C8623u), paf::IDParam(0x63678FEEu));
}

bool NotificationFuncVisualizer::IsInherit(const char *type) const
{
	if (type == kNotificationFuncVisualizerTypeName)
		return true;
	return NotificationVisualizerBase::IsInherit(type);
}

const char *NotificationFuncVisualizer::GetTypeName() const
{
	return kNotificationFuncVisualizerTypeName;
}

void NotificationFuncVisualizer::Start()
{
	ensureAppIconSimple(80.0f);
	paf::ui::AppIconSimple *icon = getAppIconSimple();
	if (icon != NULL) {
		icon->SetAppearance(2);
		icon->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0, NULL, NULL);
	}

	initTitle(542.0f);
	bindButton();
	enqueueInfoLoad();
	AppConfigVisualizer::Start();
}

void NotificationFuncVisualizer::Stop()
{
	cancelIconLoad();
	cancelInfoLoad();
	cleanupCommon();
	AppConfigVisualizer::Stop();
}

void NotificationFuncVisualizer::onInfoLoaded(int32_t result, const AppConfigItemData &data)
{
	AppConfigVisualizer::onInfoLoaded(result, data);
	if (result == 0) {
		setTitleText(data.titleName);
		paf::ui::AppIconSimple *icon = getAppIconSimple();
		if (icon != NULL) {
			paf::IDParam texId(data.iconPath.c_str());
			paf::intrusive_ptr<paf::graph::Surface> surf =
				m_plugin->GetTexture(texId);
			static_cast<paf::ui::Widget *>(icon)->SetTexture(surf);
			icon->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0, NULL, NULL);
		}
		updateEnabled(false);
	}
}

AppConfigInfoLoadJob *NotificationFuncVisualizer::createInfoLoadJob()
{
	return new NotificationFuncInfoLoadJob(this, m_plugin, m_titleId);
}

AppConfigSaveJob *NotificationFuncVisualizer::createSaveJob()
{
	return new NotificationFuncSaveJob(this, m_titleId, m_value);
}

int32_t NotificationFuncInfoLoadJob::Run()
{
	paf::string key = m_data.titleId;
	const NotificationFuncEntry *entry =
		NotificationSettingsContext::getInstance()->findFuncEntry(key);
	if (entry != NULL) {
		paf::IDParam titleId(entry->titleMsgId);
		const wchar_t *str = m_plugin->GetString(titleId);
		if (str != NULL)
			m_data.titleName = str;
		m_data.iconPath = entry->iconTexId;
	}

	AppInfoSClientG client;
	if (client.Initialize() == 0) {
		int32_t cfgKey = getNotificationFuncConfigKey(key.c_str());
		SceInt64 val = client.GetConfigInt64(cfgKey, NOTIF_FLAG_MASK);
		m_data.value = static_cast<int32_t>(val) & NOTIF_FLAG_MASK;
	}
	m_data.restricted = false;
	return 0;
}

int32_t NotificationFuncSaveJob::Run()
{
	int32_t cfgKey = getNotificationFuncConfigKey(m_data.titleId.c_str());
	if (cfgKey < 0)
		return 0;
	return appInfoIpcUpdateConfigBits(cfgKey, static_cast<uint32_t>(m_data.value),
					  NOTIF_FLAG_MASK);
}

/* ---- NotificationMainSwitchVisualizer (0x81061322..0x810617c6) ---- */

const char *NotificationMainSwitchVisualizer::TypeName()
{
	return kNotificationMainSwitchVisualizerTypeName;
}

NotificationMainSwitchVisualizer::NotificationMainSwitchVisualizer(paf::ui::Widget *parent,
								   paf::Plugin *plugin,
								   paf::string titleId)
	: AppConfigVisualizer(parent, plugin, titleId)
{
	CreateOrPopCacheItem((SceUInt32)kNotificationMainSwitchVisualizerTypeName, m_parentWidget,
			     paf::IDParam(0xAF37FB60u), paf::IDParam(0x63678FEEu));
}

bool NotificationMainSwitchVisualizer::IsInherit(const char *type) const
{
	if (type == kNotificationMainSwitchVisualizerTypeName)
		return true;
	return AppConfigVisualizer::IsInherit(type);
}

const char *NotificationMainSwitchVisualizer::GetTypeName() const
{
	return kNotificationMainSwitchVisualizerTypeName;
}

void NotificationMainSwitchVisualizer::Start()
{
	paf::ui::Plane *iconPlane = findIconPlane();
	iconPlane->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0, NULL, NULL);
	paf::math::v4 white(1.0f, 1.0f, 1.0f, 1.0f);
	iconPlane->SetColor(white, NULL, 0x10001, 0, 0, NULL, NULL);

	paf::Plugin *mainPlugin = paf::Plugin::Find("system_settings_main");
	paf::IDParam spannerId(NOTIF_RCO_TEX_SPANNER);
	paf::intrusive_ptr<paf::graph::Surface> surf = mainPlugin->GetTexture(spannerId);
	static_cast<paf::ui::Widget *>(iconPlane)->SetTexture(surf);

	initTitle(462.0f);
	paf::IDParam msgId(NOTIF_RCO_MSG_NOTIFICATION_ALERT);
	paf::wstring title(m_plugin->GetString(msgId));
	setTitleText(title);

	bindCheckBox();
	paf::ui::CheckBox *cb = findCheckBox();
	bool enabled = NotificationSettingsContext::getInstance()->isAlertEnabled();
	cb->SetCheck(enabled, 0.0f, false);

	AppConfigVisualizer::Start();
}

void NotificationMainSwitchVisualizer::Stop()
{
	cleanupCommon();
	DetachListItem();
	AppConfigVisualizer::Stop();
}

void NotificationMainSwitchVisualizer::onCheckBoxChanged(bool checked)
{
	NotificationSettingsContext::getInstance()->setAlertEnabled(checked);
	AppConfigPageBase *page = NotificationSettingsContext::getInstance()
					  ->getPageManager()
					  ->findPage(paf::string("notification_settings"));
	if (page != NULL)
		page->onPress("main_switch", "", GetListItem());
}
