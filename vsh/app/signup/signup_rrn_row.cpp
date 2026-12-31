/*
 * signup_rrn_row.cpp: RrnRow, the Korean resident registration number input
 * row (0x81027790..0x81027ba0).
 */
#include <stddef.h>
#include <stdint.h>
#include <plugin.h>
#include "signup_env.h"
#include "signup_ui_rows.h"

#define RCO_TEMPLATE_RRN_ITEM		0x6E87E4C2U
#define RCO_RRN_ITEM_NAME		0xD0A752B7U
#define RCO_RRN_ITEM_HYPHEN		0xD33AB809U
#define RCO_RRN_ITEM_LAST		0x57EE3E29U
#define RCO_RRN_ITEM_FIRST		0x74CC880FU
#define RCO_MSG_RRN_KR			0x7CF8D9E6U

using namespace paf;
using namespace paf::ui;

/* ---- RrnRow ---- */

RrnRow::RrnRow()
	: m_model(NULL), m_firstText(NULL)
{
}

RrnRow::~RrnRow()
{
}

void RrnRow::Refresh()
{
	if (m_model != NULL && m_firstText != NULL) {
		const wchar_t *first = m_model->m_birthCode.c_str();
		m_firstText->SetString(wstring(first));
		InputRow::Refresh(m_model->m_error);
	}
}

void RrnRow::Setup(Widget *parent, PostalCodeModel *model,
		   Callback1<const wchar_t *> *onChanged, bool openWrapper)
{
	m_model = model;
	SetupContainer(parent, false, openWrapper);
	int32_t result = SignupTemplateOpen(m_container, IDParam(RCO_TEMPLATE_RRN_ITEM), Plugin::TemplateOpenParam());
	if (result < 0) {
		if (onChanged != NULL)
			delete onChanged;
		return;
	}

	Widget *name = m_container->FindChild(IDParam(RCO_RRN_ITEM_NAME), 0);
	Widget *hyphen = m_container->FindChild(IDParam(RCO_RRN_ITEM_HYPHEN), 0);
	Widget *lastBtn = m_container->FindChild(IDParam(RCO_RRN_ITEM_LAST), 0);
	m_firstText = static_cast<Text *>(m_container->FindChild(IDParam(RCO_RRN_ITEM_FIRST), 0));

	hyphen->SetString(wstring(L"-"));
	{
		IDParam labelId(RCO_MSG_RRN_KR);
		BindWidgets(name, lastBtn, labelId, labelId, &m_model->m_postalCode,
			    onChanged);
	}
	Refresh();
}
