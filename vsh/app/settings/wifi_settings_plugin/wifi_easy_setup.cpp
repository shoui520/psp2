#include "wifi_settings_internal.h"
#include <http/http.h>
#include <vsh/app/shell/popup_list.h>

extern "C" {
const char *SceSystemSettingsCore_0277BC7A(void);
}

namespace {

/* Temporary net config blob passed to WifiNetCtl::ConnectBySerialNo (0x608 bytes) */
class WifiEasySetup;

class WifiEasyHttpTestJob : public paf::job::JobItem {
public:
	WifiEasyHttpTestJob(WifiEasySetup *owner)
		: paf::job::JobItem("HttpConnectTestJob", NULL)
		, m_owner(owner)
		, m_running(true)
		, m_userData(owner)
	{
	}
	virtual ~WifiEasyHttpTestJob() {}
	virtual int Run(void);
	virtual void Finish(int result) { (void)result; }
	virtual void Cancel(void) { m_running = false; }

private:
	WifiEasySetup *m_owner;
	bool m_running;
	WifiEasySetup *m_userData;
};

class WifiEasySetup {
public:
	WifiEasySetup();
	virtual ~WifiEasySetup();

	void Reset(void);
	SceInt32 Start(void);
	SceInt32 Cancel(void);
	void SetPppoeAndConnect(const paf::wstring &user, const paf::wstring &pass);
	void SetProxyAndTest(const paf::wstring &server, SceInt32 port);

	void OpenCheckingDialog(void);
	void KillTimer(void);
	void SetTimer(SceInt32 timerId);
	void ShowError(SceInt32 errCode);
	void ShowPppoeError(SceInt32 errCode, bool fatal);
	void ShowInternetError(SceInt32 errCode);
	void RegisterNetEvent(SceInt32 state);
	void ConnectDhcp(void);
	void OpenCableDialog(void);
	void StartCableWatch(bool hasTimeout);
	void ConnectPppoe(bool probeOnly);
	void ConnectWithProxy(void);
	SceInt32 StartHttpTestJob(void);
	SceInt32 SaveEthConfig(void);
	void OpenConnectionMethodPopup(void);
	void CloseAndFinish(void);
	SceInt32 RunHttpTest(void);
	void OnHttpTestDone(SceInt32 result);

	bool CheckDhcpInfo(void);
	bool CheckPppoeInfo(void);
	bool CheckGatewayInfo(void);

	void OnConnMethodClose(SceInt32 res);
	void OnConnMethodSelect(SceInt32 idx);
	void OnCheckingDialogOpen(void);
	void OnCheckingDialogCancel(void);
	void OnPppoeErrorClose(bool fatal);
	void OnCableLinkEvent(SceInt32 result);
	void OnDisconnectEvent(SceInt32 eventType);
	void OnDhcpConnectEvent(SceInt32 eventType);
	void OnPppoeProbeEvent(SceInt32 eventType);
	void OnPppoeConnectEvent(SceInt32 eventType);
	void OnProxyConnectEvent(SceInt32 eventType);
	void OnTimerDhcp(void);
	void OnTimerPppoe(void);
	void OnTimerProxy(void);
	void OnTimerHttp(void);
	void OnCableDialogClose(void);
	void OnErrorDialogClose(void);
	void OnInternetErrorClose(void);

	SceInt32 m_subState;
	bool m_active;
	bool m_canceled;
	bool m_useProxy;
	bool m_cableSelected;
	bool m_openEditOnFinish;
	SceInt32 m_httpDone;
	SceInt32 m_connectState;
	SceInt32 m_state;
	paf::wstring m_pppoeUser;
	paf::wstring m_pppoePass;
	paf::wstring m_retryFlags;
	paf::wstring m_proxyServer;
	SceInt32 m_proxyPort;
	SceInt32 m_ipConfig;
	SceInt32 m_timerId;
	SceInt32 m_dialogId;
	SceInt32 m_httpStatus;
	WifiEasyHttpTestJob *m_httpJob;
};

static WifiEasySetup *g_easySetup = NULL;

class WifiEasyErrorHandler : public CommonGuiDialogHandler {
public:
	explicit WifiEasyErrorHandler(WifiEasySetup *owner) : m_owner(owner) {}
	virtual ~WifiEasyErrorHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 btn) { (void)value; (void)btn; m_owner->OnErrorDialogClose(); }
private:
	WifiEasySetup *m_owner;
};

class WifiEasyCableHandler : public CommonGuiDialogHandler {
public:
	explicit WifiEasyCableHandler(WifiEasySetup *owner) : m_owner(owner) {}
	virtual ~WifiEasyCableHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 btn) { (void)value; (void)btn; m_owner->OnCableDialogClose(); }
private:
	WifiEasySetup *m_owner;
};

class WifiEasyInternetErrorHandler : public CommonGuiDialogHandler {
public:
	explicit WifiEasyInternetErrorHandler(WifiEasySetup *owner) : m_owner(owner) {}
	virtual ~WifiEasyInternetErrorHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 btn) { (void)value; (void)btn; m_owner->OnInternetErrorClose(); }
private:
	WifiEasySetup *m_owner;
};

