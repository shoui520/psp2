/*
 * ScePocsDialogPlugin (vs0:sys/external/libcdlg_pocketstation.suprx):
 * PocketStation menu UI controller, page stack, dialogs, and callbacks.
 */
#ifndef POCKETSTATION_MENU_H
#define POCKETSTATION_MENU_H

#include <scetypes.h>
#include <std/string>
#include <math/math.h>
#include <widget/core/widget.h>
#include "pocketstation_dialog_plugin.h"

class PocketStationMenu {
public:
	static SceInt32 Initialize(void);
	static SceInt32 Stop(void);
	static SceInt32 Finalize(void);
	static SceInt32 Open(const PocketStationDialogParam *param,
		PocketStationCloseCallback closeCb);
	static SceInt32 Close(bool isAborted);
	static SceInt32 Resume(void);
	static SceInt32 CopyResultData(void *outBuffer);
};

extern PocketStationMenuParam g_pocsMenuParam;

/* Cross-TU hooks called by pocketstation_offscreen.cpp and furl_page_stack.cpp */
bool PocketStationMenuIsFurlAnimEnabled(void);
paf::ui::Widget *PocketStationMenuGetRootScene(void);
void PocketStationMenuOnRightStick(const paf::math::v2 &stick);

#endif /* POCKETSTATION_MENU_H */
