/*
 * nc_mode_adhoc.cpp: NetCheckAdhocMode (0x81003D3C..0x81004B4B).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <net.h>
#include <apputil.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "src/livespace_db/lsdb_keys.h"
#include "nc_common.h"

using namespace paf;

namespace nc_dlg {

NetCheckAdhocMode::NetCheckAdhocMode()
	: NetCheckModeBase(0),
	  m_dialogId(-1),
	  m_connState(0),
	  m_result(0),
	  m_disconnecting(false),
	  m_wifiEnabled(0),
	  m_ssidBuf(NULL)
{
}

NetCheckAdhocMode::~NetCheckAdhocMode()
{
	if (m_ssidBuf != NULL) {
		delete[] m_ssidBuf;
		m_ssidBuf = NULL;
	}
}

void NetCheckAdhocMode::Start(NetCheckResultCallback *cb)
{
	int ret = NetCheckNetCtlMgr::Instance()->GetWifiEnable(&m_wifiEnabled);
	if (ret != 0)
		m_result = ret;
	NetCheckModeBase::Start(cb);
}

void NetCheckAdhocMode::ShowError(int errorCode)
{
	GuiRequestBgOpen();
	IDParam titleId("", NC_MSG_DEFAULT_ERROR);
	ErrorDialogHandler *handler = new ErrorDialogHandler(this);
	m_dialogId = GuiOpenErrorDialog(titleId, errorCode, handler, 0);
}

int NetCheckAdhocMode::FinishAdhoc(int result)
{
	m_result = result;
	if (result == 0) {
		NetCheckNetCtlMgr::Instance()->UnregisterAdhocCallback();
		NetCheckNetCtlMgr::Instance()->UnregisterInetCallback();
		g_ctrl->m_needNetCtlCheck = false;
		FinishWithResult(result);
		return 0;
	}

	if (result != 1 && result != 2) {
		ShowError(result);
		return 0;
	}

	int err = NC_ERR_ADHOC_FAILED;
	int mode = g_ctrl->m_mode;
	if (mode == SCE_NETCHECK_DIALOG_MODE_ADHOC_CONN) {
		err = NetCheckNetCtlMgr::Instance()->DisconnectAdhoc();
	} else if (mode == SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CONN ||
		   mode == SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CREATE ||
		   mode == SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_JOIN) {
		err = NetCheckNetCtlMgr::Instance()->DisconnectPspAdhoc();
	}

	if (err == 0) {
		m_disconnecting = true;
		return 1;
	}

	m_result = err;
	if (err < 0 || err == 1 || err == 2) {
		NetCheckNetCtlMgr::Instance()->AcquireMode(1);
		NetCheckNetCtlMgr::Instance()->AcquireMode(2);
		NetCheckNetCtlMgr::Instance()->AcquireMode(3);
	}
	NetCheckNetCtlMgr::Instance()->UnregisterAdhocCallback();
	NetCheckNetCtlMgr::Instance()->UnregisterInetCallback();
	g_ctrl->m_needNetCtlCheck = false;
	FinishWithResult(err);
	return 0;
}

void NetCheckAdhocMode::Cancel()
{
	FinishAdhoc(2);
}

void NetCheckAdhocMode::BeginConnect()
{
	int state = NetCheckNetCtlMgr::Instance()->GetConnectionState();
	m_connState = state;
	switch (state) {
	case 2:
		if (NetCheckNetCtlMgr::Instance()->GetWifiPowerSave() == 1) {
			GuiRequestBgOpen();
			IDParam msgId("", NC_MSG_ADHOC_WIFI_POWERSAVE);
			m_dialogId = GuiOpenYesNoDialog(msgId, OnWifiPowerSaveConfirm, this);
		} else {
			GuiRequestBgOpen();
			IDParam msgId("", NC_MSG_ADHOC_CONNECTING);
			m_dialogId = GuiOpenCancelWaitDialog(msgId, OnWaitCancel, 0, this);
			SceCommonGuiDialog_B1BA8D9E(m_dialogId, OnWaitDialogOpened, this);
		}
		break;
	case 1: {
		GuiRequestBgOpen();
		IDParam msgId("", NC_MSG_ADHOC_CONNECTING);
		m_dialogId = GuiOpenCancelWaitDialog(msgId, OnWaitCancel, 0, this);
		SceCommonGuiDialog_B1BA8D9E(m_dialogId, OnWaitDialogOpened, this);
		break;
	}
	case 3: {
		int res = -1;
		int mode = g_ctrl->m_mode;
		if (mode == SCE_NETCHECK_DIALOG_MODE_ADHOC_CONN) {
			SceUInt32 opt[5] = { 1000000U, 500000U, 5U, 30000000U, 300000000U };
			SceUInt8 outBuf[256];
			SceNetInAddr inAddr;
			sce_paf_memset(outBuf, 0, sizeof(outBuf));
			res = NetCheckNetCtlMgr::Instance()->GetAdhocInAddr(&inAddr);
			if (res == 0) {
				char commId[12];
				sce_paf_memset(commId, 0, sizeof(commId));
				sce_paf_memcpy(commId, &g_ctrl->m_npCommId, sizeof(commId));
				const char *idPtr = (sce_paf_strlen(commId) == 0) ? NULL : commId;
				res = SceNetCtl_1172C5FC(&inAddr, 0x10000100, 0x2000,
							 opt, 15, outBuf, idPtr);
			}
		} else if (mode == SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CONN ||
			   mode == SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CREATE ||
			   mode == SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_JOIN) {
			SceUInt32 opt[5] = { 1000000U, 500000U, 5U, 30000000U, 300000000U };
			SceChar8 nick[128];
			sce_paf_memset(nick, 0, sizeof(nick));
			res = sceAppUtilSystemParamGetString(3U, nick, 0x11U);
			if (res == 0)
				res = ScePspnetAdhoc_A3EC45B9(0x10000100, 0x2000, opt, 16, (const char *)nick);
		}
		FinishAdhoc(res);
		break;
	}
	default:
		FinishAdhoc(state);
		break;
	}
}

int NetCheckAdhocMode::StartAdhocConnect()
{
	int mode = g_ctrl->m_mode;
	if (mode == SCE_NETCHECK_DIALOG_MODE_ADHOC_CONN) {
		if (!IsSdkAfter249())
			return NetCheckNetCtlMgr::Instance()->ConnectDefaultAdhoc();
		SceNpCommunicationId *commId = new SceNpCommunicationId();
		sce_paf_memset(commId, 0, sizeof(*commId));
		*commId = g_ctrl->m_npCommId;
		if (m_ssidBuf != NULL) {
			delete[] m_ssidBuf;
			m_ssidBuf = NULL;
		}
		m_ssidBuf = new char[33];
		int ret = NetCheckNetCtlMgr::Instance()->BuildAdhocSsid(commId, m_ssidBuf);
		delete commId;
		if (ret == 0)
			return NetCheckNetCtlMgr::Instance()->ConnectAdhocSsid(m_ssidBuf);
		return ret;
	}

	const char *groupName = (const char *)g_ctrl->m_groupName.data;
	int ret = ValidateAdhocGroupName(groupName);
	if (ret != 0)
		return ret;
	if (m_ssidBuf != NULL) {
		delete[] m_ssidBuf;
		m_ssidBuf = NULL;
	}
	m_ssidBuf = new char[33];
	ScePspnetAdhoc_5C83C5C8(groupName);
	ret = NetCheckNetCtlMgr::Instance()->BuildPspAdhocSsid(groupName, m_ssidBuf);
	if (ret >= 0) {
		SceUInt32 timeout = (mode == SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_JOIN)
					    ? g_ctrl->m_timeoutUs
					    : 0;
		return NetCheckNetCtlMgr::Instance()->ConnectPspAdhocMode(mode, m_ssidBuf, timeout);
	}
	return ret;
}

void NetCheckAdhocMode::OnInetDisconnectEvent(int eventType, void *arg)
{
	(void)arg;
	if (eventType != 3)
		return;
	NetCheckNetCtlMgr::Instance()->UnregisterInetCallback();
	int ret = StartAdhocConnect();
	if (ret != 0) {
		GuiCloseDialog(m_dialogId);
		m_dialogId = -1;
		FinishAdhoc(ret);
	}
}

void NetCheckAdhocMode::OnAdhocNetCtlEvent(int eventType, void *arg)
{
	(void)arg;
	int eventRes = 0;
	if (eventType == 2) {
		NetCheckNetCtlMgr::Instance()->GetAdhocEventResult(2, &eventRes);
		GuiCloseDialog(m_dialogId);
		m_dialogId = -1;
		if (eventRes == 0) {
			int mode = g_ctrl->m_mode;
			if (mode == SCE_NETCHECK_DIALOG_MODE_ADHOC_CONN) {
				SceUInt32 opt[5] = { 1000000U, 500000U, 5U, 30000000U, 300000000U };
				SceUInt8 outBuf[256];
				SceNetInAddr inAddr;
				sce_paf_memset(outBuf, 0, sizeof(outBuf));
				int ret = NetCheckNetCtlMgr::Instance()->GetAdhocInAddr(&inAddr);
				if (ret == 0) {
					char commId[12];
					sce_paf_memset(commId, 0, sizeof(commId));
					sce_paf_memcpy(commId, &g_ctrl->m_npCommId, sizeof(commId));
					const char *idPtr = (sce_paf_strlen(commId) == 0) ? NULL : commId;
					ret = SceNetCtl_1172C5FC(&inAddr, 0x10000100, 0x2000,
								 opt, 15, outBuf, idPtr);
				}
				eventRes = ret;
			} else if (mode == SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CONN ||
				   mode == SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CREATE ||
				   mode == SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_JOIN) {
				SceUInt32 opt[5] = { 1000000U, 500000U, 5U, 30000000U, 300000000U };
				SceChar8 nick[128];
				sce_paf_memset(nick, 0, sizeof(nick));
				int ret = sceAppUtilSystemParamGetString(3U, nick, 0x11U);
				if (ret == 0)
					ret = ScePspnetAdhoc_A3EC45B9(0x10000100, 0x2000, opt, 16, (const char *)nick);
				eventRes = ret;
			}
			FinishAdhoc(eventRes);
			return;
		}
		if (eventRes != NC_ERR_NETCTL_NO_WIFI) {
			FinishAdhoc(eventRes);
			return;
		}
		int finalRes = m_result;
		if (finalRes < 0 || finalRes == 1 || finalRes == 2) {
			NetCheckNetCtlMgr::Instance()->AcquireMode(1);
			NetCheckNetCtlMgr::Instance()->AcquireMode(2);
			NetCheckNetCtlMgr::Instance()->AcquireMode(3);
		}
		NetCheckNetCtlMgr::Instance()->UnregisterAdhocCallback();
		NetCheckNetCtlMgr::Instance()->UnregisterInetCallback();
		g_ctrl->m_needNetCtlCheck = false;
		FinishWithResult(finalRes);
	} else if (eventType == 3 && m_disconnecting) {
		int finalRes = m_result;
		if (finalRes < 0 || finalRes == 1 || finalRes == 2) {
			NetCheckNetCtlMgr::Instance()->AcquireMode(1);
			NetCheckNetCtlMgr::Instance()->AcquireMode(2);
			NetCheckNetCtlMgr::Instance()->AcquireMode(3);
		}
		NetCheckNetCtlMgr::Instance()->UnregisterAdhocCallback();
		NetCheckNetCtlMgr::Instance()->UnregisterInetCallback();
		g_ctrl->m_needNetCtlCheck = false;
		FinishWithResult(finalRes);
	}
}

int NetCheckAdhocMode::OnWaitDialogOpened(SceInt32 id, void *arg)
{
	(void)id;
	NetCheckAdhocMode *self = (NetCheckAdhocMode *)arg;
	int ret;
	if (self->m_connState == 1) {
		ret = self->StartAdhocConnect();
	} else {
		NetCheckNetCtlCallback *cb =
			new MemberNetCtlCallback<NetCheckAdhocMode>(
				self, &NetCheckAdhocMode::OnInetDisconnectEvent);
		ret = NetCheckNetCtlMgr::Instance()->RegisterInetCallback(cb);
		if (ret == 0)
			ret = NetCheckNetCtlMgr::Instance()->DisconnectInet();
	}
	if (ret != 0) {
		GuiCloseDialog(self->m_dialogId);
		self->m_dialogId = -1;
		self->FinishAdhoc(ret);
	}
	return 0;
}

void NetCheckAdhocMode::OnWifiEnableConfirm(SceInt32 value, SceInt32 button, void *arg)
{
	(void)value;
	NetCheckAdhocMode *self = (NetCheckAdhocMode *)arg;
	GuiCloseDialog(self->m_dialogId);
	self->m_dialogId = -1;
	if (button != 4) {
		self->FinishAdhoc(1);
		return;
	}
	NetCheckNetCtlMgr::Instance()->SetWifiEnable(1);
	self->BeginConnect();
}

void NetCheckAdhocMode::OnWifiPowerSaveConfirm(SceInt32 value, SceInt32 button, void *arg)
{
	(void)value;
	NetCheckAdhocMode *self = (NetCheckAdhocMode *)arg;
	GuiCloseDialog(self->m_dialogId);
	self->m_dialogId = -1;
	if (button == 4) {
		GuiRequestBgOpen();
		IDParam msgId("", NC_MSG_ADHOC_CONNECTING);
		self->m_dialogId = GuiOpenCancelWaitDialog(msgId, OnWaitCancel, 0, self);
		SceCommonGuiDialog_B1BA8D9E(self->m_dialogId, OnWaitDialogOpened, self);
	} else {
		self->FinishAdhoc(1);
	}
}

void NetCheckAdhocMode::OnWaitCancel(SceInt32 value, SceInt32 button, void *arg)
{
	(void)value;
	(void)button;
	NetCheckAdhocMode *self = (NetCheckAdhocMode *)arg;
	self->FinishAdhoc(1);
}

void NetCheckAdhocMode::OnStart()
{
	if (m_result != 0) {
		FinishAdhoc(m_result);
		return;
	}
	NetCheckNetCtlCallback *cb =
		new MemberNetCtlCallback<NetCheckAdhocMode>(
			this, &NetCheckAdhocMode::OnAdhocNetCtlEvent);
	int ret = NetCheckNetCtlMgr::Instance()->RegisterAdhocCallback(cb);
	m_result = ret;
	if (ret != 0) {
		FinishAdhoc(ret);
		return;
	}
	g_ctrl->m_needNetCtlCheck = true;
	if (m_wifiEnabled != 0) {
		BeginConnect();
	} else {
		GuiRequestBgOpen();
		IDParam msgId("", NC_MSG_DISCONNECT_CONFIRM);
		m_dialogId = GuiOpenYesNoDialog(msgId, OnWifiEnableConfirm, this);
	}
}

void NetCheckAdhocMode::ErrorDialogHandler::operator()(SceInt32 value, SceInt32 button)
{
	(void)value;
	(void)button;
	GuiCloseDialog(m_owner->m_dialogId);
	m_owner->m_dialogId = -1;

	int err = NC_ERR_ADHOC_FAILED;
	int mode = g_ctrl->m_mode;
	if (mode == SCE_NETCHECK_DIALOG_MODE_ADHOC_CONN) {
		err = NetCheckNetCtlMgr::Instance()->DisconnectAdhoc();
	} else if (mode == SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CONN ||
		   mode == SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CREATE ||
		   mode == SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_JOIN) {
		err = NetCheckNetCtlMgr::Instance()->DisconnectPspAdhoc();
	}
	if (err == 0) {
		m_owner->m_disconnecting = true;
		return;
	}
	if (err < 0 || err == 1 || err == 2) {
		NetCheckNetCtlMgr::Instance()->AcquireMode(1);
		NetCheckNetCtlMgr::Instance()->AcquireMode(2);
		NetCheckNetCtlMgr::Instance()->AcquireMode(3);
	}
	NetCheckNetCtlMgr::Instance()->UnregisterAdhocCallback();
	NetCheckNetCtlMgr::Instance()->UnregisterInetCallback();
	g_ctrl->m_needNetCtlCheck = false;
	m_owner->FinishWithResult(err);
}

} /* namespace nc_dlg */
