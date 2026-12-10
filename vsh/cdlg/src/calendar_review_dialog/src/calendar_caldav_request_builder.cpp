/*
 * Sony CalendarCore CalDavRequestBuilder (0x8104ec5c..0x81050ef0).
 */
#include <std/stdio.h>
#include <std/string.h>
#include <libkernel/libkernel.h>

#include "calendar_collection_google_types.h"
#include "cal_tz_const.h"
#include "cal_ical_const.h"

namespace {

static const paf::string kAuthBasicPrefix("Authorization: Basic ");
static const paf::string kAuthBearerPrefix("Authorization: Bearer ");
static const paf::string kContentTypeXml("Content-Type: text/xml; encoding=UTF-8");
static const paf::string kContentTypeIcal("Content-Type: text/calendar; encoding=UTF-8");
static const paf::string kHttpMethodGet("GET");
static const paf::string kHttpMethodHead("HEAD");
static const paf::string kHttpMethodReport("REPORT");
static const paf::string kHttpMethodPropFind("PROPFIND");
static const paf::string kHttpMethodPut("PUT");
static const paf::string kHttpMethodDelete("DELETE");
static const paf::string kHttpMethodOptions("OPTIONS");
static const paf::string kHeaderIfMatch("If-Match: *");
static const paf::string kHeaderIfNoneMatch("If-None-Match: *");
static const paf::string kQueryUpdatedMin("updated-min=");
static const paf::string kUserAgentPrefix("PSVitaCalendar/");

static const int kCalErrInternal = (int)0x80108613;

} /* namespace */

/* 0x8104ec5c */
void CalDavRequestBuilder::SetAuthHeader(const CalDavRequestContext *ctx,
					 paf::HttpFile::OpenArg *arg)
{
	paf::common::SharedPtr<ICalendarAuth> auth = ctx->m_auth;

	if (auth.get() != NULL) {
		if (auth->GetAuthType() == 1) {
			CalendarBasicAuth *basic = static_cast<CalendarBasicAuth *>(auth.get());
			paf::string hdr = kAuthBasicPrefix + basic->GetPassword();
			arg->header.push_back(hdr);
		} else if (auth->GetAuthType() == 2) {
			CalendarOAuth2Auth *oauth = static_cast<CalendarOAuth2Auth *>(auth.get());
			CalendarAccessToken *tok = oauth->GetAccessToken();
			paf::string tokenStr("");
			if (tok != NULL)
				tokenStr = tok->GetString();
			paf::string hdr = kAuthBearerPrefix + tokenStr;
			arg->header.push_back(hdr);
		}
	}
}

/* 0x8104ef94 */
void CalDavRequestBuilder::SetUserAgentHeader(paf::HttpFile::OpenArg *arg)
{
	SceKernelSystemSwVersion swVer;

	sce_paf_memset(&swVer, 0, sizeof(swVer));
	swVer.size = sizeof(swVer);
	if (sceKernelGetSystemSwVersion(&swVer) == 0) {
		paf::string ua = kUserAgentPrefix + swVer.versionString;
		arg->user_agent = ua;
	}
}

/* 0x8104f090 */
__attribute__((noinline)) void CalDavRequestBuilder::SetupCommonHeaders(
	const paf::string &contentType,
	const CalDavRequestContext *ctx,
	paf::HttpFile::OpenArg *arg)
{
	arg->ParseUrl(ctx->m_url.c_str());
	SetUserAgentHeader(arg);
	SetAuthHeader(ctx, arg);
	arg->header.push_back(contentType);
}

/* 0x8104f10a */
void CalDavRequestBuilder::AddDepthHeader(paf::HttpFile::OpenArg *arg, int depth)
{
	char numBuf[64];

	sce_paf_snprintf(numBuf, sizeof(numBuf), "%lld", (int64_t)depth);
	paf::string hdr = paf::string("Depth: ") + paf::string(numBuf);
	arg->header.push_back(hdr);
}

/* 0x8104f280 */
int CalDavRequestBuilder::BuildPropFindCtag(const CalDavRequestContext *ctx,
					    paf::HttpFile::OpenArg *arg)
{
	SetupCommonHeaders(kContentTypeXml, ctx, arg);
	AddDepthHeader(arg, 0);
	arg->method = kHttpMethodPropFind;

	static paf::string body(
		"<?xml version=\"1.0\" encoding=\"utf-8\" ?>"
		"<propfind xmlns=\"DAV:\" xmlns:CS=\"http://calendarserver.org/ns/\">"
		"<prop><CS:getctag/></prop></propfind>");

	arg->msg_body = body.c_str();
	arg->msg_body_len = body.size();
	return 0;
}

/* 0x8104f33c */
int CalDavRequestBuilder::BuildCalendarQuery(const CalDavRequestContext *ctx,
					     const CalDavTimeRangeFilter *filter,
					     paf::HttpFile::OpenArg *arg)
{
	SetupCommonHeaders(kContentTypeXml, ctx, arg);
	AddDepthHeader(arg, 1);

	paf::rtc::DateTime startDt;
	startDt.hour = 0;
	startDt.minute = 0;
	startDt.second = 0;
	startDt.microsecond = 0;
	startDt.year = filter->m_startDate.year;
	startDt.month = filter->m_startDate.month;
	startDt.day = filter->m_startDate.day;

	paf::rtc::DateTime endDt;
	endDt.hour = 0;
	endDt.minute = 0;
	endDt.second = 0;
	endDt.microsecond = 0;
	endDt.year = filter->m_endDate.year;
	endDt.month = filter->m_endDate.month;
	endDt.day = filter->m_endDate.day;

	paf::string startStr = CalFormatRtcToIcalUtc(startDt);
	paf::string endStr = CalFormatRtcToIcalUtc(endDt);
	paf::string timeRange =
		paf::string("<C:time-range start=\"") + startStr + "\" end=\"" + endStr + "\"/>";

	arg->method = kHttpMethodReport;

	static paf::string body =
		paf::string("<?xml version=\"1.0\" encoding=\"utf-8\" ?>"
			    "<C:calendar-query xmlns:C=\"urn:ietf:params:xml:ns:caldav\" "
			    "xmlns:D=\"DAV:\"><D:prop><D:getetag/></D:prop>"
			    "<C:filter><C:comp-filter name=\"VCALENDAR\">"
			    "<C:comp-filter name=\"VEVENT\">") +
		timeRange +
		"</C:comp-filter></C:comp-filter></C:filter></C:calendar-query>";

	arg->msg_body = body.c_str();
	arg->msg_body_len = body.size();
	return 0;
}

