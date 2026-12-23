/*
 * tel_mediator_sm.cpp: TelSettingsGuiStateMachineSm — SMC-generated 82-state
 * GUI state machine for telephony_settings_plugin
 * (3.650.011-CEX: 0x810F06FC..0x810F541F).
 */
#include <stddef.h>
#include <string.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include "tel_mediator_sm.h"

namespace telephony {
namespace settings {

/* ========================================================================
 * TelActionState base class defaults (slots 4..123)
 * ======================================================================== */

void TelActionState::Abort(TelActionContext &context) { Default(context); }
void TelActionState::AbortDeleteProc(TelActionContext &context) { Default(context); }
void TelActionState::Accepted(TelActionContext &context) { Default(context); }
void TelActionState::ApnDidChange(TelActionContext &context) { Default(context); }
void TelActionState::ApnManualSelected(TelActionContext &context) { Default(context); }
void TelActionState::ApnSettingsSelected(TelActionContext &context) { Default(context); }
void TelActionState::Canceled(TelActionContext &context) { Default(context); }
void TelActionState::Canceled(TelActionContext &context, int param) { (void)param; Default(context); }
void TelActionState::CannotConnect(TelActionContext &context) { Default(context); }
void TelActionState::ChangePinCodeFailed(TelActionContext &context) { Default(context); }
void TelActionState::ChangePinCodePushed(TelActionContext &context) { Default(context); }
void TelActionState::ChangePinCodeSucceeded(TelActionContext &context) { Default(context); }
void TelActionState::CheckEnableApnSettingsFinished(TelActionContext &context, bool enable) { (void)enable; Default(context); }
void TelActionState::CheckPermitSimCardLockRequestFinished(TelActionContext &context, const bool &permit) { (void)permit; Default(context); }
void TelActionState::CheckSimConditionFinished(TelActionContext &context, int result) { (void)result; Default(context); }
void TelActionState::CheckSimLockStatusFinished(TelActionContext &context, int status) { (void)status; Default(context); }
void TelActionState::Continue(TelActionContext &context) { Default(context); }
void TelActionState::CurrentOperatorSelected(TelActionContext &context, const TelNetScanInfo &info) { (void)info; Default(context); }
void TelActionState::DataRoamingCanceled(TelActionContext &context) { Default(context); }
void TelActionState::DataRoamingPushed(TelActionContext &context, bool enable) { (void)enable; Default(context); }
void TelActionState::DeleteOneSmsMessageFailed(TelActionContext &context) { Default(context); }
void TelActionState::DeleteOneSmsMessageSucceeded(TelActionContext &context, const TelSmsMessageId &messageId) { (void)messageId; Default(context); }
void TelActionState::DeleteSmsMessagesRequest(TelActionContext &context, const TelObjectList<TelSmsMessageId> &list) { (void)list; Default(context); }
void TelActionState::DeleteSmsMessagesSucceeded(TelActionContext &context) { Default(context); }
void TelActionState::DisableSimPinLock(TelActionContext &context) { Default(context); }
void TelActionState::DisableWwanPushed(TelActionContext &context) { Default(context); }
void TelActionState::Done(TelActionContext &context) { Default(context); }
void TelActionState::Done(TelActionContext &context, int param) { (void)param; Default(context); }
void TelActionState::EnableSimPinLock(TelActionContext &context) { Default(context); }
void TelActionState::EnableWwanPushed(TelActionContext &context) { Default(context); }
void TelActionState::Enter(TelActionContext &context, const TelControlKey &key) { (void)key; Default(context); }
void TelActionState::Enter(TelActionContext &context, const TelCarrierLockKey &key) { (void)key; Default(context); }
void TelActionState::Enter(TelActionContext &context, const TelephonyOperator &apn) { (void)apn; Default(context); }
void TelActionState::Enter(TelActionContext &context, const TelPinCode &pin) { (void)pin; Default(context); }
void TelActionState::Enter(TelActionContext &context, const TelPukCode &puk) { (void)puk; Default(context); }
void TelActionState::ErrorOccurred(TelActionContext &context) { Default(context); }
void TelActionState::ErrorOccurred(TelActionContext &context, int errorCode) { (void)errorCode; Default(context); }
void TelActionState::GeneralNetworkReady(TelActionContext &context) { Default(context); }
void TelActionState::GeneralSetupReady(TelActionContext &context) { Default(context); }
void TelActionState::GeneralStatusError(TelActionContext &context) { Default(context); }
void TelActionState::GeneralStatusError(TelActionContext &context, int errorCode) { (void)errorCode; Default(context); }
void TelActionState::GeneralStatusNotReady(TelActionContext &context) { Default(context); }
void TelActionState::GeneralStatusReady(TelActionContext &context) { Default(context); }
void TelActionState::GetApnListFinished(TelActionContext &context,
					const TelObjectList<TelOperatorApnInfo> &list,
					const TelephonyOperator &curApn,
					bool initialized)
{
	(void)list; (void)curApn; (void)initialized;
	Default(context);
}
void TelActionState::GetNetRegInfoFinished(TelActionContext &context, const TelNetworkInfo &info) { (void)info; Default(context); }
void TelActionState::GetPinRemainFinished(TelActionContext &context, int remain) { (void)remain; Default(context); }
void TelActionState::GetSavedNetRegInfoFinished(TelActionContext &context, const TelNetworkInfo &info) { (void)info; Default(context); }
void TelActionState::GetSimLockBlockTypeFinished(TelActionContext &context, int blockType) { (void)blockType; Default(context); }
void TelActionState::GetSimUnblockRemainFinished(TelActionContext &context, int remain) { (void)remain; Default(context); }
void TelActionState::GetSimUnlockRemainFinished(TelActionContext &context, int remain) { (void)remain; Default(context); }
void TelActionState::HiddenCommandEnterd(TelActionContext &context) { Default(context); }
void TelActionState::HomeOperatorSelected(TelActionContext &context, const TelNetScanInfo &info) { (void)info; Default(context); }
void TelActionState::IncorrectPin(TelActionContext &context) { Default(context); }
void TelActionState::InetDidDisconnect(TelActionContext &context) { Default(context); }
void TelActionState::InitApnPushed(TelActionContext &context) { Default(context); }
void TelActionState::InitApnSucceeded(TelActionContext &context) { Default(context); }
void TelActionState::InvalidPin(TelActionContext &context) { Default(context); }
void TelActionState::InvalidPuk(TelActionContext &context) { Default(context); }
void TelActionState::IsManualNetworkSelectoinJobFinished(TelActionContext &context, bool isManual) { (void)isManual; Default(context); }
void TelActionState::NetRegistrationUpdated(TelActionContext &context) { Default(context); }
void TelActionState::NetworkCanceled(TelActionContext &context) { Default(context); }
void TelActionState::NetworkConnectionTimeOut(TelActionContext &context) { Default(context); }
void TelActionState::NetworkRegistered(TelActionContext &context) { Default(context); }
void TelActionState::OpeMsgDeleteError(TelActionContext &context, int errorCode) { (void)errorCode; Default(context); }
void TelActionState::OpeMsgUpdateError(TelActionContext &context, int errorCode) { (void)errorCode; Default(context); }
void TelActionState::OperatorAutoPushed(TelActionContext &context) { Default(context); }
void TelActionState::OperatorFound(TelActionContext &context, const TelObjectList<TelNetScanInfo> &list) { (void)list; Default(context); }
void TelActionState::OperatorManualPushed(TelActionContext &context) { Default(context); }
void TelActionState::OperatorNotFound(TelActionContext &context) { Default(context); }
void TelActionState::OperatorSelected(TelActionContext &context, const TelNetScanInfo &info) { (void)info; Default(context); }
void TelActionState::OperatorSettingsSelected(TelActionContext &context) { Default(context); }
void TelActionState::PageActivated(TelActionContext &context, const paf::string &pageId) { (void)pageId; Default(context); }
void TelActionState::PageClosed(TelActionContext &context, const paf::string &pageId) { (void)pageId; Default(context); }
void TelActionState::PageDeactivated(TelActionContext &context, const paf::string &pageId) { (void)pageId; Default(context); }
void TelActionState::PageOpened(TelActionContext &context, const paf::string &pageId) { (void)pageId; Default(context); }
void TelActionState::PinAuthCanceled(TelActionContext &context) { Default(context); }
void TelActionState::PinAuthorized(TelActionContext &context) { Default(context); }
void TelActionState::PinNotRequired(TelActionContext &context) { Default(context); }
void TelActionState::PinRequired(TelActionContext &context) { Default(context); }
void TelActionState::PinStatusCheckNg(TelActionContext &context) { Default(context); }
void TelActionState::PinStatusChecked(TelActionContext &context, int status) { (void)status; Default(context); }
void TelActionState::PlmnModeBitUpdated(TelActionContext &context, bool isManual) { (void)isManual; Default(context); }
void TelActionState::PsButtonLockSucceeded(TelActionContext &context) { Default(context); }
void TelActionState::PukRequired(TelActionContext &context) { Default(context); }
void TelActionState::RegisterNetScanInfoSucceeded(TelActionContext &context) { Default(context); }
void TelActionState::RemoveSimLock(TelActionContext &context) { Default(context); }
void TelActionState::Retry(TelActionContext &context) { Default(context); }
void TelActionState::Run(TelActionContext &context) { Default(context); }
void TelActionState::RunCSMode(TelActionContext &context) { Default(context); }
void TelActionState::RunDialogMode(TelActionContext &context) { Default(context); }
void TelActionState::SetApnDidFinished(TelActionContext &context) { Default(context); }
void TelActionState::SetApnSucceeded(TelActionContext &context) { Default(context); }
void TelActionState::SetDataRoamingPermissionSucceeded(TelActionContext &context) { Default(context); }
void TelActionState::SetPinProtectionFailed(TelActionContext &context) { Default(context); }
void TelActionState::SetPinProtectionSucceeded(TelActionContext &context) { Default(context); }
void TelActionState::SimDisabled(TelActionContext &context) { Default(context); }
void TelActionState::SimLockInfoUpdated(TelActionContext &context) { Default(context); }
void TelActionState::SimLockPermanentryBlocked(TelActionContext &context) { Default(context); }
void TelActionState::SimPermanentryBlocked(TelActionContext &context) { Default(context); }
void TelActionState::SimSettingsSelected(TelActionContext &context) { Default(context); }
void TelActionState::SimUnlocked(TelActionContext &context) { Default(context); }
void TelActionState::SmsMessageSelected(TelActionContext &context, const TelSmsMessage &message) { (void)message; Default(context); }
void TelActionState::SmsStatutsUpdateSucceeded(TelActionContext &context) { Default(context); }
void TelActionState::StartNetScanFailed(TelActionContext &context) { Default(context); }
void TelActionState::StartNetScanSucceeded(TelActionContext &context) { Default(context); }
void TelActionState::StateThrough(TelActionContext &context) { Default(context); }
void TelActionState::UnblockPinFailed(TelActionContext &context) { Default(context); }
void TelActionState::UnblockPinSucceeded(TelActionContext &context) { Default(context); }
void TelActionState::UnblockSimFailed(TelActionContext &context) { Default(context); }
void TelActionState::UnblockSimRequired(TelActionContext &context) { Default(context); }
void TelActionState::UnblockSimSucceeded(TelActionContext &context) { Default(context); }
void TelActionState::UnlockSimFailed(TelActionContext &context) { Default(context); }
void TelActionState::UnlockSimRequired(TelActionContext &context) { Default(context); }
void TelActionState::UnlockSimSuccceeded(TelActionContext &context) { Default(context); }
void TelActionState::UnlockSimSucceeded(TelActionContext &context) { Default(context); }
void TelActionState::UpdateCheckComVersionRequestFinished(TelActionContext &context, const bool &available) { (void)available; Default(context); }
void TelActionState::VerifyPinFailed(TelActionContext &context) { Default(context); }
void TelActionState::VerifyPinSucceeded(TelActionContext &context) { Default(context); }
void TelActionState::WwanSettingSucceeded(TelActionContext &context) { Default(context); }
void TelActionState::Default(TelActionContext &context) { (void)context; }

/* Forward declarations of all 82 state classes & extern instances */
namespace TelSettingsGuiStateMachineSm {

#define DECL_STATE_CLASS(Cls, Base) \
	class Cls : public Base { \
	public: \
		__attribute__((noinline)) Cls(const char *name, int stateId) : Base(name, stateId) {}

class OperatorSettingsBaseState : public TelSettingsGuiStateMachineSm_Default {
public:
	OperatorSettingsBaseState(const char *name, int stateId)
		: TelSettingsGuiStateMachineSm_Default(name, stateId) {}
	virtual void Entry(TelActionContext &context) { (void)context; }
	virtual void Exit(TelActionContext &context) { (void)context; }
	virtual void PlmnModeBitUpdated(TelActionContext &context, bool isManual);
};

class CodeInputDefaultState : public TelSettingsGuiStateMachineSm_Default {
public:
	CodeInputDefaultState(const char *name, int stateId)
		: TelSettingsGuiStateMachineSm_Default(name, stateId) {}
	virtual void Entry(TelActionContext &context) { (void)context; }
	virtual void Exit(TelActionContext &context) { (void)context; }
	virtual void Canceled(TelActionContext &context);
};

/* 0 */
DECL_STATE_CLASS(AbortNetScanState, OperatorSettingsBaseState)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void StartNetScanFailed(TelActionContext &context);
	virtual void StartNetScanSucceeded(TelActionContext &context);
};

/* 1 */
DECL_STATE_CLASS(ApnManualSettingState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void Canceled(TelActionContext &context);
	virtual void Enter(TelActionContext &context, const TelephonyOperator &apn);
	virtual void InitApnPushed(TelActionContext &context);
	virtual void InitApnSucceeded(TelActionContext &context);
	virtual void PageClosed(TelActionContext &context, const paf::string &pageId);
	virtual void SetApnDidFinished(TelActionContext &context);
};

/* 2 */
DECL_STATE_CLASS(ApnSettingState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void ApnDidChange(TelActionContext &context);
	virtual void ApnManualSelected(TelActionContext &context);
	virtual void Enter(TelActionContext &context, const TelephonyOperator &apn);
	virtual void GetApnListFinished(TelActionContext &context,
					const TelObjectList<TelOperatorApnInfo> &list,
					const TelephonyOperator &curApn, bool initialized);
	virtual void PageClosed(TelActionContext &context, const paf::string &pageId);
	virtual void SetApnDidFinished(TelActionContext &context);
};

/* 3 */
DECL_STATE_CLASS(ApnSettingInitConfirmDialogState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Accepted(TelActionContext &context);
	virtual void Canceled(TelActionContext &context);
};

/* 4 */
DECL_STATE_CLASS(ApnSettingWaitState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void InetDidDisconnect(TelActionContext &context);
	virtual void PsButtonLockSucceeded(TelActionContext &context);
	virtual void SetApnSucceeded(TelActionContext &context);
};

/* 6 */
DECL_STATE_CLASS(DataRoamingConfirmState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Accepted(TelActionContext &context);
	virtual void Canceled(TelActionContext &context);
	virtual void SetDataRoamingPermissionSucceeded(TelActionContext &context);
};

/* 7 */
DECL_STATE_CLASS(DeleteSmsCancelingState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void DeleteOneSmsMessageFailed(TelActionContext &context);
	virtual void DeleteOneSmsMessageSucceeded(TelActionContext &context, const TelSmsMessageId &messageId);
};

/* 8 */
DECL_STATE_CLASS(DeleteSmsConfirmState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Accepted(TelActionContext &context);
	virtual void Canceled(TelActionContext &context);
};

/* 9 */
DECL_STATE_CLASS(DeleteSmsMessagesCancelDialogState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Accepted(TelActionContext &context);
	virtual void Canceled(TelActionContext &context);
	virtual void DeleteOneSmsMessageFailed(TelActionContext &context);
	virtual void DeleteOneSmsMessageSucceeded(TelActionContext &context, const TelSmsMessageId &messageId);
	virtual void DeleteSmsMessagesSucceeded(TelActionContext &context);
};

/* 10 */
DECL_STATE_CLASS(DeleteSmsMessagesDialogState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void AbortDeleteProc(TelActionContext &context);
	virtual void Done(TelActionContext &context);
	virtual void StateThrough(TelActionContext &context);
};

/* 11 */
DECL_STATE_CLASS(DeleteSmsMessagesProcState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context) { (void)context; }
	virtual void AbortDeleteProc(TelActionContext &context);
	virtual void Canceled(TelActionContext &context);
	virtual void Continue(TelActionContext &context);
	virtual void DeleteOneSmsMessageFailed(TelActionContext &context);
	virtual void DeleteOneSmsMessageSucceeded(TelActionContext &context, const TelSmsMessageId &messageId);
	virtual void DeleteSmsMessagesSucceeded(TelActionContext &context);
};

/* 12 */
DECL_STATE_CLASS(DeleteSomeContentsErrorDialogState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Accepted(TelActionContext &context);
};

/* 13 */
DECL_STATE_CLASS(ErrorOccuredState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Accepted(TelActionContext &context);
};

/* 14 */
DECL_STATE_CLASS(ErrorOccurredDisableOskState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Accepted(TelActionContext &context);
	virtual void Canceled(TelActionContext &context) { (void)context; }
};

/* 16 */
DECL_STATE_CLASS(IncorrectNewPinCodeState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Accepted(TelActionContext &context);
	virtual void Canceled(TelActionContext &context) { (void)context; }
};

/* 17 */
DECL_STATE_CLASS(IncorrectNewPinCodeOnPinChangeState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Accepted(TelActionContext &context);
};

/* 18 */
DECL_STATE_CLASS(InitApnWaitState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void ErrorOccurred(TelActionContext &context);
	virtual void InetDidDisconnect(TelActionContext &context);
	virtual void PsButtonLockSucceeded(TelActionContext &context);
	virtual void SetApnSucceeded(TelActionContext &context);
};

/* 19 */
DECL_STATE_CLASS(InitialCheckState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context) { (void)context; }
	virtual void CheckSimConditionFinished(TelActionContext &context, int result);
	virtual void GeneralNetworkReady(TelActionContext &context);
	virtual void GeneralSetupReady(TelActionContext &context);
	virtual void GeneralStatusError(TelActionContext &context, int errorCode);
	virtual void GeneralStatusReady(TelActionContext &context);
};

/* 20 */
DECL_STATE_CLASS(InitialCheckOnDialogModeState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context) { (void)context; }
	virtual void CheckSimConditionFinished(TelActionContext &context, int result);
	virtual void ErrorOccurred(TelActionContext &context);
	virtual void GeneralNetworkReady(TelActionContext &context);
	virtual void GeneralSetupReady(TelActionContext &context);
	virtual void GeneralStatusError(TelActionContext &context, int errorCode);
	virtual void GeneralStatusReady(TelActionContext &context);
};

