#pragma once

#include <stddef.h>
#include <stdint.h>
#include <std/list>
#include <versatileparam/idparam.h>
#include <widget/core/event.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <widget/w_box.h>
#include <widget/w_check_box.h>
#include <widget/w_text.h>
#include "signup_internal.h"
#include "signup_models.h"
#include "signup_account_models.h"
#include "signup_ui_base.h"

/* ---- CheckBoxController (16B = 0x10, 0x81034580..0x8103468e) ---- */
class CheckBoxController {
public:
	CheckBoxController();
	virtual ~CheckBoxController();

	void Bind(paf::ui::CheckBox *checkBox, OptInEntry *entry, Callback1<bool> *onChanged);
	void Refresh();
	void OnDecide(paf::ui::EventListener *listener, int32_t type,
		      paf::ui::Handler *self, paf::ui::Event *e, void *userData);

	paf::ui::CheckBox *m_checkBox;
	OptInEntry *m_entry;
	Callback1<bool> *m_onChanged;
};

/* ---- CheckRow (24B = 0x18, 0x8101bf44..0x8101c1c8) ---- */
class CheckRow : public SignupFormRowBase {
public:
	CheckRow();
	virtual ~CheckRow();

	void Setup(paf::ui::Widget *parent, const paf::IDParam &descId, OptInEntry *entry,
		   Callback1<bool> *onChanged, bool openWrapper);
	void Refresh();

	CheckBoxController m_check;
};

/* ---- OptInRow (28B = 0x1C, 0x81024984..0x81024bdc) ---- */
class OptInRow : public SignupFormRowBase {
public:
	OptInRow();
	virtual ~OptInRow();

	void Setup(paf::ui::Widget *parent, OptInModel *model,
		   Callback2<int32_t, bool> *onChanged, bool openWrapper);
	void AddItem(int32_t index);
	void Refresh();
	paf::ui::Widget *GetItemContainer(int32_t index);
	void OnItemChanged(bool checked, void *userData);

	paf::list<CheckRow *> m_items;
	OptInModel *m_model;
	Callback2<int32_t, bool> *m_onChanged;
};

/* ---- InputButton (68B = 0x44, 0x81020d84..0x8102123c) ---- */
class InputButton {
public:
	InputButton();
	virtual ~InputButton();

	void Bind(paf::ui::Widget *button, const paf::IDParam &titleId, TextInputField *field,
		  Callback1<const wchar_t *> *onChanged);
	void SetGuideText(const paf::IDParam &guideId);
	void SetCautionText(const paf::IDParam &cautionId);
	void RefreshText();
	void OnButtonPressed(paf::ui::EventListener *listener, int32_t type,
			     paf::ui::Handler *self, paf::ui::Event *e, void *userData);
	void OnImeResult(const wchar_t *text, void *userData);

	paf::ui::Widget *m_button;
	paf::IDParam m_titleId;
	paf::IDParam m_guideId;
	TextInputField *m_field;
	Callback1<const wchar_t *> *m_onChanged;
	Callback2<paf::ui::Widget *, Callback0 *> *m_hintCallback;
	paf::IDParam m_cautionId;
};

/* ---- InputRow (104B = 0x68, 0x8102123c..0x81021538) ---- */
class InputRow : public SignupFormRowBase {
public:
	InputRow();
	virtual ~InputRow();

	void BindWidgets(paf::ui::Widget *labelWidget, paf::ui::Widget *buttonWidget,
			 const paf::IDParam &labelId, const paf::IDParam &titleId,
			 TextInputField *field, Callback1<const wchar_t *> *onChanged);
	void BindWidgets(paf::ui::Widget *labelWidget, paf::ui::Widget *buttonWidget,
			 const paf::IDParam &id, TextInputField *field,
			 Callback1<const wchar_t *> *onChanged)
	{
		BindWidgets(labelWidget, buttonWidget, id, id, field, onChanged);
	}
	void Setup(paf::ui::Widget *parent, const paf::IDParam &labelId,
		   const paf::IDParam &titleId, TextInputField *field,
		   Callback1<const wchar_t *> *onChanged, bool openWrapper);
	void Setup(paf::ui::Widget *parent, const paf::IDParam &id, TextInputField *field,
		   Callback1<const wchar_t *> *onChanged, bool openWrapper)
	{
		Setup(parent, id, id, field, onChanged, openWrapper);
	}
	void Refresh(int32_t errorCode);

