/*
 * tel_reg_web_gui_for_init_3g.h: TelRegWebGuiForInit3g, the 3G initial setup's registration
 * site page, which keeps the page's touch inputs off.
 */
#ifndef TEL_REG_WEB_GUI_FOR_INIT_3G_H
#define TEL_REG_WEB_GUI_FOR_INIT_3G_H

#include <stdint.h>
#include "tel_reg_web_gui_for_init.h"

namespace telephony {
namespace reg {
namespace gui {

class TelRegWebGuiForInit3g : public TelRegWebGuiForInit {
public:
	TelRegWebGuiForInit3g();
	virtual ~TelRegWebGuiForInit3g();

	virtual void OnInit(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_WEB_GUI_FOR_INIT_3G_H */
