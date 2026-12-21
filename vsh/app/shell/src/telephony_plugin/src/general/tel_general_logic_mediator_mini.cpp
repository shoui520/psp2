/*
 * tel_general_logic_mediator_mini.cpp: minimal no-WWAN general telephony
 * mediator (3.650.011-CEX: 0x8125EF84..0x8125F373, vtable 0x815379B0).
 */
#include <stddef.h>
#include <limits.h>
#include <scetypes.h>
#include "tel_general_internal.h"

namespace telephony {

/* 0x8125EF84 */
TelGeneralLogicMediatorMini::TelGeneralLogicMediatorMini()
	: m_eventCallback(NULL),
	  m_eventUserData(NULL),
	  m_callbackMutex("SceTelGenLogicMediatorMiniCb", 0),
	  m_unusedCallbackState(0),
	  m_emptyOperatorName()
{
}

/* 0x8125F030 */
TelGeneralLogicMediatorMini::~TelGeneralLogicMediatorMini()
{
}

/* 0x8125F11E */
TelephonyResult TelGeneralLogicMediatorMini::Initialize()
{
	TelephonyResult result;
	TelAttributeManager::GetInstance()->AddObserver(this);
	return result;
}

/* 0x8125F136 */
TelephonyResult TelGeneralLogicMediatorMini::Terminate()
{
	TelephonyResult result;
	TelAttributeManager::GetInstance()->RemoveObserver(this);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetGeneralLogicState(int *outState)
{
	(void)outState;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::SetFlightMode(int enabled)
{
	(void)enabled;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetFlightMode(bool *outEnabled)
{
	(void)outEnabled;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::SetEnableWwan(bool enabled)
{
	(void)enabled;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

/* 0x8125F15C */
TelephonyResult TelGeneralLogicMediatorMini::GetEnableWwan(bool *outEnabled)
{
	(void)outEnabled;
	TelephonyResult res;
	res.SetCode(TEL_ERR_NOT_SUPPORTED);
	return res;
}

TelephonyResult TelGeneralLogicMediatorMini::GetPhoneNumber(TelPhoneNumber *outNumber)
{
	(void)outNumber;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetImei(paf::string *outImei)
{
	(void)outImei;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetIccid(paf::string *outIccid)
{
	(void)outIccid;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::VerifyPin(const TelPinCode &pin)
{
	(void)pin;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::UnblockPin(const TelUnblockPinInfo &unblockInfo)
{
	(void)unblockInfo;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::SetPinProtection(bool enable, const TelPinCode &pin)
{
	(void)enable;
	(void)pin;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetPinProtection(bool *outEnabled)
{
	(void)outEnabled;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetPinStatus(int *outStatus)
{
	(void)outStatus;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetPinRemain(int *outRemain)
{
	(void)outRemain;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::ChangePinCode(const TelPinCode &oldPin,
							   const TelPinCode &newPin)
{
	(void)oldPin;
	(void)newPin;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::SetEventCallback(TelGeneralEventCallback callback,
							      void *userData)
{
	(void)callback;
	(void)userData;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::SetLegacyCallback(TelGeneralLegacyCallback callback,
							       void *userData)
{
	(void)callback;
	(void)userData;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::SetApnInfo(const TelephonyOperator &apnInfo,
							bool saveToRegistry)
{
	(void)apnInfo;
	(void)saveToRegistry;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::SetApnInfoWithBillingPlan(
	const TelOperatorApnInfo &apnInfo, bool saveToRegistry)
{
	(void)apnInfo;
	(void)saveToRegistry;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetUnsupportedProfile()
{
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::RestoreApnInfo()
{
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetMccMncOfImsi(TelephonyPlmn *outPlmn)
{
	(void)outPlmn;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetMccMncOfNetwork(TelephonyPlmn *outPlmn)
{
	(void)outPlmn;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetSimActivationState(int *outActivationState)
{
	(void)outActivationState;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetProductTargetOperator(int *outOperator)
{
	(void)outOperator;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetOperatorProfileCount(int *outCount)
{
	(void)outCount;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetOperatorProfile(int index,
								TelOperatorProfile *outProfile)
{
	(void)index;
	(void)outProfile;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetApnInfoListCount(int *outCount)
{
	(void)outCount;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetApnInfoListItem(int index,
								TelOperatorApnInfo *outApnInfo)
{
	(void)index;
	(void)outApnInfo;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetCurrentApnInfo(TelephonyOperator *outApnInfo)
{
	(void)outApnInfo;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::RemoveCurrentApnInfo()
{
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::StartNetworkScan()
{
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::AbortNetworkScan()
{
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetNetworkScanInfoCount(int *outCount)
{
	(void)outCount;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetNetworkScanInfo(int index,
								TelNetScanInfo *outScanInfo)
{
	(void)index;
	(void)outScanInfo;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::SetNetRegisterAuto()
{
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::SetNetRegisterInfo(const TelNetScanInfo &scanInfo)
{
	(void)scanInfo;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetNetRegistrationInfo(TelNetworkInfo *outInfo)
{
	(void)outInfo;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetSavedNetworkSelection(TelNetworkInfo *outInfo)
{
	(void)outInfo;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::SetRegistrationAppNetMode(int enableRestricted)
{
	(void)enableRestricted;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::SetDataRoamingPermission(bool allow)
{
	(void)allow;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetDataRoamingPermission(bool *outAllowed)
{
	(void)outAllowed;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::SetDataRoamingDefinition(int definition)
{
	(void)definition;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::CheckSimCondition()
{
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetNetworkStatusReport(paf::string *outReport)
{
	(void)outReport;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetDeviceInfoReport(paf::string *outReport)
{
	(void)outReport;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

/* 0x8125F16C */
TelephonyResult TelGeneralLogicMediatorMini::GetIsComExist(int *outExists)
{
	*outExists = 0;
	return TelephonyResult();
}

int TelGeneralLogicMediatorMini::IsComExist()
{
	return 0;
}

TelephonyResult TelGeneralLogicMediatorMini::GetIsApnInit(int *outInitialized)
{
	(void)outInitialized;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::IsOpenSimModel(bool *outOpenModel)
{
	(void)outOpenModel;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetNetworkSelectionMode(int *outMode)
{
	(void)outMode;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetConditionError(TelephonyResult *outConditionError)
{
	(void)outConditionError;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::DeactivateSimLock(const TelCarrierLockKey &key)
{
	(void)key;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::UnblockSimLock(const TelControlKey &key)
{
	(void)key;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetSimLockDeactivateRemain(int *outRemain)
{
	(void)outRemain;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetSimLockUnblockRemain(int *outRemain)
{
	(void)outRemain;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetControlKeyState(int *outState)
{
	(void)outState;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetControlKeyBlockType(int *outBlockType)
{
	(void)outBlockType;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetCurrentSignalLevel(int *outLevel)
{
	(void)outLevel;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::SetBillingPlan(const int *billingPlan)
{
	(void)billingPlan;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetBillingPlan(int *outBillingPlan)
{
	(void)outBillingPlan;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::SetDebugLogEnabled(bool enabled)
{
	(void)enabled;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::ReadDebugLogLine(paf::string *outLine)
{
	(void)outLine;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::SetDebugDiagFlag(const int *flagValue)
{
	(void)flagValue;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetDebugDiagFlag(int *outFlagValue)
{
	(void)outFlagValue;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::SetDebugForceFlag(const int *flagValue)
{
	(void)flagValue;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetDebugForceFlag(int *outFlagValue)
{
	(void)outFlagValue;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::IsSimActivated(int *outActivated)
{
	(void)outActivated;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetLatestArchiveVersion(SceUInt32 *outVersion)
{
	(void)outVersion;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetArchiveVersion(SceUInt32 *outVersion)
{
	(void)outVersion;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::CheckComVersion(bool *outMatches)
{
	(void)outMatches;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::ReleasePdpContext()
{
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::StartApnListDownload()
{
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

/* 0x8125F178 */
TelephonyResult TelGeneralLogicMediatorMini::CheckContentDownloadAllowed(int serviceType)
{
	TelephonyResult result;
	switch (serviceType) {
	case 1:
		return result;
	case 2:
	case 3:
	case 4:
	case 5:
		result.SetCode(TEL_NETCTL_ERR_DENIED);
		return result;
	default:
		result.SetCode(TEL_NETCTL_ERR_INVALID_SERVICE);
		return result;
	}
}

/* 0x8125F1B0 */
TelephonyResult TelGeneralLogicMediatorMini::GetDownloadSizeLimit(unsigned int serviceType,
								  SceInt64 *outLimitBytes)
{
	TelephonyResult result;
	switch (serviceType) {
	case 2:
	case 3:
	case 4:
	case 5:
		*outLimitBytes = 0x7FFFFFFFFFFFFFFFLL;
		return result;
	default:
		result.SetCode(TEL_NETCTL_ERR_INVALID_SERVICE);
		return result;
	}
}

/* 0x81261010 */
TelephonyResult TelGeneralLogicMediatorMini::CheckRoamingDownloadAllowed(unsigned int serviceType)
{
	TelephonyResult result;
	switch (serviceType) {
	case 2:
	case 3:
	case 4:
	case 5:
		result.SetCode(TEL_NETCTL_ERR_DENIED);
		return result;
	default:
		result.SetCode(TEL_NETCTL_ERR_INVALID_SERVICE);
		return result;
	}
}

TelephonyResult TelGeneralLogicMediatorMini::GetModemFirmwareVersion(paf::string *outVersion)
{
	(void)outVersion;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::GetUpdateListUrl(paf::string *outUrl)
{
	(void)outUrl;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

TelephonyResult TelGeneralLogicMediatorMini::NotifyPluginState(const char *pluginName, int stateValue)
{
	(void)pluginName;
	(void)stateValue;
	TelephonyResult result;
	result.SetCode(TEL_ERR_NOT_SUPPORTED);
	return result;
}

/* 0x8125F1E6 */
void TelGeneralLogicMediatorMini::OnNotify(const TelEventInfo &event)
{
	if (event.GetEventId() == TEL_EVENT_ATTRIBUTE_CHANGED) {
		(void)event.GetEventArg();
		TelephonyResult(TEL_OK);
	} else {
		TelephonyResult(TEL_OK);
	}
}

} /* namespace telephony */
