#include "wifi_settings_internal.h"

extern "C" {
int32_t ScePafMisc_C51EF81D(void);
}

namespace {

static const char *const kOkButtonId = "_ok";
static const char *const kCancelButtonId = "_cancel";

class WifiApEditErrorFocusHandler : public CommonGuiDialogHandler {
public:
	explicit WifiApEditErrorFocusHandler(const char *elementId) : m_elementId(elementId) {}
	virtual ~WifiApEditErrorFocusHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)button;
		wifiCloseCommonDialog(value);
		UIManager::editText(m_elementId);
	}
private:
	const char *m_elementId;
};

class WifiApEditSimpleErrorHandler : public CommonGuiDialogHandler {
public:
	virtual ~WifiApEditSimpleErrorHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button) { (void)button; wifiCloseCommonDialog(value); }
};

class WifiApEditPageHandler : public WifiPageHandlerBase {
public:
	WifiApEditPageHandler();
	virtual ~WifiApEditPageHandler() {}

	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible);
	virtual SceInt32 onGetValue(const char *elementId, void *value);
	virtual SceInt32 onElementCreated(const char *elementId, void *element);
	virtual SceInt32 onElementSelect(const char *elementId, const char *value, void *arg);
	virtual SceInt32 onSetValue(const char *elementId, const char *value, void *arg);
	virtual void onInit(void);

	void OnDisconnectForReconnect(SceInt32 eventType);

private:
	class ReconnectAdapter : public WifiNetCtlEventHandler {
	public:
		explicit ReconnectAdapter(WifiApEditPageHandler *owner) : m_owner(owner) {}
		virtual ~ReconnectAdapter() {}
		virtual void OnEvent(SceInt32 ev, SceInt32) { m_owner->OnDisconnectForReconnect(ev); }
	private:
		WifiApEditPageHandler *m_owner;
	};

	bool IsEthMode(void) const { return wifiIsEasySetupMode() || wifiIsDolceSubMode(); }
	void UpdateOkButton(void);
	bool IsCurrentlyConnectedAp(void);
	SceInt32 SaveConfName(void);
	SceInt32 SaveAllToRegistry(void);
	SceInt32 SavePsSpotToRegistry(void);
	void EndAllEditing(void);
	SceInt32 ValidateAll(void);
	SceInt32 ReadConfNameBox(void);
	SceInt32 ReadDhcpHostBox(void);
	SceInt32 ReadIpAddrBox(void);
	SceInt32 ReadNetmaskBox(void);
	SceInt32 ReadGatewayBox(void);
	SceInt32 ReadAuthNameBox(void);
	SceInt32 ReadAuthKeyBox(void);
	SceInt32 ReadDns1Box(void);
	SceInt32 ReadDns2Box(void);
	SceInt32 ReadProxyServerBox(void);
	SceInt32 ReadProxyPortBox(void);
	SceInt32 ReadMtuBox(void);
	SceInt32 ReadAllTextBoxes(void);
	SceInt32 ReconnectEth(void);

	SceInt32 LoadIpAddr(void);
	SceInt32 LoadNetmask(void);
	SceInt32 LoadGateway(void);
	SceInt32 LoadAuthName(void);
	SceInt32 LoadAuthKey(void);
	SceInt32 LoadDhcpHost(void);
	SceInt32 LoadProxyServer(void);
	SceInt32 LoadPrimaryDns(void);
	SceInt32 LoadSecondaryDns(void);
	void LoadDetailFields(void);
	void LoadModeFlags(void);
	void LoadSsid(void);
	void LoadConfName(void);

	__attribute__((always_inline))
	paf::ui::TextBox *FindTextBoxAndBind(paf::ui::Widget *parent, paf::ui::HandlerCB fn)
	{
		paf::ui::Widget *c = parent->FindChild(paf::IDParam("menuitem_value"), 0);
		paf::ui::TextBox *tb = (c && c->IsInherit(paf::ui::TextBox::TypeName()))
			? static_cast<paf::ui::TextBox *>(c) : NULL;
		if (tb)
			tb->AddEventListener(0x1000000C, new paf::ui::EventCBListener(fn, this), false);
		return tb;
	}

	static void OnConfNameChanged(SceInt32, paf::ui::Handler *h, paf::ui::Event *, void *ud);
	static void OnDhcpHostChanged(SceInt32, paf::ui::Handler *h, paf::ui::Event *, void *ud);
	static void OnAuthNameChanged(SceInt32, paf::ui::Handler *h, paf::ui::Event *, void *ud);
	static void OnAuthKeyChanged(SceInt32, paf::ui::Handler *h, paf::ui::Event *, void *ud);
	static void OnIpAddrChanged(SceInt32, paf::ui::Handler *h, paf::ui::Event *, void *ud);
	static void OnNetmaskChanged(SceInt32, paf::ui::Handler *h, paf::ui::Event *, void *ud);
	static void OnGatewayChanged(SceInt32, paf::ui::Handler *h, paf::ui::Event *, void *ud);
	static void OnDns1Changed(SceInt32, paf::ui::Handler *h, paf::ui::Event *, void *ud);
	static void OnDns2Changed(SceInt32, paf::ui::Handler *h, paf::ui::Event *, void *ud);
	static void OnProxyServerChanged(SceInt32, paf::ui::Handler *h, paf::ui::Event *, void *ud);
	static void OnProxyPortChanged(SceInt32, paf::ui::Handler *h, paf::ui::Event *, void *ud);
	static void OnMtuChanged(SceInt32, paf::ui::Handler *h, paf::ui::Event *, void *ud);

	paf::wstring m_confName;       /* +0x04 */
	paf::wstring m_origConfName;   /* +0x10 */
	paf::wstring m_ssid;           /* +0x1c */
	paf::wstring m_dhcpHost;       /* +0x28 */
	paf::wstring m_authName;       /* +0x34 */
	paf::wstring m_authKey;        /* +0x40 */
	paf::wstring m_ipAddr;         /* +0x4c */
	paf::wstring m_netmask;        /* +0x58 */
	paf::wstring m_gateway;        /* +0x64 */
	paf::wstring m_dns1;           /* +0x70 */
	paf::wstring m_dns2;           /* +0x7c */
	paf::wstring m_proxyServer;    /* +0x88 */
	SceInt32 m_ipConfig;           /* +0x94 */
	SceInt32 m_security;           /* +0x98 */
	SceInt32 m_dnsFlag;            /* +0x9c */
	SceInt32 m_dhcpFlag;           /* +0xa0 */
	SceInt32 m_proxyFlag;          /* +0xa4 */
	SceInt32 m_proxyPort;          /* +0xa8 */
	SceInt32 m_mtu;                /* +0xac */
	SceInt32 m_mtuFlag;            /* +0xb0 */
	SceInt32 m_autoConnect;        /* +0xb4 */
	SceInt32 m_confType;           /* +0xb8 */
	WifiNetRegConfig m_netCfg;     /* +0xbc */
	void *m_confNameElem;          /* +0x534 */
	bool m_fromEasySetup;          /* +0x538 */
	paf::ui::TextBox *m_tbConfName;
	paf::ui::TextBox *m_tbDhcpHost;
	paf::ui::TextBox *m_tbAuthName;
	paf::ui::TextBox *m_tbAuthKey;
	paf::ui::TextBox *m_tbIpAddr;
	paf::ui::TextBox *m_tbNetmask;
	paf::ui::TextBox *m_tbGateway;
	paf::ui::TextBox *m_tbDns1;
	paf::ui::TextBox *m_tbDns2;
	paf::ui::TextBox *m_tbProxyServer;
	paf::ui::TextBox *m_tbProxyPort;
	paf::ui::TextBox *m_tbMtu;
};

