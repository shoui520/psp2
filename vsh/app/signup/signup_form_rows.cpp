/*
 * signup_form_rows.cpp: Reusable form row widgets, CheckBoxController,
 * InputButton, InputRow, NaviBar (0x8101aebc..0x8101ce90,
 * 0x81020170..0x81021538, 0x81022cd2..0x81022fa8, 0x81023cd4..0x81025aa0,
 * 0x81027790..0x810283e0, 0x81034580..0x8103468e).
 */
#include <stddef.h>
#include <stdint.h>
#include <graphics/drawobj/text_obj.h>
#include <plugin.h>
#include <widget/w_box.h>
#include <widget/w_button_base.h>
#include <widget/w_check_box.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include "signup_env.h"
#include "signup_ui_rows.h"

using namespace paf;
using namespace paf::ui;
using namespace paf::graph;

/* Forward declaration from vsh/app/common/src/signin_ext/list_edge.cpp */
class ListEdge {
public:
	void AttachTarget(Widget *targetWidget);
};

#define RCO_TEMPLATE_READONLY_ITEM	0x96AB39B8U
#define RCO_READONLY_ITEM_NAME		0x13C4B1B7U
#define RCO_READONLY_ITEM_TEXT		0x5C55C570U
#define RCO_TEMPLATE_CHECK_ITEM		0x6F5E7511U
#define RCO_CHECK_ITEM_CHECKBOX		0xB7CE8F76U
#define RCO_CHECK_ITEM_DESC		0xC0470E4DU
#define RCO_TEMPLATE_INPUT_ITEM		0xA23E30E9U
#define RCO_INPUT_ITEM_NAME		0x1F717488U
#define RCO_INPUT_ITEM_BUTTON		0x77CBEFD6U
#define RCO_TEMPLATE_NAME_ITEM		0x4069672AU
#define RCO_NAME_ITEM_TITLE		0x525E829EU
#define RCO_NAME_ITEM_1ST_BASE		0xB152FC08U
#define RCO_NAME_ITEM_2ND_BASE		0xC8DFC9FFU
#define RCO_TEMPLATE_PASSWORD_ITEM	0x40843CB6U
#define RCO_TEMPLATE_PASSWORD_DOB_WRAP	0x69612B94U
#define RCO_PASSWORD_DOB_BASE		0x6BA3196EU
#define RCO_PASSWORD_ITEM_NAME		0x772B8868U
#define RCO_PASSWORD_ITEM_BUTTON	0x907D567EU
#define RCO_PASSWORD_ITEM_PW_BASE	0xDB5548A9U
#define RCO_PASSWORD_ITEM_REENTER_BASE	0xBC8EA7A0U
#define RCO_PASSWORD_ITEM_HINT		0xC4F67398U
#define RCO_PASSWORD_ITEM_DESC		0x3C41D6E4U
#define RCO_TEMPLATE_RRN_ITEM		0x6E87E4C2U
#define RCO_RRN_ITEM_NAME		0xD0A752B7U
#define RCO_RRN_ITEM_HYPHEN		0xD33AB809U
#define RCO_RRN_ITEM_LAST		0x57EE3E29U
#define RCO_RRN_ITEM_FIRST		0x74CC880FU
#define RCO_TEMPLATE_SIGNIN_ID_ITEM	0xF9C9550DU
#define RCO_SIGNIN_ID_ITEM_NAME_DESC	0xF8943280U
#define RCO_SIGNIN_ID_ITEM_NAME		0x2B165F49U
#define RCO_SIGNIN_ID_ITEM_BUTTON	0xCBCF33CBU
#define RCO_SIGNIN_ID_ITEM_HINT		0x614BCF10U
#define RCO_SIGNIN_ID_ITEM_NAME_BASE	0xCD6C7E36U
#define RCO_TEMPLATE_HINT_ONLINE_ID	0x0DBBAD2CU
#define RCO_TEMPLATE_HINT_PASSWORD	0xA1D83B04U
#define RCO_TEMPLATE_HINT_SIGNIN_ID	0x4B8A4461U
#define RCO_TEMPLATE_HINT_SIGNIN_EX	0xB260DEB3U
#define RCO_TEMPLATE_NAVI		0xEB67F49FU
#define RCO_NAVI_BASE_BG		0xCCA8F3EEU
#define RCO_NAVI_BASE			0xE8125EABU
#define RCO_NAVI_BACK			0xA685B4B3U
#define RCO_NAVI_NEXT			0xB9085902U

