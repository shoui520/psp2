/*
 * SceSettings wifi_settings_plugin — Rakuraku WLAN Start controller (0x8114b8b0..0x8114f1b0 CEX).
 */
#include "wifi_settings_internal.h"
#include <common/string_util.h>
#include <framework.h>
#include <widget/w_box.h>

extern "C" {
int32_t ScePafMisc_C51EF81D(void);
}

using namespace paf;

static const char *const kOkButtonId = "_ok";
static const char *const kCancelButtonId = "_cancel";

struct WifiRakurakuResult {
	SceInt32 security;            /* +0x00 */
	char ssid[33];                /* +0x04 */
	char key[65];                 /* +0x25 */
	char alignPad[2];             /* +0x66 */
};

class WifiRakurakuController {
public:
	WifiRakurakuController() : m_page(NULL), m_busy(NULL) {}
	~WifiRakurakuController() { m_busy = NULL; }

	SceInt32 Start(void (*onFinish)(SceInt32, void *), void *userData);
	void OnButtonClick(SceInt32 type, ui::Handler *self, ui::Event *ev);
	void OnConnectRetryTimeout(void);
	void OnConnectTotalTimeout(void);
	void OnConnectDialogOpen(void);
	void OnConnectDialogCancel(SceInt32 dialogId);
	void OnInetEvent(SceInt32 eventType, SceInt32 arg);
	void OnAdhocEvent(SceInt32 eventType, SceInt32 arg);
	void OnErrorDialogClose(SceInt32 dialogId);

private:
	class SequencerJob : public job::JobItem {
	public:
		explicit SequencerJob(WifiRakurakuController *owner)
			: job::JobItem("PageRakurakuSequencerJob", NULL)
			, m_owner(owner)
			, m_active(true)
			, m_owner2(owner)
		{
		}
		virtual ~SequencerJob() {}
		virtual void Cancel(void)
		{
			m_active = false;
			job::JobItem::Cancel();
		}
		virtual SceInt32 Run(void) { return wifiRakurakuLibCancel(); }
		virtual void Finish(SceInt32) {}
	private:
		WifiRakurakuController *m_owner;
		bool m_active;
		WifiRakurakuController *m_owner2;
	};

	class ErrorDialogHandler : public CommonGuiDialogHandler {
	public:
		explicit ErrorDialogHandler(WifiRakurakuController *owner) : m_owner(owner) {}
		virtual ~ErrorDialogHandler() {}
		virtual void operator()(SceInt32 dialogId, SceInt32)
		{
			m_owner->OnErrorDialogClose(dialogId);
		}
	private:
		WifiRakurakuController *m_owner;
	};

	class NetCtlEventAdapter : public WifiNetCtlEventHandler {
	public:
		typedef void (WifiRakurakuController::*Method)(SceInt32, SceInt32);
		NetCtlEventAdapter(WifiRakurakuController *owner, Method method)
			: m_owner(owner), m_method(method) {}
		virtual ~NetCtlEventAdapter() {}
		virtual void OnEvent(SceInt32 eventType, SceInt32 arg)
		{
			(m_owner->*m_method)(eventType, arg);
		}
	private:
		WifiRakurakuController *m_owner;
		Method m_method;
	};

	void CloseCurrentPage(void);
	void RegisterNetCtlHandlers(void);
	SceInt32 OpenWaitDisconnectingPage(void);
	SceInt32 OpenPreparingPage(void);
	void EnqueueCancelJob(void);
	SceInt32 OpenSearching1Page(void);
	SceInt32 OpenSearching2Page(void);
	SceInt32 OpenConfirmingPage(void);
	SceInt32 OpenRegisteringPage(void);
	SceInt32 OpenFinishedPage(void);
	SceInt32 OpenCancelingPage(void);
	SceInt32 SaveApToRegistry(SceInt32 isOverwrite, SceInt32 slotIdx, const char *regPath);
	SceInt32 ValidateUtf8String(const char *str, SceInt32 mode);
	SceInt32 FetchResult(void);
	void KillTimerById(SceInt32 timerLow);
	SceInt32 ConnectSavedAp(void);
	inline void __attribute__((always_inline)) ShowMaxApErrorDialog(void);

	static void OnMainThreadTickCb(void *userData);
	static void OnButtonClickCb(SceInt32 type, ui::Handler *self, ui::Event *ev, void *userData);
	static void OnConnectRetryTimerCb(SceInt32 type, ui::Handler *self, ui::Event *ev, void *userData);
	static void OnConnectTotalTimerCb(SceInt32 type, ui::Handler *self, ui::Event *ev, void *userData);
	static void OnRetryDelayTimerCb(SceInt32 type, ui::Handler *self, ui::Event *ev, void *userData);
	static SceInt32 OnConnectDialogOpenCb(SceInt32 dialogId, void *userData);
	static void OnConnectDialogCancelCb(SceInt32 dialogId, SceInt32 button, void *userData);

