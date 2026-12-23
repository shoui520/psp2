/*
 * SceSettings console_info_plugin Auto-Start Settings & TriggerUtil API
 * (0x81031cce..0x810339c0, 0x81037b2c..0x81038b4c, 0x8118213a..0x81182450 CEX):
 * TriggerUtil settings API, background job queue wrapper, parental level lookup,
 * LoadTriggerItemThread / SetAutoStartAvailableThread jobs, and AutoStartSettings UI.
 */
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <common/char_encoding.h>
#include <common/encoded_string.h>
#include <common/shared_ptr.h>
#include <job/job.h>
#include <thread/mutex.h>
#include <plugin.h>
#include <widget/core/widget.h>
#include <widget/core/focus.h>
#include <widget/w_scene.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include <widget/w_check_box.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_appicon_simple.h>
#include <element_types.h>
#include <data_accessor/data_accessor.h>
#include <ui_manager/ui_manager.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include <appinfo_sclient_g.h>
#include "../common/view_icon_job.h"
#include "console_info_plugin.h"

using namespace paf;

PAF_VECTOR_NOINLINE_PUSH_BACK(TriggerAppItem, paf::allocator<TriggerAppItem>)
PAF_VECTOR_NOINLINE_PUSH_BACK(ParentalAppEntry, paf::allocator<ParentalAppEntry>)

extern "C" {
int32_t sceSysmoduleLoadModuleInternal(uint32_t id);
int32_t sceSysmoduleUnloadModuleInternal(uint32_t id);
int32_t sceTriggerUtilGetRegisteredUserTitleIdList(char *buf, uint32_t *count);
int32_t sceTriggerUtilGetRegisteredSystemTitleIdList(char *buf, uint32_t *count);
int32_t sceTriggerUtilGetUserAppInfo(const char *titleId, int32_t language, void *outInfo, int32_t opt);
int32_t sceTriggerUtilGetSystemAppInfo(const char *titleId, int32_t language, void *outInfo, int32_t opt);
int32_t SceTriggerUtil_257BA954(const char *titleId, uint8_t available);
}

/* 0x8118213a */
SceInt32 loadParentalLevels(vector<ParentalAppEntry> *outList,
			    const vector<string> &titleIds)
{
	AppInfoSClientG client;
	SceInt32 ret = client.Initialize();
	if (ret != 0)
		return ret;

	for (unsigned int i = 0; i < titleIds.size(); ++i) {
		common::SharedPtr<LsdbIcon> icon(new LsdbIcon());
		client.FindTitleIcon(&titleIds[i], &icon, 0);
		ParentalAppEntry entry;
		entry.parentalLevel = (icon.get() != NULL) ? icon->parentalLockLv : 0;
		entry.titleId = titleIds[i];
		outList->push_back(entry);
	}
	return 0;
}

/* 0x811822f8 */
bool isAppRestrictedByParental(const vector<ParentalAppEntry> *list,
			       unsigned int index)
{
	string browserId("NPXS10003");
	if (sce_paf_strcmp((*list)[index].titleId.c_str(), browserId.c_str()) == 0) {
		DataAccessor *accessor = SceSystemSettingsCore_51A8F9FA();
		int browserCtrl = 0;
		if (accessor->getInt("/CONFIG/SECURITY/PARENTAL/browser_start_control",
				     &browserCtrl) == 0 &&
		    browserCtrl != 0)
			return true;
	}

	DataAccessor *accessor = SceSystemSettingsCore_51A8F9FA();
	int contentCtrl = 0;
	int level = 0;
	if (accessor->getInt("/CONFIG/SECURITY/PARENTAL/content_start_control",
			     &contentCtrl) == 0)
		level = contentCtrl;

	if (level != 0) {
		int appLevel = 0;
		if (list->size() > index)
			appLevel = (*list)[index].parentalLevel;
		if (level < appLevel)
			return true;
	}
	return false;
}

