/*
 * Sony CalendarCore Wave 4B Schedule DAO hierarchy, DAO Factory, DateCalc,
 * and ScheduleRowMapper definitions reconstructed from
 * vs0:sys/external/libcdlg_calendar_review.suprx
 * (0x810561f0..0x81059d04, 0x81077d50..0x810b3d86, 0x810bc344..0x810bfd04).
 */
#ifndef CALENDAR_REVIEW_CALENDAR_SCHEDULE_DAO_H
#define CALENDAR_REVIEW_CALENDAR_SCHEDULE_DAO_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <std/map>
#include <common/shared_ptr.h>
#include <datetime/datetime.h>
#include <file/httpfile.h>
#include <rtc/rtc.h>
#include <thread/thread.h>

#include "calendar_core_types.h"
#include "calendar_db_types.h"

/* ============================================================================
 * Forward declarations for Wave 3A/3B DAO and CalDAV client classes
 * ============================================================================ */

struct GoogleCalendarEventItem;
struct CalDavCollectionInfo;
struct CalDavResourceRef;

class ICollectionDao {
public:
	virtual ~ICollectionDao() {}
	virtual bool HasCollectionChanged(const CalendarAccount *account,
					  const CalendarCollection *col,
					  const paf::string *localCtag) = 0;
	virtual int FetchCalendarResources(const CalendarAccount *account,
					   const CalendarCollection *col,
					   const CalendarSyncParam *syncParam,
					   paf::vector<CalDavResourceRef> *outResources) = 0;
	virtual int SyncCollections(const CalendarAccount *account,
				    const CalendarCollection *col, void *param) = 0;
	virtual int InsertCollection(CalendarCollection *col) = 0;
	virtual int GetCollectionsByAccountId(const CalendarAccount *account,
					      paf::vector<CalendarCollection> *outCols) = 0;
	virtual int GetCollectionsByFilter(CalendarFilter *filter,
					   paf::vector<CalendarCollection> *outCols) = 0;
	virtual int UpdateCollection(uint16_t calendarId, const CalendarCollection *col,
				     int updateKind) = 0;
	virtual int DeleteCollection(uint16_t calendarId) = 0;
	virtual int GetAppState(CalendarAppState *outState) = 0;
	virtual int InsertAppState(const CalendarAppState *state) = 0;
	virtual int UpdateAppStateFlag(const CalendarAppState *state, int flagIndex) = 0;
	virtual int GetAppAuthInfo(CalendarAppAuthInfo *outInfo) = 0;
	virtual int InsertAppAuthInfo(const CalendarAppAuthInfo *info) = 0;
	virtual int UpdateAppAuthInfo(const CalendarAppAuthInfo *info) = 0;
	virtual int FetchRemoteCollections(const CalendarCollection *col,
					   paf::common::SharedPtr<paf::HttpFile> *outFile) = 0;
	virtual int FetchRemoteUpdates(const CalendarCollection *col,
				       paf::vector<GoogleCalendarEventItem> *outItems) = 0;
};

class CalDavRequestContext {
public:
	CalDavRequestContext()
		: m_auth()
		, m_url()
		, m_user()
		, m_etag()
	{
	}
	virtual ~CalDavRequestContext()
	{
		m_auth.reset();
	}

	paf::common::SharedPtr<ICalendarAuth> m_auth;	/* +0x04 (8B) */
	paf::string m_url;				/* +0x0C (12B) */
	paf::string m_user;				/* +0x18 (12B) */
	paf::string m_etag;				/* +0x24 (12B) */
};

/* URL and CalDAV request context helpers (calendar_url_sync_helper.cpp) */
void CalUrlEncodeAtSign(paf::string &url);
CalDavRequestContext CalBuildCalDavRequestContext(const CalendarAccount *account,
						  const paf::string &pathPart1,
						  const paf::string &pathPart2);
paf::string CalExtractUrlOrigin(const paf::string &url);
CalDavRequestContext CalBuildCalDavRequestContextWithOrigin(const CalendarAccount *account,
							    const paf::string &pathPart1,
							    const paf::string &pathPart2);

struct CalDavResourceRef {
	CalDavResourceRef()
	{
		Clear();
	}
	void Clear()
	{
		etag.clear();
		href.clear();
	}

	paf::string etag;		/* +0x00 (12B) */
	paf::string href;		/* +0x0C (12B) */
	paf::string content;		/* +0x18 (12B) */
};

class CalDavTimeRangeFilter {
public:
	explicit CalDavTimeRangeFilter(int32_t type = 0)
		: m_type(type)
	{
	}
	virtual ~CalDavTimeRangeFilter() {}

	void SetType(int32_t type) { m_type = type; }
	void SetStartDate(const paf::rtc::DateTime &dt) { m_startDate = dt; }
	void SetEndDate(const paf::rtc::DateTime &dt) { m_endDate = dt; }

	int32_t m_type;				/* +0x04 (4B) */
	paf::rtc::DateTime m_startDate;		/* +0x08 (16B) */
	paf::rtc::DateTime m_endDate;		/* +0x18 (16B) */
};

class CalDavClient {
public:
	CalDavClient();
	virtual ~CalDavClient() {}

	void Reset();
	int FetchCtag(const CalDavRequestContext *ctx, paf::string *outCtag);
	int FetchCalendarQuery(const CalDavRequestContext *ctx,
			       const CalDavTimeRangeFilter *filter,
			       paf::vector<CalDavResourceRef> *outRefs);
	int FetchMultiGet(const CalDavRequestContext *ctx,
			  paf::vector<CalDavResourceRef> *refs,
			  const paf::string *minEtag,
			  paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *outEvents);
	int FetchEvent(const CalDavRequestContext *ctx, const CalDavResourceRef *ref,
		       paf::string *outIcs);
	int PutSchedules(const CalDavRequestContext *ctx,
			 paf::vector<CalendarSchedule, CalHeapAllocator<CalendarSchedule> > *schedules,
			 bool isCreate, const paf::string *existingIcs);
	int DeleteSchedule(const CalDavRequestContext *ctx,
			   const CalendarSchedule *schedule);
	int CheckAuth(const CalDavRequestContext *ctx);
	int FetchCollections(const CalDavRequestContext *ctx,
			     const paf::string *encodedUser,
			     paf::vector<CalDavCollectionInfo> *outCols);
	int FetchIcsFeed(const CalDavRequestContext *ctx,
			 paf::common::SharedPtr<paf::HttpFile> *outFile);
};

class IScheduleDao;
class ScheduleSyncState;

/* ============================================================================
 * CalendarDateCalc (144 bytes, vtable 0x8112B3E8)
 * ============================================================================ */

class CalendarDateCalc {
public:
	CalendarDateCalc();
	virtual ~CalendarDateCalc();

	void AddDays(const CalendarDateCalcItem &src, int days, CalendarDateCalcItem &out);
	void AdjustDateTime(paf::rtc::DateTime &dt);
	void CalcSyncDateRange(paf::rtc::Tick baseTick, paf::rtc::Tick *outStart,
			       paf::rtc::Tick *outEnd);
	void SetRange(const CalendarDateCalcItem &start, const CalendarDateCalcItem &end);

	CalendarDateCalcItem GetStartDate() const { return m_startDate; }
	CalendarDateCalcItem GetEndDate() const { return m_endDate; }

	CalendarDateCalcItem m_startDate;	/* +0x04 (28B) */
	CalendarDateCalcItem m_endDate;		/* +0x20 (28B) */
	CalendarDateCalcItem m_minDate;		/* +0x3C (28B): week-aligned start */
	CalendarDateCalcItem m_maxDate;		/* +0x58 (28B): week-aligned end */
	paf::rtc::Tick m_weekStartTick;		/* +0x78 (8B): tick of week-aligned start */
	paf::rtc::Tick m_startTick;		/* +0x80 (8B): tick of m_startDate */
	int32_t m_firstDayOfWeek;		/* +0x88 (4B): first day of week (0..6) */
};

class ICalendarStorage;
class ICalendarStorageImpl;

class CalendarUtilityFactory {
public:
	CalendarUtilityFactory()
		: m_dateCalc(NULL)
		, m_storageProxy(NULL)
		, m_storageImpl(NULL)
	{
	}
	virtual ~CalendarUtilityFactory();

	static CalendarUtilityFactory *Instance();
	static int DestroyInstance();
	CalendarDateCalc *GetDateCalc();
	ICalendarStorage *GetStorageProxy();
	ICalendarStorageImpl *GetStorageImpl();

	CalendarDateCalc *m_dateCalc;		/* +0x04 (4B) */
	ICalendarStorage *m_storageProxy;	/* +0x08 (4B) */
	ICalendarStorageImpl *m_storageImpl;	/* +0x0C (4B) */

private:
	static CalendarUtilityFactory *s_instance;
};

/* ============================================================================
 * ScheduleSyncState (72 bytes, vtable 0x8112B408)
 * ============================================================================ */

class ScheduleSyncState {
public:
	ScheduleSyncState();
	virtual ~ScheduleSyncState();

	void SetProviderType(int32_t providerType) { m_providerType = providerType; }

	int32_t m_providerType;		/* +0x04 (4B) */
	paf::string m_accountName;	/* +0x08 (12B) */
	paf::string m_serverUrl;	/* +0x14 (12B) */
	paf::string m_collectionHref;	/* +0x20 (12B) */
	paf::string m_syncToken;	/* +0x2C (12B) */
	paf::string m_ctag;		/* +0x38 (12B) */
	int32_t m_status;		/* +0x44 (4B) */
};

/* ============================================================================
 * IScheduleDao (32 slots, vtable 0x8112BFF4) & ScheduleDaoBase (76B, 0x8112C07C)
 * ============================================================================ */

