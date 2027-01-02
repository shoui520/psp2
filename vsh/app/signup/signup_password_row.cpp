/*
 * signup_password_row.cpp: PasswordRow, the password / confirmation input
 * row (0x81024bf0..0x81025844).
 */
#include <stddef.h>
#include <stdint.h>
#include <graphics/drawobj/text_obj.h>
#include <plugin.h>
#include <widget/w_box.h>
#include <widget/w_button_base.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include "signup_env.h"
#include "signup_ui_rows.h"


#define RCO_MSG_SIGNIN_ID		0xC1C0718BU
#define RCO_MSG_SIGNIN_EMAIL_SUFFIX	0x7BDF597DU
#define RCO_MSG_PW			0x46F815EBU
#define RCO_MSG_PASSWORD_REENTER	0xBA366822U
#define RCO_MSG_DATE_OF_BIRTH		0x02987E29U
#define RCO_TEMPLATE_READONLY_ITEM	0x96AB39B8U
#define RCO_READONLY_ITEM_NAME		0x13C4B1B7U
#define RCO_READONLY_ITEM_TEXT		0x5C55C570U
#define RCO_TEMPLATE_PASSWORD_ITEM	0x40843CB6U
#define RCO_TEMPLATE_PASSWORD_DOB_WRAP	0x69612B94U
#define RCO_PASSWORD_DOB_BASE		0x6BA3196EU
#define RCO_PASSWORD_ITEM_NAME		0x772B8868U
#define RCO_PASSWORD_ITEM_BUTTON	0x907D567EU
#define RCO_PASSWORD_ITEM_PW_BASE	0xDB5548A9U
#define RCO_PASSWORD_ITEM_REENTER_BASE	0xBC8EA7A0U
#define RCO_PASSWORD_ITEM_HINT		0xC4F67398U
#define RCO_PASSWORD_ITEM_DESC		0x3C41D6E4U
#define RCO_TEMPLATE_HINT_PASSWORD	0xA1D83B04U

#define EV_TEXT_LAYOUT_READY		0x00100004

using namespace paf;
using namespace paf::ui;
using namespace paf::graph;

/* ---- PasswordRow ---- */

PasswordRow::PasswordRow()
	: m_passwordModel(NULL), m_confirmModel(NULL), m_onChanged(NULL)
{
}

PasswordRow::~PasswordRow()
{
	if (m_onChanged != NULL)
		delete m_onChanged;
}

void PasswordRow::Refresh()
{
	if (m_passwordModel != NULL && m_confirmModel != NULL) {
		m_password.Refresh(m_passwordModel->m_error);
		m_confirm.Refresh(m_confirmModel->m_error);
	}
}

