/*
 * dailychecker_bg_main.cpp: Entry point and job queue loop for SceDailyCheckerBg (vs0:app/NPXS10079/eboot.bin).
 */
#include "dailychecker_bg.h"

#include <std/string.h>
#include <appmgr.h>
#include <kernel/appmgr.h>
#include <kernel/processmgr.h>
#include <kernel/sysmodule.h>
#include <kernel/sysmodule_ids.h>
#include <kernel/threadmgr.h>
#include <vsh/app/shell/src/livespace_db/lsdb_keys.h>
#include "app_common_net.h"

extern "C" {
int vshAppMgrGetPfsProcessStatus(void);
int sceNpCheckCallback(void);
int sceNetCtlCheckCallback(void);
}

#define DC_APP_EVENT_QUIT		0x20000001u
#define DC_APP_EVENT_PARAM		0x20000004u
#define DC_JOB_FLAG_DEFAULT		0x1u
#define DC_JOB_FLAG_REMOTE_DOWNLOAD	0x2u

static SceUInt8 s_netMemory[0x8000];
static bool s_pfsProcessStarted;
static SceUInt32 s_dispatchedFlags;

template <typename T>
static int dcEnqueueJob(paf::job::JobQueue *queue)
{
	paf::common::SharedPtr<paf::job::JobItem> job(new T);
	if (job.get() == NULL)
		return DAILYCHECKER_ERROR_NO_MEMORY;
	if (static_cast<DailyCheckerJobBase *>(job.get())->ShouldRun()) {
		int ret = queue->Enqueue(job);
		if (ret < 0)
			return ret;
	}
	return 0;
}

static int dcDispatchDefaultJobs(paf::job::JobQueue *queue)
{
	int ret;
	ret = dcEnqueueJob<PodlJob>(queue);
	if (ret < 0)
		return ret;
	ret = dcEnqueueJob<PsmJob>(queue);
	if (ret < 0)
		return ret;
	ret = dcEnqueueJob<CompatJob>(queue);
	if (ret < 0)
		return ret;
	ret = dcEnqueueJob<UpdateLaunchableListJob>(queue);
	if (ret < 0)
		return ret;
	ret = dcEnqueueJob<TrophySyncJob>(queue);
	if (ret < 0)
		return ret;
	ret = dcEnqueueJob<UpdateCheckJob>(queue);
	if (ret < 0)
		return ret;
	ret = dcEnqueueJob<SystemUpdateCheckJob>(queue);
	if (ret < 0)
		return ret;
	ret = dcEnqueueJob<UpdateLicenseJob>(queue);
	if (ret < 0)
		return ret;
	ret = dcEnqueueJob<UploadSavedataVitaJob>(queue);
	if (ret < 0)
		return ret;
	ret = dcEnqueueJob<UpdateAddContLicenseJob>(queue);
	if (ret < 0)
		return ret;
	ret = dcEnqueueJob<CalendarSyncJob>(queue);
	if (ret < 0)
		return ret;
	return 0;
}

static int dcDispatchAppParam(paf::job::JobQueue *queue, const char *param)
{
	if (sce_paf_strncmp(param, "RemoteDownload", 15) == 0) {
		if ((s_dispatchedFlags & DC_JOB_FLAG_REMOTE_DOWNLOAD) != 0)
			return 0;
		s_dispatchedFlags |= DC_JOB_FLAG_REMOTE_DOWNLOAD;
		paf::common::SharedPtr<paf::job::JobItem> job(new RemoteDownloadJob);
		if (job.get() == NULL)
			return DAILYCHECKER_ERROR_NO_MEMORY;
		if (static_cast<DailyCheckerJobBase *>(job.get())->ShouldRun())
			return queue->Enqueue(job);
		return 0;
	}
	if ((s_dispatchedFlags & DC_JOB_FLAG_DEFAULT) != 0)
		return 0;
	s_dispatchedFlags |= DC_JOB_FLAG_DEFAULT;
	return dcDispatchDefaultJobs(queue);
}

int main(void)
{
	AppCommonNetInitParam netParam;
	netParam.netMemory = s_netMemory;
	netParam.netMemSize = sizeof(s_netMemory);
	netParam.netFlags = 0;
	netParam.sslMemSize = 0x30000;
	netParam.httpMemSize = 0x14000;
	appCommonNetSetParam(&netParam);

	int ret = appCommonNpInit();
	if (ret < 0)
		return ret;
	ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_SQLITE_VSH);
	if (ret < 0)
		return ret;
	ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_DBUTIL);
	if (ret < 0)
		return ret;

	dcResourceInit();

	paf::job::JobQueue::Option opt;
	opt.priority = 0x10000115;
	opt.stackSize = 0x4000;
	opt.numThreads = 1;
	paf::job::JobQueue::Init(&opt);

	paf::job::JobQueue *queue = new paf::job::JobQueue("SceDailyCheckerBgJobQueue", &opt);
	if (queue == NULL)
		return DAILYCHECKER_ERROR_NO_MEMORY;

	SceUInt64 elapsed = 0;
	SceUInt64 lastPowerTick = 0;
	for (;;) {
		int eventCount = 0;
		sceAppMgrReceiveEventNum(&eventCount);
		if (eventCount > 0) {
			for (int i = 0; i < eventCount; ++i) {
				SceAppMgrAppEvent event;
				sceAppMgrReceiveEvent(&event);
				if (static_cast<SceInt32>(event.eventId) > (SceInt32)DC_APP_EVENT_QUIT) {
					if (event.eventId == DC_APP_EVENT_PARAM) {
						char appParam[1024];
						sce_paf_memset(appParam, 0, sizeof(appParam));
						if (sceAppMgrGetAppParam(appParam) < 0)
							appParam[0] = '\0';
						appParam[sizeof(appParam) - 1] = '\0';
						if (dcDispatchAppParam(queue, appParam) < 0)
							break;
					}
				} else if (static_cast<SceInt32>(event.eventId) > 0x20000000) {
					goto exit_loop;
				}
			}
		}

		if (!s_pfsProcessStarted) {
			if (vshAppMgrGetPfsProcessStatus() != 0)
				s_pfsProcessStarted = true;
			if (s_pfsProcessStarted)
				DailyCheckerJobBase::CancelNonCriticalJobs();
		}

		paf::job::JobQueue::CheckAllQueues();
		if (queue->NumItems() == 0)
			break;

		appCommonNpCheckCallback();

		if (elapsed == 0 || (elapsed - lastPowerTick) >= 5000000ull) {
			sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
			lastPowerTick = elapsed;
		}
		sceKernelDelayThread(16666);
		elapsed += 16666;
	}

exit_loop:
	queue->CancelAllItems();
	queue->WaitEmpty();
	delete queue;
	paf::job::JobQueue::Exit();
	sceKernelExitProcess(0);
	return 0;
}
