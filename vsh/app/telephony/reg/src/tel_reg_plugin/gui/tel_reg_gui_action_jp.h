/*
 * tel_reg_gui_action_jp.h: TelRegGuiActionJp, the GUI action of a Japanese model: it
 * checks the SIM's billing plan (running the network registration and billing plan
 * checks when the SIM has none yet) before it connects with the operator profiles.
 */
#ifndef TEL_REG_GUI_ACTION_JP_H
#define TEL_REG_GUI_ACTION_JP_H

#include "tel_reg_gui_action.h"

namespace telephony {
namespace reg {
namespace gui {

class TelRegGuiActionJp : public TelRegGuiActionBase {
public:
	TelRegGuiActionJp(paf::Plugin *plugin, TelRegGuiManager *guiManager);
	virtual ~TelRegGuiActionJp();

	virtual void PrepareProc();
	virtual void PreConnectionProc();
	virtual void PostConnectionProc();
	virtual void PostConnectionFailedProc();
	virtual void TerminateProc();
	virtual void CancelProc();
	virtual void CheckEnvProc();
	virtual void SetApnProc(const TelOperatorApnInfo &apn);
	virtual void NetworkConnectionProc();

private:
	/* the network registration check, then the billing plan check */
	TelephonyResult RunBillingPlanCheck();
	/* RunBillingPlanCheck with the debug force flag on */
	TelephonyResult RunForcedBillingPlanCheck();
	/* TEL_REG_GUI_ERR_BILLING_PLAN_NOT_SET when the SIM has no billing plan yet */
	TelephonyResult CheckBillingPlan();
	/* RunBillingPlanCheck before a connection: shows its error */
	TelephonyResult RunBillingPlanCheckForConnection();
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_GUI_ACTION_JP_H */
