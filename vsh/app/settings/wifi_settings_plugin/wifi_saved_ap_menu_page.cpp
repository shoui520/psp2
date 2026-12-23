/*
 * SceSettings wifi_settings_plugin — Saved AP menu page handler (0x8113f184..0x81140158 CEX).
 */
#include "wifi_settings_internal.h"

using namespace paf;

namespace {

static SceInt32 s_savedMenuDialogId = -1;
static bool s_savedMenuPendingConnect = false;

class WifiSavedApMenuPageHandler : public WifiPageHandlerBase {
public:
	WifiSavedApMenuPageHandler();
	virtual ~WifiSavedApMenuPageHandler();

	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible)
	{
		(void)elementId;
		*visible = true;
		return 0;
	}
	virtual SceInt32 onElementCreated(const char *elementId, void *element);
	virtual SceInt32 onElementSelect(const char *elementId, const char *value, void *arg);
	virtual void onInit(void);

	void OnInetEvent(SceInt32 eventType, SceInt32 arg);
	void OnAdhocEvent(SceInt32 eventType, SceInt32 arg);
	void OnEthLinkEvent(SceInt32 result, void *userData);
	void OnLanCableDialogClose(void);
	void OnEthWaitTimeout(void);
	void OnEthWaitDialogOpen(void);
	void OnEthWaitDialogCancel(void);
	void OnDeleteConfirmResult(SceInt32 button);
	void OnDeleteWaitDialogOpen(void);

private:
	class LanCableDialogHandler : public CommonGuiDialogHandler {
	public:
		explicit LanCableDialogHandler(WifiSavedApMenuPageHandler *owner) : m_owner(owner) {}
		virtual ~LanCableDialogHandler() {}
		virtual void operator()(SceInt32, SceInt32)
		{
			m_owner->OnLanCableDialogClose();
		}
	private:
		WifiSavedApMenuPageHandler *m_owner;
	};

	class NetCtlEventAdapter : public WifiNetCtlEventHandler {
	public:
		typedef void (WifiSavedApMenuPageHandler::*Method)(SceInt32, SceInt32);
		NetCtlEventAdapter(WifiSavedApMenuPageHandler *owner, Method method)
			: m_owner(owner), m_method(method) {}
		virtual ~NetCtlEventAdapter() {}
		virtual void OnEvent(SceInt32 eventType, SceInt32 arg)
		{
			(m_owner->*m_method)(eventType, arg);
		}
	private:
		WifiSavedApMenuPageHandler *m_owner;
		Method m_method;
	};

	class EthLinkAdapter : public WifiNetCtlLinkHandler {
	public:
		explicit EthLinkAdapter(WifiSavedApMenuPageHandler *owner) : m_owner(owner) {}
		virtual ~EthLinkAdapter() {}
		virtual void OnLink(SceInt32 result, void *userData)
		{
			m_owner->OnEthLinkEvent(result, userData);
		}
	private:
		WifiSavedApMenuPageHandler *m_owner;
	};

	SceInt32 IsSelectedApConnected(void);
	SceInt32 ConnectWiredConfig(void);
	SceInt32 StartConnect(void);
	SceInt32 StartDisconnectForDolceAction(void);
	void StartEthWaitTimer(void);
	void StopEthWaitTimer(void);
	void ShowLanCableDialog(void);
	void HandleDolceActionAfterDisconnect(void);

	static void OnEthWaitTimerCb(SceInt32 type, ui::Handler *self, ui::Event *ev, void *userData);
	static SceInt32 OnEthWaitDialogOpenCb(SceInt32 dialogId, void *userData);
	static void OnEthWaitDialogCancelCb(SceInt32 dialogId, SceInt32 button, void *userData);
	static void OnDeleteConfirmCb(SceInt32 dialogId, SceInt32 button, void *userData);
	static SceInt32 OnDeleteWaitDialogOpenCb(SceInt32 dialogId, void *userData);

	WifiApInfo *m_apCopy;         /* +0x04 */
	ui::Widget *m_timerWidget;    /* +0x08 */
};

