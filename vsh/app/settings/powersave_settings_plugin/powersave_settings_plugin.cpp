/*
 * SceSettings powersave_settings_plugin (0x810639d6..0x81064270 CEX):
 * Power Save Settings plugin implementation.
 */
#include "powersave_settings_plugin.h"

#include <scetypes.h>
#include <driver/av_config.h>
#include <driver/wlanbt.h>
#include <common/string_util.h>
#include <system/system.h>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include <vsh/app/common/src/locale_format/locale_format.h>
#include <element_types.h>

extern "C" {
int32_t vshCtrlSetTurnOffInterval(int32_t interval);
}

using namespace paf;

#define RCO_ID_AFTER_N_MINUTES		0x190A08ACu
#define RCO_ID_MENUITEM_TITLE		0x2FBCDEAEu
#define RCO_ID_AFTER_1_MINUTE		0x8CDE6F08u

namespace {

void onEmptyPageEvent(const char *pageId, SceInt32 type, ui::Scene *page)
{
	(void)pageId;
	(void)type;
	(void)page;
}

SceInt32 onCheckVisible(const char *elementId, bool *visible)
{
	*visible = true;
	if (sce_paf_strcmp(elementId, "auto_standby") == 0) {
		*visible = (system::Model::GetType() == 0);
	} else if (sce_paf_strcmp(elementId, "auto_standby@dolce") == 0) {
		*visible = (system::Model::GetType() == 1);
	} else if (sce_paf_strcmp(elementId, "turn_off_controller") == 0) {
		*visible = system::Capability::HasWirelessController();
	}
	return 0;
}

SceInt32 onPreCreate(const char *elementId, Element *element)
{
	if (sce_paf_strcmp(elementId, "auto_standby") == 0) {
		Plugin *plugin = Plugin::Find("powersave_settings_plugin");
		ListElement *listElem = static_cast<ListElement *>(element);
#if FW_TYPE_CEX
		for (vector<ListItemElement *>::iterator it = listElem->m_items.begin();
		     it != listElem->m_items.end(); ) {
			string id = *SceAppSettings_EECA5057(*it, "id");
			if (id.substr(0, sce_paf_strlen("auto_standby_0")) ==
			    string("auto_standby_0")) {
				it = listElem->m_items.erase(it);
			} else {
				++it;
			}
		}
#endif
		for (vector<ListItemElement *>::iterator it = listElem->m_items.begin();
		     it != listElem->m_items.end(); ++it) {
			ListItemElement *child = *it;
			string id = *SceAppSettings_EECA5057(child, "id");
			if (id.substr(0, sce_paf_strlen("auto_standby_0")) ==
			    string("auto_standby_0")) {
				continue;
			}

			int64_t minutes = (int64_t)sce_paf_atoi(
				SceAppSettings_EECA5057(child, "value")->c_str()) / 60;
			wstring formatted;
			if (minutes == 1) {
				formatted = plugin->GetString(IDParam("", RCO_ID_AFTER_1_MINUTE));
			} else {
				const wchar_t *fmt =
					plugin->GetString(IDParam("", RCO_ID_AFTER_N_MINUTES));
				char numBuf[64];
				sce_paf_snprintf(numBuf, sizeof(numBuf), "%lld", (long long)minutes);
				string numUtf8(numBuf);
				wstring numUtf16;
				common::Utf8ToUtf16(numUtf8, &numUtf16, 0);
				formatted = vshFormatMessage(fmt, numUtf16.c_str());
			}
			string titleUtf8;
			common::Utf16ToUtf8(formatted, &titleUtf8);
			SceAppSettings_5FD4997E(child, "title", titleUtf8.c_str());
		}
	} else if (sce_paf_strcmp(elementId, "turn_off_controller") == 0) {
		Plugin *plugin = Plugin::Find("powersave_settings_plugin");
		ListElement *listElem = static_cast<ListElement *>(element);
		for (vector<ListItemElement *>::iterator it = listElem->m_items.begin();
		     it != listElem->m_items.end(); ++it) {
			ListItemElement *child = *it;
			int64_t minutes = (int64_t)sce_paf_atoi(
				SceAppSettings_EECA5057(child, "value")->c_str()) / 60;
			if (minutes == 0)
				continue;

			wstring formatted;
			const wchar_t *fmt =
				plugin->GetString(IDParam("", RCO_ID_AFTER_N_MINUTES));
			char numBuf[64];
			sce_paf_snprintf(numBuf, sizeof(numBuf), "%lld", (long long)minutes);
			string numUtf8(numBuf);
			wstring numUtf16;
			common::Utf8ToUtf16(numUtf8, &numUtf16, 0);
			formatted = vshFormatMessage(fmt, numUtf16.c_str());

			string titleUtf8;
			common::Utf16ToUtf8(formatted, &titleUtf8);
			SceAppSettings_5FD4997E(child, "title", titleUtf8.c_str());
		}
	}
	return 0;
}

SceInt32 onPostCreate(const char *elementId, ui::Widget *widget)
{
	Plugin *plugin = Plugin::Find("powersave_settings_plugin");
	if ((ScePafMisc_C51EF81D() & 1) == 0 &&
	    sce_paf_strcmp(elementId, "auto_standby") == 0 &&
	    plugin->m_locale != 0) {
		ui::Widget *title = widget->FindChild(IDParam("", RCO_ID_MENUITEM_TITLE), 0);
		math::v4 size = *title->GetSize(0) - math::v4(100.0f, 0.0f, 0.0f, 0.0f);
		title->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	}
	return 0;
}

SceInt32 onPress(const char *elementId, const char *newValue, ui::Widget *widget)
{
	(void)widget;
	if (sce_paf_strcmp(elementId, "auto_standby") == 0 ||
	    sce_paf_strcmp(elementId, "auto_standby@dolce") == 0) {
		int32_t ret = sceAVConfigSetAutoSuspend((uint32_t)sce_paf_atoi(newValue));
		if (ret != 0)
			return ret;
	} else if (sce_paf_strcmp(elementId, "turn_off_controller") == 0) {
		int32_t ret = vshCtrlSetTurnOffInterval(sce_paf_atoi(newValue));
		if (ret != 0)
			return ret;
	}
	return 0;
}

SceInt32 onPostPress(const char *elementId, const char *newValue, ui::Widget *widget)
{
	(void)widget;
	if (sce_paf_strcmp(elementId, "wifi_power_save_mode") == 0) {
		if (sce_paf_atoi(newValue) == 1)
			return sceWlanSetConfiguration(7);
		else
			return sceWlanSetConfiguration(6);
	}
	return 0;
}

struct PowerSaveSettingsPluginInterface {
	void (*onStartPageTransition)(const char *pageId, SceInt32 type, ui::Scene *page);
	void *onPageActivate;
	void *onPageDeactivate;
	SceInt32 (*onCheckVisible)(const char *elementId, bool *visible);
	SceInt32 (*onPreCreate)(const char *elementId, Element *element);
	SceInt32 (*onPostCreate)(const char *elementId, ui::Widget *widget);
	SceInt32 (*onPress)(const char *elementId, const char *newValue, ui::Widget *widget);
	SceInt32 (*onPostPress)(const char *elementId, const char *newValue, ui::Widget *widget);
	void *onCustomEvent;
	void *onEvent2;
	void *onEvent3;
	void *onEvent4;
};

PowerSaveSettingsPluginInterface s_powersaveSettingsInterface = {
	onEmptyPageEvent,
	NULL,
	NULL,
	onCheckVisible,
	onPreCreate,
	onPostCreate,
	onPress,
	onPostPress,
	NULL,
	NULL,
	NULL,
	NULL,
};

} /* namespace */

void powersaveSettingsPluginInit(paf::Plugin *plugin)
{
	plugin->SetInterface(1, &s_powersaveSettingsInterface);
}