WifiApEditPageHandler::WifiApEditPageHandler()
	: m_ipConfig(0)
	, m_security(0)
	, m_dnsFlag(0)
	, m_dhcpFlag(0)
	, m_proxyFlag(0)
	, m_proxyPort(0)
	, m_mtu(0)
	, m_mtuFlag(0)
	, m_autoConnect(0)
	, m_confType(0)
	, m_confNameElem(NULL)
	, m_fromEasySetup(false)
	, m_tbConfName(NULL)
	, m_tbDhcpHost(NULL)
	, m_tbAuthName(NULL)
	, m_tbAuthKey(NULL)
	, m_tbIpAddr(NULL)
	, m_tbNetmask(NULL)
	, m_tbGateway(NULL)
	, m_tbDns1(NULL)
	, m_tbDns2(NULL)
	, m_tbProxyServer(NULL)
	, m_tbProxyPort(NULL)
	, m_tbMtu(NULL)
{
	sce_paf_memset(&m_netCfg, 0, sizeof(m_netCfg));
}

SceInt32 WifiApEditPageHandler::onCheckVisible(const char *elementId, bool *visible)
{
	*visible = false;
	if (IsEthMode()) {
		if (sce_paf_strcmp(elementId, "id_ap_conn_name") == 0 ||
		    sce_paf_strcmp(elementId, "id_ap_ssid") == 0 ||
		    sce_paf_strcmp(elementId, "id_ap_security") == 0 ||
		    sce_paf_strcmp(elementId, "id_auto_connect") == 0) {
			return 0;
		}
	}

	if (m_confType == 1 && wifiIsRegionJapan()) {
		if (sce_paf_strcmp(elementId, "id_ap_conn_name") == 0 ||
		    sce_paf_strcmp(elementId, "id_auto_connect") == 0) {
			*visible = true;
		}
		return 0;
	}

	if (sce_paf_strcmp(elementId, "id_ap_conn_name") == 0 ||
	    sce_paf_strcmp(elementId, "id_ap_ssid") == 0 ||
	    sce_paf_strcmp(elementId, "id_ap_security") == 0 ||
	    sce_paf_strcmp(elementId, "id_ip_addr_setting") == 0 ||
	    sce_paf_strcmp(elementId, "id_http_proxy_setting") == 0 ||
	    sce_paf_strcmp(elementId, "id_mtu_settings") == 0 ||
	    sce_paf_strcmp(elementId, "id_auto_connect") == 0) {
		*visible = true;
		return 0;
	}
	if ((sce_paf_strcmp(elementId, "id_ip_addr") == 0 ||
	     sce_paf_strcmp(elementId, "id_netmask") == 0 ||
	     sce_paf_strcmp(elementId, "id_default_gateway") == 0) && m_ipConfig == 1) {
		*visible = true;
		return 0;
	}
	if ((sce_paf_strcmp(elementId, "id_auth_name") == 0 ||
	     sce_paf_strcmp(elementId, "id_auth_key") == 0) && m_ipConfig == 2) {
		*visible = true;
		return 0;
	}
	if (sce_paf_strcmp(elementId, "id_dhcp_setting") == 0 && m_ipConfig == 0) {
		*visible = true;
		return 0;
	}
	if (sce_paf_strcmp(elementId, "id_dhcp_hostname") == 0 && m_ipConfig == 0 && m_dhcpFlag == 1) {
		*visible = true;
		return 0;
	}
	if ((sce_paf_strcmp(elementId, "id_dns_primary") == 0 ||
	     sce_paf_strcmp(elementId, "id_dns_secondary") == 0) && (m_ipConfig == 1 || m_dnsFlag == 1)) {
		*visible = true;
		return 0;
	}
	if (sce_paf_strcmp(elementId, "id_dns_setting") == 0 && m_ipConfig != 1) {
		*visible = true;
		return 0;
	}
	if ((sce_paf_strcmp(elementId, "id_http_proxy_server") == 0 ||
	     sce_paf_strcmp(elementId, "id_http_proxy_port") == 0) && m_proxyFlag == 1) {
		*visible = true;
		return 0;
	}
	if (sce_paf_strcmp(elementId, "id_mtu") == 0 && m_mtuFlag == 1)
		*visible = true;
	return 0;
}

SceInt32 WifiApEditPageHandler::onGetValue(const char *elementId, void *value)
{
	paf::string utf8;
	if (sce_paf_strcmp(elementId, "id_ap_conn_name") == 0) {
		m_confNameElem = value;
		paf::common::Utf16ToUtf8(m_confName, &utf8);
		SceAppSettings_736A13B1((Element *)value, utf8.c_str());
	}
	if (sce_paf_strcmp(elementId, "id_ap_ssid") == 0) {
		paf::common::Utf16ToUtf8(m_ssid, &utf8);
		SceAppSettings_736A13B1((Element *)value, utf8.c_str());
	}
	if (sce_paf_strcmp(elementId, "id_ap_security") == 0) {
		SceUInt32 id = 0x8B69CF2Fu; /* msg_none */
		if (m_security == 1)
			id = 0x6A8F019Fu; /* msg_wep */
		else if (m_security == 2)
			id = 0xD693B4EEu; /* msg_wpapsk_wpa2psk */
		paf::wstring sec = wifiGetString(paf::IDParam(id));
		paf::common::Utf16ToUtf8(sec, &utf8);
		SceAppSettings_736A13B1((Element *)value, utf8.c_str());
	}
	if (sce_paf_strcmp(elementId, "id_ip_addr_setting") == 0) {
		if (m_ipConfig == 0) SceAppSettings_736A13B1((Element *)value, "0");
		else if (m_ipConfig == 1) SceAppSettings_736A13B1((Element *)value, "1");
		else if (m_ipConfig == 2) SceAppSettings_736A13B1((Element *)value, "2");
	}
	if (sce_paf_strcmp(elementId, "id_dns_setting") == 0) {
		if (m_dnsFlag != 0 && m_dnsFlag != -1) {
			SceAppSettings_5FD4997E((Element *)value, "texture_type", "center");
			SceAppSettings_736A13B1((Element *)value, "1");
		} else {
			SceAppSettings_5FD4997E((Element *)value, "texture_type", "bottom");
			SceAppSettings_736A13B1((Element *)value, "0");
		}
	}
	if (sce_paf_strcmp(elementId, "id_http_proxy_setting") == 0) {
		SceAppSettings_5FD4997E((Element *)value, "texture_type", m_proxyFlag ? "top" : "");
		SceAppSettings_736A13B1((Element *)value, m_proxyFlag ? "1" : "0");
	}
	if (sce_paf_strcmp(elementId, "id_dhcp_setting") == 0)
		SceAppSettings_736A13B1((Element *)value, m_dhcpFlag ? "1" : "0");
	if (sce_paf_strcmp(elementId, "id_ip_addr") == 0) {
		paf::common::Utf16ToUtf8(m_ipAddr, &utf8);
		SceAppSettings_736A13B1((Element *)value, utf8.c_str());
	}
	if (sce_paf_strcmp(elementId, "id_netmask") == 0) {
		paf::common::Utf16ToUtf8(m_netmask, &utf8);
		SceAppSettings_736A13B1((Element *)value, utf8.c_str());
	}
	if (sce_paf_strcmp(elementId, "id_default_gateway") == 0) {
		paf::common::Utf16ToUtf8(m_gateway, &utf8);
		SceAppSettings_736A13B1((Element *)value, utf8.c_str());
	}
	if (sce_paf_strcmp(elementId, "id_auth_name") == 0) {
		paf::common::Utf16ToUtf8(m_authName, &utf8);
		SceAppSettings_736A13B1((Element *)value, utf8.c_str());
	}
	if (sce_paf_strcmp(elementId, "id_auth_key") == 0) {
		paf::common::Utf16ToUtf8(m_authKey, &utf8);
		SceAppSettings_736A13B1((Element *)value, utf8.c_str());
	}
	if (sce_paf_strcmp(elementId, "id_dhcp_hostname") == 0) {
		paf::common::Utf16ToUtf8(m_dhcpHost, &utf8);
		SceAppSettings_736A13B1((Element *)value, utf8.c_str());
	}
	if (sce_paf_strcmp(elementId, "id_dns_primary") == 0) {
		paf::common::Utf16ToUtf8(m_dns1, &utf8);
		SceAppSettings_736A13B1((Element *)value, utf8.c_str());
	}
	if (sce_paf_strcmp(elementId, "id_dns_secondary") == 0) {
		paf::common::Utf16ToUtf8(m_dns2, &utf8);
		SceAppSettings_736A13B1((Element *)value, utf8.c_str());
	}
	if (sce_paf_strcmp(elementId, "id_http_proxy_server") == 0) {
		paf::common::Utf16ToUtf8(m_proxyServer, &utf8);
		SceAppSettings_736A13B1((Element *)value, utf8.c_str());
	}
	if (sce_paf_strcmp(elementId, "id_http_proxy_port") == 0 && m_proxyPort > 0) {
		char buf[6];
		sce_paf_memset(buf, 0, sizeof(buf));
		sce_paf_snprintf(buf, sizeof(buf), "%ld", m_proxyPort);
		SceAppSettings_736A13B1((Element *)value, buf);
	}
	if (sce_paf_strcmp(elementId, "id_mtu_settings") == 0) {
		SceAppSettings_5FD4997E((Element *)value, "texture_type", m_mtuFlag ? "top" : "");
		SceAppSettings_736A13B1((Element *)value, m_mtuFlag ? "1" : "0");
	}
	if (sce_paf_strcmp(elementId, "id_mtu") == 0 && m_mtu > 0) {
		char buf[5];
		sce_paf_memset(buf, 0, sizeof(buf));
		sce_paf_snprintf(buf, sizeof(buf), "%ld", m_mtu);
		SceAppSettings_736A13B1((Element *)value, buf);
	}
	if (sce_paf_strcmp(elementId, "id_auto_connect") == 0)
		SceAppSettings_736A13B1((Element *)value, (m_autoConnect == 1) ? "0" : "1");
	return 0;
}

