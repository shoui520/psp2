/*
 * SceSettings wifi_settings_plugin — Save Manually page handler (0x8113b208..0x8113dce8 CEX).
 */
#include "wifi_settings_internal.h"

extern "C" {
}

using namespace paf;

namespace {


class WifiSaveManualFocusErrorHandler : public CommonGuiDialogHandler {
public:
	explicit WifiSaveManualFocusErrorHandler(const char *elementId) : m_elementId(elementId) {}
	virtual ~WifiSaveManualFocusErrorHandler() {}
	virtual void operator()(SceInt32 dialogId, SceInt32)
	{
		wifiCloseDialog(dialogId);
		UIManager::editText(m_elementId);
	}
private:
	const char *m_elementId;
};

class WifiSaveManualPageHandler : public WifiPageHandlerBase {
public:
	WifiSaveManualPageHandler();
	virtual ~WifiSaveManualPageHandler() {}

	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible);
	virtual SceInt32 onGetValue(const char *elementId, void *value);
	virtual SceInt32 onElementCreated(const char *elementId, void *element);
	virtual SceInt32 onElementSelect(const char *elementId, const char *value, void *arg);

	void OnErrorDialogClose(SceInt32 dialogId);
	void OnSaveErrorDialogClose(SceInt32 dialogId);
	void OnConnectTimeout(void);
	void OnProgressDialogOpen(void);
	void OnProgressDialogCancel(SceInt32 dialogId);
	void OnInetEvent(SceInt32 eventType, SceInt32 arg);
	void OnAdhocEvent(SceInt32 eventType, SceInt32 arg);

private:
	class ErrorDialogHandler : public CommonGuiDialogHandler {
	public:
		explicit ErrorDialogHandler(WifiSaveManualPageHandler *owner) : m_owner(owner) {}
		virtual ~ErrorDialogHandler() {}
		virtual void operator()(SceInt32 dialogId, SceInt32)
		{
			m_owner->OnErrorDialogClose(dialogId);
		}
	private:
		WifiSaveManualPageHandler *m_owner;
	};

	class SaveErrorDialogHandler : public CommonGuiDialogHandler {
	public:
		explicit SaveErrorDialogHandler(WifiSaveManualPageHandler *owner) : m_owner(owner) {}
		virtual ~SaveErrorDialogHandler() {}
		virtual void operator()(SceInt32 dialogId, SceInt32)
		{
			m_owner->OnSaveErrorDialogClose(dialogId);
		}
	private:
		WifiSaveManualPageHandler *m_owner;
	};

	class NetCtlEventAdapter : public WifiNetCtlEventHandler {
	public:
		typedef void (WifiSaveManualPageHandler::*Method)(SceInt32, SceInt32);
		NetCtlEventAdapter(WifiSaveManualPageHandler *owner, Method method)
			: m_owner(owner), m_method(method) {}
		virtual ~NetCtlEventAdapter() {}
		virtual void OnEvent(SceInt32 eventType, SceInt32 arg)
		{
			(m_owner->*m_method)(eventType, arg);
		}
	private:
		WifiSaveManualPageHandler *m_owner;
		Method m_method;
	};

	SceInt32 CheckDuplicate(void);
	SceInt32 NormalizeSsid(void);
	SceInt32 SaveToRegistry(void);
	SceInt32 ValidateInputs(void);
	SceInt32 ConnectTempConfig(void);
	void RegisterNetCtlHandlers(void);
	void StartConnectTimer(void);
	void StopConnectTimer(void);
	void ShowSaveErrorDialog(SceInt32 errCode);
	SceInt32 SyncWpaKeyFromWidget(void);
	SceInt32 SyncWepKeyFromWidget(void);
	SceInt32 SyncSsidFromWidget(void);
	void UpdateOkButtonStatus(void);
	void OnSsidTextChange(SceInt32 type, ui::Handler *self);
	void OnWepKeyTextChange(SceInt32 type, ui::Handler *self);
	void OnWpaKeyTextChange(SceInt32 type, ui::Handler *self);

