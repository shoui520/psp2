/*
 * Debug settings — DebugSystemPage (0x8103e160..0x8103f2cc CEX;
 * TOOL 0x8103eaec..0x81041770 adds dualshock4_usb, gpi_switch, region_settings,
 * fake_registry_error, button_behavior, analog_stick_check, debug_network_clock,
 * trc_check_notifications).
 */
#include "debug_settings_plugin.h"
#include <std/string.h>
#include <std/stdlib.h>
#include <std/stdio.h>
#include <std/string>
#include <std/vector>
#include <common/string_util.h>
#include <widget/w_text_box.h>
#include <widget/w_button.h>
#include <widget/core/handler.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <registry_data_accessor.h>
#include <element_types.h>
#include <vshbridge.h>

struct DebugBatteryFakeStatus {
	SceSize size;
	SceUInt32 remainCapacity;
	SceUInt32 fullCapacity;
	SceInt32 timeToEmptyUs;
};

extern "C" {
int _vshPowerSetBatteryFakeStatus(const DebugBatteryFakeStatus *status, const SceSize *sizeOut);
int sceKernelCheckDipsw(int bit);
int sceKernelSetDipsw(int bit);
int sceKernelClearDipsw(int bit);
int sceAVConfigSetAutoSuspend(int interval);
int sceAVConfigChangeReg(int id, int value, int reserved);
int sceAppMgrLaunchAppByName(unsigned int flags, const char *titleId, const char *param);
int SceShellUtil_636544FB(int flags);
#if FW_TYPE_TOOL
int vshAppMgrDebugSettingNotifyUpdate(int mode);
int sceRegMgrSrvGetRegion(void);
int sceCtrlGetAnalogStickCheckMode(int *mode);
int sceCtrlSetAnalogStickCheckMode(int mode);
int sceCtrlGetAnalogStickCheckTarget(int *target);
int sceCtrlSetAnalogStickCheckTarget(int target);
#endif
}

#define DEBUG_ERROR_VALIDATION_FAILED       ((SceInt32)0x8010084C)
#define DEBUG_MSG_RESTART_CONFIRM           0x34EA1A97u
#define DEBUG_MSG_RANGE_10_100              0xD000CCBDu
#define DEBUG_MSG_RANGE_5_3600              0x57F16B1Au
#define DEBUG_MSG_RANGE_0_100000            0x9CD20B95u
#define DEBUG_MSG_OK                        0x805BECA6u
#define DEBUG_MSG_CANCEL                    0xADCD9ADFu
#define DEBUG_EVENT_TEXTBOX_IME_OPEN        0x10000007

static bool s_avlsTimerSetEnabled = false;
#if FW_TYPE_TOOL
static bool s_fakeRegErrEnableEnabled = true;
#endif

static void onDebugFormatDone(SceInt32 type)
{
	debugCloseProgressDialog();
	if (type != 0 && type != 6)
		SceShellUtil_636544FB(0);
}

void debugStartFormatWithProgress(SceInt32 type)
{
	debugShowProgressDialog(true);
	debugFormatStart(type, onDebugFormatDone);
}

static void onMcEmulationRestartConfirm(SceInt32 dialogId, SceInt32 buttonType, void *userData)
{
	if (dialogId >= 0)
		SceCommonGuiDialog_BC311DC0(dialogId);
	if (buttonType == 2) {
		SceUInt8 nvsVal = 0;
		if (vshSblSsGetNvsData(5, &nvsVal, 1) == 0) {
			if (reinterpret_cast<SceIntPtr>(userData) != 0)
				nvsVal |= 1;
			else
				nvsVal &= (SceUInt8)~1;
			vshSblSsSetNvsData(5, &nvsVal, 1);
			SceShellUtil_636544FB(0);
		}
	}
}

static void showMcEmulationRestartDialog(SceInt32 val)
{
	paf::Plugin *plugin = paf::Plugin::Find("debug_settings_plugin");
	paf::wstring msg(plugin->GetString(paf::IDParam(DEBUG_MSG_RESTART_CONFIRM)));
	paf::wstring title;
	SceCommonGuiDialog_6CE14F66(plugin, title, msg, &SceCommonGuiDialog_92752DE2,
				    onMcEmulationRestartConfirm,
				    reinterpret_cast<void *>(static_cast<SceIntPtr>(val)));
}

