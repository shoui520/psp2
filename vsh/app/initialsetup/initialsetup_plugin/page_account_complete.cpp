/*
 * page_account_complete: credit card / account update execution wizard page
 * (Page 14, 0x8101b54c..0x8101be68).
 */
#include <stddef.h>
#include <stdint.h>
#include <plugin.h>
#include "initialsetup_pages.h"

using namespace paf;

PageAccountComplete::PageAccountComplete()
{
}

PageAccountComplete::~PageAccountComplete()
{
}

void PageAccountComplete::OnDialogButton(const string &pageName, int32_t buttonIndex)
{
	(void)buttonIndex;
	if (pageName == string("error_panel")) {
		InitialSetupApp::Create()->PrevPage();
	} else if (pageName == string("complete_panel")) {
		InitialSetupApp::Create()->NextPage(17);
	}
}

void PageAccountComplete::OnOpen()
{
	InitialSetupApp::Create()->SetProceedVisible(false);
	InitialSetupApp::Create()->SetBackVisible(false);
	Plugin *plugin = Plugin::Find("initialsetup_plugin");
	InitialSetupApp::Create()->SetFooterVisible(false);
	ShowBusyPage(plugin->GetString(IDParam(0x632B6733u)));

	if (*InitialSetupData::Instance()->GetGenderPtr() == 1) {
		InitialSetupData::Instance()->CreateSubAccount(OnCompleteCallback, this);
	} else {
		InitialSetupData::Instance()->CreateAccount(OnCompleteCallback, this);
	}
}

void PageAccountComplete::OnComplete(int32_t result)
{
	Plugin *plugin = Plugin::Find("initialsetup_plugin");
	InitialSetupApp::Create()->SetFooterVisible(true);

	switch (result) {
	case 0:
		InitialSetupApp::Create()->RestoreLocale();
		if (isDolceModel()) {
			ShowMessagePage("complete_panel", plugin->GetString(IDParam(0xD6B4C821u)), 1);
		} else {
			ShowMessagePage("complete_panel", plugin->GetString(IDParam(0xD8F2623Fu)), 1);
		}
		break;
	case -10:
		ShowMessagePage("error_panel", plugin->GetString(IDParam(0x72A0AEA5u)), 1);
		break;
	case -11:
		ShowMessagePage("error_panel", plugin->GetString(IDParam(0xDDB985B6u)), 1);
		break;
	case -12:
		ShowMessagePage("error_panel", plugin->GetString(IDParam(0xD284CD71u)), 1);
		break;
	case -13:
		ShowMessagePage("error_panel", plugin->GetString(IDParam(0x3498373Eu)), 1);
		break;
	default:
		ShowMessagePage("error_panel", plugin->GetString(IDParam(0xDC60454Cu)), 1);
		break;
	}
}

void PageAccountComplete::OnCompleteCallback(int32_t result, void *userdata)
{
	static_cast<PageAccountComplete *>(userdata)->OnComplete(result);
}
