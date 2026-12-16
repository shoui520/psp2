/*
 * provider_internal.h: internal classes and interfaces for SceLibLocationProvider
 * (vs0_tarpatch:vsh/shell/liblocation_provider.suprx).
 */
#ifndef PROVIDER_INTERNAL_H
#define PROVIDER_INTERNAL_H

#include <stddef.h>
#include <scetypes.h>
#include <liblocation.h>
#include <rtc.h>
#include <kernel/threadmgr.h>
#include <allocator/heap_allocator.h>
#ifndef PROVIDER_EMIT_LSDB_KEYS_INIT
#define SHELL_SKIP_LSDB_KEYS_INIT
#endif
#include "../../location_service/location_internal.h"

typedef void (*LocationProviderEventCallback)(const SceLocationLocationInfo *info, int result,
					      int elapsedMs, const SceRtcTick *key);

class ProviderController;
class ProviderCommandScheduler;
class ProviderState;
class ProviderStateEvent;
class ProviderStateMachine;

/* Globals received in module_start(24, args) */
extern paf::memory::HeapAllocator *g_locationHeap;
void *operator new[](size_t size, paf::memory::HeapAllocator *heap) throw();
extern LocationTimerMgr *g_locationManager;
extern LocationLogger *g_locationLogger;
extern LocationSetting *g_locationConfig;
extern LocationXtra *g_locationXtra;
extern DriverManager *g_locationDevice;

extern "C" {
SceUInt64 sceLocationGetAccumulativeTime(void);
int scePosHttpSetAutoRedirect(int id, int enable);
}

struct ScePosWifiScanInfo {
	SceUInt32 status;
	SceInt64 scannedTime;
	unsigned char bssid[6];
	unsigned char reserved[2];
	char ssid[36];
	int ssidLen;
	int wifiSecurity;
	int rssiDbm;
	int rssiPercentage;
	int channel;
	SceUInt64 scannedAccumulativeTime;
};

struct ScePosMotionState {
	SceUInt32 timestamp;
	SceFVector3 acceleration;
	SceFVector3 angularVelocity;
	SceFQuaternion deviceQuat;
	double rotationMatrix[8];
	double nedMatrix[8];
	SceFVector3 basicOrientation;
	SceUInt64 hostTimestamp;
	SceUInt8 magnFieldStability;
};

int Skyhook_open(void);
int Skyhook_close(void);
int locationLogNmea(const char *sentence);

/* External location_util helper (location_util.cpp) */
int locationGetCurrentTick(SceRtcTick *tick);

/*
 * Telemetry / TTFF stats block.
 */
struct LocationStatsBlock {
	int ttffGroupCount[4];
	SceUInt64 ttffStartTime;
	SceUInt64 ttffFixTime;
};

int providerStatsStartTtff(LocationStatsBlock *stats);
int providerStatsRecordTtff(LocationStatsBlock *stats);
int providerStatsCancelTtff(LocationStatsBlock *stats);
int providerStatsFlushTtff(LocationStatsBlock *stats);
int providerStatsCountXpsStart(unsigned char *pendingFlag);
int providerStatsCountPositioning(unsigned char *pendingFlag, int result);
int providerStatsReportTileNum(void);

/*
 * ProviderObserver: notified on location updates and engine state changes.
 */
class ProviderObserver {
public:
	virtual ~ProviderObserver() {}
	virtual void OnLocationUpdate(const double *latLon) = 0;
	virtual void OnStateChanged() = 0;
};

/*
 * ProviderCommand: queued async start/stop commands executed by ProviderCommandScheduler.
 */
class ProviderCommand {
public:
	ProviderCommand()
		: m_controller(NULL), m_executing(0)
	{
	}

	virtual ~ProviderCommand() {}
	virtual void SetDelay(int delayMs) = 0;
	virtual int IsReady() = 0;
	virtual int GetRemainingMs() = 0;
	virtual int Execute() = 0;

	int m_type;
	ProviderController *m_controller;
	ProviderCommandScheduler *m_scheduler;
	int m_executing;
};

class ProviderStartCommand : public ProviderCommand {
public:
	ProviderStartCommand() { m_type = 0; }
	virtual ~ProviderStartCommand() {}
	virtual void SetDelay(int delayMs) { (void)delayMs; }
	virtual int IsReady() { return 1; }
	virtual int GetRemainingMs() { return 0; }
	virtual int Execute();
};

class ProviderStopCommand : public ProviderCommand {
public:
	ProviderStopCommand() { m_type = 1; }
	virtual ~ProviderStopCommand() {}
	virtual void SetDelay(int delayMs);
	virtual int IsReady();
	virtual int GetRemainingMs();
	virtual int Execute();

	SceUInt64 m_targetTimeUs;
};

extern ProviderStartCommand g_providerStartCommand;
extern ProviderStopCommand g_providerStopCommand;