class WifiEasyPppoeErrorHandler : public CommonGuiDialogHandler {
public:
	WifiEasyPppoeErrorHandler(WifiEasySetup *owner, bool fatal) : m_owner(owner), m_fatal(fatal) {}
	virtual ~WifiEasyPppoeErrorHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 btn) { (void)value; (void)btn; m_owner->OnPppoeErrorClose(m_fatal); }
private:
	WifiEasySetup *m_owner;
	bool m_fatal;
};

class WifiEasyNetEventAdapter : public WifiNetCtlEventHandler {
public:
	typedef void (WifiEasySetup::*Method)(SceInt32);
	WifiEasyNetEventAdapter(WifiEasySetup *owner, Method method) : m_owner(owner), m_method(method) {}
	virtual ~WifiEasyNetEventAdapter() {}
	virtual void OnEvent(SceInt32 eventType, SceInt32 arg)
	{
		(void)arg;
		(m_owner->*m_method)(eventType);
	}
private:
	WifiEasySetup *m_owner;
	Method m_method;
};

class WifiEasyLinkAdapter : public WifiNetCtlLinkHandler {
public:
	explicit WifiEasyLinkAdapter(WifiEasySetup *owner) : m_owner(owner) {}
	virtual ~WifiEasyLinkAdapter() {}
	virtual void OnLink(SceInt32 result, void *userData)
	{
		(void)userData;
		m_owner->OnCableLinkEvent(result);
	}
private:
	WifiEasySetup *m_owner;
};

static void onEasyTimerDhcp(SceInt32, paf::ui::Handler *, paf::ui::Event *, void *ud)
{
	static_cast<WifiEasySetup *>(ud)->OnTimerDhcp();
}

static void onEasyTimerPppoe(SceInt32, paf::ui::Handler *, paf::ui::Event *, void *ud)
{
	static_cast<WifiEasySetup *>(ud)->OnTimerPppoe();
}

static void onEasyTimerProxy(SceInt32, paf::ui::Handler *, paf::ui::Event *, void *ud)
{
	static_cast<WifiEasySetup *>(ud)->OnTimerProxy();
}

static void onEasyTimerHttp(SceInt32, paf::ui::Handler *, paf::ui::Event *, void *ud)
{
	static_cast<WifiEasySetup *>(ud)->OnTimerHttp();
}

static void onEasyPopupClose(SceInt32 res, void *ud)
{
	static_cast<WifiEasySetup *>(ud)->OnConnMethodClose(res);
}

static void onEasyPopupSelect(int idx, const ShellPopupListItem *item, void *ud)
{
	(void)item;
	static_cast<WifiEasySetup *>(ud)->OnConnMethodSelect(idx);
}

static void onEasyCheckingCancel(SceInt32, SceInt32, void *ud)
{
	static_cast<WifiEasySetup *>(ud)->OnCheckingDialogCancel();
}

static int onEasyCheckingOpen(SceInt32, void *ud)
{
	static_cast<WifiEasySetup *>(ud)->OnCheckingDialogOpen();
	return 0;
}

int WifiEasyHttpTestJob::Run(void)
{
	SceInt32 res = m_owner->RunHttpTest();
	m_owner->OnHttpTestDone(res);
	return 0;
}

WifiEasySetup::WifiEasySetup()
{
	Reset();
	m_httpJob = NULL;
}

WifiEasySetup::~WifiEasySetup()
{
}

void WifiEasySetup::Reset(void)
{
	m_subState = 0;
	m_active = false;
	m_canceled = false;
	m_useProxy = false;
	m_cableSelected = false;
	m_openEditOnFinish = false;
	m_httpDone = 0;
	m_connectState = 0;
	m_state = 0;
	m_pppoeUser.clear();
	m_pppoePass.clear();
	m_retryFlags.clear();
	m_proxyServer.clear();
	m_proxyPort = -1;
	m_ipConfig = -1;
	m_timerId = -1;
	m_dialogId = -1;
	m_httpStatus = 0;
}

void WifiEasySetup::CloseAndFinish(void)
{
	if (m_dialogId >= 0) {
		wifiCloseDialog(m_dialogId);
		m_dialogId = -1;
	}
	WifiNetCtl::GetInstance()->ReleaseEthLock();
	if (wifiIsDolceSubMode()) {
		UIManager::closeAllPages();
	} else {
		const char *cur = SceSystemSettingsCore_0277BC7A();
		if (sce_paf_strncmp(cur, "page_wifi_saved_ap_menu_dolce", sce_paf_strlen("page_wifi_saved_ap_menu_dolce")) != 0)
			UIManager::backToPage(wifiGetPageName(WIFI_PAGE_SAVED_AP_MENU), false);
	}
	m_active = false;
}

void WifiEasySetup::OpenCheckingDialog(void)
{
	if (m_dialogId >= 0) {
		wifiCloseDialog(m_dialogId);
		m_dialogId = -1;
	}
	m_dialogId = wifiShowOkCancelDialog(paf::IDParam(0x66DD7E46u), onEasyCheckingCancel, true, this);
	SceCommonGuiDialog_B1BA8D9E(m_dialogId, onEasyCheckingOpen, this);
}

