/*
 * nc_subplugin_launcher.cpp: NetCheckPsnRegHelper and NetCheckSubPluginLauncher
 * (0x81008A10..0x810097DF).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <appmgr.h>
#include <plugin.h>
#include <common/main_thread_call_list.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <patch_chk_plugin.h>
#include "src/livespace_db/lsdb_keys.h"
#include "nc_common.h"

using namespace paf;

namespace nc_dlg {

/* =========================================================================
 * NetCheckPsnRegHelper (0x81008A10..0x81008B3F)
 * ========================================================================= */

NetCheckPsnRegHelper::NetCheckPsnRegHelper()
	: m_type(0),
	  m_result(0),
	  m_reserved(0),
	  m_active(false),
	  m_cb(NULL),
	  m_job(NULL),
	  m_userArg(NULL)
{
}

NetCheckPsnRegHelper::~NetCheckPsnRegHelper()
{
	m_type = 0;
	m_result = 0;
	m_cb = NULL;
	m_userArg = NULL;
	if (m_job != NULL)
		m_job = NULL;
}

int NetCheckPsnRegHelper::LaunchPsnReg(int type)
{
	if (type == 1)
		return sceAppMgrLaunchAppByUri(0x00060000U, "psnreg:");
	return -1;
}

int NetCheckPsnRegHelper::StartWaitJob()
{
	if (m_job != NULL)
		return 0;
	m_job = new WaitNpInitJob();
	if (m_job == NULL)
		return -1;
	NetCheckResultCallback *cb =
		new MemberResultCallback<NetCheckPsnRegHelper>(
			this, &NetCheckPsnRegHelper::OnWaitJobFinished);
	JobMgrEnqueueCancelable(m_job, cb);
	return 0;
}

void NetCheckPsnRegHelper::CancelFromAbort()
{
	m_result = 0;
	if (!m_job->IsCanceled()) {
		JobMgrCancelAll();
	} else if (m_cb != NULL) {
		m_cb(m_result, m_userArg);
	}
}

void NetCheckPsnRegHelper::CancelFromUser()
{
	m_result = 0;
	if (!m_job->IsCanceled()) {
		JobMgrCancelAll();
	} else if (m_cb != NULL) {
		m_cb(m_result, m_userArg);
	}
}

int NetCheckPsnRegHelper::RegisterCallback(DoneCallback cb, void *arg)
{
	if (cb == NULL)
		return -1;
	m_cb = cb;
	m_userArg = arg;
	return StartWaitJob();
}

void NetCheckPsnRegHelper::OnWaitJobFinished(int result)
{
	(void)result;
	if (m_cb != NULL)
		m_cb(m_result, m_userArg);
}

/* =========================================================================
 * NetCheckSubPluginLauncher (0x81008B40..0x8100976D)
 * ========================================================================= */

NetCheckSubPluginLauncher::NetCheckSubPluginLauncher()
	: m_pluginMode(0),
	  m_signinState(0),
	  m_patchState(0),
	  m_pendingAction(0),
	  m_waitDialogId(-1),
	  m_result(0),
	  m_signinCb(NULL),
	  m_patchCb(NULL),
	  m_unloadCb(NULL),
	  m_userArg(NULL),
	  m_unloadArg(NULL)
{
	sce_paf_memset(&m_patchResult, 0, sizeof(m_patchResult));
	common::MainThreadCallList::Register(OnMainThreadUpdate, this);
}

NetCheckSubPluginLauncher::~NetCheckSubPluginLauncher()
{
	common::MainThreadCallList::Unregister(OnMainThreadUpdate, this);
	m_pluginMode = 0;
	m_result = 0;
	m_signinCb = NULL;
	m_patchCb = NULL;
	m_patchState = 0;
	m_unloadCb = NULL;
	m_userArg = NULL;
	m_unloadArg = NULL;
}

int NetCheckSubPluginLauncher::LaunchSignin(int pluginMode, SigninDoneCb cb, void *arg)
{
	m_signinState = 0;
	if (cb == NULL)
		return -1;
	m_signinCb = cb;
	m_userArg = arg;
	m_pluginMode = pluginMode;
	if (pluginMode != 1 && pluginMode != 2)
		return -1;

	Plugin::InitParam param;
	param.name = "signin_plugin";
	param.resource_file = "vs0:data/external/cdlg/signin_plugin.rco";
	param.caller_name = "__main__";
	param.set_param_func = SigninPluginSetParam;
	param.init_func = SigninPluginInit;
	param.start_func = SigninPluginStart;
	param.stop_func = SigninPluginStop;
	param.exit_func = SigninPluginExit;
	param.private_heap_size = 307200;
	param.arguments["userdata"] = Plugin::Argument((int)(uintptr_t)this);
	param.notify_callback = OnSubPluginStateEvent;
	param.unload_callback = OnSigninUnloaded;
	param.param = this;
	Plugin::LoadAsync(param, OnSigninLoaded, 0);
	m_signinState = 1;
	return 0;
}

