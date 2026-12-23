/*
 * SceSettings wifi_settings_plugin — Connection State page handler (0x811405f8..0x81144188 CEX).
 */
#include "wifi_settings_internal.h"
#include <net/net.h>

using namespace paf;

namespace {

static void formatPercent1(wstring &out, const wchar_t *fmt, const wchar_t *arg)
{
	out.clear();
	if (fmt == NULL)
		return;
	const wchar_t *p = fmt;
	while (*p != L'\0') {
		if (p[0] == L'%' && p[1] == L'1') {
			if (arg != NULL)
				out.append(arg);
			p += 2;
		} else {
			out.append(1, *p++);
		}
	}
}

class WifiApConnStatePageHandler : public WifiPageHandlerBase {
public:
	WifiApConnStatePageHandler();
	virtual ~WifiApConnStatePageHandler();

	virtual SceInt32 onPageOpen(const char *pageId);
	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible);
	virtual SceInt32 onGetValue(const char *elementId, void *value);
	virtual void onInit(void);

private:
	void StartRefreshTimer(void);
	void UpdateNatType(void);
	void UpdateSecondaryDns(void);
	void UpdatePrimaryDns(void);
	void UpdateDefaultRoute(void);
	void UpdateNetmask(void);
	void UpdateIpAddress(void);
	void UpdateHttpProxyPort(void);
	void UpdateHttpProxyServer(void);
	void UpdateAuthName(void);
	void UpdateDhcpHostname(void);
	void UpdateMtu(void);
	void UpdateMacAddress(void);
	void UpdateChannel(void);
	void UpdateRssi(void);
	void UpdateBssid(void);
	void UpdateSsid(void);
	void UpdateConfName(void);
	void UpdateHttpProxySetting(void);
	void UpdateIpConfigSetting(void);
	void UpdateSecurity(void);
	void UpdateDevice(void);
	inline __attribute__((always_inline)) void RefreshAll(void);

	static void OnRefreshTimerCb(SceInt32 type, ui::Handler *self, ui::Event *ev, void *userData);

	wstring m_network;            /* +0x004 */
	wstring m_confName;           /* +0x010 */
	wstring m_rssi;               /* +0x01c */
	wstring m_channel;            /* +0x028 */
	wstring m_ssid;               /* +0x034 */
	wstring m_bssid;              /* +0x040 */
	wstring m_authName;           /* +0x04c */
	wstring m_authKey;            /* +0x058 */
	wstring m_dhcpHostname;       /* +0x064 */
	wstring m_ipAddress;          /* +0x070 */
	wstring m_netmask;            /* +0x07c */
	wstring m_defaultRoute;       /* +0x088 */
	wstring m_primaryDns;         /* +0x094 */
	wstring m_secondaryDns;       /* +0x0a0 */
	wstring m_macAddress;         /* +0x0ac */
	wstring m_mtu;                /* +0x0b8 */
	wstring m_httpProxyServer;    /* +0x0c4 */
	wstring m_httpProxyPort;      /* +0x0d0 */
	wstring m_natType;            /* +0x0dc */
	wstring m_security;           /* +0x0e8 */
	wstring m_ipAddrSetting;      /* +0x0f4 */
	wstring m_httpProxySetting;   /* +0x100 */
	SceInt32 m_device;            /* +0x10c */
	SceInt32 m_securityType;      /* +0x110 */
	SceInt32 m_ipConfig;          /* +0x114 */
	SceInt32 m_dnsFlag;           /* +0x118 */
	SceInt32 m_httpProxyFlag;     /* +0x11c */
	bool m_isMobile;              /* +0x120 */
	ui::Widget *m_timerWidget;    /* +0x124 */
};

WifiApConnStatePageHandler::WifiApConnStatePageHandler()
	: m_device(-1)
	, m_securityType(-1)
	, m_ipConfig(-1)
	, m_dnsFlag(-1)
	, m_httpProxyFlag(-1)
	, m_isMobile(false)
	, m_timerWidget(NULL)
{
}

WifiApConnStatePageHandler::~WifiApConnStatePageHandler()
{
	m_timerWidget = NULL;
}

