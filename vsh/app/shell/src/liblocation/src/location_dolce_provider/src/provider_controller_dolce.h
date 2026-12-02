/*
 * provider_controller_dolce.h: PS TV (Dolce) location provider implementing LocationProvider.
 * PS TV has no GPS/Wi-Fi positioning engine, so GetLocation/GetLocationCache and the 1 Hz
 * periodic timer always report SCE_LOCATION_INFO_UNDETERMINED_LOCATION with -9999.0 sentinel
 * coordinates.
 */
#ifndef PROVIDER_CONTROLLER_DOLCE_H
#define PROVIDER_CONTROLLER_DOLCE_H

#include <scetypes.h>
#include <liblocation.h>
#include <kernel/threadmgr.h>
#include "../../location_service/location_internal.h"

typedef void (*LocationProviderEventCallback)(const SceLocationLocationInfo *info, int result,
					      int elapsedMs, int flags);

class ProviderControllerDolce : public LocationProvider {
public:
	class PeriodicTask : public LocationTask {
	public:
		PeriodicTask(ProviderControllerDolce *controller) : m_controller(controller)
		{
			m_mgr = NULL;
			m_slotIndex = 0;
		}

		virtual ~PeriodicTask()
		{
		}

		virtual int OnNotify();

		ProviderControllerDolce *m_controller;
	};

	ProviderControllerDolce(LocationProviderEventCallback callback);
	virtual ~ProviderControllerDolce();

	int Init();

	virtual int GetLocation(SceLocationLocationInfo *info);
	virtual int GetLocationCache(SceLocationLocationInfo *info);
	virtual int StartPeriodicLocation();
	virtual int StopPeriodicLocation();
	virtual int StopEngine() { return 0; }
	virtual int Suspend();
	virtual int Resume();
	virtual int IsRunning();
	virtual int SetInterval(int intervalMs) { (void)intervalMs; return 0; }
	virtual int SetHeadingMgr(HeadingManager *headingMgr) { (void)headingMgr; return 0; }
	virtual int NeedsHeading() { return 0; }
	virtual int StartWifiHistory() { return 0; }
	virtual int StopWifiHistory() { return 0; }
	virtual int SaveHistory(const char *titleId, SceRtcTick *timestampOut, int option)
	{
		(void)titleId;
		(void)timestampOut;
		(void)option;
		return 0;
	}
	virtual int QueryLocation(SceLocationHandle handle, const char *titleId,
				  SceRtcTick *timestamp, int option)
	{
		(void)handle;
		(void)titleId;
		(void)timestamp;
		(void)option;
		return 0;
	}
	virtual int CancelQueryLocation(SceLocationHandle handle)
	{
		(void)handle;
		return 0;
	}

	signed char m_reserved;
	signed char m_startCount;
	signed char m_suspendCount;
	int m_stateMutexResult;
	int m_callbackMutexResult;
	SceKernelLwMutexWork m_stateMutex;
	SceKernelLwMutexWork m_callbackMutex;
	PeriodicTask m_periodicTask;
	SceUInt64 m_lastCallbackTime;
	LocationProviderEventCallback m_callback;
};

#endif /* PROVIDER_CONTROLLER_DOLCE_H */