/* 21 */
DECL_STATE_CLASS(InitialCheck_CSState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context) { (void)context; }
	virtual void CheckSimConditionFinished(TelActionContext &context, int result);
	virtual void GeneralNetworkReady(TelActionContext &context);
	virtual void GeneralSetupReady(TelActionContext &context);
	virtual void GeneralStatusError(TelActionContext &context, int errorCode);
	virtual void GeneralStatusReady(TelActionContext &context);
};

/* 22 */
DECL_STATE_CLASS(InputCurrentPinCodeState, CodeInputDefaultState)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void Enter(TelActionContext &context, const TelPinCode &pin);
	virtual void Retry(TelActionContext &context);
};

/* 23 */
DECL_STATE_CLASS(InputNewPinCodeOnPinChangeState, CodeInputDefaultState)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void Enter(TelActionContext &context, const TelPinCode &pin);
};

/* 24 */
DECL_STATE_CLASS(InputNewPinCodeOnPukAuthState, CodeInputDefaultState)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void Enter(TelActionContext &context, const TelPinCode &pin);
};

/* 25 */
DECL_STATE_CLASS(NetworkTimOutState, OperatorSettingsBaseState)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context) { TelSettingsGuiStateMachineSm_Default::Exit(context); }
	virtual void Accepted(TelActionContext &context);
};

/* 26 */
DECL_STATE_CLASS(OpeMsgDetailState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void Done(TelActionContext &context);
	virtual void ErrorOccurred(TelActionContext &context) { (void)context; }
	virtual void OpeMsgDeleteError(TelActionContext &context, int errorCode);
	virtual void OpeMsgUpdateError(TelActionContext &context, int errorCode);
	virtual void PageClosed(TelActionContext &context, const paf::string &pageId);
};

/* 27 */
DECL_STATE_CLASS(OpeMsgDetail2State, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void ErrorOccurred(TelActionContext &context) { context.getOwner().NotifyPageChanged("network_settings"); }
	virtual void GeneralStatusError(TelActionContext &context, int errorCode);
	virtual void OpeMsgDeleteError(TelActionContext &context, int errorCode);
	virtual void OpeMsgUpdateError(TelActionContext &context, int errorCode);
	virtual void PageClosed(TelActionContext &context, const paf::string &pageId);
};

/* 28 */
DECL_STATE_CLASS(OpeMsgListState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void DeleteSmsMessagesRequest(TelActionContext &context, const TelObjectList<TelSmsMessageId> &list);
	virtual void ErrorOccurred(TelActionContext &context) { (void)context; }
	virtual void OpeMsgDeleteError(TelActionContext &context, int errorCode);
	virtual void PageClosed(TelActionContext &context, const paf::string &pageId);
	virtual void SmsMessageSelected(TelActionContext &context, const TelSmsMessage &message);
};

/* 29 */
DECL_STATE_CLASS(OpeMsgList2State, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void DeleteSmsMessagesRequest(TelActionContext &context, const TelObjectList<TelSmsMessageId> &list);
	virtual void ErrorOccurred(TelActionContext &context) { (void)context; }
	virtual void GeneralStatusError(TelActionContext &context, int errorCode);
	virtual void OpeMsgDeleteError(TelActionContext &context, int errorCode);
	virtual void PageClosed(TelActionContext &context, const paf::string &pageId);
	virtual void SmsMessageSelected(TelActionContext &context, const TelSmsMessage &message);
};

/* 30 */
DECL_STATE_CLASS(OperatorNotFoundState, OperatorSettingsBaseState)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context) { TelSettingsGuiStateMachineSm_Default::Exit(context); }
	virtual void Accepted(TelActionContext &context);
};

/* 31 */
DECL_STATE_CLASS(OperatorSearchState, OperatorSettingsBaseState)
	virtual void Entry(TelActionContext &context) { TelSettingsGuiStateMachineSm_Default::Entry(context); }
	virtual void Canceled(TelActionContext &context);
	virtual void CannotConnect(TelActionContext &context);
	virtual void Done(TelActionContext &context);
	virtual void StateThrough(TelActionContext &context);
};

/* 32 */
DECL_STATE_CLASS(OperatorSearchResultState, OperatorSettingsBaseState)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void CannotConnect(TelActionContext &context);
	virtual void CurrentOperatorSelected(TelActionContext &context, const TelNetScanInfo &info);
	virtual void HomeOperatorSelected(TelActionContext &context, const TelNetScanInfo &info);
	virtual void OperatorSelected(TelActionContext &context, const TelNetScanInfo &info);
	virtual void PageClosed(TelActionContext &context, const paf::string &pageId);
	virtual void RegisterNetScanInfoSucceeded(TelActionContext &context);
};

/* 33 */
DECL_STATE_CLASS(OperatorSearchingState, OperatorSettingsBaseState)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context) { TelSettingsGuiStateMachineSm_Default::Exit(context); }
	virtual void Canceled(TelActionContext &context);
	virtual void Done(TelActionContext &context);
	virtual void GetNetRegInfoFinished(TelActionContext &context, const TelNetworkInfo &info);
	virtual void GetSavedNetRegInfoFinished(TelActionContext &context, const TelNetworkInfo &info);
	virtual void IsManualNetworkSelectoinJobFinished(TelActionContext &context, bool isManual);
	virtual void OperatorFound(TelActionContext &context, const TelObjectList<TelNetScanInfo> &list);
	virtual void OperatorNotFound(TelActionContext &context);
	virtual void StartNetScanFailed(TelActionContext &context);
	virtual void StartNetScanSucceeded(TelActionContext &context);
};

/* 34 */
DECL_STATE_CLASS(OperatorSettingDialogState, OperatorSettingsBaseState)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context) { TelSettingsGuiStateMachineSm_Default::Exit(context); }
	virtual void Accepted(TelActionContext &context);
	virtual void Canceled(TelActionContext &context);
};

/* 36 */
DECL_STATE_CLASS(OperatorSettingsTopState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void Canceled(TelActionContext &context) { (void)context; }
	virtual void CannotConnect(TelActionContext &context);
	virtual void Done(TelActionContext &context);
	virtual void OperatorAutoPushed(TelActionContext &context);
	virtual void OperatorManualPushed(TelActionContext &context);
	virtual void PageClosed(TelActionContext &context, const paf::string &pageId);
	virtual void PlmnModeBitUpdated(TelActionContext &context, bool isManual);
};

/* 37 */
DECL_STATE_CLASS(PinAuthState, CodeInputDefaultState)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void Enter(TelActionContext &context, const TelPinCode &pin);
};

/* 38 */
DECL_STATE_CLASS(PinAuthFailureDialogState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Accepted(TelActionContext &context);
};

/* 39 */
DECL_STATE_CLASS(PinAuthRetryDialogState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Accepted(TelActionContext &context);
};

/* 40 */
DECL_STATE_CLASS(PinAuthWaitState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void PinStatusChecked(TelActionContext &context, int status);
	virtual void VerifyPinFailed(TelActionContext &context);
	virtual void VerifyPinSucceeded(TelActionContext &context);
};

/* 41 */
DECL_STATE_CLASS(PinCodeChange2WaitState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void ChangePinCodeFailed(TelActionContext &context);
	virtual void ChangePinCodeSucceeded(TelActionContext &context);
	virtual void IncorrectPin(TelActionContext &context);
	virtual void PinStatusChecked(TelActionContext &context, int status);
};

/* 42 */
DECL_STATE_CLASS(PinCodeChangeStatusChceck1State, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void GetPinRemainFinished(TelActionContext &context, int remain);
};

/* 43 */
DECL_STATE_CLASS(PinCodeChangeStep1State, TelSettingsGuiStateMachineSm_Default)
	virtual void Exit(TelActionContext &context) { (void)context; }
	virtual void Canceled(TelActionContext &context);
	virtual void ChangePinCodeSucceeded(TelActionContext &context);
	virtual void PinAuthCanceled(TelActionContext &context);
	virtual void PinAuthorized(TelActionContext &context);
	virtual void PinNotRequired(TelActionContext &context);
	virtual void PukRequired(TelActionContext &context);
	virtual void Retry(TelActionContext &context);
	virtual void SimPermanentryBlocked(TelActionContext &context);
	virtual void StateThrough(TelActionContext &context);
};

/* 44 */
DECL_STATE_CLASS(PinCodeChangeStep2State, TelSettingsGuiStateMachineSm_Default)
	virtual void Exit(TelActionContext &context) { (void)context; }
	virtual void Canceled(TelActionContext &context);
	virtual void ChangePinCodeSucceeded(TelActionContext &context);
	virtual void PukRequired(TelActionContext &context);
	virtual void Retry(TelActionContext &context);
	virtual void StateThrough(TelActionContext &context);
};

/* 45 */
DECL_STATE_CLASS(PinCodeChangeWaitState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void ChangePinCodeFailed(TelActionContext &context);
	virtual void ChangePinCodeSucceeded(TelActionContext &context);
	virtual void PinStatusChecked(TelActionContext &context, int status);
};

/* 46 */
DECL_STATE_CLASS(PinCodeNotValidDialogState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Accepted(TelActionContext &context);
	virtual void Canceled(TelActionContext &context);
};

/* 47 */
DECL_STATE_CLASS(PinPukAuthState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void GetPinRemainFinished(TelActionContext &context, int remain);
	virtual void PinStatusChecked(TelActionContext &context, int status);
};

/* 48 */
DECL_STATE_CLASS(PinPukAuthEntryState, TelSettingsGuiStateMachineSm_Default)
	virtual void Exit(TelActionContext &context) { (void)context; }
	virtual void Canceled(TelActionContext &context);
	virtual void PinAuthorized(TelActionContext &context);
	virtual void PinNotRequired(TelActionContext &context);
	virtual void PinRequired(TelActionContext &context);
	virtual void PukRequired(TelActionContext &context);
	virtual void Retry(TelActionContext &context);
	virtual void SimPermanentryBlocked(TelActionContext &context);
	virtual void StateThrough(TelActionContext &context);
};

/* 49 */
DECL_STATE_CLASS(PinStatusCheck_ApnState, TelSettingsGuiStateMachineSm_Default)
	virtual void Exit(TelActionContext &context) { (void)context; }
	virtual void PinAuthCanceled(TelActionContext &context);
	virtual void PinAuthorized(TelActionContext &context);
	virtual void PinNotRequired(TelActionContext &context);
	virtual void SimPermanentryBlocked(TelActionContext &context);
	virtual void StateThrough(TelActionContext &context);
};

/* 50 */
DECL_STATE_CLASS(PnAuthWaitWithDialogState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void GeneralSetupReady(TelActionContext &context);
};

/* 51 */
DECL_STATE_CLASS(PukAuthState, CodeInputDefaultState)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void Enter(TelActionContext &context, const TelPukCode &puk);
};

/* 52 */
DECL_STATE_CLASS(PukAuthRetryDialogState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Accepted(TelActionContext &context);
	virtual void Canceled(TelActionContext &context) { (void)context; }
};

/* 53 */
DECL_STATE_CLASS(PukAuthWaitState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void IncorrectPin(TelActionContext &context);
	virtual void InvalidPin(TelActionContext &context);
	virtual void InvalidPuk(TelActionContext &context);
	virtual void PinStatusChecked(TelActionContext &context, int status);
	virtual void UnblockPinFailed(TelActionContext &context);
	virtual void UnblockPinSucceeded(TelActionContext &context);
};

/* 54 */
DECL_STATE_CLASS(ReinputNewPinCodeOnPinChangeState, CodeInputDefaultState)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void Enter(TelActionContext &context, const TelPinCode &pin);
};

/* 55 */
DECL_STATE_CLASS(ReinputNewPinCodeOnPukAuthState, CodeInputDefaultState)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void Enter(TelActionContext &context, const TelPinCode &pin);
};

/* 56 */
DECL_STATE_CLASS(SetNetRegisterAutoWaitState, OperatorSettingsBaseState)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void RegisterNetScanInfoSucceeded(TelActionContext &context);
};

/* 57 */
DECL_STATE_CLASS(SimPermanentryBlockedState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Accepted(TelActionContext &context);
	virtual void Canceled(TelActionContext &context) { (void)context; }
};

/* 58 */
DECL_STATE_CLASS(SimPinLockState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void GetPinRemainFinished(TelActionContext &context, int remain);
	virtual void Retry(TelActionContext &context);
};

