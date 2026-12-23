/*
 * SceSettings wifi_settings_plugin — AOSS controller (0x81152f22..0x81156730 CEX).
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

struct WifiAossCredential {
	char ssid[33];                /* +0x00 */
	char key[65];                 /* +0x21 */
};

class WifiAossController;
static WifiAossController *s_aossInstance = NULL;

class WifiAossController {
public:
	WifiAossController();
	~WifiAossController();

	SceInt32 Start(void (*onFinish)(SceInt32, void *), void *userData);
	SceInt32 RunSequencer(void);
	void OnSequencerFinish(SceInt32 result);
	void OnAossStatusCallback(SceInt32 status);
	void OnProgressBarTick(ui::Handler *bar);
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
		explicit SequencerJob(WifiAossController *owner)
			: job::JobItem("PageAossSequencerJob", NULL)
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
		virtual void Cancel(void) { wifiAossLibCancel(); }
	private:
		WifiAossController *m_owner;
		bool m_active;
		WifiAossController *m_owner2;
	};

	class ErrorDialogHandler : public CommonGuiDialogHandler {
	public:
		explicit ErrorDialogHandler(WifiAossController *owner) : m_owner(owner) {}
		virtual ~ErrorDialogHandler() {}
		virtual void operator()(SceInt32 dialogId, SceInt32)
		{
			m_owner->OnErrorDialogClose(dialogId);
		}
	private:
		WifiAossController *m_owner;
	};

	class NetCtlEventAdapter : public WifiNetCtlEventHandler {
	public:
		typedef void (WifiAossController::*Method)(SceInt32, SceInt32);
		NetCtlEventAdapter(WifiAossController *owner, Method method)
			: m_owner(owner), m_method(method) {}
		virtual ~NetCtlEventAdapter() {}
		virtual void OnEvent(SceInt32 eventType, SceInt32 arg)
		{
			(m_owner->*m_method)(eventType, arg);
		}
	private:
		WifiAossController *m_owner;
		Method m_method;
	};

	void CloseCurrentPage(void);
	void RegisterNetCtlHandlers(void);
	SceInt32 OpenWaitDisconnectingPage(void);
	SceInt32 OpenSearchingPage(void);
	SceInt32 OpenSettingPage(void);
	SceInt32 AddProgressBar(SettingsDialogPage *page);
	SceInt32 OpenWaitProgressPage(void);
	SceInt32 OpenFinishedPage(void);
	SceInt32 OpenCancelingPage(void);
	void KillTimerById(SceInt32 timerLow);
	SceInt32 ConnectNextSavedAp(void);
	SceInt32 SaveSingleAp(SceInt32 isOverwrite, SceInt32 slotIdx, const char *regPath,
	                      const char *ssid, const char *key, SceInt32 maskBit);
	SceInt32 SaveMaskedAps(SceInt32 isOverwrite, SceInt32 count, SceInt32 mask);
	SceInt32 FindExistingSerialNo(void);
	SceInt32 ClassifyDuplicates(void);
	SceInt32 ValidateCredentials(void);
	void ShowMaxApErrorDialog(void);

	static void OnAossLibStatusCb(SceInt32 status);
	static void OnProgressBarTimerCb(SceInt32 type, ui::Handler *self, ui::Event *ev, void *userData);
	static void OnSearchTimeoutCb(SceInt32 type, ui::Handler *self, ui::Event *ev, void *userData);
	static void OnConnectRetryTimerCb(SceInt32 type, ui::Handler *self, ui::Event *ev, void *userData);
	static void OnConnectTotalTimerCb(SceInt32 type, ui::Handler *self, ui::Event *ev, void *userData);
	static void OnRetryDelayTimerCb(SceInt32 type, ui::Handler *self, ui::Event *ev, void *userData);
	static void OnButtonClickCb(SceInt32 type, ui::Handler *self, ui::Event *ev, void *userData);
	static SceInt32 OnConnectDialogOpenCb(SceInt32 dialogId, void *userData);
	static void OnConnectDialogCancelCb(SceInt32 dialogId, SceInt32 button, void *userData);

	SettingsDialogPage *m_page;           /* +0x0000 */
	WifiAossCredential m_wep64;           /* +0x0004 (0x62B) */
	WifiAossCredential m_wep128;          /* +0x0066 */
	WifiAossCredential m_wpaTkip;         /* +0x00c8 */
	WifiAossCredential m_wpaAes;          /* +0x012a */
	WifiNetRegConfig m_netConfigs[4];     /* +0x018c (4 * 0x478) */
	SceInt32 m_aossSavedState[3];
	float m_progressValue;                /* +0x136c (4972) */
	ui::Widget *m_activeTimerWidget;      /* +0x1370 (4976) */
	bool m_searchTimedOut;                /* +0x1374 (4980) */
	bool m_reconnectingBest;              /* +0x1375 (4981) */
	bool m_started;                       /* +0x1376 (4982) */
	bool m_waitingCancelDisc;             /* +0x1377 (4983) */
	bool m_retrying;                      /* +0x1378 (4984) */
	void (*m_onFinish)(SceInt32, void *); /* +0x137c (4988) */
	void *m_userData;                     /* +0x1380 (4992) */
	SceInt32 m_timerId;                   /* +0x1384 (4996) */
	SceInt32 m_aossPhase;                 /* +0x1388 (5000) */
	SceInt32 m_newMask;                   /* +0x138c (5004) */
	SceInt32 m_newCount;                  /* +0x1390 (5008) */
	SceInt32 m_dupMask;                   /* +0x1394 (5012) */
	SceInt32 m_dupCount;                  /* +0x1398 (5016) */
	SceInt32 m_connectTryIdx;             /* +0x139c (5020) */
	SceInt32 m_lastError;                 /* +0x13a0 (5024) */
	SceInt32 m_serialNo;                  /* +0x13a4 (5028) */
	SceInt32 m_dialogId;                  /* +0x13a8 (5032) */
	SceInt32 m_savedConfIndices[4];       /* +0x13ac (5036) */
	ui::Widget *m_finishTimerWidget;      /* +0x13bc (5052) */
	ui::BusyIndicator *m_busy;            /* +0x13c0 (5056) */
	SequencerJob *m_job;                  /* +0x13c8 (5064) */
};

