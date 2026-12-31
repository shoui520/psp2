/*
 * signup_gender_row.cpp: GenderRow, the gender list-select row
 * (0x81020170..0x810203e0).
 */
#include <stddef.h>
#include <stdint.h>
#include <plugin.h>
#include "signup_env.h"
#include "signup_ui_rows.h"

#define RCO_TEMPLATE_INPUT_ITEM		0xA23E30E9U
#define RCO_INPUT_ITEM_NAME		0x1F717488U
#define RCO_INPUT_ITEM_BUTTON		0x77CBEFD6U
#define RCO_MSG_GENDER_OPTIONAL		0x79286A18U

using namespace paf;
using namespace paf::ui;

/* ---- GenderRow ---- */

GenderRow::GenderRow()
{
}

GenderRow::~GenderRow()
{
}

void GenderRow::Refresh()
{
	ListSelectRow::Refresh(0);
}

void GenderRow::Setup(Widget *parent, ListModel *model,
		      Callback1<int32_t> *onSelected, bool openWrapper)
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
	{
		IDParam labelId(RCO_MSG_GENDER_OPTIONAL);
		BindWidgets(label, button, labelId, labelId, model, onSelected);
	}
	Refresh();
}