void WifiEasySetup::KillTimer(void)
{
	paf::ui::Widget *page = wifiGetCurrentPage();
	if (page != NULL) {
		SceInt32 timerId = (0x0100 << 16) | (m_timerId & 0xFFFF);
		if (page->m_map_t_listener.find(timerId) != page->m_map_t_listener.end()) {
			page->KillTimer(timerId);
			m_timerId = -1;
		}
	}
}

void WifiEasySetup::SetTimer(SceInt32 timerId)
{
	paf::ui::Widget *page = wifiGetCurrentPage();
	if (!page)
		return;
	KillTimer();
	paf::ui::HandlerCB fn = NULL;
	switch (timerId) {
	case 1: fn = onEasyTimerDhcp; break;
	case 2: fn = onEasyTimerPppoe; break;
	case 3: fn = onEasyTimerProxy; break;
	case 4: fn = onEasyTimerHttp; break;
	default: break;
	}
	m_timerId = timerId;
	paf::ui::EventCBListener *listener = new paf::ui::EventCBListener(fn, this);
	page->SetTimerListener((0x100 << 16) | (timerId & 0xFFFF), 15000.0f, listener);
}

void WifiEasySetup::ShowError(SceInt32 errCode)
{
	if (m_dialogId >= 0) {
		wifiCloseDialog(m_dialogId);
		m_dialogId = -1;
	}
	m_dialogId = wifiShowErrorDialog(paf::IDParam(0xC51AA4A4u), errCode, new WifiEasyErrorHandler(this), NULL);
}

void WifiEasySetup::ShowPppoeError(SceInt32 errCode, bool fatal)
{
	if (m_dialogId >= 0) {
		wifiCloseDialog(m_dialogId);
		m_dialogId = -1;
	}
	m_dialogId = wifiShowErrorDialog(paf::IDParam(0xC51AA4A4u), errCode, new WifiEasyPppoeErrorHandler(this, fatal), NULL);
}

void WifiEasySetup::ShowInternetError(SceInt32 errCode)
{
	if (m_dialogId >= 0) {
		wifiCloseDialog(m_dialogId);
		m_dialogId = -1;
	}
	m_dialogId = wifiShowErrorDialog(paf::IDParam(0x929BA9CEu), errCode, new WifiEasyInternetErrorHandler(this), NULL);
}

void WifiEasySetup::RegisterNetEvent(SceInt32 state)
{
	WifiNetCtlEventHandler *cb = NULL;
	switch (state) {
	case 1: case 2: case 5: case 6: case 8: case 9: case 14: case 17: case 20:
		cb = new WifiEasyNetEventAdapter(this, &WifiEasySetup::OnDisconnectEvent);
		break;
	case 7:
		cb = new WifiEasyNetEventAdapter(this, &WifiEasySetup::OnDhcpConnectEvent);
		break;
	case 10:
		cb = new WifiEasyNetEventAdapter(this, &WifiEasySetup::OnPppoeProbeEvent);
		break;
	case 11:
		cb = new WifiEasyNetEventAdapter(this, &WifiEasySetup::OnPppoeConnectEvent);
		break;
	case 15:
		cb = new WifiEasyNetEventAdapter(this, &WifiEasySetup::OnProxyConnectEvent);
		break;
	default:
		return;
	}
	WifiNetCtl::GetInstance()->SetInetHandler(cb);
}

void WifiEasySetup::ConnectDhcp(void)
{
	WifiNetActiveConfig cfg;
	sce_paf_memset(&cfg, 0, sizeof(cfg));
	cfg.device = 1;
	paf::wstring lan = wifiGetString(paf::IDParam(0xAA4C3F7Eu)); /* msg_lan_cable */
	paf::string utf8;
	paf::common::Utf16ToUtf8(lan, &utf8);
	sce_paf_memcpy(cfg.confName, utf8.c_str(), sizeof(cfg.confName));
	cfg.ipConfig = 0;
	cfg.dnsFlag = 0;
	cfg.reservedTail[103] = 1;

	RegisterNetEvent(7);
	SceInt32 ret = WifiNetCtl::GetInstance()->ConnectByTempConfig(&cfg);
	if (ret >= 0) {
		SetTimer(1);
		m_state = 7;
	} else {
		WifiNetCtl::GetInstance()->ClearInetHandler();
		ShowError(ret);
	}
}

void WifiEasySetup::OpenCableDialog(void)
{
	if (m_dialogId >= 0) {
		wifiCloseDialog(m_dialogId);
		m_dialogId = -1;
	}
	m_dialogId = wifiShowProgressDialogWithTemplate(paf::IDParam(0x25D12C74u), new WifiEasyCableHandler(this));
}

void WifiEasySetup::StartCableWatch(bool hasTimeout)
{
	if (!hasTimeout)
		OpenCableDialog();
	paf::ui::Handler *handler = hasTimeout ? wifiGetCurrentPage() : NULL;
	WifiNetCtl::GetInstance()->StartEthLinkWatch(handler, new WifiEasyLinkAdapter(this), this, 3000.0f);
	m_state = hasTimeout ? 4 : 3;
}