WifiAossController::WifiAossController()
{
	if (s_aossInstance != NULL) {
		WifiAossController *old = s_aossInstance;
		old->m_waitingCancelDisc = false;
		old->m_started = false;
		old->m_reconnectingBest = false;
		WifiNetCtl::GetInstance()->ClearInetHandler();
		WifiNetCtl::GetInstance()->ClearEventHandler();
		old->CloseCurrentPage();
		s_aossInstance = NULL;
		old->m_job = NULL;
		old->m_busy = NULL;
		delete old;
	}
	s_aossInstance = this;
}

WifiAossController::~WifiAossController()
{
	m_waitingCancelDisc = false;
	m_started = false;
	m_reconnectingBest = false;
	WifiNetCtl::GetInstance()->ClearInetHandler();
	WifiNetCtl::GetInstance()->ClearEventHandler();
	CloseCurrentPage();
	if (s_aossInstance != NULL)
		s_aossInstance = NULL;
	m_job = NULL;
	m_busy = NULL;
}

void WifiAossController::CloseCurrentPage(void)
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

void WifiAossController::RegisterNetCtlHandlers(void)
{
	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	ctl->SetEventHandler(new NetCtlEventAdapter(this, &WifiAossController::OnAdhocEvent));
	ctl->SetInetHandler(new NetCtlEventAdapter(this, &WifiAossController::OnInetEvent));
}

SceInt32 WifiAossController::OpenWaitDisconnectingPage(void)
{
	UIManager::setFooterButtonStatus(0, kOkButtonId);
	UIManager::setFooterButtonStatus(0, kCancelButtonId);

	SettingsDialogOpenParam param;
	param.pageName = "page_wait_disconnecting";
	param.title = wifiGetString(IDParam(0xFB59EC87u));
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
	return 0;
}

