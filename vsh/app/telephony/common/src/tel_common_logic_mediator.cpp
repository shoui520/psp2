/*
 * tel_common_logic_mediator.cpp: TelCommonLogicMediator, which feeds the answers
 * of the common-logic checks to TelCommonLogicStateMachineSm on the main thread
 * (SceTelReg 3.650.011-CEX: 0x81032980..0x81033B8B).
 */
#include <stddef.h>
#include <scetypes.h>
#include <thread/thread.h>
#include "tel_common_logic_mediator.h"
#include "tel_common_logic_mediator_sm.h"

namespace telephony {
namespace gui {
namespace common {

/* the shell service's events the mediator takes */
enum {
	TEL_SS_EVENT_APN_SETTINGS_SUCCEEDED = 0x20012,
	TEL_SS_EVENT_APN_SETTINGS_FAILED = 0x20013,
	TEL_SS_EVENT_GENERAL_STATUS_UPDATED = 0x20019,
	TEL_SS_EVENT_REGISTRATION_INFO_UPDATED = 0x2001F
};

/* 0x81032980 */
TelCommonLogicMediator::TelCommonLogicMediator()
	: m_action(NULL), m_fsm(NULL)
{
}

/* 0x810329B4 */
TelCommonLogicMediator::~TelCommonLogicMediator()
{
}

/* 0x81032A16 */
TelephonyResult TelCommonLogicMediator::Initialize(paf::job::JobQueue *jobQueue)
{
	TelephonyResult result;

	m_action = new (telGetAllocator()) TelCommonLogicAction(this, jobQueue);
	if (m_action == NULL)
		result.SetCode(ERROR_NO_MEMORY);
	m_fsm = new (telGetAllocator()) TelCommonLogicStateMachineContext(*m_action);
	if (m_fsm == NULL)
		result.SetCode(ERROR_NO_MEMORY);
	m_fsm->setDebugFlag(true);
	if (result.GetCode() != 0) {
		delete m_fsm;
		m_fsm = NULL;
		delete m_action;
		m_action = NULL;
	}
	return result;
}

/* 0x81032B00 */
TelephonyResult TelCommonLogicMediator::Finalize()
{
	TelephonyResult result;

	delete m_fsm;
	m_fsm = NULL;
	delete m_action;
	m_action = NULL;
	return result;
}

/* 0x81032B26 */
TelephonyResult TelCommonLogicMediator::AddObserver(TelObserver *observer)
{
	TelephonyResult result;

	if (m_action != NULL)
		m_action->AddObserver(observer);
	else
		result.SetCode(ERROR_NOT_INITIALIZED);
	return result;
}

/* 0x81032B4E */
TelephonyResult TelCommonLogicMediator::RemoveObserver(TelObserver *observer)
{
	TelephonyResult result;

	if (m_action != NULL)
		m_action->RemoveObserver(observer);
	else
		result.SetCode(ERROR_NOT_INITIALIZED);
	return result;
}

/* 0x81032B76 */
TelephonyResult TelCommonLogicMediator::Abort()
{
	TelephonyResult result;

	paf::thread::RMutex::main_thread_mutex.Lock();
	if (m_fsm != NULL)
		m_fsm->Abort();
	paf::thread::RMutex::main_thread_mutex.Unlock();
	return result;
}

/* 0x81032BB2 */
TelephonyResult TelCommonLogicMediator::RunBillingPlanCheck()
{
	TelephonyResult result;

	paf::thread::RMutex::main_thread_mutex.Lock();
	if (m_fsm != NULL)
		m_fsm->RunBillingPlanCheck();
	else
		result.SetCode(ERROR_NOT_INITIALIZED);
	paf::thread::RMutex::main_thread_mutex.Unlock();
	return result;
}

/* 0x81032C04 */
TelephonyResult TelCommonLogicMediator::RunNetworkRegistrationCheck()
{
	TelephonyResult result;

	paf::thread::RMutex::main_thread_mutex.Lock();
	if (m_fsm != NULL)
		m_fsm->RunNetworkRegistrationCheck();
	else
		result.SetCode(ERROR_NOT_INITIALIZED);
	paf::thread::RMutex::main_thread_mutex.Unlock();
	return result;
}

/* 0x81032C58: the timers fire their transitions at once; the rest go to the main thread */
void TelCommonLogicMediator::OnNotify(const TelEventInfo &event)
{
	switch (event.GetEventId()) {
	case TEL_SS_EVENT_APN_SETTINGS_SUCCEEDED:
		PostMainThread(event);
		break;
	case TEL_SS_EVENT_APN_SETTINGS_FAILED:
		PostMainThread(event);
		break;
	case 0x20016:
		PostMainThread(event);
		break;
	case 0x20017:
		PostMainThread(event);
		break;
	case 0x20018:
		PostMainThread(event);
		break;
	case TEL_SS_EVENT_GENERAL_STATUS_UPDATED:
		PostMainThread(event);
		break;
	case 0x20025:
		PostMainThread(event);
		break;
	case TEL_SS_EVENT_REGISTRATION_INFO_UPDATED:
		PostMainThread(event);
		break;
	case TEL_COMMON_LOGIC_EVENT_STATE_THROUGH:
		PostMainThread(event);
		break;
	case TEL_COMMON_LOGIC_EVENT_GET_PROFILES_FINISHED:
		PostMainThread(event);
		break;
	case TEL_COMMON_LOGIC_EVENT_INET_STATE:
		PostMainThread(event);
		break;
	case TEL_COMMON_LOGIC_EVENT_GENERAL_STATUS:
		PostMainThread(event);
		break;
	case TEL_COMMON_LOGIC_EVENT_GET_APN_INFO_LIST_FINISHED:
		PostMainThread(event);
		break;
	case 0x21005:
		PostMainThread(event);
		break;
	case 0x21006:
		PostMainThread(event);
		break;
	case 0x21007:
		PostMainThread(event);
		break;
	case TEL_COMMON_LOGIC_EVENT_INET_DISCONNECTED:
		PostMainThread(event);
		break;
	case TEL_COMMON_LOGIC_EVENT_INET_CONNECTED:
		PostMainThread(event);
		break;
	case TEL_COMMON_LOGIC_EVENT_CHECK_BILLING_PLAN_FINISHED:
		PostMainThread(event);
		break;
	case TEL_COMMON_LOGIC_EVENT_ANTENNA_LEVEL:
		PostMainThread(event);
		break;
	case TEL_COMMON_LOGIC_EVENT_FLIGHT_MODE:
		PostMainThread(event);
		break;
	case TEL_COMMON_LOGIC_EVENT_WWAN:
		PostMainThread(event);
		break;
	case TEL_COMMON_LOGIC_EVENT_SIM_CONDITION:
		PostMainThread(event);
		break;
	case TEL_COMMON_LOGIC_EVENT_PIN_STATUS:
		PostMainThread(event);
		break;
	case TEL_COMMON_LOGIC_EVENT_CONTROL_KEY_STATE:
		PostMainThread(event);
		break;
	case TEL_COMMON_LOGIC_EVENT_REGISTRATION_INFO:
		PostMainThread(event);
		break;
	case TEL_COMMON_LOGIC_EVENT_NET_REGISTRATION_TIMEOUT:
		m_fsm->NetRegistrationTimeout();
		break;
	case TEL_COMMON_LOGIC_EVENT_SET_BILLING_PLAN_FINISHED:
		PostMainThread(event);
		break;
	case TEL_COMMON_LOGIC_EVENT_SUPPORTED_SIM:
		PostMainThread(event);
		break;
	case TEL_COMMON_LOGIC_EVENT_GENERAL_STATUS_RECHECK:
		PostMainThread(event);
		break;
	case TEL_COMMON_LOGIC_EVENT_NET_CONNECTION_TIMEOUT:
		m_fsm->PowerTickTimerTimeout();
		break;
	default:
		break;
	}
}

/* 0x81032F6A */
void TelCommonLogicMediator::OnEventGeneralStatusUpdated(const TelEventInfo *event)
{
	if (event->GetEventArg() >= 0 || event->GetEventArg() == -1)
		m_fsm->GeneralStatusError();
	else
		m_fsm->GeneralStatusError(event->GetEventArg());
}

/* 0x81032FCA */
void TelCommonLogicMediator::OnEventCheckSupportedSimFinished(const TelEventInfo *event)
{
	if (event->GetEventArg() < 0) {
		m_fsm->ErrorOccurred(event->GetEventArg());
		return;
	}
	if (event->GetEventArg() == 1)
		m_fsm->SupportedSim();
	else
		m_fsm->UnsupportedSim();
}

/* 0x81033044 */
void TelCommonLogicMediator::OnEventGetNetRegistrationInfoJobFinished(const TelEventInfo *event)
{
	if (event->GetEventArg() < 0) {
		m_fsm->ErrorOccurred(event->GetEventArg());
		return;
	}
	TelNetworkInfo networkInfo(
		static_cast<const TelCommonLogicNetworkInfoEvent *>(event)->GetNetworkInfo());
	if (networkInfo.GetRegistrationState() == 1)
		m_fsm->NetworkRegisterd();
}

/* 0x81033112 */
void TelCommonLogicMediator::OnEventGetControlKeyStateFinished(const TelEventInfo *event)
{
	if (event->GetEventArg() < 0) {
		m_fsm->ErrorOccurred(event->GetEventArg());
		return;
	}
	switch ((SceUInt32)event->GetEventArg()) {
	case 0:
		m_fsm->SimPermintNormalOperation();
		break;
	case 1:
		m_fsm->SimBlockedNormalOperation();
		break;
	default:
		break;
	}
}

/* 0x81033198 */
void TelCommonLogicMediator::OnEventCheckPinStatusJobFinished(const TelEventInfo *event)
{
	if (event->GetEventArg() < 0) {
		m_fsm->ErrorOccurred(event->GetEventArg());
		return;
	}
	switch (event->GetEventArg()) {
	case 0:
		m_fsm->PinStatusNotRequired();
		break;
	case 1:
		m_fsm->PinStatusPukRequired();
		break;
	case 2:
		m_fsm->PinStatusPinRequired();
		break;
	case 3:
		m_fsm->PinStatusPermanentryBlocked();
		break;
	case 4:
		m_fsm->PinStatusAuthorized();
		break;
	default:
		break;
	}
}

/* 0x81033270 */
void TelCommonLogicMediator::OnEventCheckSimConditionFinished(const TelEventInfo *event)
{
	if (event->GetEventArg() < 0) {
		m_fsm->ErrorOccurred(event->GetEventArg());
		return;
	}
	if (event->GetEventArg() != 0)
		m_fsm->SimDisabled();
	else
		m_fsm->SimEnabled();
}

/* 0x810332EA */
void TelCommonLogicMediator::OnEventGetWwanFinished(const TelEventInfo *event)
{
	if (event->GetEventArg() < 0) {
		m_fsm->ErrorOccurred(event->GetEventArg());
		return;
	}
	if (event->GetEventArg() == 1)
		m_fsm->WwanEnabled();
	else
		m_fsm->WwanDisabled();
}

/* 0x81033364 */
void TelCommonLogicMediator::OnEventGetFlightModeFinished(const TelEventInfo *event)
{
	if (event->GetEventArg() < 0) {
		m_fsm->ErrorOccurred(event->GetEventArg());
		return;
	}
	if (event->GetEventArg() == 1)
		m_fsm->FlightModeEnabled();
	else
		m_fsm->FlightModeDisabled();
}

/* 0x810333DA */
void TelCommonLogicMediator::OnEventGetAntennaLevelFinished(const TelEventInfo *event)
{
	if (event->GetEventArg() < 0) {
		m_fsm->ErrorOccurred(event->GetEventArg());
		return;
	}
	if (event->GetEventArg() != 0)
		m_fsm->AntennaLevelInService();
	else
		m_fsm->AntennaLevelOutOfService();
}

/* 0x81033450 */
void TelCommonLogicMediator::OnEventGetApnInfoListFinished(const TelEventInfo *event)
{
	if (event->GetEventArg() < 0) {
		m_fsm->ErrorOccurred(event->GetEventArg());
		return;
	}
	TelApnInfoListItems items;
	TelephonyOperator current;
	static_cast<const TelCommonLogicApnInfoListEvent *>(event)->GetEventData(&items, &current);
	m_fsm->GetApnInfoListFinished(items, current);
}

/* 0x81033626: the general status reports SIM and network faults as errors */
void TelCommonLogicMediator::OnEventGetGeneralStatusJobFinished(const TelEventInfo *event)
{
	switch (event->GetEventArg()) {
	/* the job's own result codes: 0..3 need nothing here, the rest are SIM and network faults */
	case 0:
		break;
	case 1:
		break;
	case 2:
	case 3:
		break;
	case 4:
	case 1184:
	case 1185:
	case 1189:
		m_fsm->GeneralStatusError(event->GetEventResult());
		break;
	default:
		break;
	}
}

/* 0x81033686 */
void TelCommonLogicMediator::OnEventGetProfilesFinished(const TelEventInfo *event)
{
	if (event->GetEventArg() < 0) {
		m_fsm->ErrorOccurred(event->GetEventArg());
		return;
	}
	TelOperatorProfiles profiles(static_cast<const TelCommonLogicProfilesEvent *>(event)->GetProfiles());
	m_fsm->GetProfilesFinished(profiles);
}

/* 0x8103374E */
void TelCommonLogicMediator::OnMainThreadEvent(const TelEventInfo *event)
{
	switch (event->GetEventId()) {
	case TEL_SS_EVENT_APN_SETTINGS_SUCCEEDED:
		m_fsm->ApnSettingsSucceeded();
		break;
	case TEL_SS_EVENT_APN_SETTINGS_FAILED:
		m_fsm->ErrorOccurred(event->GetEventArg());
		break;
	case 0x20016:
	case 0x20017:
	case 0x20018:
		break;
	case TEL_SS_EVENT_GENERAL_STATUS_UPDATED:
		OnEventGeneralStatusUpdated(event);
		break;
	case 0x20025:
		break;
	case TEL_SS_EVENT_REGISTRATION_INFO_UPDATED:
		m_fsm->RegistratoinInfoUpdated();
		break;
	case TEL_COMMON_LOGIC_EVENT_STATE_THROUGH:
		m_fsm->StateThrough();
		break;
	case TEL_COMMON_LOGIC_EVENT_GET_PROFILES_FINISHED:
		OnEventGetProfilesFinished(event);
		break;
	case TEL_COMMON_LOGIC_EVENT_INET_STATE:
		if (event->GetEventArg() < 0)
			m_fsm->ErrorOccurred(event->GetEventArg());
		break;
	case TEL_COMMON_LOGIC_EVENT_GENERAL_STATUS:
		OnEventGetGeneralStatusJobFinished(event);
		break;
	case TEL_COMMON_LOGIC_EVENT_GET_APN_INFO_LIST_FINISHED:
		OnEventGetApnInfoListFinished(event);
		break;
	case 0x21005:
		if (event->GetEventArg() < 0)
			m_fsm->ErrorOccurred(event->GetEventArg());
		break;
	case 0x21006:
		if (event->GetEventArg() < 0)
			m_fsm->ErrorOccurred(event->GetEventArg());
		break;
	case 0x21007:
		if (event->GetEventArg() < 0)
			m_fsm->ErrorOccurred(event->GetEventArg());
		break;
	case TEL_COMMON_LOGIC_EVENT_INET_DISCONNECTED:
		if (event->GetEventArg() < 0)
			m_fsm->ErrorOccurred(event->GetEventArg());
		else
			m_fsm->InetDidDisconnect();
		break;
	case TEL_COMMON_LOGIC_EVENT_INET_CONNECTED:
		if (event->GetEventArg() < 0)
			m_fsm->INetConnectFailed(event->GetEventArg());
		else
			m_fsm->INetConnectSucceeded();
		break;
	case TEL_COMMON_LOGIC_EVENT_CHECK_BILLING_PLAN_FINISHED:
		if (event->GetEventArg() < 0) {
			m_fsm->ErrorOccurred(event->GetEventArg());
		} else {
			m_fsm->CheckBillingPlanFinished(event->GetEventArg());
		}
		break;
	case TEL_COMMON_LOGIC_EVENT_ANTENNA_LEVEL:
		OnEventGetAntennaLevelFinished(event);
		break;
	case TEL_COMMON_LOGIC_EVENT_FLIGHT_MODE:
		OnEventGetFlightModeFinished(event);
		break;
	case TEL_COMMON_LOGIC_EVENT_WWAN:
		OnEventGetWwanFinished(event);
		break;
	case TEL_COMMON_LOGIC_EVENT_SIM_CONDITION:
		OnEventCheckSimConditionFinished(event);
		break;
	case TEL_COMMON_LOGIC_EVENT_PIN_STATUS:
		OnEventCheckPinStatusJobFinished(event);
		break;
	case TEL_COMMON_LOGIC_EVENT_CONTROL_KEY_STATE:
		OnEventGetControlKeyStateFinished(event);
		break;
	case TEL_COMMON_LOGIC_EVENT_REGISTRATION_INFO:
		OnEventGetNetRegistrationInfoJobFinished(event);
		break;
	case TEL_COMMON_LOGIC_EVENT_SET_BILLING_PLAN_FINISHED:
		if (event->GetEventArg() < 0)
			m_fsm->ErrorOccurred(event->GetEventArg());
		else
			m_fsm->SetBillingPlanFinished();
		break;
	case TEL_COMMON_LOGIC_EVENT_SUPPORTED_SIM:
		OnEventCheckSupportedSimFinished(event);
		break;
	case TEL_COMMON_LOGIC_EVENT_GENERAL_STATUS_RECHECK:
		if (event->GetEventArg() == 0) {
			m_fsm->GeneralStatusOK();
		} else {
			m_fsm->GeneralStatusNG(event->GetEventArg());
		}
		break;
	default:
		break;
	}
}

} /* namespace common */
} /* namespace gui */
} /* namespace telephony */
