/*
 * tel_reg_gui_action_init_default.h: TelRegGuiActionInitDefault, the GUI action of the
 * initial setup when the SIM brings no operator profiles: it asks for the APN instead.
 */
#ifndef TEL_REG_GUI_ACTION_INIT_DEFAULT_H
#define TEL_REG_GUI_ACTION_INIT_DEFAULT_H

#include "tel_reg_gui_action_init_base.h"

namespace telephony {
namespace reg {
namespace gui {

class TelRegGuiActionInitDefault : public TelRegGuiActionInitBase {
public:
	TelRegGuiActionInitDefault(paf::Plugin *plugin, TelRegGuiManager *guiManager);
	virtual ~TelRegGuiActionInitDefault();

	virtual void PrepareProc();
	virtual void PreConnectionProc()
	{
	}
	virtual void PostConnectionProc()
	{
	}
	virtual void PostConnectionFailedProc()
	{
	}
	virtual void TerminateProc();
	virtual void CancelProc()
	{
	}
	virtual void CheckEnvProc()
	{
	}
	virtual void SetApnProc(const TelOperatorApnInfo &apn);
	virtual void BackProc();
	virtual void NetworkConnectionProc()
	{
	}

protected:
	/* the 3G start page: TEL_REG_GUI_ERR_BACK when the user went back */
	virtual TelephonyResult Show3gStartGui();
	/* the SIM's APN list: there must be one, and none may be picked on its own */
	virtual TelephonyResult CheckApnInfoList();
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_GUI_ACTION_INIT_DEFAULT_H */