/* 59 */
DECL_STATE_CLASS(SimPinLockEntryState, TelSettingsGuiStateMachineSm_Default)
	virtual void Exit(TelActionContext &context) { (void)context; }
	virtual void Canceled(TelActionContext &context);
	virtual void PinAuthCanceled(TelActionContext &context);
	virtual void PinAuthorized(TelActionContext &context);
	virtual void PinNotRequired(TelActionContext &context);
	virtual void PukRequired(TelActionContext &context);
	virtual void Retry(TelActionContext &context);
	virtual void SetPinProtectionSucceeded(TelActionContext &context);
	virtual void SimPermanentryBlocked(TelActionContext &context);
	virtual void StateThrough(TelActionContext &context);
};

/* 60 */
DECL_STATE_CLASS(SimPinLockInputState, CodeInputDefaultState)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void Enter(TelActionContext &context, const TelPinCode &pin);
};

/* 61 */
DECL_STATE_CLASS(SimPinLockWaitState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void PinStatusChecked(TelActionContext &context, int status);
	virtual void SetPinProtectionFailed(TelActionContext &context);
	virtual void SetPinProtectionSucceeded(TelActionContext &context);
};

/* 62 */
DECL_STATE_CLASS(SimPinSettingState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context) { (void)context; }
	virtual void CheckPermitSimCardLockRequestFinished(TelActionContext &context, const bool &permit);
};

/* 63 */
DECL_STATE_CLASS(SimPinSettingOpenGuiState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void Canceled(TelActionContext &context, int param);
	virtual void ChangePinCodePushed(TelActionContext &context);
	virtual void DisableSimPinLock(TelActionContext &context);
	virtual void Done(TelActionContext &context, int param);
	virtual void EnableSimPinLock(TelActionContext &context);
	virtual void PageClosed(TelActionContext &context, const paf::string &pageId);
	virtual void PinAuthCanceled(TelActionContext &context);
	virtual void SimPermanentryBlocked(TelActionContext &context);
};

/* 64 */
DECL_STATE_CLASS(TopState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void ApnSettingsSelected(TelActionContext &context);
	virtual void Canceled(TelActionContext &context) { (void)context; }
	virtual void CheckEnableApnSettingsFinished(TelActionContext &context, bool enable);
	virtual void DataRoamingCanceled(TelActionContext &context);
	virtual void DataRoamingPushed(TelActionContext &context, bool enable);
	virtual void DisableWwanPushed(TelActionContext &context);
	virtual void EnableWwanPushed(TelActionContext &context);
	virtual void HiddenCommandEnterd(TelActionContext &context);
	virtual void NetworkCanceled(TelActionContext &context) { (void)context; }
	virtual void OperatorSettingsSelected(TelActionContext &context);
	virtual void PageActivated(TelActionContext &context, const paf::string &pageId);
	virtual void PageOpened(TelActionContext &context, const paf::string &pageId);
	virtual void PinStatusCheckNg(TelActionContext &context) { (void)context; }
	virtual void SetDataRoamingPermissionSucceeded(TelActionContext &context) { (void)context; }
	virtual void SimSettingsSelected(TelActionContext &context);
	virtual void UpdateCheckComVersionRequestFinished(TelActionContext &context, const bool &available);
	virtual void WwanSettingSucceeded(TelActionContext &context);
};

/* 65 */
DECL_STATE_CLASS(TopPinStatusCheckState, TelSettingsGuiStateMachineSm_Default)
	virtual void Exit(TelActionContext &context) { (void)context; }
	virtual void PinAuthCanceled(TelActionContext &context);
	virtual void PinAuthorized(TelActionContext &context);
	virtual void PinNotRequired(TelActionContext &context);
	virtual void SimPermanentryBlocked(TelActionContext &context);
	virtual void StateThrough(TelActionContext &context);
};

/* 66 */
DECL_STATE_CLASS(Top_CSState, TopState)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void CheckSimConditionFinished(TelActionContext &context, int result);
	virtual void CheckSimLockStatusFinished(TelActionContext &context, int status);
	virtual void RemoveSimLock(TelActionContext &context);
};

/* 67 */
DECL_STATE_CLASS(UnblockSimCardFailureState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Accepted(TelActionContext &context);
};

/* 68 */
DECL_STATE_CLASS(UnblockSimCardInputState, CodeInputDefaultState)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void Enter(TelActionContext &context, const TelControlKey &key);
};

/* 69 */
DECL_STATE_CLASS(UnblockSimCardRetryState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Accepted(TelActionContext &context);
};

/* 70 */
DECL_STATE_CLASS(UnblockSimWaitState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void CheckSimLockStatusFinished(TelActionContext &context, int status);
	virtual void UnblockSimFailed(TelActionContext &context);
	virtual void UnblockSimSucceeded(TelActionContext &context);
};

/* 71 */
DECL_STATE_CLASS(UnlockSimState, TelSettingsGuiStateMachineSm_Default)
	virtual void Exit(TelActionContext &context) { (void)context; }
	virtual void Canceled(TelActionContext &context);
	virtual void SimLockPermanentryBlocked(TelActionContext &context);
	virtual void SimUnlocked(TelActionContext &context);
	virtual void StateThrough(TelActionContext &context);
};

/* 72 */
DECL_STATE_CLASS(UnlockSimEntryState, TelSettingsGuiStateMachineSm_Default)
	virtual void Exit(TelActionContext &context) { (void)context; }
	virtual void Canceled(TelActionContext &context);
	virtual void Retry(TelActionContext &context);
	virtual void SimLockPermanentryBlocked(TelActionContext &context);
	virtual void StateThrough(TelActionContext &context);
	virtual void UnblockSimRequired(TelActionContext &context);
	virtual void UnlockSimRequired(TelActionContext &context);
	virtual void UnlockSimSuccceeded(TelActionContext &context);
};

/* 73 */
DECL_STATE_CLASS(UnlockSimFailState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Accepted(TelActionContext &context);
};

/* 74 */
DECL_STATE_CLASS(UnlockSimInputState, CodeInputDefaultState)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void Enter(TelActionContext &context, const TelCarrierLockKey &key);
};

/* 75 */
DECL_STATE_CLASS(UnlockSimRetryState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Accepted(TelActionContext &context);
};

/* 76 */
DECL_STATE_CLASS(UnlockSimStatusCheckState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void CheckSimLockStatusFinished(TelActionContext &context, int status);
	virtual void GetSimUnblockRemainFinished(TelActionContext &context, int remain);
	virtual void GetSimUnlockRemainFinished(TelActionContext &context, int remain);
};

/* 77 */
DECL_STATE_CLASS(UnlockSimSucceededState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Accepted(TelActionContext &context);
};

/* 78 */
DECL_STATE_CLASS(UnlockSimWaitState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void CheckSimLockStatusFinished(TelActionContext &context, int status);
	virtual void UnlockSimFailed(TelActionContext &context);
	virtual void UnlockSimSucceeded(TelActionContext &context);
};

/* 79 */
DECL_STATE_CLASS(WaitNetworkReadyState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void GeneralNetworkReady(TelActionContext &context);
};

/* 80 */
DECL_STATE_CLASS(WaitRegisterNetScanInfoState, OperatorSettingsBaseState)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void CannotConnect(TelActionContext &context);
	virtual void GetNetRegInfoFinished(TelActionContext &context, const TelNetworkInfo &info);
	virtual void NetRegistrationUpdated(TelActionContext &context);
	virtual void NetworkConnectionTimeOut(TelActionContext &context);
	virtual void NetworkRegistered(TelActionContext &context);
	virtual void RegisterNetScanInfoSucceeded(TelActionContext &context);
};

/* 81 */
DECL_STATE_CLASS(WwanSettingWaitState, TelSettingsGuiStateMachineSm_Default)
	virtual void Entry(TelActionContext &context);
	virtual void Exit(TelActionContext &context);
	virtual void WwanSettingSucceeded(TelActionContext &context);
};

#undef DECL_STATE_CLASS

/* Static state instances in exact SMC alphabetical order (0..81) */
AbortNetScanState AbortNetScan("TelSettingsGuiStateMachineSm::AbortNetScan", 0);
ApnManualSettingState ApnManualSetting("TelSettingsGuiStateMachineSm::ApnManualSetting", 1);
ApnSettingState ApnSetting("TelSettingsGuiStateMachineSm::ApnSetting", 2);
ApnSettingInitConfirmDialogState ApnSettingInitConfirmDialog("TelSettingsGuiStateMachineSm::ApnSettingInitConfirmDialog", 3);
ApnSettingWaitState ApnSettingWait("TelSettingsGuiStateMachineSm::ApnSettingWait", 4);
CodeInputDefaultState CodeInputDefault("TelSettingsGuiStateMachineSm::CodeInputDefault", 5);
DataRoamingConfirmState DataRoamingConfirm("TelSettingsGuiStateMachineSm::DataRoamingConfirm", 6);
DeleteSmsCancelingState DeleteSmsCanceling("TelSettingsGuiStateMachineSm::DeleteSmsCanceling", 7);
DeleteSmsConfirmState DeleteSmsConfirm("TelSettingsGuiStateMachineSm::DeleteSmsConfirm", 8);
DeleteSmsMessagesCancelDialogState DeleteSmsMessagesCancelDialog("TelSettingsGuiStateMachineSm::DeleteSmsMessagesCancelDialog", 9);
DeleteSmsMessagesDialogState DeleteSmsMessagesDialog("TelSettingsGuiStateMachineSm::DeleteSmsMessagesDialog", 10);
DeleteSmsMessagesProcState DeleteSmsMessagesProc("TelSettingsGuiStateMachineSm::DeleteSmsMessagesProc", 11);
DeleteSomeContentsErrorDialogState DeleteSomeContentsErrorDialog("TelSettingsGuiStateMachineSm::DeleteSomeContentsErrorDialog", 12);
ErrorOccuredState ErrorOccured("TelSettingsGuiStateMachineSm::ErrorOccured", 13);
ErrorOccurredDisableOskState ErrorOccurredDisableOsk("TelSettingsGuiStateMachineSm::ErrorOccurredDisableOsk", 14);
IdleState Idle("TelSettingsGuiStateMachineSm::Idle", 15);
IncorrectNewPinCodeState IncorrectNewPinCode("TelSettingsGuiStateMachineSm::IncorrectNewPinCode", 16);
IncorrectNewPinCodeOnPinChangeState IncorrectNewPinCodeOnPinChange("TelSettingsGuiStateMachineSm::IncorrectNewPinCodeOnPinChange", 17);
InitApnWaitState InitApnWait("TelSettingsGuiStateMachineSm::InitApnWait", 18);
InitialCheckState InitialCheck("TelSettingsGuiStateMachineSm::InitialCheck", 19);
InitialCheckOnDialogModeState InitialCheckOnDialogMode("TelSettingsGuiStateMachineSm::InitialCheckOnDialogMode", 20);
InitialCheck_CSState InitialCheck_CS("TelSettingsGuiStateMachineSm::InitialCheck_CS", 21);
InputCurrentPinCodeState InputCurrentPinCode("TelSettingsGuiStateMachineSm::InputCurrentPinCode", 22);
InputNewPinCodeOnPinChangeState InputNewPinCodeOnPinChange("TelSettingsGuiStateMachineSm::InputNewPinCodeOnPinChange", 23);
InputNewPinCodeOnPukAuthState InputNewPinCodeOnPukAuth("TelSettingsGuiStateMachineSm::InputNewPinCodeOnPukAuth", 24);
NetworkTimOutState NetworkTimOut("TelSettingsGuiStateMachineSm::NetworkTimOut", 25);
OpeMsgDetailState OpeMsgDetail("TelSettingsGuiStateMachineSm::OpeMsgDetail", 26);
OpeMsgDetail2State OpeMsgDetail2("TelSettingsGuiStateMachineSm::OpeMsgDetail2", 27);
OpeMsgListState OpeMsgList("TelSettingsGuiStateMachineSm::OpeMsgList", 28);
OpeMsgList2State OpeMsgList2("TelSettingsGuiStateMachineSm::OpeMsgList2", 29);
OperatorNotFoundState OperatorNotFound("TelSettingsGuiStateMachineSm::OperatorNotFound", 30);
OperatorSearchState OperatorSearch("TelSettingsGuiStateMachineSm::OperatorSearch", 31);
OperatorSearchResultState OperatorSearchResult("TelSettingsGuiStateMachineSm::OperatorSearchResult", 32);
OperatorSearchingState OperatorSearching("TelSettingsGuiStateMachineSm::OperatorSearching", 33);
OperatorSettingDialogState OperatorSettingDialog("TelSettingsGuiStateMachineSm::OperatorSettingDialog", 34);
OperatorSettingsBaseState OperatorSettingsBase("TelSettingsGuiStateMachineSm::OperatorSettingsBase", 35);
OperatorSettingsTopState OperatorSettingsTop("TelSettingsGuiStateMachineSm::OperatorSettingsTop", 36);
PinAuthState PinAuth("TelSettingsGuiStateMachineSm::PinAuth", 37);
PinAuthFailureDialogState PinAuthFailureDialog("TelSettingsGuiStateMachineSm::PinAuthFailureDialog", 38);
PinAuthRetryDialogState PinAuthRetryDialog("TelSettingsGuiStateMachineSm::PinAuthRetryDialog", 39);
PinAuthWaitState PinAuthWait("TelSettingsGuiStateMachineSm::PinAuthWait", 40);
PinCodeChange2WaitState PinCodeChange2Wait("TelSettingsGuiStateMachineSm::PinCodeChange2Wait", 41);
PinCodeChangeStatusChceck1State PinCodeChangeStatusChceck1("TelSettingsGuiStateMachineSm::PinCodeChangeStatusChceck1", 42);
PinCodeChangeStep1State PinCodeChangeStep1("TelSettingsGuiStateMachineSm::PinCodeChangeStep1", 43);
PinCodeChangeStep2State PinCodeChangeStep2("TelSettingsGuiStateMachineSm::PinCodeChangeStep2", 44);
PinCodeChangeWaitState PinCodeChangeWait("TelSettingsGuiStateMachineSm::PinCodeChangeWait", 45);
PinCodeNotValidDialogState PinCodeNotValidDialog("TelSettingsGuiStateMachineSm::PinCodeNotValidDialog", 46);
PinPukAuthState PinPukAuth("TelSettingsGuiStateMachineSm::PinPukAuth", 47);
PinPukAuthEntryState PinPukAuthEntry("TelSettingsGuiStateMachineSm::PinPukAuthEntry", 48);
PinStatusCheck_ApnState PinStatusCheck_Apn("TelSettingsGuiStateMachineSm::PinStatusCheck_Apn", 49);
PnAuthWaitWithDialogState PnAuthWaitWithDialog("TelSettingsGuiStateMachineSm::PnAuthWaitWithDialog", 50);
PukAuthState PukAuth("TelSettingsGuiStateMachineSm::PukAuth", 51);
PukAuthRetryDialogState PukAuthRetryDialog("TelSettingsGuiStateMachineSm::PukAuthRetryDialog", 52);
PukAuthWaitState PukAuthWait("TelSettingsGuiStateMachineSm::PukAuthWait", 53);
ReinputNewPinCodeOnPinChangeState ReinputNewPinCodeOnPinChange("TelSettingsGuiStateMachineSm::ReinputNewPinCodeOnPinChange", 54);
ReinputNewPinCodeOnPukAuthState ReinputNewPinCodeOnPukAuth("TelSettingsGuiStateMachineSm::ReinputNewPinCodeOnPukAuth", 55);
SetNetRegisterAutoWaitState SetNetRegisterAutoWait("TelSettingsGuiStateMachineSm::SetNetRegisterAutoWait", 56);
SimPermanentryBlockedState SimPermanentryBlocked("TelSettingsGuiStateMachineSm::SimPermanentryBlocked", 57);
SimPinLockState SimPinLock("TelSettingsGuiStateMachineSm::SimPinLock", 58);
SimPinLockEntryState SimPinLockEntry("TelSettingsGuiStateMachineSm::SimPinLockEntry", 59);
SimPinLockInputState SimPinLockInput("TelSettingsGuiStateMachineSm::SimPinLockInput", 60);
SimPinLockWaitState SimPinLockWait("TelSettingsGuiStateMachineSm::SimPinLockWait", 61);
SimPinSettingState SimPinSetting("TelSettingsGuiStateMachineSm::SimPinSetting", 62);
SimPinSettingOpenGuiState SimPinSettingOpenGui("TelSettingsGuiStateMachineSm::SimPinSettingOpenGui", 63);
TopState Top("TelSettingsGuiStateMachineSm::Top", 64);
TopPinStatusCheckState TopPinStatusCheck("TelSettingsGuiStateMachineSm::TopPinStatusCheck", 65);
Top_CSState Top_CS("TelSettingsGuiStateMachineSm::Top_CS", 66);
UnblockSimCardFailureState UnblockSimCardFailure("TelSettingsGuiStateMachineSm::UnblockSimCardFailure", 67);
UnblockSimCardInputState UnblockSimCardInput("TelSettingsGuiStateMachineSm::UnblockSimCardInput", 68);
UnblockSimCardRetryState UnblockSimCardRetry("TelSettingsGuiStateMachineSm::UnblockSimCardRetry", 69);
UnblockSimWaitState UnblockSimWait("TelSettingsGuiStateMachineSm::UnblockSimWait", 70);
UnlockSimState UnlockSim("TelSettingsGuiStateMachineSm::UnlockSim", 71);
UnlockSimEntryState UnlockSimEntry("TelSettingsGuiStateMachineSm::UnlockSimEntry", 72);
UnlockSimFailState UnlockSimFail("TelSettingsGuiStateMachineSm::UnlockSimFail", 73);
UnlockSimInputState UnlockSimInput("TelSettingsGuiStateMachineSm::UnlockSimInput", 74);
UnlockSimRetryState UnlockSimRetry("TelSettingsGuiStateMachineSm::UnlockSimRetry", 75);
UnlockSimStatusCheckState UnlockSimStatusCheck("TelSettingsGuiStateMachineSm::UnlockSimStatusCheck", 76);
UnlockSimSucceededState UnlockSimSucceeded("TelSettingsGuiStateMachineSm::UnlockSimSucceeded", 77);
UnlockSimWaitState UnlockSimWait("TelSettingsGuiStateMachineSm::UnlockSimWait", 78);
WaitNetworkReadyState WaitNetworkReady("TelSettingsGuiStateMachineSm::WaitNetworkReady", 79);
WaitRegisterNetScanInfoState WaitRegisterNetScanInfo("TelSettingsGuiStateMachineSm::WaitRegisterNetScanInfo", 80);
WwanSettingWaitState WwanSettingWait("TelSettingsGuiStateMachineSm::WwanSettingWait", 81);

} /* namespace TelSettingsGuiStateMachineSm */