void WifiApEditPageHandler::UpdateOkButton(void)
{
	bool ok = true;
	if (m_confType == 1 && wifiIsRegionJapan()) {
		if (m_confName.empty() && !IsEthMode())
			ok = false;
	} else {
		if (m_confName.empty() && !IsEthMode())
			ok = false;
		if (m_ipConfig == 2 && m_authName.empty())
			ok = false;
		if (m_dnsFlag == 1 && m_dns1.empty())
			ok = false;
		if (m_ipConfig == 1) {
			if (m_ipAddr.empty() || m_netmask.empty())
				ok = false;
		} else if (m_ipConfig == 0 && m_dhcpFlag == 1 && m_dhcpHost.empty()) {
			ok = false;
		}
		if (m_proxyFlag == 1 && (m_proxyServer.empty() || m_proxyPort == 0))
			ok = false;
		if (m_mtuFlag == 1 && (m_mtu < 576 || m_mtu > 1500))
			ok = false;
	}
	UIManager::setFooterButtonStatus(ok ? 1 : 2, kOkButtonId);
}

SceInt32 WifiApEditPageHandler::onElementCreated(const char *elementId, void *element)
{
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(element);
	if (sce_paf_strcmp(elementId, "id_ap_conn_name") == 0)
		m_tbConfName = FindTextBoxAndBind(w, OnConfNameChanged);
	if (sce_paf_strcmp(elementId, "id_dhcp_hostname") == 0)
		m_tbDhcpHost = FindTextBoxAndBind(w, OnDhcpHostChanged);
	if (sce_paf_strcmp(elementId, "id_auth_name") == 0)
		m_tbAuthName = FindTextBoxAndBind(w, OnAuthNameChanged);
	if (sce_paf_strcmp(elementId, "id_auth_key") == 0)
		m_tbAuthKey = FindTextBoxAndBind(w, OnAuthKeyChanged);
	if (sce_paf_strcmp(elementId, "id_ip_addr_setting") == 0) {
		if ((ScePafMisc_C51EF81D() & 1) != 0) {
			paf::ui::Widget *t = w->FindChild(paf::IDParam("menuitem_title"), 0);
			if (t && t->IsInherit(paf::ui::Text::TypeName())) {
				paf::ui::Text *txt = static_cast<paf::ui::Text *>(t);
				txt->SetStyleAttribute((paf::graph::TextStyleAttribute)14, 0, 0, false);
				txt->SetLayoutAttribute((paf::graph::TextLayoutAttribute)18, false);
			}
		}
	}
	if (sce_paf_strcmp(elementId, "id_ip_addr") == 0)
		m_tbIpAddr = FindTextBoxAndBind(w, OnIpAddrChanged);
	if (sce_paf_strcmp(elementId, "id_netmask") == 0)
		m_tbNetmask = FindTextBoxAndBind(w, OnNetmaskChanged);
	if (sce_paf_strcmp(elementId, "id_default_gateway") == 0)
		m_tbGateway = FindTextBoxAndBind(w, OnGatewayChanged);
	if (sce_paf_strcmp(elementId, "id_dns_primary") == 0)
		m_tbDns1 = FindTextBoxAndBind(w, OnDns1Changed);
	if (sce_paf_strcmp(elementId, "id_dns_secondary") == 0)
		m_tbDns2 = FindTextBoxAndBind(w, OnDns2Changed);
	if (sce_paf_strcmp(elementId, "id_http_proxy_server") == 0)
		m_tbProxyServer = FindTextBoxAndBind(w, OnProxyServerChanged);
	if (sce_paf_strcmp(elementId, "id_http_proxy_port") == 0)
		m_tbProxyPort = FindTextBoxAndBind(w, OnProxyPortChanged);
	if (sce_paf_strcmp(elementId, "id_mtu") == 0)
		m_tbMtu = FindTextBoxAndBind(w, OnMtuChanged);
	if (sce_paf_strcmp(elementId, kOkButtonId) == 0)
		UpdateOkButton();
	return 0;
}

bool WifiApEditPageHandler::IsCurrentlyConnectedAp(void)
{
	char buf[256];
	sce_paf_memset(buf, 0, sizeof(buf));
	if (WifiNetCtl::GetInstance()->GetInfo(2, buf) != 0)
		return false;
	SceInt32 dev = *reinterpret_cast<SceInt32 *>(buf);
	if (dev == 1) {
		if (WifiNetCtl::GetInstance()->GetInfo(1, buf) != 0)
			return false;
		paf::string utf8;
		paf::common::Utf16ToUtf8(m_origConfName, &utf8);
		return sce_paf_strcmp(utf8.c_str(), buf) == 0;
	}
	if (WifiNetCtl::GetInstance()->GetInfo(7, buf) != 0)
		return false;
	paf::string utf8;
	paf::common::Utf16ToUtf8(m_ssid, &utf8);
	return sce_paf_strcmp(utf8.c_str(), buf) == 0;
}

SceInt32 WifiApEditPageHandler::SaveConfName(void)
{
	if (IsEthMode() || m_confName.empty())
		return 0;
	paf::string utf8;
	paf::common::Utf16ToUtf8(m_confName, &utf8);
	char src[256];
	char dst[65];
	sce_paf_memset(src, 0, sizeof(src));
	sce_paf_memset(dst, 0, sizeof(dst));
	sce_paf_memcpy(src, utf8.c_str(), utf8.size() + 1);
	wifiTruncateUtf8(src, 64);
	sce_paf_memcpy(dst, src, sce_paf_strlen(src) + 1);
	wifiSelectedApRegSetStr("/COMMON/conf_name", dst);
	paf::common::Utf8ToUtf16(dst, &m_confName);
	return 0;
}

