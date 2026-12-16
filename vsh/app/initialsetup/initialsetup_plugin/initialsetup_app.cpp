/*
 * initialsetup_app: wizard page stack, panel/trail transitions, footer coordination, and
 * finish-thread dispatch for initialsetup_plugin (0x8100a63e..0x8100ccb4).
 */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <common/shared_ptr.h>
#include <graphics/drawobj/custom_trail.h>
#include <graphics/drawobj/draw_obj.h>
#include <graphics/drawobj/effect_path.h>
#include <graphics/drawobj/panel_obj.h>
#include <inputdevice/inputdevice.h>
#include <job/job.h>
#include <math/using_vectormath/v2.h>
#include <math/using_vectormath/v4.h>
#include <plugin.h>
#include <timer/timer.h>
#include <framework.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <widget/w_plane.h>
#include <widget/w_scene.h>
#include "initialsetup_plugin.h"
#include "initialsetup_pages.h"

using namespace paf;

namespace {

const char *const kPageBaseName = "page_base";
const char *const kFooterButtonBack = "footer_button_back";
const char *const kFooterButtonProceed = "footer_button_proceed";
const char *const kFooterButtonOk = "footer_button_ok";

const math::v4 kSlideLeftPos(-960.0f, 27.0f, 0.0f, 0.0f);
const math::v4 kSlideRightPos(960.0f, 27.0f, 0.0f, 0.0f);
const math::v4 kPanelCenterPos(0.0f, 27.0f, 0.0f, 0.0f);
const math::v4 kPanelSize(760.0f, 430.0f, 6.0f, 0.0f);
const math::v2 kPanelEdge(12.0f, 12.0f);
const math::v2 kPanelPair(0.54f, 0.63f);

InitialSetupApp *g_instance = NULL;
graph::DrawStyle g_panelDrawStyle;

class FinishJobItem : public job::JobItem {
public:
	FinishJobItem() : job::JobItem("InitialSetupFinishThread", NULL)
	{
	}
	virtual ~FinishJobItem()
	{
	}
	virtual int32_t Run()
	{
		setInitializeFlag(1);
		return 0;
	}
	virtual void Finish(int32_t result)
	{
		if (result != 0)
			logRegMgrError(result);
	}
};

} /* namespace */

InitialSetupApp::InitialSetupApp()
	: m_pages(),
	  m_history(),
	  m_footer(NULL),
	  m_basePlane(NULL),
	  m_background(),
	  m_bgPlane(NULL),
	  m_callback(NULL),
	  m_userdata(NULL),
	  m_mode(0),
	  m_locale(static_cast<Locale>(-1)),
	  m_active(false)
{
	m_footer = new InitialSetupFooter();
	m_backLocks[0] = true;
	m_proceedLocks[0] = true;
	m_proceedLocks[1] = false;
	m_backLocks[1] = false;
}

InitialSetupApp *InitialSetupApp::Create()
{
	if (g_instance == NULL)
		g_instance = new InitialSetupApp();
	return g_instance;
}

void InitialSetupApp::Destroy()
{
	if (g_instance != NULL) {
		delete g_instance;
		g_instance = NULL;
	}
}

void InitialSetupApp::Init(int32_t mode)
{
	m_mode = mode;
	InitialSetupJobQueue::Instance()->Init();
	DateTimeSettingModel::Instance()->LoadFromRegistry();
	if (mode == 1) {
		m_pages.push_back(new PageLanguage());
		m_pages.push_back(new PageTimeZone());
		m_pages.push_back(new PageDateTime());
		m_pages.push_back(new PageTelReg());
		m_pages.push_back(new PageNetworkGuide());
		m_pages.push_back(new PageAccountCheck());
		m_pages.push_back(new PageAccountLinkCheck());
		m_pages.push_back(new PageAccountSelect());
		m_pages.push_back(new PageSignInInput());
		m_pages.push_back(new PageSignInExecute());
		m_pages.push_back(new PagePsnCountry());
		m_pages.push_back(new PagePsnLang());
		m_pages.push_back(new PageBirthDate());
		m_pages.push_back(new PageCreditCard());
		m_pages.push_back(new PageAccountComplete());
		m_pages.push_back(new PageSubAccountComplete());
		m_pages.push_back(new PageLocationNotice());
		m_pages.push_back(new PageComplete());
	} else if (mode == 2) {
		m_pages.push_back(new PageDateTime());
	}
}

