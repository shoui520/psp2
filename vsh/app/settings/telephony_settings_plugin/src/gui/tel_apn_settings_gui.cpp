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
	paf::string pageId(GetPageId());
	TelPageEvent ev(kEventPageOpened, -1, -1, pageId);

	NotifyObservers(ev);
}

/* 0x81101128 (shared) */
void TelApnSettingsGui::OnPageClose()
{
	paf::string pageId(GetPageId());
	TelPageEvent ev(kEventPageClosed, -1, -1, pageId);

	NotifyObservers(ev);
}

/* 0x8110D084 */
SceInt32 TelApnSettingsGui::OnPostCreate(const char *elementId, paf::ui::Widget *widget)
{
	if (sce_paf_strncmp(elementId, "telephony_apn_user",
			    sce_paf_strlen("telephony_apn_user")) == 0) {
		char buf[128];

		sce_paf_memset(buf, 0, sizeof(buf));
		DataAccessor *da = SceSystemSettingsCore_51A8F9FA();
		paf::string key = telFormatString("%s/%s", "/CONFIG/TEL", "apn_user_id");

		da->getString(key.c_str(), buf, sizeof(buf), 0);
		paf::IDParam valId(0x4C5DFE96u); /* "menuitem_value" */
		paf::ui::TextBox *tb = NULL;

		if (widget->FindChild(valId, 0) != NULL &&
		    widget->FindChild(valId, 0)->IsInherit(paf::ui::TextBox::TypeName())) {
			tb = static_cast<paf::ui::TextBox *>(widget->FindChild(valId, 0));
		}
		paf::common::EncodedString enc;
		ScePafMisc_09BAD2FF(&enc, buf, paf::common::EncodedString::Encoding_Utf8);
		paf::wstring ws(ScePafMisc_53948F03(&enc));
		ScePafMisc_B45A7521(&enc);

		tb->SetString(ws);
	} else if (sce_paf_strncmp(elementId, "telephony_apn_pass_word",
				   sce_paf_strlen("telephony_apn_pass_word")) == 0) {
		char buf[128];

		sce_paf_memset(buf, 0, sizeof(buf));
		DataAccessor *da = SceSystemSettingsCore_51A8F9FA();
		paf::string key = telFormatString("%s/%s", "/CONFIG/TEL", "apn_password");

		da->getString(key.c_str(), buf, sizeof(buf), 0);
		paf::IDParam valId(0x4C5DFE96u); /* "menuitem_value" */
		paf::ui::TextBox *tb = NULL;

		if (widget->FindChild(valId, 0) != NULL &&
		    widget->FindChild(valId, 0)->IsInherit(paf::ui::TextBox::TypeName())) {
			tb = static_cast<paf::ui::TextBox *>(widget->FindChild(valId, 0));
		}
		paf::common::EncodedString enc;
		ScePafMisc_09BAD2FF(&enc, buf, paf::common::EncodedString::Encoding_Utf8);
		paf::wstring ws(ScePafMisc_53948F03(&enc));
		ScePafMisc_B45A7521(&enc);

		tb->SetString(ws);
	} else if (sce_paf_strncmp(elementId, "telephony_apn_name",
				   sce_paf_strlen("telephony_apn_name")) == 0) {
		char buf[101];

		sce_paf_memset(buf, 0, sizeof(buf));
		DataAccessor *da = SceSystemSettingsCore_51A8F9FA();
		paf::string key = telFormatString("%s/%s", "/CONFIG/TEL", "apn_name");

		da->getString(key.c_str(), buf, sizeof(buf), 0);
		paf::IDParam valId(0x4C5DFE96u); /* "menuitem_value" */
		paf::ui::TextBox *tb = NULL;

		if (widget->FindChild(valId, 0) != NULL &&
		    widget->FindChild(valId, 0)->IsInherit(paf::ui::TextBox::TypeName())) {
			tb = static_cast<paf::ui::TextBox *>(widget->FindChild(valId, 0));
		}
		paf::common::EncodedString enc;
		ScePafMisc_09BAD2FF(&enc, buf, paf::common::EncodedString::Encoding_Utf8);
		paf::wstring ws(ScePafMisc_53948F03(&enc));
		ScePafMisc_B45A7521(&enc);

		tb->SetString(ws);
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
		paf::ui::Widget *parent = widget->m_parent;
		paf::IDParam valId(0x4C5DFE96u); /* "menuitem_value" */

		paf::ui::Widget *userRow = parent->FindChild(paf::IDParam("telephony_apn_user"), 0);
		paf::ui::TextBox *userTb = NULL;

		if (userRow->FindChild(valId, 0) != NULL &&
		    userRow->FindChild(valId, 0)->IsInherit(paf::ui::TextBox::TypeName())) {
			userTb = static_cast<paf::ui::TextBox *>(userRow->FindChild(valId, 0));
		}
		userTb->GetString(apnUserW);

		paf::ui::Widget *passRow =
			parent->FindChild(paf::IDParam("telephony_apn_pass_word"), 0);
		paf::ui::TextBox *passTb = NULL;

		if (passRow->FindChild(valId, 0) != NULL &&
		    passRow->FindChild(valId, 0)->IsInherit(paf::ui::TextBox::TypeName())) {
			passTb = static_cast<paf::ui::TextBox *>(passRow->FindChild(valId, 0));
		}
		passTb->GetString(apnPassW);

		paf::ui::Widget *nameRow = parent->FindChild(paf::IDParam("telephony_apn_name"), 0);
		paf::ui::TextBox *nameTb = NULL;

		if (nameRow->FindChild(valId, 0) != NULL &&
		    nameRow->FindChild(valId, 0)->IsInherit(paf::ui::TextBox::TypeName())) {
			nameTb = static_cast<paf::ui::TextBox *>(nameRow->FindChild(valId, 0));
		}
		nameTb->GetString(apnNameW);

		TelephonyOperator op;
		paf::common::EncodedString encName;
		paf::common::EncodedString encUser;
		paf::common::EncodedString encPass;
		ScePafMisc_DCBA2BD4(&encName, apnNameW.c_str(),
				    paf::common::EncodedString::Encoding_Utf16);
		ScePafMisc_DCBA2BD4(&encUser, apnUserW.c_str(),
				    paf::common::EncodedString::Encoding_Utf16);
		ScePafMisc_DCBA2BD4(&encPass, apnPassW.c_str(),
				    paf::common::EncodedString::Encoding_Utf16);
		paf::string nameStr(ScePafMisc_A7C6AF5C(&encName));
		paf::string userStr(ScePafMisc_A7C6AF5C(&encUser));
		paf::string passStr(ScePafMisc_A7C6AF5C(&encPass));
		ScePafMisc_B45A7521(&encPass);
		ScePafMisc_B45A7521(&encUser);
		ScePafMisc_B45A7521(&encName);

		op.SetCredentials(nameStr, userStr, passStr);
		if (op.IsValid()) {
			TelApnEvent ev(kEventApnChanged, -1, -1, op);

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
