#include "tel_footer_bar.h"
#include "tel_handler_base.h"

#include <ui_manager/ui_manager.h>
#include <graphics/drawobj/text_obj.h>

namespace telephony {
namespace settings {

static const paf::math::v4 s_footerPosNormal(0.0f, -272.0f, 0.0f, 0.0f);
static const paf::math::v4 s_footerPosHidden(0.0f, -336.0f, 0.0f, 0.0f);

static const SceUInt32 kHashPlaneFooterBase = 0x79E6C522u;
static const SceUInt32 kHashMainPageFooter = 0x3904B5BBu;
static const SceUInt32 kHashTemplateFooter = 0xD132E54Bu;
static const SceUInt32 kHashFooterBtn0 = 0xB858BCA8u;
static const SceUInt32 kHashFooterBtn1 = 0x69BD15B1u;
static const SceUInt32 kHashFooterBtn2 = 0x0F8620D1u;

/* 0x81109DB4 */
TelFooterBar::TelFooterBar(paf::ui::Widget *parentWidget,
			   const paf::vector<TelFooterButtonItem> &buttons,
			   int style,
			   TelFooterBarCallback *callback)
	: m_parentWidget(parentWidget),
	  m_callback(callback),
	  m_buttons(buttons),
	  m_style(style),
	  m_isOpen(false)
{
	m_plugin = paf::Plugin::Find("telephony_settings_plugin");
}

/* 0x81109DE4 */
TelFooterBar::~TelFooterBar()
{
}

/* 0x8110B144 */
bool TelFooterBar::IsOpen() const
{
	return m_isOpen;
}

/* 0x81109E40 */
paf::ui::Widget *TelFooterBar::OpenThreeButtonFooter()
{
	if (m_buttons.size() != 3)
		return NULL;

	paf::ui::Widget *base = m_parentWidget->FindChild(paf::IDParam(kHashPlaneFooterBase), 0);

	if (base == NULL) {
		paf::ui::Widget *parent = m_parentWidget->m_scene;
		paf::ui::Widget *footer = parent->FindChild(paf::IDParam(kHashMainPageFooter), 0);
		paf::Plugin::TemplateOpenParam param;

		if (m_plugin->TemplateOpen(footer, paf::IDParam(kHashTemplateFooter), param) == 0)
			base = m_parentWidget->FindChild(paf::IDParam(kHashPlaneFooterBase), 0);
		if (base == NULL)
			return NULL;
	}

	UIManager::showFooter();

	paf::ui::Button *btn0 = TEL_FIND_CHILD(base, paf::ui::Button, kHashFooterBtn0);
	paf::ui::Button *btn1 = TEL_FIND_CHILD(base, paf::ui::Button, kHashFooterBtn1);
	paf::ui::Button *btn2 = TEL_FIND_CHILD(base, paf::ui::Button, kHashFooterBtn2);

	if (btn0 != NULL && btn1 != NULL && btn2 != NULL) {
		btn0->SetString(m_buttons.at(0).label);
		btn0->m_user_data[0] = (void *)0;
		btn0->AddEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE,
				       OnButtonPressedStatic, this);
		btn0->AddEventCallback(0x00100004, OnButtonLayoutStatic, this);
		if (m_buttons.at(0).disabled)
			btn0->Disable(false);
		else
			btn0->Enable(false);

		btn1->SetString(m_buttons.at(1).label);
		btn1->m_user_data[0] = (void *)1;
		btn1->AddEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE,
				       OnButtonPressedStatic, this);
		btn1->AddEventCallback(0x00100004, OnButtonLayoutStatic, this);
		if (m_buttons.at(1).disabled)
			btn1->Disable(false);
		else
			btn1->Enable(false);

		btn2->SetString(m_buttons.at(2).label);
		btn2->m_user_data[0] = (void *)2;
		btn2->AddEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE,
				       OnButtonPressedStatic, this);
		btn2->AddEventCallback(0x00100004, OnButtonLayoutStatic, this);
		if (m_buttons.at(2).disabled)
			btn2->Disable(false);
		else
			btn2->Enable(false);

		ScePafWidget_21125870(btn0, 32);
	}
	return base;
}

/* 0x8110A6AA */
bool TelFooterBar::Open()
{
	if (m_parentWidget == NULL || m_style != 0)
		return false;
	if (OpenThreeButtonFooter() != NULL) {
		m_isOpen = true;
		return true;
	}
	return false;
}