void PasswordRow::Setup(Widget *parent, SignupPasswordField *password,
			SignupConfirmPasswordField *confirm,
			const SignupBirthDateModel *birthDate,
			Callback2<int32_t, const wchar_t *> *onChanged, bool openWrapper)
{
	m_passwordModel = password;
	m_confirmModel = confirm;
	m_onChanged = onChanged;
	SetupContainer(parent, true, openWrapper);

	int32_t result = SignupTemplateOpen(m_container, IDParam(RCO_TEMPLATE_PASSWORD_ITEM),
					    Plugin::TemplateOpenParam());
	if (result >= 0) {
		if (birthDate != NULL) {
			int32_t wrapResult = SignupTemplateOpen(
				m_container, IDParam(RCO_TEMPLATE_PASSWORD_DOB_WRAP),
				Plugin::TemplateOpenParam());
			if (wrapResult >= 0) {
				Widget *dobBase = m_container->FindChild(
					IDParam(RCO_PASSWORD_DOB_BASE), 0);
				int32_t readonlyResult = SignupTemplateOpen(
					dobBase, IDParam(RCO_TEMPLATE_READONLY_ITEM),
					Plugin::TemplateOpenParam());
				if (readonlyResult >= 0) {
					static_cast<Text *>(dobBase->FindChild(
						IDParam(RCO_READONLY_ITEM_NAME), 0))
						->SetString(wstring(SignupGetString(
							IDParam(RCO_MSG_DATE_OF_BIRTH))));
					static_cast<Text *>(dobBase->FindChild(
						IDParam(RCO_READONLY_ITEM_TEXT), 0))
						->SetString(birthDate->Format());
				}
			}
		}

		m_password.BindWidgets(
			m_container->FindChild(IDParam(RCO_PASSWORD_ITEM_NAME), 0),
			m_container->FindChild(IDParam(RCO_PASSWORD_ITEM_BUTTON), 0),
			IDParam(RCO_MSG_PW), m_passwordModel,
			new MemberCallback1<PasswordRow, const wchar_t *>(
				this, &PasswordRow::OnFieldChanged,
				reinterpret_cast<void *>(0)));

		m_password.m_container = m_container->FindChild(
			IDParam(RCO_PASSWORD_ITEM_PW_BASE), 0);
		m_password.m_button.m_hintCallback =
			new MemberCallback2<PasswordRow, Widget *, Callback0 *>(
				this, &PasswordRow::OnHintPressed, NULL);

		m_confirm.Setup(
			m_container->FindChild(IDParam(RCO_PASSWORD_ITEM_REENTER_BASE), 0),
			IDParam(RCO_MSG_PASSWORD_REENTER), IDParam(RCO_MSG_PW),
			m_confirmModel,
			new MemberCallback1<PasswordRow, const wchar_t *>(
				this, &PasswordRow::OnFieldChanged,
				reinterpret_cast<void *>(1)),
			false);

		Widget *hintBtn = m_container->FindChild(
			IDParam(RCO_PASSWORD_ITEM_HINT), 0);
		hintBtn->AddEventListener(
			ButtonBase::CB_BTN_DECIDE,
			new MemberEventListener<PasswordRow>(
				this, &PasswordRow::OnHintButton, NULL),
			false);

		m_container->FindChild(IDParam(RCO_PASSWORD_ITEM_DESC), 0)
			->AddEventListener(
				EV_TEXT_LAYOUT_READY,
				new MemberEventListener<PasswordRow>(
					this, &PasswordRow::OnDescReady, NULL),
				false);

		hintBtn->m_focus_in_group = false;
		Refresh();
	}
}


Widget *PasswordRow::GetPasswordBaseWidget(int32_t index) const
{
	return (index == 1) ? m_confirm.m_container : m_password.m_container;
}

void PasswordRow::OnFieldChanged(const wchar_t *text, void *userData)
{
	if (m_onChanged != NULL)
		m_onChanged->Invoke(static_cast<int32_t>(reinterpret_cast<intptr_t>(userData)),
				    text);
}

void PasswordRow::OnHintPressed(Widget *anchor, Callback0 *onClosed, void *userData)
{
	(void)userData;
	SignupHintDialogOpen(IDParam(RCO_MSG_PW), IDParam(RCO_TEMPLATE_HINT_PASSWORD),
			     anchor->m_scene, onClosed);
}

void PasswordRow::OnHintButton(EventListener *listener, int32_t type,
			       Handler *self, Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)e;
	(void)userData;
	OnHintPressed(static_cast<Widget *>(self), NULL, NULL);
}

void PasswordRow::OnDescReady(EventListener *listener, int32_t type, Handler *self,
			      Event *e, void *userData)
{
	(void)type;
	(void)e;
	(void)userData;
	Text *desc = static_cast<Text *>(self);
	TextObj *textObj = static_cast<TextObj *>(desc->GetDrawObj(0));
	desc->DeleteEventListener(EV_TEXT_LAYOUT_READY, listener);

	uint32_t lineCount = 0;
	desc->GetLineCount(lineCount);
	if (lineCount > 1) {
		math::v4 pos = desc->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		math::v4 newPos = pos;
		newPos.set_x(0.0f);
		desc->SetPos(newPos, NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		desc->SetAlign(0, desc->m_align_y, desc->m_align_z, NULL);
		textObj->SetLayoutAttribute(static_cast<TextLayoutAttribute>(0), 1);
	} else {
		math::v2 bounds;
		desc->GetBounds(bounds);
		if (bounds.extract_x() > 446.0f) {
			float x = desc->GetSize(0)->extract_x() * 0.5f;
			math::v4 pos = desc->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			math::v4 newPos = pos;
			newPos.set_x(x);
			desc->SetPos(newPos, NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
			desc->SetAlign(2, desc->m_align_y, desc->m_align_z, NULL);
			textObj->SetLayoutAttribute(static_cast<TextLayoutAttribute>(0), 2);
		}
	}
}
