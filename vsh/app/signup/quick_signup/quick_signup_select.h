#pragma once

#include "quick_signup_dialog.h"
#include "quick_signup_model.h"
#include <widget/w_num_spin.h>

class SignupSpinController {
public:
	SignupSpinController();
	virtual ~SignupSpinController();
	void Bind(paf::ui::Widget *widget, SpinFieldModel *model, Callback1<int32_t> *onChanged, bool isYear);
	void SyncFromModel();
	void OnValueChanged(paf::ui::EventListener *, int32_t, paf::ui::Handler *, paf::ui::Event *event, void *);

	paf::ui::NumSpin *m_spin;
	SpinFieldModel *m_model;
	Callback1<int32_t> *m_onChanged;
};

class SignupDateButton {
public:
	SignupDateButton();
	virtual ~SignupDateButton();
	void Bind(paf::ui::Widget *button, const paf::IDParam &title, SignupBirthDate *model,
		  Callback1<SignupBirthDate *> *onSelected);
	void RefreshText();
	void OnPressed(paf::ui::EventListener *, int32_t, paf::ui::Handler *, paf::ui::Event *, void *);
	void OnDialogResult(SignupBirthDate *date, void *);

	paf::ui::Widget *m_button;
	paf::IDParam m_titleId;
	SignupBirthDate *m_model;
	Callback1<SignupBirthDate *> *m_onSelected;
};

class SignupListButton {
public:
	SignupListButton();
	virtual ~SignupListButton();
	void Bind(paf::ui::Widget *button, const paf::IDParam &title, SelectListModel *model,
		  Callback1<int32_t> *onSelected);
	void RefreshText();
	void OnPressed(paf::ui::EventListener *, int32_t, paf::ui::Handler *, paf::ui::Event *, void *);
	void OnBindItem(paf::ui::Widget *item, int32_t index, void *);
	void OnDialogResult(int32_t index, void *);

	paf::ui::Widget *m_button;
	paf::IDParam m_titleId;
	SelectListModel *m_model;
	Callback1<int32_t> *m_onSelected;
};
