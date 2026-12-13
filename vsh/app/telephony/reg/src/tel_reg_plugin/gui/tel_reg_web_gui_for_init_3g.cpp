/*
 * tel_reg_web_gui_for_init_3g.cpp: TelRegWebGuiForInit3g (3.650.011-CEX: 0x8101ABC8..0x8101AC9F).
 */
#include <stddef.h>
#include "tel_reg_web_gui_for_init_3g.h"

namespace telephony {
namespace reg {
namespace gui {

namespace {

/* the view's touch inputs, all of them (the view's default) */
const int kAllTouchInputs = 15;

} /* namespace */

/* 0x8101ABC8 */
TelRegWebGuiForInit3g::TelRegWebGuiForInit3g()
{
}

/* 0x8101ABF0 */
TelRegWebGuiForInit3g::~TelRegWebGuiForInit3g()
{
}

/* 0x8101AC4A */
void TelRegWebGuiForInit3g::OnInit(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
				   void *userdata)
{
	TelRegWebGuiForInit::OnInit(type, self, event, userdata);
	if (m_webview != NULL)
		m_webview->RemoveInputMask(kAllTouchInputs);
}

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