void InitialSetupApp::Start()
{
}

void InitialSetupApp::Stop()
{
}

void InitialSetupApp::Exit()
{
	for (vector<InitialSetupPageBase *>::iterator it = m_pages.begin(); it != m_pages.end();
	     ++it) {
		if (*it != NULL)
			delete *it;
	}
	m_pages.clear();
	m_history.clear();
	InitialSetupJobQueue::Instance()->Shutdown();
}

void InitialSetupApp::PlayPanelFlipAnim(ui::Widget *widget)
{
	if (widget->GetColor().extract_w() > 0.0f) {
		math::v4 pos(kPanelCenterPos);
		math::v4 size(kPanelSize);
		math::v2 edge(kPanelEdge);
		math::v2 pair(kPanelPair);
		graph::CustomTrailMove move(pos, size, edge, pair, new Timer(1500.0f, 21));
		ScePafGraphics_6226C883(move);
	}

	graph::PanelObj *panel = static_cast<graph::PanelObj *>(widget->GetDrawObj(0));
	ScePafGraphics_0C968320(panel, math::v4(0.0f, 0.0f, 1.0f, 1.0f));

	widget->SetObjAnim(0, 0x20700, math::v4(0.7853982f, 2.0f, 1.0f, 10.0f),
			   new Timer(200.0f, 7), 2);
	widget->SetObjAnim(0, 0x20700, math::v4(6.632251f, 2.0f, 1.0f, 25.0f),
			   new Timer(1300.0f, 4), 0);
	widget->SetObjAnim(0, 0x20700, math::v4(6.632251f, 0.0f, 1.0f, 1.0f),
			   new Timer(1000.0f, 0), 0);
	widget->SetMetaAlpha(0.05f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	widget->SetMetaAlpha(1.0f, new Timer(700.0f, 0), 0x10003, 0, 1000.0f,
			     OnAnimUnlockCallback, this);
}

void InitialSetupApp::PlayIntroZoomAnim(ui::Widget *widget)
{
	if (m_mode == 1) {
		widget->SetPos(math::v4(0.0f, 27.0f, -800.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL,
			       NULL);
		widget->SetPos(kPanelCenterPos, new Timer(1300.0f, 32), 0x10000, 0, 0.0f, NULL,
			       NULL);
		m_bgPlane->SetPos(math::v4(0.0f, 0.0f, -1000.0f, 0.0f), NULL, 0x10000, 0, 0.0f,
				  NULL, NULL);
		m_bgPlane->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f), new Timer(1600.0f, 32),
				  0x10000, 0, 0.0f, NULL, NULL);
	} else if (m_mode == 2) {
		widget->SetPos(math::v4(0.0f, 27.0f, -250.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL,
			       NULL);
		widget->SetPos(kPanelCenterPos, new Timer(1000.0f, 32), 0x10000, 0, 0.0f, NULL,
			       NULL);
		m_bgPlane->SetPos(math::v4(0.0f, 0.0f, -250.0f, 0.0f), NULL, 0x10000, 0, 0.0f,
				  NULL, NULL);
		m_bgPlane->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f), new Timer(750.0f, 32), 0x10000,
				  0, 0.0f, NULL, NULL);
	}
}

