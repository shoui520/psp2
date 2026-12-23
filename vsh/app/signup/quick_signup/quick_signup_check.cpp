#include "quick_signup_rows.h"

using namespace paf::ui;

SignupCheckButton::SignupCheckButton() : m_button(NULL), m_model(NULL), m_onChanged(NULL)
{
}

SignupCheckButton::~SignupCheckButton()
{
	if (m_onChanged != NULL)
		delete m_onChanged;
}

void SignupCheckButton::Refresh()
{
	if (m_button != NULL && m_model != NULL)
		m_button->SetCheck(m_model->m_value, 0.0f, false);
}

void SignupCheckButton::Bind(CheckBox *button, SignupOption *model, Callback1<bool> *onChanged)
{
	m_button = button;
	m_model = model;
	m_onChanged = onChanged;
	button->AddEventListener(0x10000008,
		new SignupEventListener<SignupCheckButton>(this, &SignupCheckButton::OnPressed, NULL), false);
	Refresh();
}

void SignupCheckButton::OnPressed(EventListener *, int32_t, Handler *, Event *, void *)
{
	if (m_onChanged != NULL)
		m_onChanged->Invoke(m_button->IsChecked());
}
