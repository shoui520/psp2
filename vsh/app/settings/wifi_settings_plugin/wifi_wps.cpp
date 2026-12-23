/*
 * SceSettings wifi_settings_plugin — WPS (PBC / PIN) controller (0x8114f1b0..0x81152e02 CEX).
 */
#include "wifi_settings_internal.h"
#include <common/string_util.h>
#include <framework.h>
#include <widget/w_box.h>

using namespace paf;

static const char *const kOkButtonId = "_ok";
static const char *const kCancelButtonId = "_cancel";

struct WifiWpsResultEntry {
	SceInt32 security;            /* +0x00 */
	char ssid[33];                /* +0x04 */
	char key[65];                 /* +0x25 */
	char alignPad[2];             /* +0x66 */
};

struct WifiWpsSavedSlot {
	SceInt32 security;
	SceInt32 configId;
};

class WifiWpsController;
static WifiWpsController *s_wpsInstance = NULL;

class WifiWpsController {
public:
	WifiWpsController();
	~WifiWpsController();

	SceInt32 Start(SceInt32 mode, void (*onFinish)(SceInt32, void *), void *userData);
	SceInt32 RunSequencer(void);
	void OnSequencerFinish(SceInt32 result);
	void OnWpsProgressCallback(SceInt32 state);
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
		explicit SequencerJob(WifiWpsController *owner)
			: job::JobItem("PageWpsSequencerJob", NULL)
			, m_owner(owner)
			, m_active(true)
			, m_owner2(owner)
		{
		}
		virtual ~SequencerJob() {}
		virtual SceInt32 Run(void) { return m_owner->RunSequencer(); }
		virtual void Finish(SceInt32 result)
		{
			if (m_active && m_owner2 != NULL)
				m_owner2->OnSequencerFinish(result);
		}
		virtual void Cancel(void) { wifiWpsLibCancel(); }
	private:
		WifiWpsController *m_owner;
		bool m_active;
		WifiWpsController *m_owner2;
	};

	class ErrorDialogHandler : public CommonGuiDialogHandler {
	public:
		explicit ErrorDialogHandler(WifiWpsController *owner) : m_owner(owner) {}
		virtual ~ErrorDialogHandler() {}
		virtual void operator()(SceInt32 dialogId, SceInt32)
		{
			m_owner->OnErrorDialogClose(dialogId);
		}
	private:
		WifiWpsController *m_owner;
	};

	class NetCtlEventAdapter : public WifiNetCtlEventHandler {
	public:
		typedef void (WifiWpsController::*Method)(SceInt32, SceInt32);
		NetCtlEventAdapter(WifiWpsController *owner, Method method)
			: m_owner(owner), m_method(method) {}
		virtual ~NetCtlEventAdapter() {}
		virtual void OnEvent(SceInt32 eventType, SceInt32 arg)
		{
			(m_owner->*m_method)(eventType, arg);
		}
	private:
		WifiWpsController *m_owner;
		Method m_method;
	};

	const wchar_t *GetTitleText(void);
	void CloseCurrentPage(void);
	void RegisterNetCtlHandlers(void);
	SceInt32 OpenWaitDisconnectingPage(void);
	SceInt32 OpenPinSearchingPage(void);
	SceInt32 OpenPbcSearchingPage(void);
	SceInt32 OpenWaitProgressPage(void);
	SceInt32 OpenFinishedPage(void);
	SceInt32 OpenCancelingPage(void);
	void KillTimerById(SceInt32 timerLow);
	SceInt32 ConnectNextSavedAp(void);
	void SortSavedSlots(void);
	SceInt32 SaveSingleAp(SceInt32 isOverwrite, SceInt32 resIdx, SceInt32 slotIdx, const char *regPath);
	SceInt32 SaveAllAps(void);
	void ResolveSerialNo(void);
	SceInt32 ValidateAllResults(void);
	inline void __attribute__((always_inline)) ShowMaxApErrorDialog(void);

	static void OnWpsLibStatusCb(SceInt32 state);
	static void OnSearchTimeoutCb(SceInt32 type, ui::Handler *self, ui::Event *ev, void *userData);
	static void OnConnectRetryTimerCb(SceInt32 type, ui::Handler *self, ui::Event *ev, void *userData);
	static void OnConnectTotalTimerCb(SceInt32 type, ui::Handler *self, ui::Event *ev, void *userData);
	static void OnRetryDelayTimerCb(SceInt32 type, ui::Handler *self, ui::Event *ev, void *userData);
	static void OnButtonClickCb(SceInt32 type, ui::Handler *self, ui::Event *ev, void *userData);
	static SceInt32 OnConnectDialogOpenCb(SceInt32 dialogId, void *userData);
	static void OnConnectDialogCancelCb(SceInt32 dialogId, SceInt32 button, void *userData);

	SettingsDialogPage *m_page;           /* +0x0000 */
	SceInt32 m_mode;                      /* +0x0004 (1=PBC, 2=PIN) */
	SceInt32 m_phase;                     /* +0x0008 */
	WifiWpsResultEntry m_primaryResult;   /* +0x000c */
	WifiWpsResultEntry m_results[4];      /* +0x0074 (4 * 0x68) */
	SceInt32 m_savedFlags[4];             /* +0x0214 */
	WifiNetRegConfig m_netConfigs[4];     /* +0x0224 (4 * 0x478) */
	SceInt32 m_wpsLibStatus;              /* +0x1400 */
	SceUInt32 m_resultCount;              /* +0x1404 */
	char m_pinCode[12];                   /* +0x1408 */
	ui::Widget *m_activeTimerWidget;      /* +0x1414 */
	bool m_searchTimedOut;                /* +0x1418 */
	bool m_reconnectingBest;              /* +0x1419 */
	bool m_started;                       /* +0x141a */
	bool m_waitingCancelDisc;             /* +0x141b */
	bool m_retrying;                      /* +0x141c */
	SceInt32 m_retryCount;                /* +0x1420 */
	void (*m_onFinish)(SceInt32, void *); /* +0x1424 */
	void *m_userData;                     /* +0x1428 */
	SceInt32 m_connectTryIdx;             /* +0x142c */
	SceInt32 m_savedSlotCount;            /* +0x1430 */
	SceInt32 m_timerId;                   /* +0x1434 */
	SceInt32 m_lastError;                 /* +0x1438 */
	SceInt32 m_serialNo;                  /* +0x143c */
	SceInt32 m_dialogId;                  /* +0x1440 */
	WifiWpsSavedSlot m_savedSlots[4];     /* +0x1444 */
	ui::Widget *m_finishTimerWidget;      /* +0x1464 */
	ui::BusyIndicator *m_busy;            /* +0x1468 */
	SequencerJob *m_job;                  /* +0x146c */
};