SceInt32 WifiApConnStatePageHandler::onPageOpen(const char *pageId)
{
	if (sce_paf_strcmp(pageId, "page_wifi_ap_conn_state") == 0) {
		Plugin *plugin = Plugin::Find("wifi_settings_plugin");
		ui::Widget *root = plugin->PageRoot(IDParam("page_wifi_ap_conn_state"));
		ui::Widget *listView = root->FindChild(IDParam("", 0x90531F74u), 0);
		if (listView != NULL) {
			listView->SetFocus(NULL);
		}
	}
	return 0;
}

SceInt32 WifiApConnStatePageHandler::onCheckVisible(const char *elementId, bool *visible)
{
	*visible = true;
	bool wiredDolce = wifiIsDolce() && wifiIsWiredConnected();
	bool psSpot = wifiIsPsSpotAvailable();

	if (sce_paf_strcmp(elementId, "id_conn_name") == 0 ||
	    sce_paf_strcmp(elementId, "id_rssi") == 0) {
		if (wiredDolce || m_isMobile) {
			*visible = false;
			return 0;
		}
	}
	if (sce_paf_strcmp(elementId, "id_ssid") == 0 ||
	    sce_paf_strcmp(elementId, "id_bssid") == 0 ||
	    sce_paf_strcmp(elementId, "id_channel") == 0 ||
	    sce_paf_strcmp(elementId, "id_security") == 0) {
		if (wiredDolce || m_isMobile || psSpot) {
			*visible = false;
			return 0;
		}
	}
	if (sce_paf_strcmp(elementId, "id_ip_addr_setting") == 0 ||
	    sce_paf_strcmp(elementId, "id_mtu") == 0 ||
	    sce_paf_strcmp(elementId, "id_http_proxy_setting") == 0) {
		if (m_isMobile || psSpot) {
			*visible = false;
			return 0;
		}
	}
	if (sce_paf_strcmp(elementId, "id_mac_address") == 0 && m_isMobile) {
		*visible = false;
		return 0;
	}
	if (sce_paf_strcmp(elementId, "id_wep_key") == 0) {
		if (wiredDolce || m_isMobile || psSpot) {
			*visible = false;
			return 0;
		}
		*visible = (m_securityType == 1);
	} else if (sce_paf_strcmp(elementId, "id_wpa_key") == 0) {
		if (wiredDolce || m_isMobile || psSpot) {
			*visible = false;
			return 0;
		}
		*visible = (m_securityType >= 2 && m_securityType <= 6);
	} else if (sce_paf_strcmp(elementId, "id_auth_name") == 0 ||
	           sce_paf_strcmp(elementId, "id_auth_key") == 0) {
		if (m_isMobile || psSpot) {
			*visible = false;
			return 0;
		}
		*visible = (m_ipConfig == 2);
	} else if (sce_paf_strcmp(elementId, "id_dhcp_hostname") == 0) {
		if (m_isMobile || psSpot) {
			*visible = false;
			return 0;
		}
		*visible = (m_ipConfig == 0);
	} else if (sce_paf_strcmp(elementId, "id_http_proxy_server") == 0 ||
	           sce_paf_strcmp(elementId, "id_http_proxy_port") == 0) {
		if (m_isMobile || psSpot) {
			*visible = false;
			return 0;
		}
		*visible = (m_httpProxyFlag == 1);
	}
	return 0;
}

static void setElementWStringValue(void *element, const wstring &val)
{
	WifiEncodedStr utf8(val);
	SceAppSettings_736A13B1((Element *)element, utf8.GetString().c_str());
}

