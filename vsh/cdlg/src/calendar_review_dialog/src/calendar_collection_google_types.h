/*
 * Sony CalendarCore Wave 3A-3 Collection DAOs, Collection Cache, CalDAV
 * MultiStatus SAX Handler, Google Schedule/Collection DAOs, and Google
 * Calendar v3 API Client reconstructed from
 * vs0:sys/external/libcdlg_calendar_review.suprx
 * (0x8106a6e2..0x81072d90, 0x8107586c..0x81076c44, 0x810baffe..0x810bb7ac).
 */
#ifndef CALENDAR_REVIEW_CALENDAR_COLLECTION_GOOGLE_TYPES_H
#define CALENDAR_REVIEW_CALENDAR_COLLECTION_GOOGLE_TYPES_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <file/file.h>
#include <file/httpfile.h>
#include <thread/thread.h>
#include <bXCe/bxce_internal.h>

#include "calendar_core_types.h"
#include "calendar_db_types.h"
#include "calendar_nsx_types.h"
#include "calendar_schedule_dao.h"

/* ============================================================================
 * Google Calendar v3 Event Item & API Client Types
 * (0x8107586c..0x81076c44, 0x810f3dc4..0x810f4a38)
 * ============================================================================ */

struct GoogleCalendarEventItem {
	paf::string m_iCalUid;		/* +0x00 (12B) */
	paf::string m_recurrenceId;	/* +0x0C (12B) */
	paf::string m_status;		/* +0x18 (12B) */
	paf::string m_recurringEventId;	/* +0x24 (12B) */
	paf::string m_id;		/* +0x30 (12B) */
};
PAF_VECTOR_NOINLINE_PUSH_BACK(GoogleCalendarEventItem, paf::allocator<GoogleCalendarEventItem>)

class GoogleCalendarQueryRequest {
public:
	GoogleCalendarQueryRequest()
		: m_url()
		, m_updatedMin()
		, m_apiKey()
	{
	}
	virtual ~GoogleCalendarQueryRequest() {}

	paf::string m_url;		/* +0x04 (12B) */
	paf::string m_updatedMin;	/* +0x10 (12B) */
	paf::string m_apiKey;		/* +0x1C (12B) */
};

class GoogleCalendarJsonParser {
public:
	GoogleCalendarJsonParser();
	virtual ~GoogleCalendarJsonParser();

	int Parse(paf::common::SharedPtr<paf::HttpFile> httpFile,
		  paf::vector<GoogleCalendarEventItem> *outItems);
};

class GoogleCalendarApiClient {
public:
	GoogleCalendarApiClient();
	virtual ~GoogleCalendarApiClient() {}

	int FetchEvents(const GoogleCalendarQueryRequest *req,
			paf::vector<GoogleCalendarEventItem> *outItems);
};

/* ============================================================================
 * Collection DAO Base, Cache Manager, SQL Locator, Local & Google DAOs
 * (0x8106a6e2..0x810706a4, 0x810baffe..0x810bb7ac)
 * ============================================================================ */

class CollectionDaoBase : public ICollectionDao {
public:
	CollectionDaoBase();
	virtual ~CollectionDaoBase();

	virtual bool HasCollectionChanged(const CalendarAccount *account,
					  const CalendarCollection *col,
					  const paf::string *localCtag);
	virtual int FetchCalendarResources(const CalendarAccount *account,
					   const CalendarCollection *col,
					   const CalendarSyncParam *syncParam,
					   paf::vector<CalDavResourceRef> *outResources);
	virtual int SyncCollections(const CalendarAccount *account,
				    const CalendarCollection *col, void *param);
	virtual int InsertCollection(CalendarCollection *col);
	virtual int GetCollectionsByAccountId(const CalendarAccount *account,
					      paf::vector<CalendarCollection> *outCols);
	virtual int GetCollectionsByFilter(CalendarFilter *filter,
					   paf::vector<CalendarCollection> *outCols);
	virtual int UpdateCollection(uint16_t calendarId, const CalendarCollection *col,
				     int updateKind);
	virtual int DeleteCollection(uint16_t calendarId);
	virtual int GetAppState(CalendarAppState *outState);
	virtual int InsertAppState(const CalendarAppState *state);
	virtual int UpdateAppStateFlag(const CalendarAppState *state, int flagIndex);
	virtual int GetAppAuthInfo(CalendarAppAuthInfo *outInfo);
	virtual int InsertAppAuthInfo(const CalendarAppAuthInfo *info);
	virtual int UpdateAppAuthInfo(const CalendarAppAuthInfo *info);
	virtual int FetchRemoteCollections(const CalendarCollection *col,
					   paf::common::SharedPtr<paf::HttpFile> *outFile);
	virtual int FetchRemoteUpdates(const CalendarCollection *col,
				       paf::vector<GoogleCalendarEventItem> *outItems);
};

