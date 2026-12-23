/*
 * SceSettings wifi_settings_plugin — Start Save / Add AP page handler (0x8113dce8..0x8113f184 CEX).
 */
#include "wifi_settings_internal.h"

#include "../debug_settings_plugin/debug_settings_plugin.h"

using namespace paf;

namespace {

class WifiStartSavePageHandler : public WifiPageHandlerBase {
public:
	WifiStartSavePageHandler();
	virtual ~WifiStartSavePageHandler() {}

	virtual void onPageClose(const char *pageId);
	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible);
	virtual SceInt32 onElementCreated(const char *elementId, void *element);
	virtual SceInt32 onElementSelect(const char *elementId, const char *value, void *arg);
	virtual void onInit(void);

	void OnErrorDialogClose(SceInt32 dialogId);
	void OnConnectTimeout(void);
	void OnProgressDialogOpen(void);
	void OnProgressDialogCancel(void);
	void OnInetEvent(SceInt32 eventType, SceInt32 arg);
	void OnAdhocEvent(SceInt32 eventType, SceInt32 arg);

private:
	class ErrorDialogHandler : public CommonGuiDialogHandler {
	public:
		explicit ErrorDialogHandler(WifiStartSavePageHandler *owner) : m_owner(owner) {}
		virtual ~ErrorDialogHandler() {}
		virtual void operator()(SceInt32 dialogId, SceInt32)
		{
			m_owner->OnErrorDialogClose(dialogId);
		}
	private:
		WifiStartSavePageHandler *m_owner;
	};

	class NetCtlEventAdapter : public WifiNetCtlEventHandler {
	public:
		typedef void (WifiStartSavePageHandler::*Method)(SceInt32, SceInt32);
		NetCtlEventAdapter(WifiStartSavePageHandler *owner, Method method)
			: m_owner(owner), m_method(method) {}
		virtual ~NetCtlEventAdapter() {}
		virtual void OnEvent(SceInt32 eventType, SceInt32 arg)
		{
			(m_owner->*m_method)(eventType, arg);
		}
	private:
		WifiStartSavePageHandler *m_owner;
		Method m_method;
	};

	SceInt32 SaveUsbEthToRegistry(void);
	SceInt32 ConnectUsbEthTemp(void);
	void RegisterNetCtlHandlers(void);
	void StartConnectTimer(void);
	void StopConnectTimer(void);
	inline void __attribute__((always_inline)) ShowMaxApErrorDialog(void);

	static void OnConnectTimerCb(SceInt32 type, ui::Handler *self, ui::Event *ev, void *userData);
	static SceInt32 OnProgressDialogOpenCb(SceInt32 dialogId, void *userData);
	static void OnProgressDialogCancelCb(SceInt32 dialogId, SceInt32 button, void *userData);

	ui::Widget *m_timerWidget;    /* +0x04 */
	SceInt32 m_mode;              /* +0x08 */
	SceInt32 m_dialogId;          /* +0x0c */
	bool m_disconnectOnClose;     /* +0x10 */
};

WifiStartSavePageHandler::WifiStartSavePageHandler()
	: m_timerWidget(NULL)
	, m_mode(0)
	, m_dialogId(-1)
	, m_disconnectOnClose(false)
{
}

SceInt32 WifiStartSavePageHandler::SaveUsbEthToRegistry(void)
{
	WifiApInfo apInfo;
	WifiNetRegConfig netCfg;
	char confName[65];

	sce_paf_memset(&apInfo, 0, sizeof(apInfo));
	sce_paf_memset(&netCfg, 0, sizeof(netCfg));
	sce_paf_memset(confName, 0, sizeof(confName));

	SceInt32 slotIdx = wifiFindFreeSerialNo();
	if (slotIdx < 0)
		return (SceInt32)0x80102305;

	const char *regPath = wifiGetNetRegPath((SceUInt32)slotIdx);
	apInfo.regPath = regPath;
	apInfo.confIndex = slotIdx + 1;
	netCfg.configId = slotIdx + 1;

	SceInt32 ret = wifiRegDeleteDir(regPath);
	if (ret != 0)
		return ret;

	wstring baseName(wifiGetPlugin()->GetString(IDParam(0xE464231Au)));
	SceInt32 ethIdx = wifiFindFreeUsbEthIndex();
	if (ethIdx < 0)
		ethIdx = 1;

	WifiEncodedStr baseStr(baseName);
	sce_paf_snprintf(confName, sizeof(confName), "%s_%d", baseStr.GetString().c_str(), ethIdx);

	ret = wifiRegSetStr(regPath, "/COMMON/conf_name", confName);
	if (ret != 0)
		return ret;

	sce_paf_memcpy(apInfo.confName, confName, 65);
	sce_paf_memcpy(netCfg.confName, confName, 65);

	ret = wifiRegSetInt(regPath, "/COMMON/device", 1);
	if (ret != 0)
		return ret;

	apInfo.device = 1;
	netCfg.confFlag = 1;
	netCfg.confType = 0;
	netCfg.device = 1;
	netCfg.enableAutoConnect = 1;
	netCfg.mtu = 0;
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
	return ret;
}