SceInt32 WifiApConnStatePageHandler::onGetValue(const char *elementId, void *value)
{
	if (sce_paf_strcmp(elementId, "id_network") == 0) {
		if (wifiIsDolce()) {
			WifiEncodedStr title(wifiGetString(IDParam("", 0x3654751Eu)));
			SceAppSettings_5FD4997E((Element *)value, "title", title.GetString().c_str());
			if (wifiIsWiredConnected()) {
				WifiEncodedStr lan(wifiGetString(IDParam("", 0xAA4C3F7Eu)));
				SceAppSettings_736A13B1((Element *)value, lan.GetString().c_str());
				return 0;
			}
		}
		setElementWStringValue(value, m_network);
	}
	if (sce_paf_strcmp(elementId, "id_conn_name") == 0)
		setElementWStringValue(value, m_confName);
	if (sce_paf_strcmp(elementId, "id_rssi") == 0)
		setElementWStringValue(value, m_rssi);
	if (sce_paf_strcmp(elementId, "id_ssid") == 0)
		setElementWStringValue(value, m_ssid);
	if (sce_paf_strcmp(elementId, "id_bssid") == 0)
		setElementWStringValue(value, m_bssid);
	if (sce_paf_strcmp(elementId, "id_channel") == 0)
		setElementWStringValue(value, m_channel);
	if (sce_paf_strcmp(elementId, "id_security") == 0)
		setElementWStringValue(value, m_security);
	if (sce_paf_strcmp(elementId, "id_wep_key") == 0 ||
	    sce_paf_strcmp(elementId, "id_wpa_key") == 0 ||
	    sce_paf_strcmp(elementId, "id_auth_key") == 0) {
		if (m_device == 1 && sce_paf_strcmp(elementId, "id_auth_key") != 0) {
			WifiEncodedStr none(wifiGetString(IDParam("", 0xAF471967u)));
			SceAppSettings_736A13B1((Element *)value, none.GetString().c_str());
		} else {
			SceAppSettings_736A13B1((Element *)value, "********");
		}
	}
	if (sce_paf_strcmp(elementId, "id_ip_addr_setting") == 0)
		setElementWStringValue(value, m_ipAddrSetting);
	if (sce_paf_strcmp(elementId, "id_auth_name") == 0)
		setElementWStringValue(value, m_authName);
	if (sce_paf_strcmp(elementId, "id_dhcp_hostname") == 0)
		setElementWStringValue(value, m_dhcpHostname);
	if (sce_paf_strcmp(elementId, "id_ip_addr") == 0)
		setElementWStringValue(value, m_ipAddress);
	if (sce_paf_strcmp(elementId, "id_netmask") == 0)
		setElementWStringValue(value, m_netmask);
	if (sce_paf_strcmp(elementId, "id_default_gateway") == 0)
		setElementWStringValue(value, m_defaultRoute);
	if (sce_paf_strcmp(elementId, "id_dns_primary") == 0)
		setElementWStringValue(value, m_primaryDns);
	if (sce_paf_strcmp(elementId, "id_dns_secondary") == 0)
		setElementWStringValue(value, m_secondaryDns);
	if (sce_paf_strcmp(elementId, "id_mac_address") == 0)
		setElementWStringValue(value, m_macAddress);
	if (sce_paf_strcmp(elementId, "id_mtu") == 0)
		setElementWStringValue(value, m_mtu);
	if (sce_paf_strcmp(elementId, "id_http_proxy_setting") == 0)
		setElementWStringValue(value, m_httpProxySetting);
	if (sce_paf_strcmp(elementId, "id_http_proxy_server") == 0)
		setElementWStringValue(value, m_httpProxyServer);
	if (sce_paf_strcmp(elementId, "id_http_proxy_port") == 0)
		setElementWStringValue(value, m_httpProxyPort);
	if (sce_paf_strcmp(elementId, "id_nat_type") == 0)
		setElementWStringValue(value, m_natType);
	return 0;
}

void WifiApConnStatePageHandler::StartRefreshTimer(void)
{
	if (m_timerWidget == NULL) {
		m_timerWidget = new ui::Widget(wifiGetCurrentPage(), NULL);
	}
	m_timerWidget->SetTimerListener(0x01000001, 5000.0f, new ui::EventCBListener(OnRefreshTimerCb, this));
}

void WifiApConnStatePageHandler::UpdateNatType(void)
{
	m_natType.assign(NULL, 0);
	SceUInt32 natInfo[10];
	sce_paf_memset(natInfo, 0, sizeof(natInfo));
	natInfo[0] = sizeof(natInfo);

	if (WifiNetCtl::GetInstance()->GetNatTypeInfo(natInfo) != 0) {
		m_natType = wifiGetString(IDParam("", 0xAF471967u));
		return;
	}

	switch (natInfo[4]) {
	case 1:
		m_natType = wifiGetString(IDParam("", 0x5E258065u));
		break;
	case 2:
		m_natType = wifiGetString(IDParam("", 0x2486D6FCu));
		break;
	case 3:
		formatPercent1(m_natType, wifiGetString(IDParam("", 0xE1E9CDFAu)), L"1");
		break;
	case 4:
		formatPercent1(m_natType, wifiGetString(IDParam("", 0xE1E9CDFAu)), L"2");
		break;
	case 5:
		formatPercent1(m_natType, wifiGetString(IDParam("", 0xE1E9CDFAu)), L"3");
		break;
	default:
		m_natType = wifiGetString(IDParam("", 0xAF471967u));
		break;
	}
}

