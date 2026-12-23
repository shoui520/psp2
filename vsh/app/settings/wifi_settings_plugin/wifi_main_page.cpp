#include "wifi_settings_internal.h"

extern "C" {
}

namespace {

static const char *const kSavedApIds[30] = {
	"link_saved_ap_01", "link_saved_ap_02", "link_saved_ap_03", "link_saved_ap_04", "link_saved_ap_05",
	"link_saved_ap_06", "link_saved_ap_07", "link_saved_ap_08", "link_saved_ap_09", "link_saved_ap_10",
	"link_saved_ap_11", "link_saved_ap_12", "link_saved_ap_13", "link_saved_ap_14", "link_saved_ap_15",
	"link_saved_ap_16", "link_saved_ap_17", "link_saved_ap_18", "link_saved_ap_19", "link_saved_ap_20",
	"link_saved_ap_21", "link_saved_ap_22", "link_saved_ap_23", "link_saved_ap_24", "link_saved_ap_25",
	"link_saved_ap_26", "link_saved_ap_27", "link_saved_ap_28", "link_saved_ap_29", "link_saved_ap_30"
};

static const char *const kScannedApIds[10] = {
	"btn_scanned_ap_01", "btn_scanned_ap_02", "btn_scanned_ap_03", "btn_scanned_ap_04", "btn_scanned_ap_05",
	"btn_scanned_ap_06", "btn_scanned_ap_07", "btn_scanned_ap_08", "btn_scanned_ap_09", "btn_scanned_ap_10"
};

static SceInt32 g_passwordDialogOpen = 0;

static paf::wstring formatPercent1(const wchar_t *fmt, const wchar_t *arg)
{
	paf::wstring out;
	if (!fmt)
		return out;
	const wchar_t *p = fmt;
	while (*p) {
		if (p[0] == L'%' && p[1] == L'1') {
			if (arg)
				out.append(arg);
			p += 2;
		} else {
			out.append(1, *p);
			++p;
		}
	}
	return out;
}

class WifiMainSimpleErrHandler : public CommonGuiDialogHandler {
public:
	virtual ~WifiMainSimpleErrHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button) { (void)button; wifiCloseCommonDialog(value); }
};

class WifiMainPageHandler : public WifiPageHandlerBase {
public:
	WifiMainPageHandler();
	virtual ~WifiMainPageHandler();

	virtual SceInt32 onPageOpen(const char *pageId);
	virtual void onPageClose(const char *pageId);
	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible);
	virtual SceInt32 onGetValue(const char *elementId, void *value);
	virtual SceInt32 onElementCreated(const char *elementId, void *element);
	virtual SceInt32 onElementSelect(const char *elementId, const char *value, void *arg);
	virtual void onEvent(void *event);
	virtual void onInit(void);

	void OnErrorDialogClose(void);
	void OnInetEvent(SceInt32 eventType);
	void OnAdhocEvent(SceInt32 eventType);
	void OnWaitDialogCancel(SceInt32 dialogId);
	SceInt32 OnWaitDialogOpen(SceInt32 dialogId);
	static SceInt32 OnWaitDialogOpenCb(SceInt32 dialogId, void *userData);

private:
	class ErrResumeHandler : public CommonGuiDialogHandler {
	public:
		explicit ErrResumeHandler(WifiMainPageHandler *owner) : m_owner(owner) {}
		virtual ~ErrResumeHandler() {}
		virtual void operator()(SceInt32 value, SceInt32 button)
		{
			(void)button;
			wifiCloseCommonDialog(value);
			m_owner->OnErrorDialogClose();
		}
	private:
		WifiMainPageHandler *m_owner;
	};

	class NetEventAdapter : public WifiNetCtlEventHandler {
	public:
		typedef void (WifiMainPageHandler::*Method)(SceInt32);
		NetEventAdapter(WifiMainPageHandler *owner, Method method) : m_owner(owner), m_method(method) {}
		virtual ~NetEventAdapter() {}
		virtual void OnEvent(SceInt32 ev, SceInt32) { (m_owner->*m_method)(ev); }
	private:
		WifiMainPageHandler *m_owner;
		Method m_method;
	};

	void KillStatusTimer(void);
	void KillScanTimer(void);
	void KillConnTimeoutTimer(void);
	void StartScanTimer(void);
	void StartStatusTimer(float ms);
	void StartConnTimeoutTimer(float ms);
	SceInt32 OpenPasswordDialogForSelectedAp(SceInt32 *outOpened);
	SceInt32 SaveScannedApToRegistry(bool hasKey);
	void RefreshConnectionStatusText(void);
	void ApplyStatusDescription(void *element);
	SceInt32 StartConnectFlow(void);
	SceInt32 StartTempConnect(void);
	void RegisterNetHandlers(void);
	void RefreshAll(void);
	inline void __attribute__((always_inline)) ShowMaxApDialog(void);

	static void DisableAllApElements(void);
	static void EnableSavedApElements(void);
	static void EnableAllApElements(void);

	static void OnScanStartCb(SceInt32 ret, void *ud);
	static void OnScanFinishCb(SceInt32 ret, void *ud);
	static void OnScanTimerStatic(SceInt32, paf::ui::Handler *, paf::ui::Event *, void *);
	static void OnStatusTimerStatic(SceInt32, paf::ui::Handler *h, paf::ui::Event *, void *ud);
	static void OnConnTimeoutStatic(SceInt32, paf::ui::Handler *, paf::ui::Event *, void *ud);

	static void OnPwBeginEdit(SceInt32, paf::ui::Handler *h, paf::ui::Event *, void *ud);
	static void OnPwEndEdit(SceInt32, paf::ui::Handler *h, paf::ui::Event *, void *ud);
	static void OnPwEnter(SceInt32, paf::ui::Handler *h, paf::ui::Event *, void *ud);
	static void OnPwTextChange(SceInt32, paf::ui::Handler *h, paf::ui::Event *, void *);
	static void OnPwOk(SceInt32, paf::ui::Handler *, paf::ui::Event *, void *ud);
	static void OnPwCancel(SceInt32, paf::ui::Handler *, paf::ui::Event *, void *);
	static void OnPwCheckBox(SceInt32, paf::ui::Handler *h, paf::ui::Event *, void *);

	WifiApInfo *m_selectedAp;          /* +0x04 */
	paf::wstring m_password;           /* +0x08 */
	paf::wstring m_statusText;         /* +0x14 */
	paf::ui::Widget *m_pageWidget;     /* +0x20 */
	SceInt32 m_newConfIndex;           /* +0x24 */
	SceInt32 m_statusTimerRunning;     /* +0x28 */
	SceInt32 m_connectState;           /* +0x2c */
	SceInt32 m_waitDialogId;           /* +0x30 */
	SceInt32 m_pwEditState;            /* +0x34 */
	paf::ui::BusyIndicator *m_busy;    /* +0x38 */
};