	static void OnConnectTimerCb(SceInt32 type, ui::Handler *self, ui::Event *ev, void *userData);
	static SceInt32 OnProgressDialogOpenCb(SceInt32 dialogId, void *userData);
	static void OnProgressDialogCancelCb(SceInt32 dialogId, SceInt32 button, void *userData);
	static void OnSsidTextChangeCb(SceInt32 type, ui::Handler *self, ui::Event *ev, void *userData);
	static void OnWepKeyTextChangeCb(SceInt32 type, ui::Handler *self, ui::Event *ev, void *userData);
	static void OnWpaKeyTextChangeCb(SceInt32 type, ui::Handler *self, ui::Event *ev, void *userData);

	wstring m_ssid;               /* +0x04 */
	wstring m_wepKey;             /* +0x10 */
	wstring m_wpaKey;             /* +0x1c */
	SceInt32 m_security;          /* +0x28 */
	bool m_showPassword;          /* +0x2c */
	bool m_disconnectOnClose;     /* +0x2d */
	bool m_ignoreNextConnect;     /* +0x2e */
	SceInt32 m_dialogId;          /* +0x30 */
	bool m_timedOut;              /* +0x34 */
	ui::Widget *m_timerWidget;    /* +0x38 */
	ui::TextBox *m_ssidBox;       /* +0x3c */
	ui::TextBox *m_wepKeyBox;     /* +0x40 */
	ui::TextBox *m_wpaKeyBox;     /* +0x44 */
};

WifiSaveManualPageHandler::WifiSaveManualPageHandler()
	: m_ssid()
	, m_wepKey()
	, m_wpaKey()
	, m_security(0)
	, m_showPassword(false)
	, m_disconnectOnClose(false)
	, m_ignoreNextConnect(false)
	, m_dialogId(-1)
	, m_timedOut(false)
	, m_timerWidget(NULL)
	, m_ssidBox(NULL)
	, m_wepKeyBox(NULL)
	, m_wpaKeyBox(NULL)
{
}

void WifiSaveManualPageHandler::UpdateOkButtonStatus(void)
{
	bool valid = false;
	if (!m_ssid.empty()) {
		if (m_security == 1)
			valid = !m_wepKey.empty();
		else
			valid = (m_security != 2) || !m_wpaKey.empty();
	}
	UIManager::setFooterButtonStatus(valid ? 1 : 2, s_okButtonId);
}

SceInt32 WifiSaveManualPageHandler::CheckDuplicate(void)
{
	wstring key;
	if (m_security == 1)
		key = m_wepKey;
	else if (m_security == 2)
		key = m_wpaKey;

	WifiEncodedStr ssidStr(m_ssid);
	WifiEncodedStr keyStr(key);
	return wifiCheckSavedApDuplicate(ssidStr.GetString().c_str(), m_security, keyStr.GetString().c_str());
}

SceInt32 WifiSaveManualPageHandler::NormalizeSsid(void)
{
	if (m_ssid.empty())
		return -1;

	char ssidBuf[33];
	char normBuf[256];
	sce_paf_memset(ssidBuf, 0, sizeof(ssidBuf));
	sce_paf_memset(normBuf, 0, sizeof(normBuf));

	WifiEncodedStr ssidStr(m_ssid);
	sce_paf_memcpy(ssidBuf, ssidStr.GetString().c_str(), ssidStr.GetString().length() + 1);

	if (wifiTruncateUtf8(ssidBuf, 33) != 0)
		return -1;

	sce_paf_memcpy(normBuf, ssidBuf, sce_paf_strlen(ssidBuf));
	WifiEncodedStr normStr(normBuf);
	const wchar_t *wstr = normStr.GetWString().c_str();
	if (wstr != NULL)
		m_ssid = wstr;
	return 0;
}

