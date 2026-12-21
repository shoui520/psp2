/*
 * tel_general_logic_mediator.cpp: full general telephony logic mediator
 * and SMC state machine for telephony_plugin
 * (3.650.011-CEX: 0x81255774..0x8125EF83, 0x8125F4B0..0x81260037).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <stdlib.h>
#include <kernel/appmgr.h>
#include "tel_general_internal.h"

PAF_VECTOR_NOINLINE_PUSH_BACK(telephony::TelPinCode, paf::allocator<telephony::TelPinCode>)

extern "C" int sceKernelDeleteCallback(int cbid);
extern "C" int sceAppMgrGetStatusByAppId(int appId, void *status);
extern "C" int scePowerRegisterCallback(int cbid);
extern "C" int scePowerUnregisterCallback(int cbid);
extern "C" int sceKernelPowerLock(int type);
extern "C" int sceKernelPowerUnlock(int type);
extern "C" int vshIdStorageReadLeaf(SceUInt16 leaf, void *buf);
extern "C" int sceKernelGetSystemSwVersion(void *param);
extern "C" void *_ZnwjPN3paf6memory13HeapAllocatorE(SceSize size, paf::memory::HeapAllocator *alloc);
extern "C" int SceShell_83D16CA8(int id, void (*cb)(int, const void *, SceSize, void *), void *userData);
extern "C" int SceShell_E3D3A162(int id, void (*cb)(int, const void *, SceSize, void *), void *userData);
extern "C" int SceShell_7FE4E732(int id, void (*cb)(int, const void *, SceSize, void *), void *userData);
extern "C" int SceShell_D4C7D2B7(int id, void (*cb)(int, const void *, SceSize, void *), void *userData);
extern "C" int SceLsdb_EF880EFE(const paf::string *str, int flag);
extern "C" int sceAppMgrGetStatusByName(const char *name, void *status);
extern "C" int SceNetInternal_0DFC23D6(int param, int mode, int flags);

static SceUID s_telPowerCallbackId = -1;

namespace telephony {

/* ==================================================================
 * TelGeneralLogicStateMachineState default transitions
 * ================================================================== */

