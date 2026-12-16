/*
 * page_account_select: new account creation intro notice wizard page
 * (Page 7, 0x8101be68..0x8101c0e8).
 */
#include <stddef.h>
#include <stdint.h>
#include <plugin.h>
#include "initialsetup_pages.h"

using namespace paf;

PageAccountSelect::PageAccountSelect()
{
}

PageAccountSelect::~PageAccountSelect()
{
}

void PageAccountSelect::OnBack()
{
	ScrollToTop(FindPageChild("main_panel", IDParam(0x33B23E32u)), 0.0f, 0.0f);
	InitialSetupApp::Create()->SetProceedConfirm(true);
}

void PageAccountSelect::OnProceed()
{
	InitialSetupApp::Create()->NextPage(10);
}

void PageAccountSelect::OnCancel()
{
	InitialSetupApp::Create()->PrevPage();
}

void PageAccountSelect::OnOpen()
{
	Plugin *plugin = Plugin::Find("initialsetup_plugin");
	ShowMessagePage("main_panel", plugin->GetString(IDParam(0x501065FEu)), 0);
	InitialSetupApp::Create()->SetProceedConfirm(true);
}
