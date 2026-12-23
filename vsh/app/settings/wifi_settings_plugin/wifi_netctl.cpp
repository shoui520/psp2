/*
 * SceSettings wifi_settings_plugin — WifiNetCtl controller (0x8112d20e..0x8112daf8 CEX).
 */
#include "wifi_settings_internal.h"

#include <kernel/threadmgr.h>
#include <net/net.h>

extern "C" {
int32_t SceNetInternal_93F2FF08(int32_t sock, int32_t flags);
int32_t _ZN9telephony8settings20TelSetNetCtrlAdapter13CheckCallbackEPv(void *arg);
}

using namespace paf;

WifiNetCtl *g_wifiNetCtl = NULL;
static WifiNetCtl *&s_netCtl = g_wifiNetCtl;

WifiNetCtl::WifiNetCtl()
	: m_adhocCid(-1)
	, m_inetCid(-1)
	, m_adhocState(0)
	, m_inetState(0)
	, m_pendingConfIndex(0)
	, m_disconnectWaitCount(0)
	, m_icmSock(-1)
	, m_scanning(false)
	, m_flags(0)
	, m_ethTimerTarget(NULL)
	, m_ethLinkUserData(NULL)
	, m_ethLocked(false)
	, m_adhocCb(NULL)
	, m_inetCb(NULL)
	, m_ethLinkCb(NULL)
{
}

WifiNetCtl::~WifiNetCtl()
{
}

SceInt32 WifiNetCtl::Create(void)
{
	WifiNetCtl *inst = new WifiNetCtl();
	s_netCtl = inst;
	if (inst == NULL)
		return -1;

	if (wifiNetCtlInetRegisterCallback((void (*)(SceInt32, void *))OnInetCallback, inst, &inst->m_inetCid) == 0 &&
	    wifiNetCtlAdhocRegisterCallback((void (*)(SceInt32, void *))OnAdhocCallback, inst, &inst->m_adhocCid) == 0) {
		common::MainThreadCallList::Register(OnMainThreadCheck, NULL);
		wifiNetCtlInetGetState(&inst->m_inetState);
		wifiNetCtlAdhocGetState(&inst->m_adhocState);
	}
	return 0;
}

SceInt32 WifiNetCtl::ClearEventHandler(void)
{
	if (m_adhocCb != NULL) {
		delete m_adhocCb;
		m_adhocCb = NULL;
	}
	return 0;
}

SceInt32 WifiNetCtl::ClearInetHandler(void)
{
	if (m_inetCb != NULL) {
		delete m_inetCb;
		m_inetCb = NULL;
	}
	return 0;
}

SceInt32 WifiNetCtl::Term(void)
{
	if (m_inetCid >= 0)
		wifiNetCtlInetUnregisterCallback(m_inetCid);
	if (m_adhocCid >= 0)
		wifiNetCtlAdhocUnregisterCallback(m_adhocCid);
	if (m_inetCb != NULL) {
		delete m_inetCb;
		m_inetCb = NULL;
	}
	if (m_adhocCb != NULL) {
		delete m_adhocCb;
		m_adhocCb = NULL;
	}
	common::MainThreadCallList::Unregister(OnMainThreadCheck, NULL);
	m_adhocCid = -1;
	m_inetCid = -1;
	m_adhocState = 0;
	m_inetState = 0;
	return -1;
}

void WifiNetCtl::Destroy(void)
{
	if (s_netCtl != NULL) {
		if (s_netCtl->m_adhocCb != NULL) {
			delete s_netCtl->m_adhocCb;
			s_netCtl->m_adhocCb = NULL;
		}
		if (s_netCtl->m_inetCb != NULL) {
			delete s_netCtl->m_inetCb;
			s_netCtl->m_inetCb = NULL;
		}
		s_netCtl->Term();
		if (s_netCtl != NULL) {
			delete s_netCtl;
			s_netCtl = NULL;
		}
	}
}

SceInt32 WifiNetCtl::SetInetHandler(WifiNetCtlEventHandler *handler)
{
	if (handler == NULL)
		return -1;
	if (m_inetCb != NULL)
		delete m_inetCb;
	m_inetCb = handler;
	return 0;
}

SceInt32 WifiNetCtl::SetEventHandler(WifiNetCtlEventHandler *handler)
{
	if (handler == NULL)
		return -1;
	if (m_adhocCb != NULL)
		delete m_adhocCb;
	m_adhocCb = handler;
	return 0;
}

void WifiNetCtl::OnMainThreadCheck(void *arg)
{
	_ZN9telephony8settings20TelSetNetCtrlAdapter13CheckCallbackEPv(arg);
}

