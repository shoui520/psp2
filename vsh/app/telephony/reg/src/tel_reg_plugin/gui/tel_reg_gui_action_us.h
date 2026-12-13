/*
 * tel_reg_gui_action_us.h: TelRegGuiActionUs, the GUI action of a US model: it sets each
 * operator profile's APN and signs up on the operator's page.
 */
#ifndef TEL_REG_GUI_ACTION_US_H
#define TEL_REG_GUI_ACTION_US_H

#include "tel_reg_gui_action.h"

namespace telephony {
namespace reg {
namespace gui {

class TelRegGuiActionUs : public TelRegGuiActionBase {
public:
	TelRegGuiActionUs(paf::Plugin *plugin, TelRegGuiManager *guiManager);
	virtual ~TelRegGuiActionUs();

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
	/* the base's connection, with the APN set before the operator's page too */
	virtual TelephonyResult ConnectByOperatorProfiles();
	/* the operator's page with the device's IMEI, ICCID and phone number in its query */
	virtual TelephonyResult GetOperatorSiteUrl(paf::string *url);
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_GUI_ACTION_US_H */
