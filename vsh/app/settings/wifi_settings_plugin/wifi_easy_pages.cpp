#include "wifi_settings_internal.h"

extern "C" {
}

namespace {


class WifiEditTextErrorHandler : public CommonGuiDialogHandler {
public:
	explicit WifiEditTextErrorHandler(const char *elementId) : m_elementId(elementId) {}
	virtual ~WifiEditTextErrorHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)button;
		wifiCloseCommonDialog(value);
		UIManager::editText(m_elementId);
	}
private:
	const char *m_elementId;
};

/* --- WifiEasyCompletePageHandler (0x8112e04c..0x8112e3e4) --- */
class WifiEasyCompletePageHandler : public WifiPageHandlerBase {
public:
	WifiEasyCompletePageHandler() : m_dialogId(-1), m_goingToConnTest(false) {}
	virtual ~WifiEasyCompletePageHandler() {}

	virtual void onPageClose(const char *pageId)
	{
		char buf[64];
		sce_paf_snprintf(buf, sizeof(buf), "%s", wifiGetPageName(WIFI_PAGE_EASY_COMPLETE));
		if (sce_paf_strncmp(pageId, buf, sce_paf_strlen(buf)) == 0) {
			if (!m_goingToConnTest)
				WifiNetCtl::GetInstance()->ReleaseEthLock();
			m_goingToConnTest = false;
		}
	}

	virtual SceInt32 onElementCreated(const char *elementId, void *element)
	{
		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(element);
		if (sce_paf_strcmp(elementId, "id_easy_ok") == 0) {
			paf::wstring okText = wifiGetString(paf::IDParam(0x805BECA6u)); /* msg_ok */
			w->SetString(okText);
		}
		return 0;
	}

	virtual SceInt32 onElementSelect(const char *elementId, const char *value, void *arg)
	{
		(void)value;
		(void)arg;
		if (sce_paf_strcmp(elementId, "id_easy_conn_test") == 0) {
			m_goingToConnTest = true;
			if (wifiCheckEthLinkState() != 0)
				UIManager::open("wifi_saved_conn_test.xml", "page_wifi_ap_conn_test", 0);
			else
				OpenCableWaitDialog();
			return (SceInt32)0x8010084C;
		}
		if (sce_paf_strcmp(elementId, "id_easy_ok") == 0) {
			UIManager::backToPage("network_settings", false);
			return (SceInt32)0x8010084C;
		}
		return 0;
	}

	void OnCableDialogCancel(void)
	{
		wifiCloseCommonDialog();
	}

	void OnCableLinked(void)
	{
		wifiCloseCommonDialog();
		UIManager::open("wifi_saved_conn_test.xml", "page_wifi_ap_conn_test", 0);
	}

private:
	class CableDialogHandler : public CommonGuiDialogHandler {
	public:
		explicit CableDialogHandler(WifiEasyCompletePageHandler *owner) : m_owner(owner) {}
		virtual ~CableDialogHandler() {}
		virtual void operator()(SceInt32 value, SceInt32 button) { (void)value; (void)button; if (m_owner) m_owner->OnCableDialogCancel(); }
	private:
		WifiEasyCompletePageHandler *m_owner;
	};

	class CableLinkHandler : public WifiNetCtlLinkHandler {
	public:
		explicit CableLinkHandler(WifiEasyCompletePageHandler *owner) : m_owner(owner) {}
		virtual ~CableLinkHandler() {}
		virtual void OnLink(SceInt32, void *) { if (m_owner) m_owner->OnCableLinked(); }
	private:
		WifiEasyCompletePageHandler *m_owner;
	};

	void OpenCableWaitDialog(void);

	SceInt32 m_dialogId;
	bool m_goingToConnTest;
};

void WifiEasyCompletePageHandler::OpenCableWaitDialog(void)
{
	m_dialogId = wifiShowProgressDialogWithTemplate(
		paf::IDParam(0x25D12C74u), new CableDialogHandler(this));
	WifiNetCtl::GetInstance()->StartEthLinkWatch(NULL, new CableLinkHandler(this), this, 0.0f);
}

