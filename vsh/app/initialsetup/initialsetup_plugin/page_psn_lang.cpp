/*
 * page_psn_lang: PSN language selection wizard page
 * (Page 11, 0x8101d03c..0x8101d708).
 */
#include <stddef.h>
#include <stdint.h>
#include <kernel/regmgr.h>
#include <plugin.h>
#include <widget/w_plane.h>
#include "initialsetup_pages.h"

using namespace paf;

PagePsnLang::PagePsnLang()
	: InitialSetupPageBase(),
	  FirstBootPageBase("pns_lang"),
	  m_langPos(0),
	  m_countryIndex(0),
	  m_langCount(0)
{
	m_view = new SystemLanguageView(this);
}

PagePsnLang::~PagePsnLang()
{
	delete m_view;
}

void PagePsnLang::OnBack()
{
	if (m_langCount > 1) {
		m_view->ScrollToSelected();
	} else {
		InitialSetupApp::Create()->SetProceedConfirm(true);
	}
}

void PagePsnLang::OnProceed()
{
	InitialSetupApp::Create()->NextPage(12);
	EnqueueDataAccess(1);
}

void PagePsnLang::OnCancel()
{
	InitialSetupApp::Create()->PrevPage();
}

const wchar_t *PagePsnLang::GetLanguageString(int32_t index)
{
	Plugin *plugin = Plugin::Find("initialsetup_plugin");
	return plugin->GetString(IDParam(getPsnLangNameId(getPsnLangForCountry(m_countryIndex, index))));
}

void PagePsnLang::SelectLanguage(int32_t index)
{
	m_langPos = index;
	InitialSetupApp::Create()->SetProceedConfirm(true);
}

void PagePsnLang::OnOpen()
{
	OpenSubPage("main_panel", IDParam(0xC95461C5u));
	m_langPos = 0;
	ui::Plane *plane = FIND_PAGE_CHILD(ui::Plane, "main_panel", IDParam(0xB4222594u));
	m_view->Build(plane, 0, 0, 410.0f);
	m_view->Select(m_langPos);

	RegisterScaleToWidth(FindPageChild("main_panel", IDParam(0xB1145FB2u)), 680);
	SwitchSubPage("main_panel");
	EnqueueDataAccess(0);
}

int32_t PagePsnLang::OnDataAccess(uint16_t jobId)
{
	switch (jobId) {
	case 0: {
		char country[3] = { 0, 0, 0 };
		int32_t err = sceRegMgrGetKeyStr("/CONFIG/NP", "country", country, 3);
		if (err != 0)
			logRegMgrError(err);
		else
			m_countryIndex = findPsnCountryByCode(country);
		return err;
	}
	case 1: {
		int32_t langId = getPsnLangForCountry(m_countryIndex, m_langPos);
		int32_t err = sceRegMgrSetKeyStr("/CONFIG/NP", "lang", getPsnLangCode(langId), 6);
		if (err != 0)
			logRegMgrError(err);
		return err;
	}
	default:
		return 0;
	}
}

void PagePsnLang::OnDataAccessComplete(uint16_t jobId, int32_t result)
{
	(void)result;
	if (jobId == 0) {
		m_langCount = getPsnLangCountForCountry(m_countryIndex);
		m_view->ResetCells(m_langCount);
		if (m_langCount <= 1) {
			InitialSetupApp::Create()->SetProceedConfirm(true);
			GetPlane()->m_composite_focus = true;
		}
	}
}