void WifiNetCtl::OnAdhocCallback(SceInt32 eventType, SceInt32 arg)
{
	if (s_netCtl->m_adhocCb != NULL)
		s_netCtl->m_adhocCb->OnEvent(eventType, arg);
}

SceInt32 WifiNetCtl::ConnectByIndex(SceInt32 confIndex)
{
	wifiNetCtlSetEventEnabled(2);
	return wifiNetCtlInetConnectByIndex(confIndex);
}

void WifiNetCtl::OnInetCallback(SceInt32 eventType, SceInt32 arg)
{
	WifiNetCtl *self = s_netCtl;
	SceInt32 pending = self->m_pendingConfIndex;

	if (eventType == 3) {
		if (pending != 0) {
			wifiNetCtlSetEventEnabled(2);
			if (wifiNetCtlInetConnectByIndex(pending) == 0) {
				wifiPauseScan();
				wifiSetScanPhase(4);
			}
		}
	} else if (eventType == 4) {
		self->m_scanning = false;
	} else if (eventType == 6) {
		if (wifiIsScanPaused())
			wifiResumeScan();
	} else if (eventType == 2) {
		if (self->m_disconnectWaitCount != 0)
			--self->m_disconnectWaitCount;
		if (pending != 0) {
			if (self->m_disconnectWaitCount == 0) {
				self->m_pendingConfIndex = 0;
				if (wifiIsScanPaused())
					wifiResumeScan();
			}
		} else if (wifiIsScanPaused()) {
			wifiResumeScan();
		}
	} else if (eventType == 1) {
		if (pending == 0 && wifiIsScanPaused())
			wifiResumeScan();
	}

	if (s_netCtl->m_inetCb != NULL)
		s_netCtl->m_inetCb->OnEvent(eventType, arg);
}

SceInt32 WifiNetCtl::AdhocDisconnect(void)
{
	wifiNetCtlSetEventEnabled(1);
	wifiNetCtlSetEventEnabled(3);
	return wifiNetCtlAdhocDisconnect();
}

SceInt32 WifiNetCtl::ConnectByTempConfig(const void *tempConfig)
{
	wifiNetCtlSetEventEnabled(2);
	return wifiNetCtlInetConnectByTempConfig(tempConfig);
}

SceInt32 WifiNetCtl::RunIcmCheck(void)
{
	SceInt32 sock = sceNetSocket("SceWifiSettingsIcm", 2, 2, 0);
	if (sock < 0)
		return sock;
	m_icmSock = sock;
	wifiNetCtlSetEventEnabled(7);
	SceInt32 ret = SceNetInternal_93F2FF08(m_icmSock, 128);
	if (m_icmSock >= 0) {
		sceNetSocketClose(m_icmSock);
		m_icmSock = -1;
	}
	return ret;
}

SceInt32 WifiNetCtl::StartScan(const char **ssids, SceInt32 count)
{
	wifiNetCtlSetEventEnabled(4);
	SceInt32 ret = wifiNetCtlScanStart(ssids, count);
	if (ret == 0)
		m_scanning = true;
	return ret;
}

SceInt32 WifiNetCtl::InetDisconnect(void)
{
	wifiNetCtlSetEventEnabled(1);
	wifiNetCtlSetEventEnabled(3);
	return wifiNetCtlInetDisconnect();
}

SceInt32 WifiNetCtl::GetResult(SceInt32 eventType, SceInt32 *errCode)
{
	return wifiNetCtlInetGetResult(eventType, errCode);
}

SceInt32 WifiNetCtl::GetInfo(SceInt32 code, void *info)
{
	return wifiNetCtlInetGetInfo(code, info);
}

SceInt32 WifiNetCtl::GetNatInfo(SceInt32 code, void *info)
{
	return wifiNetCtlInetGetNatInfo(code, info);
}

SceInt32 WifiNetCtl::GetNatTypeInfo(void *info)
{
	return wifiNetCtlInetGetNatTypeInfo(info);
}

SceInt32 WifiNetCtl::SetWlanConfig(SceUInt32 config)
{
	return wifiWlanSetConfiguration(config);
}

SceInt32 WifiNetCtl::GetWlanConfig(void)
{
	return (SceInt32)wifiWlanGetConfiguration();
}

SceInt32 WifiNetCtl::CheckNpSignin(void *arg)
{
	return wifiNpCheckSignin(arg);
}

SceInt32 WifiNetCtl::StartBandwidthTest(void *a, void *b)
{
	return wifiNpBandwidthTestStart(a, b);
}