	SettingsDialogPage *m_page;           /* +0x00 */
	WifiRakurakuResult m_result;          /* +0x04 (0x68B) */
	SceInt32 m_phase;                     /* +0x6c */
	void (*m_onFinish)(SceInt32, void *); /* +0x70 */
	void *m_userData;                     /* +0x74 */
	bool m_canceledConnect;               /* +0x78 */
	bool m_retrying;                      /* +0x79 */
	bool m_started;                       /* +0x7a */
	bool m_waitingCancelDisc;             /* +0x7b */
	SceInt32 m_timerId;                   /* +0x7c */
	SceInt32 m_dialogId;                  /* +0x80 */
	SceInt32 m_savedConfIndex;            /* +0x84 */
	ui::Widget *m_timerWidget;            /* +0x88 */
	ui::BusyIndicator *m_busy;            /* +0x8c */
	SceInt32 m_lastError;                 /* +0x90 */
};

void WifiRakurakuController::CloseCurrentPage(void)
{
	if (m_page != NULL) {
		if (m_timerWidget != NULL)
			m_timerWidget = NULL;
		m_page->close(-1);
		m_page = NULL;
	}
}

void WifiRakurakuController::RegisterNetCtlHandlers(void)
{
	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	ctl->SetEventHandler(new NetCtlEventAdapter(this, &WifiRakurakuController::OnAdhocEvent));
	ctl->SetInetHandler(new NetCtlEventAdapter(this, &WifiRakurakuController::OnInetEvent));
}

SceInt32 WifiRakurakuController::OpenWaitDisconnectingPage(void)
{
	UIManager::setFooterButtonStatus(0, kOkButtonId);
	UIManager::setFooterButtonStatus(0, kCancelButtonId);

	SettingsDialogOpenParam param;
	param.pageName = "page_wait_disconnecting";
	param.title = wifiGetString(IDParam(0x1B44C32Bu));
	param.targetPlugin = wifiGetPlugin();
	param.animFlags = 0;

	SettingsDialogPage *page = new SettingsDialogPage();
	page->open(&param);

	wstring waitMsg(wifiGetString(IDParam(0x632B6733u)));
	ui::Text *t = page->addText(NULL, waitMsg, page->getContainerBox());
	if (t != NULL) {
		m_busy = wifiAttachBusyIndicator(t);
		if (m_busy != NULL)
			wifiStartBusyIndicator(m_busy);
	}
	m_page = page;
	m_phase = 1;
	return 0;
}

SceInt32 WifiRakurakuController::Start(void (*onFinish)(SceInt32, void *), void *userData)
{
	m_page = NULL;
	sce_paf_memset(&m_result, 0, sizeof(m_result));
	m_userData = NULL;
	m_lastError = 0;
	m_timerId = -1;
	m_dialogId = -1;
	m_savedConfIndex = 0;
	m_canceledConnect = false;
	m_retrying = false;
	m_started = false;
	m_waitingCancelDisc = false;
	m_timerWidget = NULL;
	m_busy = NULL;
	m_phase = 0;
	m_onFinish = onFinish;
	if (userData != NULL)
		m_userData = userData;

	RegisterNetCtlHandlers();
	OpenWaitDisconnectingPage();
	return 0;
}

SceInt32 WifiRakurakuController::OpenPreparingPage(void)
{
	UIManager::setFooterButtonStatus(0, kOkButtonId);
	UIManager::setFooterButtonStatus(1, kCancelButtonId);

	SettingsDialogButtonParam btn;
	btn.label = Framework::Instance()->GetCommonString(IDParam(0xADCD9ADFu));
	btn.callback = OnButtonClickCb;

	SettingsDialogOpenParam param;
	param.pageName = "page_rakuraku_preparing";
	param.title = wifiGetString(IDParam(0x1B44C32Bu));
	param.targetPlugin = wifiGetPlugin();
	param.animFlags = 9;

	SettingsDialogPage *page = new SettingsDialogPage();
	page->open(&param);
	page->setupButton(btn, kCancelButtonId, wifiGetCurrentPage(), this);

	wstring waitMsg(wifiGetString(IDParam(0x632B6733u)));
	ui::Text *t = page->addText(NULL, waitMsg, page->getContainerBox());
	if (t != NULL) {
		m_busy = wifiAttachBusyIndicator(t);
		if (m_busy != NULL)
			wifiStartBusyIndicator(m_busy);
	}
	CloseCurrentPage();
	m_page = page;
	return 0;
}