/*
 * ProviderStateMachine: 5-state Visitor FSM (STOP, STARTING, RUNNING, STOP_SCHEDULED, STOPPING).
 */
enum ProviderStateId {
	PROVIDER_STATE_STOP = 0,
	PROVIDER_STATE_STARTING = 1,
	PROVIDER_STATE_RUNNING = 2,
	PROVIDER_STATE_STOP_SCHEDULED = 3,
	PROVIDER_STATE_STOPPING = 4
};

class ProviderStateEvent {
public:
	virtual ~ProviderStateEvent() {}
	virtual int OnStop(ProviderState *state, ProviderStateMachine *sm) { (void)state; (void)sm; return 0; }
	virtual int OnStarting(ProviderState *state, ProviderStateMachine *sm) { (void)state; (void)sm; return 0; }
	virtual int OnRunning(ProviderState *state, ProviderStateMachine *sm) { (void)state; (void)sm; return 0; }
	virtual int OnStopScheduled(ProviderState *state, ProviderStateMachine *sm) { (void)state; (void)sm; return 0; }
	virtual int OnStopping(ProviderState *state, ProviderStateMachine *sm) { (void)state; (void)sm; return 0; }
};

class ProviderState {
public:
	virtual int HandleEvent(ProviderStateEvent *ev, ProviderStateMachine *sm) = 0;
	virtual int GetStateId() = 0;
	virtual ~ProviderState() {}
};

class ProviderStateMachineBase {
public:
	ProviderStateMachineBase() : m_mutexResult(-1), m_currentState(NULL) {}
	virtual ~ProviderStateMachineBase() {}
	virtual int ChangeState(int nextState) = 0;
	virtual int InitState() = 0;
	virtual int TermState() = 0;

	int Init()
	{
		m_mutexResult = sceKernelCreateLwMutex(&m_mutex, "SceLocationCommon", 2, 0, NULL);
		if (m_mutexResult != 0)
			return m_mutexResult;
		return InitState();
	}

	int Term()
	{
		int ok = 1;

		if (m_mutexResult == 0) {
			if (sceKernelDeleteLwMutex(&m_mutex) == 0)
				m_mutexResult = -1;
			else
				ok = 0;
		}
		if (ok)
			TermState();
		m_currentState = NULL;
		return 0;
	}

	SceKernelLwMutexWork m_mutex;
	int m_mutexResult;
	ProviderState *m_currentState;
};

class ProviderStateMachine : public ProviderStateMachineBase {
public:
	ProviderStateMachine() {}
	virtual ~ProviderStateMachine() {}
	virtual int ChangeState(int nextState);
	virtual int InitState();
	virtual int TermState();
};

class ProviderEventStart : public ProviderStateEvent {
public:
	ProviderEventStart(ProviderController *ctrl, ProviderCommandScheduler *sched)
		: m_controller(ctrl), m_scheduler(sched)
	{
	}
	virtual ~ProviderEventStart() {}
	virtual int OnStop(ProviderState *state, ProviderStateMachine *sm);
	virtual int OnStarting(ProviderState *state, ProviderStateMachine *sm);
	virtual int OnStopScheduled(ProviderState *state, ProviderStateMachine *sm);
	virtual int OnStopping(ProviderState *state, ProviderStateMachine *sm);

	ProviderController *m_controller;
	ProviderCommandScheduler *m_scheduler;
};

class ProviderEventExec : public ProviderStateEvent {
public:
	ProviderEventExec() {}
	virtual ~ProviderEventExec() {}
	virtual int OnStop(ProviderState *state, ProviderStateMachine *sm);
	virtual int OnStopScheduled(ProviderState *state, ProviderStateMachine *sm);
};

class ProviderEventStop : public ProviderStateEvent {
public:
	ProviderEventStop(ProviderController *ctrl, ProviderCommandScheduler *sched, int delayMs)
		: m_controller(ctrl), m_scheduler(sched), m_delayMs(delayMs)
	{
	}
	virtual ~ProviderEventStop() {}
	virtual int OnStop(ProviderState *state, ProviderStateMachine *sm);
	virtual int OnStarting(ProviderState *state, ProviderStateMachine *sm);
	virtual int OnRunning(ProviderState *state, ProviderStateMachine *sm);
	virtual int OnStopping(ProviderState *state, ProviderStateMachine *sm);

	ProviderController *m_controller;
	ProviderCommandScheduler *m_scheduler;
	int m_delayMs;
};

class ProviderEventExecFinish : public ProviderStateEvent {
public:
	ProviderEventExecFinish(ProviderCommandScheduler *sched) : m_scheduler(sched) {}
	virtual ~ProviderEventExecFinish() {}
	virtual int OnStarting(ProviderState *state, ProviderStateMachine *sm);
	virtual int OnStopping(ProviderState *state, ProviderStateMachine *sm);

	ProviderCommandScheduler *m_scheduler;
};