SceInt32 WifiNetCtl::InitBandwidthTest(void *a, void *b)
{
	return wifiNpBandwidthTestInit(a, b);
}

SceInt32 WifiNetCtl::GetBandwidthTestStatus(void)
{
	return wifiNpBandwidthTestGetStatus();
}

SceInt32 WifiNetCtl::ShutdownBandwidthTest(void *arg)
{
	return wifiNpBandwidthTestShutdown(arg);
}

SceInt32 WifiNetCtl::AbortBandwidthTest(void)
{
	return wifiNpBandwidthTestAbort();
}

SceInt32 WifiNetCtl::SetNetIfaceMode(SceInt32 a, SceInt32 b)
{
	SceUID pid = sceKernelGetProcessId();
	if (pid < 0)
		return pid;
	return wifiNetInternalSetIfaceMode(sceKernelGetProcessId(), a, b);
}

SceInt32 WifiNetCtl::IsInetConnectedOrConnecting(void)
{
	SceInt32 state = 0;
	if (wifiNetCtlInetGetState(&state) >= 0 &&
	    (state == 2 || state == 3 || state == 4 || state == 5))
		return 1;
	return 0;
}

SceInt32 WifiNetCtl::AdhocGetState(SceInt32 *state)
{
	return wifiNetCtlAdhocGetState(state);
}

SceInt32 WifiNetCtl::IsAdhocConnectedOrConnecting(void)
{
	SceInt32 state = 0;
	if (wifiNetCtlAdhocGetState(&state) >= 0 &&
	    (state == 2 || state == 3 || state == 4 || state == 5))
		return 1;
	return 0;
}

bool WifiNetCtl::IsAnyConnectedOrConnecting(void)
{
	SceInt32 adhocState = 0;
	if (wifiNetCtlAdhocGetState(&adhocState) >= 0 &&
	    (adhocState == 2 || adhocState == 3 || adhocState == 4 || adhocState == 5))
		return true;
	SceInt32 inetState = 0;
	return wifiNetCtlInetGetState(&inetState) >= 0 &&
	       (inetState == 2 || inetState == 3 || inetState == 4 || inetState == 5);
}

SceInt32 WifiNetCtl::IsInetIpObtained(void)
{
	SceInt32 state = 0;
	if (wifiNetCtlInetGetState(&state) >= 0 && (state == 4 || state == 5))
		return 1;
	return 0;
}

SceInt32 WifiNetCtl::DisconnectActive(void)
{
	SceInt32 adhocState = 0;
	if (wifiNetCtlAdhocGetState(&adhocState) >= 0 &&
	    (adhocState == 2 || adhocState == 3 || adhocState == 4 || adhocState == 5)) {
		wifiNetCtlSetEventEnabled(1);
		wifiNetCtlSetEventEnabled(3);
		return wifiNetCtlAdhocDisconnect();
	}
	SceInt32 inetState = 0;
	if (wifiNetCtlInetGetState(&inetState) >= 0 &&
	    (inetState == 2 || inetState == 3 || inetState == 4 || inetState == 5)) {
		wifiNetCtlSetEventEnabled(1);
		wifiNetCtlSetEventEnabled(3);
		return wifiNetCtlInetDisconnect();
	}
	return 0;
}

SceInt32 WifiNetCtl::LockNetCtl(void)
{
	return wifiNetCtlLock();
}

SceInt32 WifiNetCtl::UnlockNetCtl(void)
{
	return wifiNetCtlUnlock();
}

SceInt32 WifiNetCtl::SetAllEventsEnabled(void)
{
	wifiNetCtlSetEventEnabled(1);
	wifiNetCtlSetEventEnabled(2);
	wifiNetCtlSetEventEnabled(3);
	wifiNetCtlSetEventEnabled(4);
	wifiNetCtlSetEventEnabled(5);
	wifiNetCtlSetEventEnabled(6);
	return 0;
}

SceInt32 WifiNetCtl::SetAllEventsDisabled(void)
{
	wifiNetCtlSetEventDisabled(1);
	wifiNetCtlSetEventDisabled(2);
	wifiNetCtlSetEventDisabled(3);
	wifiNetCtlSetEventDisabled(4);
	wifiNetCtlSetEventDisabled(5);
	wifiNetCtlSetEventDisabled(6);
	return 0;
}

SceInt32 WifiNetCtl::SetPowerSaveMode(SceInt32 mode)
{
	return wifiNetCtlSetPowerSaveMode(mode);
}