class CalendarCollectionCacheManager {
public:
	CalendarCollectionCacheManager();
	virtual ~CalendarCollectionCacheManager();

	paf::vector<CalendarCollection> CopyAll();
	bool FindById(uint16_t calendarId, CalendarCollection *outCol);
	void Add(const CalendarCollection &col);
	bool Update(const CalendarCollection &col);
	bool RemoveById(uint16_t calendarId);
	void Clear();
	void Sort();

	paf::vector<CalendarCollection> m_collections;	/* +0x04 (16B) */
	paf::thread::Mutex m_mutex;			/* +0x18 (32B, 8-byte aligned) */
};

class CollectionDaoSqlLocator {
public:
	CollectionDaoSqlLocator() : m_dao(NULL) {}
	virtual ~CollectionDaoSqlLocator();

	static CollectionDaoSqlLocator *Instance();
	static bool DestroyInstance();

	ICalendarCollectionDao *GetDao();

	ICalendarCollectionDao *m_dao;			/* +0x04 (4B) */

private:
	static CollectionDaoSqlLocator *s_instance;
};

class LocalCollectionDao : public CollectionDaoBase {
public:
	LocalCollectionDao();
	virtual ~LocalCollectionDao();

	virtual bool HasCollectionChanged(const CalendarAccount *account,
					  const CalendarCollection *col,
					  const paf::string *localCtag);
	virtual int SyncCollections(const CalendarAccount *account,
				    const CalendarCollection *col, void *param);
	virtual int InsertCollection(CalendarCollection *col);
	virtual int GetCollectionsByAccountId(const CalendarAccount *account,
					      paf::vector<CalendarCollection> *outCols);
	virtual int GetCollectionsByFilter(CalendarFilter *filter,
					   paf::vector<CalendarCollection> *outCols);
	virtual int UpdateCollection(uint16_t calendarId, const CalendarCollection *col,
				     int updateKind);
	virtual int DeleteCollection(uint16_t calendarId);
	virtual int GetAppState(CalendarAppState *outState);
	virtual int InsertAppState(const CalendarAppState *state);
	virtual int UpdateAppStateFlag(const CalendarAppState *state, int flagIndex);
	virtual int GetAppAuthInfo(CalendarAppAuthInfo *outInfo);
	virtual int InsertAppAuthInfo(const CalendarAppAuthInfo *info);
	virtual int UpdateAppAuthInfo(const CalendarAppAuthInfo *info);

	ICalendarCollectionDao *m_sqlDao;		/* +0x04 (4B) */
};

class GoogleCollectionDao : public CollectionDaoBase {
public:
	GoogleCollectionDao();
	virtual ~GoogleCollectionDao();

