/*
 * tel_mediator_sm.h: SMC-generated state machine TelSettingsGuiStateMachineSm
 * (3.650.011-CEX: 0x810F06FC..0x810F541F, 82 states, 124 vtable slots).
 */
#ifndef TEL_MEDIATOR_SM_H
#define TEL_MEDIATOR_SM_H

#include <stddef.h>
#include "statemap.h"
#include "tel_action.h"

namespace telephony {
namespace settings {

class TelActionContext;

class TelActionState : public statemap::State {
public:
	TelActionState(const char *name, int stateId)
		: statemap::State(name, stateId)
	{
	}

	/* slots 2..3 */
	virtual void Entry(TelActionContext &context) { (void)context; }
	virtual void Exit(TelActionContext &context) { (void)context; }

	/* slots 4..122: all 119 transitions in exact SMC alphabetical order */
	virtual void Abort(TelActionContext &context);
	virtual void AbortDeleteProc(TelActionContext &context);
	virtual void Accepted(TelActionContext &context);
	virtual void ApnDidChange(TelActionContext &context);
	virtual void ApnManualSelected(TelActionContext &context);
	virtual void ApnSettingsSelected(TelActionContext &context);
	virtual void Canceled(TelActionContext &context);
	virtual void Canceled(TelActionContext &context, int param);
	virtual void CannotConnect(TelActionContext &context);
	virtual void ChangePinCodeFailed(TelActionContext &context);
	virtual void ChangePinCodePushed(TelActionContext &context);
	virtual void ChangePinCodeSucceeded(TelActionContext &context);
	virtual void CheckEnableApnSettingsFinished(TelActionContext &context, bool enable);
	virtual void CheckPermitSimCardLockRequestFinished(TelActionContext &context, const bool &permit);
	virtual void CheckSimConditionFinished(TelActionContext &context, int result);
	virtual void CheckSimLockStatusFinished(TelActionContext &context, int status);
	virtual void Continue(TelActionContext &context);
	virtual void CurrentOperatorSelected(TelActionContext &context, const TelNetScanInfo &info);
	virtual void DataRoamingCanceled(TelActionContext &context);
	virtual void DataRoamingPushed(TelActionContext &context, bool enable);
	virtual void DeleteOneSmsMessageFailed(TelActionContext &context);
	virtual void DeleteOneSmsMessageSucceeded(TelActionContext &context, const TelSmsMessageId &messageId);
	virtual void DeleteSmsMessagesRequest(TelActionContext &context, const TelObjectList<TelSmsMessageId> &list);
	virtual void DeleteSmsMessagesSucceeded(TelActionContext &context);
	virtual void DisableSimPinLock(TelActionContext &context);
	virtual void DisableWwanPushed(TelActionContext &context);
	virtual void Done(TelActionContext &context);
	virtual void Done(TelActionContext &context, int param);
	virtual void EnableSimPinLock(TelActionContext &context);
	virtual void EnableWwanPushed(TelActionContext &context);
	virtual void Enter(TelActionContext &context, const TelControlKey &key);
	virtual void Enter(TelActionContext &context, const TelCarrierLockKey &key);
	virtual void Enter(TelActionContext &context, const TelephonyOperator &apn);
	virtual void Enter(TelActionContext &context, const TelPinCode &pin);
	virtual void Enter(TelActionContext &context, const TelPukCode &puk);
	virtual void ErrorOccurred(TelActionContext &context);
	virtual void ErrorOccurred(TelActionContext &context, int errorCode);
	virtual void GeneralNetworkReady(TelActionContext &context);
	virtual void GeneralSetupReady(TelActionContext &context);
	virtual void GeneralStatusError(TelActionContext &context);
	virtual void GeneralStatusError(TelActionContext &context, int errorCode);
	virtual void GeneralStatusNotReady(TelActionContext &context);
	virtual void GeneralStatusReady(TelActionContext &context);
	virtual void GetApnListFinished(TelActionContext &context,
					const TelObjectList<TelOperatorApnInfo> &list,
					const TelephonyOperator &curApn,
					bool initialized);
	virtual void GetNetRegInfoFinished(TelActionContext &context, const TelNetworkInfo &info);
	virtual void GetPinRemainFinished(TelActionContext &context, int remain);
	virtual void GetSavedNetRegInfoFinished(TelActionContext &context, const TelNetworkInfo &info);
	virtual void GetSimLockBlockTypeFinished(TelActionContext &context, int blockType);
	virtual void GetSimUnblockRemainFinished(TelActionContext &context, int remain);
	virtual void GetSimUnlockRemainFinished(TelActionContext &context, int remain);
	virtual void HiddenCommandEnterd(TelActionContext &context);
	virtual void HomeOperatorSelected(TelActionContext &context, const TelNetScanInfo &info);
	virtual void IncorrectPin(TelActionContext &context);
	virtual void InetDidDisconnect(TelActionContext &context);
	virtual void InitApnPushed(TelActionContext &context);
	virtual void InitApnSucceeded(TelActionContext &context);
	virtual void InvalidPin(TelActionContext &context);
	virtual void InvalidPuk(TelActionContext &context);
	virtual void IsManualNetworkSelectoinJobFinished(TelActionContext &context, bool isManual);
	virtual void NetRegistrationUpdated(TelActionContext &context);
	virtual void NetworkCanceled(TelActionContext &context);
	virtual void NetworkConnectionTimeOut(TelActionContext &context);
	virtual void NetworkRegistered(TelActionContext &context);
	virtual void OpeMsgDeleteError(TelActionContext &context, int errorCode);
	virtual void OpeMsgUpdateError(TelActionContext &context, int errorCode);
	virtual void OperatorAutoPushed(TelActionContext &context);
	virtual void OperatorFound(TelActionContext &context, const TelObjectList<TelNetScanInfo> &list);
	virtual void OperatorManualPushed(TelActionContext &context);
	virtual void OperatorNotFound(TelActionContext &context);
	virtual void OperatorSelected(TelActionContext &context, const TelNetScanInfo &info);
	virtual void OperatorSettingsSelected(TelActionContext &context);
	virtual void PageActivated(TelActionContext &context, const paf::string &pageId);
	virtual void PageClosed(TelActionContext &context, const paf::string &pageId);
	virtual void PageDeactivated(TelActionContext &context, const paf::string &pageId);
	virtual void PageOpened(TelActionContext &context, const paf::string &pageId);
	virtual void PinAuthCanceled(TelActionContext &context);
	virtual void PinAuthorized(TelActionContext &context);
	virtual void PinNotRequired(TelActionContext &context);
	virtual void PinRequired(TelActionContext &context);
	virtual void PinStatusCheckNg(TelActionContext &context);
	virtual void PinStatusChecked(TelActionContext &context, int status);
	virtual void PlmnModeBitUpdated(TelActionContext &context, bool isManual);
	virtual void PsButtonLockSucceeded(TelActionContext &context);
	virtual void PukRequired(TelActionContext &context);
	virtual void RegisterNetScanInfoSucceeded(TelActionContext &context);
	virtual void RemoveSimLock(TelActionContext &context);
	virtual void Retry(TelActionContext &context);
	virtual void Run(TelActionContext &context);
	virtual void RunCSMode(TelActionContext &context);
	virtual void RunDialogMode(TelActionContext &context);
	virtual void SetApnDidFinished(TelActionContext &context);
	virtual void SetApnSucceeded(TelActionContext &context);
	virtual void SetDataRoamingPermissionSucceeded(TelActionContext &context);
	virtual void SetPinProtectionFailed(TelActionContext &context);
	virtual void SetPinProtectionSucceeded(TelActionContext &context);
	virtual void SimDisabled(TelActionContext &context);
	virtual void SimLockInfoUpdated(TelActionContext &context);
	virtual void SimLockPermanentryBlocked(TelActionContext &context);
	virtual void SimPermanentryBlocked(TelActionContext &context);
	virtual void SimSettingsSelected(TelActionContext &context);
	virtual void SimUnlocked(TelActionContext &context);
	virtual void SmsMessageSelected(TelActionContext &context, const TelSmsMessage &message);
	virtual void SmsStatutsUpdateSucceeded(TelActionContext &context);
	virtual void StartNetScanFailed(TelActionContext &context);
	virtual void StartNetScanSucceeded(TelActionContext &context);
	virtual void StateThrough(TelActionContext &context);
	virtual void UnblockPinFailed(TelActionContext &context);
	virtual void UnblockPinSucceeded(TelActionContext &context);
	virtual void UnblockSimFailed(TelActionContext &context);
	virtual void UnblockSimRequired(TelActionContext &context);
	virtual void UnblockSimSucceeded(TelActionContext &context);
	virtual void UnlockSimFailed(TelActionContext &context);
	virtual void UnlockSimRequired(TelActionContext &context);
	virtual void UnlockSimSuccceeded(TelActionContext &context);
	virtual void UnlockSimSucceeded(TelActionContext &context);
	virtual void UpdateCheckComVersionRequestFinished(TelActionContext &context, const bool &available);
	virtual void VerifyPinFailed(TelActionContext &context);
	virtual void VerifyPinSucceeded(TelActionContext &context);
	virtual void WwanSettingSucceeded(TelActionContext &context);