WifiWpsController::WifiWpsController()
{
	if (s_wpsInstance != NULL) {
		WifiWpsController *old = s_wpsInstance;
		s_wpsInstance = NULL;
		old->m_busy = NULL;
		delete old;
	}
	s_wpsInstance = this;
}

WifiWpsController::~WifiWpsController()
{
	if (s_wpsInstance != NULL)
		s_wpsInstance = NULL;
	m_busy = NULL;
}

const wchar_t *WifiWpsController::GetTitleText(void)
{
	return wifiGetString(IDParam((m_mode == 1) ? 0xE1E33705u : 0xF31A19E0u));
}

void WifiWpsController::CloseCurrentPage(void)
{
	if (m_page != NULL) {
		if (m_activeTimerWidget != NULL)
			m_activeTimerWidget = NULL;
		if (m_finishTimerWidget != NULL)
			m_finishTimerWidget = NULL;
		m_page->close(-1);
		m_page = NULL;
	}
}

void WifiWpsController::RegisterNetCtlHandlers(void)
{
	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	ctl->SetEventHandler(new NetCtlEventAdapter(this, &WifiWpsController::OnAdhocEvent));
	ctl->SetInetHandler(new NetCtlEventAdapter(this, &WifiWpsController::OnInetEvent));
}

SceInt32 WifiWpsController::OpenWaitDisconnectingPage(void)
{
	UIManager::setFooterButtonStatus(0, kOkButtonId);
	UIManager::setFooterButtonStatus(0, kCancelButtonId);

	SettingsDialogOpenParam param;
	param.pageName = "page_wait_disconnecting";
	param.title = GetTitleText();
	param.targetPlugin = wifiGetPlugin();
	param.animFlags = 9;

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

SceInt32 WifiWpsController::Start(SceInt32 mode, void (*onFinish)(SceInt32, void *), void *userData)
{
	m_page = NULL;
	m_mode = 0;
	m_phase = 0;
	for (SceInt32 i = 0; i < 4; ++i) {
		sce_paf_memset(&m_results[i], 0, sizeof(WifiWpsResultEntry));
		m_savedFlags[i] = 0;
		sce_paf_memset(&m_savedSlots[i], 0, sizeof(WifiWpsSavedSlot));
		sce_paf_memset(&m_netConfigs[i], 0, sizeof(WifiNetRegConfig));
	}
	sce_paf_memset(m_pinCode, 0, sizeof(m_pinCode));
	m_resultCount = 0;
	m_activeTimerWidget = NULL;
	m_finishTimerWidget = NULL;
	m_busy = NULL;
	m_searchTimedOut = false;
	m_reconnectingBest = false;
	m_started = false;
	m_waitingCancelDisc = false;
	m_retrying = false;
	m_userData = NULL;
	m_connectTryIdx = 0;
	m_savedSlotCount = 0;
	m_timerId = -1;
	m_serialNo = 0;
	m_dialogId = -1;
	m_lastError = 0;
	m_job = NULL;

	m_mode = mode;
	m_onFinish = onFinish;
	if (userData != NULL)
		m_userData = userData;

	RegisterNetCtlHandlers();
	OpenWaitDisconnectingPage();
	return 0;
}

SceInt32 WifiWpsController::OpenPinSearchingPage(void)
{
	UIManager::setFooterButtonStatus(0, kOkButtonId);
	UIManager::setFooterButtonStatus(1, kCancelButtonId);

	SettingsDialogButtonParam btn;
	btn.label = Framework::Instance()->GetCommonString(IDParam(0xADCD9ADFu));
	btn.callback = OnButtonClickCb;

	SettingsDialogOpenParam param;
	param.pageName = "page_wps_searching";
	param.title = wifiGetString(IDParam(0xF31A19E0u));
	param.targetPlugin = wifiGetPlugin();
	param.animFlags = 9;

	SettingsDialogPage *page = new SettingsDialogPage();
	page->open(&param);
	page->setupButton(btn, kCancelButtonId, wifiGetCurrentPage(), this);

	wstring msg(wifiGetString(IDParam(0x46473F15u)));
	page->addText(NULL, msg, page->getContainerBox());
	CloseCurrentPage();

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
	lbl->SetString(wstring(wifiGetString(IDParam(0x2C798777u))));
	lbl->SetAdjust(2, 2, 0);

	ui::Widget *valW = plugin->CreateWidget(row, ui::Text::TypeName(), IDParam(""), IDParam(0x86903C43u));
	if (valW == NULL)
		return WIFI_ERR_NO_MEMORY;
	ui::Text *val = valW->IsInherit(ui::Text::TypeName()) ? (ui::Text *)valW : NULL;
	val->SetAdjust(2, 2, 0);
	WifiEncodedStr pinStr(m_pinCode);
	val->SetString(pinStr.GetWString());
	row->SetLayoutType((ui::Box::LayoutType)2);

	m_page = page;
	m_phase = 2;

	ui::Widget *tw = new ui::Widget(container, NULL);
	if (tw != NULL) {
		tw->SetTimerListener(0x01000001, 120000.0f, new ui::EventCBListener(OnSearchTimeoutCb, this));
		m_activeTimerWidget = tw;
		m_timerId = 1;
	}

	m_job = new SequencerJob(this);
	if (m_job == NULL)
		return -1;
	common::SharedPtr<job::JobItem> sp(m_job);
	WifiJobQueueMgr::GetInstance()->GetQueue(2)->Enqueue(sp);
	return 0;
}

SceInt32 WifiWpsController::OpenPbcSearchingPage(void)
{
	UIManager::setFooterButtonStatus(0, kOkButtonId);
	UIManager::setFooterButtonStatus(1, kCancelButtonId);

	SettingsDialogButtonParam btn;
	btn.label = Framework::Instance()->GetCommonString(IDParam(0xADCD9ADFu));
	btn.callback = OnButtonClickCb;

	SettingsDialogOpenParam param;
	param.pageName = "page_wps_searching";
	param.title = wifiGetString(IDParam(0xE1E33705u));
	param.targetPlugin = wifiGetPlugin();
	param.animFlags = 9;

	SettingsDialogPage *page = new SettingsDialogPage();
	page->open(&param);
	page->setupButton(btn, kCancelButtonId, wifiGetCurrentPage(), this);

	wstring msg(wifiGetString(IDParam(0xE95A0234u)));
	page->addText(NULL, msg, page->getContainerBox());
	CloseCurrentPage();

	m_page = page;
	m_phase = 2;

	ui::Widget *tw = new ui::Widget(page->getContainerBox(), NULL);
	if (tw != NULL) {
		tw->SetTimerListener(0x01000001, 120000.0f, new ui::EventCBListener(OnSearchTimeoutCb, this));
		m_activeTimerWidget = tw;
		m_timerId = 1;
	}

	m_job = new SequencerJob(this);
	if (m_job == NULL)
		return -1;
	common::SharedPtr<job::JobItem> sp(m_job);
	WifiJobQueueMgr::GetInstance()->GetQueue(2)->Enqueue(sp);
	return 0;
}

SceInt32 WifiWpsController::OpenWaitProgressPage(void)
{
	UIManager::setFooterButtonStatus(0, kOkButtonId);
	UIManager::setFooterButtonStatus(1, kCancelButtonId);

	SettingsDialogButtonParam btn;
	btn.label = Framework::Instance()->GetCommonString(IDParam(0xADCD9ADFu));
	btn.callback = OnButtonClickCb;

	SettingsDialogOpenParam param;
	param.pageName = "page_wait_progress";
	param.title = GetTitleText();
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

	ui::Widget *tw = new ui::Widget(page->getContainerBox(), NULL);
	if (tw != NULL) {
		tw->SetTimerListener(0x01000001, 120000.0f, new ui::EventCBListener(OnSearchTimeoutCb, this));
		m_activeTimerWidget = tw;
		m_timerId = 1;
	}
	return 0;
}

SceInt32 WifiWpsController::OpenFinishedPage(void)
{
	UIManager::setFooterButtonStatus(1, kOkButtonId);
	UIManager::setFooterButtonStatus(0, kCancelButtonId);

	SettingsDialogButtonParam btn;
	btn.label = Framework::Instance()->GetCommonString(IDParam(0x805BECA6u));
	btn.callback = OnButtonClickCb;

	SettingsDialogOpenParam param;
	param.pageName = "page_finished";
	param.title = GetTitleText();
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

	wstring names;
	for (SceUInt32 i = 0; i < m_resultCount; ++i) {
		if (!names.empty())
			names.append(L"\n");
		WifiEncodedStr s(m_results[i].ssid);
		names.append(s.GetWString());
	}
	val->SetString(names);
	row->SetLayoutType((ui::Box::LayoutType)2);

	m_finishTimerWidget = new ui::Widget(container, NULL);
	m_page = page;
	m_phase = 4;
	return 0;
}

SceInt32 WifiWpsController::OpenCancelingPage(void)
{
	UIManager::setFooterButtonStatus(0, kOkButtonId);
	UIManager::setFooterButtonStatus(0, kCancelButtonId);

	SettingsDialogOpenParam param;
	param.pageName = "page_cancelling_progress";
	param.title = GetTitleText();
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
	m_phase = 5;
	return 0;
}

void WifiWpsController::KillTimerById(SceInt32 timerLow)
{
	if (m_activeTimerWidget != NULL) {
		SceInt32 timerId = (0x0100 << 16) | (timerLow & 0xFFFF);
		if (m_activeTimerWidget->m_map_t_listener.find(timerId) != m_activeTimerWidget->m_map_t_listener.end())
			m_activeTimerWidget->KillTimer(timerId);
	}
}

void WifiWpsController::OnSearchTimeoutCb(SceInt32, ui::Handler *, ui::Event *, void *userData)
{
	((WifiWpsController *)userData)->m_searchTimedOut = true;
	wifiWpsLibCancel();
}

void WifiWpsController::OnConnectRetryTimeout(void)
{
	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	SceInt32 ret = ctl->InetDisconnect();
	if (ret >= 0) {
		m_retrying = true;
	} else {
		if (m_lastError != 1)
			m_lastError = ret;
		ctl->ClearInetHandler();
		ctl->ClearEventHandler();
		wifiShowErrorDialog(IDParam(0xC51AA4A4u), ret, new ErrorDialogHandler(this), NULL);
	}
}

void WifiWpsController::OnConnectRetryTimerCb(SceInt32, ui::Handler *, ui::Event *, void *userData)
{
	((WifiWpsController *)userData)->OnConnectRetryTimeout();
}

void WifiWpsController::OnConnectTotalTimeout(void)
{
	if (m_dialogId >= 0) {
		wifiCloseDialog(m_dialogId);
		m_dialogId = -1;
	}
	if (!wifiIsFromSubPage())
		WifiNetCtl::GetInstance()->InetDisconnect();
	m_retrying = false;
	KillTimerById(256);
	WifiNetCtl::GetInstance()->ClearInetHandler();
	WifiNetCtl::GetInstance()->ClearEventHandler();
	wifiShowErrorDialog(IDParam(0x27E1BF18u), 0, new ErrorDialogHandler(this), NULL);
}

void WifiWpsController::OnConnectTotalTimerCb(SceInt32, ui::Handler *, ui::Event *, void *userData)
{
	((WifiWpsController *)userData)->OnConnectTotalTimeout();
}

SceInt32 WifiWpsController::ConnectNextSavedAp(void)
{
	if (m_connectTryIdx >= m_savedSlotCount)
		m_connectTryIdx = 0;

	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	SceInt32 ret = ctl->ConnectByIndex(m_savedSlots[m_connectTryIdx].configId);
	if (ret != 0) {
		if (m_finishTimerWidget != NULL) {
			m_finishTimerWidget->SetTimerListener(0x01000000, 3000.0f, new ui::EventCBListener(OnRetryDelayTimerCb, this));
			m_activeTimerWidget = m_finishTimerWidget;
			m_timerId = 0x10000;
		}
	} else {
		ctl->m_flags |= 1;
		KillTimerById(256);
		if (m_finishTimerWidget != NULL) {
			m_finishTimerWidget->SetTimerListener(0x01000100, 15000.0f, new ui::EventCBListener(OnConnectRetryTimerCb, this));
			m_activeTimerWidget = m_finishTimerWidget;
			m_timerId = 256;
		}
	}
	if (m_lastError != 1)
		m_lastError = ret;
	++m_connectTryIdx;
	return ret;
}

void WifiWpsController::OnRetryDelayTimerCb(SceInt32, ui::Handler *, ui::Event *, void *userData)
{
	((WifiWpsController *)userData)->ConnectNextSavedAp();
}

void WifiWpsController::OnWpsProgressCallback(SceInt32 state)
{
	if (state == 2) {
		thread::RMutex::main_thread_mutex.Lock();
		KillTimerById(1);
		CloseCurrentPage();
		OpenWaitProgressPage();
		thread::RMutex::main_thread_mutex.Unlock();
	}
}

void WifiWpsController::OnWpsLibStatusCb(SceInt32 state)
{
	if (s_wpsInstance != NULL)
		s_wpsInstance->OnWpsProgressCallback(state);
}

void WifiWpsController::OnButtonClick(SceInt32, ui::Handler *self, ui::Event *)
{
	ui::Button *btn = (self != NULL && ((ui::Widget *)self)->IsInherit(ui::Button::TypeName())) ? (ui::Button *)self : NULL;
	if (btn != NULL && sce_paf_strcmp(btn->m_name.GetID().c_str(), kCancelButtonId) == 0) {
		KillTimerById(1);
		CloseCurrentPage();
		if (m_lastError != 1)
			m_lastError = 1;
		if (m_job != NULL)
			m_job->Cancel();
		OpenCancelingPage();
	} else {
		m_dialogId = wifiShowOkCancelDialog(IDParam(0x632B6733u), OnConnectDialogCancelCb, true, this);
		SceCommonGuiDialog_B1BA8D9E(m_dialogId, OnConnectDialogOpenCb, this);
	}
}

void WifiWpsController::OnButtonClickCb(SceInt32 type, ui::Handler *self, ui::Event *ev, void *userData)
{
	((WifiWpsController *)userData)->OnButtonClick(type, self, ev);
}

SceInt32 WifiWpsController::RunSequencer(void)
{
	SceInt32 ret = wifiWpsLibStart(m_mode, m_pinCode, OnWpsLibStatusCb,
		(void *)sce_paf_malloc, (void *)sce_paf_free, (void *)sce_paf_realloc,
		m_results, 4, &m_resultCount);
	if (ret >= 0) {
		for (SceUInt32 i = 0; i < m_resultCount; ++i) {
			switch (m_results[i].security) {
			case 0:
			case 7:
				m_results[i].security = 0;
				break;
			case 1:
				m_results[i].security = 1;
				break;
			case 2:
			case 3:
			case 4:
			case 5:
			case 6:
				m_results[i].security = 2;
				break;
			default:
				return (SceInt32)0x80102307;
			}
		}
	}
	return ret;
}

void WifiWpsController::SortSavedSlots(void)
{
	static const SceInt32 kOrder[3] = { 2, 1, 0 };
	WifiWpsSavedSlot sorted[4];
	sce_paf_memset(sorted, 0, sizeof(sorted));

	SceInt32 outIdx = 0;
	for (SceInt32 p = 0; p < 3 && outIdx < m_savedSlotCount; ++p) {
		for (SceInt32 j = 0; j < m_savedSlotCount && outIdx < m_savedSlotCount; ++j) {
			if (m_savedSlots[j].security == kOrder[p])
				sorted[outIdx++] = m_savedSlots[j];
		}
	}
	for (SceInt32 i = 0; i < outIdx; ++i)
		m_savedSlots[i] = sorted[i];
}

SceInt32 WifiWpsController::SaveSingleAp(SceInt32 isOverwrite, SceInt32 resIdx, SceInt32 slotIdx, const char *regPath)
{
	WifiApInfo apInfo;
	sce_paf_memset(&apInfo, 0, sizeof(apInfo));
	apInfo.regPath = regPath;
	apInfo.confIndex = slotIdx + 1;

	SceInt32 cfgIdx = 0;
	while (cfgIdx < 4 && m_netConfigs[cfgIdx].confFlag != 0)
		++cfgIdx;
	if (cfgIdx >= 4)
		return -1;

	WifiNetRegConfig &cfg = m_netConfigs[cfgIdx];
	cfg.configId = slotIdx + 1;

	const WifiWpsResultEntry &res = m_results[resIdx];
	SceInt32 ret = wifiRegSetSsid(regPath, "/WIFI/ssid", res.ssid);
	if (ret != 0)
		return ret;

	SceSize ssidLen = sce_paf_strlen(res.ssid);
	sce_paf_memcpy(apInfo.ssid, res.ssid, ssidLen);
	sce_paf_memcpy(cfg.ssid, res.ssid, ssidLen);

	char confName[65];
	sce_paf_memset(confName, 0, sizeof(confName));
	sce_paf_memcpy(confName, apInfo.ssid, sce_paf_strlen(apInfo.ssid));
	ret = wifiRegSetStr(regPath, "/COMMON/conf_name", confName);
	if (ret != 0)
		return ret;

	sce_paf_memcpy(apInfo.confName, confName, 65);
	sce_paf_memcpy(cfg.confName, confName, 65);

	ret = wifiRegSetInt(regPath, "/WIFI/wifi_security", res.security);
	if (ret != 0)
		return ret;

	apInfo.security = res.security;
	cfg.wifiSecurity = res.security;
	if (res.security == 2) {
		ret = wifiRegSetStr(regPath, "/WIFI/wpa_key", res.key);
		sce_paf_memcpy(cfg.wpaKey, res.key, 65);
	} else if (res.security == 1) {
		ret = wifiRegSetStr(regPath, "/WIFI/wep_key", res.key);
		sce_paf_memcpy(cfg.wepKey, res.key, 27);
	}
	if (ret != 0)
		return ret;

	sce_paf_memcpy(apInfo.key, res.key, sce_paf_strlen(res.key));
	ret = wifiRegSetInt(regPath, "/COMMON/conf_serial_no", m_serialNo);
	if (ret != 0)
		return ret;

	cfg.confSerialNo = m_serialNo;
	apInfo.confSerialNo = m_serialNo;
	ret = wifiRegSetInt(regPath, "/COMMON/conf_flag", 1);
	cfg.ipConfig = 0;
	cfg.enableAutoConnect = 1;
	cfg.mtu = 0;
	cfg.httpProxyFlag = 0;
	if (ret == 0) {
		cfg.confFlag = 1;
		if (isOverwrite == 0) {
			SceInt32 added = wifiAddSavedAp(&apInfo);
			SceInt32 curSel = -1;
			if (added > 0 && wifiGetSelectedSavedApIndex(&curSel) != 0)
				wifiSelectSavedApByIndex(added - 1);
		}
	}
	return ret;
}

SceInt32 WifiWpsController::SaveAllAps(void)
{
	for (SceUInt32 i = 0; i < m_resultCount; ++i) {
		WifiEncodedStr keyStr(m_results[i].key);
		SceInt32 dup = wifiCheckSavedApDuplicate(m_results[i].ssid, m_results[i].security, keyStr.GetString().c_str());
		if (dup == 0) {
			SceInt32 slotIdx = wifiFindFreeSerialNo();
			if (slotIdx < 0)
				break;
			const char *regPath = wifiGetNetRegPath((SceUInt32)slotIdx);
			if (wifiRegDeleteDir(regPath) != 0 || SaveSingleAp(0, (SceInt32)i, slotIdx, regPath) != 0)
				break;
			m_savedFlags[i] = 1;
			m_savedSlots[m_savedSlotCount].security = m_results[i].security;
			m_savedSlots[m_savedSlotCount].configId = slotIdx + 1;
			++m_savedSlotCount;
		} else if (dup == 2) {
			WifiApInfo *existing = wifiFindSavedApBySsid(m_results[i].ssid);
			if (existing == NULL)
				break;
			if (wifiRegDeleteDir(existing->regPath) != 0 ||
			    SaveSingleAp(1, (SceInt32)i, existing->confIndex - 1, existing->regPath) != 0)
				break;
			m_savedFlags[i] = 1;
			m_savedSlots[m_savedSlotCount].security = m_results[i].security;
			m_savedSlots[m_savedSlotCount].configId = existing->confIndex;
			++m_savedSlotCount;
		}
	}

	if (m_savedSlotCount > 0)
		SortSavedSlots();

	SceInt32 count = 0;
	for (SceInt32 i = 0; i < 4; ++i) {
		if (m_netConfigs[i].confFlag == 1)
			++count;
	}
	if (count > 0)
		return wifiNetCtlNotifyConfigChanged((SceInt32)m_netConfigs, count);
	return 0;
}

void WifiWpsController::ResolveSerialNo(void)
{
	SceInt32 serialNo = 0;
	if (m_resultCount == 1) {
		WifiApInfo *ap = wifiFindSavedApBySsid(m_results[0].ssid);
		if (ap != NULL)
			serialNo = ap->confSerialNo;
	} else {
		for (SceUInt32 i = 0; i < m_resultCount; ++i) {
			WifiApInfo *ap = wifiFindSavedApBySsid(m_results[i].ssid);
			if (ap != NULL) {
				if (serialNo != 0) {
					if (serialNo != ap->confSerialNo) {
						serialNo = 0;
						break;
					}
				} else {
					serialNo = ap->confSerialNo;
				}
			}
		}
		if (serialNo == 0)
			serialNo = wifiFindFreeSerialNo();
	}
	m_serialNo = serialNo;
}

static SceInt32 validateWpsUtf8(const char *str, SceInt32 mode)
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

SceInt32 WifiWpsController::ValidateAllResults(void)
{
	SceInt32 count = 0;
	for (SceUInt32 i = 0; i < m_resultCount; ++i) {
		if (validateWpsUtf8(m_results[i].ssid, 0) == 0)
			return -1;
		if (m_results[i].security == 1 && validateWpsUtf8(m_results[i].key, 1) == 0)
			return -1;
		if (m_results[i].security == 2 && validateWpsUtf8(m_results[i].key, 2) == 0)
			return -1;
		++count;
	}
	return count;
}

void WifiWpsController::ShowMaxApErrorDialog(void)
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

void WifiWpsController::OnSequencerFinish(SceInt32 result)
{
	if (m_lastError != 1)
		m_lastError = result;
	CloseCurrentPage();

	if (result < 0) {
		if (result == (SceInt32)0x80412303) {
			if (m_searchTimedOut) {
				SceUInt32 msgHash = 0xC51AA4A4u;
				if (m_phase == 2)
					msgHash = 0x55BE9BF7u;
				else if (m_phase == 3)
					msgHash = 0x4D177A59u;
				wifiShowErrorDialog(IDParam(msgHash), 0, new ErrorDialogHandler(this), NULL);
			} else if (m_onFinish != NULL) {
				m_onFinish(1, m_userData);
			}
			return;
		}
		SceUInt32 msgHash = 0xC51AA4A4u;
		SceInt32 showErr = result;
		if (result == (SceInt32)0x80412302) {
			msgHash = 0x4D177A59u;
			showErr = 0;
		} else if (result == (SceInt32)0x80412304) {
			msgHash = 0x55BE9BF7u;
			showErr = 0;
		} else if (result == (SceInt32)0x80412305) {
			msgHash = 0x4C205C7Au;
			showErr = 0;
		}
		wifiShowErrorDialog(IDParam(msgHash), showErr, new ErrorDialogHandler(this), NULL);
		return;
	}

	if (ValidateAllResults() <= 0) {
		wifiShowErrorDialog(IDParam(0x55BE9BF7u), 0, new ErrorDialogHandler(this), NULL);
		if (m_lastError != 1)
			m_lastError = -1;
		return;
	}

	SceInt32 validCount = 0;
	for (SceUInt32 i = 0; i < m_resultCount; ++i) {
		WifiEncodedStr keyStr(m_results[i].key);
		SceInt32 dup = wifiCheckSavedApDuplicate(m_results[i].ssid, m_results[i].security, keyStr.GetString().c_str());
		if (dup != 0 && dup != 2) {
			wifiShowErrorDialog(IDParam(0x97D0D495u), 0, new ErrorDialogHandler(this), NULL);
			if (m_lastError != 1)
				m_lastError = -1;
			return;
		}
		++validCount;
	}

	if (validCount <= 0) {
		wifiShowErrorDialog(IDParam(0x97D0D495u), 0, new ErrorDialogHandler(this), NULL);
		if (m_lastError != 1)
			m_lastError = -1;
		return;
	}

	SceInt32 freeSlots = 0;
	SceInt32 err = wifiCountFreeApSlots(&freeSlots);
	if (err != 0) {
		wifiShowErrorDialog(IDParam(0xC51AA4A4u), err, new ErrorDialogHandler(this), NULL);
		if (m_lastError != 1)
			m_lastError = err;
		return;
	}

	if (freeSlots < validCount) {
		ShowMaxApErrorDialog();
		if (m_lastError != 1)
			m_lastError = -1;
		return;
	}

	if (validCount > 1)
		wifiSetListDirty(true);
	ResolveSerialNo();
	err = SaveAllAps();
	if (err != 0) {
		wifiShowErrorDialog(IDParam(0xC51AA4A4u), err, new ErrorDialogHandler(this), NULL);
		if (m_lastError != 1)
			m_lastError = err;
		return;
	}
	OpenFinishedPage();
}

void WifiWpsController::OnInetEvent(SceInt32 eventType, SceInt32)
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
			return;
		}
		if (m_retrying) {
			if (m_finishTimerWidget != NULL) {
				m_finishTimerWidget->SetTimerListener(0x01000000, 3000.0f, new ui::EventCBListener(OnRetryDelayTimerCb, this));
				m_activeTimerWidget = m_finishTimerWidget;
				m_timerId = 0x10000;
			}
			m_retrying = false;
			return;
		}
		if (m_started) {
			if (m_reconnectingBest) {
				if (m_finishTimerWidget != NULL) {
					m_finishTimerWidget->SetTimerListener(0x01000000, 3000.0f, new ui::EventCBListener(OnRetryDelayTimerCb, this));
					m_activeTimerWidget = m_finishTimerWidget;
					m_timerId = 0x10000;
				}
			} else {
				if (m_dialogId >= 0) {
					wifiCloseDialog(m_dialogId);
					m_dialogId = -1;
				}
				if (m_onFinish != NULL)
					m_onFinish(errCode, m_userData);
			}
			return;
		}
		m_started = true;
		if (ctl->m_scanning)
			return;
		ctl->ClearInetHandler();
		ctl->ClearEventHandler();
		SceInt32 ret = -1;
		if (m_mode == 1) {
			ret = OpenPbcSearchingPage();
		} else if (m_mode == 2) {
			ret = wifiWpsLibGenPin(m_pinCode, sizeof(m_pinCode));
			if (ret >= 0)
				ret = OpenPinSearchingPage();
		}
		if (ret != 0) {
			if (m_lastError != 1)
				m_lastError = ret;
			wifiShowErrorDialog(IDParam(0xC51AA4A4u), ret, new ErrorDialogHandler(this), NULL);
		}
	} else if (eventType == 4) {
		if (!m_started)
			return;
		ctl->ClearInetHandler();
		ctl->ClearEventHandler();
		SceInt32 ret = -1;
		if (m_mode == 1) {
			ret = OpenPbcSearchingPage();
		} else if (m_mode == 2) {
			ret = wifiWpsLibGenPin(m_pinCode, sizeof(m_pinCode));
			if (ret >= 0)
				ret = OpenPinSearchingPage();
		}
		if (ret != 0) {
			if (m_lastError != 1)
				m_lastError = ret;
			wifiShowErrorDialog(IDParam(0xC51AA4A4u), ret, new ErrorDialogHandler(this), NULL);
		}
	} else if (eventType == 2 && m_savedSlotCount != 0) {
		ctl->m_flags &= ~1;
		KillTimerById(256);
		ctl->GetResult(2, &errCode);
		if (errCode >= 0) {
			if (m_connectTryIdx == 1 ||
			    m_savedSlots[m_connectTryIdx - 1].security == 2 ||
			    m_reconnectingBest) {
				KillTimerById(4096);
				if (m_dialogId >= 0) {
					wifiCloseDialog(m_dialogId);
					m_dialogId = -1;
				}
				CloseCurrentPage();
				if (m_onFinish != NULL)
					m_onFinish(0, m_userData);
			} else {
				m_reconnectingBest = true;
				m_connectTryIdx = 0;
				ctl->InetDisconnect();
			}
		} else if (errCode != (SceInt32)0x8041210E) {
			if (m_lastError != 1)
				m_lastError = errCode;
			if (m_finishTimerWidget != NULL) {
				m_finishTimerWidget->SetTimerListener(0x01000000, 3000.0f, new ui::EventCBListener(OnRetryDelayTimerCb, this));
				m_activeTimerWidget = m_finishTimerWidget;
				m_timerId = 0x10000;
			}
		}
	}
}