/* ========================================================================
 * TelSettingsGuiStateMachineSm_Default implementations
 * ======================================================================== */

void TelSettingsGuiStateMachineSm_Default::Entry(TelActionContext &context)
{
	context.getOwner().NotifyEvent(0x1001E);
}

void TelSettingsGuiStateMachineSm_Default::Exit(TelActionContext &context)
{
	context.getOwner().CloseDialog();
}

void TelSettingsGuiStateMachineSm_Default::Abort(TelActionContext &context) { (void)context; }

void TelSettingsGuiStateMachineSm_Default::ErrorOccurred(TelActionContext &context)
{
	context.getOwner().NotifyPageChanged("network_settings");
}

void TelSettingsGuiStateMachineSm_Default::ErrorOccurred(TelActionContext &context, int errorCode)
{
	TelAction &ctxt = context.getOwner();
	TelActionState &endState = context.getState();
	context.clearState();
	ctxt.SetLastError(errorCode);
	ctxt.SetInputLock(false, true);
	context.setState(endState);
	context.pushState(TelSettingsGuiStateMachineSm::ErrorOccured);
	context.getState().Entry(context);
}

void TelSettingsGuiStateMachineSm_Default::GeneralNetworkReady(TelActionContext &context) { (void)context; }

void TelSettingsGuiStateMachineSm_Default::GeneralStatusError(TelActionContext &context)
{
	context.getOwner().RequestGetGeneralLogicStatus();
}

void TelSettingsGuiStateMachineSm_Default::GeneralStatusError(TelActionContext &context, int errorCode)
{
	TelAction &ctxt = context.getOwner();
	if (errorCode == (int)0x801028B2) {
		ctxt.NotifyPageChanged("network_settings");
		return;
	}
	TelActionState &endState = context.getState();
	context.clearState();
	ctxt.SetLastError(errorCode);
	ctxt.SetInputLock(false, true);
	context.setState(endState);
	context.pushState(TelSettingsGuiStateMachineSm::ErrorOccured);
	context.getState().Entry(context);
}

void TelSettingsGuiStateMachineSm_Default::GeneralStatusNotReady(TelActionContext &context) { (void)context; }

void TelSettingsGuiStateMachineSm_Default::GetSimLockBlockTypeFinished(TelActionContext &context, int blockType)
{
	if (blockType == 1) {
		context.getOwner().NotifyPageChanged("network_settings");
	}
}

void TelSettingsGuiStateMachineSm_Default::NetRegistrationUpdated(TelActionContext &context) { (void)context; }
void TelSettingsGuiStateMachineSm_Default::PageActivated(TelActionContext &context, const paf::string &pageId) { (void)context; (void)pageId; }
void TelSettingsGuiStateMachineSm_Default::PageClosed(TelActionContext &context, const paf::string &pageId) { (void)context; (void)pageId; }
void TelSettingsGuiStateMachineSm_Default::PageDeactivated(TelActionContext &context, const paf::string &pageId) { (void)context; (void)pageId; }
void TelSettingsGuiStateMachineSm_Default::PageOpened(TelActionContext &context, const paf::string &pageId) { (void)context; (void)pageId; }
void TelSettingsGuiStateMachineSm_Default::SetApnSucceeded(TelActionContext &context) { (void)context; }

void TelSettingsGuiStateMachineSm_Default::SimDisabled(TelActionContext &context)
{
	context.getOwner().NotifyPageChanged("network_settings");
}

void TelSettingsGuiStateMachineSm_Default::SimLockInfoUpdated(TelActionContext &context)
{
	context.getOwner().RequestGetControlKeyState();
}

void TelSettingsGuiStateMachineSm_Default::SmsStatutsUpdateSucceeded(TelActionContext &context) { (void)context; }

void TelSettingsGuiStateMachineSm_Default::Default(TelActionContext &context)
{
	context.getOwner().Default();
}

/* ========================================================================
 * Concrete state transitions (all 82 states)
 * ======================================================================== */

