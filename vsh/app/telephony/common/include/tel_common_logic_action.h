/*
 * tel_common_logic_action.h: the telephony checks the registration GUI runs
 * ("SceTelCommonLogicAction"). Each check is a TelCommonLogicJobItem on the
 * GUI's job queue; it asks the shell service (or the inet adapter) and leaves
 * its answer as an event, which it sends to its observers when it finishes.
 */
#ifndef TEL_COMMON_LOGIC_ACTION_H
#define TEL_COMMON_LOGIC_ACTION_H

#include <job/job.h>
#include <thread/thread.h>
#include "tel_common.h"
#include "tel_observable_impl.h"

namespace telephony {
namespace gui {
namespace common {

typedef TelObjectList<TelOperatorProfile> TelOperatorProfiles;
typedef TelObjectList<TelOperatorApnInfo> TelApnInfoListItems;

/* the events the checks answer with */
enum TelCommonLogicEventId {
	TEL_COMMON_LOGIC_EVENT_STATE_THROUGH = 0x21000,
	TEL_COMMON_LOGIC_EVENT_GET_PROFILES_FINISHED = 0x21001,
	TEL_COMMON_LOGIC_EVENT_INET_STATE = 0x21002,
	TEL_COMMON_LOGIC_EVENT_GENERAL_STATUS = 0x21003,
	TEL_COMMON_LOGIC_EVENT_GET_APN_INFO_LIST_FINISHED = 0x21004,
	TEL_COMMON_LOGIC_EVENT_INET_DISCONNECTED = 0x21008,
	TEL_COMMON_LOGIC_EVENT_INET_CONNECTED = 0x21009,
	TEL_COMMON_LOGIC_EVENT_CHECK_BILLING_PLAN_FINISHED = 0x2100A,
	TEL_COMMON_LOGIC_EVENT_ANTENNA_LEVEL = 0x2100C,
	TEL_COMMON_LOGIC_EVENT_FLIGHT_MODE = 0x2100D,
	TEL_COMMON_LOGIC_EVENT_WWAN = 0x2100E,
	TEL_COMMON_LOGIC_EVENT_SIM_CONDITION = 0x2100F,
	TEL_COMMON_LOGIC_EVENT_PIN_STATUS = 0x21010,
	TEL_COMMON_LOGIC_EVENT_CONTROL_KEY_STATE = 0x21011,
	TEL_COMMON_LOGIC_EVENT_REGISTRATION_INFO = 0x21012,
	TEL_COMMON_LOGIC_EVENT_NET_REGISTRATION_TIMEOUT = 0x21013,
	TEL_COMMON_LOGIC_EVENT_SET_BILLING_PLAN_FINISHED = 0x21014,
	TEL_COMMON_LOGIC_EVENT_GENERAL_STATUS_RECHECK = 0x21015,
	TEL_COMMON_LOGIC_EVENT_SUPPORTED_SIM = 0x21016,
	TEL_COMMON_LOGIC_EVENT_NET_CONNECTION_TIMEOUT = 0x21017,
	/* the general status that stands for "no event yet" */
	TEL_COMMON_LOGIC_EVENT_NONE = 0x20100,
	/* what a finished check sends its observers */
	TEL_COMMON_LOGIC_EVENT_RUN_BILLING_PLAN_CHECK_FINISHED = 0x20101,
	TEL_COMMON_LOGIC_EVENT_RUN_MOBILE_ENV_CHECK_FINISHED = 0x20102,
	TEL_COMMON_LOGIC_EVENT_RUN_NETWORK_REGISTRATION_CHECK_FINISHED = 0x20103
};

/* why a check ended: the argument of the event Idle sends when it finishes */
enum {
	TEL_COMMON_LOGIC_RESULT_ERROR = -1,
	TEL_COMMON_LOGIC_RESULT_ABORTED = 1,
	TEL_COMMON_LOGIC_RESULT_OUT_OF_SERVICE = 2,
	/* no check here sends it; SceTelReg's JP action takes it as no billing plan */
	TEL_COMMON_LOGIC_RESULT_NO_SERVICE_PLAN = 3,
	TEL_COMMON_LOGIC_RESULT_NO_BILLING_PLAN = 4,
	TEL_COMMON_LOGIC_RESULT_FLIGHT_MODE = 5,
	TEL_COMMON_LOGIC_RESULT_WWAN_DISABLED = 6,
	TEL_COMMON_LOGIC_RESULT_SIM_DISABLED = 7,
	TEL_COMMON_LOGIC_RESULT_PIN_REQUIRED = 8,
	TEL_COMMON_LOGIC_RESULT_PUK_REQUIRED = 9,
	TEL_COMMON_LOGIC_RESULT_PERMANENTLY_BLOCKED = 10,
	TEL_COMMON_LOGIC_RESULT_SIM_BLOCKED = 11,
	TEL_COMMON_LOGIC_RESULT_UNSUPPORTED_SIM = 12,
	TEL_COMMON_LOGIC_RESULT_SIM_CONDITION_DISABLED = 13,
	TEL_COMMON_LOGIC_RESULT_NET_REGISTRATION_TIMEOUT = 14
};

/* a cloned answer's deleter: the clones are held as TelObjects, apart from the answers the
   job items make (0x8104BC98, 0x810506A8, 0x810506B4) */
template <class T>
void DeleteClone(T *clone)
{
	delete clone;
}

/* an answer that carries the operator profiles */
class TelCommonLogicProfilesEvent : public TelEventInfo {
public:
	TelCommonLogicProfilesEvent(int eventId, int eventArg, int eventResult)
		: TelEventInfo(eventId, eventArg, eventResult)
	{
		SetCategory(14);
	}
	TelCommonLogicProfilesEvent(const TelCommonLogicProfilesEvent &other)
		: TelEventInfo(other), m_profiles(other.m_profiles)
	{
		SetCategory(14);
	}
	virtual ~TelCommonLogicProfilesEvent() {}
	virtual paf::common::SharedPtr<TelObject> Clone() const
	{
		return paf::common::SharedPtr<TelObject>(new (telGetAllocator()) TelCommonLogicProfilesEvent(*this),
			&DeleteClone<TelCommonLogicProfilesEvent>);
	}
	virtual bool IsValid() const { return TelEventInfo::IsValid() && m_profiles.IsValid(); }
	virtual void SetEventData(const TelOperatorProfiles &profiles) { m_profiles = profiles; }
	virtual void GetEventData(TelOperatorProfiles *outProfiles) const { *outProfiles = m_profiles; }
	virtual const TelOperatorProfiles &GetProfiles() const { return m_profiles; }

private:
	TelOperatorProfiles m_profiles;
};

/* the APN entries of the billing plan and the current entry's credentials */
class TelCommonLogicApnInfoListEvent : public TelEventInfo {
public:
	TelCommonLogicApnInfoListEvent(int eventId, int eventArg, int eventResult)
		: TelEventInfo(eventId, eventArg, eventResult)
	{
		SetCategory(18);
	}
	TelCommonLogicApnInfoListEvent(const TelCommonLogicApnInfoListEvent &other)
		: TelEventInfo(other), m_items(other.m_items), m_current(other.m_current)
	{
		SetCategory(18);
	}
	virtual ~TelCommonLogicApnInfoListEvent() {}
	virtual paf::common::SharedPtr<TelObject> Clone() const
	{
		return paf::common::SharedPtr<TelObject>(new (telGetAllocator()) TelCommonLogicApnInfoListEvent(*this),
			&DeleteClone<TelCommonLogicApnInfoListEvent>);
	}
	virtual bool IsValid() const
	{
		return TelEventInfo::IsValid() && m_items.IsValid() && m_current.IsValid();
	}
	virtual const TelApnInfoListItems &GetItems() const { return m_items; }

