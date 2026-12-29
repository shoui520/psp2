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

/* ---- Read-only item helper (0x8101aebc) ---- */

void SignupPopulateReadOnlyItem(Widget *parent, const IDParam &labelId, const wchar_t *valueText)
{
	Plugin::TemplateOpenParam tplParam;
	if (SignupTemplateOpen(parent, IDParam(RCO_TEMPLATE_READONLY_ITEM), tplParam) < 0)
		return;

	Text *nameText = static_cast<Text *>(parent->FindChild(IDParam(RCO_READONLY_ITEM_NAME), 0));
	Text *valText = static_cast<Text *>(parent->FindChild(IDParam(RCO_READONLY_ITEM_TEXT), 0));
	nameText->m_name.SetIDHash(0);
	valText->m_name.SetIDHash(0);

	const wchar_t *label = SignupGetString(labelId);
	nameText->SetString((label != NULL) ? wstring(label) : wstring());
	valText->SetString((valueText != NULL) ? wstring(valueText) : wstring());
}

/* ---- CheckBoxController (0x81034580..0x8103468e) ---- */

CheckBoxController::CheckBoxController()
	: m_checkBox(NULL), m_entry(NULL), m_onChanged(NULL)
{
}

CheckBoxController::~CheckBoxController()
{
	if (m_onChanged != NULL)
		delete m_onChanged;
}

void CheckBoxController::OnDecide(EventListener *listener, int32_t type, Handler *self,
				  Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	if (m_onChanged != NULL && m_checkBox != NULL)
		m_onChanged->Invoke(m_checkBox->m_is_checked);
}

void CheckBoxController::Refresh()
{
	if (m_checkBox != NULL && m_entry != NULL)
		m_checkBox->SetCheck(m_entry->m_enabled, 0.0f, false);
}

void CheckBoxController::Bind(CheckBox *checkBox, OptInEntry *entry, Callback1<bool> *onChanged)
{
	m_checkBox = checkBox;
	m_entry = entry;
	m_onChanged = onChanged;
	m_checkBox->AddEventListener(
		ButtonBase::CB_BTN_DECIDE,
		new MemberEventListener<CheckBoxController>(
			this, &CheckBoxController::OnDecide, NULL),
		false);
	Refresh();
}

/* ---- CheckRow (0x8101bf44..0x8101c1c8) ---- */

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
	Plugin::TemplateOpenParam tplParam;
	if (SignupTemplateOpen(m_container, IDParam(RCO_TEMPLATE_CHECK_ITEM), tplParam) < 0) {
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
	desc->SetString((str != NULL) ? wstring(str) : wstring());
	m_check.Bind(checkBox, entry, onChanged);
}

void CheckRow::Refresh()
{
	m_check.Refresh();
}

/* ---- OptInRow (0x81024984..0x81024bdc) ---- */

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

void OptInRow::OnItemChanged(bool checked, void *userData)
{
	if (m_onChanged != NULL)
		m_onChanged->Invoke(static_cast<int32_t>(reinterpret_cast<intptr_t>(userData)),
				    checked);
}