namespace TelSettingsGuiStateMachineSm {

static void ShowHashDialog(TelAction &ctxt, SceUInt32 hash, const CommonGuiDialogLayout *layout)
{
	paf::IDParam id(hash);
	ctxt.ShowResourceDialog(id, layout);
}

static void TransitionTo(TelActionContext &context, TelActionState &next)
{
	context.getState().Exit(context);
	context.setState(next);
	context.getState().Entry(context);
}

static void PushTo(TelActionContext &context, TelActionState &next)
{
	context.pushState(next);
	context.getState().Entry(context);
}

/* Base helper states */
void OperatorSettingsBaseState::PlmnModeBitUpdated(TelActionContext &context, bool isManual)
{
	if (!isManual) {
		context.getState().Exit(context);
		context.popState();
		context.PlmnModeBitUpdated(isManual);
	} else {
		Default(context);
	}
}

void CodeInputDefaultState::Canceled(TelActionContext &context)
{
	context.getState().Exit(context);
	context.popState();
	context.Canceled();
}

/* [0] AbortNetScan */
void AbortNetScanState::Entry(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ctxt.RequestCancelNetScan();
	ctxt.SetInputLock(true, true);
}
void AbortNetScanState::Exit(TelActionContext &context) { context.getOwner().SetInputLock(false, true); }
void AbortNetScanState::StartNetScanFailed(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.Canceled(); }
void AbortNetScanState::StartNetScanSucceeded(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.Canceled(); }

/* [1] ApnManualSetting */
void ApnManualSettingState::Entry(TelActionContext &context) { context.getOwner().OpenApnSettings(); }
void ApnManualSettingState::Exit(TelActionContext &context) { context.getOwner().CloseApnSettings(); }
void ApnManualSettingState::Canceled(TelActionContext &context) { context.getState().Exit(context); context.popState(); }
void ApnManualSettingState::Enter(TelActionContext &context, const TelephonyOperator &apn)
{
	TelAction &ctxt = context.getOwner();
	TelActionState &endState = context.getState();
	context.clearState();
	ctxt.GetCurrentApn() = apn;
	context.setState(endState);
	PushTo(context, ApnSettingWait);
}
void ApnManualSettingState::InitApnPushed(TelActionContext &context) { PushTo(context, ApnSettingInitConfirmDialog); }
void ApnManualSettingState::InitApnSucceeded(TelActionContext &context) { context.getOwner().NotifyPageChanged(""); }
void ApnManualSettingState::PageClosed(TelActionContext &context, const paf::string &pageId)
{
	if (pageId == "telephony_apn_settings") {
		context.getState().Exit(context);
		context.popState();
		context.ApnDidChange();
	}
}
void ApnManualSettingState::SetApnDidFinished(TelActionContext &context)
{
	context.getState().Exit(context);
	context.popState();
	context.ApnDidChange();
}

/* [2] ApnSetting */
void ApnSettingState::Entry(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ctxt.OpenApnList();
	ctxt.RequestGetApnInfoList();
}
void ApnSettingState::Exit(TelActionContext &context) { context.getOwner().CloseApnList(); }
void ApnSettingState::ApnDidChange(TelActionContext &context) { context.getOwner().RequestGetApnInfoList(); }
void ApnSettingState::ApnManualSelected(TelActionContext &context) { PushTo(context, ApnManualSetting); }
void ApnSettingState::Enter(TelActionContext &context, const TelephonyOperator &apn)
{
	TelAction &ctxt = context.getOwner();
	TelActionState &endState = context.getState();
	context.clearState();
	ctxt.GetCurrentApn() = apn;
	context.setState(endState);
	PushTo(context, ApnSettingWait);
}
void ApnSettingState::GetApnListFinished(TelActionContext &context,
					 const TelObjectList<TelOperatorApnInfo> &list,
					 const TelephonyOperator &curApn, bool initialized)
{
	context.getOwner().UpdateApnList(list, curApn, initialized);
}
void ApnSettingState::PageClosed(TelActionContext &context, const paf::string &pageId)
{
	if (pageId == "telephony_apn_list") {
		context.getState().Exit(context);
		context.popState();
	}
}
void ApnSettingState::SetApnDidFinished(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	context.getState().Exit(context);
	context.clearState();
	ctxt.NotifyPageChanged("");
	context.popState();
}

/* [3] ApnSettingInitConfirmDialog */
void ApnSettingInitConfirmDialogState::Entry(TelActionContext &context)
{
	ShowHashDialog(context.getOwner(), 0x226FFBE6U, &SceCommonGuiDialog_92752DE2);
}
void ApnSettingInitConfirmDialogState::Accepted(TelActionContext &context) { TransitionTo(context, InitApnWait); }
void ApnSettingInitConfirmDialogState::Canceled(TelActionContext &context) { context.getState().Exit(context); context.popState(); }

/* [4] ApnSettingWait */
void ApnSettingWaitState::Entry(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ShowHashDialog(ctxt, 0x632B6733U, &SceCommonGuiDialog_2A68B4A4);
	ctxt.SetPsButtonLock(true);
}
void ApnSettingWaitState::Exit(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ctxt.CloseDialog();
	ctxt.SetPsButtonLock(false);
}
void ApnSettingWaitState::InetDidDisconnect(TelActionContext &context)
{
	context.getState().Exit(context);
	context.popState();
	context.SetApnDidFinished();
}
void ApnSettingWaitState::PsButtonLockSucceeded(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	TelephonyOperator apn(ctxt.GetCurrentApn());
	ctxt.RequestSetApnInfo(apn);
}
void ApnSettingWaitState::SetApnSucceeded(TelActionContext &context)
{
	context.getOwner().RequestReleasePdpContext();
}

/* [6] DataRoamingConfirm */
void DataRoamingConfirmState::Entry(TelActionContext &context)
{
	ShowHashDialog(context.getOwner(), 0xAE9D9440U, &SceCommonGuiDialog_92752DE2);
}
void DataRoamingConfirmState::Accepted(TelActionContext &context) { context.getOwner().RequestSetDataRoaming(true); }
void DataRoamingConfirmState::Canceled(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.DataRoamingCanceled(); }
void DataRoamingConfirmState::SetDataRoamingPermissionSucceeded(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.SetDataRoamingPermissionSucceeded(); }

/* [7] DeleteSmsCanceling */
void DeleteSmsCancelingState::Entry(TelActionContext &context)
{
	ShowHashDialog(context.getOwner(), 0x632B6733U, &SceCommonGuiDialog_2A68B4A4);
}
void DeleteSmsCancelingState::DeleteOneSmsMessageFailed(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.Done(); }
void DeleteSmsCancelingState::DeleteOneSmsMessageSucceeded(TelActionContext &context, const TelSmsMessageId &messageId)
{
	TelAction &ctxt = context.getOwner();
	context.getState().Exit(context);
	context.clearState();
	ctxt.UpdateOperatorMessage(messageId);
	context.popState();
	context.Done();
}

/* [8] DeleteSmsConfirm */
void DeleteSmsConfirmState::Entry(TelActionContext &context)
{
	ShowHashDialog(context.getOwner(), 0x563CED8EU, &SceCommonGuiDialog_92752DE2);
}
void DeleteSmsConfirmState::Accepted(TelActionContext &context) { TransitionTo(context, DeleteSmsMessagesDialog); }
void DeleteSmsConfirmState::Canceled(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.Canceled(); }

/* [9] DeleteSmsMessagesCancelDialog */
void DeleteSmsMessagesCancelDialogState::Entry(TelActionContext &context)
{
	ShowHashDialog(context.getOwner(), 0x856D442CU, &SceCommonGuiDialog_6CD802FC);
}
void DeleteSmsMessagesCancelDialogState::Accepted(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.AbortDeleteProc(); }
void DeleteSmsMessagesCancelDialogState::Canceled(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.Continue(); }
void DeleteSmsMessagesCancelDialogState::DeleteOneSmsMessageFailed(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	if (ctxt.OnSmsDeleteFailed()) {
		ctxt.UpdateProgressDialog(ctxt.GetDeleteDoneCount());
	} else {
		Default(context);
	}
}
void DeleteSmsMessagesCancelDialogState::DeleteOneSmsMessageSucceeded(TelActionContext &context, const TelSmsMessageId &messageId)
{
	TelAction &ctxt = context.getOwner();
	if (ctxt.OnSmsDeleteSucceeded()) {
		ctxt.UpdateProgressDialog(ctxt.GetDeleteDoneCount());
		ctxt.UpdateOperatorMessage(messageId);
	} else {
		Default(context);
	}
}
void DeleteSmsMessagesCancelDialogState::DeleteSmsMessagesSucceeded(TelActionContext &context)
{
	context.getState().Exit(context);
	context.popState();
	context.DeleteSmsMessagesSucceeded();
}

/* [10] DeleteSmsMessagesDialog */
void DeleteSmsMessagesDialogState::Entry(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ctxt.OpenProgressDialog(ctxt.GetDeleteTotalCount());
	ctxt.NotifyEvent(0x1001E);
	ctxt.SetPsButtonLock(true);
}
void DeleteSmsMessagesDialogState::Exit(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ctxt.CloseProgressDialog();
	ctxt.GetDeleteMessageIdList().clear();
	ctxt.SetDeleteTotalCount(0);
	ctxt.SetDeleteDoneCount(0);
	ctxt.SetDeleteFailedCount(0);
	ctxt.SetIsDeletingSms(false);
	ctxt.SetPsButtonLock(false);
}
void DeleteSmsMessagesDialogState::AbortDeleteProc(TelActionContext &context)
{
	if (context.getOwner().IsDeletingSms()) {
		TransitionTo(context, DeleteSmsCanceling);
	} else {
		context.getState().Exit(context);
		context.popState();
		context.Done();
	}
}
void DeleteSmsMessagesDialogState::Done(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.Done(); }
void DeleteSmsMessagesDialogState::StateThrough(TelActionContext &context) { PushTo(context, DeleteSmsMessagesProc); }

/* [11] DeleteSmsMessagesProc */
static inline void PopAndDeleteNextSms(TelAction &ctxt)
{
	paf::vector<TelSmsMessageId> &list = ctxt.GetDeleteMessageIdVec();
	TelSmsMessageId id = list[list.size() - 1];
	list.pop_back();
	ctxt.RequestDeleteSmsMessage(id);
}

void DeleteSmsMessagesProcState::Entry(TelActionContext &context)
{
	PopAndDeleteNextSms(context.getOwner());
}
void DeleteSmsMessagesProcState::AbortDeleteProc(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.AbortDeleteProc(); }
void DeleteSmsMessagesProcState::Canceled(TelActionContext &context) { PushTo(context, DeleteSmsMessagesCancelDialog); }
void DeleteSmsMessagesProcState::Continue(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	if (TelObjectList<TelSmsMessageId>(ctxt.GetDeleteMessageIdList()).size() != 0 &&
	    !ctxt.IsDeletingSms()) {
		PopAndDeleteNextSms(ctxt);
	} else if (TelObjectList<TelSmsMessageId>(ctxt.GetDeleteMessageIdList()).size() != 0 &&
		   ctxt.IsDeletingSms()) {
	} else {
		context.getState().Exit(context);
		context.popState();
		context.Done();
	}
}
void DeleteSmsMessagesProcState::DeleteOneSmsMessageFailed(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	if (ctxt.OnSmsDeleteFailed()) {
		PopAndDeleteNextSms(ctxt);
		ctxt.UpdateProgressDialog(ctxt.GetDeleteDoneCount());
	} else {
		ctxt.UpdateProgressDialog(ctxt.GetDeleteDoneCount());
	}
}
void DeleteSmsMessagesProcState::DeleteOneSmsMessageSucceeded(TelActionContext &context, const TelSmsMessageId &messageId)
{
	TelAction &ctxt = context.getOwner();
	if (ctxt.OnSmsDeleteSucceeded()) {
		PopAndDeleteNextSms(ctxt);
		ctxt.UpdateProgressDialog(ctxt.GetDeleteDoneCount());
		ctxt.UpdateOperatorMessage(messageId);
	} else {
		ctxt.UpdateProgressDialog(ctxt.GetDeleteDoneCount());
		ctxt.UpdateOperatorMessage(messageId);
	}
}
void DeleteSmsMessagesProcState::DeleteSmsMessagesSucceeded(TelActionContext &context)
{
	if (context.getOwner().GetDeleteFailedCount() != 0) {
		TransitionTo(context, DeleteSomeContentsErrorDialog);
	} else {
		context.getState().Exit(context);
		context.popState();
		context.Done();
	}
}

/* [12] DeleteSomeContentsErrorDialog */
void DeleteSomeContentsErrorDialogState::Entry(TelActionContext &context)
{
	ShowHashDialog(context.getOwner(), 0x999697AEU, &SceCommonGuiDialog_AF75CA6D);
}
void DeleteSomeContentsErrorDialogState::Accepted(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.Done(); }

/* [13] ErrorOccured */
void ErrorOccuredState::Entry(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ctxt.ShowErrorDialog(ctxt.GetLastError());
}
void ErrorOccuredState::Accepted(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.ErrorOccurred(); }

/* [14] ErrorOccurredDisableOsk */
void ErrorOccurredDisableOskState::Entry(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ctxt.ShowErrorDialog(ctxt.GetLastError());
	ctxt.UpdatePinPukInput(0);
}
void ErrorOccurredDisableOskState::Accepted(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.ErrorOccurred(); }

/* [15] Idle */
void IdleState::Run(TelActionContext &context) { TransitionTo(context, InitialCheck); }
void IdleState::RunCSMode(TelActionContext &context) { TransitionTo(context, InitialCheck_CS); }
void IdleState::RunDialogMode(TelActionContext &context) { TransitionTo(context, InitialCheckOnDialogMode); }

/* [16] IncorrectNewPinCode */
void IncorrectNewPinCodeState::Entry(TelActionContext &context)
{
	ShowHashDialog(context.getOwner(), 0x4CD50841U, &SceCommonGuiDialog_AF75CA6D);
}
void IncorrectNewPinCodeState::Accepted(TelActionContext &context) { TransitionTo(context, InputNewPinCodeOnPukAuth); }

/* [17] IncorrectNewPinCodeOnPinChange */
void IncorrectNewPinCodeOnPinChangeState::Entry(TelActionContext &context)
{
	ShowHashDialog(context.getOwner(), 0xAE9D9440U, &SceCommonGuiDialog_92752DE2);
}
void IncorrectNewPinCodeOnPinChangeState::Accepted(TelActionContext &context) { context.getOwner().RequestSetDataRoaming(true); }

/* [18] InitApnWait */
void InitApnWaitState::Entry(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ShowHashDialog(ctxt, 0x632B6733U, &SceCommonGuiDialog_2A68B4A4);
	ctxt.SetPsButtonLock(true);
}
void InitApnWaitState::Exit(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ctxt.CloseDialog();
	ctxt.SetPsButtonLock(false);
}
void InitApnWaitState::ErrorOccurred(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.ErrorOccurred(); }
void InitApnWaitState::InetDidDisconnect(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.InitApnSucceeded(); }
void InitApnWaitState::PsButtonLockSucceeded(TelActionContext &context) { context.getOwner().RequestInitApnInfo(); }
void InitApnWaitState::SetApnSucceeded(TelActionContext &context) { context.getOwner().RequestReleasePdpContext(); }

/* [19] InitialCheck */
void InitialCheckState::Entry(TelActionContext &context) { context.getOwner().RequestGetGeneralLogicStatus(); }
void InitialCheckState::CheckSimConditionFinished(TelActionContext &context, int result)
{
	TelAction &ctxt = context.getOwner();
	if (result == (int)0x80102822) {
		TelActionState &endState = context.getState();
		context.clearState();
		ctxt.SetLastError(result);
		context.setState(endState);
		PushTo(context, ErrorOccured);
	} else if (result == 0) {
		TransitionTo(context, Top);
	} else if (result == (int)0x80102828) {
		TelActionState &endState = context.getState();
		context.clearState();
		ctxt.SetLastError(result);
		context.setState(endState);
		PushTo(context, ErrorOccured);
	} else if (result == (int)0x8010282B) {
		TelActionState &endState = context.getState();
		context.clearState();
		ctxt.SetLastError(result);
		context.setState(endState);
		PushTo(context, ErrorOccured);
	} else if (result == (int)0x80102827) {
		TelActionState &endState = context.getState();
		context.clearState();
		ctxt.SetLastError(result);
		context.setState(endState);
		PushTo(context, ErrorOccured);
	} else {
		Default(context);
	}
}
void InitialCheckState::GeneralNetworkReady(TelActionContext &context) { context.getOwner().RequestCheckSimCondition(); }
void InitialCheckState::GeneralSetupReady(TelActionContext &context) { context.getOwner().RequestCheckSimCondition(); }
void InitialCheckState::GeneralStatusError(TelActionContext &context, int errorCode)
{
	TelAction &ctxt = context.getOwner();
	if (errorCode == (int)0x801028B2) {
		ctxt.NotifyPageChanged("network_settings");
		return;
	}
	TelActionState &endState = context.getState();
	context.clearState();
	ctxt.SetLastError(errorCode);
	ctxt.SetInputLock(false, true);
	context.setState(endState);
	context.pushState(ErrorOccured);
	context.getState().Entry(context);
}
void InitialCheckState::GeneralStatusReady(TelActionContext &context) { context.getOwner().RequestCheckSimCondition(); }

/* [20] InitialCheckOnDialogMode */
void InitialCheckOnDialogModeState::Entry(TelActionContext &context) { context.getOwner().RequestGetGeneralLogicStatus(); }
void InitialCheckOnDialogModeState::CheckSimConditionFinished(TelActionContext &context, int result)
{
	TelAction &ctxt = context.getOwner();
	if (result == (int)0x80102822) {
		TelActionState &endState = context.getState();
		context.clearState();
		ctxt.SetLastError(result);
		context.setState(endState);
		PushTo(context, ErrorOccured);
	} else if (result == 0) {
		TransitionTo(context, OpeMsgList2);
	} else if (result == (int)0x80102828) {
		TelActionState &endState = context.getState();
		context.clearState();
		ctxt.SetLastError(result);
		context.setState(endState);
		PushTo(context, ErrorOccured);
	} else if (result == (int)0x8010282B) {
		TelActionState &endState = context.getState();
		context.clearState();
		ctxt.SetLastError(result);
		context.setState(endState);
		PushTo(context, ErrorOccured);
	} else if (result == (int)0x80102827) {
		TelActionState &endState = context.getState();
		context.clearState();
		ctxt.SetLastError(result);
		context.setState(endState);
		PushTo(context, ErrorOccured);
	} else {
		Default(context);
	}
}
void InitialCheckOnDialogModeState::ErrorOccurred(TelActionContext &context) { context.getOwner().CloseAllPages(); }
void InitialCheckOnDialogModeState::GeneralNetworkReady(TelActionContext &context) { context.getOwner().RequestCheckSimCondition(); }
void InitialCheckOnDialogModeState::GeneralSetupReady(TelActionContext &context) { context.getOwner().RequestCheckSimCondition(); }
void InitialCheckOnDialogModeState::GeneralStatusError(TelActionContext &context, int errorCode)
{
	TelAction &ctxt = context.getOwner();
	if (errorCode == (int)0x801028B2) {
		ctxt.RequestCheckSimCondition();
	} else if (errorCode == (int)0x801028B3) {
		TelActionState &endState = context.getState();
		context.clearState();
		ctxt.SetLastError(errorCode);
		context.setState(endState);
		context.pushState(ErrorOccured);
		context.getState().Entry(context);
	} else {
		ctxt.CloseAllPages();
	}
}
void InitialCheckOnDialogModeState::GeneralStatusReady(TelActionContext &context) { context.getOwner().RequestCheckSimCondition(); }

/* [21] InitialCheck_CS */
void InitialCheck_CSState::Entry(TelActionContext &context) { context.getOwner().RequestGetGeneralLogicStatus(); }
void InitialCheck_CSState::CheckSimConditionFinished(TelActionContext &context, int result) { (void)result; TransitionTo(context, Top_CS); }
void InitialCheck_CSState::GeneralNetworkReady(TelActionContext &context) { context.getOwner().RequestCheckSimCondition(); }
void InitialCheck_CSState::GeneralSetupReady(TelActionContext &context) { context.getOwner().RequestCheckSimCondition(); }
void InitialCheck_CSState::GeneralStatusError(TelActionContext &context, int errorCode)
{
	if (errorCode == (int)0x801028B2) {
		TransitionTo(context, Top_CS);
	} else {
		TelSettingsGuiStateMachineSm_Default::GeneralStatusError(context, errorCode);
	}
}
void InitialCheck_CSState::GeneralStatusReady(TelActionContext &context) { context.getOwner().RequestCheckSimCondition(); }

/* [22] InputCurrentPinCode */
void InputCurrentPinCodeState::Entry(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ctxt.OpenPinPukInput(0x9485B54CU, 1, ctxt.GetRemainCount());
}
void InputCurrentPinCodeState::Exit(TelActionContext &context) { context.getOwner().ClosePinPukInput(); }
void InputCurrentPinCodeState::Enter(TelActionContext &context, const TelPinCode &pin)
{
	TelAction &ctxt = context.getOwner();
	context.getState().Exit(context);
	context.clearState();
	ctxt.GetPin1() = pin;
	context.setState(PinCodeChangeWait);
	context.getState().Entry(context);
}
void InputCurrentPinCodeState::Retry(TelActionContext &context) { context.getOwner().UpdatePinPukInput(0x9485B54CU); }

/* [23] InputNewPinCodeOnPinChange */
void InputNewPinCodeOnPinChangeState::Entry(TelActionContext &context) { context.getOwner().OpenPinPukInput(0xAAE9E15DU, 1, 0); }
void InputNewPinCodeOnPinChangeState::Exit(TelActionContext &context) { context.getOwner().ClosePinPukInput(); }
void InputNewPinCodeOnPinChangeState::Enter(TelActionContext &context, const TelPinCode &pin)
{
	TelAction &ctxt = context.getOwner();
	context.getState().Exit(context);
	context.clearState();
	ctxt.GetPin2() = pin;
	context.setState(ReinputNewPinCodeOnPinChange);
	context.getState().Entry(context);
}

/* [24] InputNewPinCodeOnPukAuth */
void InputNewPinCodeOnPukAuthState::Entry(TelActionContext &context) { context.getOwner().OpenPinPukInput(0xAAE9E15DU, 1, 0); }
void InputNewPinCodeOnPukAuthState::Exit(TelActionContext &context) { context.getOwner().ClosePinPukInput(); }
void InputNewPinCodeOnPukAuthState::Enter(TelActionContext &context, const TelPinCode &pin)
{
	TelAction &ctxt = context.getOwner();
	context.getState().Exit(context);
	context.clearState();
	ctxt.GetPin1() = pin;
	context.setState(ReinputNewPinCodeOnPukAuth);
	context.getState().Entry(context);
}

/* [25] NetworkTimOut */
void NetworkTimOutState::Entry(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ShowHashDialog(ctxt, 0xCE7F88BEU, &SceCommonGuiDialog_AF75CA6D);
	ctxt.RequestRestoreNetSelectionMode();
}
void NetworkTimOutState::Accepted(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.CannotConnect(); }

/* [26] OpeMsgDetail */
void OpeMsgDetailState::Entry(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	TelSmsMessage copy(ctxt.GetSelectedSmsMessage());
	ctxt.OpenOperatorMessageDetail(copy);
}
void OpeMsgDetailState::Exit(TelActionContext &context) { context.getOwner().CloseOperatorMessageDetail(); }
void OpeMsgDetailState::Done(TelActionContext &context) { context.getOwner().NotifyPageChanged(""); }
void OpeMsgDetailState::OpeMsgDeleteError(TelActionContext &context, int errorCode)
{
	TelActionState &endState = context.getState();
	context.clearState();
	context.getOwner().SetLastError(errorCode);
	context.setState(endState);
	PushTo(context, ErrorOccured);
}
void OpeMsgDetailState::OpeMsgUpdateError(TelActionContext &context, int errorCode)
{
	TelActionState &endState = context.getState();
	context.clearState();
	context.getOwner().SetLastError(errorCode);
	context.setState(endState);
	PushTo(context, ErrorOccured);
}
void OpeMsgDetailState::PageClosed(TelActionContext &context, const paf::string &pageId)
{
	if (pageId == "telephony_operator_message_detail") {
		context.getState().Exit(context);
		context.popState();
	}
}

/* [27] OpeMsgDetail2 */
void OpeMsgDetail2State::Entry(TelActionContext &context) { (void)context; }
void OpeMsgDetail2State::Exit(TelActionContext &context) { (void)context; }
void OpeMsgDetail2State::GeneralStatusError(TelActionContext &context, int errorCode)
{
	if (errorCode == (int)0x801028B2) {
		context.getOwner().RequestCheckSimCondition();
	} else {
		TelSettingsGuiStateMachineSm_Default::GeneralStatusError(context, errorCode);
	}
}
void OpeMsgDetail2State::OpeMsgDeleteError(TelActionContext &context, int errorCode)
{
	(void)errorCode;
	Default(context);
}
void OpeMsgDetail2State::OpeMsgUpdateError(TelActionContext &context, int errorCode)
{
	(void)errorCode;
	Default(context);
}
void OpeMsgDetail2State::PageClosed(TelActionContext &context, const paf::string &pageId)
{
	(void)context;
	(void)pageId;
}

/* [28] OpeMsgList */
void OpeMsgListState::Entry(TelActionContext &context) { context.getOwner().OpenOperatorMessage(); }
void OpeMsgListState::Exit(TelActionContext &context) { context.getOwner().CloseOperatorMessage(); }
void OpeMsgListState::DeleteSmsMessagesRequest(TelActionContext &context, const TelObjectList<TelSmsMessageId> &list)
{
	TelAction &ctxt = context.getOwner();
	TelActionState &endState = context.getState();
	context.clearState();
	ctxt.GetDeleteMessageIdList() = list;
	ctxt.SetDeleteTotalCount((int)static_cast<const paf::vector<TelSmsMessageId> *>(&list)->size());
	context.setState(endState);
	PushTo(context, DeleteSmsConfirm);
}
void OpeMsgListState::OpeMsgDeleteError(TelActionContext &context, int errorCode)
{
	TelActionState &endState = context.getState();
	context.clearState();
	context.getOwner().SetLastError(errorCode);
	context.setState(endState);
	PushTo(context, ErrorOccured);
}
void OpeMsgListState::PageClosed(TelActionContext &context, const paf::string &pageId)
{
	if (pageId == "telephony_operator_message") {
		context.getState().Exit(context);
		context.popState();
	}
}
void OpeMsgListState::SmsMessageSelected(TelActionContext &context, const TelSmsMessage &message)
{
	TelAction &ctxt = context.getOwner();
	TelActionState &endState = context.getState();
	context.clearState();
	ctxt.GetSelectedSmsMessage() = message;
	ctxt.RequestMarkSmsAsRead(message);
	context.setState(endState);
	PushTo(context, OpeMsgDetail);
}

/* [29] OpeMsgList2 */
void OpeMsgList2State::Entry(TelActionContext &context) { context.getOwner().OpenOperatorMessage(); }
void OpeMsgList2State::Exit(TelActionContext &context) { context.getOwner().CloseOperatorMessage(); }
void OpeMsgList2State::DeleteSmsMessagesRequest(TelActionContext &context, const TelObjectList<TelSmsMessageId> &list)
{
	TelAction &ctxt = context.getOwner();
	TelActionState &endState = context.getState();
	context.clearState();
	ctxt.GetDeleteMessageIdList() = list;
	ctxt.SetDeleteTotalCount((int)static_cast<const paf::vector<TelSmsMessageId> *>(&list)->size());
	context.setState(endState);
	PushTo(context, DeleteSmsConfirm);
}
void OpeMsgList2State::GeneralStatusError(TelActionContext &context, int errorCode) { (void)errorCode; context.getOwner().CloseAllPages(); }
void OpeMsgList2State::OpeMsgDeleteError(TelActionContext &context, int errorCode)
{
	TelActionState &endState = context.getState();
	context.clearState();
	context.getOwner().SetLastError(errorCode);
	context.setState(endState);
	PushTo(context, ErrorOccured);
}
void OpeMsgList2State::PageClosed(TelActionContext &context, const paf::string &pageId)
{
	if (pageId == "telephony_operator_message") {
		context.getState().Exit(context);
		context.popState();
	}
}
void OpeMsgList2State::SmsMessageSelected(TelActionContext &context, const TelSmsMessage &message)
{
	TelAction &ctxt = context.getOwner();
	TelActionState &endState = context.getState();
	context.clearState();
	ctxt.GetSelectedSmsMessage() = message;
	ctxt.RequestMarkSmsAsRead(message);
	context.setState(endState);
	PushTo(context, OpeMsgDetail2);
}

/* [30] OperatorNotFound */
void OperatorNotFoundState::Entry(TelActionContext &context)
{
	ShowHashDialog(context.getOwner(), 0x517155E8U, &SceCommonGuiDialog_AF75CA6D);
}
void OperatorNotFoundState::Accepted(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.Done(); }

/* [31] OperatorSearch */
void OperatorSearchState::Canceled(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.Canceled(); }
void OperatorSearchState::CannotConnect(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.CannotConnect(); }
void OperatorSearchState::Done(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.Done(); }
void OperatorSearchState::StateThrough(TelActionContext &context) { PushTo(context, OperatorSearching); }

/* [32] OperatorSearchResult */
void OperatorSearchResultState::Entry(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	TelObjectList<TelNetScanInfo> list(ctxt.GetNetScanList());
	TelNetworkInfo netInfo(ctxt.GetCurrentNetworkInfo());
	ctxt.OpenOperatorSearchResult(list, netInfo);
}
void OperatorSearchResultState::Exit(TelActionContext &context) { context.getOwner().CloseOperatorSearchResult(); }
void OperatorSearchResultState::CannotConnect(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	context.getState().Exit(context);
	context.clearState();
	ctxt.NotifyPageChanged(NULL);
	context.popState();
	context.Done();
}
void OperatorSearchResultState::CurrentOperatorSelected(TelActionContext &context, const TelNetScanInfo &info)
{
	TelAction &ctxt = context.getOwner();
	TelActionState &endState = context.getState();
	context.clearState();
	ctxt.SetNetworkModeChangePending(false);
	ctxt.GetSelectedNetScanInfo() = info;
	context.setState(endState);
	PushTo(context, WaitRegisterNetScanInfo);
}
void OperatorSearchResultState::HomeOperatorSelected(TelActionContext &context, const TelNetScanInfo &info)
{
	TelAction &ctxt = context.getOwner();
	TelActionState &endState = context.getState();
	context.clearState();
	ctxt.SetNetworkModeChangePending(true);
	ctxt.GetSelectedNetScanInfo() = info;
	context.setState(endState);
	PushTo(context, WaitRegisterNetScanInfo);
}
void OperatorSearchResultState::OperatorSelected(TelActionContext &context, const TelNetScanInfo &info)
{
	TelAction &ctxt = context.getOwner();
	TelActionState &endState = context.getState();
	context.clearState();
	ctxt.GetSelectedNetScanInfo() = info;
	context.setState(endState);
	PushTo(context, OperatorSettingDialog);
}
void OperatorSearchResultState::PageClosed(TelActionContext &context, const paf::string &pageId)
{
	if (pageId == "telephony_operator_search_result") {
		context.getState().Exit(context);
		context.popState();
		context.Done();
	}
}
void OperatorSearchResultState::RegisterNetScanInfoSucceeded(TelActionContext &context)
{
	context.getOwner().NotifyPageChanged(NULL);
}

/* [33] OperatorSearching */
void OperatorSearchingState::Entry(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ShowHashDialog(ctxt, 0x632B6733U, &SceCommonGuiDialog_F8B2D7E1);
	ctxt.RequestIsManualNetworkSelection();
}
void OperatorSearchingState::Canceled(TelActionContext &context) { TransitionTo(context, AbortNetScan); }
void OperatorSearchingState::Done(TelActionContext &context) { context.getState().Exit(context); context.popState(); }
void OperatorSearchingState::GetNetRegInfoFinished(TelActionContext &context, const TelNetworkInfo &info)
{
	TelAction &ctxt = context.getOwner();
	ctxt.GetCurrentNetworkInfo() = info;
	ctxt.RequestStartNetScan();
}
void OperatorSearchingState::GetSavedNetRegInfoFinished(TelActionContext &context, const TelNetworkInfo &info)
{
	TelAction &ctxt = context.getOwner();
	ctxt.GetNetRegistrationInfo() = info;
	ctxt.RequestGetNetRegistrationInfo();
}
void OperatorSearchingState::IsManualNetworkSelectoinJobFinished(TelActionContext &context, bool isManual)
{
	TelAction &ctxt = context.getOwner();
	ctxt.SetIsManualNetSelection(isManual);
	ctxt.RequestGetCurrentNetworkInfo();
}
void OperatorSearchingState::OperatorFound(TelActionContext &context, const TelObjectList<TelNetScanInfo> &list)
{
	TelAction &ctxt = context.getOwner();
	context.getState().Exit(context);
	context.clearState();
	ctxt.GetNetScanList() = list;
	context.setState(OperatorSearchResult);
	context.getState().Entry(context);
}
void OperatorSearchingState::OperatorNotFound(TelActionContext &context) { TransitionTo(context, TelSettingsGuiStateMachineSm::OperatorNotFound); }
void OperatorSearchingState::StartNetScanFailed(TelActionContext &context) { TransitionTo(context, TelSettingsGuiStateMachineSm::OperatorNotFound); }
void OperatorSearchingState::StartNetScanSucceeded(TelActionContext &context) { context.getOwner().RequestGetNetScanInfoList(); }

/* [34] OperatorSettingDialog */
void OperatorSettingDialogState::Entry(TelActionContext &context)
{
	ShowHashDialog(context.getOwner(), 0x3AD1333AU, &SceCommonGuiDialog_92752DE2);
}
void OperatorSettingDialogState::Accepted(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	context.getState().Exit(context);
	context.clearState();
	ctxt.SetNetworkModeChangePending(true);
	context.setState(WaitRegisterNetScanInfo);
	context.getState().Entry(context);
}
void OperatorSettingDialogState::Canceled(TelActionContext &context) { context.getState().Exit(context); context.popState(); }

/* [36] OperatorSettingsTop */
void OperatorSettingsTopState::Entry(TelActionContext &context) { context.getOwner().OpenOperatorSettingsTop(); }
void OperatorSettingsTopState::Exit(TelActionContext &context) { context.getOwner().CloseOperatorSettingsTop(); }
void OperatorSettingsTopState::CannotConnect(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	context.getState().Exit(context);
	context.clearState();
	ctxt.NotifyPageChanged(NULL);
	context.popState();
	context.CannotConnect();
}
void OperatorSettingsTopState::Done(TelActionContext &context) { context.getOwner().UpdateOperatorSettingsTop(); }
void OperatorSettingsTopState::OperatorAutoPushed(TelActionContext &context) { PushTo(context, SetNetRegisterAutoWait); }
void OperatorSettingsTopState::OperatorManualPushed(TelActionContext &context) { PushTo(context, OperatorSearch); }
void OperatorSettingsTopState::PageClosed(TelActionContext &context, const paf::string &pageId)
{
	if (pageId == "telephony_operator_settings_top") {
		context.getState().Exit(context);
		context.popState();
	}
}
void OperatorSettingsTopState::PlmnModeBitUpdated(TelActionContext &context, bool isManual)
{
	(void)isManual;
	context.getOwner().UpdateOperatorSettingsTop();
}

/* [37] PinAuth */
void PinAuthState::Entry(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ctxt.OpenPinPukInput(0xF0EA9421U, 1, ctxt.GetRemainCount());
}
void PinAuthState::Exit(TelActionContext &context) { context.getOwner().ClosePinPukInput(); }
void PinAuthState::Enter(TelActionContext &context, const TelPinCode &pin)
{
	TelAction &ctxt = context.getOwner();
	context.getState().Exit(context);
	context.clearState();
	ctxt.RequestVerifyPin(pin);
	context.setState(PinAuthWait);
	context.getState().Entry(context);
}

/* [38] PinAuthFailureDialog */
void PinAuthFailureDialogState::Entry(TelActionContext &context) { context.getOwner().ShowPinLockedNeedPukDialog(); }
void PinAuthFailureDialogState::Accepted(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.PukRequired(); }

/* [39] PinAuthRetryDialog */
void PinAuthRetryDialogState::Entry(TelActionContext &context)
{
	ShowHashDialog(context.getOwner(), 0x8CC4D534U, &SceCommonGuiDialog_AF75CA6D);
}
void PinAuthRetryDialogState::Accepted(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.Retry(); }

/* [40] PinAuthWait */
void PinAuthWaitState::Entry(TelActionContext &context) { context.getOwner().SetInputLock(true, false); }
void PinAuthWaitState::Exit(TelActionContext &context) { context.getOwner().SetInputLock(false, false); }
void PinAuthWaitState::PinStatusChecked(TelActionContext &context, int status)
{
	if (status == 1) {
		TransitionTo(context, PinAuthFailureDialog);
	} else if (status == 2) {
		TransitionTo(context, PinAuthRetryDialog);
	} else {
		Default(context);
	}
}
void PinAuthWaitState::VerifyPinFailed(TelActionContext &context) { context.getOwner().RequestGetPinStatus(); }
void PinAuthWaitState::VerifyPinSucceeded(TelActionContext &context) { TransitionTo(context, PnAuthWaitWithDialog); }

/* [41] PinCodeChange2Wait */
void PinCodeChange2WaitState::Entry(TelActionContext &context) { context.getOwner().SetInputLock(true, true); }
void PinCodeChange2WaitState::Exit(TelActionContext &context) { context.getOwner().SetInputLock(false, true); }
void PinCodeChange2WaitState::ChangePinCodeFailed(TelActionContext &context) { context.getOwner().RequestGetPinStatus(); }
void PinCodeChange2WaitState::ChangePinCodeSucceeded(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.ChangePinCodeSucceeded(); }
void PinCodeChange2WaitState::IncorrectPin(TelActionContext &context) { TransitionTo(context, IncorrectNewPinCodeOnPinChange); }
void PinCodeChange2WaitState::PinStatusChecked(TelActionContext &context, int status)
{
	if (status == 1) {
		TransitionTo(context, PinAuthFailureDialog);
	} else {
		TransitionTo(context, PinAuthRetryDialog);
	}
}

/* [42] PinCodeChangeStatusChceck1 */
void PinCodeChangeStatusChceck1State::Entry(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ctxt.SetInputLock(true, false);
	ctxt.RequestGetPinRemain();
}
void PinCodeChangeStatusChceck1State::Exit(TelActionContext &context) { context.getOwner().SetInputLock(false, false); }
void PinCodeChangeStatusChceck1State::GetPinRemainFinished(TelActionContext &context, int remain)
{
	TelAction &ctxt = context.getOwner();
	context.getState().Exit(context);
	context.clearState();
	ctxt.SetRemainCount(remain);
	context.setState(InputCurrentPinCode);
	context.getState().Entry(context);
}

/* [43] PinCodeChangeStep1 */
void PinCodeChangeStep1State::Canceled(TelActionContext &context) { context.getState().Exit(context); context.popState(); }
void PinCodeChangeStep1State::ChangePinCodeSucceeded(TelActionContext &context) { context.getState().Exit(context); context.popState(); }
void PinCodeChangeStep1State::PinAuthCanceled(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.PinAuthCanceled(); }
void PinCodeChangeStep1State::PinAuthorized(TelActionContext &context) { PushTo(context, PinCodeChangeStep2); }
void PinCodeChangeStep1State::PinNotRequired(TelActionContext &context) { PushTo(context, PinCodeChangeStep2); }
void PinCodeChangeStep1State::PukRequired(TelActionContext &context) { PushTo(context, PinPukAuthEntry); }
void PinCodeChangeStep1State::Retry(TelActionContext &context) { PushTo(context, PinCodeChangeStatusChceck1); }
void PinCodeChangeStep1State::SimPermanentryBlocked(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.SimPermanentryBlocked(); }
void PinCodeChangeStep1State::StateThrough(TelActionContext &context) { PushTo(context, PinCodeChangeStatusChceck1); }

/* [44] PinCodeChangeStep2 */
void PinCodeChangeStep2State::Canceled(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.Canceled(); }
void PinCodeChangeStep2State::ChangePinCodeSucceeded(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.ChangePinCodeSucceeded(); }
void PinCodeChangeStep2State::PukRequired(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.PukRequired(); }
void PinCodeChangeStep2State::Retry(TelActionContext &context) { PushTo(context, InputNewPinCodeOnPinChange); }
void PinCodeChangeStep2State::StateThrough(TelActionContext &context) { PushTo(context, InputNewPinCodeOnPinChange); }

/* [45] PinCodeChangeWait */
void PinCodeChangeWaitState::Entry(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ctxt.SetInputLock(true, false);
	TelPinCode curPin(ctxt.GetPin1());
	TelPinCode newPin(ctxt.GetPin1());
	TelPinCode confirmPin(ctxt.GetPin1());
	ctxt.RequestChangePinCode(curPin, newPin, confirmPin);
}
void PinCodeChangeWaitState::Exit(TelActionContext &context) { context.getOwner().SetInputLock(false, false); }
void PinCodeChangeWaitState::ChangePinCodeFailed(TelActionContext &context) { context.getOwner().RequestGetPinStatus(); }
void PinCodeChangeWaitState::ChangePinCodeSucceeded(TelActionContext &context) { TransitionTo(context, PinCodeChangeStep2); }
void PinCodeChangeWaitState::PinStatusChecked(TelActionContext &context, int status)
{
	TelAction &ctxt = context.getOwner();
	if (status == 1) {
		context.getState().Exit(context);
		context.clearState();
		ctxt.SetPinStatus(status);
		context.setState(PinAuthFailureDialog);
		context.getState().Entry(context);
	} else {
		context.getState().Exit(context);
		context.clearState();
		ctxt.SetPinStatus(status);
		context.setState(PinAuthRetryDialog);
		context.getState().Entry(context);
	}
}

/* [46] PinCodeNotValidDialog */
void PinCodeNotValidDialogState::Entry(TelActionContext &context)
{
	ShowHashDialog(context.getOwner(), 0xAE9D9440U, &SceCommonGuiDialog_92752DE2);
}
void PinCodeNotValidDialogState::Accepted(TelActionContext &context) { context.getOwner().RequestSetDataRoaming(true); }
void PinCodeNotValidDialogState::Canceled(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.DataRoamingCanceled(); }

/* [47] PinPukAuth */
void PinPukAuthState::Entry(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ctxt.SetInputLock(true, false);
	ctxt.RequestGetPinStatus();
}
void PinPukAuthState::Exit(TelActionContext &context) { context.getOwner().SetInputLock(false, false); }
void PinPukAuthState::GetPinRemainFinished(TelActionContext &context, int remain)
{
	TelAction &ctxt = context.getOwner();
	int st = ctxt.GetPinStatus();
	if (st == 1) {
		context.getState().Exit(context);
		context.clearState();
		ctxt.SetRemainCount(remain);
		context.setState(PukAuth);
		context.getState().Entry(context);
	} else if (st == 2) {
		context.getState().Exit(context);
		context.clearState();
		ctxt.SetRemainCount(remain);
		context.setState(PinAuth);
		context.getState().Entry(context);
	} else {
		Default(context);
	}
}
void PinPukAuthState::PinStatusChecked(TelActionContext &context, int status)
{
	TelAction &ctxt = context.getOwner();
	if (status == 3) {
		TransitionTo(context, TelSettingsGuiStateMachineSm::SimPermanentryBlocked);
	} else if (status == 4) {
		context.getState().Exit(context);
		context.popState();
		context.PinAuthorized();
	} else if (status != 0) {
		ctxt.SetPinStatus(status);
		ctxt.RequestGetPinRemain();
	} else {
		context.getState().Exit(context);
		context.popState();
		context.PinNotRequired();
	}
}

/* [48] PinPukAuthEntry */
void PinPukAuthEntryState::Canceled(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.PinAuthCanceled(); }
void PinPukAuthEntryState::PinAuthorized(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.PinAuthorized(); }
void PinPukAuthEntryState::PinNotRequired(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.PinNotRequired(); }
void PinPukAuthEntryState::PinRequired(TelActionContext &context) { PushTo(context, PinPukAuth); }
void PinPukAuthEntryState::PukRequired(TelActionContext &context) { PushTo(context, PinPukAuth); }
void PinPukAuthEntryState::Retry(TelActionContext &context) { PushTo(context, PinPukAuth); }
void PinPukAuthEntryState::SimPermanentryBlocked(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.SimPermanentryBlocked(); }
void PinPukAuthEntryState::StateThrough(TelActionContext &context) { PushTo(context, PinPukAuth); }

/* [49] PinStatusCheck_Apn */
void PinStatusCheck_ApnState::PinAuthCanceled(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.Canceled(); }
void PinStatusCheck_ApnState::PinAuthorized(TelActionContext &context) { TransitionTo(context, ApnSetting); }
void PinStatusCheck_ApnState::PinNotRequired(TelActionContext &context) { TransitionTo(context, ApnSetting); }
void PinStatusCheck_ApnState::SimPermanentryBlocked(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.PinStatusCheckNg(); }
void PinStatusCheck_ApnState::StateThrough(TelActionContext &context) { PushTo(context, PinPukAuthEntry); }

/* [50] PnAuthWaitWithDialog */
void PnAuthWaitWithDialogState::Entry(TelActionContext &context)
{
	ShowHashDialog(context.getOwner(), 0xAE9D9440U, &SceCommonGuiDialog_92752DE2);
}
void PnAuthWaitWithDialogState::GeneralSetupReady(TelActionContext &context) { Default(context); }

/* [51] PukAuth */
void PukAuthState::Entry(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ctxt.OpenPinPukInput(0x9828BC94U, 2, ctxt.GetRemainCount());
}
void PukAuthState::Exit(TelActionContext &context) { context.getOwner().ClosePinPukInput(); }
void PukAuthState::Enter(TelActionContext &context, const TelPukCode &puk)
{
	TelAction &ctxt = context.getOwner();
	context.getState().Exit(context);
	context.clearState();
	ctxt.GetPuk() = puk;
	context.setState(InputNewPinCodeOnPukAuth);
	context.getState().Entry(context);
}

/* [52] PukAuthRetryDialog */
void PukAuthRetryDialogState::Entry(TelActionContext &context)
{
	ShowHashDialog(context.getOwner(), 0xA4CFFFECU, &SceCommonGuiDialog_AF75CA6D);
}
void PukAuthRetryDialogState::Accepted(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.Retry(); }

/* [53] PukAuthWait */
void PukAuthWaitState::Entry(TelActionContext &context) { context.getOwner().SetInputLock(true, true); }
void PukAuthWaitState::Exit(TelActionContext &context) { context.getOwner().SetInputLock(false, true); }
void PukAuthWaitState::IncorrectPin(TelActionContext &context) { TransitionTo(context, IncorrectNewPinCode); }
void PukAuthWaitState::InvalidPin(TelActionContext &context) { TransitionTo(context, PinCodeNotValidDialog); }
void PukAuthWaitState::InvalidPuk(TelActionContext &context) { TransitionTo(context, PukAuthRetryDialog); }
void PukAuthWaitState::PinStatusChecked(TelActionContext &context, int status)
{
	if (status == 3) {
		TransitionTo(context, TelSettingsGuiStateMachineSm::SimPermanentryBlocked);
	} else {
		TransitionTo(context, PukAuthRetryDialog);
	}
}
void PukAuthWaitState::UnblockPinFailed(TelActionContext &context) { context.getOwner().RequestGetPinStatus(); }
void PukAuthWaitState::UnblockPinSucceeded(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.PinRequired(); }

/* [54] ReinputNewPinCodeOnPinChange */
void ReinputNewPinCodeOnPinChangeState::Entry(TelActionContext &context) { context.getOwner().OpenPinPukInput(0x1F4AB35CU, 1, 0); }
void ReinputNewPinCodeOnPinChangeState::Exit(TelActionContext &context) { context.getOwner().ClosePinPukInput(); }
void ReinputNewPinCodeOnPinChangeState::Enter(TelActionContext &context, const TelPinCode &pin)
{
	TelAction &ctxt = context.getOwner();
	context.getState().Exit(context);
	context.clearState();
	{
		TelPinCode oldPin(ctxt.GetPin1());
		TelPinCode newPin(ctxt.GetPin2());
		ctxt.RequestChangePinCode(oldPin, newPin, pin);
	}
	context.setState(PinCodeChange2Wait);
	context.getState().Entry(context);
}

/* [55] ReinputNewPinCodeOnPukAuth */
void ReinputNewPinCodeOnPukAuthState::Entry(TelActionContext &context) { context.getOwner().OpenPinPukInput(0x1F4AB35CU, 1, 0); }
void ReinputNewPinCodeOnPukAuthState::Exit(TelActionContext &context) { context.getOwner().ClosePinPukInput(); }
void ReinputNewPinCodeOnPukAuthState::Enter(TelActionContext &context, const TelPinCode &pin)
{
	TelAction &ctxt = context.getOwner();
	context.getState().Exit(context);
	context.clearState();
	{
		TelPukCode puk(ctxt.GetPuk());
		TelPinCode newPin(ctxt.GetPin1());
		ctxt.RequestUnblockPin(puk, pin, newPin);
	}
	context.setState(PukAuthWait);
	context.getState().Entry(context);
}

/* [56] SetNetRegisterAutoWait */
void SetNetRegisterAutoWaitState::Entry(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ctxt.SetInputLock(true, true);
	ctxt.RequestSetAutoNetRegister();
}
void SetNetRegisterAutoWaitState::Exit(TelActionContext &context) { context.getOwner().SetInputLock(false, true); }
void SetNetRegisterAutoWaitState::RegisterNetScanInfoSucceeded(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.Done(); }

/* [57] SimPermanentryBlocked */
void SimPermanentryBlockedState::Entry(TelActionContext &context) { context.getOwner().ShowCannotUnlockPinDialog(); }
void SimPermanentryBlockedState::Accepted(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.SimPermanentryBlocked(); }

/* [58] SimPinLock */
void SimPinLockState::Entry(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ctxt.SetInputLock(true, false);
	ctxt.RequestGetPinRemain();
}
void SimPinLockState::Exit(TelActionContext &context) { context.getOwner().SetInputLock(false, false); }
void SimPinLockState::GetPinRemainFinished(TelActionContext &context, int remain)
{
	TelAction &ctxt = context.getOwner();
	context.getState().Exit(context);
	context.clearState();
	ctxt.SetRemainCount(remain);
	context.setState(SimPinLockInput);
	context.getState().Entry(context);
}
void SimPinLockState::Retry(TelActionContext &context) { context.getOwner().RequestGetPinRemain(); }

/* [59] SimPinLockEntry */
void SimPinLockEntryState::Canceled(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.Canceled(1); }
void SimPinLockEntryState::PinAuthCanceled(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.PinAuthCanceled(); }
void SimPinLockEntryState::PinAuthorized(TelActionContext &context) { PushTo(context, SimPinLockWait); }
void SimPinLockEntryState::PinNotRequired(TelActionContext &context) { PushTo(context, SimPinLockWait); }
void SimPinLockEntryState::PukRequired(TelActionContext &context) { PushTo(context, PinPukAuthEntry); }
void SimPinLockEntryState::Retry(TelActionContext &context) { PushTo(context, SimPinLock); }
void SimPinLockEntryState::SetPinProtectionSucceeded(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.Done(2); }
void SimPinLockEntryState::SimPermanentryBlocked(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.SimPermanentryBlocked(); }
void SimPinLockEntryState::StateThrough(TelActionContext &context) { PushTo(context, SimPinLock); }

/* [60] SimPinLockInput */
void SimPinLockInputState::Entry(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ctxt.OpenPinPukInput(0xF0EA9421U, 1, ctxt.GetRemainCount());
}
void SimPinLockInputState::Exit(TelActionContext &context) { context.getOwner().ClosePinPukInput(); }
void SimPinLockInputState::Enter(TelActionContext &context, const TelPinCode &pin)
{
	TelAction &ctxt = context.getOwner();
	context.getState().Exit(context);
	context.clearState();
	ctxt.GetPin1() = pin;
	context.setState(SimPinLockWait);
	context.getState().Entry(context);
}

/* [61] SimPinLockWait */
void SimPinLockWaitState::Entry(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ctxt.SetInputLock(true, true);
	TelPinCode pin(ctxt.GetPin1());
	ctxt.RequestSetPinProtection(ctxt.GetEnableSimPinLock(), pin);
}
void SimPinLockWaitState::Exit(TelActionContext &context) { context.getOwner().SetInputLock(false, true); }
void SimPinLockWaitState::PinStatusChecked(TelActionContext &context, int status)
{
	TelAction &ctxt = context.getOwner();
	if (status == 1) {
		context.getState().Exit(context);
		context.clearState();
		ctxt.SetPinStatus(status);
		context.setState(PinAuthFailureDialog);
		context.getState().Entry(context);
	} else {
		context.getState().Exit(context);
		context.clearState();
		ctxt.SetPinStatus(status);
		context.setState(PinAuthRetryDialog);
		context.getState().Entry(context);
	}
}
void SimPinLockWaitState::SetPinProtectionFailed(TelActionContext &context) { context.getOwner().RequestGetPinStatus(); }
void SimPinLockWaitState::SetPinProtectionSucceeded(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.SetPinProtectionSucceeded(); }

/* [62] SimPinSetting */
void SimPinSettingState::Entry(TelActionContext &context) { context.getOwner().RequestIsPermitSimCardLock(); }
void SimPinSettingState::CheckPermitSimCardLockRequestFinished(TelActionContext &context, const bool &permit)
{
	TelAction &ctxt = context.getOwner();
	context.getState().Exit(context);
	context.clearState();
	ctxt.SetPermitSimCardLock(permit);
	context.setState(SimPinSettingOpenGui);
	context.getState().Entry(context);
}

/* [63] SimPinSettingOpenGui */
void SimPinSettingOpenGuiState::Entry(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ctxt.OpenSimSettings(ctxt.GetPermitSimCardLock());
}
void SimPinSettingOpenGuiState::Exit(TelActionContext &context) { context.getOwner().CloseSimSettings(); }
void SimPinSettingOpenGuiState::Canceled(TelActionContext &context, int param) { context.getOwner().UpdateSimSettings(param); }
void SimPinSettingOpenGuiState::ChangePinCodePushed(TelActionContext &context) { PushTo(context, PinCodeChangeStep1); }
void SimPinSettingOpenGuiState::DisableSimPinLock(TelActionContext &context)
{
	TelActionState &endState = context.getState();
	context.clearState();
	context.getOwner().SetEnableSimPinLock(false);
	context.setState(endState);
	PushTo(context, SimPinLockEntry);
}
void SimPinSettingOpenGuiState::Done(TelActionContext &context, int param) { context.getOwner().UpdateSimSettings(param); }
void SimPinSettingOpenGuiState::EnableSimPinLock(TelActionContext &context)
{
	TelActionState &endState = context.getState();
	context.clearState();
	context.getOwner().SetEnableSimPinLock(true);
	context.setState(endState);
	PushTo(context, SimPinLockEntry);
}
void SimPinSettingOpenGuiState::PageClosed(TelActionContext &context, const paf::string &pageId)
{
	if (pageId == "telephony_sim_settings") {
		context.getState().Exit(context);
		context.popState();
	}
}
void SimPinSettingOpenGuiState::PinAuthCanceled(TelActionContext &context) { context.getOwner().NotifyPageChanged("telephony_top"); }
void SimPinSettingOpenGuiState::SimPermanentryBlocked(TelActionContext &context) { context.getOwner().NotifyPageChanged("telephony_top"); }

/* [64] Top */
void TopState::Entry(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ctxt.OpenTop();
	ctxt.RequestIsShowApnWhenSimLocked();
	ctxt.RequestIsFirmwareUpdateAvailable();
}
void TopState::Exit(TelActionContext &context) { context.getOwner().CloseTop(); }
void TopState::ApnSettingsSelected(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	TelActionState &endState = context.getState();
	context.clearState();
	ctxt.GetCurrentPageId() = paf::string("telephony_apn_settings");
	context.setState(endState);
	PushTo(context, PinStatusCheck_Apn);
}
void TopState::CheckEnableApnSettingsFinished(TelActionContext &context, bool enable)
{
	if (enable) {
		context.getOwner().UpdateTop(4, 2);
	} else {
		Default(context);
	}
}
void TopState::DataRoamingCanceled(TelActionContext &context) { context.getOwner().UpdateTop(1, 4096); }
void TopState::DataRoamingPushed(TelActionContext &context, bool enable)
{
	if (enable == true) {
		PushTo(context, DataRoamingConfirm);
	} else {
		context.getOwner().RequestSetDataRoaming(false);
	}
}
void TopState::DisableWwanPushed(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	TelActionState &endState = context.getState();
	context.clearState();
	ctxt.RequestEnableWwan(false);
	context.setState(endState);
	PushTo(context, WwanSettingWait);
}
void TopState::EnableWwanPushed(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	TelActionState &endState = context.getState();
	context.clearState();
	ctxt.RequestEnableWwan(true);
	context.setState(endState);
	PushTo(context, WwanSettingWait);
}
void TopState::HiddenCommandEnterd(TelActionContext &context) { context.getOwner().RequestGetSimLockStatus(); }
void TopState::OperatorSettingsSelected(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	TelActionState &endState = context.getState();
	context.clearState();
	ctxt.GetCurrentPageId() = paf::string("telephony_operator_settings");
	context.setState(endState);
	PushTo(context, TopPinStatusCheck);
}
void TopState::PageActivated(TelActionContext &context, const paf::string &pageId)
{
	if (pageId == "telephony_top") {
		context.getOwner().RequestIsShowApnWhenSimLocked();
	}
}
void TopState::PageOpened(TelActionContext &context, const paf::string &pageId)
{
	if (pageId == "telephony_operator_message") {
		PushTo(context, OpeMsgList);
	}
}
void TopState::SimSettingsSelected(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	TelActionState &endState = context.getState();
	context.clearState();
	ctxt.GetCurrentPageId() = paf::string("telephony_sim_settings");
	context.setState(endState);
	PushTo(context, TopPinStatusCheck);
}
void TopState::UpdateCheckComVersionRequestFinished(TelActionContext &context, const bool &available)
{
	if (!available) {
		context.getOwner().UpdateTop(6, 2);
	} else {
		Default(context);
	}
}
void TopState::WwanSettingSucceeded(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ctxt.UpdateTop(0, 4096);
	ctxt.UpdateTop(2, 4096);
}

/* [65] TopPinStatusCheck */
void TopPinStatusCheckState::PinAuthCanceled(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.Canceled(); }
void TopPinStatusCheckState::PinAuthorized(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	if (paf::string(ctxt.GetCurrentPageId()) == "telephony_sim_settings") {
		TransitionTo(context, SimPinSetting);
	} else if (paf::string(ctxt.GetCurrentPageId()) == "telephony_operator_settings") {
		TransitionTo(context, WaitNetworkReady);
	} else {
		Default(context);
	}
}
void TopPinStatusCheckState::PinNotRequired(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	if (paf::string(ctxt.GetCurrentPageId()) == "telephony_sim_settings") {
		TransitionTo(context, SimPinSetting);
	} else if (paf::string(ctxt.GetCurrentPageId()) == "telephony_operator_settings") {
		TransitionTo(context, WaitNetworkReady);
	} else {
		Default(context);
	}
}
void TopPinStatusCheckState::SimPermanentryBlocked(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.PinStatusCheckNg(); }
void TopPinStatusCheckState::StateThrough(TelActionContext &context) { PushTo(context, PinPukAuthEntry); }

/* [66] Top_CS */
void Top_CSState::Entry(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ctxt.OpenTopCs();
	ctxt.RequestCheckSimCondition();
}
void Top_CSState::Exit(TelActionContext &context) { context.getOwner().CloseTopCs(); }
void Top_CSState::CheckSimConditionFinished(TelActionContext &context, int result)
{
	TelAction &ctxt = context.getOwner();
	if (result == (int)0x80102827 || result == (int)0x80102828) {
		ctxt.RequestGetSimLockStatus();
	} else {
		TelActionState &endState = context.getState();
		context.clearState();
		ctxt.SetLastError((int)0x80102B03);
		context.setState(endState);
		PushTo(context, ErrorOccured);
	}
}
void Top_CSState::CheckSimLockStatusFinished(TelActionContext &context, int status)
{
	(void)status;
	context.getOwner().UpdateTopCs(3, 2);
}
void Top_CSState::RemoveSimLock(TelActionContext &context) { PushTo(context, UnlockSim); }

/* [67] UnblockSimCardFailure */
void UnblockSimCardFailureState::Entry(TelActionContext &context)
{
	ShowHashDialog(context.getOwner(), 0x8B921BB8U, &SceCommonGuiDialog_AF75CA6D);
}
void UnblockSimCardFailureState::Accepted(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.SimLockPermanentryBlocked(); }

/* [68] UnblockSimCardInput */
void UnblockSimCardInputState::Entry(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ctxt.OpenPinPukInput(0xC9406000U, 4, ctxt.GetRemainCount());
}
void UnblockSimCardInputState::Exit(TelActionContext &context) { context.getOwner().ClosePinPukInput(); }
void UnblockSimCardInputState::Enter(TelActionContext &context, const TelControlKey &key)
{
	TelAction &ctxt = context.getOwner();
	context.getState().Exit(context);
	context.clearState();
	ctxt.RequestUnblockSim(key);
	context.setState(UnblockSimWait);
	context.getState().Entry(context);
}

/* [69] UnblockSimCardRetry */
void UnblockSimCardRetryState::Entry(TelActionContext &context)
{
	ShowHashDialog(context.getOwner(), 0xB724DB71U, &SceCommonGuiDialog_AF75CA6D);
}
void UnblockSimCardRetryState::Accepted(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.Retry(); }

/* [70] UnblockSimWait */
void UnblockSimWaitState::Entry(TelActionContext &context) { context.getOwner().SetInputLock(true, true); }
void UnblockSimWaitState::Exit(TelActionContext &context) { context.getOwner().SetInputLock(false, true); }
void UnblockSimWaitState::CheckSimLockStatusFinished(TelActionContext &context, int status)
{
	if (status == 3) {
		TransitionTo(context, UnblockSimCardFailure);
	} else if (status == 2) {
		TransitionTo(context, UnblockSimCardRetry);
	} else {
		Default(context);
	}
}
void UnblockSimWaitState::UnblockSimFailed(TelActionContext &context) { context.getOwner().RequestGetSimLockStatus(); }
void UnblockSimWaitState::UnblockSimSucceeded(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.UnlockSimSuccceeded(); }

/* [71] UnlockSim */
void UnlockSimState::Canceled(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.Canceled(); }
void UnlockSimState::SimLockPermanentryBlocked(TelActionContext &context) { context.getState().Exit(context); context.popState(); }
void UnlockSimState::SimUnlocked(TelActionContext &context) { TransitionTo(context, TelSettingsGuiStateMachineSm::UnlockSimSucceeded); }
void UnlockSimState::StateThrough(TelActionContext &context) { PushTo(context, UnlockSimEntry); }

/* [72] UnlockSimEntry */
void UnlockSimEntryState::Canceled(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.Canceled(); }
void UnlockSimEntryState::Retry(TelActionContext &context) { PushTo(context, UnlockSimStatusCheck); }
void UnlockSimEntryState::SimLockPermanentryBlocked(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.SimLockPermanentryBlocked(); }
void UnlockSimEntryState::StateThrough(TelActionContext &context) { PushTo(context, UnlockSimStatusCheck); }
void UnlockSimEntryState::UnblockSimRequired(TelActionContext &context) { PushTo(context, UnlockSimStatusCheck); }
void UnlockSimEntryState::UnlockSimRequired(TelActionContext &context) { PushTo(context, UnlockSimStatusCheck); }
void UnlockSimEntryState::UnlockSimSuccceeded(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.SimUnlocked(); }

/* [73] UnlockSimFail */
void UnlockSimFailState::Entry(TelActionContext &context)
{
	ShowHashDialog(context.getOwner(), 0xDBE5717DU, &SceCommonGuiDialog_AF75CA6D);
}
void UnlockSimFailState::Accepted(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.UnblockSimRequired(); }

/* [74] UnlockSimInput */
void UnlockSimInputState::Entry(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ctxt.OpenPinPukInput(0x82EC9074U, 3, ctxt.GetRemainCount());
}
void UnlockSimInputState::Exit(TelActionContext &context) { context.getOwner().ClosePinPukInput(); }
void UnlockSimInputState::Enter(TelActionContext &context, const TelCarrierLockKey &key)
{
	TelAction &ctxt = context.getOwner();
	context.getState().Exit(context);
	context.clearState();
	ctxt.RequestUnlockSim(key);
	context.setState(UnlockSimWait);
	context.getState().Entry(context);
}

/* [75] UnlockSimRetry */
void UnlockSimRetryState::Entry(TelActionContext &context)
{
	ShowHashDialog(context.getOwner(), 0xDC4B45BAU, &SceCommonGuiDialog_AF75CA6D);
}
void UnlockSimRetryState::Accepted(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.Retry(); }

/* [76] UnlockSimStatusCheck */
void UnlockSimStatusCheckState::Entry(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ctxt.SetInputLock(true, false);
	ctxt.RequestGetSimLockStatus();
}
void UnlockSimStatusCheckState::Exit(TelActionContext &context) { context.getOwner().SetInputLock(false, false); }
void UnlockSimStatusCheckState::CheckSimLockStatusFinished(TelActionContext &context, int status)
{
	TelAction &ctxt = context.getOwner();
	if (status == 1) {
		ctxt.RequestGetSimUnlockRemain();
	} else if (status == 0) {
		context.getState().Exit(context);
		context.popState();
		context.UnlockSimSuccceeded();
	} else if (status == 2) {
		ctxt.RequestGetSimUnblockRemain();
	} else if (status == 3) {
		TransitionTo(context, UnblockSimCardFailure);
	} else {
		Default(context);
	}
}
void UnlockSimStatusCheckState::GetSimUnblockRemainFinished(TelActionContext &context, int remain)
{
	TelAction &ctxt = context.getOwner();
	context.getState().Exit(context);
	context.clearState();
	ctxt.SetRemainCount(remain);
	context.setState(UnblockSimCardInput);
	context.getState().Entry(context);
}
void UnlockSimStatusCheckState::GetSimUnlockRemainFinished(TelActionContext &context, int remain)
{
	TelAction &ctxt = context.getOwner();
	context.getState().Exit(context);
	context.clearState();
	ctxt.SetRemainCount(remain);
	context.setState(UnlockSimInput);
	context.getState().Entry(context);
}

/* [77] UnlockSimSucceeded */
void UnlockSimSucceededState::Entry(TelActionContext &context)
{
	ShowHashDialog(context.getOwner(), 0x43691A5DU, &SceCommonGuiDialog_AF75CA6D);
}
void UnlockSimSucceededState::Accepted(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.SimUnlocked(); }

/* [78] UnlockSimWait */
void UnlockSimWaitState::Entry(TelActionContext &context) { context.getOwner().SetInputLock(true, true); }
void UnlockSimWaitState::Exit(TelActionContext &context) { context.getOwner().SetInputLock(false, true); }
void UnlockSimWaitState::CheckSimLockStatusFinished(TelActionContext &context, int status)
{
	if (status == 2) {
		TransitionTo(context, UnlockSimFail);
	} else if (status == 1) {
		TransitionTo(context, UnlockSimRetry);
	} else {
		Default(context);
	}
}
void UnlockSimWaitState::UnlockSimFailed(TelActionContext &context) { context.getOwner().RequestGetSimLockStatus(); }
void UnlockSimWaitState::UnlockSimSucceeded(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.UnlockSimSuccceeded(); }

/* [79] WaitNetworkReady */
void WaitNetworkReadyState::Entry(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ctxt.SetInputLock(true, false);
	ctxt.RequestGetGeneralLogicStatus();
}
void WaitNetworkReadyState::Exit(TelActionContext &context) { context.getOwner().SetInputLock(false, false); }
void WaitNetworkReadyState::GeneralNetworkReady(TelActionContext &context) { TransitionTo(context, OperatorSettingsTop); }

/* [80] WaitRegisterNetScanInfo */
void WaitRegisterNetScanInfoState::Entry(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ShowHashDialog(ctxt, 0x632B6733U, &SceCommonGuiDialog_2A68B4A4);
	ctxt.StartTimer(60000);
	TelNetScanInfo scanInfo(ctxt.GetSelectedNetScanInfo());
	ctxt.RequestSelectOperator(scanInfo);
}
void WaitRegisterNetScanInfoState::Exit(TelActionContext &context)
{
	TelAction &ctxt = context.getOwner();
	ctxt.CloseDialog();
	ctxt.CancelTimer();
}
void WaitRegisterNetScanInfoState::CannotConnect(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.CannotConnect(); }
void WaitRegisterNetScanInfoState::GetNetRegInfoFinished(TelActionContext &context, const TelNetworkInfo &info)
{
	TelAction &ctxt = context.getOwner();
	TelNetScanInfo scanInfo(ctxt.GetSelectedNetScanInfo());
	ctxt.RequestCompareNetworkInfo(info, scanInfo);
}
void WaitRegisterNetScanInfoState::NetRegistrationUpdated(TelActionContext &context) { context.getOwner().RequestGetNetRegistrationInfo(); }
void WaitRegisterNetScanInfoState::NetworkConnectionTimeOut(TelActionContext &context) { TransitionTo(context, NetworkTimOut); }
void WaitRegisterNetScanInfoState::NetworkRegistered(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.RegisterNetScanInfoSucceeded(); }
void WaitRegisterNetScanInfoState::RegisterNetScanInfoSucceeded(TelActionContext &context)
{
	if (!context.getOwner().IsNetworkModeChangePending()) {
		context.getState().Exit(context);
		context.popState();
		context.RegisterNetScanInfoSucceeded();
	}
}

/* [81] WwanSettingWait */
void WwanSettingWaitState::Entry(TelActionContext &context) { context.getOwner().SetInputLock(true, true); }
void WwanSettingWaitState::Exit(TelActionContext &context) { context.getOwner().SetInputLock(false, true); }
void WwanSettingWaitState::WwanSettingSucceeded(TelActionContext &context) { context.getState().Exit(context); context.popState(); context.WwanSettingSucceeded(); }

} /* namespace TelSettingsGuiStateMachineSm */

} /* namespace settings */
} /* namespace telephony */
