/*
 * SceSettings location_settings_plugin (0x8105b232..0x8105d834 CEX/TOOL):
 * Per-application and global location data permission settings.
 */
#include "location_settings_plugin.h"

#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <kernel.h>
#include <common/char_encoding.h>
#include <thread/thread.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include <telephony_internal.h>

using namespace paf;

namespace {

const char kLocationAppVisualizerTypeName[] = "location_config_application_visualizer";
const char kLocationMainSwitchVisualizerTypeName[] = "location_config_main_switch_visualizer";

/* 0x8105c0a2 */
__attribute__((noinline)) uint32_t parseLocationItemIndex(const string &itemKey)
{
	string sub = itemKey.substr(sce_paf_strlen("@Item@"), string::npos);
	return (uint32_t)sce_paf_atoi(sub.c_str());
}

/* 0x8105b2ec */} /* namespace */

/* =========================================================================
 * LocationAppVisualizer & Jobs (0x8105c824..0x8105d250)
 * ========================================================================= */

/* 0x8105c824 */
bool LocationAppVisualizer::IsInherit(const char *type) const
{
	if (type == kLocationAppVisualizerTypeName)
		return true;
	return AppConfigVisualizer::IsInherit(type);
}

/* 0x8105c83c */
const char *LocationAppVisualizer::GetTypeName() const
{
	return kLocationAppVisualizerTypeName;
}

const char *LocationAppVisualizer::TypeName()
{
	return kLocationAppVisualizerTypeName;
}

/* 0x8105c848 */
LocationAppVisualizer::LocationAppVisualizer(ui::Widget *parent, Plugin *plugin, string titleId)
	: AppConfigVisualizer(parent, plugin, titleId)
{
	CreateOrPopCacheItem((SceUInt32)(uintptr_t)kLocationAppVisualizerTypeName,
			     m_parentWidget,
			     IDParam(0xE80C8623u),
			     IDParam(0x63678FEEu)); /* list_item */
}

/* 0x8105c97c */
void LocationAppVisualizer::Start()
{
	m_restricted = true;
	ensureAppIconSimple(60.0f);
	ui::AppIconSimple *icon = getAppIconSimple();
	static_cast<ui::Widget *>(icon)->SetTexture(m_plugin->GetTexture(IDParam(0x1DDD0E08u))); /* tex_app_icon */
	initTitle(398.0f);
	bindCheckBox();
	findCheckBox()->SetCheck(false, -0.1f, false);
	enqueueInfoLoad();
	AppConfigVisualizer::Start();
}

/* 0x8105ca84 */
void LocationAppVisualizer::Stop()
{
	cleanupCommon();
	PushCacheItem((SceUInt32)(uintptr_t)kLocationAppVisualizerTypeName);
	AppConfigVisualizer::Stop();
}

/* 0x8105caa2 */
void LocationAppVisualizer::updateEnabled(bool animate)
{
	bool mainOn = LocationSettingsContext::getInstance()->isMainSwitchEnabled();
	m_enabled = mainOn;
	bool itemEnabled = (mainOn && !m_restricted);
	applyEnabledState(itemEnabled, animate);
}

/* 0x8105cad0 */
void LocationAppVisualizer::onInfoLoaded(int32_t result, const AppConfigItemData &data)
{
	if (result == 0) {
		m_restricted = data.restricted;
		m_value = data.value;
		setTitleText(data.titleName);
		if (m_restricted) {
			ui::AppIconSimple *icon = getAppIconSimple();
			static_cast<ui::Widget *>(icon)->SetTexture(m_plugin->GetTexture(IDParam(0x6F57E251u))); /* tex_parental_lock_icon */
		} else if (!data.iconPath.empty()) {
			enqueueIconLoad(data.iconPath);
		}
		findCheckBox()->SetCheck(m_value == 1, -0.1f, false);
	}
	AppConfigVisualizer::onInfoLoaded(result, data);
}

/* 0x8106017c */
void LocationAppVisualizer::applyEnabledState(bool enabled, bool animate)
{
	setWidgetsEnabled(enabled, animate);
}

/* 0x8105cbee */
AppConfigInfoLoadJob *LocationAppVisualizer::createInfoLoadJob()
{
	return new LocationAppInfoLoadJob(this, m_titleId);
}

/* 0x8105cc92 */
AppConfigSaveJob *LocationAppVisualizer::createSaveJob()
{
	return new LocationAppSaveJob(this, m_titleId, m_value);
}

/* 0x8105cd3c */
void LocationAppVisualizer::onCheckBoxChanged(bool checked)
{
	m_value = checked ? 1 : 0;
	enqueueSave();
}

