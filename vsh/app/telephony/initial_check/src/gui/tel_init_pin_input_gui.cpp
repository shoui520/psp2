/*
 * tel_init_pin_input_gui.cpp: TelInitPinInputGui
 * (3.650.011-CEX: 0x81003c78..0x81003ccb).
 */
#include "src/tel_init_gui.h"

using namespace telephony::initial_check;

TelInitPinInputGui::TelInitPinInputGui(paf::Plugin *plugin)
	: telephony::gui::common::TelPinPukAuthVis(plugin)
{
}

TelInitPinInputGui::~TelInitPinInputGui()
{
}

int TelInitPinInputGui::ShowError(int error)
{
	(void)error;
	return -1;
}

int TelInitPinInputGui::GetDialogPriority()
{
	return m_plugin->m_draw_priority;
}