WifiMainPageHandler::WifiMainPageHandler()
	: m_selectedAp(NULL)
	, m_pageWidget(NULL)
	, m_newConfIndex(0)
	, m_statusTimerRunning(0)
	, m_connectState(0)
	, m_waitDialogId(-1)
	, m_pwEditState(0)
	, m_busy(NULL)
{
	g_passwordDialogOpen = 0;
}

WifiMainPageHandler::~WifiMainPageHandler()
{
	m_busy = NULL;
}

void WifiMainPageHandler::KillStatusTimer(void)
{
	if (m_pageWidget) {
		SceInt32 timerId = 0x01000002;
		if (m_pageWidget->m_map_t_listener.find(timerId) != m_pageWidget->m_map_t_listener.end())
			m_pageWidget->KillTimer(timerId);
	}
	m_statusTimerRunning = 0;
}

void WifiMainPageHandler::KillScanTimer(void)
{
	if (m_pageWidget) {
		SceInt32 timerId = 0x01000001;
		if (m_pageWidget->m_map_t_listener.find(timerId) != m_pageWidget->m_map_t_listener.end())
			m_pageWidget->KillTimer(timerId);
		wifiSetScanPhase(4);
	}
}

void WifiMainPageHandler::KillConnTimeoutTimer(void)
{
	if (m_pageWidget) {
		SceInt32 timerId = 0x01000003;
		if (m_pageWidget->m_map_t_listener.find(timerId) != m_pageWidget->m_map_t_listener.end())
			m_pageWidget->KillTimer(timerId);
	}
}

void WifiMainPageHandler::StartScanTimer(void)
{
	if (!m_pageWidget)
		return;
	SceInt32 timerId = 0x01000001;
	if (m_pageWidget->m_map_t_listener.find(timerId) == m_pageWidget->m_map_t_listener.end()) {
		wifiSetScanPhase(0);
		m_pageWidget->SetTimerListener(
			timerId, 10000.0f, new paf::ui::EventCBListener(OnScanTimerStatic, this));
	}
}

void WifiMainPageHandler::StartStatusTimer(float ms)
{
	if (!m_pageWidget)
		return;
	SceInt32 timerId = 0x01000002;
	if (m_pageWidget->m_map_t_listener.find(timerId) == m_pageWidget->m_map_t_listener.end()) {
		m_statusTimerRunning = 1;
		m_pageWidget->SetTimerListener(
			timerId, ms, new paf::ui::EventCBListener(OnStatusTimerStatic, this));
	}
}

void WifiMainPageHandler::StartConnTimeoutTimer(float ms)
{
	if (!m_pageWidget)
		return;
	SceInt32 timerId = 0x01000003;
	if (m_pageWidget->m_map_t_listener.find(timerId) == m_pageWidget->m_map_t_listener.end()) {
		m_pageWidget->SetTimerListener(
			timerId, ms, new paf::ui::EventCBListener(OnConnTimeoutStatic, this));
	}
}

void WifiMainPageHandler::ShowMaxApDialog(void)
{
	CommonGuiMessageDialogParam param;
	param.message = wifiGetString(paf::IDParam(0x86672A8Du)); /* You can only save %1 access points... */
	param.title.args.push_back(paf::wstring(L"30"));
	wifiOpenMessageDialog(&param, new ErrResumeHandler(this), NULL);
}

SceInt32 WifiMainPageHandler::OpenPasswordDialogForSelectedAp(SceInt32 *outOpened)
{
	*outOpened = 0;
	if (wifiIsRegionJapan() && m_selectedAp->confType == 1) {
		paf::common::Utf8ToUtf16(
			"3da3c1c0eaf40bb509317fb58f54c461b67928808bf2d596af8a7a85649f5b08", &m_password);
		KillScanTimer();
		KillStatusTimer();
		return 0;
	}

	SceInt32 sec = m_selectedAp->security;
	if (sec == 1 || sec == 2) {
		SceUInt32 secId = (sec == 1) ? 0x6A8F019Fu : 0xD693B4EEu;
		SceUInt32 maxLen = (sec == 1) ? 26 : 64;
		SceInt32 ret = wifiOpenPasswordDialog(
			paf::IDParam(0x8C361518u), /* msg_ap_password_enter */
			paf::IDParam(secId),
			m_selectedAp->ssid,
			&m_password,
			1, maxLen, false,
			OnPwBeginEdit, OnPwEndEdit, OnPwEnter, OnPwTextChange, OnPwOk, OnPwCancel, OnPwCheckBox,
			this);
		if (ret >= 0) {
			*outOpened = 1;
			KillScanTimer();
			KillStatusTimer();
			g_passwordDialogOpen = 1;
		}
		return ret;
	}

	if (sec == 0) {
		KillScanTimer();
		KillStatusTimer();
	}
	return 0;
}

