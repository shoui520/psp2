/*
 * tel_reg_web_gui_for_init.cpp: TelRegWebGuiForInit (3.650.011-CEX: 0x81019694..0x8101ABC7).
 */
#include <stddef.h>
#include <plugin.h>
#include <thread/thread.h>
#include <url/url.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_plane.h>
#include <widget/w_progress_bar.h>
#include "tel_shell_service_client_wrapper.h"
#include "tel_shell_service_client_wrapper_factory.h"
#include "tel_reg_gui_action_init_base.h"
#include "tel_reg_gui_page_transition.h"
#include "tel_reg_web_gui_for_init.h"

namespace telephony {
namespace reg {
namespace gui {

using telephony::gui::common::TelShellServiceClientWrapperFactory;

namespace {

/* the setup's templates: the web view and its buttons, then the progress base over it and
   the close button */
const uint32_t kWebTemplate = 0xF4888BB3;
const uint32_t kProgressTemplate = 0x77F98322;

/* the web template's widgets */
const uint32_t kWebBase = 0xED3DEB02;
const uint32_t kWebView = 0xB2271E45;
const uint32_t kReloadButton = 0xA0966AA5;
const uint32_t kForwardButton = 0xE54FB601;
const uint32_t kBackButton = 0x7040D923;
const uint32_t kExitButton = 0xD54CDB5F;

/* the progress template's widgets */
const uint32_t kProgressBase = 0xB0184CDE;
const uint32_t kCloseButton = 0xFAC6AEA3;

/* the base page's buttons, as the base page asks for them */
const uint32_t kBaseReloadButton = 0x2FA59615;
const uint32_t kBaseForwardButton = 0x04874CFB;
const uint32_t kBaseBackButton = 0x23561E59;
const uint32_t kBaseExitButton = 0xF5159B74;

/* the loading bar, and the bar it hands over to once the first page is in */
const uint32_t kLoadingBar = 0xDAF85657;
const uint32_t kTitleBar = 0xAA9D7266;

/* the page's one job: its URL opened */
const uint32_t kOpenUrlJob = 0;

/* the page's slide: forward, or the way back */
const int32_t kWayForward = 1;
const int32_t kWayBack = 2;

} /* namespace */

/* 0x81019694 */
TelRegWebGuiForInit::TelRegWebGuiForInit()
	: m_mutex("SceTelRegWebGuiForInitMutex", 0),
	  m_cond(m_mutex, "SceTelRegWebGuiForInitCond"), m_way(kWayForward)
{
}

/* 0x81019738 */
TelRegWebGuiForInit::~TelRegWebGuiForInit()
{
}

/* 0x810197EA */
void TelRegWebGuiForInit::Open(void *param)
{
	ClearState();
	m_param = static_cast<TelRegWebGuiParam *>(param)->m_useDebugSettings;

	uint32_t count = GetOperatorProfileCount();

	paf::thread::SyncCall::main_thread_synccall.Call(OpenWebViewCallback, this);
	paf::thread::RMutex::main_thread_mutex.Lock();
	m_loadingInfo.Initialize(
		TEL_REG_FIND_CHILD(paf::ui::ProgressBar, m_progressBase, kLoadingBar), count, 1);
	paf::thread::RMutex::main_thread_mutex.Unlock();

	m_mutex.Lock();
	m_cond.Wait(0);
	m_mutex.Unlock();
}

/* 0x810199FE */
void TelRegWebGuiForInit::Close()
{
	CancelJob(kOpenUrlJob);
	TelShellServiceClientWrapperFactory::GetInstance()->SetRegistrationAppNetMode(false);
	s_transition.BackgroundOut(m_way);
	TelRegGuiPageTransition::SlideOut(m_way, m_scene, OnSlideOutFinished, this);

	m_mutex.Lock();
	m_cond.Wait(0);
	m_mutex.Unlock();

	paf::thread::RMutex::main_thread_mutex.Lock();
	GetPlugin()->Notify(TEL_REG_INIT_NOTIFY_WEB_CLOSING);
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
	ClearState();
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

/* 0x81019CC4 */
paf::ui::Widget *TelRegWebGuiForInit::FindWidget(uint32_t id, int32_t flags)
{
	switch (id) {
	case kBaseExitButton:
		id = kExitButton;
		break;
	case kBaseReloadButton:
		id = kReloadButton;
		break;
	case kBaseBackButton:
		id = kBackButton;
		break;
	case kBaseForwardButton:
		id = kForwardButton;
		break;
	default:
		break;
	}
	return TelRegWebGui::FindWidget(id, flags);
}

/* 0x81019D24 */
int32_t TelRegWebGuiForInit::OpenPageUrl(uint32_t jobId)
{
	if (IsJobCanceled(jobId))
		return 0;
	TelShellServiceClientWrapperFactory::GetInstance()->SetRegistrationAppNetMode(true);
	paf::thread::RMutex::main_thread_mutex.Lock();
	if (m_webview != NULL) {
		paf::Url url(m_url);

		m_webview->LoadUrl(url);
	}
	paf::thread::RMutex::main_thread_mutex.Unlock();
	return 0;
}

/* 0x81019DA4 */
void TelRegWebGuiForInit::OnInit(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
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

/* 0x8101A03E */
void TelRegWebGuiForInit::OnActivateEvent(int32_t type, paf::ui::Handler *self,
					  paf::ui::Event *event, void *userdata)
{
	m_way = kWayBack;
	TelRegWebGui::OnActivateEvent(type, self, event, userdata);
}

/* 0x8101A054 */
void TelRegWebGuiForInit::OnExit(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
				 void *userdata)
{
	if (m_webview != NULL)
		m_webview->Stop();
	m_way = kWayForward;

	TelEventInfo exit(TEL_REG_GUI_EVENT_TO_EXIT, -1, -1);

	NotifyObservers(exit);
}

/* 0x8101A0AE */
void TelRegWebGuiForInit::OnLoadFinished(paf::ui::WebView *view, int state)
{
	if (state == 0)
		GetPlugin()->Notify(TEL_REG_INIT_NOTIFY_WEB_LOADED);
	TelRegWebGui::OnLoadFinished(view, state);
}

/* 0x8101A0D0 */
void TelRegWebGuiForInit::InitLoadingInfo()
{
	m_loadingInfo.Finish();
	m_loadingInfo.Stop();
	m_loadingInfo.Initialize(TEL_REG_FIND_CHILD(paf::ui::ProgressBar, m_scene, kTitleBar), 0,
		0);
}

/* 0x8101A27A */
int32_t TelRegWebGuiForInit::OpenWebView(void *arg)
{
	int32_t way = s_transition.m_direction;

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
		m_closeButton = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kCloseButton);
		if (m_closeButton != NULL)
			m_closeButton->Hide(0xFF, NULL, NULL, 0.0f);
	}
	m_webBase->Hide(0xFF, NULL, NULL, 0.0f);
	OnWebviewInit(this);
	m_cond.Cancel();
	s_transition.PageIn(m_scene, way, OnPageInFinished, this);
	return 0;
}

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
