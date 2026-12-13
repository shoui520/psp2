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
	paf::vector<TelOperatorApnInfo> *list = items;
	paf::vector<TelOperatorApnInfo> *outList = outItems;

	for (paf::vector<TelOperatorApnInfo>::iterator it = list->begin(); it != list->end(); ++it) {
		if (it->GetBillingPlan() == billingPlan || it->GetBillingPlan() == 0)
			outList->push_back(*it);
	}
}

} /* namespace telephony */
