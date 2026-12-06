/*
 * nc_mode_handlers.cpp: NetCheckNetCtlMgr, NetCheckNpMgr, NetCheckModeRunner,
 * NetCheckModeBase, NetCheckErrorMode, NetCheckAdhocMode,
 * NetCheckPS3ConnectMode, NetCheckPSNMode, NetCheckPSNOnlineMode,
 * NetCheckPsnRegHelper, and NetCheckSubPluginLauncher
 * (0x810033AC..0x810097DF).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <std/string.h>
#include <std/stdio.h>
#include <net.h>
#include <libhttp.h>
#include <libssl.h>
#include <apputil.h>
#include <appmgr.h>
#include <plugin.h>
#include <thread/thread.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include <patch_chk_plugin.h>
#include "nc_common.h"

using namespace paf;

/* NetCtl/Adhoc/PS3/PSN resource IDs */
#define NC_MSG_DEFAULT_ERROR        0xC51AA4A4U
#define NC_MSG_ADHOC_WIFI_POWERSAVE 0x4F1234E4U
#define NC_MSG_ADHOC_CONNECTING     0x4C07677EU
#define NC_MSG_DISCONNECT_CONFIRM   0xDB05B3A9U
#define NC_MSG_PS3_ERROR_TITLE      0xA1EB3F2FU
#define NC_MSG_PS3_SEARCHING        0xB9650C36U
#define NC_MSG_PS3_CONNECTING       0xC42F213AU
#define NC_MSG_PSN_SIGNIN_PROMPT    0xA1C23453U
#define NC_BTN_CANCEL               0xADCD9ADFU
#define NC_BTN_SIGNIN               0x27B537BDU
#define NC_MSG_PSN_UPDATE_REQUIRED  0xC5C27BF9U
#define NC_MSG_IMPS_WAITING         0xCE443D25U
#define NC_MSG_SUBPLUGIN_WAIT       0x632B6733U

/* PS3 search UDP discovery constants */
#define NC_PS3_DISCOVERY_PORT       0x4B5DU /* 19293 */
#define NC_HTTP_MIN_FREE_BYTES      0x9000U
#define NC_SSL_MIN_FREE_BYTES       0x18000U

/* Net socket constants */
#define NC_AF_INET                  2
#define NC_SOCK_DGRAM               2
#define NC_SOL_SOCKET               0xFFFF
#define NC_SO_BROADCAST             0x0020
#define NC_SO_REUSEADDR             0x0004
#define NC_EPOLL_CTL_ADD            1
#define NC_EPOLLIN                  1

namespace nc_dlg {

/* Wrappers from nc_imps_nchk.cpp */
extern void JobMgrCancelAll();
extern void EnqueueWaitNpInitJob(NetCheckResultCallback *cb);
extern int NetCtlInitWrapper();
extern int NetCtlTermWrapper();
extern int NetCtlRegisterCallbackWrapper(void *cb, void *arg, int *cid);
extern int NetCtlUnregisterCallbackWrapper(int cid);
extern int NetCtlBindProcess(int flag);
extern int NetCtlAcquireMode(int mode);
extern int NetCtlReleaseMode(int mode);
extern int NetCtlConnectDefaultAdhoc();
extern int NetCtlConnectAdhocSsid(const void *ssid);
extern int NetCtlGetIfType(void *outVal);
extern int NetCtlGetLinkState(void *outVal);
extern int NetCtlGetInetState(void *outVal);
extern int NetCtlGetAdhocState(void *outVal);
extern int NetCtlAdhocDisconnectWrapper();
extern int NetCtlConnectInet();
extern int NetCtlDisconnectInet(int flag);
extern int NetCtlConnectPs3();
extern int NetCtlGetPs3State(void *outVal);
extern int NetCtlGetAdhocSsid(void *outVal);
extern int NetCtlAdhocGetInAddrWrapper(void *inAddr);
extern int NetCtlConnectPspAdhoc(int mode, int ssid);
extern int NetCtlJoinPspAdhoc(int ssid);
extern int PspnetAdhocBuildSsid(int groupName, void *dst, SceSize len);
extern int NetCtlBuildAdhocSsid(int commId, void *dst, SceSize len);
extern int NetCtlGetWifiPowerSave(void *outVal);
extern int ImpsGetEnterOnlineResultOut(int *outResult);

/* =========================================================================
 * CommonGuiDialogHandler helper for mode error dialogs
 * ========================================================================= */

template <typename T>
class ModeErrorDialogHandler : public CommonGuiDialogHandler {
public:
	typedef void (T::*Method)(int, int);
	ModeErrorDialogHandler(T *obj, Method method)
		: m_obj(obj), m_method(method) {}
	virtual ~ModeErrorDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		if (m_obj != NULL && m_method != NULL)
			(m_obj->*m_method)(value, button);
	}
private:
	T *m_obj;
	Method m_method;
};

/* =========================================================================
 * NetCheckNetCtlMgr (dword_81056054, 0x810036FC..0x81003C0D)
 * ========================================================================= */

class NetCheckNetCtlMgr {
public:
	NetCheckNetCtlMgr()
		: m_cbId(-1),
		  m_inited(false),
		  m_callback(NULL)
	{
	}

	virtual ~NetCheckNetCtlMgr()
	{
		UnregisterCallback();
		Term();
	}

	int Init()
	{
		if (m_inited)
			return 0;
		int ret = NetCtlInitWrapper();
		if (ret == 0) {
			m_inited = true;
			NetCtlBindProcess(1);
		}
		return ret;
	}

	void Term()
	{
		if (m_inited) {
			NetCtlDisconnectInet(0);
			NetCtlTermWrapper();
			m_inited = false;
		}
	}

	int RegisterCallback(NetCheckResultCallback *cb)
	{
		UnregisterCallback();
		m_callback = cb;
		int cid = -1;
		int ret = NetCtlRegisterCallbackWrapper((void *)OnNetCtlEvent, this, &cid);
		if (ret == 0) {
			m_cbId = cid;
			if (g_ctrl != NULL)
				g_ctrl->m_needNetCtlCheck = true;
		} else {
			delete m_callback;
			m_callback = NULL;
		}
		return ret;
	}

	void UnregisterCallback()
	{
		if (m_cbId >= 0) {
			NetCtlUnregisterCallbackWrapper(m_cbId);
			m_cbId = -1;
		}
		if (m_callback != NULL) {
			delete m_callback;
			m_callback = NULL;
		}
		if (g_ctrl != NULL)
			g_ctrl->m_needNetCtlCheck = false;
	}

	int GetConnectionState()
	{
		int ifType = 0;
		int ret = NetCtlGetIfType(&ifType);
		if (ret < 0)
			return ret;
		int linkState = 0;
		ret = NetCtlGetLinkState(&linkState);
		if (ret < 0)
			return ret;
		if (linkState == 0)
			return 1;
		int inetState = 0;
		ret = NetCtlGetInetState(&inetState);
		if (ret < 0)
			return ret;
		return (inetState == 3) ? 3 : 2;
	}

	int IsWifiPowerSaveEnabled()
	{
		int val = 0;
		if (NetCtlGetWifiPowerSave(&val) == 0)
			return (val != 0) ? 1 : 0;
		return 0;
	}