void WifiRakurakuController::EnqueueCancelJob(void)
{
	SequencerJob *job = new SequencerJob(this);
	common::SharedPtr<job::JobItem> sp(job);
	WifiJobQueueMgr::GetInstance()->GetQueue(1)->Enqueue(sp);
}

SceInt32 WifiRakurakuController::OpenSearching1Page(void)
{
	UIManager::setFooterButtonStatus(0, kOkButtonId);
	UIManager::setFooterButtonStatus(1, kCancelButtonId);

	SettingsDialogButtonParam btn;
	btn.label = Framework::Instance()->GetCommonString(IDParam(0xADCD9ADFu));
	btn.callback = OnButtonClickCb;

	SettingsDialogOpenParam param;
	param.pageName = "page_rakuraku_searching1";
	param.title = wifiGetString(IDParam(0x1B44C32Bu));
	param.targetPlugin = wifiGetPlugin();
	param.animFlags = 9;

	SettingsDialogPage *page = new SettingsDialogPage();
	page->open(&param);
	page->setupButton(btn, kCancelButtonId, wifiGetCurrentPage(), this);

	wstring msg(wifiGetString(IDParam(0x8EB2ABD7u)));
	page->addText(NULL, msg, page->getContainerBox());
	if (ScePafMisc_C51EF81D() & 1) {
		ui::Box *box = page->getContainerBox();
		math::v4 pos = box->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_y(pos.extract_y() - 25.0f);
		box->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	}
	m_page = page;
	m_phase = 2;
	return 0;
}

SceInt32 WifiRakurakuController::OpenSearching2Page(void)
{
	UIManager::setFooterButtonStatus(0, kOkButtonId);
	UIManager::setFooterButtonStatus(1, kCancelButtonId);

	SettingsDialogButtonParam btn;
	btn.label = Framework::Instance()->GetCommonString(IDParam(0xADCD9ADFu));
	btn.callback = OnButtonClickCb;

	SettingsDialogOpenParam param;
	param.pageName = "page_rakuraku_searching2";
	param.title = wifiGetString(IDParam(0x1B44C32Bu));
	param.targetPlugin = wifiGetPlugin();
	param.animFlags = 9;

	SettingsDialogPage *page = new SettingsDialogPage();
	page->open(&param);
	page->setupButton(btn, kCancelButtonId, wifiGetCurrentPage(), this);

	wstring msg(wifiGetString(IDParam(0xEA9809F3u)));
	ui::Text *t = page->addText(NULL, msg, page->getContainerBox());
	if (ScePafMisc_C51EF81D() & 1) {
		ui::Box *box = page->getContainerBox();
		math::v4 pos = box->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_y(pos.extract_y() - 25.0f);
		box->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	}
	if (t != NULL) {
		m_busy = wifiAttachBusyIndicator(t);
		if (m_busy != NULL)
			wifiStartBusyIndicator(m_busy);
	}
	m_page = page;
	m_phase = 4;
	return 0;
}

SceInt32 WifiRakurakuController::OpenConfirmingPage(void)
{
	UIManager::setFooterButtonStatus(0, kOkButtonId);
	UIManager::setFooterButtonStatus(1, kCancelButtonId);

	SettingsDialogButtonParam btn;
	btn.label = Framework::Instance()->GetCommonString(IDParam(0xADCD9ADFu));
	btn.callback = OnButtonClickCb;

	SettingsDialogOpenParam param;
	param.pageName = "page_rakuraku_confirming";
	param.title = wifiGetString(IDParam(0x1B44C32Bu));
	param.targetPlugin = wifiGetPlugin();
	param.animFlags = 9;

	SettingsDialogPage *page = new SettingsDialogPage();
	page->open(&param);
	page->setupButton(btn, kCancelButtonId, wifiGetCurrentPage(), this);

	wstring waitMsg(wifiGetString(IDParam(0x632B6733u)));
	ui::Text *t = page->addText(NULL, waitMsg, page->getContainerBox());
	if (t != NULL) {
		m_busy = wifiAttachBusyIndicator(t);
		if (m_busy != NULL)
			wifiStartBusyIndicator(m_busy);
	}
	m_page = page;
	m_phase = 3;
	return 0;
}

