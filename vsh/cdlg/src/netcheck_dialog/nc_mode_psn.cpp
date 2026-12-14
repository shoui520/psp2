/*
 * nc_mode_psn.cpp: NetCheckPSNMode (0x810058C8..0x81006C33).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <common/shared_ptr.h>
#include <job/job.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <patch_chk_plugin.h>
#include "src/livespace_db/lsdb_keys.h"
#include "nc_common.h"

using namespace paf;

namespace nc_dlg {

NetCheckPSNMode::NetCheckPSNMode()
	: NetCheckModeBase(0),
	  m_state(0),
	  m_useCachedPatchData(false),
	  m_dialogId(-1),
	  m_result(0),
	  m_subPlugin(NULL),
	  m_psnReg(NULL),
	  m_reservedPad(0)
{
	sce_paf_memset(&m_cacheInfo, 0, sizeof(m_cacheInfo));
}

NetCheckPSNMode::~NetCheckPSNMode()
{
	g_ctrl->m_needPatchCacheCheck = false;
	if (m_psnReg != NULL) {
		delete m_psnReg;
		m_psnReg = NULL;
	}
	if (m_subPlugin != NULL) {
		delete m_subPlugin;
		m_subPlugin = NULL;
	}
}

void NetCheckPSNMode::Start(NetCheckResultCallback *cb)
{
	int ready = 0;
	int poolErr = NetCheckNpMgr::Instance()->CheckHttpSslMemoryPools();
	if (poolErr != 0) {
		m_result = poolErr;
		NetCheckModeBase::Start(cb);
		return;
	}
	g_ctrl->m_needPatchCacheCheck = true;
	int ret = NetCheckNpMgr::Instance()->GetAccountReady(&ready);
	if (ret >= 0) {
		m_state = (ready != 0) ? 5 : 3;
	} else {
		m_result = ret;
	}
	NetCheckModeBase::Start(cb);
}

void NetCheckPSNMode::ShowError(int errorCode)
{
	IDParam titleId("", NC_MSG_DEFAULT_ERROR);
	ErrorDialogHandler *handler = new ErrorDialogHandler(this);
	m_dialogId = GuiOpenErrorDialog(titleId, errorCode, handler, 0);
}

void NetCheckPSNMode::Cancel()
{
	SceInt8 prevState = m_state;
	if (prevState == 2)
		return;
	if (m_dialogId >= 0) {
		GuiCloseDialog(m_dialogId);
		m_dialogId = -1;
	}
	m_result = 2;
	if (prevState == 4) {
		m_psnReg->CancelFromAbort();
	} else if (prevState == 6 || prevState == 7) {
		m_subPlugin->CancelCurrent();
	}
	m_state = 2;
	if (prevState != 4 && prevState != 6 && prevState != 7)
		CompleteOrUnload(m_result);
}

void NetCheckPSNMode::OpenSigninPromptDialog()
{
	IDParam msgId("", NC_MSG_PSN_SIGNIN_PROMPT);
	IDParam cancelId("", NC_BTN_CANCEL);
	IDParam signinId("", NC_BTN_SIGNIN);
	m_dialogId = GuiOpenTwoButtonDialog(msgId, cancelId, signinId, OnSigninPromptButton, this);
}

void NetCheckPSNMode::ShowAgeError(int errorCode)
{
	IDParam titleId("", NC_MSG_PSN_UPDATE_REQUIRED);
	ErrorDialogHandler *handler = new ErrorDialogHandler(this);
	m_dialogId = GuiOpenErrorDialog(titleId, errorCode, handler, 0);
}

void NetCheckPSNMode::OnSigninPromptButton(SceInt32 value, SceInt32 button, void *arg)
{
	(void)value;
	NetCheckPSNMode *self = (NetCheckPSNMode *)arg;
	if (button != 1) {
		if (self->m_dialogId >= 0) {
			GuiCloseDialog(self->m_dialogId);
			self->m_dialogId = -1;
		}
		self->m_psnReg->CancelFromUser();
		self->m_result = 1;
		return;
	}

	int ready = 0;
	int ret = GetNpAccountReady(&ready);
	if (ret < 0) {
		if (self->m_dialogId >= 0) {
			GuiCloseDialog(self->m_dialogId);
			self->m_dialogId = -1;
		}
		if (self->m_result != 2)
			self->m_result = ret;
		self->CompleteOrUnload(self->m_result);
		return;
	}

	if (ready == 1) {
		if (self->m_dialogId >= 0) {
			GuiCloseDialog(self->m_dialogId);
			self->m_dialogId = -1;
		}
		self->m_state = 1;
		if (g_ctrl->m_npEnvSupported2 && ShouldRunPatchCheck())
			self->LaunchPatchChkSubPlugin(-1);
		else
			self->LaunchSigninSubPlugin();
	} else {
		if (self->m_psnReg != NULL) {
			self->m_psnReg->LaunchPsnReg(1);
			self->m_state = 4;
		}
	}
}

void NetCheckPSNMode::OnSigninSubPluginDone(int result, void *arg)
{
	NetCheckPSNMode *self = (NetCheckPSNMode *)arg;
	if (self->m_state == 2) {
		if (self->m_result != 2)
			self->m_result = 2;
		if (self->m_subPlugin == NULL ||
		    self->m_subPlugin->UnloadAll(OnSubPluginUnloaded, self) == 1)
			self->FinishWithResult(self->m_result);
		return;
	}

	self->m_state = 1;
	if (result != 0) {
		if (result == 1 || result == 5 || result == 2) {
			if (self->m_result != 2)
				self->m_result = 1;
			if (self->m_subPlugin == NULL ||
			    self->m_subPlugin->UnloadAll(OnSubPluginUnloaded, self) == 1)
				self->FinishWithResult(self->m_result);
		} else {
			if (self->m_subPlugin == NULL ||
			    self->m_subPlugin->UnloadAll(OnSubPluginUnloaded, self) == 1)
				self->FinishWithResult(result);
		}
		return;
	}

	g_ctrl->m_psnResultCode = 1;
	if (g_ctrl->m_useAgeRestriction) {
		int ageErr = CheckParentalControlAge(g_ctrl->m_defaultAgeRestriction,
						     g_ctrl->m_ageRestriction,
						     g_ctrl->m_ageRestrictionCount);
		if (ageErr != 0) {
			if (ageErr == NC_ERR_PSN_REQUIRED_UPDATE) {
				self->m_result = NC_ERR_PSN_REQUIRED_UPDATE;
				self->ShowAgeError(NC_ERR_PSN_REQUIRED_UPDATE);
				return;
			}
			if (self->m_result != 2)
				self->m_result = ageErr;
			self->CompleteOrUnload(self->m_result);
			return;
		}
	}

	if (self->m_result != 2)
		self->m_result = 0;
	if (self->m_subPlugin == NULL ||
	    self->m_subPlugin->UnloadAll(OnSubPluginUnloaded, self) == 1)
		self->FinishWithResult(self->m_result);
}

void NetCheckPSNMode::OnPatchChkSubPluginDone(int result, PatchChkResultData data, void *arg)
{
	NetCheckPSNMode *self = (NetCheckPSNMode *)arg;
	if (self->m_state == 2) {
		if (self->m_result != 2)
			self->m_result = 2;
		if (self->m_subPlugin == NULL ||
		    self->m_subPlugin->UnloadAll(OnSubPluginUnloaded, self) == 1)
			self->FinishWithResult(self->m_result);
		return;
	}

	self->m_state = 1;
	if (result != 0) {
		if (result == NC_ERR_NP_AGE_RESTRICTION) {
			if (self->m_result != 2)
				self->m_result = 1;
			if (self->m_subPlugin == NULL ||
			    self->m_subPlugin->UnloadAll(OnSubPluginUnloaded, self) == 1)
				self->FinishWithResult(self->m_result);
		} else {
			if (self->m_subPlugin == NULL ||
			    self->m_subPlugin->UnloadAll(OnSubPluginUnloaded, self) == 1)
				self->FinishWithResult(result);
		}
		return;
	}

	bool after209 = IsSdkAfter209();
	if (IsSdkAtLeast355()) {
		if (self->m_useCachedPatchData) {
			data.infoFlags = self->m_cacheInfo.flags;
			data.updateStatus = self->m_cacheInfo.status;
		}
	} else if (after209) {
		data.infoFlags = self->m_cacheInfo.flags;
		data.updateStatus = self->m_cacheInfo.status;
	}

	int rawData[2] = { (int)data.infoFlags, (int)data.updateStatus };
	if (IsPatchStatusUpdateNeeded(rawData)) {
		if (self->m_subPlugin == NULL ||
		    self->m_subPlugin->UnloadAll(OnSubPluginUnloaded, self) == 1)
			self->FinishWithResult(NC_ERR_NP_SIGNIN_CANCELED);
		return;
	}

	if (!after209)
		CheckPatchResultCacheUpdate(rawData);
	self->LaunchSigninSubPlugin();
}

void NetCheckPSNMode::OnGameUpdateCacheDone(int result, GameUpdateCacheInfo info, void *arg)
{
	NetCheckPSNMode *self = (NetCheckPSNMode *)arg;
	if (result < 0) {
		self->LaunchPatchChkSubPlugin(-1);
		return;
	}
	if (IsPatchCacheValid(info.networkTick) && info.status == 1) {
		self->LaunchSigninSubPlugin();
		return;
	}
	if (IsSdkAtLeast355() && info.status != 1)
		self->m_useCachedPatchData = true;
	self->m_cacheInfo = info;
	self->LaunchPatchChkSubPlugin(info.status);
}

void NetCheckPSNMode::OnSubPluginUnloaded(int result, void *arg)
{
	(void)result;
	NetCheckPSNMode *self = (NetCheckPSNMode *)arg;
	if (self->m_subPlugin != NULL &&
	    self->m_subPlugin->UnloadAll(OnSubPluginUnloaded, self) == 1) {
		self->FinishWithResult(self->m_result);
	}
}

void NetCheckPSNMode::OnPsnRegDone(int result, void *arg)
{
	(void)result;
	NetCheckPSNMode *self = (NetCheckPSNMode *)arg;
	if (self->m_dialogId >= 0) {
		GuiCloseDialog(self->m_dialogId);
		self->m_dialogId = -1;
	}
	if (self->m_result == 1) {
		if (self->m_subPlugin == NULL ||
		    self->m_subPlugin->UnloadAll(OnSubPluginUnloaded, self) == 1)
			self->FinishWithResult(1);
		return;
	}
	if (self->m_state == 2) {
		if (self->m_result != 2)
			self->m_result = 2;
		if (self->m_subPlugin == NULL ||
		    self->m_subPlugin->UnloadAll(OnSubPluginUnloaded, self) == 1)
			self->FinishWithResult(self->m_result);
		return;
	}

	self->m_state = 1;
	if (!g_ctrl->m_npEnvSupported2) {
		self->LaunchSigninSubPlugin();
		return;
	}
	if (!IsSdkAfter209()) {
		if (ShouldRunPatchCheck())
			self->LaunchPatchChkSubPlugin(-1);
		else
			self->LaunchSigninSubPlugin();
		return;
	}
	if (!IsAppPatchCheckSupported()) {
		self->LaunchSigninSubPlugin();
		return;
	}

	GameUpdateJob *job = new GameUpdateJob(OnGameUpdateCacheDone, self);
	if (job != NULL) {
		paf::common::SharedPtr<paf::job::JobItem> item(job);
		NetCheckJobQueueMgr::Instance()->GetQueue(1)->Enqueue(item);
	} else {
		self->LaunchPatchChkSubPlugin(-1);
	}
}

void NetCheckPSNMode::OnStart()
{
	if (m_result != 0) {
		CompleteOrUnload(m_result);
		return;
	}
	if (m_state == 3) {
		if (m_psnReg == NULL)
			m_psnReg = new NetCheckPsnRegHelper();
		if (m_psnReg != NULL) {
			GuiRequestBgOpen();
			OpenSigninPromptDialog();
			m_psnReg->RegisterCallback(OnPsnRegDone, this);
		}
		return;
	}
	if (m_state != 5)
		return;

	if (!g_ctrl->m_npEnvSupported2) {
		LaunchSigninSubPlugin();
		return;
	}
	if (!IsSdkAfter209()) {
		if (ShouldRunPatchCheck())
			LaunchPatchChkSubPlugin(-1);
		else
			LaunchSigninSubPlugin();
		return;
	}
	if (!IsAppPatchCheckSupported()) {
		LaunchSigninSubPlugin();
		return;
	}

	GameUpdateJob *job = new GameUpdateJob(OnGameUpdateCacheDone, this);
	if (job != NULL) {
		paf::common::SharedPtr<paf::job::JobItem> item(job);
		NetCheckJobQueueMgr::Instance()->GetQueue(1)->Enqueue(item);
	} else {
		LaunchPatchChkSubPlugin(-1);
	}
}

void NetCheckPSNMode::ErrorDialogHandler::operator()(SceInt32 value, SceInt32 button)
{
	(void)value;
	(void)button;
	if (m_owner->m_dialogId >= 0) {
		GuiCloseDialog(m_owner->m_dialogId);
		m_owner->m_dialogId = -1;
	}
	if (m_owner->m_subPlugin == NULL ||
	    m_owner->m_subPlugin->UnloadAll(OnSubPluginUnloaded, m_owner) == 1)
		m_owner->FinishWithResult(m_owner->m_result);
}

} /* namespace nc_dlg */