int NetCheckSubPluginLauncher::LaunchPatchChk(int pluginMode, PatchChkStartParam startParam,
					      PatchDoneCb cb, void *arg)
{
	m_patchState = 0;
	if (cb == NULL)
		return -1;
	m_patchCb = cb;
	m_userArg = arg;
	m_pluginMode = pluginMode;
	if (pluginMode != 3)
		return -1;

	Plugin::InitParam param;
	param.name = "patch_chk_plugin";
	param.resource_file = "vs0:data/external/cdlg/patch_chk_plugin.rco";
	param.caller_name = "__main__";
	param.set_param_func = patchChkPluginSetParam;
	param.init_func = patchChkPluginInit;
	param.start_func = patchChkPluginStart;
	param.stop_func = patchChkPluginStop;
	param.exit_func = patchChkPluginExit;
	param.private_heap_size = 0;
	param.arguments["userdata"] = Plugin::Argument((int)(uintptr_t)this);
	param.notify_callback = OnSubPluginStateEvent;
	param.unload_callback = OnPatchChkUnloaded;
	param.param = this;
	Plugin::LoadAsync(param, OnPatchChkLoaded, 0);
	sce_paf_memset(&m_patchParam, 0, sizeof(m_patchParam));
	sce_paf_memcpy(&m_patchParam, &startParam, sizeof(m_patchParam));
	m_patchState = 1;
	return 0;
}

int NetCheckSubPluginLauncher::UnloadAll(UnloadDoneCb cb, void *arg)
{
	m_unloadArg = arg;
	m_unloadCb = cb;
	if (Plugin::Find("signin_plugin") != NULL) {
		Plugin::UnloadAsync("signin_plugin", NULL, 0);
		return 2;
	}
	if (Plugin::Find("patch_chk_plugin") != NULL) {
		Plugin::UnloadAsync("patch_chk_plugin", NULL, 0);
		return 2;
	}
	return 1;
}

void NetCheckSubPluginLauncher::CancelCurrent()
{
	if (m_pluginMode == 1 || m_pluginMode == 2) {
		if (Plugin::Find("signin_plugin") != NULL) {
			Plugin::UnloadAsync("signin_plugin", NULL, 0);
			m_signinState = 4;
		} else if (m_signinState == 1) {
			m_signinState = 3;
		}
	} else if (m_pluginMode == 3) {
		if (Plugin::Find("patch_chk_plugin") != NULL) {
			Plugin::UnloadAsync("patch_chk_plugin", NULL, 0);
			m_patchState = 4;
		} else if (m_patchState == 1) {
			m_patchState = 3;
		}
	}
}

void NetCheckSubPluginLauncher::OnSigninLoaded(Plugin *plugin)
{
	NetCheckSubPluginLauncher *self =
		(NetCheckSubPluginLauncher *)(uintptr_t)(int)plugin->GetArg("userdata", NULL);
	if (self->m_signinState == 3) {
		Plugin::UnloadAsync("signin_plugin", NULL, 0);
		self->m_signinState = 4;
		return;
	}

	self->m_signinState = 2;
	Plugin *signinPlugin = Plugin::Find("signin_plugin");
	if (signinPlugin == NULL)
		return;
	SigninPluginInterface *iface = (SigninPluginInterface *)signinPlugin->GetInterface(1);
	if (iface == NULL)
		return;

	SigninStartParam param;
	sce_paf_memset(&param, 0, sizeof(param));
	NetCheckDialogInitArg initArg;
	sce_paf_memset(&initArg, 0, sizeof(initArg));
	initArg = g_ctrl->m_initArg;

	param.bgColor = g_ctrl->m_bgColor;
	param.enabled0 = initArg.enabled[0];
	param.enabled1 = initArg.enabled[1];
	param.cleared1 = initArg.cleared[1];
	if (self->m_pluginMode == 1)
		param.mode = 0;
	else if (self->m_pluginMode == 2)
		param.mode = 1;
	param.npEnvSupported = g_ctrl->m_npEnvSupported1 ? 1 : 0;

	int ret = iface->startSignin(param, OnSigninDone, self);
	if (ret < 0 || ret == 3) {
		if (ret == 3)
			ret = 0;
		self->m_result = ret;
		Plugin::UnloadAsync("signin_plugin", NULL, 0);
		self->m_signinState = 4;
	}
}

