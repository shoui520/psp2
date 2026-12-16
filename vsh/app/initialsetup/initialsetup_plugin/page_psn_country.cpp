/*
 * page_psn_country: PSN country/region selection wizard page
 * (Page 10, 0x8101c8f8..0x8101d03c).
 */
#include <stddef.h>
#include <stdint.h>
#include <kernel/regmgr.h>
#include <plugin.h>
#include <widget/w_plane.h>
#include "initialsetup_pages.h"

using namespace paf;

PagePsnCountry::PagePsnCountry()
	: InitialSetupPageBase(),
	  FirstBootPageBase("psn_country"),
	  m_countryIndex(0),
	  m_langIndex(-1),
	  m_countryCount(0)
{
	m_view = new SystemLanguageView(this);
}

PagePsnCountry::~PagePsnCountry()
{
	delete m_view;
}

void PagePsnCountry::OnBack()
{
	if (m_countryCount > 1) {
		m_view->ScrollToSelected();
	} else {
		InitialSetupApp::Create()->SetProceedConfirm(true);
	}
}

void PagePsnCountry::OnProceed()
{
	int32_t nextPage = 11;
	m_langIndex = getDefaultPsnLangIndex(getDefaultSystemLanguage());
	if (hasPsnLangSelection(m_countryIndex, m_langIndex)) {
		nextPage = 12;
	} else {
		m_langIndex = -1;
	}
	EnqueueDataAccess(1);
	InitialSetupApp::Create()->NextPage(nextPage);
}

void PagePsnCountry::OnCancel()
{
	InitialSetupApp::Create()->PrevPage();
}

const wchar_t *PagePsnCountry::GetLanguageString(int32_t index)
{
	Plugin *plugin = Plugin::Find("initialsetup_plugin");
	return plugin->GetString(IDParam(getPsnCountryNameId(index)));
}

void PagePsnCountry::SelectLanguage(int32_t index)
{
	m_countryIndex = index;
	InitialSetupApp::Create()->SetProceedConfirm(true);
}

void PagePsnCountry::OnOpen()
{
	OpenSubPage("main_panel", IDParam(0xD7252AF3u));
	ui::Plane *plane = FIND_PAGE_CHILD(ui::Plane, "main_panel", IDParam(0xB4222594u));

	m_countryCount = getPsnCountryCount();
	m_view->Build(plane, m_countryCount, 0, 348.0f);
	m_countryIndex = getDefaultPsnCountryIndex(getRegionCode(), getDefaultSystemLanguage());
	m_view->Select(m_countryIndex);

	RegisterScaleToWidth(FindPageChild("main_panel", IDParam(0xB1145FB2u)), 680);
	RegisterScaleToWidth(FindPageChild("main_panel", IDParam(0xA098A6B6u)), 680);
	SwitchSubPage("main_panel");

	if (m_countryCount <= 1) {
		InitialSetupApp::Create()->SetProceedConfirm(true);
		GetPlane()->m_composite_focus = true;
	}
}

int32_t PagePsnCountry::OnDataAccess(uint16_t jobId)
{
	if (jobId == 1) {
		int32_t err = sceRegMgrSetKeyStr("/CONFIG/NP", "country",
						 getPsnCountryCode(m_countryIndex), 3);
		if (err != 0) {
			logRegMgrError(err);
		} else if (m_langIndex >= 0) {
			err = sceRegMgrSetKeyStr("/CONFIG/NP", "lang", getPsnLangCode(m_langIndex),
						 6);
			if (err != 0)
				logRegMgrError(err);
		}
		return err;
	}
	return 0;
}
