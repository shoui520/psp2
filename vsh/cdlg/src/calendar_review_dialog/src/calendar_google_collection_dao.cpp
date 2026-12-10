/*
 * Sony CalendarCore GoogleCollectionDao (0x8106d7e4..0x810706a4).
 */
#include <std/ctype.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/list>
#include <common/string_util.h>
#include <file/httpfile.h>
#include <system/system.h>

#include "calendar_collection_google_types.h"
#include "cal_core_const.h"
#include "cal_tz_const.h"
#include "cal_ical_const.h"

namespace {

static const paf::string kGoogleApiKeyVitaR1("AIzaSyB2DaOvxryHin2jGIidE197HCzYVftvsnw");
static const paf::string kGoogleApiKeyVitaR2("AIzaSyBEL9VP7UyuV6j0HyR74HOoxwzm9IMVizk");
static const paf::string kGoogleApiKeyVitaR3("AIzaSyDt10uaurP3W3esE_kjWeftNUzLGNP3E1I");
static const paf::string kGoogleApiKeyVitaR4("AIzaSyBcq92QDjhgH6Pbie6DbfDbsvbNc2cUJME");
static const paf::string kGoogleApiKeyVitaR5("AIzaSyC3HHqwbdNukuwmhpcNwbPk97ebLhChd6w");
static const paf::string kGoogleApiKeyVitaR6("AIzaSyBx5Lv3__GDN6iP-K-xQsPOUHr_0t3pq_M");
static const paf::string kGoogleApiKeyVitaR7("AIzaSyAE7lZiKVaWMPJ-aQN1Qc4hfzfnWCQ0B2M");
static const paf::string kGoogleApiKeyVitaR8("AIzaSyDro2SHtDHbt-uUUZuvbakVjKsLq0aKb0k");
static const paf::string kGoogleApiKeyVitaR9("AIzaSyBtL5TSXQGtwA0fdGMUDC9yolbkK5616K0");
static const paf::string kGoogleApiKeyVitaR10("AIzaSyBPmlNJcYN1e_rtj7UODXXuDfCqJw8yMMw");
static const paf::string kGoogleApiKeyVitaR13("AIzaSyBENccZ9foRPTxCnvmTavQ18sjgAxv5lw4");
static const paf::string kGoogleApiKeyVitaDefault("AIzaSyBvAhHUmvoF_V611rUbVNY34F0dfpuTEQE");

static const paf::string kGoogleApiKeyVitaTvR1("AIzaSyC5gPxSz21xu8M5pZ3yx7MgmxMAR66wTIk");
static const paf::string kGoogleApiKeyVitaTvR6("AIzaSyC82cb9NyUkkgcuZggo9q_eUN7rJBfUe-0");
static const paf::string kGoogleApiKeyVitaTvR7("AIzaSyB_HSVpadtz0EzdFHDCY4jiuBeEl-kfxXM");
static const paf::string kGoogleApiKeyVitaTvR8("AIzaSyAqc6GovQPsOTOgjFgrUusVHj8u61WH9iA");
static const paf::string kGoogleApiKeyVitaTvR13("AIzaSyDQcboJ3mW-hSByqEMBmJDzSC1683Q-sKQ");
static const paf::string kGoogleApiKeyVitaTvDefault("AIzaSyDTMh45P6P2czYVyct-ecOF3wXirIL8B24");

static const paf::string kHttpMethodGet("GET");
static const paf::string kNsxSecHostPrefix("nsx.sec.");
static const paf::string kNsxCalendarListMid(
	".dl.playstation.net/nsx/sec/Xz78TMQ1Uf31VCYr/c/NSXVID/NSXVID-PN.VT.");
static const paf::string kNsxCalendarListSuffix("-CALENDARLIST.xml");
static const paf::string kCountryParamPrefix("country=");
static const paf::string kUrlSchemeHttps("https://");
static const paf::string kGoogleCalendarApiBase(
	"https://www.googleapis.com/calendar/v3/calendars/");
static const paf::string kGoogleCalendarEventsPath("/events");

static const int kCalErrNotModified = (int)0x8010861B;

static inline uint16_t ParseCompactDateField(const paf::string &str, size_t offset, size_t width)
{
	paf::string part("");

	if (str.size() >= offset + width)
		part = str.substr(offset, width);
	if (!part.empty())
		return (uint16_t)sce_paf_atoi(part.c_str());
	return 0;
}

} /* namespace */

