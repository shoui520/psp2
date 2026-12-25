/*
 * SceCalendarBg (vs0:app/NPXS10092/eboot.bin): main event loop and worker
 * thread dispatcher (0x8100179c..0x81001f2f).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/sysmodule.h>
#include <kernel/modulemgr.h>
#include <kernel/threadmgr.h>
#include <kernel/processmgr.h>
#include <kernel/iofilemgr.h>
#include <kernel/appmgr.h>
#include <appmgr.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <file/localfile.h>

#include "calendar_bg_internal.h"
#include "tw_lx.h"

extern "C" {
extern const char sceProcessName[] = "SceCalendarBg";
extern const char sceUserMainThreadName[] = "SceCalendarBgMain";
extern const int sceUserMainThreadPriority = 0x10000114;
extern const unsigned int sceUserMainThreadStackSize = 0x4000;
extern const unsigned int sceKernelPreloadModuleInhibit = 0x01F10000;

int sceKernelExitProcess(int res);
}

namespace {

enum CalendarBgJobType {
	kCalBgJobNone = 0,
	kCalBgJobUpdateTimer = 1,
	kCalBgJobPeriodicTimer = 2,
	kCalBgJobTimeOfDayTimer = 3,
	kCalBgJobSyncCalendar = 4
};

struct CalendarBgWorkContext {
	CalendarBgSync *sync;
	CalendarBgNotification *notif;
};

class LxHeapGuard {
public:
	LxHeapGuard() { LxInitHeapAllocator(); }
	~LxHeapGuard() { LxTermHeapAllocator(); }
};

/* SceTriggerUtil auto-start status error when trigger is disabled / unset */
static const int kTriggerUtilAutoStartFallback = -2146421216; /* 0x80103620 */

static SceUID s_workThreadId = -1;
static SceUID s_eventFlagId = 0;
static SceUID s_appSettingsModId = -1;
static char s_appParam[0x401];
static int s_workDone = 0;
static LxHeapGuard s_lxHeapGuard;

} /* namespace */

extern const int kCalBgNotifyDelaySeconds;

/* 0x8100179C */
int CalBgLoadModules()
{
	int status = 0;
	const SceSysmoduleInternalModuleId mods[9] = {
		static_cast<SceSysmoduleInternalModuleId>(0x80000005),
		static_cast<SceSysmoduleInternalModuleId>(0x80000009),
		static_cast<SceSysmoduleInternalModuleId>(0x8000000A),
		static_cast<SceSysmoduleInternalModuleId>(0x80000023),
		static_cast<SceSysmoduleInternalModuleId>(0x00000020),
		static_cast<SceSysmoduleInternalModuleId>(0x00000035),
		static_cast<SceSysmoduleInternalModuleId>(0x00000023),
		static_cast<SceSysmoduleInternalModuleId>(0x8000000C),
		static_cast<SceSysmoduleInternalModuleId>(0x80000006),
	};

	for (unsigned int i = 0; i < 9; ++i) {
		if (sceSysmoduleIsLoadedInternal(mods[i]) != 0)
			status = sceSysmoduleLoadModuleInternal(mods[i]);
	}

	s_appSettingsModId = sceKernelLoadStartModule(
		"vs0:vsh/common/app_settings.suprx", 0, NULL, 0, NULL, &status);
	return sceSysmoduleLoadModule(SCE_SYSMODULE_NP);
}

/* 0x81001846 */
int CalBgUnloadModules()
{
	int status = 0;
	if (s_appSettingsModId != -1) {
		sceKernelStopUnloadModule(s_appSettingsModId, 0, NULL, 0, NULL, &status);
	}

	const SceSysmoduleInternalModuleId mods[9] = {
		static_cast<SceSysmoduleInternalModuleId>(0x80000005),
		static_cast<SceSysmoduleInternalModuleId>(0x80000009),
		static_cast<SceSysmoduleInternalModuleId>(0x8000000A),
		static_cast<SceSysmoduleInternalModuleId>(0x80000023),
		static_cast<SceSysmoduleInternalModuleId>(0x00000020),
		static_cast<SceSysmoduleInternalModuleId>(0x00000035),
		static_cast<SceSysmoduleInternalModuleId>(0x00000023),
		static_cast<SceSysmoduleInternalModuleId>(0x8000000C),
		static_cast<SceSysmoduleInternalModuleId>(0x80000006),
	};

	for (unsigned int i = 0; i < 9; ++i) {
		if (sceSysmoduleIsLoadedInternal(mods[i]) == 0)
			status = sceSysmoduleUnloadModuleInternal(mods[i]);
	}
	return sceSysmoduleUnloadModule(SCE_SYSMODULE_NP);
}