SceInt32 WifiMainPageHandler::SaveScannedApToRegistry(bool hasKey)
{
	paf::wstring wssid;
	paf::common::Utf8ToUtf16(m_selectedAp->ssid, &wssid);
	if (!wifiValidateText(wssid, 5))
		return (SceInt32)0x80102304;

	SceInt32 freeIdx = wifiApListLoadFromRegistry(0);
	if (freeIdx < 0)
		return (SceInt32)0x80102305;

	WifiNetRegConfig cfg;
	sce_paf_memset(&cfg, 0, sizeof(cfg));
	m_newConfIndex = freeIdx + 1;
	cfg.configId = freeIdx + 1;

	const char *regPath = wifiGetNetRegPath((SceUInt32)freeIdx);
	m_selectedAp->regPath = regPath;
	m_selectedAp->confIndex = m_newConfIndex;

	SceInt32 ret = wifiRegDeleteDir(regPath);
	if (ret != 0)
		return ret;

	ret = wifiRegSetSsid(regPath, "/WIFI/ssid", m_selectedAp->ssid);
	sce_paf_memcpy(cfg.ssid, m_selectedAp->ssid, sizeof(cfg.ssid));
	if (ret != 0)
		return ret;

	char confName[65];
	sce_paf_memset(confName, 0, sizeof(confName));
	if (wifiIsRegionJapan() && m_selectedAp->confType == 1) {
		paf::wstring spot = wifiGetString(paf::IDParam(0xEC126CA9u)); /* msg_psspot */
		paf::string utf8;
		paf::common::Utf16ToUtf8(spot, &utf8);
		sce_paf_memcpy(confName, utf8.c_str(), sizeof(confName));
	} else {
		sce_paf_memcpy(confName, m_selectedAp->ssid, sce_paf_strlen(m_selectedAp->ssid));
	}

	ret = wifiRegSetStr(regPath, "/COMMON/conf_name", confName);
	sce_paf_memcpy(cfg.confName, confName, sizeof(cfg.confName));
	if (ret != 0)
		return ret;
	sce_paf_memcpy(m_selectedAp->confName, confName, sizeof(m_selectedAp->confName));

	ret = wifiRegSetInt(regPath, "/WIFI/wifi_security", m_selectedAp->security);
	cfg.wifiSecurity = m_selectedAp->security;
	if (ret != 0)
		return ret;

	paf::string key8;
	paf::common::Utf16ToUtf8(m_password, &key8);
	if (hasKey) {
		if (m_selectedAp->security == 2) {
			ret = wifiRegSetStr(regPath, "/WIFI/wpa_key", key8.c_str());
			sce_paf_memcpy(cfg.wpaKey, key8.c_str(), sizeof(cfg.wpaKey));
		} else if (m_selectedAp->security == 1) {
			ret = wifiRegSetStr(regPath, "/WIFI/wep_key", key8.c_str());
			sce_paf_memcpy(cfg.wepKey, key8.c_str(), sizeof(cfg.wepKey));
		}
		if (ret != 0)
			return ret;
	}

	sce_paf_memcpy(m_selectedAp->key, key8.c_str(), key8.size());

	ret = wifiRegSetInt(regPath, "/COMMON/conf_type", m_selectedAp->confType);
	cfg.confType = m_selectedAp->confType;
	if (ret != 0)
		return ret;

	ret = wifiRegSetInt(regPath, "/COMMON/conf_flag", 1);
	cfg.confFlag = 1;
	cfg.enableAutoConnect = 1;
	if (ret == 0)
		ret = wifiNetCtlNotifyConfigChanged((SceInt32)&cfg, 1);
	if (ret != 0) {
		m_newConfIndex = 0;
		return ret;
	}

	SceInt32 cnt = wifiAddSavedAp(m_selectedAp);
	if (cnt > 0) {
		wifiSelectSavedApByIndex(cnt - 1);
		wifiApListReloadElement(cnt - 1);
	}
	wifiRemoveSelectedScannedAp();
	wifiApListReloadAll();
	return 0;
}

void WifiMainPageHandler::RefreshConnectionStatusText(void)
{
	if (wifiGetWifiFlag() != 1)
		return;
	m_statusText.clear();

	SceInt32 adhocState = 0;
	SceInt32 inetState = 0;
	if (WifiNetCtl::GetInstance()->AdhocGetState(&adhocState) != 0)
		return;
	WifiNetCtl::GetInstance()->m_adhocState = adhocState;
	if (wifiNetCtlInetGetState(&inetState) != 0)
		return;
	WifiNetCtl::GetInstance()->m_inetState = inetState;

	if (adhocState >= 2 && adhocState <= 5) {
		if (wifiIsDolce()) {
			wifiSetWiredConnState(false, 0);
			UIManager::reloadElement("id_ether", true);
		}
		if (wifiHasSavedAps())
			wifiUpdateConnectedApState(false, true);
		m_statusText = wifiGetString(paf::IDParam(0xB067F014u)); /* msg_connected_adhoc */
		UIManager::reloadElement("id_wifi_mode", true);
		return;
	}

	if (inetState < 2 || inetState > 5) {
		if (wifiIsDolce()) {
			wifiSetWiredConnState(false, 0);
			UIManager::reloadElement("id_ether", true);
		}
		if (wifiHasSavedAps()) {
			wifiUpdateConnectedApState(false, true);
			m_statusText = wifiGetString(paf::IDParam(0x2B061434u)); /* msg_not_connected_ap_not_found */
		} else {
			m_statusText = wifiGetString(paf::IDParam(0x92232D9Eu)); /* msg_not_connected_no_ap */
		}
		UIManager::reloadElement("id_wifi_mode", true);
		return;
	}

	char infoBuf[256];
	sce_paf_memset(infoBuf, 0, sizeof(infoBuf));
	if (WifiNetCtl::GetInstance()->GetInfo(2, infoBuf) == 0) {
		SceInt32 dev = *reinterpret_cast<SceInt32 *>(infoBuf);
		if (dev == 2) {
			m_statusText = L"MOBILE_NETWORK";
			UIManager::reloadElement("id_wifi_mode", true);
			return;
		}
		if (dev == 1) {
			if (wifiIsDolce()) {
				wifiSetWiredConnState(true, inetState);
				SceUInt32 msgId = (inetState == 2 || inetState == 3 || inetState == 5)
					? 0x500E7607u : 0xDA7E42D0u;
				m_statusText = formatPercent1(
					wifiGetString(paf::IDParam(msgId)),
					wifiGetString(paf::IDParam(0xAA4C3F7Eu))); /* msg_lan_cable */
				wifiUpdateConnectedApState(false, true);
				UIManager::reloadElement("id_ether", true);
				UIManager::reloadElement("id_wifi_mode", true);
				return;
			}
			if (WifiNetCtl::GetInstance()->GetInfo(1, infoBuf) != 0) {
				wifiUpdateConnectedApState(false, true);
				m_statusText = wifiGetString(paf::IDParam(0x2B061434u));
			} else {
				WifiApInfo *ap = wifiFindSavedApByConfName(infoBuf);
				if (ap) {
					if (inetState == 2)
						wifiUpdateConnectedApState(true, true);
					SceUInt32 msgId = (inetState == 2 || inetState == 3 || inetState == 5)
						? 0x500E7607u : 0xDA7E42D0u;
					paf::wstring nameW;
					paf::common::Utf8ToUtf16(ap->confName, &nameW);
					m_statusText = formatPercent1(wifiGetString(paf::IDParam(msgId)), nameW.c_str());
					ap->connected = inetState;
					wifiTouchSavedApBySsid(ap);
					if (ap->elementId)
						UIManager::reloadElement(ap->elementId, true);
				}
			}
			UIManager::reloadElement("id_wifi_mode", true);
			return;
		}
	}

	if (wifiIsDolce()) {
		wifiSetWiredConnState(false, 0);
		UIManager::reloadElement("id_ether", true);
	}
	if (WifiNetCtl::GetInstance()->GetInfo(7, infoBuf) != 0) {
		wifiUpdateConnectedApState(false, true);
		m_statusText = wifiGetString(paf::IDParam(0x2B061434u));
	} else {
		WifiApInfo *ap = wifiFindSavedApBySsid(infoBuf);
		if (ap) {
			if (inetState == 2)
				wifiUpdateConnectedApState(true, true);
			SceUInt32 msgId = (inetState == 2 || inetState == 3 || inetState == 5)
				? 0x500E7607u : 0xDA7E42D0u;
			paf::wstring nameW;
			paf::common::Utf8ToUtf16(ap->confName, &nameW);
			m_statusText = formatPercent1(wifiGetString(paf::IDParam(msgId)), nameW.c_str());
			ap->connected = inetState;
			wifiTouchSavedApBySsid(ap);
			if (ap->elementId)
				UIManager::reloadElement(ap->elementId, true);
		}
	}
	UIManager::reloadElement("id_wifi_mode", true);
}