typedef paf::vector<CalendarSchedule, CalHeapAllocator<CalendarSchedule> > CalendarScheduleVec;
typedef paf::pair<paf::string, paf::string> CalendarStringPair;
typedef paf::pair<paf::datetime::DateTime, paf::string> CalendarDateStringPair;
struct CalendarFriendLink {
	int64_t linkId;
	int64_t friendId;
};
struct CalendarFriendName {
	paf::string onlineId;
};
PAF_VECTOR_NOINLINE_PUSH_BACK(CalendarStringPair, paf::allocator<CalendarStringPair>)
PAF_VECTOR_NOINLINE_PUSH_BACK(CalendarDateStringPair, paf::allocator<CalendarDateStringPair>)
PAF_VECTOR_NOINLINE_RESERVE_TYPE(CalendarFriendName, paf::allocator<CalendarFriendName>)
PAF_VECTOR_NOINLINE_PUSH_BACK(CalendarFriendName, paf::allocator<CalendarFriendName>)
PAF_VECTOR_INLINE_DTOR(CalendarFriendName)

class IScheduleDao {
public:
	virtual ~IScheduleDao() {}

	/* Slot 2 (+0x08) */
	virtual ScheduleSyncState GetSyncState() const = 0;
	/* Slot 3 (+0x0C) */
	virtual int PrepareQuery(CalendarScheduleQuery *query, void *outResult) = 0;
	/* Slot 4 (+0x10) */
	virtual int QueryByDate(const CalendarDateCalcItem *dateItem,
				CalendarScheduleVec *outSchedules,
				CalendarScheduleQuery *query) = 0;
	/* Slot 5 (+0x14) */
	virtual int QueryByFilter(void *param) = 0;
	/* Slot 6 (+0x18) */
	virtual bool QueryHasSchedule(void *param) = 0;
	/* Slot 7 (+0x1C) */
	virtual int QueryRecurringCount() = 0;
	/* Slot 8 (+0x20) */
	virtual int QueryCount(void *param) = 0;
	/* Slot 9 (+0x24) */
	virtual int QueryTotalCount(bool flag) = 0;
	/* Slot 10 (+0x28) */
	virtual int SyncSchedules(uint16_t calendarId, void *outResult) = 0;
	/* Slot 11 (+0x2C) */
	virtual int InsertSchedule(const CalendarAccount *account,
				   const paf::string *collectionHref,
				   CalendarSchedule *schedule, void *outParam) = 0;
	/* Slot 12 (+0x30) */
	virtual int UpdateSchedule(const CalendarAccount *account,
				   const paf::string *collectionHref,
				   CalendarScheduleVec *schedules, void *outParam) = 0;
	/* Slot 13 (+0x34) */
	virtual int DeleteSchedule(const CalendarAccount *account,
				   const paf::string *collectionHref,
				   const CalendarSchedule *schedule) = 0;
	/* Slot 14 (+0x38) */
	virtual int DeleteByCalendarId(uint16_t calendarId) = 0;
	/* Slot 15 (+0x3C) */
	virtual int DeleteByUidList(uint16_t calendarId, void *uidList, void *param) = 0;
	/* Slot 16 (+0x40) */
	virtual int GetCountByMode(int mode) = 0;
	/* Slot 17 (+0x44) */
	virtual int GetCalendarIdList(void *filterSpec, void *querySpec) = 0;
	/* Slot 18 (+0x48) */
	virtual int ResetQueryState(const paf::string *cutoffCompact) = 0;
	/* Slot 19 (+0x4C) */
	virtual int GetFavoriteSchedules(void *queryParam, void *outSchedules, void *outInfo) = 0;
	/* Slot 20 (+0x50) */
	virtual int GetNewSchedules(void *queryParam, void *outSchedules, void *outInfo) = 0;
	/* Slot 21 (+0x54) */
	virtual int GetNextRecurrenceTime(const paf::string *uid,
					  const paf::string *recurrenceId,
					  paf::datetime::DateTime *outNextTime,
					  const paf::datetime::DateTime *baseTime,
					  void *extra) = 0;
	/* Slot 22 (+0x58) */
	virtual int InsertRecurrenceException(CalendarSchedule *schedule, void *param,
					      bool flag) = 0;
	/* Slot 23 (+0x5C) */
	virtual int DeleteRecurrenceByCalendar(uint16_t calendarId, void *param) = 0;
	/* Slot 24 (+0x60) */
	virtual int DeleteRecurrenceByUid(const paf::string *uid) = 0;
	/* Slot 25 (+0x64) */
	virtual int SyncCalendarBatch(uint16_t calendarId, void *insertList, void *updateList,
				      void *deleteList, void *syncResult, bool fullSync) = 0;
	/* Slot 26 (+0x68) */
	virtual int UpdateScheduleBatch(void *schedules) = 0;
	/* Slot 27 (+0x6C) */
	virtual int SyncScheduleChanges(void *schedules, void *outCount) = 0;
	/* Slot 28 (+0x70) */
	virtual int MergeScheduleBatch(void *schedules, void *outProcessed, void *outFailed) = 0;
	/* Slot 29 (+0x74) */
	virtual bool CheckScheduleExists(void *param) = 0;
	/* Slot 30 (+0x78) */
	virtual int UpdateScheduleFavorite(void *param) = 0;
	/* Slot 31 (+0x7C) */
	virtual int VacuumSchedules() = 0;
};

class ScheduleDaoBase : public IScheduleDao {
public:
	explicit ScheduleDaoBase(const ScheduleSyncState &state);
	virtual ~ScheduleDaoBase();

	virtual ScheduleSyncState GetSyncState() const;
	virtual int PrepareQuery(CalendarScheduleQuery *query, void *outResult);
	virtual int QueryByDate(const CalendarDateCalcItem *dateItem,
				CalendarScheduleVec *outSchedules,
				CalendarScheduleQuery *query);
	virtual int QueryByFilter(void *param);
	virtual bool QueryHasSchedule(void *param);
	virtual int QueryRecurringCount();
	virtual int QueryCount(void *param);
	virtual int QueryTotalCount(bool flag);
	virtual int SyncSchedules(uint16_t calendarId, void *outResult);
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
	virtual int GetCountByMode(int mode);
	virtual int GetCalendarIdList(void *filterSpec, void *querySpec);
	virtual int ResetQueryState(const paf::string *cutoffCompact);
	virtual int GetFavoriteSchedules(void *queryParam, void *outSchedules, void *outInfo);
	virtual int GetNewSchedules(void *queryParam, void *outSchedules, void *outInfo);
	virtual int GetNextRecurrenceTime(const paf::string *uid,
					  const paf::string *recurrenceId,
					  paf::datetime::DateTime *outNextTime,
					  const paf::datetime::DateTime *baseTime,
					  void *extra);
	virtual int InsertRecurrenceException(CalendarSchedule *schedule, void *param,
					      bool flag);
	virtual int DeleteRecurrenceByCalendar(uint16_t calendarId, void *param);
	virtual int DeleteRecurrenceByUid(const paf::string *uid);
	virtual int SyncCalendarBatch(uint16_t calendarId, void *insertList, void *updateList,
				      void *deleteList, void *syncResult, bool fullSync);
	virtual int UpdateScheduleBatch(void *schedules);
	virtual int SyncScheduleChanges(void *schedules, void *outCount);
	virtual int MergeScheduleBatch(void *schedules, void *outProcessed, void *outFailed);
	virtual bool CheckScheduleExists(void *param);
	virtual int UpdateScheduleFavorite(void *param);
	virtual int VacuumSchedules();

	ScheduleSyncState m_syncState;		/* +0x04 (72B) */
};

/* ============================================================================
 * IScheduleDaoSql (36 slots, vtable 0x8112C118) & ScheduleDaoSqlLocator
 * ============================================================================ */

class IScheduleDaoSql {
public:
	virtual ~IScheduleDaoSql() {}