WifiSavedApMenuPageHandler::WifiSavedApMenuPageHandler()
	: m_apCopy(NULL)
	, m_timerWidget(NULL)
{
	s_savedMenuDialogId = -1;
	s_savedMenuPendingConnect = false;
	wifiResetDolceMenuAction();
}

WifiSavedApMenuPageHandler::~WifiSavedApMenuPageHandler()
{
	if (m_apCopy != NULL) {
		delete m_apCopy;
		m_apCopy = NULL;
	}
	m_timerWidget = NULL;
}

SceInt32 WifiSavedApMenuPageHandler::IsSelectedApConnected(void)
{
	SceUInt32 infoBuf[64];
	sce_paf_memset(infoBuf, 0, sizeof(infoBuf));

	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	if (ctl->GetInfo(2, infoBuf) != 0)
		return 0;

	if (infoBuf[0] == 1) {
		if (ctl->GetInfo(1, infoBuf) != 0)
			return 0;
		WifiEncodedStr a(m_apCopy->confName);
		WifiEncodedStr b((const char *)infoBuf);
		if (sce_paf_strcmp(a.GetString().c_str(), b.GetString().c_str()) == 0)
			return 1;
	} else {
		if (ctl->GetInfo(7, infoBuf) != 0)
			return 0;
		WifiEncodedStr a(m_apCopy->ssid);
		WifiEncodedStr b((const char *)infoBuf);
		if (sce_paf_strcmp(a.GetString().c_str(), b.GetString().c_str()) == 0)
			return 1;
	}
	return 0;
}

SceInt32 WifiSavedApMenuPageHandler::onElementCreated(const char *elementId, void *)
{
	if (sce_paf_strcmp(elementId, "page_wifi_conn") == 0 &&
	    (wifiGetWifiFlag() == 0 || IsSelectedApConnected() != 0))
		UIManager::disableElement(elementId);

	if (sce_paf_strcmp(elementId, "link_wifi_test_connection") == 0 && wifiGetWifiFlag() == 0)
		UIManager::disableElement(elementId);

	if (sce_paf_strcmp(elementId, "page_ethernet_conn") == 0 &&
	    (wifiGetWifiFlag() == 0 || wifiIsWiredConnected()))
		UIManager::disableElement(elementId);

	if (sce_paf_strcmp(elementId, "id_easy_settings") == 0 && wifiGetWifiFlag() == 0)
		UIManager::disableElement(elementId);

	return 0;
}

