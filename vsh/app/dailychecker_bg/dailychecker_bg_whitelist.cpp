/*
 * dailychecker_bg_whitelist.cpp: SceUpdateLaunchableListJob (0x810043d4..0x81004440).
 */
#include "dailychecker_bg.h"

#include <vsh/app/game/game_plugin/white_list.h>

UpdateLaunchableListJob::UpdateLaunchableListJob()
	: DailyCheckerJobBase("SceUpdateLaunchableListJob", NULL)
{
}

UpdateLaunchableListJob::~UpdateLaunchableListJob()
{
}

int UpdateLaunchableListJob::Run(void)
{
	return gameWhiteListDownload();
}

void UpdateLaunchableListJob::Finish(int result)
{
	(void)result;
}

bool UpdateLaunchableListJob::IsCritical(void)
{
	return false;
}
