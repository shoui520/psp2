/*
 * tel_operator_profile_util.cpp: TelOperatorProfileUtil helpers SceTelReg links
 * (3.650.011-CEX tel_reg: 0x81028E54..0x81028EC3).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/vector>
#include "../tel_common.h"

namespace telephony {

/* 0x81028E54: the profiles of a billing plan, plus those valid for every plan */
void TelOperatorProfileUtil::FilterByBillingPlan(const int &billingPlan, TelObjectList<TelOperatorProfile> *profiles,
						 TelObjectList<TelOperatorProfile> *outProfiles)
{
	typedef paf::vector<TelOperatorProfile> List;
	List *list = profiles;

	/* Sony converts each list pointer where it is used */
	for (List::iterator it = list->begin(); ; ++it) {
		List *source = profiles;

		if (it == source->end())
			break;
		if (it->GetNetworkSetting().GetBillingPlan() == billingPlan ||
		    it->GetNetworkSetting().GetBillingPlan() == 0) {
			List *outList = outProfiles;

			outList->push_back(*it);
		}
	}
}

} /* namespace telephony */
