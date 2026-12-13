/*
 * tel_reg_gui_page_transition.h: how SceTelReg's pages come in and go out, and the plugin
 * arguments that decide it: the exec mode (the initial setup runs the pages in one) and
 * whether this is the plugin's first load. The page base keeps one (3.650.011-CEX:
 * 0x81003154..0x8100448F; Sony's file and class names did not survive, these are ours).
 */
#ifndef TEL_REG_GUI_PAGE_TRANSITION_H
#define TEL_REG_GUI_PAGE_TRANSITION_H

#include <std/memory>
#include <std/string>
#include <widget/core/widget.h>
#include "tel_reg_gui.h"

namespace telephony {
namespace reg {
namespace gui {

class TelRegGuiPageTransition {
public:
	TelRegGuiPageTransition();
	~TelRegGuiPageTransition();

	/* how a page slides: in from (or out to) the left going forward, the right going back */
	enum Way {
		WAY_FORWARD = 1,
		WAY_BACK = 2,
		/* a page that only fades in over the background */
		WAY_FADE = 3
	};

	TelephonyResult Prepare(paf::Plugin *plugin);
	TelephonyResult Initialize();
	TelephonyResult Terminate();

	/* the background panel's page opened and brought in; the first page's way */
	void OpenBackground();
	/* the background brought in again the way the last page went */
	void ShowBackground();
	/* the background spun in, the trail running around it (the first load) */
	void SpinInBackground();
	/* a page brought in the way it came; the callback once it is in */
	void PageIn(paf::ui::Widget *page, int32_t way, paf::ui::AnimCB finish, void *data);
	/* the background taken out the way */
	void BackgroundOut(int32_t way);

	int32_t GetExecMode() const;
	/* an operator's icon loaded from the plugin's icon folder into the plugin's surface pool;
	   NULL when the file cannot be opened (the path is left with the folder in front) */
	paf::intrusive_ptr<paf::graph::Surface> LoadOperatorIcon(paf::Plugin *plugin,
		paf::string &iconPath);

	static void SlideIn(int32_t way, paf::ui::Widget *page, paf::ui::AnimCB finish, void *data);
	static void SlideOut(int32_t way, paf::ui::Widget *page, paf::ui::AnimCB finish,
		void *data);
	static void FadeIn(paf::ui::Widget *page, float delay, paf::ui::AnimCB finish, void *data);

	/* the background panel, and how the next page comes in: 0 the first page, 1 forward, 2 the
	   way back, 3 the last page */
	paf::ui::Widget *m_background;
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