SceInt32 WifiSaveManualPageHandler::SaveToRegistry(void)
{
	WifiApInfo apInfo;
	WifiNetRegConfig netCfg;
	sce_paf_memset(&apInfo, 0, sizeof(apInfo));
	sce_paf_memset(&netCfg, 0, sizeof(netCfg));

	if (!wifiValidateText(m_ssid, 5))
		return (SceInt32)0x80102304;
	if (NormalizeSsid() != 0)
		return (SceInt32)0x80102304;

	SceInt32 slotIdx = wifiFindFreeSerialNo();
	if (slotIdx < 0)
		return (SceInt32)0x80102305;

	const char *regPath = wifiGetNetRegPath((SceUInt32)slotIdx);
	SceInt32 ret = wifiRegDeleteDir(regPath);
	if (ret != 0)
		return ret;

	SceInt32 confIndex = slotIdx + 1;
	if (m_ssid.empty())
		return 0;

	netCfg.configId = confIndex;
	apInfo.confIndex = confIndex;
	apInfo.regPath = regPath;

	WifiEncodedStr ssidStr(m_ssid);
	ret = wifiRegSetSsid(regPath, "/WIFI/ssid", ssidStr.GetString().c_str());
	if (ret != 0)
		return ret;

	sce_paf_memcpy(apInfo.ssid, ssidStr.GetString().c_str(), 33);
	sce_paf_memcpy(netCfg.ssid, ssidStr.GetString().c_str(), 33);

	char confName[65];
	sce_paf_memset(confName, 0, sizeof(confName));
	sce_paf_memcpy(confName, apInfo.ssid, sce_paf_strlen(apInfo.ssid));
	ret = wifiRegSetStr(regPath, "/COMMON/conf_name", confName);
	if (ret != 0)
		return ret;

	sce_paf_memcpy(apInfo.confName, confName, 65);
	sce_paf_memcpy(netCfg.confName, confName, 65);

	if (m_security == 1 || m_security == 2) {
		wstring key = (m_security == 1) ? m_wepKey : m_wpaKey;
		if (!key.empty()) {
			WifiEncodedStr keyStr(key);
			if (m_security == 1) {
				ret = wifiRegSetStr(regPath, "/WIFI/wep_key", keyStr.GetString().c_str());
				sce_paf_memcpy(netCfg.wepKey, keyStr.GetString().c_str(), 27);
			} else {
				ret = wifiRegSetStr(regPath, "/WIFI/wpa_key", keyStr.GetString().c_str());
				sce_paf_memcpy(netCfg.wpaKey, keyStr.GetString().c_str(), 65);
			}
			if (ret != 0)
				return ret;

			sce_paf_memcpy(apInfo.key, keyStr.GetString().c_str(), sce_paf_strlen(keyStr.GetString().c_str()));
			ret = wifiRegSetInt(regPath, "/WIFI/wifi_security", m_security);
			apInfo.security = m_security;
		}
	} else {
		ret = wifiRegSetInt(regPath, "/WIFI/wifi_security", m_security);
		apInfo.security = m_security;
	}

	if (ret == 0) {
		netCfg.confFlag = 1;
		netCfg.enableAutoConnect = 1;
		netCfg.device = 0;
		netCfg.mtu = 0;
		netCfg.wifiSecurity = m_security;
		netCfg.ipConfig = 0;
		netCfg.dnsFlag = 0;
		netCfg.httpProxyFlag = 0;
		ret = wifiRegSetInt(regPath, "/COMMON/conf_flag", 1);
		if (ret == 0) {
			ret = wifiNetCtlNotifyConfigChanged((SceInt32)&netCfg, 1);
			if (ret == 0) {
				SceInt32 added = wifiAddSavedAp(&apInfo);
				if (added > 0)
					wifiSelectSavedApByIndex(added - 1);
			}
		}
	}

	return ret;
}

SceInt32 WifiSaveManualPageHandler::ValidateInputs(void)
{
	if (m_ssid.empty())
		return 0;
	SceInt32 valid = wifiValidateText(m_ssid, 5) ? 1 : 0;
	if (valid != 1)
		return valid;

	if (m_security == 0)
		return 1;
	if (m_security == 2) {
		if (m_wpaKey.empty())
			return 0;
		return wifiIsValidWpaKey(m_wpaKey);
	}
	if (m_wepKey.empty())
		return 0;
	return wifiIsValidWepKey(m_wepKey);
}

SceInt32 WifiSaveManualPageHandler::ConnectTempConfig(void)
{
	WifiNetActiveConfig tmpCfg;
	sce_paf_memset(&tmpCfg, 0, sizeof(tmpCfg));

	WifiEncodedStr ssidStr(m_ssid);
	sce_paf_memcpy(tmpCfg.ssid, ssidStr.GetString().c_str(), 33);
	sce_paf_memcpy(tmpCfg.confName, ssidStr.GetString().c_str(), 33);
	tmpCfg.device = 0;

	if (m_security != 0) {
		wstring key = (m_security == 1) ? m_wepKey : m_wpaKey;
		SceSize copyLen = (m_security == 1) ? 27 : 65;
		WifiEncodedStr keyStr(key);
		sce_paf_memcpy(tmpCfg.securityKey, keyStr.GetString().c_str(), copyLen);
	}

	tmpCfg.wifiSecurity = m_security;
	tmpCfg.ipConfig = 0;
	tmpCfg.dnsFlag = 0;
	tmpCfg.httpProxyFlag = 0;

	return WifiNetCtl::GetInstance()->ConnectByTempConfig(&tmpCfg);
}

