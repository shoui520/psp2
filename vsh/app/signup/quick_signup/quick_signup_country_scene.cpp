#include "quick_signup_country_scene.h"
#include "quick_signup_app.h"
#include "quick_signup_internal.h"
#include "quick_signup_task.h"
#include <widget/w_scene.h>

using namespace paf;
using namespace paf::ui;

SignupCountryScene::SignupCountryScene()
	: SignupPageBase(IDParam(0x9CDE4429U)), m_frame(NULL), m_subAccountBox(NULL), m_childBox(NULL),
	  m_account(NULL)
{
}

void SignupCountryScene::Start(Callback1<int32_t> *callback)
{
	SignupPageBase::Start(callback);
}

void SignupCountryScene::Finish()
{
	if (m_result == 0)
		g_signupAccount->ApplyLanguage();
	SignupPageBase::Finish();
}

void SignupCountryScene::UpdateLayout()
{
	m_subAccountBox->Hide(0xff, NULL, NULL, 0.0f);
	if (m_account->m_birthDate.Year().GetMax() > 0) {
		m_subAccountBox->SetParent(m_frame, NULL, 0);
		m_childBox->Hide(0xff, NULL, NULL, 0.0f);
		m_restrictionRow.m_parent->Hide(0xff, NULL, NULL, 0.0f);
		if (m_account->IsSubAccount())
			m_childBox->SetParent(m_subAccountBox, NULL, 0);
		else
			m_childBox->SetParent(m_scene, NULL, 0);
		if (m_account->HasContentRestriction())
			m_restrictionRow.m_parent->SetParent(m_childBox, NULL, 0);
		else
			m_restrictionRow.m_parent->SetParent(m_scene, NULL, 0);
	} else {
		m_subAccountBox->SetParent(m_scene, NULL, 0);
	}
	m_subAccountRow.SyncFromModel();
	m_chatRow.SyncFromModel();
	m_restrictionRow.SyncFromModel();
	m_birthDateRow.SyncFromModel();
}

void SignupCountryScene::OnCreate()
{
	m_account = g_signupAccount;
	m_header.Init(m_scene, IDParam(0x27B537BDU));
	m_footer.Init(m_scene, new FooterButtonCallback<SignupCountryScene>(
		this, &SignupCountryScene::OnButtonPressed));
	m_footer.SetButtonVisible(0, true);
	m_footer.SetButtonVisible(1, true);

	m_frame = m_scene->FindChild(IDParam(0x39D88B57U), 0);
	m_subAccountBox = m_scene->FindChild(IDParam(0x68BB246CU), 0);
	m_childBox = m_scene->FindChild(IDParam(0xF722DC9AU), 0);

	Widget *countryBox = m_scene->FindChild(IDParam(0x3D7E472BU), 0);
	m_countryRow.Bind(countryBox, IDParam(0x07431CEFU), &m_account->m_country,
		new RowSelectCallback<SignupCountryScene>(this, &SignupCountryScene::OnCountrySelected));
	m_languageRow.Bind(m_scene->FindChild(IDParam(0x00900E9AU), 0), IDParam(0x3B761AF1U),
		&m_account->m_language,
		new RowSelectCallback<SignupCountryScene>(this, &SignupCountryScene::OnLanguageSelected));
	m_subAccountRow.Bind(m_scene->FindChild(IDParam(0x7B11E4B8U), 0), IDParam(0x261C7578U),
		m_account->GetOption(0),
		new MemberCallback1<SignupCountryScene, bool>(this, &SignupCountryScene::OnSubAccountChanged));
	m_birthDateRow.Bind(m_scene->FindChild(IDParam(0x801E7179U), 0), IDParam(0x02987E29U),
		IDParam(0x02987E29U), &m_account->m_birthDate,
		new MemberCallback1<SignupCountryScene, SignupBirthDate *>(
			this, &SignupCountryScene::OnBirthDateSelected));
	m_chatRow.Bind(m_scene->FindChild(IDParam(0x549022B4U), 0), IDParam(0xAA0FC1FFU),
		m_account->GetOption(1),
		new MemberCallback1<SignupCountryScene, bool>(
			this, &SignupCountryScene::OnOptionChanged, (void *)1));

	uint32_t restrictionHash = 0x683F0F55U;
	int32_t locale = QuickSignupGetSystemLocale();
	if (locale == 0)
		restrictionHash = 0x31D84A62U;
	IDParam restrictionTitle(restrictionHash);
	m_restrictionRow.Bind(m_scene->FindChild(IDParam(0xA405781EU), 0), restrictionTitle,
		m_account->GetOption(2),
		new MemberCallback1<SignupCountryScene, bool>(
			this, &SignupCountryScene::OnOptionChanged, (void *)2));

	/* a locale without a string for the setting shows the English one */
	wstring label;
	Widget *labelWidget = m_restrictionRow.m_parent->GetChild(0);
	labelWidget->GetString(label);
	if (label.empty()) {
		QuickSignupSetLanguageId(1);
		labelWidget->SetString(wstring(QuickSignupGetString(IDParam(0x683F0F55U))));
		QuickSignupSetLanguageId(locale);
	}

	m_subAccountBox->AddEventListener(0x20100004,
		new SignupEventListener<SignupCountryScene>(
			this, &SignupCountryScene::OnSubAccountBoxReady, NULL), false);
	m_childBox->AddEventListener(0x20100004,
		new SignupEventListener<SignupCountryScene>(
			this, &SignupCountryScene::OnChildBoxReady, NULL), false);
	m_restrictionRow.m_parent->AddEventListener(0x20100004,
		new SignupEventListener<SignupCountryScene>(
			this, &SignupCountryScene::OnRestrictionBoxReady, NULL), false);

	m_countryRow.SyncFromModel();
	m_languageRow.SyncFromModel();
	UpdateLayout();
	m_footer.SetNextEnabled(m_account->IsComplete());
}

