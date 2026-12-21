/*
 * tel_general_logic_action.cpp: general telephony logic action executor,
 * API/event parameter containers, COM failure rolling-window counter, and
 * low-power-mode manager for telephony_plugin
 * (3.650.011-CEX: 0x81261068..0x81268F93, 0x8126904C..0x81269BFF).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include "src/livespace_db/lsdb_keys.h"
#include "tel_general_internal.h"

extern "C" SceInt64 sceKernelGetSystemTimeWide(void);
extern "C" int sceKernelPowerLock(int type);
extern "C" int sceKernelPowerUnlock(int type);
extern "C" int SceNetInternal_7493FB0C(int mode, int flags);
extern "C" void *_ZnwjPN3paf6memory13HeapAllocatorE(size_t size, void *allocator);

namespace telephony {

/* Error bitmask priority table (0x81516014, 10 entries) */
struct TelErrorPriorityEntry {
	SceUInt32 mask;
	int errCode;
};

static const TelErrorPriorityEntry kTelErrorPriorityTable[10] = {
	{ TEL_ERR_BIT_COM_FAILURE,    (int)0x801028B1u },
	{ TEL_ERR_BIT_COM_BOOT_TEMP,  (int)0x801028B6u },
	{ TEL_ERR_BIT_COM_BOOT_OTHER, (int)0x801028B8u },
	{ TEL_ERR_BIT_LOW_BATTERY,    (int)0x801028B7u },
	{ TEL_ERR_BIT_SIM_DISABLED,   (int)0x801028B2u },
	{ TEL_ERR_BIT_SIM_BLOCKED,    (int)0x801028B3u },
	{ TEL_ERR_BIT_SIM_UNUSABLE,   (int)0x801028B5u },
	{ TEL_ERR_BIT_HIGH_TEMP,      (int)0x801028B4u },
	{ TEL_ERR_BIT_ATTRIBUTE,      (int)0x801028BAu },
	{ TEL_ERR_BIT_BBMC,           (int)0x801028BBu }
};

/* Helper: read integer attribute from TelAttributeManager */
static TelephonyResult readIntAttr(int attrId, int *outVal)
{
	TelAttributeValue attr(attrId);
	TelephonyResult res = TelAttributeManager::GetInstance()->GetAttribute(&attr);
	if (res.GetCode() == 0)
		*outVal = attr.intValue;
	return res;
}

/* Helper: read string attribute from TelAttributeManager */
static TelephonyResult readStringAttr(int attrId, paf::string *outVal)
{
	TelAttributeValue attr(attrId);
	TelephonyResult res = TelAttributeManager::GetInstance()->GetAttribute(&attr);
	if (res.GetCode() == 0)
		*outVal = attr.stringValue;
	return res;
}

/* Helper: write integer attribute to TelAttributeManager */
static inline __attribute__((always_inline)) TelephonyResult writeIntAttr(int attrId, int val)
{
	TelAttributeValue attr(attrId);
	attr.SetInt(val);
	return TelAttributeManager::GetInstance()->SetAttribute(attr);
}

/* Helper: write string attribute to TelAttributeManager */
static TelephonyResult writeStringAttr(int attrId, const paf::string &val)
{
	TelAttributeValue attr(attrId);
	attr.SetString(val);
	return TelAttributeManager::GetInstance()->SetAttribute(attr);
}

/* ==================================================================
 * TelGeneralLogicActionApiParam (0x8126904C..0x8126933B)
 * ================================================================== */

/* 0x8126904C */
TelGeneralLogicActionApiParam::TelGeneralLogicActionApiParam()
	: stateResult(0),
	  flightModeInput(0),
	  flightModeOutput(false),
	  pinProtectionInput(false),
	  pinProtectionOutput(false),
	  pinStatusOutput(0),
	  pinRemainOutput(0),
	  saveApnToRegistry(false),
	  operatorProfileCount(0),
	  operatorProfileIndex(0),
	  apnListCount(0),
	  apnListIndex(0),
	  networkScanCount(0),
	  networkScanIndex(0),
	  dataRoamingPermission(false),
	  dataRoamingDefinition(0),
	  openSimModel(false),
	  simLockDeactivateRemain(0),
	  simLockUnblockRemain(0),
	  internalProtectionEnable(false),
	  internalApnSaveFlag(false),
	  internalBillingSaveFlag(false),
	  checkOperatorCode(0),
	  checkOperatorMatched(false),
	  m_currentApiId(0)
{
}

/* 0x81269186 */
TelGeneralLogicActionApiParam::~TelGeneralLogicActionApiParam()
{
}

/* 0x8126931E */
__attribute__((noinline)) int TelGeneralLogicActionApiParam::GetCurrentApiId() const
{
	return m_currentApiId;
}

/* 0x8126930E */
TelephonyResult TelGeneralLogicActionApiParam::SetCurrentApiId(int apiId)
{
	m_currentApiId = apiId;
	return TelephonyResult();
}

/* 0x81269324 */
__attribute__((noinline)) void TelGeneralLogicActionApiParam::SetApiResult(
	int apiId, const TelephonyResult &res)
{
	if (apiId >= 0 && apiId < TEL_API_COUNT)
		m_apiResults[apiId] = res;
}

/* 0x81269330 */
__attribute__((noinline)) TelephonyResult TelGeneralLogicActionApiParam::GetApiResult(
	int apiId) const
{
	if (apiId >= 0 && apiId < TEL_API_COUNT)
		return m_apiResults[apiId];
	return TelephonyResult();
}

/* ==================================================================
 * TelGeneralLogicActionEventParam (0x8126933C..0x812693C3)
 * ================================================================== */

/* 0x8126933C */
__attribute__((noinline)) TelGeneralLogicActionEventParam::TelGeneralLogicActionEventParam()
	: m_event(0, -1, -1)
{
}

/* 0x81269364 */
TelGeneralLogicActionEventParam::~TelGeneralLogicActionEventParam()
{
}

/* 0x812693A0 */
__attribute__((noinline)) void TelGeneralLogicActionEventParam::SetEvent(const TelEventInfo &event)
{
	m_event = event;
}

/* 0x812693B2 */
__attribute__((noinline)) void TelGeneralLogicActionEventParam::GetEvent(
	TelEventInfo *outEvent) const
{
	if (outEvent != NULL)
		*outEvent = m_event;
}

/* ==================================================================
 * TelGeneralComFailureCounter (0x812693C4..0x8126958B)
 * ================================================================== */

/* 0x812693C4 */
__attribute__((noinline)) TelGeneralComFailureCounter::TelGeneralComFailureCounter()
	: m_windowUsec(0),
	  m_maxFailures(0),
	  m_windowStartUsec(0),
	  m_thresholdExceeded(false)
{
}

/* 0x812693DC */
__attribute__((noinline)) TelGeneralComFailureCounter::~TelGeneralComFailureCounter()
{
}

/* 0x812693F8 */
__attribute__((noinline)) void TelGeneralComFailureCounter::SetThreshold(int maxFailures, int windowSeconds)
{
	m_maxFailures = static_cast<unsigned int>(maxFailures);
	m_windowUsec = static_cast<SceUInt64>(windowSeconds) * 1000000ULL;
}

/* 0x81269424 */
TelephonyResult TelGeneralComFailureCounter::RecordFailure(int reasonCode)
{
	TelephonyResult res;
	m_failureCodes.push_back(reasonCode);
	SceUInt64 now = static_cast<SceUInt64>(sceKernelGetSystemTimeWide());
	if (m_windowStartUsec != 0 && (now - m_windowStartUsec) <= m_windowUsec) {
		if (m_failureCodes.size() >= m_maxFailures)
			m_thresholdExceeded = true;
	} else {
		m_windowStartUsec = now;
		m_failureCodes.clear();
		m_failureCodes.push_back(reasonCode);
		m_thresholdExceeded = false;
	}
	return res;
}

/* 0x81269546 */
void TelGeneralComFailureCounter::Reset()
{
	m_windowStartUsec = 0;
	m_thresholdExceeded = false;
	m_failureCodes.clear();
}

/* 0x81269568 */
__attribute__((noinline)) int TelGeneralComFailureCounter::GetFailureCodeAt(unsigned int index) const
{
	if (index >= m_failureCodes.size())
		return 0;
	return m_failureCodes[index];
}

/* ==================================================================
 * TelGeneralLpmManager (0x8126958C..0x81269BFF)
 * ================================================================== */

/* 0x8126958C */
TelGeneralLpmManager::TelGeneralLpmManager(TelBbmcAdapterInterface *bbmcAdapter)
	: TelObservable("SceTelGenLpmMgr"),
	  m_bbmcAdapter(bbmcAdapter),
	  m_stateMutex("SceTelGenLpmMgrSt", 0),
	  m_forcedLpm(false),
	  m_currentLpm(true)
{
}

/* 0x812695FC */
TelGeneralLpmManager::~TelGeneralLpmManager()
{
}

/* 0x812696A0 */
__attribute__((noinline)) TelephonyResult TelGeneralLpmManager::SetBbmcLpm(bool enableLpm, bool syncCall)
{
	TelephonyResult res;
	if (syncCall)
		res = m_bbmcAdapter->SetLowPowerModeSync(enableLpm);
	else
		res = m_bbmcAdapter->SetLowPowerModeAsync(enableLpm);

	res.GetCode();
	m_stateMutex.Lock();
	m_currentLpm = enableLpm;
	m_stateMutex.Unlock();
	return res;
}

