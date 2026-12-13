/*
 * tel_reg_gui_action_default.h: TelRegGuiActionDefault, the GUI action of a model without
 * operator profiles: it only checks the environment and sets an APN of the user's.
 */
#ifndef TEL_REG_GUI_ACTION_DEFAULT_H
#define TEL_REG_GUI_ACTION_DEFAULT_H

#include "tel_reg_gui_action.h"

namespace telephony {
namespace reg {
namespace gui {

class TelRegGuiActionDefault : public TelRegGuiActionBase {
public:
	TelRegGuiActionDefault(paf::Plugin *plugin, TelRegGuiManager *guiManager);
	virtual ~TelRegGuiActionDefault();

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
	virtual void TerminateProc()
	{
	}
	virtual void CancelProc()
	{
	}
	virtual void CheckEnvProc();
	virtual void SetApnProc(const TelOperatorApnInfo &apn);
	virtual void NetworkConnectionProc()
	{
	}

private:
	/* the base's checks without the operator profiles: the SIM needs an APN list */
	TelephonyResult CheckApnEnvironment();
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_GUI_ACTION_DEFAULT_H */
