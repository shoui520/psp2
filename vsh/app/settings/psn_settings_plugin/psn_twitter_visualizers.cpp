/* SceSettings psn_settings_plugin — Twitter visualizers & jobs */
#include "psn_twitter_internal.h"

namespace {
static const char kTwitterAppVisualizerType[] = "twitter_config_application_visualizer";
static const char kTwitterDeleteVisualizerType[] = "twitter_config_deletion_visualizer";
} /* anonymous namespace */

TwitterAppInfoLoadJob::TwitterAppInfoLoadJob(AppConfigVisualizer *visualizer, paf::string titleId)
	: AppConfigInfoLoadJob(visualizer, paf::string(titleId))
{
}

SceInt32 TwitterAppInfoLoadJob::Run()
{
	paf::string titleId = m_data.titleId;
	AppInfoSClientG client;
	client.Initialize();

	paf::common::SharedPtr<LsdbIcon> icon(new LsdbIcon());
	LsdbValue val;
	SceInt32 ret = client.FindTitleIcon(&titleId, &icon, false);
	if (ret != 0)
		return ret;
	if (IsCanceled())
		return 0;

	ret = client.GetAppInfoValue(&titleId, 0x5142196Bu, &val);
	if (ret != 0)
		return ret;
	if (IsCanceled())
		return 0;

	SceInt32 enabled = 0;
	if (val.type == 0)
		enabled = ((val.integer & 0x80) != 0) ? 1 : 0;
	TwitterSettingsContext *ctx = TwitterSettingsContext::getInstance();
	if (ctx != NULL && ctx->isTwitterRestricted())
		enabled = 0;

	paf::wstring titleName;
	paf::common::Utf8ToUtf16(icon->title, &titleName, 0);
	m_data.titleName = titleName;
	m_data.iconPath = icon->iconPath;
	m_data.value = enabled;
	m_data.restricted = (ctx != NULL) ? ctx->isParentalRestricted(titleId, icon->parentalLockLv) : false;
	return ret;
}

TwitterAppSaveJob::TwitterAppSaveJob(AppConfigVisualizer *visualizer, paf::string titleId, SceInt32 value)
	: AppConfigSaveJob(visualizer, paf::string(titleId), value)
{
}

SceInt32 TwitterAppSaveJob::Run()
{
	paf::string titleId = m_data.titleId;
	LsdbValue val;
	val.type = 0;
	val.integer = (m_data.value == 1) ? 0x80 : 0;
	return appInfoIpcSetAppInfoValue(&titleId, 0x5142196Bu, &val, 0x80);
}

TwitterAppVisualizer::TwitterAppVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin, const paf::string &titleId)
	: AppConfigVisualizer(parent, plugin, paf::string(titleId))
{
	paf::IDParam tmplId(0xAE6947C0u);
	paf::IDParam itemId(0x63678FEEu);
	CreateOrPopCacheItem(reinterpret_cast<SceUInt32>(kTwitterAppVisualizerType), m_parentWidget, tmplId, itemId);
}

bool TwitterAppVisualizer::IsInherit(const char *type) const
{
	if (type == kTwitterAppVisualizerType)
		return true;
	return AppConfigVisualizer::IsInherit(type);
}

const char *TwitterAppVisualizer::GetTypeName() const
{
	return kTwitterAppVisualizerType;
}

void TwitterAppVisualizer::Start()
{
	m_restricted = true;
	ensureAppIconSimple(60.0f);
	paf::ui::AppIconSimple *icon = getAppIconSimple();
	{
		paf::IDParam texId(0x1DDD0E08u);
		paf::intrusive_ptr<paf::graph::Surface> tex = m_plugin->GetTexture(texId);
		static_cast<paf::ui::Widget *>(icon)->SetTexture(tex);
	}
	initTitle(452.0f);
	bindCheckBox();
	findCheckBox()->SetCheck(false, -0.1f, false);
	enqueueInfoLoad();
	AppConfigVisualizer::Start();
}