SceInt32 WifiApEditPageHandler::SaveAllToRegistry(void)
{
	WifiApInfo *ap = IsEthMode() ? NULL : wifiGetSelectedSavedAp();
	if (!IsEthMode() && !ap)
		return (SceInt32)0x80102300;

	paf::string utf8;
	if (m_ipConfig == 1) {
		paf::common::Utf16ToUtf8(m_ipAddr, &utf8);
		if (IsEthMode()) wifiRegSetStr("/CONFIG/NET/ETH", "/IP/ip_address", utf8.c_str());
		else wifiSelectedApRegSetStr("/IP/ip_address", utf8.c_str());
		sce_paf_memcpy(m_netCfg.ipAddress, utf8.c_str(), utf8.size() + 1);

		paf::common::Utf16ToUtf8(m_netmask, &utf8);
		if (IsEthMode()) wifiRegSetStr("/CONFIG/NET/ETH", "/IP/netmask", utf8.c_str());
		else wifiSelectedApRegSetStr("/IP/netmask", utf8.c_str());
		sce_paf_memcpy(m_netCfg.netmask, utf8.c_str(), utf8.size() + 1);

		paf::common::Utf16ToUtf8(m_gateway, &utf8);
		if (IsEthMode()) wifiRegSetStr("/CONFIG/NET/ETH", "/IP/default_route", utf8.c_str());
		else wifiSelectedApRegSetStr("/IP/default_route", utf8.c_str());
		sce_paf_memcpy(m_netCfg.defaultRoute, utf8.c_str(), utf8.size() + 1);
	} else if (m_ipConfig == 2) {
		paf::common::Utf16ToUtf8(m_authName, &utf8);
		if (IsEthMode()) wifiRegSetStr("/CONFIG/NET/ETH", "/IP/auth_name", utf8.c_str());
		else wifiSelectedApRegSetStr("/IP/auth_name", utf8.c_str());
		sce_paf_memcpy(m_netCfg.authName, utf8.c_str(), utf8.size() + 1);

		paf::common::Utf16ToUtf8(m_authKey, &utf8);
		if (IsEthMode()) wifiRegSetStr("/CONFIG/NET/ETH", "/IP/auth_key", utf8.c_str());
		else wifiSelectedApRegSetStr("/IP/auth_key", utf8.c_str());
		sce_paf_memcpy(m_netCfg.authKey, utf8.c_str(), utf8.size() + 1);
	} else if (m_ipConfig == 0) {
		if (m_dhcpFlag == 0)
			m_dhcpHost.clear();
		paf::common::Utf16ToUtf8(m_dhcpHost, &utf8);
		if (IsEthMode()) wifiRegSetStr("/CONFIG/NET/ETH", "/IP/dhcp_hostname", utf8.c_str());
		else wifiSelectedApRegSetStr("/IP/dhcp_hostname", utf8.c_str());
		sce_paf_memcpy(m_netCfg.dhcpHostname, utf8.c_str(), utf8.size() + 1);
	}

	if (m_proxyFlag == 1) {
		paf::common::Utf16ToUtf8(m_proxyServer, &utf8);
		if (IsEthMode()) wifiRegSetStr("/CONFIG/NET/ETH", "/APP/http_proxy_server", utf8.c_str());
		else wifiSelectedApRegSetStr("/APP/http_proxy_server", utf8.c_str());
		sce_paf_memcpy(m_netCfg.httpProxyServer, utf8.c_str(), utf8.size() + 1);
		if (m_proxyPort > 0 && m_proxyPort < 0xFFFF) {
			if (IsEthMode()) wifiRegSetInt("/CONFIG/NET/ETH", "/APP/http_proxy_port", m_proxyPort);
			else wifiSelectedApRegSetInt("/APP/http_proxy_port", m_proxyPort);
			m_netCfg.httpProxyPort = m_proxyPort;
		}
	}

	if (m_dnsFlag == 1 || m_ipConfig == 1) {
		paf::common::Utf16ToUtf8(m_dns1, &utf8);
		if (IsEthMode()) wifiRegSetStr("/CONFIG/NET/ETH", "/IP/primary_dns", utf8.c_str());
		else wifiSelectedApRegSetStr("/IP/primary_dns", utf8.c_str());
		sce_paf_memcpy(m_netCfg.primaryDns, utf8.c_str(), utf8.size() + 1);

		paf::common::Utf16ToUtf8(m_dns2, &utf8);
		if (IsEthMode()) wifiRegSetStr("/CONFIG/NET/ETH", "/IP/secondary_dns", utf8.c_str());
		else wifiSelectedApRegSetStr("/IP/secondary_dns", utf8.c_str());
		sce_paf_memcpy(m_netCfg.secondaryDns, utf8.c_str(), utf8.size() + 1);
	}

	SaveConfName();
	if (!IsEthMode()) {
		paf::common::Utf16ToUtf8(m_confName, &utf8);
		sce_paf_memcpy(m_netCfg.confName, utf8.c_str(), utf8.size() + 1);
	}

	if (m_mtuFlag == 0)
		m_mtu = 0;
	if (m_mtu == 0 || (m_mtu >= 576 && m_mtu <= 1500)) {
		if (IsEthMode()) wifiRegSetInt("/CONFIG/NET/ETH", "/COMMON/mtu", m_mtu);
		else wifiSelectedApRegSetInt("/COMMON/mtu", m_mtu);
		m_netCfg.mtu = m_mtu;
	}

	if (IsEthMode()) {
		wifiRegSetInt("/CONFIG/NET/ETH", "/IP/ip_config", m_ipConfig);
		wifiRegSetInt("/CONFIG/NET/ETH", "/IP/dns_flag", m_dnsFlag);
		wifiRegSetInt("/CONFIG/NET/ETH", "/APP/http_proxy_flag", m_proxyFlag);
	} else {
		wifiSelectedApRegSetInt("/IP/ip_config", m_ipConfig);
		wifiSelectedApRegSetInt("/IP/dns_flag", m_dnsFlag);
		wifiSelectedApRegSetInt("/APP/http_proxy_flag", m_proxyFlag);
		wifiSelectedApRegSetInt("/WIFI/wifi_security", m_security);
		wifiSelectedApRegSetInt("/COMMON/enable_auto_connect", m_autoConnect);
		m_netCfg.wifiSecurity = m_security;
		m_netCfg.enableAutoConnect = m_autoConnect;
	}
	m_netCfg.ipConfig = m_ipConfig;
	m_netCfg.dnsFlag = m_dnsFlag;
	m_netCfg.httpProxyFlag = m_proxyFlag;

	if (!IsEthMode() && ap) {
		paf::common::Utf16ToUtf8(m_confName, &utf8);
		sce_paf_memcpy(ap->confName, utf8.c_str(), utf8.size() + 1);
		wifiTouchSavedApBySsid(ap);
	}
	if (wifiIsDolceSubMode())
		wifiRegSetInt("/CONFIG/NET/ETH", "/COMMON/config_done", 1);
	return 0;
}

SceInt32 WifiApEditPageHandler::SavePsSpotToRegistry(void)
{
	if (IsEthMode())
		return 0;
	WifiApInfo *ap = wifiGetSelectedSavedAp();
	if (!ap)
		return (SceInt32)0x80102300;
	SaveConfName();
	paf::string utf8;
	paf::common::Utf16ToUtf8(m_confName, &utf8);
	sce_paf_memcpy(m_netCfg.confName, utf8.c_str(), utf8.size() + 1);
	wifiSelectedApRegSetInt("/COMMON/enable_auto_connect", m_autoConnect);
	m_netCfg.enableAutoConnect = m_autoConnect;
	sce_paf_memcpy(ap->confName, utf8.c_str(), utf8.size() + 1);
	wifiTouchSavedApBySsid(ap);
	return 0;
}

void WifiApEditPageHandler::EndAllEditing(void)
{
	if (m_tbConfName && m_tbConfName->IsEditing()) m_tbConfName->EndEdit();
	if (m_ipConfig == 0 && m_dhcpFlag == 1 && m_tbDhcpHost && m_tbDhcpHost->IsEditing()) m_tbDhcpHost->EndEdit();
	if (m_ipConfig == 1) {
		if (m_tbIpAddr && m_tbIpAddr->IsEditing()) m_tbIpAddr->EndEdit();
		if (m_tbNetmask && m_tbNetmask->IsEditing()) m_tbNetmask->EndEdit();
		if (m_tbGateway && m_tbGateway->IsEditing()) m_tbGateway->EndEdit();
		if (m_tbDns1 && m_tbDns1->IsEditing()) m_tbDns1->EndEdit();
		if (m_tbDns2 && m_tbDns2->IsEditing()) m_tbDns2->EndEdit();
	}
	if (m_ipConfig == 2) {
		if (m_tbAuthName && m_tbAuthName->IsEditing()) m_tbAuthName->EndEdit();
		if (m_tbAuthKey && m_tbAuthKey->IsEditing()) m_tbAuthKey->EndEdit();
	}
	if (m_dnsFlag == 1) {
		if (m_tbDns1 && m_tbDns1->IsEditing()) m_tbDns1->EndEdit();
		if (m_tbDns2 && m_tbDns2->IsEditing()) m_tbDns2->EndEdit();
	}
	if (m_proxyFlag == 1) {
		if (m_tbProxyServer && m_tbProxyServer->IsEditing()) m_tbProxyServer->EndEdit();
		if (m_tbProxyPort && m_tbProxyPort->IsEditing()) m_tbProxyPort->EndEdit();
	}
	if (m_mtuFlag == 1 && m_tbMtu && m_tbMtu->IsEditing()) m_tbMtu->EndEdit();
}

