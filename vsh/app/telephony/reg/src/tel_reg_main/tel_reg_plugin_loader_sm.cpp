/*
 * SMC state machine transitions for TelRegPluginLoaderStateMachineSm.
 */
#include "tel_reg_main.h"
#include "tel_reg_plugin_loader_sm.h"

TelRegPluginLoaderStateMachineSm_Unloaded
	TelRegPluginLoaderStateMachineSm::Unloaded("TelRegPluginLoaderStateMachineSm::Unloaded", 0);
TelRegPluginLoaderStateMachineSm_Loading
	TelRegPluginLoaderStateMachineSm::Loading("TelRegPluginLoaderStateMachineSm::Loading", 1);
TelRegPluginLoaderStateMachineSm_Running
	TelRegPluginLoaderStateMachineSm::Running("TelRegPluginLoaderStateMachineSm::Running", 2);
TelRegPluginLoaderStateMachineSm_Unloading
	TelRegPluginLoaderStateMachineSm::Unloading("TelRegPluginLoaderStateMachineSm::Unloading", 3);

void TelRegPluginLoaderState::Loaded(TelRegPluginLoaderStateMachineContext &context)
{
	Default(context);
}

void TelRegPluginLoaderState::Resume(TelRegPluginLoaderStateMachineContext &context)
{
	Default(context);
}

void TelRegPluginLoaderState::StartLoad(TelRegPluginLoaderStateMachineContext &context)
{
	Default(context);
}

void TelRegPluginLoaderState::StartUnload(TelRegPluginLoaderStateMachineContext &context)
{
	Default(context);
}

void TelRegPluginLoaderState::Unloaded(TelRegPluginLoaderStateMachineContext &context)
{
	Default(context);
}

void TelRegPluginLoaderState::Default(TelRegPluginLoaderStateMachineContext &context)
{
	(void)context;
}

void TelRegPluginLoaderStateMachineSm_Unloaded::Resume(
	TelRegPluginLoaderStateMachineContext &context)
{
	(void)context;
}

void TelRegPluginLoaderStateMachineSm_Unloaded::StartLoad(
	TelRegPluginLoaderStateMachineContext &context)
{
	TelRegPluginLoader &ctxt = context.getOwner();

	context.getState().Exit(context);
	context.clearState();
	ctxt.LoadPlugin();
	context.setState(TelRegPluginLoaderStateMachineSm::Loading);
	context.getState().Entry(context);
}

void TelRegPluginLoaderStateMachineSm_Loading::Loaded(
	TelRegPluginLoaderStateMachineContext &context)
{
	TelRegPluginLoader &ctxt = context.getOwner();

	if (!ctxt.IsPendingUnload()) {
		context.getState().Exit(context);
		context.setState(TelRegPluginLoaderStateMachineSm::Running);
		context.getState().Entry(context);
	} else {
		context.getState().Exit(context);
		context.clearState();
		ctxt.UnloadPlugin();
		context.setState(TelRegPluginLoaderStateMachineSm::Unloading);
		context.getState().Entry(context);
	}
}

void TelRegPluginLoaderStateMachineSm_Loading::Resume(
	TelRegPluginLoaderStateMachineContext &context)
{
	TelRegPluginLoader &ctxt = context.getOwner();
	ctxt.SetPendingUnload(true);
}

void TelRegPluginLoaderStateMachineSm_Running::Resume(
	TelRegPluginLoaderStateMachineContext &context)
{
	TelRegPluginLoader &ctxt = context.getOwner();

	context.getState().Exit(context);
	context.clearState();
	ctxt.UnloadPlugin();
	context.setState(TelRegPluginLoaderStateMachineSm::Unloading);
	context.getState().Entry(context);
}

void TelRegPluginLoaderStateMachineSm_Running::StartUnload(
	TelRegPluginLoaderStateMachineContext &context)
{
	TelRegPluginLoader &ctxt = context.getOwner();

	context.getState().Exit(context);
	context.clearState();
	ctxt.UnloadPlugin();
	context.setState(TelRegPluginLoaderStateMachineSm::Unloading);
	context.getState().Entry(context);
}

void TelRegPluginLoaderStateMachineSm_Unloading::Resume(
	TelRegPluginLoaderStateMachineContext &context)
{
	(void)context;
}

void TelRegPluginLoaderStateMachineSm_Unloading::Unloaded(
	TelRegPluginLoaderStateMachineContext &context)
{
	TelRegPluginLoader &ctxt = context.getOwner();

	context.getState().Exit(context);
	context.clearState();
	ctxt.SetPendingUnload(false);
	ctxt.LoadPlugin();
	context.setState(TelRegPluginLoaderStateMachineSm::Loading);
	context.getState().Entry(context);
}
