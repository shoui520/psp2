/*
 * Sony CalendarCore NSX recommended calendar add/remove URL payload (40001 / 40002)
 * (0x81039590..0x810398cc).
 */
#include "calendar_nsx_types.h"
#include "cal_nsx_const.h"

static const paf::string kNsxEventAdd("40001");
static const paf::string kNsxEventRemove("40002");

NsxLogEventUrl::NsxLogEventUrl(const paf::string &matId, bool isAdd)
{
	paf::vector<NsxQueryParam> params = BuildCommonParams();
	params.push_back(MakeParam(kNsxParamMatId, matId));
	paf::string eventCode = isAdd ? kNsxEventAdd : kNsxEventRemove;
	params.push_back(MakeParam(kNsxParamEvent, eventCode));
	BuildQueryString(params, m_data);
}

NsxLogEventUrl::~NsxLogEventUrl()
{
}