/* 0x8106d7e4 */
GoogleCollectionDao::GoogleCollectionDao()
	: CollectionDaoBase()
{
}

/* 0x8106d7fc / 0x8106d818 */
GoogleCollectionDao::~GoogleCollectionDao()
{
}

/* 0x8106d838 */
paf::string GoogleCollectionDao::UpgradeFeedUrlToFull(const NsxCatalogEntry &entry)
{
	paf::string url = entry.m_iconTarget;
	paf::string basicSuffix("basic");
	paf::string fullSuffix("full");

	if (url.size() >= basicSuffix.size()) {
		if (sce_paf_strcmp(url.substr(url.size() - basicSuffix.size(), basicSuffix.size()).c_str(),
				   basicSuffix.c_str()) == 0) {
			url.erase(url.size() - basicSuffix.size(), basicSuffix.size());
			url.append(fullSuffix);
		}
	}
	return url;
}

/* 0x8106d978 */
int GoogleCollectionDao::FilterAndConvertEntries(paf::vector<NsxCatalogEntry> &entries,
						 paf::vector<CalendarCollection> *outCols)
{
	int64_t sortOrder = 0;

	for (paf::vector<NsxCatalogEntry>::iterator it = entries.begin();
	     it != entries.end(); ++it) {
		bool eligible = false;
		int ret = it->IsEligible(&eligible);

		if (ret != 0)
			return ret;
		if (eligible && outCols->size() < 100u) {
			paf::string fullUrl = UpgradeFeedUrlToFull(*it);
			CalendarCollection col(*it, sortOrder++);

			col.m_etag = fullUrl;
			outCols->push_back(col);
		}
	}
	return 0;
}

/* 0x8106dbbc */
int GoogleCollectionDao::ParseCatalogResponse(paf::File *file,
					      paf::vector<CalendarCollection> *outCols)
{
	paf::vector<NsxCatalogEntry> entries;
	NsxCatalogXmlParser parser;
	int ret = parser.Parse(file, entries);

	if (ret == 0 && !entries.empty())
		ret = FilterAndConvertEntries(entries, outCols);
	return ret;
}

/* 0x8106dc4c */
paf::string GoogleCollectionDao::BuildCatalogUrl()
{
	paf::string npEnv = CalendarSystemInfo::Instance()->m_npEnv;

	if (npEnv.empty())
		return paf::string();

	paf::string npCountry = CalendarSystemInfo::Instance()->m_npCountry;
	paf::string upperCountry;

	upperCountry.append(1u, (char)sce_paf_toupper(npCountry[0]));
	upperCountry.append(1u, (char)sce_paf_toupper(npCountry[1]));

	return kUrlSchemeHttps + kNsxSecHostPrefix + npEnv + kNsxCalendarListMid +
	       upperCountry + kNsxCalendarListSuffix + "?" + kCountryParamPrefix + npCountry;
}

/* 0x8106e2b4 */
int GoogleCollectionDao::FetchRecommendedCollections(paf::vector<CalendarCollection> *outCols)
{
	int ret = 0;
	paf::HttpFile::OpenArg openArg;

	openArg.method = kHttpMethodGet;
	paf::string url = BuildCatalogUrl();

	openArg.ParseUrl(url.c_str());

	paf::HttpFile httpFile;
	int openRet = httpFile.Open(&openArg);

	if (openRet != 0) {
		httpFile.Close();
		return openRet;
	}

	uint16_t respCode = 0;
	int codeRet = httpFile.GetResponseCode(respCode);

	if (respCode == 304)
		return kCalErrNotModified;
	if (codeRet == 0)
		ret = ParseCatalogResponse(&httpFile, outCols);
	httpFile.Close();
	return ret;
}

/* 0x8106e5d6 */
int GoogleCollectionDao::GetCollectionsByAccountId(const CalendarAccount * /*account*/,
						   paf::vector<CalendarCollection> *outCols)
{
	return FetchRecommendedCollections(outCols);
}

/* 0x8106e5e0 */
bool GoogleCollectionDao::HasCollectionChanged(const CalendarAccount * /*account*/,
					       const CalendarCollection * /*col*/,
					       const paf::string * /*localCtag*/)
{
	return true;
}