SceInt32 WifiAossController::Start(void (*onFinish)(SceInt32, void *), void *userData)
{
	m_page = NULL;
	m_progressValue = 0.0f;
	m_activeTimerWidget = NULL;
	m_searchTimedOut = false;
	m_reconnectingBest = false;
	m_started = false;
	m_waitingCancelDisc = false;
	m_retrying = false;
	m_aossPhase = 0;
	m_newMask = 0;
	m_newCount = 0;
	m_dupMask = 0;
	m_dupCount = 0;
	m_connectTryIdx = 0;
	m_serialNo = 0;
	m_dialogId = -1;
	m_finishTimerWidget = NULL;
	m_busy = NULL;
	m_job = NULL;
	sce_paf_memset(&m_wep64, 0, sizeof(m_wep64) * 4);
	for (SceInt32 i = 0; i < 4; ++i) {
		m_savedConfIndices[i] = -1;
		sce_paf_memset(&m_netConfigs[i], 0, sizeof(WifiNetRegConfig));
	}
	m_onFinish = onFinish;
	if (userData != NULL)
		m_userData = userData;

	RegisterNetCtlHandlers();
	OpenWaitDisconnectingPage();
	return 0;
}

SceInt32 WifiAossController::OpenSearchingPage(void)
{
	UIManager::setFooterButtonStatus(0, kOkButtonId);
	UIManager::setFooterButtonStatus(1, kCancelButtonId);

	SettingsDialogButtonParam btn;
	btn.label = Framework::Instance()->GetCommonString(IDParam(0xADCD9ADFu));
	btn.callback = OnButtonClickCb;

	SettingsDialogOpenParam param;
	param.pageName = "page_aoss_searching";
	param.title = wifiGetString(IDParam(0xFB59EC87u));
	param.targetPlugin = wifiGetPlugin();
	param.animFlags = 9;

	SettingsDialogPage *page = new SettingsDialogPage();
	page->open(&param);
	page->setupButton(btn, kCancelButtonId, wifiGetCurrentPage(), this);

	wstring msg(wifiGetString(IDParam(0x04FCB32Bu)));
	page->addText(NULL, msg, page->getContainerBox());
	CloseCurrentPage();
	m_page = page;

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
	WifiJobQueueMgr::GetInstance()->GetQueue(1)->Enqueue(sp);
	return 0;
}

SceInt32 WifiAossController::OpenSettingPage(void)
{
	UIManager::setFooterButtonStatus(0, kOkButtonId);
	UIManager::setFooterButtonStatus(1, kCancelButtonId);

	SettingsDialogButtonParam btn;
	btn.label = Framework::Instance()->GetCommonString(IDParam(0xADCD9ADFu));
	btn.callback = OnButtonClickCb;

	SettingsDialogOpenParam param;
	param.pageName = "page_aoss_setting";
	param.title = wifiGetString(IDParam(0xFB59EC87u));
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

	ui::Widget *tw = new ui::Widget(page->getContainerBox(), NULL);
	if (tw != NULL) {
		tw->SetTimerListener(0x01000001, 120000.0f, new ui::EventCBListener(OnSearchTimeoutCb, this));
		m_activeTimerWidget = tw;
		m_timerId = 1;
	}
	return 0;
}