void WifiMainPageHandler::ApplyStatusDescription(void *element)
{
	if (wifiGetWifiFlag() == 0) {
		SceAppSettings_5FD4997E((Element *)element, "description", "");
		return;
	}
	if (m_statusText.empty()) {
		m_statusText = wifiGetString(
			paf::IDParam(wifiHasSavedAps() ? 0x2B061434u : 0x92232D9Eu));
	} else if (sce_paf_wcsncmp(m_statusText.c_str(), L"MOBILE_NETWORK", 30) == 0) {
		m_statusText.clear();
	}
	paf::string utf8;
	paf::common::Utf16ToUtf8(m_statusText, &utf8);
	SceAppSettings_5FD4997E((Element *)element, "description", utf8.c_str());
}

SceInt32 WifiMainPageHandler::StartConnectFlow(void)
{
	SceInt32 freeSlots = 0;
	SceInt32 ret = wifiCountFreeApSlots(&freeSlots);
	if (ret == 0 && freeSlots == 0)
		return (SceInt32)0x80102305;
	if (ret != (SceInt32)0x80102305) {
		wifiClosePasswordDialog();
		g_passwordDialogOpen = 0;
		m_waitDialogId = wifiShowProgressDialog(paf::IDParam(0x632B6733u), NULL, NULL);
		if (m_waitDialogId >= 0)
			wifiRegisterDialogOpenCallback(m_waitDialogId, OnWaitDialogOpenCb, this);
	}
	return ret;
}

SceInt32 WifiMainPageHandler::StartTempConnect(void)
{
	WifiNetActiveConfig cfg;
	sce_paf_memset(&cfg, 0, sizeof(cfg));
	cfg.wifiSecurity = m_selectedAp->security;
	sce_paf_strncpy(cfg.confName, m_selectedAp->ssid, 33);
	sce_paf_strncpy(cfg.ssid, m_selectedAp->ssid, 33);
	paf::string key8;
	paf::common::Utf16ToUtf8(m_password, &key8);
	sce_paf_strncpy(cfg.securityKey, key8.c_str(), 65);
	SceInt32 ret = WifiNetCtl::GetInstance()->ConnectByTempConfig(&cfg);
	if (ret >= 0)
		m_connectState = 1;
	return ret;
}

void WifiMainPageHandler::OnInetEvent(SceInt32 eventType)
{
	if (eventType == 4) {
		wifiHandleScanResult();
		return;
	}
	if (eventType == 1) {
		WifiNetCtl::GetInstance()->m_inetState = 0;
		wifiUpdateConnectedApState(false, true);
		if (m_connectState == 0 && g_passwordDialogOpen == 0)
			UIManager::reloadElement("id_ap", true);
		return;
	}
	if (eventType == 3) {
		if (m_connectState == 2) {
			SceInt32 ret = StartTempConnect();
			if (ret < 0) {
				m_connectState = 0;
				KillConnTimeoutTimer();
				if (m_waitDialogId >= 0) {
					wifiCloseDialog(m_waitDialogId);
					m_waitDialogId = -1;
				}
				wifiShowErrorDialog(paf::IDParam(0xC51AA4A4u), ret, new ErrResumeHandler(this), NULL);
			} else {
				m_connectState = 1;
				StartConnTimeoutTimer(30000.0f);
			}
		} else if (m_connectState == 3) {
			m_connectState = 0;
			if (g_passwordDialogOpen == 0)
				UIManager::reloadElement("id_ap", true);
		}
		return;
	}
	if (eventType == 5) {
		WifiNetCtl::GetInstance()->m_inetState = 3;
		wifiUpdateConnectedApState(true, true);
		return;
	}
	if (eventType == 6) {
		WifiNetCtl::GetInstance()->m_inetState = 4;
		wifiUpdateConnectedApState(true, true);
		if (g_passwordDialogOpen == 0)
			UIManager::reloadElement("id_ap", true);
		return;
	}
	if (eventType != 2)
		return;

	SceInt32 errCode = 0;
	WifiNetCtl::GetInstance()->GetResult(2, &errCode);
	SceInt32 st = m_connectState;
	if (st == 0) {
		if (errCode != (SceInt32)0x8041210E && g_passwordDialogOpen == 0)
			UIManager::reloadElement("id_ap", true);
		return;
	}
	m_connectState = 0;

	if (st == 1) {
		KillConnTimeoutTimer();
		if (m_waitDialogId >= 0) {
			wifiCloseDialog(m_waitDialogId);
			m_waitDialogId = -1;
		}
		if (errCode >= 0) {
			SceInt32 sret = SaveScannedApToRegistry(m_selectedAp->security != 0);
			if (sret != 0) {
				if (sret == (SceInt32)0x80102304)
					wifiShowErrorDialog(paf::IDParam(0x97B84973u), 0, new ErrResumeHandler(this), NULL);
				else if (sret == (SceInt32)0x80102305)
					ShowMaxApDialog();
				else
					wifiShowErrorDialog(paf::IDParam(0xC51AA4A4u), sret, new ErrResumeHandler(this), NULL);
				WifiNetCtl::GetInstance()->InetDisconnect();
				m_connectState = 3;
			} else {
				StartScanTimer();
				StartStatusTimer(1000.0f);
			}
		} else if (errCode == (SceInt32)0x80411608) {
			SceUInt32 msgId = (m_selectedAp->security == 2) ? 0x52D3CD67u : 0xB653A742u;
			wifiShowErrorDialog(paf::IDParam(msgId), 0, new ErrResumeHandler(this), NULL);
		} else {
			wifiShowErrorDialog(paf::IDParam(0xC51AA4A4u), errCode, new ErrResumeHandler(this), NULL);
		}
	} else if (st == 2) {
		SceInt32 ret = StartTempConnect();
		if (ret >= 0) {
			m_connectState = 1;
			StartConnTimeoutTimer(30000.0f);
		} else {
			m_connectState = 0;
			KillConnTimeoutTimer();
			if (m_waitDialogId >= 0) {
				wifiCloseDialog(m_waitDialogId);
				m_waitDialogId = -1;
			}
			wifiShowErrorDialog(paf::IDParam(0xC51AA4A4u), ret, new ErrResumeHandler(this), NULL);
		}
	} else if (st == 3) {
		if (m_waitDialogId >= 0) {
			KillConnTimeoutTimer();
			wifiCloseDialog(m_waitDialogId);
			m_waitDialogId = -1;
			UIManager::reloadElement("id_ap", true);
		}
	}
}