void NetCheckSubPluginLauncher::OnSigninUnloaded(void *arg)
{
	NetCheckSubPluginLauncher *self = (NetCheckSubPluginLauncher *)arg;
	if (self->m_unloadCb != NULL) {
		if (Plugin::Find("signin_plugin") != NULL)
			Plugin::UnloadAsync("signin_plugin", NULL, 0);
		else if (Plugin::Find("patch_chk_plugin") != NULL)
			Plugin::UnloadAsync("patch_chk_plugin", NULL, 0);
		else
			self->m_unloadCb(0, self->m_unloadArg);
		return;
	}
	if (self == NULL)
		return;
	self->m_signinState = 5;
	if (self->m_pluginMode == 3) {
		if (self->m_patchCb != NULL)
			self->m_patchCb(self->m_result, self->m_patchResult, self->m_userArg);
	} else if (self->m_signinCb != NULL) {
		self->m_signinCb(self->m_result, self->m_userArg);
	}
}

void NetCheckSubPluginLauncher::OnSigninDone(int result, void *arg)
{
	NetCheckSubPluginLauncher *self = (NetCheckSubPluginLauncher *)arg;
	if (self != NULL) {
		if (result == 3)
			result = 0;
		self->m_result = result;
	}
	Plugin::UnloadAsync("signin_plugin", NULL, 0);
	self->m_signinState = 4;
}

void NetCheckSubPluginLauncher::OnPatchChkLoaded(Plugin *plugin)
{
	NetCheckSubPluginLauncher *self =
		(NetCheckSubPluginLauncher *)(uintptr_t)(int)plugin->GetArg("userdata", NULL);
	if (self->m_patchState == 3) {
		Plugin::UnloadAsync("patch_chk_plugin", NULL, 0);
		self->m_patchState = 4;
		return;
	}

	self->m_patchState = 2;
	Plugin *patchPlugin = Plugin::Find("patch_chk_plugin");
	if (patchPlugin == NULL)
		return;
	PatchChkInterface *iface = (PatchChkInterface *)patchPlugin->GetInterface(1);
	if (iface == NULL)
		return;

	int ret = iface->startCheck(self->m_patchParam,
				    (PatchChkFinishCallback)OnPatchChkDone, self);
	self->m_result = ret;
	if (ret != 0) {
		Plugin::UnloadAsync("patch_chk_plugin", NULL, 0);
		self->m_patchState = 4;
	}
}

void NetCheckSubPluginLauncher::OnPatchChkUnloaded(void *arg)
{
	NetCheckSubPluginLauncher *self = (NetCheckSubPluginLauncher *)arg;
	if (self->m_unloadCb != NULL) {
		if (Plugin::Find("signin_plugin") != NULL)
			Plugin::UnloadAsync("signin_plugin", NULL, 0);
		else if (Plugin::Find("patch_chk_plugin") != NULL)
			Plugin::UnloadAsync("patch_chk_plugin", NULL, 0);
		else
			self->m_unloadCb(0, self->m_unloadArg);
		return;
	}
	if (self == NULL)
		return;
	self->m_patchState = 5;
	if (self->m_pluginMode == 3) {
		if (self->m_patchCb != NULL)
			self->m_patchCb(self->m_result, self->m_patchResult, self->m_userArg);
	} else if (self->m_signinCb != NULL) {
		self->m_signinCb(self->m_result, self->m_userArg);
	}
}

void NetCheckSubPluginLauncher::OnPatchChkDone(int result, PatchChkResultData data, void *arg)
{
	NetCheckSubPluginLauncher *self = (NetCheckSubPluginLauncher *)arg;
	if (self != NULL) {
		self->m_result = result;
		self->m_patchResult = data;
		self->m_patchState = 4;
	}
	Plugin::UnloadAsync("patch_chk_plugin", NULL, 0);
}