SceInt32 WifiRakurakuController::OpenRegisteringPage(void)
{
	UIManager::setFooterButtonStatus(0, kOkButtonId);
	UIManager::setFooterButtonStatus(1, kCancelButtonId);

	SettingsDialogButtonParam btn;
	btn.label = Framework::Instance()->GetCommonString(IDParam(0xADCD9ADFu));
	btn.callback = OnButtonClickCb;

	SettingsDialogOpenParam param;
	param.pageName = "page_rakuraku_registering";
	param.title = wifiGetString(IDParam(0x1B44C32Bu));
	param.targetPlugin = wifiGetPlugin();
	param.animFlags = 9;

	SettingsDialogPage *page = new SettingsDialogPage();
	page->open(&param);
	page->setupButton(btn, kCancelButtonId, wifiGetCurrentPage(), this);

	wstring waitMsg(wifiGetString(IDParam(0x632B6733u)));
	ui::Text *t = page->addText(NULL, waitMsg, page->getContainerBox());
	if (t != NULL) {
		m_busy = wifiAttachBusyIndicator(t);
		if (m_busy != NULL)
			wifiStartBusyIndicator(m_busy);
	}
	m_page = page;
	m_phase = 5;
	return 0;
}

SceInt32 WifiRakurakuController::OpenFinishedPage(void)
{
	UIManager::setFooterButtonStatus(1, kOkButtonId);
	UIManager::setFooterButtonStatus(0, kCancelButtonId);

	SettingsDialogButtonParam btn;
	btn.label = Framework::Instance()->GetCommonString(IDParam(0x805BECA6u));
	btn.callback = OnButtonClickCb;

	SettingsDialogOpenParam param;
	param.pageName = "page_finished";
	param.title = wifiGetString(IDParam(0x1B44C32Bu));
	param.targetPlugin = wifiGetPlugin();
	param.animFlags = 9;

	SettingsDialogPage *page = new SettingsDialogPage();
	page->open(&param);
	page->setupButton(btn, kOkButtonId, wifiGetCurrentPage(), this);

	wstring doneMsg(wifiGetString(IDParam(0xA1A3E3D7u)));
	page->addText(NULL, doneMsg, NULL);

	Plugin *plugin = wifiGetPlugin();
	ui::Box *container = page->getContainerBox();
	ui::Widget *rowW = plugin->CreateWidget(container, ui::Box::TypeName(), IDParam(""), IDParam(0x7374487Au));
	if (rowW == NULL)
		return WIFI_ERR_NO_MEMORY;
	ui::Box *row = rowW->IsInherit(ui::Box::TypeName()) ? (ui::Box *)rowW : NULL;

	ui::Widget *lblW = plugin->CreateWidget(row, ui::Text::TypeName(), IDParam(""), IDParam(0x86903C43u));
	if (lblW == NULL)
		return WIFI_ERR_NO_MEMORY;
	ui::Text *lbl = lblW->IsInherit(ui::Text::TypeName()) ? (ui::Text *)lblW : NULL;
	lbl->SetString(wstring(wifiGetString(IDParam(0x6CB9864Eu))));
	lbl->SetAdjust(2, 2, 0);

	ui::Widget *valW = plugin->CreateWidget(row, ui::Text::TypeName(), IDParam(""), IDParam(0x86903C43u));
	if (valW == NULL)
		return WIFI_ERR_NO_MEMORY;
	ui::Text *val = valW->IsInherit(ui::Text::TypeName()) ? (ui::Text *)valW : NULL;
	val->SetAdjust(2, 2, 0);
	WifiEncodedStr ssidStr(m_result.ssid);
	val->SetString(ssidStr.GetWString());

	row->SetLayoutType((ui::Box::LayoutType)2);
	m_timerWidget = new ui::Widget(container, NULL);
	m_phase = 6;
	m_page = page;
	return 0;
}

SceInt32 WifiRakurakuController::OpenCancelingPage(void)
{
	UIManager::setFooterButtonStatus(0, kOkButtonId);
	UIManager::setFooterButtonStatus(0, kCancelButtonId);

	SettingsDialogOpenParam param;
	param.pageName = "page_canceling";
	param.title = wifiGetString(IDParam(0x1B44C32Bu));
	param.targetPlugin = wifiGetPlugin();
	param.animFlags = 9;

	SettingsDialogPage *page = new SettingsDialogPage();
	page->open(&param);

	wstring cancelMsg(wifiGetString(IDParam(0x82AB838Fu)));
	ui::Text *t = page->addText(NULL, cancelMsg, page->getContainerBox());
	if (t != NULL) {
		m_busy = wifiAttachBusyIndicator(t);
		if (m_busy != NULL)
			wifiStartBusyIndicator(m_busy);
	}
	m_page = page;
	m_phase = 7;
	return 0;
}