void OptInRow::AddItem(int32_t index)
{
	if (m_model->m_status == 2)
		return;

	CheckRow *row = new CheckRow();
	IDParam labelId(OptInModel::GetYesLabelRcoId(index));
	OptInEntry *entry = m_model->GetEntry(index);
	Callback1<bool> *cb = new MemberCallback1<OptInRow, bool>(
		this, &OptInRow::OnItemChanged,
		reinterpret_cast<void *>(static_cast<intptr_t>(index)));
	row->Setup(m_container, labelId, entry, cb, true);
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

void OptInRow::Refresh()
{
	for (list<CheckRow *>::iterator it = m_items.begin(); it != m_items.end(); ++it)
		(*it)->Refresh();
}

/* ---- InputButton (0x81020d84..0x8102123c) ---- */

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

void InputButton::SetGuideText(const IDParam &guideId)
{
	m_guideId = guideId;
	if (m_button == NULL)
		return;
	TextObj *textObj = static_cast<TextObj *>(m_button->GetDrawObj(1));
	if (textObj == NULL)
		return;
	const wchar_t *guide = SignupGetString(m_guideId);
	textObj->SetPlaceholderString((guide != NULL) ? wstring(guide) : wstring());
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
	m_button->SetString((text != NULL) ? wstring(text) : wstring());
}

void InputButton::OnImeResult(const wchar_t *text, void *userData)
{
	(void)userData;
	if (text != NULL && m_onChanged != NULL)
		m_onChanged->Invoke(text);
}

void InputButton::OnButtonPressed(EventListener *listener, int32_t type, Handler *self,
				  Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	(void)userData;

	SignupImeDialogParam param;
	param.fadeTarget = m_button;
	param.title = NULL;
	param.field = m_field;
	param.callback = new MemberCallback1<InputButton, const wchar_t *>(
		this, &InputButton::OnImeResult, NULL);
	param.hintCallback = m_hintCallback;
	param.guideText = SignupGetString(m_guideId);
	param.caution = (m_cautionId.GetIDHash() != 0)
		? SignupGetString(m_cautionId)
		: NULL;

	wstring title;
	if (m_titleId.GetIDHash() == RCO_MSG_SIGNIN_ID) {
		const wchar_t *base = SignupGetString(IDParam(RCO_MSG_SIGNIN_ID));
		const wchar_t *suffix = SignupGetString(IDParam(RCO_MSG_SIGNIN_EMAIL_SUFFIX));
		title.assign((base != NULL) ? base : L"");
		title.append(L" ");
		title.append((suffix != NULL) ? suffix : L"");
		param.title = title.c_str();
	} else {
		param.title = SignupGetString(m_titleId);
	}

	SignupImeDialogOpen(&param);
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
		if (textObj != NULL)
			textObj->SetStyleAttribute(static_cast<TextStyleAttribute>(11), 0, 0, true);
	}
	m_button->AddEventListener(
		ButtonBase::CB_BTN_DECIDE,
		new MemberEventListener<InputButton>(
			this, &InputButton::OnButtonPressed, NULL),
		false);
}

/* ---- InputRow (0x8102123c..0x81021538) ---- */

InputRow::InputRow()
{
}