	/* Slot 2 (+0x08) */
	virtual void Lock() = 0;
	/* Slot 3 (+0x0C) */
	virtual void Unlock() = 0;
	/* Slot 4 (+0x10) */
	virtual int SyncSchedules(uint16_t calendarId, void *outResult) = 0;
	/* Slot 5 (+0x14) */
	virtual int InsertSchedule(CalendarSchedule *schedule) = 0;
	/* Slot 6 (+0x18) */
	virtual int UpdateSchedule(CalendarSchedule *schedule, void *param) = 0;
	/* Slot 7 (+0x1C) */
	virtual int DeleteSchedule(CalendarSchedule schedule) = 0;
	/* Slot 8 (+0x20) */
	virtual int DeleteByCalendarId(uint16_t calendarId) = 0;
	/* Slot 9 (+0x24) */
	virtual int DeleteByUidList(uint16_t calendarId, void *uidList, void *param) = 0;
	/* Slot 10 (+0x28) */
	virtual int PrepareQuery(CalendarScheduleQuery *query, void *outResult) = 0;
	/* Slot 11 (+0x2C) */
	virtual int QueryByDate(const CalendarDateCalcItem *dateItem,
				CalendarScheduleVec *outSchedules,
				CalendarScheduleQuery *query) = 0;
	/* Slot 12 (+0x30) */
	virtual int QueryByFilter(void *param) = 0;
	/* Slot 13 (+0x34) */
	virtual bool QueryHasSchedule(void *param) = 0;
	/* Slot 14 (+0x38) */
	virtual int QueryRecurringCount() = 0;
	/* Slot 15 (+0x3C) */
	virtual int QueryCount(void *param) = 0;
	/* Slot 16 (+0x40) */
	virtual int QueryTotalCount(bool flag) = 0;
	/* Slot 17 (+0x44) */
	virtual int ResetQueryState(const paf::string *cutoffCompact) = 0;
	/* Slot 18 (+0x48) */
	virtual int InsertRecurrenceException(CalendarSchedule *schedule, void *param,
					      bool flag) = 0;
	/* Slot 19 (+0x4C) */
	virtual int DeleteRecurrenceByCalendar(uint16_t calendarId, void *param) = 0;
	/* Slot 20 (+0x50) */
	virtual int DeleteRecurrenceByUid(const paf::string *uid) = 0;
	/* Slot 21 (+0x54) */
	virtual int GetNextRecurrenceTime(const paf::string *uid,
					  const paf::string *recurrenceId,
					  paf::datetime::DateTime *outNextTime,
					  const paf::datetime::DateTime *baseTime,
					  void *extra) = 0;
	/* Slot 22 (+0x58) */
	virtual int SyncCalendarBatch(uint16_t calendarId, void *insertList, void *updateList,
				      void *deleteList, void *syncResult, bool fullSync) = 0;
	/* Slot 23 (+0x5C) */
	virtual int UpdateScheduleBatch(void *schedules) = 0;
	/* Slot 24 (+0x60) */
	virtual int SyncScheduleChanges(void *schedules, void *outCount) = 0;
	/* Slot 25 (+0x64) */
	virtual int MergeScheduleBatch(void *schedules, void *outProcessed, void *outFailed) = 0;
	/* Slot 26 (+0x68) */
	virtual int GetCountByMode(int mode) = 0;
	/* Slot 27 (+0x6C) */
	virtual int GetFavoriteSchedules(void *queryParam, void *outSchedules, void *outInfo) = 0;
	/* Slot 28 (+0x70) */
	virtual int GetNewSchedules(void *queryParam, void *outSchedules, void *outInfo) = 0;
	/* Slot 29 (+0x74) */
	virtual int GetCalendarIdList(void *filterSpec, void *querySpec) = 0;
	/* Slot 30 (+0x78) */
	virtual bool CheckScheduleExists(void *param) = 0;
	/* Slot 31 (+0x7C) */
	virtual int UpdateScheduleFavorite(void *param) = 0;
	/* Slot 32 (+0x80) */
	virtual int VacuumSchedules() = 0;
};

class ScheduleDaoSqlBase : public IScheduleDaoSql {
public:
	ScheduleDaoSqlBase();
	virtual ~ScheduleDaoSqlBase();

	virtual void Lock();
	virtual void Unlock();
	virtual int SyncSchedules(uint16_t calendarId, void *outResult);
	virtual int InsertSchedule(CalendarSchedule *schedule);
	virtual int UpdateSchedule(CalendarSchedule *schedule, void *param);
	virtual int DeleteSchedule(CalendarSchedule schedule);
	virtual int DeleteByCalendarId(uint16_t calendarId);
	virtual int DeleteByUidList(uint16_t calendarId, void *uidList, void *param);
	virtual int PrepareQuery(CalendarScheduleQuery *query, void *outResult);
	virtual int QueryByDate(const CalendarDateCalcItem *dateItem,
				CalendarScheduleVec *outSchedules,
				CalendarScheduleQuery *query);
	virtual int QueryByFilter(void *param);
	/* Slot 13 (+0x34): QueryHasSchedule stays pure virtual in ScheduleDaoSqlBase! */
	virtual int QueryRecurringCount();
	virtual int QueryCount(void *param);
	virtual int QueryTotalCount(bool flag);
	virtual int ResetQueryState(const paf::string *cutoffCompact);
	virtual int InsertRecurrenceException(CalendarSchedule *schedule, void *param,
					      bool flag);
	virtual int DeleteRecurrenceByCalendar(uint16_t calendarId, void *param);
	virtual int DeleteRecurrenceByUid(const paf::string *uid);
	virtual int GetNextRecurrenceTime(const paf::string *uid,
					  const paf::string *recurrenceId,
					  paf::datetime::DateTime *outNextTime,
					  const paf::datetime::DateTime *baseTime,
					  void *extra);
	virtual int SyncCalendarBatch(uint16_t calendarId, void *insertList, void *updateList,
				      void *deleteList, void *syncResult, bool fullSync);
	virtual int UpdateScheduleBatch(void *schedules);
	virtual int SyncScheduleChanges(void *schedules, void *outCount);
	virtual int MergeScheduleBatch(void *schedules, void *outProcessed, void *outFailed);
	virtual int GetCountByMode(int mode);
	virtual int GetFavoriteSchedules(void *queryParam, void *outSchedules, void *outInfo);
	virtual int GetNewSchedules(void *queryParam, void *outSchedules, void *outInfo);
	virtual int GetCalendarIdList(void *filterSpec, void *querySpec);
	virtual bool CheckScheduleExists(void *param);
	virtual int UpdateScheduleFavorite(void *param);
	virtual int VacuumSchedules();
};

class ScheduleDaoSqlLocator {
public:
	ScheduleDaoSqlLocator() : m_dao(NULL) {}
	virtual ~ScheduleDaoSqlLocator();

	static IScheduleDaoSql *GetDao();
	static bool DestroyInstance();

	IScheduleDaoSql *m_dao;			/* +0x04 (4B) */

private:
	static ScheduleDaoSqlLocator *s_instance;
};

/* ============================================================================
 * LocalScheduleDao (84B, vtable 0x8112B4A0) & CalDavScheduleDao (80B, 0x8112B418)
 * ============================================================================ */

class LocalScheduleDao : public ScheduleDaoBase {
public:
	explicit LocalScheduleDao(const ScheduleSyncState &state);
	virtual ~LocalScheduleDao();

	virtual int PrepareQuery(CalendarScheduleQuery *query, void *outResult);
	virtual int QueryByDate(const CalendarDateCalcItem *dateItem,
				CalendarScheduleVec *outSchedules,
				CalendarScheduleQuery *query);
	virtual int QueryByFilter(void *param);
	virtual bool QueryHasSchedule(void *param);
	virtual int QueryRecurringCount();
	virtual int QueryCount(void *param);
	virtual int QueryTotalCount(bool flag);
	virtual int SyncSchedules(uint16_t calendarId, void *outResult);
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
	virtual int GetCountByMode(int mode);
	virtual int GetCalendarIdList(void *filterSpec, void *querySpec);
	virtual int ResetQueryState(const paf::string *cutoffCompact);
	virtual int GetFavoriteSchedules(void *queryParam, void *outSchedules, void *outInfo);
	virtual int GetNewSchedules(void *queryParam, void *outSchedules, void *outInfo);
	virtual int GetNextRecurrenceTime(const paf::string *uid,
					  const paf::string *recurrenceId,
					  paf::datetime::DateTime *outNextTime,
					  const paf::datetime::DateTime *baseTime,
					  void *extra);
	virtual int InsertRecurrenceException(CalendarSchedule *schedule, void *param,
					      bool flag);
	virtual int DeleteRecurrenceByCalendar(uint16_t calendarId, void *param);
	virtual int DeleteRecurrenceByUid(const paf::string *uid);
	virtual int SyncCalendarBatch(uint16_t calendarId, void *insertList, void *updateList,
				      void *deleteList, void *syncResult, bool fullSync);
	virtual int UpdateScheduleBatch(void *schedules);
	virtual int SyncScheduleChanges(void *schedules, void *outCount);
	virtual int MergeScheduleBatch(void *schedules, void *outProcessed, void *outFailed);
	virtual bool CheckScheduleExists(void *param);
	virtual int UpdateScheduleFavorite(void *param);
	virtual int VacuumSchedules();

	uint32_t m_reserved;			/* +0x4C (4B) */
	IScheduleDaoSql *m_sqlDao;		/* +0x50 (4B) */
};

class CalDavScheduleDao : public ScheduleDaoBase {
public:
	explicit CalDavScheduleDao(const ScheduleSyncState &state);
	virtual ~CalDavScheduleDao();

	virtual int SyncSchedules(uint16_t /*calendarId*/, void * /*outResult*/) { return 0; }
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

	CalDavClient *m_client;			/* +0x4C (4B) */
};

/* ============================================================================
 * CalendarDaoFactory (32 bytes, vtable 0x8112B3F8)
 * ============================================================================ */

class CalendarDaoFactory {
public:
	CalendarDaoFactory()
		: m_localSchedDao(NULL),
		  m_calDavSchedDao(NULL),
		  m_googleSchedDao(NULL),
		  m_localColDao(NULL),
		  m_calDavColDao(NULL),
		  m_googleColDao(NULL),
		  m_iconDao(NULL)
	{
	}
	virtual ~CalendarDaoFactory();

	static CalendarDaoFactory *Instance();
	static void DestroyInstance();

	IScheduleDao *GetScheduleDao(const ScheduleSyncState &state);
	ICollectionDao *GetCollectionDao(int providerType);
	IIconImageDao *GetIconImageDao(int providerType);

	IScheduleDao *m_localSchedDao;		/* +0x04 */
	IScheduleDao *m_calDavSchedDao;		/* +0x08 */
	IScheduleDao *m_googleSchedDao;		/* +0x0C */
	ICollectionDao *m_localColDao;		/* +0x10 */
	ICollectionDao *m_calDavColDao;		/* +0x14 */
	ICollectionDao *m_googleColDao;		/* +0x18 */
	IIconImageDao *m_iconDao;		/* +0x1C */

private:
	static CalendarDaoFactory *s_instance;
};