SceInt32 WifiRakurakuController::SaveApToRegistry(SceInt32 isOverwrite, SceInt32 slotIdx, const char *regPath)
{
	WifiApInfo apInfo;
	WifiNetRegConfig netCfg;
	sce_paf_memset(&apInfo, 0, sizeof(apInfo));
	sce_paf_memset(&netCfg, 0, sizeof(netCfg));

	apInfo.regPath = regPath;
	apInfo.confIndex = slotIdx + 1;
	netCfg.configId = slotIdx + 1;

	SceInt32 ret = wifiRegDeleteDir(regPath);
	if (ret != 0)
		return ret;
	ret = wifiRegSetSsid(regPath, "/WIFI/ssid", m_result.ssid);
	if (ret != 0)
		return ret;

	SceSize ssidLen = sce_paf_strlen(m_result.ssid);
	sce_paf_memcpy(apInfo.ssid, m_result.ssid, ssidLen);
	sce_paf_memcpy(netCfg.ssid, m_result.ssid, ssidLen);

	char confName[65];
	sce_paf_memset(confName, 0, sizeof(confName));
	sce_paf_memcpy(confName, apInfo.ssid, sce_paf_strlen(apInfo.ssid));
	ret = wifiRegSetStr(regPath, "/COMMON/conf_name", confName);
	if (ret != 0)
		return ret;

	sce_paf_memcpy(apInfo.confName, confName, 65);
	sce_paf_memcpy(netCfg.confName, confName, 65);

	ret = wifiRegSetInt(regPath, "/WIFI/wifi_security", m_result.security);
	if (ret != 0)
		return ret;

	apInfo.security = m_result.security;
	netCfg.wifiSecurity = m_result.security;
	if (m_result.security == 2) {
		ret = wifiRegSetStr(regPath, "/WIFI/wpa_key", m_result.key);
		sce_paf_memcpy(netCfg.wpaKey, m_result.key, 65);
	} else if (m_result.security == 1) {
		ret = wifiRegSetStr(regPath, "/WIFI/wep_key", m_result.key);
		sce_paf_memcpy(netCfg.wepKey, m_result.key, 27);
	}
	if (ret != 0)
		return ret;

	sce_paf_memcpy(apInfo.key, m_result.key, sce_paf_strlen(m_result.key));
	netCfg.confFlag = 1;
	netCfg.device = 0;
	netCfg.enableAutoConnect = 1;
	netCfg.mtu = 0;
	netCfg.ipConfig = 0;
	netCfg.dnsFlag = 0;
	netCfg.httpProxyFlag = 0;

	ret = wifiRegSetInt(regPath, "/COMMON/conf_flag", 1);
	if (ret == 0) {
		ret = wifiNetCtlNotifyConfigChanged((SceInt32)&netCfg, 1);
		if (ret == 0 && isOverwrite == 0) {
			SceInt32 added = wifiAddSavedAp(&apInfo);
			if (added > 0)
				wifiSelectSavedApByIndex(added - 1);
		}
	}
	return ret;
}

SceInt32 WifiRakurakuController::ValidateUtf8String(const char *str, SceInt32 mode)
{
	string utf8(str != NULL ? str : "");
	wstring utf16;
	common::Utf8ToUtf16(utf8, &utf16);
	if (utf16.empty())
		return 0;
	if (mode == 0)
		return wifiValidateText(utf16, 5) ? 1 : 0;
	if (mode == 1)
		return wifiIsValidWepKey(utf16);
	if (mode == 2)
		return wifiIsValidWpaKey(utf16);
	return 0;
}

SceInt32 WifiRakurakuController::FetchResult(void)
{
	SceInt32 ret = wifiRakurakuLibGetResult(&m_result);
	if (ret >= 0) {
		switch (m_result.security) {
		case 0:
		case 7:
			m_result.security = 0;
			break;
		case 1:
			m_result.security = 1;
			break;
		case 2:
		case 3:
		case 4:
		case 5:
		case 6:
			m_result.security = 2;
			break;
		default:
			ret = (SceInt32)0x80102307;
			break;
		}
	}
	return ret;
}

void WifiRakurakuController::ShowMaxApErrorDialog(void)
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

