/*
 * tel_apn_info_list_util.cpp: TelApnInfoListUtil helpers SceTelReg links
 * (3.650.011-CEX tel_reg: 0x81027DC4..0x81027FD7).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/vector>
#include <plugin.h>
#include <common/encoded_string.h>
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

/* 0x81027E2A */
paf::wstring TelApnInfoListUtil::GetContractName(const TelOperatorApnInfo &apnInfo,
						 const paf::Plugin *plugin)
{
	paf::wstring name;

	if (apnInfo.GetContractStringId().size() == 0) {
		paf::common::EncodedString encoded;

		name = ScePafMisc_53948F03(ScePafMisc_09BAD2FF(&encoded, apnInfo.GetName(),
			paf::common::EncodedString::Encoding_Utf8));
		ScePafMisc_B45A7521(&encoded);
	} else {
		if (plugin != NULL) {
			paf::string stringId = apnInfo.GetContractStringId();

			name = plugin->GetString(paf::IDParam(stringId.c_str()));
		}
		if (name.size() == 0) {
			paf::string stringId = apnInfo.GetContractStringId();
			paf::common::EncodedString encoded;

			name = ScePafMisc_53948F03(ScePafMisc_09BAD2FF(&encoded, stringId,
				paf::common::EncodedString::Encoding_Utf8));
			ScePafMisc_B45A7521(&encoded);
		}
	}
	return name;
}

} /* namespace telephony */
