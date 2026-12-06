/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * Module entry points and paf::Plugin interface callbacks (Init, Start, Stop, Exit).
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <kernel/modulemgr.h>
#include <module/module.h>
#include <std/stdio.h>
#include <std/string.h>
#include "gcd_dialog_impl.h"

extern "C" {
void gcdImplCrtInit(void);
void gcdImplCrtFini(void);
}

namespace gcd_dlg {

static GcdDialogApp *g_app = NULL;

GcdDialogApp *GetApp()
{
	return g_app;
}

static void OnPluginInit(paf::Plugin *plugin)
{
	g_app = new GcdDialogApp(plugin);
}

static void OnPluginStart(paf::Plugin *plugin)
{
	(void)plugin;

	SceNpCommunicationId commId;
	sce_paf_memset(&commId, 0, sizeof(commId));

	SceNpCommunicationId *commPtr = NULL;
	if (SceNpManager_96DF1B76(&commPtr) == 0 && commPtr != NULL)
		commId = *commPtr;

	CommonDialogGameCustomDataParam workCopy;
	sce_paf_memset(&workCopy, 0, sizeof(workCopy));

	SceCommonDialogMain_B9D0E5A8(COMMON_DIALOG_TYPE_GAME_CUSTOM_DATA);
	CommonDialogGameCustomDataParam *work =
		static_cast<CommonDialogGameCustomDataParam *>(
			SceCommonDialogMain_DD2CAC30(COMMON_DIALOG_TYPE_GAME_CUSTOM_DATA));
	if (work != NULL) {
		sce_paf_strncpy(work->apiName, "getParams", sizeof(work->apiName) - 1);
		work->apiName[sizeof(work->apiName) - 1] = '\0';
		workCopy = *work;
		sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
	}
	SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_GAME_CUSTOM_DATA);

	char titleBuf[32];
	sce_paf_memset(titleBuf, 0, sizeof(titleBuf));
	sce_paf_strncpy(titleBuf, "NpGameCustomDataDialog", sizeof(titleBuf));

	paf::string commStr;
	gcd_core::FormatStringV(commStr, "%s_%02d",
				commId.data, static_cast<unsigned int>(static_cast<unsigned char>(commId.num)));
	SceNpManager_9554802B("NpGameCustomDataDialog", commStr.c_str(), titleBuf);

	if (g_app != NULL && g_app->Start(&workCopy, &commId) != 0) {
		SceCommonDialogMain_B9D0E5A8(COMMON_DIALOG_TYPE_GAME_CUSTOM_DATA);
		CommonDialogGameCustomDataParam *slot =
			static_cast<CommonDialogGameCustomDataParam *>(
				SceCommonDialogMain_DD2CAC30(COMMON_DIALOG_TYPE_GAME_CUSTOM_DATA));
		if (slot != NULL) {
			sce_paf_strncpy(slot->apiName, "setDialogResults", sizeof(slot->apiName) - 1);
			slot->apiName[sizeof(slot->apiName) - 1] = '\0';
			g_app->WriteResults(slot);
			sce_paf_memset(slot->apiName, 0, sizeof(slot->apiName));
		}
		SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_GAME_CUSTOM_DATA);
		sceGameCustomDataDialogAbort();
	}
}

static void OnPluginStop(paf::Plugin *plugin)
{
	(void)plugin;

	SceCommonDialogMain_B9D0E5A8(COMMON_DIALOG_TYPE_GAME_CUSTOM_DATA);
	CommonDialogGameCustomDataParam *slot =
		static_cast<CommonDialogGameCustomDataParam *>(
			SceCommonDialogMain_DD2CAC30(COMMON_DIALOG_TYPE_GAME_CUSTOM_DATA));
	if (slot != NULL) {
		sce_paf_strncpy(slot->apiName, "setDialogResults", sizeof(slot->apiName) - 1);
		slot->apiName[sizeof(slot->apiName) - 1] = '\0';
		if (g_app != NULL)
			g_app->WriteResults(slot);
		sce_paf_memset(slot->apiName, 0, sizeof(slot->apiName));
	}
	SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_GAME_CUSTOM_DATA);
}

static void OnPluginExit(paf::Plugin *plugin)
{
	(void)plugin;

	paf::string launchUri;

	SceCommonDialogMain_B9D0E5A8(COMMON_DIALOG_TYPE_GAME_CUSTOM_DATA);
	CommonDialogGameCustomDataParam *slot =
		static_cast<CommonDialogGameCustomDataParam *>(
			SceCommonDialogMain_DD2CAC30(COMMON_DIALOG_TYPE_GAME_CUSTOM_DATA));
	if (slot != NULL) {
		sce_paf_strncpy(slot->apiName, "setSendData", sizeof(slot->apiName) - 1);
		slot->apiName[sizeof(slot->apiName) - 1] = '\0';
		if (g_app != NULL) {
			g_app->WriteSendData(slot);
			launchUri = g_app->GetLaunchUri();
		}
		sce_paf_memset(slot->apiName, 0, sizeof(slot->apiName));
	}
	SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_GAME_CUSTOM_DATA);

	if (g_app != NULL) {
		g_app->Stop();
		delete g_app;
		g_app = NULL;
	}

	if (!launchUri.empty()) {
		if (sce_paf_strncmp(launchUri.c_str(), "http:", 5) == 0 ||
		    sce_paf_strncmp(launchUri.c_str(), "https:", 6) == 0) {
			sceShellUtilRequestLaunchApp(launchUri.c_str(), 0);
		} else {
			sceAppMgrLaunchAppByUri(0x120000u, launchUri.c_str());
		}
	}
}

struct GcdPluginInterface {
	void (*onInit)(paf::Plugin *plugin);
	void (*onStart)(paf::Plugin *plugin);
	void (*onStop)(paf::Plugin *plugin);
	void (*onExit)(paf::Plugin *plugin);
	SceUInt32 reserved;
};

static GcdPluginInterface s_pluginInterface = {
	OnPluginInit,
	OnPluginStart,
	OnPluginStop,
	OnPluginExit,
	0
};

} /* namespace gcd_dlg */

extern "C" {

int module_start(SceSize arglen, const void *argp)
{
	(void)arglen;
	gcdImplCrtInit();
	if (argp != NULL) {
		paf::Module *mod = *static_cast<paf::Module *const *>(argp);
		if (mod != NULL)
			mod->SetInterface(1, &gcd_dlg::s_pluginInterface);
	}
	return SCE_KERNEL_START_SUCCESS;
}

int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	gcdImplCrtFini();
	return SCE_KERNEL_STOP_SUCCESS;
}

} /* extern "C" */