/* 0x81269740 */
TelephonyResult TelGeneralLpmManager::ApplyWwanEnableChange(bool wwanEnabled)
{
	TelephonyResult res;
	TelAttributeManager *mgr = TelAttributeManager::GetInstance();
	TelAttributeValue wwanAttr(TEL_ATTR_ENABLE_WWAN);
	res = mgr->GetAttribute(&wwanAttr);
	int curWwan = wwanAttr.intValue;
	if (res.GetCode() == 0) {
		bool curBool = (curWwan != 0);
		if (curBool != wwanEnabled) {
			TelAttributeManager *mgr2 = TelAttributeManager::GetInstance();
			TelAttributeValue flightAttr(TEL_ATTR_FLIGHT_MODE);
			res = mgr2->GetAttribute(&flightAttr);
			int flightMode = flightAttr.intValue;
			if (res.GetCode() == 0) {
				bool flightBool = (flightMode != 0);
				m_stateMutex.Lock();
				bool forced = m_forcedLpm;
				m_stateMutex.Unlock();

				bool targetLpm = true;
				if (wwanEnabled && !flightBool && !forced)
					targetLpm = false;

				res = SetBbmcLpm(targetLpm, false);
				res.GetCode();
			}
		}
	}
	return res;
}

/* 0x812698D0 */
TelephonyResult TelGeneralLpmManager::ApplyFlightModeChange(bool flightModeOn)
{
	TelephonyResult res;
	TelAttributeManager *mgr = TelAttributeManager::GetInstance();
	TelAttributeValue wwanAttr(TEL_ATTR_ENABLE_WWAN);
	res = mgr->GetAttribute(&wwanAttr);
	int curWwan = wwanAttr.intValue;
	if (res.GetCode() == 0) {
		bool curBool = (curWwan != 0);
		m_stateMutex.Lock();
		bool forced = m_forcedLpm;
		m_stateMutex.Unlock();

		bool targetLpm = true;
		if (curBool && !flightModeOn && !forced)
			targetLpm = false;

		res = SetBbmcLpm(targetLpm, true);
		res.GetCode();
	}
	return res;
}

/* 0x812699D2 */
TelephonyResult TelGeneralLpmManager::ApplyCurrentAttributes()
{
	TelephonyResult res;
	TelAttributeManager *mgr = TelAttributeManager::GetInstance();
	TelAttributeValue wwanAttr(TEL_ATTR_ENABLE_WWAN);
	res = mgr->GetAttribute(&wwanAttr);
	int curWwan = wwanAttr.intValue;
	if (res.GetCode() != 0)
		return res;

	bool curBool = (curWwan != 0);
	TelAttributeManager *mgr2 = TelAttributeManager::GetInstance();
	TelAttributeValue flightAttr(TEL_ATTR_FLIGHT_MODE);
	res = mgr2->GetAttribute(&flightAttr);
	int flightMode = flightAttr.intValue;
	if (res.GetCode() != 0)
		return res;

	bool flightBool = (flightMode != 0);
	m_stateMutex.Lock();
	bool forced = m_forcedLpm;
	m_stateMutex.Unlock();

	bool targetLpm = true;
	if (curBool && !flightBool && !forced)
		targetLpm = false;

	return SetBbmcLpm(targetLpm, false);
}

/* 0x81269B6A */
__attribute__((noinline)) TelephonyResult TelGeneralLpmManager::SetLowPowerModeImmediate(bool enableLpm)
{
	TelephonyResult res;
	res = SetBbmcLpm(enableLpm, false);
	res.GetCode();
	return res;
}

/* 0x81269BBC */
TelephonyResult TelGeneralLpmManager::SetForcedLpm(bool forced)
{
	TelephonyResult res;
	m_stateMutex.Lock();
	m_forcedLpm = forced;
	m_stateMutex.Unlock();
	return res;
}

/* 0x81269BDC */
__attribute__((noinline)) TelephonyResult TelGeneralLpmManager::GetCurrentLpmState(bool *outIsLpm)
{
	TelephonyResult res;
	m_stateMutex.Lock();
	*outIsLpm = m_currentLpm;
	m_stateMutex.Unlock();
	return res;
}

/* ==================================================================
 * TelGeneralLogicAction (0x81261068..0x81268F93)
 * ================================================================== */

/* 0x81261068 */
TelGeneralLogicAction::TelGeneralLogicAction()
	: TelObservable("SceTelGenLogicActionObsv"),
	  m_netCtl(NULL),
	  m_callbackMutex("SceTelGenLogicMediatorActCb", 0),
	  m_eventCallback(NULL),
	  m_callbackUserData(NULL),
	  m_legacyCallback(NULL),
	  m_legacyUserData(NULL),
	  m_bbmcAdapter(NULL),
	  m_actionCacheMutex("SceTelGenLogicMediatorActMap", 0),
	  m_simInserted(false),
	  m_pinReady(false),
	  m_setupReady(false),
	  m_networkReady(false),
	  m_livespaceReady(false),
	  m_comFwChecked(false),
	  m_deviceInfoReady(false),
	  m_stateMutex("SceTelGenLogicMediatorActSt", 0),
	  m_stateCode(0),
	  m_errorFlags(0),
	  m_lpmManager(NULL),
	  m_dataRoamingDef(0)
{
}

/* 0x8126120A */
TelGeneralLogicAction::~TelGeneralLogicAction()
{
}

/* 0x8126145A */
TelephonyResult TelGeneralLogicAction::Initialize(TelObserver *mediatorObserver,
						  TelBbmcAdapterInterface *bbmcAdapter,
						  TelGeneralLogicNetCtl *netCtl)
{
	m_bbmcAdapter = bbmcAdapter;
	m_netCtl = netCtl;

	void *lpmMem = _ZnwjPN3paf6memory13HeapAllocatorE(
		sizeof(TelGeneralLpmManager), telGetAllocator());
	m_lpmManager = (lpmMem != NULL) ? new (lpmMem) TelGeneralLpmManager(bbmcAdapter) : NULL;
	if (m_lpmManager == NULL)
		return TelephonyResult((int)0x80102801u);

	m_comFailureCounter.Reset();
	m_comFailureCounter.SetThreshold(3, 600);
	m_bbmcAdapter->AddObserver(mediatorObserver);
	TelAttributeManager::GetInstance()->AddObserver(mediatorObserver);
	m_lpmManager->AddObserver(mediatorObserver);

	m_stateMutex.Lock();
	m_actionCache.clear();
	m_stateMutex.Unlock();

	return TelephonyResult();
}

/* 0x81261538 */
TelephonyResult TelGeneralLogicAction::Terminate()
{
	m_stateMutex.Lock();
	m_actionCache.clear();
	m_stateMutex.Unlock();

	if (m_bbmcAdapter != NULL)
		m_bbmcAdapter->RemoveObserver(NULL);
	TelAttributeManager::GetInstance()->RemoveObserver(NULL);
	if (m_lpmManager != NULL) {
		m_lpmManager->RemoveObserver(NULL);
		delete m_lpmManager;
		m_lpmManager = NULL;
	}
	m_supportedPlmns.GetItems().clear();
	return TelephonyResult();
}

/* 0x81261608 */
void TelGeneralLogicAction::DispatchToCallbacks(const TelEventInfo &event)
{
	m_callbackMutex.Lock();
	TelGeneralLegacyEventRecord rec;
	sce_paf_memset(&rec, 0, sizeof(rec));
	rec.category = event.GetCategory();
	rec.eventId = event.GetEventId();
	rec.eventArg = event.GetEventArg();
	rec.eventResult = event.GetEventResult();
	if (m_eventCallback != NULL)
		m_eventCallback(event, m_callbackUserData);
	if (m_legacyCallback != NULL)
		m_legacyCallback(&rec, m_callbackUserData);
	m_callbackMutex.Unlock();
}

/* 0x812616DC */
__attribute__((noinline)) bool
TelGeneralLogicAction::HasMatchingCallEndReason(int callEndType, int reasonCode)
{
	paf::vector<TelCallEndReasonInfo> &list = m_callEndReasonList.GetItems();
	for (paf::vector<TelCallEndReasonInfo>::iterator it = list.begin();
	     it != list.end(); ++it) {
		if (!it->IsValid())
			return false;
	}
	bool matched = false;
	for (paf::vector<TelCallEndReasonInfo>::iterator it = list.begin();
	     it != list.end(); ++it) {
		if (it->Matches(callEndType, reasonCode))
			matched = true;
	}
	return matched;
}

void TelGeneralLogicAction::NotifyMediatorEvent(const TelEventInfo &event)
{
	NotifyObservers(event);
}

/* 0x81261688 */
TelephonyResult TelGeneralLogicAction::SetEventCallback(TelGeneralEventCallback callback,
							void *userData)
{
	m_callbackMutex.Lock();
	m_eventCallback = callback;
	m_callbackUserData = userData;
	m_callbackMutex.Unlock();
	return TelephonyResult();
}

/* 0x812616B2 */
TelephonyResult TelGeneralLogicAction::SetLegacyCallback(TelGeneralLegacyCallback callback,
							 void *userData)
{
	m_callbackMutex.Lock();
	m_legacyCallback = callback;
	m_callbackUserData = userData;
	m_callbackMutex.Unlock();
	return TelephonyResult();
}

/* 0x81261778 */
bool TelGeneralLogicAction::IsLowPowerMode()
{
	bool isLpm = true;
	TelephonyResult res = m_lpmManager->GetCurrentLpmState(&isLpm);
	(void)res;
	return isLpm;
}

/* 0x812617D4 */
int TelGeneralLogicAction::GetStateCode()
{
	m_stateMutex.Lock();
	int code = m_stateCode;
	m_stateMutex.Unlock();
	return code;
}