void WifiWpsController::OnAdhocEvent(SceInt32 eventType, SceInt32)
{
	if (eventType != 3)
		return;
	SceInt32 ret = -1;
	if (m_mode == 1) {
		ret = OpenPbcSearchingPage();
	} else if (m_mode == 2) {
		ret = wifiWpsLibGenPin(m_pinCode, sizeof(m_pinCode));
		if (ret >= 0)
			ret = OpenPinSearchingPage();
	}
	if (ret != 0) {
		if (m_lastError != 1)
			m_lastError = ret;
		wifiShowErrorDialog(IDParam(0xC51AA4A4u), ret, new ErrorDialogHandler(this), NULL);
	}
}

void WifiWpsController::OnConnectDialogOpen(void)
{
	RegisterNetCtlHandlers();
	if (m_finishTimerWidget != NULL) {
		m_finishTimerWidget->SetTimerListener(0x01001000, 60000.0f, new ui::EventCBListener(OnConnectTotalTimerCb, this));
		m_activeTimerWidget = m_finishTimerWidget;
		m_timerId = 4096;
	}
	ConnectNextSavedAp();
}

SceInt32 WifiWpsController::OnConnectDialogOpenCb(SceInt32, void *userData)
{
	((WifiWpsController *)userData)->OnConnectDialogOpen();
	return 0;
}