SceInt32 WifiSavedApMenuPageHandler::ConnectWiredConfig(void)
{
	WifiNetRegConfig netCfg;
	WifiNetActiveConfig tmpCfg;
	sce_paf_memset(&netCfg, 0, sizeof(netCfg));
	sce_paf_memset(&tmpCfg, 0, sizeof(tmpCfg));
	tmpCfg.device = 1;
	netCfg.device = 1;

	SceInt32 mtu = 0;
	SceInt32 ret = wifiRegGetInt("/CONFIG/NET/ETH", "/COMMON/mtu", &mtu);
	if (ret != 0)
		return ret;
	netCfg.mtu = mtu;
	tmpCfg.mtu = mtu;

	SceInt32 ipCfg = 0;
	ret = wifiRegGetInt("/CONFIG/NET/ETH", "/IP/ip_config", &ipCfg);
	if (ret != 0)
		return ret;
	netCfg.ipConfig = ipCfg;
	tmpCfg.ipConfig = ipCfg;

	if (ipCfg == 0) {
		ret = wifiRegGetStr("/CONFIG/NET/ETH", "/IP/dhcp_hostname", tmpCfg.dhcpHostname, 256);
		if (ret != 0)
			return ret;
		sce_paf_memcpy(netCfg.dhcpHostname, tmpCfg.dhcpHostname, 256);
	} else if (ipCfg == 1) {
		ret = wifiRegGetStr("/CONFIG/NET/ETH", "/IP/ip_address", tmpCfg.ipAddress, 16);
		if (ret != 0)
			return ret;
		sce_paf_memcpy(netCfg.ipAddress, tmpCfg.ipAddress, 16);
		ret = wifiRegGetStr("/CONFIG/NET/ETH", "/IP/netmask", tmpCfg.netmask, 16);
		if (ret != 0)
			return ret;
		sce_paf_memcpy(netCfg.netmask, tmpCfg.netmask, 16);
		ret = wifiRegGetStr("/CONFIG/NET/ETH", "/IP/default_route", tmpCfg.defaultRoute, 16);
		if (ret != 0)
			return ret;
		sce_paf_memcpy(netCfg.defaultRoute, tmpCfg.defaultRoute, 16);
	} else if (ipCfg == 2) {
		ret = wifiRegGetStr("/CONFIG/NET/ETH", "/IP/auth_name", tmpCfg.authName, 128);
		if (ret != 0)
			return ret;
		sce_paf_memcpy(netCfg.authName, tmpCfg.authName, 128);
		ret = wifiRegGetStr("/CONFIG/NET/ETH", "/IP/auth_key", tmpCfg.authKey, 128);
		if (ret != 0)
			return ret;
		sce_paf_memcpy(netCfg.authKey, tmpCfg.authKey, 128);
	}

	SceInt32 dnsFlag = 0;
	ret = wifiRegGetInt("/CONFIG/NET/ETH", "/IP/dns_flag", &dnsFlag);
	if (ret != 0)
		return ret;
	netCfg.dnsFlag = dnsFlag;
	tmpCfg.dnsFlag = dnsFlag;

	if (dnsFlag == 1 || ipCfg == 1) {
		ret = wifiRegGetStr("/CONFIG/NET/ETH", "/IP/primary_dns", tmpCfg.primaryDns, 16);
		if (ret != 0)
			return ret;
		sce_paf_memcpy(netCfg.primaryDns, tmpCfg.primaryDns, 16);
		ret = wifiRegGetStr("/CONFIG/NET/ETH", "/IP/secondary_dns", tmpCfg.secondaryDns, 16);
		if (ret != 0)
			return ret;
		sce_paf_memcpy(netCfg.secondaryDns, tmpCfg.secondaryDns, 16);
	}

	SceInt32 proxyFlag = 0;
	ret = wifiRegGetInt("/CONFIG/NET/ETH", "/APP/http_proxy_flag", &proxyFlag);
	if (ret != 0)
		return ret;
	netCfg.httpProxyFlag = proxyFlag;
	tmpCfg.httpProxyFlag = proxyFlag;

	if (proxyFlag == 1) {
		ret = wifiRegGetStr("/CONFIG/NET/ETH", "/APP/http_proxy_server", tmpCfg.httpProxyServer, 256);
		if (ret != 0)
			return ret;
		sce_paf_memcpy(netCfg.httpProxyServer, tmpCfg.httpProxyServer, 256);
		SceInt32 proxyPort = 0;
		ret = wifiRegGetInt("/CONFIG/NET/ETH", "/APP/http_proxy_port", &proxyPort);
		if (ret != 0)
			return ret;
		netCfg.httpProxyPort = proxyPort;
		tmpCfg.httpProxyPort = proxyPort;
	}

	ret = wifiNetCtlNotifyConfigDeleted((SceInt32)&netCfg);
	if (ret == 0)
		ret = WifiNetCtl::GetInstance()->ConnectByTempConfig(&tmpCfg);
	return ret;
}