/* 0x8105cd52 */
int32_t LocationAppInfoLoadJob::Run()
{
	LocationPermissionAppInfo info;
	sce_paf_memset(&info, 0, sizeof(info));

	uint32_t idx = parseLocationItemIndex(m_data.titleId);
	int32_t ret = sceLocationPermissionGetInfo(idx, &info);
	if (ret != 0)
		return ret;
	if (IsCanceled())
		return 0;

	string titleId(info.titleId);
	AppInfoSClientG client;
	client.Initialize();
	common::SharedPtr<LsdbIcon> icon(new LsdbIcon());
	ret = client.FindTitleIcon(&titleId, &icon, 0);
	if (ret != 0)
		return ret;
	if (IsCanceled())
		return 0;

	wstring titleW;
	common::Utf8ToUtf16(info.title, &titleW, 0);
	m_data.titleName = titleW;
	m_data.iconPath = info.iconPath;
	m_data.value = (info.status == 3) ? 1 : 0;
	m_data.restricted = LocationSettingsContext::getInstance()->isParentalRestricted(
		titleId, icon->parentalLockLv);
	return 0;
}

/* 0x8105d1e4 */
int32_t LocationAppSaveJob::Run()
{
	uint32_t idx = parseLocationItemIndex(m_data.titleId);
	int32_t status = (m_data.value == 1) ? 3 : 2;
	return SceLibLocationPermission_6ACFB882(idx, status);
}

/* =========================================================================
 * LocationMainSwitchVisualizer (0x8105d250..0x8105d7c2)
 * ========================================================================= */

/* 0x8105d250 */
bool LocationMainSwitchVisualizer::IsInherit(const char *type) const
{
	if (type == kLocationMainSwitchVisualizerTypeName)
		return true;
	return AppConfigVisualizer::IsInherit(type);
}

/* 0x8105d268 */
const char *LocationMainSwitchVisualizer::GetTypeName() const
{
	return kLocationMainSwitchVisualizerTypeName;
}

const char *LocationMainSwitchVisualizer::TypeName()
{
	return kLocationMainSwitchVisualizerTypeName;
}

/* 0x8105d274 */
LocationMainSwitchVisualizer::LocationMainSwitchVisualizer(ui::Widget *parent,
							   Plugin *plugin,
							   string titleId)
	: AppConfigVisualizer(parent, plugin, titleId)
{
	CreateOrPopCacheItem((SceUInt32)(uintptr_t)kLocationMainSwitchVisualizerTypeName,
			     m_parentWidget,
			     IDParam(0xAF37FB60u),
			     IDParam(0x63678FEEu)); /* list_item */
}

/* 0x8105d3a8 */
void LocationMainSwitchVisualizer::Start()
{
	ui::Plane *iconPlane = findIconPlane();
	iconPlane->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	iconPlane->SetColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f), NULL, 0x10001, 0, 0.0f, NULL, NULL);

	Plugin *mainPlugin = Plugin::Find("system_settings_main");
	static_cast<ui::Widget *>(iconPlane)->SetTexture(mainPlugin->GetTexture(IDParam(0x68ECC7C3u))); /* tex_spanner */

	initTitle(399.0f);
	setTitleText(wstring(m_plugin->GetString(IDParam(0x1FC673C7u)))); /* msg_use_location_data */
	bindCheckBox();

	bool checked = LocationSettingsContext::getInstance()->isMainSwitchEnabled();
	findCheckBox()->SetCheck(checked, -0.1f, false);

	uint32_t infoMsgHash = LocationSettingsContext::getInstance()->is3GModel()
		? 0x28FF34C4u  /* msg_location_data_info */
		: 0x8F688CC6u; /* msg_location_data_info_wifi */
	setHintText(wstring(m_plugin->GetString(IDParam(infoMsgHash))));

	AppConfigVisualizer::Start();
}

/* 0x8105d666 */
void LocationMainSwitchVisualizer::Stop()
{
	cleanupCommon();
	PushCacheItem((SceUInt32)(uintptr_t)kLocationMainSwitchVisualizerTypeName);
	AppConfigVisualizer::Stop();
}

/* 0x8105d684 */
void LocationMainSwitchVisualizer::onCheckBoxChanged(bool checked)
{
	string value(checked ? "1" : "0");
	if (checked && LocationSettingsContext::getInstance()->getRestrictionReason() != 0) {
		value = "-1";
		findCheckBox()->SetCheck(false, -0.1f, false);
	} else {
		LocationSettingsContext::getInstance()->setMainSwitchEnabled(checked);
	}

	AppConfigPageManager *mgr = LocationSettingsContext::getInstance()->getPageManager();
	AppConfigPageBase *page = mgr->findPage(string("location_settings"));
	if (page != NULL)
		page->onPress("main_switch", value.c_str(), GetListItem());
}
