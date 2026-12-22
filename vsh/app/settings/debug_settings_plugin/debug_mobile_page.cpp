/*
 * Debug settings — DebugMobilePage, DebugSecretKeyListener, debugMobileUsbSetting
 * (0x8103c00c..0x8103c956, 0x8103f5b4..0x8103f70c, 0x8103f9c0 CEX).
 */
#include "debug_settings_plugin.h"
#include <std/string.h>
#include <std/stdlib.h>
#include <std/string>
#include <common/shared_ptr.h>
#include <common/string_util.h>
#include <inputdevice/inputdevice.h>
#include <inputdevice/pad.h>
#include <widget/w_text.h>
#include <registry_data_accessor.h>
#include <telephony_internal.h>
#include <vshbridge.h>

extern "C" {
int SceShellUtil_636544FB(int flags);
}

#define DEBUG_TEMPLATE_INFO_TEXT    0x43C1F1A8u
#define DEBUG_ID_INFO_TEXT          0xE9619763u
#define DEBUG_SECRET_KEY_MASK       0x00000504u /* 1284 = L + R + SELECT */

class DebugSecretKeyListener : public paf::inputdevice::InputGestureListener {
public:
	DebugSecretKeyListener(SceUInt32 keyMask, void (*callback)(void))
		: m_keyMask(keyMask), m_callback(callback), m_triggered(false)
	{
		Init();
	}

	virtual ~DebugSecretKeyListener() {}

	virtual void OnUpdate(const paf::inputdevice::Data *data)
	{
		if (data->m_pad_data->buttons == m_keyMask && !m_triggered) {
			m_triggered = true;
			if (m_callback != NULL)
				m_callback();
		}
	}

	bool isTriggered(void) const { return m_triggered; }

private:
	SceUInt32 m_keyMask;
	void (*m_callback)(void);
	bool m_triggered;
};

static paf::common::SharedPtr<DebugSecretKeyListener> s_secretKeyListener;
static SceInt32 s_carrierTestInfoDetail = 0;

static void onSecretKeyTriggered(void)
{
	UIManager::reloadPage(false, NULL);
}

static SceInt32 debugMobileUsbSetting(const char *elementId, const char *value)
{
	if (sce_paf_strcmp(elementId, "id_mobile_usb_setting") == 0) {
		if (sce_paf_strcmp(value, "0") != 0)
			return sceTelephonyInternalEnableUsbSetting();
		else
			return sceTelephonyInternalDisableUsbSetting();
	}
	return 0;
}

DebugMobilePage::DebugMobilePage() {}
DebugMobilePage::~DebugMobilePage() {}

bool DebugMobilePage::onPageInit(const char *pageId, SceInt32 mode, paf::ui::Scene *scene)
{
	(void)scene;
	if (sce_paf_strcmp(pageId, "id_mobile") == 0) {
		if (mode == 1)
			UIManager::reloadElement("id_mobile_carrier_test_mode", false);
		return true;
	}
	if (sce_paf_strcmp(pageId, "id_mobile_telephony_registry") == 0) {
		if (!isDebugMenuAllowed(1) && mode == 0) {
			paf::common::SharedPtr<DebugSecretKeyListener> listener(
				new DebugSecretKeyListener(DEBUG_SECRET_KEY_MASK, onSecretKeyTriggered));
			s_secretKeyListener = listener;
		}
		return true;
	}
	return false;
}

bool DebugMobilePage::onPageActivate(const char *pageId, SceInt32 mode, paf::ui::Scene *scene)
{
	(void)mode;
	(void)scene;
	if (sce_paf_strcmp(pageId, "id_mobile_telephony_registry") != 0)
		return false;
	if (!isDebugMenuAllowed(1)) {
		paf::common::SharedPtr<paf::inputdevice::InputListener> base(s_secretKeyListener);
		paf::inputdevice::AddInputListener(base);
	}
	return true;
}

bool DebugMobilePage::onPageDeactivate(const char *pageId, SceInt32 mode, paf::ui::Scene *scene)
{
	(void)scene;
	if (sce_paf_strcmp(pageId, "id_mobile_telephony_registry") != 0)
		return false;
	if (!isDebugMenuAllowed(1) && s_secretKeyListener.get() != NULL) {
		paf::common::SharedPtr<paf::inputdevice::InputListener> base(s_secretKeyListener);
		paf::inputdevice::DelInputListener(base);
		if (mode == 1)
			s_secretKeyListener.reset();
	}
	return true;
}

bool DebugMobilePage::onCheckVisible(SceInt32 *outErr, const char *elementId, bool *outVisible)
{
	*outErr = 0;
	if (sce_paf_strncmp(elementId, "id_telephony_registry_", 22) != 0)
		return false;
	if (!isDebugMenuAllowed(1)) {
		const char *suffix = elementId + 22;
		if ((sce_paf_strcmp(suffix, "use_debug_settings") == 0 ||
		     sce_paf_strcmp(suffix, "is_com_exist") == 0 ||
		     sce_paf_strcmp(suffix, "target_operator") == 0 ||
		     sce_paf_strcmp(suffix, "product_target_operator") == 0 ||
		     sce_paf_strcmp(suffix, "antenna_disp_type") == 0 ||
		     sce_paf_strcmp(suffix, "uid") == 0) &&
		    s_secretKeyListener.get() != NULL) {
			*outVisible = s_secretKeyListener->isTriggered();
		}
	}
	return true;
}

