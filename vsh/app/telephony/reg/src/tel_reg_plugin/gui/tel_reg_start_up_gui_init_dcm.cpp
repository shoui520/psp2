/*
 * tel_reg_start_up_gui_init_dcm.cpp: TelRegStartUpGuiInitDcm
 * (3.650.011-CEX: 0x8100CCB8..0x8100F6D3).
 */
#define TEL_OBSERVABLE_IMPL_NOINLINE_CTOR
#include <stddef.h>
#include <plugin.h>
#include <thread/thread.h>
#include <timer/timer.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include "tel_reg_gui_page_transition.h"
#include "tel_reg_start_up_gui_init_dcm.h"

namespace telephony {
namespace reg {
namespace gui {

namespace {

/* the page's template, and the plane that slides in and out */
const uint32_t kPageTemplate = 0xC0B8B02E;
const uint32_t kPagePlane = 0xDB5F7AA9;

/* the title's text */
const uint32_t kTitleText = 0xAA135461;
const uint32_t kTitleString = 0x44D0F983;

/* the choices: each a button with a check and a text */
const uint32_t kAcceptButton = 0x64D3C0E6;
const uint32_t kAcceptCheck = 0xCE2E0866;
const uint32_t kAcceptText = 0xB8CAF4E6;
const uint32_t kAcceptString = 0x79356603;
const uint32_t kCancelButton = 0xB80EE1FD;
const uint32_t kCancelCheck = 0x33D43A93;
const uint32_t kCancelText = 0x45934850;
const uint32_t kCancelString = 0xAF425C05;

/* the note under the choices */
const uint32_t kNoteText = 0xD690402D;
const uint32_t kNoteString = 0x3EA0154A;

/* the page's next and back buttons, and their labels */
const uint32_t kNextButton = 0xFA4D4E1B;
const uint32_t kNextString = 0x1EFC6CBE;
const uint32_t kBackButton = 0xC7C76813;
const uint32_t kBackString = 0xAA2C6D2A;

/* the choices */
const int32_t kChoiceCancel = 0;
const int32_t kChoiceAccept = 1;

/* the widest a choice's text is made */
const float kTextWidthMax = 550.0f;
/* how long a choice's button takes to show (ms) */
const float kButtonShowTime = 200.0f;

/* the page's slide: forward, or the way back */
const int32_t kWayForward = 1;
const int32_t kWayBack = 2;

paf::IDParam s_pageId(TEL_REG_GUI_ID_START_UP);

/* the page adds its handlers once its widgets are found */
TelRegStartUpGuiInitDcm::EventHandler s_eventTable[] = {
	{ 0, 0, NULL, NULL }
};

} /* namespace */

/* 0x8100CCB8 */
TelRegStartUpGuiInitDcm::TelRegStartUpGuiInitDcm()
	: telephony::gui::common::TelObservableImpl<TelRegGuiPage>("SceTelRegStartUpGui"),
	  m_choice(kChoiceAccept), m_textWidth(0.0f), m_way(kWayForward),
	  m_mutex("SceTelRegSUGuiInitDcmMutex", 0), m_cond(m_mutex, "SceTelRegSUGuiInitDcmCond")
{
}

/* 0x8100CD5A */
TelRegStartUpGuiInitDcm::~TelRegStartUpGuiInitDcm()
{
}

/* 0x8100CE34 */
void TelRegStartUpGuiInitDcm::Open(void *param)
{
	paf::thread::RMutex::main_thread_mutex.Lock();
	m_textWidthSet.clear();
	m_textWidth = 0.0f;

	int32_t way = s_transition.m_direction;
	paf::ui::Widget *scene = OpenPage();

	if (scene == NULL) {
		paf::thread::RMutex::main_thread_mutex.Unlock();
		return;
	}
	if (GetPlugin()->TemplateOpen(scene, paf::IDParam(kPageTemplate),
		    paf::Plugin::TemplateOpenParam()) != SCE_OK) {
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

/* 0x8100CFC8 */
void TelRegStartUpGuiInitDcm::Close()
{
	paf::thread::RMutex::main_thread_mutex.Lock();
	s_transition.BackgroundOut(m_way);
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

/* 0x8100D0D2 */
void TelRegStartUpGuiInitDcm::Update(void *param)
{
}

/* 0x8100D0D4 */
const TelRegStartUpGuiInitDcm::EventHandler *TelRegStartUpGuiInitDcm::GetEventTable()
{
	return s_eventTable;
}

/* 0x8100D0DE */
TelRegStartUpGuiInitDcm *TelRegStartUpGuiInitDcm::GetEventTarget()
{
	return this;
}

/* 0x8100D0E0 */
paf::IDParam TelRegStartUpGuiInitDcm::GetPageId() const
{
	return s_pageId;
}

/* 0x8100D108 */
void TelRegStartUpGuiInitDcm::OnInit(int32_t type, paf::ui::Handler *self,
				     paf::ui::Event *event, void *userdata)
{
	paf::ui::Text *title = TEL_REG_FIND_CHILD(paf::ui::Text, m_scene, kTitleText);

	if (title == NULL)
		return;
	title->SetString(GetPlugin()->GetString(paf::IDParam(kTitleString)));

	paf::ui::Button *accept = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kAcceptButton);

	if (accept != NULL) {
		accept->Hide(0xFF, NULL, NULL, 0.0f);
		AddEventHandler(m_scene, paf::IDParam(kAcceptButton),
			paf::ui::ButtonBase::CB_BTN_DECIDE, &TelRegStartUpGuiInitDcm::OnAcceptChoice,
			NULL);

		paf::ui::Plane *check = TEL_REG_FIND_CHILD(paf::ui::Plane, accept, kAcceptCheck);

		if (check != NULL) {
			if (m_choice == kChoiceAccept)
				check->Show(0xFF, NULL, NULL, 0.0f);
			else
				check->Hide(0xFF, NULL, NULL, 0.0f);
		}

		paf::ui::Text *text = TEL_REG_FIND_CHILD(paf::ui::Text, accept, kAcceptText);

		if (text != NULL) {
			text->SetString(GetPlugin()->GetString(paf::IDParam(kAcceptString)));
			AddEventHandler(accept, paf::IDParam(kAcceptText),
				paf::ui::Handler::CB_STATE_READY,
				&TelRegStartUpGuiInitDcm::OnTextReady, NULL);
			m_textWidthSet.insert(paf::map<paf::ui::Text *, bool>::value_type(text, false));
		}
	}

	paf::ui::Button *cancel = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kCancelButton);

	if (cancel != NULL) {
		cancel->Hide(0xFF, NULL, NULL, 0.0f);
		AddEventHandler(m_scene, paf::IDParam(kCancelButton),
			paf::ui::ButtonBase::CB_BTN_DECIDE, &TelRegStartUpGuiInitDcm::OnCancelChoice,
			NULL);

		paf::ui::Plane *check = TEL_REG_FIND_CHILD(paf::ui::Plane, cancel, kCancelCheck);

		if (check != NULL) {
			if (m_choice == kChoiceCancel)
				check->Show(0xFF, NULL, NULL, 0.0f);
			else
				check->Hide(0xFF, NULL, NULL, 0.0f);
		}

		paf::ui::Text *text = TEL_REG_FIND_CHILD(paf::ui::Text, m_scene, kCancelText);

		if (text != NULL) {
			text->SetString(GetPlugin()->GetString(paf::IDParam(kCancelString)));
			AddEventHandler(cancel, paf::IDParam(kCancelText),
				paf::ui::Handler::CB_STATE_READY,
				&TelRegStartUpGuiInitDcm::OnTextReady, NULL);
			m_textWidthSet.insert(paf::map<paf::ui::Text *, bool>::value_type(text, false));
		}
	}

	paf::ui::Text *note = TEL_REG_FIND_CHILD(paf::ui::Text, m_scene, kNoteText);

	if (note != NULL)
		note->SetString(GetPlugin()->GetString(paf::IDParam(kNoteString)));

	paf::ui::Button *next = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kNextButton);

	if (next != NULL) {
		AddEventHandler(m_scene, paf::IDParam(kNextButton),
			paf::ui::ButtonBase::CB_BTN_DECIDE, &TelRegStartUpGuiInitDcm::OnNext, NULL);
		next->SetString(GetPlugin()->GetString(paf::IDParam(kNextString)));
		next->Disable(false);
	}

	paf::ui::Button *back = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kBackButton);

