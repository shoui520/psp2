/*
 * Sony CalendarCore NSX event logging URL payload base class
 * (0x81038aca..0x81039214).
 */
#include "calendar_nsx_types.h"
#include "cal_nsx_const.h"

NsxLogUrlBase::NsxLogUrlBase()
{
}

NsxLogUrlBase::~NsxLogUrlBase()
{
}

paf::string NsxLogUrlBase::GetBaseUrl()
{
	paf::string url("");
	url.append(kNsxUrlPrefix);
	url.append(CalendarSystemInfo::Instance()->m_npEnv);
	url.append(kNsxUrlSuffix);
	return url;
}

NsxQueryParam NsxLogUrlBase::MakeParam(const paf::string &key, const paf::string &value)
{
	return NsxQueryParam(key, value);
}

paf::vector<NsxQueryParam> NsxLogUrlBase::BuildCommonParams()
{
	paf::vector<NsxQueryParam> params;
	params.push_back(MakeParam(kNsxParamCountry, CalendarSystemInfo::Instance()->m_npCountry));
	params.push_back(MakeParam(kNsxParamLang, CalendarSystemInfo::Instance()->m_npLang));

	paf::string sid("");
	if (CalGetNpSessionIdHex(sid))
		params.push_back(MakeParam(kNsxParamSid, sid));

	return params;
}

int NsxLogUrlBase::BuildQueryString(const paf::vector<NsxQueryParam> &params, paf::string &out)
{
	if (params.size() == 0)
		return (int)0x80108651;

	paf::vector<CalUrlQueryParam> queryParams;
	for (unsigned int i = 0; i < params.size(); ++i) {
		NsxQueryParam entry = params.at(i);
		CalUrlQueryParam qp(entry.first, entry.second);
		queryParams.push_back(qp);
	}

	paf::string query("");
	int ret = CalBuildUrlQueryString(queryParams, query);
	if (ret == 0)
		out = query.substr(1, (size_t)-1);
	return ret;
}
