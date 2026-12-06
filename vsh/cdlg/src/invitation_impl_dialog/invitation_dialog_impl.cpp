/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * PRX module entrypoints and PAF plugin interface table.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <kernel/modulemgr.h>
#include <module/module.h>
#include <plugin.h>
#include <common/char_encoding.h>
#include <np/np_manager.h>
#include "invitation_dialog_impl.h"
#include "si_common.h"

extern "C" {
	void siImplCrtInit(void);
	void siImplCrtFini(void);
	int SceNpManager_96DF1B76(char **outCommId);
}

namespace si_dlg {

static SiDialogApp *s_app = NULL;
static paf::Plugin *s_plugin = NULL;

SiDialogApp *GetApp()
{
	return s_app;
}

void OnPluginInit(paf::Plugin *plugin)
{
	s_plugin = plugin;
}

void OnPluginStart(paf::Plugin *plugin)
{
	SceNpCommunicationId commId;
	sce_paf_memset(&commId, 0, sizeof(commId));

	char *commStr = NULL;
	if (SceNpManager_96DF1B76(&commStr) == 0 && commStr != NULL) {
		sce_paf_memcpy(commId.data, commStr, 9);
		commId.term = '\0';
		commId.num = 0;
	}

	SceCommonDialogMain_B9D0E5A8(COMMON_DIALOG_TYPE_INVITATION);
	CommonDialogInvitationParam *work = static_cast<CommonDialogInvitationParam *>(
		SceCommonDialogMain_DD2CAC30(COMMON_DIALOG_TYPE_INVITATION));

	CommonDialogInvitationParam localWork;
	sce_paf_memset(&localWork, 0, sizeof(localWork));
	if (work != NULL) {
		sce_paf_strncpy(work->apiName, "getParams", sizeof(work->apiName) - 1);
		work->apiName[sizeof(work->apiName) - 1] = '\0';
		sce_paf_memcpy(&localWork, work, sizeof(localWork));
		sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
	}
	SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_INVITATION);

	char titleBuf[32];
	sce_paf_memset(titleBuf, 0, sizeof(titleBuf));
	SceNpManager_9554802B("InvitationDialog", commId.data, titleBuf);

	s_plugin = plugin;
	s_app = new SiDialogApp(plugin);
	if (s_app != NULL) {
		SceInt32 ret = s_app->Start(&localWork, &commId);
		if (ret < 0) {
			SceCommonDialogMain_B9D0E5A8(COMMON_DIALOG_TYPE_INVITATION);
			CommonDialogInvitationParam *resWork =
				static_cast<CommonDialogInvitationParam *>(
					SceCommonDialogMain_DD2CAC30(COMMON_DIALOG_TYPE_INVITATION));
			if (resWork != NULL) {
				sce_paf_strncpy(resWork->apiName, "setDialogResults",
						sizeof(resWork->apiName) - 1);
				resWork->apiName[sizeof(resWork->apiName) - 1] = '\0';
				s_app->WriteResults(resWork);
				sce_paf_memset(resWork->apiName, 0, sizeof(resWork->apiName));
			}
			SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_INVITATION);
		}
	}
}

void OnPluginStop(paf::Plugin *plugin)
{
	(void)plugin;
	SceCommonDialogMain_B9D0E5A8(COMMON_DIALOG_TYPE_INVITATION);
	CommonDialogInvitationParam *work = static_cast<CommonDialogInvitationParam *>(
		SceCommonDialogMain_DD2CAC30(COMMON_DIALOG_TYPE_INVITATION));
	if (work != NULL) {
		sce_paf_strncpy(work->apiName, "setDialogResults", sizeof(work->apiName) - 1);
		work->apiName[sizeof(work->apiName) - 1] = '\0';
		if (s_app != NULL)
			s_app->WriteResults(work);
		sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
	}
	SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_INVITATION);
}

void OnPluginExit(paf::Plugin *plugin)
{
	(void)plugin;
	SceCommonDialogMain_B9D0E5A8(COMMON_DIALOG_TYPE_INVITATION);
	CommonDialogInvitationParam *work = static_cast<CommonDialogInvitationParam *>(
		SceCommonDialogMain_DD2CAC30(COMMON_DIALOG_TYPE_INVITATION));
	if (work != NULL) {
		sce_paf_strncpy(work->apiName, "setSendData", sizeof(work->apiName) - 1);
		work->apiName[sizeof(work->apiName) - 1] = '\0';
		if (s_app != NULL)
			s_app->WriteSendData(work);
		sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
	}
	SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_INVITATION);

	if (s_app != NULL) {
		s_app->Stop();
		delete s_app;
		s_app = NULL;
	}
	s_plugin = NULL;
}

} /* namespace si_dlg */

namespace {

struct SiPluginInterface {
	void (*onInit)(paf::Plugin *plugin);
	void (*onStart)(paf::Plugin *plugin);
	void (*onStop)(paf::Plugin *plugin);
	void (*onExit)(paf::Plugin *plugin);
	SceUInt32 reserved;
};

static SiPluginInterface s_pluginInterface = {
	si_dlg::OnPluginInit,
	si_dlg::OnPluginStart,
	si_dlg::OnPluginStop,
	si_dlg::OnPluginExit,
	0
};

} /* namespace */

extern "C" {

int module_start(SceSize arglen, const void *argp)
{
	(void)arglen;
	siImplCrtInit();
	if (argp != NULL) {
		paf::Module *mod = *static_cast<paf::Module *const *>(argp);
		if (mod != NULL)
			mod->SetInterface(1, &s_pluginInterface);
	}
	return 0;
}

int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	siImplCrtFini();
	return 0;
}

} /* extern "C" */