#define RCO_MSG_SIGNIN_ID		0xC1C0718BU
#define RCO_MSG_SIGNIN_EMAIL_SUFFIX	0x7BDF597DU
#define RCO_MSG_SIGNIN_EMAIL_EXAMPLE	0xB459CB1FU
#define RCO_MSG_SIGNIN_NAME_DESC	0xC6386AD8U
#define RCO_MSG_ONLINE_ID		0x40010FBFU
#define RCO_MSG_PW			0x46F815EBU
#define RCO_MSG_PASSWORD_REENTER	0xBA366822U
#define RCO_MSG_DATE_OF_BIRTH		0x02987E29U
#define RCO_MSG_GENDER_OPTIONAL		0x79286A18U
#define RCO_MSG_NAME			0x5231C770U
#define RCO_MSG_RRN_KR			0x7CF8D9E6U

#define EV_WIDGET_SHOW_COMPLETE		0x20100004
#define EV_TEXT_LAYOUT_READY		0x00100004

/* ---- CheckRow ---- */

CheckRow::CheckRow()
{
}

CheckRow::~CheckRow()
{
}

void CheckRow::Setup(Widget *parent, const IDParam &descId, OptInEntry *entry,
		     Callback1<bool> *onChanged, bool openWrapper)
{
	SetupContainer(parent, false, openWrapper);
	int32_t result = SignupTemplateOpen(m_container, IDParam(RCO_TEMPLATE_CHECK_ITEM), Plugin::TemplateOpenParam());
	if (result < 0) {
		if (onChanged != NULL)
			delete onChanged;
		return;
	}

	CheckBox *checkBox = static_cast<CheckBox *>(
		m_container->FindChild(IDParam(RCO_CHECK_ITEM_CHECKBOX), 0));
	Text *desc = static_cast<Text *>(
		m_container->FindChild(IDParam(RCO_CHECK_ITEM_DESC), 0));
	checkBox->m_name.SetIDHash(0);
	desc->m_name.SetIDHash(0);

	const wchar_t *str = SignupGetString(descId);
	desc->SetString(wstring(str));
	m_check.Bind(checkBox, entry, onChanged);
}

void CheckRow::Refresh()
{
	m_check.Refresh();
}

/* ---- DateRow ---- */

DateRow::DateRow()
	: m_model(NULL)
{
}

DateRow::~DateRow()
{
}

void DateRow::Setup(Widget *parent, const IDParam &labelId, const IDParam &titleId,
		    SignupBirthDateModel *model, Callback1<SignupBirthDateModel *> *onSelected,
		    bool openWrapper)
{
	m_model = model;
	SetupContainer(parent, false, openWrapper);
	int32_t result = SignupTemplateOpen(m_container, IDParam(RCO_TEMPLATE_INPUT_ITEM), Plugin::TemplateOpenParam());
	if (result < 0) {
		if (onSelected != NULL)
			delete onSelected;
		return;
	}

	Widget *label = m_container->FindChild(IDParam(RCO_INPUT_ITEM_NAME), 0);
	Widget *button = m_container->FindChild(IDParam(RCO_INPUT_ITEM_BUTTON), 0);
	label->m_name.SetIDHash(0);
	button->m_name.SetIDHash(0);
	m_label.Bind(label, labelId);
	m_button.Bind(button, titleId, model, onSelected);
}

void DateRow::Refresh()
{
	if (m_model == NULL)
		return;
	m_label.SetError(m_model->m_error);
	m_button.RefreshText();
}

/* ---- InputButton ---- */

InputButton::InputButton()
	: m_button(NULL), m_field(NULL), m_onChanged(NULL), m_hintCallback(NULL)
{
}