/* --- WifiEasyPppoePageHandler (0x8112e3e4..0x8112f184) --- */
class WifiEasyPppoePageHandler : public WifiPageHandlerBase {
public:
	WifiEasyPppoePageHandler() : m_userBox(NULL), m_passBox(NULL) {}
	virtual ~WifiEasyPppoePageHandler() {}

	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible)
	{
		(void)elementId;
		*visible = true;
		return 0;
	}

	virtual void onInit(void)
	{
		LoadFromRegistry();
	}

	virtual SceInt32 onGetValue(const char *elementId, void *value)
	{
		if (sce_paf_strcmp(elementId, "id_easy_auth_name") == 0) {
			paf::string utf8;
			paf::common::Utf16ToUtf8(m_authName, &utf8);
			SceAppSettings_736A13B1((Element *)value, utf8.c_str());
		}
		if (sce_paf_strcmp(elementId, "id_easy_auth_key") == 0) {
			paf::string utf8;
			paf::common::Utf16ToUtf8(m_authKey, &utf8);
			SceAppSettings_736A13B1((Element *)value, utf8.c_str());
		}
		return 0;
	}

	virtual SceInt32 onElementCreated(const char *elementId, void *element)
	{
		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(element);
		if (sce_paf_strcmp(elementId, "id_easy_auth_name") == 0) {
			paf::ui::Widget *c = w->FindChild(paf::IDParam("menuitem_value"), 0);
			m_userBox = (c && c->IsInherit(paf::ui::TextBox::TypeName()))
				? static_cast<paf::ui::TextBox *>(c) : NULL;
			if (m_userBox)
				m_userBox->AddEventListener(0x1000000C, new paf::ui::EventCBListener(OnUserChangedStatic, this), false);
		}
		if (sce_paf_strcmp(elementId, "id_easy_auth_key") == 0) {
			paf::ui::Widget *c = w->FindChild(paf::IDParam("menuitem_value"), 0);
			m_passBox = (c && c->IsInherit(paf::ui::TextBox::TypeName()))
				? static_cast<paf::ui::TextBox *>(c) : NULL;
			if (m_passBox)
				m_passBox->AddEventListener(0x1000000C, new paf::ui::EventCBListener(OnPassChangedStatic, this), false);
		}
		if (sce_paf_strcmp(elementId, s_okButtonId) == 0) {
			w->SetString(paf::wstring(wifiGetString(paf::IDParam(0x1EFC6CBEu)))); /* msg_next */
			UIManager::setFooterButtonStatus(m_authName.empty() ? 2 : 1, s_okButtonId);
		}
		return 0;
	}

	virtual SceInt32 onElementSelect(const char *elementId, const char *value, void *arg)
	{
		(void)value;
		if (sce_paf_strcmp(elementId, "id_easy_auth_name") == 0) {
			paf::ui::Widget *w = static_cast<paf::ui::Widget *>(arg);
			paf::wstring txt;
			m_authName.clear();
			w->GetString(txt);
			if (!txt.empty() && !wifiValidateText(txt, 1)) {
				wifiShowErrorDialog(paf::IDParam(0xF28B37FBu), 0, new WifiEditTextErrorHandler("id_default_gateway"), NULL);
				return (SceInt32)0x8010084C;
			}
			m_authName = txt;
			UIManager::setFooterButtonStatus(m_authName.empty() ? 2 : 1, s_okButtonId);
		}
		if (sce_paf_strcmp(elementId, "id_easy_auth_key") == 0) {
			paf::ui::Widget *w = static_cast<paf::ui::Widget *>(arg);
			paf::wstring txt;
			m_authKey.clear();
			w->GetString(txt);
			if (!txt.empty() && !wifiValidateText(txt, 1)) {
				wifiShowErrorDialog(paf::IDParam(0xF28B37FBu), 0, new WifiEditTextErrorHandler("id_default_gateway"), NULL);
				return (SceInt32)0x8010084C;
			}
			m_authKey = txt;
			UIManager::setFooterButtonStatus(m_authName.empty() ? 2 : 1, s_okButtonId);
		}
		if (sce_paf_strcmp(elementId, s_okButtonId) == 0) {
			if (ReadUserBox() == 0)
				ReadPassBox();
			if (!m_authName.empty()) {
				wifiEasySetupSetPppoe(m_authName, m_authKey);
			} else {
				if (m_userBox && m_userBox->IsEditing())
					m_userBox->EndEdit();
				if (m_passBox && m_passBox->IsEditing())
					m_passBox->EndEdit();
			}
			return (SceInt32)0x8010084C;
		}
		if (sce_paf_strcmp(elementId, s_cancelButtonId) == 0) {
			wifiEasySetupCancel();
			return (SceInt32)0x8010084C;
		}
		return 0;
	}

