/*
 * page_account_link_check: existing PSN account link choice wizard page
 * (Page 6, 0x8101e130..0x8101eb18).
 */
#include <stddef.h>
#include <stdint.h>
#include <kernel/appmgr.h>
#include <libnetctl.h>
#include <kernel/regmgr.h>
#include <plugin.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include "initialsetup_pages.h"

extern "C" int32_t SceNetCtl_32237A58(int32_t *state);

using namespace paf;

namespace {

uint32_t kAccountLinkCheckIds[2] = {
	0x086B25D1u,
	0x52D634EDu,
};

} /* namespace */

PageAccountLinkCheck::PageAccountLinkCheck()
	: InitialSetupPageBase(),
	  FirstBootPageBase("account_link_check"),
	  m_selected(0),
	  m_launchedWifi(false)
{
	m_view = new SystemLanguageView(this);
}

PageAccountLinkCheck::~PageAccountLinkCheck()
{
	delete m_view;
}

void PageAccountLinkCheck::OnBack()
{
	if (InitialSetupData::Instance()->IsNetworkConfigured()) {
		m_selected = 1;
		m_view->Select(1);
	}
	InitialSetupData::Instance()->SetNetworkConfigured(false);
	m_view->ScrollToSelected();
}

void PageAccountLinkCheck::OnProceed()
{
	if (isDolceModel()) {
		if (m_selected == 1) {
			InitialSetupApp::Create()->NextPage(7);
		} else {
			int32_t state = 0;
			int32_t configDone = 0;
			if (sceNetCtlInetGetState(&state) == 0 &&
			    (state == 3 ||
			     (sceRegMgrGetKeyInt("/CONFIG/NET/ETH/COMMON", "config_done",
						 &configDone) == 0 &&
			      configDone == 1))) {
				InitialSetupApp::Create()->NextPage(8);
			} else {
				m_launchedWifi = true;
				sceAppMgrLaunchAppByName2("NPXS10016", "wifi::easy", NULL);
			}
		}
	} else {
		InitialSetupApp::Create()->NextPage(m_selected == 0 ? 8 : 7);
	}
}

void PageAccountLinkCheck::OnCancel()
{
	InitialSetupApp::Create()->PrevPage();
}

void PageAccountLinkCheck::OnSystemEvent(const int32_t *event)
{
	if (*event == 0x10000003 && isDolceModel() && m_launchedWifi) {
		bool connected = false;
		int32_t state = 0;
		if (sceNetCtlInetGetState(&state) == 0) {
			if (state == 3) {
				connected = true;
			} else {
				int32_t configDone = 0;
				if (sceRegMgrGetKeyInt("/CONFIG/NET/ETH/COMMON", "config_done",
						       &configDone) == 0) {
					connected = (configDone == 1);
				}
			}
		}
		int32_t ethState = 1;
		SceNetCtl_32237A58(&ethState);
		if (connected || ethState == 3) {
			InitialSetupApp::Create()->NextPage(8);
		} else {
			m_selected = 1;
			m_view->Select(1);
		}
		m_launchedWifi = false;
	}
}

const wchar_t *PageAccountLinkCheck::GetLanguageString(int32_t index)
{
	Plugin *plugin = Plugin::Find("initialsetup_plugin");
	return plugin->GetString(IDParam(kAccountLinkCheckIds[index]));
}

void PageAccountLinkCheck::SelectLanguage(int32_t index)
{
	m_selected = index;
	InitialSetupApp::Create()->SetProceedConfirm(true);
}

void PageAccountLinkCheck::OnOpen()
{
	OpenSubPage("main_panel", IDParam(0x11751C6Eu));
	if (isDolceModel()) {
		Plugin *plugin = Plugin::Find("initialsetup_plugin");
		ui::Text *title = FIND_PAGE_CHILD(ui::Text, "main_panel", IDParam(0xB1145FB2u));
		if (title != NULL)
			title->SetString(plugin->GetString(IDParam(0x84516605u)));
	}
	ui::Plane *plane = FIND_PAGE_CHILD(ui::Plane, "main_panel", IDParam(0xB4222594u));
	m_view->Build(plane, 2, 0, 350.0f);
	m_view->Select(m_selected);
	RegisterTitleAdjust(FindPageChild("main_panel", IDParam(0xB1145FB2u)));
	SwitchSubPage("main_panel");
}
