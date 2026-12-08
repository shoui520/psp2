/*
 * PmlGuiStateMachineSm: SMC-generated state machine driving the party member
 * list GUI states (Idle, PartyMemberError, PartyMemberList, Unload).
 */
#include "party_member_list_internal.h"

using namespace paf;

static const math::v4 s_pmlSmDefaultTint(0.6f, 0.6f, 0.6f, 1.0f);

PmlGuiStateIdle PmlGuiStateMachineSm::Idle("PmlGuiStateMachineSm::Idle", 0);
PmlGuiStatePartyMemberError PmlGuiStateMachineSm::PartyMemberError(
	"PmlGuiStateMachineSm::PartyMemberError", 1);
PmlGuiStatePartyMemberList PmlGuiStateMachineSm::PartyMemberList(
	"PmlGuiStateMachineSm::PartyMemberList", 2);
PmlGuiStateUnload PmlGuiStateMachineSm::Unload("PmlGuiStateMachineSm::Unload", 3);

/* ---- PmlGuiState base default dispatch ---- */

void PmlGuiState::Abort(PmlGuiStateMachineContext &context)
{
	Default(context);
}

void PmlGuiState::Entered(PmlGuiStateMachineContext &context)
{
	Default(context);
}

void PmlGuiState::ErrorExit(PmlGuiStateMachineContext &context)
{
	Default(context);
}

void PmlGuiState::ErrorOccured(PmlGuiStateMachineContext &context,
			       SceInt32 msgId, SceInt32 errorCode, string msg)
{
	(void)msgId;
	(void)errorCode;
	(void)msg;
	Default(context);
}

void PmlGuiState::ListQuite(PmlGuiStateMachineContext &context)
{
	Default(context);
}

void PmlGuiState::ListSelect(PmlGuiStateMachineContext &context, const SceNpId *npId)
{
	(void)npId;
	Default(context);
}

void PmlGuiState::Unload(PmlGuiStateMachineContext &context)
{
	Default(context);
}

void PmlGuiState::UpdateList(PmlGuiStateMachineContext &context)
{
	Default(context);
}

void PmlGuiState::WakeUpList(PmlGuiStateMachineContext &context)
{
	Default(context);
}

void PmlGuiState::Default(PmlGuiStateMachineContext &context)
{
	(void)context;
}

/* ---- PmlGuiStateDefault ---- */

void PmlGuiStateDefault::Abort(PmlGuiStateMachineContext &context)
{
	PmlViewControllerInterface &owner = context.GetOwner();
	context.GetState().Exit(context);
	context.ClearState();
	owner.SetResultStatus(2);
	context.SetState(PmlGuiStateMachineSm::Unload);
	context.GetState().Entry(context);
}

void PmlGuiStateDefault::ErrorExit(PmlGuiStateMachineContext &context)
{
	PmlViewControllerInterface &owner = context.GetOwner();
	context.GetState().Exit(context);
	context.ClearState();
	owner.SetResultStatus(1);
	context.SetState(PmlGuiStateMachineSm::Unload);
	context.GetState().Entry(context);
}

void PmlGuiStateDefault::ErrorOccured(PmlGuiStateMachineContext &context,
				      SceInt32 msgId, SceInt32 errorCode, string msg)
{
	PmlViewControllerInterface &owner = context.GetOwner();
	PmlGuiState &endState = context.GetState();
	context.ClearState();
	owner.SetErrorMessageId(msgId);
	owner.SetErrorCode(errorCode);
	owner.SetErrorMessage(msg);
	context.SetState(endState);
	context.PushState(PmlGuiStateMachineSm::PartyMemberError);
	context.GetState().Entry(context);
}

void PmlGuiStateDefault::Unload(PmlGuiStateMachineContext &context)
{
	context.GetState().Exit(context);
	context.SetState(PmlGuiStateMachineSm::Unload);
	context.GetState().Entry(context);
}

/* ---- PmlGuiStateIdle ---- */

void PmlGuiStateIdle::WakeUpList(PmlGuiStateMachineContext &context)
{
	context.PushState(PmlGuiStateMachineSm::PartyMemberList);
	context.GetState().Entry(context);
}

/* ---- PmlGuiStatePartyMemberError ---- */

void PmlGuiStatePartyMemberError::Entry(PmlGuiStateMachineContext &context)
{
	PmlViewControllerInterface &owner = context.GetOwner();
	owner.ShowError(owner.GetErrorMessageId(),
			owner.GetErrorCode(),
			owner.GetErrorMessage());
}

void PmlGuiStatePartyMemberError::Exit(PmlGuiStateMachineContext &context)
{
	PmlViewControllerInterface &owner = context.GetOwner();
	owner.HideError();
}

void PmlGuiStatePartyMemberError::Entered(PmlGuiStateMachineContext &context)
{
	context.GetState().Exit(context);
	context.PopState();
	context.ErrorExit();
}

/* ---- PmlGuiStatePartyMemberList ---- */

void PmlGuiStatePartyMemberList::Entry(PmlGuiStateMachineContext &context)
{
	PmlViewControllerInterface &owner = context.GetOwner();
	owner.ShowList();
}

void PmlGuiStatePartyMemberList::Exit(PmlGuiStateMachineContext &context)
{
	PmlViewControllerInterface &owner = context.GetOwner();
	owner.HideList();
}

void PmlGuiStatePartyMemberList::ListQuite(PmlGuiStateMachineContext &context)
{
	PmlViewControllerInterface &owner = context.GetOwner();
	context.GetState().Exit(context);
	context.ClearState();
	owner.SetResultStatus(3);
	context.PopState();
	context.Unload();
}

void PmlGuiStatePartyMemberList::ListSelect(PmlGuiStateMachineContext &context,
					    const SceNpId *npId)
{
	PmlViewControllerInterface &owner = context.GetOwner();
	context.GetState().Exit(context);
	context.ClearState();
	if (owner.GetOpenParam().selectMode == 0)
		owner.SetSelectedNpId(npId);
	owner.SetResultStatus(0);
	context.PopState();
	context.Unload();
}

void PmlGuiStatePartyMemberList::UpdateList(PmlGuiStateMachineContext &context)
{
	PmlViewControllerInterface &owner = context.GetOwner();
	PmlGuiState &endState = context.GetState();
	context.ClearState();
	owner.UpdateList(1);
	context.SetState(endState);
}

/* ---- PmlGuiStateUnload ---- */

void PmlGuiStateUnload::Entry(PmlGuiStateMachineContext &context)
{
	PmlViewControllerInterface &owner = context.GetOwner();
	owner.NotifyResult();
}
