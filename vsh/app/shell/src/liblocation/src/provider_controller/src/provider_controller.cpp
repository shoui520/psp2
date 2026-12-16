/*
 * provider_controller.cpp: ProviderController base class and ProviderStartCommand/ProviderStopCommand
 */
#define PROVIDER_EMIT_LSDB_KEYS_INIT
#include <stddef.h>
#include <scetypes.h>
#include <liblocation.h>
#include <rtc.h>
#include <std/string.h>
#include <kernel/threadmgr.h>
#include "provider_internal.h"

extern "C" SceUInt64 sceRtcGetAccumulativeTime(void);

ProviderStartCommand g_providerStartCommand;
ProviderStopCommand g_providerStopCommand;

int ProviderController::NotifyCallback(const SceLocationLocationInfo *info, int result,
				       int elapsedMs, const SceRtcTick *key)
{
	int ret = sceKernelLockLwMutex(&m_callbackMutex, 1, NULL);

	if (ret == 0) {
		m_callback(info, result, elapsedMs, key);
		return sceKernelUnlockLwMutex(&m_callbackMutex, 1);
	}
	return ret;
}

void ProviderController::OnPeriodicTimer()
{
	SceLocationLocationInfo info;
	int result;

	if (OnPollLocation(&info, &result) == 0) {
		SceUInt64 now = sceRtcGetAccumulativeTime();
		int elapsedMs = 0;

		if (m_lastCallbackTime != 0)
			elapsedMs = (int)((now - m_lastCallbackTime) / 1000ULL);
		if (sceKernelLockLwMutex(&m_callbackMutex, 1, NULL) == 0) {
			m_callback(&info, result, elapsedMs, NULL);
			sceKernelUnlockLwMutex(&m_callbackMutex, 1);
		}
		LocationSetting *cfg = g_locationConfig;
		int stateId = m_scheduler.m_stateMachine.m_currentState->GetStateId();

		if ((stateId == PROVIDER_STATE_RUNNING ||
		     stateId == PROVIDER_STATE_STOP_SCHEDULED) &&
		    cfg->IsWlanOrGpsAvailable() != 0 &&
		    g_locationLogger != NULL) {
			providerStatsCountPositioning(&g_locationLogger->m_timeoutExpired, result);
		}
		m_lastCallbackTime = now;
	}
}

int ProviderController::PeriodicTask::OnNotify()
{
	if (m_controller != NULL)
		m_controller->OnPeriodicTimer();
	return 1;
}

int ProviderStartCommand::Execute()
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "ProviderStartCommand::_execute()\n");

	int ret = SCE_LOCATION_ERROR_FATAL_ERROR;

	if (m_controller != NULL) {
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8, "calling _startPeriodicLocation()\n");
		ret = m_controller->OnStartPeriodicLocation();
		LocationDebugInfo *dbg = g_locationLogger->m_debugInfo;

		if (dbg != NULL) {
			dbg->cellRadioIf = 0;
			sce_paf_memset(dbg->cellInfo, 0, sizeof(dbg->cellInfo));
		}
	}
	return ret;
}

void ProviderStopCommand::SetDelay(int delayMs)
{
	m_targetTimeUs = sceKernelGetProcessTimeWide() + (SceUInt64)(unsigned int)(1000 * delayMs);
}

int ProviderStopCommand::IsReady()
{
	return (m_targetTimeUs < sceKernelGetProcessTimeWide()) ? 1 : 0;
}

int ProviderStopCommand::GetRemainingMs()
{
	SceUInt64 now = sceKernelGetProcessTimeWide();

	if (m_targetTimeUs > now)
		return (int)((m_targetTimeUs - now) / 1000ULL);
	return 0;
}

int ProviderStopCommand::Execute()
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "ProviderStopCommand::_execute()\n");

	int ret = SCE_LOCATION_ERROR_FATAL_ERROR;

	if (m_controller != NULL) {
		if (g_locationLogger != NULL)
			g_locationLogger->Log(8, "calling _stopPeriodicLocation()\n");
		ret = m_controller->OnStopPeriodicLocation();
	}
	return ret;
}

