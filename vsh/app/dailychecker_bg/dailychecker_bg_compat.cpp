/*
 * dailychecker_bg_compat.cpp: SceCompatJob (0x810040d0..0x810043d4).
 * Downloads compat_info.dat and extracts title_specific.bin via SceSblSsUpdateMgr.
 */
#include "dailychecker_bg.h"
#include "compat_info_updater.h"

static CompatInfoUpdater *s_compatUpdater;

CompatJob::CompatJob()
	: DailyCheckerJobBase("SceCompatJob", NULL)
{
	s_compatUpdater = new CompatInfoUpdater;
}

CompatJob::~CompatJob()
{
	if (s_compatUpdater != NULL) {
		delete s_compatUpdater;
		s_compatUpdater = NULL;
	}
}

int CompatJob::Run(void)
{
	if (s_compatUpdater != NULL)
		return s_compatUpdater->DownloadAndExtract();
	return -1;
}

void CompatJob::Finish(int result)
{
	(void)result;
	if (s_compatUpdater != NULL)
		s_compatUpdater->Cancel();
}

bool CompatJob::IsCritical(void)
{
	return false;
}