	int AcquireMode(int mode) { return NetCtlAcquireMode(mode); }
	int ReleaseMode(int mode) { return NetCtlReleaseMode(mode); }
	int ConnectDefaultAdhoc() { return NetCtlConnectDefaultAdhoc(); }
	int ConnectAdhocSsid(const void *ssid) { return NetCtlConnectAdhocSsid(ssid); }
	int DisconnectAdhoc() { return NetCtlAdhocDisconnectWrapper(); }
	int GetAdhocState(int *outState) { return NetCtlGetAdhocState(outState); }
	int GetAdhocSsid(void *outSsid) { return NetCtlGetAdhocSsid(outSsid); }
	int ConnectInet() { return NetCtlConnectInet(); }
	int DisconnectInet(int flag) { return NetCtlDisconnectInet(flag); }
	int ConnectPs3() { return NetCtlConnectPs3(); }
	int GetPs3State(int *outState) { return NetCtlGetPs3State(outState); }
	int BindProcess(int flag) { return NetCtlBindProcess(flag); }

	int ConnectPspAdhoc(int mode, const char *ssid, SceUInt32 timeout)
	{
		(void)timeout;
		if (mode == SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CREATE)
			return NetCtlConnectPspAdhoc(1, (int)(uintptr_t)ssid);
		if (mode == SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_JOIN)
			return NetCtlJoinPspAdhoc((int)(uintptr_t)ssid);
		return NetCtlConnectPspAdhoc(0, (int)(uintptr_t)ssid);
	}

	int BuildAdhocSsidFromCommId(const void *commId, void *outSsid)
	{
		return NetCtlBuildAdhocSsid((int)(uintptr_t)commId, outSsid, 33);
	}

	int BuildAdhocSsidFromGroup(const void *groupName, void *outSsid)
	{
		return PspnetAdhocBuildSsid((int)(uintptr_t)groupName, outSsid, 33);
	}

private:
	static void OnNetCtlEvent(int eventType, void *arg)
	{
		NetCheckNetCtlMgr *self = (NetCheckNetCtlMgr *)arg;
		if (self != NULL && self->m_callback != NULL) {
			NetCheckResultCallback *cb = self->m_callback;
			self->m_callback = NULL;
			cb->OnResult(eventType);
			delete cb;
		}
	}

	int m_cbId;
	bool m_inited;
	NetCheckResultCallback *m_callback;
};

static NetCheckNetCtlMgr *s_netCtlMgr = NULL;

void NetCtlMgrCreate()
{
	if (s_netCtlMgr == NULL)
		s_netCtlMgr = new NetCheckNetCtlMgr();
}

void NetCtlMgrInit()
{
	if (s_netCtlMgr != NULL)
		s_netCtlMgr->Init();
}

void NetCtlMgrDestroy()
{
	if (s_netCtlMgr != NULL) {
		delete s_netCtlMgr;
		s_netCtlMgr = NULL;
	}
}

/* =========================================================================
 * NetCheckNpMgr (dword_81056058, 0x81003C0E..0x81003D3B)
 * ========================================================================= */

struct PoolStatsHeader {
	SceUInt32 poolSize;
	SceUInt32 maxInuseSize;
	SceUInt32 currentInuseSize;
	SceUInt32 reserved;
};

class NetCheckNpMgr {
public:
	NetCheckNpMgr() {}
	virtual ~NetCheckNpMgr() {}

	int CheckHttpSslMemoryPools()
	{
		SceHttpMemoryPoolStats httpStats;
		SceSslMemoryPoolStats sslStats;
		sce_paf_memset(&httpStats, 0, sizeof(httpStats));
		sce_paf_memset(&sslStats, 0, sizeof(sslStats));

		if (sceHttpGetMemoryPoolStats(&httpStats) == 0) {
			SceUInt32 freeBytes = httpStats.poolSize - httpStats.currentInuseSize;
			if (freeBytes < NC_HTTP_MIN_FREE_BYTES)
				return NC_ERR_HTTP_MEM_SHORTAGE;
		}
		if (sceSslGetMemoryPoolStats(&sslStats) == 0) {
			SceUInt32 freeBytes = sslStats.poolSize - sslStats.currentInuseSize;
			if (freeBytes < NC_SSL_MIN_FREE_BYTES)
				return NC_ERR_SSL_MEM_SHORTAGE;
		}
		return 0;
	}

	int CheckAgeRestriction()
	{
		if (g_ctrl == NULL || !g_ctrl->m_useAgeRestriction)
			return 0;

		int restricted = 0;
		int userAge = 0;
		if (sceNpManagerGetContentRatingFlag(&restricted, &userAge) != 0)
			return 0;
		if (restricted == 0)
			return 0;

		int requiredAge = g_ctrl->m_defaultAgeRestriction;
		if (g_ctrl->m_ageRestriction != NULL && g_ctrl->m_ageRestrictionCount > 0) {
			char region[4];
			int lang = 0;
			sce_paf_memset(region, 0, sizeof(region));
			if (sceNpManagerGetAccountRegion(region, &lang) == 0) {
				for (SceInt32 i = 0; i < g_ctrl->m_ageRestrictionCount; ++i) {
					const char *cc = g_ctrl->m_ageRestriction[i].countryCode;
					if ((cc[0] | 0x20) == (region[0] | 0x20) &&
					    (cc[1] | 0x20) == (region[1] | 0x20)) {
						requiredAge = g_ctrl->m_ageRestriction[i].age;
						break;
					}
				}
			}
		}

		if (requiredAge >= 0 && userAge < requiredAge)
			return NC_ERR_NP_AGE_RESTRICTION;
		return 0;
	}
};

static NetCheckNpMgr *s_npMgr = NULL;

void NpMgrCreate()
{
	if (s_npMgr == NULL)
		s_npMgr = new NetCheckNpMgr();
}

void NpMgrDestroy()
{
	if (s_npMgr != NULL) {
		delete s_npMgr;
		s_npMgr = NULL;
	}
}

/* =========================================================================
 * NetCheckModeBase (0x810088FC..0x8100899F)
 * ========================================================================= */

class NetCheckModeBase {
public:
	NetCheckModeBase()
		: m_finishCb(NULL),
		  m_aborted(false)
	{
	}

	virtual ~NetCheckModeBase()
	{
		if (m_finishCb != NULL) {
			delete m_finishCb;
			m_finishCb = NULL;
		}
	}

	virtual int Start(NetCheckResultCallback *cb)
	{
		m_finishCb = cb;
		return 0;
	}

	virtual void Abort()
	{
		m_aborted = true;
	}

	virtual void Stop()
	{
		m_aborted = true;
	}

	virtual void NotifyFinish(int result)
	{
		NetCheckResultCallback *cb = m_finishCb;
		if (cb != NULL) {
			m_finishCb = NULL;
			cb->OnResult(result);
			delete cb;
		}
	}

protected:
	NetCheckResultCallback *m_finishCb;
	bool m_aborted;
};

/* =========================================================================
 * NetCheckErrorMode (0x81004B4C..0x81004C55)
 * ========================================================================= */

class NetCheckErrorMode : public NetCheckModeBase {
public:
	NetCheckErrorMode()
		: m_dialogId(-1)
	{
	}

