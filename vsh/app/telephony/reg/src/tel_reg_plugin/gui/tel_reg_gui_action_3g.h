/*
 * tel_reg_gui_action_3g.h: TelRegGuiAction3g, the GUI action of a 3G model that is set up
 * already: it connects with the operator profiles and signs up on the operator's page.
 */
#ifndef TEL_REG_GUI_ACTION_3G_H
#define TEL_REG_GUI_ACTION_3G_H

#include "tel_reg_gui_action.h"

namespace telephony {
namespace reg {
namespace gui {

class TelRegGuiAction3g : public TelRegGuiActionBase {
public:
	TelRegGuiAction3g(paf::Plugin *plugin, TelRegGuiManager *guiManager);
	virtual ~TelRegGuiAction3g();

	virtual void PrepareProc();
	virtual void PreConnectionProc();
	virtual void PostConnectionProc();
	virtual void PostConnectionFailedProc();
	virtual void TerminateProc();
	virtual void CancelProc();
	virtual void CheckEnvProc()
	{
	}
	virtual void SetApnProc(const TelOperatorApnInfo &apn)
	{
	}
	virtual void NetworkConnectionProc();

protected:
	/* the base's checks; in flight mode the WLAN may still connect */
	virtual TelephonyResult CheckEnvironment();
	/* the operator's page with the device's IMEI, ICCID and phone number in its query */
	virtual TelephonyResult GetOperatorSiteUrl(paf::string *url);
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_GUI_ACTION_3G_H */
