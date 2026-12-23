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

} /* namespace */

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