int ProviderController::Init()
{
	g_providerStartCommand.m_controller = this;
	g_providerStartCommand.m_scheduler = &m_scheduler;
	g_providerStopCommand.m_controller = this;
	g_providerStopCommand.m_scheduler = &m_scheduler;

	int ret = sceKernelCreateLwMutex(&m_stateMutex, "SceLocationProviderState", 2, 0, NULL);

	m_stateMutexResult = ret;
	if (ret == 0) {
		m_callbackMutexResult = sceKernelCreateLwMutex(
			&m_callbackMutex, "SceLocationProviderCallback", 2, 0, NULL);
		if (m_callbackMutexResult != 0) {
			sceKernelDeleteLwMutex(&m_stateMutex);
			m_stateMutexResult = -1;
			return m_callbackMutexResult;
		}
		ret = g_locationManager->RegisterTask(&m_periodicTask);
		if (ret == 0) {
			ret = m_scheduler.Init();
			if (ret == 0)
				return OnInit();
		}
	}
	return ret;
}

int ProviderController::SetHeadingMgr(HeadingManager *headingMgr)
{
	unsigned char count = m_observerCount;

	if (count == 0) {
		m_observers[count] = reinterpret_cast<ProviderObserver *>(headingMgr);
		m_observerCount = count + 1;
		return m_observerCount;
	}
	return -1;
}

void ProviderController::FillUndetermined(SceLocationLocationInfo *info)
{
	info->accuracy = -9999.0f;
	info->latitude = -9999.0;
	info->longitude = -9999.0;
	info->altitude = -9999.0;
	info->reserve = -9999.0f;
	info->direction = -9999.0f;
	info->speed = -9999.0f;
}

int ProviderController::IsSuspended()
{
	return (m_suspendCount > 0) ? 1 : 0;
}

int ProviderController::GetLocation(SceLocationLocationInfo *info)
{
	int ret = sceKernelLockLwMutex(&m_stateMutex, 1, NULL);

	if (ret == 0) {
		if (m_suspendCount > 0) {
			FillUndetermined(info);
			ret = SCE_LOCATION_INFO_UNDETERMINED_LOCATION;
		} else {
			ret = OnGetLocation(info);
			if (ret != SCE_LOCATION_ERROR_INTERNAL_FILE_INVALID) {
				int timeoutMs = g_locationConfig->GetGpsTimeoutMs();
				ProviderEventPostpone ev(&m_scheduler, timeoutMs);

				ret = m_scheduler.HandleEvent(&ev);
			}
		}
		int unlockRet = sceKernelUnlockLwMutex(&m_stateMutex, 1);

		if (unlockRet < 0)
			ret = unlockRet;
	}
	return ret;
}

int ProviderController::GetLocationCache(SceLocationLocationInfo *info)
{
	int ret = sceKernelLockLwMutex(&m_stateMutex, 1, NULL);

	if (ret == 0) {
		if (m_suspendCount > 0) {
			FillUndetermined(info);
			ret = SCE_LOCATION_INFO_UNDETERMINED_LOCATION;
		} else {
			ret = OnGetLocationCache(info);
		}
		int unlockRet = sceKernelUnlockLwMutex(&m_stateMutex, 1);

		if (unlockRet < 0)
			return unlockRet;
	}
	return ret;
}

int ProviderController::StartPeriodicLocation()
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "ProviderController::StartPeriodicLocation() start\n");

	int ret = sceKernelLockLwMutex(&m_stateMutex, 1, NULL);

	if (ret == 0) {
		if (m_startCount != 0) {
			if (g_locationLogger != NULL)
				g_locationLogger->Log(8, "Engine is already started\n");
			ret = 0;
		} else {
			if (m_suspendCount > 0) {
				if (g_locationLogger != NULL)
					g_locationLogger->Log(8, "Provider is suspended\n");
				m_lastCallbackTime = sceRtcGetAccumulativeTime();
				ret = 0;
			} else {
				m_lastCallbackTime = 0;
				if (g_locationLogger != NULL)
					g_locationLogger->Log(8, "Starting engine\n");
				OnBeforeStart();
				ProviderEventStart ev(this, &m_scheduler);

				ret = m_scheduler.HandleEvent(&ev);
			}
			if (ret == 0)
				m_periodicTask.Schedule(1000);
		}
		if (ret == 0) {
			if (g_locationLogger != NULL)
				g_locationLogger->Log(8, "Incrementing # of start request\n");
			m_startCount++;
		}
		int unlockRet = sceKernelUnlockLwMutex(&m_stateMutex, 1);

		if (unlockRet < 0)
			ret = unlockRet;
	}
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "ProviderController::StartPeriodicLocation() end 0x%x\n",
				      ret);
	return ret;
}

