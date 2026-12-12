/*
 * SceImposeNet (vs0:vsh/shell/impose_net_plugin.suprx):
 * Settings application (NPXS10016) launch job and activation watcher.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <common/shared_ptr.h>
#include <job/job.h>
#include "impose_net_plugin.h"

using namespace paf::common;
using namespace paf::job;

namespace {

struct AppMgrAppStatus {
	int32_t appId;
	uint8_t headerReserved[8];
	char titleId[16];
	uint8_t bodyReserved[24];
	int32_t pid;
	uint8_t tailReserved[76];
};

struct ShellAppLaunchOption {
	int32_t size;
	int32_t flags;
	int32_t reserved;
	int32_t priority;
	int32_t cpuAffinity;
	int32_t parentAppId;
	int32_t reservedTail[10];
};

struct ShellAppActivatedPayload {
	int32_t pid;
	int32_t appId;
};

class AppLaunchJob : public JobItem {
public:
	AppLaunchJob(int32_t mode, ImposeNetAppLauncher *launcher);
	virtual ~AppLaunchJob();
	virtual void Cancel();
	virtual int32_t Run();
	virtual void Finish(int32_t result);

	int32_t m_mode;
	ImposeNetAppLauncher *m_launcher;
};

} /* namespace */

ImposeNetAppLauncher::ImposeNetAppLauncher()
	: m_status(0), m_phase(0), m_settingsPid(0), m_eventRegistered(false),
	  m_callback(NULL), m_userdata(NULL)
{
}

ImposeNetAppLauncher::~ImposeNetAppLauncher()
{
	m_status = 0;
	m_callback = NULL;
	m_userdata = NULL;
}

int32_t ImposeNetAppLauncher::LaunchSettings(int32_t mode, ImposeNetAppLaunchCb cb, void *userdata)
{
	if (cb == NULL)
		return IMPOSE_NET_ERR_INTERNAL;

	m_callback = cb;
	m_userdata = userdata;

	AppMgrAppStatus status;

	if (sceAppMgrGetStatusByName("NPXS10016", &status) == 0)
		m_settingsPid = status.pid;

	SharedPtr<JobItem> job(new AppLaunchJob(mode, this));

	if (job.get() == NULL)
		return IMPOSE_NET_ERR_INTERNAL;

	ImposeNetJobQueueManager *mgr = ImposeNetJobQueueManager::GetInstance();
	JobQueue *queue = mgr->GetQueue(ImposeNetJobQueueManager::QUEUE_APP_LAUNCH);

	queue->Enqueue(job);
	return 0;
}

__attribute__((noinline))
void ImposeNetAppLauncher::OnJobFinished(int32_t jobResult, ImposeNetAppLauncher *launcher)
{
	if (launcher->m_phase == 2) {
		launcher->m_status = jobResult;
		if (launcher->m_callback != NULL)
			launcher->m_callback(jobResult, launcher->m_userdata);
		return;
	}

	int32_t status = (launcher->m_settingsPid > 0) ? 3 : 1;

	launcher->m_phase = 3;
	launcher->m_status = status;
	if (launcher->m_callback != NULL)
		launcher->m_callback(status, launcher->m_userdata);
}

void ImposeNetAppLauncher::UnregisterAppEvent(void)
{
	SceShell_E3D3A162(5, OnShellAppActivated, this);
}

void ImposeNetAppLauncher::RegisterAppEvent(void)
{
	SceShell_83D16CA8(5, OnShellAppActivated, this);
}

void ImposeNetAppLauncher::OnShellAppActivated(int32_t eventCode, const void *eventData,
					       SceSize dataSize, void *userdata)
{
	(void)dataSize;
	const ShellAppActivatedPayload *payload =
		static_cast<const ShellAppActivatedPayload *>(eventData);
	ImposeNetAppLauncher *self = static_cast<ImposeNetAppLauncher *>(userdata);
	AppMgrAppStatus status;

	if (eventCode == 5 &&
	    sceAppMgrGetStatusByAppId(payload->appId, &status) >= 0 &&
	    sce_paf_strcmp(status.titleId, "NPXS10016") == 0) {
		self->m_settingsPid = payload->pid;
		self->m_status = 2;
		if (self->m_callback != NULL)
			self->m_callback(2, self->m_userdata);
	}
}

namespace {

AppLaunchJob::AppLaunchJob(int32_t mode, ImposeNetAppLauncher *launcher)
	: JobItem("AppLaunchJob", NULL), m_mode(mode), m_launcher(launcher)
{
}

AppLaunchJob::~AppLaunchJob()
{
}

void AppLaunchJob::Cancel()
{
	JobItem::Cancel();
}

int32_t AppLaunchJob::Run()
{
	int32_t ret = 0;
	int32_t frontAppId = sceAppMgrGetAppIdByAppId(-6);
	ShellAppLaunchOption opt;

	sce_paf_memset(&opt, 0, sizeof(opt));
	opt.size = sizeof(opt);
	opt.flags = 0x70000;
	opt.priority = -1;
	opt.cpuAffinity = -1;
	opt.parentAppId = frontAppId;

	switch (m_mode) {
	case IMPOSE_NET_SETTINGS_WPS:
		SceShell_99893E59("NPXS10016", "wifi::wps", &opt);
		break;
	case IMPOSE_NET_SETTINGS_AOSS:
		SceShell_99893E59("NPXS10016", "wifi::aoss", &opt);
		break;
	case IMPOSE_NET_SETTINGS_RAKURAKU:
		SceShell_99893E59("NPXS10016", "wifi::rakuraku", &opt);
		break;
	case IMPOSE_NET_SETTINGS_MANUAL:
		SceShell_99893E59("NPXS10016", "wifi::manual", &opt);
		break;
	default:
		ret = -1;
		break;
	}
	return ret;
}

void AppLaunchJob::Finish(int32_t result)
{
	if (!IsCanceled())
		ImposeNetAppLauncher::OnJobFinished(result, m_launcher);
}

} /* namespace */
