/*
 * Sony CalendarCore NSX recommended calendar event URL payload (event 40003)
 * (0x81039214..0x81039590).
 */
#include "calendar_nsx_types.h"
#include "cal_nsx_const.h"

static const paf::string kNsxEventCalSubscribe("40003");

NsxCalendarEventUrl::NsxCalendarEventUrl(const paf::string &matId, const paf::string &titleId,
					 const paf::string &uid)
{
	paf::vector<NsxQueryParam> params = BuildCommonParams();
	params.push_back(MakeParam(kNsxParamMatId, matId));
	params.push_back(MakeParam(kNsxParamTitleId, titleId));
	params.push_back(MakeParam(kNsxParamUid, uid));
	params.push_back(MakeParam(kNsxParamEvent, kNsxEventCalSubscribe));
	BuildQueryString(params, m_data);
}

NsxCalendarEventUrl::~NsxCalendarEventUrl()
{
}