void WifiSaveManualPageHandler::RegisterNetCtlHandlers(void)
{
	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	ctl->SetEventHandler(new NetCtlEventAdapter(this, &WifiSaveManualPageHandler::OnAdhocEvent));
	ctl->SetInetHandler(new NetCtlEventAdapter(this, &WifiSaveManualPageHandler::OnInetEvent));
}

void WifiSaveManualPageHandler::StartConnectTimer(void)
{
	if (m_timerWidget == NULL) {
		m_timerWidget = new ui::Widget(wifiGetCurrentPage(), NULL);
	}
	m_timerWidget->SetTimerListener(0x01000001, 60000.0f, new ui::EventCBListener(OnConnectTimerCb, this));
}

void WifiSaveManualPageHandler::StopConnectTimer(void)
{
	if (m_timerWidget != NULL) {
		SceInt32 timerId = 0x01000001;
		if (m_timerWidget->m_map_t_listener.find(timerId) != m_timerWidget->m_map_t_listener.end())
			m_timerWidget->KillTimer(timerId);
	}
}

void WifiSaveManualPageHandler::OnConnectTimeout(void)
{
	m_timedOut = true;
	WifiNetCtl::GetInstance()->DisconnectActive();
	if (m_dialogId >= 0) {
		wifiCloseDialog(m_dialogId);
		m_dialogId = -1;
	}
	wifiShowErrorDialog(IDParam(0x27E1BF18u), 0, new SaveErrorDialogHandler(this), NULL);
}

void WifiSaveManualPageHandler::OnConnectTimerCb(SceInt32, ui::Handler *, ui::Event *, void *userData)
{
	((WifiSaveManualPageHandler *)userData)->OnConnectTimeout();
}

SceInt32 WifiSaveManualPageHandler::onCheckVisible(const char *elementId, bool *visible)
{
	*visible = true;
	if (sce_paf_strcmp(elementId, "id_save_man_security_wep_key") == 0) {
		if (m_security == 0 || m_security == 2)
			*visible = false;
	}
	if (sce_paf_strcmp(elementId, "id_save_man_security_wpa_key") == 0 && (SceUInt32)m_security <= 1u)
		*visible = false;
	if (sce_paf_strcmp(elementId, "id_pw_show_or_not") == 0 && m_security == 0)
		*visible = false;
	return 0;
}

SceInt32 WifiSaveManualPageHandler::onGetValue(const char *elementId, void *value)
{
	if (sce_paf_strcmp(elementId, "id_save_man_security") == 0) {
		if (m_security == 0)
			SceAppSettings_736A13B1((Element *)value, "0");
		else if (m_security == 1)
			SceAppSettings_736A13B1((Element *)value, "1");
		else if (m_security == 2)
			SceAppSettings_736A13B1((Element *)value, "2");
	}
	if (sce_paf_strcmp(elementId, "id_save_man_security_wep_key") == 0 ||
	    sce_paf_strcmp(elementId, "id_save_man_security_wpa_key") == 0) {
		SceAppSettings_5FD4997E((Element *)value, "password", m_showPassword ? "off" : "on");
	}
	if (sce_paf_strcmp(elementId, "id_pw_show_or_not") == 0) {
		SceAppSettings_736A13B1((Element *)value, m_showPassword ? "1" : "0");
	}
	return 0;
}

