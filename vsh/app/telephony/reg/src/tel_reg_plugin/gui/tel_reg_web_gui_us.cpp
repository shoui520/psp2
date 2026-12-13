/*
 * tel_reg_web_gui_us.cpp: TelRegWebGuiUs (3.650.011-CEX: 0x8101ACA0..0x8101ADCB).
 */
#include <stddef.h>
#include "tel_reg_web_gui_us.h"

namespace telephony {
namespace reg {
namespace gui {

namespace {

/* the view's touch inputs, all of them (the view's default) */
const int kAllTouchInputs = 15;

} /* namespace */

/* 0x8101ACA0 */
TelRegWebGuiUs::TelRegWebGuiUs()
{
}

/* 0x8101ACC8 */
TelRegWebGuiUs::~TelRegWebGuiUs()
{
}

/* 0x8101AD22 */
void TelRegWebGuiUs::OnInit(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
			    void *userdata)
{
	TelRegWebGui::OnInit(type, self, event, userdata);
	if (m_webview != NULL)
		m_webview->RemoveInputMask(kAllTouchInputs);
}

/* 0x8101AD40 */
void TelRegWebGuiUs::OnExit(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
			    void *userdata)
{
	if (m_webview != NULL)
		m_webview->Stop();

	TelEventInfo exit(TEL_REG_GUI_EVENT_TO_EXIT, -1, -1);

	NotifyObservers(exit);
}

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