SceInt32 WifiSavedApMenuPageHandler::StartConnect(void)
{
	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	SceInt32 inetState = ctl->m_inetState;
	SceInt32 adhocState = ctl->m_adhocState;

	if (inetState == 2 || inetState == 3 || inetState == 4 || inetState == 5) {
		ctl->SetInetHandler(new NetCtlEventAdapter(this, &WifiSavedApMenuPageHandler::OnInetEvent));
		SceInt32 ret = ctl->InetDisconnect();
		if (ret == 0)
			s_savedMenuPendingConnect = true;
		return ret;
	}
	if (adhocState == 2 || adhocState == 3 || adhocState == 4 || adhocState == 5) {
		ctl->SetEventHandler(new NetCtlEventAdapter(this, &WifiSavedApMenuPageHandler::OnAdhocEvent));
		SceInt32 ret = ctl->AdhocDisconnect();
		if (ret == 0)
			s_savedMenuPendingConnect = true;
		return ret;
	}

	if (wifiIsDolce() && wifiIsEasySetupMode()) {
		if (ConnectWiredConfig() == 0) {
			wifiPauseScan();
			wifiSetScanPhase(4);
		}
	} else {
		WifiApInfo *ap = wifiGetSelectedSavedAp();
		if (ap != NULL) {
			if (ctl->ConnectByIndex(ap->confIndex) == 0) {
				wifiPauseScan();
				wifiSetScanPhase(4);
			}
		}
	}
	wifiBackToMainPage();
	return 0;
}

SceInt32 WifiSavedApMenuPageHandler::StartDisconnectForDolceAction(void)
{
	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	SceInt32 adhocState = ctl->m_adhocState;
	if (adhocState == 2 || adhocState == 3 || adhocState == 4 || adhocState == 5) {
		ctl->SetEventHandler(new NetCtlEventAdapter(this, &WifiSavedApMenuPageHandler::OnAdhocEvent));
		return ctl->AdhocDisconnect();
	}
	ctl->SetInetHandler(new NetCtlEventAdapter(this, &WifiSavedApMenuPageHandler::OnInetEvent));
	return ctl->InetDisconnect();
}

SceInt32 WifiSavedApMenuPageHandler::onElementSelect(const char *elementId, const char *, void *)
{
	if (wifiIsEasySetupMode()) {
		if (sce_paf_strcmp(elementId, "link_saved_ap_edit") == 0)
			return 0;
		wifiSetDolceMenuAction(elementId);
		SceInt32 ret = WifiNetCtl::GetInstance()->AcquireEthLock();
		if (ret >= 0)
			ret = StartDisconnectForDolceAction();
		return ret;
	}

	SceInt32 ret = 0;
	if (sce_paf_strcmp(elementId, "id_delete_ap") == 0) {
		UIManager::disableElement("id_delete_ap");
		s_savedMenuDialogId = wifiShowConfirmDialog(IDParam(0xE34F6AFBu), OnDeleteConfirmCb, this);
	}
	if (sce_paf_strcmp(elementId, "page_wifi_conn") == 0) {
		UIManager::disableElement("page_wifi_conn");
		ret = StartConnect();
	}
	return ret;
}

void WifiSavedApMenuPageHandler::onInit(void)
{
	if (!wifiIsEasySetupMode()) {
		WifiApInfo *src = wifiGetSelectedSavedAp();
		m_apCopy = new WifiApInfo();
		sce_paf_memset(m_apCopy, 0, sizeof(WifiApInfo));
		sce_paf_memcpy(m_apCopy, src, sizeof(WifiApInfo));
	}

	SceInt32 netFlag = 0;
	if (wifiIsDolce()) {
		wifiRegGetInt("/CONFIG/NET", "/net_flag", &netFlag);
	} else {
		netFlag = WifiNetCtl::GetInstance()->GetWlanConfig();
	}
	wifiSetFlightModeFlag((netFlag & 2) ? 1 : 0);
	wifiSetWifiFlag((netFlag & 1) ? 1 : 0);
}

void WifiSavedApMenuPageHandler::StartEthWaitTimer(void)
{
	if (m_timerWidget == NULL) {
		m_timerWidget = new ui::Widget(wifiGetCurrentPage(), NULL);
	}
	m_timerWidget->SetTimerListener(0x01000001, 5000.0f, new ui::EventCBListener(OnEthWaitTimerCb, this));
}