void WifiMainPageHandler::OnAdhocEvent(SceInt32 eventType)
{
	switch (eventType) {
	case 1:
		WifiNetCtl::GetInstance()->m_adhocState = 0;
		break;
	case 3:
		if (m_connectState == 2) {
			SceInt32 ret = StartTempConnect();
			if (ret < 0) {
				m_connectState = 0;
				KillConnTimeoutTimer();
				if (m_waitDialogId >= 0) {
					wifiCloseDialog(m_waitDialogId);
					m_waitDialogId = -1;
				}
				wifiShowErrorDialog(paf::IDParam(0xC51AA4A4u), ret, new ErrResumeHandler(this), NULL);
			} else {
				m_connectState = 1;
				StartConnTimeoutTimer(30000.0f);
			}
		} else if (m_connectState == 3) {
			m_connectState = 0;
		}
		break;
	case 5:
		WifiNetCtl::GetInstance()->m_adhocState = 3;
		break;
	case 6:
		WifiNetCtl::GetInstance()->m_adhocState = 4;
		break;
	default:
		break;
	}
}

void WifiMainPageHandler::RegisterNetHandlers(void)
{
	WifiNetCtl::GetInstance()->SetEventHandler(
		new NetEventAdapter(this, &WifiMainPageHandler::OnAdhocEvent));
	WifiNetCtl::GetInstance()->SetInetHandler(
		new NetEventAdapter(this, &WifiMainPageHandler::OnInetEvent));
}

void WifiMainPageHandler::DisableAllApElements(void)
{
	UIManager::disableElement("id_ap");
	if (wifiIsDolce())
		UIManager::disableElement("id_ether");
	UIManager::disableElement("link_saved_ap_01");
	UIManager::disableElement("link_saved_ap_02");
	UIManager::disableElement("link_saved_ap_03");
	UIManager::disableElement("link_saved_ap_04");
	UIManager::disableElement("link_saved_ap_05");
	UIManager::disableElement("link_saved_ap_06");
	UIManager::disableElement("link_saved_ap_07");
	UIManager::disableElement("link_saved_ap_08");
	UIManager::disableElement("link_saved_ap_09");
	UIManager::disableElement("link_saved_ap_10");
	UIManager::disableElement("link_saved_ap_11");
	UIManager::disableElement("link_saved_ap_12");
	UIManager::disableElement("link_saved_ap_13");
	UIManager::disableElement("link_saved_ap_14");
	UIManager::disableElement("link_saved_ap_15");
	UIManager::disableElement("link_saved_ap_16");
	UIManager::disableElement("link_saved_ap_17");
	UIManager::disableElement("link_saved_ap_18");
	UIManager::disableElement("link_saved_ap_19");
	UIManager::disableElement("link_saved_ap_20");
	UIManager::disableElement("link_saved_ap_21");
	UIManager::disableElement("link_saved_ap_22");
	UIManager::disableElement("link_saved_ap_23");
	UIManager::disableElement("link_saved_ap_24");
	UIManager::disableElement("link_saved_ap_25");
	UIManager::disableElement("link_saved_ap_26");
	UIManager::disableElement("link_saved_ap_27");
	UIManager::disableElement("link_saved_ap_28");
	UIManager::disableElement("link_saved_ap_29");
	UIManager::disableElement("link_saved_ap_30");
	UIManager::disableElement("btn_scanned_ap_01");
	UIManager::disableElement("btn_scanned_ap_02");
	UIManager::disableElement("btn_scanned_ap_03");
	UIManager::disableElement("btn_scanned_ap_04");
	UIManager::disableElement("btn_scanned_ap_05");
	UIManager::disableElement("btn_scanned_ap_06");
	UIManager::disableElement("btn_scanned_ap_07");
	UIManager::disableElement("btn_scanned_ap_08");
	UIManager::disableElement("btn_scanned_ap_09");
	UIManager::disableElement("btn_scanned_ap_10");
}

void WifiMainPageHandler::EnableSavedApElements(void)
{
	UIManager::enableElement("link_saved_ap_01");
	UIManager::enableElement("link_saved_ap_02");
	UIManager::enableElement("link_saved_ap_03");
	UIManager::enableElement("link_saved_ap_04");
	UIManager::enableElement("link_saved_ap_05");
	UIManager::enableElement("link_saved_ap_06");
	UIManager::enableElement("link_saved_ap_07");
	UIManager::enableElement("link_saved_ap_08");
	UIManager::enableElement("link_saved_ap_09");
	UIManager::enableElement("link_saved_ap_10");
	UIManager::enableElement("link_saved_ap_11");
	UIManager::enableElement("link_saved_ap_12");
	UIManager::enableElement("link_saved_ap_13");
	UIManager::enableElement("link_saved_ap_14");
	UIManager::enableElement("link_saved_ap_15");
	UIManager::enableElement("link_saved_ap_16");
	UIManager::enableElement("link_saved_ap_17");
	UIManager::enableElement("link_saved_ap_18");
	UIManager::enableElement("link_saved_ap_19");
	UIManager::enableElement("link_saved_ap_20");
	UIManager::enableElement("link_saved_ap_21");
	UIManager::enableElement("link_saved_ap_22");
	UIManager::enableElement("link_saved_ap_23");
	UIManager::enableElement("link_saved_ap_24");
	UIManager::enableElement("link_saved_ap_25");
	UIManager::enableElement("link_saved_ap_26");
	UIManager::enableElement("link_saved_ap_27");
	UIManager::enableElement("link_saved_ap_28");
	UIManager::enableElement("link_saved_ap_29");
	UIManager::enableElement("link_saved_ap_30");
}