private:
	void LoadFromRegistry(void);
	SceInt32 ReadUserBox(void);
	SceInt32 ReadPassBox(void);
	void OnUserChanged(SceInt32 type, paf::ui::Handler *h, paf::ui::Event *ev);
	void OnPassChanged(SceInt32 type, paf::ui::Handler *h, paf::ui::Event *ev);
	static void OnUserChangedStatic(SceInt32 type, paf::ui::Handler *h, paf::ui::Event *ev, void *ud);
	static void OnPassChangedStatic(SceInt32 type, paf::ui::Handler *h, paf::ui::Event *ev, void *ud);

	paf::wstring m_authName;
	paf::wstring m_authKey;
	paf::ui::TextBox *m_userBox;
	paf::ui::TextBox *m_passBox;
};

void WifiEasyPppoePageHandler::LoadFromRegistry(void)
{
	char buf[128];
	sce_paf_memset(buf, 0, sizeof(buf));
	if (wifiSelectedApRegGetStr("/IP/auth_name", buf, sizeof(buf)) == 0)
		paf::common::Utf8ToUtf16(buf, &m_authName);
	sce_paf_memset(buf, 0, sizeof(buf));
	if (wifiSelectedApRegGetStr("/IP/auth_key", buf, sizeof(buf)) == 0)
		paf::common::Utf8ToUtf16(buf, &m_authKey);
}

SceInt32 WifiEasyPppoePageHandler::ReadUserBox(void)
{
	paf::wstring tmp;
	m_authName.assign(NULL, 0);
	if (!m_userBox)
		return -1;
	tmp.assign(NULL, 0);
	m_userBox->GetString(tmp);
	m_authName = tmp;
	return 0;
}

SceInt32 WifiEasyPppoePageHandler::ReadPassBox(void)
{
	paf::wstring tmp;
	m_authKey.assign(NULL, 0);
	if (!m_passBox)
		return -1;
	tmp.assign(NULL, 0);
	m_passBox->GetString(tmp);
	m_authKey = tmp;
	return 0;
}

void WifiEasyPppoePageHandler::OnUserChanged(SceInt32, paf::ui::Handler *h, paf::ui::Event *)
{
	paf::wstring txt;
	m_authName.clear();
	static_cast<paf::ui::Widget *>(h)->GetString(txt);
	if (!txt.empty())
		m_authName = txt;
	UIManager::setFooterButtonStatus(m_authName.empty() ? 2 : 1, s_okButtonId);
}

void WifiEasyPppoePageHandler::OnPassChanged(SceInt32, paf::ui::Handler *h, paf::ui::Event *)
{
	paf::wstring txt;
	m_authKey.clear();
	static_cast<paf::ui::Widget *>(h)->GetString(txt);
	if (!txt.empty())
		m_authKey = txt;
	UIManager::setFooterButtonStatus(m_authName.empty() ? 2 : 1, s_okButtonId);
}

void WifiEasyPppoePageHandler::OnUserChangedStatic(SceInt32 type, paf::ui::Handler *h, paf::ui::Event *ev, void *ud)
{
	WifiEasyPppoePageHandler *self = static_cast<WifiEasyPppoePageHandler *>(ud);
	if (self)
		self->OnUserChanged(type, h, ev);
}

void WifiEasyPppoePageHandler::OnPassChangedStatic(SceInt32 type, paf::ui::Handler *h, paf::ui::Event *ev, void *ud)
{
	WifiEasyPppoePageHandler *self = static_cast<WifiEasyPppoePageHandler *>(ud);
	if (self)
		self->OnPassChanged(type, h, ev);
}

/* --- WifiEasyProxyPageHandler (0x8112f184..0x81130284) --- */
class WifiEasyProxyPageHandler : public WifiPageHandlerBase {
public:
	WifiEasyProxyPageHandler() : m_useProxy(0), m_port(0), m_serverBox(NULL), m_portBox(NULL) {}
	virtual ~WifiEasyProxyPageHandler() {}

