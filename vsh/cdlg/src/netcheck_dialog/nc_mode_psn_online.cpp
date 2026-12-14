/*
 * nc_mode_psn_online.cpp: NetCheckPSNOnlineMode (0x81006C34..0x810088FB).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <common/shared_ptr.h>
#include <job/job.h>
#include <widget/core/widget.h>
#include <widget/core/handler.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <patch_chk_plugin.h>
#include "src/livespace_db/lsdb_keys.h"
#include "nc_common.h"

using namespace paf;

#define NC_IMPS_WAIT_TIMER_ID 0x01000001

namespace nc_dlg {

NetCheckPSNOnlineMode::NetCheckPSNOnlineMode()
	: NetCheckModeBase(0),
	  m_state(0),
	  m_useCachedPatchData(false),
	  m_dialogId(-1),
	  m_result(0),
	  m_impsComplete(false),
	  m_subPlugin(NULL),
	  m_psnReg(NULL)
{
	sce_paf_memset(&m_cacheInfo, 0, sizeof(m_cacheInfo));
}

NetCheckPSNOnlineMode::~NetCheckPSNOnlineMode()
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

void NetCheckPSNOnlineMode::Start(NetCheckResultCallback *cb)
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

void NetCheckPSNOnlineMode::ShowError(int errorCode)
{
	IDParam titleId("", NC_MSG_DEFAULT_ERROR);
	ErrorDialogHandler *handler = new ErrorDialogHandler(this);
	m_dialogId = GuiOpenErrorDialog(titleId, errorCode, handler, 0);
}

void NetCheckPSNOnlineMode::Cancel()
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
	} else if (prevState == 10) {
		NetCheckNpMgr::Instance()->CancelEnterOnline();
	}
	m_state = 2;
	if (prevState != 4 && prevState != 6 && prevState != 7)
		FinishImpsAndComplete(m_result);
}

void NetCheckPSNOnlineMode::OpenSigninPromptDialog()
{
	IDParam msgId("", NC_MSG_PSN_SIGNIN_PROMPT);
	IDParam cancelId("", NC_BTN_CANCEL);
	IDParam signinId("", NC_BTN_SIGNIN);
	m_dialogId = GuiOpenTwoButtonDialog(msgId, cancelId, signinId, OnSigninPromptButton, this);
}

void NetCheckPSNOnlineMode::ShowAgeError(int errorCode)
{
	IDParam titleId("", NC_MSG_PSN_UPDATE_REQUIRED);
	ErrorDialogHandler *handler = new ErrorDialogHandler(this);
	m_dialogId = GuiOpenErrorDialog(titleId, errorCode, handler, 0);
}

void NetCheckPSNOnlineMode::OnSigninPromptButton(SceInt32 value, SceInt32 button, void *arg)
{
	(void)value;
	NetCheckPSNOnlineMode *self = (NetCheckPSNOnlineMode *)arg;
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
		self->FinishImpsAndComplete(self->m_result);
		return;
	}

	if (ready == 1) {
		if (self->m_dialogId >= 0) {
			GuiCloseDialog(self->m_dialogId);
			self->m_dialogId = -1;
		}
		self->m_state = 1;
		if (g_ctrl->m_npEnvSupported2 && ShouldRunPatchCheck()) {
			if (self->m_subPlugin == NULL)
				self->m_subPlugin = new NetCheckSubPluginLauncher();
			if (self->m_subPlugin != NULL) {
				PatchChkStartParam param;
				sce_paf_memset(&param, 0, sizeof(param));
				int fillErr = FillPatchCheckAppParam(&param);
				param.presetStatus = -1;
				if (fillErr == 0) {
					param.checkMode = 1;
					self->m_subPlugin->LaunchPatchChk(
						3, param, OnPatchChkSubPluginDone, self);
					self->m_state = 7;
				} else {
					if (self->m_result != 2)
						self->m_result = fillErr;
					self->FinishImpsAndComplete(self->m_result);
				}
			}
		} else {
			self->LaunchSigninSubPlugin();
		}
	} else {
		if (self->m_psnReg != NULL) {
			self->m_psnReg->LaunchPsnReg(1);
			self->m_state = 4;
		}
	}
}

int NetCheckPSNOnlineMode::OnImpsWaitDialogOpened(SceInt32 id, void *arg)
{
	(void)id;
	NetCheckPSNOnlineMode *self = (NetCheckPSNOnlineMode *)arg;
	self->m_impsComplete = false;
	ui::Widget *root = GuiGetDialogPart(self->m_dialogId, 4);
	if (root != NULL) {
		ui::EventCBListener *cb = new ui::EventCBListener(OnImpsMinDisplayTimer, self);
		root->SetTimerListener(NC_IMPS_WAIT_TIMER_ID, 2000.0f, cb);
	}
	int ret = NetCheckNpMgr::Instance()->EnterOnlineAsync(OnImpsEnterOnlineComplete, self);
	if (ret >= 0) {
		self->m_state = 10;
		return 10;
	}
	if (self->m_result != 2)
		self->m_result = ret;
	self->FinishImpsAndComplete(self->m_result);
	return 0;
}

void NetCheckPSNOnlineMode::KillImpsWaitTimer()
{
	if (m_dialogId < 0)
		return;
	ui::Widget *root = GuiGetDialogPart(m_dialogId, 4);
	if (root != NULL &&
	    root->m_map_t_listener.find(NC_IMPS_WAIT_TIMER_ID) != root->m_map_t_listener.end())
		root->KillTimer(NC_IMPS_WAIT_TIMER_ID);
}

void NetCheckPSNOnlineMode::OnImpsWaitCancel(SceInt32 value, SceInt32 button, void *arg)
{
	(void)value;
	(void)button;
	NetCheckPSNOnlineMode *self = (NetCheckPSNOnlineMode *)arg;
	self->KillImpsWaitTimer();
	if (self->m_dialogId >= 0) {
		GuiCloseDialog(self->m_dialogId);
		self->m_dialogId = -1;
	}
	NetCheckNpMgr::Instance()->CancelEnterOnline();
	if (self->m_impsComplete) {
		if (self->m_result != 2)
			self->m_result = 1;
		self->FinishImpsAndComplete(self->m_result);
	}
}

void NetCheckPSNOnlineMode::OnSigninSubPluginDone(int result, void *arg)
{
	NetCheckPSNOnlineMode *self = (NetCheckPSNOnlineMode *)arg;
	if (self->m_state == 2) {
		if (self->m_result != 2)
			self->m_result = 2;
		self->FinishImpsAndComplete(self->m_result);
		return;
	}

	self->m_state = 1;
	if (result != 0) {
		if (result == 1 || result == 5 || result == 2) {
			if (self->m_result != 2)
				self->m_result = 1;
			self->FinishImpsAndComplete(self->m_result);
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
			self->FinishImpsAndComplete(self->m_result);
			return;
		}
	}

	int signinState = 0;
	int ret = GetNpSigninState(&signinState);
	if (ret != 0) {
		if (self->m_result != 2)
			self->m_result = ret;
		self->FinishImpsAndComplete(self->m_result);
		return;
	}

	ret = NetCheckNpMgr::Instance()->InitImps();
	if (ret != 0) {
		if (self->m_result != 2)
			self->m_result = ret;
		self->FinishImpsAndComplete(self->m_result);
		return;
	}

	g_ctrl->m_needImpsCheck = true;
	if (signinState == 3) {
		g_ctrl->m_needImpsCheck = false;
		if (self->m_result != 2)
			self->m_result = 0;
		self->FinishImpsAndComplete(self->m_result);
		return;
	}

	SceUInt8 status = 0;
	if (NetCheckNpMgr::Instance()->CheckImpsStatus(&status) == 0 && status != 0) {
		g_ctrl->m_needImpsCheck = false;
		self->m_result = NetCheckNpMgr::Instance()->EnterOnlineSync();
		g_ctrl->ScheduleCallback(OnImpsSyncComplete, self);
	} else {
		GuiRequestBgOpen();
		IDParam msgId("", NC_MSG_IMPS_WAITING);
		self->m_dialogId = GuiOpenCancelWaitDialog(msgId, OnImpsWaitCancel, 0, self);
		SceCommonGuiDialog_B1BA8D9E(self->m_dialogId, OnImpsWaitDialogOpened, self);
	}
}

void NetCheckPSNOnlineMode::OnPatchChkSubPluginDone(int result, PatchChkResultData data, void *arg)
{
	NetCheckPSNOnlineMode *self = (NetCheckPSNOnlineMode *)arg;
	if (self->m_state == 2) {
		if (self->m_result != 2)
			self->m_result = 2;
		self->FinishImpsAndComplete(self->m_result);
		return;
	}

	self->m_state = 1;
	if (result != 0) {
		if (result == NC_ERR_NP_AGE_RESTRICTION) {
			if (self->m_result != 2)
				self->m_result = 1;
			self->FinishImpsAndComplete(self->m_result);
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

void NetCheckPSNOnlineMode::OnGameUpdateCacheDone(int result, GameUpdateCacheInfo info, void *arg)
{
	NetCheckPSNOnlineMode *self = (NetCheckPSNOnlineMode *)arg;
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

void NetCheckPSNOnlineMode::OnSubPluginUnloaded(int result, void *arg)
{
	(void)result;
	NetCheckPSNOnlineMode *self = (NetCheckPSNOnlineMode *)arg;
	if (self->m_subPlugin != NULL &&
	    self->m_subPlugin->UnloadAll(OnSubPluginUnloaded, self) == 1) {
		self->FinishWithResult(self->m_result);
	}
}

void NetCheckPSNOnlineMode::OnPsnRegDone(int result, void *arg)
{
	(void)result;
	NetCheckPSNOnlineMode *self = (NetCheckPSNOnlineMode *)arg;
	if (self->m_dialogId >= 0) {
		GuiCloseDialog(self->m_dialogId);
		self->m_dialogId = -1;
	}
	if (self->m_result == 1) {
		self->FinishImpsAndComplete(1);
		return;
	}
	if (self->m_state == 2) {
		if (self->m_result != 2)
			self->m_result = 2;
		self->FinishImpsAndComplete(self->m_result);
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

void NetCheckPSNOnlineMode::OnImpsEnterOnlineComplete(void *arg)
{
	NetCheckPSNOnlineMode *self = (NetCheckPSNOnlineMode *)arg;
	self->m_impsComplete = true;
	int outRes = 0;
	int ret = NetCheckNpMgr::Instance()->GetEnterOnlineResult(&outRes);
	if (ret != 0) {
		self->KillImpsWaitTimer();
		if (self->m_dialogId >= 0) {
			GuiCloseDialog(self->m_dialogId);
			self->m_dialogId = -1;
		}
		if (self->m_result != 2)
			self->m_result = ret;
		self->FinishImpsAndComplete(self->m_result);
		return;
	}

	if (outRes < 0) {
		self->KillImpsWaitTimer();
		if (self->m_dialogId >= 0) {
			GuiCloseDialog(self->m_dialogId);
			self->m_dialogId = -1;
		}
		if (outRes == NC_ERR_IMPS_CANCELED) {
			if (self->m_result != 2)
				self->m_result = 1;
			self->FinishImpsAndComplete(self->m_result);
		} else if (outRes == NC_ERR_IMPS_BUSY ||
			   outRes == NC_ERR_IMPS_NOT_INIT ||
			   outRes == NC_ERR_IMPS_TIMEOUT) {
			g_ctrl->m_needImpsCheck = false;
			NetCheckNpMgr::Instance()->TermImps();
			self->LaunchSigninSubPlugin();
		} else {
			if (self->m_result != 2)
				self->m_result = outRes;
			self->FinishImpsAndComplete(self->m_result);
		}
		return;
	}

	if (self->m_dialogId < 0) {
		if (self->m_result != 2)
			self->m_result = 1;
		self->FinishImpsAndComplete(self->m_result);
		return;
	}
	ui::Widget *root = GuiGetDialogPart(self->m_dialogId, 4);
	if (root == NULL) {
		if (self->m_dialogId >= 0) {
			GuiCloseDialog(self->m_dialogId);
			self->m_dialogId = -1;
		}
		if (self->m_result != 2)
			self->m_result = 1;
		self->FinishImpsAndComplete(self->m_result);
		return;
	}
	if (root->m_map_t_listener.find(NC_IMPS_WAIT_TIMER_ID) == root->m_map_t_listener.end()) {
		if (self->m_dialogId >= 0) {
			GuiCloseDialog(self->m_dialogId);
			self->m_dialogId = -1;
		}
		if (self->m_result != 2)
			self->m_result = 0;
		self->FinishImpsAndComplete(self->m_result);
	}
}

void NetCheckPSNOnlineMode::OnImpsMinDisplayTimer(int32_t eventId, ui::Handler *handler,
						  ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	NetCheckPSNOnlineMode *self = (NetCheckPSNOnlineMode *)userData;
	if (!self->m_impsComplete)
		return;
	if (self->m_dialogId >= 0) {
		GuiCloseDialog(self->m_dialogId);
		self->m_dialogId = -1;
	}
	if (self->m_result != 2)
		self->m_result = 0;
	self->FinishImpsAndComplete(self->m_result);
}

void NetCheckPSNOnlineMode::OnImpsSyncComplete(void *arg)
{
	NetCheckPSNOnlineMode *self = (NetCheckPSNOnlineMode *)arg;
	self->FinishImpsAndComplete(self->m_result);
}

void NetCheckPSNOnlineMode::OnStart()
{
	if (m_result != 0) {
		FinishImpsAndComplete(m_result);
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

void NetCheckPSNOnlineMode::ErrorDialogHandler::operator()(SceInt32 value, SceInt32 button)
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