void WifiApConnStatePageHandler::UpdateSecondaryDns(void)
{
	m_secondaryDns.assign(NULL, 0);
	char buf[256];
	sce_paf_memset(buf, 0, sizeof(buf));
	if (WifiNetCtl::GetInstance()->GetInfo(19, buf) != 0) {
		if (m_ipConfig == 0 || m_ipConfig == 2) {
			m_secondaryDns = wifiGetString(IDParam("", 0x90EB777Fu));
		} else if (m_ipConfig == 1) {
			m_secondaryDns = wifiGetString(IDParam("", 0xAF471967u));
		} else {
			m_secondaryDns = wifiGetString(IDParam("", 0xAF471967u));
		}
	} else {
		WifiEncodedStr::AssignFromUtf8(m_secondaryDns, buf);
	}
}

void WifiApConnStatePageHandler::UpdatePrimaryDns(void)
{
	m_primaryDns.assign(NULL, 0);
	char buf[256];
	sce_paf_memset(buf, 0, sizeof(buf));
	if (WifiNetCtl::GetInstance()->GetInfo(18, buf) != 0) {
		if (m_ipConfig == 0 || m_ipConfig == 2) {
			m_primaryDns = wifiGetString(IDParam("", 0x90EB777Fu));
		} else if (m_ipConfig == 1) {
			m_primaryDns = wifiGetString(IDParam("", 0xAF471967u));
		} else {
			m_primaryDns = wifiGetString(IDParam("", 0xAF471967u));
		}
	} else {
		WifiEncodedStr::AssignFromUtf8(m_primaryDns, buf);
	}
}

void WifiApConnStatePageHandler::UpdateDefaultRoute(void)
{
	m_defaultRoute.assign(NULL, 0);
	char buf[256];
	sce_paf_memset(buf, 0, sizeof(buf));
	if (WifiNetCtl::GetInstance()->GetInfo(17, buf) != 0) {
		if (m_ipConfig == 0 || m_ipConfig == 2) {
			m_defaultRoute = wifiGetString(IDParam("", 0x90EB777Fu));
		} else if (m_ipConfig == 1) {
			m_defaultRoute = wifiGetString(IDParam("", 0xAF471967u));
		} else {
			m_defaultRoute = wifiGetString(IDParam("", 0xAF471967u));
		}
	} else {
		WifiEncodedStr::AssignFromUtf8(m_defaultRoute, buf);
	}
}

void WifiApConnStatePageHandler::UpdateNetmask(void)
{
	m_netmask.assign(NULL, 0);
	char buf[256];
	sce_paf_memset(buf, 0, sizeof(buf));
	if (WifiNetCtl::GetInstance()->GetInfo(16, buf) != 0) {
		if (m_ipConfig == 0 || m_ipConfig == 2) {
			m_netmask = wifiGetString(IDParam("", 0x90EB777Fu));
		} else if (m_ipConfig == 1) {
			m_netmask = wifiGetString(IDParam("", 0xAF471967u));
		} else {
			m_netmask = wifiGetString(IDParam("", 0xAF471967u));
		}
	} else {
		WifiEncodedStr::AssignFromUtf8(m_netmask, buf);
	}
}

void WifiApConnStatePageHandler::UpdateIpAddress(void)
{
	m_ipAddress.assign(NULL, 0);
	char buf[256];
	sce_paf_memset(buf, 0, sizeof(buf));
	if (WifiNetCtl::GetInstance()->GetInfo(15, buf) != 0) {
		if (m_ipConfig == 0 || m_ipConfig == 2) {
			m_ipAddrSetting = wifiGetString(IDParam("", 0x90EB777Fu));
		} else if (m_ipConfig == 1) {
			m_ipAddress = wifiGetString(IDParam("", 0xAF471967u));
		} else {
			m_ipAddress = wifiGetString(IDParam("", 0xAF471967u));
		}
	} else {
		WifiEncodedStr::AssignFromUtf8(m_ipAddress, buf);
	}
}