SceInt32 WifiAossController::AddProgressBar(SettingsDialogPage *page)
{
	ui::Plane *spacer = new ui::Plane(page->getContainerBox(), NULL);
	spacer->SetColor(math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10001, 0, 0.0f, NULL, NULL);
	spacer->SetSize(math::v4(0.0f, 20.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);

	ui::ProgressBar *bar = page->addProgressBar("progbar", NULL);
	bar->SetValue(0.0f, false);
	bar->SetTimerListener(0x02000001, 100.0f, new ui::EventCBListener(OnProgressBarTimerCb, this));
	return 0;
}

SceInt32 WifiAossController::OpenWaitProgressPage(void)
{
	UIManager::setFooterButtonStatus(0, kOkButtonId);
	UIManager::setFooterButtonStatus(0, kCancelButtonId);

	SettingsDialogOpenParam param;
	param.pageName = "page_wait_progress";
	param.title = wifiGetString(IDParam(0xFB59EC87u));
	param.targetPlugin = wifiGetPlugin();
	param.animFlags = 9;

	SettingsDialogPage *page = new SettingsDialogPage();
	page->open(&param);

	wstring waitMsg(wifiGetString(IDParam(0x632B6733u)));
	page->addText(NULL, waitMsg, page->getContainerBox());
	AddProgressBar(page);
	m_page = page;
	return 0;
}

SceInt32 WifiAossController::OpenFinishedPage(void)
{
	UIManager::setFooterButtonStatus(1, kOkButtonId);
	UIManager::setFooterButtonStatus(0, kCancelButtonId);

	SettingsDialogButtonParam btn;
	btn.label = Framework::Instance()->GetCommonString(IDParam(0x805BECA6u));
	btn.callback = OnButtonClickCb;

	SettingsDialogOpenParam param;
	param.pageName = "page_finished";
	param.title = wifiGetString(IDParam(0xFB59EC87u));
	param.targetPlugin = wifiGetPlugin();
	param.animFlags = 9;

	SettingsDialogPage *page = new SettingsDialogPage();
	page->open(&param);
	page->setupButton(btn, kOkButtonId, wifiGetCurrentPage(), this);

	wstring doneMsg(wifiGetString(IDParam(0xA99C2AABu)));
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
	const char *ssids[4] = { m_wep64.ssid, m_wep128.ssid, m_wpaAes.ssid, m_wpaTkip.ssid };
	for (SceInt32 i = 0; i < 4; ++i) {
		if (sce_paf_strlen(ssids[i]) != 0) {
			if (!names.empty())
				names.append(L"\n");
			WifiEncodedStr s(ssids[i]);
			names.append(s.GetWString());
		}
	}
	val->SetString(names);
	row->SetLayoutType((ui::Box::LayoutType)2);

	if (ScePafMisc_C51EF81D() & 1) {
		lbl->SetStyleAttribute((graph::TextStyleAttribute)14, 0, 0, false);
		lbl->SetLayoutAttribute((graph::TextLayoutAttribute)18, false);
		val->SetStyleAttribute((graph::TextStyleAttribute)14, 0, 0, false);
		val->SetLayoutAttribute((graph::TextLayoutAttribute)18, false);
		math::v4 pos = container->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_y(pos.extract_y() - 38.0f);
		container->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	}

	m_finishTimerWidget = new ui::Widget(container, NULL);
	m_page = page;
	return 0;
}

SceInt32 WifiAossController::OpenCancelingPage(void)
{
	UIManager::setFooterButtonStatus(0, kOkButtonId);
	UIManager::setFooterButtonStatus(0, kCancelButtonId);

	SettingsDialogOpenParam param;
	param.pageName = "page_wait_progress";
	param.title = wifiGetString(IDParam(0xFB59EC87u));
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
	return 0;
}

void WifiAossController::OnProgressBarTick(ui::Handler *bar)
{
	if (bar == NULL || !((ui::Widget *)bar)->IsInherit(ui::ProgressBar::TypeName()))
		return;
	ui::ProgressBar *pb = (ui::ProgressBar *)bar;
	float next = m_progressValue + 0.01f;
	pb->SetValue(next, false);
	if (next >= 1.0f) {
		m_progressValue = 0.0f;
		pb->KillTimer(0x02000001);
		if (m_lastError != 0) {
			wifiShowErrorDialog(IDParam(0xC51AA4A4u), m_lastError, new ErrorDialogHandler(this), NULL);
		} else {
			CloseCurrentPage();
			OpenFinishedPage();
		}
	} else {
		m_progressValue = next;
	}
}

void WifiAossController::OnProgressBarTimerCb(SceInt32, ui::Handler *self, ui::Event *, void *userData)
{
	((WifiAossController *)userData)->OnProgressBarTick(self);
}

void WifiAossController::OnSearchTimeoutCb(SceInt32, ui::Handler *, ui::Event *, void *userData)
{
	((WifiAossController *)userData)->m_searchTimedOut = true;
	wifiAossLibCancel();
}

void WifiAossController::KillTimerById(SceInt32 timerLow)
{
	if (m_activeTimerWidget != NULL) {
		SceInt32 timerId = (0x0100 << 16) | (timerLow & 0xFFFF);
		if (m_activeTimerWidget->m_map_t_listener.find(timerId) != m_activeTimerWidget->m_map_t_listener.end())
			m_activeTimerWidget->KillTimer(timerId);
	}
}

void WifiAossController::OnConnectRetryTimeout(void)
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

void WifiAossController::OnConnectRetryTimerCb(SceInt32, ui::Handler *, ui::Event *, void *userData)
{
	((WifiAossController *)userData)->OnConnectRetryTimeout();
}

void WifiAossController::OnConnectTotalTimeout(void)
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

void WifiAossController::OnConnectTotalTimerCb(SceInt32, ui::Handler *, ui::Event *, void *userData)
{
	((WifiAossController *)userData)->OnConnectTotalTimeout();
}

SceInt32 WifiAossController::ConnectNextSavedAp(void)
{
	if (m_connectTryIdx >= m_newCount + m_dupCount)
		m_connectTryIdx = 0;

	SceInt32 confIdx = m_savedConfIndices[m_connectTryIdx];
	SceInt32 ret = 0;
	if (confIdx != 0) {
		WifiNetCtl *ctl = WifiNetCtl::GetInstance();
		ret = ctl->ConnectByIndex(confIdx);
		if (ret == 0) {
			ctl->m_flags |= 1;
			KillTimerById(256);
			if (m_finishTimerWidget != NULL) {
				m_finishTimerWidget->SetTimerListener(0x01000100, 15000.0f, new ui::EventCBListener(OnConnectRetryTimerCb, this));
				m_activeTimerWidget = m_finishTimerWidget;
				m_timerId = 256;
			}
		} else {
			if (m_finishTimerWidget != NULL) {
				m_finishTimerWidget->SetTimerListener(0x01000000, 3000.0f, new ui::EventCBListener(OnRetryDelayTimerCb, this));
				m_activeTimerWidget = m_finishTimerWidget;
				m_timerId = 0x10000;
			}
		}
		m_lastError = ret;
	} else if (m_finishTimerWidget != NULL) {
		m_finishTimerWidget->SetTimerListener(0x01000000, 3000.0f, new ui::EventCBListener(OnRetryDelayTimerCb, this));
		m_activeTimerWidget = m_finishTimerWidget;
		m_timerId = 0x10000;
	}
	++m_connectTryIdx;
	return ret;
}

void WifiAossController::OnRetryDelayTimerCb(SceInt32, ui::Handler *, ui::Event *, void *userData)
{
	((WifiAossController *)userData)->ConnectNextSavedAp();
}

void WifiAossController::OnAossStatusCallback(SceInt32 status)
{
	if (status == 1) {
		if (!m_searchTimedOut)
			m_aossPhase = status;
	} else if (status == 2) {
		if (!m_searchTimedOut)
			m_aossPhase = status;
		thread::RMutex::main_thread_mutex.Lock();
		KillTimerById(1);
		CloseCurrentPage();
		OpenSettingPage();
		thread::RMutex::main_thread_mutex.Unlock();
	}
}

void WifiAossController::OnAossLibStatusCb(SceInt32 status)
{
	if (s_aossInstance != NULL)
		s_aossInstance->OnAossStatusCallback(status);
}

void WifiAossController::OnButtonClick(SceInt32, ui::Handler *self, ui::Event *)
{
	ui::Button *btn = (self != NULL && ((ui::Widget *)self)->IsInherit(ui::Button::TypeName())) ? (ui::Button *)self : NULL;
	if (btn != NULL && sce_paf_strcmp(btn->m_name.GetID().c_str(), kCancelButtonId) == 0) {
		KillTimerById(1);
		CloseCurrentPage();
		if (m_job != NULL)
			m_job->Cancel();
		OpenCancelingPage();
	} else {
		m_dialogId = wifiShowOkCancelDialog(IDParam(0x632B6733u), OnConnectDialogCancelCb, true, this);
		SceCommonGuiDialog_B1BA8D9E(m_dialogId, OnConnectDialogOpenCb, this);
	}
}

void WifiAossController::OnButtonClickCb(SceInt32 type, ui::Handler *self, ui::Event *ev, void *userData)
{
	((WifiAossController *)userData)->OnButtonClick(type, self, ev);
}

SceInt32 WifiAossController::RunSequencer(void)
{
	return wifiAossLibStart((void *)OnAossLibStatusCb, (void *)sce_paf_malloc,
	                        (void *)sce_paf_free, (void *)sce_paf_rand, &m_wep64);
}

SceInt32 WifiAossController::SaveSingleAp(SceInt32 isOverwrite, SceInt32 slotIdx, const char *regPath,
                                          const char *ssid, const char *key, SceInt32 maskBit)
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

	SceInt32 ret = wifiRegSetSsid(regPath, "/WIFI/ssid", ssid);
	if (ret != 0)
		return ret;

	SceSize ssidLen = sce_paf_strlen(ssid);
	sce_paf_memcpy(apInfo.ssid, ssid, ssidLen);
	sce_paf_memcpy(cfg.ssid, ssid, ssidLen);

	char confName[65];
	sce_paf_memset(confName, 0, sizeof(confName));
	sce_paf_memcpy(confName, ssid, ssidLen);
	ret = wifiRegSetStr(regPath, "/COMMON/conf_name", confName);
	if (ret != 0)
		return ret;

	sce_paf_memcpy(apInfo.confName, confName, 65);
	sce_paf_memcpy(cfg.confName, confName, 65);

	SceInt32 sec = 0;
	if (maskBit == 1 || maskBit == 16)
		sec = 1;
	else if (maskBit == 256 || maskBit == 4096)
		sec = 2;

	ret = wifiRegSetInt(regPath, "/WIFI/wifi_security", sec);
	if (ret != 0)
		return ret;

	apInfo.security = sec;
	cfg.wifiSecurity = sec;
	if (sec == 2) {
		ret = wifiRegSetStr(regPath, "/WIFI/wpa_key", key);
		sce_paf_memcpy(cfg.wpaKey, key, 65);
	} else if (sec == 1) {
		ret = wifiRegSetStr(regPath, "/WIFI/wep_key", key);
		sce_paf_memcpy(cfg.wepKey, key, 27);
	}
	if (ret != 0)
		return ret;

	sce_paf_memcpy(apInfo.key, key, sce_paf_strlen(key));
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

SceInt32 WifiAossController::SaveMaskedAps(SceInt32 isOverwrite, SceInt32 count, SceInt32 mask)
{
	SceInt32 saved = 0;
	SceInt32 ret = 0;
	while (saved < count && mask != 0) {
		SceInt32 slotIdx = -1;
		const char *regPath = NULL;
		if (isOverwrite == 0) {
			slotIdx = wifiFindFreeSerialNo();
			if (slotIdx < 0)
				return -1;
			regPath = wifiGetNetRegPath((SceUInt32)slotIdx);
		}

		const char *ssid = NULL;
		const char *key = NULL;
		SceInt32 bit = 0;
		SceInt32 idxSlot = 0;
		if (mask & 0x100) {
			ssid = m_wpaAes.ssid;
			key = m_wpaAes.key;
			bit = 0x100;
			idxSlot = 0;
		} else if (mask & 0x1000) {
			ssid = m_wpaTkip.ssid;
			key = m_wpaTkip.key;
			bit = 0x1000;
			idxSlot = 1;
		} else if (mask & 0x10) {
			ssid = m_wep128.ssid;
			key = m_wep128.key;
			bit = 0x10;
			idxSlot = 2;
		} else if (mask & 1) {
			ssid = m_wep64.ssid;
			key = m_wep64.key;
			bit = 1;
			idxSlot = 3;
		} else {
			break;
		}

		if (isOverwrite == 1) {
			WifiApInfo *existing = wifiFindSavedApBySsid(ssid);
			if (existing == NULL)
				return -1;
			slotIdx = existing->confIndex - 1;
			regPath = existing->regPath;
		}
		ret = wifiRegDeleteDir(regPath);
		if (ret != 0)
			return ret;
		ret = SaveSingleAp(isOverwrite, slotIdx, regPath, ssid, key, bit);
		if (ret != 0)
			return ret;
		m_savedConfIndices[idxSlot] = slotIdx + 1;
		mask ^= bit;
		++saved;
	}
	return ret;
}

SceInt32 WifiAossController::FindExistingSerialNo(void)
{
	SceInt32 serial = 0;
	const char *ssids[4] = { m_wep64.ssid, m_wep128.ssid, m_wpaAes.ssid, m_wpaTkip.ssid };
	for (SceInt32 i = 0; i < 4; ++i) {
		WifiApInfo *ap = wifiFindSavedApBySsid(ssids[i]);
		if (ap != NULL) {
			if (serial != 0 && ap->confSerialNo != 0 && serial != ap->confSerialNo)
				return 0;
			serial = ap->confSerialNo;
		}
	}
	return serial;
}

SceInt32 WifiAossController::ClassifyDuplicates(void)
{
	if (m_newMask & 0x100) {
		SceInt32 dup = wifiCheckSavedApDuplicate(m_wpaAes.ssid, 2, m_wpaAes.key);
		if (dup == 1)
			return -1;
		if (dup == 2) {
			m_newMask ^= 0x100;
			--m_newCount;
			m_dupMask |= 0x100;
			++m_dupCount;
		}
	}
	if (m_newMask & 0x1000) {
		SceInt32 dup = wifiCheckSavedApDuplicate(m_wpaTkip.ssid, 2, m_wpaTkip.key);
		if (dup == 1)
			return -1;
		if (dup == 2 ||
		    (sce_paf_strcmp(m_wpaTkip.ssid, m_wpaAes.ssid) == 0 &&
		     sce_paf_strcmp(m_wpaTkip.key, m_wpaAes.key) == 0)) {
			m_newMask ^= 0x1000;
			--m_newCount;
			m_dupMask |= 0x1000;
			++m_dupCount;
		}
	}
	if (m_newMask & 0x10) {
		SceInt32 dup = wifiCheckSavedApDuplicate(m_wep128.ssid, 1, m_wep128.key);
		if (dup == 1)
			return -1;
		if (dup == 2) {
			m_newMask ^= 0x10;
			--m_newCount;
			m_dupMask |= 0x10;
			++m_dupCount;
		}
	}
	if (m_newMask & 1) {
		SceInt32 dup = wifiCheckSavedApDuplicate(m_wep64.ssid, 1, m_wep64.key);
		if (dup == 1)
			return -1;
		if (dup == 2) {
			m_newMask ^= 1;
			--m_newCount;
			m_dupMask |= 1;
			++m_dupCount;
		}
	}
	return 0;
}

static SceInt32 validateAossUtf8(const char *str, SceInt32 mode)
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

SceInt32 WifiAossController::ValidateCredentials(void)
{
	SceInt32 count = 0;
	if (validateAossUtf8(m_wep64.ssid, 0) == 1 && validateAossUtf8(m_wep64.key, 1) == 1) {
		++count;
		m_newMask |= 1;
	}
	if (validateAossUtf8(m_wep128.ssid, 0) == 1 && validateAossUtf8(m_wep128.key, 1) == 1) {
		++count;
		m_newMask |= 0x10;
	}
	if (validateAossUtf8(m_wpaAes.ssid, 0) == 1 && validateAossUtf8(m_wpaAes.key, 2) == 1) {
		++count;
		m_newMask |= 0x100;
	}
	if (validateAossUtf8(m_wpaTkip.ssid, 0) == 1 && validateAossUtf8(m_wpaTkip.key, 2) == 1) {
		++count;
		m_newMask |= 0x1000;
	}
	return count;
}

void WifiAossController::ShowMaxApErrorDialog(void)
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

void WifiAossController::OnSequencerFinish(SceInt32 result)
{
	CloseCurrentPage();
	if (result < 0) {
		if (result == (SceInt32)0x80412222) {
			m_lastError = result;
			if (m_searchTimedOut) {
				SceUInt32 msgHash = (m_aossPhase == 2) ? 0x4D177A59u : 0x55BE9BF7u;
				wifiShowErrorDialog(IDParam(msgHash), 0, new ErrorDialogHandler(this), NULL);
			} else if (m_onFinish != NULL) {
				m_onFinish(result, m_userData);
			}
			return;
		}
		SceUInt32 msgHash = 0xC51AA4A4u;
		SceInt32 showErr = result;
		switch (result) {
		case (SceInt32)0x80412201: msgHash = 0x55BE9BF7u; showErr = 0; break;
		case (SceInt32)0x80412202: msgHash = 0x4C205C7Au; showErr = 0; break;
		case (SceInt32)0x80412203:
		case (SceInt32)0x80412204:
		case (SceInt32)0x80412205: msgHash = 0xA4A07417u; showErr = 0; break;
		default: break;
		}
		wifiShowErrorDialog(IDParam(msgHash), showErr, new ErrorDialogHandler(this), NULL);
		m_lastError = result;
		return;
	}

	m_newCount = ValidateCredentials();
	if (m_newCount <= 0) {
		wifiShowErrorDialog(IDParam(0x55BE9BF7u), 0, new ErrorDialogHandler(this), NULL);
		m_lastError = -1;
		return;
	}
	if (ClassifyDuplicates() != 0) {
		wifiShowErrorDialog(IDParam(0x97D0D495u), 0, new ErrorDialogHandler(this), NULL);
		m_lastError = -1;
		return;
	}

	SceInt32 freeSlots = 0;
	SceInt32 err = wifiCountFreeApSlots(&freeSlots);
	if (err != 0) {
		wifiShowErrorDialog(IDParam(0xC51AA4A4u), err, new ErrorDialogHandler(this), NULL);
		m_lastError = err;
		return;
	}
	if (m_newCount > freeSlots) {
		ShowMaxApErrorDialog();
		m_lastError = -1;
		return;
	}

	if (m_newCount > 1)
		wifiSetListDirty(true);

	SceInt32 serial = 0;
	if ((SceUInt32)(m_newCount + m_dupCount) > 1) {
		if (m_dupCount > 0)
			serial = FindExistingSerialNo();
		if (m_dupCount == 0 || serial == 0)
			serial = wifiFindFreeSerialNo();
	}
	m_serialNo = serial;

	OpenWaitProgressPage();
	if (SaveMaskedAps(0, m_newCount, m_newMask) == 0 && m_dupCount > 0)
		SaveMaskedAps(1, m_dupCount, m_dupMask);

	SceInt32 cfgCount = 0;
	for (SceInt32 i = 0; i < 4; ++i) {
		if (m_netConfigs[i].confFlag == 1)
			++cfgCount;
	}
	m_lastError = (cfgCount > 0) ? wifiNetCtlNotifyConfigChanged((SceInt32)m_netConfigs, cfgCount) : 0;
}

void WifiAossController::OnInetEvent(SceInt32 eventType, SceInt32)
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
		if (!ctl->m_scanning) {
			ctl->ClearInetHandler();
			ctl->ClearEventHandler();
			OpenSearchingPage();
		}
	} else if (eventType == 4) {
		if (m_started) {
			ctl->ClearInetHandler();
			ctl->ClearEventHandler();
			OpenSearchingPage();
		}
	} else if (eventType == 2 && (m_newCount + m_dupCount) != 0) {
		ctl->m_flags &= ~1;
		KillTimerById(256);
		ctl->GetResult(2, &errCode);
		if (errCode >= 0) {
			if (m_connectTryIdx == 1 || m_reconnectingBest) {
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
			m_lastError = errCode;
			if (m_finishTimerWidget != NULL) {
				m_finishTimerWidget->SetTimerListener(0x01000000, 3000.0f, new ui::EventCBListener(OnRetryDelayTimerCb, this));
				m_activeTimerWidget = m_finishTimerWidget;
				m_timerId = 0x10000;
			}
		}
	}
}