	if (back != NULL) {
		AddEventHandler(m_scene, paf::IDParam(kBackButton),
			paf::ui::ButtonBase::CB_BTN_DECIDE, &TelRegStartUpGuiInitDcm::OnBack, NULL);
		back->SetString(GetPlugin()->GetString(paf::IDParam(kBackString)));
		back->Disable(false);
	}
}

/* 0x8100E7A0 */
void TelRegStartUpGuiInitDcm::OnAcceptChoice(int32_t type, paf::ui::Handler *self,
					     paf::ui::Event *event, void *userdata)
{
	m_choice = kChoiceAccept;

	paf::ui::Widget *check = m_scene->FindChild(paf::IDParam(kAcceptCheck), 0);

	if (check != NULL)
		check->Show(0xFF, NULL, NULL, 0.0f);

	paf::ui::Widget *uncheck = m_scene->FindChild(paf::IDParam(kCancelCheck), 0);

	if (uncheck != NULL)
		uncheck->Hide(0xFF, NULL, NULL, 0.0f);
}

/* 0x8100E91A */
void TelRegStartUpGuiInitDcm::OnCancelChoice(int32_t type, paf::ui::Handler *self,
					     paf::ui::Event *event, void *userdata)
{
	m_choice = kChoiceCancel;

	paf::ui::Widget *check = m_scene->FindChild(paf::IDParam(kCancelCheck), 0);

	if (check != NULL)
		check->Show(0xFF, NULL, NULL, 0.0f);

	paf::ui::Widget *uncheck = m_scene->FindChild(paf::IDParam(kAcceptCheck), 0);

	if (uncheck != NULL)
		uncheck->Hide(0xFF, NULL, NULL, 0.0f);
}

/* 0x8100EA92 */
void TelRegStartUpGuiInitDcm::OnNext(int32_t type, paf::ui::Handler *self,
				     paf::ui::Event *event, void *userdata)
{
	paf::ui::Button *next = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kNextButton);