SceInt32 WifiSaveManualPageHandler::onElementCreated(const char *elementId, void *element)
{
	ui::Widget *widget = (ui::Widget *)element;
	if (sce_paf_strcmp(elementId, "id_save_man_ssid") == 0) {
		ui::TextBox *box = NULL;
		if (widget->FindChild(IDParam(string("menuitem_value")), 0) != NULL) {
			ui::Widget *w = widget->FindChild(IDParam(string("menuitem_value")), 0);
			if (w->IsInherit(ui::TextBox::TypeName()))
				box = (ui::TextBox *)widget->FindChild(IDParam(string("menuitem_value")), 0);
		}
		m_ssidBox = box;
		if (m_ssidBox != NULL)
			m_ssidBox->AddEventListener(0x1000000C, new ui::EventCBListener(OnSsidTextChangeCb, this), false);
	}
	if (sce_paf_strcmp(elementId, "id_save_man_security_wep_key") == 0) {
		ui::TextBox *box = NULL;
		if (widget->FindChild(IDParam(string("menuitem_value")), 0) != NULL) {
			ui::Widget *w = widget->FindChild(IDParam(string("menuitem_value")), 0);
			if (w->IsInherit(ui::TextBox::TypeName()))
				box = (ui::TextBox *)widget->FindChild(IDParam(string("menuitem_value")), 0);
		}
		m_wepKeyBox = box;
		if (m_wepKeyBox != NULL)
			m_wepKeyBox->AddEventListener(0x1000000C, new ui::EventCBListener(OnWepKeyTextChangeCb, this), false);
	}
	if (sce_paf_strcmp(elementId, "id_save_man_security_wpa_key") == 0) {
		ui::TextBox *box = NULL;
		if (widget->FindChild(IDParam(string("menuitem_value")), 0) != NULL) {
			ui::Widget *w = widget->FindChild(IDParam(string("menuitem_value")), 0);
			if (w->IsInherit(ui::TextBox::TypeName()))
				box = (ui::TextBox *)widget->FindChild(IDParam(string("menuitem_value")), 0);
		}
		m_wpaKeyBox = box;
		if (m_wpaKeyBox != NULL)
			m_wpaKeyBox->AddEventListener(0x1000000C, new ui::EventCBListener(OnWpaKeyTextChangeCb, this), false);
	}
	if (sce_paf_strcmp(elementId, s_okButtonId) == 0) {
		UpdateOkButtonStatus();
	}
	return 0;
}

void WifiSaveManualPageHandler::ShowSaveErrorDialog(SceInt32 errCode)
{
	if (errCode == (SceInt32)0x80102305) {
		CommonGuiMessageDialogParam param;
		param.type = 0;
		param.option.flags = 0;
		param.buttonType = -2;
		param.buttonCount = 2;
		param.defaultButton = 0;
		param.cancelButton = 2;
		param.messageId = 0;
		param.closeOnSelect = false;
		param.modal = true;
		param.useLayout = false;
		param.handler = NULL;
		param.openHandler = NULL;
		param.message = wifiGetString(IDParam(0x86672A8Du));
		param.title.args.push_back(wstring(L"30"));
		wifiOpenMessageDialog(&param, new ErrorDialogHandler(this), NULL);
	} else if (errCode == (SceInt32)0x80102304) {
		wifiShowErrorDialog(IDParam(0x97B84973u), 0, new ErrorDialogHandler(this), NULL);
	} else {
		wifiShowErrorDialog(IDParam(0xC51AA4A4u), errCode, new ErrorDialogHandler(this), NULL);
	}
}

SceInt32 WifiSaveManualPageHandler::SyncWpaKeyFromWidget(void)
{
	m_wpaKey.clear();
	if (m_wpaKeyBox == NULL)
		return -1;
	wstring text;
	m_wpaKeyBox->GetString(text);
	m_wpaKey = text;
	return 0;
}

SceInt32 WifiSaveManualPageHandler::SyncWepKeyFromWidget(void)
{
	m_wepKey.clear();
	if (m_wepKeyBox == NULL)
		return -1;
	wstring text;
	m_wepKeyBox->GetString(text);
	m_wepKey = text;
	return 0;
}

SceInt32 WifiSaveManualPageHandler::SyncSsidFromWidget(void)
{
	m_ssid.clear();
	if (m_ssidBox == NULL)
		return -1;
	wstring text;
	m_ssidBox->GetString(text);
	m_ssid = text;
	return 0;
}