	void SetItems(const TelApnInfoListItems &items) { m_items = items; }
	void SetCurrent(const TelephonyOperator &current) { m_current = current; }
	const TelephonyOperator &GetCurrent() const { return m_current; }
	void GetEventData(TelApnInfoListItems *outItems, TelephonyOperator *outCurrent) const
	{
		*outItems = m_items;
		*outCurrent = m_current;
	}

private:
	TelApnInfoListItems m_items;
	TelephonyOperator m_current;
};

/* the network registration the modem reports */
class TelCommonLogicNetworkInfoEvent : public TelEventInfo {
public:
	TelCommonLogicNetworkInfoEvent(int eventId, int eventArg, int eventResult)
		: TelEventInfo(eventId, eventArg, eventResult)
	{
		SetCategory(11);
	}
	TelCommonLogicNetworkInfoEvent(const TelCommonLogicNetworkInfoEvent &other)
		: TelEventInfo(other), m_networkInfo(other.m_networkInfo)
	{
		SetCategory(11);
	}
	virtual ~TelCommonLogicNetworkInfoEvent() {}
	virtual paf::common::SharedPtr<TelObject> Clone() const
	{
		return paf::common::SharedPtr<TelObject>(new (telGetAllocator()) TelCommonLogicNetworkInfoEvent(*this),
			&DeleteClone<TelCommonLogicNetworkInfoEvent>);
	}
	virtual bool IsValid() const { return TelEventInfo::IsValid() && m_networkInfo.IsValid(); }
	virtual void SetEventData(const TelNetworkInfo &networkInfo) { m_networkInfo = networkInfo; }
	virtual void GetEventData(TelNetworkInfo *outNetworkInfo) const { *outNetworkInfo = m_networkInfo; }
	virtual const TelNetworkInfo &GetNetworkInfo() const { return m_networkInfo; }

private:
	TelNetworkInfo m_networkInfo;
};

/* whether the SIM's operator wants its PDP context released before the inet goes down */
bool telIsReleasePdpContextOperator(void);

/* whether the debug settings are on and name a COM port (is_com_exist 2) */
bool telUseDebugComSettings(void);

/* holds every input device while it lives */
class TelInputDeviceLock {
public:
	TelInputDeviceLock();
	~TelInputDeviceLock();
};

/* what a check works on */
struct TelCommonLogicJobParam {
	TelCommonLogicJobParam() : value(-1), billingPlan(-1) {}