void WifiMainPageHandler::EnableAllApElements(void)
{
	UIManager::enableElement("id_ap");
	if (wifiIsDolce())
		UIManager::enableElement("id_ether");
	EnableSavedApElements();
	for (SceUInt32 i = 0; i < 10; ++i)
		UIManager::enableElement(kScannedApIds[i]);
}

void WifiMainPageHandler::RefreshAll(void)
{
	wifiApListClearScanned();
	if (!m_pageWidget)
		m_pageWidget = wifiGetCurrentPage();
	WifiNetCtl::GetInstance()->SetAllEventsDisabled();
	WifiNetCtl::GetInstance()->SetAllEventsEnabled();

	SceInt32 cfg = 0;
	if (wifiIsDolce())
		wifiRegGetInt("/CONFIG/NET", "/net_flag", &cfg);
	else
		cfg = WifiNetCtl::GetInstance()->GetWlanConfig();

	wifiSetFlightModeFlag((cfg & 2) ? 1 : 0);
	if (cfg & 1) {
		RegisterNetHandlers();
		wifiSetWifiFlag(1);
	} else {
		WifiNetCtl::GetInstance()->ClearInetHandler();
		WifiNetCtl::GetInstance()->ClearEventHandler();
		wifiSetWifiFlag(0);
	}

	wifiApListReloadAll();
	UIManager::reloadElement("id_wifi_mode", true);
	UIManager::reloadElement("id_ap", true);
	EnableAllApElements();
}

SceInt32 WifiMainPageHandler::OnWaitDialogOpen(SceInt32 dialogId)
{
	(void)dialogId;
	SceInt32 ret;
	if (WifiNetCtl::GetInstance()->IsAdhocConnectedOrConnecting() == 1) {
		ret = WifiNetCtl::GetInstance()->AdhocDisconnect();
		if (ret >= 0)
			m_connectState = 2;
	} else if (WifiNetCtl::GetInstance()->IsInetConnectedOrConnecting() == 1) {
		ret = WifiNetCtl::GetInstance()->InetDisconnect();
		if (ret >= 0)
			m_connectState = 2;
	} else {
		ret = StartTempConnect();
		if (ret >= 0)
			m_connectState = 1;
	}

	if (ret != 0) {
		if (m_waitDialogId >= 0) {
			wifiCloseDialog(m_waitDialogId);
			m_waitDialogId = -1;
		}
		wifiShowErrorDialog(paf::IDParam(0xC51AA4A4u), ret, new ErrResumeHandler(this), NULL);
	} else {
		StartConnTimeoutTimer(30000.0f);
	}
	return 0;
}

SceInt32 WifiMainPageHandler::OnWaitDialogOpenCb(SceInt32 dialogId, void *userData)
{
	return ((WifiMainPageHandler *)userData)->OnWaitDialogOpen(dialogId);
}

void WifiMainPageHandler::OnWaitDialogCancel(SceInt32 dialogId)
{
	(void)dialogId;
	KillConnTimeoutTimer();
	SceInt32 ret = WifiNetCtl::GetInstance()->InetDisconnect();
	if (ret != 0) {
		if (m_waitDialogId >= 0) {
			wifiCloseDialog(m_waitDialogId);
			m_waitDialogId = -1;
		}
		WifiNetCtl::GetInstance()->ClearInetHandler();
		WifiNetCtl::GetInstance()->ClearEventHandler();
		wifiShowErrorDialog(paf::IDParam(0xC51AA4A4u), ret, new ErrResumeHandler(this), NULL);
		return;
	}
	m_connectState = 3;
	SceInt32 sec = m_selectedAp->security;
	if (sec == 1 || sec == 2) {
		if (m_waitDialogId >= 0) {
			wifiCloseDialog(m_waitDialogId);
			m_waitDialogId = -1;
		}
		SceInt32 opened = 0;
		OpenPasswordDialogForSelectedAp(&opened);
	}
}

SceInt32 WifiMainPageHandler::onPageOpen(const char *pageId)
{
	const char *mainName = wifiGetPageName(WIFI_PAGE_MAIN);
	if (sce_paf_strncmp(pageId, mainName, sce_paf_strlen(mainName)) == 0)
		wifiSetEasySetupMode(false);
	return 0;
}

void WifiMainPageHandler::onPageClose(const char *pageId)
{
	if (!wifiIsDolceSubMode()) {
		const char *mainName = wifiGetPageName(WIFI_PAGE_MAIN);
		if (sce_paf_strncmp(pageId, mainName, sce_paf_strlen(mainName)) == 0) {
			WifiNetCtl::GetInstance()->ClearInetHandler();
			WifiNetCtl::GetInstance()->ClearEventHandler();
			KillScanTimer();
			KillStatusTimer();
			SceInt32 ph = wifiGetScanPhase();
			if (ph == 1 || ph == 2 || ph == 3)
				wifiSetScanPhase(4);
			m_pageWidget = NULL;
		}
	}
}

SceInt32 WifiMainPageHandler::onCheckVisible(const char *elementId, bool *visible)
{
	bool vis = false;
	if ((wifiCheckSavedApVisible(elementId, &vis) | (vis ? 1 : 0)) == 0) {
		*visible = false;
		return 0;
	}
	if (sce_paf_strcmp(elementId, "page_wifi_rakuraku") == 0) {
		*visible = (wifiGetApAutoConfig() == 1);
		return 0;
	}
	if (sce_paf_strcmp(elementId, "page_wifi_aoss") == 0) {
		*visible = !wifiIsDolceSubMode() && (wifiGetApAutoConfig() != 0);
		return 0;
	}
	if (sce_paf_strcmp(elementId, "id_searching") == 0) {
		*visible = !wifiIsDolceSubMode() && !wifiHasScannedAps() && !wifiHasSavedAps() && wifiGetWifiFlag() == 1;
		return 0;
	}
	SceInt32 sret = wifiCheckScannedApVisible(elementId, &vis);
	if (sret == 0 && wifiIsDolceSubMode()) {
		*visible = false;
		return 0;
	}
	*visible = ((sret | (vis ? 1 : 0)) != 0);
	return 0;
}

SceInt32 WifiMainPageHandler::onGetValue(const char *elementId, void *value)
{
	if (sce_paf_strcmp(elementId, "id_wifi_mode") == 0) {
		if (wifiIsDolceSubMode())
			return 0;
		SceAppSettings_736A13B1((Element *)value, wifiGetWifiFlag() == 1 ? "1" : "0");
		ApplyStatusDescription(value);
	}
	if (wifiHasSavedAps())
		wifiBindSavedApElement(elementId, value);
	wifiBindScannedApElement(elementId, value);
	return 0;
}