/* 0x81182450 */
ConsoleInfoJobQueue::ConsoleInfoJobQueue(const char *name, SceInt32 priority)
{
	if (name == NULL)
		return;
	job::JobQueue::Option opt;
	opt.priority = priority;
	opt.stackSize = 0x4000;
	opt.numThreads = 1;
	m_queue = common::SharedPtr<job::JobQueue>(new job::JobQueue(name, &opt));
}

ConsoleInfoJobQueue::~ConsoleInfoJobQueue()
{
}

namespace {

struct TriggerUtilUserAppInfoBuf {
	wchar_t title[52];
	char iconPath[1024];
	SceUInt8 available;
	SceUInt8 pad;
};

struct TriggerUtilSystemAppInfoBuf {
	wchar_t title[256];
	char iconPath[1024];
	SceUInt8 available;
	SceUInt8 pad;
};

/* 0x8127fe08 */
class LoadTriggerItemJob : public job::JobItem {
public:
	explicit LoadTriggerItemJob(TriggerUtilSettingsApi *api)
		: job::JobItem("LoadTriggerItemThread", NULL),
		  m_api(api)
	{
		m_items.clear();
	}

	/* 0x81038382 / 0x810383a6 */
	virtual ~LoadTriggerItemJob() {}

	/* 0x810383ce */
	__attribute__((noinline)) SceInt32 updateParentalFlags()
	{
		vector<string> titleIds;
		for (unsigned int i = 0; i < m_items.size(); ++i)
			titleIds.push_back(m_items[i].titleId);

		if (!titleIds.empty()) {
			vector<ParentalAppEntry> levels;
			SceInt32 ret = loadParentalLevels(&levels, titleIds);
			if (ret != 0)
				return ret;

			for (unsigned int i = 0; i < titleIds.size(); ++i)
				m_items[i].restricted = isAppRestrictedByParental(&levels, i);
		}
		return 0;
	}

	/* 0x810385fa */
	__attribute__((noinline)) SceInt32 loadUserApps(SceInt32 language)
	{
		char titleIds[100][10];
		sce_paf_memset(titleIds, 0, sizeof(titleIds));
		SceUInt32 count = 0;

		m_api->m_mutex->Lock();
		sceTriggerUtilGetRegisteredUserTitleIdList(titleIds[0], &count);
		m_api->m_mutex->Unlock();

		for (SceUInt32 i = 0; i < count; ++i) {
			if (IsCanceled())
				return 2;

			TriggerUtilUserAppInfoBuf info;
			sce_paf_memset(&info, 0, sizeof(info));
			m_api->m_mutex->Lock();
			SceInt32 ret = sceTriggerUtilGetUserAppInfo(titleIds[i], language, &info, 0);
			m_api->m_mutex->Unlock();
			if (ret != 0)
				return ret;
			if (IsCanceled())
				return 2;

			TriggerAppItem item;
			item.index = (SceInt32)i;
			item.titleId = titleIds[i];
			item.title = info.title;
			item.iconPath = info.iconPath;
			item.enabled = (info.available != 0);
			m_items.push_back(item);
		}
		return 0;
	}

	/* 0x810387c6 */
	__attribute__((noinline)) SceInt32 loadSystemApps(SceInt32 language)
	{
		char titleIds[32][10];
		sce_paf_memset(titleIds, 0, sizeof(titleIds));
		SceUInt32 count = 0;

		m_api->m_mutex->Lock();
		sceTriggerUtilGetRegisteredSystemTitleIdList(titleIds[0], &count);
		m_api->m_mutex->Unlock();

		for (SceUInt32 i = 0; i < count; ++i) {
			if (IsCanceled())
				return 2;

			TriggerUtilSystemAppInfoBuf info;
			sce_paf_memset(&info, 0, sizeof(info));
			m_api->m_mutex->Lock();
			SceInt32 ret = sceTriggerUtilGetSystemAppInfo(titleIds[i], language, &info, 0);
			m_api->m_mutex->Unlock();
			if (ret != 0)
				return ret;
			if (IsCanceled())
				return 2;

			TriggerAppItem item;
			item.index = (SceInt32)i;
			item.titleId = titleIds[i];
			item.title = info.title;
			item.iconPath = info.iconPath;
			item.enabled = (info.available != 0);
			m_items.push_back(item);
		}
		return 0;
	}

