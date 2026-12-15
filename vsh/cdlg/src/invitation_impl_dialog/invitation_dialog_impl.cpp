/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * module_start/module_stop and paf::Plugin lifecycle callbacks.
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/modulemgr.h>
#include <module/module.h>
#include <plugin.h>
#include <std/stdio.h>
#include <std/string.h>
#include <common_dialog.h>
#include "invitation_dialog_impl.h"
#include "si_common.h"

extern "C" {
void siImplCrtInit(void);
void siImplCrtFini(void);
}

namespace si_dlg {

static SiDialogApp *s_app = NULL;

SiDialogApp *GetApp()
{
	return s_app;
}

static void OnPluginBoot(paf::Plugin *plugin)
{
	(void)plugin;
}

static void OnPluginInit(paf::Plugin *plugin)
{
	s_app = new SiDialogApp(plugin);
}

static void OnPluginStart(paf::Plugin *plugin)
{
	(void)plugin;

	SceNpCommunicationId commId;
	SceNpCommunicationId *commPtr = NULL;
	sce_paf_memset(&commId, 0, sizeof(commId));
	if (SceNpManager_96DF1B76(&commPtr) == 0 && commPtr != NULL)
		commId = *commPtr;

	SceInvitationDialogParam paramCopy;
	InvitationPluginState stateCopy;
	sce_paf_memset(&paramCopy, 0, sizeof(paramCopy));
	sce_paf_memset(&stateCopy, 0, sizeof(stateCopy));

	CommonDialogMain::LockSharedMutex(COMMON_DIALOG_TYPE_INVITATION);
	CommonDialogInvitationParam *work =
		static_cast<CommonDialogInvitationParam *>(
			CommonDialogMain::GetWorkMemory(COMMON_DIALOG_TYPE_INVITATION));
	sce_paf_strncpy(work->apiName, "getParams", sizeof(work->apiName) - 1);
	work->apiName[sizeof(work->apiName) - 1] = '\0';
	if (work != NULL) {
		paramCopy = work->param;
		stateCopy.dialogStatus = work->dialogStatus;
		for (SceSize i = 0; i < SCE_INVITATION_DIALOG_ADDRESS_USER_LIST_MAX_NUMBER; ++i)
			stateCopy.addresses[i] = work->addresses[i];
		stateCopy.addressCount = work->addressCount;
		for (SceSize i = 0; i < SCE_INVITATION_DIALOG_ADDRESS_USER_LIST_MAX_NUMBER; ++i)
			stateCopy.sentNpId[i] = work->sentNpId[i];
		stateCopy.sentNpIdCount = work->sentNpIdCount;
		sce_paf_memcpy(stateCopy.savedSessionId, work->pluginSendState,
			       sizeof(stateCopy.savedSessionId));
		stateCopy.sessionIdPad = 0;
		sce_paf_memcpy(stateCopy.savedBody,
			       work->pluginSendState + sizeof(stateCopy.savedSessionId) + 1,
			       sizeof(stateCopy.savedBody));
	}
	sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
	CommonDialogMain::UnlockSharedMutex(COMMON_DIALOG_TYPE_INVITATION);

	char component[32];
	sce_paf_memset(component, 0, sizeof(component));
	sce_paf_strncpy(component, "InvitationDialog", sizeof(component));

	paf::string commStr;
	si_core::FormatStringV(commStr, "%s_%02d", commId.data,
			       static_cast<unsigned int>(static_cast<unsigned char>(commId.num)));
	SceNpManager_9554802B("InvitationDialog", commStr.c_str(), component);

	if (s_app != NULL) {
		if (s_app->Initialize(&stateCopy, &paramCopy, &commId) != 0) {
			CommonDialogMain::LockSharedMutex(COMMON_DIALOG_TYPE_INVITATION);
			CommonDialogInvitationParam *resWork =
				static_cast<CommonDialogInvitationParam *>(
					CommonDialogMain::GetWorkMemory(COMMON_DIALOG_TYPE_INVITATION));
			sce_paf_strncpy(resWork->apiName, "setDialogResults",
					sizeof(resWork->apiName) - 1);
			resWork->apiName[sizeof(resWork->apiName) - 1] = '\0';
			if (resWork != NULL)
				s_app->WriteDialogResults(resWork);
			sce_paf_memset(resWork->apiName, 0, sizeof(resWork->apiName));
			CommonDialogMain::UnlockSharedMutex(COMMON_DIALOG_TYPE_INVITATION);
			sceInvitationDialogAbort();
		}
	}
}

static void OnPluginStop(paf::Plugin *plugin)
{
	(void)plugin;

	CommonDialogMain::LockSharedMutex(COMMON_DIALOG_TYPE_INVITATION);
	CommonDialogInvitationParam *work =
		static_cast<CommonDialogInvitationParam *>(
			CommonDialogMain::GetWorkMemory(COMMON_DIALOG_TYPE_INVITATION));
	sce_paf_strncpy(work->apiName, "setDialogResults", sizeof(work->apiName) - 1);
	work->apiName[sizeof(work->apiName) - 1] = '\0';
	if (work != NULL && s_app != NULL)
		s_app->WriteDialogResults(work);
	sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
	CommonDialogMain::UnlockSharedMutex(COMMON_DIALOG_TYPE_INVITATION);
}

static void OnPluginExit(paf::Plugin *plugin)
{
	(void)plugin;

	CommonDialogMain::LockSharedMutex(COMMON_DIALOG_TYPE_INVITATION);
	CommonDialogInvitationParam *work =
		static_cast<CommonDialogInvitationParam *>(
			CommonDialogMain::GetWorkMemory(COMMON_DIALOG_TYPE_INVITATION));
	sce_paf_strncpy(work->apiName, "setSendData", sizeof(work->apiName) - 1);
	work->apiName[sizeof(work->apiName) - 1] = '\0';
	if (work != NULL && s_app != NULL)
		s_app->WriteSendData(work);
	sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
	CommonDialogMain::UnlockSharedMutex(COMMON_DIALOG_TYPE_INVITATION);

	if (s_app != NULL) {
		s_app->Terminate();
		delete s_app;
		s_app = NULL;
	}
}

struct SiPluginInterface {
	void (*onBoot)(paf::Plugin *plugin);
	void (*onInit)(paf::Plugin *plugin);
	void (*onStart)(paf::Plugin *plugin);
	void (*onStop)(paf::Plugin *plugin);
	void (*onExit)(paf::Plugin *plugin);
};

static SiPluginInterface s_pluginInterface = {
	OnPluginBoot,
	OnPluginInit,
	OnPluginStart,
	OnPluginStop,
	OnPluginExit
};

} /* namespace si_dlg */

extern "C" int module_start(SceSize args, const void *argp)
{
	(void)args;
	siImplCrtInit();
	if (argp != NULL) {
		paf::Module *mod = *static_cast<paf::Module *const *>(argp);
		if (mod != NULL)
			mod->SetInterface(1, &si_dlg::s_pluginInterface);
	}
	return SCE_KERNEL_START_SUCCESS;
}

extern "C" int module_stop(SceSize args, const void *argp)
{
	(void)args;
	(void)argp;
	siImplCrtFini();
	return SCE_KERNEL_STOP_SUCCESS;
}
