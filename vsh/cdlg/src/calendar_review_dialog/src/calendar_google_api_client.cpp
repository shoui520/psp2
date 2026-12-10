/*
 * Sony CalendarCore GoogleCalendarApiClient and GoogleCalendarJsonParser
 * reconstructed from vs0:sys/external/libcdlg_calendar_review.suprx
 * (0x8107586c..0x81076c44, 0x810f4620..0x810f4a38).
 */

/*
 * Standard PAF containers (string, vector, list) in this TU use operator
 * new/delete, while LxVariant's paf::map<LxString, LxVariant> uses LxMalloc/
 * LxFree (scePafFreeWithContext). Include allocator/string/vector/list first
 * with default operator new/delete, then enable TW_LX_USE_HEAP_ALLOC before
 * tw_lx_json.h so <std/map> / <std/xtree> uses LxMalloc/LxFree.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/allocator>
#include <std/string>
#include <std/vector>
#include <std/list>

#undef PAF_NODE_ALLOC
#undef PAF_NODE_FREE
#undef PAF_NODE_REPORT_FAILURE
#define TW_LX_USE_HEAP_ALLOC
#include "../../twitter_dialog/tw_lx_json.h"

#include "calendar_collection_google_types.h"
#include "cal_core_const.h"

namespace {

static const paf::string kGcalHttpMethodGet("GET");
static const paf::string kGcalParamFields("fields");
static const paf::string kGcalParamItems("items");
static const paf::string kGcalParamUpdatedMin("updatedMin");
static const paf::string kGcalParamMaxResults("maxResults");
static const paf::string kGcalParamShowDeleted("showDeleted");
static const paf::string kGcalParamKey("key");
static const paf::string kGcalFieldICalUid("iCalUID");
static const paf::string kGcalFieldStatus("status");
static const paf::string kGcalFieldRecurringEventId("recurringEventId");
static const paf::string kGcalFieldId("id");

class GoogleCalendarJsonArrayCallback : public LxJsonArrayCallback {
public:
	explicit GoogleCalendarJsonArrayCallback(paf::vector<GoogleCalendarEventItem> *outItems)
		: m_outItems(outItems)
	{
	}
	virtual ~GoogleCalendarJsonArrayCallback() {}

	/* 0x810f4630 */
	virtual SceInt32 OnArrayElement(const char *const * /*keyPath*/, SceUInt32 /*depth*/,
					paf::list<LxVariant> * /*arrayList*/,
					LxVariant *element)
	{
		if (m_outItems != NULL && element->m_type == LxVariant::TYPE_MAP) {
			paf::map<LxString, LxVariant> objMap(*element->m_value.mapVal);
			paf::map<LxString, LxVariant>::iterator itStatus =
				objMap.find(LxString("status"));
			paf::map<LxString, LxVariant>::iterator itICalUid =
				objMap.find(LxString("iCalUID"));
			paf::map<LxString, LxVariant>::iterator itRecurringId =
				objMap.find(LxString("recurringEventId"));
			paf::map<LxString, LxVariant>::iterator itId =
				objMap.find(LxString("id"));

			if (itStatus != objMap.end() && itICalUid != objMap.end() &&
			    itStatus->second.m_type == LxVariant::TYPE_STRING &&
			    itICalUid->second.m_type == LxVariant::TYPE_STRING) {
				GoogleCalendarEventItem item;

				item.m_status = paf::string(itStatus->second.m_value.strVal->CStr());
				item.m_iCalUid = paf::string(itICalUid->second.m_value.strVal->CStr());
				if (itRecurringId->second.m_type == LxVariant::TYPE_STRING)
					item.m_recurringEventId =
						itRecurringId->second.m_value.strVal->CStr();
				else
					item.m_recurringEventId = "";

				if (itId->second.m_type == LxVariant::TYPE_STRING)
					item.m_id = itId->second.m_value.strVal->CStr();
				else
					item.m_id = "";

				m_outItems->push_back(item);
			}
		}
		return 0;
	}

	paf::vector<GoogleCalendarEventItem> *m_outItems;	/* +0x04 (4B) */
};

} /* namespace */

/* 0x8107586c */
GoogleCalendarApiClient::GoogleCalendarApiClient()
{
}

/* 0x8107587a */
int GoogleCalendarApiClient::FetchEvents(const GoogleCalendarQueryRequest *req,
					 paf::vector<GoogleCalendarEventItem> *outItems)
{
	paf::HttpFile::OpenArg openArg;

	openArg.method = kGcalHttpMethodGet;
	paf::string url = req->m_url;
	paf::vector<CalUrlQueryParam> params;
	paf::vector<paf::string> fieldList;

	fieldList.push_back(kGcalFieldICalUid);
	fieldList.push_back(kGcalFieldStatus);
	fieldList.push_back(kGcalFieldRecurringEventId);
	fieldList.push_back(kGcalFieldId);
	params.push_back(CalUrlQueryParam(kGcalParamFields, fieldList, kGcalParamItems));

	paf::string updatedMin = req->m_updatedMin;

	if (!updatedMin.empty())
		params.push_back(CalUrlQueryParam(kGcalParamUpdatedMin, updatedMin));

	char maxResultsBuf[64];

	sce_paf_snprintf(maxResultsBuf, sizeof(maxResultsBuf), "%lld", 3000LL);
	paf::string maxResultsStr(maxResultsBuf);

	params.push_back(CalUrlQueryParam(kGcalParamMaxResults, maxResultsStr));

	paf::string showDeletedStr("true");

	params.push_back(CalUrlQueryParam(kGcalParamShowDeleted, showDeletedStr));

	paf::string apiKey = req->m_apiKey;

	if (!apiKey.empty())
		params.push_back(CalUrlQueryParam(kGcalParamKey, apiKey));

	CalBuildUrlQueryString(params, url);
	openArg.ParseUrl(url.c_str());

	paf::common::SharedPtr<paf::HttpFile> httpFile(new paf::HttpFile());

	if (httpFile.get() != NULL) {
		int openRet = httpFile->Open(&openArg);

		if (openRet != 0) {
			if (httpFile->IsOpened())
				httpFile->Close();
			return openRet;
		}

		GoogleCalendarJsonParser parser;
		int parseRet = parser.Parse(httpFile, outItems);

		if (parseRet == 0) {
			for (size_t i = 0; i < outItems->size(); ++i) {
				GoogleCalendarEventItem item = outItems->at(i);
				paf::string recurrenceId("");

				if (!item.m_recurringEventId.empty()) {
					size_t prefixLen = item.m_recurringEventId.size() +
							   sce_paf_strlen("_");

					if (prefixLen < item.m_id.size()) {
						recurrenceId =
							item.m_id.substr(prefixLen, (size_t)-1);
						outItems->at(i).m_recurrenceId = recurrenceId;
					}
				}
			}
		}

		if (httpFile->IsOpened())
			httpFile->Close();
	}
	return 0;
}

/* 0x81076b48 */
__attribute__((noinline)) GoogleCalendarJsonParser::GoogleCalendarJsonParser()
{
}

/* 0x81076b58 / 0x81076b66 */
GoogleCalendarJsonParser::~GoogleCalendarJsonParser()
{
}

/* 0x81076b7c */
int GoogleCalendarJsonParser::Parse(paf::common::SharedPtr<paf::HttpFile> httpFile,
				    paf::vector<GoogleCalendarEventItem> *outItems)
{
	GoogleCalendarJsonArrayCallback cb(outItems);
	LxVariant root;

	root.SetType(LxVariant::TYPE_NULL);
	return LxJsonParseHttpFile(root, httpFile, &cb);
}
