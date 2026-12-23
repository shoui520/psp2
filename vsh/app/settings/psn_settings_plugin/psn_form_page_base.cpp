/*
 * SceSettings psn_settings_plugin — PsnFormPageBase and form validation helpers
 * (0x81089a98..0x8108a164 CEX).
 */
#include "psn_settings_internal.h"

extern "C" {
int32_t ScePafMisc_C51EF81D(void);
}

PsnFormPageBase::PsnFormPageBase()
	: PsnPageHandlerBase(), m_sendEnabled(false), m_sendButton(NULL), m_policiesBtn(NULL)
{
}

void PsnFormPageBase::onPostCreate(const char *elementId, paf::ui::Widget *widget)
{
	paf::Plugin *plugin = g_psnPlugin;
	if (sce_paf_strcmp(elementId, "cancel") == 0) {
		SceInt32 locale = psnAccountManagerGetLocale();
		bool isTv = psnIsVitaTv();
		if (isTv ? (locale == 8 || locale == 2 || locale == 5 || locale == 16) : (locale == 8))
			widget->DeleteEventCallback(0x00100004, NULL, NULL);
		psnAdjustButtonStyle(this, elementId, widget);
		if (plugin != NULL) {
			paf::IDParam id(0xADCD9ADFu); /* msg_cancel_vb */
			const wchar_t *str = plugin->GetString(id);
			if (str != NULL) {
				paf::wstring ws(str);
				widget->SetString(ws);
			}
		}
		psnSetButtonSound(widget, 0xC17D7980u); /* _common_sound_button_cancel */
		return;
	}
	if (sce_paf_strcmp(elementId, "policies") == 0) {
		psnAdjustButtonStyle(this, elementId, widget);
		if (plugin != NULL) {
			paf::IDParam id(0x7E704BABu); /* msg_pp */
			const wchar_t *str = plugin->GetString(id);
			if (str != NULL) {
				paf::wstring ws(str);
				widget->SetString(ws);
			}
		}
		psnSetButtonSound(widget, 0x20413274u); /* _common_sound_button_enter */
		m_policiesBtn = widget;
	}
	if (sce_paf_strcmp(elementId, "send") == 0) {
		SceInt32 locale = psnAccountManagerGetLocale();
		bool isTv = psnIsVitaTv();
		if (isTv ? (locale == 8 || locale == 2 || locale == 5 || locale == 16) : (locale == 8))
			widget->DeleteEventCallback(0x00100004, NULL, NULL);
		psnAdjustButtonStyle(this, elementId, widget);
		m_sendButton = widget;
		if (plugin != NULL) {
			paf::IDParam id(0x1D41314Fu); /* msg_confirm_kakutei */
			const wchar_t *str = plugin->GetString(id);
			if (str != NULL) {
				paf::wstring ws(str);
				widget->SetString(ws);
			}
		}
		psnSetButtonSound(widget, 0x20413274u); /* _common_sound_button_enter */
		paf::ui::ButtonBase *btn = static_cast<paf::ui::ButtonBase *>(m_sendButton);
		if (m_sendEnabled)
			btn->Enable(false);
		else
			btn->Disable(false);
	}
	if (m_policiesBtn != NULL && m_sendButton != NULL) {
		paf::ui::Widget *holder = new paf::ui::Widget(m_sendButton, NULL);
		paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		holder->SetSize(zero, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		m_policiesBtn->SetParent(holder, NULL, 0);
		paf::math::v4 pos = m_policiesBtn->GetPos(0, NULL, zero);
		pos.set_x(-16.0f);
		m_policiesBtn->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	}
}

void PsnFormPageBase::enableSendButton(void)
{
	if (!m_sendEnabled && m_sendButton != NULL) {
		static_cast<paf::ui::ButtonBase *>(m_sendButton)->Enable(false);
		m_sendEnabled = true;
	}
}

void PsnFormPageBase::disableSendButton(void)
{
	if (m_sendEnabled && m_sendButton != NULL) {
		static_cast<paf::ui::ButtonBase *>(m_sendButton)->Disable(false);
		m_sendEnabled = false;
	}
}

SceInt32 PsnFormPageBase::onPress(const char *elementId, const char *, paf::ui::Widget *)
{
	if (sce_paf_strcmp(elementId, "send") == 0) {
		onSend();
		return -1;
	}
	if (sce_paf_strcmp(elementId, "policies") == 0) {
		psnPageManagerOpenPolicies();
		return -1;
	}
	return 0;
}

void PsnFormPageBase::onSendComplete(SceInt32 result, bool forceSignin)
{
	psnCloseBusyDialog();
	if (result == 0) {
		static_cast<paf::ui::ButtonBase *>(m_sendButton)->Disable(false);
		m_sendEnabled = false;
		if (forceSignin) {
			psnForceSignin(this);
			return;
		}
		psnPopPage(this);
		return;
	}
	if (result == PSN_ERR_INVALID_STATE) {
		psnPopPage(this);
		return;
	}
	if (result == static_cast<SceInt32>(0x80550F93u) &&
	    psnAccountManagerGetLastServerError() > 0) {
		static_cast<paf::ui::ButtonBase *>(m_sendButton)->Disable(false);
		m_sendEnabled = false;
		psnShowValidationError(psnAccountManagerGetLastServerError());
		return;
	}
	if (psnAccountManagerIsSessionError(result)) {
		psnForceSignin(this);
		return;
	}
	if (result != static_cast<SceInt32>(0x80AF0021u))
		psnShowErrorDialog(result, NULL);
}

SceInt32 PsnFormPageBase::validateEmail(const paf::wstring &email)
{
	SceInt32 flags = 0;
	typedef int32_t (*ValidateFn)(SceInt32, const wchar_t *, SceInt32 *);
	reinterpret_cast<ValidateFn>(SceNpCommerce2_34CDA223)(39, email.c_str(), &flags);
	return flags;
}

SceInt32 PsnFormPageBase::validatePassword(const paf::wstring &pw, const paf::wstring &signinId)
{
	SceInt32 flags = 0;
	typedef int32_t (*ValidateFn)(SceInt32, const wchar_t *, SceInt32 *);
	reinterpret_cast<ValidateFn>(SceNpCommerce2_34CDA223)(40, pw.c_str(), &flags);
	if (!signinId.empty()) {
		if (sce_paf_wcscmp(pw.c_str(), signinId.c_str()) == 0)
			flags |= 0x200;
		return flags;
	}
	const wchar_t *master = psnAccountManagerGetMasterSigninId();
	if (master != NULL && sce_paf_wcscmp(pw.c_str(), master) == 0)
		return flags | 0x200;
	const wchar_t *onlineId = psnAccountManagerGetOnlineId();
	if (onlineId != NULL && sce_paf_wcscmp(pw.c_str(), onlineId) == 0)
		return flags | 0x100;
	return flags;
}

void PsnFormPageBase::setLabelValidColor(paf::ui::Widget *label, bool valid)
{
	if (label == NULL)
		return;
	paf::math::v4 errColor(0.9f, 0.31f, 0.31f, 1.0f);
	paf::math::v4 okColor(1.0f, 1.0f, 1.0f, 1.0f);
	label->SetColor(valid ? okColor : errColor, NULL, 0x10001, 0, 0.0f, NULL, NULL);
}