void WifiApConnStatePageHandler::UpdateHttpProxyPort(void)
{
	m_httpProxyPort.assign(NULL, 0);
	char num[6];
	SceUInt32 buf[64];
	sce_paf_memset(buf, 0, sizeof(buf));
	if (WifiNetCtl::GetInstance()->GetInfo(22, buf) != 0) {
		m_httpProxyPort = wifiGetString(IDParam("", 0xAF471967u));
	} else {
		sce_paf_memset(num, 0, sizeof(num));
		sce_paf_snprintf(num, sizeof(num), "%ld", buf[0]);
		WifiEncodedStr::AssignFromUtf8(m_httpProxyPort, num);
	}
}

void WifiApConnStatePageHandler::UpdateHttpProxyServer(void)
{
	m_httpProxyServer.assign(NULL, 0);
	char buf[256];
	sce_paf_memset(buf, 0, sizeof(buf));
	if (WifiNetCtl::GetInstance()->GetInfo(21, buf) != 0) {
		m_httpProxyServer = wifiGetString(IDParam("", 0xAF471967u));
	} else {
		WifiEncodedStr::AssignFromUtf8(m_httpProxyServer, buf);
	}
}

void WifiApConnStatePageHandler::UpdateAuthName(void)
{
	m_authName.assign(NULL, 0);
	char buf[256];
	sce_paf_memset(buf, 0, sizeof(buf));
	if (WifiNetCtl::GetInstance()->GetInfo(14, buf) != 0) {
		m_authName = wifiGetString(IDParam("", 0xAF471967u));
	} else {
		WifiEncodedStr::AssignFromUtf8(m_authName, buf);
	}
}

void WifiApConnStatePageHandler::UpdateDhcpHostname(void)
{
	m_dhcpHostname.assign(NULL, 0);
	char buf[256];
	sce_paf_memset(buf, 0, sizeof(buf));
	if (WifiNetCtl::GetInstance()->GetInfo(13, buf) != 0) {
		m_dhcpHostname = wifiGetString(IDParam("", 0xAF471967u));
	} else {
		WifiEncodedStr::AssignFromUtf8(m_dhcpHostname, buf);
	}
}

void WifiApConnStatePageHandler::UpdateMtu(void)
{
	m_mtu.assign(NULL, 0);
	char num[5];
	SceUInt32 buf[64];
	sce_paf_memset(buf, 0, sizeof(buf));
	if (WifiNetCtl::GetInstance()->GetInfo(4, buf) != 0) {
		m_mtu = wifiGetString(IDParam("", 0xAF471967u));
	} else {
		sce_paf_memset(num, 0, sizeof(num));
		sce_paf_snprintf(num, sizeof(num), "%ld", buf[0]);
		WifiEncodedStr::AssignFromUtf8(m_mtu, num);
	}
}

void WifiApConnStatePageHandler::UpdateMacAddress(void)
{
	m_macAddress.assign(NULL, 0);
	SceNetEtherAddr addr;
	SceUInt8 buf[256];
	sce_paf_memset(buf, 0, sizeof(buf));
	if (WifiNetCtl::GetInstance()->GetInfo(3, buf) != 0) {
		m_macAddress = wifiGetString(IDParam("", 0xAF471967u));
	} else {
		sce_paf_memcpy(&addr, buf, sizeof(addr));
		char strBuf[64];
		strBuf[0] = '\0';
		sceNetEtherNtostr(&addr, strBuf, sizeof(strBuf));
		WifiEncodedStr::AssignFromUtf8(m_macAddress, strBuf);
	}
}

void WifiApConnStatePageHandler::UpdateChannel(void)
{
	m_channel.assign(NULL, 0);
	if (m_device == 1) {
		m_channel = wifiGetString(IDParam("", 0xAF471967u));
		return;
	}
	char num[3];
	SceUInt32 buf[64];
	sce_paf_memset(buf, 0, sizeof(buf));
	if (WifiNetCtl::GetInstance()->GetInfo(11, buf) != 0) {
		m_channel = wifiGetString(IDParam("", 0xAF471967u));
	} else {
		sce_paf_memset(num, 0, sizeof(num));
		sce_paf_snprintf(num, sizeof(num), "%ld", buf[0]);
		WifiEncodedStr::AssignFromUtf8(m_channel, num);
	}
}