SceInt32 WifiSaveManualPageHandler::onElementSelect(const char *elementId, const char *value, void *arg)
{
	if (sce_paf_strcmp(elementId, "id_save_man_security") == 0) {
		m_security = sce_paf_atoi(value);
		UpdateOkButtonStatus();
		UIManager::reloadPage(true, NULL);
	}
	if (sce_paf_strcmp(elementId, "id_save_man_ssid") == 0) {
		m_ssid.clear();
		((ui::TextBox *)arg)->GetString(m_ssid);
		if (!m_ssid.empty()) {
			if (!wifiValidateText(m_ssid, 5)) {
				wifiShowErrorDialog(IDParam(0x97B84973u), 0, new WifiSaveManualFocusErrorHandler("id_save_man_ssid"), NULL);
				return (SceInt32)0x8010084C;
			}
			UpdateOkButtonStatus();
		} else {
			UIManager::setFooterButtonStatus(2, s_okButtonId);
		}
	}
	if (sce_paf_strcmp(elementId, "id_save_man_security_wep_key") == 0) {
		m_wepKey.clear();
		((ui::TextBox *)arg)->GetString(m_wepKey);
		if (!m_wepKey.empty()) {
			if (wifiIsValidWepKey(m_wepKey) == 0) {
				m_wepKey.clear();
				wifiShowErrorDialog(IDParam(0xEB96F41Cu), 0, new WifiSaveManualFocusErrorHandler("id_save_man_security_wep_key"), NULL);
				return (SceInt32)0x8010084C;
			}
		}
		UpdateOkButtonStatus();
	}
	if (sce_paf_strcmp(elementId, "id_save_man_security_wpa_key") == 0) {
		m_wpaKey.clear();
		((ui::TextBox *)arg)->GetString(m_wpaKey);
		if (!m_wpaKey.empty()) {
			if (wifiIsValidWpaKey(m_wpaKey) == 0) {
				m_wpaKey.clear();
				wifiShowErrorDialog(IDParam(0xC3E0306Au), 0, new WifiSaveManualFocusErrorHandler("id_save_man_security_wpa_key"), NULL);
				return (SceInt32)0x8010084C;
			}
		}
		UpdateOkButtonStatus();
	}
	if (sce_paf_strcmp(elementId, "id_pw_show_or_not") == 0) {
		m_showPassword = (sce_paf_atoi(value) != 0);
		UIManager::reloadPage(true, NULL);
	}
	if (sce_paf_strcmp(elementId, s_okButtonId) == 0) {
		if (SyncSsidFromWidget() == 0) {
			if (m_security == 1)
				SyncWepKeyFromWidget();
			else if (m_security == 2)
				SyncWpaKeyFromWidget();
		}
		if (ValidateInputs() == 0) {
			if (m_ssidBox != NULL && m_ssidBox->IsEditing())
				m_ssidBox->EndEdit();
			if (m_security == 1) {
				if (m_wepKeyBox != NULL && m_wepKeyBox->IsEditing())
					m_wepKeyBox->EndEdit();
			} else if (m_security == 2) {
				if (m_wpaKeyBox != NULL && m_wpaKeyBox->IsEditing())
					m_wpaKeyBox->EndEdit();
			}
			return (SceInt32)0x8010084C;
		}

		SceInt32 dup = CheckDuplicate();
		if (dup == 1 || dup == 2) {
			wifiShowErrorDialog(IDParam(0x97D0D495u), 0, new ErrorDialogHandler(this), NULL);
			return (SceInt32)0x8010084C;
		}
		if (dup == 0) {
			if (wifiIsFromSubPage()) {
				m_dialogId = wifiShowOkCancelDialog(IDParam(0x632B6733u), OnProgressDialogCancelCb, true, this);
				SceCommonGuiDialog_B1BA8D9E(m_dialogId, OnProgressDialogOpenCb, this);
			} else {
				SceInt32 err = SaveToRegistry();
				if (err != 0) {
					ShowSaveErrorDialog(err);
				} else {
					m_dialogId = wifiShowOkCancelDialog(IDParam(0x632B6733u), OnProgressDialogCancelCb, true, this);
					SceCommonGuiDialog_B1BA8D9E(m_dialogId, OnProgressDialogOpenCb, this);
				}
			}
			return (SceInt32)0x8010084C;
		}

		if (wifiIsFromSubPage()) {
			WifiNetCtl::GetInstance()->SetPowerSaveMode(0);
			UIManager::closeAllPages();
		} else {
			wifiBackToMainPage();
			return (SceInt32)0x8010084C;
		}
	}
	return 0;
}