void NetCheckSubPluginLauncher::OpenWaitDialog()
{
	if (m_waitDialogId >= 0) {
		if (m_pluginMode == 1 || m_pluginMode == 2) {
			Plugin *plugin = Plugin::Find("signin_plugin");
			if (plugin != NULL) {
				SigninPluginInterface *iface =
					(SigninPluginInterface *)plugin->GetInterface(1);
				if (iface != NULL)
					iface->handleEvent(1);
			}
		} else if (m_pluginMode == 3) {
			Plugin *plugin = Plugin::Find("patch_chk_plugin");
			if (plugin != NULL) {
				PatchChkInterface *iface =
					(PatchChkInterface *)plugin->GetInterface(1);
				if (iface != NULL)
					iface->handleEvent(1);
			}
		}
		return;
	}

	IDParam msgId("", NC_MSG_SUBPLUGIN_WAIT);
	m_waitDialogId = GuiOpenCancelWaitDialog(msgId, OnWaitDialogButton, 1, this);
	SceCommonGuiDialog_B1BA8D9E(m_waitDialogId, OnWaitDialogOpened, this);
}

void NetCheckSubPluginLauncher::OnSubPluginStateEvent(int state, void *arg)
{
	NetCheckSubPluginLauncher *self = (NetCheckSubPluginLauncher *)arg;
	if (self == NULL)
		return;
	if (state == 1)
		self->m_pendingAction = 1;
	else if (state == 2)
		self->m_pendingAction = 2;
	else if (state == 4)
		GuiRequestBgOpen();
}

void NetCheckSubPluginLauncher::OnMainThreadUpdate(void *arg)
{
	NetCheckSubPluginLauncher *self = (NetCheckSubPluginLauncher *)arg;
	if (self == NULL)
		return;
	if (self->m_pendingAction == 1) {
		self->OpenWaitDialog();
		self->m_pendingAction = 0;
		GuiRequestBgOpen();
	} else if (self->m_pendingAction == 2) {
		if (self->m_waitDialogId >= 0) {
			GuiCloseDialog(self->m_waitDialogId);
			self->m_waitDialogId = -1;
		}
		self->m_pendingAction = 0;
		if (self->m_pluginMode == 1 || self->m_pluginMode == 2) {
			Plugin *plugin = Plugin::Find("signin_plugin");
			if (plugin != NULL) {
				SigninPluginInterface *iface =
					(SigninPluginInterface *)plugin->GetInterface(1);
				if (iface != NULL)
					iface->handleEvent(2);
			}
		} else if (self->m_pluginMode == 3) {
			Plugin *plugin = Plugin::Find("patch_chk_plugin");
			if (plugin != NULL) {
				PatchChkInterface *iface =
					(PatchChkInterface *)plugin->GetInterface(1);
				if (iface != NULL)
					iface->handleEvent(2);
			}
		}
	}
}

int NetCheckSubPluginLauncher::OnWaitDialogOpened(SceInt32 id, void *arg)
{
	(void)id;
	NetCheckSubPluginLauncher *self = (NetCheckSubPluginLauncher *)arg;
	if (self == NULL)
		return 0;
	if (self->m_pluginMode == 1 || self->m_pluginMode == 2) {
		Plugin *plugin = Plugin::Find("signin_plugin");
		if (plugin != NULL) {
			SigninPluginInterface *iface =
				(SigninPluginInterface *)plugin->GetInterface(1);
			if (iface != NULL)
				iface->handleEvent(1);
		}
	} else if (self->m_pluginMode == 3) {
		Plugin *plugin = Plugin::Find("patch_chk_plugin");
		if (plugin != NULL) {
			PatchChkInterface *iface = (PatchChkInterface *)plugin->GetInterface(1);
			if (iface != NULL)
				iface->handleEvent(1);
		}
	}
	return 0;
}

void NetCheckSubPluginLauncher::OnWaitDialogButton(SceInt32 value, SceInt32 button, void *arg)
{
	(void)value;
	(void)button;
	NetCheckSubPluginLauncher *self = (NetCheckSubPluginLauncher *)arg;
	if (self == NULL)
		return;
	if (self->m_waitDialogId >= 0) {
		GuiCloseDialog(self->m_waitDialogId);
		self->m_waitDialogId = -1;
	}
	if (self->m_pluginMode == 1 || self->m_pluginMode == 2) {
		Plugin *plugin = Plugin::Find("signin_plugin");
		if (plugin != NULL) {
			SigninPluginInterface *iface =
				(SigninPluginInterface *)plugin->GetInterface(1);
			if (iface != NULL)
				iface->handleEvent(3);
		}
	} else if (self->m_pluginMode == 3) {
		Plugin *plugin = Plugin::Find("patch_chk_plugin");
		if (plugin != NULL) {
			PatchChkInterface *iface = (PatchChkInterface *)plugin->GetInterface(1);
			if (iface != NULL)
				iface->handleEvent(3);
		}
	}
}

} /* namespace nc_dlg */