InputButton::~InputButton()
{
	if (m_onChanged != NULL)
		delete m_onChanged;
	if (m_hintCallback != NULL)
		delete m_hintCallback;
}

void InputButton::Bind(Widget *button, const IDParam &titleId, TextInputField *field,
		       Callback1<const wchar_t *> *onChanged)
{
	m_button = button;
	m_titleId = titleId;
	m_field = field;
	m_onChanged = onChanged;
	if (field->m_fieldType == 7) {
		TextObj *textObj = static_cast<TextObj *>(m_button->GetDrawObj(1));
		textObj->SetStyleAttribute(static_cast<TextStyleAttribute>(11), 0, 0, true);
	}
	m_button->AddEventListener(
		ButtonBase::CB_BTN_DECIDE,
		new MemberEventListener<InputButton>(
			this, &InputButton::OnButtonPressed, NULL),
		false);
}

void InputButton::SetGuideText(const IDParam &guideId)
{
	m_guideId = guideId;
	if (m_button == NULL)
		return;
	TextObj *textObj = static_cast<TextObj *>(m_button->GetDrawObj(1));
	if (textObj == NULL)
		return;
	const wchar_t *guide = SignupGetString(m_guideId);
	textObj->SetPlaceholderString(wstring(guide));
}

void InputButton::SetCautionText(const IDParam &cautionId)
{
	m_cautionId = cautionId;
}

void InputButton::RefreshText()
{
	if (m_button == NULL || m_field == NULL)
		return;
	const wchar_t *text = m_field->c_str();
	m_button->SetString(wstring(text));
}

void InputButton::OnButtonPressed(EventListener *listener, int32_t type, Handler *self,
				  Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	(void)userData;

	SignupImeDialogParam param = {};
	param.fadeTarget = m_button;
	param.field = m_field;
	param.callback = new MemberCallback1<InputButton, const wchar_t *>(
		this, &InputButton::OnImeResult, NULL);
	param.hintCallback = m_hintCallback;
	param.guideText = SignupGetString(m_guideId);

	wstring title;
	const wchar_t *titleText;
	if (m_titleId.GetIDHash() == RCO_MSG_SIGNIN_ID) {
		title.assign(SignupGetString(IDParam(RCO_MSG_SIGNIN_ID)));
		title.append(L" ");
		title.append(SignupGetString(IDParam(RCO_MSG_SIGNIN_EMAIL_SUFFIX)));
		titleText = title.c_str();
	} else {
		titleText = SignupGetString(m_titleId);
	}
	param.title = titleText;
	if (m_cautionId.GetIDHash() != 0)
		param.caution = SignupGetString(m_cautionId);

	SignupImeDialogOpen(&param);
}

void InputButton::OnImeResult(const wchar_t *text, void *userData)
{
	(void)userData;
	if (text != NULL && m_onChanged != NULL)
		m_onChanged->Invoke(text);
}

/* ---- InputRow ---- */

void InputRow::BindWidgets(Widget *labelWidget, Widget *buttonWidget, const IDParam &labelId,
			   const IDParam &titleId, TextInputField *field,
			   Callback1<const wchar_t *> *onChanged)
{
	m_label.Bind(labelWidget, labelId);
	m_button.Bind(buttonWidget, titleId, field, onChanged);
}

void InputRow::Setup(Widget *parent, const IDParam &labelId, const IDParam &titleId,
		     TextInputField *field, Callback1<const wchar_t *> *onChanged,
		     bool openWrapper)
{
	SetupContainer(parent, false, openWrapper);
	int32_t result = SignupTemplateOpen(m_container, IDParam(RCO_TEMPLATE_INPUT_ITEM), Plugin::TemplateOpenParam());
	if (result < 0) {
		if (onChanged != NULL)
			delete onChanged;
		return;
	}

	Widget *label = m_container->FindChild(IDParam(RCO_INPUT_ITEM_NAME), 0);
	Widget *button = m_container->FindChild(IDParam(RCO_INPUT_ITEM_BUTTON), 0);
	label->m_name.SetIDHash(0);
	button->m_name.SetIDHash(0);
	BindWidgets(label, button, labelId, titleId, field, onChanged);
}

