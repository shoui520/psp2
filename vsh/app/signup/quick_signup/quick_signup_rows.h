#pragma once

#include "quick_signup_select.h"
#include <widget/w_check_box.h>

class SignupCheckButton {
public:
	SignupCheckButton();
	virtual ~SignupCheckButton();
	void Bind(paf::ui::CheckBox *button, SignupOption *model, Callback1<bool> *onChanged);
	void Refresh();
	void OnPressed(paf::ui::EventListener *, int32_t, paf::ui::Handler *, paf::ui::Event *, void *);

	paf::ui::CheckBox *m_button;
	SignupOption *m_model;
	Callback1<bool> *m_onChanged;
};

class SignupCheckRow {
public:
	SignupCheckRow();
	virtual ~SignupCheckRow();
	void Bind(paf::ui::Widget *parent, const paf::IDParam &title, SignupOption *model,
		  Callback1<bool> *onChanged);
	void SyncFromModel();

	paf::ui::Widget *m_parent;
	paf::ui::Widget *m_label;
	SignupCheckButton m_check;
};

class SignupDateRow {
public:
	SignupDateRow();
	virtual ~SignupDateRow();
	void Bind(paf::ui::Widget *parent, const paf::IDParam &label, const paf::IDParam &title,
		  SignupBirthDate *model, Callback1<SignupBirthDate *> *onSelected);
	void SyncFromModel();

	paf::ui::Widget *m_parent;
	paf::ui::Widget *m_label;
	SignupDateButton m_button;
	SignupBirthDate *m_model;
};

class SignupListRow {
public:
	SignupListRow();
	virtual ~SignupListRow();
	void Bind(paf::ui::Widget *parent, const paf::IDParam &title, SelectListModel *model,
		  Callback1<int32_t> *onSelected);
	void SyncFromModel();

	paf::ui::Widget *m_parent;
	paf::ui::Widget *m_label;
	SignupListButton m_button;
};