SceInt32 WifiEasySetup::Start(void)
{
	Reset();
	m_active = true;
	if (wifiIsDolceSubMode()) {
		SceInt32 ret = WifiNetCtl::GetInstance()->AcquireEthLock();
		if (ret >= 0) {
			OpenCheckingDialog();
			m_state = 1;
			return 1;
		}
		ShowError(ret);
		return ret;
	}
	if (wifiCheckEthLinkState() == 1) {
		ConnectDhcp();
		if (m_state == 7)
			OpenCheckingDialog();
		return m_state;
	}
	StartCableWatch(false);
	return m_state;
}

SceInt32 WifiEasySetup::Cancel(void)
{
	if (wifiIsDolceSubMode())
		WifiNetCtl::GetInstance()->SetEthIfMode(1);
	SceInt32 st = m_state;
	KillTimer();
	m_canceled = true;

	if (st == 1 || st == 2 || st == 5 || st == 6 || st == 8 || st == 9 || st == 17)
		return 1;

	switch (st) {
	case 3:
	case 4:
		WifiNetCtl::GetInstance()->StopEthLinkWatch();
		/* fallthrough */
	case 7:
	case 10:
	case 11:
	case 13:
	case 15:
	case 19: {
		RegisterNetEvent(20);
		SceInt32 ret = WifiNetCtl::GetInstance()->IsAdhocConnectedOrConnecting()
			? WifiNetCtl::GetInstance()->AdhocDisconnect()
			: WifiNetCtl::GetInstance()->InetDisconnect();
		if (ret < 0) {
			WifiNetCtl::GetInstance()->ClearInetHandler();
			ShowError(ret);
			return ret;
		}
		m_state = 20;
		return 20;
	}
	case 16:
		if (m_httpJob && m_httpDone == 0)
			m_httpJob->Cancel();
		m_state = 18;
		return 18;
	default:
		return 1;
	}
}

void WifiEasySetup::ConnectPppoe(bool probeOnly)
{
	WifiNetActiveConfig cfg;
	sce_paf_memset(&cfg, 0, sizeof(cfg));
	cfg.device = 1;
	paf::wstring lan = wifiGetString(paf::IDParam(0xAA4C3F7Eu));
	paf::string utf8;
	paf::common::Utf16ToUtf8(lan, &utf8);
	sce_paf_memcpy(cfg.confName, utf8.c_str(), sizeof(cfg.confName));
	cfg.ipConfig = 2;
	cfg.dnsFlag = 0;
	cfg.reservedTail[103] = 1;

	SceInt32 nextState;
	if (probeOnly) {
		nextState = 10;
		sce_paf_memcpy(cfg.authName, "userid", sizeof(cfg.authName));
		sce_paf_memcpy(cfg.authKey, "passwd", sizeof(cfg.authKey));
	} else {
		nextState = 11;
		paf::string utf8, utf8Pass;
		paf::common::Utf16ToUtf8(m_pppoeUser, &utf8);
		paf::common::Utf16ToUtf8(m_pppoePass, &utf8Pass);
		sce_paf_memcpy(cfg.authName, utf8.c_str(), sizeof(cfg.authName));
		sce_paf_memcpy(cfg.authKey, utf8Pass.c_str(), sizeof(cfg.authKey));
	}

	RegisterNetEvent(nextState);
	SceInt32 ret = WifiNetCtl::GetInstance()->ConnectByTempConfig(&cfg);
	if (ret >= 0) {
		SetTimer(2);
		m_state = nextState;
	} else {
		WifiNetCtl::GetInstance()->ClearInetHandler();
		if (probeOnly) {
			m_state = 0;
			if (m_dialogId >= 0) {
				wifiCloseDialog(m_dialogId);
				m_dialogId = -1;
			}
			m_active = false;
			m_openEditOnFinish = true;
			UIManager::open("wifi_saved_ap_edit.xml", NULL, 0);
		} else {
			ShowPppoeError(ret, true);
		}
	}
}

void WifiEasySetup::SetPppoeAndConnect(const paf::wstring &user, const paf::wstring &pass)
{
	{
		paf::wstring tmp(user);
		m_pppoeUser = tmp;
	}
	{
		paf::wstring tmp(pass);
		m_pppoePass = tmp;
	}
	ConnectPppoe(false);
	if (m_state == 11)
		OpenCheckingDialog();
}

void WifiEasySetup::SetProxyAndTest(const paf::wstring &server, SceInt32 port)
{
	if (!server.empty() || port > 0) {
		paf::wstring tmp(server);
		m_proxyServer = tmp;
		m_proxyPort = port;
		m_useProxy = true;
	} else {
		m_useProxy = false;
	}
	OpenCheckingDialog();
	m_state = 14;
}