	virtual ~NetCheckErrorMode()
	{
		if (m_dialogId >= 0) {
			GuiCloseDialog(m_dialogId);
			m_dialogId = -1;
		}
	}

	virtual int Start(NetCheckResultCallback *cb)
	{
		NetCheckModeBase::Start(cb);
		GuiRequestBgOpen();
		IDParam titleId("", NC_MSG_DEFAULT_ERROR);
		ModeErrorDialogHandler<NetCheckErrorMode> *handler =
			new ModeErrorDialogHandler<NetCheckErrorMode>(
				this, &NetCheckErrorMode::OnErrorClosed);
		m_dialogId = GuiOpenErrorDialog(titleId, NC_ERR_PARAM, handler, 0);
		return 0;
	}

	virtual void Abort()
	{
		NetCheckModeBase::Abort();
		if (m_dialogId >= 0) {
			GuiCloseDialog(m_dialogId);
			m_dialogId = -1;
		}
		NotifyFinish(SCE_COMMON_DIALOG_RESULT_ABORTED);
	}

private:
	void OnErrorClosed(int value, int button)
	{
		(void)value;
		(void)button;
		if (m_dialogId >= 0) {
			GuiCloseDialog(m_dialogId);
			m_dialogId = -1;
		}
		NotifyFinish(NC_ERR_PARAM);
	}

	int m_dialogId;
};

/* =========================================================================
 * NetCheckAdhocMode (0x81003D3C..0x81004AD9)
 * ========================================================================= */

class NetCheckAdhocMode : public NetCheckModeBase {
public:
	NetCheckAdhocMode()
		: m_dialogId(-1),
		  m_state(0),
		  m_result(0),
		  m_connected(false),
		  m_ssidBuf(NULL)
	{
	}

	virtual ~NetCheckAdhocMode()
	{
		Cleanup();
	}

	virtual int Start(NetCheckResultCallback *cb)
	{
		NetCheckModeBase::Start(cb);
		BeginConnect();
		return 0;
	}

	virtual void Abort()
	{
		NetCheckModeBase::Abort();
		FinishAdhoc(SCE_COMMON_DIALOG_RESULT_ABORTED);
	}

	virtual void Stop()
	{
		NetCheckModeBase::Stop();
		Cleanup();
	}

private:
	void Cleanup()
	{
		if (m_dialogId >= 0) {
			GuiCloseDialog(m_dialogId);
			m_dialogId = -1;
		}
		if (s_netCtlMgr != NULL)
			s_netCtlMgr->UnregisterCallback();
		if (m_ssidBuf != NULL) {
			delete[] m_ssidBuf;
			m_ssidBuf = NULL;
		}
	}

	void ShowError(int errorCode)
	{
		GuiRequestBgOpen();
		IDParam titleId("", NC_MSG_DEFAULT_ERROR);
		ModeErrorDialogHandler<NetCheckAdhocMode> *handler =
			new ModeErrorDialogHandler<NetCheckAdhocMode>(
				this, &NetCheckAdhocMode::OnErrorClosed);
		m_dialogId = GuiOpenErrorDialog(titleId, errorCode, handler, 0);
	}

	void OnErrorClosed(int value, int button)
	{
		(void)value;
		(void)button;
		if (m_dialogId >= 0) {
			GuiCloseDialog(m_dialogId);
			m_dialogId = -1;
		}
		if (s_netCtlMgr != NULL) {
			s_netCtlMgr->UnregisterCallback();
			s_netCtlMgr->Term();
		}
		if (g_ctrl != NULL)
			g_ctrl->m_needNetCtlCheck = false;
		NotifyFinish(m_result);
	}

	int FinishAdhoc(int result)
	{
		m_result = result;
		if (result == 0) {
			if (s_netCtlMgr != NULL) {
				s_netCtlMgr->UnregisterCallback();
				s_netCtlMgr->Term();
			}
			if (g_ctrl != NULL)
				g_ctrl->m_needNetCtlCheck = false;
			NotifyFinish(result);
			return 0;
		}
		if (result != 1 && result != 2) {
			ShowError(result);
			return result;
		}

		int err = NC_ERR_ADHOC_FAILED;
		int mode = (g_ctrl != NULL) ? g_ctrl->m_mode : 0;
		if (mode == SCE_NETCHECK_DIALOG_MODE_ADHOC_CONN) {
			err = s_netCtlMgr->DisconnectAdhoc();
		} else if (mode == SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CONN ||
			   mode == SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CREATE ||
			   mode == SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_JOIN) {
			err = s_netCtlMgr->DisconnectAdhoc();
		}

		if (err == 0) {
			m_connected = true;
			return 1;
		}

		m_result = err;
		if (err < 0 || err == 1 || err == 2) {
			s_netCtlMgr->ReleaseMode(1);
			s_netCtlMgr->ReleaseMode(2);
			s_netCtlMgr->ReleaseMode(3);
		}
		if (s_netCtlMgr != NULL) {
			s_netCtlMgr->UnregisterCallback();
			s_netCtlMgr->Term();
		}
		if (g_ctrl != NULL)
			g_ctrl->m_needNetCtlCheck = false;
		NotifyFinish(err);
		return err;
	}

	int StartAdhocConnect()
	{
		int mode = g_ctrl->m_mode;
		if (mode == SCE_NETCHECK_DIALOG_MODE_ADHOC_CONN) {
			if (IsSdkAfter249()) {
				char commId[12];
				sce_paf_memcpy(commId, &g_ctrl->m_npCommId, sizeof(commId));
				delete[] m_ssidBuf;
				m_ssidBuf = new char[33];
				int ret = s_netCtlMgr->BuildAdhocSsidFromCommId(commId, m_ssidBuf);
				if (ret == 0)
					return s_netCtlMgr->ConnectAdhocSsid(m_ssidBuf);
				return ret;
			}
			return s_netCtlMgr->ConnectDefaultAdhoc();
		}

		const char *groupName = (const char *)g_ctrl->m_groupName.data;
		int ret = ValidateAdhocGroupName(groupName);
		if (ret != 0)
			return ret;

		delete[] m_ssidBuf;
		m_ssidBuf = new char[33];
		ScePspnetAdhoc_5C83C5C8(groupName);
		ret = s_netCtlMgr->BuildAdhocSsidFromGroup(groupName, m_ssidBuf);
		if (ret >= 0) {
			SceUInt32 timeout = (mode == SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_JOIN)
						    ? g_ctrl->m_timeoutUs
						    : 0;
			return s_netCtlMgr->ConnectPspAdhoc(mode, m_ssidBuf, timeout);
		}
		return ret;
	}

	int RunAdhocInit()
	{
		int mode = g_ctrl->m_mode;
		SceUInt32 opt[5] = { 1000000U, 500000U, 5U, 30000000U, 300000000U };
		if (mode == SCE_NETCHECK_DIALOG_MODE_ADHOC_CONN) {
			SceNetInAddr inAddr;
			SceUInt8 outBuf[256];
			sce_paf_memset(outBuf, 0, sizeof(outBuf));
			int ret = NetCtlAdhocGetInAddrWrapper(&inAddr);
			if (ret == 0) {
				char commId[12];
				sce_paf_memcpy(commId, &g_ctrl->m_npCommId, sizeof(commId));
				const char *idPtr = (sce_paf_strlen(commId) == 0) ? NULL : commId;
				ret = SceNetCtl_1172C5FC(&inAddr, 0x10000100, 0x2000,
							 opt, 15, outBuf, idPtr);
			}
			return ret;
		}
		if (mode == SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CONN ||
		    mode == SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CREATE ||
		    mode == SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_JOIN) {
			char nick[128];
			sce_paf_memset(nick, 0, sizeof(nick));
			int ret = sceAppUtilSystemParamGetString(3U, (SceChar8 *)nick, 0x11U);
			if (ret == 0)
				ret = ScePspnetAdhoc_A3EC45B9(0x10000100, 0x2000, opt, 16, nick);
			return ret;
		}
		return -1;
	}

