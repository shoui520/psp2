/*
 * provider_controller_dolce.cpp: SceLibLocationDolceProvide (PS TV location provider module).
 * Implements ProviderControllerDolce, module_start/module_stop (receiving g_locationHeap,
 * g_locationManager, and g_locationLogger from SceShell), and the create/destroy exports.
 */
#define SHELL_SKIP_LSDB_KEYS_INIT
#include <stddef.h>
#include <scetypes.h>
#include <liblocation.h>
#include <rtc.h>
#include <kernel/threadmgr.h>
#include <allocator/heap_allocator.h>
#include "provider_controller_dolce.h"

extern "C" SceUInt64 sceRtcGetAccumulativeTime(void);

paf::memory::HeapAllocator *g_locationHeap = NULL;
LocationTimerMgr *g_locationManager = NULL;
LocationLogger *g_locationLogger = NULL;

extern const SceModuleThreadParam sce_module_start_thread_parameter = {
	4, 0x6A, 0x1000, 0, 0
};

extern const SceModuleThreadParam sce_module_stop_thread_parameter = {
	4, 0x6A, 0x1000, 0, 0
};

static inline void fillUndeterminedLocation(SceLocationLocationInfo *info)
{
	info->latitude = -9999.0;
	info->longitude = -9999.0;
	info->altitude = -9999.0;
	info->accuracy = -9999.0f;
	info->reserve = -9999.0f;
	info->direction = -9999.0f;
	info->speed = -9999.0f;
}

/* (0x81000776) */
int ProviderControllerDolce::PeriodicTask::OnNotify()
{
	ProviderControllerDolce *ctrl = m_controller;

	if (ctrl != NULL) {
		SceLocationLocationInfo info;

		fillUndeterminedLocation(&info);
		SceUInt64 now = sceRtcGetAccumulativeTime();
		int elapsedMs = 0;

		if (ctrl->m_lastCallbackTime != 0)
			elapsedMs = (int)((now - ctrl->m_lastCallbackTime) / 1000ULL);
		if (sceKernelLockLwMutex(&ctrl->m_callbackMutex, 1, NULL) == 0) {
			ctrl->m_callback(&info, SCE_LOCATION_INFO_UNDETERMINED_LOCATION,
					 elapsedMs, 0);
			sceKernelUnlockLwMutex(&ctrl->m_callbackMutex, 1);
		}
		ctrl->m_lastCallbackTime = now;
	}
	return 1;
}

/* (0x8100083A) */
__attribute__((noinline))
int ProviderControllerDolce::Init()
{
	int ret = sceKernelCreateLwMutex(&m_stateMutex, "SceLocationDolceProviderState",
					 2, 0, NULL);

	m_stateMutexResult = ret;
	if (ret == 0) {
		m_callbackMutexResult = sceKernelCreateLwMutex(
			&m_callbackMutex, "SceLocationDolceProviderCallback", 2, 0, NULL);
		if (m_callbackMutexResult != 0) {
			sceKernelDeleteLwMutex(&m_stateMutex);
			m_stateMutexResult = -1;
			return m_callbackMutexResult;
		}
		return g_locationManager->RegisterTask(&m_periodicTask);
	}
	return ret;
}

/* (0x810008A6) */
int ProviderControllerDolce::GetLocation(SceLocationLocationInfo *info)
{
	fillUndeterminedLocation(info);
	return SCE_LOCATION_INFO_UNDETERMINED_LOCATION;
}

/* (0x810008DC) */
int ProviderControllerDolce::GetLocationCache(SceLocationLocationInfo *info)
{
	fillUndeterminedLocation(info);
	return SCE_LOCATION_INFO_UNDETERMINED_LOCATION;
}

/* (0x81000914) */
int ProviderControllerDolce::StartPeriodicLocation()
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "ProviderController::StartPeriodicLocation() start\n");

	int ret = sceKernelLockLwMutex(&m_stateMutex, 1, NULL);

	if (ret == 0) {
		if (m_startCount != 0) {
			if (g_locationLogger != NULL)
				g_locationLogger->Log(8, "Engine is already started\n");
		} else {
			if (m_suspendCount > 0) {
				if (g_locationLogger != NULL)
					g_locationLogger->Log(8, "Provider is suspended\n");
				m_lastCallbackTime = sceRtcGetAccumulativeTime();
			} else {
				m_lastCallbackTime = 0;
			}
			m_periodicTask.Schedule(1000);
		}
		ret = 0;
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8, "Incrementing # of start request\n");
		m_startCount++;

		int unlockRet = sceKernelUnlockLwMutex(&m_stateMutex, 1);

		if (unlockRet < 0)
			ret = unlockRet;
	}
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "ProviderController::StartPeriodicLocation() end 0x%x\n",
				      ret);
	return ret;
}