SceInt32 WifiApEditPageHandler::ValidateAll(void)
{
	if (m_ipConfig == 1) {
		if (m_ipAddr.empty() || !wifiValidateText(paf::wstring(m_ipAddr), 2))
			return -1;
		if (m_netmask.empty() || !wifiValidateText(paf::wstring(m_netmask), 2))
			return -1;
		if (!m_gateway.empty() && !wifiValidateText(paf::wstring(m_gateway), 2))
			return -1;
		if (!m_dns1.empty() && !wifiValidateText(paf::wstring(m_dns1), 2))
			return -1;
		if (!m_dns2.empty() && !wifiValidateText(paf::wstring(m_dns2), 2))
			return -1;
	} else if (m_ipConfig == 2 && m_authName.empty()) {
		return -1;
	}
	if (m_proxyFlag == 1) {
		if (m_proxyServer.empty() || m_proxyPort == 0 || m_proxyPort > 0xFFFF)
			return -1;
	}
	if (m_dnsFlag == 1) {
		if (m_dns1.empty() || !wifiValidateText(paf::wstring(m_dns1), 2))
			return -1;
		if (!m_dns2.empty() && !wifiValidateText(paf::wstring(m_dns2), 2))
			return -1;
	}
	if (m_confName.empty() && !wifiIsEasySetupMode() && !wifiIsDolceSubMode())
		return -1;
	if (m_mtuFlag == 1 && (m_mtu == 0 || m_mtu < 576 || m_mtu > 1500))
		return -1;
	return 0;
}

SceInt32 WifiApEditPageHandler::ReadMtuBox(void)
{
	if (!m_tbMtu)
		return -1;
	paf::wstring txt;
	txt.clear();
	m_tbMtu->GetString(txt);
	if (!txt.empty()) {
		m_mtu = WifiEncodedStr::AtoiFromWstring(txt);
	} else {
		m_mtu = 0;
	}
	return 0;
}

SceInt32 WifiApEditPageHandler::ReadProxyPortBox(void)
{
	if (!m_tbProxyPort)
		return -1;
	paf::wstring txt;
	txt.clear();
	m_tbProxyPort->GetString(txt);
	if (!txt.empty()) {
		m_proxyPort = WifiEncodedStr::AtoiFromWstring(txt);
	} else {
		m_proxyPort = 0;
	}
	return 0;
}

SceInt32 WifiApEditPageHandler::ReadProxyServerBox(void)
{
	paf::wstring txt;
	m_proxyServer.clear();
	if (!m_tbProxyServer)
		return -1;
	txt.clear();
	m_tbProxyServer->GetString(txt);
	m_proxyServer = txt;
	return 0;
}

SceInt32 WifiApEditPageHandler::ReadDns2Box(void)
{
	paf::wstring txt;
	m_dns2.clear();
	if (!m_tbDns2)
		return -1;
	txt.clear();
	m_tbDns2->GetString(txt);
	m_dns2 = txt;
	return 0;
}

SceInt32 WifiApEditPageHandler::ReadDns1Box(void)
{
	paf::wstring txt;
	m_dns1.clear();
	if (!m_tbDns1)
		return -1;
	txt.clear();
	m_tbDns1->GetString(txt);
	m_dns1 = txt;
	return 0;
}

SceInt32 WifiApEditPageHandler::ReadAuthKeyBox(void)
{
	paf::wstring txt;
	m_authKey.clear();
	if (!m_tbAuthKey)
		return -1;
	txt.clear();
	m_tbAuthKey->GetString(txt);
	m_authKey = txt;
	return 0;
}

SceInt32 WifiApEditPageHandler::ReadAuthNameBox(void)
{
	paf::wstring txt;
	m_authName.clear();
	if (!m_tbAuthName)
		return -1;
	txt.clear();
	m_tbAuthName->GetString(txt);
	m_authName = txt;
	return 0;
}

SceInt32 WifiApEditPageHandler::ReadGatewayBox(void)
{
	paf::wstring txt;
	m_gateway.clear();
	if (!m_tbGateway)
		return -1;
	txt.clear();
	m_tbGateway->GetString(txt);
	m_gateway = txt;
	return 0;
}

SceInt32 WifiApEditPageHandler::ReadNetmaskBox(void)
{
	paf::wstring txt;
	m_netmask.clear();
	if (!m_tbNetmask)
		return -1;
	txt.clear();
	m_tbNetmask->GetString(txt);
	m_netmask = txt;
	return 0;
}

SceInt32 WifiApEditPageHandler::ReadIpAddrBox(void)
{
	paf::wstring txt;
	m_ipAddr.clear();
	if (!m_tbIpAddr)
		return -1;
	txt.clear();
	m_tbIpAddr->GetString(txt);
	m_ipAddr = txt;
	return 0;
}

SceInt32 WifiApEditPageHandler::ReadDhcpHostBox(void)
{
	paf::wstring txt;
	m_dhcpHost.clear();
	if (!m_tbDhcpHost)
		return -1;
	txt.clear();
	m_tbDhcpHost->GetString(txt);
	m_dhcpHost = txt;
	return 0;
}

SceInt32 WifiApEditPageHandler::ReadConfNameBox(void)
{
	if (IsEthMode())
		return 0;
	paf::wstring txt;
	m_confName.clear();
	if (!m_tbConfName)
		return -1;
	txt.clear();
	m_tbConfName->GetString(txt);
	m_confName = txt;
	return 0;
}

SceInt32 WifiApEditPageHandler::ReadAllTextBoxes(void)
{
	if (ReadConfNameBox() != 0)
		return -1;
	if (m_ipConfig == 0 && m_dhcpFlag == 1) {
		if (ReadDhcpHostBox() != 0)
			return -1;
	} else if (m_ipConfig == 1) {
		if (ReadIpAddrBox() != 0 || ReadNetmaskBox() != 0 || ReadGatewayBox() != 0 ||
		    ReadDns1Box() != 0 || ReadDns2Box() != 0)
			return -1;
	} else if (m_ipConfig == 2) {
		if (ReadAuthNameBox() != 0 || ReadAuthKeyBox() != 0)
			return -1;
	}
	if (m_dnsFlag == 1 && (ReadDns1Box() != 0 || ReadDns2Box() != 0))
		return -1;
	if (m_proxyFlag == 1 && (ReadProxyServerBox() != 0 || ReadProxyPortBox() != 0))
		return -1;
	if (m_mtuFlag == 1 && ReadMtuBox() != 0)
		return -1;
	return 0;
}

