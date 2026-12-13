/*
 * tel_reg_start_up_gui_init_att.cpp: TelRegStartUpGuiInitAtt
 * (3.650.011-CEX: 0x8100A018..0x8100CCB7).
 */
#define TEL_OBSERVABLE_IMPL_NOINLINE_CTOR
#include <stddef.h>
#include <plugin.h>
#include <thread/thread.h>
#include <timer/timer.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_plane.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text.h>
#include "tel_reg_gui_page_transition.h"
#include "tel_reg_start_up_gui_init_att.h"

namespace telephony {
namespace reg {
namespace gui {

namespace {

/* the page's template, and the plane that slides in and out */
const uint32_t kPageTemplate = 0xBD9510BB;
const uint32_t kPagePlane = 0x8B219266;

/* the title, its text and the view it scrolls in */
const uint32_t kTitleText = 0xCFF78C4C;
const uint32_t kTitleString = 0x3E4CE1D1;
const uint32_t kTitleScrollView = 0x0AE4443C;

/* the choices: each a button with a check and a text */
const uint32_t kAcceptButton = 0xE02CFC92;
const uint32_t kAcceptCheck = 0x44603077;
const uint32_t kAcceptText = 0x9BB0A97C;
const uint32_t kAcceptString = 0x906A9696;
const uint32_t kCancelButton = 0x8EC743C1;
const uint32_t kCancelCheck = 0xA787B6FF;
const uint32_t kCancelText = 0x76135A2A;
const uint32_t kCancelString = 0xFCAF8766;

/* the page's next and back buttons, and their labels */
const uint32_t kNextButton = 0xB7A2F3C4;
const uint32_t kNextString = 0x1EFC6CBE;
const uint32_t kBackButton = 0x5255D057;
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
TelRegStartUpGuiInitAtt::EventHandler s_eventTable[] = {
	{ 0, 0, NULL, NULL }
};

} /* namespace */

/* 0x8100A018 */
TelRegStartUpGuiInitAtt::TelRegStartUpGuiInitAtt()
	: telephony::gui::common::TelObservableImpl<TelRegGuiPage>("SceTelRegStartUpGui"),
	  m_choice(kChoiceAccept), m_way(kWayForward), m_mutex("SceTelRegSUGuiInitAttMutex", 0),
	  m_cond(m_mutex, "SceTelRegSUGuiInitAttCond")
{
}

/* 0x8100A0B6 */
TelRegStartUpGuiInitAtt::~TelRegStartUpGuiInitAtt()
{
}

/* 0x8100A190 */
void TelRegStartUpGuiInitAtt::Open(void *param)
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

/* 0x8100A324 */
void TelRegStartUpGuiInitAtt::Close()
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

/* 0x8100A42E */
void TelRegStartUpGuiInitAtt::Update(void *param)
{
}

/* 0x8100A430 */
const TelRegStartUpGuiInitAtt::EventHandler *TelRegStartUpGuiInitAtt::GetEventTable()
{
	return s_eventTable;
}

/* 0x8100A43A */
TelRegStartUpGuiInitAtt *TelRegStartUpGuiInitAtt::GetEventTarget()
{
	return this;
}

/* 0x8100A43C */
paf::IDParam TelRegStartUpGuiInitAtt::GetPageId() const
{
	return s_pageId;
}

/* 0x8100A464 */
void TelRegStartUpGuiInitAtt::OnInit(int32_t type, paf::ui::Handler *self,
				     paf::ui::Event *event, void *userdata)
{
	paf::ui::Text *title = TEL_REG_FIND_CHILD(paf::ui::Text, m_scene, kTitleText);

	if (title != NULL) {
		title->SetString(GetPlugin()->GetString(paf::IDParam(kTitleString)));
		AddEventHandler(title->m_parent, paf::IDParam(kTitleText),
			paf::ui::Handler::CB_STATE_READY, &TelRegStartUpGuiInitAtt::OnTitleReady,
			NULL);
	}

	paf::ui::Button *accept = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kAcceptButton);

	if (accept != NULL) {
		accept->Hide(0xFF, NULL, NULL, 0.0f);
		AddEventHandler(m_scene, paf::IDParam(kAcceptButton),
			paf::ui::ButtonBase::CB_BTN_DECIDE, &TelRegStartUpGuiInitAtt::OnAcceptChoice,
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
				&TelRegStartUpGuiInitAtt::OnTextReady, NULL);
			m_textWidthSet.insert(paf::map<paf::ui::Text *, bool>::value_type(text, false));
		}
	}

	paf::ui::Button *cancel = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kCancelButton);

