#include <stddef.h>
#include <std/string.h>
#include <widget/w_plane.h>
#include "tel_operator_settings_top_gui.h"
#include "../common/tel_set_operator_profile.h"

namespace telephony {
namespace settings {

namespace {

enum {
	kEventPageOpened = 0x1000A,
	kEventPageClosed = 0x1000B,
	kEventOperatorAutoSelected = 0x10028,
	kEventOperatorManualSelected = 0x10029
};

} /* namespace */

/* 0x81107200 */
TelOperatorSettingsTopGui::TelOperatorSettingsTopGui()
	: TelGuiObservable("SceTelSetOpeSetTopGui"), m_isManual(false), m_client(NULL)
{
}

/* 0x81107266 / 0x811072D6 */
TelOperatorSettingsTopGui::~TelOperatorSettingsTopGui()
{
}

/* 0x811072E6 */
const char *TelOperatorSettingsTopGui::GetPageId()
{
	return "telephony_operator_settings_top";
}

/* 0x811072F0 */
void TelOperatorSettingsTopGui::Open(const void *param)
{
	(void)param;
	UIManager::open("telephony_misc_gui.xml", GetPageId(), 0);
}

/* 0x8110730E */
void TelOperatorSettingsTopGui::Close()
{
}

/* 0x81107310 */
void TelOperatorSettingsTopGui::Update(const void *param)
{
	(void)param;
	m_client->IsManualNetworkSelection(&m_isManual);
	UIManager::reloadElement("button_operator_settings_auto", false);
	UIManager::reloadElement("button_operator_settings_manual", false);
}

/* 0x81107340 */
void TelOperatorSettingsTopGui::OnPageOpen()
{
	bool isManual = false;
	bool manual = false;

	if (m_client->IsManualNetworkSelection(&manual) != 0) {
		manual = false;
	} else if (manual) {
		if (IsUseDebugSettings()) {
			isManual = true;
		} else {
			bool plmnModeBit = false;

			if (m_client->GetPlmnModeBit(&plmnModeBit) != 0) {
				plmnModeBit = false;
			} else if (plmnModeBit) {
				isManual = true;
			}
		}
	}
	m_isManual = isManual;

	paf::string pageId(GetPageId());
	TelStringObject pageObj(pageId);
	TelPageEvent ev(kEventPageOpened, -1, -1, pageObj.GetString());

	NotifyObservers(ev);
}

/* 0x81107494 */
void TelOperatorSettingsTopGui::OnPageClose()
{
	paf::string pageId(GetPageId());
	TelPageEvent ev(kEventPageClosed, -1, -1, pageId);

	NotifyObservers(ev);
}

/* 0x81107596 */
SceInt32 TelOperatorSettingsTopGui::OnPostCreate(const char *elementId, paf::ui::Widget *widget)
{
	SceInt32 ret = 0;

	if (sce_paf_strncmp(elementId, "button_operator_settings_auto",
			    sce_paf_strlen("button_operator_settings_auto")) == 0) {
		paf::IDParam iconId(0x202F570Cu); /* "menuitem_icon" */
		paf::ui::Plane *icon = NULL;

		if (widget->FindChild(iconId, 0) != NULL &&
		    widget->FindChild(iconId, 0)->IsInherit(paf::ui::Plane::TypeName())) {
			icon = static_cast<paf::ui::Plane *>(widget->FindChild(iconId, 0));
		}
		if (m_isManual)
			icon->Hide(2, NULL, NULL, 0.0f);
		else
			icon->Show(2, NULL, NULL, 0.0f);
	} else if (sce_paf_strncmp(elementId, "button_operator_settings_manual",
				   sce_paf_strlen("button_operator_settings_manual")) == 0) {
		paf::IDParam iconId(0x202F570Cu); /* "menuitem_icon" */
		paf::ui::Plane *icon = NULL;

		if (widget->FindChild(iconId, 0) != NULL &&
		    widget->FindChild(iconId, 0)->IsInherit(paf::ui::Plane::TypeName())) {
			icon = static_cast<paf::ui::Plane *>(widget->FindChild(iconId, 0));
		}
		if (m_isManual)
			icon->Show(2, NULL, NULL, 0.0f);
		else
			icon->Hide(2, NULL, NULL, 0.0f);

		bool enableManual = false;

		if (IsUseDebugSettings()) {
			enableManual = true;
		} else {
			bool plmnModeBit = false;

			if (m_client->GetPlmnModeBit(&plmnModeBit) == 0 && plmnModeBit)
				enableManual = true;
		}
		if (enableManual)
			ret = UIManager::enableElement(elementId);
		else
			ret = UIManager::disableElement(elementId);
	}
	return ret;
}

/* 0x811079DA */
SceInt32 TelOperatorSettingsTopGui::OnPress(const char *elementId, const char *newValue,
					    paf::ui::Widget *widget)
{
	(void)newValue;
	(void)widget;
	if (sce_paf_strncmp(elementId, "button_operator_settings_auto",
			    sce_paf_strlen("button_operator_settings_auto")) == 0) {
		if (m_isManual) {
			TelEventInfo ev(kEventOperatorAutoSelected, -1, -1);

			NotifyObservers(ev);
		}
	} else if (sce_paf_strncmp(elementId, "button_operator_settings_manual",
				   sce_paf_strlen("button_operator_settings_manual")) == 0) {
		TelEventInfo ev(kEventOperatorManualSelected, -1, -1);

		NotifyObservers(ev);
	}
	return 0;
}

/* 0x811091F8 (shared) */
int TelOperatorSettingsTopGui::Initialize(TelSetShellServiceClientWrapper *client)
{
	RegisterHandler(this);
	m_client = client;
	return 0;
}

/* 0x8110111C (shared) */
int TelOperatorSettingsTopGui::Terminate()
{
	UnregisterHandler(this);
	return 0;
}

} /* namespace settings */
} /* namespace telephony */
