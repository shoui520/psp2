/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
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
#include "gcd_dialog_impl.h"

extern "C" {
void gcdImplCrtInit(void);
void gcdImplCrtFini(void);
}

namespace gcd_dlg {

static GcdDialogApp *s_app = NULL;

GcdDialogApp *GetApp()
{
	return s_app;
}

static void OnPluginInit(paf::Plugin *plugin)
{
	s_app = new GcdDialogApp(plugin);
}

static void OnPluginStart(paf::Plugin *plugin)
{
	(void)plugin;

	SceNpCommunicationId commId;
	SceNpCommunicationId *commPtr = NULL;
	sce_paf_memset(&commId, 0, sizeof(commId));
	if (SceNpManager_96DF1B76(&commPtr) == 0 && commPtr != NULL)
		commId = *commPtr;

	SceGameCustomDataDialogParam paramCopy;
	GameCustomDataPluginState stateCopy;
	sce_paf_memset(&paramCopy, 0, sizeof(paramCopy));
	sce_paf_memset(&stateCopy, 0, sizeof(stateCopy));

	CommonDialogMain::LockSharedMutex(COMMON_DIALOG_TYPE_GAME_CUSTOM_DATA);
	CommonDialogGameCustomDataParam *work =
		static_cast<CommonDialogGameCustomDataParam *>(
			CommonDialogMain::GetWorkMemory(COMMON_DIALOG_TYPE_GAME_CUSTOM_DATA));
	sce_paf_strncpy(work->apiName, "getParams", sizeof(work->apiName) - 1);
	work->apiName[sizeof(work->apiName) - 1] = '\0';
	if (work != NULL) {
		paramCopy = work->param;
		stateCopy.dialogStatus = work->dialogStatus;
		for (SceSize i = 0; i < SCE_GAME_CUSTOM_DATA_DIALOG_ADDRESS_USER_LIST_MAX_NUMBER; ++i)
			stateCopy.addresses[i] = work->addresses[i];
		stateCopy.addressCount = work->addressCount;
		for (SceSize i = 0; i < SCE_GAME_CUSTOM_DATA_DIALOG_ADDRESS_USER_LIST_MAX_NUMBER; ++i)
			stateCopy.sentNpId[i] = work->sentNpId[i];
		stateCopy.sentNpIdCount = work->sentNpIdCount;
		sce_paf_memcpy(stateCopy.savedBody, work->pluginSendState,
			       sizeof(stateCopy.savedBody));
		stateCopy.reservedPad = 0;
	}
	sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
	CommonDialogMain::UnlockSharedMutex(COMMON_DIALOG_TYPE_GAME_CUSTOM_DATA);

	char component[32];
	sce_paf_memset(component, 0, sizeof(component));
	sce_paf_strncpy(component, "NpGameCustomDataDialog", sizeof(component));

	paf::string commStr;
	gcd_core::FormatStringV(commStr, "%s_%02d", commId.data,
				static_cast<unsigned int>(static_cast<unsigned char>(commId.num)));
	SceNpManager_9554802B("NpGameCustomDataDialog", commStr.c_str(), component);

	if (s_app != NULL) {
		if (s_app->Initialize(&stateCopy, &paramCopy, &commId) != 0) {
			CommonDialogMain::LockSharedMutex(COMMON_DIALOG_TYPE_GAME_CUSTOM_DATA);
			CommonDialogGameCustomDataParam *resWork =
				static_cast<CommonDialogGameCustomDataParam *>(
					CommonDialogMain::GetWorkMemory(COMMON_DIALOG_TYPE_GAME_CUSTOM_DATA));
			sce_paf_strncpy(resWork->apiName, "setDialogResults",
					sizeof(resWork->apiName) - 1);
			resWork->apiName[sizeof(resWork->apiName) - 1] = '\0';
			if (resWork != NULL)
				s_app->WriteDialogResults(resWork);
			sce_paf_memset(resWork->apiName, 0, sizeof(resWork->apiName));
			CommonDialogMain::UnlockSharedMutex(COMMON_DIALOG_TYPE_GAME_CUSTOM_DATA);
			sceGameCustomDataDialogAbort();
		}
	}
}

static void OnPluginStop(paf::Plugin *plugin)
{
	(void)plugin;

	CommonDialogMain::LockSharedMutex(COMMON_DIALOG_TYPE_GAME_CUSTOM_DATA);
	CommonDialogGameCustomDataParam *work =
		static_cast<CommonDialogGameCustomDataParam *>(
			CommonDialogMain::GetWorkMemory(COMMON_DIALOG_TYPE_GAME_CUSTOM_DATA));
	sce_paf_strncpy(work->apiName, "setDialogResults", sizeof(work->apiName) - 1);
	work->apiName[sizeof(work->apiName) - 1] = '\0';
	if (work != NULL && s_app != NULL)
		s_app->WriteDialogResults(work);
	sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
	CommonDialogMain::UnlockSharedMutex(COMMON_DIALOG_TYPE_GAME_CUSTOM_DATA);
}

static void OnPluginExit(paf::Plugin *plugin)
{
	(void)plugin;

	CommonDialogMain::LockSharedMutex(COMMON_DIALOG_TYPE_GAME_CUSTOM_DATA);
	CommonDialogGameCustomDataParam *work =
		static_cast<CommonDialogGameCustomDataParam *>(
			CommonDialogMain::GetWorkMemory(COMMON_DIALOG_TYPE_GAME_CUSTOM_DATA));
	sce_paf_strncpy(work->apiName, "setSendData", sizeof(work->apiName) - 1);
	work->apiName[sizeof(work->apiName) - 1] = '\0';
	if (work != NULL && s_app != NULL)
		s_app->WriteSendData(work);
	sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
	CommonDialogMain::UnlockSharedMutex(COMMON_DIALOG_TYPE_GAME_CUSTOM_DATA);

	paf::string launchUri;
	if (s_app != NULL) {
		launchUri = s_app->GetLaunchUri();
		s_app->Terminate();
		delete s_app;
		s_app = NULL;
	}

	if (!launchUri.empty()) {
		if (sce_paf_strncmp(launchUri.c_str(), "http:", 5) == 0 ||
		    sce_paf_strncmp(launchUri.c_str(), "https:", 6) == 0) {
			SceShellUtilLaunchAppParam launchParam;
			launchParam.cmd = launchUri.c_str();
			sceShellUtilRequestLaunchApp(&launchParam);
		} else {
			sceAppMgrLaunchAppByUri(0x00120000u, launchUri.c_str());
		}
	}
}

static void OnPluginBoot(paf::Plugin *plugin)
{
	(void)plugin;
}

struct GcdPluginInterface {
	void (*onBoot)(paf::Plugin *plugin);
	void (*onInit)(paf::Plugin *plugin);
	void (*onStart)(paf::Plugin *plugin);
	void (*onStop)(paf::Plugin *plugin);
	void (*onExit)(paf::Plugin *plugin);
};

static GcdPluginInterface s_pluginInterface = {
	OnPluginBoot,
	OnPluginInit,
	OnPluginStart,
	OnPluginStop,
	OnPluginExit
};

} /* namespace gcd_dlg */

namespace paf {

template<>
__attribute__((noinline))
int vector<gcd_core::IntrusivePtr<gcd_dlg::UserItem>,
	   allocator<gcd_core::IntrusivePtr<gcd_dlg::UserItem> > >::push_back(
	const gcd_core::IntrusivePtr<gcd_dlg::UserItem> &val)
{
	int res = 1;

	if (count + 1 > limit)
		res = reserve(limit + 10);
	if (res != 0) {
		new (&ptr[count]) gcd_core::IntrusivePtr<gcd_dlg::UserItem>(val);
		res = ++count;
	}
	return res;
}

} /* namespace paf */

extern "C" int module_start(SceSize args, const void *argp)
{
	(void)args;
	gcdImplCrtInit();
	if (argp != NULL) {
		paf::Module *mod = *static_cast<paf::Module *const *>(argp);
		if (mod != NULL)
			mod->SetInterface(1, &gcd_dlg::s_pluginInterface);
	}
	return SCE_KERNEL_START_SUCCESS;
}

extern "C" int module_stop(SceSize args, const void *argp)
{
	(void)args;
	(void)argp;
	gcdImplCrtFini();
	return SCE_KERNEL_STOP_SUCCESS;
}
