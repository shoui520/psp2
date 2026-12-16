/*
 * page_account_check: PSN account ownership question wizard page
 * (Page 5, 0x8101d708..0x8101dcb4).
 */
#include <stddef.h>
#include <stdint.h>
#include <plugin.h>
#include <widget/w_plane.h>
#include "initialsetup_pages.h"

using namespace paf;

namespace {

uint32_t kAccountCheckIds[2] = {
	0x567F9D1Cu,
	0xEB442FF8u,
};

} /* namespace */

PageAccountCheck::PageAccountCheck()
	: InitialSetupPageBase(), FirstBootPageBase("account_check"), m_selected(0)
{
	m_view = new SystemLanguageView(this);
}

PageAccountCheck::~PageAccountCheck()
{
	delete m_view;
}

void PageAccountCheck::OnBack()
{
	m_view->ScrollToSelected();
}

void PageAccountCheck::OnProceed()
{
	InitialSetupApp::Create()->NextPage(m_selected == 0 ? 6 : 7);
}

void PageAccountCheck::OnCancel()
{
	InitialSetupApp::Create()->PrevPage();
}

const wchar_t *PageAccountCheck::GetLanguageString(int32_t index)
{
	Plugin *plugin = Plugin::Find("initialsetup_plugin");
	return plugin->GetString(IDParam(kAccountCheckIds[index]));
}

void PageAccountCheck::SelectLanguage(int32_t index)
{
	m_selected = index;
	InitialSetupApp::Create()->SetProceedConfirm(true);
}

void PageAccountCheck::OnOpen()
{
	OpenSubPage("main_panel", IDParam(0x3D2FD610u));
	ui::Plane *plane = FIND_PAGE_CHILD(ui::Plane, "main_panel", IDParam(0xB4222594u));
	m_view->Build(plane, 2, 0, 366.0f);
	m_view->Select(m_selected);
	RegisterTitleAdjust(FindPageChild("main_panel", IDParam(0xB1145FB2u)));
	SwitchSubPage("main_panel");
}