	if (cancel != NULL) {
		cancel->Hide(0xFF, NULL, NULL, 0.0f);
		AddEventHandler(m_scene, paf::IDParam(kCancelButton),
			paf::ui::ButtonBase::CB_BTN_DECIDE, &TelRegStartUpGuiInitAtt::OnCancelChoice,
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
				&TelRegStartUpGuiInitAtt::OnTextReady, NULL);
			m_textWidthSet.insert(paf::map<paf::ui::Text *, bool>::value_type(text, false));
		}
	}

	paf::ui::Button *next = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kNextButton);

	if (next != NULL) {
		AddEventHandler(m_scene, paf::IDParam(kNextButton),
			paf::ui::ButtonBase::CB_BTN_DECIDE, &TelRegStartUpGuiInitAtt::OnNext, NULL);
		next->SetString(GetPlugin()->GetString(paf::IDParam(kNextString)));
		next->Disable(false);
	}

	paf::ui::Button *back = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kBackButton);

	if (back != NULL) {
		AddEventHandler(m_scene, paf::IDParam(kBackButton),
			paf::ui::ButtonBase::CB_BTN_DECIDE, &TelRegStartUpGuiInitAtt::OnBack, NULL);
		back->SetString(GetPlugin()->GetString(paf::IDParam(kBackString)));
		back->Disable(false);
	}
}

/* 0x8100B97C */
void TelRegStartUpGuiInitAtt::OnAcceptChoice(int32_t type, paf::ui::Handler *self,
					     paf::ui::Event *event, void *userdata)
{
	m_choice = kChoiceAccept;

	paf::ui::Widget *check = m_scene->FindChild(paf::IDParam(kAcceptCheck), 0);

	if (check != NULL)
		check->Show(0xFF, NULL, NULL, 0.0f);

	paf::ui::Widget *uncheck = m_scene->FindChild(paf::IDParam(kCancelCheck), 0);

	if (uncheck != NULL)
		uncheck->Hide(0xFF, NULL, NULL, 0.0f);

	paf::ui::Widget *text = m_scene->FindChild(paf::IDParam(kAcceptText), 0);

	if (text != NULL) {
		paf::ui::Text *scrolled = text->IsInherit(paf::ui::Text::TypeName())
			? static_cast<paf::ui::Text *>(text)
			: NULL;

		scrolled->StartAutoScroll(paf::ui::Text::SCROLL_TYPE_HORIZONTAL);
	}

	paf::ui::Widget *other = m_scene->FindChild(paf::IDParam(kCancelText), 0);

	if (other != NULL) {
		paf::ui::Text *stopped = other->IsInherit(paf::ui::Text::TypeName())
			? static_cast<paf::ui::Text *>(other)
			: NULL;

		stopped->StopAutoScroll();
	}
}

/* 0x8100BC04 */
void TelRegStartUpGuiInitAtt::OnCancelChoice(int32_t type, paf::ui::Handler *self,
					     paf::ui::Event *event, void *userdata)
{
	m_choice = kChoiceCancel;

	paf::ui::Widget *check = m_scene->FindChild(paf::IDParam(kCancelCheck), 0);

	if (check != NULL)
		check->Show(0xFF, NULL, NULL, 0.0f);

	paf::ui::Widget *uncheck = m_scene->FindChild(paf::IDParam(kAcceptCheck), 0);

	if (uncheck != NULL)
		uncheck->Hide(0xFF, NULL, NULL, 0.0f);

	paf::ui::Widget *text = m_scene->FindChild(paf::IDParam(kCancelText), 0);

	if (text != NULL) {
		paf::ui::Text *scrolled = text->IsInherit(paf::ui::Text::TypeName())
			? static_cast<paf::ui::Text *>(text)
			: NULL;

		scrolled->StartAutoScroll(paf::ui::Text::SCROLL_TYPE_HORIZONTAL);
	}

	paf::ui::Widget *other = m_scene->FindChild(paf::IDParam(kAcceptText), 0);

	if (other != NULL) {
		paf::ui::Text *stopped = other->IsInherit(paf::ui::Text::TypeName())
			? static_cast<paf::ui::Text *>(other)
			: NULL;

		stopped->StopAutoScroll();
	}
}

/* 0x8100BE8A */
void TelRegStartUpGuiInitAtt::OnNext(int32_t type, paf::ui::Handler *self,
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

/* 0x8100C1A8 */
void TelRegStartUpGuiInitAtt::OnBack(int32_t type, paf::ui::Handler *self,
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

/* 0x8100C4BA */
void TelRegStartUpGuiInitAtt::OnTextReady(int32_t type, paf::ui::Handler *self,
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

/* 0x8100C756 */
void TelRegStartUpGuiInitAtt::OnTitleReady(int32_t type, paf::ui::Handler *self,
					   paf::ui::Event *event, void *userdata)
{
	paf::ui::Widget *title = static_cast<paf::ui::Widget *>(self);

	if (title == NULL || !title->IsInherit(paf::ui::Text::TypeName()))
		return;

	paf::ui::ScrollView *view =
		TEL_REG_FIND_CHILD(paf::ui::ScrollView, m_scene, kTitleScrollView);

	if (view == NULL)
		return;

	paf::math::v2 viewSize = view->m_view_box_size;
	float space = viewSize.extract_y() - view->GetSize(0)->extract_y();

	if (space > 0.0f)
		view->SetViewFocus(paf::math::v2(0.0f, space), NULL, true, true);
}

/* 0x8100C944 */
void TelRegStartUpGuiInitAtt::OnPageIn(paf::Timer *timer, paf::ui::AnimListener *listener,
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