#if FW_TYPE_TOOL
static void onButtonBehaviorRestartConfirm(SceInt32 dialogId, SceInt32 buttonType, void *userData)
{
	if (dialogId >= 0)
		SceCommonGuiDialog_BC311DC0(dialogId);
	if (buttonType == 2) {
		SceSystemSettingsCore_51A8F9FA()->setInt("/CONFIG/SYSTEM/button_assign",
							 static_cast<SceInt32>(reinterpret_cast<SceIntPtr>(userData)));
		SceShellUtil_636544FB(0);
	}
}

static void showButtonBehaviorRestartDialog(SceInt32 val)
{
	paf::Plugin *plugin = paf::Plugin::Find("debug_settings_plugin");
	paf::wstring msg(plugin->GetString(paf::IDParam(DEBUG_MSG_RESTART_CONFIRM)));
	paf::wstring title;
	SceCommonGuiDialog_6CE14F66(plugin, title, msg, &SceCommonGuiDialog_92752DE2,
				    onButtonBehaviorRestartConfirm,
				    reinterpret_cast<void *>(static_cast<SceIntPtr>(val)));
}

static void onRegionRestartConfirm(SceInt32 dialogId, SceInt32 buttonType, void *userData)
{
	if (dialogId >= 0)
		SceCommonGuiDialog_BC311DC0(dialogId);
	if (buttonType == 2) {
		SceSystemSettingsCore_51A8F9FA()->setInt("/DEVENV/TOOL/region_masquerade",
							 static_cast<SceInt32>(reinterpret_cast<SceIntPtr>(userData)));
		SceSystemSettingsCore_51A8F9FA()->setInt("/CONFIG/SYSTEM/init_settings", 64);
		SceShellUtil_636544FB(0);
	}
}

static void showRegionRestartDialog(SceInt32 val)
{
	paf::Plugin *plugin = paf::Plugin::Find("debug_settings_plugin");
	paf::wstring msg(plugin->GetString(paf::IDParam(DEBUG_MSG_RESTART_CONFIRM)));
	paf::wstring title;
	SceCommonGuiDialog_6CE14F66(plugin, title, msg, &SceCommonGuiDialog_92752DE2,
				    onRegionRestartConfirm,
				    reinterpret_cast<void *>(static_cast<SceIntPtr>(val)));
}

static void onDs4UsbRestartConfirm(SceInt32 dialogId, SceInt32 buttonType, void *userData)
{
	if (dialogId >= 0)
		SceCommonGuiDialog_BC311DC0(dialogId);
	if (buttonType == 2) {
		SceSystemSettingsCore_51A8F9FA()->setInt("/CONFIG/SYSTEM/dualshock4_usb",
							 static_cast<SceInt32>(reinterpret_cast<SceIntPtr>(userData)));
		SceShellUtil_636544FB(0);
	}
}

static void showDs4UsbRestartDialog(SceInt32 val)
{
	paf::Plugin *plugin = paf::Plugin::Find("debug_settings_plugin");
	paf::wstring msg(plugin->GetString(paf::IDParam(DEBUG_MSG_RESTART_CONFIRM)));
	paf::wstring title;
	SceCommonGuiDialog_6CE14F66(plugin, title, msg, &SceCommonGuiDialog_92752DE2,
				    onDs4UsbRestartConfirm,
				    reinterpret_cast<void *>(static_cast<SceIntPtr>(val)));
}

static void onGpiSwitchImeOpen(SceInt32 eventId, paf::ui::Handler *handler,
			       paf::ui::Event *ev, void *userData)
{
	(void)ev;
	(void)userData;
	paf::ui::TextBox *textBox = NULL;
	if (handler != NULL &&
	    static_cast<paf::ui::Widget *>(handler)->IsInherit(paf::ui::TextBox::TypeName()))
		textBox = static_cast<paf::ui::TextBox *>(handler);
	if (eventId == DEBUG_EVENT_TEXTBOX_IME_OPEN && textBox != NULL) {
		paf::wstring text;
		textBox->GetString(text);
		textBox->SetMaxLength(8);
		paf::wstring sub = text.substr(2, paf::wstring::npos);
		textBox->SetString(sub);
	}
}

