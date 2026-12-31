/*
 * signup_checkbox.cpp: CheckBoxController, the checked-state binding shared
 * by OptIn rows (0x81034580..0x8103468e).
 */
#include "signup_ui_rows.h"

using namespace paf;
using namespace paf::ui;

CheckBoxController::CheckBoxController()
	: m_checkBox(NULL), m_entry(NULL), m_onChanged(NULL)
{
}

CheckBoxController::~CheckBoxController()
{
	if (m_onChanged != NULL)
		delete m_onChanged;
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

void CheckBoxController::OnDecide(EventListener *listener, int32_t type, Handler *self,
				  Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	if (m_onChanged != NULL)
		m_onChanged->Invoke(m_checkBox->m_is_checked);
}
