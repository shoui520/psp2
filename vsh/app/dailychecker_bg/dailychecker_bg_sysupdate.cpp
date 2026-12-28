/*
 * dailychecker_bg_sysupdate.cpp: SceSystemUpdateCheckJob (0x81016eec..0x810171c4).
 */
#include "dailychecker_bg.h"

#include <thread/thread.h>
#include <vsh/lowlayer/src/ipmi/client.h>
#include <vsh/app/settings/system_update_plugin/src/system_update_plugin_viewctrl.h>

class DailySystemUpdateClient : public SystemUpdateIpmiClient {
public:
	int CheckDailyUpdate(void);
};

int DailySystemUpdateClient::CheckDailyUpdate(void)
{
	if (m_client == NULL)
		return -4;
	int result = 0;
	m_client->invokeSyncMethod(1004, NULL, 0, &result, NULL, NULL, 0);
	return result;
}

static DailySystemUpdateClient *s_sysUpdateClient;

SystemUpdateCheckJob::SystemUpdateCheckJob()
	: DailyCheckerJobBase("SceSystemUpdateCheckJob", NULL)
{
}

SystemUpdateCheckJob::~SystemUpdateCheckJob()
{
}

bool SystemUpdateCheckJob::ShouldRun(void)
{
	return dcRegCheckIntOne("/CONFIG/NP2/AUTOUPDATE", "system");
}

bool SystemUpdateCheckJob::IsCritical(void)
{
	return true;
}

int SystemUpdateCheckJob::Run(void)
{
	if (IsCanceled())
		return -1;

	s_sysUpdateClient = new DailySystemUpdateClient;
	if (s_sysUpdateClient != NULL) {
		if (s_sysUpdateClient->Connect("sce_daily_update") >= 0) {
			if (s_sysUpdateClient != NULL)
				s_sysUpdateClient->CheckDailyUpdate();
		}
	}

	if (s_sysUpdateClient != NULL) {
		for (int i = 0; i < 5; ++i) {
			if (s_sysUpdateClient->Disconnect() != -2)
				break;
			paf::thread::Sleep(100);
		}
		if (s_sysUpdateClient != NULL)
			delete s_sysUpdateClient;
		s_sysUpdateClient = NULL;
	}
	return 0;
}

void SystemUpdateCheckJob::Finish(int result)
{
	(void)result;
}
