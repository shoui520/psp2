#ifndef WP_PROG_APP_MENU_H
#define WP_PROG_APP_MENU_H

#include "wp_sdk.h"
#include "graphics_sys.h"
#include <stdint.h>

namespace wp {

enum WpMenuButtonId {
	WP_BTN_NONE  = 0,
	WP_BTN_START = 1,
	WP_BTN_HELP  = 2,
	WP_BTN_RETRY = 3,
	WP_BTN_BACK  = 4
};

class MenuSys {
public:
	MenuSys();
	~MenuSys();

	bool initialize();
	void finalize();

	int32_t systemLanguage() const { return mLanguage; }
	const char *localeCode() const;

	/* Renders crisp HUD text using an embedded 5x7 bitmap font (plus ScePvf if active) */
	void drawText(RenderSystem &render, float x, float y, float scale, uint32_t abgr, const char *text) const;
	void drawButton(RenderSystem &render, float x, float y, float w, float h, uint32_t bgAbgr, const char *label) const;
	bool hitButton(float tapX, float tapY, float x, float y, float w, float h) const;

	void drawHeaderBar(RenderSystem &render, const char *title, const char *rightInfo) const;
	void drawResultCard(RenderSystem &render, const char *title, const char *metricLabel,
		const char *metricValue, bool isNewRecord) const;

private:
	int32_t mLanguage;
	ScePvfLibId mPvfLib;
	ScePvfFontId mPvfFont;
	bool mInitialized;
};

MenuSys &getMenuSys();

} /* namespace wp */

#endif