static void onFakeRegErrImeOpen(SceInt32 eventId, paf::ui::Handler *handler,
				paf::ui::Event *ev, void *userData)
{
	(void)ev;
	(void)userData;
	paf::ui::TextBox *textBox = NULL;
	if (handler != NULL &&
	    static_cast<paf::ui::Widget *>(handler)->IsInherit(paf::ui::TextBox::TypeName()))
		textBox = static_cast<paf::ui::TextBox *>(handler);
	if (eventId == DEBUG_EVENT_TEXTBOX_IME_OPEN && textBox != NULL) {
		paf::wstring text;
		textBox->GetString(text);
		textBox->SetMaxLength(4);
		paf::wstring sub = text.substr(6, paf::wstring::npos);
		textBox->SetString(sub);
	}
}
#endif

static inline __attribute__((always_inline)) paf::ui::TextBox *findMenuItemTextBox(paf::ui::Widget *parent)
{
	if (parent == NULL)
		return NULL;
	if (parent->FindChild(paf::IDParam(paf::string("menuitem_value")), 0) != NULL) {
		paf::ui::Widget *child = parent->FindChild(paf::IDParam(paf::string("menuitem_value")), 0);
		if (child->IsInherit(paf::ui::TextBox::TypeName()))
			return static_cast<paf::ui::TextBox *>(
				parent->FindChild(paf::IDParam(paf::string("menuitem_value")), 0));
	}
	return NULL;
}

DebugSystemPage::DebugSystemPage() {}
DebugSystemPage::~DebugSystemPage() {}

bool DebugSystemPage::onPageActivate(const char *pageId, SceInt32 mode, paf::ui::Scene *scene)
{
	(void)scene;
	if (sce_paf_strcmp(pageId, "id_system_restore_debug_settings") != 0)
		return false;
	if (mode == 0) {
		paf::vector<DebugMenuItemEntry> items;
		debugCollectMenuItems(&items);
		SceInt32 idx = 0;
		for (paf::vector<DebugMenuItemEntry>::iterator it = items.begin();
		     it != items.end(); ++it) {
#if FW_TYPE_TOOL
			if (sce_paf_strcmp(it->name, "system_dualshock4_usb_control") == 0 &&
			    !isDebugShowMode())
				continue;
#endif
			char idBuf[16];
			sce_paf_memset(idBuf, 0, sizeof(idBuf));
			sce_paf_snprintf(idBuf, sizeof(idBuf), "setting_%02d", ++idx);
			paf::string titleKey = paf::string("msg_") + it->name;
			LabelElement *label = new LabelElement(true);
			if (label != NULL) {
				SceAppSettings_5FD4997E(label, "id", idBuf);
				SceAppSettings_5FD4997E(label, "title", titleKey.c_str());
				SceAppSettings_5FD4997E(label, "height", "50");
				if (it->isCategory)
					SceAppSettings_5FD4997E(label, "icon", "tex_spanner");
				UIManager::addElement(NULL, label);
			}
		}
	}
	return true;
}

bool DebugSystemPage::onCheckVisible(SceInt32 *outErr, const char *elementId, bool *outVisible)
{
	*outErr = 0;
#if FW_TYPE_TOOL
	if (sce_paf_strcmp(elementId, "id_system_dualshock4_usb_control") != 0)
		return false;
	if (*outVisible)
		*outVisible = isDebugShowMode();
	return true;
#else
	(void)elementId;
	(void)outVisible;
	return false;
#endif
}