void TwitterAppVisualizer::Stop()
{
	cleanupCommon();
	PushCacheItem(reinterpret_cast<SceUInt32>(kTwitterAppVisualizerType));
	AppConfigVisualizer::Stop();
}

void TwitterAppVisualizer::onInfoLoaded(SceInt32 result, const AppConfigItemData &data)
{
	if (result == 0) {
		m_restricted = data.restricted;
		m_value = data.value;
		setTitleText(data.titleName);
		if (m_restricted) {
			paf::ui::AppIconSimple *icon = getAppIconSimple();
			static_cast<paf::ui::Widget *>(icon)->SetTexture(
				m_plugin->GetTexture(paf::IDParam(0x6F57E251u)));
		} else if (!data.iconPath.empty()) {
			enqueueIconLoad(data.iconPath);
		}
		findCheckBox()->SetCheck(m_value == 1, -0.1f, false);
	}
	AppConfigVisualizer::onInfoLoaded(result, data);
}

void TwitterAppVisualizer::applyEnabledState(bool enabled, bool animate)
{
	setWidgetsEnabled(enabled, animate);
}

AppConfigInfoLoadJob *TwitterAppVisualizer::createInfoLoadJob()
{
	return new TwitterAppInfoLoadJob(this, paf::string(m_titleId));
}

AppConfigSaveJob *TwitterAppVisualizer::createSaveJob()
{
	return new TwitterAppSaveJob(this, paf::string(m_titleId), m_value);
}

void TwitterAppVisualizer::onCheckBoxChanged(bool checked)
{
	paf::string val(checked ? "1" : "0");
	if (checked && TwitterSettingsContext::getInstance()->isTwitterRestricted()) {
		val = "-1";
		findCheckBox()->SetCheck(false, -0.1f, false);
	} else {
		m_value = checked ? 1 : 0;
		enqueueSave();
	}
	psnPageManagerOnPress("item", val.c_str(), GetListItem());
}

TwitterDeleteVisualizer::TwitterDeleteVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin, const paf::string &titleId)
	: AppConfigVisualizer(parent, plugin, paf::string(titleId))
{
	paf::IDParam tmplId(0x56E70871u);
	paf::IDParam itemId(0x63678FEEu);
	CreateOrPopCacheItem(reinterpret_cast<SceUInt32>(kTwitterDeleteVisualizerType), m_parentWidget, tmplId, itemId);
}

bool TwitterDeleteVisualizer::IsInherit(const char *type) const
{
	if (type == kTwitterDeleteVisualizerType)
		return true;
	return AppConfigVisualizer::IsInherit(type);
}

const char *TwitterDeleteVisualizer::GetTypeName() const
{
	return kTwitterDeleteVisualizerType;
}

void TwitterDeleteVisualizer::Start()
{
	paf::ui::Plane *plane = findIconPlane();
	plane->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	paf::math::v4 white(1.0f, 1.0f, 1.0f, 1.0f);
	plane->SetColor(white, NULL, 0x10001, 0, 0.0f, NULL, NULL);
	paf::Plugin *mainPlugin = paf::Plugin::Find("system_settings_main");
	{
		paf::IDParam texId(0x68ECC7C3u);
		paf::intrusive_ptr<paf::graph::Surface> tex = mainPlugin->GetTexture(texId);
		static_cast<paf::ui::Widget *>(plane)->SetTexture(tex);
	}
	initTitle(462.0f);
	{
		paf::IDParam msgId(0xAC7ED046u);
		paf::wstring title(m_plugin->GetString(msgId));
		setTitleText(title);
	}
	bindButton();
	AppConfigVisualizer::Start();
}

void TwitterDeleteVisualizer::Stop()
{
	cleanupCommon();
	PushCacheItem(reinterpret_cast<SceUInt32>(kTwitterDeleteVisualizerType));
	AppConfigVisualizer::Stop();
}

void TwitterDeleteVisualizer::onButtonPressed()
{
	psnPageManagerOnPress("deletion", "", GetListItem());
}
