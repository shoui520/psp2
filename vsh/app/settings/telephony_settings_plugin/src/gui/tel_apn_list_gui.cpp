#include <stddef.h>
#include <std/string.h>
#include <std/stdlib.h>
#include <common/string_util.h>
#include <common/encoded_string.h>
#include <widget/w_plane.h>
#include <generic_page/element_types.h>
#include "tel_apn_list_gui.h"

namespace telephony {
namespace settings {

namespace {

enum {
	kEventPageOpened = 0x1000A,
	kEventPageClosed = 0x1000B,
	kEventApnChanged = 0x1001B,
	kEventManualApnSelected = 0x10030
};

} /* namespace */

/* 0x8110C5DC */
TelApnListGui::TelApnListGui()
	: TelGuiObservable("SceTelSetApnListGui"), m_client(NULL), m_isInitialized(false)
{
}

/* 0x8110C670 / 0x8110C752 */
TelApnListGui::~TelApnListGui()
{
}

/* 0x8110C762 */
const char *TelApnListGui::GetPageId()
{
	return "telephony_apn_list";
}

/* 0x8110C76C */
void TelApnListGui::Open(const void *param)
{
	(void)param;
	UIManager::open("telephony_misc_gui.xml", GetPageId(), 0);
}

/* 0x8110CF80 (shared) */
void TelApnListGui::OnPageOpen()
{
	TelStringObject pageId(GetPageId());
	TelPageEvent ev(kEventPageOpened, -1, -1);
	ev.SetData(pageId);

	NotifyObservers(ev);
}

/* 0x81101128 (shared) */
void TelApnListGui::OnPageClose()
{
	TelStringObject pageId(GetPageId());
	TelPageEvent ev(kEventPageClosed, -1, -1);
	ev.SetData(pageId);

	NotifyObservers(ev);
}

/* 0x8110C78C */
void TelApnListGui::Update(const void *param)
{
	const TelApnListUpdateParam *p = static_cast<const TelApnListUpdateParam *>(param);

	int idx = 0;
	for (TelObjectList<TelOperatorApnInfo>::iterator it = m_apnList.begin();
	     it != m_apnList.end(); ++it, ++idx) {
		paf::string idStr = paf::common::FormatString("%d", idx);

		UIManager::removeElement(idStr.c_str());
	}

	m_apnList = p->apnList;
	m_currentApn = p->currentApn;
	m_isInitialized = p->isInitialized;

	idx = 0;
	for (TelObjectList<TelOperatorApnInfo>::iterator it = m_apnList.begin();
	     it != m_apnList.end(); ++it, ++idx) {
		ButtonElement *btn = new (telGetAllocator()) ButtonElement(true);
		paf::wstring contractName =
			TelApnInfoListUtil::GetContractName(*it, GetPlugin());
		paf::common::EncodedString enc;
		ScePafMisc_7709D1B2(&enc, contractName,
				    paf::common::EncodedString::Encoding_Utf16);
		paf::string title(ScePafMisc_A7C6AF5C(&enc));
		ScePafMisc_B45A7521(&enc);
		paf::string idStr = paf::common::FormatString("%d", idx);

		SceAppSettings_5FD4997E(btn, "id", idStr.c_str());
		SceAppSettings_5FD4997E(btn, "title", title.c_str());
		TelOperatorApnInfo curApn;
		curApn.SetApnCredentials(m_currentApn);
		if (*it == curApn)
			SceAppSettings_5FD4997E(btn, "icon", "tex_check");
		UIManager::addElement("telephony_apn_list_top", btn);
	}

	UIManager::reloadElement("telephony_set_apn_manually", false);
}

/* 0x8110C9F0 */
bool TelApnListGui::IsManualApnSelected()
{
	TelOperatorApnInfo curApn;
	curApn.SetApnCredentials(m_currentApn);
	for (SceSize i = 0; i < m_apnList.size(); ++i) {
		if (m_apnList[i] == curApn)
			return false;
	}
	return m_isInitialized;
}

/* 0x8110CA42 */
SceInt32 TelApnListGui::OnPreCreate(const char *elementId, Element *element)
{
	if (sce_paf_strncmp("telephony_set_apn_manually", elementId,
			    sce_paf_strlen("telephony_set_apn_manually")) == 0) {
		if (IsManualApnSelected())
			SceAppSettings_5FD4997E(element, "icon", "tex_check");
		else
			SceAppSettings_5FD4997E(element, "icon", "");
	}
	return 0;
}

/* 0x8110CAA8 */
SceInt32 TelApnListGui::OnPostCreate(const char *elementId, paf::ui::Widget *widget)
{
	if (sce_paf_strncmp("telephony_set_apn_manually", elementId,
			    sce_paf_strlen("telephony_set_apn_manually")) != 0 &&
	    sce_paf_strncmp("telephony_apn_list_top", elementId,
			    sce_paf_strlen("telephony_apn_list_top")) != 0) {
		paf::ui::Plane *tri = TEL_FIND_CHILD(widget, paf::ui::Plane, 0xDD31503Bu); /* "menuitem_triangle" */

		if (tri != NULL)
			tri->Hide(0xff, NULL, NULL, 0.0f);
	}
	return 0;
}

/* 0x8110CC9C */
SceInt32 TelApnListGui::OnPress(const char *elementId, const char *newValue,
				paf::ui::Widget *widget)
{
	(void)newValue;
	(void)widget;
	if (sce_paf_strncmp(elementId, "telephony_set_apn_manually",
			    sce_paf_strlen("telephony_set_apn_manually")) == 0) {
		TelEventInfo ev(kEventManualApnSelected, -1, -1);

		NotifyObservers(ev);
	} else {
		SceSize idx = (SceSize)sce_paf_atoi(elementId);
		TelephonyOperator op;

		m_apnList.at(idx).GetApnCredentials(&op);
		if (!(op == m_currentApn)) {
			TelApnEvent ev(kEventApnChanged, -1, -1);
			ev.SetData(op);

			NotifyObservers(ev);
		}
	}
	return 0;
}

/* 0x8110CF70 (shared) */
int TelApnListGui::Initialize(TelSetShellServiceClientWrapper *client)
{
	m_client = client;
	RegisterHandler(this);
	return 0;
}

/* 0x8110111C (shared) */
int TelApnListGui::Terminate()
{
	UnregisterHandler(this);
	return 0;
}

} /* namespace settings */
} /* namespace telephony */
