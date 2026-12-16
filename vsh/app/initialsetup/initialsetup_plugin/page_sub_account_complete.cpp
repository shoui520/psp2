/*
 * page_sub_account_complete: password-reset email dispatch wizard page
 * (Page 15, 0x8101dcb4..0x8101e130).
 */
#include <stddef.h>
#include <stdint.h>
#include <plugin.h>
#include <msg_dialog_util.h>
#include "initialsetup_pages.h"

using namespace paf;

PageSubAccountComplete::PageSubAccountComplete()
{
}

PageSubAccountComplete::~PageSubAccountComplete()
{
}

void PageSubAccountComplete::OnDialogButton(const string &pageName, int32_t buttonIndex)
{
	(void)buttonIndex;
	if (pageName == string("main_panel")) {
		InitialSetupData::Instance()->SetPassword(wstring());
		InitialSetupApp::Create()->RemoveHistoryFromTop(1);
	}
	InitialSetupApp::Create()->PrevPage();
}

void PageSubAccountComplete::OnOpen()
{
	InitialSetupApp::Create()->SetProceedVisible(false);
	InitialSetupApp::Create()->SetBackVisible(false);
	Plugin *plugin = Plugin::Find("initialsetup_plugin");
	InitialSetupApp::Create()->SetFooterVisible(false);
	ShowBusyPage(plugin->GetString(IDParam(0x632B6733u)));
	InitialSetupData::Instance()->UpdateAccount(OnCompleteCallback, this);
}

void PageSubAccountComplete::OnComplete(int32_t result)
{
	Plugin *plugin = Plugin::Find("initialsetup_plugin");
	InitialSetupApp::Create()->SetFooterVisible(true);

	if (result == 0) {
		wstring email = InitialSetupData::Instance()->GetEmail();
		wstring msg =
			MsgDialogFormat(plugin->GetString(IDParam(0xCFEF0105u)), email.c_str());
		ShowMessagePage("main_panel", msg, 1);
	} else {
		ShowMessagePage("error_panel", plugin->GetString(IDParam(0xDC60454Cu)), 1);
	}
}

void PageSubAccountComplete::OnCompleteCallback(int32_t result, void *userdata)
{
	static_cast<PageSubAccountComplete *>(userdata)->OnComplete(result);
}
