/*
 * page_location_notice: location/privacy notice page (Page 16, 0x8100eb98..0x8100ee40).
 */
#include <plugin.h>
#include <widget/w_plane.h>
#include "initialsetup_pages.h"

using namespace paf;

PageLocationNotice::PageLocationNotice()
{
}

PageLocationNotice::~PageLocationNotice()
{
}

void PageLocationNotice::OnCancel()
{
	GetPlane()->m_composite_focus = true;
	InitialSetupApp::Create()->PrevPage();
}

void PageLocationNotice::OnDialogButton(const string &pageName, int32_t buttonIndex)
{
	if (pageName == "main_panel" && buttonIndex == 0)
		InitialSetupApp::Create()->NextPage(17);
}

void PageLocationNotice::OnOpen()
{
	Plugin *plugin = Plugin::Find("initialsetup_plugin");

	InitialSetupApp::Create()->SetProceedVisible(false);
	if (isDolceModel())
		ShowMessagePage("main_panel", plugin->GetString(IDParam(0xD6B4C821u)), 1);
	else
		ShowMessagePage("main_panel", plugin->GetString(IDParam(0xD8F2623Fu)), 1);
}