void TelGeneralLogicStateMachineState::AbortNetworkScan(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::ChangePinCode(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::CheckImsiForOperatorCode(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::CheckSimCondition(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::DeactivateSimLock(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::GetFlightMode(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::GetApnInfoListCount(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::GetApnInfoListItem(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::GetConditionError(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::GetGeneralLogicState(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::GetIccid(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::GetMccMncOfImsi(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::GetMccMncOfNetwork(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::GetNetRegistrationInfo(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::GetNetworkInfo(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::GetNetworkScanInfo(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::GetNetworkScanInfoCount(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::GetOperatorProfile(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::GetOperatorProfileCount(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::GetPhoneNumber(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::GetPinProtection(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::GetPinRemain(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::GetPinStatus(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::GetRoamingInfo(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::GetSignalLevel(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::GetSimLockDeactivateRemain(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::GetSimLockUnblockRemain(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::IsOpenSimModel(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventAttributeError(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcChangePinCodeFailed(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcChangePinCodeFin(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcComBootNg(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcComBootOk(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcComDownAtSuspend(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcComFailure(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcEnterLowBatt(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcExceedHiTemp(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcExitLowBatt(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcFallDownLowTemp(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcLpmFromNetworkReady(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcNeedUpdatingDeviceInfo(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcNetProfileSettingFailed(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcNetProfileSettingFin(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcNetRegisterSettingFailed(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcNetRegisterSettingFin(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcNetScanFailed(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcNetScanFin(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcNetinfo(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcNetworkReady(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcPacketCallEndReasonUpdate(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcPinNotRequired(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcPinPermanentlyBlocked(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcPinProtectionFailed(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcPinProtectionFin(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcPinRequired(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcPinStatusReady(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcPlmnModeBit(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcPukRequired(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcRegistrationReject(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcSetupReady(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcSimBlockedNormalOperation(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcSimLockInfo(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcSimPermanentlyBlocked(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventBbmcStatusUpdate(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventMediatorComFailure(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventMediatorInternalBbmcError(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventMediatorInternalCanNotUseSim(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventMediatorInternalChangePinCode(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventMediatorInternalDeactivateSimLock(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventMediatorInternalDeactivateTelReg(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventMediatorInternalEnableWwan(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventMediatorInternalExitFromErrorState(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventMediatorInternalLivespaceReady(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventMediatorInternalReTurnOn(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventMediatorInternalRemoveCurrentApnInfo(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventMediatorInternalRestoreApnInfo(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventMediatorInternalResume(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventMediatorInternalSetApnInfo(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventMediatorInternalSetApnInfoWithBillingPlan(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventMediatorInternalSetDataRoamingPermission(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventMediatorInternalSetPinProtection(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventMediatorInternalShutdown(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventMediatorInternalSimLockError(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventMediatorInternalStartNetworkScan(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventMediatorInternalUnblockPin(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventMediatorInternalUnblockSimLock(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventMediatorInternalVerifyPin(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventNotifyCallback(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventSimDisabled(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::OnEventSimEnabled(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::RemoveCurrentApnInfo(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::RestoreApnInfo(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::SetApnInfo(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::SetDataRoamingDefinition(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::SetDataRoamingPermission(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::SetFlightMode(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::SetNetRegisterAuto(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::SetNetRegisterInfo(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::SetPinProtection(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::StartNetworkScan(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::TurnOn(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::UnblockPin(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::UnblockSimLock(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::VerifyPin(TelGeneralLogicStateMachineContext &context) { Default(context); }
void TelGeneralLogicStateMachineState::Default(TelGeneralLogicStateMachineContext &context)
{
	context.getOwner().HandleUnexpectedTransition();
}

/* ==================================================================
 * TelGeneralLogicStateMachineSm concrete states (15 states from 0x8125FDD2)
 * ================================================================== */

namespace TelGeneralLogicStateMachineSm {

class BbmcEventGroup : public TelGeneralLogicStateMachineState {
public:
	BbmcEventGroup(const char *name, int id) : TelGeneralLogicStateMachineState(name, id) {}
	virtual void OnEventBbmcComFailure(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcComFailure(); }
	virtual void OnEventBbmcStatusUpdate(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcStatusUpdate(); }
	virtual void OnEventBbmcNetinfo(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcForwardEvent(); }
	virtual void OnEventBbmcNetworkReady(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcNetworkReady(); }
	virtual void OnEventBbmcComDownAtSuspend(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcComDownAtSuspend(); }
	virtual void OnEventBbmcEnterLowBatt(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcEnterLowBatt(); }
	virtual void OnEventBbmcExitLowBatt(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcExitLowBatt(); }
	virtual void OnEventBbmcExceedHiTemp(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcExceedHiTemp(); }
	virtual void OnEventBbmcFallDownLowTemp(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcFallDownLowTemp(); }
	virtual void OnEventBbmcRegistrationReject(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcRegistrationReject(); }
	virtual void OnEventBbmcPacketCallEndReasonUpdate(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcPacketCallEndReasonUpdate(); }
	virtual void OnEventBbmcSimLockInfo(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcSimLockInfo(); }
	virtual void OnEventBbmcPlmnModeBit(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcPlmnModeBit(); }
	virtual void OnEventBbmcNetScanFin(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcNetScanFin(); }
	virtual void OnEventBbmcNetScanFailed(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcNetScanFailed(); }
	virtual void OnEventBbmcChangePinCodeFin(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcForwardEvent(); }
	virtual void OnEventBbmcChangePinCodeFailed(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcForwardEvent(); }
	virtual void OnEventBbmcPinProtectionFin(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcForwardEvent(); }
	virtual void OnEventBbmcPinProtectionFailed(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcForwardEvent(); }
	virtual void OnEventBbmcNetProfileSettingFin(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcForwardEvent(); }
	virtual void OnEventBbmcNetProfileSettingFailed(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcForwardEvent(); }
	virtual void OnEventBbmcNetRegisterSettingFin(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcForwardEvent(); }
	virtual void OnEventBbmcNetRegisterSettingFailed(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcForwardEvent(); }
};

class EventGroup : public BbmcEventGroup {
public:
	EventGroup(const char *name, int id) : BbmcEventGroup(name, id) {}
	virtual void OnEventBbmcNeedUpdatingDeviceInfo(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcNeedUpdatingDeviceInfo(); }
	virtual void OnEventBbmcPinStatusReady(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcPinStatusReady(); }
	virtual void OnEventBbmcPinNotRequired(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcPinNotRequired(); }
	virtual void OnEventBbmcPinRequired(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcPinRequired(); }
	virtual void OnEventBbmcPukRequired(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcPukRequired(); }
	virtual void OnEventBbmcPinPermanentlyBlocked(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcPinPermanentlyBlocked(); }
	virtual void OnEventBbmcSimBlockedNormalOperation(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcSimBlockedNormalOperation(); }
	virtual void OnEventBbmcSimPermanentlyBlocked(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcSimPermanentlyBlocked(); }
	virtual void OnEventSimEnabled(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcSimEnabled(); }
	virtual void OnEventSimDisabled(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcSimDisabled(); }
	virtual void OnEventAttributeError(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleAttributeError(); }
	virtual void OnEventMediatorComFailure(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleMediatorComFailure(); }
	virtual void OnEventMediatorInternalShutdown(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleMediatorInternalShutdown(); }
	virtual void OnEventMediatorInternalResume(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleMediatorInternalResume(); }
	virtual void OnEventMediatorInternalEnableWwan(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleMediatorInternalEnableWwan(); }
	virtual void OnEventMediatorInternalLivespaceReady(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleMediatorInternalLivespaceReady(); }
	virtual void OnEventMediatorInternalDeactivateTelReg(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleMediatorInternalDeactivateTelReg(); }
	virtual void OnEventMediatorInternalStartNetworkScan(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleMediatorInternalStartNetworkScan(); }
	virtual void OnEventMediatorInternalVerifyPin(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleMediatorInternalVerifyPin(); }
	virtual void OnEventMediatorInternalUnblockPin(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleMediatorInternalUnblockPin(); }
	virtual void OnEventMediatorInternalSetPinProtection(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleMediatorInternalSetPinProtection(); }
	virtual void OnEventMediatorInternalChangePinCode(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleMediatorInternalChangePinCode(); }
	virtual void OnEventMediatorInternalSetApnInfo(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleMediatorInternalSetApnInfo(); }
	virtual void OnEventMediatorInternalSetApnInfoWithBillingPlan(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleMediatorInternalSetApnInfoWithBillingPlan(); }
	virtual void OnEventMediatorInternalRestoreApnInfo(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleMediatorInternalRestoreApnInfo(); }
	virtual void OnEventMediatorInternalRemoveCurrentApnInfo(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleMediatorInternalRemoveCurrentApnInfo(); }
	virtual void OnEventMediatorInternalSetDataRoamingPermission(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleMediatorInternalSetDataRoamingPermission(); }
	virtual void OnEventMediatorInternalDeactivateSimLock(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleMediatorInternalDeactivateSimLock(); }
	virtual void OnEventMediatorInternalUnblockSimLock(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleMediatorInternalUnblockSimLock(); }
	virtual void OnEventMediatorInternalExitFromErrorState(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleMediatorInternalExitFromErrorState(); }
	virtual void OnEventMediatorInternalReTurnOn(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleMediatorInternalReTurnOn(); }
	virtual void OnEventMediatorInternalSimLockError(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleMediatorInternalSimLockError(); }
	virtual void OnEventNotifyCallback(TelGeneralLogicStateMachineContext &c) { c.getOwner().HandleBbmcForwardEvent(); }
};

class DefaultFunctions : public EventGroup {
public:
	DefaultFunctions(const char *name, int id) : EventGroup(name, id) {}
	virtual void GetGeneralLogicState(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionGetGeneralLogicState(); }
	virtual void GetFlightMode(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionGetFlightMode(); }
	virtual void SetFlightMode(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionSetFlightMode(); }
	virtual void GetPhoneNumber(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionGetPhoneNumber(); }
	virtual void GetIccid(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionGetIccid(); }
	virtual void GetPinProtection(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionGetPinProtection(); }
	virtual void GetPinStatus(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionGetPinStatus(); }
	virtual void GetPinRemain(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionGetPinRemain(); }
	virtual void GetSignalLevel(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionGetSignalLevel(); }
	virtual void GetNetworkInfo(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionGetNetworkInfo(); }
	virtual void GetRoamingInfo(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionGetRoamingInfo(); }
	virtual void GetMccMncOfImsi(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionGetMccMncOfImsi(); }
	virtual void GetMccMncOfNetwork(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionGetMccMncOfNetwork(); }
	virtual void GetOperatorProfileCount(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionGetOperatorProfileCount(); }
	virtual void GetOperatorProfile(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionGetOperatorProfile(); }
	virtual void GetApnInfoListCount(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionGetApnInfoListCount(); }
	virtual void GetApnInfoListItem(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionGetApnInfoListItem(); }
	virtual void GetNetworkScanInfoCount(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionGetNetworkScanInfoCount(); }
	virtual void GetNetworkScanInfo(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionGetNetworkScanInfo(); }
	virtual void GetNetRegistrationInfo(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionGetNetRegistrationInfo(); }
	virtual void CheckSimCondition(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionCheckSimCondition(); }
	virtual void IsOpenSimModel(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionIsOpenSimModel(); }
	virtual void GetConditionError(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionGetConditionError(); }
	virtual void GetSimLockDeactivateRemain(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionGetSimLockDeactivateRemain(); }
	virtual void GetSimLockUnblockRemain(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionGetSimLockUnblockRemain(); }
	virtual void VerifyPin(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionVerifyPin(); }
	virtual void UnblockPin(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionUnblockPin(); }
	virtual void SetPinProtection(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionSetPinProtection(); }
	virtual void ChangePinCode(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionChangePinCode(); }
	virtual void SetApnInfo(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionSetApnInfo(); }
	virtual void RestoreApnInfo(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionRestoreApnInfo(); }
	virtual void RemoveCurrentApnInfo(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionRemoveCurrentApnInfo(); }
	virtual void StartNetworkScan(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionStartNetworkScan(); }
	virtual void AbortNetworkScan(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionAbortNetworkScan(); }
	virtual void SetNetRegisterAuto(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionSetNetRegisterAuto(); }
	virtual void SetNetRegisterInfo(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionSetNetRegisterInfo(); }
	virtual void SetDataRoamingPermission(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionSetDataRoamingPermission(); }
	virtual void SetDataRoamingDefinition(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionSetDataRoamingDefinition(); }
	virtual void DeactivateSimLock(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionDeactivateSimLock(); }
	virtual void UnblockSimLock(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionUnblockSimLock(); }
	virtual void CheckImsiForOperatorCode(TelGeneralLogicStateMachineContext &c) { c.getOwner().ActionCheckImsiForOperatorCode(); }
};

class Initial;
class Booting;
class Booted;
class Initializing;
class Idle;
class Error;
class Fatal;
class Shutdown;

static DefaultFunctions s_defaultFunctions("TelGeneralLogicStateMachineSm::DefaultFunctions", 3);
static EventGroup s_eventGroup("TelGeneralLogicStateMachineSm::EventGroup", 9);
static BbmcEventGroup s_bbmcEventGroup("TelGeneralLogicStateMachineSm::BbmcEventGroup", 0);

class DefaultSetForBooted : public DefaultFunctions {
public:
	DefaultSetForBooted(const char *name, int id) : DefaultFunctions(name, id) {}
};
class DefaultSetForBooting : public DefaultFunctions {
public:
	DefaultSetForBooting(const char *name, int id) : DefaultFunctions(name, id) {}
};
class DefaultSetForIdle : public DefaultFunctions {
public:
	DefaultSetForIdle(const char *name, int id) : DefaultFunctions(name, id) {}
};
class DefaultSetForInitializing : public DefaultFunctions {
public:
	DefaultSetForInitializing(const char *name, int id) : DefaultFunctions(name, id) {}
};

class Booting : public DefaultSetForBooting {
public:
	Booting(const char *name, int id) : DefaultSetForBooting(name, id) {}
	virtual void Entry(TelGeneralLogicStateMachineContext &c) { c.getOwner().EnterStateCode(TEL_SM_STATE_BOOTING); }
	virtual void OnEventBbmcComBootOk(TelGeneralLogicStateMachineContext &c);
	virtual void OnEventBbmcComBootNg(TelGeneralLogicStateMachineContext &c);
	virtual void OnEventBbmcPukRequired(TelGeneralLogicStateMachineContext &c);
};

class Booted : public DefaultSetForBooted {
public:
	Booted(const char *name, int id) : DefaultSetForBooted(name, id) {}
	virtual void Entry(TelGeneralLogicStateMachineContext &c) { c.getOwner().EnterStateCode(TEL_SM_STATE_BOOTED); }
	virtual void OnEventBbmcSetupReady(TelGeneralLogicStateMachineContext &c);
	virtual void OnEventBbmcPinStatusReady(TelGeneralLogicStateMachineContext &c);
};

class Initializing : public DefaultSetForInitializing {
public:
	Initializing(const char *name, int id) : DefaultSetForInitializing(name, id) {}
	virtual void Entry(TelGeneralLogicStateMachineContext &c) { c.getOwner().EnterStateCode(TEL_SM_STATE_INITIALIZING); }
	virtual void OnEventBbmcSetupReady(TelGeneralLogicStateMachineContext &c);
};

class Idle : public DefaultSetForIdle {
public:
	Idle(const char *name, int id) : DefaultSetForIdle(name, id) {}
	virtual void Entry(TelGeneralLogicStateMachineContext &c) { c.getOwner().EnterIdleState(); }
	virtual void OnEventMediatorInternalShutdown(TelGeneralLogicStateMachineContext &c);
};

class Error : public DefaultFunctions {
public:
	Error(const char *name, int id) : DefaultFunctions(name, id) {}
	virtual void Entry(TelGeneralLogicStateMachineContext &c) { c.getOwner().EnterErrorState(); }
	virtual void OnEventMediatorInternalExitFromErrorState(TelGeneralLogicStateMachineContext &c);
};

class Fatal : public DefaultFunctions {
public:
	Fatal(const char *name, int id) : DefaultFunctions(name, id) {}
	virtual void Entry(TelGeneralLogicStateMachineContext &c) { c.getOwner().EnterFatalState(); }
};

class Shutdown : public DefaultFunctions {
public:
	Shutdown(const char *name, int id) : DefaultFunctions(name, id) {}
	virtual void Entry(TelGeneralLogicStateMachineContext &c) { c.getOwner().EnterStateCode(TEL_SM_STATE_SHUTDOWN); }
};

class Initial : public DefaultFunctions {
public:
	Initial(const char *name, int id) : DefaultFunctions(name, id) {}
	virtual void Entry(TelGeneralLogicStateMachineContext &c) { c.getOwner().EnterStateCode(TEL_SM_STATE_INITIAL); }
	virtual void TurnOn(TelGeneralLogicStateMachineContext &c);
};

static Initial s_initial("TelGeneralLogicStateMachineSm::Initial", 12);
static Booting s_booting("TelGeneralLogicStateMachineSm::Booting", 2);
static Booted s_booted("TelGeneralLogicStateMachineSm::Booted", 1);
static Initializing s_initializing("TelGeneralLogicStateMachineSm::Initializing", 13);
static Idle s_idle("TelGeneralLogicStateMachineSm::Idle", 11);
static Error s_error("TelGeneralLogicStateMachineSm::Error", 8);
static Fatal s_fatal("TelGeneralLogicStateMachineSm::Fatal", 10);
static Shutdown s_shutdown("TelGeneralLogicStateMachineSm::Shutdown", 14);
static DefaultSetForBooted s_defaultSetForBooted("TelGeneralLogicStateMachineSm::DefaultSetForBooted", 4);
static DefaultSetForBooting s_defaultSetForBooting("TelGeneralLogicStateMachineSm::DefaultSetForBooting", 5);
static DefaultSetForIdle s_defaultSetForIdle("TelGeneralLogicStateMachineSm::DefaultSetForIdle", 6);
static DefaultSetForInitializing s_defaultSetForInitializing("TelGeneralLogicStateMachineSm::DefaultSetForInitializing", 7);

void Initial::TurnOn(TelGeneralLogicStateMachineContext &c)
{
	c.getOwner().ActionInitialTurnOn();
	c.setState(s_booting);
	c.getState().Entry(c);
}

void Booting::OnEventBbmcComBootOk(TelGeneralLogicStateMachineContext &c)
{
	c.getOwner().HandleBbmcComBootOk();
	c.setState(s_booted);
	c.getState().Entry(c);
}

void Booting::OnEventBbmcComBootNg(TelGeneralLogicStateMachineContext &c)
{
	c.getOwner().HandleBbmcComBootNg();
	c.setState(s_error);
	c.getState().Entry(c);
}

void Booting::OnEventBbmcPukRequired(TelGeneralLogicStateMachineContext &c)
{
	c.getOwner().HandleBbmcPukRequired();
	c.setState(s_error);
	c.getState().Entry(c);
}

void Booted::OnEventBbmcSetupReady(TelGeneralLogicStateMachineContext &c)
{
	c.getOwner().HandleBbmcSetupReady();
	c.setState(s_initializing);
	c.getState().Entry(c);
}

void Booted::OnEventBbmcPinStatusReady(TelGeneralLogicStateMachineContext &c)
{
	c.getOwner().ApplyInitialApnSettings();
	c.setState(s_initializing);
	c.getState().Entry(c);
}

void Initializing::OnEventBbmcSetupReady(TelGeneralLogicStateMachineContext &c)
{
	c.getOwner().HandleBbmcSetupReady();
	c.setState(s_idle);
	c.getState().Entry(c);
}

void Idle::OnEventMediatorInternalShutdown(TelGeneralLogicStateMachineContext &c)
{
	c.getOwner().HandleMediatorInternalShutdown();
	c.setState(s_shutdown);
	c.getState().Entry(c);
}

void Error::OnEventMediatorInternalExitFromErrorState(TelGeneralLogicStateMachineContext &c)
{
	c.getOwner().HandleMediatorInternalExitFromErrorState();
	c.setState(s_idle);
	c.getState().Entry(c);
}

} /* namespace TelGeneralLogicStateMachineSm */

TelGeneralLogicStateMachineState &g_telGeneralSmInitialState =
	TelGeneralLogicStateMachineSm::s_initial;

void TelGeneralLogicStateMachineContext::enterStartState()
{
	getState().Entry(*this);
}

/* ==================================================================
 * TelGeneralLogicMediator (0x81255774..0x8125EF83)
 * ================================================================== */

/* 0x81255774 */
TelGeneralLogicMediator::TelGeneralLogicMediator(TelBbmcAdapterInterface *bbmcAdapter,
						 TelGeneralLogicNetCtl *netCtl)
	: TelGeneralLogicMediatorBase("SceTelGenLogicMediatorObsv"),
	  TelMessageThread("SceTelGeneralLogicMediator", 0x1000010E, 0x4000),
	  m_smcMutex("SceTelGenLogicMediatorSmc", 0),
	  m_listenerMutex("SceTelGenLogicMediatorCb", 0),
	  m_bbmcAdapter(bbmcAdapter),
	  m_netCtl(netCtl),
	  m_cachedSimCondition(0),
	  m_cachedFlightMode(0),
	  m_debugDiagFlag(0),
	  m_operatorAppLaunched(false),
	  m_debugForceFlag(0),
	  m_stateMachine(m_action),
	  m_telRegAppId(0),
	  m_operatorAppId(0),
	  m_scanActive(false),
	  m_powerTickActive(false),
	  m_debugLogStage(0),
	  m_debugLogEnabled(false),
	  m_networkReportCache(NULL),
	  m_networkReportOffset(0)
{
}

/* 0x81255950 */
TelGeneralLogicMediator::~TelGeneralLogicMediator()
{
	if (m_networkReportCache != NULL) {
		delete m_networkReportCache;
		m_networkReportCache = NULL;
	}
}

/* 0x81255AD6 */
TelephonyResult TelGeneralLogicMediator::Initialize()
{
	TelephonyResult res;
	m_action.Initialize(this, m_bbmcAdapter, m_netCtl);
	m_action.AddObserver(this);
	res = TelTimerManager::Initialize();

	SceShell_83D16CA8(5, AppActivatedCallback, this);
	SceShell_83D16CA8(6, AppDeactivatedCallback, this);
	SceShell_83D16CA8(0, AppEndedCallback, this);

	s_telPowerCallbackId = -1;
	int cbid = sceKernelCreateCallback("SceTelehony", 0, PowerCallback, this);
	if (cbid >= 0) {
		if (scePowerRegisterCallback(cbid) >= 0)
			s_telPowerCallbackId = cbid;
		else
			sceKernelDeleteCallback(cbid);
	}

	SceShell_7FE4E732(0, LivespaceCallback, this);
	StartThread(NULL);
	return res;
}

/* 0x81255BE6 */
TelephonyResult TelGeneralLogicMediator::Terminate()
{
	TelephonyResult res;
	m_action.Terminate();
	m_action.RemoveObserver(this);
	TelTimerManager::Terminate();

	SceShell_D4C7D2B7(0, LivespaceCallback, this);
	if (s_telPowerCallbackId != -1) {
		scePowerUnregisterCallback(s_telPowerCallbackId);
		sceKernelDeleteCallback(s_telPowerCallbackId);
		s_telPowerCallbackId = -1;
	}
	SceShell_E3D3A162(0, AppEndedCallback, this);
	SceShell_E3D3A162(5, AppActivatedCallback, this);
	SceShell_E3D3A162(6, AppDeactivatedCallback, this);

	m_bbmcAdapter->RemoveObserver(this);
	TelAttributeManager::GetInstance()->RemoveObserver(this);
	StopThread();
	return res;
}

/* 0x81255CCC */
TelephonyResult TelGeneralLogicMediator::StartLogic()
{
	TelEventInfo ev(TEL_EV_INTERNAL_TURN_ON, -1, -1);
	PostMessage(ev);
	return TelephonyResult();
}

/* 0x81255DDE */
int TelGeneralLogicMediator::StartModem()
{
	TelephonyResult res;
	return ExecuteTurnOnInternal(0);
}

int TelGeneralLogicMediator::StopModemSoft()
{
	TelEventInfo ev(TEL_EV_INTERNAL_TURN_OFF_SOFT, -1, -1);
	PostMessage(ev);
	return 0;
}

int TelGeneralLogicMediator::StopModemForce()
{
	return m_action.SetBbmcTurnOff(true).GetCode();
}

/* 0x812561BE */
int TelGeneralLogicMediator::AddGeneralListener(TelephonyGeneralListener listener, void *userData)
{
	m_listenerMutex.Lock();
	ShellEventListener *entry = new ShellEventListener(
		reinterpret_cast<ShellEventCallback>(listener), userData);
	ListenerMap::iterator it = lists.find(TEL_EV_LISTENER_GENERAL_INFO);
	if (it == lists.end()) {
		ShellEventListenerList *list = new ShellEventListenerList();
		list->Add(entry);
		lists.insert(paf::pair<int, ShellEventListenerList *>(
			TEL_EV_LISTENER_GENERAL_INFO, list));
	} else {
		it->second->Add(entry);
	}
	BroadcastGeneralInfo();
	m_listenerMutex.Unlock();
	return 0;
}

/* 0x81256322 */
int TelGeneralLogicMediator::RemoveGeneralListener(TelephonyGeneralListener listener, void *userData)
{
	m_listenerMutex.Lock();
	ListenerMap::iterator it = lists.find(TEL_EV_LISTENER_GENERAL_INFO);
	if (it != lists.end()) {
		ShellEventListenerList *list = it->second;
		ShellEventListener *found = list->Find(
			reinterpret_cast<ShellEventCallback>(listener), userData);
		if (found != NULL) {
			if (list->sending) {
				found->removed = true;
			} else {
				list->listeners.remove(found);
				delete found;
			}
		}
	}
	m_listenerMutex.Unlock();
	return 0;
}

int TelGeneralLogicMediator::GetPhoneNumberString(char *outNumber)
{
	if (outNumber == NULL)
		return static_cast<int>(0x80102802u);
	TelPhoneNumber num;
	TelephonyResult res = GetPhoneNumber(&num);
	if (res.GetCode() == 0) {
		const paf::string &s = num.GetDigits();
		sce_paf_strncpy(outNumber, s.c_str(), 31);
		outNumber[31] = '\0';
	}
	return res.GetCode();
}

int TelGeneralLogicMediator::CheckSimConditionCode() { return CheckSimCondition().GetCode(); }

int TelGeneralLogicMediator::GetControlKeyStateCode()
{
	int state = 0;
	TelephonyResult res = GetControlKeyState(&state);
	return (res.GetCode() == 0) ? state : res.GetCode();
}

int TelGeneralLogicMediator::GetControlKeyBlockTypeCode()
{
	int type = 0;
	TelephonyResult res = GetControlKeyBlockType(&type);
	return (res.GetCode() == 0) ? type : res.GetCode();
}

/* 0x81256598 */
int TelGeneralLogicMediator::GetAntennaDisplayType()
{
	TelAttributeManager *mgr = TelAttributeManager::GetInstance();
	TelAttributeValue attr(0x60001);
	TelephonyResult res = mgr->GetAttribute(&attr);
	return (res.GetCode() == 0) ? attr.intValue : 0;
}
int TelGeneralLogicMediator::CheckContentDownloadCode(int serviceType) { return CheckContentDownloadAllowed(serviceType).GetCode(); }

TelephonyResult TelGeneralLogicMediator::CheckImsiForOperatorCode(int *inOutOperatorCode, bool *outMatched)
{
	m_smcMutex.Lock();
	if (inOutOperatorCode != NULL)
		m_action.checkOperatorCode = *inOutOperatorCode;
	m_action.checkOperatorMatched = false;
	m_action.SetCurrentApiId(TEL_API_CHECK_IMSI_FOR_OPERATOR_CODE);
	m_stateMachine.CheckImsiForOperatorCode();
	TelephonyResult res = m_action.GetApiResult(TEL_API_CHECK_IMSI_FOR_OPERATOR_CODE);
	if (inOutOperatorCode != NULL)
		*inOutOperatorCode = m_action.checkOperatorCode;
	if (outMatched != NULL)
		*outMatched = m_action.checkOperatorMatched;
	m_smcMutex.Unlock();
	return res;
}

/* 0x8125A098 */
int TelGeneralLogicMediator::GetCountryCode(paf::string *outCountry)
{
	TelephonyPlmn plmn;
	if (GetMccMncOfImsi(&plmn).GetCode() == 0 &&
	    plmn.GetCountryCode(outCountry)) {
		return 0;
	}
	return static_cast<int>(0x80102803u);
}

int TelGeneralLogicMediator::GetProductTargetOperatorCode(int *outOperator)
{
	return GetProductTargetOperator(outOperator).GetCode();
}

/* Service interface forwarding to SMC state machine */
#define TEL_MED_SMC_CALL(apiId, smMethod) \
	TelephonyResult res; \
	m_smcMutex.Lock(); \
	m_action.SetCurrentApiId(apiId); \
	TelBbmcSharedData::SetStaticInt(TEL_ATTR_BBMC_SYSINFO_EXTRA, apiId); \
	m_stateMachine.smMethod(); \
	res = m_action.GetApiResult(apiId); \
	TelBbmcSharedData::SetStaticInt(TEL_ATTR_BBMC_SYSINFO_EXTRA, (apiId) | 0x40); \
	(void)res.GetCode(); \
	m_smcMutex.Unlock(); \
	return res

TelephonyResult TelGeneralLogicMediator::GetGeneralLogicState(int *outState)
{
	TelephonyResult res;
	m_smcMutex.Lock();
	m_action.SetCurrentApiId(TEL_API_GET_STATE);
	TelBbmcSharedData::SetStaticInt(TEL_ATTR_BBMC_SYSINFO_EXTRA, TEL_API_GET_STATE);
	m_stateMachine.GetGeneralLogicState();
	res = m_action.GetApiResult(TEL_API_GET_STATE);
	TelBbmcSharedData::SetStaticInt(TEL_ATTR_BBMC_SYSINFO_EXTRA, TEL_API_GET_STATE | 0x40);
	if (outState != NULL)
		*outState = m_action.GetStateCode();
	(void)res.GetCode();
	m_smcMutex.Unlock();
	return res;
}

TelephonyResult TelGeneralLogicMediator::SetFlightMode(int enabled)
{
	TelephonyResult res;
	m_smcMutex.Lock();
	m_action.flightModeInput = (bool)enabled;
	m_action.SetCurrentApiId(TEL_API_SET_FLIGHT_MODE);
	TelBbmcSharedData::SetStaticInt(TEL_ATTR_BBMC_SYSINFO_EXTRA, TEL_API_SET_FLIGHT_MODE);
	m_stateMachine.SetFlightMode();
	res = m_action.GetApiResult(TEL_API_SET_FLIGHT_MODE);
	TelBbmcSharedData::SetStaticInt(TEL_ATTR_BBMC_SYSINFO_EXTRA, TEL_API_SET_FLIGHT_MODE | 0x40);
	(void)res.GetCode();
	m_smcMutex.Unlock();
	return res;
}

TelephonyResult TelGeneralLogicMediator::GetFlightMode(bool *outEnabled)
{
	m_smcMutex.Lock();
	m_action.SetCurrentApiId(TEL_API_GET_FLIGHT_MODE);
	m_stateMachine.GetFlightMode();
	TelephonyResult res = m_action.GetApiResult(TEL_API_GET_FLIGHT_MODE);
	if (outEnabled != NULL)
		*outEnabled = m_action.flightModeOutput;
	m_smcMutex.Unlock();
	return res;
}

TelephonyResult TelGeneralLogicMediator::SetEnableWwan(bool enabled)
{
	TelEventInfo ev(TEL_EV_INTERNAL_ENABLE_WWAN, -1, enabled ? 1 : 0);
	PostMessage(ev);
	return TelephonyResult();
}

/* 0x8125687C */
TelephonyResult TelGeneralLogicMediator::GetEnableWwan(bool *outEnabled)
{
	TelAttributeManager *mgr = TelAttributeManager::GetInstance();
	TelAttributeValue attr(0x30002);
	TelephonyResult res = mgr->GetAttribute(&attr);
	if (res.GetCode() == 0)
		*outEnabled = (attr.intValue != 0);
	return res;
}

TelephonyResult TelGeneralLogicMediator::GetPhoneNumber(TelPhoneNumber *outNumber)
{
	m_smcMutex.Lock();
	m_action.SetCurrentApiId(TEL_API_GET_PHONE_NUMBER);
	m_stateMachine.GetPhoneNumber();
	TelephonyResult res = m_action.GetApiResult(TEL_API_GET_PHONE_NUMBER);
	if (outNumber != NULL && res.GetCode() == 0)
		*outNumber = m_action.phoneNumber;
	m_smcMutex.Unlock();
	return res;
}

/* 0x81256AD8 */
TelephonyResult TelGeneralLogicMediator::GetImei(paf::string *outImei)
{
	TelAttributeManager *mgr = TelAttributeManager::GetInstance();
	TelAttributeValue attr(0x40001);
	TelephonyResult res = mgr->GetAttribute(&attr);
	*outImei = attr.stringValue;
	return res;
}

TelephonyResult TelGeneralLogicMediator::GetIccid(paf::string *outIccid)
{
	m_smcMutex.Lock();
	m_action.SetCurrentApiId(TEL_API_GET_ICCID);
	m_stateMachine.GetIccid();
	TelephonyResult res = m_action.GetApiResult(TEL_API_GET_ICCID);
	if (outIccid != NULL && res.GetCode() == 0)
		*outIccid = m_action.iccid;
	m_smcMutex.Unlock();
	return res;
}

TelephonyResult TelGeneralLogicMediator::VerifyPin(const TelPinCode &pin)
{
	m_smcMutex.Lock();
	m_action.verifyPinCode = pin;
	m_action.SetCurrentApiId(TEL_API_VERIFY_PIN);
	m_stateMachine.VerifyPin();
	TelephonyResult res = m_action.GetApiResult(TEL_API_VERIFY_PIN);
	m_smcMutex.Unlock();
	return res;
}

TelephonyResult TelGeneralLogicMediator::UnblockPin(const TelUnblockPinInfo &unblockInfo)
{
	TelephonyResult res;
	TelUnblockPinInfo infoLocal(unblockInfo);
	m_smcMutex.Lock();
	m_action.unblockPuk = infoLocal.GetPuk();
	m_action.unblockNewPin = infoLocal.GetNewPin();
	m_action.SetCurrentApiId(TEL_API_UNBLOCK_PIN);
	TelBbmcSharedData::SetStaticInt(TEL_ATTR_BBMC_SYSINFO_EXTRA, TEL_API_UNBLOCK_PIN);
	m_stateMachine.UnblockPin();
	res = m_action.GetApiResult(TEL_API_UNBLOCK_PIN);
	TelBbmcSharedData::SetStaticInt(TEL_ATTR_BBMC_SYSINFO_EXTRA, TEL_API_UNBLOCK_PIN | 0x40);
	if (res.GetCode() == 0) {
		infoLocal = TelUnblockPinInfo(m_action.unblockPuk.GetCode(),
					      m_action.unblockNewPin.GetCode());
	}
	m_smcMutex.Unlock();
	if (res.GetCode() == 0) {
		TelUnblockPinEvent ev(798, infoLocal);
		PostMessage(ev);
	}
	return res;
}

TelephonyResult TelGeneralLogicMediator::SetPinProtection(bool enable, const TelPinCode &pin)
{
	TelephonyResult res;
	bool enableLocal = enable;
	TelPinCode pinLocal(pin);
	m_smcMutex.Lock();
	m_action.pinProtectionInput = enableLocal;
	m_action.protectionPinCode = pinLocal;
	m_action.SetCurrentApiId(TEL_API_SET_PIN_PROTECTION);
	TelBbmcSharedData::SetStaticInt(TEL_ATTR_BBMC_SYSINFO_EXTRA, TEL_API_SET_PIN_PROTECTION);
	m_stateMachine.SetPinProtection();
	res = m_action.GetApiResult(TEL_API_SET_PIN_PROTECTION);
	TelBbmcSharedData::SetStaticInt(TEL_ATTR_BBMC_SYSINFO_EXTRA, TEL_API_SET_PIN_PROTECTION | 0x40);
	if (res.GetCode() == 0) {
		enableLocal = m_action.pinProtectionInput;
		pinLocal = m_action.protectionPinCode;
	}
	m_smcMutex.Unlock();
	if (res.GetCode() == 0) {
		TelPinCodeEvent ev(799, pinLocal, enableLocal ? 1 : 0);
		PostMessage(ev);
	}
	return res;
}

TelephonyResult TelGeneralLogicMediator::GetPinProtection(bool *outEnabled)
{
	m_smcMutex.Lock();
	m_action.SetCurrentApiId(TEL_API_GET_PIN_PROTECTION);
	m_stateMachine.GetPinProtection();
	TelephonyResult res = m_action.GetApiResult(TEL_API_GET_PIN_PROTECTION);
	if (outEnabled != NULL)
		*outEnabled = m_action.pinProtectionOutput;
	m_smcMutex.Unlock();
	return res;
}

TelephonyResult TelGeneralLogicMediator::GetPinStatus(int *outStatus)
{
	m_smcMutex.Lock();
	m_action.SetCurrentApiId(TEL_API_GET_PIN_STATUS);
	m_stateMachine.GetPinStatus();
	TelephonyResult res = m_action.GetApiResult(TEL_API_GET_PIN_STATUS);
	if (outStatus != NULL)
		*outStatus = m_action.pinStatusOutput;
	m_smcMutex.Unlock();
	return res;
}

TelephonyResult TelGeneralLogicMediator::GetPinRemain(int *outRemain)
{
	m_smcMutex.Lock();
	m_action.SetCurrentApiId(TEL_API_GET_PIN_REMAIN);
	m_stateMachine.GetPinRemain();
	TelephonyResult res = m_action.GetApiResult(TEL_API_GET_PIN_REMAIN);
	if (outRemain != NULL)
		*outRemain = m_action.pinRemainOutput;
	m_smcMutex.Unlock();
	return res;
}

TelephonyResult TelGeneralLogicMediator::ChangePinCode(const TelPinCode &oldPin, const TelPinCode &newPin)
{
	TelephonyResult res;
	TelPinCode oldLocal(oldPin);
	TelPinCode newLocal(newPin);
	m_smcMutex.Lock();
	m_action.changeOldPin = oldLocal;
	m_action.changeNewPin = newLocal;
	m_action.SetCurrentApiId(TEL_API_CHANGE_PIN_CODE);
	TelBbmcSharedData::SetStaticInt(TEL_ATTR_BBMC_SYSINFO_EXTRA, TEL_API_CHANGE_PIN_CODE);
	m_stateMachine.ChangePinCode();
	res = m_action.GetApiResult(TEL_API_CHANGE_PIN_CODE);
	TelBbmcSharedData::SetStaticInt(TEL_ATTR_BBMC_SYSINFO_EXTRA, TEL_API_CHANGE_PIN_CODE | 0x40);
	if (res.GetCode() == 0) {
		oldLocal = m_action.changeOldPin;
		newLocal = m_action.changeNewPin;
	}
	m_smcMutex.Unlock();
	if (res.GetCode() == 0) {
		paf::vector<TelPinCode> pins;
		pins.push_back(oldLocal);
		pins.push_back(newLocal);
		TelChangePinEvent ev(800, pins);
		PostMessage(ev);
	}
	return res;
}

TelephonyResult TelGeneralLogicMediator::SetEventCallback(TelGeneralEventCallback callback, void *userData)
{
	return m_action.SetEventCallback(callback, userData);
}

TelephonyResult TelGeneralLogicMediator::SetLegacyCallback(TelGeneralLegacyCallback callback, void *userData)
{
	return m_action.SetLegacyCallback(callback, userData);
}

TelephonyResult TelGeneralLogicMediator::SetApnInfo(const TelephonyOperator &apnInfo, bool saveToRegistry)
{
	TelephonyResult res;
	TelephonyOperator apnLocal(apnInfo);
	bool saveLocal = saveToRegistry;
	m_smcMutex.Lock();
	m_action.apnCredentials = apnLocal;
	m_action.saveApnToRegistry = saveLocal;
	m_action.SetCurrentApiId(TEL_API_SET_APN_INFO);
	TelBbmcSharedData::SetStaticInt(TEL_ATTR_BBMC_SYSINFO_EXTRA, TEL_API_SET_APN_INFO);
	m_stateMachine.SetApnInfo();
	res = m_action.GetApiResult(TEL_API_SET_APN_INFO);
	TelBbmcSharedData::SetStaticInt(TEL_ATTR_BBMC_SYSINFO_EXTRA, TEL_API_SET_APN_INFO | 0x40);
	if (res.GetCode() == 0) {
		apnLocal = m_action.apnCredentials;
		saveLocal = m_action.saveApnToRegistry;
	}
	m_smcMutex.Unlock();
	if (res.GetCode() == 0) {
		TelSetApnEvent ev(801, apnLocal, saveLocal ? 1 : 0);
		PostMessage(ev);
	}
	return res;
}

TelephonyResult TelGeneralLogicMediator::SetApnInfoWithBillingPlan(const TelOperatorApnInfo &apnInfo, bool saveToRegistry)
{
	TelSetApnBillingEvent ev(apnInfo, saveToRegistry);
	PostMessage(ev);
	return TelephonyResult();
}

TelephonyResult TelGeneralLogicMediator::GetUnsupportedProfile()
{
	TelephonyResult res;
	res.SetCode(TEL_ERR_NOT_SUPPORTED);
	return res;
}

TelephonyResult TelGeneralLogicMediator::RestoreApnInfo()
{
	TEL_MED_SMC_CALL(TEL_API_RESTORE_APN_INFO, RestoreApnInfo);
}

TelephonyResult TelGeneralLogicMediator::GetMccMncOfImsi(TelephonyPlmn *outPlmn)
{
	m_smcMutex.Lock();
	m_action.SetCurrentApiId(TEL_API_GET_MCC_MNC_OF_IMSI);
	m_stateMachine.GetMccMncOfImsi();
	TelephonyResult res = m_action.GetApiResult(TEL_API_GET_MCC_MNC_OF_IMSI);
	if (outPlmn != NULL && res.GetCode() == 0)
		*outPlmn = m_action.imsiPlmn;
	m_smcMutex.Unlock();
	return res;
}

TelephonyResult TelGeneralLogicMediator::GetMccMncOfNetwork(TelephonyPlmn *outPlmn)
{
	m_smcMutex.Lock();
	m_action.SetCurrentApiId(TEL_API_GET_MCC_MNC_OF_NETWORK);
	m_stateMachine.GetMccMncOfNetwork();
	TelephonyResult res = m_action.GetApiResult(TEL_API_GET_MCC_MNC_OF_NETWORK);
	if (outPlmn != NULL && res.GetCode() == 0)
		*outPlmn = m_action.networkPlmn;
	m_smcMutex.Unlock();
	return res;
}

TelephonyResult TelGeneralLogicMediator::GetSimActivationState(int *outActivationState)
{
	return (m_netCtl != NULL) ? m_netCtl->GetSimActivationState(outActivationState) : TelephonyResult(TEL_ERR_NOT_SUPPORTED);
}

TelephonyResult TelGeneralLogicMediator::GetProductTargetOperator(int *outOperator)
{
	if (outOperator != NULL)
		*outOperator = 0;
	return TelephonyResult();
}

TelephonyResult TelGeneralLogicMediator::GetOperatorProfileCount(int *outCount)
{
	m_smcMutex.Lock();
	m_action.SetCurrentApiId(TEL_API_GET_OPERATOR_PROFILE_COUNT);
	m_stateMachine.GetOperatorProfileCount();
	TelephonyResult res = m_action.GetApiResult(TEL_API_GET_OPERATOR_PROFILE_COUNT);
	if (outCount != NULL)
		*outCount = m_action.operatorProfileCount;
	m_smcMutex.Unlock();
	return res;
}

TelephonyResult TelGeneralLogicMediator::GetOperatorProfile(int index, TelOperatorProfile *outProfile)
{
	m_smcMutex.Lock();
	m_action.operatorProfileIndex = index;
	m_action.SetCurrentApiId(TEL_API_GET_OPERATOR_PROFILE);
	m_stateMachine.GetOperatorProfile();
	TelephonyResult res = m_action.GetApiResult(TEL_API_GET_OPERATOR_PROFILE);
	if (outProfile != NULL && res.GetCode() == 0)
		*outProfile = m_action.operatorProfile;
	m_smcMutex.Unlock();
	return res;
}

TelephonyResult TelGeneralLogicMediator::GetApnInfoListCount(int *outCount)
{
	m_smcMutex.Lock();
	m_action.SetCurrentApiId(TEL_API_GET_APN_INFO_LIST_COUNT);
	m_stateMachine.GetApnInfoListCount();
	TelephonyResult res = m_action.GetApiResult(TEL_API_GET_APN_INFO_LIST_COUNT);
	if (outCount != NULL)
		*outCount = m_action.apnListCount;
	m_smcMutex.Unlock();
	return res;
}

TelephonyResult TelGeneralLogicMediator::GetApnInfoListItem(int index, TelOperatorApnInfo *outApnInfo)
{
	m_smcMutex.Lock();
	m_action.apnListIndex = index;
	m_action.SetCurrentApiId(TEL_API_GET_APN_INFO_LIST_ITEM);
	m_stateMachine.GetApnInfoListItem();
	TelephonyResult res = m_action.GetApiResult(TEL_API_GET_APN_INFO_LIST_ITEM);
	if (outApnInfo != NULL && res.GetCode() == 0)
		*outApnInfo = m_action.apnListItem;
	m_smcMutex.Unlock();
	return res;
}

/* 0x81258694 */
TelephonyResult TelGeneralLogicMediator::GetCurrentApnInfo(TelephonyOperator *outApnInfo)
{
	TelephonyResult res;
	paf::string name;
	paf::string userId;
	paf::string password;
	TelAttributeManager *mgr = TelAttributeManager::GetInstance();

	{
		TelAttributeValue attr(0x20004);
		res = mgr->GetAttribute(&attr);
		name = attr.stringValue;
	}
	{
		TelAttributeValue attr(0x20005);
		res = mgr->GetAttribute(&attr);
		userId = attr.stringValue;
	}
	{
		TelAttributeValue attr(0x20006);
		res = mgr->GetAttribute(&attr);
		password = attr.stringValue;
	}
	outApnInfo->SetCredentials(name, userId, password);
	return res;
}

TelephonyResult TelGeneralLogicMediator::RemoveCurrentApnInfo()
{
	TEL_MED_SMC_CALL(TEL_API_REMOVE_CURRENT_APN_INFO, RemoveCurrentApnInfo);
}

TelephonyResult TelGeneralLogicMediator::StartNetworkScan()
{
	TEL_MED_SMC_CALL(TEL_API_START_NETWORK_SCAN, StartNetworkScan);
}

TelephonyResult TelGeneralLogicMediator::AbortNetworkScan()
{
	TEL_MED_SMC_CALL(TEL_API_ABORT_NETWORK_SCAN, AbortNetworkScan);
}

TelephonyResult TelGeneralLogicMediator::GetNetworkScanInfoCount(int *outCount)
{
	m_smcMutex.Lock();
	m_action.SetCurrentApiId(TEL_API_GET_NETWORK_SCAN_INFO_COUNT);
	m_stateMachine.GetNetworkScanInfoCount();
	TelephonyResult res = m_action.GetApiResult(TEL_API_GET_NETWORK_SCAN_INFO_COUNT);
	if (outCount != NULL)
		*outCount = m_action.networkScanCount;
	m_smcMutex.Unlock();
	return res;
}

TelephonyResult TelGeneralLogicMediator::GetNetworkScanInfo(int index, TelNetScanInfo *outScanInfo)
{
	m_smcMutex.Lock();
	m_action.networkScanIndex = index;
	m_action.SetCurrentApiId(TEL_API_GET_NETWORK_SCAN_INFO);
	m_stateMachine.GetNetworkScanInfo();
	TelephonyResult res = m_action.GetApiResult(TEL_API_GET_NETWORK_SCAN_INFO);
	if (outScanInfo != NULL && res.GetCode() == 0)
		*outScanInfo = m_action.networkScanItem;
	m_smcMutex.Unlock();
	return res;
}

TelephonyResult TelGeneralLogicMediator::SetNetRegisterAuto()
{
	TEL_MED_SMC_CALL(TEL_API_SET_NET_REGISTER_AUTO, SetNetRegisterAuto);
}

TelephonyResult TelGeneralLogicMediator::SetNetRegisterInfo(const TelNetScanInfo &scanInfo)
{
	m_smcMutex.Lock();
	m_action.manualRegisterTarget = scanInfo;
	m_action.SetCurrentApiId(TEL_API_SET_NET_REGISTER_INFO);
	m_stateMachine.SetNetRegisterInfo();
	TelephonyResult res = m_action.GetApiResult(TEL_API_SET_NET_REGISTER_INFO);
	m_smcMutex.Unlock();
	return res;
}

TelephonyResult TelGeneralLogicMediator::GetNetRegistrationInfo(TelNetworkInfo *outInfo)
{
	m_smcMutex.Lock();
	m_action.SetCurrentApiId(TEL_API_GET_NET_REGISTRATION_INFO);
	m_stateMachine.GetNetRegistrationInfo();
	TelephonyResult res = m_action.GetApiResult(TEL_API_GET_NET_REGISTRATION_INFO);
	if (outInfo != NULL && res.GetCode() == 0)
		*outInfo = m_action.netRegistrationInfo;
	m_smcMutex.Unlock();
	return res;
}

/* 0x81258FAA */
TelephonyResult TelGeneralLogicMediator::GetSavedNetworkSelection(TelNetworkInfo *outInfo)
{
	TelephonyResult res;
	TelAttributeManager *mgr = TelAttributeManager::GetInstance();
	TelAttributeValue mccAttr(0x20008);
	res = mgr->GetAttribute(&mccAttr);
	int mcc = (res.GetCode() == 0) ? mccAttr.intValue : 0;

	TelAttributeValue mncAttr(0x20009);
	res = mgr->GetAttribute(&mncAttr);
	int mnc = (res.GetCode() == 0) ? mncAttr.intValue : 0;

	outInfo->SetPlmnCodes(static_cast<SceUInt16>(mcc), static_cast<SceUInt16>(mnc));

	TelAttributeValue rssiAttr(0x2000D);
	res = mgr->GetAttribute(&rssiAttr);
	int rssi = rssiAttr.intValue;
	outInfo->SetSignalRssi(rssi);
	return res;
}

/* 0x81259196 */
TelephonyResult TelGeneralLogicMediator::SetRegistrationAppNetMode(int enableRestricted)
{
	TelephonyResult res;
	SceAppMgrAppStatus status;
	int ret = sceAppMgrGetStatusByName("NPXS10084", &status);
	if (ret != 0)
		ret = sceAppMgrGetStatusByName("NPXS10037", &status);
	if (ret == 0) {
		int mode = (enableRestricted != 0) ? 2 : 0;
		int err = SceNetInternal_0DFC23D6(status.processId, mode, 0);
		if (err != 0)
			res.SetCode(err);
	}
	return res;
}

TelephonyResult TelGeneralLogicMediator::SetDataRoamingPermission(bool allow)
{
	TelephonyResult res;
	bool allowLocal = allow;
	m_smcMutex.Lock();
	m_action.dataRoamingPermission = allowLocal;
	m_action.SetCurrentApiId(TEL_API_SET_DATA_ROAMING_PERMISSION);
	TelBbmcSharedData::SetStaticInt(TEL_ATTR_BBMC_SYSINFO_EXTRA, TEL_API_SET_DATA_ROAMING_PERMISSION);
	m_stateMachine.SetDataRoamingPermission();
	res = m_action.GetApiResult(TEL_API_SET_DATA_ROAMING_PERMISSION);
	TelBbmcSharedData::SetStaticInt(TEL_ATTR_BBMC_SYSINFO_EXTRA, TEL_API_SET_DATA_ROAMING_PERMISSION | 0x40);
	if (res.GetCode() == 0)
		allowLocal = m_action.dataRoamingPermission;
	m_smcMutex.Unlock();
	if (res.GetCode() == 0) {
		TelEventInfo ev(828, -1, -1);
		ev.SetEventArg(allowLocal);
		PostMessage(ev);
	}
	return res;
}

TelephonyResult TelGeneralLogicMediator::GetDataRoamingPermission(bool *outAllowed)
{
	TelephonyResult res;
	TelAttributeManager *mgr = TelAttributeManager::GetInstance();
	TelAttributeValue attr(0x2000B);
	res = mgr->GetAttribute(&attr);
	int val = attr.intValue;
	if (res.GetCode() != 0) {
		val = 1;
		res = TelephonyResult();
	}
	*outAllowed = (val != 0);
	return res;
}

TelephonyResult TelGeneralLogicMediator::SetDataRoamingDefinition(int definition)
{
	TelephonyResult res;
	m_smcMutex.Lock();
	m_action.dataRoamingDefinition = static_cast<unsigned char>(definition);
	m_action.SetCurrentApiId(TEL_API_SET_DATA_ROAMING_DEFINITION);
	TelBbmcSharedData::SetStaticInt(TEL_ATTR_BBMC_SYSINFO_EXTRA, TEL_API_SET_DATA_ROAMING_DEFINITION);
	m_stateMachine.SetDataRoamingDefinition();
	res = m_action.GetApiResult(TEL_API_SET_DATA_ROAMING_DEFINITION);
	TelBbmcSharedData::SetStaticInt(TEL_ATTR_BBMC_SYSINFO_EXTRA, TEL_API_SET_DATA_ROAMING_DEFINITION | 0x40);
	(void)res.GetCode();
	m_smcMutex.Unlock();
	return res;
}

TelephonyResult TelGeneralLogicMediator::CheckSimCondition()
{
	TEL_MED_SMC_CALL(TEL_API_CHECK_SIM_CONDITION, CheckSimCondition);
}

TelephonyResult TelGeneralLogicMediator::GetNetworkStatusReport(paf::string *outReport)
{
	return (m_bbmcAdapter != NULL) ? m_bbmcAdapter->GetNetworkStatusReport(outReport) : TelephonyResult(TEL_ERR_NOT_SUPPORTED);
}

TelephonyResult TelGeneralLogicMediator::GetDeviceInfoReport(paf::string *outReport)
{
	return (m_bbmcAdapter != NULL) ? m_bbmcAdapter->GetDeviceInfoReport(outReport) : TelephonyResult(TEL_ERR_NOT_SUPPORTED);
}

TelephonyResult TelGeneralLogicMediator::GetIsComExist(int *outExists)
{
	TelephonyResult res;
	TelAttributeManager *mgr = TelAttributeManager::GetInstance();
	TelAttributeValue attr(0x20002);
	res = mgr->GetAttribute(&attr);
	int val = attr.intValue;
	if (res.GetCode() != 0)
		val = 0;
	*outExists = (val != 0);
	return res;
}

int TelGeneralLogicMediator::IsComExist()
{
	TelephonyResult res;
	int exists = 0;
	res = GetIsComExist(&exists);
	return exists;
}

/* 0x812595D6 */
TelephonyResult TelGeneralLogicMediator::GetIsApnInit(int *outInitialized)
{
	TelAttributeManager *mgr = TelAttributeManager::GetInstance();
	TelAttributeValue attr(0x20007);
	TelephonyResult res = mgr->GetAttribute(&attr);
	int val = (res.GetCode() == 0) ? attr.intValue : 0;
	*outInitialized = (val != 0);
	return res;
}

TelephonyResult TelGeneralLogicMediator::IsOpenSimModel(bool *outOpenModel)
{
	TelephonyResult res;
	m_smcMutex.Lock();
	m_action.openSimModel = *outOpenModel;
	m_action.SetCurrentApiId(TEL_API_IS_OPEN_SIM_MODEL);
	TelBbmcSharedData::SetStaticInt(TEL_ATTR_BBMC_SYSINFO_EXTRA, TEL_API_IS_OPEN_SIM_MODEL);
	m_stateMachine.IsOpenSimModel();
	res = m_action.GetApiResult(TEL_API_IS_OPEN_SIM_MODEL);
	TelBbmcSharedData::SetStaticInt(TEL_ATTR_BBMC_SYSINFO_EXTRA, TEL_API_IS_OPEN_SIM_MODEL | 0x40);
	if (res.GetCode() == 0)
		*outOpenModel = (m_action.openSimModel != 0);
	m_smcMutex.Unlock();
	return res;
}

/* 0x8125981C */
TelephonyResult TelGeneralLogicMediator::GetNetworkSelectionMode(int *outMode)
{
	TelAttributeManager *mgr = TelAttributeManager::GetInstance();
	TelAttributeValue attr(0x2000A);
	TelephonyResult res = mgr->GetAttribute(&attr);
	int val = (res.GetCode() == 0) ? attr.intValue : 0;
	*outMode = (val != 0);
	return res;
}

TelephonyResult TelGeneralLogicMediator::GetConditionError(TelephonyResult *outConditionError)
{
	TelephonyResult res;
	*outConditionError = m_action.GetHighestPriorityError();
	return res;
}

TelephonyResult TelGeneralLogicMediator::DeactivateSimLock(const TelCarrierLockKey &key)
{
	TelephonyResult res;
	TelCarrierLockKey keyLocal(key);
	m_smcMutex.Lock();
	m_action.deactivateSimLockKey = keyLocal;
	m_action.SetCurrentApiId(TEL_API_DEACTIVATE_SIM_LOCK);
	TelBbmcSharedData::SetStaticInt(TEL_ATTR_BBMC_SYSINFO_EXTRA, TEL_API_DEACTIVATE_SIM_LOCK);
	m_stateMachine.DeactivateSimLock();
	res = m_action.GetApiResult(TEL_API_DEACTIVATE_SIM_LOCK);
	TelBbmcSharedData::SetStaticInt(TEL_ATTR_BBMC_SYSINFO_EXTRA, TEL_API_DEACTIVATE_SIM_LOCK | 0x40);
	if (res.GetCode() == 0)
		keyLocal = m_action.deactivateSimLockKey;
	m_smcMutex.Unlock();
	if (res.GetCode() != 0) {
		TelEventInfo errEv(1080, -1, -1);
		errEv.SetEventArg(res.GetCode());
		PostMessage(errEv);
	} else {
		TelCarrierLockKeyEvent ev(808, keyLocal);
		PostMessage(ev);
	}
	return res;
}

TelephonyResult TelGeneralLogicMediator::UnblockSimLock(const TelControlKey &key)
{
	TelephonyResult res;
	TelControlKey keyLocal(key);
	m_smcMutex.Lock();
	m_action.unblockSimLockKey = keyLocal;
	m_action.SetCurrentApiId(TEL_API_UNBLOCK_SIM_LOCK);
	TelBbmcSharedData::SetStaticInt(TEL_ATTR_BBMC_SYSINFO_EXTRA, TEL_API_UNBLOCK_SIM_LOCK);
	m_stateMachine.UnblockSimLock();
	res = m_action.GetApiResult(TEL_API_UNBLOCK_SIM_LOCK);
	TelBbmcSharedData::SetStaticInt(TEL_ATTR_BBMC_SYSINFO_EXTRA, TEL_API_UNBLOCK_SIM_LOCK | 0x40);
	if (res.GetCode() == 0)
		keyLocal = m_action.unblockSimLockKey;
	m_smcMutex.Unlock();
	if (res.GetCode() != 0) {
		TelEventInfo errEv(1082, -1, -1);
		errEv.SetEventArg(res.GetCode());
		NotifyObservers(errEv);
	} else {
		TelControlKeyEvent ev(809, keyLocal);
		PostMessage(ev);
	}
	return res;
}

TelephonyResult TelGeneralLogicMediator::GetSimLockDeactivateRemain(int *outRemain)
{
	m_smcMutex.Lock();
	m_action.SetCurrentApiId(TEL_API_GET_SIM_LOCK_DEACTIVATE_REMAIN);
	m_stateMachine.GetSimLockDeactivateRemain();
	TelephonyResult res = m_action.GetApiResult(TEL_API_GET_SIM_LOCK_DEACTIVATE_REMAIN);
	if (outRemain != NULL)
		*outRemain = m_action.simLockDeactivateRemain;
	m_smcMutex.Unlock();
	return res;
}

TelephonyResult TelGeneralLogicMediator::GetSimLockUnblockRemain(int *outRemain)
{
	m_smcMutex.Lock();
	m_action.SetCurrentApiId(TEL_API_GET_SIM_LOCK_UNBLOCK_REMAIN);
	m_stateMachine.GetSimLockUnblockRemain();
	TelephonyResult res = m_action.GetApiResult(TEL_API_GET_SIM_LOCK_UNBLOCK_REMAIN);
	if (outRemain != NULL)
		*outRemain = m_action.simLockUnblockRemain;
	m_smcMutex.Unlock();
	return res;
}

TelephonyResult TelGeneralLogicMediator::GetControlKeyState(int *outState)
{
	return (m_bbmcAdapter != NULL) ? m_bbmcAdapter->GetControlKeyState(outState) : TelephonyResult(TEL_ERR_NOT_SUPPORTED);
}

TelephonyResult TelGeneralLogicMediator::GetControlKeyBlockType(int *outBlockType)
{
	return (m_bbmcAdapter != NULL) ? m_bbmcAdapter->GetControlKeyBlockType(outBlockType) : TelephonyResult(TEL_ERR_NOT_SUPPORTED);
}

/* 0x81259EA4 */
TelephonyResult TelGeneralLogicMediator::GetCurrentSignalLevel(int *outLevel)
{
	TelephonyResult res;
	m_cachedNetworkInfo.GetSignalLevel(outLevel);
	return res;
}

/* 0x81259EE2 */
TelephonyResult TelGeneralLogicMediator::SetBillingPlan(const int *billingPlan)
{
	TelephonyResult res;
	int value = *billingPlan;
	TelAttributeManager *mgr = TelAttributeManager::GetInstance();
	{
		TelAttributeValue attr(0x20015);
		attr.SetInt(value);
		res = mgr->SetAttribute(attr);
	}
	res.GetCode();
	return res;
}

/* 0x81259FDA */
TelephonyResult TelGeneralLogicMediator::GetBillingPlan(int *outBillingPlan)
{
	TelephonyResult res;
	*outBillingPlan = 0;
	int val = 0;
	{
		TelAttributeManager *mgr = TelAttributeManager::GetInstance();
		TelAttributeValue attr(0x20015);
		res = mgr->GetAttribute(&attr);
		val = attr.intValue;
	}
	if (res.GetCode() == 0)
		*outBillingPlan = val;
	return res;
}

TelephonyResult TelGeneralLogicMediator::SetDebugLogEnabled(bool enabled)
{
	m_debugLogEnabled = enabled;
	if (!enabled) {
		TelBbmcLogManager *logMgr = TelBbmcLogManager::GetInstance();
		if (logMgr != NULL)
			logMgr->ClearLog();
	}
	return TelephonyResult();
}

extern "C" void *_ZnajPN3paf6memory13HeapAllocatorE(SceSize size, paf::memory::HeapAllocator *alloc);

/* 0x8125AAB4 */
TelephonyResult TelGeneralLogicMediator::ReadDebugLogLine(paf::string *outLine)
{
	TelephonyResult res;
	outLine->assign(NULL, 0);
	if (m_debugLogStage == 0) {
		res = ReadNetworkReportLine(outLine);
		if (res.GetCode() == 0 && outLine->empty() && m_debugLogEnabled) {
			TelBbmcLogManager::GetInstance()->RewindRead();
			TelephonyResult readRes;
			char *buf = static_cast<char *>(
				_ZnajPN3paf6memory13HeapAllocatorE(257, telGetAllocator()));
			int len = TelBbmcLogManager::GetInstance()->ReadFormatted(buf, 255);
			if (static_cast<unsigned int>(len) > 256u)
				len = 256;
			buf[len] = '\0';
			*outLine = paf::string(buf);
			delete[] buf;
			res = readRes;
			if (res.GetCode() == 0 && !outLine->empty())
				m_debugLogStage = 1;
		}
	} else if (m_debugLogStage == 1) {
		TelephonyResult readRes;
		char *buf = static_cast<char *>(
			_ZnajPN3paf6memory13HeapAllocatorE(257, telGetAllocator()));
		int len = TelBbmcLogManager::GetInstance()->ReadFormatted(buf, 255);
		if (static_cast<unsigned int>(len) > 256u)
			len = 256;
		buf[len] = '\0';
		*outLine = paf::string(buf);
		delete[] buf;
		res = readRes;
		if (res.GetCode() == 0 && outLine->empty())
			m_debugLogStage = 0;
	} else {
		m_debugLogStage = 0;
	}
	return res;
}

TelephonyResult TelGeneralLogicMediator::SetDebugDiagFlag(const int *flagValue)
{
	if (flagValue != NULL)
		m_debugDiagFlag = *flagValue;
	return TelephonyResult();
}

TelephonyResult TelGeneralLogicMediator::GetDebugDiagFlag(int *outFlagValue)
{
	if (outFlagValue != NULL)
		*outFlagValue = m_debugDiagFlag;
	return TelephonyResult();
}

TelephonyResult TelGeneralLogicMediator::SetDebugForceFlag(const int *flagValue)
{
	if (flagValue != NULL)
		m_debugForceFlag = *flagValue;
	return TelephonyResult();
}

TelephonyResult TelGeneralLogicMediator::GetDebugForceFlag(int *outFlagValue)
{
	if (outFlagValue != NULL)
		*outFlagValue = m_debugForceFlag;
	return TelephonyResult();
}

TelephonyResult TelGeneralLogicMediator::IsSimActivated(int *outActivated)
{
	return GetSimActivationState(outActivated);
}

TelephonyResult TelGeneralLogicMediator::GetLatestArchiveVersion(SceUInt32 *outVersion)
{
	return (m_bbmcAdapter != NULL) ? m_bbmcAdapter->GetLatestArchiveVersion(outVersion) : TelephonyResult(TEL_ERR_NOT_SUPPORTED);
}

TelephonyResult TelGeneralLogicMediator::GetArchiveVersion(SceUInt32 *outVersion)
{
	return (m_bbmcAdapter != NULL) ? m_bbmcAdapter->GetArchiveVersion(outVersion) : TelephonyResult(TEL_ERR_NOT_SUPPORTED);
}

TelephonyResult TelGeneralLogicMediator::CheckComVersion(bool *outMatches)
{
	TelephonyResult ret;
	*outMatches = false;
	ret = m_bbmcAdapter->CheckComVersion(outMatches);
	if (ret.GetCode() == static_cast<int>(0x8033070Fu))
		ret.SetCode(static_cast<int>(0x8010283Eu));
	else
		(void)ret.GetCode();
	return ret;
}

TelephonyResult TelGeneralLogicMediator::ReleasePdpContext()
{
	return (m_bbmcAdapter != NULL) ? m_bbmcAdapter->ReleasePdpContext() : TelephonyResult(TEL_ERR_NOT_SUPPORTED);
}

TelephonyResult TelGeneralLogicMediator::StartApnListDownload()
{
	return telStartApnInfoListDownloader();
}

TelephonyResult TelGeneralLogicMediator::CheckContentDownloadAllowed(int serviceType)
{
	return (m_netCtl != NULL) ? m_netCtl->CheckContentDownloadAllowed(serviceType) : TelephonyResult(TEL_ERR_NOT_SUPPORTED);
}

TelephonyResult TelGeneralLogicMediator::GetDownloadSizeLimit(unsigned int serviceType, SceInt64 *outLimitBytes)
{
	return (m_netCtl != NULL) ? m_netCtl->GetDownloadSizeLimit(serviceType, outLimitBytes) : TelephonyResult(TEL_ERR_NOT_SUPPORTED);
}

TelephonyResult TelGeneralLogicMediator::CheckRoamingDownloadAllowed(unsigned int serviceType)
{
	return (m_netCtl != NULL) ? m_netCtl->CheckRoamingDownloadAllowed(serviceType) : TelephonyResult(TEL_ERR_NOT_SUPPORTED);
}

/* 0x8125AF9E */
TelephonyResult TelGeneralLogicMediator::GetModemFirmwareVersion(paf::string *outVersion)
{
	TelephonyResult res;
	outVersion->clear();
	res = m_bbmcAdapter->GetFirmwareRevision(outVersion);
	if (res.GetCode() == 0) {
		paf::string delim("] - ");
		paf::string::size_type pos = outVersion->find(delim);
		if (pos != paf::string::npos)
			*outVersion = outVersion->substr(pos + delim.size(), paf::string::npos);
	}
	return res;
}

TelephonyResult TelGeneralLogicMediator::GetUpdateListUrl(paf::string *outUrl)
{
	return (m_netCtl != NULL) ? m_netCtl->GetUpdateListUrl(outUrl) : TelephonyResult(TEL_ERR_NOT_SUPPORTED);
}

TelephonyResult TelGeneralLogicMediator::NotifyPluginState(const char *pluginName, int stateValue)
{
	(void)pluginName;
	(void)stateValue;
	return TelephonyResult();
}

extern "C" int sceKernelPowerTick(int type);

/* 0x8125B13A */
__attribute__((noinline)) TelephonyResult TelGeneralLogicMediator::OnAttributeChanged(
	const TelEventInfo &event)
{
	TelephonyResult res;
	switch (event.GetEventArg()) {
	case 0x20002: case 0x20003: case 0x20004: case 0x20005: case 0x20006:
	case 0x20007: case 0x20008: case 0x20009: case 0x2000A: case 0x2000B:
	case 0x2000C: case 0x2000D: case 0x2000E: case 0x2000F: case 0x20010:
	case 0x20011: case 0x20012: case 0x20013: case 0x20014: case 0x20015:
	case 0x20016:
		break;
	default:
		break;
	}
	return res;
}

/* 0x8125B17C */
void TelGeneralLogicMediator::OnNotify(const TelEventInfo &event)
{
#define TEL_ON_NOTIFY_POST(evId) \
	case (evId): { \
		TelephonyResult res; \
		res = PostMessage(event); \
		break; \
	}
	int id = event.GetEventId();
	switch (id) {
	TEL_ON_NOTIFY_POST(517)
	TEL_ON_NOTIFY_POST(519)
	TEL_ON_NOTIFY_POST(520)
	TEL_ON_NOTIFY_POST(522)
	TEL_ON_NOTIFY_POST(769)
	TEL_ON_NOTIFY_POST(772)
	TEL_ON_NOTIFY_POST(773)
	TEL_ON_NOTIFY_POST(774)
	TEL_ON_NOTIFY_POST(775)
	TEL_ON_NOTIFY_POST(776)
	TEL_ON_NOTIFY_POST(779)
	TEL_ON_NOTIFY_POST(780)
	TEL_ON_NOTIFY_POST(781)
	TEL_ON_NOTIFY_POST(784)
	TEL_ON_NOTIFY_POST(785)
	TEL_ON_NOTIFY_POST(786)
	TEL_ON_NOTIFY_POST(787)
	TEL_ON_NOTIFY_POST(788)
	TEL_ON_NOTIFY_POST(789)
	TEL_ON_NOTIFY_POST(790)
	TEL_ON_NOTIFY_POST(791)
	TEL_ON_NOTIFY_POST(796)
	TEL_ON_NOTIFY_POST(797)
	TEL_ON_NOTIFY_POST(798)
	TEL_ON_NOTIFY_POST(799)
	TEL_ON_NOTIFY_POST(800)
	TEL_ON_NOTIFY_POST(801)
	TEL_ON_NOTIFY_POST(802)
	TEL_ON_NOTIFY_POST(803)
	TEL_ON_NOTIFY_POST(804)
	TEL_ON_NOTIFY_POST(805)
	TEL_ON_NOTIFY_POST(811)
	TEL_ON_NOTIFY_POST(813)
	TEL_ON_NOTIFY_POST(814)
	TEL_ON_NOTIFY_POST(816)
	TEL_ON_NOTIFY_POST(817)
	TEL_ON_NOTIFY_POST(821)
	TEL_ON_NOTIFY_POST(822)
	TEL_ON_NOTIFY_POST(823)
	TEL_ON_NOTIFY_POST(824)
	TEL_ON_NOTIFY_POST(826)
	TEL_ON_NOTIFY_POST(829)
	TEL_ON_NOTIFY_POST(1025)
	TEL_ON_NOTIFY_POST(1026)
	TEL_ON_NOTIFY_POST(1027)
	TEL_ON_NOTIFY_POST(1028)
	TEL_ON_NOTIFY_POST(1029)
	TEL_ON_NOTIFY_POST(1030)
	TEL_ON_NOTIFY_POST(1031)
	TEL_ON_NOTIFY_POST(1033)
	TEL_ON_NOTIFY_POST(1034)
	TEL_ON_NOTIFY_POST(1037)
	TEL_ON_NOTIFY_POST(1038)
	TEL_ON_NOTIFY_POST(1056)
	TEL_ON_NOTIFY_POST(1057)
	TEL_ON_NOTIFY_POST(1058)
	TEL_ON_NOTIFY_POST(1059)
	TEL_ON_NOTIFY_POST(1061)
	TEL_ON_NOTIFY_POST(1062)
	TEL_ON_NOTIFY_POST(1063)
	TEL_ON_NOTIFY_POST(1064)
	TEL_ON_NOTIFY_POST(1067)
	TEL_ON_NOTIFY_POST(1068)
	TEL_ON_NOTIFY_POST(1076)
	TEL_ON_NOTIFY_POST(1077)
	TEL_ON_NOTIFY_POST(1083)
	TEL_ON_NOTIFY_POST(1086)
	TEL_ON_NOTIFY_POST(1087)
	TEL_ON_NOTIFY_POST(1088)
	TEL_ON_NOTIFY_POST(1089)
	TEL_ON_NOTIFY_POST(1795)
	case 818:
		if (m_powerTickActive) {
			sceKernelPowerTick(0);
			TelephonyResult res;
			TelEventInfo timerEv(818, -1, -1);
			SceUID timerId = -1;
			res = TelTimerManager::GetInstance()->StartTimer(
				1000, static_cast<TelObserver *>(this), &timerId, timerEv);
			m_powerTickActive = true;
			(void)res.GetCode();
		}
		break;
	case 819: {
		TelephonyResult res;
		TelEventInfo timerEv(818, -1, -1);
		SceUID timerId = -1;
		res = TelTimerManager::GetInstance()->StartTimer(
			1000, static_cast<TelObserver *>(this), &timerId, timerEv);
		m_powerTickActive = true;
		(void)res.GetCode();
		break;
	}
	case 820:
		m_powerTickActive = false;
		break;
	case 827:
		NotifyObservers(event);
		break;
	case 1793:
		OnAttributeChanged(event);
		break;
	default:
		break;
	}
#undef TEL_ON_NOTIFY_POST
}

/* 0x8125BE8A..0x8125D7E3: Out-of-line event dispatch helpers called by OnHandleEvent */
__attribute__((noinline)) TelephonyResult
TelGeneralLogicMediator::HandleBbmcComBootOk(const TelEventInfo &event)
{
	TelephonyResult result;
	m_smcMutex.Lock();
	m_action.SetEvent(event);
	m_stateMachine.OnEventBbmcComBootOk();
	m_smcMutex.Unlock();
	return result;
}

__attribute__((noinline)) TelephonyResult
TelGeneralLogicMediator::HandleBbmcComBootNg(const TelEventInfo &event)
{
	TelephonyResult result;
	m_smcMutex.Lock();
	m_action.SetEvent(event);
	m_stateMachine.OnEventBbmcComBootNg();
	m_smcMutex.Unlock();
	return result;
}

__attribute__((noinline)) TelephonyResult
TelGeneralLogicMediator::HandleMediatorComFailure(const TelEventInfo &event)
{
	TelephonyResult result;
	m_smcMutex.Lock();
	m_action.SetEvent(event);
	m_stateMachine.OnEventMediatorComFailure();
	m_smcMutex.Unlock();
	TelEventInfo notifyEv(770, event.GetEventArg(), event.GetEventResult());
	NotifyObservers(notifyEv);
	return result;
}

__attribute__((noinline)) TelephonyResult
TelGeneralLogicMediator::HandleBbmcNeedUpdatingDeviceInfo(const TelEventInfo &event)
{
	TelephonyResult result;
	m_smcMutex.Lock();
	m_action.SetEvent(event);
	m_stateMachine.OnEventBbmcNeedUpdatingDeviceInfo();
	m_smcMutex.Unlock();
	return result;
}

__attribute__((noinline)) TelephonyResult
TelGeneralLogicMediator::HandleBbmcSetupReady(const TelEventInfo &event)
{
	TelephonyResult result;
	m_smcMutex.Lock();
	m_action.SetEvent(event);
	m_stateMachine.OnEventBbmcSetupReady();
	m_smcMutex.Unlock();
	return result;
}

__attribute__((noinline)) TelephonyResult
TelGeneralLogicMediator::HandleBbmcNetworkReady(const TelEventInfo &event)
{
	TelephonyResult result;
	m_smcMutex.Lock();
	m_action.SetEvent(event);
	m_stateMachine.OnEventBbmcNetworkReady();
	m_smcMutex.Unlock();
	return result;
}

__attribute__((noinline)) TelephonyResult
TelGeneralLogicMediator::HandleBbmcPinRequired(const TelEventInfo &event)
{
	TelephonyResult result;
	TelEventInfo ev(event);
	ev.SetEventResult(m_cachedSimCondition);
	m_smcMutex.Lock();
	m_action.SetEvent(ev);
	m_stateMachine.OnEventBbmcPinRequired();
	m_smcMutex.Unlock();
	return result;
}

__attribute__((noinline)) TelephonyResult
TelGeneralLogicMediator::HandleBbmcPukRequired(const TelEventInfo &event)
{
	TelephonyResult result;
	TelEventInfo ev(event);
	ev.SetEventResult(m_cachedSimCondition);
	m_smcMutex.Lock();
	m_action.SetEvent(ev);
	m_stateMachine.OnEventBbmcPukRequired();
	m_smcMutex.Unlock();
	return result;
}

__attribute__((noinline)) TelephonyResult
TelGeneralLogicMediator::HandleBbmcPinNotRequired(const TelEventInfo &event)
{
	TelephonyResult result;
	TelEventInfo ev(event);
	ev.SetEventResult(m_cachedSimCondition);
	m_smcMutex.Lock();
	m_action.SetEvent(ev);
	m_stateMachine.OnEventBbmcPinNotRequired();
	m_smcMutex.Unlock();
	return result;
}

__attribute__((noinline)) TelephonyResult
TelGeneralLogicMediator::HandleBbmcPinPermanentlyBlocked(const TelEventInfo &event)
{
	TelephonyResult result;
	TelEventInfo ev(event);
	ev.SetEventResult(m_cachedSimCondition);
	m_smcMutex.Lock();
	m_action.SetEvent(ev);
	m_stateMachine.OnEventBbmcPinPermanentlyBlocked();
	m_smcMutex.Unlock();
	return result;
}

__attribute__((noinline)) TelephonyResult
TelGeneralLogicMediator::HandleBbmcNetScanFin(const TelEventInfo &event)
{
	TelephonyResult result;
	m_smcMutex.Lock();
	m_action.SetEvent(event);
	m_stateMachine.OnEventBbmcNetScanFin();
	m_smcMutex.Unlock();
	m_scanActive = false;
	return result;
}

__attribute__((noinline)) TelephonyResult
TelGeneralLogicMediator::HandleBbmcNetScanFailed(const TelEventInfo &event)
{
	TelephonyResult result;
	m_smcMutex.Lock();
	m_action.SetEvent(event);
	m_stateMachine.OnEventBbmcNetScanFailed();
	m_smcMutex.Unlock();
	m_scanActive = false;
	return result;
}

__attribute__((noinline)) TelephonyResult
TelGeneralLogicMediator::HandleBbmcPinStatusReady(const TelEventInfo &event)
{
	TelephonyResult result;
	TelEventInfo ev(event);
	ev.SetEventResult(m_cachedSimCondition);
	m_smcMutex.Lock();
	m_action.SetEvent(ev);
	m_stateMachine.OnEventBbmcPinStatusReady();
	m_smcMutex.Unlock();
	return result;
}

__attribute__((noinline)) TelephonyResult
TelGeneralLogicMediator::HandleBbmcExceedHiTemp(const TelEventInfo &event)
{
	TelephonyResult result;
	m_smcMutex.Lock();
	m_action.SetEvent(event);
	m_stateMachine.OnEventBbmcExceedHiTemp();
	m_smcMutex.Unlock();
	m_cachedFlightMode = 1;
	BroadcastGeneralInfo();
	NotifyObservers(event);
	return result;
}

__attribute__((noinline)) TelephonyResult
TelGeneralLogicMediator::HandleBbmcPacketCallEndReasonUpdate(const TelEventInfo &event)
{
	TelephonyResult result;
	TelCallEndReasonInfo reason(
		static_cast<const TelBbmcCallEndEvent &>(event).GetCallEndReason());
	int callEndType = 0;
	int reasonCode = 0;
	reason.GetFirstReason(&callEndType, &reasonCode);
	paf::thread::RMutex::main_thread_mutex.Lock();
	paf::Plugin *initCheck = paf::Plugin::Find("tel_initial_check_plugin");
	paf::thread::RMutex::main_thread_mutex.Unlock();
	if (m_action.HasMatchingCallEndReason(callEndType, reasonCode) &&
	    !m_operatorAppLaunched && m_telRegAppId == -1 && initCheck == NULL) {
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventBbmcPacketCallEndReasonUpdate();
		m_smcMutex.Unlock();
	}
	m_action.DispatchToCallbacks(event);
	return result;
}

__attribute__((noinline)) TelephonyResult
TelGeneralLogicMediator::HandleBbmcComFwUpdateNotice(const TelEventInfo &event)
{
	TelephonyResult result;
	TelNetworkInfo netInfo(
		static_cast<const TelBbmcNetworkEvent &>(event).GetNetworkInfo());
	if (netInfo.GetRegistrationState() != m_cachedNetworkInfo.GetRegistrationState()) {
		result = SetDataRoamingDefinition(netInfo.GetRegistrationState() == 2 ? 1 : 0);
		result.GetCode();
	}
	m_cachedNetworkInfo = netInfo;
	BroadcastGeneralInfo();
	return result;
}

__attribute__((noinline)) TelephonyResult
TelGeneralLogicMediator::HandleInternalVerifyPin(const TelEventInfo &event)
{
	TelephonyResult result;
	TelPinCode pin(static_cast<const TelPinCodeEvent &>(event).GetPin());
	m_smcMutex.Lock();
	m_action.internalVerifyPin = pin;
	m_action.internalVerifyPinCallerId = m_cachedSimCondition;
	m_action.SetCurrentApiId(TEL_API_INTERNAL_VERIFY_PIN);
	TelBbmcSharedData::SetStaticInt(0x80028u, TEL_API_INTERNAL_VERIFY_PIN);
	m_stateMachine.OnEventMediatorInternalVerifyPin();
	result = m_action.GetApiResult(TEL_API_INTERNAL_VERIFY_PIN);
	TelBbmcSharedData::SetStaticInt(0x80028u, TEL_API_INTERNAL_VERIFY_PIN + 0x40);
	if (result.GetCode() == 0) {
		pin = m_action.internalVerifyPin;
		m_cachedSimCondition = m_action.internalVerifyPinCallerId;
	}
	m_smcMutex.Unlock();
	return result;
}

__attribute__((noinline)) TelephonyResult
TelGeneralLogicMediator::HandleInternalUnblockPin(const TelEventInfo &event)
{
	TelephonyResult result;
	TelUnblockPinInfo info(static_cast<const TelUnblockPinEvent &>(event).GetInfo());
	m_smcMutex.Lock();
	m_action.internalUnblockPin = info;
	m_action.SetCurrentApiId(TEL_API_INTERNAL_UNBLOCK_PIN);
	TelBbmcSharedData::SetStaticInt(0x80028u, TEL_API_INTERNAL_UNBLOCK_PIN);
	m_stateMachine.OnEventMediatorInternalUnblockPin();
	result = m_action.GetApiResult(TEL_API_INTERNAL_UNBLOCK_PIN);
	TelBbmcSharedData::SetStaticInt(0x80028u, TEL_API_INTERNAL_UNBLOCK_PIN + 0x40);
	if (result.GetCode() == 0)
		info = m_action.internalUnblockPin;
	m_smcMutex.Unlock();
	return result;
}

__attribute__((noinline)) TelephonyResult
TelGeneralLogicMediator::HandleInternalSetPinProtection(const TelEventInfo &event)
{
	TelephonyResult result;
	bool enable = (event.GetEventResult() != 0);
	TelPinCode pin(static_cast<const TelPinCodeEvent &>(event).GetPin());
	m_smcMutex.Lock();
	m_action.internalProtectionEnable = enable;
	m_action.internalProtectionPin = pin;
	m_action.SetCurrentApiId(TEL_API_INTERNAL_SET_PIN_PROTECTION);
	TelBbmcSharedData::SetStaticInt(0x80028u, TEL_API_INTERNAL_SET_PIN_PROTECTION);
	m_stateMachine.OnEventMediatorInternalSetPinProtection();
	result = m_action.GetApiResult(TEL_API_INTERNAL_SET_PIN_PROTECTION);
	TelBbmcSharedData::SetStaticInt(0x80028u, TEL_API_INTERNAL_SET_PIN_PROTECTION + 0x40);
	if (result.GetCode() == 0)
		pin = m_action.internalProtectionPin;
	m_smcMutex.Unlock();
	return result;
}

__attribute__((noinline)) TelephonyResult
TelGeneralLogicMediator::HandleInternalChangePinCode(const TelEventInfo &event)
{
	TelephonyResult result;
	TelObjectList<TelPinCode> pins(
		static_cast<const TelChangePinEvent &>(event).GetData());
	m_smcMutex.Lock();
	m_action.internalChangePins = pins;
	m_action.SetCurrentApiId(TEL_API_INTERNAL_CHANGE_PIN_CODE);
	TelBbmcSharedData::SetStaticInt(0x80028u, TEL_API_INTERNAL_CHANGE_PIN_CODE);
	m_stateMachine.OnEventMediatorInternalChangePinCode();
	result = m_action.GetApiResult(TEL_API_INTERNAL_CHANGE_PIN_CODE);
	TelBbmcSharedData::SetStaticInt(0x80028u, TEL_API_INTERNAL_CHANGE_PIN_CODE + 0x40);
	if (result.GetCode() == 0)
		pins = m_action.internalChangePins;
	m_smcMutex.Unlock();
	return result;
}

__attribute__((noinline)) TelephonyResult
TelGeneralLogicMediator::HandleInternalSetApnInfo(const TelEventInfo &event)
{
	TelephonyResult result;
	TelephonyOperator apn(static_cast<const TelSetApnEvent &>(event).GetApnInfo());
	bool save = (event.GetEventResult() != 0);
	m_smcMutex.Lock();
	m_action.internalApnCredentials = apn;
	m_action.internalApnSaveFlag = save;
	m_action.SetCurrentApiId(TEL_API_INTERNAL_SET_APN_INFO);
	TelBbmcSharedData::SetStaticInt(0x80028u, TEL_API_INTERNAL_SET_APN_INFO);
	m_stateMachine.OnEventMediatorInternalSetApnInfo();
	result = m_action.GetApiResult(TEL_API_INTERNAL_SET_APN_INFO);
	TelBbmcSharedData::SetStaticInt(0x80028u, TEL_API_INTERNAL_SET_APN_INFO + 0x40);
	if (result.GetCode() == 0)
		apn = m_action.internalApnCredentials;
	m_smcMutex.Unlock();
	return result;
}

__attribute__((noinline)) TelephonyResult
TelGeneralLogicMediator::HandleInternalSetApnInfoWithBillingPlan(const TelEventInfo &event)
{
	TelephonyResult result;
	TelOperatorApnInfo apn(static_cast<const TelSetApnBillingEvent &>(event).GetApnInfo());
	bool save = (event.GetEventResult() != 0);
	m_smcMutex.Lock();
	m_action.internalBillingApn = apn;
	m_action.internalBillingSaveFlag = save;
	m_action.SetCurrentApiId(TEL_API_INTERNAL_SET_APN_INFO_BILLING);
	TelBbmcSharedData::SetStaticInt(0x80028u, TEL_API_INTERNAL_SET_APN_INFO_BILLING);
	m_stateMachine.OnEventMediatorInternalSetApnInfoWithBillingPlan();
	result = m_action.GetApiResult(TEL_API_INTERNAL_SET_APN_INFO_BILLING);
	TelBbmcSharedData::SetStaticInt(0x80028u, TEL_API_INTERNAL_SET_APN_INFO_BILLING + 0x40);
	if (result.GetCode() == 0)
		apn = m_action.internalBillingApn;
	m_smcMutex.Unlock();
	return result;
}

__attribute__((noinline)) TelephonyResult
TelGeneralLogicMediator::HandleInternalRestoreApnInfo(const TelEventInfo &event)
{
	(void)event;
	TelephonyResult result;
	m_smcMutex.Lock();
	m_action.SetCurrentApiId(TEL_API_INTERNAL_RESTORE_APN_INFO);
	TelBbmcSharedData::SetStaticInt(0x80028u, TEL_API_INTERNAL_RESTORE_APN_INFO);
	m_stateMachine.OnEventMediatorInternalRestoreApnInfo();
	result = m_action.GetApiResult(TEL_API_INTERNAL_RESTORE_APN_INFO);
	TelBbmcSharedData::SetStaticInt(0x80028u, TEL_API_INTERNAL_RESTORE_APN_INFO + 0x40);
	result.GetCode();
	m_smcMutex.Unlock();
	return result;
}

__attribute__((noinline)) TelephonyResult
TelGeneralLogicMediator::HandleInternalRemoveCurrentApnInfo(const TelEventInfo &event)
{
	(void)event;
	TelephonyResult result;
	m_smcMutex.Lock();
	m_action.SetCurrentApiId(TEL_API_INTERNAL_REMOVE_CURRENT_APN_INFO);
	TelBbmcSharedData::SetStaticInt(0x80028u, TEL_API_INTERNAL_REMOVE_CURRENT_APN_INFO);
	m_stateMachine.OnEventMediatorInternalRemoveCurrentApnInfo();
	result = m_action.GetApiResult(TEL_API_INTERNAL_REMOVE_CURRENT_APN_INFO);
	TelBbmcSharedData::SetStaticInt(0x80028u, TEL_API_INTERNAL_REMOVE_CURRENT_APN_INFO + 0x40);
	result.GetCode();
	m_smcMutex.Unlock();
	return result;
}

__attribute__((noinline)) TelephonyResult
TelGeneralLogicMediator::HandleInternalDeactivateSimLock(const TelEventInfo &event)
{
	TelephonyResult result;
	TelCarrierLockKey key(static_cast<const TelCarrierLockKeyEvent &>(event).GetKey());
	m_smcMutex.Lock();
	m_action.internalDeactivateKey = key;
	m_action.SetCurrentApiId(TEL_API_INTERNAL_DEACTIVATE_SIM_LOCK);
	TelBbmcSharedData::SetStaticInt(0x80028u, TEL_API_INTERNAL_DEACTIVATE_SIM_LOCK);
	m_stateMachine.OnEventMediatorInternalDeactivateSimLock();
	result = m_action.GetApiResult(TEL_API_INTERNAL_DEACTIVATE_SIM_LOCK);
	TelBbmcSharedData::SetStaticInt(0x80028u, TEL_API_INTERNAL_DEACTIVATE_SIM_LOCK + 0x40);
	if (result.GetCode() == 0)
		key = m_action.internalDeactivateKey;
	m_smcMutex.Unlock();
	return result;
}

__attribute__((noinline)) TelephonyResult
TelGeneralLogicMediator::HandleInternalUnblockSimLock(const TelEventInfo &event)
{
	TelephonyResult result;
	TelControlKey key(static_cast<const TelControlKeyEvent &>(event).GetKey());
	m_smcMutex.Lock();
	m_action.internalUnblockKey = key;
	m_action.SetCurrentApiId(TEL_API_INTERNAL_UNBLOCK_SIM_LOCK);
	TelBbmcSharedData::SetStaticInt(0x80028u, TEL_API_INTERNAL_UNBLOCK_SIM_LOCK);
	m_stateMachine.OnEventMediatorInternalUnblockSimLock();
	result = m_action.GetApiResult(TEL_API_INTERNAL_UNBLOCK_SIM_LOCK);
	TelBbmcSharedData::SetStaticInt(0x80028u, TEL_API_INTERNAL_UNBLOCK_SIM_LOCK + 0x40);
	if (result.GetCode() == 0)
		key = m_action.internalUnblockKey;
	m_smcMutex.Unlock();
	return result;
}

__attribute__((noinline)) TelephonyResult
TelGeneralLogicMediator::HandleInternalSimLockError(const TelEventInfo &event)
{
	(void)event;
	TelephonyResult result;
	if (m_cachedSimCondition != 4 && m_cachedSimCondition != 3) {
		int pinStatus = 0;
		result = m_bbmcAdapter->GetPinStatus(&pinStatus);
		if (result.GetCode() == 0) {
			switch (pinStatus) {
			case 0:
			case 4:
				m_cachedSimCondition = 1;
				break;
			case 1:
			case 2:
			case 3:
				m_cachedSimCondition = 5;
				break;
			default:
				break;
			}
			BroadcastGeneralInfo();
		}
	}
	return result;
}

__attribute__((noinline)) TelephonyResult
TelGeneralLogicMediator::HandleInternalResume(const TelEventInfo &event)
{
	TelephonyResult result;
	m_smcMutex.Lock();
	m_action.SetEvent(event);
	m_stateMachine.OnEventMediatorInternalResume();
	m_smcMutex.Unlock();
	TelEventInfo notifyEv(778, event.GetEventArg(), event.GetEventResult());
	NotifyObservers(notifyEv);
	return result;
}

__attribute__((noinline)) TelephonyResult
TelGeneralLogicMediator::HandleAttributeError(const TelEventInfo &event)
{
	TelephonyResult result;
	if (event.GetEventResult() == static_cast<int>(0x80102810u)) {
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventAttributeError();
		m_smcMutex.Unlock();
	}
	return result;
}

__attribute__((noinline)) TelephonyResult
TelGeneralLogicMediator::HandleInternalTurnOn()
{
	TelephonyResult result;
	m_smcMutex.Lock();
	m_action.SetCurrentApiId(TEL_API_TURN_ON);
	TelBbmcSharedData::SetStaticInt(0x80028u, 1);
	m_stateMachine.TurnOn();
	result = m_action.GetApiResult(TEL_API_TURN_ON);
	TelBbmcSharedData::SetStaticInt(0x80028u, 65);
	(void)result.GetCode();
	m_smcMutex.Unlock();
	return result;
}

/* 0x8125D7E4 */
void TelGeneralLogicMediator::OnHandleEvent(const TelEventInfo &event)
{
	int id = event.GetEventId();
	switch (id) {
	case 1030:
		HandleBbmcComBootOk(event);
		break;
	case 1031:
		HandleBbmcComBootNg(event);
		break;
	case 785:
		HandleMediatorComFailure(event);
		break;
	case 517:
		HandleBbmcSetupReady(event);
		break;
	case 519:
		HandleBbmcNeedUpdatingDeviceInfo(event);
		break;
	case 769:
		HandleBbmcNetworkReady(event);
		break;
	case 1033:
		HandleBbmcPinRequired(event);
		break;
	case 1034:
		HandleBbmcPukRequired(event);
		break;
	case 1037:
		HandleBbmcPinNotRequired(event);
		break;
	case 1038:
		HandleBbmcPinPermanentlyBlocked(event);
		break;
	case 1063:
		HandleBbmcNetScanFin(event);
		break;
	case 1064:
		HandleBbmcNetScanFailed(event);
		break;
	case 776:
		HandleBbmcPinStatusReady(event);
		break;
	case 774:
		HandleBbmcExceedHiTemp(event);
		break;
	case 1076:
		HandleBbmcPacketCallEndReasonUpdate(event);
		break;
	case 1089:
		HandleBbmcComFwUpdateNotice(event);
		break;
	case 797:
		HandleInternalVerifyPin(event);
		break;
	case 798:
		HandleInternalUnblockPin(event);
		break;
	case 799:
		HandleInternalSetPinProtection(event);
		break;
	case 800:
		HandleInternalChangePinCode(event);
		break;
	case 801:
		HandleInternalSetApnInfo(event);
		break;
	case 812:
		HandleInternalSetApnInfoWithBillingPlan(event);
		break;
	case 803:
		HandleInternalRestoreApnInfo(event);
		break;
	case 804:
		HandleInternalRemoveCurrentApnInfo(event);
		break;
	case 808:
		HandleInternalDeactivateSimLock(event);
		break;
	case 809:
		HandleInternalUnblockSimLock(event);
		break;
	case 829:
		HandleInternalSimLockError(event);
		break;
	case 813:
		HandleInternalResume(event);
		break;
	case 1795:
		HandleAttributeError(event);
		break;
	case TEL_EV_BBMC_COM_DOWN_AT_SUSPEND:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventBbmcComDownAtSuspend();
		m_smcMutex.Unlock();
		break;
	case TEL_EV_BBMC_LPM_FROM_NETWORK_READY:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventBbmcLpmFromNetworkReady();
		m_smcMutex.Unlock();
		BroadcastGeneralInfo();
		break;
	case TEL_EV_SIM_BLOCKED_NORMAL_OP:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventBbmcSimBlockedNormalOperation();
		m_smcMutex.Unlock();
		break;
	case TEL_EV_SIM_PERMANENTLY_BLOCKED:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventBbmcSimPermanentlyBlocked();
		m_smcMutex.Unlock();
		break;
	case TEL_EV_FALL_DOWN_LOW_TEMP:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventBbmcFallDownLowTemp();
		m_smcMutex.Unlock();
		BroadcastGeneralInfo();
		break;
	case TEL_EV_ENTER_LOW_BATT:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventBbmcEnterLowBatt();
		m_smcMutex.Unlock();
		break;
	case TEL_EV_EXIT_LOW_BATT:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventBbmcExitLowBatt();
		m_smcMutex.Unlock();
		break;
	case TEL_EV_REGISTRATION_REJECT:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventBbmcRegistrationReject();
		m_smcMutex.Unlock();
		break;
	case TEL_EV_INTERNAL_TURN_ON:
		HandleInternalTurnOn();
		break;
	case TEL_EV_INTERNAL_DEACTIVATE_TEL_REG:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventMediatorInternalDeactivateTelReg();
		m_smcMutex.Unlock();
		break;
	case TEL_EV_INTERNAL_START_NETWORK_SCAN:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventMediatorInternalStartNetworkScan();
		m_smcMutex.Unlock();
		break;
	case TEL_EV_INTERNAL_EXIT_FROM_ERROR:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventMediatorInternalExitFromErrorState();
		m_smcMutex.Unlock();
		break;
	case TEL_EV_INTERNAL_CAN_NOT_USE_SIM:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventMediatorInternalCanNotUseSim();
		m_smcMutex.Unlock();
		break;
	case TEL_EV_INTERNAL_SHUTDOWN:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventMediatorInternalShutdown();
		m_smcMutex.Unlock();
		break;
	case TEL_EV_INTERNAL_RE_TURN_ON:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventMediatorInternalReTurnOn();
		m_smcMutex.Unlock();
		break;
	case TEL_EV_INTERNAL_BBMC_ERROR:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventMediatorInternalBbmcError();
		m_smcMutex.Unlock();
		break;
	case TEL_EV_INTERNAL_ENABLE_WWAN:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventMediatorInternalEnableWwan();
		m_smcMutex.Unlock();
		break;
	case TEL_EV_INTERNAL_LIVESPACE_READY:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventMediatorInternalLivespaceReady();
		m_smcMutex.Unlock();
		break;
	case TEL_EV_INTERNAL_SET_DATA_ROAMING_PERM:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventMediatorInternalSetDataRoamingPermission();
		m_smcMutex.Unlock();
		break;
	case TEL_EV_BBMC_COM_FAILURE:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventBbmcComFailure();
		m_smcMutex.Unlock();
		break;
	case TEL_EV_BBMC_STATUS_UPDATE:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventBbmcStatusUpdate();
		m_smcMutex.Unlock();
		break;
	case TEL_EV_BBMC_NETINFO:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventBbmcNetinfo();
		m_smcMutex.Unlock();
		break;
	case TEL_EV_BBMC_SIM_ENABLED:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventSimEnabled();
		m_smcMutex.Unlock();
		break;
	case TEL_EV_BBMC_SIM_DISABLED:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventSimDisabled();
		m_smcMutex.Unlock();
		break;
	case 1056:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventBbmcChangePinCodeFin();
		m_smcMutex.Unlock();
		break;
	case 1057:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventBbmcChangePinCodeFailed();
		m_smcMutex.Unlock();
		break;
	case 1058:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventBbmcPinProtectionFin();
		m_smcMutex.Unlock();
		break;
	case 1059:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventBbmcPinProtectionFailed();
		m_smcMutex.Unlock();
		break;
	case 1061:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventBbmcNetProfileSettingFin();
		m_smcMutex.Unlock();
		break;
	case 1062:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventBbmcNetProfileSettingFailed();
		m_smcMutex.Unlock();
		break;
	case 1067:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventBbmcNetRegisterSettingFin();
		m_smcMutex.Unlock();
		break;
	case 1068:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventBbmcNetRegisterSettingFailed();
		m_smcMutex.Unlock();
		break;
	case 1083:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventBbmcSimLockInfo();
		m_smcMutex.Unlock();
		break;
	case 1086:
		m_smcMutex.Lock();
		m_action.SetEvent(event);
		m_stateMachine.OnEventBbmcPlmnModeBit();
		m_smcMutex.Unlock();
		break;
	default:
		break;
	}
}

TelephonyResult TelGeneralLogicMediator::GetSignalLevel(TelAntennaLevelThreshold *outLevel)
{
	m_smcMutex.Lock();
	m_action.SetCurrentApiId(TEL_API_GET_SIGNAL_LEVEL);
	m_stateMachine.GetSignalLevel();
	TelephonyResult res = m_action.GetApiResult(TEL_API_GET_SIGNAL_LEVEL);
	if (outLevel != NULL && res.GetCode() == 0)
		*outLevel = m_action.signalLevel;
	m_smcMutex.Unlock();
	return res;
}

TelephonyResult TelGeneralLogicMediator::GetNetworkInfo(TelNetworkInfo *outInfo)
{
	m_smcMutex.Lock();
	m_action.SetCurrentApiId(TEL_API_GET_NETWORK_INFO);
	m_stateMachine.GetNetworkInfo();
	TelephonyResult res = m_action.GetApiResult(TEL_API_GET_NETWORK_INFO);
	if (outInfo != NULL && res.GetCode() == 0)
		*outInfo = m_action.networkInfo;
	m_smcMutex.Unlock();
	return res;
}

TelephonyResult TelGeneralLogicMediator::GetRoamingInfo(TelRoamingInfo *outRoaming)
{
	m_smcMutex.Lock();
	m_action.SetCurrentApiId(TEL_API_GET_ROAMING_INFO);
	m_stateMachine.GetRoamingInfo();
	TelephonyResult res = m_action.GetApiResult(TEL_API_GET_ROAMING_INFO);
	if (outRoaming != NULL && res.GetCode() == 0)
		*outRoaming = m_action.roamingInfo;
	m_smcMutex.Unlock();
	return res;
}

/* 0x81255F12 */
void TelGeneralLogicMediator::BroadcastGeneralInfo()
{
	TelephonyResult res;
	TelephonyGeneralInfo info;
	int bearerType = 0;
	m_cachedBearerInfo.GetMappedBearerType(&bearerType);
	if (bearerType != 0)
		info.networkType = bearerType;
	else
		m_cachedNetworkInfo.GetMappedNetworkType(&info.networkType);
	m_cachedNetworkInfo.GetSignalLevel(&info.signalLevel);
	info.heatCondition = m_action.IsLowPowerMode() ? 1 : 0;

	TelephonyPlmn plmn;
	m_cachedNetworkInfo.GetPlmn(&plmn);
	res = TelNetworkCodeUtil::LookupOperatorNames(
		plmn, &info.operatorNames.name, &info.operatorNames.shortName);
	if (res.GetCode() != 0) {
		info.operatorNames.name = L"";
		info.operatorNames.shortName = L"";
	}
	info.registration = m_cachedNetworkInfo.GetRegistrationState();
	m_cachedNetworkInfo.GetMappedRoamingState(&info.roaming);
	bool domesticRoaming = false;
	m_netCtl->IsDomesticRoamingAllowed(&domesticRoaming);
	if (domesticRoaming)
		info.roaming = 1;
	info.simCondition = m_cachedSimCondition;
	info.flightMode = m_cachedFlightMode;

	ListenerMap::iterator it = lists.find(TEL_EV_LISTENER_GENERAL_INFO);
	if (it != lists.end()) {
		ShellEventListenerList *list = it->second;
		list->sending = true;
		for (ShellEventListenerList::Listeners::iterator lit = list->listeners.begin();
		     lit != list->listeners.end(); ++lit) {
			ShellEventListener *listener = *lit;
			if (listener != NULL)
				listener->Notify(it->first, this,
						 reinterpret_cast<SceSize>(&info));
		}
		list->sending = false;
		for (ShellEventListenerList::Listeners::iterator lit = list->listeners.begin();
		     lit != list->listeners.end(); ) {
			ShellEventListener *listener = *lit;
			if (listener != NULL && !listener->removed) {
				++lit;
				continue;
			}
			if (listener != NULL)
				delete listener;
			lit = list->listeners.erase(lit);
		}
	}

	TelEventInfo ev(1074, -1, -1);
	ev.SetEventArg(m_cachedNetworkInfo.GetRegistrationState());
	m_action.DispatchToCallbacks(ev);
}

void TelGeneralLogicMediator::RefreshNetworkAndBearerCache()
{
	if (m_bbmcAdapter != NULL) {
		m_bbmcAdapter->GetNetworkInfo(&m_cachedNetworkInfo);
		m_bbmcAdapter->GetPacketBearerInfo(&m_cachedBearerInfo);
	}
}

/* 0x8125A192 */
TelephonyResult TelGeneralLogicMediator::LookupOperatorProfileVersion(int operatorId,
								      paf::string *outVersion)
{
	TelephonyResult res;
	TelephonyPlmn emptyPlmn;
	TelOperatorProfileFactory factory(operatorId, emptyPlmn, 1);
	paf::vector<TelOperatorProfile> profiles;
	res = factory.LoadProfiles(&profiles);
	if (res.GetCode() == 0 && !profiles.empty()) {
		paf::string ver;
		profiles[0].GetVersion(&ver);
		if (!ver.empty())
			*outVersion = ver;
	}
	return res;
}

/* 0x8125A2A8 */
TelephonyResult TelGeneralLogicMediator::BuildDiagnosticReport(paf::string *outText)
{
	TelephonyResult res;
	paf::string verStr = telFormatString("%s %s", "Mar 17 2017", "07:17:34");
	LookupOperatorProfileVersion(1, &verStr);

	unsigned char leaf115[0x200];
	if (vshIdStorageReadLeaf(0x115u, leaf115) == 0 &&
	    leaf115[15] >= '0' && leaf115[15] <= '9') {
		LookupOperatorProfileVersion(static_cast<int>(leaf115[15] - '0'), &verStr);
	}

	struct {
		SceSize size;
		char versionString[28];
		SceUInt32 versionNumber;
		SceUInt32 reserved;
	} swParam;
	swParam.size = sizeof(swParam);
	const char *swVer = "";
	if (sceKernelGetSystemSwVersion(&swParam) == 0)
		swVer = swParam.versionString;

	paf::string swStr(swVer);
	outText->append(telFormatString("SystemSoftwareVersion: vsh%s_[%s]\n",
					swStr.c_str(), verStr.c_str()));

	paf::string netReport;
	res = m_bbmcAdapter->GetNetworkStatusReport(&netReport);
	outText->append(netReport);

	paf::string devReport;
	res = m_bbmcAdapter->GetDeviceInfoReport(&devReport);
	outText->append(devReport);

	unsigned char leaf113[0x200];
	if (vshIdStorageReadLeaf(0x113u, leaf113) == 0) {
		int targetOp = 0;
		int antennaType = 0;
		sce_paf_memcpy(&targetOp, &leaf113[0x88], sizeof(targetOp));
		sce_paf_memcpy(&antennaType, &leaf113[0x34], sizeof(antennaType));
		outText->append(telFormatString("Target Operator:%d\n", targetOp));
		outText->append(telFormatString("Antenna Disp Type:%d\n", antennaType));
	}

	unsigned char prodLeaf[0x200];
	if (vshIdStorageReadLeaf(0x115u, prodLeaf) != 0) {
		outText->append(telFormatString("Product:unknown\n"));
		outText->append(telFormatString("Product target operator:unknown\n"));
	} else {
		bool valid = false;
		for (int i = 0; i < 0x200; ++i) {
			if (prodLeaf[i] != 0xFFu) {
				valid = true;
				break;
			}
		}
		if (valid) {
			char prodName[13];
			sce_paf_memset(prodName, 0, sizeof(prodName));
			sce_paf_strncpy(prodName, reinterpret_cast<const char *>(prodLeaf), 12);
			outText->append(telFormatString("Product:%s\n", prodName));
		} else {
			outText->append(telFormatString("Product:(invalid)\n"));
		}
		outText->append(telFormatString("Product target operator:%x\n", prodLeaf[15]));
	}
	return res;
}

/* 0x8125A9B4 */
TelephonyResult TelGeneralLogicMediator::ReadNetworkReportLine(paf::string *outLine)
{
	TelephonyResult res;
	if (m_networkReportCache == NULL) {
		void *mem = _ZnwjPN3paf6memory13HeapAllocatorE(sizeof(paf::string), telGetAllocator());
		m_networkReportCache = (mem != NULL) ? new (mem) paf::string() : NULL;
		if (m_networkReportCache == NULL)
			return TelephonyResult(static_cast<int>(0x80102801u));
		BuildDiagnosticReport(m_networkReportCache);
		m_networkReportOffset = 0;
	}
	*outLine = m_networkReportCache->substr(m_networkReportOffset, 256);
	m_networkReportOffset += outLine->size();
	if (outLine->empty()) {
		if (m_networkReportCache != NULL) {
			delete m_networkReportCache;
			m_networkReportCache = NULL;
		}
	}
	return res;
}

/* 0x81255D24 */
int TelGeneralLogicMediator::ExecuteTurnOnInternal(int mode)
{
	(void)mode;
	m_smcMutex.Lock();
	m_action.SetCurrentApiId(TEL_API_TURN_ON);
	m_stateMachine.TurnOn();
	TelephonyResult res = m_action.GetApiResult(TEL_API_TURN_ON);
	m_smcMutex.Unlock();
	return res.GetCode();
}

/* 0x8125D680 */
int TelGeneralLogicMediator::PowerCallback(int notifyId, int notifyCount, int powerInfo, void *common)
{
	(void)notifyId;
	(void)notifyCount;
	if ((powerInfo & 0x40000) != 0 && common != NULL) {
		TelGeneralLogicMediator *self = static_cast<TelGeneralLogicMediator *>(common);
		TelEventInfo ev(813, -1, -1);
		self->PostMessage(ev);
	}
	return 0;
}

struct TelAppStatusBuf {
	int appId;
	int statusCode;
	int reserved;
	char titleId[116];
};

struct TelAppEventPayload {
	int eventType;
	int appId;
};

/* 0x8125D6DE */
void TelGeneralLogicMediator::LivespaceCallback(int code, const void *eventData, SceSize size, void *userData)
{
	(void)code;
	(void)eventData;
	(void)size;
	TelGeneralLogicMediator *self = static_cast<TelGeneralLogicMediator *>(userData);
	if (self != NULL) {
		TelEventInfo ev(826, -1, -1);
		self->PostMessage(ev);
	}
}

/* 0x8125D3E2 */
void TelGeneralLogicMediator::AppActivatedCallback(int code, const void *eventData, SceSize size, void *userData)
{
	(void)code;
	(void)size;
	TelGeneralLogicMediator *self = static_cast<TelGeneralLogicMediator *>(userData);
	if (self == NULL)
		return;
	int appId = static_cast<const TelAppEventPayload *>(eventData)->appId;
	TelAppStatusBuf status;
	sce_paf_memset(&status, 0, sizeof(status));
	sceAppMgrGetStatusByAppId(appId, &status);
	const char *opTitleId = NULL;
	self->m_netCtl->GetOperatorAppTitleId(&opTitleId);
	if (opTitleId != NULL && sce_paf_strcmp(status.titleId, opTitleId) == 0) {
		self->m_operatorAppId = appId;
		self->m_operatorAppLaunched = true;
		TelBbmcSharedData::SetStaticInt(0x8002Au, 1);
	} else if (sce_paf_strcmp(status.titleId, "NPXS10062") == 0) {
		self->m_telRegAppId = appId;
		TelBbmcSharedData::SetStaticInt(0x8002Bu, 1);
	}
}

/* 0x8125D480 */
__attribute__((noinline)) void
TelGeneralLogicMediator::HandleAppDeactivated(int code, int appId)
{
	(void)code;
	TelAppStatusBuf status;
	sce_paf_memset(&status, 0, sizeof(status));
	sceAppMgrGetStatusByAppId(appId, &status);
	const char *opTitleId = NULL;
	m_netCtl->GetOperatorAppTitleId(&opTitleId);
	if (opTitleId != NULL && sce_paf_strcmp(status.titleId, opTitleId) == 0) {
		m_operatorAppLaunched = false;
		TelEventInfo ev(787, -1, -1);
		ev.SetEventArg(m_debugForceFlag);
		PostMessage(ev);
		m_debugForceFlag = 0;
		TelBbmcSharedData::SetStaticInt(0x8002Au, 2);
	} else if (sce_paf_strcmp(status.titleId, "NPXS10015") == 0) {
		TelephonyResult abortRes = m_bbmcAdapter->AbortNetworkScan();
		abortRes.GetCode();
		TelephonyResult clearScanRes;
		m_scanActive = false;
		TelEventInfo ev(786, -1, -1);
		ev.SetEventArg(abortRes.GetCode());
		PostMessage(ev);
	}
}

/* 0x8125D5BE */
void TelGeneralLogicMediator::AppDeactivatedCallback(int code, const void *eventData, SceSize size, void *userData)
{
	(void)size;
	TelGeneralLogicMediator *self = static_cast<TelGeneralLogicMediator *>(userData);
	if (self != NULL)
		self->HandleAppDeactivated(code, static_cast<const TelAppEventPayload *>(eventData)->appId);
}

/* 0x8125D5DE */
void TelGeneralLogicMediator::AppEndedCallback(int code, const void *eventData, SceSize size, void *userData)
{
	(void)code;
	(void)size;
	TelGeneralLogicMediator *self = static_cast<TelGeneralLogicMediator *>(userData);
	if (self == NULL)
		return;
	int appId = static_cast<const TelAppEventPayload *>(eventData)->appId;
	if (self->m_operatorAppId == appId) {
		self->m_operatorAppId = -1;
		TelBbmcSharedData::SetStaticInt(0x8002Au, 3);
	}
	if (self->m_telRegAppId == appId) {
		TelEventInfo ev(787, -1, -1);
		ev.SetEventArg(self->m_debugForceFlag);
		self->PostMessage(ev);
		self->m_debugForceFlag = 0;
		self->m_telRegAppId = -1;
		TelBbmcSharedData::SetStaticInt(0x8002Bu, 3);
	}
}

} /* namespace telephony */