/* 0x8126184A */
void TelGeneralLogicAction::EnterStateCode(int stateCode)
{
	m_stateMutex.Lock();
	m_stateCode = stateCode;
	m_stateMutex.Unlock();
}

void TelGeneralLogicAction::SetStateCode(int stateCode)
{
	EnterStateCode(stateCode);
}

bool TelGeneralLogicAction::HasAnyError()
{
	m_stateMutex.Lock();
	bool has = (m_errorFlags != 0);
	m_stateMutex.Unlock();
	return has;
}

/* 0x812617F2 */
TelephonyResult TelGeneralLogicAction::GetHighestPriorityError()
{
	m_stateMutex.Lock();
	TelephonyResult res;
	for (unsigned int i = 0; i < 10; ++i) {
		if ((m_errorFlags & kTelErrorPriorityTable[i].mask) != 0) {
			res = TelephonyResult(kTelErrorPriorityTable[i].errCode);
			break;
		}
	}
	m_stateMutex.Unlock();
	return res;
}

/* 0x81261866 */
void TelGeneralLogicAction::HandleUnexpectedTransition()
{
	int apiId = GetCurrentApiId();
	TelephonyResult res((int)0x8010280Bu);
	SetApiResult(apiId, res);
}

/* 0x812618B6 */
TelephonyResult TelGeneralLogicAction::SetBbmcTurnOff(bool forceStop)
{
	int flag = 0;
	TelephonyResult res = readIntAttr(0x20016, &flag);
	if (res.GetCode() != 0)
		flag = 0;

	res = m_bbmcAdapter->TurnOff(flag != 0 || forceStop);
	return res;
}

/* 0x812619E0 */
TelephonyResult TelGeneralLogicAction::LoadImsiAndProfiles()
{
	TelephonyResult res;
	int targetOp = 0;
	res = telGetProductTargetOperator(&targetOp);
	(void)res.GetCode();

	TelephonyPlmn emptyPlmn;
	TelOperatorProfileFactory factory(targetOp, emptyPlmn, 1);
	TelObjectList<TelOperatorProfile> profiles;
	res = factory.LoadProfiles(&profiles.GetItems());
	if (res.GetCode() == 0 && profiles.GetItems().size() != 0) {
		if (!profiles.GetItems()[0].GetCallEndReasons().empty()) {
			m_callEndReasonList.GetItems() = profiles.GetItems()[0].GetCallEndReasons();
		}
	}

	m_pendingEvents.clear();
	int thresholdMode = 0;
	res = readIntAttr(0x60001, &thresholdMode);
	if (res.GetCode() != 0)
		thresholdMode = 0;

	TelAntennaThresholdInfoFactory thresholdFactory;
	TelAntennaThresholdInfo thresholdInfo;
	res = thresholdFactory.Create(thresholdMode, &thresholdInfo);
	if (res.GetCode() == 0) {
		thresholdInfo.GetThresholds(&m_pendingEvents);
	} else {
		res.SetCode(0);
	}
	return res;
}

/* 0x81261CC6 */
__attribute__((noinline)) TelephonyResult TelGeneralLogicAction::ApplyNetworkSelection()
{
	TelephonyResult res;
	int tries = 3;
	while (tries > 0) {
		res = m_bbmcAdapter->SetRoamingControlBit(true);
		if (res.GetCode() == 0)
			break;
		--tries;
	}
	if (tries <= 0) {
		SetErrorFlag(TEL_ERR_BIT_SIM_UNUSABLE);
		TelEventInfo ev1(TEL_EV_INTERNAL_UNBLOCK_SIM_LOCK, -1, -1);
		ev1.SetEventArg(3);
		NotifyMediatorEvent(ev1);
		TelEventInfo ev2(TEL_EV_INTERNAL_CAN_NOT_USE_SIM, -1, -1);
		NotifyMediatorEvent(ev2);
		return res;
	}
	res = m_bbmcAdapter->SetPacketControlBit(true);
	if (m_deviceInfoReady)
		m_bbmcAdapter->FetchDeviceInformation();
	return res;
}

/* 0x81261E08 */
TelephonyResult TelGeneralLogicAction::ApplyDataRoamingControl(bool allowRoaming)
{
	TelephonyResult res;
	res = m_bbmcAdapter->SetRoamingControlBit(allowRoaming);
	if (res.GetCode() == 0) {
		TelAttributeManager *mgr = TelAttributeManager::GetInstance();
		int curVal = 0;
		{
			TelAttributeValue attr(0x2000B);
			res = mgr->GetAttribute(&attr);
			curVal = attr.intValue;
		}
		if (res.GetCode() == 0 && (curVal == 1) != allowRoaming) {
			bool newVal = allowRoaming;
			TelAttributeManager *mgr2 = TelAttributeManager::GetInstance();
			{
				TelAttributeValue attr(0x2000B);
				attr.SetInt(newVal ? 1 : 0);
				res = mgr2->SetAttribute(attr);
			}
			res.GetCode();
		}
	}
	return res;
}

/* 0x81261FDA */
TelephonyResult TelGeneralLogicAction::SaveApnToRegistry(
	const TelephonyOperator &apnCredentials, int billingPlan, bool writeBillingPlan)
{
	sceKernelPowerLock(0);
	TelephonyResult res = writeStringAttr(0x20004, apnCredentials.GetName());
	if (res.GetCode() == 0)
		res = writeStringAttr(0x20005, apnCredentials.GetUserId());
	if (res.GetCode() == 0)
		res = writeStringAttr(0x20006, apnCredentials.GetPassword());
	if (res.GetCode() == 0 && writeBillingPlan)
		res = writeIntAttr(0x20015, billingPlan);
	if (res.GetCode() == 0)
		res = writeIntAttr(0x20007, 1);
	sceKernelPowerUnlock(0);
	return res;
}

/* 0x81262508 */
TelephonyResult TelGeneralLogicAction::HandlePlmnModeBitChange(const int *modeBit)
{
	TelephonyResult res = m_netCtl->SetSimActivationState(modeBit);
	if (*modeBit == 1) {
		TelAttributeValue attr(0x2000A);
		attr.SetBool(true);
		res = TelAttributeManager::GetInstance()->SetAttribute(attr);
	}
	TelEventInfo ev(TEL_EV_BBMC_PLMN_MODE_BIT, -1, -1);
	ev.SetEventArg((*modeBit == 0) ? 1 : 0);
	DispatchToCallbacks(ev);
	return res;
}

/* 0x81262508 */
void TelGeneralLogicAction::NotifyConditionError()
{
	TelephonyResult err = GetHighestPriorityError();
	TelEventInfo ev(TEL_EV_NOTIFY_CONDITION_ERROR, -1, -1);
	ev.SetEventArg(err.GetCode());
	DispatchToCallbacks(ev);
}

/* 0x81263540 */
void TelGeneralLogicAction::CheckAndNotifyComFirmwareUpdate()
{
	TelephonyResult res;
	res = telLoadSupportedOperatorPlmns(&m_supportedPlmns.GetItems());
	(void)res.GetCode();
	if (!m_comFwChecked) {
		paf::thread::RMutex::main_thread_mutex.Lock();
		paf::Plugin *plugin = paf::Plugin::Find("livearea_plugin");
		paf::thread::RMutex::main_thread_mutex.Unlock();
		if (plugin != NULL) {
			TelEventInfo ev(TEL_EV_INTERNAL_LIVESPACE_READY, -1, -1);
			NotifyMediatorEvent(ev);
		}
	}
}

/* 0x812635E4 */
void TelGeneralLogicAction::HandleBbmcComBootNg()
{
	TelEventInfo ev(0, -1, -1);
	GetEvent(&ev);
	int errCode = ev.GetEventArg();

	if (errCode >= (int)0x80102838u && errCode <= (int)0x8010283Au) {
		SetErrorFlag(TEL_ERR_BIT_COM_BOOT_TEMP);
		TelEventInfo simErr(TEL_EV_INTERNAL_SIM_LOCK_ERROR, -1, -1);
		simErr.SetEventArg(errCode);
		NotifyMediatorEvent(simErr);
	} else {
		SetErrorFlag(TEL_ERR_BIT_COM_BOOT_OTHER);
	}

	TelEventInfo notify(1031, -1, -1);
	notify.SetEventArg(errCode);
	DispatchToCallbacks(notify);
}

/* 0x81263768 */
void TelGeneralLogicAction::HandleBbmcComFailure()
{
	TelEventInfo ev(0, -1, -1);
	GetEvent(&ev);
	SetErrorFlag(TEL_ERR_BIT_COM_FAILURE);

	TelEventInfo notify(TEL_EV_BBMC_COM_FAILURE, -1, -1);
	notify.SetEventArg(ev.GetEventArg());
	DispatchToCallbacks(notify);

	m_bbmcAdapter->TurnOff(false);
	TelEventInfo offEv(TEL_EV_INTERNAL_TURN_OFF_SOFT, -1, -1);
	NotifyMediatorEvent(offEv);

	m_comFailureCounter.RecordFailure(ev.GetEventArg());
	if (m_comFailureCounter.IsThresholdExceeded()) {
		int firstCode = m_comFailureCounter.GetFailureCodeAt(0);
		TelEventInfo failEv(TEL_EV_MEDIATOR_COM_FAILURE, firstCode, -1);
		NotifyMediatorEvent(failEv);
	} else {
		TelEventInfo retryEv(TEL_EV_INTERNAL_RE_TURN_ON, -1, -1);
		NotifyMediatorEvent(retryEv);
	}
}

