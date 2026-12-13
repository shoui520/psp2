/*
 * tel_reg_gui_action_init_jp.h: TelRegGuiActionInitJp, the GUI action of a Japanese model in the
 * initial setup: it checks the billing plan, then connects like the other models.
 */
#ifndef TEL_REG_GUI_ACTION_INIT_JP_H
#define TEL_REG_GUI_ACTION_INIT_JP_H

#include "tel_reg_gui_action_init_base.h"

namespace telephony {
namespace reg {
namespace gui {

class TelRegGuiActionInitJp : public TelRegGuiActionInitBase {
public:
	TelRegGuiActionInitJp(paf::Plugin *plugin, TelRegGuiManager *guiManager);
	virtual ~TelRegGuiActionInitJp();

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

private:
	/* TEL_REG_GUI_ERR_BILLING_PLAN_NOT_SET when the SIM has no billing plan yet */
	TelephonyResult CheckBillingPlan();
	/* the network registration check, then the billing plan check, into ret */
	void WaitForBillingPlanCheck(TelephonyResult &ret);
	/* WaitForBillingPlanCheck behind its message page */
	TelephonyResult RunBillingPlanCheck();
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_GUI_ACTION_INIT_JP_H */