	virtual void onInit(void)
	{
		wifiSelectedApRegGetInt("/APP/http_proxy_flag", &m_useProxy);
		LoadFromRegistry();
	}

	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible)
	{
		*visible = true;
		if ((sce_paf_strcmp(elementId, "id_easy_http_proxy_server") == 0 ||
		     sce_paf_strcmp(elementId, "id_easy_http_proxy_port") == 0) &&
		    m_useProxy == 0) {
			*visible = false;
		}
		return 0;
	}

	virtual SceInt32 onGetValue(const char *elementId, void *value)
	{
		if (sce_paf_strcmp(elementId, "id_easy_http_proxy_setting") == 0) {
			if (m_useProxy != 0) {
				SceAppSettings_5FD4997E((Element *)value, "texture_type", "top");
				SceAppSettings_736A13B1((Element *)value, "1");
			} else {
				SceAppSettings_5FD4997E((Element *)value, "texture_type", "");
				SceAppSettings_736A13B1((Element *)value, "0");
			}
		}
		if (sce_paf_strcmp(elementId, "id_easy_http_proxy_server") == 0) {
			paf::string utf8;
			paf::common::Utf16ToUtf8(m_server, &utf8);
			SceAppSettings_736A13B1((Element *)value, utf8.c_str());
		}
		if (sce_paf_strcmp(elementId, "id_easy_http_proxy_port") == 0 && m_port > 0) {
			char buf[6];
			sce_paf_memset(buf, 0, sizeof(buf));
			sce_paf_snprintf(buf, sizeof(buf), "%ld", m_port);
			SceAppSettings_736A13B1((Element *)value, buf);
		}
		return 0;
	}

	virtual SceInt32 onElementCreated(const char *elementId, void *element)
	{
		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(element);
		if (sce_paf_strcmp(elementId, "id_easy_http_proxy_server") == 0) {
			paf::ui::Widget *c = w->FindChild(paf::IDParam("menuitem_value"), 0);
			m_serverBox = (c && c->IsInherit(paf::ui::TextBox::TypeName()))
				? static_cast<paf::ui::TextBox *>(c) : NULL;
			if (m_serverBox)
				m_serverBox->AddEventListener(0x1000000C, new paf::ui::EventCBListener(OnServerChangedStatic, this), false);
		}
		if (sce_paf_strcmp(elementId, "id_easy_http_proxy_port") == 0) {
			paf::ui::Widget *c = w->FindChild(paf::IDParam("menuitem_value"), 0);
			m_portBox = (c && c->IsInherit(paf::ui::TextBox::TypeName()))
				? static_cast<paf::ui::TextBox *>(c) : NULL;
			if (m_portBox)
				m_portBox->AddEventListener(0x1000000C, new paf::ui::EventCBListener(OnPortChangedStatic, this), false);
		}
		if (sce_paf_strcmp(elementId, s_okButtonId) == 0) {
			w->SetString(paf::wstring(wifiGetString(paf::IDParam(0x1EFC6CBEu))));
			UpdateOkButton();
		}
		return 0;
	}

	virtual SceInt32 onElementSelect(const char *elementId, const char *value, void *arg)
	{
		if (sce_paf_strcmp(elementId, "id_easy_http_proxy_setting") == 0) {
			m_useProxy = sce_paf_atoi(value);
			UpdateOkButton();
			UIManager::reloadPage(true, NULL);
		}
		if (sce_paf_strcmp(elementId, "id_easy_http_proxy_server") == 0) {
			paf::ui::Widget *w = static_cast<paf::ui::Widget *>(arg);
			paf::wstring txt;
			m_server.clear();
			w->GetString(txt);
			if (!txt.empty() && !wifiValidateText(txt, 1)) {
				wifiShowErrorDialog(paf::IDParam(0xF28B37FBu), 0, new WifiEditTextErrorHandler("id_default_gateway"), NULL);
				return (SceInt32)0x8010084C;
			}
			m_server = txt;
			UpdateOkButton();
		}
		if (sce_paf_strcmp(elementId, "id_easy_http_proxy_port") == 0) {
			if (sce_paf_strlen(value) != 0) {
				SceUInt32 port = (SceUInt32)sce_paf_atoi(value);
				if (port == 0 || port > 0xFFFF) {
					CommonGuiMessageDialogParam param;
					param.message = wifiGetString(paf::IDParam(0x41AC2D86u));
					param.title.args.push_back(paf::wstring(L"1"));
					param.title.args.push_back(paf::wstring(L"65535"));
					wifiOpenMessageDialog(&param, new WifiEditTextErrorHandler("id_easy_http_proxy_port"), NULL);
					return (SceInt32)0x8010084C;
				}
				m_port = (SceInt32)port;
			} else {
				m_port = 0;
			}
			UpdateOkButton();
		}
		if (sce_paf_strcmp(elementId, s_okButtonId) == 0) {
			if (m_useProxy == 1 && ReadServerBox() == 0)
				ReadPortBox();
			if (m_useProxy != 1 || (!m_server.empty() && m_port > 0 && m_port <= 0xFFFF)) {
				if (m_useProxy != 1) {
					m_server.clear();
					m_port = 0;
				}
				wifiEasySetupSetProxy(m_server, m_port);
			} else {
				if (m_serverBox && m_serverBox->IsEditing())
					m_serverBox->EndEdit();
				if (m_portBox && m_portBox->IsEditing())
					m_portBox->EndEdit();
			}
			return (SceInt32)0x8010084C;
		}
		if (sce_paf_strcmp(elementId, s_cancelButtonId) == 0) {
			wifiEasySetupCancel();
			return (SceInt32)0x8010084C;
		}
		return 0;
	}