	void OnConnectEvent(int eventType)
	{
		if (m_dialogId >= 0) {
			GuiCloseDialog(m_dialogId);
			m_dialogId = -1;
		}
		if (eventType == NC_ERR_NETCTL_NO_WIFI) {
			IDParam msgId("", NC_MSG_DISCONNECT_CONFIRM);
			m_dialogId = GuiOpenYesNoDialog(msgId, OnDisconnectConfirm, this);
			return;
		}
		int ret = (eventType == 0) ? RunAdhocInit() : eventType;
		FinishAdhoc(ret);
	}

	void BeginConnect()
	{
		int adhocState = 0;
		s_netCtlMgr->GetAdhocState(&adhocState);
		m_state = s_netCtlMgr->GetConnectionState();
		if (m_state == 2) {
			if (s_netCtlMgr->IsWifiPowerSaveEnabled() == 1) {
				GuiRequestBgOpen();
				IDParam msgId("", NC_MSG_ADHOC_WIFI_POWERSAVE);
				m_dialogId = GuiOpenOkDialog(msgId, OnWifiPowerSaveOk, this);
				return;
			}
			GuiRequestBgOpen();
			IDParam msgId("", NC_MSG_ADHOC_CONNECTING);
			m_dialogId = GuiOpenWaitDialog(msgId, OnWaitCancel, 0, this);
			SceCommonGuiDialog_B1BA8D9E(m_dialogId, OnWaitDialogOpened, this);
		} else if (m_state == 1) {
			GuiRequestBgOpen();
			IDParam msgId("", NC_MSG_ADHOC_CONNECTING);
			m_dialogId = GuiOpenWaitDialog(msgId, OnWaitCancel, 0, this);
			SceCommonGuiDialog_B1BA8D9E(m_dialogId, OnWaitDialogOpened, this);
		} else if (m_state == 3) {
			int ret = RunAdhocInit();
			FinishAdhoc(ret);
		} else {
			FinishAdhoc(m_state);
		}
	}

	static int OnWaitDialogOpened(SceInt32 id, void *arg)
	{
		(void)id;
		NetCheckAdhocMode *self = (NetCheckAdhocMode *)arg;
		if (self == NULL)
			return 0;
		NetCheckResultCallback *cb =
			new MemberResultCallback<NetCheckAdhocMode>(
				self, &NetCheckAdhocMode::OnConnectEvent);
		s_netCtlMgr->RegisterCallback(cb);
		int ret = self->StartAdhocConnect();
		if (ret < 0)
			self->OnConnectEvent(ret);
		return 0;
	}

	static void OnWifiPowerSaveOk(SceInt32 value, SceInt32 button, void *arg)
	{
		(void)value;
		(void)button;
		NetCheckAdhocMode *self = (NetCheckAdhocMode *)arg;
		if (self == NULL)
			return;
		if (self->m_dialogId >= 0) {
			GuiCloseDialog(self->m_dialogId);
			self->m_dialogId = -1;
		}
		IDParam msgId("", NC_MSG_ADHOC_CONNECTING);
		self->m_dialogId = GuiOpenWaitDialog(msgId, OnWaitCancel, 0, self);
		SceCommonGuiDialog_B1BA8D9E(self->m_dialogId, OnWaitDialogOpened, self);
	}

	static void OnWaitCancel(SceInt32 value, SceInt32 button, void *arg)
	{
		(void)value;
		(void)button;
		NetCheckAdhocMode *self = (NetCheckAdhocMode *)arg;
		if (self != NULL)
			self->FinishAdhoc(2);
	}

	static void OnDisconnectConfirm(SceInt32 value, SceInt32 button, void *arg)
	{
		(void)value;
		NetCheckAdhocMode *self = (NetCheckAdhocMode *)arg;
		if (self == NULL)
			return;
		if (self->m_dialogId >= 0) {
			GuiCloseDialog(self->m_dialogId);
			self->m_dialogId = -1;
		}
		if (button == 1) {
			IDParam msgId("", NC_MSG_ADHOC_CONNECTING);
			self->m_dialogId = GuiOpenWaitDialog(msgId, OnWaitCancel, 0, self);
			SceCommonGuiDialog_B1BA8D9E(self->m_dialogId, OnWaitDialogOpened, self);
		} else {
			self->FinishAdhoc(2);
		}
	}

	int m_dialogId;
	int m_state;
	int m_result;
	bool m_connected;
	char *m_ssidBuf;
};

/* =========================================================================
 * NetCheckPS3ConnectMode (0x81004CC8..0x81005855)
 * ========================================================================= */

class NetCheckPS3ConnectMode : public NetCheckModeBase {
public:
	NetCheckPS3ConnectMode()
		: m_findThread(NULL),
		  m_mutex("SceNetCheckDialogPS3Connect", 0),
		  m_cancelRequested(false),
		  m_retryFlag(false),
		  m_dialogId(-1),
		  m_connState(0),
		  m_result(0),
		  m_sock(-1),
		  m_epoll(-1)
	{
	}

	virtual ~NetCheckPS3ConnectMode()
	{
		StopFindThread();
		if (m_dialogId >= 0) {
			GuiCloseDialog(m_dialogId);
			m_dialogId = -1;
		}
	}

	virtual int Start(NetCheckResultCallback *cb)
	{
		NetCheckModeBase::Start(cb);
		BeginPs3Flow();
		return 0;
	}

	virtual void Abort()
	{
		NetCheckModeBase::Abort();
		RequestCancel();
	}

	virtual void Stop()
	{
		NetCheckModeBase::Stop();
		RequestCancel();
	}

private:
	class FindPs3Thread : public paf::thread::Thread {
	public:
		explicit FindPs3Thread(NetCheckPS3ConnectMode *owner)
			: paf::thread::Thread(0x10000100, 0x4000, "SceNetCheckDialogFindPS3", NULL),
			  m_owner(owner)
		{
		}
		virtual ~FindPs3Thread() {}
		virtual void EntryFunction()
		{
			if (m_owner != NULL) {
				int res = m_owner->RunPs3Discovery();
				m_owner->m_result = res;
				m_owner->m_mutex.Lock();
				if (m_owner->m_cancelRequested) {
					m_owner->m_mutex.Unlock();
					return;
				}
				m_owner->m_cancelRequested = true;
				m_owner->m_mutex.Unlock();
				paf::thread::CallQueue::main_thread_callqueue.Enqueue(
					"", OnDiscoveryDoneMain, m_owner);
			}
		}
	private:
		NetCheckPS3ConnectMode *m_owner;
	};

