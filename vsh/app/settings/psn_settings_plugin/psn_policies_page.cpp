/*
 * SceSettings psn_settings_plugin — PsnPoliciesPage (0x810822c0..0x81082354 CEX).
 */
#include "psn_settings_internal.h"

namespace {

class PsnPoliciesPage : public PsnPageHandlerBase {
public:
	PsnPoliciesPage();
	virtual ~PsnPoliciesPage() {}

	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible)
	{
		*visible = false;
		if (psnIsAccountDataReady()) {
			if (sce_paf_strcmp(elementId, "show_sw_usage_terms_scee") != 0)
				*visible = true;
			else
				*visible = (psnAccountManagerGetRegionCode() == 2);
		}
		return 0;
	}
};

PsnPoliciesPage::PsnPoliciesPage() : PsnPageHandlerBase() {}

} /* anonymous namespace */

PsnPageHandlerBase *psnCreatePoliciesPage(void)
{
	return new PsnPoliciesPage();
}