	if (next != NULL)
		next->Disable(false);

	paf::ui::Button *back = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kBackButton);

	if (back != NULL)
		back->Disable(false);
	m_way = kWayForward;

	TelEventInfo info(m_choice != kChoiceCancel ? TEL_REG_GUI_EVENT_ACCEPTED
						     : TEL_REG_GUI_EVENT_CANCELED,
		-1, -1);

	NotifyObservers(info);
}

/* 0x8100EDB0 */
void TelRegStartUpGuiInitDcm::OnBack(int32_t type, paf::ui::Handler *self,
				     paf::ui::Event *event, void *userdata)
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

/* 0x8100F0C2 */
void TelRegStartUpGuiInitDcm::OnTextReady(int32_t type, paf::ui::Handler *self,
					  paf::ui::Event *event, void *userdata)
{
	paf::ui::Widget *text = static_cast<paf::ui::Widget *>(self);

	if (text == NULL || !text->IsInherit(paf::ui::Text::TypeName()))
		return;

	paf::math::v4 size = *text->GetSize(0);
	float width = m_textWidth;
	paf::ui::Widget *button = text->m_parent->m_parent;

	if (size.extract_x() > width)
		width = size.extract_x();
	if (width > kTextWidthMax)
		width = kTextWidthMax;
	m_textWidth = width;

	if (button == NULL || !button->IsInherit(paf::ui::Button::TypeName()))
		return;
	button = text->m_parent->m_parent;
	if (button == NULL)
		return;

	if (m_textWidthSet[static_cast<paf::ui::Text *>(text)]) {
		button->Show(0xFF, new (telGetAllocator()) paf::Timer(kButtonShowTime), NULL, 0.0f);
		return;
	}
	m_textWidthSet[static_cast<paf::ui::Text *>(text)] = true;

	for (paf::map<paf::ui::Text *, bool>::iterator it = m_textWidthSet.begin();
		it != m_textWidthSet.end(); ++it) {
		if (!it->second)
			return;
	}
	for (paf::map<paf::ui::Text *, bool>::iterator it = m_textWidthSet.begin();
		it != m_textWidthSet.end(); ++it) {
		paf::math::v4 textSize = *it->first->GetSize(0);

		textSize.set_x(m_textWidth);
		it->first->SetSize(textSize);
		it->first->SetAdjust(0, 1, 0);
		it->second = true;
	}
}

/* 0x8100F35E */
void TelRegStartUpGuiInitDcm::OnPageIn(paf::Timer *timer, paf::ui::AnimListener *listener,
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
