/*
 * dailychecker_bg_calendar.cpp: SceCalendarSyncJob (0x81003f90..0x810040d0).
 */
#include "dailychecker_bg.h"

#include <std/stdio.h>
#include <kernel/appmgr.h>

CalendarSyncJob::CalendarSyncJob()
	: DailyCheckerJobBase("SceCalendarSyncJob", NULL)
{
	sce_paf_printf_dummy();
}

CalendarSyncJob::~CalendarSyncJob()
{
	sce_paf_printf_dummy();
}

bool CalendarSyncJob::ShouldRun(void)
{
	sce_paf_printf_dummy();
	return true;
}

bool CalendarSyncJob::IsCritical(void)
{
	sce_paf_printf_dummy();
	return false;
}

int CalendarSyncJob::Run(void)
{
	sce_paf_printf_dummy();
	if (IsCanceled()) {
		sce_paf_printf_dummy();
		return -1;
	}

	paf::string appName("NPXS10092");
	paf::string param("calendar_bg:type=sync_calendar&");
	sceAppMgrLaunchAppByName(0x30000, appName.c_str(), param.c_str());
	sce_paf_printf_dummy();
	return 0;
}

void CalendarSyncJob::Finish(int result)
{
	(void)result;
}