/* 0x81263924 */
void TelGeneralLogicAction::HandleBbmcForwardEvent()
{
	TelEventInfo ev(0, -1, -1);
	GetEvent(&ev);
	TelEventInfo out(ev.GetEventId(), -1, -1);
	out.SetEventArg(ev.GetEventArg());
	DispatchToCallbacks(out);

	TelEventInfo doneEv(829, -1, -1);
	NotifyMediatorEvent(doneEv);
}

/* 0x812623DC */
TelephonyResult TelGeneralLogicAction::ApplyOperatorDefaultApn(TelephonyOperator *apnCredentials)
{
	TelephonyResult res;
	TelApnInfoList apnList;
	TelApnInfoListUtil listUtil;
	res = listUtil.LoadForPlmn(m_imsiPlmn, &apnList);
	if (res.GetCode() == 0 && !apnList.GetEntries().empty() &&
	    apnList.GetEntries()[0].IsAutoSelectable()) {
		const TelOperatorApnInfo &entry = apnList.GetEntries()[0];
		entry.GetApnCredentials(apnCredentials);
		TelOperatorApnInfo opApn(*apnCredentials);
		res = SaveApnToRegistry(opApn, 0, true);
	}
	return res;
}

/* 0x8126268E */
void TelGeneralLogicAction::HandleBbmcSetupReady()
{
	TelephonyResult res;
	m_netCtl->Initialize();

	paf::string newImsi;
	TelMccMncUtil plmnUtil;
	TelImeiInfo imsiInfo;
	res = m_bbmcAdapter->GetImsi(&imsiInfo);

	if (res.GetCode() == 0) {
		paf::string imsiStr;
		imsiInfo.GetImei(&imsiStr);
		TelMccMncUtil resolveUtil;
		res = resolveUtil.ResolveFromImsi(&m_imsiPlmn, imsiStr);
		if (res.GetCode() != 0) {
			res = m_bbmcAdapter->GetHomePlmn(&m_imsiPlmn);
			if (res.GetCode() != 0) {
				SetErrorFlag(TEL_ERR_BIT_SIM_UNUSABLE);
				TelEventInfo errEv(805, -1, -1);
				errEv.SetEventArg(3);
				NotifyMediatorEvent(errEv);
				TelEventInfo notifyEv(814, -1, -1);
				NotifyMediatorEvent(notifyEv);
				return;
			}
			TelMccMncUtil numUtil;
			numUtil.ResolveFromNumeric(&m_imsiPlmn,
						   m_imsiPlmn.GetMcc(),
						   m_imsiPlmn.GetMnc());
		} else if (m_netCtl->IsSimCardMatchOperator(m_imsiPlmn)) {
			int one = 1;
			HandlePlmnModeBitChange(&one);
		}
		newImsi = imsiStr;
	} else {
		paf::string iccidStr;
		res = m_bbmcAdapter->GetIccid(&iccidStr);
		if (res.GetCode() != 0) {
			SetErrorFlag(TEL_ERR_BIT_SIM_UNUSABLE);
			TelEventInfo errEv(805, -1, -1);
			errEv.SetEventArg(3);
			NotifyMediatorEvent(errEv);
			TelEventInfo notifyEv(814, -1, -1);
			NotifyMediatorEvent(notifyEv);
			return;
		}
		res = m_bbmcAdapter->GetHomePlmn(&m_imsiPlmn);
		if (res.GetCode() != 0) {
			SetErrorFlag(TEL_ERR_BIT_SIM_UNUSABLE);
			TelEventInfo errEv(805, -1, -1);
			errEv.SetEventArg(3);
			NotifyMediatorEvent(errEv);
			TelEventInfo notifyEv(814, -1, -1);
			NotifyMediatorEvent(notifyEv);
			return;
		}
		TelMccMncUtil numUtil;
		numUtil.ResolveFromNumeric(&m_imsiPlmn,
					   m_imsiPlmn.GetMcc(),
					   m_imsiPlmn.GetMnc());
		newImsi = iccidStr;
	}

	TelephonyOperator apnCredentials;
	paf::string oldImsi;
	readStringAttr(0x20014, &oldImsi);

	if (oldImsi != newImsi) {
		TelOperatorApnInfo emptyApn;
		TelephonyOperator emptyCreds;
		emptyApn.GetApnCredentials(&emptyCreds);
		SaveApnToRegistry(emptyCreds, 0, false);
		ApplyOperatorDefaultApn(&apnCredentials);
		m_bbmcAdapter->SetApnCredentials(apnCredentials);
		writeIntAttr(0x2000A, 0);
		ApplyDataRoamingControl(false);
		writeStringAttr(0x20014, newImsi);
		res = m_netCtl->UpdateRoamingOverride();
		if (res.GetCode() != 0) {
			TelEventInfo ev(821, -1, -1);
			NotifyMediatorEvent(ev);
		}
	} else {
		int savedFlag = 0;
		res = readIntAttr(0x20007, &savedFlag);
		if (res.GetCode() == 0 && savedFlag == 1) {
			m_bbmcAdapter->SetApnCredentials(apnCredentials);
		} else {
			ApplyOperatorDefaultApn(&apnCredentials);
			m_bbmcAdapter->SetApnCredentials(apnCredentials);
		}
		int roamDef = 0;
		res = readIntAttr(0x2000B, &roamDef);
		ApplyDataRoamingControl(roamDef != 0);
	}

	res = m_lpmManager->ApplyCurrentAttributes();
	if (res.GetCode() != 0) {
		SetErrorFlag(0x400u);
		TelEventInfo errEv(824, -1, -1);
		errEv.SetEventArg(res.GetCode());
		NotifyMediatorEvent(errEv);
		return;
	}

	TelEventInfo doneEv(1072, -1, -1);
	DispatchToCallbacks(doneEv);
}

/* 0x81263B86 */
void TelGeneralLogicAction::HandleBbmcComDownAtSuspend()
{
	SetErrorFlag(TEL_ERR_BIT_COM_FAILURE);
}

/* 0x81263BE0 */
void TelGeneralLogicAction::HandleBbmcStatusUpdate()
{
	TelEventInfo ev(0, -1, -1);
	GetEvent(&ev);
	DispatchToCallbacks(ev);
}

/* 0x81263C8C */
void TelGeneralLogicAction::HandleBbmcSimEnabled()
{
	TelEventInfo ev(0, -1, -1);
	GetEvent(&ev);
	DispatchToCallbacks(ev);

	int state = ev.GetEventArg();
	TelEventInfo notify(TEL_EV_INTERNAL_DEACTIVATE_TEL_REG, -1, -1);
	TelephonyResult res = m_bbmcAdapter->CheckSimCondition();
	notify.SetEventArg(res.GetCode());
	NotifyMediatorEvent(notify);

	if (res.GetCode() == 0) {
		state = 1;
	} else if (res.GetCode() == (int)0x8010283Au) {
		state = 3;
		SetErrorFlag(TEL_ERR_BIT_SIM_UNUSABLE);
		TelEventInfo unusableEv(TEL_EV_INTERNAL_CAN_NOT_USE_SIM, -1, -1);
		NotifyMediatorEvent(unusableEv);
	} else if (res.GetCode() == (int)0x8010282Bu) {
		state = 3;
	}

	TelEventInfo doneEv(TEL_EV_INTERNAL_UNBLOCK_SIM_LOCK, -1, -1);
	doneEv.SetEventArg(state);
	NotifyMediatorEvent(doneEv);
}

/* 0x81263E5C */
void TelGeneralLogicAction::HandleBbmcSimDisabled()
{
	SetErrorFlag(TEL_ERR_BIT_SIM_DISABLED);
	TelEventInfo ev(0, -1, -1);
	GetEvent(&ev);
	DispatchToCallbacks(ev);

	TelEventInfo notify(790, -1, -1);
	TelephonyResult res = m_bbmcAdapter->CheckSimCondition();
	notify.SetEventArg(res.GetCode());
	NotifyMediatorEvent(notify);

	TelEventInfo doneEv(TEL_EV_INTERNAL_UNBLOCK_SIM_LOCK, -1, -1);
	doneEv.SetEventArg(2);
	NotifyMediatorEvent(doneEv);
}

void TelGeneralLogicAction::HandleBbmcSimDisabledAndDeactivate()
{
	HandleBbmcSimDisabled();
}

/* 0x81263FCC */
void TelGeneralLogicAction::HandleBbmcPinStatusReady()
{
	TelEventInfo ev(0, -1, -1);
	GetEvent(&ev);
	TelephonyResult res = m_bbmcAdapter->StartNetworkScan();
	if (res.GetCode() != 0) {
		TelEventInfo failEv(TEL_EV_BBMC_NET_SCAN_FAILED, -1, -1);
		failEv.SetEventArg(res.GetCode());
		NotifyMediatorEvent(failEv);
	} else {
		TelEventInfo okEv(TEL_EV_INTERNAL_POWER_TICK_START, -1, -1);
		NotifyMediatorEvent(okEv);
	}
}

/* 0x812640A2 */
void TelGeneralLogicAction::HandleBbmcPinNotRequired()
{
	bool restricted = false;
	if (m_netCtl != NULL &&
	    m_netCtl->IsOperatorRestrictedApn(m_supportedPlmns.GetItems(), &restricted).GetCode() == 0 &&
	    restricted) {
		TelEventInfo ev(TEL_EV_INTERNAL_VERIFY_PIN, -1, -1);
		NotifyMediatorEvent(ev);
	}
}