void WifiRakurakuController::OnMainThreadTickCb(void *userData)
{
	WifiRakurakuController *self = (WifiRakurakuController *)userData;
	SceInt32 status = 0;
	SceInt32 errCode = 0;
	SceInt32 ret = wifiRakurakuLibGetStatus(&status, &errCode);
	if (ret < 0) {
		common::MainThreadCallList::Unregister(OnMainThreadTickCb, self);
		self->EnqueueCancelJob();
		self->m_lastError = ret;
		wifiShowErrorDialog(IDParam(0xC51AA4A4u), ret, new ErrorDialogHandler(self), NULL);
		return;
	}

	switch (status) {
	case 1:
		if (self->m_phase != 2 && self->m_phase != 7) {
			self->CloseCurrentPage();
			self->OpenSearching1Page();
		}
		break;
	case 2:
		if (self->m_phase != 3 && self->m_phase != 7) {
			self->CloseCurrentPage();
			self->OpenConfirmingPage();
		}
		break;
	case 3:
		if (self->m_phase != 4 && self->m_phase != 7) {
			self->CloseCurrentPage();
			self->OpenSearching2Page();
		}
		break;
	case 4:
		if (self->m_phase != 5 && self->m_phase != 7) {
			self->CloseCurrentPage();
			self->OpenRegisteringPage();
		}
		break;
	case 5:
		if (self->m_phase == 6)
			break;
		common::MainThreadCallList::Unregister(OnMainThreadTickCb, self);
		if (self->m_phase == 7) {
			self->CloseCurrentPage();
			if (self->m_onFinish != NULL)
				self->m_onFinish((SceInt32)0x80102316, self->m_userData);
			return;
		}
		self->EnqueueCancelJob();
		ret = self->FetchResult();
		if (ret < 0) {
			self->m_lastError = ret;
			wifiShowErrorDialog(IDParam(0xC51AA4A4u), ret, new ErrorDialogHandler(self), NULL);
			break;
		}
		{
			SceInt32 dup = wifiCheckSavedApDuplicate(self->m_result.ssid, self->m_result.security, self->m_result.key);
			if (dup == 0) {
				bool ok = (self->ValidateUtf8String(self->m_result.ssid, 0) != 0);
				if (ok && self->m_result.security == 1)
					ok = (self->ValidateUtf8String(self->m_result.key, 1) != 0);
				else if (ok && self->m_result.security == 2)
					ok = (self->ValidateUtf8String(self->m_result.key, 2) != 0);
				if (!ok) {
					self->m_lastError = -1;
					wifiShowErrorDialog(IDParam(0x55BE9BF7u), 0, new ErrorDialogHandler(self), NULL);
					break;
				}
				SceInt32 slotIdx = wifiFindFreeSerialNo();
				SceInt32 saveErr = (slotIdx < 0) ? (SceInt32)0x80102305 :
					self->SaveApToRegistry(0, slotIdx, wifiGetNetRegPath((SceUInt32)slotIdx));
				if (saveErr == 0) {
					self->m_savedConfIndex = slotIdx + 1;
					self->CloseCurrentPage();
					self->OpenFinishedPage();
				} else {
					self->m_lastError = saveErr;
					if (saveErr == (SceInt32)0x80102305)
						self->ShowMaxApErrorDialog();
					else
						wifiShowErrorDialog(IDParam(0xC51AA4A4u), saveErr, new ErrorDialogHandler(self), NULL);
				}
			} else if (dup == 1) {
				self->m_lastError = -1;
				wifiShowErrorDialog(IDParam(0x97D0D495u), 0, new ErrorDialogHandler(self), NULL);
			} else if (dup == 2) {
				WifiApInfo *existing = wifiFindSavedApBySsid(self->m_result.ssid);
				SceInt32 saveErr = (existing == NULL) ? -1 :
					self->SaveApToRegistry(1, existing->confIndex - 1, existing->regPath);
				if (saveErr == 0) {
					self->m_savedConfIndex = existing->confIndex;
					self->CloseCurrentPage();
					self->OpenFinishedPage();
				} else {
					self->m_lastError = saveErr;
					wifiShowErrorDialog(IDParam(0xC51AA4A4u), saveErr, new ErrorDialogHandler(self), NULL);
				}
			}
		}
		break;
	case 6:
		common::MainThreadCallList::Unregister(OnMainThreadTickCb, self);
		self->m_lastError = errCode;
		if (errCode == (SceInt32)0x80412608) {
			if (self->m_phase == 7) {
				self->CloseCurrentPage();
				if (self->m_onFinish != NULL)
					self->m_onFinish(errCode, self->m_userData);
			}
		} else {
			SceUInt32 msgHash = 0xC51AA4A4u;
			SceInt32 showErr = errCode;
			if (errCode == (SceInt32)0x80412603) {
				msgHash = 0x55BE9BF7u;
				showErr = 0;
			} else if (errCode == (SceInt32)0x80412604) {
				msgHash = 0x4D177A59u;
				showErr = 0;
			} else if (errCode == (SceInt32)0x80412607) {
				msgHash = 0x875DCDE1u;
				showErr = 0;
			}
			self->EnqueueCancelJob();
			wifiShowErrorDialog(IDParam(msgHash), showErr, new ErrorDialogHandler(self), NULL);
		}
		break;
	default:
		break;
	}
}

void WifiRakurakuController::OnButtonClick(SceInt32, ui::Handler *self, ui::Event *)
{
	ui::Button *btn = (self != NULL && ((ui::Widget *)self)->IsInherit(ui::Button::TypeName())) ? (ui::Button *)self : NULL;
	if (btn != NULL && sce_paf_strcmp(btn->m_name.GetID().c_str(), kCancelButtonId) == 0) {
		CloseCurrentPage();
		EnqueueCancelJob();
		OpenCancelingPage();
	} else {
		m_dialogId = wifiShowOkCancelDialog(IDParam(0x632B6733u), OnConnectDialogCancelCb, true, this);
		SceCommonGuiDialog_B1BA8D9E(m_dialogId, OnConnectDialogOpenCb, this);
	}
}