SceInt32 WifiMainPageHandler::onElementCreated(const char *elementId, void *element)
{
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(element);
	if (sce_paf_strcmp(elementId, "page_wifi_wps") == 0 ||
	    sce_paf_strcmp(elementId, "page_wifi_aoss") == 0 ||
	    sce_paf_strcmp(elementId, "page_wifi_rakuraku") == 0) {
		wifiCreateAutoConfigIcon(elementId, w);
		if (wifiGetWifiFlag() == 0)
			UIManager::disableElement(elementId);
		return 0;
	}
	if (sce_paf_strcmp(elementId, "id_ap") == 0) {
		if (wifiIsDolceSubMode()) {
			wifiEasySetupStart();
			return 0;
		}
		if (wifiIsScanPaused()) {
			wifiSetScanCallbacks(OnScanStartCb, OnScanFinishCb, this);
			StartStatusTimer(1000.0f);
		} else {
			m_busy = wifiAttachSmallBusyIndicator(w);
			if (wifiGetWifiFlag() == 1) {
				wifiSetScanCallbacks(OnScanStartCb, OnScanFinishCb, this);
				StartScanTimer();
				StartStatusTimer(1000.0f);
			}
		}
	}
	if (wifiIsDolce() && sce_paf_strcmp(elementId, "id_ether") == 0)
		wifiUpdateWiredApWidget(elementId, w);
	wifiUpdateSavedApWidget(elementId, w);
	wifiUpdateScannedApWidget(elementId, w);
	return 0;
}

SceInt32 WifiMainPageHandler::onElementSelect(const char *elementId, const char *value, void *arg)
{
	(void)arg;
	if (sce_paf_strcmp(elementId, "id_wifi_mode") == 0) {
		SceInt32 enable = sce_paf_atoi(value);
		if (enable == 1) {
			RegisterNetHandlers();
			wifiSetWifiFlag(1);
			if (!wifiIsDolce())
				WifiNetCtl::GetInstance()->SetWlanConfig(1);
			UIManager::reloadElement("id_ap", true);
			UIManager::enableElement("page_wifi_wps");
			UIManager::enableElement("page_wifi_aoss");
			UIManager::enableElement("page_wifi_rakuraku");
		} else {
			WifiNetCtl::GetInstance()->ClearInetHandler();
			WifiNetCtl::GetInstance()->ClearEventHandler();
			if (wifiIsScanPaused())
				wifiResumeScan();
			if (m_busy)
				wifiStopBusyIndicator(m_busy);
			UIManager::disableElement("page_wifi_wps");
			UIManager::disableElement("page_wifi_aoss");
			UIManager::disableElement("page_wifi_rakuraku");
			wifiApListClearScanned();
			wifiClearAllSavedApConnectionState();
			KillScanTimer();
			KillStatusTimer();
			wifiSetWifiFlag(0);
			if (wifiIsDolce())
				wifiApListResetDolceState();
			else
				WifiNetCtl::GetInstance()->SetWlanConfig(0);
			UIManager::reloadPage(false, NULL);
		}
		SceInt32 ret = wifiIsDolce()
			? wifiRegSetInt("/CONFIG/NET", "/net_flag", enable)
			: wifiRegSetInt("/CONFIG/NET", "/wifi_flag", enable);
		if (ret == 0) {
			wifiSetWifiFlag(enable);
			UIManager::reloadElement("id_wifi_mode", true);
		}
		return ret;
	}

	if (sce_paf_strcmp(elementId, "link_start_save") == 0) {
		KillScanTimer();
		KillStatusTimer();
		return 0;
	}
	if (sce_paf_strcmp(elementId, "id_show_ap_settings") == 0 ||
	    sce_paf_strcmp(elementId, "id_adhoc_cannel") == 0) {
		return 0;
	}
	if (wifiIsDolce() && sce_paf_strcmp(elementId, "id_ether") == 0) {
		KillScanTimer();
		KillStatusTimer();
		wifiSetEasySetupMode(true);
		return 0;
	}

	wifiSetEasySetupMode(false);
	if (wifiSelectSavedApByElementId(elementId) == 0) {
		KillScanTimer();
		KillStatusTimer();
		return 0;
	}

	m_password.clear();
	if (wifiSelectScannedApByElementId(elementId) != 0)
		return 0;
	m_selectedAp = wifiGetSelectedScannedAp();
	if (!m_selectedAp)
		return 0;

	SceInt32 opened = 0;
	UIManager::disableElement(elementId);
	SceInt32 ret = OpenPasswordDialogForSelectedAp(&opened);
	if (ret == 0 && opened == 0)
		ret = StartConnectFlow();

	if (ret != 0) {
		if (ret == (SceInt32)0x80102304)
			wifiShowErrorDialog(paf::IDParam(0x97B84973u), 0, new ErrResumeHandler(this), NULL);
		else if (ret == (SceInt32)0x80102305)
			ShowMaxApDialog();
		else
			wifiShowErrorDialog(paf::IDParam(0xC51AA4A4u), ret, new ErrResumeHandler(this), NULL);
		UIManager::enableElement(elementId);
		return (SceInt32)0x8010084C;
	}
	UIManager::enableElement(elementId);
	return 0;
}

void WifiMainPageHandler::onEvent(void *event)
{
	SceInt32 evType = *static_cast<SceInt32 *>(event);
	if (evType == 0x10000003) {
		if (g_passwordDialogOpen == 1) {
			wifiClosePasswordDialog();
			g_passwordDialogOpen = 0;
		}
		if (m_connectState == 0) {
			wifiClearAllSavedApConnectionState();
			RefreshAll();
		}
		if (wifiIsApListUpdated()) {
			wifiSetApListUpdated(false);
			wifiClearAllSavedApConnectionState();
			RefreshAll();
		}
	}
}

void WifiMainPageHandler::onInit(void)
{
	if (!wifiIsDolceSubMode()) {
		wifiUpdateConnectedApState(true, true);
		RefreshAll();
	}
}

void WifiMainPageHandler::OnErrorDialogClose(void)
{
	SceInt32 sec = m_selectedAp ? m_selectedAp->security : 0;
	SceInt32 opened = 0;
	if ((sec != 1 && sec != 2) || OpenPasswordDialogForSelectedAp(&opened) != 0) {
		StartScanTimer();
		StartStatusTimer(1000.0f);
	}
}

void WifiMainPageHandler::OnScanStartCb(SceInt32, void *ud)
{
	WifiMainPageHandler *self = static_cast<WifiMainPageHandler *>(ud);
	if (self && self->m_busy) {
		wifiStartBusyIndicator(self->m_busy);
		DisableAllApElements();
	}
}