class ProviderEventPostpone : public ProviderStateEvent {
public:
	ProviderEventPostpone(ProviderCommandScheduler *sched, int delayMs)
		: m_scheduler(sched), m_delayMs(delayMs)
	{
	}
	virtual ~ProviderEventPostpone() {}
	virtual int OnStarting(ProviderState *state, ProviderStateMachine *sm);
	virtual int OnStopScheduled(ProviderState *state, ProviderStateMachine *sm);

	ProviderCommandScheduler *m_scheduler;
	int m_delayMs;
};

/*
 * ProviderCommandQueue + ProviderCommandScheduler (168 bytes = 0xA8).
 */
struct ProviderCommandQueue {
	int m_tail;
	int m_head;
	int m_count;
	int m_mutexResult;
	SceKernelLwMutexWork m_mutex;
	ProviderCommand *m_items[2];

	int Cancel(int cmdType);
};

class ProviderCommandScheduler : public LocationTask {
public:
	ProviderCommandScheduler()
		: m_schedMutexResult(-1),
		  m_threadId(-1),
		  m_eventFlag(-1),
		  m_stopRequested(0)
	{
		m_mgr = NULL;
		m_slotIndex = 0;
		m_queue.m_tail = 0;
		m_queue.m_head = 0;
		m_queue.m_count = 0;
		m_queue.m_mutexResult = -1;
	}

	virtual ~ProviderCommandScheduler() {}
	virtual int OnNotify();

	int Init();
	int Term();
	int ScheduleCommand(ProviderCommand *cmd, int delayMs);
	int CancelCommand(int cmdType);
	int PostponeCommand(int cmdType, int delayMs);
	ProviderCommand *PeekPendingCommand();
	int HandleEvent(ProviderStateEvent *ev);
	int ThreadLoop();
	static int ThreadEntry(SceSize args, void *argp);

	int m_schedMutexResult;
	SceKernelLwMutexWork m_schedMutex;
	ProviderCommandQueue m_queue;
	SceUID m_threadId;
	SceUID m_eventFlag;
	unsigned char m_stopRequested;
	ProviderStateMachine m_stateMachine;
};

/*
 * ProviderController (288 bytes = 0x120): abstract base for XpsController.
 */
class ProviderController : public LocationProvider {
public:
	class PeriodicTask : public LocationTask {
	public:
		PeriodicTask(ProviderController *controller) : m_controller(controller)
		{
			m_mgr = NULL;
			m_slotIndex = 0;
		}
		virtual ~PeriodicTask() {}
		virtual int OnNotify();

		ProviderController *m_controller;
	};

	ProviderController(LocationProviderEventCallback callback);
	virtual ~ProviderController();

	virtual int GetLocation(SceLocationLocationInfo *info);
	virtual int GetLocationCache(SceLocationLocationInfo *info);
	virtual int StartPeriodicLocation();
	virtual int StopPeriodicLocation();
	virtual int StopEngine();
	virtual int Suspend();
	virtual int Resume();
	virtual int IsRunning();
	virtual int SetInterval(int intervalMs) = 0;
	virtual int SetHeadingMgr(HeadingManager *headingMgr);
	virtual int NeedsHeading() = 0;
	virtual int StartWifiHistory() = 0;
	virtual int StopWifiHistory() = 0;
	virtual int SaveHistory(const char *titleId, SceRtcTick *timestampOut, int option) = 0;
	virtual int QueryLocation(SceLocationHandle handle, const char *titleId,
				  SceRtcTick *timestamp, int option) = 0;
	virtual int CancelQueryLocation(SceLocationHandle handle) = 0;

	virtual int Init();
	virtual int OnInit() = 0;
	virtual int OnGetLocation(SceLocationLocationInfo *info) = 0;
	virtual int OnGetLocationCache(SceLocationLocationInfo *info) = 0;
	virtual int OnStartPeriodicLocation() = 0;
	virtual int OnStopPeriodicLocation() = 0;
	virtual int OnStopEngine() = 0;
	virtual void OnBeforeStart() = 0;
	virtual int OnPollLocation(SceLocationLocationInfo *info, int *result) = 0;

	int NotifyCallback(const SceLocationLocationInfo *info, int result,
			   int elapsedMs, const SceRtcTick *key);
	void OnPeriodicTimer();
	static void FillUndetermined(SceLocationLocationInfo *info);
	int IsSuspended();
	void NotifyObserversLocation(const double *latLon);
	void NotifyObserversState();

	unsigned char m_observerCount;
	ProviderObserver *m_observers[1];
	signed char m_startCount;
	signed char m_suspendCount;
	int m_stateMutexResult;
	int m_callbackMutexResult;
	SceKernelLwMutexWork m_stateMutex;
	SceKernelLwMutexWork m_callbackMutex;
	PeriodicTask m_periodicTask;
	SceUInt64 m_lastCallbackTime;
	LocationProviderEventCallback m_callback;
	ProviderCommandScheduler m_scheduler;
};

#endif /* PROVIDER_INTERNAL_H */
