#include <stddef.h>
#include <std/string.h>
#include <common/encoded_string.h>
#include <widget/w_text_box.h>
#include <data_accessor/data_accessor.h>
#include "tel_apn_settings_gui.h"

extern const char *s_okButtonId;
extern const char *s_cancelButtonId;

extern "C" {
DataAccessor *SceSystemSettingsCore_51A8F9FA(void);
}

namespace telephony {
namespace settings {

namespace {

enum {
	kEventPageOpened = 0x1000A,
	kEventPageClosed = 0x1000B,
	kEventApnChanged = 0x1001B,
	kEventApnReset = 0x1001C,
	kEventApnCanceled = 0x1001D
};

} /* namespace */

/* 0x8110CE34 */
TelApnSettingsGui::TelApnSettingsGui()
	: TelGuiObservable("SceTelSetApnSettingsGui"), m_client(NULL)
{
}

/* 0x8110CEA8 / 0x8110CF38 */
TelApnSettingsGui::~TelApnSettingsGui()
{
}

/* 0x8110CF48 */
const char *TelApnSettingsGui::GetPageId()
{
	return "telephony_apn_settings";
}

/* 0x8110CF52 */
void TelApnSettingsGui::Open(const void *param)
{
	(void)param;
	UIManager::open("telephony_misc_gui.xml", GetPageId(), 0);
}

/* 0x8110CF70 */
int TelApnSettingsGui::Initialize(TelSetShellServiceClientWrapper *client)
{
	m_client = client;
	RegisterHandler(this);
	return 0;
}

/* 0x8110111C (shared) */
int TelApnSettingsGui::Terminate()
{
	UnregisterHandler(this);
	return 0;
}

/* 0x8110CF80 */
void TelApnSettingsGui::OnPageOpen()
{
	TelStringObject pageId(GetPageId());
	TelPageEvent ev(kEventPageOpened, -1, -1);
	ev.SetData(pageId);

	NotifyObservers(ev);
}

/* 0x81101128 (shared) */
void TelApnSettingsGui::OnPageClose()
{
	TelStringObject pageId(GetPageId());
	TelPageEvent ev(kEventPageClosed, -1, -1);
	ev.SetData(pageId);

	NotifyObservers(ev);
}

/* 0x8110D084 */
SceInt32 TelApnSettingsGui::OnPostCreate(const char *elementId, paf::ui::Widget *widget)
{
	if (sce_paf_strncmp(elementId, "telephony_apn_user",
			    sce_paf_strlen("telephony_apn_user")) == 0) {
		char buf[128];

		sce_paf_memset(buf, 0, sizeof(buf));
		SceSystemSettingsCore_51A8F9FA()->getString(
			telFormatString("%s/%s", "/CONFIG/TEL", "apn_user_id").c_str(),
			buf, sizeof(buf), 0);
		paf::ui::TextBox *tb = TEL_FIND_CHILD(widget, paf::ui::TextBox, 0x4C5DFE96u);
		paf::common::EncodedString enc;
		tb->SetString(ScePafMisc_1BE491D4(
			ScePafMisc_C11CB5E4(&enc, buf, paf::common::EncodedString::Encoding_Utf8)));
		ScePafMisc_B45A7521(&enc);
	} else if (sce_paf_strncmp(elementId, "telephony_apn_pass_word",
				   sce_paf_strlen("telephony_apn_pass_word")) == 0) {
		char buf[128];

		sce_paf_memset(buf, 0, sizeof(buf));
		SceSystemSettingsCore_51A8F9FA()->getString(
			telFormatString("%s/%s", "/CONFIG/TEL", "apn_password").c_str(),
			buf, sizeof(buf), 0);
		paf::ui::TextBox *tb = TEL_FIND_CHILD(widget, paf::ui::TextBox, 0x4C5DFE96u);
		paf::common::EncodedString enc;
		tb->SetString(ScePafMisc_1BE491D4(
			ScePafMisc_C11CB5E4(&enc, buf, paf::common::EncodedString::Encoding_Utf8)));
		ScePafMisc_B45A7521(&enc);
	} else if (sce_paf_strncmp(elementId, "telephony_apn_name",
				   sce_paf_strlen("telephony_apn_name")) == 0) {
		char buf[101];

		sce_paf_memset(buf, 0, sizeof(buf));
		SceSystemSettingsCore_51A8F9FA()->getString(
			telFormatString("%s/%s", "/CONFIG/TEL", "apn_name").c_str(),
			buf, sizeof(buf), 0);
		paf::ui::TextBox *tb = TEL_FIND_CHILD(widget, paf::ui::TextBox, 0x4C5DFE96u);
		paf::common::EncodedString enc;
		tb->SetString(ScePafMisc_1BE491D4(
			ScePafMisc_C11CB5E4(&enc, buf, paf::common::EncodedString::Encoding_Utf8)));
		ScePafMisc_B45A7521(&enc);
	}
	return 0;
}

/* 0x8110D6F0 */
SceInt32 TelApnSettingsGui::OnPress(const char *elementId, const char *newValue,
				    paf::ui::Widget *widget)
{
	(void)newValue;
	if (sce_paf_strncmp(elementId, s_okButtonId, sce_paf_strlen(s_okButtonId)) == 0) {
		paf::wstring apnNameW;
		paf::wstring apnUserW;
		paf::wstring apnPassW;
		paf::ui::Widget *parent = widget->m_scene;

		paf::ui::Widget *userRow = parent->FindChild(paf::IDParam("telephony_apn_user"), 0);
		paf::ui::TextBox *userTb = TEL_FIND_CHILD(userRow, paf::ui::TextBox, 0x4C5DFE96u);
		userTb->GetString(apnUserW);

		paf::ui::Widget *passRow =
			parent->FindChild(paf::IDParam("telephony_apn_pass_word"), 0);
		paf::ui::TextBox *passTb = TEL_FIND_CHILD(passRow, paf::ui::TextBox, 0x4C5DFE96u);
		passTb->GetString(apnPassW);

		paf::ui::Widget *nameRow = parent->FindChild(paf::IDParam("telephony_apn_name"), 0);
		paf::ui::TextBox *nameTb = TEL_FIND_CHILD(nameRow, paf::ui::TextBox, 0x4C5DFE96u);
		nameTb->GetString(apnNameW);

		TelephonyOperator op;
		paf::common::EncodedString encName;
		paf::common::EncodedString encUser;
		paf::common::EncodedString encPass;
		paf::string nameStr(ScePafMisc_A7C6AF5C(ScePafMisc_7709D1B2(
			&encName, apnNameW, paf::common::EncodedString::Encoding_Utf16)));
		paf::string userStr(ScePafMisc_A7C6AF5C(ScePafMisc_7709D1B2(
			&encUser, apnUserW, paf::common::EncodedString::Encoding_Utf16)));
		paf::string passStr(ScePafMisc_A7C6AF5C(ScePafMisc_7709D1B2(
			&encPass, apnPassW, paf::common::EncodedString::Encoding_Utf16)));
		ScePafMisc_B45A7521(&encPass);
		ScePafMisc_B45A7521(&encUser);
		ScePafMisc_B45A7521(&encName);

		op.SetCredentials(nameStr, userStr, passStr);
		if (op.IsValid()) {
			TelApnEvent ev(kEventApnChanged, -1, -1);
			ev.SetData(op);

			NotifyObservers(ev);
		}
	} else if (sce_paf_strncmp(elementId, s_cancelButtonId,
				   sce_paf_strlen(s_cancelButtonId)) == 0) {
		TelEventInfo ev(kEventApnCanceled, -1, -1);

		NotifyObservers(ev);
	} else if (sce_paf_strncmp(elementId, "telephony_apn_reset",
				   sce_paf_strlen("telephony_apn_reset")) == 0) {
		TelEventInfo ev(kEventApnReset, -1, -1);

		NotifyObservers(ev);
	}
	return 0;
}

} /* namespace settings */
} /* namespace telephony */