/* 0x81264132 */
void TelGeneralLogicAction::HandleBbmcPinRequired()
{
	TelEventInfo ev(0, -1, -1);
	GetEvent(&ev);
	int pinState = ev.GetEventArg();
	bool matched = false;
	if (m_netCtl != NULL &&
	    m_netCtl->IsApnMatchOperator(m_supportedPlmns.GetItems(), &matched).GetCode() == 0 &&
	    matched) {
		TelEventInfo out(TEL_EV_INTERNAL_SIM_LOCK_ERROR, ev.GetEventArg(), ev.GetEventResult());
		NotifyMediatorEvent(out);
	}
	(void)pinState;
}

/* 0x81264202 */
void TelGeneralLogicAction::HandleBbmcPinPermanentlyBlocked()
{
	SetErrorFlag(TEL_ERR_BIT_HIGH_TEMP);
	shellUsageCounterAdd(17, 1u, 0);
	TelEventInfo notify(1084, -1, -1);
	notify.SetEventArg(1);
	DispatchToCallbacks(notify);
}

/* 0x812642EC */
void TelGeneralLogicAction::HandleBbmcSimBlockedNormalOperation()
{
	ClearErrorFlag(TEL_ERR_BIT_HIGH_TEMP);
	if (!HasAnyError()) {
		TelEventInfo exitEv(TEL_EV_INTERNAL_EXIT_FROM_ERROR, -1, -1);
		NotifyMediatorEvent(exitEv);
	}
	if (m_lpmManager != NULL)
		m_lpmManager->ApplyCurrentAttributes();
	TelEventInfo notify(1084, -1, -1);
	notify.SetEventArg(0);
	DispatchToCallbacks(notify);
}

/* 0x81264422 */
void TelGeneralLogicAction::HandleBbmcEnterLowBatt()
{
	SetErrorFlag(TEL_ERR_BIT_LOW_BATTERY);
}

/* 0x81264488 */
void TelGeneralLogicAction::HandleBbmcFallDownLowTemp()
{
	ClearErrorFlag(TEL_ERR_BIT_LOW_BATTERY);
	if (!HasAnyError()) {
		TelEventInfo exitEv(TEL_EV_INTERNAL_EXIT_FROM_ERROR, -1, -1);
		NotifyMediatorEvent(exitEv);
	}
	if (m_lpmManager != NULL)
		m_lpmManager->ApplyCurrentAttributes();
}

void TelGeneralLogicAction::HandleEnterLowBattSilent()
{
	SetErrorFlag(TEL_ERR_BIT_LOW_BATTERY);
}

/* 0x81264544 */
void TelGeneralLogicAction::HandleMediatorInternalShutdown()
{
	SetBbmcTurnOff(true);
}

/* 0x81264640 */
void TelGeneralLogicAction::HandleBbmcSimPermanentlyBlocked()
{
	SetErrorFlag(TEL_ERR_BIT_SIM_BLOCKED);
	TelEventInfo ev(TEL_EV_INTERNAL_UNBLOCK_SIM_LOCK, -1, -1);
	ev.SetEventArg(4);
	NotifyMediatorEvent(ev);
}

/* 0x812646D8 */
void TelGeneralLogicAction::HandleBbmcPacketCallEndReasonUpdate()
{
	if (!m_comFwChecked) {
		bool matches = false;
		if (m_bbmcAdapter->CheckComVersion(&matches).GetCode() == 0) {
			m_comFwChecked = true;
			if (!matches) {
				TelEventInfo ev(TEL_EV_COM_FW_UPDATE_NOTICE, -1, -1);
				NotifyMediatorEvent(ev);
			}
		}
	}
}

/* 0x81264770 */
void TelGeneralLogicAction::HandleMediatorInternalSimLockError()
{
	paf::string apn, user, pass;
	readStringAttr(0x20004, &apn);
	readStringAttr(0x20005, &user);
	readStringAttr(0x20006, &pass);
	TelephonyOperator op;
	op.SetCredentials(apn, user, pass);
	TelephonyResult res = m_bbmcAdapter->SetApnCredentials(op);
	if (res.GetCode() != 0) {
		SetErrorFlag(TEL_ERR_BIT_BBMC);
		TelEventInfo ev(TEL_EV_INTERNAL_BBMC_ERROR, -1, -1);
		ev.SetEventArg(res.GetCode());
		NotifyMediatorEvent(ev);
	}
}

/* 0x81264AD2 */
void TelGeneralLogicAction::HandleMediatorInternalResume()
{
	TelEventInfo ev(0, -1, -1);
	GetEvent(&ev);
	if (ev.GetEventArg() == 2) {
		SceNetInternal_7493FB0C(0, 0);
		if (m_lpmManager != NULL) {
			m_lpmManager->SetLowPowerModeImmediate(true);
			HandleMediatorInternalSimLockError();
			m_lpmManager->ApplyCurrentAttributes();
		}
	}
}

/* 0x81264B74 */
void TelGeneralLogicAction::HandleMediatorInternalVerifyPin()
{
	TelephonyResult res = m_bbmcAdapter->VerifyPin(internalVerifyPin);
	if (res.GetCode() != 0) {
		TelEventInfo ev(1041, -1, -1);
		ev.SetEventArg(res.GetCode());
		DispatchToCallbacks(ev);
	} else {
		TelEventInfo ev(TEL_EV_BBMC_PIN_PERM_BLOCKED, -1, -1);
		ev.SetEventArg(0);
		DispatchToCallbacks(ev);
		TelEventInfo doneEv(829, -1, -1);
		NotifyMediatorEvent(doneEv);
	}
	SetApiResult(TEL_API_INTERNAL_VERIFY_PIN, res);
}

/* 0x81264F32 */
void TelGeneralLogicAction::HandleMediatorInternalChangePinCode()
{
	TelephonyResult res;
	const paf::vector<TelPinCode> &pins = internalChangePins.GetItems();
	if (pins.size() >= 2) {
		res = m_bbmcAdapter->ChangePin(pins[0], pins[1]);
		if (res.GetCode() != 0) {
			TelEventInfo ev(TEL_EV_BBMC_CHANGE_PIN_FAILED, -1, -1);
			ev.SetEventArg(res.GetCode());
			NotifyMediatorEvent(ev);
		} else {
			TelEventInfo ev(TEL_EV_BBMC_CHANGE_PIN_FIN, -1, -1);
			ev.SetEventArg(0);
			NotifyMediatorEvent(ev);
		}
	}
	SetApiResult(TEL_API_INTERNAL_CHANGE_PIN_CODE, res);
}

/* 0x8126508E */
void TelGeneralLogicAction::HandleMediatorInternalSetApnInfo()
{
	TelephonyResult res;
	TelephonyOperator apn = internalApnCredentials;
	bool save = internalApnSaveFlag;

	res = m_bbmcAdapter->SetApnCredentials(apn);
	if (res.GetCode() == 0 && save) {
		sceKernelPowerLock(0);
		paf::string apnStr = apn.GetName();
		paf::string userStr = apn.GetUserId();
		paf::string passStr = apn.GetPassword();

		TelAttributeManager *mgr = TelAttributeManager::GetInstance();
		{
			TelAttributeValue attr(0x20004);
			attr.SetString(apnStr);
			res = mgr->SetAttribute(attr);
		}
		if (res.GetCode() == 0) {
			mgr = TelAttributeManager::GetInstance();
			TelAttributeValue attr(0x20005);
			attr.SetString(userStr);
			res = mgr->SetAttribute(attr);
		}
		if (res.GetCode() == 0) {
			mgr = TelAttributeManager::GetInstance();
			TelAttributeValue attr(0x20006);
			attr.SetString(passStr);
			res = mgr->SetAttribute(attr);
		}
		if (res.GetCode() == 0) {
			mgr = TelAttributeManager::GetInstance();
			TelAttributeValue attr(0x20007);
			attr.SetInt(1);
			res = mgr->SetAttribute(attr);
		}
		sceKernelPowerUnlock(0);
	}

	if (res.GetCode() != 0) {
		TelEventInfo ev(TEL_EV_BBMC_NET_PROFILE_FAILED, -1, -1);
		ev.SetEventArg(res.GetCode());
		NotifyMediatorEvent(ev);
	} else {
		TelEventInfo ev(TEL_EV_BBMC_NET_PROFILE_FIN, -1, -1);
		NotifyMediatorEvent(ev);
	}
	apnCredentials = apn;
	saveApnToRegistry = save;
	SetApiResult(TEL_API_INTERNAL_SET_APN_INFO, res);
}

/* 0x81266650 */
void TelGeneralLogicAction::HandleMediatorInternalEnableWwan()
{
	TelephonyResult res;
	TelEventInfo ev(0, -1, -1);
	GetEvent(&ev);
	bool enable = (ev.GetEventArg() != 0);
	res = m_lpmManager->ApplyWwanEnableChange(enable);
	if (res.GetCode() != 0) {
		TelEventInfo errEv(1055, -1, -1);
		errEv.SetEventArg(res.GetCode());
		DispatchToCallbacks(errEv);
	} else {
		TelAttributeManager *mgr = TelAttributeManager::GetInstance();
		{
			TelAttributeValue attr(0x30002);
			attr.SetInt(enable ? 1 : 0);
			res = mgr->SetAttribute(attr);
		}
		if (res.GetCode() != 0) {
			TelEventInfo errEv(1055, -1, -1);
			errEv.SetEventArg(res.GetCode());
			DispatchToCallbacks(errEv);
		} else {
			TelEventInfo okEv(1054, -1, -1);
			okEv.SetEventArg(enable ? 1 : 0);
			DispatchToCallbacks(okEv);
		}
	}
}

/* 0x81266B5C */
void TelGeneralLogicAction::ActionGetGeneralLogicState()
{
	int code = GetStateCode();
	TelephonyResult res;
	(void)code;
	SetApiResult(TEL_API_GET_STATE, res);
}