	/* 0x81038990 */
	virtual SceInt32 Run()
	{
		if (IsCanceled())
			return 2;

		SceInt32 language = 0;
		DataAccessor *accessor = SceSystemSettingsCore_51A8F9FA();
		SceInt32 ret = accessor->getInt("/CONFIG/SYSTEM/language", &language);
		if (ret != 0)
			return ret;

		if (IsCanceled())
			return 2;
		ret = loadSystemApps(language);
		if (ret != 0)
			return ret;

		if (IsCanceled())
			return 2;
		ret = loadUserApps(language);
		if (ret != 0)
			return ret;

		if (IsCanceled())
			return 2;
		ret = updateParentalFlags();
		if (ret != 0)
			return ret;

		return 0;
	}

	/* 0x81038a32 */
	virtual void Finish(SceInt32 result)
	{
		if (!IsCanceled())
			m_api->onLoadFinished(result, m_items);
	}

	vector<TriggerAppItem> m_items;
	void *m_pad;
	TriggerUtilSettingsApi *m_api;
};

/* 0x8127fe24 */
class SetAutoStartAvailableJob : public job::JobItem {
public:
	SetAutoStartAvailableJob(TriggerUtilSettingsApi *api, SceInt32 index,
				 string titleId, bool available)
		: job::JobItem("SetAutoStartAvailableThread", NULL),
		  m_api(api),
		  m_index(index),
		  m_titleId(titleId),
		  m_available(available)
	{
	}

	/* 0x81038a50 / 0x81038a84 */
	virtual ~SetAutoStartAvailableJob() {}

	/* 0x81038abc */
	virtual SceInt32 Run()
	{
		string titleId = m_titleId;
		SceUInt8 avail = m_available ? 1 : 0;
		m_api->m_mutex->Lock();
		SceInt32 ret = SceTriggerUtil_257BA954(titleId.c_str(), avail);
		m_api->m_mutex->Unlock();
		return ret;
	}

	/* 0x81038b24 */
	virtual void Finish(SceInt32 result)
	{
		if (!IsCanceled() && result == 0)
			m_api->m_items[m_index].enabled = m_available;
	}

	TriggerUtilSettingsApi *m_api;
	SceInt32 m_index;
	string m_titleId;
	bool m_available;
};

template <typename T>
static inline T *findChildAs(ui::Widget *parent, const char *idName)
{
	return (parent->FindChild(IDParam(idName), 0) != NULL &&
		parent->FindChild(IDParam(idName), 0)->IsInherit(T::TypeName()))
		? (T *)parent->FindChild(IDParam(idName), 0)
		: NULL;
}

template <typename T>
static inline T *findChildAs(ui::Widget *parent, SceUInt32 idHash)
{
	return (parent->FindChild(IDParam("", idHash), 0) != NULL &&
		parent->FindChild(IDParam("", idHash), 0)->IsInherit(T::TypeName()))
		? (T *)parent->FindChild(IDParam("", idHash), 0)
		: NULL;
}

} /* anonymous namespace */

/* 0x81037b2c */
TriggerUtilSettingsApi::TriggerUtilSettingsApi()
	: m_pad(NULL),
	  m_listener(NULL),
	  m_mutex(NULL)
{
	m_mutex = new thread::Mutex("SceTriggerUtilSettingsApiMutex", 0);
}

/* 0x81037b64 */
TriggerUtilSettingsApi::~TriggerUtilSettingsApi()
{
	if (m_mutex != NULL) {
		delete m_mutex;
		m_mutex = NULL;
	}
}

