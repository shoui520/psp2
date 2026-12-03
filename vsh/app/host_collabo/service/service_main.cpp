/*
 * SceHostCollaboService entry point, process parameters, startup timers, and
 * AppMgr event loop.
 */
#include <libkernel/libkernel.h>
#include <sysmodule/sysmodule.h>
#include "host_collabo_service.h"

extern "C" {
extern const char sceProcessName[] = "SceHostCollaboService";
extern const char sceUserMainThreadName[] = "SceHostCollaboServiceMain";
extern const int sceUserMainThreadPriority = 0x100000F3;
extern const unsigned int sceUserMainThreadStackSize = 0x4000;
extern const unsigned int sce_process_preload_disabled = 0x01B10000;
}

int g_mainThreadPriority = 0x100000F3;
int g_jobQueuePriority = 0x100000F3;
static bool s_destroyRequested = false;

LapTimer g_startupTimer("Startup");

StopWatch::StopWatch(const char *name)
	: m_name(name), m_startTime(0), m_endTime(0), m_lapTime(0)
{
}

StopWatch::~StopWatch()
{
}

void StopWatch::Start()
{
	m_startTime = sceKernelGetProcessTimeWide();
	m_lapTime = m_startTime;
}

void StopWatch::Stop()
{
	m_endTime = sceKernelGetProcessTimeWide();
}

SceUInt64 StopWatch::GetElapsed() const
{
	return m_endTime - m_startTime;
}

SceUInt64 StopWatch::Lap()
{
	SceUInt64 now = sceKernelGetProcessTimeWide();
	SceUInt64 diff = now - m_lapTime;
	m_lapTime = now;
	return diff;
}

SceUInt64 StopWatch::GetTotal() const
{
	return GetElapsed();
}

LapTimer::LapTimer(const char *name) : StopWatch(name)
{
	sce_paf_memset(m_laps, 0, sizeof(m_laps));
}

LapTimer::~LapTimer()
{
}

void LapTimer::RecordLap(unsigned int index)
{
	if (index < 10)
		m_laps[index] = Lap();
}

void LapTimer::PrintSummary()
{
	GetTotal();
	for (unsigned int i = 0; i < 10; i++)
		;
}

static void requestAppDestroy()
{
	if (!s_destroyRequested) {
		sceAppMgrDestroyAppByAppId(-2);
		s_destroyRequested = true;
	}
}

static void onPollAppMgr(void *userdata, ServiceMainLoop *loop)
{
	(void)userdata;
	int eventNum = 0;

	sceAppMgrReceiveEventNum(&eventNum);
	for (int i = 0; i < eventNum; i++) {
		SceAppMgrAppEvent ev;
		sceAppMgrReceiveEvent(&ev);
		if (ev.event == 0x20000001) {
			loop->RequestQuit();
		} else if (ev.event == 0x20000004 && !s_destroyRequested) {
			char param[1024] = { 0 };
			if (sceAppMgrGetAppParam(param) == 0)
				param[sizeof(param) - 1] = '\0';
		}
	}

	if (!s_destroyRequested) {
		ServiceManager *mgr = ServiceManager::GetInstance();
		if (mgr != NULL && mgr->IsTaskFinished() == 1)
			requestAppDestroy();
	}
}

static int runServiceLoop()
{
	ServiceMainLoop *loop = new ServiceMainLoop(g_mainThreadPriority, g_jobQueuePriority);
	int initRet = ServiceManager::Create();

	if (loop == NULL || initRet != 0) {
		requestAppDestroy();
		bool waiting = true;
		while (waiting) {
			int eventNum = 0;
			sceAppMgrReceiveEventNum(&eventNum);
			for (int i = 0; i < eventNum; i++) {
				SceAppMgrAppEvent ev;
				sceAppMgrReceiveEvent(&ev);
				if (ev.event == 0x20000001)
					waiting = false;
			}
		}
	} else {
		loop->SetPollCallback(onPollAppMgr, NULL);
		g_startupTimer.Stop();
		loop->Run();
		loop->ClearPollCallback();
	}

	ServiceManager::Destroy();
	if (loop != NULL)
		delete loop;
	return 0;
}

int main(int argc, char *argv[])
{
	(void)argc;
	(void)argv;
	SceUInt64 startTick = sceKernelGetProcessTimeWide();
	(void)startTick;

	g_startupTimer.Start();

	int ret = 0;
	SceUInt32 sysmodules[3] = {
		0x80000005,
		0x80000009,
		0x8000000A
	};

	LapTimer loadPrxTimer("LoadPrx");
	loadPrxTimer.Start();

	unsigned int lapIdx = 0;
	for (unsigned int i = 0; i < 3; i++) {
		SceUInt32 id = sysmodules[i];
		ret = sceSysmoduleLoadModuleInternal(id);
		loadPrxTimer.RecordLap(lapIdx++);
	}
	loadPrxTimer.RecordLap(lapIdx++);
	loadPrxTimer.Stop();
	loadPrxTimer.PrintSummary();
	g_startupTimer.RecordLap(0);

	int status = 0;
	SceUID mtpModId = sceKernelLoadStartModule("vs0:vsh/common/mtp_client.suprx",
						   0, NULL, 0, NULL, &status);

	runServiceLoop();

	for (int i = 2; i >= 0; i--) {
		SceUInt32 id = sysmodules[i];
		ret = sceSysmoduleUnloadModuleInternal(id);
	}
	sceKernelStopUnloadModule(mtpModId, 0, NULL, 0, NULL, &status);

	g_startupTimer.PrintSummary();
	return ret;
}