/* 0x81266BB0 */
void TelGeneralLogicAction::ActionSetFlightMode()
{
	TelephonyResult res;
	bool flightOn = (flightModeInput != 0);
	res = m_lpmManager->ApplyFlightModeChange(flightOn);
	if (res.GetCode() == 0) {
		TelEventInfo ev(1052, -1, -1);
		ev.SetEventArg(flightOn ? 1 : 0);
		DispatchToCallbacks(ev);
	} else {
		TelEventInfo ev(1053, -1, -1);
		ev.SetEventArg(res.GetCode());
		DispatchToCallbacks(ev);
	}
	SetApiResult(TEL_API_SET_FLIGHT_MODE, res);
}

/* 0x81266D14 */
void TelGeneralLogicAction::ActionGetFlightMode()
{
	SetApiResult(TEL_API_GET_FLIGHT_MODE, TelephonyResult());
}

/* 0x81266D50 */
void TelGeneralLogicAction::ActionGetPhoneNumber()
{
	TelPhoneNumber local;
	local = phoneNumber;
	TelephonyResult res = m_bbmcAdapter->GetPhoneNumber(&local);
	phoneNumber = local;
	SetApiResult(TEL_API_GET_PHONE_NUMBER, res);
}

/* 0x81266E20 */
void TelGeneralLogicAction::ActionGetIccid()
{
	TelephonyResult res = m_bbmcAdapter->GetIccid(&iccid);
	SetApiResult(TEL_API_GET_ICCID, res);
}

/* 0x81267044 */
void TelGeneralLogicAction::ActionGetPinProtection()
{
	TelephonyResult res = m_bbmcAdapter->GetPinEnabled(&pinProtectionOutput);
	SetApiResult(TEL_API_GET_PIN_PROTECTION, res);
}

/* 0x812670AA */
void TelGeneralLogicAction::ActionGetPinStatus()
{
	TelephonyResult res = m_bbmcAdapter->GetPinStatus(&pinStatusOutput);
	SetApiResult(TEL_API_GET_PIN_STATUS, res);
}

/* 0x8126710C */
void TelGeneralLogicAction::ActionGetPinRemain()
{
	SceUInt16 retries = 0;
	TelephonyResult res = m_bbmcAdapter->GetPinRetryCount(&retries);
	pinRemainOutput = static_cast<int>(retries);
	SetApiResult(TEL_API_GET_PIN_REMAIN, res);
}

/* 0x81267206 */
void TelGeneralLogicAction::ActionGetSignalLevel()
{
	TelephonyResult res;
	TelAntennaLevelThreshold local;
	local = signalLevel;
	res = m_bbmcAdapter->GetSignalLevel(&local);
	signalLevel = local;
	SetApiResult(TEL_API_GET_SIGNAL_LEVEL, res);
}

/* 0x8126727E */
void TelGeneralLogicAction::ActionGetNetworkInfo()
{
	TelNetworkInfo local;
	local = networkInfo;
	TelephonyResult res = m_bbmcAdapter->GetNetworkInfo(&local);
	networkInfo = local;
	SetApiResult(TEL_API_GET_NETWORK_INFO, res);
}

/* 0x8126735E */
void TelGeneralLogicAction::ActionGetRoamingInfo()
{
	TelephonyResult res = m_bbmcAdapter->GetRoamingInfo(&roamingInfo);
	SetApiResult(TEL_API_GET_ROAMING_INFO, res);
}

/* 0x8126753C */
void TelGeneralLogicAction::ActionGetMccMncOfImsi()
{
	TelephonyPlmn local;
	local = imsiPlmn;
	local = m_imsiPlmn;
	imsiPlmn = local;
	SetApiResult(TEL_API_GET_MCC_MNC_OF_IMSI, TelephonyResult());
}

/* 0x812673D6 */
void TelGeneralLogicAction::ActionGetMccMncOfNetwork()
{
	TelephonyPlmn local;
	local = networkPlmn;
	TelephonyResult res = m_bbmcAdapter->GetServingPlmn(&local);
	networkPlmn = local;
	SetApiResult(TEL_API_GET_MCC_MNC_OF_NETWORK, res);
}

/* 0x81268948 */
void TelGeneralLogicAction::ActionCheckSimCondition()
{
	SetApiResult(TEL_API_SET_DATA_ROAMING_PERMISSION, TelephonyResult());
}

/* 0x81268AA8 */
void TelGeneralLogicAction::ActionGetConditionError()
{
	conditionError = GetHighestPriorityError();
	SetApiResult(TEL_API_GET_CONDITION_ERROR, TelephonyResult());
}

/* 0x81268BE8 */
void TelGeneralLogicAction::ActionGetSimLockDeactivateRemain()
{
	TelephonyResult res = m_bbmcAdapter->GetControlKeyVerifyRetries(&simLockDeactivateRemain);
	SetApiResult(TEL_API_GET_SIM_LOCK_DEACTIVATE_REMAIN, res);
}

/* 0x81268C4C */
void TelGeneralLogicAction::ActionGetSimLockUnblockRemain()
{
	TelephonyResult res = m_bbmcAdapter->GetControlKeyUnblockRetries(&simLockUnblockRemain);
	SetApiResult(TEL_API_GET_SIM_LOCK_UNBLOCK_REMAIN, res);
}

/* 0x81268F2C */
void TelGeneralLogicAction::ForceLpmMode()
{
	if (m_lpmManager != NULL)
		m_lpmManager->SetLowPowerModeImmediate(true);
}

/* 0x81268EDC */
bool TelGeneralLogicAction::IsSimPermanentlyBlockedNow()
{
	return false;
}

/* Remaining handlers — faithful IDA implementations */
/* 0x81263924 */
void TelGeneralLogicAction::HandleBbmcPukRequired()
{
	TelephonyResult res;
	TelEventInfo ev(0, -1, -1);
	GetEvent(&ev);
	TelEventInfo outEv(ev.GetEventId(), ev.GetEventArg(), -1);
	DispatchToCallbacks(outEv);
	TelEventInfo doneEv(829, -1, -1);
	NotifyMediatorEvent(doneEv);
}

/* 0x81266ABC */
void TelGeneralLogicAction::HandleBbmcSimLockInfo()
{
	TelEventInfo ev(0, -1, -1);
	GetEvent(&ev);
	DispatchToCallbacks(ev);
}
/* 0x81264588 */
void TelGeneralLogicAction::HandleBbmcPlmnModeBit()
{
	TelEventInfo ev(0, -1, -1);
	GetEvent(&ev);
	if (m_netCtl->IsSimCardMatchOperator(m_imsiPlmn)) {
		int modeBit = ev.GetEventArg();
		HandlePlmnModeBitChange(&modeBit);
	}
}
void TelGeneralLogicAction::HandleAttributeError() { SetErrorFlag(TEL_ERR_BIT_ATTRIBUTE); }
/* 0x812665A4 */
void TelGeneralLogicAction::HandleMediatorInternalReTurnOn()
{
	TelephonyResult res;
	m_stateMutex.Lock();
	m_errorFlags &= ~1u;
	bool forced = (m_errorFlags != 0);
	m_lpmManager->SetForcedLpm(forced);
	m_stateMutex.Unlock();
	if (!forced) {
		TelEventInfo ev(811, -1, -1);
		NotifyMediatorEvent(ev);
	}
	SetBbmcTurnOff(true);
}
void TelGeneralLogicAction::HandleMediatorInternalDeactivateTelReg() {}
/* 0x81263FCC */
void TelGeneralLogicAction::HandleMediatorInternalStartNetworkScan()
{
	TelephonyResult res;
	TelEventInfo ev(0, -1, -1);
	GetEvent(&ev);
	res = m_bbmcAdapter->StartNetworkScan();
	if (res.GetCode() != 0) {
		TelEventInfo errEv(1064, -1, -1);
		errEv.SetEventArg(res.GetCode());
		NotifyMediatorEvent(errEv);
	} else {
		TelEventInfo okEv(819, -1, -1);
		NotifyMediatorEvent(okEv);
	}
}

/* 0x81264D1A */
void TelGeneralLogicAction::HandleMediatorInternalUnblockPin()
{
	TelUnblockPinInfo info(internalUnblockPin.GetPuk().GetCode(),
			       internalUnblockPin.GetNewPin().GetCode());
	TelephonyResult res = m_bbmcAdapter->UnblockPin(info.GetPuk(), info.GetNewPin());
	if (res.GetCode() != 0) {
		TelEventInfo ev(1040, -1, -1);
		ev.SetEventArg(res.GetCode());
		DispatchToCallbacks(ev);
	}
	SetApiResult(TEL_API_INTERNAL_UNBLOCK_PIN, res);
}

/* 0x81264E3C */
void TelGeneralLogicAction::HandleMediatorInternalSetPinProtection()
{
	bool enable = internalProtectionEnable;
	TelPinCode pin(internalProtectionPin.GetCode());
	TelephonyResult res = m_bbmcAdapter->SetPinEnabled(&enable, pin);
	if (res.GetCode() != 0) {
		TelEventInfo ev(1059, -1, -1);
		ev.SetEventArg(res.GetCode());
		NotifyMediatorEvent(ev);
	} else {
		TelEventInfo ev(1058, -1, -1);
		ev.SetEventArg(0);
		NotifyMediatorEvent(ev);
	}
	SetApiResult(TEL_API_INTERNAL_SET_PIN_PROTECTION, res);
}