void WifiEasySetup::ConnectWithProxy(void)
{
	WifiNetActiveConfig cfg;
	sce_paf_memset(&cfg, 0, sizeof(cfg));
	cfg.device = 1;
	paf::wstring lan = wifiGetString(paf::IDParam(0xAA4C3F7Eu));
	paf::string utf8;
	paf::common::Utf16ToUtf8(lan, &utf8);
	sce_paf_memcpy(cfg.confName, utf8.c_str(), sizeof(cfg.confName));
	cfg.ipConfig = 0;
	cfg.dnsFlag = 0;
	if (m_useProxy) {
		paf::string srv;
		paf::common::Utf16ToUtf8(m_proxyServer, &srv);
		sce_paf_memcpy(cfg.httpProxyServer, srv.c_str(), sizeof(cfg.httpProxyServer));
		cfg.httpProxyPort = m_proxyPort;
		cfg.httpProxyFlag = 1;
	}

	RegisterNetEvent(15);
	SceInt32 ret = WifiNetCtl::GetInstance()->ConnectByTempConfig(&cfg);
	if (ret >= 0) {
		SetTimer(3);
		m_state = 15;
	} else {
		WifiNetCtl::GetInstance()->ClearInetHandler();
		ShowError(ret);
	}
}

SceInt32 WifiEasySetup::StartHttpTestJob(void)
{
	if (m_canceled)
		return 0;
	m_httpJob = new WifiEasyHttpTestJob(this);
	if (!m_httpJob)
		return WIFI_ERR_NO_MEMORY;
	m_httpDone = 0;
	paf::common::SharedPtr<paf::job::JobItem> item(m_httpJob);
	WifiJobQueueMgr::GetInstance()->GetQueue(1)->Enqueue(item);
	SetTimer(4);
	m_state = 16;
	return 0;
}

SceInt32 WifiEasySetup::SaveEthConfig(void)
{
	WifiNetRegConfig cfg;
	sce_paf_memset(&cfg, 0, sizeof(cfg));
	SceInt32 ret = wifiNetCtlLoadConfig();
	if (ret != 0)
		return ret;

	SceInt32 proxyFlag = 0;
	cfg.confFlag = 1;
	if (m_ipConfig == 2) {
		paf::string utf8, utf8Pass;
		paf::common::Utf16ToUtf8(m_pppoeUser, &utf8);
		paf::common::Utf16ToUtf8(m_pppoePass, &utf8Pass);
		wifiRegSetStr("/CONFIG/NET/ETH", "/IP/auth_name", utf8.c_str());
		wifiRegSetStr("/CONFIG/NET/ETH", "/IP/auth_key", utf8Pass.c_str());
		sce_paf_memcpy(cfg.authName, utf8.c_str(), utf8.size() + 1);
		sce_paf_memcpy(cfg.authKey, utf8Pass.c_str(), utf8Pass.size() + 1);
	} else if (!m_proxyServer.empty() && m_proxyPort >= 0) {
		paf::string srv;
		paf::common::Utf16ToUtf8(m_proxyServer, &srv);
		wifiRegSetStr("/CONFIG/NET/ETH", "/APP/http_proxy_server", srv.c_str());
		wifiRegSetInt("/CONFIG/NET/ETH", "/APP/http_proxy_port", m_proxyPort);
		sce_paf_memcpy(cfg.httpProxyServer, srv.c_str(), srv.size() + 1);
		proxyFlag = 1;
		cfg.httpProxyPort = m_proxyPort;
	}

	wifiRegSetInt("/CONFIG/NET/ETH", "/IP/ip_config", m_ipConfig);
	wifiRegSetInt("/CONFIG/NET/ETH", "/IP/dns_flag", 0);
	wifiRegSetInt("/CONFIG/NET/ETH", "/APP/http_proxy_flag", proxyFlag);
	cfg.ipConfig = m_ipConfig;
	cfg.dnsFlag = 0;
	cfg.httpProxyFlag = proxyFlag;
	if (wifiIsDolceSubMode())
		wifiRegSetInt("/CONFIG/NET/ETH", "/COMMON/config_done", 1);
	return wifiNetCtlSaveConfig((SceInt32)&cfg);
}

void WifiEasySetup::OpenConnectionMethodPopup(void)
{
	if (m_dialogId >= 0) {
		wifiCloseDialog(m_dialogId);
		m_dialogId = -1;
	}
	ShellPopupListParam param(0, wifiGetPlugin());
	param.title = wifiGetString(paf::IDParam(0x3654751Eu)); /* msg_connection_method */
	param.SetCloseCallback(onEasyPopupClose, this);
	param.SetSelectCallback(onEasyPopupSelect, this);
	param.texts.push_back(paf::wstring(wifiGetString(paf::IDParam(0x33403E53u)))); /* Use a LAN Cable */
	param.texts.push_back(paf::wstring(wifiGetString(paf::IDParam(0x6E587E9Du)))); /* Use Wi-Fi */
	param.texts.push_back(paf::wstring(wifiGetString(paf::IDParam(0x52D634EDu)))); /* Set Later */
	shellPopupListOpen(&param, 0, 0);
}

void WifiEasySetup::OnConnMethodClose(SceInt32 res)
{
	if (res < 0 && !m_cableSelected) {
		WifiNetCtl::GetInstance()->SetEthIfMode(1);
		CloseAndFinish();
	}
}

void WifiEasySetup::OnConnMethodSelect(SceInt32 idx)
{
	if (idx == 0) {
		m_cableSelected = true;
		StartCableWatch(false);
		WifiNetCtl::GetInstance()->SetEthIfMode(4);
	} else if (idx == 1) {
		WifiNetCtl::GetInstance()->SetEthIfMode(3);
		CloseAndFinish();
	} else if (idx == 2) {
		WifiNetCtl::GetInstance()->SetEthIfMode(2);
		CloseAndFinish();
	}
}

