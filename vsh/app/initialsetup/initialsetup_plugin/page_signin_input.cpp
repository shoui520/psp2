/*
 * page_signin_input: PSN sign-in email/password input page (Page 8, 0x81011420..0x81013a9c).
 */
#include <stddef.h>
#include <stdint.h>
#include <inputdevice/inputdevice.h>
#include <plugin.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include "initialsetup_pages.h"

using namespace paf;

PageSignInInput::PageSignInInput() : m_state(0)
{
}

PageSignInInput::~PageSignInInput()
{
}

void PageSignInInput::UpdateFooterLocks()
{
	wstring email;
	ui::TextBox *emailBox = FIND_PAGE_CHILD(ui::TextBox, "main_panel", IDParam(0x9FB3FBC9u));
	if (emailBox != NULL)
		emailBox->GetString(email);

	wstring password;
	ui::TextBox *passwordBox = FIND_PAGE_CHILD(ui::TextBox, "main_panel", IDParam(0x1B42B9DEu));
	if (passwordBox != NULL)
		passwordBox->GetString(password);

	if (!email.empty() && !password.empty())
		InitialSetupApp::Create()->SetProceedLocked(true);
	else
		InitialSetupApp::Create()->SetProceedLocked(false);

	InitialSetupApp::Create()->SetBackLocked(true);
}

void PageSignInInput::OnBack()
{
	InitialSetupApp::Create()->RestoreLocale();
	InitialSetupApp::Create()->ResetProceedText();

	ui::TextBox *passwordBox = FIND_PAGE_CHILD(ui::TextBox, "main_panel", IDParam(0x1B42B9DEu));
	if (passwordBox != NULL)
		passwordBox->SetString(InitialSetupData::Instance()->GetPassword());

	UpdateFooterLocks();
	FocusWidget(FindPageChild("main_panel", IDParam(0x9FB3FBC9u)));
}

void PageSignInInput::OnProceed()
{
	InitialSetupApp::Create()->NextPage(9);
}

void PageSignInInput::OnCancel()
{
	if (m_state == 1)
		InitialSetupApp::Create()->PrevPage();
}

void PageSignInInput::OnDialogButton(const string &pageName, int32_t buttonIndex)
{
	(void)pageName;
	(void)buttonIndex;
	InitialSetupApp::Create()->PrevPage();
}

void PageSignInInput::BuildInputPanel()
{
	Plugin *plugin = Plugin::Find("initialsetup_plugin");

	OpenSubPage("main_panel", IDParam(0x2A39584Cu));

	ui::TextBox::ImeParam emailIme;
	emailIme.type = 4;
	emailIme.filter = reinterpret_cast<int32_t (*)(wchar_t *, uint32_t *, const wchar_t *,
						       uint32_t)>(ScePafWidget_48D5B0D2);

	ui::TextBox *emailBox = FIND_PAGE_CHILD(ui::TextBox, "main_panel", IDParam(0x9FB3FBC9u));
	if (emailBox != NULL) {
		emailBox->SetImeParam(emailIme);
		emailBox->SetString(InitialSetupData::Instance()->GetEmail());
		ScePafWidget_3CA096AE(emailBox, plugin->GetString(IDParam(0xB459CB1Fu)));
		emailBox->AddEventCallback(0x10000007, OnTextBoxEvent, this);
		emailBox->AddEventCallback(0x1000000B, OnTextBoxEvent, this);
		emailBox->AddEventCallback(0x10000008, OnTextBoxEvent, this);
		emailBox->AddEventCallback(0x10000006, OnTextBoxEvent, this);
	}

	ui::TextBox::ImeParam passwordIme;
	passwordIme.type = 1;

	ui::TextBox *passwordBox = FIND_PAGE_CHILD(ui::TextBox, "main_panel", IDParam(0x1B42B9DEu));
	if (passwordBox != NULL) {
		passwordBox->SetImeParam(passwordIme);
		passwordBox->SetString(InitialSetupData::Instance()->GetPassword());
		passwordBox->AddEventCallback(0x10000007, OnTextBoxEvent, this);
		passwordBox->AddEventCallback(0x1000000B, OnTextBoxEvent, this);
		passwordBox->AddEventCallback(0x10000008, OnTextBoxEvent, this);
		passwordBox->AddEventCallback(0x10000006, OnTextBoxEvent, this);
	}

	EnableDrawTarget(FindPageChild("main_panel", IDParam(0x33B23E32u)));
	if (isDolceModel()) {
		ui::ScrollView *scrollView =
			FIND_PAGE_CHILD(ui::ScrollView, "main_panel", IDParam(0x33B23E32u));
		if (scrollView != NULL)
			scrollView->SetVerticalScrollBar(NULL);
	}
}

void PageSignInInput::OnOpen()
{
	InitialSetupApp::Create()->SetProceedVisible(false);
	InitialSetupApp::Create()->SetBackVisible(false);
	BuildInputPanel();

	Plugin *plugin = Plugin::Find("initialsetup_plugin");
	InitialSetupApp::Create()->SetFooterVisible(false);
	ShowBusyPage(plugin->GetString(IDParam(0x632B6733u)));
	m_state = 0;
	InitialSetupData::Instance()->Logout(OnLogoutCallback, this);
}