/* ============================================================================
 * CalendarOperationList (0x810472c0..0x81047324),
 * CalendarScheduleMap (0x81047324..0x81047e7a),
 * CalendarDateTimeList (0x81047e7a..0x8104825e),
 * CalendarDayPrioritySet / CalendarDayColorMap / CalendarDayQueryParam
 * (0x810bbe0e..0x810bc306), and
 * ScheduleRowMapper (4 bytes, vtable 0x8112C378, 0x810bc346..0x810bf130)
 * ============================================================================ */

struct CalendarScheduleOperation {
	CalendarScheduleOperation()
		: calendarId(0), operation(0)
	{
	}

	const paf::string &GetUid() const { return uid; }
	const paf::string &GetRecurrenceId() const { return recurrenceId; }
	int32_t GetOperation() const { return operation; }

	paf::string uid;		/* +0x00 (12B) */
	paf::string recurrenceId;	/* +0x0C (12B) */
	int64_t calendarId;		/* +0x18 (8B) */
	int32_t operation;		/* +0x20 (4B) */
};

struct CalendarOperationQuery {
	int32_t mode;			/* +0x00 (4B): 0=by calendarId, 1=by uid */
	int64_t calendarId;		/* +0x08 (8B) */
	paf::string uid;		/* +0x10 (12B) */
};

class CalendarOperationList {
public:
	CalendarOperationList();
	virtual ~CalendarOperationList();

	int Add(const CalendarScheduleOperation &op);
	paf::vector<CalendarScheduleOperation>::iterator Begin() { return m_ops.begin(); }
	paf::vector<CalendarScheduleOperation>::iterator End() { return m_ops.end(); }

	paf::vector<CalendarScheduleOperation> m_ops;	/* +0x04 (12B) */
};

typedef paf::common::SharedPtr<CalendarSchedule> CalendarSchedulePtr;
typedef paf::vector<CalendarSchedulePtr> CalendarSchedulePtrVec;
typedef paf::map<paf::datetime::DateTime, CalendarSchedulePtrVec> CalendarScheduleDayMap;

class CalendarScheduleMap {
public:
	class Iterator {
	public:
		Iterator();
		virtual ~Iterator();

		bool operator!=(const Iterator &other) const;
		Iterator &operator++();
		Iterator &Advance();
		CalendarSchedulePtr GetAt(unsigned int index);
		CalendarSchedulePtr operator*();

		CalendarScheduleMap *m_owner;			/* +0x04 (4B) */
		unsigned int m_index;				/* +0x08 (4B) */
		CalendarScheduleDayMap::iterator m_node;	/* +0x0C (4B) */
		unsigned int m_nodeBaseIndex;			/* +0x10 (4B) */
	};

	CalendarScheduleMap();
	virtual ~CalendarScheduleMap();

	unsigned int GetTotalCount() const;
	unsigned int GetCountForDate(const paf::datetime::DateTime &day) const;
	CalendarSchedulePtr GetAt(unsigned int index);
	bool InsertDayBucket(const paf::datetime::DateTime &key,
			     const CalendarSchedulePtrVec &vec);
	bool AddSchedule(CalendarSchedulePtr sched);
	CalendarScheduleMap &operator=(const CalendarScheduleMap &other);
	int CopyRange(const CalendarScheduleMap &src, unsigned int offset,
		      unsigned int limit);
	CalendarScheduleMap &AssignFrom(const CalendarScheduleMap &other);
	CalendarScheduleMap &LimitPerDay(unsigned int offset, unsigned int maxPerDay);
	Iterator Begin();
	Iterator End();

	uint32_t m_flags;			/* +0x04 (4B) */
	CalendarScheduleDayMap m_dayMap;	/* +0x08 (12B) */
	unsigned int m_totalCount;		/* +0x14 (4B) */
	Iterator m_cursor;			/* +0x18 (20B) */
};

struct CalendarDayPrioritySet {
	CalendarDayPrioritySet();
	virtual ~CalendarDayPrioritySet();

	paf::map<int64_t, int64_t> m_calendarByPriority;	/* +0x04 (12B) */
};

struct CalendarColorPriority {
	int64_t sortOrder;			/* +0x00 (8B) */
	int64_t calendarId;			/* +0x08 (8B) */
};

class CalendarDayColorMap {
public:
	CalendarDayColorMap();
	virtual ~CalendarDayColorMap();

	void AddDayCalendar(const paf::datetime::DateTime &day, int64_t calendarId);
	void AddDateRangeCalendar(const paf::datetime::DateTime &startDay,
				  const paf::datetime::DateTime &endDay,
				  int64_t calendarId);

	paf::map<paf::datetime::DateTime, CalendarDayPrioritySet> m_dayCalendars; /* +0x04 (12B) */
	paf::vector<CalendarColorPriority> m_priorities;			  /* +0x10 (12B) */
};

class CalendarDayQueryParam {
public:
	CalendarDayQueryParam() {}
	virtual ~CalendarDayQueryParam();

	unsigned int GetCalendarCount() const;
	void CopyPriorities(paf::vector<CalendarColorPriority> &outPriorities) const;
	bool GetSortedCalendarIds(paf::vector<uint16_t> &outIds) const;

	paf::rtc::DateTime m_startDate;				/* +0x04 (16B) */
	paf::rtc::DateTime m_endDate;				/* +0x14 (16B) */
	paf::vector<CalendarColorPriority> m_priorities;	/* +0x24 (12B) */
};

class ScheduleRowMapper {
public:
	ScheduleRowMapper() {}
	virtual ~ScheduleRowMapper();

	static ScheduleRowMapper *Instance();

	int TokenizeSlashString(const paf::string &src, CalendarStringList &outList);
	int BuildSelectColumnList(int mode, paf::string &outCols);
	int MapResultRows(int mode, dbutil::RowidResult &result,
			  CalendarScheduleMap &outMap, unsigned int maxRows,
			  unsigned int maxPerDay);
	paf::common::SharedPtr<CalendarSchedule> CloneSchedulePtr(const CalendarSchedule &src);

private:
	static ScheduleRowMapper *s_instance;
};

/* ============================================================================
 * CalendarScheduleUpdateParam (8B, vtable 0x8112B154),
 * CalendarSyncBatchLimit, CalendarSyncedScheduleEntry (276B),
 * CalendarPerfTimer (24B, vtable 0x8112C1B0),
 * CalendarRecurrenceExpander (276B, vtable 0x8112C108),
 * and ScheduleDaoSql (104B, vtable 0x8112C118)
 * ============================================================================ */

class CalendarScheduleUpdateParam {
public:
	explicit CalendarScheduleUpdateParam(uint32_t f = 1) : flags(f) {}
	virtual ~CalendarScheduleUpdateParam() {}

	void SetFlags(uint32_t f) { flags = f; }

	uint32_t flags;				/* +0x04 (4B): bit0=normal, bit1=sync, bit2=skip-meta */
};

struct CalendarSyncBatchLimit {
	uint32_t maxScheduleCount;		/* +0x00 (4B) */
	paf::vector<uint16_t> calendarIds;	/* +0x04 (16B) */
};

struct CalendarSyncedScheduleEntry {
	CalendarSchedule schedule;		/* +0x00 (272B) */
	int32_t syncAction;			/* +0x110 (4B): 0=inserted, 1=updated */
};
PAF_VECTOR_NOINLINE_PUSH_BACK(CalendarSyncedScheduleEntry, paf::allocator<CalendarSyncedScheduleEntry>)

class CalendarPerfTimer {
public:
	explicit CalendarPerfTimer(const char *label)
		: m_label(label)
	{
		paf::rtc::GetCurrentTick(&m_startTick);
	}
	virtual ~CalendarPerfTimer();

	paf::rtc::Tick m_startTick;		/* +0x08 (8B, 8-byte aligned) */
	const char *m_label;			/* +0x10 (4B) */
};

class CalendarRecurrenceExpander {
public:
	CalendarRecurrenceExpander(CalendarScheduleMap *outMap,
				   CalendarScheduleMap *exceptions,
				   int32_t maxInstances, int32_t maxPreRange);
	CalendarRecurrenceExpander(CalendarScheduleVec *outVec,
				   CalendarScheduleMap *exceptions,
				   int32_t maxInstances, int32_t maxPreRange);
	virtual ~CalendarRecurrenceExpander() {}

	void EmitToMap(paf::common::SharedPtr<CalendarSchedule> sched);
	bool IsLeapDayYearlyRule(const paf::common::SharedPtr<CalendarSchedule> &sched);
	void OnRecurrence(paf::rtc::DateTime &startDt, paf::rtc::DateTime &endDt);
	int Expand(int isStartOnly);

	static void LibicalRecurrenceCallback(icalcomponent *comp,
					      struct icaltime_span *span,
					      void *userData);

	paf::common::SharedPtr<CalendarSchedule> m_master;	/* +0x04 (8B) */
	struct icaltimetype m_startTime;			/* +0x0C (40B) */
	struct icaltimetype m_endTime;				/* +0x34 (40B) */
	CalendarScheduleQuery m_query;				/* +0x5C (152B) */
	int32_t m_outputMode;					/* +0xF4 (4B): 0=map, 1=vec */
	CalendarScheduleMap *m_outMap;				/* +0xF8 (4B) */
	CalendarScheduleMap *m_exceptions;			/* +0xFC (4B) */
	CalendarScheduleVec *m_outVec;				/* +0x100 (4B) */
	int32_t m_maxInstances;					/* +0x104 (4B) */
	int32_t m_emittedCount;					/* +0x108 (4B) */
	int32_t m_maxPreRange;					/* +0x10C (4B) */
	int32_t m_preRangeCount;				/* +0x110 (4B) */
};

class ScheduleDaoSql : public ScheduleDaoSqlBase {
public:
	ScheduleDaoSql();
	virtual ~ScheduleDaoSql();

