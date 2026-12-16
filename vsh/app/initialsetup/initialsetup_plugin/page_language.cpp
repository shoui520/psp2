/*
 * page_language: system language selection wizard page
 * (Page 0, 0x8101eb18..0x8101f2c8).
 */
#include <stddef.h>
#include <stdint.h>
#include <plugin.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include "initialsetup_pages.h"

using namespace paf;

PageLanguage::PageLanguage()
	: InitialSetupPageBase(), FirstBootPageBase("systemlang"), m_selected(-1)
{
	m_view = new SystemLanguageView(this);
	m_model = new SystemLanguageModel();
}

PageLanguage::~PageLanguage()
{
	delete m_view;
	delete m_model;
}

void PageLanguage::OnBack()
{
	m_view->ScrollToSelected();
}

void PageLanguage::OnProceed()
{
	InitialSetupApp::Create()->NextPage(1);
	EnqueueDataAccess(1);
}

const wchar_t *PageLanguage::GetLanguageString(int32_t index)
{
	return m_model->GetLanguageString(index);
}

void PageLanguage::SelectLanguage(int32_t index)
{
	InitialSetupApp::Create()->SetSystemLocale(m_model->GetLocale(index));
	Plugin *plugin = Plugin::Find("initialsetup_plugin");
	ui::Text *title = FIND_PAGE_CHILD(ui::Text, "main_panel", IDParam(0xB1145FB2u));
	if (title != NULL)
		title->SetString(plugin->GetString(IDParam(0x693724D1u)));
	m_selected = index;
	InitialSetupApp::Create()->SetProceedConfirm(true);
}

void PageLanguage::OnOpen()
{
	InitialSetupApp::Create()->SetBackVisible(false);
	OpenSubPage("main_panel", IDParam(0xFD318EADu));
	ui::Plane *plane = FIND_PAGE_CHILD(ui::Plane, "main_panel", IDParam(0xB4222594u));
	m_view->Build(plane, m_model->GetCount(), 0, m_model->GetHeight());
	SwitchSubPage("main_panel");
	EnqueueDataAccess(0);
}

int32_t PageLanguage::OnDataAccess(uint16_t jobId)
{
	switch (jobId) {
	case 0:
		m_selected = m_model->GetSystemLanguageIndex();
		break;
	case 1:
		m_model->SetLanguage(m_selected);
		m_model->ApplyImeLanguage(m_selected);
		break;
	default:
		break;
	}
	return 0;
}

void PageLanguage::OnDataAccessComplete(uint16_t jobId, int32_t result)
{
	(void)result;
	if (jobId == 0)
		m_view->Select(m_selected);
}
