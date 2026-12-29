/*
 * App launch parameter parser ("@MODE_...,...") for SceNearAutoCheckin.
 */
#include "auto_checkin.h"

#include <std/stdlib.h>
#include <std/string.h>
#include <common/string_util.h>

namespace auto_checkin_param {

int parseMode(const paf::string &param)
{
	paf::string body("");
	size_t atPos = param.find("@");
	if (atPos != paf::string::npos)
		body = param.substr(atPos + 1, param.size());

	if (body == paf::string("MODE_AUTO_CHECKIN"))
		return NEAR_MODE_AUTO_CHECKIN;
	if (body == paf::string("MODE_MANUAL_CHECKIN_LIVEAREA"))
		return NEAR_MODE_MANUAL_CHECKIN_LIVEAREA;
	if (body == paf::string("MODE_MANUAL_CHECKIN_TOPMENU"))
		return NEAR_MODE_MANUAL_CHECKIN_TOPMENU;
	if (body == paf::string("MODE_MANUAL_CHECKIN_PUBLIC"))
		return NEAR_MODE_MANUAL_CHECKIN_PUBLIC;
	if (body == paf::string("MODE_MANUAL_CHECKIN_FRIEND"))
		return NEAR_MODE_MANUAL_CHECKIN_FRIEND;
	if (body == paf::string("MODE_MANUAL_POST_EXIT"))
		return NEAR_MODE_MANUAL_POST_EXIT;
	if (body.substr(0, sce_paf_strlen("MODE_MANUAL_POST")) == paf::string("MODE_MANUAL_POST"))
		return NEAR_MODE_MANUAL_POST;
	if (body == paf::string("MODE_CHECKIN_EXIT"))
		return NEAR_MODE_CHECKIN_EXIT;
	if (body.substr(0, sce_paf_strlen("MODE_SDK_CHECKIN_RETRY")) == paf::string("MODE_SDK_CHECKIN_RETRY"))
		return NEAR_MODE_SDK_CHECKIN_RETRY;
	if (body.substr(0, sce_paf_strlen("MODE_SDK_CHECKIN")) == paf::string("MODE_SDK_CHECKIN"))
		return NEAR_MODE_SDK_CHECKIN;
	if (body.substr(0, sce_paf_strlen("MODE_SDK_ITEM_DL")) == paf::string("MODE_SDK_ITEM_DL"))
		return NEAR_MODE_SDK_ITEM_DL;
	return NEAR_MODE_NONE;
}

int parseModeData(const paf::string &param, void *outData)
{
	if (outData == NULL)
		return NEAR_AUTO_CHECKIN_ERR_INVALID_ARG;

	int mode = parseMode(param);
	paf::string body("");
	size_t atPos = param.find("@");
	if (atPos != paf::string::npos)
		body = param.substr(atPos + 1, param.size());

	size_t commaPos = body.find(",");
	if (commaPos != paf::string::npos)
		body = body.substr(commaPos + 1, body.size());

	switch (mode) {
	case NEAR_MODE_MANUAL_POST: {
		NearManualPostParam *out = (NearManualPostParam *)outData;
		paf::common::String str(body);
		paf::vector<paf::common::String> parts = str.Split(paf::string(","));
		if (parts.size() < 6)
			return NEAR_AUTO_CHECKIN_ERR_INVALID_ARG;

		out->id = sce_paf_strtoll(parts[0].GetString().c_str(), NULL, 10);
		out->option1 = (parts[1].GetString() == "1");
		out->option2 = (parts[2].GetString() == "1");
		out->option3 = (parts[3].GetString() == "1");

		int itemCount = (int)sce_paf_strtoll(parts[4].GetString().c_str(), NULL, 10);
		size_t idx = 5;
		if ((int)(parts.size() - idx) < itemCount)
			return NEAR_AUTO_CHECKIN_ERR_INVALID_ARG;
		for (int i = 0; i < itemCount; ++i, ++idx) {
			SceUInt64 val = (SceUInt64)sce_paf_strtoll(parts[idx].GetString().c_str(), NULL, 16);
			out->items.push_back(val);
		}

		int giftCount = (int)sce_paf_strtoll(parts[idx].GetString().c_str(), NULL, 10);
		++idx;
		if ((int)(parts.size() - idx) < giftCount)
			return NEAR_AUTO_CHECKIN_ERR_INVALID_ARG;
		for (int i = 0; i < giftCount; ++i, ++idx) {
			SceUInt64 val = (SceUInt64)sce_paf_strtoll(parts[idx].GetString().c_str(), NULL, 16);
			out->gifts.push_back(val);
		}
		return 0;
	}
	case NEAR_MODE_SDK_CHECKIN:
	case NEAR_MODE_SDK_CHECKIN_RETRY: {
		paf::string *out = (paf::string *)outData;
		paf::common::String str(body);
		paf::vector<paf::common::String> parts = str.Split(paf::string(","));
		if (parts.size() != 1)
			return NEAR_AUTO_CHECKIN_ERR_INVALID_ARG;
		*out = parts[0].GetString();
		return 0;
	}
	case NEAR_MODE_SDK_ITEM_DL: {
		NearGiftDiscoveringId *out = (NearGiftDiscoveringId *)outData;
		paf::common::String str(body);
		paf::vector<paf::common::String> parts = str.Split(paf::string(","));
		if (parts.size() != 3)
			return NEAR_AUTO_CHECKIN_ERR_INVALID_ARG;
		out->name = parts[0].GetString();
		out->code = parts[1].GetString();
		out->number = (SceUInt32)sce_paf_strtoll(parts[2].GetString().c_str(), NULL, 16);
		return 0;
	}
	default:
		return 0;
	}
}

} /* namespace auto_checkin_param */