void InitialSetupApp::PlaySlideInAnim(ui::Widget *widget, const math::v4 &fromPos, float delay)
{
	widget->SetPos(fromPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	widget->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	widget->SetPos(kPanelCenterPos, new Timer(750.0f, 40), 0x10000, 0, delay, NULL, NULL);
	widget->SetMetaAlpha(1.0f, new Timer(750.0f, 0), 0x10003, 0, delay, OnAnimUnlockCallback,
			     this);
}

void InitialSetupApp::PlaySlideOutAnim(ui::Widget *widget, const math::v4 &toPos,
				       void (*onEnd)(Timer *, ui::AnimListener *, void *, void *,
						     void *))
{
	widget->SetPos(toPos, new Timer(750.0f, 40), 0x10000, 0, 0.0f, NULL, NULL);
	widget->SetMetaAlpha(0.0f, new Timer(750.0f, 0), 0x10003, 0, 0.0f, onEnd, this);
}

ui::Plane *InitialSetupApp::CreatePagePlane()
{
	ui::Plane *plane = new ui::Plane(m_basePlane, NULL);
	graph::PanelObj *panel = new graph::PanelObj(g_panelDrawStyle);
	common::SharedPtr<graph::DrawObj> obj(panel);
	plane->SwapDrawObj(obj, 0);
	plane->SetSize(kPanelSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	panel->SetSize(math::v3(kPanelSize.extract_x(), kPanelSize.extract_y(),
				kPanelSize.extract_z()));
	math::v2 edge(kPanelEdge);
	ScePafGraphics_AEBC68E5(panel, edge);
	math::v2 pair(kPanelPair);
	ScePafGraphics_70ED91E6(panel, pair);
	plane->SetPos(kPanelCenterPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	plane->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	return plane;
}

void InitialSetupApp::PushPage(uint32_t pageIndex, int32_t animType)
{
	ui::Plane *plane = CreatePagePlane();
	m_pages.at(pageIndex)->AttachPlane(plane);
	if (animType == 0) {
		plane->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	} else if (animType == 1) {
		ScePafMisc_CAABF0B0(127, 750.0f);
		uint32_t prevIndex = m_history[m_history.size() - 1];
		PlaySlideOutAnim(m_pages.at(prevIndex)->GetPlane(), kSlideLeftPos, NULL);
		if (m_pages.at(pageIndex)->UseSlideAnim())
			PlaySlideInAnim(plane, kSlideRightPos, 200.0f);
		else
			PlayPanelFlipAnim(plane);
	} else if (animType == 2) {
		PlayIntroZoomAnim(plane);
		PlayPanelFlipAnim(plane);
	}
	m_history.push_back(pageIndex);
}

void InitialSetupApp::SetProceedVisible(bool visible)
{
	m_footer->SetButtonVisible(kFooterButtonProceed, visible);
}

void InitialSetupApp::UpdateFooterLocks()
{
	bool proceedLocked = false;
	for (int32_t i = 0; i < 2; ++i) {
		if (m_proceedLocks[i]) {
			proceedLocked = true;
			break;
		}
	}
	m_footer->SetButtonEnabled(kFooterButtonProceed, !proceedLocked);

	bool backLocked = false;
	for (int32_t i = 0; i < 2; ++i) {
		if (m_backLocks[i]) {
			backLocked = true;
			break;
		}
	}
	m_footer->SetButtonEnabled(kFooterButtonBack, !backLocked);
	m_footer->SetFooterEnabled(!proceedLocked || !backLocked);
}

void InitialSetupApp::SetBackVisible(bool visible)
{
	m_footer->SetButtonVisible(kFooterButtonBack, visible);
}

void InitialSetupApp::OpenBaseScene()
{
	Plugin *plugin = Plugin::Find("initialsetup_plugin");
	Plugin::PageOpenParam pageParam;
	ui::Scene *scene = plugin->PageOpen(IDParam(kPageBaseName), pageParam);

	Plugin::TemplateOpenParam tmplParam;
	plugin->TemplateOpen(scene, IDParam(0xB3B76350u), tmplParam);

	ui::Widget *base = scene->FindChild(IDParam(0x63E702EBu), 0);
	if (base != NULL && scene->FindChild(IDParam(0x63E702EBu), 0)->IsInherit(ui::Plane::TypeName()))
		m_basePlane = static_cast<ui::Plane *>(scene->FindChild(IDParam(0x63E702EBu), 0));
	else
		m_basePlane = NULL;

	m_footer->Init(scene);
	m_background = common::SharedPtr<InitialSetupBackground>(new InitialSetupBackground());
	m_bgPlane = new ui::Plane(scene, NULL);
	m_bgPlane->SetColor(math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10001, 0, 0.0f, NULL, NULL);
	m_background->AttachPlane(m_bgPlane);
	ScePafGraphics_23095DE2();
	ScePafGraphics_9569E74C(1, 0.0f);
}

bool InitialSetupApp::SetCallback(InitialSetupFinishCallback callback, void *userdata)
{
	m_callback = callback;
	m_userdata = userdata;
	OpenBaseScene();
	m_footer->m_listener = this;
	m_footer->SetButtonVisible(kFooterButtonProceed, false);
	m_footer->SetButtonVisible(kFooterButtonBack, false);
	m_footer->SetButtonVisible(kFooterButtonOk, false);
	m_proceedLocks[1] = false;
	m_backLocks[1] = false;
	m_backLocks[0] = true;
	m_proceedLocks[0] = true;
	UpdateFooterLocks();
	if (m_mode == 1) {
		m_footer->SetButtonVisible(kFooterButtonProceed, true);
		if (isDolceModel())
			PushPage(1, 2);
		else
			PushPage(0, 2);
	} else if (m_mode == 2) {
		m_footer->SetButtonVisible(kFooterButtonProceed, true);
		PushPage(0, 2);
	}
	m_active = true;
	return true;
}

void InitialSetupApp::SetBackEnabled(bool enabled)
{
	if (!enabled) {
		m_background->SetDirection(1);
		return;
	}
	uint32_t top = m_history[m_history.size() - 1];
	m_pages.at(top)->OnProceed();
}

void InitialSetupApp::SetSkipEnabled(bool enabled)
{
	if (!enabled) {
		m_background->SetDirection(2);
		return;
	}
	uint32_t top = m_history[m_history.size() - 1];
	m_pages.at(top)->OnCancel();
}

void InitialSetupApp::Pause()
{
	ScePafGraphics_23095DE2();
}

void InitialSetupApp::Resume()
{
	ScePafGraphics_0EC5770E();
}

void InitialSetupApp::NotifyEvent(const int32_t *event)
{
	if (m_history.size() != 0 && m_active) {
		int32_t top = static_cast<int32_t>(m_history[m_history.size() - 1]);
		if (top < 18)
			m_pages.at(static_cast<uint32_t>(top))->OnSystemEvent(event);
	}
}

void InitialSetupApp::NextPage(uint32_t pageIndex)
{
	if (pageIndex < 18) {
		m_footer->SetButtonVisible(kFooterButtonBack, true);
		m_footer->SetButtonVisible(kFooterButtonProceed, true);
		m_footer->SetButtonVisible(kFooterButtonOk, false);
		m_proceedLocks[0] = true;
		m_backLocks[0] = true;
		m_proceedLocks[1] = false;
		m_backLocks[1] = false;
		UpdateFooterLocks();
		PushPage(pageIndex, 1);
		m_background->SetDirection(1);
	}
}

void InitialSetupApp::PlayCloseAnim(int32_t pageIndex)
{
	ScePafMisc_CAABF0B0(127, 900.0f);
	ui::Scene *scene = Plugin::Find("initialsetup_plugin")->PageRoot(IDParam(kPageBaseName));
	scene->m_user_data[0] = reinterpret_cast<void *>(pageIndex);
	scene->m_user_data[1] = reinterpret_cast<void *>(OnCloseSceneCallback);
	if (m_mode == 1) {
		scene->SetPos(math::v4(0.0f, 0.0f, 500.0f, 0.0f), new Timer(900.0f, 12), 0x10000,
			      0, 0.0f, OnSlideOutEndCallback, this);
		scene->SetMetaAlpha(0.0f, new Timer(900.0f, 0), 0x10003, 0, 0.0f, NULL, NULL);
		scene->SetTimerListener(0x1000000, 500.0f,
					new ui::EventCBListener(OnCloseTimerCallback, this));
	} else if (m_mode == 2) {
		scene->SetPos(math::v4(0.0f, 0.0f, 500.0f, 0.0f), new Timer(500.0f, 12), 0x10000,
			      0, 0.0f, OnSlideOutEndCallback, this);
		scene->SetMetaAlpha(0.0f, new Timer(500.0f, 0), 0x10003, 0, 0.0f, NULL, NULL);
		scene->SetTimerListener(0x1000000, 100.0f,
					new ui::EventCBListener(OnCloseTimerCallback, this));
	}
}

void InitialSetupApp::PopPageWithAnim(int32_t animType)
{
	uint32_t popped = m_history[m_history.size() - 1];
	m_history.pop_back();
	if (animType == 0)
		return;
	if (animType == 1) {
		ScePafMisc_CAABF0B0(127, 750.0f);
		ui::Plane *plane = m_pages.at(popped)->GetPlane();
		plane->m_user_data[0] = reinterpret_cast<void *>(popped);
		plane->m_user_data[1] = NULL;
		PlaySlideOutAnim(plane, kSlideRightPos, OnSlideOutEndCallback);
		uint32_t prev = m_history[m_history.size() - 1];
		PlaySlideInAnim(m_pages.at(prev)->GetPlane(), kSlideLeftPos, 200.0f);
		return;
	}
	if (animType == 3) {
		PlayCloseAnim(static_cast<int32_t>(popped));
		return;
	}
	m_pages.at(popped)->GetPlane()->DestroyWidget();
	m_pages.at(popped)->Close();
}

void InitialSetupApp::PrevPage()
{
	if (m_history.size() == 1)
		return;
	m_backLocks[0] = true;
	m_proceedLocks[0] = true;
	m_backLocks[1] = false;
	m_proceedLocks[1] = false;
	UpdateFooterLocks();
	PopPageWithAnim(1);
	if (m_history.size() == 1)
		m_footer->SetButtonVisible(kFooterButtonBack, false);
	else
		m_footer->SetButtonVisible(kFooterButtonBack, true);
	m_footer->SetButtonVisible(kFooterButtonProceed, true);
	m_footer->SetButtonVisible(kFooterButtonOk, false);
	m_background->SetDirection(2);
	uint32_t top = m_history[m_history.size() - 1];
	m_pages.at(top)->OnBack();
}

void InitialSetupApp::Finish()
{
	if (m_mode == 1) {
		common::SharedPtr<job::JobItem> item(new FinishJobItem());
		InitialSetupJobQueue::Instance()->GetQueue()->Enqueue(item);
	}
	PopPageWithAnim(3);
}

void InitialSetupApp::RemoveHistoryFromTop(uint32_t depth)
{
	if (m_history.size() > depth) {
		uint32_t idx = m_history.size() - depth - 1;
		uint32_t pageIndex = m_history.at(idx);
		vector<uint32_t>::iterator it = m_history.begin();
		for (int32_t i = 0; i < static_cast<int32_t>(idx); ++i)
			++it;
		m_history.erase(it);
		m_pages.at(pageIndex)->GetPlane()->DestroyWidget();
		m_pages.at(pageIndex)->Close();
	}
}

void InitialSetupApp::RemoveTopHistory()
{
	RemoveHistoryFromTop(0);
}

int32_t InitialSetupApp::GetCurrentPage()
{
	if (static_cast<int32_t>(m_history.size()) > 1)
		return static_cast<int16_t>(m_history.at(m_history.size() - 1));
	return -1;
}

void InitialSetupApp::SetProceedLocked(bool enabled)
{
	m_proceedLocks[1] = !enabled;
	UpdateFooterLocks();
}

void InitialSetupApp::SetBackLocked(bool enabled)
{
	m_backLocks[1] = !enabled;
	UpdateFooterLocks();
}

void InitialSetupApp::SetProceedText(const wstring &text)
{
	m_footer->SetButtonText(kFooterButtonProceed, text);
}

void InitialSetupApp::ResetProceedText()
{
	m_footer->ResetButtonText(kFooterButtonProceed);
}

void InitialSetupApp::SetProceedConfirm(bool enabled)
{
	m_footer->SetButtonConfirm(kFooterButtonProceed, enabled);
}

void InitialSetupApp::SetFooterVisible(bool visible)
{
	m_footer->SetFooterVisible(visible);
}

void InitialSetupApp::SetSystemLocale(Locale locale)
{
	Plugin::SetLocaleAll(locale);
	Framework::Instance()->SetLocale(locale);
	m_footer->UpdateLocale();
	m_locale = locale;
}

void InitialSetupApp::SetPreviewLocale(Locale locale)
{
	Plugin::Find("initialsetup_plugin")->SetLocale(locale);
	Framework::Instance()->SetCommonResourceLocale(locale);
	m_footer->UpdateLocale();
}

void InitialSetupApp::RestoreLocale()
{
	Locale locale = m_locale;
	Plugin::Find("initialsetup_plugin")->SetLocale(locale);
	Framework::Instance()->SetCommonResourceLocale(locale);
	m_footer->UpdateLocale();
}

InitialSetupApp::~InitialSetupApp()
{
	if (m_footer != NULL)
		delete m_footer;
}

void InitialSetupApp::CloseScene()
{
	m_active = false;
	if (m_background.get() != NULL) {
		m_background->Stop();
		m_background.reset();
	}
	ScePafGraphics_0EC5770E();
	Plugin::Find("initialsetup_plugin")->PageCloseAll();
}

void InitialSetupApp::OnCloseSceneCallback(InitialSetupApp *app)
{
	if (app != NULL)
		app->CloseScene();
}

void InitialSetupApp::OnFooterButton(const char *buttonId)
{
	if (sce_paf_strcmp(buttonId, kFooterButtonBack) == 0) {
		uint32_t top = m_history[m_history.size() - 1];
		m_pages.at(top)->OnCancel();
	} else if (sce_paf_strcmp(buttonId, kFooterButtonProceed) == 0) {
		uint32_t top = m_history[m_history.size() - 1];
		m_pages.at(top)->OnProceed();
	} else if (sce_paf_strcmp(buttonId, kFooterButtonOk) == 0) {
		uint32_t top = m_history[m_history.size() - 1];
		m_pages.at(top)->OnOk();
	}
}

void InitialSetupApp::OnAnimUnlockCallback(Timer *timer, ui::AnimListener *listener, void *widget,
					   void *userdata, void *extra)
{
	(void)timer;
	(void)listener;
	(void)widget;
	(void)extra;
	InitialSetupApp *self = static_cast<InitialSetupApp *>(userdata);
	if (self != NULL) {
		self->m_backLocks[0] = false;
		self->m_proceedLocks[0] = false;
		self->UpdateFooterLocks();
	}
}

void InitialSetupApp::OnSlideOutEndCallback(Timer *timer, ui::AnimListener *listener,
					    void *widget, void *userdata, void *extra)
{
	(void)timer;
	(void)listener;
	(void)extra;
	ui::Widget *w = static_cast<ui::Widget *>(widget);
	uint32_t pageIndex = reinterpret_cast<uint32_t>(w->m_user_data[0]);
	void (*cb)(InitialSetupApp *) =
		reinterpret_cast<void (*)(InitialSetupApp *)>(w->m_user_data[1]);
	InitialSetupApp *self = static_cast<InitialSetupApp *>(userdata);
	if (self != NULL) {
		self->m_pages.at(pageIndex)->GetPlane()->DestroyWidget();
		self->m_pages.at(pageIndex)->Close();
		if (cb != NULL)
			cb(self);
	}
}

void InitialSetupApp::OnCloseTimerCallback(int32_t eventId, ui::Handler *handler,
					   ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	InitialSetupApp *self = static_cast<InitialSetupApp *>(userdata);
	if (self != NULL && self->m_callback != NULL) {
		self->m_callback(self->m_userdata);
		self->m_callback = NULL;
		self->m_userdata = NULL;
	}
}