InputRow::~InputRow()
{
}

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
	Plugin::TemplateOpenParam tplParam;
	if (SignupTemplateOpen(m_container, IDParam(RCO_TEMPLATE_INPUT_ITEM), tplParam) < 0) {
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

/* ---- DateRow (0x8101cc14..0x8101ce90) ---- */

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
	Plugin::TemplateOpenParam tplParam;
	if (SignupTemplateOpen(m_container, IDParam(RCO_TEMPLATE_INPUT_ITEM), tplParam) < 0) {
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

/* ---- PeriodRow (0x81025844..0x81025aac) ---- */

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
	Plugin::TemplateOpenParam tplParam;
	if (SignupTemplateOpen(m_container, IDParam(RCO_TEMPLATE_INPUT_ITEM), tplParam) < 0) {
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

/* ---- ListSelectRow (0x81022cd2..0x81022fa8) ---- */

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
	Plugin::TemplateOpenParam tplParam;
	if (SignupTemplateOpen(m_container, IDParam(RCO_TEMPLATE_INPUT_ITEM), tplParam) < 0) {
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

/* ---- GenderRow (0x81020170..0x810203e0) ---- */

GenderRow::GenderRow()
{
}

GenderRow::~GenderRow()
{
}

void GenderRow::Setup(Widget *parent, ListModel *model,
		      Callback1<int32_t> *onSelected, bool openWrapper)
{
	SetupContainer(parent, false, openWrapper);
	Plugin::TemplateOpenParam tplParam;
	if (SignupTemplateOpen(m_container, IDParam(RCO_TEMPLATE_INPUT_ITEM), tplParam) < 0) {
		if (onSelected != NULL)
			delete onSelected;
		return;
	}

	Widget *label = m_container->FindChild(IDParam(RCO_INPUT_ITEM_NAME), 0);
	Widget *button = m_container->FindChild(IDParam(RCO_INPUT_ITEM_BUTTON), 0);
	label->m_name.SetIDHash(0);
	button->m_name.SetIDHash(0);
	IDParam labelId(RCO_MSG_GENDER_OPTIONAL);
	BindWidgets(label, button, labelId, labelId, model, onSelected);
	Refresh();
}

void GenderRow::Refresh()
{
	ListSelectRow::Refresh(0);
}

/* ---- FullNameRow (0x81023cd4..0x81024140) ---- */

FullNameRow::FullNameRow()
	: m_model(NULL), m_onChanged(NULL)
{
}

FullNameRow::~FullNameRow()
{
	if (m_onChanged != NULL)
		delete m_onChanged;
}

void FullNameRow::OnFieldChanged(const wchar_t *text, void *userData)
{
	if (m_onChanged != NULL)
		m_onChanged->Invoke(static_cast<int32_t>(reinterpret_cast<intptr_t>(userData)),
				    text);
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
			Callback2<int32_t, const wchar_t *> *onChanged, bool openWrapper)
{
	m_model = model;
	m_onChanged = onChanged;
	SetupContainer(parent, true, openWrapper);
	Plugin::TemplateOpenParam tplParam;
	if (SignupTemplateOpen(m_container, IDParam(RCO_TEMPLATE_NAME_ITEM), tplParam) < 0)
		return;

	Widget *title = m_container->FindChild(IDParam(RCO_NAME_ITEM_TITLE), 0);
	m_label.Bind(title, IDParam(RCO_MSG_NAME));

	Widget *firstBase = m_container->FindChild(IDParam(RCO_NAME_ITEM_1ST_BASE), 0);
	SetupSubField(0, &m_first, firstBase);

	Widget *secondBase = m_container->FindChild(IDParam(RCO_NAME_ITEM_2ND_BASE), 0);
	SetupSubField(1, &m_last, secondBase);

	Refresh();
}

void FullNameRow::Refresh()
{
	if (m_model == NULL)
		return;
	m_label.SetError(m_model->m_error);
	m_first.Refresh(0);
	m_last.Refresh(0);
}

/* ---- OnlineIdRow (0x81024760..0x81024984) ---- */

OnlineIdRow::OnlineIdRow()
	: m_model(NULL)
{
}

OnlineIdRow::~OnlineIdRow()
{
}

void OnlineIdRow::OnHintPressed(Widget *anchor, Callback0 *onClosed, void *userData)
{
	(void)userData;
	SignupHintDialogOpen(IDParam(RCO_MSG_ONLINE_ID), IDParam(RCO_TEMPLATE_HINT_ONLINE_ID),
			     anchor->m_scene, onClosed);
}

void OnlineIdRow::Setup(Widget *parent, OnlineIdField *model,
			Callback1<const wchar_t *> *onChanged, bool openWrapper)
{
	m_model = model;
	IDParam labelId(RCO_MSG_ONLINE_ID);
	InputRow::Setup(parent, labelId, labelId, model, onChanged, openWrapper);
	m_button.m_hintCallback = new MemberCallback2<OnlineIdRow, Widget *, Callback0 *>(
		this, &OnlineIdRow::OnHintPressed, NULL);
	Refresh();
}

void OnlineIdRow::Refresh()
{
	if (m_model != NULL)
		InputRow::Refresh(m_model->m_error);
}

/* ---- SignInIdRow (0x81027ba0..0x810283e0) ---- */

static void OnSignInIdNameReady(EventListener *listener, int32_t type, Handler *self,
				Event *e, void *userData)
{
	(void)type;
	(void)e;
	Text *textWidget = static_cast<Text *>(self);
	Box *nameBase = static_cast<Box *>(userData);
	uint32_t lineCount = 0;
	textWidget->GetLineCount(lineCount);
	if (lineCount > 1) {
		Box::LayoutVars vars = nameBase->GetLayoutVars();
		vars.space = 4.0f;
		nameBase->SetLayoutVars(vars);
	}
	textWidget->DeleteEventListener(EV_WIDGET_SHOW_COMPLETE, listener);
}

SignInIdRow::SignInIdRow()
	: m_model(NULL)
{
}

SignInIdRow::~SignInIdRow()
{
}

void SignInIdRow::OnHintPressed(Widget *anchor, Callback0 *onClosed, void *userData)
{
	(void)userData;
	SignupHintDialogOpen(IDParam(RCO_MSG_SIGNIN_ID), IDParam(RCO_TEMPLATE_HINT_SIGNIN_ID),
			     anchor->m_scene, onClosed);
	static const uint32_t kCountryJp = 'j' | ('p' << 8);
	if (g_signupRegion != NULL && g_signupRegion->m_country.EqualsCodeRaw(&kCountryJp)) {
		Widget *scrollBase = SignupHintDialogGetScrollBase();
		if (scrollBase != NULL) {
			Plugin::TemplateOpenParam tplParam;
			SignupTemplateOpen(scrollBase, IDParam(RCO_TEMPLATE_HINT_SIGNIN_EX),
					   tplParam);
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

void SignInIdRow::Setup(Widget *parent, SignInIdField *model,
			Callback1<const wchar_t *> *onChanged, bool openWrapper)
{
	m_model = model;
	SetupContainer(parent, false, openWrapper);
	Plugin::TemplateOpenParam tplParam;
	if (SignupTemplateOpen(m_container, IDParam(RCO_TEMPLATE_SIGNIN_ID_ITEM), tplParam) < 0) {
		if (onChanged != NULL)
			delete onChanged;
		return;
	}

	static const uint32_t kCountryJp = 'j' | ('p' << 8);
	if (g_signupRegion != NULL && g_signupRegion->m_country.EqualsCodeRaw(&kCountryJp)) {
		Text *desc = static_cast<Text *>(
			m_container->FindChild(IDParam(RCO_SIGNIN_ID_ITEM_NAME_DESC), 0));
		const wchar_t *str = SignupGetString(IDParam(RCO_MSG_SIGNIN_NAME_DESC));
		desc->SetString((str != NULL) ? wstring(str) : wstring());
	}

	Widget *nameWidget = m_container->FindChild(IDParam(RCO_SIGNIN_ID_ITEM_NAME), 0);
	Widget *btnWidget = m_container->FindChild(IDParam(RCO_SIGNIN_ID_ITEM_BUTTON), 0);
	IDParam labelId(RCO_MSG_SIGNIN_ID);
	BindWidgets(nameWidget, btnWidget, labelId, labelId, m_model, onChanged);
	m_button.SetGuideText(IDParam(RCO_MSG_SIGNIN_EMAIL_EXAMPLE));
	m_button.m_hintCallback = new MemberCallback2<SignInIdRow, Widget *, Callback0 *>(
		this, &SignInIdRow::OnHintPressed, NULL);

	Widget *hintBtn = m_container->FindChild(IDParam(RCO_SIGNIN_ID_ITEM_HINT), 0);
	hintBtn->AddEventListener(
		ButtonBase::CB_BTN_DECIDE,
		new MemberEventListener<SignInIdRow>(this, &SignInIdRow::OnHintButton, NULL),
		false);

	Widget *nameBase = m_container->FindChild(IDParam(RCO_SIGNIN_ID_ITEM_NAME_BASE), 0);
	nameWidget->AddEventListener(
		EV_WIDGET_SHOW_COMPLETE,
		new EventCBListener(reinterpret_cast<HandlerCB>(OnSignInIdNameReady), nameBase),
		false);

	hintBtn->m_focus_target = false;
	Refresh();
}

void SignInIdRow::Refresh()
{
	if (m_model != NULL)
		InputRow::Refresh(m_model->m_error);
}

/* ---- PasswordRow (0x81024bf0..0x81025844) ---- */

PasswordRow::PasswordRow()
	: m_reenterBase(NULL), m_passwordModel(NULL), m_confirmModel(NULL), m_onChanged(NULL)
{
}

PasswordRow::~PasswordRow()
{
	if (m_onChanged != NULL)
		delete m_onChanged;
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
	math::v4 pos = desc->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	if (lineCount > 1) {
		pos.set_x(0.0f);
		desc->SetPos(pos, NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		desc->SetAlign(0, desc->m_align_y, desc->m_align_z, NULL);
		textObj->SetLayoutAttribute(static_cast<TextLayoutAttribute>(0), 1);
	} else {
		math::v2 bounds;
		desc->GetBounds(bounds);
		if (bounds.extract_x() > 446.0f) {
			pos.set_x(desc->GetSize(0)->extract_x() * 0.5f);
			desc->SetPos(pos, NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
			desc->SetAlign(2, desc->m_align_y, desc->m_align_z, NULL);
			textObj->SetLayoutAttribute(static_cast<TextLayoutAttribute>(0), 2);
		}
	}
}

void PasswordRow::Setup(Widget *parent, SignupPasswordField *password, SignupConfirmPasswordField *confirm,
			const SignupBirthDateModel *birthDate,
			Callback2<int32_t, const wchar_t *> *onChanged, bool openWrapper)
{
	m_passwordModel = password;
	m_confirmModel = confirm;
	m_onChanged = onChanged;
	SetupContainer(parent, true, openWrapper);

	Plugin::TemplateOpenParam tplParam;
	if (SignupTemplateOpen(m_container, IDParam(RCO_TEMPLATE_PASSWORD_ITEM), tplParam) < 0)
		return;

	if (birthDate != NULL &&
	    SignupTemplateOpen(m_container, IDParam(RCO_TEMPLATE_PASSWORD_DOB_WRAP), tplParam) >= 0) {
		Widget *dobBase = m_container->FindChild(IDParam(RCO_PASSWORD_DOB_BASE), 0);
		if (SignupTemplateOpen(dobBase, IDParam(RCO_TEMPLATE_READONLY_ITEM), tplParam) >= 0) {
			Text *dobName = static_cast<Text *>(
				dobBase->FindChild(IDParam(RCO_READONLY_ITEM_NAME), 0));
			Text *dobText = static_cast<Text *>(
				dobBase->FindChild(IDParam(RCO_READONLY_ITEM_TEXT), 0));
			const wchar_t *dobLabel = SignupGetString(IDParam(RCO_MSG_DATE_OF_BIRTH));
			dobName->SetString((dobLabel != NULL) ? wstring(dobLabel) : wstring());
			dobText->SetString(birthDate->Format());
		}
	}

	Widget *pwName = m_container->FindChild(IDParam(RCO_PASSWORD_ITEM_NAME), 0);
	Widget *pwBtn = m_container->FindChild(IDParam(RCO_PASSWORD_ITEM_BUTTON), 0);
	IDParam pwLabelId(RCO_MSG_PW);
	Callback1<const wchar_t *> *pwCb = new MemberCallback1<PasswordRow, const wchar_t *>(
		this, &PasswordRow::OnFieldChanged, reinterpret_cast<void *>(0));
	m_password.BindWidgets(pwName, pwBtn, pwLabelId, pwLabelId, m_passwordModel, pwCb);
	m_password.m_container = m_container->FindChild(IDParam(RCO_PASSWORD_ITEM_PW_BASE), 0);
	m_password.m_button.m_hintCallback = new MemberCallback2<PasswordRow, Widget *, Callback0 *>(
		this, &PasswordRow::OnHintPressed, NULL);

	Widget *reenterBase = m_container->FindChild(IDParam(RCO_PASSWORD_ITEM_REENTER_BASE), 0);
	Callback1<const wchar_t *> *cfCb = new MemberCallback1<PasswordRow, const wchar_t *>(
		this, &PasswordRow::OnFieldChanged, reinterpret_cast<void *>(1));
	m_confirm.Setup(reenterBase, IDParam(RCO_MSG_PASSWORD_REENTER), pwLabelId,
			m_confirmModel, cfCb, false);

	Widget *hintBtn = m_container->FindChild(IDParam(RCO_PASSWORD_ITEM_HINT), 0);
	hintBtn->AddEventListener(
		ButtonBase::CB_BTN_DECIDE,
		new MemberEventListener<PasswordRow>(this, &PasswordRow::OnHintButton, NULL),
		false);

	Widget *desc = m_container->FindChild(IDParam(RCO_PASSWORD_ITEM_DESC), 0);
	desc->AddEventListener(
		EV_TEXT_LAYOUT_READY,
		new MemberEventListener<PasswordRow>(this, &PasswordRow::OnDescReady, NULL),
		false);
	hintBtn->m_focus_target = false;
	Refresh();
}

void PasswordRow::Refresh()
{
	if (m_passwordModel != NULL && m_confirmModel != NULL) {
		m_password.Refresh(m_passwordModel->m_error);
		m_confirm.Refresh(m_confirmModel->m_error);
	}
}

/* ---- RrnRow (0x81027790..0x81027ba0) ---- */

RrnRow::RrnRow()
	: m_model(NULL), m_firstText(NULL)
{
}

RrnRow::~RrnRow()
{
}

void RrnRow::Setup(Widget *parent, PostalCodeModel *model,
		   Callback1<const wchar_t *> *onChanged, bool openWrapper)
{
	m_model = model;
	SetupContainer(parent, false, openWrapper);
	Plugin::TemplateOpenParam tplParam;
	if (SignupTemplateOpen(m_container, IDParam(RCO_TEMPLATE_RRN_ITEM), tplParam) < 0) {
		if (onChanged != NULL)
			delete onChanged;
		return;
	}

	Widget *name = m_container->FindChild(IDParam(RCO_RRN_ITEM_NAME), 0);
	Widget *hyphen = m_container->FindChild(IDParam(RCO_RRN_ITEM_HYPHEN), 0);
	Widget *lastBtn = m_container->FindChild(IDParam(RCO_RRN_ITEM_LAST), 0);
	m_firstText = static_cast<Text *>(m_container->FindChild(IDParam(RCO_RRN_ITEM_FIRST), 0));

	hyphen->SetString(wstring(L"-"));
	IDParam labelId(RCO_MSG_RRN_KR);
	BindWidgets(name, lastBtn, labelId, labelId, &m_model->m_postalCode, onChanged);
	Refresh();
}

void RrnRow::Refresh()
{
	if (m_model != NULL && m_firstText != NULL) {
		const wchar_t *first = m_model->m_birthCode.c_str();
		m_firstText->SetString((first != NULL) ? wstring(first) : wstring());
		InputRow::Refresh(m_model->m_error);
	}
}

/* ---- NaviBar (0x81024140..0x81024760) ---- */

NaviBar::NaviBar()
	: m_onNavigate(NULL), m_baseBg(NULL), m_base(NULL), m_backBtn(NULL),
	  m_nextBtn(NULL), m_edgeListener(NULL)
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

void NaviBar::SetButtonEnabled(int32_t index, bool enabled, bool immediate)
{
	Widget *btn = (index == 0) ? m_backBtn : m_nextBtn;
	if (enabled) {
		btn->Show(0xff, NULL, NULL, 0.0f);
		btn->SetMetaAlpha(1.0f, NULL, Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		(void)immediate;
	} else {
		btn->Hide(0xff, NULL, NULL, 0.0f);
		btn->SetMetaAlpha(0.0f, NULL, Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		(void)immediate;
	}
}

void NaviBar::SetNextLabel(const IDParam &labelId)
{
	m_nextLabelId = labelId;
	const wchar_t *str = SignupGetString(m_nextLabelId);
	m_nextBtn->SetString((str != NULL) ? wstring(str) : wstring());
}

void NaviBar::SetBackLabel(const IDParam &labelId)
{
	m_backLabelId = labelId;
	const wchar_t *str = SignupGetString(m_backLabelId);
	m_backBtn->SetString((str != NULL) ? wstring(str) : wstring());
}

void NaviBar::SetNextFocusable(bool focusable, bool immediate)
{
	ButtonBase *btn = static_cast<ButtonBase *>(m_nextBtn);
	if (focusable)
		btn->Enable(!immediate);
	else
		btn->Disable(!immediate);
}

void NaviBar::FocusNext()
{
	m_nextBtn->SetFocus(NULL);
}

void NaviBar::Setup(Widget *parent, Callback1<int32_t> *onNavigate)
{
	m_onNavigate = onNavigate;
	Plugin::TemplateOpenParam tplParam;
	if (SignupTemplateOpen(parent, IDParam(RCO_TEMPLATE_NAVI), tplParam) < 0)
		return;

	m_baseBg = parent->FindChild(IDParam(RCO_NAVI_BASE_BG), 0);
	m_base = parent->FindChild(IDParam(RCO_NAVI_BASE), 0);
	m_backBtn = parent->FindChild(IDParam(RCO_NAVI_BACK), 0);
	m_nextBtn = parent->FindChild(IDParam(RCO_NAVI_NEXT), 0);

	Widget *target = SignupBackgroundGetWidget();
	reinterpret_cast<ListEdge *>(m_baseBg)->AttachTarget(target);

	m_edgeListener = new MemberEventListener<NaviBar>(
		this, &NaviBar::OnEdgeTargetChanged, NULL);
	target->AddEventListener(EV_WIDGET_SHOW_COMPLETE, m_edgeListener, false);

	for (int32_t i = 0; i < 2; ++i) {
		Widget *btn = (i == 0) ? m_backBtn : m_nextBtn;
		btn->AddEventListener(
			ButtonBase::CB_BTN_DECIDE,
			new MemberEventListener<NaviBar>(
				this, &NaviBar::OnButtonPressed,
				reinterpret_cast<void *>(static_cast<intptr_t>(i))),
			false);
		SetButtonEnabled(i, false, false);
	}

	m_backBtn->m_focus_target = false;
	m_nextBtn->m_focus_target = false;
}