void InputRow::Refresh(int32_t errorCode)
{
	m_label.SetError(errorCode);
	m_button.RefreshText();
}

/* ---- ListSelectRow ---- */

ListSelectRow::ListSelectRow()
{
}

ListSelectRow::~ListSelectRow()
{
}

void ListSelectRow::BindWidgets(Widget *labelWidget, Widget *buttonWidget,
				const IDParam &labelId, const IDParam &titleId,
				ListModel *model, Callback1<int32_t> *onSelected)
{
	m_label.Bind(labelWidget, labelId);
	m_button.Bind(buttonWidget, titleId, model, onSelected);
}

void ListSelectRow::Setup(Widget *parent, const IDParam &labelId, const IDParam &titleId,
			  ListModel *model, Callback1<int32_t> *onSelected, bool openWrapper)
{
	SetupContainer(parent, false, openWrapper);
	int32_t result = SignupTemplateOpen(m_container, IDParam(RCO_TEMPLATE_INPUT_ITEM), Plugin::TemplateOpenParam());
	if (result < 0) {
		if (onSelected != NULL)
			delete onSelected;
		return;
	}

	Widget *label = m_container->FindChild(IDParam(RCO_INPUT_ITEM_NAME), 0);
	Widget *button = m_container->FindChild(IDParam(RCO_INPUT_ITEM_BUTTON), 0);
	label->m_name.SetIDHash(0);
	button->m_name.SetIDHash(0);
	BindWidgets(label, button, labelId, titleId, model, onSelected);
}

void ListSelectRow::Refresh(int32_t errorCode)
{
	m_label.SetError(errorCode);
	m_button.RefreshText();
}

/* ---- FullNameRow ---- */

FullNameRow::FullNameRow()
	: m_model(NULL), m_onChanged(NULL)
{
}

FullNameRow::~FullNameRow()
{
	if (m_onChanged != NULL)
		delete m_onChanged;
}

void FullNameRow::Refresh()
{
	if (m_model == NULL)
		return;
	m_label.SetError(m_model->m_error);
	m_first.Refresh(0);
	m_last.Refresh(0);
}

void FullNameRow::SetupSubField(int32_t slot, InputRow *row, Widget *slotParent)
{
	IDParam labelId(FullNameModel::GetLabelRcoId(slot));
	TextInputField *field = m_model->GetField(slot);
	Callback1<const wchar_t *> *cb = new MemberCallback1<FullNameRow, const wchar_t *>(
		this, &FullNameRow::OnFieldChanged,
		reinterpret_cast<void *>(static_cast<intptr_t>(slot)));
	row->Setup(slotParent, labelId, labelId, field, cb, false);
}

void FullNameRow::Setup(Widget *parent, FullNameModel *model,
			SignupFullNameRowCallbackBase *onChanged, bool openWrapper)
{
	m_model = model;
	m_onChanged = onChanged;
	SetupContainer(parent, true, openWrapper);
	int32_t result = SignupTemplateOpen(m_container, IDParam(RCO_TEMPLATE_NAME_ITEM), Plugin::TemplateOpenParam());
	if (result < 0)
		return;

	m_label.Bind(m_container->FindChild(IDParam(RCO_NAME_ITEM_TITLE), 0),
		     IDParam(RCO_MSG_NAME));

	SetupSubField(0, &m_first,
		      m_container->FindChild(IDParam(RCO_NAME_ITEM_1ST_BASE), 0));

	SetupSubField(1, &m_last,
		      m_container->FindChild(IDParam(RCO_NAME_ITEM_2ND_BASE), 0));

	Refresh();
}

void FullNameRow::OnFieldChanged(const wchar_t *text, void *userData)
{
	if (m_onChanged != NULL)
		m_onChanged->Invoke(static_cast<int32_t>(reinterpret_cast<intptr_t>(userData)),
				    text);
}

/* ---- NaviBar ---- */

