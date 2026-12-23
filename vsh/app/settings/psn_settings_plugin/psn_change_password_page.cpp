/*
 * SceSettings psn_settings_plugin — PsnChangePasswordPage (0x8107a034..0x8107a55a CEX).
 */
#include "psn_settings_internal.h"
#include <common/encoded_string.h>

namespace {

static SceInt32 s_changePwTarget = 0;

class PsnChangePasswordPage : public PsnFormPageBase {
public:
	class SubmitCallback : public PsnAsyncCallback {
	public:
		explicit SubmitCallback(PsnChangePasswordPage *page) : m_page(page) {}
		virtual ~SubmitCallback() {}
		virtual void onComplete(SceInt32 result)
		{
			m_page->onSendComplete(result, false);
		}
		PsnChangePasswordPage *m_page;
	};

	PsnChangePasswordPage();
	virtual ~PsnChangePasswordPage() {}

	virtual SceInt32 onGetValue(const char *elementId, Element *elem)
	{
		if (sce_paf_strcmp(elementId, "password1") == 0)
			m_pw1Elem = elem;
		if (sce_paf_strcmp(elementId, "password2") == 0)
			m_pw2Elem = elem;
		return 0;
	}

	virtual void onPostCreate(const char *elementId, paf::ui::Widget *widget)
	{
		PsnFormPageBase::onPostCreate(elementId, widget);
		if (sce_paf_strcmp(elementId, "signin_id") == 0) {
			psnSetFieldHint(this, widget, 0x7BDF597Du);
			paf::IDParam valId(0x4C5DFE96u); /* menuitem_value */
			paf::ui::Widget *valWidget = widget->FindChild(valId, 0);
			if (valWidget != NULL) {
				const wchar_t *idStr = (s_changePwTarget != 0)
					? psnAccountManagerGetSubaccountSigninId(s_changePwTarget - 1)
					: psnAccountManagerGetMasterSigninId();
				if (idStr != NULL) {
					m_signinId.assign(idStr, sce_paf_wcslen(idStr));
					paf::wstring display(idStr);
					valWidget->SetString(display);
				}
			}
		}
		if (sce_paf_strcmp(elementId, "password1") == 0) {
			psnSetupPasswordField(this, widget, &m_helpItemsBegin);
			psnSetNoticeText(this, widget, "password_notice1", 0x0D7F17E3u, 2);
			paf::IDParam titleId(0x2FBCDEAEu); /* menuitem_title */
			m_pw1Title = widget->FindChild(titleId, 0);
		} else if (sce_paf_strcmp(elementId, "password2") == 0) {
			paf::IDParam titleId(0x2FBCDEAEu); /* menuitem_title */
			m_pw2Title = widget->FindChild(titleId, 0);
		}
	}

	virtual SceInt32 onPress(const char *elementId, const char *value, paf::ui::Widget *widget)
	{
		if (sce_paf_strcmp(elementId, "password1") == 0) {
			paf::wstring text;
			widget->GetString(text);
			m_pw1 = text;
			SceInt32 errFlags = validatePassword(m_pw1, m_signinId);
			if (errFlags != 0) {
				psnShowValidationError(errFlags);
				disableSendButton();
			} else if (sce_paf_wcscmp(m_pw1.c_str(), m_pw2.c_str()) != 0) {
				disableSendButton();
			} else {
				enableSendButton();
			}
			setLabelValidColor(m_pw1Title, errFlags == 0);
			bool pw2Ok = m_pw2.empty() || sce_paf_wcscmp(m_pw1.c_str(), m_pw2.c_str()) == 0;
			setLabelValidColor(m_pw2Title, pw2Ok);
			if (m_pw1Elem != NULL) {
				paf::common::EncodedString enc;
				ScePafMisc_7709D1B2(&enc, m_pw1, 2);
				SceAppSettings_736A13B1(m_pw1Elem, ScePafMisc_A7C6AF5C(&enc));
				ScePafMisc_B45A7521(&enc);
			}
			return 0;
		}
		if (sce_paf_strcmp(elementId, "password2") == 0) {
			paf::wstring text;
			widget->GetString(text);
			m_pw2 = text;
			SceInt32 errFlags = validatePassword(m_pw1, m_signinId);
			bool same = (sce_paf_wcscmp(m_pw1.c_str(), m_pw2.c_str()) == 0);
			if (!same) {
				psnShowErrorDialog(PSN_ERR_PW_MISMATCH, NULL);
				disableSendButton();
			} else if (errFlags != 0) {
				disableSendButton();
			} else {
				enableSendButton();
			}
			setLabelValidColor(m_pw2Title, same);
			if (m_pw2Elem != NULL) {
				paf::common::EncodedString enc;
				ScePafMisc_7709D1B2(&enc, m_pw2, 2);
				SceAppSettings_736A13B1(m_pw2Elem, ScePafMisc_A7C6AF5C(&enc));
				ScePafMisc_B45A7521(&enc);
			}
			return 0;
		}
		return PsnFormPageBase::onPress(elementId, value, widget);
	}

	virtual SceInt32 onSend(void)
	{
		psnOpenBusyDialog();
		SubmitCallback *cb = new SubmitCallback(this);
		if (s_changePwTarget != 0)
			psnAccountManagerChangeSubaccountPassword(s_changePwTarget - 1, m_pw1, cb);
		else
			psnAccountManagerChangePassword(m_pw1, cb);
		return 0;
	}

	Element *m_pw1Elem;          /* +0x4c */
	Element *m_pw2Elem;          /* +0x50 */
	paf::ui::Widget *m_pw1Title; /* +0x54 */
	paf::ui::Widget *m_pw2Title; /* +0x58 */
	void *m_helpItemsBegin;      /* +0x5c */
	void *m_helpItemsEnd;        /* +0x60 */
	void *m_helpItemsCap;        /* +0x64 */
	SceInt32 m_helpReserved;     /* +0x68 */
	paf::wstring m_pw1;          /* +0x6c */
	paf::wstring m_pw2;          /* +0x78 */
	paf::wstring m_signinId;     /* +0x84 */
};

PsnChangePasswordPage::PsnChangePasswordPage()
	: PsnFormPageBase(),
	  m_pw1Elem(NULL), m_pw2Elem(NULL),
	  m_pw1Title(NULL), m_pw2Title(NULL),
	  m_helpItemsBegin(NULL), m_helpItemsEnd(NULL), m_helpItemsCap(NULL), m_helpReserved(0)
{
}

} /* anonymous namespace */

void psnSetChangePasswordTarget(SceInt32 target)
{
	s_changePwTarget = target;
}

PsnPageHandlerBase *psnCreateChangePasswordPage(void)
{
	return new PsnChangePasswordPage();
}