void WifiRakurakuController::OnButtonClickCb(SceInt32 type, ui::Handler *self, ui::Event *ev, void *userData)
{
	((WifiRakurakuController *)userData)->OnButtonClick(type, self, ev);
}

void WifiRakurakuController::KillTimerById(SceInt32 timerLow)
{
	if (m_timerWidget != NULL) {
		SceInt32 timerId = (0x0100 << 16) | (timerLow & 0xFFFF);
		if (m_timerWidget->m_map_t_listener.find(timerId) != m_timerWidget->m_map_t_listener.end())
			m_timerWidget->KillTimer(timerId);
	}
}

void WifiRakurakuController::OnConnectRetryTimeout(void)
{
	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	SceInt32 ret = ctl->InetDisconnect();
	if (ret >= 0) {
		m_retrying = true;
	} else {
		m_lastError = ret;
		ctl->ClearInetHandler();
		ctl->ClearEventHandler();
		wifiShowErrorDialog(IDParam(0xC51AA4A4u), ret, new ErrorDialogHandler(this), NULL);
	}
}

void WifiRakurakuController::OnConnectRetryTimerCb(SceInt32, ui::Handler *, ui::Event *, void *userData)
{
	((WifiRakurakuController *)userData)->OnConnectRetryTimeout();
}

void WifiRakurakuController::OnConnectTotalTimeout(void)
{
	if (m_dialogId >= 0) {
		wifiCloseDialog(m_dialogId);
		m_dialogId = -1;
	}
	if (!wifiIsFromSubPage())
		WifiNetCtl::GetInstance()->InetDisconnect();
	m_retrying = false;
	KillTimerById(16);
	WifiNetCtl::GetInstance()->ClearInetHandler();
	WifiNetCtl::GetInstance()->ClearEventHandler();
	wifiShowErrorDialog(IDParam(0x27E1BF18u), 0, new ErrorDialogHandler(this), NULL);
}

void WifiRakurakuController::OnConnectTotalTimerCb(SceInt32, ui::Handler *, ui::Event *, void *userData)
{
	((WifiRakurakuController *)userData)->OnConnectTotalTimeout();
}

SceInt32 WifiRakurakuController::ConnectSavedAp(void)
{
	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	SceInt32 ret = ctl->ConnectByIndex(m_savedConfIndex);
	if (ret == 0) {
		ctl->m_flags |= 1;
		KillTimerById(16);
		if (m_timerWidget != NULL) {
			m_timerWidget->SetTimerListener(0x01000010, 15000.0f, new ui::EventCBListener(OnConnectRetryTimerCb, this));
			m_timerId = 16;
		}
		m_lastError = 0;
	} else {
		m_lastError = ret;
	}
	return ret;
}

void WifiRakurakuController::OnRetryDelayTimerCb(SceInt32, ui::Handler *, ui::Event *, void *userData)
{
	((WifiRakurakuController *)userData)->ConnectSavedAp();
}

void WifiRakurakuController::OnConnectDialogOpen(void)
{
	RegisterNetCtlHandlers();
	if (m_timerWidget != NULL) {
		m_timerWidget->SetTimerListener(0x01000100, 60000.0f, new ui::EventCBListener(OnConnectTotalTimerCb, this));
		m_timerId = 256;
	}
	ConnectSavedAp();
}

SceInt32 WifiRakurakuController::OnConnectDialogOpenCb(SceInt32, void *userData)
{
	((WifiRakurakuController *)userData)->OnConnectDialogOpen();
	return 0;
}

void WifiRakurakuController::OnConnectDialogCancel(SceInt32 dialogId)
{
	m_canceledConnect = true;
	KillTimerById(256);
	KillTimerById(16);
	KillTimerById(4096);
	SceInt32 ret = WifiNetCtl::GetInstance()->InetDisconnect();
	if (ret != 0) {
		m_lastError = ret;
		wifiShowErrorDialog(IDParam(0xC51AA4A4u), ret, new ErrorDialogHandler(this), NULL);
	} else {
		ui::Widget *btn = SceCommonGuiDialog_8947FC23(dialogId, 12);
		if (btn != NULL && btn->IsInherit(ui::Button::TypeName()))
			((ui::Button *)btn)->Disable(false);
		m_waitingCancelDisc = true;
	}
}

void WifiRakurakuController::OnConnectDialogCancelCb(SceInt32 dialogId, SceInt32, void *userData)
{
	((WifiRakurakuController *)userData)->OnConnectDialogCancel(dialogId);
}

