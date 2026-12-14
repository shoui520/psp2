/*
 * tel_reg_apn_list_dialog.h: TelRegApnListDialog, the popup list the Japanese and default
 * start-up pages open for the user to pick an APN from, and what it tells its page.
 */
#ifndef TEL_REG_APN_LIST_DIALOG_H
#define TEL_REG_APN_LIST_DIALOG_H

#include <stdint.h>
#include <plugin.h>
#include "tel_reg_gui.h"

namespace telephony {
namespace reg {
namespace gui {

/* what the APN list dialog tells its page: the APN the user picked, none when the dialog was
   canceled */
class TelRegApnListDialogListener {
public:
	virtual ~TelRegApnListDialogListener() {}
	virtual void OnApnListPushed(const TelObjectList<TelOperatorApnInfo> &apnList) = 0;
};

class TelRegApnListDialog {
public:
	/* the popup opened with the title over the APNs' contract names, the current APN's
	   selected: what the user picks goes to the listener; its handle, or an error */
	static int32_t Open(paf::Plugin *plugin, const paf::wstring &title,
		TelObjectList<TelOperatorApnInfo> *apnList,
		TelObjectList<TelOperatorApnInfo> *currentApn, TelRegApnListDialogListener *listener);
	/* the popup closed */
	static void Close(int32_t handle);
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_APN_LIST_DIALOG_H */
