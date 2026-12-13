/*
 * tel_common_logic_action.cpp: TelCommonLogicAction, which starts the telephony
 * checks of the registration GUI as jobs (SceTelReg 3.650.011-CEX: 0x8103A454..0x8103BD47).
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel.h>
#include "tel_common_logic_action.h"
#include "tel_net_ctrl_adapter.h"
#include "tel_shell_service_client_wrapper_factory.h"

namespace telephony {
namespace gui {
namespace common {

namespace {

/* how long the network registration, and the inet connection, may take */
const SceUInt32 kNetRegistrationTimeout = 20000;
const SceUInt32 kNetConnectionTimeout = 10000;

} /* namespace */

/* 0x8103A454 */
void TelCommonLogicAction::ResetPendingEvent()
{
	m_pendingResult = 0;
	m_pendingEventId = TEL_COMMON_LOGIC_EVENT_NONE;
	m_pendingEventArg = 0;
	m_pendingCategory = 0;
}

/* 0x8103A468 */
TelCommonLogicAction::TelCommonLogicAction(TelObserver *observer, paf::job::JobQueue *jobQueue)
	: TelObservableImpl<TelObservableInterface>("SceTelCommonLogicAction"),
	  m_pendingCategory(0), m_jobQueue(jobQueue), m_observer(observer), m_timerId(0),
	  m_profileIndex(0)
{
	ResetPendingEvent();
	TelShellServiceClientWrapperFactory::GetInstance()->AddObserver(m_observer);
}

/* 0x8103A4FE */
TelCommonLogicAction::~TelCommonLogicAction()
{
	TelShellServiceClientWrapperFactory::GetInstance()->RemoveObserver(m_observer);
}

/* 0x8103A5E0 */
void TelCommonLogicAction::NotifyPendingEvent()
{
	if (m_pendingEventId != TEL_COMMON_LOGIC_EVENT_NONE)
		NotifyObservers(TelEventInfo(m_pendingEventId, m_pendingEventArg, m_pendingResult));
}

/* 0x8103A62E */
void TelCommonLogicAction::NotifyStateThrough()
{
	m_observer->OnNotify(TelEventInfo(TEL_COMMON_LOGIC_EVENT_STATE_THROUGH, -1, -1));
}

/* 0x8103A676 */
void TelCommonLogicAction::RestoreApnInfo()
{
	TelCommonLogicJobItem *job =
		new (telGetAllocator()) TelCommonLogicJobItem(TelCommonLogicJobItem::JOB_RESTORE_APN_INFO, TelCommonLogicJobParam());
	job->AddObserver(m_observer);
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	m_jobQueue->Enqueue(item);
}

/* 0x8103A76E */
void TelCommonLogicAction::SetApnInfoSave(const TelOperatorApnInfo &apnInfo)
{
	TelCommonLogicJobParam param;
	param.apnInfo = apnInfo;
	TelCommonLogicJobItem *job = new (telGetAllocator()) TelCommonLogicJobItem(TelCommonLogicJobItem::JOB_SET_APN_INFO_SAVE, param);
	job->AddObserver(m_observer);
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	m_jobQueue->Enqueue(item);
}

/* 0x8103A904 */
void TelCommonLogicAction::GetProfiles(bool byBillingPlan)
{
	TelCommonLogicJobParam param;
	param.value = byBillingPlan;
	TelCommonLogicJobItem *job = new (telGetAllocator()) TelCommonLogicJobItem(TelCommonLogicJobItem::JOB_GET_PROFILES, param);
	job->AddObserver(m_observer);
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	m_jobQueue->Enqueue(item);
}

/* 0x8103AA6A */
void TelCommonLogicAction::GetGeneralStatus()
{
	TelCommonLogicJobItem *job =
		new (telGetAllocator()) TelCommonLogicJobItem(TelCommonLogicJobItem::JOB_GET_GENERAL_STATUS, TelCommonLogicJobParam());
	job->AddObserver(m_observer);
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	m_jobQueue->Enqueue(item);
}

/* 0x8103AB62 */
void TelCommonLogicAction::StartNetRegistrationTimer()
{
	TelEventInfo timeout(TEL_COMMON_LOGIC_EVENT_NET_REGISTRATION_TIMEOUT, -1, -1);
	TelTimerManager::GetInstance()->StartTimer(kNetRegistrationTimeout, m_observer, &m_timerId, timeout);
}

/* 0x8103ABC6 */
void TelCommonLogicAction::CancelTimer()
{
	TelTimerManager::GetInstance()->CancelTimer(m_timerId);
}

/* 0x8103AC02 */
void TelCommonLogicAction::GetApnInfoList(const int &billingPlan)
{
	TelCommonLogicJobParam param;
	param.billingPlan = billingPlan;
	TelCommonLogicJobItem *job = new (telGetAllocator()) TelCommonLogicJobItem(TelCommonLogicJobItem::JOB_GET_APN_INFO_LIST, param);
	job->AddObserver(m_observer);
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	m_jobQueue->Enqueue(item);
}

/* 0x8103AD68 */
void TelCommonLogicAction::SetApnInfoWithBillingPlan(const TelOperatorApnInfo &apnInfo)
{
	TelCommonLogicJobParam param;
	param.apnInfo = apnInfo;
	TelCommonLogicJobItem *job = new (telGetAllocator()) TelCommonLogicJobItem(TelCommonLogicJobItem::JOB_SET_APN_INFO_WITH_BILLING_PLAN, param);
	job->AddObserver(m_observer);
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	m_jobQueue->Enqueue(item);
}