void WifiSaveManualPageHandler::OnInetEvent(SceInt32 eventType, SceInt32)
{
	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	SceInt32 errCode = 0;

	if (eventType == 3) {
		if (m_disconnectOnClose) {
			m_disconnectOnClose = false;
			ctl->ClearInetHandler();
			ctl->ClearEventHandler();
			if (wifiIsFromSubPage()) {
				ctl->SetPowerSaveMode(-1);
				UIManager::closeAllPages();
			} else {
				wifiBackToMainPage();
			}
		} else if (m_timedOut) {
			m_timedOut = false;
			ctl->ClearInetHandler();
			ctl->ClearEventHandler();
		} else {
			SceInt32 ret = ConnectTempConfig();
			if (ret != 0) {
				ctl->ClearInetHandler();
				ctl->ClearEventHandler();
				if (ret == (SceInt32)0x80411608) {
					SceUInt32 msgHash = (m_security == 2) ? 0x52D3CD67u : 0xB653A742u;
					wifiShowErrorDialog(IDParam(msgHash), 0, new SaveErrorDialogHandler(this), NULL);
				} else {
					wifiShowErrorDialog(IDParam(0xC51AA4A4u), ret, new SaveErrorDialogHandler(this), NULL);
				}
			} else {
				StartConnectTimer();
			}
		}
		return;
	}

	if (eventType != 2)
		return;

	if (m_timedOut || m_ignoreNextConnect) {
		m_ignoreNextConnect = false;
		return;
	}

	StopConnectTimer();
	ctl->ClearInetHandler();
	ctl->ClearEventHandler();
	ctl->GetResult(2, &errCode);

	if (errCode >= 0) {
		if (m_dialogId >= 0) {
			wifiCloseDialog(m_dialogId);
			m_dialogId = -1;
		}
		if (wifiIsFromSubPage()) {
			SceInt32 saveErr = SaveToRegistry();
			if (saveErr != 0) {
				RegisterNetCtlHandlers();
				m_disconnectOnClose = true;
				ShowSaveErrorDialog(saveErr);
			} else {
				ctl->SetPowerSaveMode(0);
				UIManager::closeAllPages();
			}
		} else {
			wifiBackToMainPage();
		}
		return;
	}

	if (m_dialogId >= 0) {
		wifiCloseDialog(m_dialogId);
		m_dialogId = -1;
	}

	if (errCode == (SceInt32)0x8041210E) {
		if (!wifiIsFromSubPage())
			wifiBackToMainPage();
		return;
	}

	if (errCode == (SceInt32)0x80411608) {
		SceUInt32 msgHash = (m_security == 2) ? 0x52D3CD67u : 0xB653A742u;
		wifiShowErrorDialog(IDParam(msgHash), 0, new SaveErrorDialogHandler(this), NULL);
	} else {
		wifiShowErrorDialog(IDParam(0xC51AA4A4u), errCode, new SaveErrorDialogHandler(this), NULL);
	}
}

void WifiSaveManualPageHandler::OnAdhocEvent(SceInt32 eventType, SceInt32)
{
	if (eventType != 3)
		return;

	SceInt32 ret = ConnectTempConfig();
	if (ret != 0) {
		WifiNetCtl::GetInstance()->ClearInetHandler();
		WifiNetCtl::GetInstance()->ClearEventHandler();
		if (ret == (SceInt32)0x80411608) {
			SceUInt32 msgHash = (m_security == 2) ? 0x52D3CD67u : 0xB653A742u;
			wifiShowErrorDialog(IDParam(msgHash), 0, new SaveErrorDialogHandler(this), NULL);
		} else {
			wifiShowErrorDialog(IDParam(0xC51AA4A4u), ret, new SaveErrorDialogHandler(this), NULL);
		}
	}
}

void WifiSaveManualPageHandler::OnProgressDialogOpen(void)
{
	RegisterNetCtlHandlers();
	if (WifiNetCtl::GetInstance()->IsAnyConnectedOrConnecting()) {
		if (WifiNetCtl::GetInstance()->IsInetIpObtained() == 0)
			m_ignoreNextConnect = true;
		WifiNetCtl::GetInstance()->DisconnectActive();
	} else {
		SceInt32 ret = ConnectTempConfig();
		if (ret != 0) {
			WifiNetCtl::GetInstance()->ClearInetHandler();
			WifiNetCtl::GetInstance()->ClearEventHandler();
			if (ret == (SceInt32)0x80411608) {
				SceUInt32 msgHash = (m_security == 2) ? 0x52D3CD67u : 0xB653A742u;
				wifiShowErrorDialog(IDParam(msgHash), 0, new ErrorDialogHandler(this), NULL);
			} else {
				wifiShowErrorDialog(IDParam(0xC51AA4A4u), ret, new ErrorDialogHandler(this), NULL);
			}
		} else {
			StartConnectTimer();
		}
	}
}