	SignupFieldLabel m_label;
	InputButton m_button;
};

/* ---- DateRow (72B = 0x48, 0x8101cc14..0x8101ce90) ---- */
class DateRow : public SignupFormRowBase {
public:
	DateRow();
	virtual ~DateRow();

	void Setup(paf::ui::Widget *parent, const paf::IDParam &labelId,
		   const paf::IDParam &titleId, SignupBirthDateModel *model,
		   Callback1<SignupBirthDateModel *> *onSelected, bool openWrapper);
	void Refresh();

	SignupFieldLabel m_label;
	DateSelectButton m_button;
	SignupBirthDateModel *m_model;
};

/* ---- PeriodRow (72B = 0x48, 0x81025844..0x81025aac) ---- */
class PeriodRow : public SignupFormRowBase {
public:
	PeriodRow();
	virtual ~PeriodRow();

	void Setup(paf::ui::Widget *parent, const paf::IDParam &labelId,
		   const paf::IDParam &titleId, CardDateField *model,
		   Callback1<CardDateField *> *onSelected, bool openWrapper);
	void Setup(paf::ui::Widget *parent, const paf::IDParam &id, CardDateField *model,
		   Callback1<CardDateField *> *onSelected, bool openWrapper)
	{
		Setup(parent, id, id, model, onSelected, openWrapper);
	}
	void Refresh();

	SignupFieldLabel m_label;
	PeriodSelectButton m_button;
	CardDateField *m_model;
};

/* ---- ListSelectRow (64B = 0x40, 0x81022cd2..0x81022fa8) ---- */
class ListSelectRow : public SignupFormRowBase {
public:
	ListSelectRow();
	virtual ~ListSelectRow();

	void BindWidgets(paf::ui::Widget *labelWidget, paf::ui::Widget *buttonWidget,
			 const paf::IDParam &labelId, const paf::IDParam &titleId,
			 ListModel *model, Callback1<int32_t> *onSelected);
	void Setup(paf::ui::Widget *parent, const paf::IDParam &labelId,
		   const paf::IDParam &titleId, ListModel *model,
		   Callback1<int32_t> *onSelected, bool openWrapper);
	void Setup(paf::ui::Widget *parent, const paf::IDParam &id, ListModel *model,
		   Callback1<int32_t> *onSelected, bool openWrapper)
	{
		Setup(parent, id, id, model, onSelected, openWrapper);
	}
	void Refresh(int32_t errorCode);

	SignupFieldLabel m_label;
	SignupListSelectButton m_button;
};

/* ---- GenderRow (64B = 0x40, 0x81020170..0x810203e0) ---- */
class GenderRow : public ListSelectRow {
public:
	GenderRow();
	virtual ~GenderRow();

	void Setup(paf::ui::Widget *parent, ListModel *model,
		   Callback1<int32_t> *onSelected, bool openWrapper);
	void Refresh();
};

/* ---- FullNameRow (252B = 0xFC, 0x81023cd4..0x81024140) ---- */
class FullNameRow : public SignupFormRowBase {
public:
	FullNameRow();
	virtual ~FullNameRow();

	void Setup(paf::ui::Widget *parent, FullNameModel *model,
		   SignupFullNameRowCallbackBase *onChanged, bool openWrapper);
	void SetupSubField(int32_t slot, InputRow *row, paf::ui::Widget *slotParent);
	void Refresh();
	void OnFieldChanged(const wchar_t *text, void *userData);

	SignupFieldLabel m_label;
	InputRow m_first;
	InputRow m_last;
	FullNameModel *m_model;
	SignupFullNameRowCallbackBase *m_onChanged;
};

/* ---- OnlineIdRow (108B = 0x6C, 0x81024760..0x81024984) ---- */
class OnlineIdRow : public InputRow {
public:
	OnlineIdRow();
	virtual ~OnlineIdRow();

