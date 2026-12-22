/*
 * Debug settings — DebugNetworkPage (0x8103c980..0x8103cca4 CEX;
 * TOOL adds id_network_emulation_type/if -> sceNetEmulationSet).
 */
#include "debug_settings_plugin.h"
#include <std/string.h>
#include <std/string>
#include <widget/w_text_box.h>
#include <registry_data_accessor.h>
#if FW_TYPE_TOOL
#include <libnet/netinternal.h>
#endif

#define DEBUG_ERROR_VALIDATION_FAILED ((SceInt32)0x8010084C)
#define DEBUG_MSG_ENTER_3_LETTERS     0xA5A41413u

#if FW_TYPE_TOOL
SceInt32 debugApplyNetEmulation(void)
{
	SceNetEmulationParam zeroParam;
	sce_paf_memset(&zeroParam, 0, sizeof(zeroParam));
	sceNetEmulationSet(&zeroParam, 1);
	sceNetEmulationSet(&zeroParam, 2);

	SceInt32 emuType = 0;
	SceSystemSettingsCore_51A8F9FA()->getInt("/CONFIG/NET/emulation_type", &emuType);
	SceInt32 emuIf = 0;
	SceInt32 ret = SceSystemSettingsCore_51A8F9FA()->getInt("/CONFIG/NET/emulation_if", &emuIf);

	if (emuType > 0 && emuType <= 4) {
		SceNetEmulationParam param;
		sce_paf_memset(&param, 0, sizeof(param));
		param.option_number = (SceUInt16)emuType;
		if ((emuIf & 1) != 0)
			ret = sceNetEmulationSet(&param, 1);
		if ((emuIf & 2) != 0)
			ret = sceNetEmulationSet(&param, 2);
	}
	return ret;
}
#endif

DebugNetworkPage::DebugNetworkPage() {}
DebugNetworkPage::~DebugNetworkPage() {}

bool DebugNetworkPage::onCheckVisible(SceInt32 *outErr, const char *elementId, bool *outVisible)
{
	*outErr = 0;
	if (sce_paf_strcmp(elementId, "id_network_dns_for_3g_connection") != 0)
		return false;
	if (*outVisible)
		*outVisible = isDebug3GModel();
	return true;
}

bool DebugNetworkPage::onPostCreate(SceInt32 *outErr, const char *elementId, paf::ui::Widget *widget)
{
	*outErr = 0;
	if (sce_paf_strcmp(elementId, "id_network_dns_for_3g_connection") == 0 ||
	    sce_paf_strcmp(elementId, "id_network_nat_traversal_info") == 0) {
		debugAdjustButtonLayout(widget);
	}

	if (sce_paf_strncmp(elementId, "id_network_dns_for_3g_connection_", 33) == 0) {
		paf::ui::TextBox::ImeParam imeParam;
		if (widget->FindChild(paf::IDParam(paf::string("menuitem_value")), 0) != NULL) {
			paf::ui::Widget *child = widget->FindChild(paf::IDParam(paf::string("menuitem_value")), 0);
			if (child->IsInherit(paf::ui::TextBox::TypeName())) {
				paf::ui::TextBox *textBox = static_cast<paf::ui::TextBox *>(
					widget->FindChild(paf::IDParam(paf::string("menuitem_value")), 0));
				if (textBox != NULL) {
					textBox->GetImeParam(imeParam);
					imeParam.filter = debugIpAddressTextFilter;
					textBox->SetImeParam(imeParam);
				}
			}
		}
		return true;
	}

	if (sce_paf_strcmp(elementId, "id_network_user_custom_nat_traversal_info") == 0) {
		debugCreateNatTraversalInfoWidget(widget);
		return true;
	}

	return false;
}

bool DebugNetworkPage::onSetValue(SceInt32 *outErr, const char *elementId,
				  const char *value, paf::ui::Widget *widget)
{
	(void)widget;
	*outErr = 0;
	if (sce_paf_strcmp(elementId, "id_network_psp_adhoc_ssid_prefix") != 0)
		return false;
	if (sce_paf_strlen(value) != 3) {
		debugShowMessageDialog(DEBUG_MSG_ENTER_3_LETTERS);
		UIManager::reloadElement(elementId, false);
		*outErr = DEBUG_ERROR_VALIDATION_FAILED;
	}
	return true;
}

bool DebugNetworkPage::onUpdateValue(SceInt32 *outErr, const char *elementId,
				     const char *value, paf::ui::Widget *widget)
{
	(void)value;
	(void)widget;
	*outErr = 0;
#if FW_TYPE_TOOL
	if (sce_paf_strcmp(elementId, "id_network_emulation_type") == 0 ||
	    sce_paf_strcmp(elementId, "id_network_emulation_if") == 0) {
		*outErr = debugApplyNetEmulation();
		return true;
	}
#else
	(void)elementId;
#endif
	return false;
}