/* 0x8126562C */
void TelGeneralLogicAction::HandleMediatorInternalSetApnInfoWithBillingPlan()
{
	TelephonyResult res;
	TelOperatorApnInfo apn = internalBillingApn;
	bool save = internalBillingSaveFlag;

	res = m_bbmcAdapter->SetApnCredentials(apn);
	if (res.GetCode() == 0 && save) {
		sceKernelPowerLock(0);
		paf::string apnStr = apn.GetName();
		paf::string userStr = apn.GetUserId();
		paf::string passStr = apn.GetPassword();
		int billingPlan = apn.GetBillingPlan();

		TelAttributeManager *mgr = TelAttributeManager::GetInstance();
		{
			TelAttributeValue attr(0x20004);
			attr.SetString(apnStr);
			res = mgr->SetAttribute(attr);
		}
		if (res.GetCode() == 0) {
			mgr = TelAttributeManager::GetInstance();
			TelAttributeValue attr(0x20005);
			attr.SetString(userStr);
			res = mgr->SetAttribute(attr);
		}
		if (res.GetCode() == 0) {
			mgr = TelAttributeManager::GetInstance();
			TelAttributeValue attr(0x20006);
			attr.SetString(passStr);
			res = mgr->SetAttribute(attr);
		}
		if (res.GetCode() == 0 && billingPlan != 0) {
			mgr = TelAttributeManager::GetInstance();
			TelAttributeValue attr(0x20015);
			attr.SetInt(billingPlan);
			res = mgr->SetAttribute(attr);
		}
		if (res.GetCode() == 0) {
			mgr = TelAttributeManager::GetInstance();
			TelAttributeValue attr(0x20007);
			attr.SetInt(1);
			res = mgr->SetAttribute(attr);
		}
		sceKernelPowerUnlock(0);
	}

	if (res.GetCode() != 0) {
		TelEventInfo ev(1062, -1, -1);
		ev.SetEventArg(res.GetCode());
		NotifyMediatorEvent(ev);
	} else {
		TelEventInfo ev(1061, -1, -1);
		NotifyMediatorEvent(ev);
	}
	apnCredentials = apn;
	saveApnToRegistry = save;
	SetApiResult(TEL_API_INTERNAL_SET_APN_INFO_BILLING, res);
}

/* 0x81265D04 */
void TelGeneralLogicAction::HandleMediatorInternalRestoreApnInfo()
{
	TelephonyResult res = ApplyInitialApnSettings();
	if (res.GetCode() != 0) {
		TelEventInfo ev(1062, -1, -1);
		ev.SetEventArg(res.GetCode());
		NotifyMediatorEvent(ev);
	} else {
		TelEventInfo ev(1061, -1, -1);
		NotifyMediatorEvent(ev);
	}
	SetApiResult(TEL_API_INTERNAL_RESTORE_APN_INFO, res);
}

/* 0x81265DC0 */
void TelGeneralLogicAction::HandleMediatorInternalRemoveCurrentApnInfo()
{
	TelephonyOperator empty;
	TelephonyResult res = m_bbmcAdapter->SetApnCredentials(empty);
	if (res.GetCode() == 0) {
		sceKernelPowerLock(0);
		paf::string blank("");
		res = writeStringAttr(0x20004, blank);
		res = writeStringAttr(0x20005, blank);
		res = writeStringAttr(0x20006, blank);
		res = writeIntAttr(0x20007, 0);
		sceKernelPowerUnlock(0);
	}
	if (res.GetCode() != 0) {
		TelEventInfo ev(1062, -1, -1);
		ev.SetEventArg(res.GetCode());
		NotifyMediatorEvent(ev);
	} else {
		TelEventInfo ev(1061, -1, -1);
		NotifyMediatorEvent(ev);
	}
	SetApiResult(TEL_API_INTERNAL_REMOVE_CURRENT_APN_INFO, res);
}

/* 0x812661E6 */
void TelGeneralLogicAction::HandleMediatorInternalDeactivateSimLock()
{
	TelCarrierLockKey key(internalDeactivateKey.GetKey());
	TelephonyResult res = m_bbmcAdapter->DepersonalizeControlKey(key);
	if (res.GetCode() != 0) {
		TelEventInfo ev(1080, -1, -1);
		ev.SetEventArg(res.GetCode());
		DispatchToCallbacks(ev);
	} else {
		TelEventInfo ev(1079, -1, -1);
		DispatchToCallbacks(ev);
	}
	SetApiResult(TEL_API_INTERNAL_DEACTIVATE_SIM_LOCK, res);
}

/* 0x8126635E */
void TelGeneralLogicAction::HandleMediatorInternalUnblockSimLock()
{
	TelControlKey key(internalUnblockKey.GetKey());
	TelephonyResult res = m_bbmcAdapter->UnblockControlKey(key);
	if (res.GetCode() != 0) {
		TelEventInfo ev(1082, -1, -1);
		ev.SetEventArg(res.GetCode());
		DispatchToCallbacks(ev);
	} else {
		ClearErrorFlag(TEL_ERR_BIT_SIM_BLOCKED);
		if (!HasAnyError()) {
			TelEventInfo exitEv(TEL_EV_INTERNAL_EXIT_FROM_ERROR, -1, -1);
			NotifyMediatorEvent(exitEv);
		}
		TelEventInfo ev(1081, -1, -1);
		DispatchToCallbacks(ev);
	}
	SetApiResult(TEL_API_INTERNAL_UNBLOCK_SIM_LOCK, res);
}

/* 0x8126692C */
void TelGeneralLogicAction::HandleMediatorInternalSetDataRoamingPermission()
{
	TelephonyResult res;
	TelEventInfo ev(0, -1, -1);
	GetEvent(&ev);
	bool enable = (ev.GetEventArg() != 0);
	res = ApplyDataRoamingControl(enable);
	if (res.GetCode() != 0) {
		TelEventInfo failEv(1091, -1, -1);
		failEv.SetEventArg(res.GetCode());
		DispatchToCallbacks(failEv);
	} else {
		TelEventInfo okEv(1090, -1, -1);
		okEv.SetEventArg(0);
		DispatchToCallbacks(okEv);
	}
	SetApiResult(53, res);
}

void TelGeneralLogicAction::ActionInitialTurnOn() { ApplyNetworkSelection(); }
void TelGeneralLogicAction::ActionTurnOn() { EnterStateCode(TEL_SM_STATE_BOOTING); }

/* 0x81266EB6 */
void TelGeneralLogicAction::ActionVerifyPin()
{
	TelPinCode pin(verifyPinCode.GetCode());
	verifyPinCode = pin;
	SetApiResult(TEL_API_VERIFY_PIN, TelephonyResult());
}

/* 0x81266F1E */
void TelGeneralLogicAction::ActionUnblockPin()
{
	TelPukCode puk(unblockPuk.GetCode());
	TelPinCode pin(unblockNewPin.GetCode());
	TelUnblockPinInfo info(puk.GetCode(), pin.GetCode());
	unblockPuk = info.GetPuk();
	unblockNewPin = info.GetNewPin();
	SetApiResult(TEL_API_UNBLOCK_PIN, TelephonyResult());
}

/* 0x81266FD2 */
void TelGeneralLogicAction::ActionSetPinProtection()
{
	bool en = pinProtectionInput;
	TelPinCode pin(protectionPinCode.GetCode());
	pinProtectionInput = en;
	protectionPinCode = pin;
	SetApiResult(TEL_API_SET_PIN_PROTECTION, TelephonyResult());
}

/* 0x81267172 */
void TelGeneralLogicAction::ActionChangePinCode()
{
	TelPinCode oldPin(changeOldPin.GetCode());
	TelPinCode newPin(changeNewPin.GetCode());
	changeOldPin = oldPin;
	changeNewPin = newPin;
	SetApiResult(TEL_API_CHANGE_PIN_CODE, TelephonyResult());
}

/* 0x81267700 */
void TelGeneralLogicAction::ActionSetApnInfo()
{
	TelephonyOperator op;
	op.SetCredentials(apnCredentials.GetName(),
			  apnCredentials.GetUserId(),
			  apnCredentials.GetPassword());
	bool save = saveApnToRegistry;
	apnCredentials = op;
	saveApnToRegistry = save;
	SetApiResult(TEL_API_SET_APN_INFO, TelephonyResult());
}

/* 0x812677A2 */
void TelGeneralLogicAction::ActionRestoreApnInfo()
{
	SetApiResult(TEL_API_RESTORE_APN_INFO, TelephonyResult());
}

/* 0x812677DE */
void TelGeneralLogicAction::ActionGetOperatorProfileCount()
{
	m_operatorProfiles.GetItems().clear();
	int operatorId = 0;
	TelephonyResult res = m_netCtl->GetSimActivationState(&operatorId);
	TelOperatorProfileFactory factory(operatorId, m_imsiPlmn,
					  static_cast<SceUInt8>(operatorProfileCount));
	res = factory.LoadProfiles(&m_operatorProfiles.GetItems());
	operatorProfileCount = static_cast<int>(m_operatorProfiles.GetItems().size());
	SetApiResult(TEL_API_GET_OPERATOR_PROFILE_COUNT, res);
}

/* 0x812678B2 */
void TelGeneralLogicAction::ActionGetOperatorProfile()
{
	TelephonyResult res;
	TelOperatorProfile local;
	local = operatorProfile;
	const paf::vector<TelOperatorProfile> &profiles = m_operatorProfiles.GetItems();
	if (operatorProfileIndex >= 0 &&
	    static_cast<size_t>(operatorProfileIndex) < profiles.size()) {
		local = profiles[static_cast<size_t>(operatorProfileIndex)];
		operatorProfile = local;
	} else {
		res = TelephonyResult(static_cast<int>(0x80102806u));
	}
	SetApiResult(TEL_API_GET_OPERATOR_PROFILE, res);
}

