/*
 * tel_reg_gui_page_transition.cpp: TelRegGuiPageTransition (3.650.011-CEX: 0x81003154..0x8100448F).
 */
#include <stddef.h>
#include <plugin.h>
#include "tel_reg_gui_page_transition.h"

namespace telephony {
namespace reg {
namespace gui {

paf::Plugin *TelRegGuiPageTransition::s_plugin = NULL;

/* 0x81003154 */
TelRegGuiPageTransition::TelRegGuiPageTransition()
	: m_page(NULL), m_direction(0), m_execMode(0), m_firstLoad(0), m_wentBack(false)
{
}

/* 0x81003164 */
TelRegGuiPageTransition::~TelRegGuiPageTransition()
{
}

/* 0x81003168 */
TelephonyResult TelRegGuiPageTransition::Prepare(paf::Plugin *plugin)
{
	bool exist = false;
	int32_t value;

	s_plugin = plugin;
	value = s_plugin->GetArg("exec_mode", &exist);
	if (!exist)
		value = 0;
	m_execMode = value;
	value = s_plugin->GetArg("first_load", &exist);
	if (!exist)
		value = 0;
	m_firstLoad = value;
	return TelephonyResult();
}

/* 0x81003236 */
TelephonyResult TelRegGuiPageTransition::Initialize()
{
	return TelephonyResult();
}

/* 0x8100323E */
TelephonyResult TelRegGuiPageTransition::Terminate()
{
	return TelephonyResult();
}

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