/* 0x8110A6C8 */
paf::ui::Widget *TelFooterBar::CloseThreeButtonFooter()
{
	paf::ui::Widget *base = m_parentWidget->FindChild(paf::IDParam(kHashPlaneFooterBase), 0);

	if (base == NULL)
		return NULL;

	paf::ui::Button *btn0 = TEL_FIND_CHILD(base, paf::ui::Button, kHashFooterBtn0);
	paf::ui::Button *btn1 = TEL_FIND_CHILD(base, paf::ui::Button, kHashFooterBtn1);
	paf::ui::Button *btn2 = TEL_FIND_CHILD(base, paf::ui::Button, kHashFooterBtn2);

	if (btn0 != NULL && btn1 != NULL && btn2 != NULL) {
		btn0->DeleteEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE,
					  OnButtonPressedStatic, this);
		btn0->DeleteEventCallback(0x00100004, OnButtonLayoutStatic, this);

		btn1->DeleteEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE,
					  OnButtonPressedStatic, this);
		btn1->DeleteEventCallback(0x00100004, OnButtonLayoutStatic, this);

		btn2->DeleteEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE,
					  OnButtonPressedStatic, this);
		btn2->DeleteEventCallback(0x00100004, OnButtonLayoutStatic, this);
	}
	UIManager::hideFooter();
	return base;
}

/* 0x8110ABC0 */
void TelFooterBar::Close()
{
	if (m_style == 0) {
		if (CloseThreeButtonFooter() != NULL)
			m_isOpen = false;
	}
}

/* 0x8110ABDA */
paf::ui::Widget *TelFooterBar::UpdateThreeButtonFooter()
{
	if (m_buttons.size() != 3)
		return NULL;

	paf::ui::Widget *base = m_parentWidget->FindChild(paf::IDParam(kHashPlaneFooterBase), 0);

	if (base == NULL)
		return NULL;

	paf::ui::Button *btn0 = TEL_FIND_CHILD(base, paf::ui::Button, kHashFooterBtn0);
	paf::ui::Button *btn1 = TEL_FIND_CHILD(base, paf::ui::Button, kHashFooterBtn1);
	paf::ui::Button *btn2 = TEL_FIND_CHILD(base, paf::ui::Button, kHashFooterBtn2);

	if (btn0 != NULL && btn1 != NULL && btn2 != NULL) {
		btn0->SetString(m_buttons.at(0).label);
		if (m_buttons.at(0).disabled)
			btn0->Disable(false);
		else
			btn0->Enable(false);

		btn1->SetString(m_buttons.at(1).label);
		if (m_buttons.at(1).disabled)
			btn1->Disable(false);
		else
			btn1->Enable(false);

		btn2->SetString(m_buttons.at(2).label);
		if (m_buttons.at(2).disabled)
			btn2->Disable(false);
		else
			btn2->Enable(false);
	}
	return base;
}

/* 0x8110B12C */
void TelFooterBar::UpdateButtons(const paf::vector<TelFooterButtonItem> &buttons)
{
	m_buttons = buttons;
	if (m_style == 0)
		UpdateThreeButtonFooter();
}

void TelFooterBar::OnButtonPressedStatic(int type, paf::ui::Handler *handler,
					 paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)event;
	TelFooterBar *self = static_cast<TelFooterBar *>(userData);

	if (self != NULL && handler != NULL && self->m_callback != NULL) {
		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(handler);

		self->m_callback->OnFooterButtonPressed((int)(uintptr_t)w->m_user_data[0]);
	}
}

void TelFooterBar::OnButtonLayoutStatic(int type, paf::ui::Handler *handler,
					paf::ui::Event *event, void *userData)
{
	TelFooterBar *self = static_cast<TelFooterBar *>(userData);

	if (self != NULL)
		self->OnButtonLayout(type, handler, event);
}

/* 0x8110B14A */
void TelFooterBar::OnButtonLayout(int type, paf::ui::Handler *handler, paf::ui::Event *event)
{
	(void)type;
	(void)event;
	if (handler == NULL)
		return;
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(handler);

	if (!w->IsInherit(paf::ui::Button::TypeName()))
		return;
	paf::graph::TextObj *textObj =
		(w->GetDrawObj(1) != NULL &&
		 w->GetDrawObj(1)->IsInherit(paf::graph::TextObj::DrawObjType()))
			? static_cast<paf::graph::TextObj *>(w->GetDrawObj(1))
			: NULL;
	if (textObj == NULL)
		return;
	paf::math::v3 textSize = textObj->m_size;
	paf::math::v4 widgetSize = *w->GetSize(0);

	if (textSize.extract_x() + 10.0f + 10.0f > widgetSize.extract_x())
		textObj->SetStyleAttribute(paf::graph::TextStyleAttribute_Point, 0, 0, 22.0f);
}

} /* namespace settings */
} /* namespace telephony */
