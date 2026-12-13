/*
 * tel_reg_no_sim_error_gui.cpp: TelRegNoSimErrorGui (3.650.011-CEX: 0x81005E54..0x81007313).
 */
#define TEL_OBSERVABLE_IMPL_NOINLINE_CTOR
#include <stddef.h>
#include <plugin.h>
#include <thread/thread.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include "tel_reg_gui_page_transition.h"
#include "tel_reg_no_sim_error_gui.h"

namespace telephony {
namespace reg {
namespace gui {

namespace {

/* the page's plane, which slides in and out */
const uint32_t kPagePlane = 0x53405582;

/* the setup's next and back buttons (next is kept off this page), and the page's own:
   power off, and go on without the SIM */
const uint32_t kNextButton = 0x1A5A7837;
const uint32_t kBackButton = 0x1EEF9F74;
const uint32_t kPowerOffButton = 0x49783F4C;
const uint32_t kContinueButton = 0x0849F320;

/* the page's slide: forward, or the way back */
const int32_t kWayForward = 1;
const int32_t kWayBack = 2;

paf::IDParam s_pageId(TEL_REG_GUI_ID_NO_SIM_ERROR);

/* the page adds its handlers once its buttons are found */
TelRegNoSimErrorGui::EventHandler s_eventTable[] = {
	{ 0, 0, NULL, NULL }
};

} /* namespace */

/* 0x81005E54 */
TelRegNoSimErrorGui::TelRegNoSimErrorGui()
	: telephony::gui::common::TelObservableImpl<TelRegGuiPage>("SceTelRegNoSimErrorGui"),
	  m_mutex("SceTelRegNoSimErrorGuiMutex", 0),
	  m_cond(m_mutex, "SceTelRegNoSimErrorGuiCond"), m_way(kWayForward)
{
}

/* 0x81005EC4 */
TelRegNoSimErrorGui::~TelRegNoSimErrorGui()
{
}

/* 0x81005F80 */
void TelRegNoSimErrorGui::Open(void *param)
{
	paf::thread::RMutex::main_thread_mutex.Lock();

	int32_t way = s_transition.m_direction;
	paf::ui::Widget *scene = OpenPage();

	if (scene == NULL) {
		paf::thread::RMutex::main_thread_mutex.Unlock();
		return;
	}

	paf::ui::Widget *plane = scene->FindChild(paf::IDParam(kPagePlane), 0);

	if (plane != NULL)
		s_transition.PageIn(plane, way, OnPageInFinished, this);
	paf::thread::RMutex::main_thread_mutex.Unlock();

	m_mutex.Lock();
	m_cond.Wait(0);
	m_mutex.Unlock();
}

/* 0x81006084 */
void TelRegNoSimErrorGui::Close()
{
	s_transition.BackgroundOut(m_way);
	paf::thread::RMutex::main_thread_mutex.Lock();
	TelRegGuiPageTransition::SlideOut(m_way, m_scene->FindChild(paf::IDParam(kPagePlane), 0),
		OnSlideOutFinished, this);
	paf::thread::RMutex::main_thread_mutex.Unlock();

	m_mutex.Lock();
	m_cond.Wait(0);
	m_mutex.Unlock();

	paf::thread::RMutex::main_thread_mutex.Lock();
	ClosePage();
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

/* 0x8100618E */
void TelRegNoSimErrorGui::Update(void *param)
{
}

/* 0x81006190 */
const TelRegNoSimErrorGui::EventHandler *TelRegNoSimErrorGui::GetEventTable()
{
	return s_eventTable;
}

/* 0x8100619A */
TelRegNoSimErrorGui *TelRegNoSimErrorGui::GetEventTarget()
{
	return this;
}

/* 0x8100619C */
paf::IDParam TelRegNoSimErrorGui::GetPageId() const
{
	return s_pageId;
}

/* 0x810061C4 */
void TelRegNoSimErrorGui::OnInit(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
				 void *userdata)
{
	paf::ui::Button *next = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kNextButton);

	if (next != NULL)
		next->Hide(0xFF, NULL, NULL, 0.0f);

	paf::ui::Button *back = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kBackButton);

	if (back != NULL) {
		AddEventHandler(m_scene, paf::IDParam(kBackButton),
			paf::ui::ButtonBase::CB_BTN_DECIDE, &TelRegNoSimErrorGui::OnBack, NULL);
		back->Disable(false);
	}

	paf::ui::Button *powerOff = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kPowerOffButton);

	if (powerOff != NULL) {
		AddEventHandler(m_scene, paf::IDParam(kPowerOffButton),
			paf::ui::ButtonBase::CB_BTN_DECIDE, &TelRegNoSimErrorGui::OnPowerOff, NULL);
		powerOff->Enable(false);
	}

	paf::ui::Button *goOn = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kContinueButton);

	if (goOn != NULL) {
		AddEventHandler(m_scene, paf::IDParam(kContinueButton),
			paf::ui::ButtonBase::CB_BTN_DECIDE, &TelRegNoSimErrorGui::OnNext, NULL);
		goOn->Enable(false);
	}
}

/* 0x81006930 */
void TelRegNoSimErrorGui::OnBack(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
				 void *userdata)
{
	paf::ui::Button *next = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kNextButton);

	if (next != NULL)
		next->Disable(false);

	paf::ui::Button *back = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kBackButton);

	if (back != NULL)
		back->Disable(false);
	m_way = kWayBack;

	TelEventInfo info(TEL_REG_GUI_EVENT_BACK, -1, -1);

	NotifyObservers(info);
}

/* 0x81006C42 */
void TelRegNoSimErrorGui::OnPowerOff(int32_t type, paf::ui::Handler *self,
				     paf::ui::Event *event, void *userdata)
{
	TelEventInfo info(TEL_REG_GUI_EVENT_POWER_OFF, -1, -1);

	NotifyObservers(info);
}

/* 0x81006C8C */
void TelRegNoSimErrorGui::OnNext(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
				 void *userdata)
{
	paf::ui::Button *next = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kNextButton);

	if (next != NULL)
		next->Disable(false);

	paf::ui::Button *back = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kBackButton);

	if (back != NULL)
		back->Disable(false);
	m_way = kWayForward;

	TelEventInfo info(TEL_REG_GUI_EVENT_NEXT, -1, -1);

	NotifyObservers(info);
}

/* 0x81006F9E */
void TelRegNoSimErrorGui::OnPageIn(paf::Timer *timer, paf::ui::AnimListener *listener,
	void *tickContext, void *userContext, void *extraContext)
{
	paf::ui::Button *next = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kNextButton);

	if (next != NULL)
		next->Enable(false);

	paf::ui::Button *back = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kBackButton);

	if (back != NULL)
		back->Enable(false);
	m_cond.Cancel();
}

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