void PageSignInInput::OnLogoutComplete(int32_t result)
{
	Plugin *plugin = Plugin::Find("initialsetup_plugin");

	InitialSetupApp::Create()->SetFooterVisible(true);
	if (result == 0) {
		SwitchSubPage("main_panel");
		m_state = 1;
		InitialSetupApp::Create()->SetProceedVisible(true);
		InitialSetupApp::Create()->SetBackVisible(true);
		UpdateFooterLocks();
	} else if (result == -1) {
		InitialSetupApp::Create()->PrevPage();
	} else if (result == -2) {
		InitialSetupData::Instance()->SetNetworkConfigured(true);
		if (isDolceModel())
			ShowMessagePage("error_panel", plugin->GetString(IDParam(0xD883CF28u)), 1);
		else
			ShowMessagePage("error_panel", plugin->GetString(IDParam(0x2698F0E9u)), 1);
		m_state = 2;
	} else {
		InitialSetupData::Instance()->SetNetworkConfigured(true);
		ShowMessagePage("error_panel", plugin->GetString(IDParam(0xDC60454Cu)), 1);
		m_state = 2;
	}
}

void PageSignInInput::OnLogoutCallback(int32_t result, void *userdata)
{
	if (userdata != NULL)
		static_cast<PageSignInInput *>(userdata)->OnLogoutComplete(result);
}

void PageSignInInput::OnTextCommitted(int32_t field, const wstring &text)
{
	ui::TextBox *emailBox = FIND_PAGE_CHILD(ui::TextBox, "main_panel", IDParam(0x9FB3FBC9u));
	ui::TextBox *passwordBox = FIND_PAGE_CHILD(ui::TextBox, "main_panel", IDParam(0x1B42B9DEu));

	if (emailBox != NULL && passwordBox != NULL && !emailBox->IsEditing() &&
	    !passwordBox->IsEditing()) {
		ExpandScrollBox(FindPageChild("main_panel", IDParam(0x33B23E32u)));
		if (field == 0)
			ScrollToTop(FindPageChild("main_panel", IDParam(0x33B23E32u)), 0.0f,
				    200.0f);
		else if (field == 1)
			ScrollToBottom(FindPageChild("main_panel", IDParam(0x33B23E32u)), 0.0f);
	}

	if (field == 0)
		InitialSetupData::Instance()->SetEmail(text);
	else if (field == 1)
		InitialSetupData::Instance()->SetPassword(text);

	UpdateFooterLocks();
}

void PageSignInInput::OnTextNext(int32_t field)
{
	ui::TextBox *passwordBox = FIND_PAGE_CHILD(ui::TextBox, "main_panel", IDParam(0x1B42B9DEu));
	if (passwordBox != NULL) {
		if (field == 0)
			passwordBox->BeginEdit();
		else if (field == 1)
			passwordBox->EndEdit();
	}
}

void PageSignInInput::OnTextBeginEdit(int32_t field)
{
	ShrinkScrollBox(FindPageChild("main_panel", IDParam(0x33B23E32u)));
	if (field == 0)
		ScrollToTop(FindPageChild("main_panel", IDParam(0x33B23E32u)), 0.0f, 200.0f);
	else if (field == 1)
		ScrollToBottom(FindPageChild("main_panel", IDParam(0x33B23E32u)), 0.0f);

	InitialSetupApp::Create()->SetBackLocked(false);
	InitialSetupApp::Create()->SetProceedLocked(false);
}

void PageSignInInput::OnTextBoxEvent(int32_t eventId, ui::Handler *handler, ui::Event *event,
				     void *userdata)
{
	(void)event;
	PageSignInInput *self = static_cast<PageSignInInput *>(userdata);
	ui::Widget *widget = static_cast<ui::Widget *>(handler);
	wstring text;

	switch (eventId) {
	case 0x10000007:
		if (widget->m_name.GetIDHash() == IDParam(string("signin_input_1")).GetIDHash())
			self->OnTextBeginEdit(0);
		else if (widget->m_name.GetIDHash() ==
			 IDParam(string("signin_input_2")).GetIDHash())
			self->OnTextBeginEdit(1);
		break;
	case 0x1000000B:
		if (widget->m_name.GetIDHash() == IDParam(string("signin_input_1")).GetIDHash())
			self->OnTextNext(0);
		else if (widget->m_name.GetIDHash() ==
			 IDParam(string("signin_input_2")).GetIDHash())
			self->OnTextNext(1);
		break;
	case 0x10000008:
		widget->GetString(text);
		if (widget->m_name.GetIDHash() == IDParam(string("signin_input_1")).GetIDHash())
			self->OnTextCommitted(0, text);
		else if (widget->m_name.GetIDHash() ==
			 IDParam(string("signin_input_2")).GetIDHash())
			self->OnTextCommitted(1, text);
		break;
	case 0x10000006:
		ScePafMisc_CAABF0B0(0x7F, 30.0f);
		break;
	default:
		break;
	}
}