bool DebugSystemPage::onGetValue(SceInt32 *outErr, const char *elementId, Element *elem)
{
	*outErr = 0;
	if (sce_paf_strcmp(elementId, "id_system_boot_time_notifications") == 0) {
		SceAppSettings_736A13B1(elem, sceKernelCheckDipsw(185) ? "1" : "0");
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_fake_remaining_battery_current_level") == 0) {
		SceAppSettings_736A13B1(elem, "100");
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_fake_remaining_battery_time_to_empty") == 0) {
		SceAppSettings_736A13B1(elem, "180");
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_fake_avls_timer_sec") == 0) {
		SceAppSettings_736A13B1(elem, "0");
		return true;
	}
#if FW_TYPE_TOOL
	if (sce_paf_strcmp(elementId, "id_system_gpi_switch") == 0) {
		char buf[12];
		sce_paf_memset(buf, 0, sizeof(buf));
		SceInt32 val = 0;
		SceSystemSettingsCore_51A8F9FA()->getInt("/DEVENV/TOOL/gpi_switch", &val);
		sce_paf_snprintf(buf, 11, "0x%08X", val);
		SceAppSettings_736A13B1(elem, buf);
		return true;
	}
#endif
	if (sce_paf_strcmp(elementId, "id_system_auto_standby") == 0) {
		SceInt32 val = 0;
		SceSystemSettingsCore_51A8F9FA()->getInt("/CONFIG/POWER_SAVING/suspend_interval", &val);
		SceAppSettings_736A13B1(elem, val != 0 ? "1" : "0");
		return true;
	}
#if FW_TYPE_TOOL
	if (sce_paf_strcmp(elementId, "id_system_debug_network_clock") == 0) {
		SceAppSettings_736A13B1(elem, debugAdClockIsEnabled() ? "0" : "1");
		return true;
	}
#endif
	if (sce_paf_strcmp(elementId, "id_system_mc_emulation") == 0) {
		SceUInt8 nvsVal = 0;
		*outErr = vshSblSsGetNvsData(5, &nvsVal, 1);
		SceAppSettings_736A13B1(elem, (nvsVal & 1) ? "1" : "0");
		return true;
	}
#if FW_TYPE_TOOL
	if (sce_paf_strcmp(elementId, "id_system_analog_stick_check_target") == 0) {
		int target = 0;
		*outErr = sceCtrlGetAnalogStickCheckTarget(&target);
		if (target == 0)
			SceAppSettings_736A13B1(elem, "0");
		else if (target == 1)
			SceAppSettings_736A13B1(elem, "1");
		else if (target == 2)
			SceAppSettings_736A13B1(elem, "2");
		else if (target == 3)
			SceAppSettings_736A13B1(elem, "3");
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_analog_stick_check_mode") == 0) {
		int mode = 0;
		*outErr = sceCtrlGetAnalogStickCheckMode(&mode);
		if (mode == 0)
			SceAppSettings_736A13B1(elem, "0");
		else if (mode == 1)
			SceAppSettings_736A13B1(elem, "1");
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_region_settings") == 0) {
		int region = sceRegMgrSrvGetRegion();
		int mapped = 11;
		if (region >= 1 && region <= 11)
			mapped = region;
		else if (region == 13)
			mapped = 13;
		if (isDebugDevelopmentMode()) {
			paf::vector<ListItemElement *> &items =
				static_cast<ListElement *>(elem)->m_items;
			for (paf::vector<ListItemElement *>::iterator it = items.begin();
			     it != items.end(); ++it) {
				paf::string id = *SceAppSettings_EECA5057(*it, "id");
				if (id == "id_tool_region_settings_off") {
					items.erase(it);
					break;
				}
			}
		}
		char buf[16];
		sce_paf_memset(buf, 0, sizeof(buf));
		sce_paf_snprintf(buf, sizeof(buf), "%d", mapped);
		SceAppSettings_736A13B1(elem, buf);
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_fake_registry_error_code") == 0) {
		char buf[12];
		sce_paf_memset(buf, 0, sizeof(buf));
		SceInt32 val = 0;
		SceSystemSettingsCore_51A8F9FA()->getInt("/DEVENV/TOOL/error_masquerade", &val);
		if (val == 0)
			val = (SceInt32)0x800D0000;
		sce_paf_snprintf(buf, 11, "0x%08X", val);
		SceAppSettings_736A13B1(elem, buf);
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_fake_registry_error_counter") == 0) {
		char buf[5];
		sce_paf_memset(buf, 0, sizeof(buf));
		SceInt32 val = 0;
		SceSystemSettingsCore_51A8F9FA()->getInt("/DEVENV/TOOL/error_countdown", &val);
		sce_paf_snprintf(buf, sizeof(buf), "%d", val);
		SceAppSettings_736A13B1(elem, buf);
		return true;
	}
#endif
	return false;
}