void WifiSavedApMenuPageHandler::StopEthWaitTimer(void)
{
	if (m_timerWidget != NULL) {
		SceInt32 timerId = 0x01000001;
		if (m_timerWidget->m_map_t_listener.find(timerId) != m_timerWidget->m_map_t_listener.end())
			m_timerWidget->KillTimer(timerId);
	}
}

void WifiSavedApMenuPageHandler::ShowLanCableDialog(void)
{
	s_savedMenuDialogId = wifiShowProgressDialogWithTemplate(IDParam(0x25D12C74u), new LanCableDialogHandler(this));
}

void WifiSavedApMenuPageHandler::OnEthWaitTimeout(void)
{
	if (s_savedMenuDialogId >= 0) {
		wifiCloseDialog(s_savedMenuDialogId);
		s_savedMenuDialogId = -1;
	}
	if (wifiCheckEthLinkState() != 1)
		ShowLanCableDialog();
}

void WifiSavedApMenuPageHandler::OnEthWaitTimerCb(SceInt32, ui::Handler *, ui::Event *, void *userData)
{
	((WifiSavedApMenuPageHandler *)userData)->OnEthWaitTimeout();
}

void WifiSavedApMenuPageHandler::OnEthWaitDialogOpen(void)
{
	StartEthWaitTimer();
	WifiNetCtl::GetInstance()->StartEthLinkWatch(NULL, new EthLinkAdapter(this), this, 0.0f);
}

SceInt32 WifiSavedApMenuPageHandler::OnEthWaitDialogOpenCb(SceInt32, void *userData)
{
	((WifiSavedApMenuPageHandler *)userData)->OnEthWaitDialogOpen();
	return 0;
}

void WifiSavedApMenuPageHandler::OnEthWaitDialogCancel(void)
{
	if (s_savedMenuDialogId >= 0) {
		wifiCloseDialog(s_savedMenuDialogId);
		s_savedMenuDialogId = -1;
	}
	StopEthWaitTimer();
	WifiNetCtl::GetInstance()->StopEthLinkWatch();
	WifiNetCtl::GetInstance()->ReleaseEthLock();
}

void WifiSavedApMenuPageHandler::OnEthWaitDialogCancelCb(SceInt32, SceInt32, void *userData)
{
	((WifiSavedApMenuPageHandler *)userData)->OnEthWaitDialogCancel();
}

void WifiSavedApMenuPageHandler::HandleDolceActionAfterDisconnect(void)
{
	if (wifiCheckEthLinkState() == 1) {
		SceInt32 action = wifiGetDolceMenuAction();
		if (action == 0) {
			if (ConnectWiredConfig() == 0) {
				wifiPauseScan();
				wifiSetScanPhase(4);
			}
			WifiNetCtl::GetInstance()->ReleaseEthLock();
			wifiBackToMainPage();
		} else if (action == 1) {
			UIManager::open("wifi_saved_conn_test.xml", NULL, 0);
		} else if (action == 2) {
			wifiEasySetupStart();
		}
	} else {
		s_savedMenuDialogId = wifiShowOkCancelDialog(IDParam(0x632B6733u), OnEthWaitDialogCancelCb, true, this);
		wifiRegisterDialogOpenCallback(s_savedMenuDialogId, OnEthWaitDialogOpenCb, this);
	}
}

void WifiSavedApMenuPageHandler::OnInetEvent(SceInt32 eventType, SceInt32)
{
	if (eventType != 3)
		return;

	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	ctl->ClearInetHandler();
	if (wifiIsEasySetupMode()) {
		HandleDolceActionAfterDisconnect();
		return;
	}
	if (s_savedMenuPendingConnect) {
		WifiApInfo *ap = wifiGetSelectedSavedAp();
		if (ap != NULL && ctl->ConnectByIndex(ap->confIndex) == 0) {
			wifiPauseScan();
			wifiSetScanPhase(4);
		}
	}
	wifiCloseDialog(s_savedMenuDialogId);
	wifiBackToMainPage();
}

