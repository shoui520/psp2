#include "osk_common.h"
#include "osk_key_tables.h"
#include "ime_ui.h"
#include <stdlib.h>

OskSymbolUi::OskSymbolUi()
{
}

OskSymbolUi::~OskSymbolUi()
{
}

int OskSymbolUi::Prepare()
{
	uint32_t method = m_lang.GetInputMethod();

	if (method == 8) {
		m_panelRef = ImeAddSubPanel(this, this, &g_oskModePhoneTable, 15);
	} else if (method == 6) {
		m_panelRef = ImeAddSubPanel(this, this, &g_oskModeUrlEmailNumTable, 16);
	} else if (method == 3) {
		m_panelRef = ImeAddSubPanel(this, this, &g_oskModeNumberTable, 13);
	} else {
		m_panelRef = ImeAddSubPanel(this, this, &g_oskModePasscodeTable, 14);
	}

	SwitchPanel(m_panelRef);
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
	ImeFramework *fw = m_framework;
	if (ev->type == 65537)
		fw->OnBackspace();
	else if (ev->type == 65594)
		fw->OnDelete();
}

void OskSymbolUi::OnKeyRelease(const ImeUnitEvent *ev)
{
	int code = static_cast<int>(ev->type);
	ImeFramework *fw = m_framework;

	switch (code) {
	case 65537:
		return;
	case 65539:
	case 65586:
		fw->OnSubmit();
		return;
	case 65542:
		fw->OnEnterKey();
		return;
	case 65544:
	case 65589:
		fw->OnCaretMove(0);
		return;
	case 65545:
	case 65588:
		fw->OnCaretMove(1);
		return;
	default:
		break;
	}

	if (ImeFindPanelButton(m_panelRef, code) != NULL)
		fw->OnInsertChar(static_cast<uint16_t>(ev->type));
}