/* 0x810018F2 */
int CalBgExecuteJob(CalendarBgWorkContext *ctx, int jobType)
{
	int ret = 0;

	switch (jobType) {
	case kCalBgJobUpdateTimer:
		if (ctx->notif == NULL) {
			ctx->notif = new CalendarBgNotification();
			ctx->notif->Initialize();
		}
		ret = ctx->notif->UpdateTimers();
		break;

	case kCalBgJobTimeOfDayTimer:
		if (ctx->notif == NULL) {
			ctx->notif = new CalendarBgNotification();
			ctx->notif->Initialize();
		}
		{
			const char *amp = sce_paf_strchr(s_appParam, '&');
			if (sce_paf_strlen(amp) > 6) {
				uint8_t eventId = static_cast<uint8_t>(sce_paf_atoi(amp + 6));
				ret = ctx->notif->HandleTimeOfDayTimer(eventId);
				sceKernelDelayThread(kCalBgNotifyDelaySeconds * 1000000);
			}
		}
		break;

	case kCalBgJobPeriodicTimer:
	case kCalBgJobSyncCalendar:
		if (ctx->sync == NULL) {
			ctx->sync = new CalendarBgSync();
			ret = ctx->sync->InitNet();
			if (ret != 0)
				break;
		}
		{
			uint8_t autoStart = 0;
			int status = sceTriggerUtilGetPolicy(&autoStart, 0, 0);
			if (status == kTriggerUtilAutoStartFallback ||
			    (status == 0 && autoStart != 0)) {
				ctx->sync->SyncAndUpdateLiveArea();
				SceAppMgrAppStatus appStatus;
				sce_paf_memset(&appStatus, 0, sizeof(appStatus));
				if (sceAppMgrGetStatusByName("NPXS10091", &appStatus) == 0 &&
				    appStatus.processRunRequested != 0) {
					sceAppMgrLaunchAppByName(
						0x30000, "NPXS10091",
						"scecalendar:update_schedule");
				}
			}
		}
		break;

	default:
		break;
	}

	return ret;
}

extern const int kCalBgNotifyDelaySeconds = 10;

/* 0x81001A46 */
int CalBgIsWorkDone()
{
	return s_workDone;
}

/* 0x81001A54 */
int CalBgCancelWork()
{
	if (s_workDone == 1)
		return 1;
	sceKernelSetEventFlag(s_eventFlagId, 0x100);
	return 0;
}

/* 0x81001A7E */
int CalBgWaitWorkThreadEnd()
{
	if (s_workThreadId == -1)
		return 0;
	return sceKernelWaitThreadEnd(s_workThreadId, NULL, NULL);
}

/* 0x81001BA0 */
int CalBgParseAppParam(const char *param, int *outJobType)
{
	*outJobType = kCalBgJobNone;
	SceSize totalLen = sce_paf_strlen(param);
	if (totalLen != 0) {
		const char *amp = sce_paf_strchr(param, '&');
		SceSize tailLen = 0;
		if (amp != NULL)
			tailLen = sce_paf_strlen(amp);
		SceSize keyLen = totalLen - tailLen;
		if (keyLen != 0) {
			if (sce_paf_strncmp(param, "trigger_util:type=TimeOfDayTimer", keyLen) == 0)
				*outJobType = kCalBgJobTimeOfDayTimer;
			else if (sce_paf_strncmp(param, "trigger_util:type=PeriodicTimer", keyLen) == 0)
				*outJobType = kCalBgJobPeriodicTimer;
			else if (sce_paf_strncmp(param, "calendar_bg:type=update_timer", keyLen) == 0)
				*outJobType = kCalBgJobUpdateTimer;
			else if (sce_paf_strncmp(param, "calendar_bg:type=sync_calendar", keyLen) == 0)
				*outJobType = kCalBgJobSyncCalendar;
		}
	}
	return 0;
}