/* 0x81267D08 */
void TelGeneralLogicAction::ActionGetApnInfoListCount()
{
	m_apnInfoList.GetEntries().clear();
	TelephonyResult res;
	if (m_imsiPlmn.GetMcc() != 0) {
		TelApnInfoListFactory factory;
		res = factory.Create(m_imsiPlmn, &m_apnInfoList);
	}
	apnListCount = static_cast<int>(m_apnInfoList.GetEntries().size());
	SetApiResult(TEL_API_GET_APN_INFO_LIST_COUNT, res);
}

/* 0x81267DC6 */
void TelGeneralLogicAction::ActionGetApnInfoListItem()
{
	TelephonyResult res;
	const paf::vector<TelOperatorApnInfo> &items = m_apnInfoList.GetEntries();
	if (apnListIndex >= 0 && static_cast<size_t>(apnListIndex) < items.size()) {
		apnListItem = items[static_cast<size_t>(apnListIndex)];
	} else {
		res = TelephonyResult(static_cast<int>(0x80102806u));
	}
	SetApiResult(TEL_API_GET_APN_INFO_LIST_ITEM, res);
}

/* 0x81267F10 */
void TelGeneralLogicAction::ActionRemoveCurrentApnInfo()
{
	SetApiResult(TEL_API_REMOVE_CURRENT_APN_INFO, TelephonyResult());
}

/* 0x81267F4C */
void TelGeneralLogicAction::ActionStartNetworkScan()
{
	TelEventInfo ev(791, -1, -1);
	NotifyMediatorEvent(ev);
	SetApiResult(TEL_API_START_NETWORK_SCAN, TelephonyResult());
}

/* 0x81267FB0 */
void TelGeneralLogicAction::ActionAbortNetworkScan()
{
	TelephonyResult res = m_bbmcAdapter->AbortNetworkScan();
	TelEventInfo ev(1064, -1, -1);
	ev.SetEventArg(res.GetCode());
	NotifyMediatorEvent(ev);
	SetApiResult(TEL_API_ABORT_NETWORK_SCAN, res);
}

/* 0x81268040 */
void TelGeneralLogicAction::ActionGetNetworkScanInfoCount()
{
	m_scanInfoList.GetEntries().clear();
	TelephonyResult res = m_bbmcAdapter->GetNetworkScanResult(&m_scanInfoList);
	networkScanCount = (res.GetCode() == 0)
				   ? static_cast<int>(m_scanInfoList.GetEntries().size())
				   : 0;
	SetApiResult(TEL_API_GET_NETWORK_SCAN_INFO_COUNT, res);
}

/* 0x812680EE */
void TelGeneralLogicAction::ActionGetNetworkScanInfo()
{
	TelephonyResult res;
	const paf::vector<TelNetScanInfo> &items = m_scanInfoList.GetEntries();
	if (networkScanIndex >= 0 && static_cast<size_t>(networkScanIndex) < items.size()) {
		networkScanItem = items[static_cast<size_t>(networkScanIndex)];
		TelephonyPlmn plmn;
		networkScanItem.GetPlmn(&plmn);
		res = TelephonyResult(0);
	} else {
		res = TelephonyResult(static_cast<int>(0x80102806u));
	}
	SetApiResult(TEL_API_GET_NETWORK_SCAN_INFO, res);
}

/* 0x8126824E */
TelephonyResult TelGeneralLogicAction::RegisterNetworkAutoAndSave()
{
	TelephonyResult res = m_bbmcAdapter->RegisterNetworkAuto();
	if (res.GetCode() == 0) {
		TelAttributeValue attr(0x2000A);
		attr.SetInt(1);
		res = TelAttributeManager::GetInstance()->SetAttribute(attr);
	}
	return res;
}

/* 0x81268350 */
void TelGeneralLogicAction::ActionSetNetRegisterAuto()
{
	TelephonyResult res = RegisterNetworkAutoAndSave();
	if (res.GetCode() != 0) {
		TelEventInfo ev(1068, -1, -1);
		ev.SetEventArg(res.GetCode());
		NotifyMediatorEvent(ev);
	} else {
		TelEventInfo ev(1067, -1, -1);
		NotifyMediatorEvent(ev);
	}
	SetApiResult(TEL_API_SET_NET_REGISTER_AUTO, res);
}

/* 0x8126840C */
void TelGeneralLogicAction::ActionSetNetRegisterInfo()
{
	TelNetScanInfo info;
	info = manualRegisterTarget;
	TelephonyPlmn plmn;
	info.GetPlmn(&plmn);
	int radioCap = info.GetRadioCapability();
	TelephonyResult res = m_bbmcAdapter->RegisterNetworkManual(plmn, radioCap);
	if (res.GetCode() != 0) {
		TelEventInfo ev(1068, -1, -1);
		ev.SetEventArg(res.GetCode());
		NotifyMediatorEvent(ev);
	} else {
		sceKernelPowerLock(0);
		{
			TelAttributeValue attr(0x20008);
			attr.SetInt(plmn.GetMcc());
			res = TelAttributeManager::GetInstance()->SetAttribute(attr);
		}
		{
			TelAttributeValue attr(0x20009);
			attr.SetInt(plmn.GetMnc());
			res = TelAttributeManager::GetInstance()->SetAttribute(attr);
		}
		{
			TelAttributeValue attr(0x2000D);
			attr.SetInt(radioCap);
			res = TelAttributeManager::GetInstance()->SetAttribute(attr);
		}
		{
			TelAttributeValue attr(0x2000A);
			attr.SetBool(true);
			res = TelAttributeManager::GetInstance()->SetAttribute(attr);
		}
		sceKernelPowerUnlock(0);
		TelEventInfo ev(1067, -1, -1);
		NotifyMediatorEvent(ev);
	}
	manualRegisterTarget = info;
	SetApiResult(TEL_API_SET_NET_REGISTER_INFO, res);
}

/* 0x81268868 */
void TelGeneralLogicAction::ActionGetNetRegistrationInfo()
{
	TelephonyResult res;
	TelNetworkInfo local;
	local = netRegistrationInfo;
	res = m_bbmcAdapter->GetNetworkInfo(&local);
	netRegistrationInfo = local;
	SetApiResult(TEL_API_GET_NET_REGISTRATION_INFO, res);
}

/* 0x81268A44 */
void TelGeneralLogicAction::ActionSetDataRoamingPermission()
{
	TelephonyResult res;
	bool isAllowed = false;
	m_netCtl->IsApnEditAllowed(&isAllowed);
	openSimModel = isAllowed ? 1 : 0;
	SetApiResult(TEL_API_SET_DATA_ROAMING_PERMISSION, res);
}

/* 0x81268984 */
void TelGeneralLogicAction::ActionSetDataRoamingDefinition()
{
	TelephonyResult res = m_bbmcAdapter->SetRoamingControlBit(dataRoamingDefinition != 0);
	SetApiResult(TEL_API_SET_DATA_ROAMING_DEFINITION, res);
}

/* 0x812689E8 */
void TelGeneralLogicAction::ActionIsOpenSimModel()
{
	bool isOpen = false;
	TelephonyResult res = m_netCtl->IsApnEditAllowed(&isOpen);
	openSimModel = isOpen;
	SetApiResult(TEL_API_IS_OPEN_SIM_MODEL, res);
}

/* 0x81268B40 */
void TelGeneralLogicAction::ActionDeactivateSimLock()
{
	TelephonyResult res;
	TelCarrierLockKey key;
	key = deactivateSimLockKey;
	SetApiResult(TEL_API_DEACTIVATE_SIM_LOCK, res);
}

/* 0x81268CB0 */
void TelGeneralLogicAction::ActionCheckImsiForOperatorCode()
{
	paf::vector<TelOperatorProfile> profiles;
	TelOperatorProfileFactory factory(checkOperatorCode, m_imsiPlmn, 0);
	TelephonyResult res = factory.LoadProfiles(&profiles);
	if (res.GetCode() == 0 && !profiles.empty())
		checkOperatorMatched = true;
	SetApiResult(TEL_API_CHECK_IMSI_FOR_OPERATOR_CODE, res);
}

/* 0x81268D9E */
TelephonyResult TelGeneralLogicAction::TurnOffBbmcFatal(bool forceStop)
{
	TelephonyResult res;
	m_bbmcAdapter->TurnOff(forceStop);
	return res;
}

/* Helper definitions used by SMC inline handlers and RestoreApnInfo */
TelephonyResult TelGeneralLogicAction::ApplyInitialApnSettings()
{
	paf::string apn, user, pass;
	readStringAttr(0x20004, &apn);
	readStringAttr(0x20005, &user);
	readStringAttr(0x20006, &pass);
	TelephonyOperator op;
	op.SetCredentials(apn, user, pass);
	return m_bbmcAdapter->SetApnCredentials(op);
}

void TelGeneralLogicAction::TryExitErrorState()
{
	if (!HasAnyError()) {
		TelEventInfo ev(TEL_EV_INTERNAL_EXIT_FROM_ERROR, -1, -1);
		NotifyMediatorEvent(ev);
	}
}

void TelGeneralLogicAction::ActionUnblockSimLock() { SetApiResult(TEL_API_UNBLOCK_SIM_LOCK, TelephonyResult()); }

void TelGeneralLogicAction::NotifyCachedErrorIfPresent()
{
	if (HasAnyError())
		NotifyConditionError();
}

} /* namespace telephony */
