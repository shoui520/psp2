/*
 * tel_reg_3g_start_gui.cpp: TelReg3gStartGui (3.650.011-CEX: 0x81004D58..0x81005E53).
 */
#define TEL_OBSERVABLE_IMPL_NOINLINE_CTOR
#include <stddef.h>
#include <plugin.h>
#include <thread/thread.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include "tel_reg_gui_page_transition.h"
#include "tel_reg_3g_start_gui.h"

namespace telephony {
namespace reg {
namespace gui {

namespace {

/* the page's plane, which slides in and out */
const uint32_t kPagePlane = 0xDD004304;

/* the setup's next and back buttons */
const uint32_t kNextButton = 0x1A5A7837;
const uint32_t kBackButton = 0x1EEF9F74;

/* the page's slide: forward, or the way back */
const int32_t kWayForward = 1;
const int32_t kWayBack = 2;

paf::IDParam s_pageId(TEL_REG_GUI_ID_3G_START);

/* the page adds its handlers once its buttons are found */
TelReg3gStartGui::EventHandler s_eventTable[] = {
	{ 0, 0, NULL, NULL }
};

} /* namespace */

/* 0x81004D58 */
TelReg3gStartGui::TelReg3gStartGui()
	: telephony::gui::common::TelObservableImpl<TelRegGuiPage>("SceTelReg3gStartGui"),
	  m_mutex("SceTelReg3gStartGuiMutex", 0),
	  m_cond(m_mutex, "SceTelReg3gStartGuiCond"), m_way(kWayForward)
{
}

/* 0x81004DC8 */
TelReg3gStartGui::~TelReg3gStartGui()
{
}

/* 0x81004E84 */
void TelReg3gStartGui::Open(void *param)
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

/* 0x81004F88 */
void TelReg3gStartGui::Close()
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

/* 0x81005092 */
void TelReg3gStartGui::Update(void *param)
{
}

/* 0x81005094 */
const TelReg3gStartGui::EventHandler *TelReg3gStartGui::GetEventTable()
{
	return s_eventTable;
}

/* 0x8100509E */
TelReg3gStartGui *TelReg3gStartGui::GetEventTarget()
{
	return this;
}

/* 0x810050A0 */
paf::IDParam TelReg3gStartGui::GetPageId() const
{
	return s_pageId;
}

/* 0x810050C8 */
void TelReg3gStartGui::OnInit(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
			      void *userdata)
{
	paf::ui::Button *next = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kNextButton);

	if (next != NULL) {
		AddEventHandler(m_scene, paf::IDParam(kNextButton),
			paf::ui::ButtonBase::CB_BTN_DECIDE, &TelReg3gStartGui::OnNext, NULL);
		next->Disable(false);
	}

	paf::ui::Button *back = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kBackButton);

	if (back != NULL) {
		AddEventHandler(m_scene, paf::IDParam(kBackButton),
			paf::ui::ButtonBase::CB_BTN_DECIDE, &TelReg3gStartGui::OnBack, NULL);
		back->Disable(false);
	}
}

/* 0x810054BA */
void TelReg3gStartGui::OnNext(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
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

/* 0x810057CC */
void TelReg3gStartGui::OnBack(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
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

/* 0x81005AE0 */
void TelReg3gStartGui::OnPageIn(paf::Timer *timer, paf::ui::AnimListener *listener,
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