/* 0x8106e5e4 */
int GoogleCollectionDao::FetchRemoteCollections(
	const CalendarCollection *col,
	paf::common::SharedPtr<paf::HttpFile> *outFile)
{
	CalDavRequestContext reqCtx;

	reqCtx.m_url = col->m_href;
	CalDavClient client;

	return client.FetchIcsFeed(&reqCtx, outFile);
}

/* 0x8106e752 */
paf::string GoogleCollectionDao::GetApiKey(int32_t modelType, int32_t regionCode)
{
	paf::string apiKey("");

	switch (modelType) {
	case 0:
		switch (regionCode) {
		case 1:
			apiKey = kGoogleApiKeyVitaR1;
			break;
		case 2:
			apiKey = kGoogleApiKeyVitaR2;
			break;
		case 3:
			apiKey = kGoogleApiKeyVitaR3;
			break;
		case 4:
			apiKey = kGoogleApiKeyVitaR4;
			break;
		case 5:
			apiKey = kGoogleApiKeyVitaR5;
			break;
		case 6:
			apiKey = kGoogleApiKeyVitaR6;
			break;
		case 7:
			apiKey = kGoogleApiKeyVitaR7;
			break;
		case 8:
			apiKey = kGoogleApiKeyVitaR8;
			break;
		case 9:
			apiKey = kGoogleApiKeyVitaR9;
			break;
		case 10:
			apiKey = kGoogleApiKeyVitaR10;
			break;
		case 13:
			apiKey = kGoogleApiKeyVitaR13;
			break;
		default:
			apiKey = kGoogleApiKeyVitaDefault;
			break;
		}
		break;
	case 1:
		switch (regionCode) {
		case 1:
			apiKey = kGoogleApiKeyVitaTvR1;
			break;
		case 6:
			apiKey = kGoogleApiKeyVitaTvR6;
			break;
		case 7:
			apiKey = kGoogleApiKeyVitaTvR7;
			break;
		case 8:
			apiKey = kGoogleApiKeyVitaTvR8;
			break;
		case 13:
			apiKey = kGoogleApiKeyVitaTvR13;
			break;
		default:
			apiKey = kGoogleApiKeyVitaTvDefault;
			break;
		}
		break;
	default:
		break;
	}
	return apiKey;
}

/* 0x8106e8f2 */
paf::string GoogleCollectionDao::BuildEventsApiUrl(const paf::string &feedUrl)
{
	paf::string result("");
	paf::list<paf::string> tokens;

	paf::common::string_util::tokenize(tokens, feedUrl, 0, '/');
	paf::string feedsKey("feeds");
	paf::string calId("");
	bool nextIsCalId = false;

	for (paf::list<paf::string>::iterator it = tokens.begin(); it != tokens.end(); ++it) {
		if (nextIsCalId) {
			calId = *it;
			break;
		}
		if (sce_paf_strcmp(it->c_str(), feedsKey.c_str()) == 0)
			nextIsCalId = true;
	}
	if (!calId.empty())
		result = kGoogleCalendarApiBase + calId + kGoogleCalendarEventsPath;
	return result;
}

/* 0x8106eb58 */
int GoogleCollectionDao::FetchRemoteUpdates(const CalendarCollection *col,
					    paf::vector<GoogleCalendarEventItem> *outItems)
{
	GoogleCalendarQueryRequest req;
	paf::string apiUrl = BuildEventsApiUrl(col->m_etag);

	req.m_url = apiUrl;
	int32_t modelType = paf::system::Model::GetType();
	CalendarSystemInfo *sysInfo = CalendarSystemInfo::Instance();

	req.m_apiKey = GetApiKey(modelType, sysInfo->m_region);

	paf::string lastSync = col->m_lastSyncTime;
	paf::string updatedMin("");

	if (!lastSync.empty()) {
		paf::rtc::DateTime dt;

		dt.year = ParseCompactDateField(lastSync, 0, 4);
		dt.month = ParseCompactDateField(lastSync, 4, 2);
		dt.day = ParseCompactDateField(lastSync, 6, 2);
		dt.hour = ParseCompactDateField(lastSync, 8, 2);
		dt.minute = ParseCompactDateField(lastSync, 10, 2);
		dt.second = ParseCompactDateField(lastSync, 12, 2);
		dt.microsecond = 0;
		updatedMin = CalFormatRtcToRfc3339Utc(dt);
	}
	req.m_updatedMin = updatedMin;

	GoogleCalendarApiClient client;

	return client.FetchEvents(&req, outItems);
}