void WifiRakurakuController::OnInetEvent(SceInt32 eventType, SceInt32)
{
	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	SceInt32 errCode = 0;

	if (eventType == 3) {
		if (ctl->IsLinkFlagSet())
			return;
		if (m_waitingCancelDisc) {
			if (m_dialogId >= 0) {
				wifiCloseDialog(m_dialogId);
				m_dialogId = -1;
			}
			CloseCurrentPage();
			if (m_onFinish != NULL)
				m_onFinish(0, m_userData);
		} else if (m_retrying) {
			if (m_timerWidget != NULL) {
				m_timerWidget->SetTimerListener(0x01001000, 3000.0f, new ui::EventCBListener(OnRetryDelayTimerCb, this));
				m_timerId = 4096;
			}
			m_retrying = false;
		} else if (m_started) {
			if (m_dialogId >= 0) {
				wifiCloseDialog(m_dialogId);
				m_dialogId = -1;
			}
			if (m_onFinish != NULL)
				m_onFinish(errCode, m_userData);
		} else {
			m_started = true;
			if (!ctl->m_scanning) {
				ctl->ClearInetHandler();
				ctl->ClearEventHandler();
				common::MainThreadCallList::Register(OnMainThreadTickCb, this);
				SceInt32 ret = wifiRakurakuLibStart(0x4000, 0x100000E0, (void *)sce_paf_malloc, (void *)sce_paf_free);
				if (ret >= 0)
					ret = OpenPreparingPage();
				else
					common::MainThreadCallList::Unregister(OnMainThreadTickCb, this);
				if (ret != 0) {
					m_lastError = ret;
					wifiShowErrorDialog(IDParam(0xC51AA4A4u), ret, new ErrorDialogHandler(this), NULL);
				}
			}
		}
	} else if (eventType == 4) {
		if (m_started) {
			ctl->ClearInetHandler();
			ctl->ClearEventHandler();
			common::MainThreadCallList::Register(OnMainThreadTickCb, this);
			SceInt32 ret = wifiRakurakuLibStart(0x4000, 0x100000E0, (void *)sce_paf_malloc, (void *)sce_paf_free);
			if (ret >= 0)
				ret = OpenPreparingPage();
			else
				common::MainThreadCallList::Unregister(OnMainThreadTickCb, this);
			if (ret != 0) {
				m_lastError = ret;
				wifiShowErrorDialog(IDParam(0xC51AA4A4u), ret, new ErrorDialogHandler(this), NULL);
			}
		}
	} else if (eventType == 2 && m_savedConfIndex != 0) {
		ctl->m_flags &= ~1;
		KillTimerById(16);
		ctl->GetResult(2, &errCode);
		if (errCode >= 0) {
			KillTimerById(256);
			if (m_dialogId >= 0) {
				wifiCloseDialog(m_dialogId);
				m_dialogId = -1;
			}
			CloseCurrentPage();
			if (m_onFinish != NULL)
				m_onFinish(0, m_userData);
		} else if (errCode != (SceInt32)0x8041210E) {
			m_lastError = errCode;
			if (m_timerWidget != NULL) {
				m_timerWidget->SetTimerListener(0x01001000, 3000.0f, new ui::EventCBListener(OnRetryDelayTimerCb, this));
				m_timerId = 4096;
			}
		}
	}
}

void WifiRakurakuController::OnAdhocEvent(SceInt32 eventType, SceInt32)
{
	if (eventType != 3)
		return;
	common::MainThreadCallList::Register(OnMainThreadTickCb, this);
	SceInt32 ret = wifiRakurakuLibStart(0x4000, 0x100000E0, (void *)sce_paf_malloc, (void *)sce_paf_free);
	if (ret >= 0)
		ret = OpenPreparingPage();
	else
		common::MainThreadCallList::Unregister(OnMainThreadTickCb, this);
	if (ret != 0) {
		m_lastError = ret;
		wifiShowErrorDialog(IDParam(0xC51AA4A4u), ret, new ErrorDialogHandler(this), NULL);
	}
}

void WifiRakurakuController::OnErrorDialogClose(SceInt32 dialogId)
{
	wifiCloseDialog(dialogId);
	CloseCurrentPage();
	if (m_onFinish != NULL)
		m_onFinish(m_lastError, m_userData);
}

WifiRakurakuController *wifiRakurakuCreate(void)
{
	return new WifiRakurakuController();
}

void wifiRakurakuStart(WifiRakurakuController *ctrl, void (*onFinish)(SceInt32, void *), void *userData)
{
	if (ctrl != NULL)
		ctrl->Start(onFinish, userData);
}

void wifiRakurakuDestroy(WifiRakurakuController *ctrl)
{
	delete ctrl;
}
