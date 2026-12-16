/*
 * page_birth_date: PSN birth date entry wizard page
 * (Page 12, 0x8101c0e8..0x8101c8f8).
 */
#include <stddef.h>
#include <stdint.h>
#include <kernel/regmgr.h>
#include <plugin.h>
#include <widget/w_plane.h>
#include "initialsetup_pages.h"

using namespace paf;

PageBirthDate::PageBirthDate()
	: m_view(),
	  m_year(DateTimeSettingModel::Instance()->GetDefaultYear()),
	  m_month(1),
	  m_day(1),
	  m_reserved(0)
{
}

PageBirthDate::~PageBirthDate()
{
}

void PageBirthDate::OnBack()
{
	GetPlane()->m_composite_focus = false;
	m_view->Focus();
}

void PageBirthDate::OnProceed()
{
	if (!m_view->IsBusy()) {
		GetPlane()->m_composite_focus = true;
		InitialSetupApp::Create()->NextPage(16);
		EnqueueDataAccess(1);
	}
}

void PageBirthDate::OnCancel()
{
	if (!m_view->IsBusy()) {
		m_view->Cancel();
		m_view.reset();
		InitialSetupApp::Create()->PrevPage();
	}
}

void PageBirthDate::OnOpen()
{
	Plugin *plugin = Plugin::Find("initialsetup_plugin");
	OpenSubPage("main_panel", IDParam(0x96018F5Fu));
	ui::Plane *plane = FIND_PAGE_CHILD(ui::Plane, "main_panel", IDParam(0x2818319Au));

	DateTimeSettingParam param;
	SceDateTime dt = { static_cast<uint16_t>(m_year), static_cast<uint16_t>(m_month),
			   static_cast<uint16_t>(m_day), 0, 0, 0, 0 };
	param.dateTime = dt;
	param.mode = 1;
	param.showSeconds = 1;
	param.dateFormat = DateTimeSettingModel::Instance()->GetDateFormat();
	param.minYear = 1900;
	param.maxYear = DateTimeSettingModel::Instance()->GetMaxYear();
	param.plugin = plugin;
	param.parentPlane = plane;

	m_view = common::SharedPtr<DateTimeSettingView>(new DateTimeSettingView());
	m_view->Build(param);
	m_view->SetChangeCallback(OnDateChangedCallback, this);
	RegisterScaleToWidth(FindPageChild("main_panel", IDParam(0xB1145FB2u)), 680);
	SwitchSubPage("main_panel");
}

void PageBirthDate::OnDateChangedCallback(void *userdata)
{
	PageBirthDate *self = static_cast<PageBirthDate *>(userdata);
	if (self != NULL) {
		SceDateTime dt = { 0, 1, 1, 0, 0, 0, 0 };
		self->m_view->GetSelectedDateTime(&dt);
		self->m_year = static_cast<int16_t>(dt.year);
		self->m_month = static_cast<int16_t>(dt.month);
		self->m_day = static_cast<int16_t>(dt.day);
	}
}

int32_t PageBirthDate::SaveBirthDate()
{
	RegMgrKeyInfo keys[3];
	keys[0].size = sizeof(RegMgrKeyInfo);
	keys[0].name = "yob";
	keys[0].type = 0;
	keys[0].valueSize = sizeof(int32_t);
	keys[0].value = m_year;

	keys[1].size = sizeof(RegMgrKeyInfo);
	keys[1].name = "mob";
	keys[1].type = 0;
	keys[1].valueSize = sizeof(int32_t);
	keys[1].value = m_month;

	keys[2].size = sizeof(RegMgrKeyInfo);
	keys[2].name = "dob";
	keys[2].type = 0;
	keys[2].valueSize = sizeof(int32_t);
	keys[2].value = m_day;

	int32_t err = sceRegMgrSetKeys("/CONFIG/NP", keys, 3);
	if (err != 0)
		logRegMgrError(err);
	return err;
}

int32_t PageBirthDate::OnDataAccess(uint16_t jobId)
{
	if (jobId == 1)
		return SaveBirthDate();
	return 0;
}