bool DebugMobilePage::onGetValue(SceInt32 *outErr, const char *elementId, Element *elem)
{
	*outErr = 0;
	if (sce_paf_strcmp(elementId, "id_mobile_carrier_test_mode") == 0) {
		SceInt32 useDebug = 0;
		SceInt32 isComExist = 0;
		SceSystemSettingsCore_51A8F9FA()->getInt("/CONFIG/TEL/use_debug_settings", &useDebug);
		SceSystemSettingsCore_51A8F9FA()->getInt("/CONFIG/TEL/is_com_exist", &isComExist);
		if (useDebug == 1 && isComExist == 0)
			SceAppSettings_736A13B1(elem, "1");
		else
			SceAppSettings_736A13B1(elem, "0");
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_mobile_carrier_test_info_detail") == 0) {
		if (s_carrierTestInfoDetail != 0)
			SceAppSettings_736A13B1(elem, "1");
		else
			SceAppSettings_736A13B1(elem, "0");
		return true;
	}
	return false;
}

bool DebugMobilePage::onPostCreate(SceInt32 *outErr, const char *elementId, paf::ui::Widget *widget)
{
	*outErr = 0;
	if (sce_paf_strcmp(elementId, "id_mobile_delete_all_sms_msg") == 0 ||
	    sce_paf_strcmp(elementId, "id_mobile_reboot_system") == 0 ||
	    sce_paf_strcmp(elementId, "id_mobile_reboot_system_with_safe_mode") == 0) {
		debugAdjustButtonLayout(widget);
	}
	if (sce_paf_strcmp(elementId, "id_mobile_user_custom_carrier_test_info") != 0)
		return false;

	paf::string text;
	paf::Plugin *plugin = paf::Plugin::Find("debug_settings_plugin");
	paf::Plugin::TemplateOpenParam openParam;
	plugin->TemplateOpen(widget, paf::IDParam(DEBUG_TEMPLATE_INFO_TEXT), openParam);

	char *lineBuf = static_cast<char *>(sce_paf_malloc(0x101));
	for (;;) {
		sce_paf_memset(lineBuf, 0, 0x101);
		if (sceTelephonyInternalGetCarrierTestInfo(lineBuf) != 0 || sce_paf_strlen(lineBuf) == 0)
			break;
		if (text.size() + sce_paf_strlen(lineBuf) <= 0x1000)
			text.append(lineBuf);
	}
	sce_paf_free(lineBuf);

	paf::ui::Text *infoText = NULL;
	if (widget->FindChild(paf::IDParam(DEBUG_ID_INFO_TEXT), 0) != NULL) {
		paf::ui::Widget *child = widget->FindChild(paf::IDParam(DEBUG_ID_INFO_TEXT), 0);
		if (child->IsInherit(paf::ui::Text::TypeName()))
			infoText = static_cast<paf::ui::Text *>(widget->FindChild(paf::IDParam(DEBUG_ID_INFO_TEXT), 0));
	}
	if (infoText != NULL) {
		paf::wstring wstr;
		paf::common::Utf8ToUtf16(text, &wstr);
		infoText->SetString(wstr);
	}
	return true;
}

bool DebugMobilePage::onSetValue(SceInt32 *outErr, const char *elementId,
				 const char *value, paf::ui::Widget *widget)
{
	(void)widget;
	*outErr = 0;
	if (sce_paf_strcmp(elementId, "id_mobile_carrier_test_mode") == 0) {
		if (sce_paf_strcmp(value, "1") == 0) {
			*outErr = SceSystemSettingsCore_51A8F9FA()->setInt("/CONFIG/TEL/use_debug_settings", 1);
			if (*outErr != 0)
				return true;
			*outErr = SceSystemSettingsCore_51A8F9FA()->setInt("/CONFIG/TEL/is_com_exist", 0);
		} else {
			*outErr = SceSystemSettingsCore_51A8F9FA()->setInt("/CONFIG/TEL/use_debug_settings", 0);
			if (*outErr != 0)
				return true;
			*outErr = SceSystemSettingsCore_51A8F9FA()->setInt("/CONFIG/TEL/is_com_exist", 1);
		}
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_mobile_delete_all_sms_msg") == 0) {
		*outErr = sceTelephonyInternalDeleteAllSmsMessage();
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_mobile_reboot_system") == 0) {
		SceShellUtil_636544FB(0);
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_mobile_reboot_system_with_safe_mode") == 0) {
		SceUInt8 safeModeFlag = 0x11;
		vshSblSsSetNvsData(4, &safeModeFlag, 1);
		SceShellUtil_636544FB(0);
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_mobile_carrier_test_info_detail") == 0) {
		s_carrierTestInfoDetail = (sce_paf_strcmp(value, "0") != 0) ? 1 : 0;
		sceTelephonyInternalSetCarrierTestInfoDetail(s_carrierTestInfoDetail);
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_mobile_usb_setting") == 0) {
		*outErr = debugMobileUsbSetting(elementId, value);
		return true;
	}
	return false;
}