bool DebugSystemPage::onPostCreate(SceInt32 *outErr, const char *elementId, paf::ui::Widget *widget)
{
	*outErr = 0;
	if (sce_paf_strcmp(elementId, "id_system_fake_remaining_battery_level") == 0 ||
	    sce_paf_strcmp(elementId, "id_system_app_crash_test") == 0 ||
	    sce_paf_strcmp(elementId, "id_system_app_crash_test2") == 0 ||
	    sce_paf_strcmp(elementId, "id_system_reset_network_clock") == 0 ||
	    sce_paf_strcmp(elementId, "id_system_fake_avls_timer") == 0 ||
	    sce_paf_strcmp(elementId, "id_system_analog_stick_deadzone") == 0 ||
	    sce_paf_strcmp(elementId, "id_system_format_marlin_personal_data") == 0 ||
	    sce_paf_strcmp(elementId, "id_system_format_teleport_list_data") == 0 ||
	    sce_paf_strcmp(elementId, "id_system_force_rebuild_database") == 0 ||
	    sce_paf_strcmp(elementId, "id_system_fake_registry_error") == 0 ||
	    sce_paf_strcmp(elementId, "id_system_restore_debug_settings") == 0 ||
	    sce_paf_strcmp(elementId, "id_system_show_info") == 0) {
		debugAdjustButtonLayout(widget);
	}

	if (sce_paf_strcmp(elementId, "id_system_fake_avls_timer_set") == 0) {
		UIManager::disableElement(elementId);
		s_avlsTimerSetEnabled = false;
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_user_custom_show_info") == 0) {
		debugCreateSystemHardwareInfoWidget(widget);
		return true;
	}
#if FW_TYPE_TOOL
	if (sce_paf_strcmp(elementId, "id_system_gpi_switch") == 0) {
		paf::ui::TextBox *textBox = findMenuItemTextBox(widget);
		if (textBox != NULL) {
			paf::ui::TextBox::ImeParam imeParam;
			textBox->GetImeParam(imeParam);
			imeParam.filter = debugHexTextFilter;
			textBox->SetImeParam(imeParam);
			textBox->AddEventListener(DEBUG_EVENT_TEXTBOX_IME_OPEN,
						  new paf::ui::EventCBListener(onGpiSwitchImeOpen, NULL),
						  false);
		}
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_user_custom_debug_network_clock") == 0) {
		debugAdClockCreateWidget(widget);
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_debug_network_clock_cancel_button") == 0) {
		if (widget != NULL && widget->IsInherit(paf::ui::Button::TypeName())) {
			paf::Plugin *plugin = paf::Plugin::Find("debug_settings_plugin");
			static_cast<paf::ui::Button *>(widget)->SetString(
				paf::wstring(plugin->GetString(paf::IDParam(DEBUG_MSG_CANCEL))));
		}
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_debug_network_clock_ok_button") == 0) {
		if (widget != NULL && widget->IsInherit(paf::ui::Button::TypeName())) {
			paf::Plugin *plugin = paf::Plugin::Find("debug_settings_plugin");
			static_cast<paf::ui::Button *>(widget)->SetString(
				paf::wstring(plugin->GetString(paf::IDParam(DEBUG_MSG_OK))));
		}
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_fake_registry_error_code") == 0) {
		paf::ui::TextBox *textBox = findMenuItemTextBox(widget);
		if (textBox != NULL) {
			paf::ui::TextBox::ImeParam imeParam;
			textBox->GetImeParam(imeParam);
			imeParam.filter = debugHexTextFilter;
			textBox->SetImeParam(imeParam);
			textBox->AddEventListener(DEBUG_EVENT_TEXTBOX_IME_OPEN,
						  new paf::ui::EventCBListener(onFakeRegErrImeOpen, NULL),
						  false);
		}
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_fake_registry_error_enable") == 0) {
		paf::ui::Widget *codeItem = widget->m_parent->FindChild(
			paf::IDParam(paf::string("id_system_fake_registry_error_code")), 0);
		paf::ui::TextBox *textBox = findMenuItemTextBox(codeItem);
		paf::wstring label;
		if (textBox != NULL)
			textBox->GetString(label);
		paf::string utf8;
		paf::common::Utf16ToUtf8(label, &utf8);
		SceUInt32 errCode = sce_paf_strtoul(utf8.c_str(), NULL, 16);
		if (errCode == 0x800D0000u) {
			UIManager::disableElement(elementId);
			s_fakeRegErrEnableEnabled = false;
		}
		return true;
	}
#endif
	return false;
}