	/* slot 123 */
	virtual void Default(TelActionContext &context);
};

class TelSettingsGuiStateMachineSm_Default : public TelActionState {
public:
	TelSettingsGuiStateMachineSm_Default(const char *name, int stateId)
		: TelActionState(name, stateId)
	{
	}

	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void Abort(TelActionContext &context);
	virtual void ErrorOccurred(TelActionContext &context);
	virtual void ErrorOccurred(TelActionContext &context, int errorCode);
	virtual void GeneralNetworkReady(TelActionContext &context);
	virtual void GeneralStatusError(TelActionContext &context);
	virtual void GeneralStatusError(TelActionContext &context, int errorCode);
	virtual void GeneralStatusNotReady(TelActionContext &context);
	virtual void GetSimLockBlockTypeFinished(TelActionContext &context, int blockType);
	virtual void NetRegistrationUpdated(TelActionContext &context);
	virtual void PageActivated(TelActionContext &context, const paf::string &pageId);
	virtual void PageClosed(TelActionContext &context, const paf::string &pageId);
	virtual void PageDeactivated(TelActionContext &context, const paf::string &pageId);
	virtual void PageOpened(TelActionContext &context, const paf::string &pageId);
	virtual void SetApnSucceeded(TelActionContext &context);
	virtual void SimDisabled(TelActionContext &context);
	virtual void SimLockInfoUpdated(TelActionContext &context);
	virtual void SmsStatutsUpdateSucceeded(TelActionContext &context);
	virtual void Default(TelActionContext &context);
};

namespace TelSettingsGuiStateMachineSm {

class IdleState : public TelSettingsGuiStateMachineSm_Default {
public:
	__attribute__((noinline)) IdleState(const char *name, int stateId)
		: TelSettingsGuiStateMachineSm_Default(name, stateId)
	{
	}