/* 0x8103AEFE */
void TelCommonLogicAction::InetDisconnect()
{
	TelCommonLogicJobParam param;
	TelCommonLogicJobItem *job =
		new (telGetAllocator()) TelCommonLogicJobItem(TelCommonLogicJobItem::JOB_INET_DISCONNECT, param);
	job->AddObserver(m_observer);
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	m_jobQueue->Enqueue(item);
}

/* 0x8103B060 */
void TelCommonLogicAction::GetRegistrationInfo()
{
	TelCommonLogicJobItem *job =
		new (telGetAllocator()) TelCommonLogicJobItem(TelCommonLogicJobItem::JOB_GET_REGISTRATION_INFO, TelCommonLogicJobParam());
	job->AddObserver(m_observer);
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	m_jobQueue->Enqueue(item);
}

/* 0x8103B158 */
void TelCommonLogicAction::InetConnect()
{
	TelCommonLogicJobParam param;
	param.value = TelNetConnectParam::TYPE_PHONE;
	TelCommonLogicJobItem *job = new (telGetAllocator()) TelCommonLogicJobItem(TelCommonLogicJobItem::JOB_INET_CONNECT, param);
	job->AddObserver(m_observer);
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	m_jobQueue->Enqueue(item);
}

/* 0x8103B2BC */
void TelCommonLogicAction::CheckBillingPlan()
{
	TelCommonLogicJobItem *job =
		new (telGetAllocator()) TelCommonLogicJobItem(TelCommonLogicJobItem::JOB_CHECK_BILLING_PLAN, TelCommonLogicJobParam());
	job->AddObserver(m_observer);
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	m_jobQueue->Enqueue(item);
}

/* 0x8103B3B4 */
void TelCommonLogicAction::GetAntennaLevel()
{
	TelCommonLogicJobItem *job =
		new (telGetAllocator()) TelCommonLogicJobItem(TelCommonLogicJobItem::JOB_GET_ANTENNA_LEVEL, TelCommonLogicJobParam());
	job->AddObserver(m_observer);
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	m_jobQueue->Enqueue(item);
}

/* 0x8103B4AC */
void TelCommonLogicAction::GetFlightMode()
{
	TelCommonLogicJobItem *job =
		new (telGetAllocator()) TelCommonLogicJobItem(TelCommonLogicJobItem::JOB_GET_FLIGHT_MODE, TelCommonLogicJobParam());
	job->AddObserver(m_observer);
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	m_jobQueue->Enqueue(item);
}

/* 0x8103B5A4 */
void TelCommonLogicAction::GetWwan()
{
	TelCommonLogicJobItem *job =
		new (telGetAllocator()) TelCommonLogicJobItem(TelCommonLogicJobItem::JOB_GET_WWAN, TelCommonLogicJobParam());
	job->AddObserver(m_observer);
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	m_jobQueue->Enqueue(item);
}

/* 0x8103B69C */
void TelCommonLogicAction::CheckSimCondition()
{
	TelCommonLogicJobItem *job =
		new (telGetAllocator()) TelCommonLogicJobItem(TelCommonLogicJobItem::JOB_CHECK_SIM_CONDITION, TelCommonLogicJobParam());
	job->AddObserver(m_observer);
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	m_jobQueue->Enqueue(item);
}

/* 0x8103B794 */
void TelCommonLogicAction::GetPinStatus()
{
	TelCommonLogicJobItem *job =
		new (telGetAllocator()) TelCommonLogicJobItem(TelCommonLogicJobItem::JOB_GET_PIN_STATUS, TelCommonLogicJobParam());
	job->AddObserver(m_observer);
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	m_jobQueue->Enqueue(item);
}

/* 0x8103B88C */
void TelCommonLogicAction::GetControlKeyState()
{
	TelCommonLogicJobItem *job =
		new (telGetAllocator()) TelCommonLogicJobItem(TelCommonLogicJobItem::JOB_GET_CONTROL_KEY_STATE, TelCommonLogicJobParam());
	job->AddObserver(m_observer);
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	m_jobQueue->Enqueue(item);
}

/* 0x8103B984 */
void TelCommonLogicAction::SetBillingPlan(const int &billingPlan)
{
	TelCommonLogicJobParam param;
	param.value = billingPlan;
	TelCommonLogicJobItem *job = new (telGetAllocator()) TelCommonLogicJobItem(TelCommonLogicJobItem::JOB_SET_BILLING_PLAN, param);
	job->AddObserver(m_observer);
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	m_jobQueue->Enqueue(item);
}

/* 0x8103BAEA */
void TelCommonLogicAction::RecheckGeneralStatus()
{
	TelCommonLogicJobItem *job =
		new (telGetAllocator()) TelCommonLogicJobItem(TelCommonLogicJobItem::JOB_RECHECK_GENERAL_STATUS, TelCommonLogicJobParam());
	job->AddObserver(m_observer);
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	m_jobQueue->Enqueue(item);
}

/* 0x8103BBE2 */
void TelCommonLogicAction::CheckSupportedSim()
{
	TelCommonLogicJobItem *job =
		new (telGetAllocator()) TelCommonLogicJobItem(TelCommonLogicJobItem::JOB_CHECK_SUPPORTED_SIM, TelCommonLogicJobParam());
	job->AddObserver(m_observer);
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	m_jobQueue->Enqueue(item);
}

/* 0x8103BCDA: the system is kept from suspending while the inet connection is made */
void TelCommonLogicAction::StartNetConnectionTimer()
{
	sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
	TelEventInfo timeout(TEL_COMMON_LOGIC_EVENT_NET_CONNECTION_TIMEOUT, -1, -1);
	TelTimerManager::GetInstance()->StartTimer(kNetConnectionTimeout, m_observer, &m_timerId, timeout);
}

} /* namespace common */
} /* namespace gui */
} /* namespace telephony */