/* 0x81037c26 */
SceInt32 TriggerUtilSettingsApi::initialize()
{
	sceSysmoduleLoadModuleInternal(0x20u);
	if (m_jobQueue.get() != NULL)
		return 0;
	m_jobQueue = common::SharedPtr<ConsoleInfoJobQueue>(
		new ConsoleInfoJobQueue("SceAutoStartSettingsJobQueue", 0x10000100));
	return 0;
}

/* 0x81037d5e */
SceInt32 TriggerUtilSettingsApi::terminate()
{
	m_jobQueue.reset();
	sceSysmoduleUnloadModuleInternal(0x20u);
	return 0;
}

/* 0x81037dc8 */
SceInt32 TriggerUtilSettingsApi::startLoad(AutoStartSettingsListener *listener)
{
	m_listener = listener;
	common::SharedPtr<job::JobItem> job(new LoadTriggerItemJob(this));
	m_jobQueue->getQueue()->Enqueue(job);
	m_loadJob = job;
	return 0;
}

/* 0x81037f38 */
SceInt32 TriggerUtilSettingsApi::clearItems()
{
	m_items.clear();
	return 0;
}

/* 0x81037f42 */
bool TriggerUtilSettingsApi::cancelLoad()
{
	m_listener = NULL;
	if (m_loadJob.get() == NULL)
		return false;
	m_loadJob->Cancel();
	m_loadJob.reset();
	return true;
}

/* 0x81037fb4 */
SceInt32 TriggerUtilSettingsApi::cancelAll()
{
	m_jobQueue->getQueue()->CancelAllItems();
	m_listener = NULL;
	m_loadJob.reset();
	return 0;
}

/* 0x8103801e */
const TriggerAppItem &TriggerUtilSettingsApi::getItem(SceUInt32 index)
{
	if (index < m_items.size())
		return m_items[index];

	static TriggerAppItem s_emptyItem;
	sce_paf_memset(&s_emptyItem, 0, sizeof(s_emptyItem));
	return s_emptyItem;
}

/* 0x810380c6 */
void TriggerUtilSettingsApi::setAutoStartAvailable(const string &titleId, bool available)
{
	int foundIdx = -1;
	for (unsigned int i = 0; i < m_items.size(); ++i) {
		if (sce_paf_strcmp(m_items[i].titleId.c_str(), titleId.c_str()) == 0) {
			foundIdx = (int)i;
			break;
		}
	}
	if (foundIdx < 0)
		return;

	AutoStartSettingsListener *savedListener = m_listener;
	bool wasLoading = cancelLoad();
	common::SharedPtr<job::JobItem> job(
		new SetAutoStartAvailableJob(this, foundIdx, titleId, available));
	m_jobQueue->getQueue()->Enqueue(job);
	if (wasLoading)
		startLoad(savedListener);
}

/* 0x8103826a */
bool TriggerUtilSettingsApi::mergeItems(const vector<TriggerAppItem> &newItems)
{
	if (m_items.size() == newItems.size()) {
		bool same = true;
		for (unsigned int i = 0; i < newItems.size(); ++i) {
			if (sce_paf_strcmp(m_items[i].titleId.c_str(), newItems[i].titleId.c_str()) != 0 ||
			    m_items[i].enabled != newItems[i].enabled ||
			    m_items[i].restricted != newItems[i].restricted) {
				same = false;
				break;
			}
		}
		if (same)
			return false;
	}

	m_items.clear();
	for (unsigned int i = 0; i < newItems.size(); ++i)
		m_items.push_back(newItems[i]);
	return true;
}

/* 0x81038300 */
void TriggerUtilSettingsApi::onLoadFinished(SceInt32 result,
					    const vector<TriggerAppItem> &newItems)
{
	bool changed = false;
	if (result == 0)
		changed = mergeItems(newItems);
	if (m_listener != NULL)
		m_listener->onTriggerUtilEvent(result, changed);
	m_loadJob.reset();
}

/* 0x81031cce */
AutoStartSettings::AutoStartSettings()
	: m_loaded(false)
{
	m_focusedItemId.clear();
	m_itemIds.clear();
}