void WifiMainPageHandler::OnScanFinishCb(SceInt32, void *ud)
{
	WifiMainPageHandler *self = static_cast<WifiMainPageHandler *>(ud);
	if (!self)
		return;
	if (self->m_busy) {
		wifiStopBusyIndicator(self->m_busy);
		EnableAllApElements();
	}
	if (wifiGetScanPhase() != 4) {
		wifiClearUnseenSavedApRssi();
		if (wifiGetWifiFlag() == 1)
			self->StartScanTimer();
	}
}

void WifiMainPageHandler::OnScanTimerStatic(SceInt32, paf::ui::Handler *, paf::ui::Event *, void *)
{
	wifiKickScan();
}

void WifiMainPageHandler::OnStatusTimerStatic(SceInt32, paf::ui::Handler *h, paf::ui::Event *, void *ud)
{
	WifiMainPageHandler *self = static_cast<WifiMainPageHandler *>(ud);
	if (h)
		h->KillTimer(0x01000002);
	self->RefreshConnectionStatusText();
	if (self->m_statusTimerRunning == 1)
		self->StartStatusTimer(1000.0f);
}

void WifiMainPageHandler::OnConnTimeoutStatic(SceInt32, paf::ui::Handler *, paf::ui::Event *, void *ud)
{
	WifiMainPageHandler *self = static_cast<WifiMainPageHandler *>(ud);
	SceInt32 ret = WifiNetCtl::GetInstance()->DisconnectActive();
	self->m_connectState = (ret < 0) ? 0 : 3;
	if (self->m_waitDialogId >= 0) {
		wifiCloseDialog(self->m_waitDialogId);
		self->m_waitDialogId = -1;
	}
	wifiShowErrorDialog(paf::IDParam(0x27E1BF18u), 0, new ErrResumeHandler(self), NULL);
}

void WifiMainPageHandler::OnPwBeginEdit(SceInt32, paf::ui::Handler *h, paf::ui::Event *, void *ud)
{
	WifiMainPageHandler *self = static_cast<WifiMainPageHandler *>(ud);
	self->m_pwEditState = 1;
	wifiSetPasswordDialogImeOffset(static_cast<paf::ui::Widget *>(h), true);
}

void WifiMainPageHandler::OnPwEndEdit(SceInt32, paf::ui::Handler *h, paf::ui::Event *, void *ud)
{
	WifiMainPageHandler *self = static_cast<WifiMainPageHandler *>(ud);
	if (self->m_pwEditState != 3) {
		wifiSetPasswordDialogImeOffset(static_cast<paf::ui::Widget *>(h), false);
		if (self->m_pwEditState == 2) {
			self->m_pwEditState = 0;
			return;
		}
		paf::wstring txt;
		static_cast<paf::ui::Widget *>(h)->GetString(txt);
		self->m_password = txt;
	}
	if (self->m_pwEditState != 0)
		self->m_pwEditState = 0;
}

void WifiMainPageHandler::OnPwEnter(SceInt32, paf::ui::Handler *h, paf::ui::Event *, void *ud)
{
	WifiMainPageHandler *self = static_cast<WifiMainPageHandler *>(ud);
	self->m_pwEditState = 3;
	paf::ui::TextBox *tb = static_cast<paf::ui::TextBox *>(h);
	paf::wstring txt;
	tb->GetString(txt);
	tb->EndEdit();

	SceInt32 valid = wifiCheckPasswordString(txt, self->m_selectedAp->security);
	if (valid == 1) {
		self->m_password = txt;
		if (self->StartConnectFlow() == (SceInt32)0x80102305) {
			wifiClosePasswordDialog();
			g_passwordDialogOpen = 0;
			self->ShowMaxApDialog();
		}
	} else {
		self->m_pwEditState = 2;
		if (valid == -1)
			self->m_password.clear();
		SceUInt32 msgId = (self->m_selectedAp->security == 2) ? 0xC3E0306Au : 0xEB96F41Cu;
		wifiShowErrorDialog(paf::IDParam(msgId), 0, new WifiMainSimpleErrHandler(), NULL);
	}
}

void WifiMainPageHandler::OnPwTextChange(SceInt32, paf::ui::Handler *h, paf::ui::Event *, void *)
{
	paf::wstring txt;
	static_cast<paf::ui::Widget *>(h)->GetString(txt);
	wifiSetPasswordDialogOkEnabled(!txt.empty());
}

void WifiMainPageHandler::OnPwOk(SceInt32, paf::ui::Handler *, paf::ui::Event *, void *ud)
{
	WifiMainPageHandler *self = static_cast<WifiMainPageHandler *>(ud);
	paf::wstring txt;
	if (wifiReadAndValidateDialogPassword(txt, self->m_selectedAp->security) == 1)
		self->m_password = txt;
	else
		self->m_password.clear();

	if (!self->m_password.empty()) {
		if (self->StartConnectFlow() == (SceInt32)0x80102305) {
			wifiClosePasswordDialog();
			g_passwordDialogOpen = 0;
			self->ShowMaxApDialog();
		}
	} else {
		SceUInt32 msgId = (self->m_selectedAp->security == 2) ? 0xC3E0306Au : 0xEB96F41Cu;
		if (wifiEndPasswordDialogEdit() == 0)
			wifiShowErrorDialog(paf::IDParam(msgId), 0, new WifiMainSimpleErrHandler(), NULL);
	}
}

void WifiMainPageHandler::OnPwCancel(SceInt32, paf::ui::Handler *, paf::ui::Event *, void *)
{
	wifiClosePasswordDialog();
	g_passwordDialogOpen = 0;
	if (!wifiIsScanPaused())
		UIManager::reloadElement("id_ap", true);
}

void WifiMainPageHandler::OnPwCheckBox(SceInt32, paf::ui::Handler *h, paf::ui::Event *, void *)
{
	paf::ui::CheckBox *cb = static_cast<paf::ui::CheckBox *>(h);
	paf::ui::Widget *parent = cb->m_parent;
	if (!parent)
		return;
	paf::ui::Widget *tbW = parent->FindChild(paf::IDParam(0xDABA4EE5u), 0);
	if (tbW && tbW->IsInherit(paf::ui::TextBox::TypeName()))
		static_cast<paf::ui::TextBox *>(tbW)->SetPasswordMode(!cb->IsChecked());
}

} /* namespace */

WifiPageHandlerBase *wifiCreateMainPageHandler(void)
{
	return new WifiMainPageHandler();
}
