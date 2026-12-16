/*
 * page_datetime: date and time setup wizard page (Page 2, 0x8100ee40..0x8100f854).
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <std/stdio.h>
#include <kernel/regmgr.h>
#include <plugin.h>
#include <widget/w_plane.h>
#include "initialsetup_pages.h"

using namespace paf;

PageDateTime::PageDateTime()
{
}

PageDateTime::~PageDateTime()
{
}

void PageDateTime::OnBack()
{
	m_view->Focus();
}

int32_t PageDateTime::ResetScreenLockRegistry()
{
	char path[64] = "";

	sce_paf_snprintf(path, sizeof(path), "%s/%s", "/CONFIG/SECURITY/SCREEN_LOCK", "times_left");
	int32_t err = sceRegMgrResetRegistryLv(path, 32);
	if (err != 0)
		logRegMgrError(err);

	sce_paf_memset(path, 0, sizeof(path));
	sce_paf_snprintf(path, sizeof(path), "%s/%s", "/CONFIG/SECURITY/SCREEN_LOCK",
			 "input_lock_time");
	err = sceRegMgrResetRegistryLv(path, 32);
	if (err != 0)
		logRegMgrError(err);

	return err;
}

void PageDateTime::OnProceed()
{
	if (InitialSetupApp::Create()->m_mode == 2) {
		if (!m_view->IsBusy()) {
			SceDateTime selected = { 0, 1, 1, 0, 0, 0, 0 };
			m_view->GetSelectedDateTime(&selected);
			SceDateTime dt = selected;
			dt.microsecond = 0;
			DateTimeSettingModel::Instance()->SetDateTime(&dt);
			ResetScreenLockRegistry();
			InitialSetupApp::Create()->Finish();
		}
		return;
	}

	if (m_view->IsBusy())
		return;

	int32_t telAvailable = 0;
	if (checkTelephonyAvailable(&telAvailable) != 0)
		telAvailable = 0;

	if (telAvailable != 0) {
		InitialSetupApp::Create()->NextPage(3);
	} else if (InitialSetupData::Instance()->IsSignedIn()) {
		InitialSetupApp::Create()->NextPage(16);
	} else {
		InitialSetupApp::Create()->NextPage(5);
	}
	EnqueueDataAccess(1);
}

void PageDateTime::OnCancel()
{
	m_view = common::SharedPtr<DateTimeSettingView>();
	InitialSetupApp::Create()->PrevPage();
}

void PageDateTime::OnOpen()
{
	Plugin *plugin = Plugin::Find("initialsetup_plugin");

	if (InitialSetupApp::Create()->m_mode == 2) {
		InitialSetupApp::Create()->SetProceedText(
			plugin->GetString(IDParam(0x805BECA6u)));
	}

	OpenSubPage("main_panel", IDParam(0xE1BD4F30u));
	ui::Plane *plane = FIND_PAGE_CHILD(ui::Plane, "main_panel", IDParam(0x2818319Au));

	SceDateTime dt = { 0, 1, 1, 0, 0, 0, 0 };
	DateTimeSettingModel *model = DateTimeSettingModel::Instance();
	if (model->HasStoredDateTime()) {
		if (model->GetCurrentDateTime(&dt) != 0)
			return;
	} else {
		model->GetDefaultDateTime(&dt);
	}

	DateTimeSettingParam param;
	param.dateTime = dt;
	param.mode = 0;
	param.showSeconds = 1;
	param.dateFormat = model->GetDateFormat();
	param.timeFormat = model->GetTimeFormat();
	param.minYear = model->GetMinYear();
	param.maxYear = model->GetMaxYear();
	param.amText = plugin->GetString(IDParam(0xB43853C8u));
	param.pmText = plugin->GetString(IDParam(0x2701888Fu));
	param.plugin = plugin;
	param.parentPlane = plane;

	m_view = common::SharedPtr<DateTimeSettingView>(new DateTimeSettingView());
	m_view->Build(param);
	SwitchSubPage("main_panel");
}

int32_t PageDateTime::OnDataAccess(uint16_t jobId)
{
	if (jobId == 1) {
		SceDateTime selected = { 0, 1, 1, 0, 0, 0, 0 };
		m_view->GetSelectedDateTime(&selected);
		SceDateTime dt = selected;
		dt.microsecond = 0;
		DateTimeSettingModel::Instance()->SetDateTime(&dt);
	}
	return 0;
}