SceInt32 WifiSaveManualPageHandler::OnProgressDialogOpenCb(SceInt32, void *userData)
{
	((WifiSaveManualPageHandler *)userData)->OnProgressDialogOpen();
	return 0;
}

void WifiSaveManualPageHandler::OnProgressDialogCancel(SceInt32 dialogId)
{
	StopConnectTimer();
	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	SceInt32 ret = ctl->InetDisconnect();
	if (ret != 0) {
		wifiCloseDialog(dialogId);
		ctl->ClearInetHandler();
		ctl->ClearEventHandler();
		wifiShowErrorDialog(IDParam(0xC51AA4A4u), ret, new SaveErrorDialogHandler(this), NULL);
	} else {
		ui::Widget *btn = SceCommonGuiDialog_8947FC23(dialogId, 12);
		if (btn != NULL && btn->IsInherit(ui::Button::TypeName())) {
			((ui::Button *)btn)->Disable(false);
		}
	}
}

void WifiSaveManualPageHandler::OnProgressDialogCancelCb(SceInt32 dialogId, SceInt32, void *userData)
{
	((WifiSaveManualPageHandler *)userData)->OnProgressDialogCancel(dialogId);
}

void WifiSaveManualPageHandler::OnSsidTextChange(SceInt32, ui::Handler *self)
{
	{
		wstring text;
		m_ssid.assign((const wchar_t *)NULL, 0);
		((ui::TextBox *)self)->GetString(text);
		if (!text.empty())
			m_ssid = text;
	}
	UpdateOkButtonStatus();
}

void WifiSaveManualPageHandler::OnSsidTextChangeCb(SceInt32 type, ui::Handler *self, ui::Event *, void *userData)
{
	if (userData != NULL)
		((WifiSaveManualPageHandler *)userData)->OnSsidTextChange(type, self);
}

void WifiSaveManualPageHandler::OnWepKeyTextChange(SceInt32, ui::Handler *self)
{
	{
		wstring text;
		m_wepKey.assign((const wchar_t *)NULL, 0);
		((ui::TextBox *)self)->GetString(text);
		if (!text.empty())
			m_wepKey = text;
	}
	UpdateOkButtonStatus();
}

void WifiSaveManualPageHandler::OnWepKeyTextChangeCb(SceInt32 type, ui::Handler *self, ui::Event *, void *userData)
{
	if (userData != NULL)
		((WifiSaveManualPageHandler *)userData)->OnWepKeyTextChange(type, self);
}

void WifiSaveManualPageHandler::OnWpaKeyTextChange(SceInt32, ui::Handler *self)
{
	{
		wstring text;
		m_wpaKey.assign((const wchar_t *)NULL, 0);
		((ui::TextBox *)self)->GetString(text);
		if (!text.empty())
			m_wpaKey = text;
	}
	UpdateOkButtonStatus();
}

void WifiSaveManualPageHandler::OnWpaKeyTextChangeCb(SceInt32 type, ui::Handler *self, ui::Event *, void *userData)
{
	if (userData != NULL)
		((WifiSaveManualPageHandler *)userData)->OnWpaKeyTextChange(type, self);
}

void WifiSaveManualPageHandler::OnErrorDialogClose(SceInt32 dialogId)
{
	wifiCloseDialog(dialogId);
	if (wifiIsFromSubPage() != 1)
		wifiBackToMainPage();
}

void WifiSaveManualPageHandler::OnSaveErrorDialogClose(SceInt32 dialogId)
{
	wifiCloseDialog(dialogId);
	if (m_disconnectOnClose)
		WifiNetCtl::GetInstance()->InetDisconnect();
}

} /* namespace */

WifiPageHandlerBase *wifiCreateSaveManuallyPageHandler(void)
{
	return new WifiSaveManualPageHandler();
}