/* 0x81031d62 */
AutoStartSettings::~AutoStartSettings()
{
}

/* 0x81031ebc */
void AutoStartSettings::onPluginInit(Plugin *plugin)
{
	(void)plugin;
	if (m_api.get() == NULL) {
		m_api = common::SharedPtr<TriggerUtilSettingsApi>(new TriggerUtilSettingsApi());
		m_api->initialize();
	}
	if (m_uiJobQueue.get() == NULL) {
		m_uiJobQueue = common::SharedPtr<ConsoleInfoJobQueue>(
			new ConsoleInfoJobQueue("SceAutoStartSettingsUiJobQueue", 0x10000100));
	}
}

/* 0x81031eac */
void AutoStartSettings::onPluginStart(Plugin *plugin)
{
	(void)plugin;
}

void AutoStartSettings::onPluginStop(Plugin *plugin)
{
	(void)plugin;
}

/* 0x8103210a */
void AutoStartSettings::onPluginExit(Plugin *plugin)
{
	(void)plugin;
	m_uiJobQueue.reset();
	if (m_api.get() != NULL) {
		m_api->terminate();
		m_api.reset();
	}
}

/* 0x810321c6 */
void AutoStartSettings::onPageActivate()
{
	m_loaded = true;
	m_focusedItemId.clear();
	m_itemIds.clear();
	m_api->clearItems();
	m_api->startLoad(this);
}

/* 0x8103223e */
void AutoStartSettings::clearUiItems()
{
	m_uiJobQueue->getQueue()->CancelAllItems();
	for (unsigned int i = 0; i < m_itemIds.size(); ++i)
		UIManager::removeElement(m_itemIds[i].c_str());
	m_itemIds.clear();
}

/* 0x810322c0 */
SceInt32 AutoStartSettings::onPageDeactivate()
{
	clearUiItems();
	m_api->cancelAll();
	m_api->clearItems();
	m_loaded = false;
	return 0;
}