void WifiApConnStatePageHandler::UpdateRssi(void)
{
	m_rssi.assign(NULL, 0);
	if (m_device == 1) {
		m_rssi = wifiGetString(IDParam("", 0xAF471967u));
		return;
	}
	SceUInt32 buf[64];
	sce_paf_memset(buf, 0, sizeof(buf));
	if (WifiNetCtl::GetInstance()->GetInfo(10, buf) != 0) {
		m_rssi = wifiGetString(IDParam("", 0xAF471967u));
	} else {
		wchar_t num[10];
		sce_paf_memset(num, 0, 10);
		sce_paf_swprintf(num, 10, L"%ld", buf[0]);
		formatPercent1(m_rssi, wifiGetString(IDParam("", 0xFA3A46EEu)), num);
	}
}

void WifiApConnStatePageHandler::UpdateBssid(void)
{
	m_bssid.assign(NULL, 0);
	if (m_device == 1) {
		m_bssid = wifiGetString(IDParam("", 0xAF471967u));
		return;
	}
	SceUInt8 buf[256];
	sce_paf_memset(buf, 0, sizeof(buf));
	if (WifiNetCtl::GetInstance()->GetInfo(6, buf) != 0) {
		m_bssid = wifiGetString(IDParam("", 0xAF471967u));
	} else {
		SceNetEtherAddr addr;
		sce_paf_memcpy(&addr, buf, sizeof(addr));
		char strBuf[64];
		strBuf[0] = '\0';
		sceNetEtherNtostr(&addr, strBuf, sizeof(strBuf));
		WifiEncodedStr::AssignFromUtf8(m_bssid, strBuf);
	}
}

void WifiApConnStatePageHandler::UpdateSsid(void)
{
	m_ssid.assign(NULL, 0);
	if (m_device == 1) {
		m_ssid = L"-";
		return;
	}
	char buf[256];
	sce_paf_memset(buf, 0, sizeof(buf));
	if (WifiNetCtl::GetInstance()->GetInfo(7, buf) != 0) {
		m_ssid = wifiGetString(IDParam("", 0xAF471967u));
	} else {
		WifiEncodedStr::AssignFromUtf8(m_ssid, buf);
	}
}

void WifiApConnStatePageHandler::UpdateConfName(void)
{
	m_confName.assign(NULL, 0);
	char buf[256];
	sce_paf_memset(buf, 0, sizeof(buf));
	if (WifiNetCtl::GetInstance()->GetInfo(1, buf) != 0) {
		m_confName = wifiGetString(IDParam("", 0xAF471967u));
	} else {
		WifiEncodedStr::AssignFromUtf8(m_confName, buf);
	}
}

void WifiApConnStatePageHandler::UpdateHttpProxySetting(void)
{
	m_httpProxyFlag = -1;
	m_httpProxySetting.assign(NULL, 0);
	SceUInt32 buf[64];
	sce_paf_memset(buf, 0, sizeof(buf));
	if (WifiNetCtl::GetInstance()->GetInfo(20, buf) != 0) {
		m_httpProxySetting = wifiGetString(IDParam("", 0xAF471967u));
		return;
	}
	m_httpProxyFlag = (SceInt32)buf[0];
	if (m_httpProxyFlag == 1) {
		m_httpProxySetting = wifiGetString(IDParam("", 0xA4FD07FCu));
	} else if (m_httpProxyFlag == 0) {
		m_httpProxySetting = wifiGetString(IDParam("", 0xA9F8D581u));
	} else {
		m_httpProxySetting = wifiGetString(IDParam("", 0xAF471967u));
	}
}

void WifiApConnStatePageHandler::UpdateIpConfigSetting(void)
{
	m_ipConfig = -1;
	m_ipAddrSetting.assign(NULL, 0);
	SceUInt32 buf[64];
	sce_paf_memset(buf, 0, sizeof(buf));
	if (WifiNetCtl::GetInstance()->GetInfo(12, buf) != 0) {
		m_ipAddrSetting = wifiGetString(IDParam("", 0xAF471967u));
		return;
	}
	m_ipConfig = (SceInt32)buf[0];
	if (m_ipConfig == 0) {
		m_ipAddrSetting = wifiGetString(IDParam("", 0x90EB777Fu));
	} else if (m_ipConfig == 1) {
		m_ipAddrSetting = wifiGetString(IDParam("", 0x8361A949u));
	} else if (m_ipConfig == 2) {
		m_ipAddrSetting = wifiGetString(IDParam("", 0x0B56C5DCu));
	} else {
		m_ipAddrSetting = wifiGetString(IDParam("", 0xAF471967u));
	}
}