SceInt32 WifiApEditPageHandler::onElementSelect(const char *elementId, const char *value, void *arg)
{
	if (sce_paf_strcmp(elementId, "id_ip_addr_setting") == 0) {
		m_ipConfig = sce_paf_atoi(value);
		if (m_ipConfig == 1)
			m_dnsFlag = 0;
		UpdateOkButton();
		UIManager::reloadPage(true, NULL);
	}
	if (sce_paf_strcmp(elementId, "id_dns_setting") == 0) {
		m_dnsFlag = sce_paf_atoi(value);
		UpdateOkButton();
		UIManager::reloadPage(true, NULL);
	}
	if (sce_paf_strcmp(elementId, "id_http_proxy_setting") == 0) {
		m_proxyFlag = sce_paf_atoi(value);
		UpdateOkButton();
		UIManager::reloadPage(true, NULL);
	}
	if (sce_paf_strcmp(elementId, "id_ap_conn_name") == 0) {
		paf::wstring txt;
		static_cast<paf::ui::Widget *>(arg)->GetString(txt);
		if (!txt.empty())
			m_confName = txt;
		UIManager::reloadElement("id_ap_conn_name", false);
		UpdateOkButton();
	}
	if (sce_paf_strcmp(elementId, "id_ip_addr") == 0) {
		paf::wstring txt;
		m_ipAddr.clear();
		static_cast<paf::ui::Widget *>(arg)->GetString(txt);
		if (!txt.empty() && !wifiValidateText(txt, 2)) {
			wifiShowErrorDialog(paf::IDParam(0x8AEB7905u), 0, new WifiApEditErrorFocusHandler("id_ip_addr"), NULL);
			return (SceInt32)0x8010084C;
		}
		m_ipAddr = txt;
		UpdateOkButton();
	}
	if (sce_paf_strcmp(elementId, "id_netmask") == 0) {
		paf::wstring txt;
		m_netmask.clear();
		static_cast<paf::ui::Widget *>(arg)->GetString(txt);
		if (!txt.empty() && !wifiValidateText(txt, 2)) {
			wifiShowErrorDialog(paf::IDParam(0x8AEB7905u), 0, new WifiApEditErrorFocusHandler("id_netmask"), NULL);
			return (SceInt32)0x8010084C;
		}
		m_netmask = txt;
		UpdateOkButton();
	}
	if (sce_paf_strcmp(elementId, "id_default_gateway") == 0) {
		paf::wstring txt;
		m_gateway.clear();
		static_cast<paf::ui::Widget *>(arg)->GetString(txt);
		if (!txt.empty() && !wifiValidateText(txt, 2)) {
			wifiShowErrorDialog(paf::IDParam(0x8AEB7905u), 0, new WifiApEditErrorFocusHandler("id_default_gateway"), NULL);
			return (SceInt32)0x8010084C;
		}
		m_gateway = txt;
		UpdateOkButton();
	}
	if (sce_paf_strcmp(elementId, "id_auth_name") == 0) {
		paf::wstring txt;
		m_authName.clear();
		static_cast<paf::ui::Widget *>(arg)->GetString(txt);
		if (!txt.empty() && !wifiValidateText(txt, 1)) {
			wifiShowErrorDialog(paf::IDParam(0xF28B37FBu), 0, new WifiApEditErrorFocusHandler("id_default_gateway"), NULL);
			return (SceInt32)0x8010084C;
		}
		m_authName = txt;
		UpdateOkButton();
	}
	if (sce_paf_strcmp(elementId, "id_auth_key") == 0) {
		paf::wstring txt;
		m_authKey.clear();
		static_cast<paf::ui::Widget *>(arg)->GetString(txt);
		if (!txt.empty() && !wifiValidateText(txt, 1)) {
			wifiShowErrorDialog(paf::IDParam(0xF28B37FBu), 0, new WifiApEditErrorFocusHandler("id_default_gateway"), NULL);
			return (SceInt32)0x8010084C;
		}
		m_authKey = txt;
		UpdateOkButton();
	}
	if (sce_paf_strcmp(elementId, "id_dhcp_setting") == 0) {
		m_dhcpFlag = sce_paf_atoi(value);
		UpdateOkButton();
		UIManager::reloadPage(true, NULL);
	}
	if (sce_paf_strcmp(elementId, "id_dhcp_hostname") == 0) {
		paf::wstring txt;
		m_dhcpHost.clear();
		static_cast<paf::ui::Widget *>(arg)->GetString(txt);
		if (!txt.empty() && !wifiValidateText(txt, 1)) {
			wifiShowErrorDialog(paf::IDParam(0xF28B37FBu), 0, new WifiApEditErrorFocusHandler("id_default_gateway"), NULL);
			return (SceInt32)0x8010084C;
		}
		m_dhcpHost = txt;
		UpdateOkButton();
	}
	if (sce_paf_strcmp(elementId, "id_dns_primary") == 0) {
		paf::wstring txt;
		m_dns1.clear();
		static_cast<paf::ui::Widget *>(arg)->GetString(txt);
		if (!txt.empty() && !wifiValidateText(txt, 2)) {
			wifiShowErrorDialog(paf::IDParam(0x8AEB7905u), 0, new WifiApEditErrorFocusHandler("id_dns_primary"), NULL);
			return (SceInt32)0x8010084C;
		}
		m_dns1 = txt;
		UpdateOkButton();
	}
	if (sce_paf_strcmp(elementId, "id_dns_secondary") == 0) {
		paf::wstring txt;
		m_dns2.clear();
		static_cast<paf::ui::Widget *>(arg)->GetString(txt);
		if (!txt.empty() && !wifiValidateText(txt, 2)) {
			wifiShowErrorDialog(paf::IDParam(0x8AEB7905u), 0, new WifiApEditErrorFocusHandler("id_dns_secondary"), NULL);
			return (SceInt32)0x8010084C;
		}
		m_dns2 = txt;
		UpdateOkButton();
	}
	if (sce_paf_strcmp(elementId, "id_http_proxy_server") == 0) {
		paf::wstring txt;
		m_proxyServer.clear();
		static_cast<paf::ui::Widget *>(arg)->GetString(txt);
		if (!txt.empty() && !wifiValidateText(txt, 1)) {
			wifiShowErrorDialog(paf::IDParam(0xF28B37FBu), 0, new WifiApEditErrorFocusHandler("id_default_gateway"), NULL);
			return (SceInt32)0x8010084C;
		}
		m_proxyServer = txt;
		UpdateOkButton();
	}
	if (sce_paf_strcmp(elementId, "id_http_proxy_port") == 0) {
		if (sce_paf_strlen(value) != 0) {
			SceUInt32 port = (SceUInt32)sce_paf_atoi(value);
			if (port == 0 || port > 0xFFFF) {
				CommonGuiMessageDialogParam param;
				param.message = wifiGetString(paf::IDParam(0x41AC2D86u));
				param.title.args.push_back(paf::wstring(L"1"));
				param.title.args.push_back(paf::wstring(L"65535"));
				wifiOpenMessageDialog(&param, new WifiApEditErrorFocusHandler("id_http_proxy_port"), NULL);
				return (SceInt32)0x8010084C;
			}
			m_proxyPort = (SceInt32)port;
		} else {
			m_proxyPort = 0;
		}
		UpdateOkButton();
	}
	if (sce_paf_strcmp(elementId, "id_mtu_settings") == 0) {
		m_mtuFlag = sce_paf_atoi(value);
		UpdateOkButton();
		UIManager::reloadPage(true, NULL);
	}
	if (sce_paf_strcmp(elementId, "id_mtu") == 0) {
		if (sce_paf_strlen(value) != 0) {
			SceInt32 mtu = sce_paf_atoi(value);
			if (mtu < 576 || mtu > 1500) {
				CommonGuiMessageDialogParam param;
				param.message = wifiGetString(paf::IDParam(0x41AC2D86u));
				param.title.args.push_back(paf::wstring(L"576"));
				param.title.args.push_back(paf::wstring(L"1500"));
				wifiOpenMessageDialog(&param, new WifiApEditErrorFocusHandler("id_mtu"), NULL);
				return (SceInt32)0x8010084C;
			}
			m_mtu = mtu;
		} else {
			m_mtu = 0;
		}
		UpdateOkButton();
	}
	if (sce_paf_strcmp(elementId, "id_auto_connect") == 0) {
		m_autoConnect = (sce_paf_atoi(value) == 0) ? 1 : 0;
		UpdateOkButton();
	}

	if (sce_paf_strcmp(elementId, kOkButtonId) == 0) {
		ReadAllTextBoxes();
		if (ValidateAll() != 0) {
			EndAllEditing();
			return (SceInt32)0x8010084C;
		}

		if (IsEthMode()) {
			SceInt32 ret = wifiNetCtlLoadConfig();
			if (ret == 0) {
				ret = SaveAllToRegistry();
				if (ret == 0)
					ret = wifiNetCtlSaveConfig((SceInt32)&m_netCfg);
				if (ret == 0) {
					if (wifiIsDolceSubMode()) {
						WifiNetCtl::GetInstance()->ReleaseEthLock();
						UIManager::closeAllPages();
					} else if (IsCurrentlyConnectedAp() || wifiIsWiredConnected()) {
						WifiNetCtl::GetInstance()->SetInetHandler(new ReconnectAdapter(this));
						WifiNetCtl::GetInstance()->InetDisconnect();
					} else if (m_fromEasySetup) {
						UIManager::open("wifi_easy_settings.xml", "page_easy_complete", 0);
					} else {
						wifiBackToMainPage();
					}
					return (SceInt32)0x8010084C;
				}
			}
			wifiShowErrorDialog(paf::IDParam(0xC51AA4A4u), ret, new WifiApEditSimpleErrorHandler(), NULL);
			return (SceInt32)0x8010084C;
		}

		WifiApInfo *ap = wifiGetSelectedSavedAp();
		SceInt32 ret = (SceInt32)0x80102300;
		if (ap) {
			m_netCfg.configId = ap->confIndex;
			ret = wifiNetCtlNotifyConfigDeleted((SceInt32)&m_netCfg);
			if (ret == 0) {
				if (m_confType == 1 && wifiIsRegionJapan())
					ret = SavePsSpotToRegistry();
				else
					ret = SaveAllToRegistry();
				if (ret == 0)
					ret = wifiNetCtlNotifyConfigChanged((SceInt32)&m_netCfg, 1);
				if (ret == 0) {
					if (IsCurrentlyConnectedAp() || wifiIsWiredConnected()) {
						WifiNetCtl::GetInstance()->SetInetHandler(new ReconnectAdapter(this));
						WifiNetCtl::GetInstance()->InetDisconnect();
					} else {
						wifiBackToMainPage();
					}
					return (SceInt32)0x8010084C;
				}
			}
		}
		wifiShowErrorDialog(paf::IDParam(0xC51AA4A4u), ret, new WifiApEditSimpleErrorHandler(), NULL);
		return (SceInt32)0x8010084C;
	}

	if (sce_paf_strcmp(elementId, kCancelButtonId) == 0) {
		if (wifiIsDolceSubMode()) {
			WifiNetCtl::GetInstance()->ReleaseEthLock();
			UIManager::closeAllPages();
			return (SceInt32)0x8010084C;
		}
		if (m_fromEasySetup) {
			WifiNetCtl::GetInstance()->ReleaseEthLock();
			UIManager::backToPage(wifiGetPageName(WIFI_PAGE_SAVED_AP_MENU), false);
			return (SceInt32)0x8010084C;
		}
	}
	return 0;
}