	TelOperatorApnInfo apnInfo;
	int value;
	int billingPlan;
};

class TelCommonLogicJobItem : public paf::job::JobItem,
			      public TelObservableImpl<TelObservableInterface>,
			      public TelObserver {
public:
	enum JobType {
		JOB_GET_PROFILES = 0,
		JOB_GET_INET_STATE = 1,
		JOB_GET_GENERAL_STATUS = 2,
		JOB_GET_APN_INFO_LIST = 3,
		JOB_SET_APN_INFO_WITH_BILLING_PLAN = 4,
		JOB_SET_APN_INFO_SAVE = 5,
		JOB_RESTORE_APN_INFO = 6,
		JOB_INET_DISCONNECT = 7,
		JOB_INET_CONNECT = 8,
		JOB_CHECK_BILLING_PLAN = 9,
		JOB_GET_ANTENNA_LEVEL = 10,
		JOB_GET_FLIGHT_MODE = 11,
		JOB_GET_WWAN = 12,
		JOB_CHECK_SIM_CONDITION = 13,
		JOB_GET_PIN_STATUS = 14,
		JOB_GET_CONTROL_KEY_STATE = 15,
		JOB_GET_REGISTRATION_INFO = 16,
		JOB_SET_BILLING_PLAN = 17,
		JOB_RECHECK_GENERAL_STATUS = 18,
		JOB_CHECK_SUPPORTED_SIM = 19
	};

	TelCommonLogicJobItem(int jobType, TelCommonLogicJobParam param);
	virtual ~TelCommonLogicJobItem();
	virtual void Cancel();
	virtual int Run();
	virtual void Finish(int result);
	virtual void OnNotify(const TelEventInfo &event);

private:
	int CheckSupportedSim();
	int RecheckGeneralStatus();
	int SetBillingPlan();
	int GetRegistrationInfo();
	int GetControlKeyState();
	int GetPinStatus();
	int CheckSimCondition();
	int GetWwan();
	int GetFlightMode();
	int GetAntennaLevel();
	int CheckBillingPlan();
	int InetConnect();
	int InetDisconnect();
	int RestoreApnInfo();
	int SetApnInfoSave();
	int SetApnInfoWithBillingPlan();
	int GetApnInfoList();
	int GetGeneralStatus();
	int GetInetState();
	int GetProfiles();

	void OnNetCtlCallback(const TelEventInfo &event);

	int m_jobType;
	paf::common::SharedPtr<TelEventInfo> m_answer;
	TelCommonLogicJobParam m_param;
	paf::thread::Mutex m_mutex;
	paf::thread::Cond m_cond;
	int m_error;
};

/* starts the checks as jobs on the GUI's job queue; their answers go to the observer */
class TelCommonLogicAction : public TelObservableImpl<TelObservableInterface> {
public:
	TelCommonLogicAction(TelObserver *observer, paf::job::JobQueue *jobQueue);
	virtual ~TelCommonLogicAction();