private:
	void UpdateOkButton(void)
	{
		bool enabled = (m_useProxy != 1) || (!m_server.empty() && m_port != 0);
		UIManager::setFooterButtonStatus(enabled ? 1 : 2, s_okButtonId);
	}

	void LoadFromRegistry(void);
	SceInt32 ReadServerBox(void);
	SceInt32 ReadPortBox(void);
	void OnServerChanged(SceInt32 type, paf::ui::Handler *h, paf::ui::Event *ev);
	void OnPortChanged(SceInt32 type, paf::ui::Handler *h, paf::ui::Event *ev);
	static void OnServerChangedStatic(SceInt32 type, paf::ui::Handler *h, paf::ui::Event *ev, void *ud);
	static void OnPortChangedStatic(SceInt32 type, paf::ui::Handler *h, paf::ui::Event *ev, void *ud);

	paf::wstring m_server;
	SceInt32 m_useProxy;
	SceInt32 m_port;
	paf::ui::TextBox *m_serverBox;
	paf::ui::TextBox *m_portBox;
};

void WifiEasyProxyPageHandler::LoadFromRegistry(void)
{
	if (m_useProxy == 1) {
		char buf[256];
		sce_paf_memset(buf, 0, sizeof(buf));
		if (wifiSelectedApRegGetStr("/APP/http_proxy_server", buf, sizeof(buf)) == 0)
			paf::common::Utf8ToUtf16(buf, &m_server);
		wifiSelectedApRegGetInt("/APP/http_proxy_port", &m_port);
	}
}

SceInt32 WifiEasyProxyPageHandler::ReadServerBox(void)
{
	paf::wstring tmp;
	m_server.assign(NULL, 0);
	if (!m_serverBox)
		return -1;
	tmp.assign(NULL, 0);
	m_serverBox->GetString(tmp);
	m_server = tmp;
	return 0;
}

SceInt32 WifiEasyProxyPageHandler::ReadPortBox(void)
{
	if (!m_portBox)
		return -1;
	paf::wstring txt;
	m_portBox->GetString(txt);
	if (!txt.empty()) {
		paf::string utf8;
		paf::common::Utf16ToUtf8(txt, &utf8);
		m_port = sce_paf_atoi(utf8.c_str());
	} else {
		m_port = 0;
	}
	return 0;
}

void WifiEasyProxyPageHandler::OnServerChanged(SceInt32, paf::ui::Handler *h, paf::ui::Event *)
{
	paf::wstring txt;
	m_server.clear();
	static_cast<paf::ui::Widget *>(h)->GetString(txt);
	if (!txt.empty())
		m_server = txt;
	UpdateOkButton();
}

void WifiEasyProxyPageHandler::OnPortChanged(SceInt32, paf::ui::Handler *h, paf::ui::Event *)
{
	paf::wstring txt;
	m_port = 0;
	static_cast<paf::ui::Widget *>(h)->GetString(txt);
	if (!txt.empty()) {
		paf::string utf8;
		paf::common::Utf16ToUtf8(txt, &utf8);
		m_port = sce_paf_atoi(utf8.c_str());
	}
	UpdateOkButton();
}

void WifiEasyProxyPageHandler::OnServerChangedStatic(SceInt32 type, paf::ui::Handler *h, paf::ui::Event *ev, void *ud)
{
	WifiEasyProxyPageHandler *self = static_cast<WifiEasyProxyPageHandler *>(ud);
	if (self)
		self->OnServerChanged(type, h, ev);
}

void WifiEasyProxyPageHandler::OnPortChangedStatic(SceInt32 type, paf::ui::Handler *h, paf::ui::Event *ev, void *ud)
{
	WifiEasyProxyPageHandler *self = static_cast<WifiEasyProxyPageHandler *>(ud);
	if (self)
		self->OnPortChanged(type, h, ev);
}

} /* namespace */

WifiPageHandlerBase *wifiCreateEasyCompletePageHandler(void)
{
	return new WifiEasyCompletePageHandler();
}

WifiPageHandlerBase *wifiCreateEasyPppoePageHandler(void)
{
	return new WifiEasyPppoePageHandler();
}

WifiPageHandlerBase *wifiCreateEasyProxyPageHandler(void)
{
	return new WifiEasyProxyPageHandler();
}
