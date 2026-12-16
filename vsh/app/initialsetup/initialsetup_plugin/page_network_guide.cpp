/*
 * page_network_guide: network setup guide page (Page 4, 0x81011298..0x81011420).
 */
#include <plugin.h>
#include "initialsetup_pages.h"

using namespace paf;

PageNetworkGuide::PageNetworkGuide()
{
}

PageNetworkGuide::~PageNetworkGuide()
{
}

void PageNetworkGuide::OnProceed()
{
	InitialSetupApp::Create()->NextPage(5);
}

void PageNetworkGuide::OnCancel()
{
	InitialSetupApp::Create()->PrevPage();
}

void PageNetworkGuide::OnOpen()
{
	Plugin *plugin = Plugin::Find("initialsetup_plugin");

	ShowMessagePage("main_panel", plugin->GetString(IDParam(0xA020BF6Fu)), 0);
}
