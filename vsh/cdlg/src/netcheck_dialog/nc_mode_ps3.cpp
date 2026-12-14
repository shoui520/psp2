/*
 * nc_mode_ps3.cpp: NetCheckPS3ConnectMode (0x81004CC8..0x810058C7).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <std/string.h>
#include <net.h>
#include <thread/thread.h>
#include <widget/w_button_base.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "src/livespace_db/lsdb_keys.h"
#include "nc_common.h"

using namespace paf;

#define NC_PS3_DISCOVERY_PORT 0x4B5DU /* 19293 */
#define NC_AF_INET            2
#define NC_SOCK_DGRAM         2
#define NC_SOL_SOCKET         0xFFFF
#define NC_SO_BROADCAST       0x0020

namespace nc_dlg {

static int s_ps3DiscoveryResult = -1;

struct Ps3WifiConnectProfile {
	SceUInt8 header[80];
	char ssid[36];
	SceUInt32 securityType;
	char wpaKey[68];
	SceUInt32 extraOption;
	SceUInt8 reserved[0x608 - 0xC8];
};

NetCheckPS3ConnectMode::NetCheckPS3ConnectMode()
	: NetCheckModeBase(0),
	  m_findThread(NULL),
	  m_reservedPad(0),
	  m_mutex("SceNetCheckDialogPS3Connect", 0),
	  m_done(false),
	  m_needDisconnectRetry(false),
	  m_dialogId(-1),
	  m_connState(0),
	  m_result(0),
	  m_wifiEnabled(0),
	  m_sock(0)
{
}

void NetCheckPS3ConnectMode::Start(NetCheckResultCallback *cb)
{
	NetCheckModeBase::Start(cb);
}

void NetCheckPS3ConnectMode::ShowPs3Error()
{
	int err = m_result;
	SceUInt32 titleHash = NC_MSG_PS3_ERROR_TITLE;
	if (err == NC_ERR_NETCTL_NO_PS3)
		titleHash = NC_MSG_DEFAULT_ERROR;
	if (err == NC_ERR_NET_CANCELED)
		err = 0;

	if (m_dialogId >= 0) {
		GuiCloseDialog(m_dialogId);
		m_dialogId = -1;
	}
	GuiRequestBgOpen();
	IDParam titleId("", titleHash);
	ErrorDialogHandler *handler = new ErrorDialogHandler(this);
	m_dialogId = GuiOpenErrorDialog(titleId, err, handler, 0);
}

int NetCheckPS3ConnectMode::DisconnectCurrentInet()
{
	NetCheckNetCtlCallback *cb =
		new MemberNetCtlCallback<NetCheckPS3ConnectMode>(
			this, &NetCheckPS3ConnectMode::OnDisconnectDone);
	int ret = NetCheckNetCtlMgr::Instance()->RegisterInetCallback(cb);
	if (ret == 0) {
		NetCheckNetCtlMgr::Instance()->ReleaseMode(3);
		return NetCheckNetCtlMgr::Instance()->DisconnectInet();
	}
	return ret;
}

void NetCheckPS3ConnectMode::FinishPs3(int result)
{
	if (m_findThread != NULL) {
		m_findThread->Join();
		delete m_findThread;
		m_findThread = NULL;
	}
	NetCheckNetCtlMgr::Instance()->UnregisterInetCallback();
	m_result = result;
	if (result >= 0) {
		if (g_ctrl->m_ps3Param.action == 0) {
			SceUID pid = sceKernelGetProcessId();
			SceNetInternal_0DFC23D6(pid, 1, 0);
		}
		if (m_dialogId >= 0) {
			GuiCloseDialog(m_dialogId);
			m_dialogId = -1;
		}
		FinishWithResult(m_result);
	} else if (m_needDisconnectRetry) {
		m_needDisconnectRetry = false;
		DisconnectCurrentInet();
	} else {
		ShowPs3Error();
	}
}

void NetCheckPS3ConnectMode::Cancel()
{
	m_mutex.Lock();
	if (m_done) {
		m_mutex.Unlock();
		return;
	}
	m_done = true;
	m_mutex.Unlock();
	FinishPs3(2);
}

void NetCheckPS3ConnectMode::OpenSearchingDialog()
{
	if (m_dialogId >= 0) {
		GuiCloseDialog(m_dialogId);
		m_dialogId = -1;
	}
	GuiRequestBgOpen();
	IDParam msgId("", NC_MSG_PS3_SEARCHING);
	m_dialogId = GuiOpenWaitDialog(msgId, OnSearchCancel, 0, this);
	SceCommonGuiDialog_B1BA8D9E(m_dialogId, OnSearchDialogOpened, this);
}

void NetCheckPS3ConnectMode::CheckConnectionState()
{
	int state = NetCheckNetCtlMgr::Instance()->GetConnectionState();
	m_connState = state;
	if (state == 2 || state == 1) {
		OpenSearchingDialog();
	} else if (state == 3) {
		if (m_dialogId >= 0) {
			GuiCloseDialog(m_dialogId);
			m_dialogId = -1;
		}
		GuiRequestBgOpen();
		IDParam msgId("", NC_MSG_PS3_CONNECTING);
		m_dialogId = GuiOpenYesNoDialog(msgId, OnAdhocDisconnectConfirm, this);
	} else {
		FinishPs3(state);
	}
}

void NetCheckPS3ConnectMode::OnStart()
{
	g_ctrl->m_needNetCtlCheck = true;
	if (g_ctrl->m_ps3Param.action == 1) {
		DisconnectCurrentInet();
		return;
	}
	int ret = NetCheckNetCtlMgr::Instance()->GetWifiEnable(&m_wifiEnabled);
	m_result = ret;
	if (ret != 0) {
		FinishPs3(ret);
	} else if (m_wifiEnabled != 0) {
		CheckConnectionState();
	} else {
		if (m_dialogId >= 0) {
			GuiCloseDialog(m_dialogId);
			m_dialogId = -1;
		}
		GuiRequestBgOpen();
		IDParam msgId("", NC_MSG_DISCONNECT_CONFIRM);
		m_dialogId = GuiOpenYesNoDialog(msgId, OnWifiEnableConfirm, this);
	}
}

void NetCheckPS3ConnectMode::OnWifiEnableConfirm(SceInt32 value, SceInt32 button, void *arg)
{
	(void)value;
	NetCheckPS3ConnectMode *self = (NetCheckPS3ConnectMode *)arg;
	int err = 1;
	if (button == 4) {
		err = NetCheckNetCtlMgr::Instance()->SetWifiEnable(1);
		if (err == 0) {
			self->CheckConnectionState();
			return;
		}
	}
	self->FinishPs3(err);
}

void NetCheckPS3ConnectMode::OnAdhocDisconnectConfirm(SceInt32 value, SceInt32 button, void *arg)
{
	NetCheckPS3ConnectMode *self = (NetCheckPS3ConnectMode *)arg;
	ui::Widget *btn12 = SceCommonGuiDialog_8947FC23(value, 12);
	if (btn12 != NULL)
		((ui::ButtonBase *)btn12)->Disable(false);
	ui::Widget *btn13 = SceCommonGuiDialog_8947FC23(value, 13);
	if (btn13 != NULL)
		((ui::ButtonBase *)btn13)->Disable(false);

	if (button != 4) {
		self->FinishPs3(1);
		return;
	}
	NetCheckNetCtlCallback *cb =
		new MemberNetCtlCallback<NetCheckPS3ConnectMode>(
			self, &NetCheckPS3ConnectMode::OnAdhocDisconnectEvent);
	NetCheckNetCtlMgr::Instance()->RegisterAdhocCallback(cb);
	int ret = NetCheckNetCtlMgr::Instance()->DisconnectAdhoc();
	if (ret < 0)
		self->FinishPs3(ret);
}

void NetCheckPS3ConnectMode::OnSearchCancel(SceInt32 value, SceInt32 button, void *arg)
{
	(void)value;
	(void)button;
	NetCheckPS3ConnectMode *self = (NetCheckPS3ConnectMode *)arg;
	self->m_mutex.Lock();
	if (self->m_done) {
		self->m_mutex.Unlock();
		return;
	}
	self->m_done = true;
	self->m_mutex.Unlock();
	self->FinishPs3(1);
}

int NetCheckPS3ConnectMode::StartScanPs3()
{
	NetCheckNetCtlCallback *cb =
		new MemberNetCtlCallback<NetCheckPS3ConnectMode>(
			this, &NetCheckPS3ConnectMode::OnScanEvent);
	int ret = NetCheckNetCtlMgr::Instance()->RegisterInetCallback(cb);
	if (ret >= 0) {
		const char *ssidPtr = g_ctrl->m_ps3Param.ssid;
		ret = NetCheckNetCtlMgr::Instance()->ReleaseMode(4);
		if (ret >= 0)
			ret = NetCheckNetCtlMgr::Instance()->ScanPs3AccessPoint(&ssidPtr, 1);
	}
	return ret;
}

int NetCheckPS3ConnectMode::OnSearchDialogOpened(SceInt32 id, void *arg)
{
	(void)id;
	NetCheckPS3ConnectMode *self = (NetCheckPS3ConnectMode *)arg;
	int ret = self->StartScanPs3();
	if (ret != 0)
		self->FinishPs3(ret);
	return 0;
}

int NetCheckPS3ConnectMode::ConnectToPs3Ap()
{
	NetCheckNetCtlCallback *cb =
		new MemberNetCtlCallback<NetCheckPS3ConnectMode>(
			this, &NetCheckPS3ConnectMode::OnConnectEvent);
	int ret = NetCheckNetCtlMgr::Instance()->RegisterInetCallback(cb);
	if (ret >= 0) {
		Ps3WifiConnectProfile profile;
		sceClibMemset(&profile, 0, sizeof(profile));
		sceClibStrncpy(profile.ssid, g_ctrl->m_ps3Param.ssid, 33);
		profile.securityType = 4;
		sceClibStrncpy(profile.wpaKey, g_ctrl->m_ps3Param.wpaKey, 65);
		profile.extraOption = 0;
		NetCheckNetCtlMgr::Instance()->ReleaseMode(7);
		ret = NetCheckNetCtlMgr::Instance()->ConnectPs3Profile(&profile);
	}
	return ret;
}

int NetCheckPS3ConnectMode::RunPs3Discovery()
{
	int optEnable = 1;
	int sndTimeo = 500000;
	int rcvTimeo = 1000000;
	int sock = sceNetSocket("SceNetCheckDialogPS3Connect", NC_AF_INET, NC_SOCK_DGRAM, 0);
	m_sock = sock;
	if (sock < 0)
		return NC_ERR_NO_MEMORY;

	int ret = sceNetSetsockopt(sock, NC_SOL_SOCKET, NC_SO_BROADCAST,
				   &optEnable, sizeof(optEnable));
	if (ret < 0)
		return ret;
	ret = sceNetSetsockopt(sock, 0, 10, &optEnable, sizeof(optEnable));
	if (ret < 0)
		return ret;
	ret = sceNetSetsockopt(sock, NC_SOL_SOCKET, 4101, &sndTimeo, sizeof(sndTimeo));
	if (ret < 0)
		return ret;
	ret = sceNetSetsockopt(sock, NC_SOL_SOCKET, 4102, &rcvTimeo, sizeof(rcvTimeo));
	if (ret < 0)
		return ret;

	char reqBuf[4];
	sceClibMemset(reqBuf, 0, sizeof(reqBuf));
	sceClibMemcpy_safe(reqBuf, "SRCH", 4);

	SceNetSockaddrIn bcastAddr;
	bcastAddr.sin_family = NC_AF_INET;
	bcastAddr.sin_addr.s_addr = 0xFFFFFFFFU;
	bcastAddr.sin_port = sceNetHtons(NC_PS3_DISCOVERY_PORT);

	struct Ps3RespPacket {
		char magic[4];
		SceUInt8 version;
		SceUInt8 reserved[2];
		SceUInt8 valid;
		SceUInt8 pad[2];
		SceUInt8 macAddr[6];
		char nickname[128];
		char titleId[12];
	} resp;

	SceNetSockaddrIn fromAddr;
	int attempt = 0;
	for (;;) {
		if (ret != 35) {
			ret = sceNetSendto(m_sock, reqBuf, sizeof(reqBuf), 0,
					   (const SceNetSockaddr *)&bcastAddr, sizeof(bcastAddr));
			if (ret < 0)
				return ret;
		}
		SceNetSocklen_t fromLen = sizeof(fromAddr);
		ret = sceNetRecvfrom(m_sock, &resp, sizeof(resp), 0,
				     (SceNetSockaddr *)&fromAddr, &fromLen);
		if (ret >= (int)sizeof(resp) &&
		    sceClibMemcmp(resp.magic, "RESP", 4) == 0 &&
		    resp.version <= 1 &&
		    resp.valid != 0 &&
		    sceClibMemcmp(resp.titleId, g_ctrl->m_ps3Param.titleId, 12) == 0) {
			ret = 0;
			break;
		}
		if (++attempt >= 5) {
			if (ret != 0)
				return ret;
			break;
		}
	}

	(void)sceNetNtohl(fromAddr.sin_addr.s_addr);
	g_ctrl->m_ps3Info.inaddr = fromAddr.sin_addr;
	sceClibMemcpy_safe(g_ctrl->m_ps3Info.nickname, resp.nickname,
			   sizeof(g_ctrl->m_ps3Info.nickname));
	sceClibMemcpy_safe(g_ctrl->m_ps3Info.macAddress, resp.macAddr, 6);
	(void)sceNetNtohl(fromAddr.sin_addr.s_addr);
	return ret;
}

void NetCheckPS3ConnectMode::OnDisconnectDone(int eventType, void *arg)
{
	(void)arg;
	if (eventType != 3)
		return;
	NetCheckNetCtlMgr::Instance()->UnregisterInetCallback();
	if (g_ctrl->m_ps3Param.action == 1) {
		SceUID pid = sceKernelGetProcessId();
		SceNetInternal_0DFC23D6(pid, 0, 0);
		FinishPs3(0);
	} else if (m_result != 0) {
		ShowPs3Error();
	} else {
		int ret = ConnectToPs3Ap();
		if (ret < 0)
			FinishPs3(ret);
	}
}

void NetCheckPS3ConnectMode::OnScanEvent(int eventType, void *arg)
{
	(void)arg;
	if (eventType != 4)
		return;
	NetCheckNetCtlMgr::Instance()->UnregisterInetCallback();
	int eventRes = 0;
	int ret = NetCheckNetCtlMgr::Instance()->GetInetEventResult(4, &eventRes);
	if (ret < 0) {
		FinishPs3(ret);
		return;
	}
	if (eventRes < 0) {
		FinishPs3(eventRes);
		return;
	}
	SceUInt8 scanInfo[96];
	int nextErr;
	if (NetCheckNetCtlMgr::Instance()->GetPs3ScanResult(scanInfo) != 0) {
		m_findThread = new FindPs3Thread(this);
		nextErr = NC_ERR_NO_MEMORY;
		if (m_findThread != NULL)
			nextErr = m_findThread->Start();
	} else {
		nextErr = (m_connState == 1) ? ConnectToPs3Ap() : DisconnectCurrentInet();
	}
	if (nextErr != 0)
		FinishPs3(nextErr);
}

void NetCheckPS3ConnectMode::OnConnectEvent(int eventType, void *arg)
{
	(void)arg;
	if (eventType != 2)
		return;
	NetCheckNetCtlMgr::Instance()->UnregisterInetCallback();
	int eventRes = 0;
	int ret = NetCheckNetCtlMgr::Instance()->GetInetEventResult(2, &eventRes);
	if (ret < 0) {
		FinishPs3(ret);
		return;
	}
	if (eventRes < 0) {
		FinishPs3(eventRes);
		return;
	}
	m_needDisconnectRetry = true;
	m_findThread = new FindPs3Thread(this);
	int startErr = NC_ERR_NO_MEMORY;
	if (m_findThread == NULL || (startErr = m_findThread->Start()) != 0)
		FinishPs3(startErr);
}

void NetCheckPS3ConnectMode::OnAdhocDisconnectEvent(int eventType, void *arg)
{
	(void)arg;
	if (eventType == 3) {
		NetCheckNetCtlMgr::Instance()->UnregisterAdhocCallback();
		OpenSearchingDialog();
	}
}

void NetCheckPS3ConnectMode::ErrorDialogHandler::operator()(SceInt32 value, SceInt32 button)
{
	(void)value;
	(void)button;
	if (m_owner->m_dialogId >= 0) {
		GuiCloseDialog(m_owner->m_dialogId);
		m_owner->m_dialogId = -1;
	}
	m_owner->FinishWithResult(m_owner->m_result);
}

void NetCheckPS3ConnectMode::FindPs3Thread::EntryFunction()
{
	int res = m_owner->RunPs3Discovery();
	s_ps3DiscoveryResult = res;
	m_owner->m_mutex.Lock();
	if (m_owner->m_done) {
		m_owner->m_mutex.Unlock();
		return;
	}
	m_owner->m_done = true;
	m_owner->m_mutex.Unlock();
	paf::thread::CallQueue::main_thread_callqueue.Enqueue(
		"", OnDiscoveryDoneMain, m_owner);
}

void NetCheckPS3ConnectMode::OnDiscoveryDoneMain(void *arg)
{
	NetCheckPS3ConnectMode *self = (NetCheckPS3ConnectMode *)arg;
	self->FinishPs3(s_ps3DiscoveryResult);
}

} /* namespace nc_dlg */