void WifiEasySetup::OnCheckingDialogOpen(void)
{
	if (m_state == 1 || m_state == 5 || m_state == 14) {
		RegisterNetEvent(m_state);
		SceInt32 ret = WifiNetCtl::GetInstance()->IsAdhocConnectedOrConnecting()
			? WifiNetCtl::GetInstance()->AdhocDisconnect()
			: WifiNetCtl::GetInstance()->InetDisconnect();
		if (ret < 0) {
			WifiNetCtl::GetInstance()->ClearInetHandler();
			ShowError(ret);
		}
	}
}

void WifiEasySetup::OnCheckingDialogCancel(void)
{
	if (m_dialogId >= 0) {
		wifiCloseDialog(m_dialogId);
		m_dialogId = -1;
	}
	Cancel();
}

void WifiEasySetup::OnPppoeErrorClose(bool fatal)
{
	if (fatal) {
		CloseAndFinish();
		return;
	}
	RegisterNetEvent(9);
	SceInt32 ret = WifiNetCtl::GetInstance()->IsAdhocConnectedOrConnecting()
		? WifiNetCtl::GetInstance()->AdhocDisconnect()
		: WifiNetCtl::GetInstance()->InetDisconnect();
	if (ret >= 0) {
		m_state = 9;
	} else {
		WifiNetCtl::GetInstance()->ClearInetHandler();
		ShowError(ret);
	}
}

void WifiEasySetup::OnCableLinkEvent(SceInt32 result)
{
	if (m_canceled)
		return;
	if (m_state == 4) {
		if (result == 0) {
			if (wifiIsDolceSubMode())
				WifiNetCtl::GetInstance()->SetEthIfMode(4);
			ConnectDhcp();
		} else if (result == 1) {
			if (wifiIsDolceSubMode())
				OpenConnectionMethodPopup();
			else
				StartCableWatch(false);
		} else {
			ShowError(result);
		}
	} else {
		if (m_dialogId >= 0) {
			wifiCloseDialog(m_dialogId);
			m_dialogId = -1;
		}
		if (wifiIsDolceSubMode())
			WifiNetCtl::GetInstance()->SetEthIfMode(4);
		ConnectDhcp();
		if (m_state == 7)
			OpenCheckingDialog();
	}
}

void WifiEasySetup::OnDisconnectEvent(SceInt32 eventType)
{
	if (eventType != 3)
		return;
	WifiNetCtl::GetInstance()->ClearInetHandler();
	if (m_canceled) {
		CloseAndFinish();
		return;
	}
	switch (m_state) {
	case 1:
		StartCableWatch(true);
		break;
	case 5:
		ConnectDhcp();
		break;
	case 8:
		ConnectPppoe(true);
		break;
	case 9:
		m_state = 0;
		if (m_dialogId >= 0) {
			wifiCloseDialog(m_dialogId);
			m_dialogId = -1;
		}
		m_active = false;
		m_openEditOnFinish = true;
		UIManager::open("wifi_saved_ap_edit.xml", NULL, 0);
		break;
	case 14:
		ConnectWithProxy();
		break;
	case 17:
	case 20:
		CloseAndFinish();
		break;
	default:
		break;
	}
}

bool WifiEasySetup::CheckDhcpInfo(void)
{
	char buf[256];
	sce_paf_memset(buf, 0, sizeof(buf));
	for (SceInt32 code = 15; code <= 18; ++code) {
		if (WifiNetCtl::GetInstance()->GetInfo(code, buf) < 0)
			return false;
	}
	paf::wstring ws;
	paf::common::Utf8ToUtf16(buf, &ws);
	if (!wifiValidateText(ws, 2))
		return false;
	m_ipConfig = 0;
	return true;
}

void WifiEasySetup::OnDhcpConnectEvent(SceInt32 eventType)
{
	if (eventType != 2)
		return;
	WifiNetCtl::GetInstance()->ClearInetHandler();
	KillTimer();
	if (m_canceled)
		return;

	SceInt32 errCode = 0;
	SceInt32 ret = WifiNetCtl::GetInstance()->GetResult(2, &errCode);
	bool ok = false;
	if (ret >= 0) {
		ok = CheckDhcpInfo();
		if (ok) {
			m_useProxy = false;
			ret = StartHttpTestJob();
		}
	}
	if (ret < 0 || !ok) {
		RegisterNetEvent(8);
		SceInt32 dret = WifiNetCtl::GetInstance()->IsAdhocConnectedOrConnecting()
			? WifiNetCtl::GetInstance()->AdhocDisconnect()
			: WifiNetCtl::GetInstance()->InetDisconnect();
		if (dret >= 0) {
			m_state = 8;
		} else {
			WifiNetCtl::GetInstance()->ClearInetHandler();
			ShowError(dret);
		}
	}
}