	void ResetPendingEvent();
	void NotifyPendingEvent();
	void NotifyStateThrough();

	void RestoreApnInfo();
	void SetApnInfoSave(const TelOperatorApnInfo &apnInfo);
	void GetProfiles(bool byBillingPlan);
	void GetGeneralStatus();
	void StartNetRegistrationTimer();
	void CancelTimer();
	void GetApnInfoList(const int &billingPlan);
	void SetApnInfoWithBillingPlan(const TelOperatorApnInfo &apnInfo);
	void InetDisconnect();
	void GetRegistrationInfo();
	void InetConnect();
	void CheckBillingPlan();
	void GetAntennaLevel();
	void GetFlightMode();
	void GetWwan();
	void CheckSimCondition();
	void GetPinStatus();
	void GetControlKeyState();
	void SetBillingPlan(const int &billingPlan);
	void RecheckGeneralStatus();
	void CheckSupportedSim();
	void StartNetConnectionTimer();

	/* what the state machine leaves for NotifyPendingEvent */
	void SetPendingEventId(int eventId) { m_pendingEventId = eventId; }
	void SetPendingEventArg(int eventArg) { m_pendingEventArg = eventArg; }
	void SetPendingResult(int result) { m_pendingResult = result; }
	void SetPendingCategory(int category) { m_pendingCategory = category; }

	/* the billing-plan check tries the operator profiles one by one */
	void SetProfiles(const TelOperatorProfiles &profiles) { m_profiles.GetItems() = profiles.GetItems(); }
	void ResetProfileIndex() { m_profileIndex = 0; }
	void NextProfile() { ++m_profileIndex; }
	bool HasProfile() { return (SceUInt32)m_profileIndex < m_profiles.GetItems().size(); }
	TelOperatorProfile &GetCurrentProfile() { return m_profiles.GetItems().at(m_profileIndex); }

private:
	/* an event kept to be sent once the state machine is ready for it */
	int m_pendingResult;
	int m_pendingEventId;
	int m_pendingEventArg;
	int m_pendingCategory;
	paf::job::JobQueue *m_jobQueue;
	TelObserver *m_observer;
	SceUID m_timerId;
	int m_profileIndex;
	TelOperatorProfiles m_profiles;
	TelOperatorProfiles m_billingPlanProfiles;
};

} /* namespace common */
} /* namespace gui */
} /* namespace telephony */

#endif /* TEL_COMMON_LOGIC_ACTION_H */
