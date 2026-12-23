#include "quick_signup_rows.h"
#include "quick_signup_internal.h"

using namespace paf;
using namespace paf::ui;

SignupListRow::SignupListRow() : m_parent(NULL), m_label(NULL)
{
}

SignupListRow::~SignupListRow()
{
}

void SignupListRow::Bind(Widget *parent, const IDParam &title, SelectListModel *model,
			 Callback1<int32_t> *onSelected)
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
	m_label->SetString(wstring(QuickSignupGetString(title)));
	m_button.Bind(button, title, model, onSelected);
}

void SignupListRow::SyncFromModel()
{
	m_button.RefreshText();
}