	virtual bool HasCollectionChanged(const CalendarAccount *account,
					  const CalendarCollection *col,
					  const paf::string *localCtag);
	virtual int GetCollectionsByAccountId(const CalendarAccount *account,
					      paf::vector<CalendarCollection> *outCols);
	virtual int FetchRemoteCollections(const CalendarCollection *col,
					   paf::common::SharedPtr<paf::HttpFile> *outFile);
	virtual int FetchRemoteUpdates(const CalendarCollection *col,
				       paf::vector<GoogleCalendarEventItem> *outItems);

private:
	paf::string UpgradeFeedUrlToFull(const NsxCatalogEntry &entry);
	int FilterAndConvertEntries(paf::vector<NsxCatalogEntry> &entries,
				    paf::vector<CalendarCollection> *outCols);
	int ParseCatalogResponse(paf::File *file, paf::vector<CalendarCollection> *outCols);
	paf::string BuildCatalogUrl();
	int FetchRecommendedCollections(paf::vector<CalendarCollection> *outCols);
	paf::string GetApiKey(int32_t modelType, int32_t regionCode);
	paf::string BuildEventsApiUrl(const paf::string &feedUrl);
};

/* ============================================================================
 * CalDAV MultiStatus SAX Handler (0x810706a4..0x81072228)
 * ============================================================================ */

struct CalDavCollectionInfo {
	CalDavCollectionInfo()
		: displayName("")
		, color("")
		, href("")
		, description("")
		, ctag("")
	{
	}

	paf::string displayName;	/* +0x00 (12B) */
	paf::string color;		/* +0x0C (12B) */
	paf::string href;		/* +0x18 (12B) */
	paf::string description;	/* +0x24 (12B) */
	paf::string ctag;		/* +0x30 (12B) */
};
PAF_VECTOR_NOINLINE_PUSH_BACK(CalDavCollectionInfo, paf::allocator<CalDavCollectionInfo>)

inline CalendarCollection::CalendarCollection(const CalDavCollectionInfo &info)
	: m_calendarId(0)
	, m_displayName(info.displayName)
	, m_visible(true)
	, m_readOnly(true)
	, m_color(0.0f, 0.0f, 0.0f, 0.0f)
	, m_colorId(0)
	, m_ctag("")
	, m_href(info.href)
	, m_etag("")
	, m_syncVersion(0)
	, m_accountName(info.description)
	, m_createdDate("")
	, m_modifiedDate("")
	, m_description("")
	, m_accountId(0)
	, m_isDefault(true)
	, m_lastSyncTime("")
	, m_lastModifiedTime()
	, m_providerType(0)
	, m_syncToken("")
	, m_colorHex("")
{
	if (!info.color.empty()) {
		SetColorId(-1);
		SetColorHex(info.color);
	}
}

/* ============================================================================
 * Wave 3B-1 CalDAV Collection DAO, Request Builder, and Response Parser
 * (0x810489d0..0x81052e38)
 * ============================================================================ */

class CalDavCollectionDao : public CollectionDaoBase {
public:
	CalDavCollectionDao();
	virtual ~CalDavCollectionDao();

	virtual bool HasCollectionChanged(const CalendarAccount *account,
					  const CalendarCollection *col,
					  const paf::string *localCtag);
	virtual int FetchCalendarResources(const CalendarAccount *account,
					   const CalendarCollection *col,
					   const CalendarSyncParam *syncParam,
					   paf::vector<CalDavResourceRef> *outResources);
	virtual int SyncCollections(const CalendarAccount *account,
				    const CalendarCollection *col, void *param);
	virtual int GetCollectionsByAccountId(const CalendarAccount *account,
					      paf::vector<CalendarCollection> *outCols);

	bool FetchMultiGetEvents(
		const CalendarAccount *account, const CalendarCollection *col,
		const paf::string *minEtag, const CalendarSyncParam *syncParam,
		paf::vector<CalDavResourceRef> *refs,
		paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *outEvents);
	CalDavTimeRangeFilter BuildTimeRangeFilter(const CalendarSyncParam *syncParam);
	const paf::string &GetCtag() const { return m_ctag; }

	paf::string m_ctag;				/* +0x04 (12B) */
	paf::vector<CalDavResourceRef> m_resources;	/* +0x10 (16B) */
	CalDavClient m_client;				/* +0x20 (4B) */
};

