/*
 * tel_reg_gui_page_base.h: TelRegGuiPageBase, the base of SceTelReg's GUI pages, and the
 * page-wide state its static functions keep: the plugin the pages open from, and the
 * flag that stops page work once the GUI is being torn down
 * (3.650.011-CEX: 0x81001C7E..0x81002BFF).
 */
#ifndef TEL_REG_GUI_PAGE_BASE_H
#define TEL_REG_GUI_PAGE_BASE_H

#include "tel_reg_gui.h"

namespace telephony {
namespace reg {
namespace gui {

class TelRegGuiPageBase {
public:
	static TelephonyResult Prepare(paf::Plugin *plugin);
	static TelephonyResult Initialize();
	static TelephonyResult Terminate();

	static void SetStopped(bool stopped)
	{
		s_stopped = stopped;
	}

private:
	static bool s_stopped;
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_GUI_PAGE_BASE_H */
