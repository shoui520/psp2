/*
 * tel_apn_info_list_util.cpp: TelApnInfoListUtil helpers SceTelReg links
 * (3.650.011-CEX tel_reg: 0x81027DC4..0x81027FD7).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/vector>
#include "../tel_common.h"

namespace telephony {

/* 0x81027DC4: the entries of a billing plan, plus those valid for every plan */
void TelApnInfoListUtil::FilterByBillingPlan(const int &billingPlan, TelObjectList<TelOperatorApnInfo> *items,
					     TelObjectList<TelOperatorApnInfo> *outItems)
{
	typedef paf::vector<TelOperatorApnInfo> List;
	List *list = items;

	/* Sony converts each list pointer where it is used */
	for (List::iterator it = list->begin(); ; ++it) {
		List *source = items;

		if (it == source->end())
			break;
		if (it->GetBillingPlan() == billingPlan || it->GetBillingPlan() == 0) {
			List *outList = outItems;

			outList->push_back(*it);
		}
	}
}

} /* namespace telephony */