class CalDavRequestBuilder {
public:
	void SetAuthHeader(const CalDavRequestContext *ctx, paf::HttpFile::OpenArg *arg);
	void SetUserAgentHeader(paf::HttpFile::OpenArg *arg);
	void SetupCommonHeaders(const paf::string &contentType,
				const CalDavRequestContext *ctx,
				paf::HttpFile::OpenArg *arg);
	void AddDepthHeader(paf::HttpFile::OpenArg *arg, int depth);
	int BuildPropFindCtag(const CalDavRequestContext *ctx, paf::HttpFile::OpenArg *arg);
	int BuildCalendarQuery(const CalDavRequestContext *ctx,
			       const CalDavTimeRangeFilter *filter,
			       paf::HttpFile::OpenArg *arg);
	int BuildMultiGet(const CalDavRequestContext *ctx, paf::HttpFile::OpenArg *arg,
			  paf::string *outBody,
			  paf::vector<CalDavResourceRef> *refs);
	int BuildPutSchedule(
		const CalDavRequestContext *ctx, paf::HttpFile::OpenArg *arg,
		paf::string *outBody,
		paf::vector<CalendarSchedule, CalHeapAllocator<CalendarSchedule> > *schedules,
		bool isCreate, const paf::string *existingIcs);
	int BuildDeleteSchedule(const CalDavRequestContext *ctx,
				paf::HttpFile::OpenArg *arg,
				const CalendarSchedule *schedule);
	int BuildHeadAuth(const CalDavRequestContext *ctx, paf::HttpFile::OpenArg *arg);
	int BuildPropFindCollections(const CalDavRequestContext *ctx,
				     paf::HttpFile::OpenArg *arg);
	int BuildGetIcsFeed(const CalDavRequestContext *ctx, paf::HttpFile::OpenArg *arg);
};

class CalDavResponseParser {
public:
	CalDavResponseParser();
	virtual ~CalDavResponseParser();

	bool ParseEvents(paf::HttpFile *file,
			 paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *outEvents);
	bool ParseSingleIcs(paf::HttpFile *file, paf::string *outIcs);
	bool ParseResourceList(paf::HttpFile *file,
			       paf::vector<CalDavResourceRef> *outRefs);
	bool ParseCtag(paf::HttpFile *file, paf::string *outCtag);
	void FilterCollections(paf::vector<CalDavCollectionInfo> &rawCols,
			       const paf::string &encodedUser,
			       paf::vector<CalDavCollectionInfo> *outCols);
	bool ParseCollections(paf::HttpFile *file, const paf::string &encodedUser,
			      paf::vector<CalDavCollectionInfo> *outCols);

	bXCe::Sax::Parser *m_saxParser;		/* +0x04 (4B) */
	CalendarIcsParser *m_icsParser;		/* +0x08 (4B) */
};

class CalDavMultiStatusSaxHandler : public bXCe::Sax::DocumentHandler {
public:
	CalDavMultiStatusSaxHandler(const paf::vector<const char *> &targetPaths,
				    void *paramA, void *paramB, void *paramC,
				    int32_t paramD, int32_t parseMode);
	virtual ~CalDavMultiStatusSaxHandler();

	virtual int startDocument(void *userData);
	virtual int startElement(void *userData, const char *name, int length,
				 const bXCe::AttributeList *attrList);
	virtual int characters(void *userData, const char *ch, int length);
	virtual int endElement(void *userData, const char *name, int length);
	virtual int endDocument(void *userData);
	virtual int skippedText(void *userData, int tokenType, const char *text, int length);
	virtual int entityData(void *userData, int entityType, const char *name, int length);
	virtual void fatalError(void *userData, int errCode);
	virtual int charactersWithOffset(void *userData, const char *ch, int length, int offset);

	int32_t IdentifyTagField(const paf::string &tagName);
	paf::string StripXmlNamespace(const paf::string &rawName);
	bool ParseCurrentIcsData();
	bool CommitFieldText();