bool DebugSystemPage::onSetValue(SceInt32 *outErr, const char *elementId,
				 const char *value, paf::ui::Widget *widget)
{
	*outErr = 0;
#if FW_TYPE_TOOL
	if (sce_paf_strcmp(elementId, "id_system_button_behavior") == 0) {
		showButtonBehaviorRestartDialog(sce_paf_atoi(value));
		*outErr = DEBUG_ERROR_VALIDATION_FAILED;
		return true;
	}
#endif
	if (sce_paf_strcmp(elementId, "id_system_boot_time_notifications") == 0) {
		if (sce_paf_strcmp(value, "0") != 0)
			sceKernelSetDipsw(185);
		else
			sceKernelClearDipsw(185);
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_fake_remaining_battery_current_level") == 0) {
		SceInt32 level = sce_paf_atoi(value);
		if (level < 10 || level > 100) {
			debugShowMessageDialog(DEBUG_MSG_RANGE_10_100);
			UIManager::reloadElement("id_system_fake_remaining_battery_current_level", false);
			*outErr = DEBUG_ERROR_VALIDATION_FAILED;
		}
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_fake_remaining_battery_time_to_empty") == 0) {
		SceInt32 secs = sce_paf_atoi(value);
		if (secs < 5 || secs > 3600) {
			debugShowMessageDialog(DEBUG_MSG_RANGE_5_3600);
			UIManager::reloadElement("id_system_fake_remaining_battery_time_to_empty", false);
			*outErr = DEBUG_ERROR_VALIDATION_FAILED;
		}
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_fake_remaining_battery_start") == 0) {
		paf::ui::Widget *parent = widget->m_parent;
		paf::ui::Widget *levelItem = parent->FindChild(
			paf::IDParam(paf::string("id_system_fake_remaining_battery_current_level")), 0);
		paf::ui::TextBox *levelBox = findMenuItemTextBox(levelItem);
		paf::wstring levelStr;
		if (levelBox != NULL)
			levelBox->GetString(levelStr);
		paf::string levelUtf8;
		paf::common::Utf16ToUtf8(levelStr, &levelUtf8);
		SceUInt32 levelPct = static_cast<SceUInt32>(sce_paf_atoi(levelUtf8.c_str()));

		paf::ui::Widget *timeItem = parent->FindChild(
			paf::IDParam(paf::string("id_system_fake_remaining_battery_time_to_empty")), 0);
		paf::ui::TextBox *timeBox = findMenuItemTextBox(timeItem);
		paf::wstring timeStr;
		if (timeBox != NULL)
			timeBox->GetString(timeStr);
		paf::string timeUtf8;
		paf::common::Utf16ToUtf8(timeStr, &timeUtf8);
		SceInt32 timeSec = sce_paf_atoi(timeUtf8.c_str());

		DebugBatteryFakeStatus fakeStatus;
		fakeStatus.size = sizeof(fakeStatus);
		fakeStatus.remainCapacity = (2210u * levelPct) / 100u;
		fakeStatus.fullCapacity = 2210;
		fakeStatus.timeToEmptyUs = 1000000 * timeSec;
		SceSize sz = fakeStatus.size;
		*outErr = _vshPowerSetBatteryFakeStatus(&fakeStatus, &sz);
		if (*outErr == 0)
			UIManager::backToPage(NULL, false);
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_app_crash_test") == 0) {
		volatile SceInt32 *nullPtr = NULL;
		*outErr = *nullPtr;
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_app_crash_test2") == 0) {
		*outErr = sceAppMgrLaunchAppByName(0x60000, "NPXS10016", "debug::crash_test");
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_fake_avls_timer_sec") == 0) {
		SceInt32 secs = sce_paf_atoi(value);
		if (static_cast<SceUInt32>(secs) <= 100000u) {
			if (secs > 0 && !s_avlsTimerSetEnabled) {
				UIManager::enableElement("id_system_fake_avls_timer_set");
				s_avlsTimerSetEnabled = true;
			} else if (secs == 0 && s_avlsTimerSetEnabled) {
				UIManager::disableElement("id_system_fake_avls_timer_set");
				s_avlsTimerSetEnabled = false;
			}
		} else {
			debugShowMessageDialog(DEBUG_MSG_RANGE_0_100000);
			UIManager::reloadElement(elementId, false);
			if (s_avlsTimerSetEnabled) {
				UIManager::disableElement("id_system_fake_avls_timer_set");
				s_avlsTimerSetEnabled = false;
			}
			*outErr = DEBUG_ERROR_VALIDATION_FAILED;
		}
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_fake_avls_timer_set") == 0) {
		Element *secElem = SceSystemSettingsCore_15E54A2D("id_system_fake_avls_timer_sec");
		SceInt32 secs = 0;
		if (secElem != NULL)
			secs = sce_paf_atoi(SceAppSettings_DDFAF536(secElem)->c_str());
		*outErr = sceAVConfigChangeReg(3, secs, 0);
		if (*outErr == 0)
			UIManager::backToPage(NULL, false);
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_mc_emulation") == 0) {
		showMcEmulationRestartDialog(sce_paf_atoi(value));
		*outErr = DEBUG_ERROR_VALIDATION_FAILED;
		return true;
	}
#if FW_TYPE_TOOL
	if (sce_paf_strcmp(elementId, "id_system_analog_stick_check_target") == 0) {
		SceInt32 t = sce_paf_atoi(value);
		int target = (t >= 0 && t <= 3) ? t : 0;
		*outErr = sceCtrlSetAnalogStickCheckTarget(target);
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_analog_stick_check_mode") == 0) {
		SceInt32 m = sce_paf_atoi(value);
		int mode = (m == 1) ? 1 : 0;
		*outErr = sceCtrlSetAnalogStickCheckMode(mode);
		return true;
	}
#endif
	if (sce_paf_strcmp(elementId, "id_system_format_marlin_personal_data") == 0) {
		debugStartFormatWithProgress(0);
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_format_teleport_list_data") == 0) {
		debugStartFormatWithProgress(6);
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_force_rebuild_all_sys_db") == 0) {
		debugStartFormatWithProgress(1);
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_force_rebuild_application_db") == 0) {
		debugStartFormatWithProgress(2);
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_force_rebuild_photo_db") == 0) {
		debugStartFormatWithProgress(3);
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_force_rebuild_music_db") == 0) {
		debugStartFormatWithProgress(4);
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_force_rebuild_video_db") == 0) {
		debugStartFormatWithProgress(5);
		return true;
	}
	if (sce_paf_strcmp(elementId, "_ok") == 0 &&
	    widget->m_parent->m_name.GetIDHash() ==
		    paf::IDParam(paf::string("id_system_restore_debug_settings")).GetIDHash()) {
		*outErr = SceSystemSettingsCore_51A8F9FA()->setInt("/CONFIG/SYSTEM/init_settings", 48);
		if (*outErr == 0)
			SceShellUtil_636544FB(0);
		return true;
	}
#if FW_TYPE_TOOL
	if (sce_paf_strcmp(elementId, "id_system_gpi_switch") == 0) {
		SceUInt32 val = sce_paf_strtoul(value, NULL, 16);
		*outErr = SceSystemSettingsCore_51A8F9FA()->setInt("/DEVENV/TOOL/gpi_switch",
								   static_cast<SceInt32>(val));
		return true;
	}
#endif
	if (sce_paf_strcmp(elementId, "id_system_auto_standby") == 0) {
		SceInt32 interval = 0;
		if (sce_paf_strcmp(value, "0") == 0) {
			*outErr = SceSystemSettingsCore_51A8F9FA()->setInt("/CONFIG/POWER_SAVING/suspend_interval", 0);
		} else {
			*outErr = SceSystemSettingsCore_51A8F9FA()->remove("/CONFIG/POWER_SAVING/suspend_interval");
			*outErr = SceSystemSettingsCore_51A8F9FA()->getInt("/CONFIG/POWER_SAVING/suspend_interval",
									   &interval);
		}
		*outErr = sceAVConfigSetAutoSuspend(interval);
		return true;
	}
#if FW_TYPE_TOOL
	if (sce_paf_strcmp(elementId, "id_system_debug_network_clock") == 0) {
		if (sce_paf_strcmp(value, "1") == 0)
			UIManager::open("debug_settings_network_clock.xml", NULL, 0);
		else
			*outErr = debugAdClockReset();
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_debug_network_clock_ok_button") == 0) {
		*outErr = debugAdClockOnButton(false);
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_debug_network_clock_cancel_button") == 0) {
		*outErr = debugAdClockOnButton(true);
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_reset_network_clock") == 0) {
		*outErr = debugAdClockResetNetwork();
		if (*outErr == 0) {
			*outErr = debugAdClockReset();
			if (*outErr == 0)
				UIManager::reloadElement("id_system_debug_network_clock", false);
		}
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_region_settings") == 0) {
		showRegionRestartDialog(sce_paf_atoi(value));
		*outErr = DEBUG_ERROR_VALIDATION_FAILED;
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_fake_registry_error_enable") == 0) {
		paf::ui::Widget *parent = widget->m_parent;
		paf::ui::Widget *codeItem = parent->FindChild(
			paf::IDParam(paf::string("id_system_fake_registry_error_code")), 0);
		paf::ui::TextBox *codeBox = findMenuItemTextBox(codeItem);
		paf::wstring codeStr;
		if (codeBox != NULL)
			codeBox->GetString(codeStr);
		paf::string codeUtf8;
		paf::common::Utf16ToUtf8(codeStr, &codeUtf8);
		SceUInt32 errCode = sce_paf_strtoul(codeUtf8.c_str(), NULL, 16);
		*outErr = SceSystemSettingsCore_51A8F9FA()->setInt("/DEVENV/TOOL/error_masquerade",
								   static_cast<SceInt32>(errCode));

		paf::ui::Widget *cntItem = parent->FindChild(
			paf::IDParam(paf::string("id_system_fake_registry_error_counter")), 0);
		paf::ui::TextBox *cntBox = findMenuItemTextBox(cntItem);
		paf::wstring cntStr;
		if (cntBox != NULL)
			cntBox->GetString(cntStr);
		paf::string cntUtf8;
		paf::common::Utf16ToUtf8(cntStr, &cntUtf8);
		SceInt32 cnt = sce_paf_atoi(cntUtf8.c_str());
		*outErr = SceSystemSettingsCore_51A8F9FA()->setInt("/DEVENV/TOOL/error_countdown", cnt);
		SceShellUtil_636544FB(0);
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_dualshock4_usb_control") == 0) {
		showDs4UsbRestartDialog(sce_paf_atoi(value));
		*outErr = DEBUG_ERROR_VALIDATION_FAILED;
		return true;
	}
#endif
	return false;
}