	static void OnDiscoveryDoneMain(void *arg)
	{
		NetCheckPS3ConnectMode *self = (NetCheckPS3ConnectMode *)arg;
		if (self != NULL)
			self->FinishPs3(self->m_result);
	}

	void StopFindThread()
	{
		if (m_findThread != NULL) {
			m_findThread->Join();
			delete m_findThread;
			m_findThread = NULL;
		}
	}

	void ShowPs3Error()
	{
		GuiRequestBgOpen();
		SceUInt32 titleHash = NC_MSG_PS3_ERROR_TITLE;
		if (m_result == NC_ERR_NETCTL_NO_PS3 || m_result == NC_ERR_NET_CANCELED)
			titleHash = NC_MSG_DEFAULT_ERROR;
		IDParam titleId("", titleHash);
		ModeErrorDialogHandler<NetCheckPS3ConnectMode> *handler =
			new ModeErrorDialogHandler<NetCheckPS3ConnectMode>(
				this, &NetCheckPS3ConnectMode::OnErrorClosed);
		m_dialogId = GuiOpenErrorDialog(titleId, m_result, handler, 0);
	}

	void OnErrorClosed(int value, int button)
	{
		(void)value;
		(void)button;
		if (m_dialogId >= 0) {
			GuiCloseDialog(m_dialogId);
			m_dialogId = -1;
		}
		NotifyFinish(m_result);
	}

	int FinishPs3(int result)
	{
		StopFindThread();
		if (s_netCtlMgr != NULL)
			s_netCtlMgr->UnregisterCallback();
		m_result = result;
		if (result >= 0) {
			if (g_ctrl != NULL && g_ctrl->m_ps3Param.action == 0) {
				SceUID pid = sceKernelGetProcessId();
				SceNetInternal_0DFC23D6(pid, 1, 0);
			}
			if (m_dialogId >= 0) {
				GuiCloseDialog(m_dialogId);
				m_dialogId = -1;
			}
			NotifyFinish(m_result);
			return 0;
		}
		if (m_retryFlag) {
			m_retryFlag = false;
			return StartPs3Connect();
		}
		ShowPs3Error();
		return result;
	}

	void RequestCancel()
	{
		m_mutex.Lock();
		if (m_cancelRequested) {
			m_mutex.Unlock();
			return;
		}
		m_cancelRequested = true;
		m_mutex.Unlock();
		FinishPs3(2);
	}

	int StartPs3Connect()
	{
		NetCheckResultCallback *cb =
			new MemberResultCallback<NetCheckPS3ConnectMode>(
				this, &NetCheckPS3ConnectMode::OnPs3NetCtlEvent);
		int ret = s_netCtlMgr->RegisterCallback(cb);
		if (ret == 0) {
			s_netCtlMgr->AcquireMode(3);
			return s_netCtlMgr->ConnectPs3();
		}
		return ret;
	}

	void OnPs3NetCtlEvent(int eventType)
	{
		if (eventType < 0) {
			FinishPs3(eventType);
			return;
		}
		LaunchFindThread();
	}

	void LaunchFindThread()
	{
		m_findThread = new FindPs3Thread(this);
		if (m_findThread == NULL || m_findThread->Start() != 0) {
			delete m_findThread;
			m_findThread = NULL;
			FinishPs3(NC_ERR_NO_MEMORY);
		}
	}

	int RunPs3Discovery()
	{
		int optEnable = 1;
		int sndTimeo = 500000;
		int rcvTimeo = 1000000;
		int sock = sceNetSocket("SceNetCheckDialogPS3Connect",
					NC_AF_INET, NC_SOCK_DGRAM, 0);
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
		sceClibMemset(&bcastAddr, 0, sizeof(bcastAddr));
		bcastAddr.sin_family = NC_AF_INET;
		bcastAddr.sin_port = sceNetHtons(NC_PS3_DISCOVERY_PORT);
		bcastAddr.sin_addr.s_addr = 0xFFFFFFFFU;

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
				ret = sceNetSendto(sock, reqBuf, sizeof(reqBuf), 0,
						   (const SceNetSockaddr *)&bcastAddr,
						   sizeof(bcastAddr));
				if (ret < 0)
					return ret;
			}
			SceNetSocklen_t fromLen = sizeof(fromAddr);
			ret = sceNetRecvfrom(sock, &resp, sizeof(resp), 0,
					     (SceNetSockaddr *)&fromAddr, &fromLen);
			if (ret >= (int)sizeof(resp) &&
			    sceClibMemcmp(resp.magic, "RESP", 4) == 0 &&
			    resp.version <= 1 &&
			    resp.valid != 0 &&
			    g_ctrl != NULL &&
			    sceClibMemcmp(resp.titleId, g_ctrl->m_ps3Param.titleId, 10) == 0) {
				ret = 0;
				break;
			}
			if (++attempt >= 5) {
				if (ret != 0)
					return ret;
				break;
			}
		}

		if (g_ctrl != NULL) {
			(void)sceNetNtohl(fromAddr.sin_addr.s_addr);
			g_ctrl->m_ps3Info.inaddr = fromAddr.sin_addr;
			sceClibMemcpy_safe(g_ctrl->m_ps3Info.nickname, resp.nickname,
					   sizeof(g_ctrl->m_ps3Info.nickname));
			sceClibMemcpy_safe(g_ctrl->m_ps3Info.macAddress, resp.macAddr, 6);
			(void)sceNetNtohl(fromAddr.sin_addr.s_addr);
		}
		return ret;
	}

	void OpenSearchingDialog()
	{
		if (m_dialogId >= 0) {
			GuiCloseDialog(m_dialogId);
			m_dialogId = -1;
		}
		GuiRequestBgOpen();
		IDParam msgId("", NC_MSG_PS3_SEARCHING);
		m_dialogId = GuiOpenCancelWaitDialog(msgId, OnSearchCancel, 0, this);
		SceCommonGuiDialog_B1BA8D9E(m_dialogId, OnSearchDialogOpened, this);
	}

	void BeginPs3Flow()
	{
		int ps3State = 0;
		s_netCtlMgr->GetPs3State(&ps3State);
		m_connState = s_netCtlMgr->GetConnectionState();
		if (m_connState == 1 || m_connState == 2) {
			OpenSearchingDialog();
		} else if (m_connState == 3) {
			if (m_dialogId >= 0) {
				GuiCloseDialog(m_dialogId);
				m_dialogId = -1;
			}
			GuiRequestBgOpen();
			IDParam msgId("", NC_MSG_PS3_CONNECTING);
			m_dialogId = GuiOpenOkDialog(msgId, OnConnectPromptOk, this);
		} else {
			FinishPs3(m_connState);
		}
	}

	static int OnSearchDialogOpened(SceInt32 id, void *arg)
	{
		(void)id;
		NetCheckPS3ConnectMode *self = (NetCheckPS3ConnectMode *)arg;
		if (self != NULL) {
			int ret = self->StartPs3Connect();
			if (ret < 0)
				self->FinishPs3(ret);
		}
		return 0;
	}

	static void OnSearchCancel(SceInt32 value, SceInt32 button, void *arg)
	{
		(void)value;
		(void)button;
		NetCheckPS3ConnectMode *self = (NetCheckPS3ConnectMode *)arg;
		if (self != NULL)
			self->RequestCancel();
	}

	static void OnConnectPromptOk(SceInt32 value, SceInt32 button, void *arg)
	{
		(void)value;
		(void)button;
		NetCheckPS3ConnectMode *self = (NetCheckPS3ConnectMode *)arg;
		if (self != NULL)
			self->LaunchFindThread();
	}

	FindPs3Thread *m_findThread;
	paf::thread::Mutex m_mutex;
	bool m_cancelRequested;
	bool m_retryFlag;
	int m_dialogId;
	int m_connState;
	int m_result;
	int m_sock;
	int m_epoll;
};

