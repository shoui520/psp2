/*
 * SceNpMessageDlgImplPlugin module entry points and SceNpMessageDialogPlugin exports.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include "../../../cdlg_main/common_dialog_main.h"
#include "psm_proxy_common.h"

extern "C" {
void psmProxyCrtInit(void);
void psmProxyCrtFini(void);
}

namespace psm_proxy {
extern NpMessageDialogApp *g_app;
}

extern "C" {

int module_start(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	psmProxyCrtInit();
	return 0;
}

int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	psmProxyCrtFini();
	return 0;
}

/* Plugin init callback (0x30A03EE4) */
void SceNpMessageDialogPlugin_30A03EE4(paf::Plugin *plugin)
{
	psm_proxy::g_app = new psm_proxy::NpMessageDialogApp(plugin);
}

/* Plugin start callback (0xC80065AA) */
void SceNpMessageDialogPlugin_C80065AA(paf::Plugin *plugin)
{
	(void)plugin;
	SceNpCommunicationId commId;
	sce_paf_memset(&commId, 0, sizeof(commId));
	SceNpCommunicationId *commIdPtr = NULL;
	if (SceNpManager_96DF1B76(&commIdPtr) == 0 && commIdPtr != NULL)
		commId = *commIdPtr;

	SceNpMessageDialogParam param;
	psm_proxy::NpMessageDialogPluginState state;
	sce_paf_memset(&param, 0, sizeof(param));
	sce_paf_memset(&state, 0, sizeof(state));

	CommonDialogMain::LockSharedMutex(COMMON_DIALOG_TYPE_NP_MESSAGE);
	psm_proxy::CommonDialogNpMessageWork *work =
		static_cast<psm_proxy::CommonDialogNpMessageWork *>(
			CommonDialogMain::GetWorkMemory(COMMON_DIALOG_TYPE_NP_MESSAGE));
	sce_paf_strncpy(work->apiName, "getParams", sizeof(work->apiName) - 1);
	work->apiName[sizeof(work->apiName) - 1] = '\0';
	if (work != NULL) {
		param = work->param;
		state = work->state;
	}
	sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
	CommonDialogMain::UnlockSharedMutex(COMMON_DIALOG_TYPE_NP_MESSAGE);

	char component[32];
	sce_paf_memset(component, 0, sizeof(component));
	sce_paf_strncpy(component, "NpMessageDialog", sizeof(component));
	paf::string detail;
	msg_api::AssignFormat(detail, "%s_%02d", commId.data, (unsigned int)(unsigned char)commId.num);
	SceNpManager_9554802B("NpMessageDialog", detail.c_str(), component);

	if ((param.options & SCE_NP_MESSAGE_DIALOG_OPTION_ASSUME_SEND) != 0 &&
	    param.sendParam != NULL && param.sendParam->npIdsCount == 0) {
		param.options = (param.options ^ SCE_NP_MESSAGE_DIALOG_OPTION_ASSUME_SEND) |
				SCE_NP_MESSAGE_DIALOG_OPTION_FORBID_EDIT_MESSAGE;
	}

	if (psm_proxy::g_app != NULL)
		psm_proxy::g_app->Initialize(&state, &param, &commId);
}

/* Plugin stop callback (0x618894C6) */
void SceNpMessageDialogPlugin_618894C6(paf::Plugin *plugin)
{
	(void)plugin;
	CommonDialogMain::LockSharedMutex(COMMON_DIALOG_TYPE_NP_MESSAGE);
	psm_proxy::CommonDialogNpMessageWork *work =
		static_cast<psm_proxy::CommonDialogNpMessageWork *>(
			CommonDialogMain::GetWorkMemory(COMMON_DIALOG_TYPE_NP_MESSAGE));
	sce_paf_strncpy(work->apiName, "setDialogResults", sizeof(work->apiName) - 1);
	work->apiName[sizeof(work->apiName) - 1] = '\0';
	if (work != NULL && psm_proxy::g_app != NULL)
		psm_proxy::g_app->WriteDialogResults(work);
	sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
	CommonDialogMain::UnlockSharedMutex(COMMON_DIALOG_TYPE_NP_MESSAGE);
}

/* Plugin exit callback (0x47DA49AB) */
void SceNpMessageDialogPlugin_47DA49AB(paf::Plugin *plugin)
{
	(void)plugin;
	CommonDialogMain::LockSharedMutex(COMMON_DIALOG_TYPE_NP_MESSAGE);
	psm_proxy::CommonDialogNpMessageWork *work =
		static_cast<psm_proxy::CommonDialogNpMessageWork *>(
			CommonDialogMain::GetWorkMemory(COMMON_DIALOG_TYPE_NP_MESSAGE));
	sce_paf_strncpy(work->apiName, "setSendData", sizeof(work->apiName) - 1);
	work->apiName[sizeof(work->apiName) - 1] = '\0';
	if (work != NULL && psm_proxy::g_app != NULL)
		psm_proxy::g_app->WriteSendData(work);
	sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
	CommonDialogMain::UnlockSharedMutex(COMMON_DIALOG_TYPE_NP_MESSAGE);

	paf::string launchUri;
	if (psm_proxy::g_app != NULL) {
		launchUri = psm_proxy::g_app->GetLaunchUri();
		psm_proxy::g_app->Terminate();
		delete psm_proxy::g_app;
		psm_proxy::g_app = NULL;
	}

	if (!launchUri.empty())
		sceAppMgrLaunchAppByUri(0x00160000u, launchUri.c_str());
}

/* Empty exported hook (0x62ED2200) */
void SceNpMessageDialogPlugin_62ED2200(void)
{
}

} /* extern "C" */
