/*
 * tel_reg_message_gui_initial_setup.cpp: TelRegMessageGuiInitialSetup
 * (3.650.011-CEX: 0x81015700..0x810164EF).
 */
#define TEL_OBSERVABLE_IMPL_NOINLINE_CTOR
#include <stddef.h>
#include <plugin.h>
#include <thread/thread.h>
#include <timer/timer.h>
#include <widget/w_box.h>
#include <widget/w_busyindicator.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_text.h>
#include "tel_reg_gui_page_transition.h"
#include "tel_reg_message_gui_initial_setup.h"

namespace telephony {
namespace reg {
namespace gui {

namespace {

/* the page's template, opened into the page; its widgets */
const uint32_t kMessageTemplate = 0x725932DC;
const uint32_t kButton = 0x2D9D21E6;
const uint32_t kMessageBox = 0x6B15EC41;
const uint32_t kMessageText = 0x1408C6C5;
const uint32_t kBusyIndicator = 0xBF109E7D;

/* how far the message moves down when the page has a button */
const float kMessageBoxButtonOffset = 30.0f;

/* how the button and the message fade in once the page is in */
const float kFadeInTime = 500.0f;
const float kFadeInDelay = 300.0f;

/* how the page comes in and goes out by default: the setup's next page, forward */
const int32_t kDefaultInTransition = 2;
const int32_t kDefaultOutTransition = 1;

/* the ways a page comes in: forward, or as the last page */
const int32_t kWayForward = 1;
const int32_t kWayLast = 3;

paf::IDParam s_pageId(TEL_REG_GUI_ID_MESSAGE);

/* the page adds its one handler when it has a button */
TelRegMessageGuiInitialSetup::EventHandler s_eventTable[] = {
	{ 0, 0, NULL, NULL }
};

} /* namespace */

/* 0x81015700 */
TelRegMessageGuiInitialSetup::TelRegMessageGuiInitialSetup()
	: telephony::gui::common::TelObservableImpl<TelRegGuiPage>("SceTelRegStartUpGui"),
	  m_mutex("SceTelRegMessageGuiInitialSetup", 0),
	  m_cond(m_mutex, "SceTelRegMessageGuiInitialSetupCond")
{
	m_param.m_messageId = 0;
	m_param.m_buttonLabelId = 0;
	m_param.m_busy = false;
	m_param.m_inTransition = kDefaultInTransition;
	m_param.m_outTransition = kDefaultOutTransition;
}

/* 0x81015780 */
TelRegMessageGuiInitialSetup::~TelRegMessageGuiInitialSetup()
{
}

/* 0x8101583C */
void TelRegMessageGuiInitialSetup::Open(void *param)
{
	paf::thread::RMutex::main_thread_mutex.Lock();
	m_param = *static_cast<TelRegMessageGuiForInitParam *>(param);

	int32_t way = s_transition.m_direction;

	if (way != 0) {
		switch (m_param.m_inTransition) {
		case 1:
			way = kWayLast;
			s_transition.m_direction = kWayLast;
			break;
		case 2:
			way = kWayForward;
			s_transition.m_direction = kWayForward;
			break;
		}
	}

	paf::ui::Widget *scene = OpenPage();

	if (scene != NULL)
		GetPlugin()->TemplateOpen(scene, paf::IDParam(kMessageTemplate),
			paf::Plugin::TemplateOpenParam());
	s_transition.PageIn(scene, way, OnPageInFinished, this);
	paf::thread::RMutex::main_thread_mutex.Unlock();

	m_mutex.Lock();
	m_cond.Wait(0);
	m_mutex.Unlock();
}

/* 0x81015994 */
void TelRegMessageGuiInitialSetup::Close()
{
	s_transition.BackgroundOut(m_param.m_outTransition);
	TelRegGuiPageTransition::SlideOut(m_param.m_outTransition, m_scene, OnSlideOutFinished,
		this);

	m_mutex.Lock();
	m_cond.Wait(0);
	m_mutex.Unlock();

	paf::thread::RMutex::main_thread_mutex.Lock();
	ClosePage();
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

/* 0x81015A1A */
void TelRegMessageGuiInitialSetup::Update(void *param)
{
}

/* 0x81015A1C */
const TelRegMessageGuiInitialSetup::EventHandler *TelRegMessageGuiInitialSetup::GetEventTable()
{
	return s_eventTable;
}

/* 0x81015A26 */
TelRegMessageGuiInitialSetup *TelRegMessageGuiInitialSetup::GetEventTarget()
{
	return this;
}

/* 0x81015A28 */
paf::IDParam TelRegMessageGuiInitialSetup::GetPageId() const
{
	return s_pageId;
}

/* 0x81015A50 */
void TelRegMessageGuiInitialSetup::OnInit(int32_t type, paf::ui::Handler *self,
					  paf::ui::Event *event, void *userdata)
{
	paf::ui::Button *button = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kButton);

	if (button != NULL) {
		if (m_param.m_buttonLabelId != 0) {
			button->SetString(paf::wstring(
				GetPlugin()->GetString(paf::IDParam(m_param.m_buttonLabelId))));
			button->Hide(0xFF, NULL, NULL, 0.0f);
			button->Show(0xFF, new paf::Timer(kFadeInTime), NULL, kFadeInDelay);
			AddEventHandler(m_scene, paf::IDParam(kButton),
				paf::ui::ButtonBase::CB_BTN_DECIDE,
				&TelRegMessageGuiInitialSetup::OnButtonDecide, NULL);

			paf::ui::Box *messageBox =
				TEL_REG_FIND_CHILD(paf::ui::Box, m_scene, kMessageBox);

			if (messageBox != NULL) {
				paf::math::v4 pos = messageBox->GetPos(0, NULL,
					paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));

				pos.set_y(pos.extract_y() + kMessageBoxButtonOffset);
				messageBox->SetPos(pos);
			}
		} else {
			button->m_parent->DestroyWidget();
		}
	}
	if (m_param.m_messageId != 0) {
		paf::ui::Text *message = TEL_REG_FIND_CHILD(paf::ui::Text, m_scene, kMessageText);

		if (message != NULL) {
			message->SetString(paf::wstring(
				GetPlugin()->GetString(paf::IDParam(m_param.m_messageId))));
			message->Hide(0xFF, NULL, NULL, 0.0f);
			message->Show(0xFF, new paf::Timer(kFadeInTime), NULL, kFadeInDelay);
		}
	}
	if (m_param.m_busy) {
		paf::ui::BusyIndicator *busy =
			TEL_REG_FIND_CHILD(paf::ui::BusyIndicator, m_scene, kBusyIndicator);

		if (busy != NULL)
			busy->Start();
	}
}

/* 0x81016420 */
void TelRegMessageGuiInitialSetup::OnButtonDecide(int32_t type, paf::ui::Handler *self,
						  paf::ui::Event *event, void *userdata)
{
	TelEventInfo closed(TEL_REG_GUI_EVENT_MESSAGE_CLOSED, -1, -1);

	NotifyObservers(closed);
}

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