/* =========================================================================
 * NetCheckPsnRegHelper (0x81008A10..0x81008B87)
 * ========================================================================= */

class NetCheckPsnRegHelper {
public:
	NetCheckPsnRegHelper()
		: m_callback(NULL)
	{
	}

	~NetCheckPsnRegHelper()
	{
		Cancel();
	}

	int LaunchPsnReg(NetCheckResultCallback *cb)
	{
		m_callback = cb;
		int ret = sceAppMgrLaunchAppByUri(0x00020000U, "psnreg:");
		if (ret < 0) {
			OnWaitJobFinished(ret);
			return ret;
		}
		NetCheckResultCallback *jobCb =
			new MemberResultCallback<NetCheckPsnRegHelper>(
				this, &NetCheckPsnRegHelper::OnWaitJobFinished);
		EnqueueWaitNpInitJob(jobCb);
		return 0;
	}

	void Cancel()
	{
		JobMgrCancelAll();
		if (m_callback != NULL) {
			delete m_callback;
			m_callback = NULL;
		}
	}

private:
	void OnWaitJobFinished(int result)
	{
		NetCheckResultCallback *cb = m_callback;
		if (cb != NULL) {
			m_callback = NULL;
			cb->OnResult(result);
			delete cb;
		}
	}

	NetCheckResultCallback *m_callback;
};

/* =========================================================================
 * NetCheckSubPluginLauncher (0x81008B88..0x81009627)
 * Launches embedded signin_plugin & patch_chk_plugin
 * ========================================================================= */

class NetCheckSubPluginLauncher {
public:
	typedef void (*SigninDoneCb)(int result, void *arg);
	typedef void (*PatchDoneCb)(int result, const PatchChkResultData *data, void *arg);

	NetCheckSubPluginLauncher()
		: m_signinCb(NULL),
		  m_patchCb(NULL),
		  m_userArg(NULL),
		  m_waitDialogId(-1),
		  m_signinResult(0),
		  m_patchResult(0)
	{
		sce_paf_memset(&m_patchData, 0, sizeof(m_patchData));
	}

	~NetCheckSubPluginLauncher()
	{
		CloseWaitDialog();
	}

	void LoadSigninPlugin(SigninDoneCb cb, void *arg)
	{
		m_signinCb = cb;
		m_userArg = arg;
		OpenWaitDialog();

		Plugin::InitParam initParam;
		initParam.name = "signin_plugin";
		initParam.caller_name = "__main__";
		initParam.resource_file = "vs0:data/external/cdlg/signin_plugin.rco";
		initParam.set_param_func = SigninPluginSetParam;
		initParam.init_func = SigninPluginInit;
		initParam.start_func = SigninPluginStart;
		initParam.stop_func = SigninPluginStop;
		initParam.exit_func = SigninPluginExit;
		initParam.arguments["userdata"] = Plugin::Argument((int)(uintptr_t)this);
		Plugin::LoadAsync(initParam, OnSigninLoaded, 0);
	}

	void LoadPatchChkPlugin(PatchDoneCb cb, void *arg)
	{
		m_patchCb = cb;
		m_userArg = arg;
		OpenWaitDialog();

		Plugin::InitParam initParam;
		initParam.name = "patch_chk_plugin";
		initParam.caller_name = "__main__";
		initParam.resource_file = "vs0:data/external/cdlg/patch_chk_plugin.rco";
		initParam.set_param_func = patchChkPluginSetParam;
		initParam.init_func = patchChkPluginInit;
		initParam.start_func = patchChkPluginStart;
		initParam.stop_func = patchChkPluginStop;
		initParam.exit_func = patchChkPluginExit;
		initParam.arguments["userdata"] = Plugin::Argument((int)(uintptr_t)this);
		Plugin::LoadAsync(initParam, OnPatchChkLoaded, 0);
	}

	void CancelAll()
	{
		CloseWaitDialog();
		Plugin *sp = Plugin::Find("signin_plugin");
		if (sp != NULL) {
			SigninPluginInterface *iface = (SigninPluginInterface *)sp->GetInterface(1);
			if (iface != NULL && iface->cancelSignin != NULL)
				iface->cancelSignin();
			Plugin::UnloadAsync("signin_plugin", NULL, false);
		}
		Plugin *pp = Plugin::Find("patch_chk_plugin");
		if (pp != NULL) {
			PatchChkInterface *iface = (PatchChkInterface *)pp->GetInterface(1);
			if (iface != NULL && iface->cancel != NULL)
				iface->cancel();
			Plugin::UnloadAsync("patch_chk_plugin", NULL, false);
		}
	}

private:
	void OpenWaitDialog()
	{
		if (m_waitDialogId < 0) {
			IDParam msgId("", NC_MSG_SUBPLUGIN_WAIT);
			m_waitDialogId = GuiOpenWaitDialog(msgId, NULL, 0, this);
		}
	}

	void CloseWaitDialog()
	{
		if (m_waitDialogId >= 0) {
			GuiCloseDialog(m_waitDialogId);
			m_waitDialogId = -1;
		}
	}

	static void OnSigninLoaded(Plugin *plugin)
	{
		if (plugin == NULL)
			return;
		NetCheckSubPluginLauncher *self =
			(NetCheckSubPluginLauncher *)(uintptr_t)(int)plugin->GetArg("userdata", 0);
		if (self == NULL)
			return;
		self->CloseWaitDialog();

		SigninPluginInterface *iface = (SigninPluginInterface *)plugin->GetInterface(1);
		if (iface != NULL && iface->startSignin != NULL) {
			iface->startSignin(g_ctrl, OnSigninFinished, NULL, self);
		} else {
			OnSigninFinished(-1, self);
		}
	}

	static void OnSigninFinished(int result, void *arg)
	{
		NetCheckSubPluginLauncher *self = (NetCheckSubPluginLauncher *)arg;
		if (self == NULL)
			return;
		self->m_signinResult = result;
		Plugin::UnloadAsync("signin_plugin", NULL, false);
		if (self->m_signinCb != NULL) {
			SigninDoneCb cb = self->m_signinCb;
			self->m_signinCb = NULL;
			cb(self->m_signinResult, self->m_userArg);
		}
	}

	static void OnPatchChkLoaded(Plugin *plugin)
	{
		if (plugin == NULL)
			return;
		NetCheckSubPluginLauncher *self =
			(NetCheckSubPluginLauncher *)(uintptr_t)(int)plugin->GetArg("userdata", 0);
		if (self == NULL)
			return;
		self->CloseWaitDialog();

		PatchChkInterface *iface = (PatchChkInterface *)plugin->GetInterface(1);
		if (iface != NULL && iface->startCheck != NULL) {
			PatchChkStartParam startParam;
			sce_paf_memset(&startParam, 0, sizeof(startParam));
			startParam.checkMode = 1;
			startParam.presetStatus = -1;
			FillPatchCheckAppParam(&startParam);
			iface->startCheck(startParam, OnPatchChkFinished, self);
		} else {
			OnPatchChkFinished(-1, NULL, self);
		}
	}

