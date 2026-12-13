/*
 * tel_reg_message_gui.cpp: TelRegMessageGui (3.650.011-CEX: 0x81014BBC..0x810156FF).
 */
#define TEL_OBSERVABLE_IMPL_NOINLINE_CTOR
#include <stddef.h>
#include <plugin.h>
#include <thread/thread.h>
#include <widget/w_box.h>
#include <widget/w_busyindicator.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_text.h>
#include "tel_reg_message_gui.h"

namespace telephony {
namespace reg {
namespace gui {

namespace {

/* the page's template, opened into the page; its widgets */
const uint32_t kMessageTemplate = 0x0D2F8DB8;
const uint32_t kButton = 0x79564F7E;
const uint32_t kMessageBox = 0xF067F927;
const uint32_t kMessageText = 0x54E22EF7;
const uint32_t kBusyIndicator = 0x53908072;

/* how far the message moves down when the page has a button */
const float kMessageBoxButtonOffset = 30.0f;

paf::IDParam s_pageId(TEL_REG_GUI_ID_MESSAGE);

/* the page adds its one handler when it has a button */
TelRegMessageGui::EventHandler s_eventTable[] = {
	{ 0, 0, NULL, NULL }
};

} /* namespace */

/* 0x81014BBC */
TelRegMessageGui::TelRegMessageGui()
	: telephony::gui::common::TelObservableImpl<TelRegGuiPage>("SceTelRegStartUpGui")
{
	m_param.m_messageId = 0;
	m_param.m_buttonLabelId = 0;
	m_param.m_busy = false;
}

/* 0x81014C0C */
TelRegMessageGui::~TelRegMessageGui()
{
}

/* 0x81014CB4 */
void TelRegMessageGui::Open(void *param)
{
	paf::thread::RMutex::main_thread_mutex.Lock();
	m_param = *static_cast<TelRegMessageGuiParam *>(param);

	paf::ui::Widget *scene = OpenPage();

	if (scene != NULL)
		GetPlugin()->TemplateOpen(scene, paf::IDParam(kMessageTemplate),
			paf::Plugin::TemplateOpenParam());
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

/* 0x81014D80 */
void TelRegMessageGui::Close()
{
	paf::thread::RMutex::main_thread_mutex.Lock();
	ClosePage();
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

/* 0x81014DA2 */
void TelRegMessageGui::Update(void *param)
{
}

/* 0x81014DA4 */
const TelRegMessageGui::EventHandler *TelRegMessageGui::GetEventTable()
{
	return s_eventTable;
}

/* 0x81014DAE */
TelRegMessageGui *TelRegMessageGui::GetEventTarget()
{
	return this;
}

/* 0x81014DB0 */
paf::IDParam TelRegMessageGui::GetPageId() const
{
	return s_pageId;
}

/* 0x81014DD8 */
void TelRegMessageGui::OnInit(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
			      void *userdata)
{
	paf::ui::Button *button = TEL_REG_FIND_CHILD(paf::ui::Button, m_scene, kButton);

	if (button == NULL)
		return;
	if (m_param.m_buttonLabelId != 0) {
		button->SetString(
			paf::wstring(GetPlugin()->GetString(paf::IDParam(m_param.m_buttonLabelId))));
		AddEventHandler(m_scene, paf::IDParam(kButton), paf::ui::ButtonBase::CB_BTN_DECIDE,
			&TelRegMessageGui::OnButtonDecide, NULL);

		paf::ui::Box *messageBox = TEL_REG_FIND_CHILD(paf::ui::Box, m_scene, kMessageBox);

		if (messageBox != NULL) {
			paf::math::v4 pos =
				messageBox->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));

			pos.set_y(pos.extract_y() + kMessageBoxButtonOffset);
			messageBox->SetPos(pos);
		}
	} else {
		button->m_parent->DestroyWidget();
	}
	if (m_param.m_messageId != 0) {
		paf::ui::Text *message = TEL_REG_FIND_CHILD(paf::ui::Text, m_scene, kMessageText);

		if (message != NULL)
			message->SetString(
				paf::wstring(GetPlugin()->GetString(paf::IDParam(m_param.m_messageId))));
	}
	if (m_param.m_busy)
		TEL_REG_FIND_CHILD(paf::ui::BusyIndicator, m_scene, kBusyIndicator)->Start();
}

/* 0x810155E8 */
void TelRegMessageGui::OnButtonDecide(int32_t type, paf::ui::Handler *self,
				      paf::ui::Event *event, void *userdata)
{
	TelEventInfo closed(TEL_REG_GUI_EVENT_MESSAGE_CLOSED, -1, -1);

	NotifyObservers(closed);
}

/* 0x81015632 */
void TelRegMessageGui::OnCancel(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
				void *userdata)
{
	TelEventInfo canceled(TEL_REG_GUI_EVENT_MESSAGE_CANCELED, -1, -1);

	NotifyObservers(canceled);
}

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
