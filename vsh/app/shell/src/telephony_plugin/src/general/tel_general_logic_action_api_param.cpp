/*
 * tel_general_logic_action_api_param.cpp: TelGeneralLogicActionApiParam
 * (3.650.011-CEX: 0x8126904C..0x8126933B).
 */
#include "tel_general_internal.h"

namespace telephony {

/* 0x8126904C / 0x8126917E */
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

/* 0x81269186 / 0x81269306 */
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

} /* namespace telephony */