void WifiEasySetup::OnPppoeProbeEvent(SceInt32 eventType)
{
	if (eventType != 2)
		return;
	WifiNetCtl::GetInstance()->ClearInetHandler();
	KillTimer();
	if (m_canceled)
		return;

	SceInt32 errCode = 0;
	if (WifiNetCtl::GetInstance()->GetResult(2, &errCode) == 0 &&
	    (errCode == 0 ||
	     errCode == (SceInt32)0x80411412 ||
	     errCode == (SceInt32)0x8041140D ||
	     errCode == (SceInt32)0x8041140F ||
	     errCode == (SceInt32)0x80411410 ||
	     errCode == (SceInt32)0x80411411)) {
		if (m_dialogId >= 0) {
			wifiCloseDialog(m_dialogId);
			m_dialogId = -1;
		}
		UIManager::open("wifi_easy_settings.xml", "page_easy_pppoe", 0);
		m_state = 13;
	} else {
		RegisterNetEvent(9);
		SceInt32 dret = WifiNetCtl::GetInstance()->IsAdhocConnectedOrConnecting()
			? WifiNetCtl::GetInstance()->AdhocDisconnect()
			: WifiNetCtl::GetInstance()->InetDisconnect();
		if (dret >= 0) {
			m_state = 9;
		} else {
			WifiNetCtl::GetInstance()->ClearInetHandler();
			ShowError(dret);
		}
	}
}

bool WifiEasySetup::CheckPppoeInfo(void)
{
	char buf[256];
	sce_paf_memset(buf, 0, sizeof(buf));
	for (SceInt32 code = 15; code <= 18; ++code) {
		if (WifiNetCtl::GetInstance()->GetInfo(code, buf) < 0)
			return false;
	}
	{
		paf::common::EncodedString enc;
		ScePafMisc_C11CB5E4(&enc, buf, 1);
		paf::wstring ws = ScePafMisc_1BE491D4(&enc);
		bool ok = wifiValidateText(ws, 2);
		ScePafMisc_B45A7521(&enc);
		if (!ok)
			return false;
	}
	{
		paf::common::EncodedString enc;
		ScePafMisc_C11CB5E4(&enc, buf, 1);
		paf::wstring ws = ScePafMisc_1BE491D4(&enc);
		bool ok = wifiValidateText(ws, 2);
		ScePafMisc_B45A7521(&enc);
		if (!ok)
			return false;
	}
	m_ipConfig = 2;
	return true;
}

void WifiEasySetup::OnPppoeConnectEvent(SceInt32 eventType)
{
	if (eventType != 2)
		return;
	WifiNetCtl::GetInstance()->ClearInetHandler();
	KillTimer();
	if (m_canceled)
		return;

	SceInt32 errCode = 0;
	SceInt32 ret = WifiNetCtl::GetInstance()->GetResult(2, &errCode);
	bool ok = false;
	if (ret == 0) {
		if (errCode >= 0) {
			ok = CheckPppoeInfo();
			if (ok) {
				m_useProxy = false;
				ret = StartHttpTestJob();
			}
		} else {
			ret = errCode;
		}
	}
	if (ret >= 0) {
		if (!ok) {
			RegisterNetEvent(9);
			SceInt32 dret = WifiNetCtl::GetInstance()->IsAdhocConnectedOrConnecting()
				? WifiNetCtl::GetInstance()->AdhocDisconnect()
				: WifiNetCtl::GetInstance()->InetDisconnect();
			if (dret >= 0) {
				m_state = 9;
			} else {
				WifiNetCtl::GetInstance()->ClearInetHandler();
				ShowError(dret);
			}
		}
	} else {
		if (m_dialogId >= 0) {
			wifiCloseDialog(m_dialogId);
			m_dialogId = -1;
		}
		ShowPppoeError(errCode, false);
	}
}

void WifiEasySetup::OnProxyConnectEvent(SceInt32 eventType)
{
	if (eventType != 2)
		return;
	WifiNetCtl::GetInstance()->ClearInetHandler();
	KillTimer();
	if (m_canceled)
		return;

	SceInt32 errCode = 0;
	SceInt32 ret = WifiNetCtl::GetInstance()->GetResult(2, &errCode);
	if (ret >= 0)
		ret = StartHttpTestJob();
	if (ret < 0)
		ShowError(ret);
}

bool WifiEasySetup::CheckGatewayInfo(void)
{
	char buf[256];
	sce_paf_memset(buf, 0, sizeof(buf));
	for (SceInt32 code = 16; code <= 18; ++code) {
		if (WifiNetCtl::GetInstance()->GetInfo(code, buf) < 0)
			return false;
	}
	paf::wstring ws;
	paf::common::Utf8ToUtf16(buf, &ws);
	return wifiValidateText(ws, 2);
}

void WifiEasySetup::OnTimerDhcp(void)
{
	RegisterNetEvent(8);
	SceInt32 ret = WifiNetCtl::GetInstance()->IsAdhocConnectedOrConnecting()
		? WifiNetCtl::GetInstance()->AdhocDisconnect()
		: WifiNetCtl::GetInstance()->InetDisconnect();
	if (ret >= 0) {
		m_state = 8;
	} else {
		WifiNetCtl::GetInstance()->ClearInetHandler();
		ShowError(ret);
	}
}