/* (0x810009F8) */
int ProviderControllerDolce::StopPeriodicLocation()
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "ProviderControllerDolce::StopPeriodicLocation() start\n");

	int ret = sceKernelLockLwMutex(&m_stateMutex, 1, NULL);

	if (ret == 0) {
		if (m_startCount <= 0) {
			ret = SCE_LOCATION_ERROR_NOT_RUNNING_CALLBACK;
		} else {
			if (m_startCount == 1)
				m_periodicTask.Cancel();
			m_startCount--;
			ret = 0;
		}

		int unlockRet = sceKernelUnlockLwMutex(&m_stateMutex, 1);

		if (unlockRet < 0)
			ret = unlockRet;
	}
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8,
				      "ProviderControllerDolce::StopPeriodicLocation() end 0x%x\n",
				      ret);
	return ret;
}

/* (0x81000A7E) */
int ProviderControllerDolce::Suspend()
{
	int ret = sceKernelLockLwMutex(&m_stateMutex, 1, NULL);

	if (ret == 0) {
		m_suspendCount++;
		int unlockRet = sceKernelUnlockLwMutex(&m_stateMutex, 1);

		if (unlockRet < 0)
			return unlockRet;
	}
	return ret;
}

/* (0x81000AAE) */
int ProviderControllerDolce::Resume()
{
	int ret = sceKernelLockLwMutex(&m_stateMutex, 1, NULL);

	if (ret == 0) {
		if (m_suspendCount <= 0)
			ret = SCE_LOCATION_ERROR_FATAL_ERROR;
		else
			m_suspendCount--;
		int unlockRet = sceKernelUnlockLwMutex(&m_stateMutex, 1);

		if (unlockRet < 0)
			return unlockRet;
	}
	return ret;
}

/* (0x81000AEC) */
int ProviderControllerDolce::IsRunning()
{
	return (m_startCount > 0) ? 1 : 0;
}

/* (0x81000AF8) */
__attribute__((noinline))
ProviderControllerDolce::ProviderControllerDolce(LocationProviderEventCallback callback)
	: m_reserved(0),
	  m_startCount(0),
	  m_suspendCount(0),
	  m_callbackMutexResult(-1),
	  m_periodicTask(this),
	  m_lastCallbackTime(0),
	  m_callback(callback)
{
}

/* (0x81000B34 / 0x81000B9A) */
__attribute__((noinline))
ProviderControllerDolce::~ProviderControllerDolce()
{
	g_locationManager->UnregisterTask(&m_periodicTask);
	if (m_callbackMutexResult == 0) {
		sceKernelDeleteLwMutex(&m_callbackMutex);
		m_callbackMutexResult = -1;
	}
	if (m_stateMutexResult == 0) {
		sceKernelDeleteLwMutex(&m_stateMutex);
		m_stateMutexResult = -1;
	}
}

extern "C" {

/* (0x81000BAC) */
int module_start(SceSize args, const void *argp)
{
	if (args != 3 * sizeof(void *))
		return SCE_KERNEL_START_FAILED;

	void *const *params = (void *const *)argp;

	g_locationHeap = (paf::memory::HeapAllocator *)params[0];
	g_locationManager = (LocationTimerMgr *)params[1];
	g_locationLogger = (LocationLogger *)params[2];
	return SCE_KERNEL_START_SUCCESS;
}

/* (0x81000BDE) */
int module_stop(SceSize args, const void *argp)
{
	(void)args;
	(void)argp;
	g_locationLogger = NULL;
	g_locationManager = NULL;
	g_locationHeap = NULL;
	return SCE_KERNEL_STOP_SUCCESS;
}

/* (0x81000C00) */
void SceLibLocationDolceProvide_AF76021F(LocationProvider *provider)
{
	if (provider != NULL)
		delete provider;
}

/* (0x81000C0C) */
LocationProvider *SceLibLocationDolceProvide_67156291(LocationProviderEventCallback callback)
{
	ProviderControllerDolce *ctrl = new (g_locationHeap) ProviderControllerDolce(callback);

	if (ctrl != NULL && ctrl->Init() != 0) {
		delete ctrl;
		ctrl = NULL;
	}
	return ctrl;
}

} /* extern "C" */