	virtual void Entry(TelActionContext &context) { (void)context; }
	virtual void Exit(TelActionContext &context) { (void)context; }
	virtual void Run(TelActionContext &context);
	virtual void RunCSMode(TelActionContext &context);
	virtual void RunDialogMode(TelActionContext &context);
};

extern IdleState Idle;

} /* namespace TelSettingsGuiStateMachineSm */

class TelActionContext : public statemap::FSMContext {
public:
	explicit TelActionContext(TelAction &owner)
		: statemap::FSMContext(TelSettingsGuiStateMachineSm::Idle), m_owner(owner)
	{
	}
	virtual ~TelActionContext() {}

	virtual void enterStartState() { getState().Entry(*this); }

	TelAction &getOwner() { return m_owner; }
	TelActionState &getState()
	{
		return *static_cast<TelActionState *>(m_state);
	}

	void Abort() { setTransition("Abort"); getState().Abort(*this); setTransition(NULL); }
	void AbortDeleteProc() { setTransition("AbortDeleteProc"); getState().AbortDeleteProc(*this); setTransition(NULL); }
	void Accepted() { setTransition("Accepted"); getState().Accepted(*this); setTransition(NULL); }
	void ApnDidChange() { setTransition("ApnDidChange"); getState().ApnDidChange(*this); setTransition(NULL); }
	void ApnManualSelected() { setTransition("ApnManualSelected"); getState().ApnManualSelected(*this); setTransition(NULL); }
	void ApnSettingsSelected() { setTransition("ApnSettingsSelected"); getState().ApnSettingsSelected(*this); setTransition(NULL); }
	void Canceled() { setTransition("Canceled"); getState().Canceled(*this); setTransition(NULL); }
	void Canceled(int param) { setTransition("Canceled"); getState().Canceled(*this, param); setTransition(NULL); }
	void CannotConnect() { setTransition("CannotConnect"); getState().CannotConnect(*this); setTransition(NULL); }
	void ChangePinCodeFailed() { setTransition("ChangePinCodeFailed"); getState().ChangePinCodeFailed(*this); setTransition(NULL); }
	void ChangePinCodePushed() { setTransition("ChangePinCodePushed"); getState().ChangePinCodePushed(*this); setTransition(NULL); }
	void ChangePinCodeSucceeded() { setTransition("ChangePinCodeSucceeded"); getState().ChangePinCodeSucceeded(*this); setTransition(NULL); }
	void CheckEnableApnSettingsFinished(bool enable)
	{
		setTransition("CheckEnableApnSettingsFinished");
		getState().CheckEnableApnSettingsFinished(*this, enable);
		setTransition(NULL);
	}
	void CheckPermitSimCardLockRequestFinished(const bool &permit)
	{
		setTransition("CheckPermitSimCardLockRequestFinished");
		getState().CheckPermitSimCardLockRequestFinished(*this, permit);
		setTransition(NULL);
	}
	void CheckSimConditionFinished(int result)
	{
		setTransition("CheckSimConditionFinished");
		getState().CheckSimConditionFinished(*this, result);
		setTransition(NULL);
	}
	void CheckSimLockStatusFinished(int status)
	{
		setTransition("CheckSimLockStatusFinished");
		getState().CheckSimLockStatusFinished(*this, status);
		setTransition(NULL);
	}
	void Continue() { setTransition("Continue"); getState().Continue(*this); setTransition(NULL); }
	void CurrentOperatorSelected(const TelNetScanInfo &info)
	{
		setTransition("CurrentOperatorSelected");
		getState().CurrentOperatorSelected(*this, info);
		setTransition(NULL);
	}
	void DataRoamingCanceled() { setTransition("DataRoamingCanceled"); getState().DataRoamingCanceled(*this); setTransition(NULL); }
	void DataRoamingPushed(bool enable)
	{
		setTransition("DataRoamingPushed");
		getState().DataRoamingPushed(*this, enable);
		setTransition(NULL);
	}
	void DeleteOneSmsMessageFailed()
	{
		setTransition("DeleteOneSmsMessageFailed");
		getState().DeleteOneSmsMessageFailed(*this);
		setTransition(NULL);
	}
	void DeleteOneSmsMessageSucceeded(const TelSmsMessageId &messageId)
	{
		setTransition("DeleteOneSmsMessageSucceeded");
		getState().DeleteOneSmsMessageSucceeded(*this, messageId);
		setTransition(NULL);
	}
	void DeleteSmsMessagesRequest(const TelObjectList<TelSmsMessageId> &list)
	{
		setTransition("DeleteSmsMessagesRequest");
		getState().DeleteSmsMessagesRequest(*this, list);
		setTransition(NULL);
	}
	void DeleteSmsMessagesSucceeded()
	{
		setTransition("DeleteSmsMessagesSucceeded");
		getState().DeleteSmsMessagesSucceeded(*this);
		setTransition(NULL);
	}
	void DisableSimPinLock() { setTransition("DisableSimPinLock"); getState().DisableSimPinLock(*this); setTransition(NULL); }
	void DisableWwanPushed() { setTransition("DisableWwanPushed"); getState().DisableWwanPushed(*this); setTransition(NULL); }
	void Done() { setTransition("Done"); getState().Done(*this); setTransition(NULL); }
	void Done(int param) { setTransition("Done"); getState().Done(*this, param); setTransition(NULL); }
	void EnableSimPinLock() { setTransition("EnableSimPinLock"); getState().EnableSimPinLock(*this); setTransition(NULL); }
	void EnableWwanPushed() { setTransition("EnableWwanPushed"); getState().EnableWwanPushed(*this); setTransition(NULL); }
	void Enter(const TelControlKey &key) { setTransition("Enter"); getState().Enter(*this, key); setTransition(NULL); }
	void Enter(const TelCarrierLockKey &key) { setTransition("Enter"); getState().Enter(*this, key); setTransition(NULL); }
	void Enter(const TelephonyOperator &apn) { setTransition("Enter"); getState().Enter(*this, apn); setTransition(NULL); }
	void Enter(const TelPinCode &pin) { setTransition("Enter"); getState().Enter(*this, pin); setTransition(NULL); }
	void Enter(const TelPukCode &puk) { setTransition("Enter"); getState().Enter(*this, puk); setTransition(NULL); }
	void ErrorOccurred() { setTransition("ErrorOccurred"); getState().ErrorOccurred(*this); setTransition(NULL); }
	void ErrorOccurred(int errorCode) { setTransition("ErrorOccurred"); getState().ErrorOccurred(*this, errorCode); setTransition(NULL); }
	void GeneralNetworkReady() { setTransition("GeneralNetworkReady"); getState().GeneralNetworkReady(*this); setTransition(NULL); }
	void GeneralSetupReady() { setTransition("GeneralSetupReady"); getState().GeneralSetupReady(*this); setTransition(NULL); }
	void GeneralStatusError() { setTransition("GeneralStatusError"); getState().GeneralStatusError(*this); setTransition(NULL); }
	void GeneralStatusError(int errorCode) { setTransition("GeneralStatusError"); getState().GeneralStatusError(*this, errorCode); setTransition(NULL); }
	void GeneralStatusNotReady() { setTransition("GeneralStatusNotReady"); getState().GeneralStatusNotReady(*this); setTransition(NULL); }
	void GeneralStatusReady() { setTransition("GeneralStatusReady"); getState().GeneralStatusReady(*this); setTransition(NULL); }
	void GetApnListFinished(const TelObjectList<TelOperatorApnInfo> &list,
				const TelephonyOperator &curApn,
				bool initialized)
	{
		setTransition("GetApnListFinished");
		getState().GetApnListFinished(*this, list, curApn, initialized);
		setTransition(NULL);
	}
	void GetNetRegInfoFinished(const TelNetworkInfo &info)
	{
		setTransition("GetNetRegInfoFinished");
		getState().GetNetRegInfoFinished(*this, info);
		setTransition(NULL);
	}
	void GetPinRemainFinished(int remain)
	{
		setTransition("GetPinRemainFinished");
		getState().GetPinRemainFinished(*this, remain);
		setTransition(NULL);
	}
	void GetSavedNetRegInfoFinished(const TelNetworkInfo &info)
	{
		setTransition("GetSavedNetRegInfoFinished");
		getState().GetSavedNetRegInfoFinished(*this, info);
		setTransition(NULL);
	}
	void GetSimLockBlockTypeFinished(int blockType)
	{
		setTransition("GetSimLockBlockTypeFinished");
		getState().GetSimLockBlockTypeFinished(*this, blockType);
		setTransition(NULL);
	}
	void GetSimUnblockRemainFinished(int remain)
	{
		setTransition("GetSimUnblockRemainFinished");
		getState().GetSimUnblockRemainFinished(*this, remain);
		setTransition(NULL);
	}
	void GetSimUnlockRemainFinished(int remain)
	{
		setTransition("GetSimUnlockRemainFinished");
		getState().GetSimUnlockRemainFinished(*this, remain);
		setTransition(NULL);
	}
	void HiddenCommandEnterd() { setTransition("HiddenCommandEnterd"); getState().HiddenCommandEnterd(*this); setTransition(NULL); }
	void HomeOperatorSelected(const TelNetScanInfo &info)
	{
		setTransition("HomeOperatorSelected");
		getState().HomeOperatorSelected(*this, info);
		setTransition(NULL);
	}
	void IncorrectPin() { setTransition("IncorrectPin"); getState().IncorrectPin(*this); setTransition(NULL); }
	void InetDidDisconnect() { setTransition("InetDidDisconnect"); getState().InetDidDisconnect(*this); setTransition(NULL); }
	void InitApnPushed() { setTransition("InitApnPushed"); getState().InitApnPushed(*this); setTransition(NULL); }
	void InitApnSucceeded() { setTransition("InitApnSucceeded"); getState().InitApnSucceeded(*this); setTransition(NULL); }
	void InvalidPin() { setTransition("InvalidPin"); getState().InvalidPin(*this); setTransition(NULL); }
	void InvalidPuk() { setTransition("InvalidPuk"); getState().InvalidPuk(*this); setTransition(NULL); }
	void IsManualNetworkSelectoinJobFinished(bool isManual)
	{
		setTransition("IsManualNetworkSelectoinJobFinished");
		getState().IsManualNetworkSelectoinJobFinished(*this, isManual);
		setTransition(NULL);
	}
	void NetRegistrationUpdated() { setTransition("NetRegistrationUpdated"); getState().NetRegistrationUpdated(*this); setTransition(NULL); }
	void NetworkConnectionTimeOut() { setTransition("NetworkConnectionTimeOut"); getState().NetworkConnectionTimeOut(*this); setTransition(NULL); }
	void NetworkRegistered() { setTransition("NetworkRegistered"); getState().NetworkRegistered(*this); setTransition(NULL); }
	void OperatorAutoPushed() { setTransition("OperatorAutoPushed"); getState().OperatorAutoPushed(*this); setTransition(NULL); }
	void OperatorFound(const TelObjectList<TelNetScanInfo> &list)
	{
		setTransition("OperatorFound");
		getState().OperatorFound(*this, list);
		setTransition(NULL);
	}
	void OperatorManualPushed() { setTransition("OperatorManualPushed"); getState().OperatorManualPushed(*this); setTransition(NULL); }
	void OperatorNotFound() { setTransition("OperatorNotFound"); getState().OperatorNotFound(*this); setTransition(NULL); }
	void OperatorSelected(const TelNetScanInfo &info)
	{
		setTransition("OperatorSelected");
		getState().OperatorSelected(*this, info);
		setTransition(NULL);
	}
	void OperatorSettingsSelected() { setTransition("OperatorSettingsSelected"); getState().OperatorSettingsSelected(*this); setTransition(NULL); }
	void PageActivated(const paf::string &pageId) { setTransition("PageActivated"); getState().PageActivated(*this, pageId); setTransition(NULL); }
	void PageClosed(const paf::string &pageId) { setTransition("PageClosed"); getState().PageClosed(*this, pageId); setTransition(NULL); }
	void PageDeactivated(const paf::string &pageId) { setTransition("PageDeactivated"); getState().PageDeactivated(*this, pageId); setTransition(NULL); }
	void PageOpened(const paf::string &pageId) { setTransition("PageOpened"); getState().PageOpened(*this, pageId); setTransition(NULL); }
	void PinAuthCanceled() { setTransition("PinAuthCanceled"); getState().PinAuthCanceled(*this); setTransition(NULL); }
	void PinAuthorized() { setTransition("PinAuthorized"); getState().PinAuthorized(*this); setTransition(NULL); }
	void PinNotRequired() { setTransition("PinNotRequired"); getState().PinNotRequired(*this); setTransition(NULL); }
	void PinRequired() { setTransition("PinRequired"); getState().PinRequired(*this); setTransition(NULL); }
	void PinStatusCheckNg() { setTransition("PinStatusCheckNg"); getState().PinStatusCheckNg(*this); setTransition(NULL); }
	void PinStatusChecked(int status) { setTransition("PinStatusChecked"); getState().PinStatusChecked(*this, status); setTransition(NULL); }
	void PlmnModeBitUpdated(bool isManual) { setTransition("PlmnModeBitUpdated"); getState().PlmnModeBitUpdated(*this, isManual); setTransition(NULL); }
	void PsButtonLockSucceeded() { setTransition("PsButtonLockSucceeded"); getState().PsButtonLockSucceeded(*this); setTransition(NULL); }
	void PukRequired() { setTransition("PukRequired"); getState().PukRequired(*this); setTransition(NULL); }
	void RegisterNetScanInfoSucceeded() { setTransition("RegisterNetScanInfoSucceeded"); getState().RegisterNetScanInfoSucceeded(*this); setTransition(NULL); }
	void RemoveSimLock() { setTransition("RemoveSimLock"); getState().RemoveSimLock(*this); setTransition(NULL); }
	void Retry() { setTransition("Retry"); getState().Retry(*this); setTransition(NULL); }
	void Run() { setTransition("Run"); getState().Run(*this); setTransition(NULL); }
	void RunCSMode() { setTransition("RunCSMode"); getState().RunCSMode(*this); setTransition(NULL); }
	void RunDialogMode() { setTransition("RunDialogMode"); getState().RunDialogMode(*this); setTransition(NULL); }
	void SetApnDidFinished() { setTransition("SetApnDidFinished"); getState().SetApnDidFinished(*this); setTransition(NULL); }
	void SetApnSucceeded() { setTransition("SetApnSucceeded"); getState().SetApnSucceeded(*this); setTransition(NULL); }
	void SetDataRoamingPermissionSucceeded() { setTransition("SetDataRoamingPermissionSucceeded"); getState().SetDataRoamingPermissionSucceeded(*this); setTransition(NULL); }
	void SetPinProtectionFailed() { setTransition("SetPinProtectionFailed"); getState().SetPinProtectionFailed(*this); setTransition(NULL); }
	void SetPinProtectionSucceeded() { setTransition("SetPinProtectionSucceeded"); getState().SetPinProtectionSucceeded(*this); setTransition(NULL); }
	void SimDisabled() { setTransition("SimDisabled"); getState().SimDisabled(*this); setTransition(NULL); }
	void SimLockInfoUpdated() { setTransition("SimLockInfoUpdated"); getState().SimLockInfoUpdated(*this); setTransition(NULL); }
	void SimLockPermanentryBlocked() { setTransition("SimLockPermanentryBlocked"); getState().SimLockPermanentryBlocked(*this); setTransition(NULL); }
	void SimPermanentryBlocked() { setTransition("SimPermanentryBlocked"); getState().SimPermanentryBlocked(*this); setTransition(NULL); }
	void SimSettingsSelected() { setTransition("SimSettingsSelected"); getState().SimSettingsSelected(*this); setTransition(NULL); }
	void SimUnlocked() { setTransition("SimUnlocked"); getState().SimUnlocked(*this); setTransition(NULL); }
	void SmsMessageSelected(const TelSmsMessage &message)
	{
		setTransition("SmsMessageSelected");
		getState().SmsMessageSelected(*this, message);
		setTransition(NULL);
	}
	void SmsStatutsUpdateSucceeded() { setTransition("SmsStatutsUpdateSucceeded"); getState().SmsStatutsUpdateSucceeded(*this); setTransition(NULL); }
	void StartNetScanFailed() { setTransition("StartNetScanFailed"); getState().StartNetScanFailed(*this); setTransition(NULL); }
	void StartNetScanSucceeded() { setTransition("StartNetScanSucceeded"); getState().StartNetScanSucceeded(*this); setTransition(NULL); }
	void StateThrough() { setTransition("StateThrough"); getState().StateThrough(*this); setTransition(NULL); }
	void UnblockPinFailed() { setTransition("UnblockPinFailed"); getState().UnblockPinFailed(*this); setTransition(NULL); }
	void UnblockPinSucceeded() { setTransition("UnblockPinSucceeded"); getState().UnblockPinSucceeded(*this); setTransition(NULL); }
	void UnblockSimFailed() { setTransition("UnblockSimFailed"); getState().UnblockSimFailed(*this); setTransition(NULL); }
	void UnblockSimRequired() { setTransition("UnblockSimRequired"); getState().UnblockSimRequired(*this); setTransition(NULL); }
	void UnblockSimSucceeded() { setTransition("UnblockSimSucceeded"); getState().UnblockSimSucceeded(*this); setTransition(NULL); }
	void UnlockSimFailed() { setTransition("UnlockSimFailed"); getState().UnlockSimFailed(*this); setTransition(NULL); }
	void UnlockSimRequired() { setTransition("UnlockSimRequired"); getState().UnlockSimRequired(*this); setTransition(NULL); }
	void UnlockSimSuccceeded() { setTransition("UnlockSimSuccceeded"); getState().UnlockSimSuccceeded(*this); setTransition(NULL); }
	void UnlockSimSucceeded() { setTransition("UnlockSimSucceeded"); getState().UnlockSimSucceeded(*this); setTransition(NULL); }
	void UpdateCheckComVersionRequestFinished(const bool &available)
	{
		setTransition("UpdateCheckComVersionRequestFinished");
		getState().UpdateCheckComVersionRequestFinished(*this, available);
		setTransition(NULL);
	}
	void VerifyPinFailed() { setTransition("VerifyPinFailed"); getState().VerifyPinFailed(*this); setTransition(NULL); }
	void VerifyPinSucceeded() { setTransition("VerifyPinSucceeded"); getState().VerifyPinSucceeded(*this); setTransition(NULL); }
	void WwanSettingSucceeded() { setTransition("WwanSettingSucceeded"); getState().WwanSettingSucceeded(*this); setTransition(NULL); }

private:
	TelAction &m_owner;
};

} /* namespace settings */
} /* namespace telephony */

#endif /* TEL_MEDIATOR_SM_H */
