/*
 * tel_reg_web_gui_us.h: TelRegWebGuiUs, the US registration site's page: the view takes no
 * touch input, and exit leaves without asking.
 */
#ifndef TEL_REG_WEB_GUI_US_H
#define TEL_REG_WEB_GUI_US_H

#include <stdint.h>
#include "tel_reg_web_gui.h"

namespace telephony {
namespace reg {
namespace gui {

class TelRegWebGuiUs : public TelRegWebGui {
public:
	TelRegWebGuiUs();
	virtual ~TelRegWebGuiUs();

	virtual void OnInit(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	virtual void OnExit(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_WEB_GUI_US_H */