void WifiSavedApMenuPageHandler::OnAdhocEvent(SceInt32 eventType, SceInt32)
{
	if (eventType != 3)
		return;

	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	ctl->ClearEventHandler();
	if (wifiIsEasySetupMode()) {
		HandleDolceActionAfterDisconnect();
		return;
	}
	if (s_savedMenuPendingConnect) {
		WifiApInfo *ap = wifiGetSelectedSavedAp();
		if (ap != NULL && ctl->ConnectByIndex(ap->confIndex) == 0) {
			wifiPauseScan();
			wifiSetScanPhase(4);
		}
	}
	wifiCloseDialog(s_savedMenuDialogId);
	wifiBackToMainPage();
}

void WifiSavedApMenuPageHandler::OnDeleteConfirmResult(SceInt32 button)
{
	wifiCloseDialog(s_savedMenuDialogId);
	if (button == 2) {
		if (wifiHasSelectedSavedAp()) {
			s_savedMenuDialogId = wifiShowProgressDialog(IDParam(0x632B6733u), NULL, NULL);
			wifiRegisterDialogOpenCallback(s_savedMenuDialogId, OnDeleteWaitDialogOpenCb, this);
		} else {
			wifiBackToMainPage();
		}
	} else {
		UIManager::enableElement("id_delete_ap");
	}
}

void WifiSavedApMenuPageHandler::OnDeleteConfirmCb(SceInt32, SceInt32 button, void *userData)
{
	((WifiSavedApMenuPageHandler *)userData)->OnDeleteConfirmResult(button);
}

void WifiSavedApMenuPageHandler::OnDeleteWaitDialogOpen(void)
{
	SceInt32 confIndex = (m_apCopy != NULL) ? m_apCopy->confIndex : -1;
	bool finishNow = false;

	SceInt32 ret = wifiDeleteSelectedSavedAp();
	if (ret == 0) {
		if (confIndex > 0) {
			WifiNetRegConfig delCfg;
			sce_paf_memset(&delCfg, 0, sizeof(delCfg));
			delCfg.configId = confIndex;
			ret = wifiNetCtlNotifyConfigChanged((SceInt32)&delCfg, 1);
		}
		if (ret == 0) {
			if (IsSelectedApConnected() != 0) {
				WifiNetCtl *ctl = WifiNetCtl::GetInstance();
				ctl->SetInetHandler(new NetCtlEventAdapter(this, &WifiSavedApMenuPageHandler::OnInetEvent));
				ret = ctl->InetDisconnect();
			} else {
				finishNow = true;
			}
		}
	}

	if (ret != 0 || finishNow) {
		wifiCloseDialog(s_savedMenuDialogId);
		wifiBackToMainPage();
	}
}

SceInt32 WifiSavedApMenuPageHandler::OnDeleteWaitDialogOpenCb(SceInt32, void *userData)
{
	((WifiSavedApMenuPageHandler *)userData)->OnDeleteWaitDialogOpen();
	return 0;
}

void WifiSavedApMenuPageHandler::OnEthLinkEvent(SceInt32, void *)
{
	StopEthWaitTimer();
	wifiCloseDialog(s_savedMenuDialogId);
	SceInt32 action = wifiGetDolceMenuAction();
	if (action == 1) {
		UIManager::open("wifi_saved_conn_test.xml", NULL, 0);
		return;
	}
	if (action == 2) {
		wifiEasySetupStart();
		return;
	}
	if (ConnectWiredConfig() == 0) {
		wifiPauseScan();
		wifiSetScanPhase(4);
	}
	WifiNetCtl::GetInstance()->ReleaseEthLock();
	wifiBackToMainPage();
}

void WifiSavedApMenuPageHandler::OnLanCableDialogClose(void)
{
	wifiCloseDialog(s_savedMenuDialogId);
	WifiNetCtl::GetInstance()->StopEthLinkWatch();
	WifiNetCtl::GetInstance()->ReleaseEthLock();
}

} /* namespace */

WifiPageHandlerBase *wifiCreateSavedApMenuPageHandler(void)
{
	return new WifiSavedApMenuPageHandler();
}