NaviBar::NaviBar()
	: m_onNavigate(NULL), m_baseBg(NULL), m_base(NULL),
	  m_buttons(), m_edgeListener(NULL)
{
}

NaviBar::~NaviBar()
{
	if (m_edgeListener != NULL) {
		Widget *target = SignupBackgroundGetWidget();
		target->DeleteEventListener(EV_WIDGET_SHOW_COMPLETE, m_edgeListener);
	}
	if (m_onNavigate != NULL) {
		delete m_onNavigate;
		m_onNavigate = NULL;
	}
}

void NaviBar::Setup(Widget *parent, Callback1<int32_t> *onNavigate)
{
	m_onNavigate = onNavigate;
	int32_t result = SignupTemplateOpen(parent, IDParam(RCO_TEMPLATE_NAVI),
					    Plugin::TemplateOpenParam());
	if (result < 0)
		return;

	m_baseBg = parent->FindChild(IDParam(RCO_NAVI_BASE_BG), 0);
	m_base = parent->FindChild(IDParam(RCO_NAVI_BASE), 0);
	m_buttons[0] = parent->FindChild(IDParam(RCO_NAVI_BACK), 0);
	m_buttons[1] = parent->FindChild(IDParam(RCO_NAVI_NEXT), 0);

	Widget *target = SignupBackgroundGetWidget();
	reinterpret_cast<ListEdge *>(m_baseBg)->AttachTarget(target);

	m_edgeListener = new MemberEventListener<NaviBar>(
		this, &NaviBar::OnEdgeTargetChanged, NULL);
	target->AddEventListener(EV_WIDGET_SHOW_COMPLETE, m_edgeListener, false);

	for (int32_t i = 0; i < 2; ++i) {
		m_buttons[i]->AddEventListener(
			ButtonBase::CB_BTN_DECIDE,
			new MemberEventListener<NaviBar>(
				this, &NaviBar::OnButtonPressed,
				reinterpret_cast<void *>(static_cast<intptr_t>(i))),
			false);
		m_buttons[i]->Hide(0xff, NULL, NULL, 0.0f);
	}

	m_buttons[0]->m_focus_in_group = false;
	m_buttons[1]->m_focus_in_group = false;
}

void NaviBar::SetButtonEnabled(int32_t index, bool enabled)
{
	if (enabled)
		m_buttons[index]->Show(0xff, NULL, NULL, 0.0f);
	else
		m_buttons[index]->Hide(0xff, NULL, NULL, 0.0f);
}

void NaviBar::SetNextLabel(const IDParam &labelId)
{
	m_nextLabelId = labelId;
	m_buttons[1]->SetString(wstring(SignupGetString(m_nextLabelId)));
}

void NaviBar::SetBackLabel(const IDParam &labelId)
{
	m_backLabelId = labelId;
	m_buttons[0]->SetString(wstring(SignupGetString(m_backLabelId)));
}

void NaviBar::SetNextFocusable(bool focusable, bool immediate)
{
	ButtonBase *btn = static_cast<ButtonBase *>(m_buttons[1]);
	if (focusable)
		btn->Enable(!immediate);
	else
		btn->Disable(!immediate);
}

void NaviBar::FocusNext()
{
	m_buttons[1]->SetFocus(NULL);
}

void NaviBar::OnEdgeTargetChanged(EventListener *listener, int32_t type, Handler *self,
				  Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	reinterpret_cast<ListEdge *>(m_baseBg)->AttachTarget(static_cast<Widget *>(userData));
}

void NaviBar::OnButtonPressed(EventListener *listener, int32_t type, Handler *self,
			      Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	if (m_onNavigate != NULL)
		m_onNavigate->Invoke(static_cast<int32_t>(reinterpret_cast<intptr_t>(userData)));
}

/* ---- OnlineIdRow ---- */

OnlineIdRow::OnlineIdRow()
	: m_model(NULL)
{
}

OnlineIdRow::~OnlineIdRow()
{
}

void OnlineIdRow::Refresh()
{
	if (m_model != NULL)
		InputRow::Refresh(m_model->m_error);
}

