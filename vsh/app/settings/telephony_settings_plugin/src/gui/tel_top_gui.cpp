#include <stddef.h>
#include <std/string.h>
#include <appmgr.h>
#include <common/encoded_string.h>
#include <timer/timer.h>
#include <widget/w_plane.h>
#include <kernel/appmgr.h>
#include <widget/w_list_view.h>
#include "tel_top_gui.h"

namespace telephony {
namespace settings {

namespace {

enum {
	kEventPageOpened = 0x1000A,
	kEventPageClosed = 0x1000B,
	kEventApnSelected = 0x1000E,
	kEventSimSelected = 0x1000F,
	kEventOperatorSelected = 0x10010,
	kEventWwanOn = 0x10011,
	kEventWwanOff = 0x10012,
	kEventError = 0x10020,
	kEventDataRoamingChanged = 0x1002A,
	kEventSimUnlockSelected = 0x1002C,
	kEventTopPageActivated = 0x1004F
};

struct TopMenuItemState {
	int index;
	int state;
	const char *elementId;
};

static const char *kElemOperatorSettings = "telephony_operator_settings_button";
static const char *kElemDataRoaming = "switch_data_roaming";
static const char *kElemGenConn = "switch_generation_connection";
static const char *kElemSimUnlock = "telephony_sim_unlock_button";
static const char *kElemApnSettings = "telephony_apn_settings_button";
static const char *kElemSimSettings = "telephony_sim_settings_button";
static const char *kElemFirmUpdate = "telephony_firm_update_button";

static TopMenuItemState s_topMenuItems[7] = {
	{ 0, 0x1002, kElemOperatorSettings },
	{ 1, 2, kElemDataRoaming },
	{ 2, 2, kElemGenConn },
	{ 3, 3, kElemSimUnlock },
	{ 4, 3, kElemApnSettings },
	{ 5, 2, kElemSimSettings },
	{ 6, 3, kElemFirmUpdate }
};

} /* namespace */

/* 0x81108D9C */
TelTopGui::TelTopGui()
	: TelGuiObservable("SceTelSetTopGui"),
	  m_client(NULL), m_opened(false), m_activated(false)
{
	for (unsigned int i = 0; i < 7; ++i) {
		switch (i) {
		case 0:
			s_topMenuItems[i].state = 0x1002;
			break;
		case 1:
		case 2:
		case 5:
			s_topMenuItems[i].state = 2;
			break;
		case 3:
		case 4:
		case 6:
			s_topMenuItems[i].state = 3;
			break;
		default:
			break;
		}
	}
}

/* 0x81108E3A / 0x81108EAA */
TelTopGui::~TelTopGui()
{
}

/* 0x81108EBA */
const char *TelTopGui::GetPageId()
{
	paf::string arg = GetPlugin()->GetArg("arg", NULL);

	if (arg == "telephony_top_cs")
		return "telephony_top_cs";
	return "telephony_top";
}

/* 0x81108F8A */
void TelTopGui::Open(const void *param)
{
	(void)param;
	if (m_activated) {
		paf::IDParam clipId(0xCE561ED6u); /* "list_view_clip_area" */
		paf::ui::Plane *clip = NULL;

		if (m_page->FindChild(clipId, 0) != NULL &&
		    m_page->FindChild(clipId, 0)->IsInherit(paf::ui::Plane::TypeName())) {
			clip = static_cast<paf::ui::Plane *>(m_page->FindChild(clipId, 0));
		}
		if (clip != NULL) {
			paf::Timer *timer = new paf::Timer(0.0f, 0, 0, -1, NULL);

			clip->Show(2, timer, NULL, 0.0f);
		}
	}
	m_opened = true;
}

/* 0x811091B6 */
void TelTopGui::Close()
{
	m_opened = false;
}

/* 0x811091BE */
void TelTopGui::Update(const void *param)
{
	const TelTopGuiUpdateParam *p = static_cast<const TelTopGuiUpdateParam *>(param);
	TopMenuItemState &item = s_topMenuItems[p->itemIndex];

	if (p->state == 0x1000) {
		item.state |= 0x1000;
	} else {
		if (item.state == p->state)
			return;
		item.state = p->state;
	}
	UIManager::reloadElement(item.elementId, false);
}

/* 0x811091F8 */
int TelTopGui::Initialize(TelSetShellServiceClientWrapper *client)
{
	RegisterHandler(this);
	m_client = client;
	return 0;
}

/* 0x8110111C (shared) */
int TelTopGui::Terminate()
{
	UnregisterHandler(this);
	return 0;
}

/* 0x81104E60 (shared) */
void TelTopGui::OnPageOpen()
{
	paf::string pageId(GetPageId());
	TelPageEvent ev(kEventPageOpened, -1, -1, pageId);

	NotifyObservers(ev);
}

/* 0x81107494 (shared) */
void TelTopGui::OnPageClose()
{
	paf::string pageId(GetPageId());
	TelPageEvent ev(kEventPageClosed, -1, -1, pageId);

	NotifyObservers(ev);
}

/* 0x8110920A */
void TelTopGui::OnPageActivate(const char *pageId, SceInt32 type, paf::ui::Scene *page)
{
	(void)pageId;
	(void)type;
	(void)page;
	if (!m_opened) {
		paf::IDParam clipId(0xCE561ED6u); /* "list_view_clip_area" */
		paf::ui::Plane *clip = NULL;

		if (m_page->FindChild(clipId, 0) != NULL &&
		    m_page->FindChild(clipId, 0)->IsInherit(paf::ui::Plane::TypeName())) {
			clip = static_cast<paf::ui::Plane *>(m_page->FindChild(clipId, 0));
		}
		if (clip != NULL)
			clip->Hide(2, NULL, NULL, 0.0f);
	}
	m_activated = true;
	paf::string id(GetPageId());
	TelPageEvent ev(kEventTopPageActivated, -1, -1, id);

	NotifyObservers(ev);
}

/* 0x811094B6 */
void TelTopGui::OnPageDeactivate(const char *pageId, SceInt32 type, paf::ui::Scene *page)
{
	(void)pageId;
	(void)type;
	(void)page;
	m_activated = false;
}

/* 0x811094BE */
SceInt32 TelTopGui::OnCheckVisible(const char *elementId, bool *outVisible)
{
	*outVisible = true;
	for (unsigned int i = 0; i < 7; ++i) {
		if (sce_paf_strncmp(elementId, s_topMenuItems[i].elementId,
				    sce_paf_strlen(elementId)) == 0) {
			*outVisible = (s_topMenuItems[i].state != 3);
		}
	}
	return 0;
}

/* 0x81109520 */
const wchar_t *TelTopGui::GetFlightModeDescription()
{
	bool wwan = false;
	bool flight = false;

	if (m_client->IsEnableWwan(&wwan) != 0 || !wwan)
		return NULL;
	if (m_client->GetFlightMode(&flight) != 0 || !flight)
		return NULL;
	return GetPlugin()->GetString(paf::IDParam(0x72209FA4u)); /* "msg_not_connected_airplanemode" */
}

/* 0x811095E8 */
SceInt32 TelTopGui::OnPreCreate(const char *elementId, Element *element)
{
	if (sce_paf_strncmp(elementId, "switch_generation_connection",
			    sce_paf_strlen("switch_generation_connection")) == 0) {
		bool enabled = false;
		int err = m_client->IsEnableWwan(&enabled);

		if (err != 0) {
			TelEventInfo ev(kEventError, err, -1);

			NotifyObservers(ev);
			return 0;
		}
		SceAppSettings_5FD4997E(element, "value", enabled ? "1" : "0");
		const wchar_t *desc = GetFlightModeDescription();
		paf::common::EncodedString enc;
		ScePafMisc_DCBA2BD4(&enc, desc, paf::common::EncodedString::Encoding_Utf16);
		SceAppSettings_5FD4997E(element, "description", ScePafMisc_A7C6AF5C(&enc));
		ScePafMisc_B45A7521(&enc);
	} else if (sce_paf_strncmp(elementId, "switch_data_roaming",
				   sce_paf_strlen("switch_data_roaming")) == 0) {
		bool enabled = false;

		if (m_client->GetDataRoaming(&enabled) == 0)
			SceAppSettings_5FD4997E(element, "value", enabled ? "1" : "0");
	}
	return 0;
}

/* 0x81109716 */
SceInt32 TelTopGui::OnPostCreate(const char *elementId, paf::ui::Widget *widget)
{
	(void)widget;
	for (unsigned int i = 0; i < 7; ++i) {
		if (sce_paf_strncmp(elementId, s_topMenuItems[i].elementId,
				    sce_paf_strlen(elementId)) == 0) {
			if (s_topMenuItems[i].index == 6 && s_topMenuItems[i].state == 2) {
				paf::ui::Widget *parent = m_page->m_parent;
				paf::IDParam listId("list_view");
				paf::ui::Widget *w = parent->FindChild(listId, 0);

				if (w != NULL && w->IsInherit(paf::ui::ListView::TypeName())) {
					paf::ui::ListView *lv =
						static_cast<paf::ui::ListView *>(w);

					lv->SetFocus(0, 0,
						     paf::ui::ListView::FOCUS_ALIGN_TYPE_HEAD,
						     NULL);
				}
			}

			int state = s_topMenuItems[i].state;

			if ((state & 0x1000) != 0) {
				s_topMenuItems[i].state = state & ~0x1000;
				if (s_topMenuItems[i].index == 0) {
					bool wwan = false;
					bool flight = false;

					if (m_client->IsEnableWwan(&wwan) != 0)
						wwan = false;
					if (m_client->GetFlightMode(&flight) != 0)
						flight = true;
					if (!wwan || flight)
						UIManager::disableElement(elementId);
					else
						UIManager::enableElement(elementId);
				}
				break;
			}
			if (state == 3) {
				UIManager::disableElement(s_topMenuItems[i].elementId);
				return 0;
			}
			if (state == 2) {
				UIManager::enableElement(s_topMenuItems[i].elementId);
				return 0;
			}
		}
	}
	return 0;
}

/* 0x81109A2E */
SceInt32 TelTopGui::OnPress(const char *elementId, const char *newValue, paf::ui::Widget *widget)
{
	(void)widget;
	if (sce_paf_strncmp(elementId, "switch_generation_connection",
			    sce_paf_strlen("switch_generation_connection")) == 0) {
		if (*newValue == '0') {
			TelEventInfo ev(kEventWwanOff, -1, -1);

			NotifyObservers(ev);
		} else if (*newValue == '1') {
			TelEventInfo ev(kEventWwanOn, -1, -1);

			NotifyObservers(ev);
		}
	} else if (sce_paf_strncmp(elementId, "telephony_apn_settings_button",
				   sce_paf_strlen("telephony_apn_settings_button")) == 0) {
		TelEventInfo ev(kEventApnSelected, -1, -1);

		NotifyObservers(ev);
	} else if (sce_paf_strncmp(elementId, "telephony_sim_settings_button",
				   sce_paf_strlen("telephony_sim_settings_button")) == 0) {
		TelEventInfo ev(kEventSimSelected, -1, -1);

		NotifyObservers(ev);
	} else if (sce_paf_strncmp(elementId, "telephony_operator_settings_button",
				   sce_paf_strlen("telephony_operator_settings_button")) == 0) {
		bool wwan = false;
		bool flight = false;

		if (m_client->IsEnableWwan(&wwan) != 0)
			wwan = false;
		if (m_client->GetFlightMode(&flight) != 0)
			flight = true;
		if (wwan && !flight) {
			TelEventInfo ev(kEventOperatorSelected, -1, -1);

			NotifyObservers(ev);
		}
	} else if (sce_paf_strncmp(elementId, "switch_data_roaming",
				   sce_paf_strlen("switch_data_roaming")) == 0) {
		if (*newValue == '0') {
			TelEventInfo ev(kEventDataRoamingChanged, 0, -1);

			NotifyObservers(ev);
		} else if (*newValue == '1') {
			TelEventInfo ev(kEventDataRoamingChanged, 1, -1);

			NotifyObservers(ev);
		}
	} else if (sce_paf_strncmp(elementId, "telephony_sim_unlock_button",
				   sce_paf_strlen("telephony_sim_unlock_button")) == 0) {
		TelEventInfo ev(kEventSimUnlockSelected, -1, -1);

		NotifyObservers(ev);
	} else if (sce_paf_strncmp(elementId, "telephony_firm_update_button",
				   sce_paf_strlen("telephony_firm_update_button")) == 0) {
		return sceAppMgrLaunchAppByName(0x60000, "NPXS10016", "updater::com");
	}
	return 0;
}

} /* namespace settings */
} /* namespace telephony */