bool DebugSystemPage::onUpdateValue(SceInt32 *outErr, const char *elementId,
				    const char *value, paf::ui::Widget *widget)
{
	*outErr = 0;
#if FW_TYPE_TOOL
	if (sce_paf_strcmp(elementId, "id_system_trc_check_notifications") == 0) {
		*outErr = vshAppMgrDebugSettingNotifyUpdate(3);
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_gpi_switch") == 0) {
		UIManager::reloadElement(elementId, false);
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_system_fake_registry_error_code") == 0) {
		char buf[12];
		sce_paf_memset(buf, 0, sizeof(buf));
		SceUInt32 code = sce_paf_strtoul(value, NULL, 16) + 0x800D0000u;
		sce_paf_snprintf(buf, 11, "0x%08X", code);
		if (widget != NULL && widget->IsInherit(paf::ui::TextBox::TypeName())) {
			paf::ui::TextBox *textBox = static_cast<paf::ui::TextBox *>(widget);
			textBox->SetMaxLength(10);
			paf::wstring wstr;
			paf::common::Utf8ToUtf16(buf, &wstr);
			textBox->SetString(wstr);
		}
		Element *elem = SceSystemSettingsCore_15E54A2D(elementId);
		if (elem != NULL)
			SceAppSettings_736A13B1(elem, buf);
		if (code == 0x800D0000u && s_fakeRegErrEnableEnabled) {
			UIManager::disableElement("id_system_fake_registry_error_enable");
			s_fakeRegErrEnableEnabled = false;
		} else if (code != 0x800D0000u && !s_fakeRegErrEnableEnabled) {
			UIManager::enableElement("id_system_fake_registry_error_enable");
			s_fakeRegErrEnableEnabled = true;
		}
		return true;
	}
#else
	(void)elementId;
	(void)value;
	(void)widget;
#endif
	return false;
}
