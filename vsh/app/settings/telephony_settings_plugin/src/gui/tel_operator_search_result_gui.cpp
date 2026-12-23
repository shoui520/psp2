#include <stddef.h>
#include <std/string.h>
#include <std/stdlib.h>
#include <std/ctype.h>
#include <common/encoded_string.h>
#include <widget/w_plane.h>
#include <generic_page/element_types.h>
#include "tel_operator_search_result_gui.h"

namespace telephony {
TelephonyResult telNetScanInfoGetRoamingInfo(const TelNetScanInfo &info, TelRoamingInfo *outRoaming);
}

namespace telephony {
namespace settings {

namespace {

enum {
	kEventPageOpened = 0x1000A,
	kEventPageClosed = 0x1000B,
	kEventOperatorSelectedCurrent = 0x10060,
	kEventOperatorSelectedAllowed = 0x10061,
	kEventOperatorSelectedForbidden = 0x10062
};

} /* namespace */

/* 0x811067EC */
TelOperatorSearchResultGui::TelOperatorSearchResultGui()
	: TelGuiObservable("SceTelSetOpeSrchResult"), m_client(NULL)
{
}

/* 0x81106868 / 0x8110692A */
TelOperatorSearchResultGui::~TelOperatorSearchResultGui()
{
}

/* 0x8110693A */
const char *TelOperatorSearchResultGui::GetPageId()
{
	return "telephony_operator_search_result";
}

/* 0x81106944 */
void TelOperatorSearchResultGui::Open(const void *param)
{
	const TelOperatorSearchResultParam *p =
		static_cast<const TelOperatorSearchResultParam *>(param);

	m_scanList = p->scanList;
	m_currentNetInfo = p->currentNetInfo;
	UIManager::open("telephony_misc_gui.xml", GetPageId(), 0);
}

/* 0x81104E60 (shared) */
void TelOperatorSearchResultGui::OnPageOpen()
{
	paf::string pageId(GetPageId());
	TelPageEvent ev(kEventPageOpened, -1, -1, pageId);

	NotifyObservers(ev);
}

/* 0x81107494 (shared) */
void TelOperatorSearchResultGui::OnPageClose()
{
	paf::string pageId(GetPageId());
	TelPageEvent ev(kEventPageClosed, -1, -1, pageId);

	NotifyObservers(ev);
}

/* 0x81106A14 */
void TelOperatorSearchResultGui::AddScanResultElements()
{
	TelNetScanInfoList list(m_scanList);

	for (SceSize i = 0; i < list.size(); ++i) {
		ButtonElement *btn = new ButtonElement(true);
		paf::wstring name;

		list[i].GetOperatorName(&name);
		paf::string idStr = telFormatString("%d", (int)i);

		SceAppSettings_5FD4997E(btn, "id", idStr.c_str());
		paf::common::EncodedString enc;
		ScePafMisc_DCBA2BD4(&enc, name.c_str(),
				    paf::common::EncodedString::Encoding_Utf16);
		paf::string titleUtf8(ScePafMisc_A7C6AF5C(&enc));
		ScePafMisc_B45A7521(&enc);

		SceAppSettings_5FD4997E(btn, "title", titleUtf8.c_str());
		UIManager::addElement(NULL, btn);
	}
}

/* 0x81106B7E */
SceInt32 TelOperatorSearchResultGui::OnPostCreate(const char *elementId, paf::ui::Widget *widget)
{
	if (sce_paf_strncmp("telephony_operator_search_custom", elementId,
			    sce_paf_strlen("telephony_operator_search_custom")) != 0) {
		paf::IDParam triId(0xDD31503Bu); /* "menuitem_triangle" */
		paf::ui::Plane *tri = NULL;

		if (widget->FindChild(triId, 0) != NULL &&
		    widget->FindChild(triId, 0)->IsInherit(paf::ui::Plane::TypeName())) {
			tri = static_cast<paf::ui::Plane *>(widget->FindChild(triId, 0));
		}
		tri->Hide(2, NULL, NULL, 0.0f);
	}
	return 0;
}

/* 0x81106D52 */
SceInt32 TelOperatorSearchResultGui::OnPress(const char *elementId, const char *newValue,
					     paf::ui::Widget *widget)
{
	(void)newValue;
	(void)widget;
	if (elementId == NULL)
		return 0;

	for (SceSize i = 0; i < sce_paf_strlen(elementId); ++i) {
		if (elementId[i] < '0' || elementId[i] > '9')
			return 0;
	}

	TelephonyPlmn selectedPlmn;
	TelephonyPlmn currentPlmn;
	SceSize idx = (SceSize)sce_paf_atoi(elementId);
	TelNetScanInfo selected(m_scanList[idx]);
	TelNetScanInfoList oneList;

	oneList.push_back(selected);
	selected.GetPlmn(&selectedPlmn);
	m_currentNetInfo.GetPlmn(&currentPlmn);

	if (selectedPlmn.GetMcc() == currentPlmn.GetMcc() &&
	    selectedPlmn.GetMnc() == currentPlmn.GetMnc() &&
	    m_currentNetInfo.GetRegistrationState() == 1) {
		TelNetScanInfoListEvent ev(kEventOperatorSelectedCurrent, -1, -1, oneList);

		NotifyObservers(ev);
	} else {
		TelRoamingInfo roaming;
		telNetScanInfoGetRoamingInfo(selected, &roaming);
		if (roaming.GetState() == 1) {
			TelNetScanInfoListEvent ev(kEventOperatorSelectedAllowed, -1, -1, oneList);

			NotifyObservers(ev);
		} else {
			TelNetScanInfoListEvent ev(kEventOperatorSelectedForbidden, -1, -1,
						   oneList);

			NotifyObservers(ev);
		}
	}
	return 0;
}

/* 0x811091F8 (shared) */
int TelOperatorSearchResultGui::Initialize(TelSetShellServiceClientWrapper *client)
{
	RegisterHandler(this);
	m_client = client;
	return 0;
}

/* 0x8110111C (shared) */
int TelOperatorSearchResultGui::Terminate()
{
	UnregisterHandler(this);
	return 0;
}

} /* namespace settings */
} /* namespace telephony */