SceInt32 WifiStartSavePageHandler::ConnectUsbEthTemp(void)
{
	WifiNetActiveConfig tmpCfg;
	sce_paf_memset(&tmpCfg, 0, sizeof(tmpCfg));
	tmpCfg.device = 1;

	wstring baseName(wifiGetPlugin()->GetString(IDParam(0xE464231Au)));
	SceInt32 ethIdx = wifiFindFreeUsbEthIndex();
	if (ethIdx < 0)
		ethIdx = 1;

	WifiEncodedStr baseStr(baseName);
	sce_paf_snprintf(tmpCfg.confName, sizeof(tmpCfg.confName), "%s_%d", baseStr.GetString().c_str(), ethIdx);

	tmpCfg.ipConfig = 0;
	tmpCfg.dnsFlag = 0;
	tmpCfg.httpProxyFlag = 0;

	return WifiNetCtl::GetInstance()->ConnectByTempConfig(&tmpCfg);
}

void WifiStartSavePageHandler::RegisterNetCtlHandlers(void)
{
	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	ctl->SetEventHandler(new NetCtlEventAdapter(this, &WifiStartSavePageHandler::OnAdhocEvent));
	ctl->SetInetHandler(new NetCtlEventAdapter(this, &WifiStartSavePageHandler::OnInetEvent));
}

void WifiStartSavePageHandler::StartConnectTimer(void)
{
	if (m_timerWidget == NULL) {
		m_timerWidget = new ui::Widget(wifiGetCurrentPage(), NULL);
	}
	m_timerWidget->SetTimerListener(0x01000001, 60000.0f, new ui::EventCBListener(OnConnectTimerCb, this));
}

void WifiStartSavePageHandler::StopConnectTimer(void)
{
	if (m_timerWidget != NULL) {
		SceInt32 timerId = 0x01000001;
		if (m_timerWidget->m_map_t_listener.find(timerId) != m_timerWidget->m_map_t_listener.end())
			m_timerWidget->KillTimer(timerId);
	}
}

void WifiStartSavePageHandler::OnConnectTimeout(void)
{
	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	ctl->ClearInetHandler();
	ctl->ClearEventHandler();
	wifiShowErrorDialog(IDParam(0x27E1BF18u), 0, new ErrorDialogHandler(this), NULL);
}

void WifiStartSavePageHandler::OnConnectTimerCb(SceInt32, ui::Handler *, ui::Event *, void *userData)
{
	((WifiStartSavePageHandler *)userData)->OnConnectTimeout();
}

void WifiStartSavePageHandler::onPageClose(const char *pageId)
{
	if (wifiIsFromSubPage()) {
		char buf[64];
		sce_paf_snprintf(buf, sizeof(buf), "%s", wifiGetPageName(WIFI_PAGE_START_SAVE));
		if (sce_paf_strncmp(pageId, buf, sce_paf_strlen(buf)) == 0) {
			WifiNetCtl::GetInstance()->SetPowerSaveMode(-1);
		}
	}
}

SceInt32 WifiStartSavePageHandler::onCheckVisible(const char *elementId, bool *visible)
{
	if (sce_paf_strcmp(elementId, "id_btn_usbether") != 0) {
		*visible = true;
		return 0;
	}
	if (!wifiIsDolce() && isDebugIduMode()) {
		*visible = true;
		return 0;
	}
#if FW_TYPE_TOOL
	*visible = !wifiIsNotDevelopmentMode();
#else
	*visible = false;
#endif
	return 0;
}

SceInt32 WifiStartSavePageHandler::onElementCreated(const char *elementId, void *)
{
	if (sce_paf_strcmp(elementId, "page_wifi_wps_pin") == 0 && wifiGetWifiFlag() == 0) {
		UIManager::disableElement(elementId);
	}
	return 0;
}

void WifiStartSavePageHandler::ShowMaxApErrorDialog(void)
{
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
}

SceInt32 WifiStartSavePageHandler::onElementSelect(const char *elementId, const char *, void *)
{
	if (sce_paf_strcmp(elementId, "id_btn_usbether") != 0)
		return 0;

	if (wifiIsFromSubPage()) {
		m_mode = 1;
		m_dialogId = wifiShowOkCancelDialog(IDParam(0x632B6733u), OnProgressDialogCancelCb, true, this);
		SceCommonGuiDialog_B1BA8D9E(m_dialogId, OnProgressDialogOpenCb, this);
		return (SceInt32)0x8010084C;
	}

	SceInt32 ret = SaveUsbEthToRegistry();
	if (ret == 0) {
		wifiBackToMainPage();
		return 0;
	}
	if (ret == (SceInt32)0x80102305) {
		ShowMaxApErrorDialog();
		return (SceInt32)0x8010084C;
	}
	return ret;
}

