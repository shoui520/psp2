/*
 * page_signin_execute: PSN sign-in execution and error/notice page (Page 9, 0x81013a9c..0x81015180).
 */
#include <stddef.h>
#include <stdint.h>
#include <msg_dialog_util.h>
#include <plugin.h>
#include "initialsetup_pages.h"

using namespace paf;

PageSignInExecute::PageSignInExecute() : m_state(0)
{
}

PageSignInExecute::~PageSignInExecute()
{
}

void PageSignInExecute::OnBack()
{
	ScrollToTop(FindPageChild("notice_panel", IDParam(0x33B23E32u)), 0.0f, 0.0f);
	InitialSetupApp::Create()->SetProceedConfirm(true);
}

void PageSignInExecute::OnCancel()
{
	if (m_state == 1 || m_state == 2)
		InitialSetupApp::Create()->PrevPage();
}

void PageSignInExecute::OnProceed()
{
	if (m_state == 1)
		InitialSetupApp::Create()->NextPage(15);
	else if (m_state == 2)
		InitialSetupApp::Create()->NextPage(13);
}

void PageSignInExecute::ShowNoticePanel()
{
	Plugin *plugin = Plugin::Find("initialsetup_plugin");

	InitialSetupApp::Create()->SetProceedText(plugin->GetString(IDParam(0x805BECA6u)));
	InitialSetupApp::Create()->SetProceedVisible(true);
	InitialSetupApp::Create()->SetBackVisible(true);

	wstring email = InitialSetupData::Instance()->GetEmail();
	wstring formatted(static_cast<const wchar_t *>(NULL));
	wstring body(static_cast<const wchar_t *>(NULL));

	formatted = MsgDialogFormat(plugin->GetString(IDParam(0x8F322688u)), email.c_str(), L"",
				    L"", L"", L"", L"", L"", L"", L"", L"", L"");
	body = formatted + L"\n\n" + plugin->GetString(IDParam(0x5F310F23u)) + L"\n" +
	       plugin->GetString(IDParam(0x4CC124E8u)) + L"\n";

	if (*InitialSetupData::Instance()->GetErrorMessagePtr() == "jp")
		body += plugin->GetString(IDParam(0x128E2B03u));
	else
		body += plugin->GetString(IDParam(0xAFA4C918u));

	ShowMessagePage("notice_panel", body, 0);
}

void PageSignInExecute::OnDialogButton(const string &pageName, int32_t buttonIndex)
{
	(void)buttonIndex;
	Plugin *plugin = Plugin::Find("initialsetup_plugin");

	if (pageName == "error_panel") {
		if (m_state == 1) {
			ShowNoticePanel();
		} else if (m_state == 3) {
			if (isDolceModel())
				ShowMessagePage("complete_panel",
						plugin->GetString(IDParam(0xD6B4C821u)), 1);
			else
				ShowMessagePage("complete_panel",
						plugin->GetString(IDParam(0xD8F2623Fu)), 1);
		} else {
			InitialSetupApp::Create()->PrevPage();
		}
	} else if (pageName == "complete_panel") {
		InitialSetupApp::Create()->NextPage(17);
	}
}

void PageSignInExecute::OnOpen()
{
	InitialSetupApp::Create()->SetProceedVisible(false);
	InitialSetupApp::Create()->SetBackVisible(false);

	Plugin *plugin = Plugin::Find("initialsetup_plugin");
	InitialSetupApp::Create()->SetFooterVisible(false);
	ShowBusyPage(plugin->GetString(IDParam(0x632B6733u)));
	m_state = 0;
	InitialSetupData::Instance()->SignIn(OnSignInCallback, this);
}

void PageSignInExecute::ShowErrorPanel(int32_t result)
{
	Plugin *plugin = Plugin::Find("initialsetup_plugin");

	switch (result) {
	case -15:
		ShowMessagePage("error_panel", plugin->GetString(IDParam(0x5FF1D56Cu)), 1);
		break;
	case -14:
		ShowMessagePage("error_panel", plugin->GetString(IDParam(0x546E63C5u)), 1);
		break;
	case -8:
		ShowMessagePage("error_panel", plugin->GetString(IDParam(0xEF8B3350u)), 1);
		break;
	case -7:
		if (isDolceModel())
			ShowMessagePage("error_panel", plugin->GetString(IDParam(0x16542DECu)), 1);
		else
			ShowMessagePage("error_panel", plugin->GetString(IDParam(0xB20B33B7u)), 1);
		break;
	case -5:
		ShowMessagePage("error_panel", plugin->GetString(IDParam(0x391BA5FAu)), 1);
		break;
	case -4:
		ShowMessagePage("error_panel", plugin->GetString(IDParam(0x6FF4BFE4u)), 1);
		break;
	case -3:
		ShowMessagePage("error_panel", plugin->GetString(IDParam(0xD7D2840Bu)), 1);
		break;
	default:
		ShowMessagePage("error_panel", plugin->GetString(IDParam(0xDC60454Cu)), 1);
		break;
	}
}

void PageSignInExecute::OnSignInComplete(int32_t result)
{
	Plugin *plugin = Plugin::Find("initialsetup_plugin");

	InitialSetupApp::Create()->SetFooterVisible(true);
	if (result == 0) {
		if (isDolceModel())
			ShowMessagePage("complete_panel", plugin->GetString(IDParam(0xD6B4C821u)),
					1);
		else
			ShowMessagePage("complete_panel", plugin->GetString(IDParam(0xD8F2623Fu)),
					1);
	} else {
		switch (result) {
		case -1:
			InitialSetupApp::Create()->PrevPage();
			break;
		case -7:
			ShowErrorPanel(-7);
			m_state = 3;
			break;
		case -8:
			InitialSetupApp::Create()->SetPreviewLocale(
				static_cast<Locale>(InitialSetupData::Instance()->GetErrorCode()));
			ShowErrorPanel(-8);
			m_state = 1;
			break;
		default:
			ShowErrorPanel(result);
			m_state = 4;
			break;
		}
	}
}

void PageSignInExecute::OnSignInCallback(int32_t result, void *userdata)
{
	if (userdata != NULL)
		static_cast<PageSignInExecute *>(userdata)->OnSignInComplete(result);
}