SceInt32 WifiApEditPageHandler::onSetValue(const char *elementId, const char *value, void *arg)
{
	(void)value;
	(void)arg;
	if (sce_paf_strcmp(elementId, "id_ap_conn_name") == 0 && m_confNameElem) {
		paf::string utf8;
		paf::common::Utf16ToUtf8(m_confName, &utf8);
		SceAppSettings_736A13B1((Element *)m_confNameElem, utf8.c_str());
	}
	return 0;
}

SceInt32 WifiApEditPageHandler::LoadSecondaryDns(void)
{
	char buf[16] = { 0 };
	SceInt32 ret = IsEthMode()
		? wifiRegGetStr("/CONFIG/NET/ETH", "/IP/secondary_dns", buf, sizeof(buf))
		: wifiSelectedApRegGetStr("/IP/secondary_dns", buf, sizeof(buf));
	if (ret == 0)
		WifiEncodedStr::AssignFromUtf8(m_dns2, buf);
	return ret;
}

SceInt32 WifiApEditPageHandler::LoadPrimaryDns(void)
{
	char buf[16] = { 0 };
	SceInt32 ret = IsEthMode()
		? wifiRegGetStr("/CONFIG/NET/ETH", "/IP/primary_dns", buf, sizeof(buf))
		: wifiSelectedApRegGetStr("/IP/primary_dns", buf, sizeof(buf));
	if (ret == 0)
		WifiEncodedStr::AssignFromUtf8(m_dns1, buf);
	return ret;
}

SceInt32 WifiApEditPageHandler::LoadProxyServer(void)
{
	char buf[256] = { 0 };
	SceInt32 ret = IsEthMode()
		? wifiRegGetStr("/CONFIG/NET/ETH", "/APP/http_proxy_server", buf, sizeof(buf))
		: wifiSelectedApRegGetStr("/APP/http_proxy_server", buf, sizeof(buf));
	if (ret == 0)
		WifiEncodedStr::AssignFromUtf8(m_proxyServer, buf);
	return ret;
}

SceInt32 WifiApEditPageHandler::LoadDhcpHost(void)
{
	char buf[256] = { 0 };
	SceInt32 ret = IsEthMode()
		? wifiRegGetStr("/CONFIG/NET/ETH", "/IP/dhcp_hostname", buf, sizeof(buf))
		: wifiSelectedApRegGetStr("/IP/dhcp_hostname", buf, sizeof(buf));
	if (ret == 0)
		WifiEncodedStr::AssignFromUtf8(m_dhcpHost, buf);
	return ret;
}

SceInt32 WifiApEditPageHandler::LoadAuthKey(void)
{
	char buf[128] = { 0 };
	SceInt32 ret = IsEthMode()
		? wifiRegGetStr("/CONFIG/NET/ETH", "/IP/auth_key", buf, sizeof(buf))
		: wifiSelectedApRegGetStr("/IP/auth_key", buf, sizeof(buf));
	if (ret == 0)
		WifiEncodedStr::AssignFromUtf8(m_authKey, buf);
	return ret;
}

SceInt32 WifiApEditPageHandler::LoadAuthName(void)
{
	char buf[128] = { 0 };
	SceInt32 ret = IsEthMode()
		? wifiRegGetStr("/CONFIG/NET/ETH", "/IP/auth_name", buf, sizeof(buf))
		: wifiSelectedApRegGetStr("/IP/auth_name", buf, sizeof(buf));
	if (ret == 0)
		WifiEncodedStr::AssignFromUtf8(m_authName, buf);
	return ret;
}

SceInt32 WifiApEditPageHandler::LoadGateway(void)
{
	char buf[16] = { 0 };
	SceInt32 ret = IsEthMode()
		? wifiRegGetStr("/CONFIG/NET/ETH", "/IP/default_route", buf, sizeof(buf))
		: wifiSelectedApRegGetStr("/IP/default_route", buf, sizeof(buf));
	if (ret == 0)
		WifiEncodedStr::AssignFromUtf8(m_gateway, buf);
	return ret;
}

SceInt32 WifiApEditPageHandler::LoadNetmask(void)
{
	char buf[16] = { 0 };
	SceInt32 ret = IsEthMode()
		? wifiRegGetStr("/CONFIG/NET/ETH", "/IP/netmask", buf, sizeof(buf))
		: wifiSelectedApRegGetStr("/IP/netmask", buf, sizeof(buf));
	if (ret == 0)
		WifiEncodedStr::AssignFromUtf8(m_netmask, buf);
	return ret;
}

SceInt32 WifiApEditPageHandler::LoadIpAddr(void)
{
	char buf[16] = { 0 };
	SceInt32 ret = IsEthMode()
		? wifiRegGetStr("/CONFIG/NET/ETH", "/IP/ip_address", buf, sizeof(buf))
		: wifiSelectedApRegGetStr("/IP/ip_address", buf, sizeof(buf));
	if (ret == 0)
		WifiEncodedStr::AssignFromUtf8(m_ipAddr, buf);
	return ret;
}