	/* Overridden slots 4..11 & 13..32 (slots 2, 3, 12 inherited from ScheduleDaoSqlBase) */
	virtual int SyncSchedules(uint16_t calendarId, void *outResult);
	virtual int InsertSchedule(CalendarSchedule *schedule);
	virtual int UpdateSchedule(CalendarSchedule *schedule, void *param);
	virtual int DeleteSchedule(CalendarSchedule schedule);
	virtual int DeleteByCalendarId(uint16_t calendarId);
	virtual int DeleteByUidList(uint16_t calendarId, void *uidList, void *param);
	virtual int PrepareQuery(CalendarScheduleQuery *query, void *outResult);
	virtual int QueryByDate(const CalendarDateCalcItem *dateItem,
				CalendarScheduleVec *outSchedules,
				CalendarScheduleQuery *query);
	virtual bool QueryHasSchedule(void *param);
	virtual int QueryRecurringCount();
	virtual int QueryCount(void *param);
	virtual int QueryTotalCount(bool flag);
	virtual int ResetQueryState(const paf::string *cutoffCompact);
	virtual int InsertRecurrenceException(CalendarSchedule *schedule, void *param,
					      bool flag);
	virtual int DeleteRecurrenceByCalendar(uint16_t calendarId, void *param);
	virtual int DeleteRecurrenceByUid(const paf::string *uid);
	virtual int GetNextRecurrenceTime(const paf::string *uid,
					  const paf::string *recurrenceId,
					  paf::datetime::DateTime *outNextTime,
					  const paf::datetime::DateTime *baseTime,
					  void *extra);
	virtual int SyncCalendarBatch(uint16_t calendarId, void *insertList, void *updateList,
				      void *deleteList, void *syncResult, bool fullSync);
	virtual int UpdateScheduleBatch(void *schedules);
	virtual int SyncScheduleChanges(void *schedules, void *outCount);
	virtual int MergeScheduleBatch(void *schedules, void *outProcessed, void *outFailed);
	virtual int GetCountByMode(int mode);
	virtual int GetFavoriteSchedules(void *queryParam, void *outSchedules, void *outInfo);
	virtual int GetNewSchedules(void *queryParam, void *outSchedules, void *outInfo);
	virtual int GetCalendarIdList(void *filterSpec, void *querySpec);
	virtual bool CheckScheduleExists(void *param);
	virtual int UpdateScheduleFavorite(void *param);
	virtual int VacuumSchedules();

	/* Additional ScheduleDaoSql virtual slots 33..35 (0x810ac762, 0x810b22e2, 0x810b25d8) */
	virtual int CountFavoriteSchedules();
	virtual int CountAllSchedules(paf::common::SharedPtr<CalendarDbHandle> db);
	virtual int CountSchedulesByCalendarIds(paf::common::SharedPtr<CalendarDbHandle> db,
						const paf::vector<uint16_t> &calendarIds);