/* 0x8104f8bc */
int CalDavRequestBuilder::BuildMultiGet(
	const CalDavRequestContext *ctx, paf::HttpFile::OpenArg *arg,
	paf::string *outBody, paf::vector<CalDavResourceRef> *refs)
{
	SetupCommonHeaders(kContentTypeXml, ctx, arg);
	AddDepthHeader(arg, 0);
	arg->method = kHttpMethodReport;

	paf::string hrefXml;
	for (paf::vector<CalDavResourceRef>::iterator it = refs->begin();
	     it != refs->end(); ++it) {
		paf::string line = paf::string("<D:href>") + it->href + "</D:href>" + "\n";
		hrefXml.append(line);
	}

	*outBody =
		paf::string("<?xml version=\"1.0\" encoding=\"utf-8\" ?>"
			    "<calendar-multiget xmlns=\"urn:ietf:params:xml:ns:caldav\" "
			    "xmlns:D=\"DAV:\"><D:prop><D:getetag/><calendar-data/></D:prop>") +
		hrefXml + "</calendar-multiget>";

	arg->msg_body = outBody->c_str();
	arg->msg_body_len = outBody->size();
	return 0;
}

/* 0x8104fcce */
int CalDavRequestBuilder::BuildPutSchedule(
	const CalDavRequestContext *ctx, paf::HttpFile::OpenArg *arg,
	paf::string *outBody,
	paf::vector<CalendarSchedule, CalHeapAllocator<CalendarSchedule> > *schedules,
	bool isCreate, const paf::string *existingIcs)
{
	IcsParsedEvent unusedEvent;

	SetupCommonHeaders(kContentTypeIcal, ctx, arg);
	AddDepthHeader(arg, 1);

	if (isCreate) {
		CalSerializeVCalendar(schedules->at(0), *outBody, true);
		arg->header.push_back(kHeaderIfNoneMatch);
	} else {
		CalPatchIcsWithSchedules(*existingIcs, *schedules, *outBody);
	}

	paf::string fileName(schedules->at(0).m_etag.Get());
	if (fileName.empty())
		fileName = CalMakeScheduleIcsFilename(schedules->at(0));

	arg->uri = arg->uri + fileName;
	arg->method = kHttpMethodPut;
	arg->msg_body = outBody->c_str();
	arg->msg_body_len = outBody->size();
	return 0;
}

/* 0x8104ff20 */
int CalDavRequestBuilder::BuildDeleteSchedule(const CalDavRequestContext *ctx,
					      paf::HttpFile::OpenArg *arg,
					      const CalendarSchedule *schedule)
{
	int ret = 0;

	SetupCommonHeaders(kContentTypeXml, ctx, arg);

	IcsParsedEvent unusedEvent;
	paf::string fileName = CalMakeScheduleIcsFilename(*schedule);

	if (fileName == "")
		ret = kCalErrInternal;

	arg->uri = arg->uri + fileName;
	AddDepthHeader(arg, 1);
	arg->method = kHttpMethodDelete;
	return ret;
}

/* 0x81050088 */
int CalDavRequestBuilder::BuildHeadAuth(const CalDavRequestContext *ctx,
					paf::HttpFile::OpenArg *arg)
{
	SetupCommonHeaders(kContentTypeIcal, ctx, arg);
	AddDepthHeader(arg, 0);
	arg->method = kHttpMethodHead;
	return 0;
}

/* 0x810500be */
int CalDavRequestBuilder::BuildPropFindCollections(const CalDavRequestContext *ctx,
						   paf::HttpFile::OpenArg *arg)
{
	SetupCommonHeaders(kContentTypeXml, ctx, arg);
	AddDepthHeader(arg, 1);
	arg->method = kHttpMethodPropFind;

	static paf::string body(
		"<?xml version=\"1.0\" encoding=\"utf-8\" ?>"
		"<propfind xmlns=\"DAV:\" xmlns:C=\"urn:ietf:params:xml:ns:caldav\" "
		"xmlns:CS=\"http://calendarserver.org/ns/\" "
		"xmlns:ICAL=\"http://apple.com/ns/ical/\">"
		"<prop><displayname/><C:calendar-description/>"
		"<CS:getctag/><ICAL:calendar-color/></prop></propfind>");

	arg->msg_body = body.c_str();
	arg->msg_body_len = body.size();
	return 0;
}

/* 0x8105017a */
int CalDavRequestBuilder::BuildGetIcsFeed(const CalDavRequestContext *ctx,
					  paf::HttpFile::OpenArg *arg)
{
	paf::string url = ctx->m_url;

	arg->ParseUrl(url.c_str());
	arg->method = kHttpMethodGet;
	return 0;
}