void WifiEasySetup::OnTimerPppoe(void)
{
	RegisterNetEvent(9);
	SceInt32 ret = WifiNetCtl::GetInstance()->IsAdhocConnectedOrConnecting()
		? WifiNetCtl::GetInstance()->AdhocDisconnect()
		: WifiNetCtl::GetInstance()->InetDisconnect();
	if (ret >= 0) {
		m_state = 9;
	} else {
		WifiNetCtl::GetInstance()->ClearInetHandler();
		ShowError(ret);
	}
}

void WifiEasySetup::OnTimerHttp(void)
{
	if (m_httpJob && m_httpDone == 0)
		m_httpJob->Cancel();
	m_state = 0;
}

void WifiEasySetup::OnTimerProxy(void)
{
	if (m_dialogId >= 0) {
		wifiCloseDialog(m_dialogId);
		m_dialogId = -1;
	}
	UIManager::open("wifi_easy_settings.xml", "page_easy_proxy", 0);
	m_state = 19;
}

SceInt32 WifiEasySetup::RunHttpTest(void)
{
	paf::http::Client::Param param;
	paf::http::Client client(param);
	paf::http::Transaction tx(client);

	paf::string url;
	SceInt32 ret = ScePafMisc_A86A5D0E(&tx, url.c_str(), "GET", NULL);
	if (ret != 0)
		return ret;
	ret = tx.SendRequest(NULL, 0);
	if (ret != 0)
		return ret;
	SceInt32 statusCode = 0;
	ret = tx.GetStatusCode(statusCode);
	if (ret == 0 && statusCode != 200)
		ret = (SceInt32)0x80102328;
	return ret;
}

void WifiEasySetup::OnHttpTestDone(SceInt32 result)
{
	m_httpDone = 1;
	m_state = 0;
	if (m_dialogId >= 0) {
		wifiCloseDialog(m_dialogId);
		m_dialogId = -1;
	}
	KillTimer();

	if (m_canceled) {
		RegisterNetEvent(20);
		SceInt32 ret = WifiNetCtl::GetInstance()->IsAdhocConnectedOrConnecting()
			? WifiNetCtl::GetInstance()->AdhocDisconnect()
			: WifiNetCtl::GetInstance()->InetDisconnect();
		if (ret < 0) {
			WifiNetCtl::GetInstance()->ClearInetHandler();
			ShowError(ret);
		}
		return;
	}

	if (result >= 0 && CheckGatewayInfo()) {
		SceInt32 sret = SaveEthConfig();
		if (sret >= 0) {
			if (wifiIsDolceSubMode()) {
				WifiNetCtl::GetInstance()->ReleaseEthLock();
				UIManager::closeAllPages();
			} else {
				UIManager::open("wifi_easy_settings.xml", "page_easy_complete", 0);
			}
			m_active = false;
		} else {
			ShowError(sret);
		}
	} else {
		const char *cur = SceSystemSettingsCore_0277BC7A();
		if (sce_paf_strncmp(cur, "page_easy_proxy", sce_paf_strlen("page_easy_proxy")) != 0) {
			UIManager::open("wifi_easy_settings.xml", "page_easy_proxy", 0);
			m_state = 19;
		} else {
			ShowInternetError(result);
		}
	}
}

void WifiEasySetup::OnCableDialogClose(void)
{
	if (m_dialogId >= 0) {
		wifiCloseDialog(m_dialogId);
		m_dialogId = -1;
	}
	Cancel();
}

void WifiEasySetup::OnErrorDialogClose(void)
{
	if (m_dialogId >= 0) {
		wifiCloseDialog(m_dialogId);
		m_dialogId = -1;
	}
}

void WifiEasySetup::OnInternetErrorClose(void)
{
	if (m_dialogId >= 0) {
		wifiCloseDialog(m_dialogId);
		m_dialogId = -1;
	}
	const char *cur = SceSystemSettingsCore_0277BC7A();
	if (sce_paf_strncmp(cur, "page_easy_proxy", sce_paf_strlen("page_easy_proxy")) != 0)
		UIManager::open("wifi_easy_settings.xml", "page_easy_proxy", 0);
	m_state = 19;
}

} /* namespace */

SceInt32 wifiEasySetupInit(void)
{
	g_easySetup = new WifiEasySetup();
	if (!g_easySetup)
		return -1;
	g_easySetup->Reset();
	return 0;
}

void wifiEasySetupTerm(void)
{
	if (g_easySetup) {
		delete g_easySetup;
		g_easySetup = NULL;
	}
}

SceInt32 wifiEasySetupStart(void)
{
	return g_easySetup ? g_easySetup->Start() : -1;
}

SceInt32 wifiEasySetupCancel(void)
{
	return g_easySetup ? g_easySetup->Cancel() : -1;
}

void wifiEasySetupSetPppoe(const paf::wstring &user, const paf::wstring &pass)
{
	if (g_easySetup)
		g_easySetup->SetPppoeAndConnect(user, pass);
}

void wifiEasySetupSetProxy(const paf::wstring &server, SceInt32 port)
{
	if (g_easySetup)
		g_easySetup->SetProxyAndTest(server, port);
}

bool wifiEasySetupConsumeOpenEditFlag(void)
{
	if (g_easySetup && g_easySetup->m_openEditOnFinish) {
		g_easySetup->m_openEditOnFinish = false;
		return true;
	}
	return false;
}