/* 0x81001C36 */
int CalBgWorkThreadMain(SceSize args, void *argp)
{
	(void)args;
	(void)argp;

	CalendarBgWorkContext *ctx = new CalendarBgWorkContext;
	if (ctx != NULL) {
		ctx->sync = NULL;
		ctx->notif = NULL;
	}

	int ret = CalBgLoadModules();

	{
		CalendarDateCalc *dateCalc = CalendarUtilityFactory::Instance()->GetDateCalc();
		CalendarDateCalcItem minDate;
		minDate.m_dt.year = 2000;
		minDate.m_dt.month = 1;
		minDate.m_dt.day = 1;
		minDate.m_dt.hour = 0;
		minDate.m_dt.minute = 0;
		minDate.m_dt.second = 0;
		minDate.m_dt.microsecond = 0;

		CalendarDateCalcItem maxDate;
		maxDate.m_dt.year = 2030;
		maxDate.m_dt.month = 12;
		maxDate.m_dt.day = 31;
		maxDate.m_dt.hour = 0;
		maxDate.m_dt.minute = 0;
		maxDate.m_dt.second = 0;
		maxDate.m_dt.microsecond = 0;

		dateCalc->SetRange(minDate, maxDate);
	}
	CalendarModuleLoader::Instance()->Initialize();

	if (ret == 0) {
		int jobType = 0;
		CalBgParseAppParam(s_appParam, &jobType);
		ret = CalBgExecuteJob(ctx, jobType);
	}

	if (ctx->notif != NULL) {
		ctx->notif->Terminate();
		delete ctx->notif;
		ctx->notif = NULL;
	}
	if (ctx->sync != NULL) {
		ctx->sync->TermNet();
		delete ctx->sync;
		ctx->sync = NULL;
	}

	CalendarModuleLoader::Instance()->Terminate();
	CalendarModuleLoader::Destroy();
	CalendarUtilityFactory::DestroyInstance();
	CalBgUnloadModules();

	if (ctx != NULL)
		delete ctx;

	s_workDone = 1;
	return ret;
}

/* 0x81001A9E */
int CalBgCreateWorkThread()
{
	if (s_eventFlagId == 0) {
		s_eventFlagId = sceKernelCreateEventFlag("SceCalendarBgEventFlag", 0x1080, 0, NULL);
		if (s_eventFlagId < 0)
			return -1;
	}
	if (s_workThreadId == -1) {
		s_workThreadId = sceKernelCreateThread(
			"SceCalendarBgWorkThread", CalBgWorkThreadMain,
			0x10000114, 0xB400, 0, 0, NULL);
		if (s_workThreadId < 0)
			return -1;
	}
	return 0;
}

/* 0x81001B28 */
int CalBgStartWorkThread()
{
	if (s_workThreadId <= 0)
		return -1;
	int ret = sceKernelStartThread(s_workThreadId, 0, NULL);
	if (ret != 0)
		return -1;
	s_workDone = 0;
	return ret;
}

/* 0x81001B5E */
int CalBgDeleteWorkThread()
{
	if (s_workThreadId > 0)
		sceKernelDeleteThread(s_workThreadId);
	if (s_eventFlagId > 0)
		sceKernelDeleteEventFlag(s_eventFlagId);
	s_eventFlagId = 0;
	s_workThreadId = -1;
	return 0;
}

/* 0x81001D6A */
int CalBgSetAppParam(const char *param)
{
	sce_paf_memset(s_appParam, 0, sizeof(s_appParam));
	sce_paf_strncpy(s_appParam, param, sizeof(s_appParam));
	return 0;
}

/* 0x81001D96 */
int main(int argc, char *argv[])
{
	(void)argc;
	(void)argv;

	GetGlobalHeapAllocator();

	SceIoStat stat;
	int st = sceIoGetstat("ux0:", &stat);
	if (st != 0 || st == -1)
		return 0;

	char mountPoint[16];
	if (sceAppMgrAppDataMount(108, reinterpret_cast<ScePfsRndDriveId *>(mountPoint)) != 0)
		return 0;

	if (!paf::LocalFile::IsFile("ux0:/calendar/calendar.db"))
		return 0;

	if (CalBgCreateWorkThread() == -1) {
		CalBgDeleteWorkThread();
		return 0;
	}

	int running = 1;
	int elapsedUs = 0;

	do {
		int eventNum = 0;
		sceAppMgrReceiveEventNum(&eventNum);
		if (eventNum > 0) {
			int action = 0;
			for (int i = 0; i < eventNum; ++i) {
				SceAppMgrAppEvent ev;
				sceAppMgrReceiveEvent(&ev);
				switch (ev.eventId) {
				case 0x20000001:
					action = 1;
					break;
				case 0x10000003:
					action = 2;
					break;
				case 0x20000004:
					action = 3;
					break;
				default:
					break;
				}
			}

			switch (action) {
			case 1:
				CalBgCancelWork();
				break;
			case 2:
				break;
			case 3:
				if (CalBgIsWorkDone() != 0 || CalBgWaitWorkThreadEnd() == 0) {
					char param[0x401];
					sce_paf_memset(param, 0, sizeof(param));
					sceAppMgrGetAppParam(param);
					CalBgSetAppParam(param);
					if (CalBgStartWorkThread() != 0)
						running = 0;
				} else {
					running = 0;
				}
				break;
			default:
				break;
			}
		}

		sceKernelDelayThread(16666);
		sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
		elapsedUs += 16666;
		if (elapsedUs > 300000000) {
			CalBgCancelWork();
			elapsedUs = 0;
		}
		if (CalBgIsWorkDone() == 1)
			running = 0;
	} while (running == 1);

	CalBgDeleteWorkThread();
	sceKernelExitProcess(0);
	return 0;
}