void WifiWpsController::OnConnectDialogCancel(SceInt32 dialogId)
{
	KillTimerById(4096);
	KillTimerById(256);
	KillTimerById(0x10000);
	SceInt32 ret = WifiNetCtl::GetInstance()->InetDisconnect();
	if (ret != 0) {
		if (m_lastError != 1)
			m_lastError = ret;
		wifiShowErrorDialog(IDParam(0xC51AA4A4u), ret, new ErrorDialogHandler(this), NULL);
	} else {
		ui::Widget *btn = SceCommonGuiDialog_8947FC23(dialogId, 12);
		if (btn != NULL && btn->IsInherit(ui::Button::TypeName()))
			((ui::Button *)btn)->Disable(false);
		m_waitingCancelDisc = true;
	}
}

void WifiWpsController::OnConnectDialogCancelCb(SceInt32 dialogId, SceInt32, void *userData)
{
	((WifiWpsController *)userData)->OnConnectDialogCancel(dialogId);
}

void WifiWpsController::OnErrorDialogClose(SceInt32 dialogId)
{
	wifiCloseDialog(dialogId);
	CloseCurrentPage();
	if (m_onFinish != NULL)
		m_onFinish(m_lastError, m_userData);
}

WifiWpsController *wifiWpsCreate(void)
{
	return new WifiWpsController();
}

void wifiWpsStart(WifiWpsController *ctrl, SceInt32 mode, void (*onFinish)(SceInt32, void *), void *userData)
{
	if (ctrl != NULL)
		ctrl->Start(mode, onFinish, userData);
}

void wifiWpsDestroy(WifiWpsController *ctrl)
{
	delete ctrl;
}