void WifiApConnStatePageHandler::UpdateSecurity(void)
{
	m_securityType = -1;
	m_security.assign(NULL, 0);
	if (m_device != 0) {
		m_security = wifiGetString(IDParam("", 0xAF471967u));
		return;
	}
	SceUInt32 buf[64];
	sce_paf_memset(buf, 0, sizeof(buf));
	if (WifiNetCtl::GetInstance()->GetInfo(8, buf) != 0) {
		m_security = wifiGetString(IDParam("", 0xAF471967u));
		return;
	}
	m_securityType = (SceInt32)buf[0];
	switch (m_securityType) {
	case 0:
		m_security = wifiGetString(IDParam("", 0x8B69CF2Fu));
		break;
	case 1:
		m_security = wifiGetString(IDParam("", 0x6A8F019Fu));
		break;
	case 2:
		m_security = wifiGetString(IDParam("", 0xD693B4EEu));
		break;
	case 3:
		m_security = wifiGetString(IDParam("", 0xF3A9C70Cu));
		break;
	case 4:
		m_security = wifiGetString(IDParam("", 0x26D7BDCBu));
		break;
	case 5:
		m_security = wifiGetString(IDParam("", 0xCE8D3F9Eu));
		break;
	case 6:
		m_security = wifiGetString(IDParam("", 0x4820E8ADu));
		break;
	default:
		m_security = wifiGetString(IDParam("", 0xAF471967u));
		break;
	}
}

void WifiApConnStatePageHandler::UpdateDevice(void)
{
	m_device = -1;
	SceUInt32 buf[64];
	sce_paf_memset(buf, 0, sizeof(buf));
	if (WifiNetCtl::GetInstance()->GetInfo(2, buf) != 0) {
		m_device = -1;
		m_network = wifiGetString(IDParam("", 0xF8D7E8CFu));
	} else {
		m_device = (SceInt32)buf[0];
		if (m_device == 2) {
			m_network = wifiGetString(IDParam("", 0x7C3576E5u));
		} else if (m_device == 0) {
			m_network = wifiGetString(IDParam("", 0x8F0CA453u));
		} else if (m_device == 1) {
			m_network = wifiGetString(IDParam("", 0xE464231Au));
		} else {
			m_network = wifiGetString(IDParam("", 0xF8D7E8CFu));
		}
	}
}

inline __attribute__((always_inline)) void WifiApConnStatePageHandler::RefreshAll(void)
{
	UpdateDevice();
	if (m_device == 2) {
		m_isMobile = true;
		UpdateIpAddress();
		UpdateNetmask();
		UpdateDefaultRoute();
		UpdatePrimaryDns();
		UpdateSecondaryDns();
		UpdateNatType();
	} else {
		m_isMobile = false;
		UpdateSecurity();
		UpdateIpConfigSetting();
		UpdateHttpProxySetting();
		UpdateConfName();
		UpdateSsid();
		UpdateBssid();
		UpdateRssi();
		UpdateChannel();
		UpdateIpAddress();
		UpdateNetmask();
		UpdateDefaultRoute();
		UpdatePrimaryDns();
		UpdateSecondaryDns();
		UpdateMacAddress();
		UpdateMtu();
		UpdateNatType();
		if (m_ipConfig == 0)
			UpdateDhcpHostname();
		if (m_ipConfig == 2)
			UpdateAuthName();
		if (m_httpProxyFlag == 1) {
			UpdateHttpProxyServer();
			UpdateHttpProxyPort();
		}
	}
}

void WifiApConnStatePageHandler::onInit(void)
{
	RefreshAll();
	StartRefreshTimer();
}

void WifiApConnStatePageHandler::OnRefreshTimerCb(SceInt32, ui::Handler *, ui::Event *, void *userData)
{
	WifiApConnStatePageHandler *self = (WifiApConnStatePageHandler *)userData;
	self->RefreshAll();
	UIManager::reloadPage(true, NULL);
	self->StartRefreshTimer();
}

} /* namespace */

WifiPageHandlerBase *wifiCreateApConnStatePageHandler(void)
{
	return new WifiApConnStatePageHandler();
}