	void Setup(paf::ui::Widget *parent, OnlineIdField *model,
		   Callback1<const wchar_t *> *onChanged, bool openWrapper);
	void Refresh();
	void OnHintPressed(paf::ui::Widget *anchor, Callback0 *onClosed, void *userData);

	OnlineIdField *m_model;
};

/* ---- SignInIdRow (108B = 0x6C, 0x81027ba0..0x810283e0) ---- */
class SignInIdRow : public InputRow {
public:
	SignInIdRow();
	virtual ~SignInIdRow();

	void Setup(paf::ui::Widget *parent, SignInIdField *model,
		   Callback1<const wchar_t *> *onChanged, bool openWrapper);
	void Refresh();
	void OnHintPressed(paf::ui::Widget *anchor, Callback0 *onClosed, void *userData);
	void OnHintButton(paf::ui::EventListener *listener, int32_t type,
			  paf::ui::Handler *self, paf::ui::Event *e, void *userData);

	SignInIdField *m_model;
};

/* ---- PasswordRow (228B = 0xE4, 0x81024bf0..0x81025844) ---- */
class PasswordRow : public SignupFormRowBase {
public:
	PasswordRow();
	virtual ~PasswordRow();
	virtual float GetBoxSpacing() { return 12.0f; }

	void Setup(paf::ui::Widget *parent, SignupPasswordField *password,
		   SignupConfirmPasswordField *confirm, const SignupBirthDateModel *birthDate,
		   Callback2<int32_t, const wchar_t *> *onChanged, bool openWrapper);
	void Refresh();
	paf::ui::Widget *GetPasswordBaseWidget(int32_t index) const;
	void OnFieldChanged(const wchar_t *text, void *userData);
	void OnHintPressed(paf::ui::Widget *anchor, Callback0 *onClosed, void *userData);
	void OnHintButton(paf::ui::EventListener *listener, int32_t type,
			  paf::ui::Handler *self, paf::ui::Event *e, void *userData);
	void OnDescReady(paf::ui::EventListener *listener, int32_t type,
			 paf::ui::Handler *self, paf::ui::Event *e, void *userData);

	InputRow m_password;
	InputRow m_confirm;
	SignupPasswordField *m_passwordModel;
	SignupConfirmPasswordField *m_confirmModel;
	Callback2<int32_t, const wchar_t *> *m_onChanged;
};

/* ---- RrnRow (112B = 0x70, 0x81027790..0x81027ba0) ---- */
class RrnRow : public InputRow {
public:
	RrnRow();
	virtual ~RrnRow();

	void Setup(paf::ui::Widget *parent, PostalCodeModel *model,
		   Callback1<const wchar_t *> *onChanged, bool openWrapper);
	void Refresh();

	PostalCodeModel *m_model;
	paf::ui::Text *m_firstText;
};

/* ---- NaviBar (60B = 0x3C, 0x81024140..0x81024760) ---- */
class NaviBar {
public:
	NaviBar();
	virtual ~NaviBar();

	void Setup(paf::ui::Widget *parent, Callback1<int32_t> *onNavigate);
	void SetButtonEnabled(int32_t index, bool enabled);
	void SetNextLabel(const paf::IDParam &labelId);
	void SetBackLabel(const paf::IDParam &labelId);
	void SetNextFocusable(bool focusable, bool immediate);
	void FocusNext();
	void OnEdgeTargetChanged(paf::ui::EventListener *listener, int32_t type,
				 paf::ui::Handler *self, paf::ui::Event *e, void *userData);
	void OnButtonPressed(paf::ui::EventListener *listener, int32_t type,
			     paf::ui::Handler *self, paf::ui::Event *e, void *userData);

	Callback1<int32_t> *m_onNavigate;
	paf::ui::Widget *m_baseBg;
	paf::ui::Widget *m_base;
	paf::ui::Widget *m_buttons[2];
	paf::IDParam m_nextLabelId;
	paf::IDParam m_backLabelId;
	paf::ui::EventListener *m_edgeListener;
};

/* ---- Background scene accessor (0x8101a568) ---- */
paf::ui::Widget *SignupBackgroundGetWidget();
