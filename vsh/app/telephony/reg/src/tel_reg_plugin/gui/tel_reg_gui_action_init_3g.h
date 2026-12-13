/*
 * tel_reg_gui_action_init_3g.h: TelRegGuiActionInit3g, the GUI action of a 3G model in the
 * initial setup: it connects with the operator profiles and signs up on the operator's page.
 */
#ifndef TEL_REG_GUI_ACTION_INIT_3G_H
#define TEL_REG_GUI_ACTION_INIT_3G_H

#include "tel_reg_gui_action_init_base.h"

namespace telephony {
namespace reg {
namespace gui {

class TelRegGuiActionInit3g : public TelRegGuiActionInitBase {
public:
	TelRegGuiActionInit3g(paf::Plugin *plugin, TelRegGuiManager *guiManager);
	virtual ~TelRegGuiActionInit3g();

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
	virtual void BackProc();
	virtual void NetworkConnectionProc();

protected:
	/* the operator's page with the device's IMEI, ICCID and phone number in its query */
	virtual TelephonyResult GetOperatorSiteUrl(paf::string *url);
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_GUI_ACTION_INIT_3G_H */