SceInt32 WifiNetCtl::GetApConnectResult(void)
{
	return wifiNetCtlGetApConnectResult();
}

SceInt32 WifiNetCtl::GetConnTestResult(void)
{
	return wifiNetCtlGetConnTestResult();
}

bool WifiNetCtl::IsLinkFlagSet(void) const
{
	return (m_flags & 1) != 0;
}

bool WifiNetCtl::IsScanning(void) const
{
	return m_scanning;
}

SceInt32 WifiNetCtl::CheckEthLink(bool *linked)
{
	SceInt32 state = 0;
	SceInt32 ret = wifiNetCtlEthGetLinkState(1, &state);
	if (ret < 0)
		*linked = false;
	else
		*linked = (state & 1) != 0;
	return ret;
}

SceInt32 WifiNetCtl::StartEthLinkWatch(ui::Handler *handler, WifiNetCtlLinkHandler *cb, void *userData, float timeoutMs)
{
	if (cb == NULL)
		return -1;
	if (m_ethLinkCb != NULL)
		delete m_ethLinkCb;
	m_ethLinkCb = cb;
	if (userData != NULL)
		m_ethLinkUserData = userData;
	if (handler != NULL) {
		m_ethTimerTarget = handler;
		handler->SetTimerListener(0x01000001, timeoutMs, new ui::EventCBListener(OnEthLinkTimeout, this));
		m_ethTimerActive = 1;
	}
	common::MainThreadCallList::Register(OnEthLinkPoll, this);
	return 0;
}

void WifiNetCtl::StopEthLinkTimer(SceInt32 timerId)
{
	if (m_ethTimerTarget != NULL) {
		SceInt32 id = 0x01000000 | (timerId & 0xFFFF);
		if (m_ethTimerTarget->m_map_t_listener.find(id) != m_ethTimerTarget->m_map_t_listener.end())
			m_ethTimerTarget->KillTimer(id);
	}
}

void WifiNetCtl::StopEthLinkWatch(void)
{
	common::MainThreadCallList::Unregister(OnEthLinkPoll, this);
	StopEthLinkTimer(1);
}

void WifiNetCtl::OnEthLinkPoll(void *arg)
{
	WifiNetCtl *self = (WifiNetCtl *)arg;
	SceInt32 state = 0;
	SceInt32 ret = wifiNetCtlEthGetLinkState(1, &state);
	bool linked = (ret >= 0 && (state & 1) != 0);
	if (ret < 0) {
		common::MainThreadCallList::Unregister(OnEthLinkPoll, self);
		self->StopEthLinkTimer(1);
		if (self->m_ethLinkCb != NULL)
			self->m_ethLinkCb->OnLink(ret, self->m_ethLinkUserData);
	} else if (linked) {
		common::MainThreadCallList::Unregister(OnEthLinkPoll, self);
		self->StopEthLinkTimer(1);
		if (self->m_ethLinkCb != NULL)
			self->m_ethLinkCb->OnLink(0, self->m_ethLinkUserData);
	}
}

SceInt32 WifiNetCtl::SetEthIfMode(SceInt32 mode)
{
	return wifiNetCtlSetEthIfMode(mode);
}

SceInt32 WifiNetCtl::AcquireEthLock(void)
{
	if (m_ethLocked)
		return 0;
	m_ethLocked = true;
	SceInt32 ret = wifiNetCtlLock();
	if (ret < 0)
		return ret;
	SceUID pid = sceKernelGetProcessId();
	if (pid < 0)
		return pid;
	return wifiNetInternalSetIfaceMode(sceKernelGetProcessId(), 1, 0);
}

SceInt32 WifiNetCtl::ReleaseEthLock(void)
{
	if (!m_ethLocked)
		return 0;
	m_ethLocked = false;
	SceInt32 ret = sceKernelGetProcessId();
	if (ret >= 0)
		ret = wifiNetInternalSetIfaceMode(sceKernelGetProcessId(), 0, 0);
	if (ret >= 0)
		return wifiNetCtlUnlock();
	return ret;
}

void WifiNetCtl::OnEthLinkTimeout(SceInt32 type, ui::Handler *self, ui::Event *ev, void *userData)
{
	(void)type;
	(void)self;
	(void)ev;
	WifiNetCtl *ctl = (WifiNetCtl *)userData;
	common::MainThreadCallList::Unregister(OnEthLinkPoll, ctl);
	ctl->StopEthLinkTimer(1);
	if (ctl->m_ethLinkCb != NULL)
		ctl->m_ethLinkCb->OnLink(1, ctl->m_ethLinkUserData);
}
