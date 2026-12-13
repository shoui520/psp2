/*
 * tel_reg_gui_page_transition.h: how SceTelReg's pages come in and go out, and the plugin
 * arguments that decide it: the exec mode (the initial setup runs the pages in one) and
 * whether this is the plugin's first load. The page base keeps one (3.650.011-CEX:
 * 0x81003154..0x8100448F; Sony's file and class names did not survive, these are ours).
 */
#ifndef TEL_REG_GUI_PAGE_TRANSITION_H
#define TEL_REG_GUI_PAGE_TRANSITION_H

#include <graphics/drawobj/effect_path.h>
#include "tel_reg_gui.h"

namespace paf {
namespace ui {
class Widget;
}
}

namespace telephony {
namespace reg {
namespace gui {

class TelRegGuiPageTransition {
public:
	TelRegGuiPageTransition();
	~TelRegGuiPageTransition();

	TelephonyResult Prepare(paf::Plugin *plugin);
	TelephonyResult Initialize();
	TelephonyResult Terminate();

	/* the page shown, and how the next page comes in: 0 the first page, 1 forward, 2 the
	   way back, 3 the last page */
	paf::ui::Widget *m_page;
	int32_t m_direction;
	/* the plugin's "exec_mode" and "first_load" arguments, 0 when absent */
	int32_t m_execMode;
	int32_t m_firstLoad;
	/* a page went back since */
	bool m_wentBack;

private:
	/* the plugin the arguments are read from */
	static paf::Plugin *s_plugin;
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_GUI_PAGE_TRANSITION_H */