void WifiStartSavePageHandler::onInit(void)
{
	SceInt32 cfg = WifiNetCtl::GetInstance()->GetWlanConfig();
	wifiSetFlightModeFlag((cfg & 2) ? 1 : 0);
	wifiSetWifiFlag((cfg & 1) ? 1 : 0);
}

void WifiStartSavePageHandler::OnInetEvent(SceInt32 eventType, SceInt32)
{
	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	SceInt32 errCode = 0;

	if (eventType == 3) {
		if (m_disconnectOnClose) {
			m_disconnectOnClose = false;
			ctl->ClearInetHandler();
			ctl->ClearEventHandler();
			ctl->SetPowerSaveMode(-1);
			UIManager::closeAllPages();
		} else if (m_mode == 1) {
			SceInt32 ret = ConnectUsbEthTemp();
			if (ret != 0) {
				ctl->ClearInetHandler();
				ctl->ClearEventHandler();
				wifiShowErrorDialog(IDParam(0xC51AA4A4u), ret, new ErrorDialogHandler(this), NULL);
			}
		}
		return;
	}

	if (eventType != 2)
		return;

	StopConnectTimer();
	ctl->ClearInetHandler();
	ctl->ClearEventHandler();
	ctl->GetResult(2, &errCode);

	if (errCode >= 0) {
		SceInt32 saveErr = SaveUsbEthToRegistry();
		if (saveErr == 0) {
			wifiCloseDialog(m_dialogId);
			ctl->SetPowerSaveMode(0);
			UIManager::closeAllPages();
		} else if (saveErr == (SceInt32)0x80102305) {
			ShowMaxApErrorDialog();
		} else {
			wifiShowErrorDialog(IDParam(0xC51AA4A4u), errCode, new ErrorDialogHandler(this), NULL);
		}
	} else {
		if (errCode == (SceInt32)0x8041210E) {
			ctl->ClearInetHandler();
			ctl->ClearEventHandler();
			wifiCloseDialog(m_dialogId);
			ctl->SetPowerSaveMode((SceInt32)0x8041210E);
			UIManager::closeAllPages();
		} else {
			wifiShowErrorDialog(IDParam(0xC51AA4A4u), errCode, new ErrorDialogHandler(this), NULL);
		}
	}
}

void WifiStartSavePageHandler::OnAdhocEvent(SceInt32 eventType, SceInt32)
{
	if (eventType != 3 || m_mode != 1)
		return;

	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	SceInt32 ret = ConnectUsbEthTemp();
	if (ret != 0) {
		ctl->ClearInetHandler();
		ctl->ClearEventHandler();
		wifiShowErrorDialog(IDParam(0xC51AA4A4u), ret, new ErrorDialogHandler(this), NULL);
	}
}

void WifiStartSavePageHandler::OnProgressDialogOpen(void)
{
	RegisterNetCtlHandlers();
	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	if (ctl->IsAnyConnectedOrConnecting()) {
		SceInt32 ret = ctl->DisconnectActive();
		if (ret != 0)
			wifiShowErrorDialog(IDParam(0xC51AA4A4u), ret, new ErrorDialogHandler(this), NULL);
	} else if (m_mode == 1) {
		SceInt32 ret = ConnectUsbEthTemp();
		if (ret != 0) {
			ctl->ClearInetHandler();
			ctl->ClearEventHandler();
			wifiShowErrorDialog(IDParam(0xC51AA4A4u), ret, new ErrorDialogHandler(this), NULL);
		} else {
			StartConnectTimer();
		}
	} else {
		StartConnectTimer();
	}
}

SceInt32 WifiStartSavePageHandler::OnProgressDialogOpenCb(SceInt32, void *userData)
{
	((WifiStartSavePageHandler *)userData)->OnProgressDialogOpen();
	return 0;
}

void WifiStartSavePageHandler::OnProgressDialogCancel(void)
{
	StopConnectTimer();
	SceInt32 ret = WifiNetCtl::GetInstance()->InetDisconnect();
	if (ret != 0)
		wifiShowErrorDialog(IDParam(0xC51AA4A4u), ret, new ErrorDialogHandler(this), NULL);
}

void WifiStartSavePageHandler::OnProgressDialogCancelCb(SceInt32, SceInt32, void *userData)
{
	((WifiStartSavePageHandler *)userData)->OnProgressDialogCancel();
}

void WifiStartSavePageHandler::OnErrorDialogClose(SceInt32 dialogId)
{
	wifiCloseDialog(dialogId);
	if (!wifiIsFromSubPage()) {
		wifiBackToMainPage();
		return;
	}
	if (m_disconnectOnClose) {
		RegisterNetCtlHandlers();
		WifiNetCtl::GetInstance()->InetDisconnect();
	} else {
		WifiNetCtl::GetInstance()->SetPowerSaveMode(-1);
		UIManager::closeAllPages();
	}
}

} /* namespace */

WifiPageHandlerBase *wifiCreateStartSavePageHandler(void)
{
	return new WifiStartSavePageHandler();
}
