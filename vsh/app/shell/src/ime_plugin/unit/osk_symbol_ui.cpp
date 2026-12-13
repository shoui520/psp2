#include "osk_common.h"
#include "osk_key_tables.h"
#include "ime_ui.h"
#include <stdlib.h>

OskSymbolUi::OskSymbolUi() : m_panelRef(NULL)
{
}

OskSymbolUi::~OskSymbolUi()
{
}

int OskSymbolUi::Prepare()
{
	uint32_t method = m_lang.GetInputMethod();
	ImeUnitPanel *panel = NULL;

	if (method == 8) {
		panel = ImeAddSubPanel(this, this, &g_oskModePhoneTable, 15);
	} else if (method == 6) {
		panel = ImeAddSubPanel(this, this, &g_oskModeUrlEmailNumTable, 16);
	} else if (method == 3) {
		panel = ImeAddSubPanel(this, this, &g_oskModeNumberTable, 13);
	} else {
		panel = ImeAddSubPanel(this, this, &g_oskModePasscodeTable, 14);
	}

	m_panelRef = panel;
	SwitchPanel(panel);
	return 0;
}

void OskSymbolUi::Release()
{
	SwitchPanel(NULL);
	if (m_panelRef != NULL)
		delete m_panelRef;
	m_panelRef = NULL;
}

void OskSymbolUi::OnKeyPress(const ImeUnitEvent *ev)
{
	if (ev->type == 65537)
		m_framework->OnBackspace();
	else if (ev->type == 65594)
		m_framework->OnDelete();
}

void OskSymbolUi::OnKeyRelease(const ImeUnitEvent *ev)
{
	uint32_t code = ev->type;
	if (code == 65586) {
		m_framework->OnSubmit();
		return;
	}
	if (code == 65588) {
		m_framework->OnCaretMove(1);
		return;
	}
	if (code == 65589) {
		m_framework->OnCaretMove(0);
		return;
	}
	if (code <= 0x10000 && ImeFindPanelButton(m_panelRef, static_cast<int>(code)) != NULL)
		m_framework->OnInsertChar(static_cast<uint16_t>(code));
}