/* 0x810322da */
SceInt32 AutoStartSettings::onPostCreate(const char *elementId, ui::Widget *widget)
{
	if (sce_paf_strncmp(elementId, "id_auto_start_app_", sce_paf_strlen("id_auto_start_app_")) == 0) {
		ui::Widget *iconHolder = widget->FindChild(IDParam("", 0x202F570Cu), 0);
		intrusive_ptr<graph::Surface> tex;
		iconHolder->GetTexture(tex);
		math::v4 zeroColor(0.0f, 0.0f, 0.0f, 0.0f);
		iconHolder->SetColor(zeroColor, NULL, 0x10001, 0, 0.0f, NULL, NULL);

		Plugin::Find("console_info_plugin");
		ui::AppIconSimple *appIcon = new ui::AppIconSimple(iconHolder, NULL);
		appIcon->SetTexture(tex, 0, 0);
		appIcon->SetSize(*iconHolder->GetSize(0), NULL, 0x10004, 0, 0.0f, NULL, NULL);

		ui::Text *titleText = findChildAs<ui::Text>(widget, 0x2FBCDEAEu);
		math::v4 curSize = *titleText->GetSize(0);
		math::v4 newSize(532.0f, curSize.extract_y(), curSize.extract_z(), 0.0f);
		titleText->SetSize(newSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	}
	return 0;
}

/* 0x810325c4 */
SceInt32 AutoStartSettings::onPress(const char *elementId, const char *newValue)
{
	bool enabled = (sce_paf_strcmp(newValue, "1") == 0);
	string titleId(elementId);
	titleId.erase(0, sce_paf_strlen("id_auto_start_app_"));
	m_api->setAutoStartAvailable(titleId, enabled);
	return 0;
}

/* 0x81032664 */
void AutoStartSettings::onCustomEvent(const SceUInt32 *event)
{
	if (*event == 0x10000003u && m_loaded) {
		m_api->cancelLoad();
		m_api->startLoad(this);
	}
}

/* 0x81032688 */
void AutoStartSettings::restoreFocus()
{
	if (m_focusedItemId.empty())
		return;

	Plugin *plugin = Plugin::Find("console_info_plugin");
	ui::Scene *root = plugin->PageRoot(IDParam("id_auto_start"));
	if (root == NULL)
		return;

	ui::ListView *listView = findChildAs<ui::ListView>(root, "list_view");
	if (listView == NULL)
		return;

	ui::Widget *child = listView->FindChild(IDParam(m_focusedItemId.c_str()), 0);
	if (child == NULL)
		return;

	ui::ListItem *item = (child->GetTypeName() == ui::ListItem::TypeName())
		? (child->IsInherit(ui::ListItem::TypeName()) ? (ui::ListItem *)child : NULL)
		: ui::ListItem::GetListItem(child);
	if (item != NULL) {
		listView->SetFocus(item->GetSegmentIndex(), item->GetCellIndex(),
				   (ui::ListView::FocusAlignType)3, NULL);
	}
}

/* 0x810329ca */
ui::Widget *AutoStartSettings::findIconPlane(const string &elementId)
{
	Plugin *plugin = Plugin::Find("console_info_plugin");
	ui::Scene *root = plugin->PageRoot(IDParam("id_auto_start"));
	if (root == NULL)
		return NULL;

	ui::Widget *itemWidget = root->FindChild(IDParam(elementId.c_str()), 0);
	if (itemWidget == NULL)
		return NULL;

	return findChildAs<ui::Plane>(itemWidget, 0x202F570Cu);
}

/* 0x81032c5e */
void AutoStartSettings::adjustItemLayout(const string &elementId)
{
	Plugin *plugin = Plugin::Find("console_info_plugin");
	ui::Scene *root = plugin->PageRoot(IDParam("id_auto_start"));
	if (root == NULL)
		return;

	ui::Widget *itemWidget = root->FindChild(IDParam(elementId.c_str()), 0);
	if (itemWidget == NULL)
		return;

	ui::Widget *titleWidget = itemWidget->FindChild(IDParam("", 0x2FBCDEAEu), 0);
	math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
	math::v4 titlePos = titleWidget->GetPos(0, NULL, zero);
	float deltaX = titlePos.extract_x() - (-262.0f);
	math::v4 newTitlePos(-262.0f, titlePos.extract_y(), titlePos.extract_z(), 0.0f);
	titleWidget->SetPos(newTitlePos, NULL, 0x10000, 0, 0.0f, NULL, NULL);

	math::v4 titleSize = *titleWidget->GetSize(0);
	math::v4 newTitleSize(titleSize.extract_x() + deltaX, titleSize.extract_y(),
			      titleSize.extract_z(), 0.0f);
	titleWidget->SetSize(newTitleSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);

	ui::Widget *cbWidget = itemWidget->FindChild(IDParam("", 0x86D6DE69u), 0);
	math::v4 cbPos = cbWidget->GetPos(0, NULL, zero);
	math::v4 newCbPos(cbPos.extract_x() + deltaX, cbPos.extract_y(), cbPos.extract_z(), 0.0f);
	cbWidget->SetPos(newCbPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);

	ui::Plane *iconPlane = findChildAs<ui::Plane>(itemWidget, 0x202F570Cu);
	math::v4 iconPos = iconPlane->GetPos(0, NULL, zero);
	math::v4 newIconPos(-41.0f, iconPos.extract_y(), iconPos.extract_z(), 0.0f);
	iconPlane->SetPos(newIconPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
}

/* 0x81033144 */
void AutoStartSettings::addAppItem(const string &titleId, const wstring &title,
				   const string &iconPath, bool enabled, bool restricted)
{
	const char *valStr = enabled ? "1" : "0";
	const char *iconName = restricted ? "tex_parental_lock_icon" : "tex_app_icon";

	ToggleSwitchElement *elem = new ToggleSwitchElement(true);
	string elemId("id_auto_start_app_");
	elemId.append(titleId);

	SceAppSettings_5FD4997E(elem, "id", elemId.c_str());

	common::EncodedString enc;
	ScePafMisc_7709D1B2(&enc, title, 2);
	SceAppSettings_5FD4997E(elem, "title", ScePafMisc_A7C6AF5C(&enc));
	ScePafMisc_B45A7521(&enc);

	SceAppSettings_5FD4997E(elem, "icon", iconName);
	SceAppSettings_736A13B1(elem, valStr);
	UIManager::addElement("id_auto_start_item", elem);

	m_itemIds.push_back(elemId);
	adjustItemLayout(elemId);

	if (restricted) {
		UIManager::disableElement(elemId.c_str());
		return;
	}

	SceUInt32 builtinTexHash = 0;
	if (iconPath.find("livearea_icon.png") != string::npos)
		builtinTexHash = 0x8E189B8Fu;
	if (iconPath.find("updater_icon.png") != string::npos)
		builtinTexHash = 0x5AE7AB06u;

	if (builtinTexHash != 0) {
		ui::Widget *iconPlane = findIconPlane(elemId);
		ui::AppIconSimple *appIcon = NULL;
		if (iconPlane->GetChild(0) != NULL &&
		    iconPlane->GetChild(0)->IsInherit(ui::AppIconSimple::TypeName())) {
			appIcon = (ui::AppIconSimple *)iconPlane->GetChild(0);
		}
		Plugin *plugin = Plugin::Find("console_info_plugin");
		math::v4 sz(80.0f, 80.0f, 0.0f, 0.0f);
		appIcon->SetSize(sz, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		intrusive_ptr<graph::Surface> tex =
			plugin->GetTexture(IDParam("", builtinTexHash));
		appIcon->SetTexture(tex, 0, 0);
		appIcon->SetAppearance(2);
	} else {
		common::SharedPtr<job::JobItem> job(
			new ViewIconLoadJob(findIconPlane(elemId), iconPath, "console_info_plugin"));
		m_uiJobQueue->getQueue()->Enqueue(job);
	}
}

/* 0x81033630 */
void AutoStartSettings::rebuildUiItems()
{
	m_itemIds.clear();
	SceUInt32 count = m_api->getItemCount();
	for (SceUInt32 i = 0; i < count; ++i) {
		const TriggerAppItem &item = m_api->getItem(i);
		addAppItem(item.titleId, item.title, item.iconPath, item.enabled, item.restricted);
	}
}

/* 0x810336cc */
void AutoStartSettings::saveFocus()
{
	m_focusedItemId.clear();
	Plugin *plugin = Plugin::Find("console_info_plugin");
	ui::Scene *root = plugin->PageRoot(IDParam("id_auto_start"));
	if (root == NULL)
		return;

	ui::Widget *lv = ui::GetRootFocus(root);
	if (lv == NULL || lv->GetTypeName() != ui::ListView::TypeName())
		return;

	ui::Widget *focused = ui::GetRootFocus(lv);
	if (focused == NULL || focused->GetTypeName() != ui::CheckBox::TypeName())
		return;

	while (focused != NULL) {
		string id = focused->m_name.GetID();
		size_t prefixLen = sce_paf_strlen("id_auto_start_app_");
		if (id.substr(0, prefixLen) == string("id_auto_start_app_")) {
			m_focusedItemId = id;
			return;
		}
		focused = focused->m_parent;
	}
}

/* 0x81033898 */
void AutoStartSettings::onTriggerUtilEvent(SceInt32 errorCode, bool changed)
{
	if (!m_loaded)
		return;

	if (errorCode != 0) {
		CommonGuiMessageDialogParam param(errorCode);
		param.messageId = 0xC51AA4A4u;
		SceCommonGuiDialog_20B141F1(&param);
	} else if (changed) {
		saveFocus();
		clearUiItems();
		rebuildUiItems();
		restoreFocus();
	}
}