void WifiApEditPageHandler::LoadDetailFields(void)
{
	if (m_ipConfig == 1) {
		LoadIpAddr();
		LoadNetmask();
		LoadGateway();
	} else if (m_ipConfig == 2) {
		LoadAuthName();
		LoadAuthKey();
	} else if (m_ipConfig == 0) {
		LoadDhcpHost();
		if (!m_dhcpHost.empty())
			m_dhcpFlag = 1;
	}

	if (m_proxyFlag == 1) {
		LoadProxyServer();
		SceInt32 port = 0;
		SceInt32 ret = IsEthMode()
			? wifiRegGetInt("/CONFIG/NET/ETH", "/APP/http_proxy_port", &port)
			: wifiSelectedApRegGetInt("/APP/http_proxy_port", &port);
		if (ret == 0)
			m_proxyPort = port;
	}

	if (m_dnsFlag == 1 || m_ipConfig == 1) {
		LoadPrimaryDns();
		LoadSecondaryDns();
	}

	if (IsEthMode()) {
		wifiRegGetInt("/CONFIG/NET/ETH", "/COMMON/mtu", &m_mtu);
	} else {
		wifiSelectedApRegGetInt("/WIFI/wifi_security", &m_security);
		wifiSelectedApRegGetInt("/COMMON/enable_auto_connect", &m_autoConnect);
		wifiSelectedApRegGetInt("/COMMON/mtu", &m_mtu);
	}
	if (m_mtu > 0)
		m_mtuFlag = 1;
}

void WifiApEditPageHandler::LoadModeFlags(void)
{
	if (IsEthMode()) {
		wifiRegGetInt("/CONFIG/NET/ETH", "/IP/ip_config", &m_ipConfig);
		wifiRegGetInt("/CONFIG/NET/ETH", "/IP/dns_flag", &m_dnsFlag);
		wifiRegGetInt("/CONFIG/NET/ETH", "/APP/http_proxy_flag", &m_proxyFlag);
	} else {
		wifiSelectedApRegGetInt("/IP/ip_config", &m_ipConfig);
		wifiSelectedApRegGetInt("/IP/dns_flag", &m_dnsFlag);
		wifiSelectedApRegGetInt("/APP/http_proxy_flag", &m_proxyFlag);
	}
}

void WifiApEditPageHandler::LoadSsid(void)
{
	if (IsEthMode())
		return;
	char buf[33] = { 0 };
	if (wifiSelectedApRegGetStr("/WIFI/ssid", buf, sizeof(buf)) == 0)
		WifiEncodedStr::AssignFromUtf8(m_ssid, buf);
}

void WifiApEditPageHandler::LoadConfName(void)
{
	if (IsEthMode())
		return;
	char buf[65] = { 0 };
	if (wifiSelectedApRegGetStr("/COMMON/conf_name", buf, sizeof(buf)) == 0) {
		WifiEncodedStr::AssignFromUtf8(m_confName, buf);
		m_origConfName = m_confName;
	}
}

void WifiApEditPageHandler::onInit(void)
{
	if (wifiEasySetupConsumeOpenEditFlag())
		m_fromEasySetup = true;
	LoadConfName();
	LoadSsid();
	wifiSelectedApRegGetInt("/COMMON/conf_type", &m_confType);
	if (m_confType == 1 && wifiIsRegionJapan()) {
		wifiSelectedApRegGetInt("/COMMON/enable_auto_connect", &m_autoConnect);
		return;
	}
	LoadModeFlags();
	LoadDetailFields();
}

SceInt32 WifiApEditPageHandler::ReconnectEth(void)
{
	WifiNetActiveConfig cfg;
	sce_paf_memset(&cfg, 0, sizeof(cfg));
	cfg.device = 1;
	cfg.mtu = m_netCfg.mtu;
	cfg.ipConfig = m_netCfg.ipConfig;
	sce_paf_memcpy(cfg.dhcpHostname, m_netCfg.dhcpHostname, sizeof(cfg.dhcpHostname));
	sce_paf_memcpy(cfg.authName, m_netCfg.authName, sizeof(cfg.authName));
	sce_paf_memcpy(cfg.authKey, m_netCfg.authKey, sizeof(cfg.authKey));
	sce_paf_memcpy(cfg.ipAddress, m_netCfg.ipAddress, sizeof(cfg.ipAddress));
	sce_paf_memcpy(cfg.netmask, m_netCfg.netmask, sizeof(cfg.netmask));
	sce_paf_memcpy(cfg.defaultRoute, m_netCfg.defaultRoute, sizeof(cfg.defaultRoute));
	cfg.dnsFlag = m_netCfg.dnsFlag;
	sce_paf_memcpy(cfg.primaryDns, m_netCfg.primaryDns, sizeof(cfg.primaryDns));
	sce_paf_memcpy(cfg.secondaryDns, m_netCfg.secondaryDns, sizeof(cfg.secondaryDns));
	cfg.httpProxyFlag = m_netCfg.httpProxyFlag;
	sce_paf_memcpy(cfg.httpProxyServer, m_netCfg.httpProxyServer, sizeof(cfg.httpProxyServer));
	cfg.httpProxyPort = m_netCfg.httpProxyPort;
	return WifiNetCtl::GetInstance()->ConnectByTempConfig(&cfg);
}

void WifiApEditPageHandler::OnDisconnectForReconnect(SceInt32 eventType)
{
	if (eventType != 3)
		return;
	WifiNetCtl::GetInstance()->ClearInetHandler();
	if (IsEthMode()) {
		if (ReconnectEth() == 0) {
			wifiPauseScan();
			wifiSetScanPhase(4);
		}
		if (m_fromEasySetup)
			UIManager::open("wifi_easy_settings.xml", "page_easy_complete", 0);
		else
			wifiBackToMainPage();
		return;
	}
	WifiApInfo *ap = wifiGetSelectedSavedAp();
	if (ap) {
		if (WifiNetCtl::GetInstance()->ConnectByIndex(ap->confIndex) == 0) {
			wifiPauseScan();
			wifiSetScanPhase(4);
		}
		wifiBackToMainPage();
	}
}

#define DEFINE_STR_CB(FN, FIELD) \
void WifiApEditPageHandler::FN(SceInt32, paf::ui::Handler *h, paf::ui::Event *, void *ud) { \
	WifiApEditPageHandler *self = static_cast<WifiApEditPageHandler *>(ud); \
	if (!self) return; \
	paf::wstring txt; \
	self->FIELD.clear(); \
	static_cast<paf::ui::Widget *>(h)->GetString(txt); \
	if (!txt.empty()) self->FIELD = txt; \
	self->UpdateOkButton(); \
}

DEFINE_STR_CB(OnConfNameChanged, m_confName)
DEFINE_STR_CB(OnDhcpHostChanged, m_dhcpHost)
DEFINE_STR_CB(OnAuthNameChanged, m_authName)
DEFINE_STR_CB(OnAuthKeyChanged, m_authKey)
DEFINE_STR_CB(OnIpAddrChanged, m_ipAddr)
DEFINE_STR_CB(OnNetmaskChanged, m_netmask)
DEFINE_STR_CB(OnGatewayChanged, m_gateway)
DEFINE_STR_CB(OnDns1Changed, m_dns1)
DEFINE_STR_CB(OnDns2Changed, m_dns2)
DEFINE_STR_CB(OnProxyServerChanged, m_proxyServer)

void WifiApEditPageHandler::OnProxyPortChanged(SceInt32, paf::ui::Handler *h, paf::ui::Event *, void *ud)
{
	WifiApEditPageHandler *self = static_cast<WifiApEditPageHandler *>(ud);
	if (!self) return;
	paf::wstring txt;
	self->m_proxyPort = 0;
	static_cast<paf::ui::Widget *>(h)->GetString(txt);
	if (!txt.empty()) {
		paf::string utf8;
		paf::common::Utf16ToUtf8(txt, &utf8);
		self->m_proxyPort = sce_paf_atoi(utf8.c_str());
	}
	self->UpdateOkButton();
}

void WifiApEditPageHandler::OnMtuChanged(SceInt32, paf::ui::Handler *h, paf::ui::Event *, void *ud)
{
	WifiApEditPageHandler *self = static_cast<WifiApEditPageHandler *>(ud);
	if (!self) return;
	paf::wstring txt;
	self->m_mtu = 0;
	static_cast<paf::ui::Widget *>(h)->GetString(txt);
	if (!txt.empty()) {
		paf::string utf8;
		paf::common::Utf16ToUtf8(txt, &utf8);
		self->m_mtu = sce_paf_atoi(utf8.c_str());
	}
	self->UpdateOkButton();
}

} /* namespace */

WifiPageHandlerBase *wifiCreateApEditPageHandler(void)
{
	return new WifiApEditPageHandler();
}