	/* Private SQL implementation helpers (0x8107a796..0x810b22cf) */
	int AppendOrConditionList(const paf::string &colName, const paf::string &opStr,
				  const paf::vector<paf::string> &values, paf::string &outSql);
	int DeleteNewSearchBySchedule(paf::common::SharedPtr<CalendarDbHandle> db,
				      const CalendarSchedule &sched);
	int DeleteAlarmBySchedule(paf::common::SharedPtr<CalendarDbHandle> db,
				  const CalendarSchedule &sched);
	int DeleteFavoriteSearchBySchedule(paf::common::SharedPtr<CalendarDbHandle> db,
					   const CalendarSchedule &sched);
	int DeleteEventImageBySchedule(paf::common::SharedPtr<CalendarDbHandle> db,
				       const CalendarSchedule &sched);
	int BuildInsertFriendLinkSql(paf::string &sql, dbutil::Value *values,
				     paf::string *textBufs, const paf::string &tableName,
				     const paf::string &uid, const int64_t &friendId,
				     const int32_t *colIds, int colCount);
	int InsertFriendLink(paf::common::SharedPtr<CalendarDbHandle> db,
			     const paf::string &uid, const int64_t &friendId);
	int BuildInsertFriendInfoSql(paf::string &sql, dbutil::Value *values, void *encBuf,
				     const paf::string &tableName,
				     const paf::string &onlineId,
				     const int32_t *colIds, int colCount);
	int InsertFriendInfo(paf::common::SharedPtr<CalendarDbHandle> db,
			     const paf::string &onlineId, int64_t *outId);
	int FindFriendInfoByOnlineId(paf::common::SharedPtr<CalendarDbHandle> db,
				     const paf::string &onlineId, int64_t *outId);
	int BuildSelectColumnsSql(paf::string &sql, const paf::string &tableName,
				  const int32_t *colIds, int colCount);
	int QueryFriendsByIds(paf::common::SharedPtr<CalendarDbHandle> db,
			      const paf::vector<int64_t> &friendIds,
			      const CalendarScheduleQuery &query,
			      paf::vector<CalendarFriend> &outFriends);
	int SyncScheduleFriends(paf::common::SharedPtr<CalendarDbHandle> db,
				const CalendarSchedule &sched,
				const paf::vector<int64_t> &existingFriendIds);
	int DeleteFriendInfoByIds(paf::common::SharedPtr<CalendarDbHandle> db,
				  const paf::vector<int64_t> &friendIds);
	int64_t CountFriendLinkRefs(paf::common::SharedPtr<CalendarDbHandle> db,
				    const int64_t &friendId);
	int DeleteFriendLinkByIds(paf::common::SharedPtr<CalendarDbHandle> db,
				  const paf::vector<int64_t> &linkIds);
	int RemoveUnusedFriends(paf::common::SharedPtr<CalendarDbHandle> db,
				const CalendarSchedule &sched,
				const paf::vector<int64_t> &existingFriendIds);
	int QueryFriendLinksBySchedule(paf::common::SharedPtr<CalendarDbHandle> db,
				       const CalendarSchedule &sched,
				       const CalendarScheduleQuery &query,
				       paf::vector<CalendarFriendLink> &outLinks);
	int DeleteFriendsBySchedule(paf::common::SharedPtr<CalendarDbHandle> db,
				    const CalendarSchedule &sched);
	int DeleteStrideBySchedule(paf::common::SharedPtr<CalendarDbHandle> db,
				   const CalendarSchedule &sched);
	int CheckTableExists(paf::common::SharedPtr<CalendarDbHandle> db,
			     const paf::string &tableName, bool *outExists);
	int BuildDeleteByUidRecIdSql(paf::string &sql, dbutil::Value *values,
				     const paf::string &tableName,
				     const paf::string &uid,
				     const paf::string &recurrenceId);
	int FormatMonthlyTableName(int year, int month, paf::string &outTableName);
	int DeleteMonthlyScheduleRow(paf::common::SharedPtr<CalendarDbHandle> db,
				     const CalendarSchedule &sched);
	int SplitExdatesString(const paf::string &exdateStr, CalendarStringList &outList);
	int ReadScheduleColumnValue(const dbutil::Value &val, int colId,
				    CalendarSchedule &outSched);
	int ReadScheduleRecord(dbutil::RefPtr<dbutil::Record> &rec, const int32_t *colIds,
			       unsigned int colCount, CalendarSchedule &outSched);
	int ReadScheduleRow(dbutil::RowidResult &result, const int32_t *colIds,
			    unsigned int colCount, int rowIndex, CalendarSchedule &outSched);
	int BuildUidInClause(const CalendarScheduleVec &schedules, paf::string &outSql);
	int BuildCalendarIdInClause(const paf::vector<uint16_t> &calendarIds,
				    paf::string &outSql);
	int BuildKeywordLikeClause(const paf::string &keyword, paf::string &outSql);
	paf::vector<paf::string> TokenizeSearchKeyword(const paf::string &keyword);
	int BuildRecurrenceIdInClause(const CalendarScheduleVec &schedules,
				      paf::string &outSql);
	paf::string BuildAllDayFilterClause(bool isAllDay);
	int BuildMonthlySelectSql(const CalendarScheduleQuery &query,
				  const paf::string &tableName, paf::string &outSql);
	int GetAllMonthlyTableNames(paf::common::SharedPtr<CalendarDbHandle> db,
				    paf::vector<paf::string> &outTables,
				    bool includeInvalid = false);
	int DeleteExceptionsByMasterUid(paf::common::SharedPtr<CalendarDbHandle> db,
					const CalendarSchedule &sched);
	int DeleteRecurrenceByScheduleUid(paf::common::SharedPtr<CalendarDbHandle> db,
					  const CalendarSchedule &sched);
	int BuildDeleteByUidRecIdCalIdSql(paf::string &sql, dbutil::Value *values,
					  const paf::string &tableName,
					  const paf::string &uid,
					  const paf::string &recurrenceId,
					  uint16_t calendarId);
	int DeleteMonthlyScheduleRowByCalId(paf::common::SharedPtr<CalendarDbHandle> db,
					    const CalendarSchedule &sched);
	int DeleteExceptionsByMasterUidAndCalId(paf::common::SharedPtr<CalendarDbHandle> db,
						const CalendarSchedule &sched,
						uint16_t calendarId);
	int BeginWriteTransaction(paf::common::SharedPtr<CalendarDbHandle> db,
				  int mode, int timeoutUs);
	int BindAlarmColumnValue(dbutil::Value &val, paf::string &textBuf,
				 const CalendarAlarm &alarm, const paf::string &uid,
				 const paf::string &recurrenceId, int colId);
	int BuildInsertAlarmSql(paf::string &sql, dbutil::Value *values,
				paf::string *textBufs, const paf::string &tableName,
				const CalendarAlarm &alarm, const paf::string &uid,
				const paf::string &recurrenceId,
				const int32_t *colIds, int colCount);
	int InsertScheduleAlarms(paf::common::SharedPtr<CalendarDbHandle> db,
				 CalendarSchedule &sched);
	int JoinExdatesString(const CalendarStringList &exdates, paf::string &outStr);
	paf::string FormatScheduleTextColumn(const CalendarSchedule &sched, int colId);
	int GetScheduleIntColumn(const CalendarSchedule &sched, int colId);
	int BuildInsertScheduleSql(paf::string &sql, dbutil::Value *values,
				   paf::string *textBufs, const paf::string &tableName,
				   const CalendarSchedule &sched,
				   const int32_t *colIds, int colCount);
	int InsertFavoriteSearchRow(paf::common::SharedPtr<CalendarDbHandle> db,
				    const CalendarSchedule &sched);
	int BindEventImageColumnValue(dbutil::Value &val, paf::string &textBuf,
				      const CalendarEventImage &img,
				      const paf::string &uid, int colId);
	int BuildInsertEventImageSql(paf::string &sql, dbutil::Value *values,
				     paf::string *textBufs, const paf::string &tableName,
				     const CalendarEventImage &img,
				     const paf::string &uid,
				     const int32_t *colIds, int colCount);
	int InsertScheduleEventImages(paf::common::SharedPtr<CalendarDbHandle> db,
				      const CalendarSchedule &sched);
	int InsertStrideRow(paf::common::SharedPtr<CalendarDbHandle> db,
			    const CalendarSchedule &sched);
	int InsertNewSearchRow(paf::common::SharedPtr<CalendarDbHandle> db,
			       const CalendarSchedule &sched);
	int BuildInsertTableRegistrySql(paf::string &sql, dbutil::Value *values,
					const paf::string &registryTable,
					const paf::string &tableName,
					const int32_t *colIds, int colCount);
	int RegisterMonthlyTable(paf::common::SharedPtr<CalendarDbHandle> db,
				 const paf::string &tableName);
	int EnsureMonthlyTable(paf::common::SharedPtr<CalendarDbHandle> db,
			       const paf::string &tableName, const int32_t *colIds,
			       int colCount);
	int GenerateScheduleUid(paf::string &outUid);
	int InsertMonthlyScheduleRow(paf::common::SharedPtr<CalendarDbHandle> db,
				     CalendarSchedule &sched);
	int InsertRecurrenceScheduleRow(paf::common::SharedPtr<CalendarDbHandle> db,
					CalendarSchedule &sched);
	void AppendWhereOrAndClause(paf::string &sql, const paf::string &clause);
	paf::string BuildRecurrenceStartBeforeClause(const paf::rtc::DateTime &endDt);
	int BuildRecurrenceSelectSql(const CalendarScheduleQuery &query,
				     const paf::string &tableName, paf::string &outSql);
	int QueryRecurrenceSchedulesVec(paf::common::SharedPtr<CalendarDbHandle> db,
					CalendarScheduleVec &outSchedules,
					const CalendarScheduleQuery &query);
	int InsertScheduleInTx(paf::common::SharedPtr<CalendarDbHandle> db,
			       CalendarSchedule &sched);
	int UpdateScheduleAlarms(paf::common::SharedPtr<CalendarDbHandle> db,
				 CalendarSchedule &sched);
	int BuildUpdateScheduleSql(paf::string &sql, dbutil::Value *values,
				   paf::string *textBufs, const paf::string &tableName,
				   const CalendarSchedule &sched,
				   const int32_t *setCols, int setCount,
				   const int32_t *whereCols, int whereCount);
	int UpdateNewSearchRow(paf::common::SharedPtr<CalendarDbHandle> db,
			       const CalendarSchedule &sched);
	int UpdateScheduleEventImages(paf::common::SharedPtr<CalendarDbHandle> db,
				      const CalendarSchedule &sched);
	int UpdateFavoriteSearchRow(paf::common::SharedPtr<CalendarDbHandle> db,
				    const CalendarSchedule &sched);
	int SyncScheduleFavoriteRow(paf::common::SharedPtr<CalendarDbHandle> db,
				    const CalendarSchedule &sched);
	int UpdateStrideRow(paf::common::SharedPtr<CalendarDbHandle> db,
			    const CalendarSchedule &sched);
	int SyncScheduleStrideRow(paf::common::SharedPtr<CalendarDbHandle> db,
				  const CalendarSchedule &newSched,
				  const CalendarSchedule &oldSched);
	int MoveScheduleBetweenTables(paf::common::SharedPtr<CalendarDbHandle> db,
				      CalendarSchedule &oldSched,
				      CalendarSchedule &newSched, bool toRecurrence);
	int DeleteMonthlyScheduleRowSimple(paf::common::SharedPtr<CalendarDbHandle> db,
					   const CalendarSchedule &sched);
	int RelocateMonthlySchedule(paf::common::SharedPtr<CalendarDbHandle> db,
				    CalendarSchedule &oldSched,
				    CalendarSchedule &newSched);
	int QueryMonthlySchedulesInTables(paf::common::SharedPtr<CalendarDbHandle> db,
					  const CalendarScheduleQuery &query,
					  CalendarScheduleVec &outSchedules,
					  const paf::vector<paf::string> &tables);
	int QueryAllMonthlySchedules(paf::common::SharedPtr<CalendarDbHandle> db,
				     const CalendarScheduleQuery &query,
				     CalendarScheduleVec &outSchedules);
	int SyncScheduleStrideRowSimple(paf::common::SharedPtr<CalendarDbHandle> db,
					const CalendarSchedule &sched);
	int UpdateMonthlyScheduleRow(paf::common::SharedPtr<CalendarDbHandle> db,
				     const CalendarSchedule &sched,
				     const CalendarScheduleUpdateParam &param);
	int QueryMonthlySchedulesToMap(paf::common::SharedPtr<CalendarDbHandle> db,
				       const CalendarScheduleQuery &query,
				       CalendarScheduleMap &outMap);
	int UpdateRecurrenceScheduleRow(paf::common::SharedPtr<CalendarDbHandle> db,
					const CalendarSchedule &sched,
					const CalendarScheduleUpdateParam &param);
	int DeleteExceptionsForRecurrence(paf::common::SharedPtr<CalendarDbHandle> db,
					  const CalendarSchedule &sched);
	bool HasRecurrenceStartOrEndChanged(paf::common::SharedPtr<CalendarDbHandle> db,
					    const CalendarSchedule &sched);
	int UpdateScheduleInTx(paf::common::SharedPtr<CalendarDbHandle> db,
			       CalendarSchedule &sched,
			       const CalendarScheduleUpdateParam &param);
	int DeleteRecurrenceByCalendarId(paf::common::SharedPtr<CalendarDbHandle> db,
					 uint16_t calendarId);
	int DeleteMonthlyByCalendarId(paf::common::SharedPtr<CalendarDbHandle> db,
				      uint16_t calendarId);
	int QueryRecurrenceByCalendarId(paf::common::SharedPtr<CalendarDbHandle> db,
					uint16_t calendarId,
					CalendarScheduleVec &outSchedules);
	int QueryMonthlyByCalendarId(paf::common::SharedPtr<CalendarDbHandle> db,
				     uint16_t calendarId,
				     CalendarScheduleVec &outSchedules);
	int DeleteRecurrenceByUidStr(paf::common::SharedPtr<CalendarDbHandle> db,
				     const paf::string &uid);
	bool ClearTableNameCache();

