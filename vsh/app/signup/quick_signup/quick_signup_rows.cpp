#include "quick_signup_rows.h"
#include "quick_signup_internal.h"

using namespace paf;
using namespace paf::ui;

SignupCheckRow::SignupCheckRow() : m_parent(NULL), m_label(NULL)
{
}

SignupCheckRow::~SignupCheckRow()
{
}

void SignupCheckRow::Bind(Widget *parent, const IDParam &title, SignupOption *model,
			  Callback1<bool> *onChanged)
{
	m_parent = parent;
	int32_t result = QuickSignupTemplateOpen(parent, IDParam(0x6F5E7511U), Plugin::TemplateOpenParam());
	if (result < 0) {
		if (onChanged != NULL)
			delete onChanged;
		return;
	}
	m_label = m_parent->FindChild(IDParam(0xF02A2C58U), 0);
	CheckBox *button = static_cast<CheckBox *>(m_parent->FindChild(IDParam(0xB7CE8F76U), 0));
	m_label->m_name.SetIDHash(0);
	button->m_name.SetIDHash(0);
	m_label->SetString(wstring(QuickSignupGetString(title)));
	m_check.Bind(button, model, onChanged);
}

void SignupCheckRow::SyncFromModel()
{
	m_check.Refresh();
}

SignupDateRow::SignupDateRow() : m_parent(NULL), m_label(NULL), m_model(NULL)
{
}

SignupDateRow::~SignupDateRow()
{
}

void SignupDateRow::Bind(Widget *parent, const IDParam &label, const IDParam &title, SignupBirthDate *model,
			 Callback1<SignupBirthDate *> *onSelected)
{
	m_parent = parent;
	int32_t result = QuickSignupTemplateOpen(parent, IDParam(0xA23E30E9U), Plugin::TemplateOpenParam());
	if (result < 0) {
		if (onSelected != NULL)
			delete onSelected;
		return;
	}
	m_label = m_parent->FindChild(IDParam(0x1F717488U), 0);
	Widget *button = m_parent->FindChild(IDParam(0x77CBEFD6U), 0);
	m_label->m_name.SetIDHash(0);
	button->m_name.SetIDHash(0);
	m_label->SetString(wstring(QuickSignupGetString(label)));
	m_model = model;
	m_button.Bind(button, title, model, onSelected);
}

void SignupDateRow::SyncFromModel()
{
	if (m_model != NULL)
		m_button.RefreshText();
}
