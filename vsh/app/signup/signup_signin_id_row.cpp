/*
 * signup_signin_id_row.cpp: SignInIdRow and its name-ready callback
 * (0x81027ba0..0x810283e0).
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
#define RCO_MSG_SIGNIN_EMAIL_EXAMPLE	0xB459CB1FU
#define RCO_MSG_SIGNIN_NAME_DESC	0xC6386AD8U
#define RCO_TEMPLATE_SIGNIN_ID_ITEM	0xF9C9550DU
#define RCO_SIGNIN_ID_ITEM_NAME_DESC	0xF8943280U
#define RCO_SIGNIN_ID_ITEM_NAME		0x2B165F49U
#define RCO_SIGNIN_ID_ITEM_BUTTON	0xCBCF33CBU
#define RCO_SIGNIN_ID_ITEM_HINT		0x614BCF10U
#define RCO_SIGNIN_ID_ITEM_NAME_BASE	0xCD6C7E36U
#define RCO_TEMPLATE_HINT_SIGNIN_ID	0x4B8A4461U
#define RCO_TEMPLATE_HINT_SIGNIN_EX	0xB260DEB3U

#define EV_WIDGET_SHOW_COMPLETE		0x20100004

using namespace paf;
using namespace paf::ui;

static void OnSignInIdNameReady(int32_t type, Handler *self, Event *e, void *userData);

/* ---- SignInIdRow ---- */

SignInIdRow::SignInIdRow()
	: m_model(NULL)
{
}

SignInIdRow::~SignInIdRow()
{
}

void SignInIdRow::Refresh()
{
	if (m_model != NULL)
		InputRow::Refresh(m_model->m_error);
}

void SignInIdRow::Setup(Widget *parent, SignInIdField *model,
			Callback1<const wchar_t *> *onChanged, bool openWrapper)
{
	m_model = model;
	SetupContainer(parent, false, openWrapper);
	int32_t result = SignupTemplateOpen(m_container,
					    IDParam(RCO_TEMPLATE_SIGNIN_ID_ITEM),
					    Plugin::TemplateOpenParam());
	if (result < 0) {
		if (onChanged != NULL)
			delete onChanged;
		return;
	}

	uint32_t kCountryJp = 'j' | ('p' << 8);
	if (g_signupRegion->m_country.EqualsCodeRaw(&kCountryJp)) {
		static_cast<Text *>(m_container->FindChild(
			IDParam(RCO_SIGNIN_ID_ITEM_NAME_DESC), 0))
			->SetString(wstring(SignupGetString(
				IDParam(RCO_MSG_SIGNIN_NAME_DESC))));
	}

	BindWidgets(
		m_container->FindChild(IDParam(RCO_SIGNIN_ID_ITEM_NAME), 0),
		m_container->FindChild(IDParam(RCO_SIGNIN_ID_ITEM_BUTTON), 0),
		IDParam(RCO_MSG_SIGNIN_ID), m_model, onChanged);
	m_button.SetGuideText(IDParam(RCO_MSG_SIGNIN_EMAIL_EXAMPLE));
	m_button.m_hintCallback =
		new MemberCallback2<SignInIdRow, Widget *, Callback0 *>(
			this, &SignInIdRow::OnHintPressed, NULL);

	Widget *hintBtn = m_container->FindChild(IDParam(RCO_SIGNIN_ID_ITEM_HINT), 0);
	hintBtn->AddEventListener(
		ButtonBase::CB_BTN_DECIDE,
		new MemberEventListener<SignInIdRow>(
			this, &SignInIdRow::OnHintButton, NULL),
		false);

	{
		IDParam nameId(RCO_SIGNIN_ID_ITEM_NAME);
		Widget *nameWidget = m_container->FindChild(nameId, 0);
		IDParam baseId(RCO_SIGNIN_ID_ITEM_NAME_BASE);
		Widget *nameBase = m_container->FindChild(baseId, 0);
		nameWidget->AddEventListener(
			EV_WIDGET_SHOW_COMPLETE,
			new EventCBListener(OnSignInIdNameReady, nameBase),
			false);
	}

	hintBtn->m_focus_in_group = false;
	Refresh();
}


static void OnSignInIdNameReady(int32_t type, Handler *self, Event *e, void *userData)
{
	(void)type;
	(void)e;
	Text *textWidget = static_cast<Text *>(self);
	Box *nameBase = static_cast<Box *>(userData);
	uint32_t lineCount = 0;
	textWidget->GetLineCount(lineCount);
	if (lineCount > 1) {
		const Box::LayoutVars &cur = nameBase->GetLayoutVars();
		Box::LayoutVars vars;
		vars.min_size = cur.min_size;
		vars.max_size = cur.max_size;
		vars.space_adjust = cur.space_adjust;
		vars.space = 4.0f;
		vars.top_margin = cur.top_margin;
		vars.bottom_margin = cur.bottom_margin;
		vars.left_margin = cur.left_margin;
		vars.right_margin = cur.right_margin;
		vars.children_align_x = cur.children_align_x;
		vars.children_align_y = cur.children_align_y;
		vars.boundary_mode_x = cur.boundary_mode_x;
		vars.boundary_mode_y = cur.boundary_mode_y;
		nameBase->SetLayoutVars(vars);
	}
	textWidget->DeleteEventCallback(EV_WIDGET_SHOW_COMPLETE, OnSignInIdNameReady, userData);
}

void SignInIdRow::OnHintPressed(Widget *anchor, Callback0 *onClosed, void *userData)
{
	(void)userData;
	SignupHintDialogOpen(IDParam(RCO_MSG_SIGNIN_ID), IDParam(RCO_TEMPLATE_HINT_SIGNIN_ID),
			     anchor->m_scene, onClosed);
	uint32_t kCountryJp = 'j' | ('p' << 8);
	if (g_signupRegion->m_country.EqualsCodeRaw(&kCountryJp)) {
		Widget *scrollBase = SignupHintDialogGetScrollBase();
		if (scrollBase != NULL) {
			SignupTemplateOpen(scrollBase, IDParam(RCO_TEMPLATE_HINT_SIGNIN_EX),
					   Plugin::TemplateOpenParam());
		}
	}
}

void SignInIdRow::OnHintButton(EventListener *listener, int32_t type,
			       Handler *self, Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)e;
	(void)userData;
	OnHintPressed(static_cast<Widget *>(self), NULL, NULL);
}