	int ReadEventImageRecord(dbutil::RefPtr<dbutil::Record> &rec,
				 const int32_t *colIds, unsigned int colCount,
				 CalendarEventImage &outImg);
	int ReadEventImageRow(dbutil::RowidResult &result, const int32_t *colIds,
			      unsigned int colCount, int rowIndex,
			      CalendarEventImage &outImg);
	int QueryEventImagesByUid(const paf::string &tableName, const paf::string &uid,
				  paf::vector<CalendarEventImage> &outImages);
	int PopulateScheduleEventImages(CalendarScheduleMap &schedMap,
					const CalendarScheduleQuery &query);
	int PopulateScheduleFriends(CalendarScheduleMap &schedMap,
				    const CalendarScheduleQuery &query);
	int ReadAlarmColumnValue(const dbutil::Value &val, int colId,
				 CalendarAlarm &outAlarm);
	int ReadAlarmRecord(dbutil::RefPtr<dbutil::Record> &rec, const int32_t *colIds,
			    unsigned int colCount, CalendarAlarm &outAlarm);
	int ReadAlarmRow(dbutil::RowidResult &result, const int32_t *colIds,
			 unsigned int colCount, int rowIndex, CalendarAlarm &outAlarm);
	int QueryAlarmsBySchedule(paf::common::SharedPtr<CalendarDbHandle> db,
				  const paf::string &tableName, const paf::string &uid,
				  const paf::string &recurrenceId,
				  paf::vector<CalendarAlarm> &outAlarms);
	int PopulateScheduleAlarmsInDb(paf::common::SharedPtr<CalendarDbHandle> db,
				       CalendarScheduleMap &schedMap,
				       const CalendarScheduleQuery &query);
	int PopulateScheduleAlarms(CalendarScheduleMap &schedMap,
				   const CalendarScheduleQuery &query);
	bool MatchesSubQueryStage(const CalendarScheduleQuery &query,
				  paf::common::SharedPtr<CalendarSchedule> sched);
	int AppendOrderByAscClause(const char *colName, paf::string &outSql);
	paf::string BuildCalendarIdInSql(const CalendarScheduleQuery &query);
	bool ReplaceTemplateTokens(paf::string &text,
				   const paf::vector<paf::pair<paf::string, paf::string> > &repls);
	paf::string BuildDateRangeOverlapClause(const paf::rtc::DateTime &startDt,
						const paf::rtc::DateTime &endDt,
						bool isAllDay);
	paf::string FindCachedMonthlyTable(paf::common::SharedPtr<CalendarDbHandle> db,
					   const paf::datetime::DateTime &monthDt);
	int QueryMonthlyRangeLimited(paf::common::SharedPtr<CalendarDbHandle> db,
				     const paf::rtc::DateTime &startDt,
				     const paf::rtc::DateTime &endDt,
				     const CalendarScheduleQuery &query,
				     CalendarScheduleMap &outMap, bool isAllDay);
	int QueryMonthlyRangeFull(paf::common::SharedPtr<CalendarDbHandle> db,
				  const paf::rtc::DateTime &startDt,
				  const paf::rtc::DateTime &endDt,
				  const CalendarScheduleQuery &query,
				  CalendarScheduleMap &outMap);
	int QueryTimedSchedulesInRange(paf::common::SharedPtr<CalendarDbHandle> db,
				       const CalendarScheduleQuery &query,
				       CalendarScheduleMap &outMap);
	bool QueryMonthlyTableIntoMap(paf::common::SharedPtr<CalendarDbHandle> db,
				      const CalendarScheduleQuery &query,
				      CalendarScheduleMap &outMap);
	bool QueryExceptionsAcrossMonths(paf::common::SharedPtr<CalendarDbHandle> db,
					 const paf::rtc::DateTime &startDt,
					 const paf::rtc::DateTime &endDt,
					 CalendarScheduleQuery &query,
					 CalendarScheduleMap &outMap);
	int ExpandRecurrenceInRange(paf::common::SharedPtr<CalendarDbHandle> db,
				    const paf::rtc::DateTime &startDt,
				    const paf::rtc::DateTime &endDt,
				    const CalendarScheduleQuery &query,
				    CalendarScheduleMap &outMap,
				    CalendarScheduleMap &masters,
				    bool isAllDay, int maxInstances);
	int QueryAllDaySchedulesInRange(paf::common::SharedPtr<CalendarDbHandle> db,
					const CalendarScheduleQuery &query,
					CalendarScheduleMap &outMap);
	bool QueryRecurrenceMastersToMap(paf::common::SharedPtr<CalendarDbHandle> db,
					 const CalendarScheduleQuery &query,
					 CalendarScheduleMap &outMap);
	int QueryRecurrenceMastersBefore(paf::common::SharedPtr<CalendarDbHandle> db,
					 const paf::rtc::DateTime &endDt,
					 const CalendarScheduleQuery &query,
					 CalendarScheduleMap &outMap);
	int QueryStrideTableSchedules(paf::common::SharedPtr<CalendarDbHandle> db,
				      CalendarScheduleQuery &query);
	int QueryStrideSchedules(paf::common::SharedPtr<CalendarDbHandle> db,
				 const CalendarScheduleQuery &query,
				 CalendarScheduleVec &outSchedules);
	void QueryStrideSchedulesToMapForRange(paf::common::SharedPtr<CalendarDbHandle> db,
					       const CalendarScheduleQuery &query,
					       CalendarScheduleMap &outMap);
	bool GetScheduleByDateRange(const CalendarScheduleQuery &query,
				    CalendarScheduleMap &outMap);
	bool GetSchedulesLimited(const CalendarScheduleQuery &query,
				 CalendarScheduleMap &outMap);
	bool GetRecurrenceMasterByUid(const CalendarScheduleQuery &query,
				      CalendarScheduleMap &outMap);
	bool MatchesKeywordTokens(const paf::string &keyword,
				  paf::common::SharedPtr<CalendarSchedule> sched);
	int FilterMapByKeyword(const CalendarScheduleQuery &query,
			       CalendarScheduleMap &inOutMap);
	bool QueryScheduleByMonthAndUid(paf::common::SharedPtr<CalendarDbHandle> db,
					const paf::datetime::DateTime &monthDt,
					const paf::string &uid,
					const CalendarScheduleQuery &query,
					CalendarScheduleMap &outMap);
	bool QuerySchedulesByDateUidPairs(paf::common::SharedPtr<CalendarDbHandle> db,
					  const paf::vector<paf::pair<paf::datetime::DateTime, paf::string> > &pairs,
					  const CalendarScheduleQuery &query,
					  CalendarScheduleMap &outMap);
	bool CheckDateRangesOverlap(const paf::datetime::DateTime &rangeStart,
				    const paf::datetime::DateTime &rangeEnd,
				    const paf::datetime::DateTime &evStart,
				    const paf::datetime::DateTime &evEnd);
	int ExpandRecurrenceAllTypes(paf::common::SharedPtr<CalendarDbHandle> db,
				     const paf::rtc::DateTime &startDt,
				     const paf::rtc::DateTime &endDt,
				     const CalendarScheduleQuery &query,
				     CalendarScheduleMap &outMap,
				     CalendarScheduleMap &masters,
				     int maxInstances);
	int ExpandRecurrenceForMonthOrDay(paf::common::SharedPtr<CalendarDbHandle> db,
					  const paf::datetime::DateTime &targetDt,
					  const CalendarScheduleQuery &query,
					  CalendarScheduleMap &outMap);
	bool ExpandRecurrenceForSearchHits(paf::common::SharedPtr<CalendarDbHandle> db,
					   const paf::vector<paf::pair<paf::string, paf::string> > &hits,
					   const paf::datetime::DateTime &targetDt,
					   const CalendarScheduleQuery &query,
					   CalendarScheduleMap &outMap);
	paf::string GetSearchIndexTableName(const CalendarScheduleQuery &query);
	int QuerySearchIndexBefore(paf::common::SharedPtr<CalendarDbHandle> db,
				   const paf::datetime::DateTime &limitDt,
				   const CalendarScheduleQuery &query,
				   paf::vector<paf::pair<paf::string, paf::string> > &outHits);
	bool QuerySearchIndexSchedules(paf::common::SharedPtr<CalendarDbHandle> db,
				       const paf::datetime::DateTime &targetDt,
				       const CalendarScheduleQuery &query,
				       CalendarScheduleMap &outMap);
	bool QuerySearchIndexByQuery(const CalendarScheduleQuery &query,
				     CalendarScheduleMap &outMap);
	bool CollectScheduleDates(CalendarScheduleMap &schedMap,
				  CalendarDateTimeList &outDates);
	paf::string BuildFavoriteFilterClause(const CalendarScheduleQuery &query);
	int AppendLimitClause(int limit, paf::string &outSql);
	int QueryDayTimedSchedules(paf::common::SharedPtr<CalendarDbHandle> db,
				   const paf::rtc::DateTime &startDt,
				   const paf::rtc::DateTime &endDt,
				   const CalendarScheduleQuery &query,
				   CalendarScheduleMap &outMap, int maxPerDay);
	void QueryStrideSchedulesToMapForDay(paf::common::SharedPtr<CalendarDbHandle> db,
					     const paf::datetime::DateTime &dayDt,
					     const CalendarScheduleQuery &query,
					     CalendarScheduleMap &outMap);
	paf::string BuildAllDayOverlapDayClause(const paf::datetime::DateTime &dayDt);
	int QueryDayAllDaySchedules(paf::common::SharedPtr<CalendarDbHandle> db,
				    const paf::datetime::DateTime &dayDt,
				    const CalendarScheduleQuery &query,
				    CalendarScheduleMap &outMap);
	int QuerySchedulesForMonthOrDay(paf::common::SharedPtr<CalendarDbHandle> db,
					const paf::datetime::DateTime &targetDt,
					const CalendarScheduleQuery &query,
					CalendarScheduleMap &outMap);
	bool CollectMonthScheduleDatesSlice(paf::common::SharedPtr<CalendarDbHandle> db,
					    const paf::datetime::DateTime &monthDt,
					    int offset, int count,
					    const CalendarScheduleQuery &query,
					    CalendarDateTimeList &outDates);
	bool FilterAllDayBoundary(CalendarScheduleMap &inOutMap,
				  const paf::datetime::DateTime &targetDt,
				  bool includeSpanning);
	unsigned int CountMonthOrDaySchedules(paf::common::SharedPtr<CalendarDbHandle> db,
					      const paf::datetime::DateTime &targetDt,
					      const CalendarScheduleQuery &query);
	bool SearchAllScheduleDatesStandard(CalendarScheduleQuery &query);
	bool SearchAllScheduleDatesIndex(CalendarScheduleQuery &query);
	bool SearchAllScheduleDate(CalendarScheduleQuery &query);
	bool SearchAllScheduleDateCountStandard(CalendarScheduleQuery &query);
	bool SearchAllScheduleDateCount(CalendarScheduleQuery &query);
	bool QueryDayOrMonthSchedules(const CalendarScheduleQuery &query,
				      CalendarScheduleMap &outMap);
	bool QueryDayOrMonthDateCounts(CalendarScheduleQuery &query);
	bool QueryDayOrMonthHasAny(CalendarScheduleQuery &query);
	bool DispatchPreparedQuery(CalendarScheduleQuery &query,
				   CalendarScheduleMap &outMap);
	bool PrepareQueryContext(const CalendarScheduleQuery &query);
	int QueryRecurrenceSchedulesVecDirect(CalendarScheduleVec &outSchedules,
					      const CalendarScheduleQuery &query);
	int QueryAllMonthlySchedulesDirect(const CalendarScheduleQuery &query,
					   CalendarScheduleVec &outSchedules);
	int ExpandRecurrenceToVecInDb(paf::common::SharedPtr<CalendarDbHandle> db,
				      CalendarScheduleVec &outSchedules,
				      const CalendarScheduleQuery &query);
	int ExpandRecurrenceToVec(CalendarScheduleVec &outSchedules,
				  const CalendarScheduleQuery &query);
	int QueryMonthlyRangeToVecInDb(paf::common::SharedPtr<CalendarDbHandle> db,
				       CalendarScheduleVec &outSchedules,
				       const CalendarScheduleQuery &query);
	int QueryMonthlyRangeToVec(CalendarScheduleVec &outSchedules,
				   const CalendarScheduleQuery &query);
	int QueryStrideSchedulesDirect(const CalendarScheduleQuery &query,
				       CalendarScheduleVec &outSchedules);
	int CleanupExpiredNewSearch(const paf::string &cutoffCompact);
	void ParseSqlDateTimeToLocal(const paf::string &sqlStr,
				     paf::datetime::DateTime &outDt);
	void CollectDayColorsFromResult(dbutil::RowidResult &result,
					const CalendarDayQueryParam &param,
					CalendarDayColorMap &outColorMap);
	bool QueryMonthlyDayColors(paf::common::SharedPtr<CalendarDbHandle> db,
				   const CalendarDayQueryParam &param,
				   dbutil::RowidResult &outResult, bool isAllDay);
	bool CollectMonthlyDayColors(paf::common::SharedPtr<CalendarDbHandle> db,
				     const CalendarDayQueryParam &param,
				     CalendarDayColorMap &outColorMap, bool isAllDay);
	void CollectStrideDayColorsFromResult(dbutil::RowidResult &result,
					      const CalendarDayQueryParam &param,
					      CalendarDayColorMap &outColorMap);
	bool QueryStrideDetailsByUids(paf::common::SharedPtr<CalendarDbHandle> db,
				      const CalendarDayQueryParam &param,
				      const paf::string &tableName,
				      const paf::vector<paf::string> &uids,
				      dbutil::RowidResult &outResult);
	bool CollectStrideDetailsForTable(paf::common::SharedPtr<CalendarDbHandle> db,
					  const CalendarDayQueryParam &param,
					  const paf::string &tableName,
					  const paf::vector<paf::string> &uids,
					  CalendarDayColorMap &outColorMap);
	void CollectStrideDateUidPairs(dbutil::RowidResult &result,
				       paf::vector<paf::pair<paf::datetime::DateTime, paf::string> > &outPairs);
	bool QueryStrideDateRangeResult(paf::common::SharedPtr<CalendarDbHandle> db,
					const paf::rtc::DateTime &startDt,
					const paf::rtc::DateTime &endDt,
					dbutil::RowidResult &outResult);
	bool CollectStrideDayColors(paf::common::SharedPtr<CalendarDbHandle> db,
				    const CalendarDayQueryParam &param,
				    CalendarDayColorMap &outColorMap);
	bool CollectRecurrenceDayColors(paf::common::SharedPtr<CalendarDbHandle> db,
					const CalendarDayQueryParam &param,
					CalendarDayColorMap &outColorMap);