	int32_t m_mode;								/* +0x04 (4B) */
	paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > m_events;/* +0x08 (16B) */
	paf::vector<CalDavResourceRef> m_resources;				/* +0x18 (16B) */
	paf::vector<CalDavCollectionInfo> m_collections;			/* +0x28 (16B) */
	paf::string m_ctag;							/* +0x38 (12B) */
	CalDavResourceRef m_curResource;					/* +0x44 (36B) */
	CalDavCollectionInfo m_curCollection;					/* +0x68 (60B) */
	paf::string m_curCalendarData;						/* +0xA4 (12B) */
	paf::string m_curText;							/* +0xB0 (12B) */
	CalendarIcsParser *m_icsParser;						/* +0xBC (4B) */
	paf::vector<const char *> m_targetPaths;				/* +0xC0 (16B) */
	paf::string m_curPath;							/* +0xD0 (12B) */
	int32_t m_curField;							/* +0xDC (4B) */
	int32_t m_overflowFlag;							/* +0xE0 (4B) */
};

/* ============================================================================
 * Google Schedule DAO (0x81072228..0x81072d90)
 * ============================================================================ */

class GoogleScheduleDao : public ScheduleDaoBase {
public:
	explicit GoogleScheduleDao(const ScheduleSyncState &state);
	virtual ~GoogleScheduleDao();

	virtual int InsertSchedule(const CalendarAccount *account,
				   const paf::string *collectionHref,
				   CalendarSchedule *schedule, void *outParam);
	virtual int UpdateSchedule(const CalendarAccount *account,
				   const paf::string *collectionHref,
				   CalendarScheduleVec *schedules, void *outParam);
	virtual int DeleteSchedule(const CalendarAccount *account,
				   const paf::string *collectionHref,
				   const CalendarSchedule *schedule);
	virtual int DeleteByCalendarId(uint16_t calendarId);
	virtual int DeleteByUidList(uint16_t calendarId, void *uidList, void *param);
};

/* Layout verification checks against Sony's 3.650.011-CEX binary */
typedef char GoogleCalendarEventItemSizeCheck[sizeof(GoogleCalendarEventItem) == 60 ? 1 : -1];
typedef char GoogleCalendarQueryReqSizeCheck[sizeof(GoogleCalendarQueryRequest) == 40 ? 1 : -1];
typedef char GoogleCalendarJsonParserSizeCheck[sizeof(GoogleCalendarJsonParser) == 4 ? 1 : -1];
typedef char GoogleCalendarApiClientSizeCheck[sizeof(GoogleCalendarApiClient) == 4 ? 1 : -1];
typedef char CollectionDaoBaseSizeCheck[sizeof(CollectionDaoBase) == 4 ? 1 : -1];
typedef char CalCollectionCacheMgrSizeCheck[sizeof(CalendarCollectionCacheManager) == 56 ? 1 : -1];
typedef char CollectionDaoSqlLocatorSizeCheck[sizeof(CollectionDaoSqlLocator) == 8 ? 1 : -1];
typedef char LocalCollectionDaoSizeCheck[sizeof(LocalCollectionDao) == 8 ? 1 : -1];
typedef char GoogleCollectionDaoSizeCheck[sizeof(GoogleCollectionDao) == 4 ? 1 : -1];
typedef char CalDavCollectionInfoSizeCheck[sizeof(CalDavCollectionInfo) == 60 ? 1 : -1];
typedef char CalDavMultiStatusSaxSizeCheck[sizeof(CalDavMultiStatusSaxHandler) == 228 ? 1 : -1];
typedef char GoogleScheduleDaoSizeCheck[sizeof(GoogleScheduleDao) == 76 ? 1 : -1];
typedef char CalDavTimeRangeFilterSizeCheck[sizeof(CalDavTimeRangeFilter) == 40 ? 1 : -1];
typedef char CalDavClientSizeCheck[sizeof(CalDavClient) == 4 ? 1 : -1];
typedef char CalDavCollectionDaoSizeCheck[sizeof(CalDavCollectionDao) == 36 ? 1 : -1];
typedef char CalDavResponseParserSizeCheck[sizeof(CalDavResponseParser) == 12 ? 1 : -1];

#endif /* CALENDAR_REVIEW_CALENDAR_COLLECTION_GOOGLE_TYPES_H */
