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


} /* namespace */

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
