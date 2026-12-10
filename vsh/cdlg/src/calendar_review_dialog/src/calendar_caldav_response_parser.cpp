/*
 * Sony CalendarCore CalDavResponseParser (0x81050ef0..0x81052e38).
 */
#include <std/string.h>
#include <http/http.h>

#include "calendar_collection_google_types.h"
#include "cal_tz_const.h"
#include "cal_ical_const.h"
#include "cal_ical_limits.h"

namespace {

static const paf::string kCalDavBasePath("/calendar/dav/");
static const paf::string kCalDavEventsSuffix("/events/");
static const paf::string kCalDavUserSuffix("/user");

} /* namespace */

/* 0x81050ef0 */
CalDavResponseParser::CalDavResponseParser()
	: m_saxParser(NULL)
	, m_icsParser(NULL)
{
	m_icsParser = new CalendarIcsParser(NULL);
}

/* 0x81050f20 / 0x81050f50 */
CalDavResponseParser::~CalDavResponseParser()
{
	if (m_icsParser != NULL) {
		delete m_icsParser;
		m_icsParser = NULL;
	}
	if (m_saxParser != NULL) {
		delete m_saxParser;
		m_saxParser = NULL;
	}
}

/* 0x81050f84 */
bool CalDavResponseParser::ParseEvents(
	paf::HttpFile *file,
	paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *outEvents)
{
	bool ok = true;
	bool result = false;

	if (m_saxParser == NULL)
		m_saxParser = new bXCe::Sax::Parser();
	if (m_saxParser != NULL) {
		if (m_saxParser->initialize(NULL) == 0)
			m_saxParser->setResolveEntity(true);
	}

	paf::vector<const char *> targetPaths;
	targetPaths.push_back("/multistatus/response/href/");
	targetPaths.push_back("/multistatus/response/propstat/prop/getetag/");
	targetPaths.push_back("/multistatus/response/propstat/prop/calendar-data/");

	int saxContext = 0;
	CalDavMultiStatusSaxHandler handler(targetPaths, NULL, NULL, &saxContext, 0, 0);

	m_saxParser->setDocumentHandler(&handler);

	char readBuf[4097];
	bool isFinal = false;

	do {
		sce_paf_memset(readBuf, 0, sizeof(readBuf));
		int bytesRead = file->Read(readBuf, 4096);
		if (bytesRead < 0)
			break;
		isFinal = (bytesRead < 4096);
		m_saxParser->parse(readBuf, bytesRead, isFinal);
	} while (!isFinal);

	*outEvents = handler.m_events;
	if (handler.m_overflowFlag != 0)
		ok = false;
	if (ok)
		result = true;
	return result;
}

/* 0x81051252 */
bool CalDavResponseParser::ParseSingleIcs(paf::HttpFile *file, paf::string *outIcs)
{
	bool ok = true;

	if (m_saxParser == NULL)
		m_saxParser = new bXCe::Sax::Parser();
	if (m_saxParser != NULL) {
		if (m_saxParser->initialize(NULL) == 0)
			m_saxParser->setResolveEntity(true);
	}

	paf::vector<const char *> targetPaths;
	targetPaths.push_back("/multistatus/response/href/");
	targetPaths.push_back("/multistatus/response/propstat/prop/getetag/");
	targetPaths.push_back("/multistatus/response/propstat/prop/calendar-data/");

	int saxContext = 0;
	CalDavMultiStatusSaxHandler handler(targetPaths, NULL, NULL, &saxContext, 0, 1);

	m_saxParser->setDocumentHandler(&handler);

	char readBuf[4097];
	bool isFinal = false;

	do {
		sce_paf_memset(readBuf, 0, sizeof(readBuf));
		int bytesRead = file->Read(readBuf, 4096);
		if (bytesRead < 0)
			break;
		isFinal = (bytesRead < 4096);
		m_saxParser->parse(readBuf, bytesRead, isFinal);
	} while (!isFinal);

	*outIcs = handler.m_curCalendarData;
	handler.m_curCalendarData.clear();
	if (handler.m_overflowFlag != 0)
		ok = false;
	return ok;
}

