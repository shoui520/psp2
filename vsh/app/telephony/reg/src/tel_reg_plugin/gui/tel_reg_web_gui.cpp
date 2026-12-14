/*
 * tel_reg_web_gui.cpp: TelRegWebGui (3.650.011-CEX: 0x810164F0..0x810191DB).
 */
#define TEL_OBSERVABLE_IMPL_NOINLINE_CTOR
#include <stddef.h>
#include <plugin.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <graphics/surface/surface.h>
#include <graphics/text/text_style.h>
#include <inputdevice/inputdevice.h>
#include <inputdevice/pad.h>
#include <math/using_vectormath/v2.h>
#include <math/using_vectormath/v4.h>
#include <rtc/rtc.h>
#include <std/stdlib.h>
#include <thread/thread.h>
#include <timer/timer.h>
#include <url/url.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_plane.h>
#include <widget/w_progress_bar.h>
#include <widget/w_text.h>
#include "tel_net_ctrl_adapter.h"
#include "tel_shell_service_client_wrapper_factory.h"
#include "tel_reg_gui_action.h"
#include "tel_reg_web_gui.h"

namespace telephony {
namespace reg {
namespace gui {

using telephony::gui::common::TelNetCtrlAdapter;
using telephony::gui::common::TelNetKeepAliveTimer;
using telephony::gui::common::TelShellServiceClientWrapperFactory;

namespace {

/* the page's templates, opened into the page: the web view and its buttons, then the
   progress base over it and the close button */
const uint32_t kWebTemplate = 0xFDEC5602;
const uint32_t kProgressTemplate = 0x4E8728C4;

/* the web template's widgets */
const uint32_t kWebBase = 0x63F09BDF;
const uint32_t kWebView = 0x7463A649;
const uint32_t kReloadButton = 0x2FA59615;
const uint32_t kForwardButton = 0x04874CFB;
const uint32_t kBackButton = 0x23561E59;
const uint32_t kExitButton = 0xF5159B74;
const uint32_t kTitleBar = 0xF7698DA2;

/* the progress template's widgets */
const uint32_t kProgressBase = 0x800B8EAC;
const uint32_t kProgressText = 0x00BEB3ED;
const uint32_t kLoadingBar = 0xDAF85657;
const uint32_t kCloseButton = 0x23057793;

/* the reload-or-stop button's icons, and the cursor's two (each given as the arrow and as
   the hand) */
const uint32_t kStopIcon = 0x6FDCE1CD;
const uint32_t kReloadIcon = 0xB41D0001;
const uint32_t kCursorTexture = 0xEF2234AD;
const uint32_t kCursorAltTexture = 0xB8DF0862;

/* the message the exit button shows */
const uint32_t kExitMessage = 0x35F4C5F6;

/* the buttons the cursor takes from the user */
const uint32_t kPageButtons[] = {
	kReloadButton,
	kForwardButton,
	kBackButton,
	kExitButton
};

/* the page's one job: its URL opened */
const uint32_t kOpenUrlJob = 0;

/* the load error that is no error */
const int kLoadErrorIgnored = -2143088523;	/* 0x80431075 */

/* the progress text's colour */
const float kProgressTextGray = 0.4f;
const float kProgressTextAlpha = 1.0f;

/* the bar's animation, its step on its timer, and when it stops stepping */
const float kBarAnimTime = 1000.0f;
const float kBarFinishTime = 200.0f;
const float kBarInterval = 1000.0f;
const float kBarShowTime = 200.0f;
const float kBarStepLimit = 99.0f;
const float kBarStep = 1.0f;
const float kBarStartValue = 50.0f;
/* the bar's share of each network tried, and of the try under way */
const uint32_t kBarMaxPerNetwork = 100;
const float kBarValuePerTry = 100.0f;

/* how the page comes in once loaded, and the progress base goes out */
const float kWebBaseShowTime = 500.0f;
const float kWebBaseShowDelay = 800.0f;
const float kProgressBaseHideTime = 300.0f;
const float kProgressBaseHideDelay = 500.0f;
const float kCloseButtonShowTime = 200.0f;

/* the sticks: their dead zone, the scroll's speed, its fast speed after a time at the edge
   (us), and the ticks counted */
const int32_t kStickDeadZone = 37;
const float kScrollDivisor = 12.0f;
const float kScrollFastFactor = 3.0f;
const paf::rtc::Tick kScrollFastDelay = 1800000;
const int32_t kScrollTickLimit = 530000;
const int32_t kCursorTickCycle = 4;
const uint16_t kStickMax = 255;

/* the web view's cursor modes */
const int kCursorModeOff = 0;
const int kCursorModeOn = 1;

paf::IDParam s_pageId(TEL_REG_GUI_ID_WEB);

/* the page adds its handlers once its templates are open */
TelRegWebGui::EventHandler s_eventTable[] = {
	{ 0, 0, NULL, NULL }
};

} /* namespace */

/* the page's child with the hash, when it is a T */
#define TEL_REG_WEB_FIND_WIDGET(T, hash)                                                    \
	(FindWidget((hash), 0) != NULL &&                                                 \
	 FindWidget((hash), 0)->IsInherit(T::TypeName())                                  \
	 ? static_cast<T *>(FindWidget((hash), 0))                                       \
	 : NULL)

float TelRegWebGui::LoadingInfo::weight = 0.0f;

/* 0x810164F0 */
void TelRegWebGui::LoadingInfo::Initialize(paf::ui::ProgressBar *bar, uint32_t count,
					    int32_t mode)
{
	progress = bar;
	this->count = count;
	this->mode = mode;
	Reset();
	if (mode == 1) {
		progress->SetLabelMode(paf::ui::ProgressBar::LABEL_MODE_PERCENTAGE);
		progress->SetBarAnim(kBarAnimTime, paf::Timer::FUNC_SINE_INOUT);
		progress->SetValue(kBarStartValue, true);
	}
	progress->SetMaxValue((float)((this->count + 1) * kBarMaxPerNetwork));
}

/* 0x8101657A */
void TelRegWebGui::LoadingInfo::Stop()
{
	progress->KillIntervalEvent(0);
}

/* 0x8101658A */
void TelRegWebGui::LoadingInfo::Start()
{
	if (progress == NULL)
		return;
	if (mode == 0) {
		Reset();
		progress->SetValue(0.0f, false);
		progress->SetValue(value, true);
		progress->Show(0xFF, new paf::Timer(kBarShowTime), NULL, 0.0f);
		progress->SetBarAnim(kBarAnimTime, paf::Timer::FUNC_SINE_INOUT);
	}
	progress->SetIntervalEvent(0, kBarInterval, OnTimer, this);
	started = true;
	progress->SetValue(value, true);
}

/* 0x810166FA */
void TelRegWebGui::LoadingInfo::Finish()
{
	progress->SetBarAnim(kBarFinishTime, paf::Timer::FUNC_SINE_INOUT);
	progress->SetValue(progress->GetMaxValue(), true);
	progress->KillIntervalEvent(0);
	if (mode == 0)
		progress->Hide(0xFF, new paf::Timer(kBarFinishTime), NULL, kBarFinishTime);
}

/* 0x81016808 */
void TelRegWebGui::LoadingInfo::SetProgress(float value)
{
	current = value > current ? value : current;

	float diff = current - previous;

	this->value += diff * GetWeight();
	if (started)
		progress->SetValue(this->value, true);
	previous = current;
}

/* 0x810168BE */
void TelRegWebGui::LoadingInfo::NextTry()
{
	value += (kBarValuePerTry - current) * GetWeight();
	tryCount++;
	current = 0.0f;
	previous = 0.0f;
	if (started)
		progress->SetValue(value, true);
}

/* 0x8101696C */
TelRegWebGui::TelRegWebGui()
	: telephony::gui::common::TelObservableImpl<TelRegGuiPage>("SceTelRegWebGui"),
	  m_browserReady(false), m_loading(false), m_webview(NULL), m_button(NULL),
	  m_closeButton(NULL), m_webBase(NULL), m_progressBase(NULL), m_param(false),
	  m_loaded(false), m_keepAlive(NULL), m_scrollStart(0), m_scrollFast(0),
	  m_cursorTicks(0), m_scrollTicks(0)
{
}

/* 0x81016A36 */
TelRegWebGui::~TelRegWebGui()
{
	delete m_keepAlive;
	m_keepAlive = NULL;
}

/* 0x81016B2A */
uint32_t TelRegWebGui::GetOperatorProfileCount()
{
	TelephonyResult ret;
	TelObjectList<TelOperatorProfile> profiles;
	TelObjectList<TelOperatorProfile> filtered;
	int billingPlan;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->GetOperatorProfileList(0,
		&profiles);
	if (ret.GetCode() != TEL_OK)
		return 0;
	ret = TelShellServiceClientWrapperFactory::GetInstance()->GetBillingPlan(&billingPlan);
	if (ret.GetCode() != TEL_OK)
		return 0;
	TelOperatorProfileUtil::FilterByBillingPlan(billingPlan, &profiles, &filtered);
	return filtered.size();
}

/* 0x81016D42 */
void TelRegWebGui::ClearState()
{
	m_loaded = false;
	m_loading = false;
	m_browserReady = false;
	m_error = 0;
	m_webview = NULL;
	m_button = NULL;
	m_webBase = NULL;
	m_progressBase = NULL;
}

/* 0x81016D66 */
void TelRegWebGui::Open(void *param)
{
	ClearState();
	m_param = static_cast<TelRegWebGuiParam *>(param)->m_useDebugSettings;

	uint32_t count = GetOperatorProfileCount();

	paf::thread::SyncCall::main_thread_synccall.Call(OpenWebViewCallback, this);
	paf::thread::RMutex::main_thread_mutex.Lock();
	m_loadingInfo.Initialize(
		TEL_REG_FIND_CHILD(paf::ui::ProgressBar, m_progressBase, kLoadingBar), count, 1);
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

/* 0x81016F66 */
void TelRegWebGui::Close()
{
	CancelJob(kOpenUrlJob);
	paf::thread::RMutex::main_thread_mutex.Lock();
	m_loadingInfo.progress->KillIntervalEvent(0);
	delete m_keepAlive;
	m_keepAlive = NULL;
	if (m_webview != NULL)
		m_webview->Stop();
	DeleteEventHandler(m_scene, paf::IDParam(kReloadButton));
	DeleteEventHandler(m_scene, paf::IDParam(kForwardButton));
	DeleteEventHandler(m_scene, paf::IDParam(kBackButton));
	DeleteEventHandler(m_scene, paf::IDParam(kExitButton));
	DeleteEventHandler(m_scene, paf::IDParam(kCloseButton));
	ClosePage();
	m_browserReady = false;
	m_loading = false;
	m_error = 0;
	m_webview = NULL;
	m_button = NULL;
	m_webBase = NULL;
	m_progressBase = NULL;
	m_loaded = false;
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

/* 0x810171EC */
void TelRegWebGui::Update(void *param)
{
	m_url = static_cast<TelRegWebGuiParam *>(param)->m_url;
	if (m_url.length() == 0)
		m_loadingInfo.NextTry();
	else if (m_browserReady)
		AddJob(kOpenUrlJob);
}

/* 0x8101721A */
void TelRegWebGui::OnInit(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
			  void *userdata)
{
	AddEventHandler(m_scene, paf::IDParam(kCloseButton), paf::ui::ButtonBase::CB_BTN_DECIDE,
		&TelRegWebGui::OnActivateEvent, NULL);
	AddEventHandler(m_scene, paf::IDParam(kReloadButton), paf::ui::ButtonBase::CB_BTN_DECIDE,
		&TelRegWebGui::OnReloadOrStop, NULL);
	AddEventHandler(m_scene, paf::IDParam(kForwardButton), paf::ui::ButtonBase::CB_BTN_DECIDE,
		&TelRegWebGui::OnForward, NULL);
	AddEventHandler(m_scene, paf::IDParam(kBackButton), paf::ui::ButtonBase::CB_BTN_DECIDE,
		&TelRegWebGui::OnBack, NULL);
	AddEventHandler(m_scene, paf::IDParam(kExitButton), paf::ui::ButtonBase::CB_BTN_DECIDE,
		&TelRegWebGui::OnExit, NULL);
}

/* 0x810174B4 */
void TelRegWebGui::OnReloadOrStop(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
				  void *userdata)
{
	if (m_loading)
		m_loading = !m_webview->Stop();
	else
		m_loading = m_webview->Reload() != 0;
}

/* 0x810174EC */
void TelRegWebGui::OnForward(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
			     void *userdata)
{
	m_webview->GoForward();
}

/* 0x810174F8 */
void TelRegWebGui::OnBack(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
			  void *userdata)
{
	m_webview->GoBack();
}

/* 0x81017504 */
void TelRegWebGui::OnExit(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
			  void *userdata)
{
	CommonGuiLayoutDialogParam param;

	param.resourcePlugin = GetPlugin();
	param.wait = true;
	param.layout = SceCommonGuiDialog_AF75CA6D;
	param.text = GetPlugin()->GetString(paf::IDParam(kExitMessage));
	SceCommonGuiDialog_CCFCD9A6(&param);
	if (m_webview != NULL)
		m_webview->Stop();

	TelEventInfo exit(TEL_REG_GUI_EVENT_TO_EXIT, -1, -1);

	NotifyObservers(exit);
}

/* 0x81017694 */
void TelRegWebGui::OnActivateEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
				   void *userdata)
{
	if (m_webview != NULL)
		m_webview->Stop();
	TelNetCtrlAdapter::GetInstance()->Abort();
	TelShellServiceClientWrapperFactory::GetInstance()->Abort();

	TelEventInfo canceled(TEL_REG_GUI_EVENT_CANCELED, -1, -1);

	NotifyObservers(canceled);
}

/* 0x8101770E */
void TelRegWebGui::SetButtonsEnabled(bool enabled)
{
	for (uint32_t i = 0; i < sizeof(kPageButtons) / sizeof(kPageButtons[0]); ++i) {
		paf::ui::Button *button = TEL_REG_WEB_FIND_WIDGET(paf::ui::Button, kPageButtons[i]);

		if (button != NULL)
			button->EnableFocusEvent(enabled);
	}
}

/* 0x81017784 */
paf::ui::Widget *TelRegWebGui::FindWidget(uint32_t id, int32_t flags)
{
	return m_scene->FindChild(paf::IDParam(id), flags);
}

/* 0x8101780C */
void TelRegWebGui::OnWebviewInit(paf::ui::WebViewPageListener *listener)
{
	if (m_webview == NULL)
		return;
	m_webview->SetSetting1031(true);
	m_webview->m_listener = listener;

	paf::intrusive_ptr<paf::graph::Surface> arrow =
		GetPlugin()->GetTexture(paf::IDParam(kCursorTexture));
	paf::intrusive_ptr<paf::graph::Surface> arrowAlt =
		GetPlugin()->GetTexture(paf::IDParam(kCursorAltTexture));
	paf::intrusive_ptr<paf::graph::Surface> hand =
		GetPlugin()->GetTexture(paf::IDParam(kCursorTexture));
	paf::intrusive_ptr<paf::graph::Surface> handAlt =
		GetPlugin()->GetTexture(paf::IDParam(kCursorAltTexture));

	m_webview->SetCursorTextures(arrow, arrowAlt, hand, handAlt, paf::math::v2(0.0f, 0.0f));
	m_webview->Start();
}

/* 0x81017A8A */
void TelRegWebGui::OnPageReset(paf::ui::WebView *view)
{
	m_loading = true;
	m_button->SetTexture(GetPlugin()->GetTexture(paf::IDParam(kStopIcon)));
	m_loadingInfo.Start();
	m_error = 0;
}

/* 0x81017B52 */
bool TelRegWebGui::IsLoadFailed(int state)
{
	bool failed;

	switch (state) {
	case 1:
		failed = true;
		break;
	case 4:
		failed = true;
		break;
	case 5:
		failed = true;
		break;
	default:
		failed = false;
		break;
	}
	return failed;
}

/* 0x81017B6C */
void TelRegWebGui::OnLoadFinished(paf::ui::WebView *view, int state)
{
	if (m_loadingInfo.progress != NULL)
		m_loadingInfo.progress->KillIntervalEvent(0);
	if (!m_loaded) {
		bool failed = IsLoadFailed(state);

		if (m_error != 0 || failed) {
			TelEventInfo info(TEL_REG_GUI_EVENT_WEB_REGISTRATION_FAILED, -1, -1);

			NotifyObservers(info);
			return;
		}
	}
	if (!m_loaded) {
		InitLoadingInfo();
		m_loaded = true;
	}
	m_loading = false;
	m_keepAlive = new (telGetAllocator()) TelNetKeepAliveTimer();
	m_webBase->Show(0xFF, new paf::Timer(kWebBaseShowTime), NULL, kWebBaseShowDelay);
	m_progressBase->Hide(0xFF, new paf::Timer(kProgressBaseHideTime), NULL,
		kProgressBaseHideDelay);
	m_loadingInfo.Finish();
	m_button->SetTexture(GetPlugin()->GetTexture(paf::IDParam(kReloadIcon)));

	paf::ui::Button *forward = TEL_REG_WEB_FIND_WIDGET(paf::ui::Button, kForwardButton);
	paf::ui::Button *back = TEL_REG_WEB_FIND_WIDGET(paf::ui::Button, kBackButton);

	if (forward != NULL && back != NULL) {
		if (view->m_canGoBack)
			back->Enable(false);
		else
			back->Disable(false);
		if (view->m_canGoForward)
			forward->Enable(false);
		else
			forward->Disable(false);
	}

	TelEventInfo finished(TEL_REG_GUI_EVENT_WEB_REGISTRATION_FINISHED, -1, -1);

	NotifyObservers(finished);
}

/* 0x81017F30 */
void TelRegWebGui::OnLoadFailed(paf::ui::WebView *view, int error, const paf::common::String &url)
{
	if (error != kLoadErrorIgnored)
		m_error = error;
}

/* 0x81017F42 */
void TelRegWebGui::OnLoadCommitted(paf::ui::WebView *view)
{
}

/* 0x81017F44 */
void TelRegWebGui::OnPageLayout(paf::ui::WebView *view)
{
	view->SetImeText(0, paf::string(""));
	m_browserReady = true;
	if (m_url.length() != 0)
		AddJob(kOpenUrlJob);
	m_loadingInfo.Start();
	if (m_loadingInfo.progress != NULL)
		m_loadingInfo.progress->KillIntervalEvent(0);
	if (m_closeButton != NULL)
		m_closeButton->Show(0xFF, new paf::Timer(kCloseButtonShowTime), NULL, 0.0f);
}

/* 0x81018080 */
void TelRegWebGui::OnLoadProgress(paf::ui::WebView *view, int progress)
{
	m_loadingInfo.SetProgress((float)progress);
}

/* 0x81018092 */
void TelRegWebGui::OnTitleChanged(paf::ui::WebView *view, const paf::common::String &title)
{
}

/* 0x81018094 */
void TelRegWebGui::OnUrlChanged(paf::ui::WebView *view, const paf::Url &url)
{
}

/* 0x81018096 */
void TelRegWebGui::OnEvent8(paf::ui::WebView *view, int arg)
{
}

/* 0x81018098 */
void TelRegWebGui::LoadUrl(paf::ui::WebView *view, const paf::Url &url)
{
	view->LoadUrl(url);
}

/* 0x810180A4 */
void TelRegWebGui::OnCloseWindow(paf::ui::WebView *view)
{
	view->Hide(0xFF, NULL, NULL, 0.0f);

	paf::ui::Button *exit = TEL_REG_WEB_FIND_WIDGET(paf::ui::Button, kExitButton);

	if (exit != NULL)
		exit->DoButtonEvent(paf::ui::ButtonBase::CB_BTN_DECIDE, NULL);
}

/* 0x8101814E */
int32_t TelRegWebGui::RunJob(uint32_t jobId)
{
	if (jobId != kOpenUrlJob)
		return 0;
	return OpenPageUrl(jobId);
}

/* 0x81018160 */
int32_t TelRegWebGui::OpenPageUrl(uint32_t jobId)
{
	if (IsJobCanceled(jobId))
		return 0;
	paf::thread::RMutex::main_thread_mutex.Lock();
	if (m_webview != NULL) {
		paf::Url url(m_url);

		m_webview->LoadUrl(url);
	}
	paf::thread::RMutex::main_thread_mutex.Unlock();
	return 0;
}

/* 0x810181CA */
void TelRegWebGui::OnJobFinished(int32_t result, uint32_t jobId)
{
}

/* 0x810181CC */
const TelRegWebGui::EventHandler *TelRegWebGui::GetEventTable()
{
	return s_eventTable;
}

/* 0x810181D6 */
TelRegWebGui *TelRegWebGui::GetEventTarget()
{
	return this;
}

/* 0x810181D8 */
int32_t TelRegWebGui::OpenWebView(void *arg)
{
	OpenPage();

	int32_t ret = GetPlugin()->TemplateOpen(m_scene, paf::IDParam(kWebTemplate),
		paf::Plugin::TemplateOpenParam());

	if (ret == SCE_OK) {
		m_webBase = TEL_REG_FIND_CHILD(paf::ui::Plane, m_scene, kWebBase);
		m_webview = TEL_REG_FIND_CHILD(paf::ui::WebView, m_scene, kWebView);
		m_button = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kReloadButton);
	}
	ret = GetPlugin()->TemplateOpen(m_scene, paf::IDParam(kProgressTemplate),
		paf::Plugin::TemplateOpenParam());
	if (ret == SCE_OK) {
		m_progressBase = TEL_REG_FIND_CHILD(paf::ui::Plane, m_scene, kProgressBase);

		paf::ui::Text *text = TEL_REG_FIND_CHILD(paf::ui::Text, m_progressBase, kProgressText);

		if (text != NULL) {
			text->SetStyleAttribute(paf::graph::TextStyleAttribute_Color, 0, 0,
				paf::math::v4(kProgressTextGray, kProgressTextGray, kProgressTextGray,
					kProgressTextAlpha));
			text->SetStyleAttribute(paf::graph::TextStyleAttribute_Bold, 0, 0, true);
		}
		m_closeButton = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kCloseButton);
		if (m_closeButton != NULL)
			m_closeButton->Hide(0xFF, NULL, NULL, 0.0f);
	}
	m_webBase->Hide(0xFF, NULL, NULL, 0.0f);
	OnWebviewInit(this);
	return 0;
}

/* 0x81018C32 */
paf::IDParam TelRegWebGui::GetPageId() const
{
	return s_pageId;
}

/* 0x81018C5A */
void TelRegWebGui::InitLoadingInfo()
{
	m_loadingInfo.Finish();
	m_loadingInfo.progress->KillIntervalEvent(0);
	m_loadingInfo.Initialize(TEL_REG_FIND_CHILD(paf::ui::ProgressBar, m_scene, kTitleBar), 0,
		0);
}

/* 0x81018E0A */
void TelRegWebGui::OnAnalogInput(const paf::inputdevice::Data *data)
{
	const paf::inputdevice::pad::Data *pad = data->m_pad_data;
	const paf::inputdevice::pad::Data *padPre = data->m_pad_data_pre;
	bool xAtEdge = false;
	bool yAtEdge = false;

	if (pad->lx >= kStickMax)
		xAtEdge = true;
	if (pad->lx <= 0)
		xAtEdge = true;
	if (pad->ly >= kStickMax)
		yAtEdge = true;
	if (pad->ly <= 0)
		yAtEdge = true;

	/* square toggles the cursor, which takes the buttons from the user */
	if (pad->buttons == paf::inputdevice::pad::Data::PAD_DISPLAY &&
	    pad->buttons != padPre->buttons && m_webview != NULL) {
		bool enable = false;

		if (m_webview->m_cursorMode == kCursorModeOn) {
			enable = true;
			m_webview->SetCursorMode(kCursorModeOff);
		} else {
			m_webview->SetCursorMode(kCursorModeOn);
		}
		SetButtonsEnabled(enable);
	}

	float lx = 0.0f;

	if (sce_paf_abs(pad->lx - paf::inputdevice::pad::Data::STICK_CENTER) >= kStickDeadZone)
		lx = (float)(pad->lx - paf::inputdevice::pad::Data::STICK_CENTER);

	float ly = 0.0f;

	if (sce_paf_abs(pad->ly - paf::inputdevice::pad::Data::STICK_CENTER) >= kStickDeadZone)
		ly = (float)(pad->ly - paf::inputdevice::pad::Data::STICK_CENTER);

	float rx = 0.0f;

	if (sce_paf_abs(pad->rx - paf::inputdevice::pad::Data::STICK_CENTER) >= kStickDeadZone)
		rx = (float)(pad->rx - paf::inputdevice::pad::Data::STICK_CENTER);

	float ry = 0.0f;

	if (sce_paf_abs(pad->ry - paf::inputdevice::pad::Data::STICK_CENTER) >= kStickDeadZone)
		ry = (float)(pad->ry - paf::inputdevice::pad::Data::STICK_CENTER);

	/* without the cursor the left stick scrolls the page, faster after a time at the edge */
	if (m_webview->m_cursorMode == kCursorModeOff) {
		if (lx != 0.0f || ly != 0.0f) {
			paf::rtc::Tick now;

			paf::rtc::GetCurrentTick(&now);
			if (m_scrollStart == 0)
				m_scrollStart = now;
			if (m_scrollTicks < kScrollTickLimit)
				m_scrollTicks++;
			if (m_scrollTicks == 1) {
				if (m_webview != NULL) {
					paf::math::v2 focus = m_webview->GetViewFocus();

					m_webview->SetViewFocus(
						paf::math::v2(focus.extract_x() + lx / kScrollDivisor,
							focus.extract_y() - ly / kScrollDivisor),
						NULL, true, true);
				}
			} else {
				float speed = 1.0f;

				if (xAtEdge || yAtEdge) {
					if (m_scrollFast == 0)
						m_scrollFast = now;
					if (now - m_scrollFast > kScrollFastDelay)
						speed = kScrollFastFactor;
				} else {
					m_scrollFast = 0;
				}
				lx *= speed;
				ly *= speed;
				if (m_webview != NULL) {
					paf::math::v2 focus = m_webview->GetViewFocus();

					m_webview->SetViewFocus(
						paf::math::v2(focus.extract_x() + lx / kScrollDivisor,
							focus.extract_y() - ly / kScrollDivisor),
						NULL, true, true);
				}
			}
		} else {
			m_scrollTicks = 0;
			m_scrollStart = 0;
			m_scrollFast = 0;
		}
	}

	if (rx != 0.0f || ry != 0.0f) {
		m_cursorTicks++;
		if (m_cursorTicks >= kCursorTickCycle)
			m_cursorTicks = 1;
	} else {
		m_cursorTicks = 0;
	}
}

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