int ProviderController::StopPeriodicLocation()
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "ProviderController::StopPeriodicLocation() start\n");

	int ret = sceKernelLockLwMutex(&m_stateMutex, 1, NULL);

	if (ret == 0) {
		if (m_startCount <= 0) {
			if (g_locationLogger != NULL)
				g_locationLogger->Log(8, "Engine is not running\n");
			ret = SCE_LOCATION_ERROR_NOT_RUNNING_CALLBACK;
		} else {
			if (m_startCount == 1) {
				if (m_suspendCount > 0) {
					if (g_locationLogger != NULL)
						g_locationLogger->Log(8, "Provider is suspended\n");
					ret = 0;
				} else {
					if (g_locationLogger != NULL)
						g_locationLogger->Log(8, "Stopping engine\n");
					int timeoutMs = g_locationConfig->GetGpsTimeoutMs();
					ProviderEventStop ev(this, &m_scheduler, timeoutMs);

					ret = m_scheduler.HandleEvent(&ev);
				}
			} else {
				if (g_locationLogger != NULL)
					g_locationLogger->Log(8, "There is more start requests\n");
				ret = 0;
			}
			if (ret == 0) {
				if (g_locationLogger != NULL)
					g_locationLogger->Log(8, "Decrementing # of start request\n");
				m_startCount--;
			}
		}
		int unlockRet = sceKernelUnlockLwMutex(&m_stateMutex, 1);

		if (unlockRet < 0)
			ret = unlockRet;
	}
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "ProviderController::StopPeriodicLocation() end 0x%x\n",
				      ret);
	return ret;
}

int ProviderController::StopEngine()
{
	m_periodicTask.Cancel();
	int ret = sceKernelLockLwMutex(&m_stateMutex, 1, NULL);

	if (ret == 0) {
		ret = 0;
		if (IsRunning() != 0) {
			ret = OnStopEngine();
			m_startCount = 0;
		}
		int unlockRet = sceKernelUnlockLwMutex(&m_stateMutex, 1);

		if (unlockRet < 0)
			return unlockRet;
	}
	return ret;
}

int ProviderController::Suspend()
{
	int ret = sceKernelLockLwMutex(&m_stateMutex, 1, NULL);

	if (ret == 0) {
		if (m_suspendCount != 0 || IsRunning() == 0) {
			ret = 0;
		} else {
			int timeoutMs = g_locationConfig->GetGpsTimeoutMs();
			ProviderEventStop ev(this, &m_scheduler, timeoutMs);

			ret = m_scheduler.HandleEvent(&ev);
		}
		if (ret == 0)
			m_suspendCount++;
		int unlockRet = sceKernelUnlockLwMutex(&m_stateMutex, 1);

		if (unlockRet < 0)
			ret = unlockRet;
	}
	return ret;
}

int ProviderController::Resume()
{
	int ret = sceKernelLockLwMutex(&m_stateMutex, 1, NULL);

	if (ret == 0) {
		if (m_suspendCount <= 0) {
			ret = SCE_LOCATION_ERROR_FATAL_ERROR;
		} else {
			if (m_suspendCount != 1 || IsRunning() == 0) {
				ret = 0;
			} else {
				ProviderEventStart ev(this, &m_scheduler);

				ret = m_scheduler.HandleEvent(&ev);
			}
			if (ret == 0)
				m_suspendCount--;
		}
		int unlockRet = sceKernelUnlockLwMutex(&m_stateMutex, 1);

		if (unlockRet < 0)
			ret = unlockRet;
	}
	return ret;
}

int ProviderController::IsRunning()
{
	return (m_startCount > 0) ? 1 : 0;
}

__attribute__((noinline))
ProviderController::ProviderController(LocationProviderEventCallback callback)
	: m_observerCount(0),
	  m_startCount(0),
	  m_suspendCount(0),
	  m_stateMutexResult(-1),
	  m_callbackMutexResult(-1),
	  m_periodicTask(this),
	  m_lastCallbackTime(0),
	  m_callback(callback)
{
	m_observers[0] = NULL;
}

__attribute__((noinline))
ProviderController::~ProviderController()
{
	m_scheduler.Term();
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

void ProviderController::NotifyObserversLocation(const double *latLon)
{
	for (int i = 0; i < (int)m_observerCount; i++)
		m_observers[i]->OnLocationUpdate(latLon);
}

void ProviderController::NotifyObserversState()
{
	for (int i = 0; i < (int)m_observerCount; i++)
		m_observers[i]->OnStateChanged();
}