void SignupCountryScene::OnButtonPressed(int32_t buttonId, void *userData)
{
	Callback1<int32_t> *callback;
	switch (buttonId) {
	case 1:
		QuickSignupPopupShow(0, NULL, m_scene, NULL);
		callback = new QuickSignupTaskCallback<SignupCountryScene>(
			this, &SignupCountryScene::OnAccountCreated);
		SigninExtTaskStart(new SignupCreateAccountTask(callback));
		break;
	default:
		SignupPageBase::OnButtonPressed(buttonId, userData);
		break;
	}
}

void SignupCountryScene::OnSubAccountBoxReady(EventListener *, int32_t, Handler *, Event *, void *)
{
	if (m_account->m_birthDate.Year().GetMax() > 0)
		m_subAccountBox->Show(0xff, NULL, NULL, 0.0f);
	else
		m_subAccountBox->Hide(0xff, NULL, NULL, 0.0f);
}

void SignupCountryScene::OnChildBoxReady(EventListener *, int32_t, Handler *, Event *, void *)
{
	if (m_account->IsSubAccount())
		m_childBox->Show(0xff, NULL, NULL, 0.0f);
	else
		m_childBox->Hide(0xff, NULL, NULL, 0.0f);
}

void SignupCountryScene::OnRestrictionBoxReady(EventListener *, int32_t, Handler *, Event *, void *)
{
	if (m_account->HasContentRestriction())
		m_restrictionRow.m_parent->Show(0xff, NULL, NULL, 0.0f);
	else
		m_restrictionRow.m_parent->Hide(0xff, NULL, NULL, 0.0f);
}

void SignupCountryScene::OnCountrySelected(int32_t index, void *)
{
	m_account->SetCountry(index);
	m_countryRow.SyncFromModel();
	m_languageRow.SyncFromModel();
	UpdateLayout();
	m_footer.SetNextEnabled(m_account->IsComplete());
}

void SignupCountryScene::OnLanguageSelected(int32_t index, void *)
{
	m_account->SetLanguage(index);
	m_languageRow.SyncFromModel();
	m_footer.SetNextEnabled(m_account->IsComplete());
}

void SignupCountryScene::OnSubAccountChanged(bool value, void *)
{
	m_account->SetOption(0, value);
	UpdateLayout();
	m_footer.SetNextEnabled(m_account->IsComplete());
}

void SignupCountryScene::OnOptionChanged(bool value, void *userData)
{
	int32_t index = (int32_t)(intptr_t)userData;
	m_account->SetOption(index, value);
	switch (index) {
	case 1:
		m_chatRow.SyncFromModel();
		break;
	case 2:
		m_restrictionRow.SyncFromModel();
		break;
	}
	m_footer.SetNextEnabled(m_account->IsComplete());
}

void SignupCountryScene::OnBirthDateSelected(SignupBirthDate *date, void *)
{
	m_account->m_birthDate.CopyFrom(*date);
	m_birthDateRow.SyncFromModel();
	m_footer.SetNextEnabled(m_account->IsComplete());
}

void SignupCountryScene::OnAccountCreated(int32_t result, void *)
{
	if (result == SIGNUP_ERROR_COMMERCE_COUNTRY_NOT_ALLOWED && m_account->m_country.IsCountry(COUNTRY_CODE('k', 'r'))) {
		QuickSignupErrorShow(SIGNUP_ERROR_COUNTRY_NOT_ALLOWED, m_scene,
			new MemberCallback0<SignupCountryScene>(this, &SignupCountryScene::OnErrorClosed));
		return;
	}
	if (result < 0) {
		QuickSignupErrorShow(result, m_scene, NULL);
		return;
	}

	string signInId;
	m_account->m_loginId.ToUtf8(&signInId);
	string password;
	m_account->m_password.ToUtf8(&password);
	string onlineId;
	m_account->m_onlineId.ToUtf8(&onlineId);
	uint64_t accountId = m_account->m_accountId;
	SigninExtTaskStart(new SignupRegisterAccountTask(
		new QuickSignupTaskCallback<SignupCountryScene>(
			this, &SignupCountryScene::OnAccountRegistered),
		signInId, password, onlineId, accountId));
}

void SignupCountryScene::OnAccountRegistered(int32_t result, void *)
{
	if (result < 0) {
		QuickSignupErrorShow(result, m_scene, NULL);
		return;
	}
	QuickSignupPopupClose(-2);
	CloseWithResult(0);
}

void SignupCountryScene::OnErrorClosed(void *)
{
	CloseWithResult(-3);
}