void WifiAossController::OnAdhocEvent(SceInt32 eventType, SceInt32)
{
	if (eventType == 3)
		OpenSearchingPage();
}

void WifiAossController::OnConnectDialogOpen(void)
{
	RegisterNetCtlHandlers();
	if (m_finishTimerWidget != NULL) {
		m_finishTimerWidget->SetTimerListener(0x01001000, 60000.0f, new ui::EventCBListener(OnConnectTotalTimerCb, this));
		m_activeTimerWidget = m_finishTimerWidget;
		m_timerId = 4096;
	}
	ConnectNextSavedAp();
}

SceInt32 WifiAossController::OnConnectDialogOpenCb(SceInt32, void *userData)
{
	((WifiAossController *)userData)->OnConnectDialogOpen();
	return 0;
}

void WifiAossController::OnConnectDialogCancel(SceInt32 dialogId)
{
	KillTimerById(4096);
	KillTimerById(256);
	KillTimerById(0x10000);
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

void WifiAossController::OnConnectDialogCancelCb(SceInt32 dialogId, SceInt32, void *userData)
{
	((WifiAossController *)userData)->OnConnectDialogCancel(dialogId);
}

void WifiAossController::OnErrorDialogClose(SceInt32 dialogId)
{
	wifiCloseDialog(dialogId);
	CloseCurrentPage();
	if (m_onFinish != NULL)
		m_onFinish(m_lastError, m_userData);
}

WifiAossController *wifiAossCreate(void)
{
	return new WifiAossController();
}

void wifiAossStart(WifiAossController *ctrl, void (*onFinish)(SceInt32, void *), void *userData)
{
	if (ctrl != NULL)
		ctrl->Start(onFinish, userData);
}

void wifiAossDestroy(WifiAossController *ctrl)
{
	delete ctrl;
}