/* 0x81051498 */
bool CalDavResponseParser::ParseResourceList(paf::HttpFile *file,
					     paf::vector<CalDavResourceRef> *outRefs)
{
	bool ok = true;

	if (m_saxParser == NULL)
		m_saxParser = new bXCe::Sax::Parser();
	if (m_saxParser != NULL) {
		if (m_saxParser->initialize(NULL) == 0)
			m_saxParser->setResolveEntity(true);
	}

	paf::vector<const char *> targetPaths;
	targetPaths.push_back("/multistatus/response/href/");
	targetPaths.push_back("/multistatus/response/propstat/prop/getetag/");

	int saxContext = 0;
	CalDavMultiStatusSaxHandler handler(targetPaths, NULL, NULL, &saxContext, 0, 0);

	m_saxParser->setDocumentHandler(&handler);

	char readBuf[4097];
	bool isFinal = false;

	do {
		sce_paf_memset(readBuf, 0, sizeof(readBuf));
		int bytesRead = file->Read(readBuf, 4096);
		if (bytesRead < 0)
			break;
		isFinal = (bytesRead < 4096);
		m_saxParser->parse(readBuf, bytesRead, isFinal);
	} while (!isFinal);

	*outRefs = handler.m_resources;
	if (handler.m_overflowFlag != 0)
		ok = false;
	return ok;
}

/* 0x8105169e */
bool CalDavResponseParser::ParseCtag(paf::HttpFile *file, paf::string *outCtag)
{
	bool ok = true;

	if (m_saxParser == NULL)
		m_saxParser = new bXCe::Sax::Parser();
	if (m_saxParser != NULL) {
		if (m_saxParser->initialize(NULL) == 0)
			m_saxParser->setResolveEntity(true);
	}

	paf::vector<const char *> targetPaths;
	targetPaths.push_back("/multistatus/response/propstat/prop/getctag/");

	int saxContext = 0;
	CalDavMultiStatusSaxHandler handler(targetPaths, NULL, NULL, &saxContext, 0, 0);

	m_saxParser->setDocumentHandler(&handler);

	char readBuf[4097];
	bool isFinal = false;

	do {
		sce_paf_memset(readBuf, 0, sizeof(readBuf));
		int bytesRead = file->Read(readBuf, 4096);
		if (bytesRead < 0)
			break;
		isFinal = (bytesRead < 4096);
		m_saxParser->parse(readBuf, bytesRead, isFinal);
	} while (!isFinal);

	*outCtag = handler.m_ctag;
	if (handler.m_overflowFlag != 0)
		ok = false;
	return ok;
}

/* 0x81051818 */
void CalDavResponseParser::FilterCollections(
	paf::vector<CalDavCollectionInfo> &rawCols,
	const paf::string &encodedUser,
	paf::vector<CalDavCollectionInfo> *outCols)
{
	paf::string eventsPath = kCalDavBasePath + encodedUser + kCalDavEventsSuffix;
	paf::string userPath = kCalDavBasePath + encodedUser + kCalDavUserSuffix;
	CalDavCollectionInfo unusedDefault;

	for (paf::vector<CalDavCollectionInfo>::iterator it = rawCols.begin();
	     it != rawCols.end(); ++it) {
		if (sce_paf_strcmp(it->href.c_str(), userPath.c_str()) != 0) {
			CalDavCollectionInfo item;
			paf::string decodedHref = paf::http::url::Decode(it->href.c_str());

			item.href = decodedHref;
			item.color = it->color;
			item.displayName = it->displayName;
			if (sce_paf_strcmp(it->description.c_str(), paf::string().c_str()) != 0)
				item.description = it->description;
			outCols->push_back(item);
		}
	}
}

/* 0x81051cde */
bool CalDavResponseParser::ParseCollections(
	paf::HttpFile *file, const paf::string &encodedUser,
	paf::vector<CalDavCollectionInfo> *outCols)
{
	bool ok = true;

	if (m_saxParser == NULL)
		m_saxParser = new bXCe::Sax::Parser();
	if (m_saxParser != NULL) {
		if (m_saxParser->initialize(NULL) == 0)
			m_saxParser->setResolveEntity(true);
	}

	paf::vector<const char *> targetPaths;
	targetPaths.push_back("/multistatus/response/propstat/prop/displayname/");
	targetPaths.push_back("/multistatus/response/propstat/prop/calendar-color/");
	targetPaths.push_back("/multistatus/response/href/");
	targetPaths.push_back("/multistatus/response/propstat/prop/getctag/");
	targetPaths.push_back("/multistatus/response/propstat/prop/calendar-description/");

	int saxContext = 0;
	CalDavMultiStatusSaxHandler handler(targetPaths, NULL, NULL, &saxContext, 0, 0);

	m_saxParser->setDocumentHandler(&handler);

	char readBuf[4097];
	bool isFinal = false;

	do {
		sce_paf_memset(readBuf, 0, sizeof(readBuf));
		int bytesRead = file->Read(readBuf, 4096);
		if (bytesRead < 0)
			break;
		isFinal = (bytesRead < 4096);
		m_saxParser->parse(readBuf, bytesRead, isFinal);
	} while (!isFinal);

	paf::vector<CalDavCollectionInfo> rawCols;
	rawCols = handler.m_collections;
	FilterCollections(rawCols, encodedUser, outCols);
	if (handler.m_overflowFlag != 0)
		ok = false;
	return ok;
}