	int BindOperationColumnValue(dbutil::Value &val, paf::string &textBuf,
				     const CalendarScheduleOperation &op, int colId);
	int BuildInsertOperationSql(paf::string &sql, dbutil::Value *values,
				    paf::string *textBufs, const paf::string &tableName,
				    const CalendarScheduleOperation &op,
				    const int32_t *colIds, int colCount);
	int InsertOperationRow(paf::common::SharedPtr<CalendarDbHandle> db,
			       const CalendarScheduleOperation &op);
	int DeleteOperationRow(paf::common::SharedPtr<CalendarDbHandle> db,
			       const CalendarScheduleOperation &op);
	int ReadOperationColumnValue(const dbutil::Value &val, int colId,
				     CalendarScheduleOperation &outOp);
	int ReadOperationRecord(dbutil::RefPtr<dbutil::Record> &rec,
				const int32_t *colIds, unsigned int colCount,
				CalendarScheduleOperation &outOp);
	int ReadOperationRow(dbutil::RowidResult &result, const int32_t *colIds,
			     unsigned int colCount, int rowIndex,
			     CalendarScheduleOperation &outOp);
	int QueryOperationRows(paf::common::SharedPtr<CalendarDbHandle> db,
			       const CalendarOperationQuery &query,
			       CalendarOperationList &outList);

	int CountTableRowsByCalendarIds(paf::common::SharedPtr<CalendarDbHandle> db,
					const paf::string &tableName,
					const paf::vector<uint16_t> &calendarIds);
	bool CheckCalendarsEmptyInDb(paf::common::SharedPtr<CalendarDbHandle> db,
				     const paf::vector<uint16_t> &calendarIds);
	int CountTableScheduleRows(paf::common::SharedPtr<CalendarDbHandle> db,
				   const paf::string &tableName);
	int QueryFavoriteSearchSchedules(CalendarScheduleVec &outSchedules);
	bool QueryNextRecurrenceExceptions(paf::common::SharedPtr<CalendarDbHandle> db,
					   paf::common::SharedPtr<CalendarSchedule> master,
					   const paf::rtc::DateTime &startDt,
					   const paf::rtc::DateTime &endDt,
					   CalendarScheduleMap &outExceptions);
	bool FindNextAlarmTriggerTime(paf::common::SharedPtr<CalendarDbHandle> db,
				      paf::common::SharedPtr<CalendarSchedule> master,
				      const paf::string &triggerStr,
				      paf::datetime::DateTime &outNextTime,
				      const paf::datetime::DateTime &baseTime,
				      int isStartOnly);
	void AdvanceBaseTimeByRRule(paf::common::SharedPtr<CalendarSchedule> master,
				    paf::datetime::DateTime &inOutTime);
	int CountTableAllRows(paf::common::SharedPtr<CalendarDbHandle> db,
			      const paf::string &tableName);
	bool CheckScheduleExistsInTables(paf::common::SharedPtr<CalendarDbHandle> db,
					 const CalendarSchedule &sched,
					 const paf::vector<paf::string> &tables);
	bool CheckScheduleExistsInDb(paf::common::SharedPtr<CalendarDbHandle> db,
				     const CalendarSchedule &sched);
	int BuildDeleteTableRegistrySql(const paf::string &registryTable,
					const paf::string &tableName,
					paf::string &outSql);
	int DeleteFromTableRegistry(paf::common::SharedPtr<CalendarDbHandle> db,
				    const paf::string &tableName);
	int DropEmptyMonthlyTable(paf::common::SharedPtr<CalendarDbHandle> db,
				  const paf::string &tableName);
	int VacuumEmptyMonthlyTables();

	paf::string m_tablePrefix;			/* +0x04 (12B) */
	paf::rtc::DateTime m_queryStart;		/* +0x10 (16B) */
	paf::rtc::DateTime m_queryEnd;			/* +0x20 (16B) */
	paf::vector<paf::string> m_tableNameCache;	/* +0x30 (16B) */
	paf::rtc::Tick m_cacheTick;			/* +0x40 (8B) */
	paf::thread::Mutex m_mutex;			/* +0x48 (32B) */
};

/* Layout checks against Sony's 3.650.011-CEX binary */
typedef char CalendarDateCalcItemSizeCheck[sizeof(CalendarDateCalcItem) == 28 ? 1 : -1];
typedef char CalendarDateCalcSizeCheck[sizeof(CalendarDateCalc) == 144 ? 1 : -1];
typedef char CalendarDateTimeListSizeCheck[sizeof(CalendarDateTimeList) == 20 ? 1 : -1];
typedef char CalendarScheduleQuerySizeCheck[sizeof(CalendarScheduleQuery) == 152 ? 1 : -1];
typedef char CalendarScheduleOperationSizeCheck[sizeof(CalendarScheduleOperation) == 40 ? 1 : -1];
typedef char CalendarScheduleMapSizeCheck[sizeof(CalendarScheduleMap) == 44 ? 1 : -1];
typedef char CalendarDayPrioritySetSizeCheck[sizeof(CalendarDayPrioritySet) == 16 ? 1 : -1];
typedef char CalendarDayQueryParamSizeCheck[sizeof(CalendarDayQueryParam) == 52 ? 1 : -1];
typedef char CalendarPerfTimerSizeCheck[sizeof(CalendarPerfTimer) == 24 ? 1 : -1];
typedef char CalendarRecurrenceExpanderSizeCheck[sizeof(CalendarRecurrenceExpander) == 276 ? 1 : -1];
typedef char ScheduleDaoSqlSizeCheck[sizeof(ScheduleDaoSql) == 104 ? 1 : -1];
typedef char ScheduleSyncStateSizeCheck[sizeof(ScheduleSyncState) == 72 ? 1 : -1];
typedef char ScheduleDaoBaseSizeCheck[sizeof(ScheduleDaoBase) == 76 ? 1 : -1];
typedef char CalDavScheduleDaoSizeCheck[sizeof(CalDavScheduleDao) == 80 ? 1 : -1];
typedef char LocalScheduleDaoSizeCheck[sizeof(LocalScheduleDao) == 84 ? 1 : -1];
typedef char CalendarDaoFactorySizeCheck[sizeof(CalendarDaoFactory) == 32 ? 1 : -1];
typedef char CalDavRequestContextSizeCheck[sizeof(CalDavRequestContext) == 48 ? 1 : -1];
typedef char CalDavResourceRefSizeCheck[sizeof(CalDavResourceRef) == 36 ? 1 : -1];
typedef char ScheduleDaoSqlLocatorSizeCheck[sizeof(ScheduleDaoSqlLocator) == 8 ? 1 : -1];
typedef char ScheduleRowMapperSizeCheck[sizeof(ScheduleRowMapper) == 4 ? 1 : -1];

#endif /* CALENDAR_REVIEW_CALENDAR_SCHEDULE_DAO_H */