	static void OnPatchChkFinished(int result, const PatchChkResultData *data, void *arg)
	{
		NetCheckSubPluginLauncher *self = (NetCheckSubPluginLauncher *)arg;
		if (self == NULL)
			return;
		self->m_patchResult = result;
		if (data != NULL)
			self->m_patchData = *data;
		Plugin::UnloadAsync("patch_chk_plugin", NULL, false);
		if (self->m_patchCb != NULL) {
			PatchDoneCb cb = self->m_patchCb;
			self->m_patchCb = NULL;
			cb(self->m_patchResult, &self->m_patchData, self->m_userArg);
		}
	}

	SigninDoneCb m_signinCb;
	PatchDoneCb m_patchCb;
	void *m_userArg;
	int m_waitDialogId;
	int m_signinResult;
	int m_patchResult;
	PatchChkResultData m_patchData;
};

/* =========================================================================
 * NetCheckPSNMode (0x810058C8..0x81006BC3)
 * ========================================================================= */

class NetCheckPSNMode : public NetCheckModeBase {
public:
	NetCheckPSNMode()
		: m_dialogId(-1),
		  m_result(0),
		  m_psnReg(NULL),
		  m_subPlugin(NULL)
	{
	}

	virtual ~NetCheckPSNMode()
	{
		Cleanup();
	}

	virtual int Start(NetCheckResultCallback *cb)
	{
		NetCheckModeBase::Start(cb);
		BeginPsnFlow();
		return 0;
	}

	virtual void Abort()
	{
		NetCheckModeBase::Abort();
		Cleanup();
		NotifyFinish(SCE_COMMON_DIALOG_RESULT_ABORTED);
	}

	virtual void Stop()
	{
		NetCheckModeBase::Stop();
		Cleanup();
	}

protected:
	virtual void OnPsnReady()
	{
		if (g_ctrl != NULL)
			g_ctrl->m_psnResultCode = 1;
		NotifyFinish(0);
	}

	void Cleanup()
	{
		if (m_dialogId >= 0) {
			GuiCloseDialog(m_dialogId);
			m_dialogId = -1;
		}
		if (m_psnReg != NULL) {
			delete m_psnReg;
			m_psnReg = NULL;
		}
		if (m_subPlugin != NULL) {
			m_subPlugin->CancelAll();
			delete m_subPlugin;
			m_subPlugin = NULL;
		}
	}

	void ShowPsnError(int errorCode, SceUInt32 titleHash)
	{
		m_result = errorCode;
		GuiRequestBgOpen();
		IDParam titleId("", titleHash);
		ModeErrorDialogHandler<NetCheckPSNMode> *handler =
			new ModeErrorDialogHandler<NetCheckPSNMode>(
				this, &NetCheckPSNMode::OnErrorClosed);
		m_dialogId = GuiOpenErrorDialog(titleId, errorCode, handler, 0);
	}

	void OnErrorClosed(int value, int button)
	{
		(void)value;
		(void)button;
		if (m_dialogId >= 0) {
			GuiCloseDialog(m_dialogId);
			m_dialogId = -1;
		}
		NotifyFinish(m_result);
	}

	void ShowSigninPrompt()
	{
		GuiRequestBgOpen();
		IDParam msgId("", NC_MSG_PSN_SIGNIN_PROMPT);
		IDParam cancelId("", NC_BTN_CANCEL);
		IDParam signinId("", NC_BTN_SIGNIN);
		m_dialogId = GuiOpenTwoButtonDialog(msgId, cancelId, signinId,
						    OnSigninPromptResult, this);
	}

	static void OnSigninPromptResult(SceInt32 value, SceInt32 button, void *arg)
	{
		(void)value;
		NetCheckPSNMode *self = (NetCheckPSNMode *)arg;
		if (self == NULL)
			return;
		if (self->m_dialogId >= 0) {
			GuiCloseDialog(self->m_dialogId);
			self->m_dialogId = -1;
		}
		if (button == 1) {
			self->m_psnReg = new NetCheckPsnRegHelper();
			NetCheckResultCallback *cb =
				new MemberResultCallback<NetCheckPSNMode>(
					self, &NetCheckPSNMode::OnPsnRegFinished);
			self->m_psnReg->LaunchPsnReg(cb);
		} else {
			self->NotifyFinish(NC_ERR_NP_SIGNIN_CANCELED);
		}
	}

	void OnPsnRegFinished(int result)
	{
		if (result < 0) {
			ShowPsnError(result, NC_MSG_DEFAULT_ERROR);
			return;
		}
		LaunchSigninPlugin();
	}

	void LaunchSigninPlugin()
	{
		if (m_subPlugin == NULL)
			m_subPlugin = new NetCheckSubPluginLauncher();
		m_subPlugin->LoadSigninPlugin(OnSigninPluginDone, this);
	}

	static void OnSigninPluginDone(int result, void *arg)
	{
		NetCheckPSNMode *self = (NetCheckPSNMode *)arg;
		if (self == NULL)
			return;
		if (result == NC_ERR_NP_AGE_RESTRICTION) {
			self->ShowPsnError(result, NC_MSG_DEFAULT_ERROR);
			return;
		}
		if (result < 0) {
			self->NotifyFinish(NC_ERR_NP_SIGNIN_CANCELED);
			return;
		}
		self->CheckAgeAndPatch();
	}

	void CheckAgeAndPatch()
	{
		int ageErr = s_npMgr->CheckAgeRestriction();
		if (ageErr < 0) {
			ShowPsnError(ageErr, NC_MSG_DEFAULT_ERROR);
			return;
		}
		if (ShouldRunPatchCheck()) {
			if (m_subPlugin == NULL)
				m_subPlugin = new NetCheckSubPluginLauncher();
			m_subPlugin->LoadPatchChkPlugin(OnPatchCheckDone, this);
			return;
		}
		EnqueueGameUpdateCacheJob(NULL, this);
		OnPsnReady();
	}

	static void OnPatchCheckDone(int result, const PatchChkResultData *data, void *arg)
	{
		NetCheckPSNMode *self = (NetCheckPSNMode *)arg;
		if (self == NULL)
			return;
		if (result == NC_ERR_PSN_REQUIRED_UPDATE) {
			self->ShowPsnError(NC_ERR_PSN_REQUIRED_UPDATE, NC_MSG_PSN_UPDATE_REQUIRED);
			return;
		}
		if (data != NULL) {
			const int raw[2] = { (int)data->infoFlags, data->updateStatus };
			CheckPatchResultCacheUpdate(raw);
			if (IsPatchStatusUpdateNeeded(raw)) {
				self->ShowPsnError(NC_ERR_PSN_REQUIRED_UPDATE,
						   NC_MSG_PSN_UPDATE_REQUIRED);
				return;
			}
		}
		self->OnPsnReady();
	}