void OnlineIdRow::Setup(Widget *parent, OnlineIdField *model,
			Callback1<const wchar_t *> *onChanged, bool openWrapper)
{
	m_model = model;
	{
		IDParam labelId(RCO_MSG_ONLINE_ID);
		InputRow::Setup(parent, labelId, labelId, m_model, onChanged, openWrapper);
	}
	m_button.m_hintCallback = new MemberCallback2<OnlineIdRow, Widget *, Callback0 *>(
		this, &OnlineIdRow::OnHintPressed, NULL);
	Refresh();
}

void OnlineIdRow::OnHintPressed(Widget *anchor, Callback0 *onClosed, void *userData)
{
	(void)userData;
	SignupHintDialogOpen(IDParam(RCO_MSG_ONLINE_ID), IDParam(RCO_TEMPLATE_HINT_ONLINE_ID),
			     anchor->m_scene, onClosed);
}

/* ---- OptInRow ---- */

OptInRow::OptInRow()
	: m_model(NULL), m_onChanged(NULL)
{
}

OptInRow::~OptInRow()
{
	if (m_onChanged != NULL)
		delete m_onChanged;
	for (list<CheckRow *>::iterator it = m_items.begin(); it != m_items.end(); ++it) {
		if (*it != NULL)
			delete *it;
	}
}

void OptInRow::AddItem(int32_t index)
{
	if (m_model->GetSelectionValue(index) == 2)
		return;

	CheckRow *row = new CheckRow();
	row->Setup(m_container, IDParam(OptInModel::GetYesLabelRcoId(index)),
		   m_model->GetEntry(index),
		   new MemberCallback1<OptInRow, bool>(
			   this, &OptInRow::OnItemChanged,
			   reinterpret_cast<void *>(static_cast<intptr_t>(index))),
		   true);
	m_items.push_back(row);
}

void OptInRow::Setup(Widget *parent, OptInModel *model,
		     Callback2<int32_t, bool> *onChanged, bool openWrapper)
{
	m_model = model;
	m_onChanged = onChanged;
	SetupContainer(parent, true, openWrapper);
	AddItem(0);
	AddItem(1);
}

Widget *OptInRow::GetItemContainer(int32_t index)
{
	for (list<CheckRow *>::iterator it = m_items.begin(); it != m_items.end(); ++it) {
		if (index == 0)
			return (*it)->GetContainer();
		--index;
	}
	return NULL;
}

void OptInRow::OnItemChanged(bool checked, void *userData)
{
	if (m_onChanged != NULL)
		m_onChanged->Invoke(static_cast<int32_t>(reinterpret_cast<intptr_t>(userData)),
				    checked);
}

void OptInRow::Refresh()
{
	for (list<CheckRow *>::iterator it = m_items.begin(); it != m_items.end(); ++it)
		(*it)->Refresh();
}

/* ---- PeriodRow ---- */

PeriodRow::PeriodRow()
	: m_model(NULL)
{
}

PeriodRow::~PeriodRow()
{
}

void PeriodRow::Setup(Widget *parent, const IDParam &labelId, const IDParam &titleId,
		      CardDateField *model, Callback1<CardDateField *> *onSelected,
		      bool openWrapper)
{
	m_model = model;
	SetupContainer(parent, false, openWrapper);
	int32_t result = SignupTemplateOpen(m_container, IDParam(RCO_TEMPLATE_INPUT_ITEM), Plugin::TemplateOpenParam());
	if (result < 0) {
		if (onSelected != NULL)
			delete onSelected;
		return;
	}

	Widget *label = m_container->FindChild(IDParam(RCO_INPUT_ITEM_NAME), 0);
	Widget *button = m_container->FindChild(IDParam(RCO_INPUT_ITEM_BUTTON), 0);
	label->m_name.SetIDHash(0);
	button->m_name.SetIDHash(0);
	m_label.Bind(label, labelId);
	m_button.Bind(button, titleId, model, onSelected);
}

void PeriodRow::Refresh()
{
	m_button.RefreshText();
}