	void BeginPsnFlow()
	{
		if (s_netCtlMgr != NULL) {
			int connState = s_netCtlMgr->GetConnectionState();
			if (connState >= 0 && connState < 3)
				s_netCtlMgr->ConnectInet();
		}
		int poolErr = s_npMgr->CheckHttpSslMemoryPools();
		if (poolErr < 0) {
			ShowPsnError(poolErr, NC_MSG_DEFAULT_ERROR);
			return;
		}
		int npStatus = CheckNpStatus();
		if (npStatus == 0) {
			ShowSigninPrompt();
			return;
		}
		int state = 0;
		if (GetNpSigninState(&state) == 0 && (state == 2 || state == 3)) {
			CheckAgeAndPatch();
		} else {
			LaunchSigninPlugin();
		}
	}

	int m_dialogId;
	int m_result;
	NetCheckPsnRegHelper *m_psnReg;
	NetCheckSubPluginLauncher *m_subPlugin;
};

/* =========================================================================
 * NetCheckPSNOnlineMode (0x81006C34..0x8100888B)
 * ========================================================================= */

class NetCheckPSNOnlineMode : public NetCheckPSNMode {
public:
	NetCheckPSNOnlineMode()
		: m_impsDialogId(-1),
		  m_impsInited(false)
	{
	}

	virtual ~NetCheckPSNOnlineMode()
	{
		StopImps();
	}

	virtual void Abort()
	{
		StopImps();
		NetCheckPSNMode::Abort();
	}

	virtual void Stop()
	{
		StopImps();
		NetCheckPSNMode::Stop();
	}

protected:
	virtual void OnPsnReady()
	{
		int ret = ImpsInitForNetCheck();
		if (ret < 0) {
			ShowPsnError(ret, NC_MSG_DEFAULT_ERROR);
			return;
		}
		m_impsInited = true;
		if (g_ctrl != NULL)
			g_ctrl->m_needImpsCheck = true;

		int status = 0;
		if (ImpsCheckStatus(&status) == 0 && status != 0) {
			StopImps();
			if (g_ctrl != NULL)
				g_ctrl->m_psnResultCode = 1;
			NotifyFinish(0);
			return;
		}

		GuiRequestBgOpen();
		IDParam msgId("", NC_MSG_IMPS_WAITING);
		m_impsDialogId = GuiOpenCancelWaitDialog(msgId, OnImpsWaitCancel, 0, this);
		ret = ImpsEnterOnlineAsync(OnImpsEnterOnlineComplete, this);
		if (ret < 0)
			HandleImpsResult(ret);
	}

private:
	void StopImps()
	{
		if (m_impsDialogId >= 0) {
			GuiCloseDialog(m_impsDialogId);
			m_impsDialogId = -1;
		}
		if (g_ctrl != NULL)
			g_ctrl->m_needImpsCheck = false;
		if (m_impsInited) {
			ImpsCancelEnterOnline();
			ImpsTermForNetCheck();
			m_impsInited = false;
		}
	}

	void HandleImpsResult(int res)
	{
		if (m_impsDialogId >= 0) {
			GuiCloseDialog(m_impsDialogId);
			m_impsDialogId = -1;
		}
		StopImps();
		if (res == 0) {
			if (g_ctrl != NULL)
				g_ctrl->m_psnResultCode = 1;
			NotifyFinish(0);
		} else if (res == NC_ERR_IMPS_CANCELED) {
			NotifyFinish(SCE_COMMON_DIALOG_RESULT_USER_CANCELED);
		} else if (res == NC_ERR_IMPS_BUSY ||
			   res == NC_ERR_IMPS_NOT_INIT ||
			   res == NC_ERR_IMPS_TIMEOUT) {
			ShowPsnError(res, NC_MSG_DEFAULT_ERROR);
		} else {
			ShowPsnError(res, NC_MSG_DEFAULT_ERROR);
		}
	}

	static void OnImpsEnterOnlineComplete(void *arg)
	{
		NetCheckPSNOnlineMode *self = (NetCheckPSNOnlineMode *)arg;
		if (self == NULL)
			return;
		int outRes = 0;
		int ret = ImpsGetEnterOnlineResultOut(&outRes);
		self->HandleImpsResult((ret >= 0) ? outRes : ret);
	}

	static void OnImpsWaitCancel(SceInt32 value, SceInt32 button, void *arg)
	{
		(void)value;
		(void)button;
		NetCheckPSNOnlineMode *self = (NetCheckPSNOnlineMode *)arg;
		if (self != NULL)
			self->HandleImpsResult(NC_ERR_IMPS_CANCELED);
	}

	int m_impsDialogId;
	bool m_impsInited;
};

/* =========================================================================
 * NetCheckModeRunner (0x810033AC..0x81003689)
 * ========================================================================= */

NetCheckModeRunner::NetCheckModeRunner()
	: m_mode(0),
	  m_activeHandler(NULL),
	  m_finishCb(NULL),
	  m_aborted(false),
	  m_started(false)
{
}

NetCheckModeRunner::~NetCheckModeRunner()
{
	if (m_activeHandler != NULL) {
		delete (NetCheckModeBase *)m_activeHandler;
		m_activeHandler = NULL;
	}
	if (m_finishCb != NULL) {
		delete m_finishCb;
		m_finishCb = NULL;
	}
}

void NetCheckModeRunner::SetMode(int mode)
{
	m_mode = mode;
}

int NetCheckModeRunner::Start(NetCheckResultCallback *cb)
{
	m_finishCb = cb;
	m_started = true;

	NetCheckModeBase *handler = NULL;
	switch (m_mode) {
	case SCE_NETCHECK_DIALOG_MODE_ADHOC_CONN:
	case SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CONN:
	case SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CREATE:
	case SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_JOIN:
		handler = new NetCheckAdhocMode();
		break;
	case SCE_NETCHECK_DIALOG_MODE_PSN:
		handler = new NetCheckPSNMode();
		break;
	case SCE_NETCHECK_DIALOG_MODE_PSN_ONLINE:
		handler = new NetCheckPSNOnlineMode();
		break;
	case SCE_NETCHECK_DIALOG_MODE_PS3_CONNECT:
		handler = new NetCheckPS3ConnectMode();
		break;
	default:
		handler = new NetCheckErrorMode();
		break;
	}

	m_activeHandler = handler;
	if (handler == NULL) {
		OnModeDone(NC_ERR_NO_MEMORY);
		return NC_ERR_NO_MEMORY;
	}

	NetCheckResultCallback *doneCb =
		new MemberResultCallback<NetCheckModeRunner>(
			this, &NetCheckModeRunner::OnModeDone);
	return handler->Start(doneCb);
}

void NetCheckModeRunner::Abort()
{
	m_aborted = true;
	if (m_activeHandler != NULL)
		((NetCheckModeBase *)m_activeHandler)->Abort();
}

void NetCheckModeRunner::Stop()
{
	m_aborted = true;
	if (m_activeHandler != NULL)
		((NetCheckModeBase *)m_activeHandler)->Stop();
}

void NetCheckModeRunner::OnModeDone(int result)
{
	if (m_activeHandler != NULL) {
		delete (NetCheckModeBase *)m_activeHandler;
		m_activeHandler = NULL;
	}
	NetCheckResultCallback *cb = m_finishCb;
	if (cb != NULL) {
		m_finishCb = NULL;
		cb->OnResult(result);
		delete cb;
	}
}

} /* namespace nc_dlg */
