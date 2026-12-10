/*
 * Sony CalendarCore Wave 3B-2 CalendarStorage proxy, implementation, and
 * storage sync types reconstructed from vs0:sys/external/libcdlg_calendar_review.suprx
 * (0x8101e5f0..0x8101e69a, 0x8103ac40..0x8103af6c, 0x8103be14..0x8104248a).
 */
#ifndef CALENDAR_REVIEW_CALENDAR_STORAGE_TYPES_H
#define CALENDAR_REVIEW_CALENDAR_STORAGE_TYPES_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <datetime/datetime.h>
#include <file/httpfile.h>
#include <rtc/rtc.h>

#include "../../photoreview_dialog/src/event_dispatcher.h"
#include "calendar_core_types.h"
#include "calendar_db_types.h"
#include "calendar_nsx_types.h"
#include "calendar_schedule_dao.h"
#include "calendar_notif_types.h"
#include "calendar_account_auth_types.h"
#include "calendar_collection_google_types.h"

/* ============================================================================
 * CalendarCollectionInitParam (56 bytes, vtable 0x8112B138)
 * ============================================================================ */

class CalendarCollectionInitParam {
public:
	CalendarCollectionInitParam(const paf::string &displayName, int64_t accountId)
		: m_displayName(displayName)
		, m_visible(true)
		, m_colorId(0)
		, m_accountId(accountId)
		, m_calendarId(0)
		, m_accountName("")
	{
	}
	virtual ~CalendarCollectionInitParam() {}

	const paf::string &GetDisplayName() const { return m_displayName; }
	bool IsVisible() const { return m_visible; }
	int64_t GetColorId() const { return m_colorId; }
	int64_t GetAccountId() const { return m_accountId; }
	uint16_t GetCalendarId() const { return m_calendarId; }
	const paf::string &GetAccountName() const { return m_accountName; }

	paf::string m_displayName;	/* +0x04 (12B) */
	bool m_visible;			/* +0x10 (1B) */
	int64_t m_colorId;		/* +0x18 (8B, 8-byte aligned) */
	int64_t m_accountId;		/* +0x20 (8B) */
	uint16_t m_calendarId;		/* +0x28 (2B) */
	paf::string m_accountName;	/* +0x2C (12B) */
};

inline CalendarCollection::CalendarCollection(const CalendarCollectionInitParam &param)
	: m_calendarId(0)
	, m_displayName(param.GetDisplayName())
	, m_visible(param.IsVisible())
	, m_readOnly(true)
	, m_color(0.0f, 0.0f, 0.0f, 0.0f)
	, m_colorId(param.GetColorId())
	, m_ctag("")
	, m_href("")
	, m_etag("")
	, m_syncVersion(param.GetAccountId())
	, m_accountName(param.GetAccountName())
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
}

/* ============================================================================
 * Storage Init, Sync Result, Auth Event, and ICS Callback Context Types
 * ============================================================================ */

struct CalendarStorageInitParam {
	CalendarStorageInitParam()
		: m_recreateDb(0)
		, m_defaultCollection()
	{
	}
	CalendarStorageInitParam(const CalendarStorageInitParam &other)
		: m_recreateDb(other.m_recreateDb)
		, m_defaultCollection(other.m_defaultCollection)
	{
	}

	int32_t GetRecreateDb() const { return m_recreateDb; }
	const CalendarCollection &GetDefaultCollection() const { return m_defaultCollection; }
	CalendarStorageInitParam Clone() const { return CalendarStorageInitParam(*this); }

	int32_t m_recreateDb;			/* +0x00 (4B) */
	CalendarCollection m_defaultCollection;	/* +0x08 (216B, 8-byte aligned) */
};

struct CalendarCoreInitParam {
	__attribute__((noinline)) CalendarCoreInitParam()
		: m_storage()
	{
	}
	CalendarCoreInitParam(const CalendarCoreInitParam &other)
		: m_storage(other.m_storage)
	{
	}
	~CalendarCoreInitParam()
	{
	}

	CalendarStorageInitParam ToStorageParam() const { return m_storage; }

	CalendarStorageInitParam m_storage;	/* +0x00 (224B) */
};

struct CollectionSyncEntry {
	int32_t action;						/* +0x00: 0=deleted, 1=unsupported-ver */
	paf::common::SharedPtr<CalendarCollection> collection;	/* +0x04 (8B) */
};
PAF_VECTOR_NOINLINE_PUSH_BACK(CollectionSyncEntry, paf::allocator<CollectionSyncEntry>)

struct CollectionSyncResult {
	CollectionSyncResult();
	~CollectionSyncResult() {}

	void AddEntry(const int32_t &action,
		      const paf::common::SharedPtr<CalendarCollection> &col);
	void PopBack() { m_entries.pop_back(); }
	void Clear() { m_entries.clear(); }
	void SetExistUnseen(bool existUnseen) { m_existUnseen = existUnseen; }

	paf::vector<CollectionSyncEntry> m_entries;	/* +0x00 (16B) */
	bool m_existUnseen;				/* +0x10 (1B) */
};

struct CalendarAuthForwardEvent {
	CalendarAuthForwardEvent()
		: result(CAL_ERR_INTERNAL)
		, accountId(0)
	{
	}

	int32_t result;		/* +0x00 (4B) */
	int64_t accountId;	/* +0x08 (8B, 8-byte aligned) */
};

struct IcsSyncFeedContext {
	uint16_t calendarId;	/* +0x00 (2B) */
	int32_t providerType;	/* +0x04 (4B) */
};

struct GoogleIcsSyncContext {
	paf::vector<GoogleCalendarEventItem> items;	/* +0x00 (16B) */
	uint16_t calendarId;				/* +0x10 (2B) */
	int32_t providerType;				/* +0x14 (4B) */
};

/* ============================================================================
 * ICalendarStorage (52 virtual slots, vtable 0x8112AEB0 / 0x8112AF88)
 * ============================================================================ */

class ICalendarStorage {
public:
	virtual ~ICalendarStorage() {}

	/* Slot 2 (+0x08) */
	virtual int Initialize(const CalendarStorageInitParam &param) = 0;
	/* Slot 3 (+0x0C) */
	virtual int Terminate() = 0;
	/* Slot 4 (+0x10) */
	virtual int ResetStorage() = 0;
	/* Slot 5 (+0x14) */
	virtual int SyncAccountSchedules(int64_t accountId, CalendarSyncParam *param) = 0;
	/* Slot 6 (+0x18) */
	virtual int SyncCollectionSchedules(uint16_t calendarId, CalendarSyncParam *param) = 0;
	/* Slot 7 (+0x1C) */
	virtual int InsertSchedules(CalendarScheduleVec *schedules) = 0;
	/* Slot 8 (+0x20) */
	virtual int UpdateSchedules(CalendarScheduleVec *schedules) = 0;
	/* Slot 9 (+0x24) */
	virtual int ReplaceSchedules(CalendarScheduleVec *schedules) = 0;
	/* Slot 10 (+0x28) */
	virtual int DeleteSchedule(CalendarSchedule *schedule, bool deleteSeries) = 0;
	/* Slot 11 (+0x2C) */
	virtual int DeleteSchedulesByAccount(int64_t accountId) = 0;
	/* Slot 12 (+0x30) */
	virtual int PrepareScheduleQuery(CalendarScheduleQuery *query, void *outResult) = 0;
	/* Slot 13 (+0x34) */
	virtual int QuerySchedules(const CalendarDateCalcItem *dateItem,
				   CalendarScheduleVec *outSchedules,
				   CalendarScheduleQuery *query) = 0;
	/* Slot 14 (+0x38) */
	virtual int QuerySchedulesDefault(CalendarScheduleVec *outSchedules) = 0;
	/* Slot 15 (+0x3C) */
	virtual int QueryRecurringCount() = 0;
	/* Slot 16 (+0x40) */
	virtual int GetCalendarIdList(void *filterSpec, void *querySpec) = 0;
	/* Slot 17 (+0x44) */
	virtual int AuthenticateAccount(ICalendarAccountInit *init, EventDispatcher *observer) = 0;
	/* Slot 18 (+0x48) */
	virtual int GetAccountById(int64_t accountId, CalendarAccount *outAccount) = 0;
	/* Slot 19 (+0x4C) */
	virtual int GetAccountByCalendarId(uint16_t calendarId, CalendarAccount *outAccount) = 0;
	/* Slot 20 (+0x50) */
	virtual int CopyAccounts(paf::vector<CalendarAccount> *outAccounts) = 0;
	/* Slot 21 (+0x54) */
	virtual int GetAccountList(CalendarAccountList *outList) = 0;
	/* Slot 22 (+0x58) */
	virtual int RefreshAccountById(int64_t accountId, const paf::string &password) = 0;
	/* Slot 23 (+0x5C) */
	virtual int DeleteAccount(int64_t accountId) = 0;
	/* Slot 24 (+0x60) */
	virtual int AddCollection(const CalendarCollectionInitParam *param) = 0;
	/* Slot 25 (+0x64) */
	virtual int DeleteSchedulesByCalendar(uint16_t calendarId) = 0;
	/* Slot 26 (+0x68) */
	virtual int DeleteCollectionsByAccount(int64_t accountId) = 0;
	/* Slot 27 (+0x6C) */
	virtual int DeleteCollectionById(uint16_t calendarId) = 0;
	/* Slot 28 (+0x70) */
	virtual int GetCollectionById(uint16_t calendarId, CalendarCollection *outCol) = 0;
	/* Slot 29 (+0x74) */
	virtual int GetCollections(paf::vector<CalendarCollection> *outCols, int32_t mode,
				   CollectionSyncResult *syncResult) = 0;
	/* Slot 30 (+0x78) */
	virtual int GetCollectionList(CalendarList *outList, int32_t mode,
				      CollectionSyncResult *syncResult) = 0;
	/* Slot 31 (+0x7C) */
	virtual int GetCollectionListByFilter(CalendarList *outList, CalendarFilter *filter) = 0;
	/* Slot 32 (+0x80) */
	virtual int UpdateCollections(paf::vector<CalendarCollectionInitParam> *params,
				      int32_t updateKind) = 0;
	/* Slot 33 (+0x84) */
	virtual int SyncAccountCollections(int64_t accountId,
					   CollectionSyncResult *syncResult) = 0;
	/* Slot 34 (+0x88) */
	virtual int UpdateChangedCollections(paf::vector<CalendarCollection> *cols,
					     int32_t updateKind) = 0;
	/* Slot 35 (+0x8C) */
	virtual int InsertIconImage(uint16_t calendarId, const void *data, SceSize size) = 0;
	/* Slot 36 (+0x90) */
	virtual bool FindIconImage(uint16_t calendarId, void **outData, SceSize *outSize) = 0;
	/* Slot 37 (+0x94) */
	virtual int DeleteIconImage(uint16_t calendarId) = 0;
	/* Slot 38 (+0x98) */
	virtual int GetIsOperatingRecommended(bool *outVal) = 0;
	/* Slot 39 (+0x9C) */
	virtual int GetIsNotifiedRecommended(bool *outVal) = 0;
	/* Slot 40 (+0xA0) */
	virtual int SetIsNotifiedRecommended(const bool *val) = 0;
	/* Slot 41 (+0xA4) */
	virtual int GetExistUnseenRecommended(bool *outVal) = 0;
	/* Slot 42 (+0xA8) */
	virtual int SetExistUnseenRecommended(const bool *val) = 0;
	/* Slot 43 (+0xAC) */
	virtual int GetCountByMode(int mode) = 0;
	/* Slot 44 (+0xB0) */
	virtual int GetIsInitFinished(bool *outVal) = 0;
	/* Slot 45 (+0xB4) */
	virtual int MarkInitFinished() = 0;
	/* Slot 46 (+0xB8) */
	virtual int InitDefaultAccountsAndCollections() = 0;
	/* Slot 47 (+0xBC) */
	virtual int ResetQueryState(const paf::string *cutoffCompact) = 0;
	/* Slot 48 (+0xC0) */
	virtual int GetFavoriteSchedules(void *queryParam, void *outSchedules, void *outInfo) = 0;
	/* Slot 49 (+0xC4) */
	virtual int GetNewSchedules(void *queryParam, void *outSchedules, void *outInfo) = 0;
	/* Slot 50 (+0xC8) */
	virtual int GetNextRecurrenceTime(const paf::string *uid,
					  const paf::string *recurrenceId,
					  paf::datetime::DateTime *outNextTime,
					  const paf::datetime::DateTime *baseTime) = 0;
	/* Slot 51 (+0xCC) */
	virtual int VacuumSchedules() = 0;
};

/* ============================================================================
 * ICalendarStorageImpl (56 virtual slots, vtable 0x8112B164 base)
 * ============================================================================ */

class ICalendarStorageImpl {
public:
	virtual ~ICalendarStorageImpl() {}

	/* Slot 2 (+0x08) */
	virtual int Initialize(const CalendarStorageInitParam &param) = 0;
	/* Slot 3 (+0x0C) */
	virtual int Terminate() = 0;
	/* Slot 4 (+0x10) */
	virtual int ResetStorage() = 0;
	/* Slot 5 (+0x14) */
	virtual int SyncAccountSchedules(int64_t accountId, CalendarSyncParam *param) = 0;
	/* Slot 6 (+0x18) */
	virtual int SyncCollectionSchedules(uint16_t calendarId, CalendarSyncParam *param) = 0;
	/* Slot 7 (+0x1C) */
	virtual int AuthenticateAccount(ICalendarAccountInit *init, EventDispatcher *observer) = 0;
	/* Slot 8 (+0x20) */
	virtual int GetAccountById(int64_t accountId, CalendarAccount *outAccount) = 0;
	/* Slot 9 (+0x24) */
	virtual int GetAccountByCalendarId(uint16_t calendarId, CalendarAccount *outAccount) = 0;
	/* Slot 10 (+0x28) */
	virtual int CopyAccounts(paf::vector<CalendarAccount> *outAccounts) = 0;
	/* Slot 11 (+0x2C) */
	virtual int GetAccountList(CalendarAccountList *outList) = 0;
	/* Slot 12 (+0x30) */
	virtual int RefreshAccountById(int64_t accountId, const paf::string &password) = 0;
	/* Slot 13 (+0x34) */
	virtual int DeleteAccount(int64_t accountId) = 0;
	/* Slot 14 (+0x38) */
	virtual int AddCollection(const CalendarCollectionInitParam *param) = 0;
	/* Slot 15 (+0x3C) */
	virtual int GetCollectionById(uint16_t calendarId, CalendarCollection *outCol) = 0;
	/* Slot 16 (+0x40) */
	virtual int GetCollections(paf::vector<CalendarCollection> *outCols, int32_t mode,
				   CollectionSyncResult *syncResult) = 0;
	/* Slot 17 (+0x44) */
	virtual int GetCollectionList(CalendarList *outList, int32_t mode,
				      CollectionSyncResult *syncResult) = 0;
	/* Slot 18 (+0x48) */
	virtual int GetCollectionListByFilter(CalendarList *outList, CalendarFilter *filter) = 0;
	/* Slot 19 (+0x4C) */
	virtual int DeleteCollectionsByAccount(int64_t accountId) = 0;
	/* Slot 20 (+0x50) */
	virtual int DeleteCollectionById(uint16_t calendarId) = 0;
	/* Slot 21 (+0x54) */
	virtual int UpdateCollections(paf::vector<CalendarCollectionInitParam> *params,
				      int32_t updateKind) = 0;
	/* Slot 22 (+0x58) */
	virtual int SyncAccountCollections(int64_t accountId,
					   CollectionSyncResult *syncResult) = 0;
	/* Slot 23 (+0x5C) */
	virtual int UpdateChangedCollections(paf::vector<CalendarCollection> *cols,
					     int32_t updateKind) = 0;
	/* Slot 24 (+0x60) */
	virtual int InsertSchedules(CalendarScheduleVec *schedules) = 0;
	/* Slot 25 (+0x64) */
	virtual int UpdateSchedules(CalendarScheduleVec *schedules) = 0;
	/* Slot 26 (+0x68) */
	virtual int ReplaceSchedules(CalendarScheduleVec *schedules) = 0;
	/* Slot 27 (+0x6C) */
	virtual int DeleteSchedule(CalendarSchedule *schedule, bool deleteSeries) = 0;
	/* Slot 28 (+0x70) */
	virtual int DeleteSchedulesByCalendar(uint16_t calendarId) = 0;
	/* Slot 29 (+0x74) */
	virtual int DeleteSchedulesByAccount(int64_t accountId) = 0;
	/* Slot 30 (+0x78) */
	virtual int PrepareScheduleQuery(CalendarScheduleQuery *query, void *outResult) = 0;
	/* Slot 31 (+0x7C) */
	virtual int QuerySchedules(const CalendarDateCalcItem *dateItem,
				   CalendarScheduleVec *outSchedules,
				   CalendarScheduleQuery *query) = 0;
	/* Slot 32 (+0x80) */
	virtual int QuerySchedulesDefault(CalendarScheduleVec *outSchedules) = 0;
	/* Slot 33 (+0x84) */
	virtual int QueryRecurringCount() = 0;
	/* Slot 34 (+0x88) */
	virtual int GetCalendarIdList(void *filterSpec, void *querySpec) = 0;
	/* Slot 35 (+0x8C) */
	virtual int InsertIconImage(uint16_t calendarId, const void *data, SceSize size) = 0;
	/* Slot 36 (+0x90) */
	virtual int FindIconImage(uint16_t calendarId, void **outData, SceSize *outSize) = 0;
	/* Slot 37 (+0x94) */
	virtual int DeleteIconImage(uint16_t calendarId) = 0;
	/* Slot 38 (+0x98) */
	virtual bool IsOperatingRecommended() = 0;
	/* Slot 39 (+0x9C) */
	virtual bool IsNotifiedRecommended() = 0;
	/* Slot 40 (+0xA0) */
	virtual int SetIsNotifiedRecommended(const bool *val) = 0;
	/* Slot 41 (+0xA4) */
	virtual bool ExistUnseenRecommended() = 0;
	/* Slot 42 (+0xA8) */
	virtual int SetExistUnseenRecommended(const bool *val) = 0;
	/* Slot 43 (+0xAC) */
	virtual int GetCountByMode(int mode) = 0;
	/* Slot 44 (+0xB0) */
	virtual int GetIsInitFinished(bool *outVal) = 0;
	/* Slot 45 (+0xB4) */
	virtual int MarkInitFinished() = 0;
	/* Slot 46 (+0xB8) */
	virtual int InitDefaultAccountsAndCollections() = 0;
	/* Slot 47 (+0xBC) */
	virtual int ResetQueryState(const paf::string *cutoffCompact) = 0;
	/* Slot 48 (+0xC0) */
	virtual int GetFavoriteSchedules(void *queryParam, void *outSchedules, void *outInfo) = 0;
	/* Slot 49 (+0xC4) */
	virtual int GetNewSchedules(void *queryParam, void *outSchedules, void *outInfo) = 0;
	/* Slot 50 (+0xC8) */
	virtual int GetNextRecurrenceTime(const paf::string *uid,
					  const paf::string *recurrenceId,
					  paf::datetime::DateTime *outNextTime,
					  const paf::datetime::DateTime *baseTime,
					  int isStartOnly) = 0;
	/* Slot 51 (+0xCC) */
	virtual int VacuumSchedules() = 0;
	/* Slot 52 (+0xD0) */
	virtual void FilterEventsBySyncWindow(
		const paf::vector<GoogleCalendarEventItem> *googleItems,
		const paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *events,
		paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *inRange,
		paf::vector<CalDavResourceRef> *outOfRangeRefs) = 0;
	/* Slot 53 (+0xD4) */
	virtual int FetchRemoteCollections(int providerType, const CalendarCollection *col,
					   paf::common::SharedPtr<paf::HttpFile> *outFile) = 0;
	/* Slot 54 (+0xD8) */
	virtual int FetchRemoteUpdates(int providerType, const CalendarCollection *col,
				       paf::vector<GoogleCalendarEventItem> *outItems) = 0;
	/* Slot 55 (+0xDC) */
	virtual bool CalcSyncWindowTicks(paf::rtc::Tick nowTick, paf::rtc::Tick *outStart,
					 paf::rtc::Tick *outEnd) = 0;
};

/* ============================================================================
 * CalendarStorageProxy (8 bytes, vtable 0x8112AF88)
 * ============================================================================ */

class CalendarStorageProxy : public ICalendarStorage {
public:
	CalendarStorageProxy();
	virtual ~CalendarStorageProxy();

	virtual int Initialize(const CalendarStorageInitParam &param);
	virtual int Terminate();
	virtual int ResetStorage();
	virtual int SyncAccountSchedules(int64_t accountId, CalendarSyncParam *param);
	virtual int SyncCollectionSchedules(uint16_t calendarId, CalendarSyncParam *param);
	virtual int InsertSchedules(CalendarScheduleVec *schedules);
	virtual int UpdateSchedules(CalendarScheduleVec *schedules);
	virtual int ReplaceSchedules(CalendarScheduleVec *schedules);
	virtual int DeleteSchedule(CalendarSchedule *schedule, bool deleteSeries);
	virtual int DeleteSchedulesByAccount(int64_t accountId);
	virtual int PrepareScheduleQuery(CalendarScheduleQuery *query, void *outResult);
	virtual int QuerySchedules(const CalendarDateCalcItem *dateItem,
				   CalendarScheduleVec *outSchedules,
				   CalendarScheduleQuery *query);
	virtual int QuerySchedulesDefault(CalendarScheduleVec *outSchedules);
	virtual int QueryRecurringCount();
	virtual int GetCalendarIdList(void *filterSpec, void *querySpec);
	virtual int AuthenticateAccount(ICalendarAccountInit *init, EventDispatcher *observer);
	virtual int GetAccountById(int64_t accountId, CalendarAccount *outAccount);
	virtual int GetAccountByCalendarId(uint16_t calendarId, CalendarAccount *outAccount);
	virtual int CopyAccounts(paf::vector<CalendarAccount> *outAccounts);
	virtual int GetAccountList(CalendarAccountList *outList);
	virtual int RefreshAccountById(int64_t accountId, const paf::string &password);
	virtual int DeleteAccount(int64_t accountId);
	virtual int AddCollection(const CalendarCollectionInitParam *param);
	virtual int DeleteSchedulesByCalendar(uint16_t calendarId);
	virtual int DeleteCollectionsByAccount(int64_t accountId);
	virtual int DeleteCollectionById(uint16_t calendarId);
	virtual int GetCollectionById(uint16_t calendarId, CalendarCollection *outCol);
	virtual int GetCollections(paf::vector<CalendarCollection> *outCols, int32_t mode,
				   CollectionSyncResult *syncResult);
	virtual int GetCollectionList(CalendarList *outList, int32_t mode,
				      CollectionSyncResult *syncResult);
	virtual int GetCollectionListByFilter(CalendarList *outList, CalendarFilter *filter);
	virtual int UpdateCollections(paf::vector<CalendarCollectionInitParam> *params,
				      int32_t updateKind);
	virtual int SyncAccountCollections(int64_t accountId,
					   CollectionSyncResult *syncResult);
	virtual int UpdateChangedCollections(paf::vector<CalendarCollection> *cols,
					     int32_t updateKind);
	virtual int InsertIconImage(uint16_t calendarId, const void *data, SceSize size);
	virtual bool FindIconImage(uint16_t calendarId, void **outData, SceSize *outSize);
	virtual int DeleteIconImage(uint16_t calendarId);
	virtual int GetIsOperatingRecommended(bool *outVal);
	virtual int GetIsNotifiedRecommended(bool *outVal);
	virtual int SetIsNotifiedRecommended(const bool *val);
	virtual int GetExistUnseenRecommended(bool *outVal);
	virtual int SetExistUnseenRecommended(const bool *val);
	virtual int GetCountByMode(int mode);
	virtual int GetIsInitFinished(bool *outVal);
	virtual int MarkInitFinished();
	virtual int InitDefaultAccountsAndCollections();
	virtual int ResetQueryState(const paf::string *cutoffCompact);
	virtual int GetFavoriteSchedules(void *queryParam, void *outSchedules, void *outInfo);
	virtual int GetNewSchedules(void *queryParam, void *outSchedules, void *outInfo);
	virtual int GetNextRecurrenceTime(const paf::string *uid,
					  const paf::string *recurrenceId,
					  paf::datetime::DateTime *outNextTime,
					  const paf::datetime::DateTime *baseTime);
	virtual int VacuumSchedules();

	ICalendarStorageImpl *m_impl;	/* +0x04 (4B) */
};

/* ============================================================================
 * CalendarStorageImpl (632 bytes, vtables 0x8112B164 / 0x8112B250 / 0x8112B260)
 * ============================================================================ */

class CalendarStorageImpl : public ICalendarStorageImpl,
			    public EventDispatcher,
			    public EventListener {
public:
	CalendarStorageImpl();
	virtual ~CalendarStorageImpl();

	virtual int Initialize(const CalendarStorageInitParam &param);
	virtual int Terminate();
	virtual int ResetStorage();
	virtual int SyncAccountSchedules(int64_t accountId, CalendarSyncParam *param);
	virtual int SyncCollectionSchedules(uint16_t calendarId, CalendarSyncParam *param);
	virtual int AuthenticateAccount(ICalendarAccountInit *init, EventDispatcher *observer);
	virtual int GetAccountById(int64_t accountId, CalendarAccount *outAccount);
	virtual int GetAccountByCalendarId(uint16_t calendarId, CalendarAccount *outAccount);
	virtual int CopyAccounts(paf::vector<CalendarAccount> *outAccounts);
	virtual int GetAccountList(CalendarAccountList *outList);
	virtual int RefreshAccountById(int64_t accountId, const paf::string &password);
	virtual int DeleteAccount(int64_t accountId);
	virtual int AddCollection(const CalendarCollectionInitParam *param);
	virtual int GetCollectionById(uint16_t calendarId, CalendarCollection *outCol);
	virtual int GetCollections(paf::vector<CalendarCollection> *outCols, int32_t mode,
				   CollectionSyncResult *syncResult);
	virtual int GetCollectionList(CalendarList *outList, int32_t mode,
				      CollectionSyncResult *syncResult);
	virtual int GetCollectionListByFilter(CalendarList *outList, CalendarFilter *filter);
	virtual int DeleteCollectionsByAccount(int64_t accountId);
	virtual int DeleteCollectionById(uint16_t calendarId);
	virtual int UpdateCollections(paf::vector<CalendarCollectionInitParam> *params,
				      int32_t updateKind);
	virtual int SyncAccountCollections(int64_t accountId,
					   CollectionSyncResult *syncResult);
	virtual int UpdateChangedCollections(paf::vector<CalendarCollection> *cols,
					     int32_t updateKind);
	virtual int InsertSchedules(CalendarScheduleVec *schedules);
	virtual int UpdateSchedules(CalendarScheduleVec *schedules);
	virtual int ReplaceSchedules(CalendarScheduleVec *schedules);
	virtual int DeleteSchedule(CalendarSchedule *schedule, bool deleteSeries);
	virtual int DeleteSchedulesByCalendar(uint16_t calendarId);
	virtual int DeleteSchedulesByAccount(int64_t accountId);
	virtual int PrepareScheduleQuery(CalendarScheduleQuery *query, void *outResult);
	virtual int QuerySchedules(const CalendarDateCalcItem *dateItem,
				   CalendarScheduleVec *outSchedules,
				   CalendarScheduleQuery *query);
	virtual int QuerySchedulesDefault(CalendarScheduleVec *outSchedules);
	virtual int QueryRecurringCount();
	virtual int GetCalendarIdList(void *filterSpec, void *querySpec);
	virtual int InsertIconImage(uint16_t calendarId, const void *data, SceSize size);
	virtual int FindIconImage(uint16_t calendarId, void **outData, SceSize *outSize);
	virtual int DeleteIconImage(uint16_t calendarId);
	virtual bool IsOperatingRecommended();
	virtual bool IsNotifiedRecommended();
	virtual int SetIsNotifiedRecommended(const bool *val);
	virtual bool ExistUnseenRecommended();
	virtual int SetExistUnseenRecommended(const bool *val);
	virtual int GetCountByMode(int mode);
	virtual int GetIsInitFinished(bool *outVal);
	virtual int MarkInitFinished();
	virtual int InitDefaultAccountsAndCollections();
	virtual int ResetQueryState(const paf::string *cutoffCompact);
	virtual int GetFavoriteSchedules(void *queryParam, void *outSchedules, void *outInfo);
	virtual int GetNewSchedules(void *queryParam, void *outSchedules, void *outInfo);
	virtual int GetNextRecurrenceTime(const paf::string *uid,
					  const paf::string *recurrenceId,
					  paf::datetime::DateTime *outNextTime,
					  const paf::datetime::DateTime *baseTime,
					  int isStartOnly);
	virtual int VacuumSchedules();
	virtual void FilterEventsBySyncWindow(
		const paf::vector<GoogleCalendarEventItem> *googleItems,
		const paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *events,
		paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *inRange,
		paf::vector<CalDavResourceRef> *outOfRangeRefs);
	virtual int FetchRemoteCollections(int providerType, const CalendarCollection *col,
					   paf::common::SharedPtr<paf::HttpFile> *outFile);
	virtual int FetchRemoteUpdates(int providerType, const CalendarCollection *col,
				       paf::vector<GoogleCalendarEventItem> *outItems);
	virtual bool CalcSyncWindowTicks(paf::rtc::Tick nowTick, paf::rtc::Tick *outStart,
					 paf::rtc::Tick *outEnd);

	/* EventListener override (vtable slot 56 + secondary thunk -0x24) */
	virtual void OnEvent(EventDispatcher *sender, int32_t event, void *arg);

private:
	int ReplaceIcon(uint16_t calendarId, const void *data, SceSize size);
	int SetIsOperatingRecommended(const bool *val);

	int OnGoogleIcsParsed(
		int status,
		const paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *events,
		GoogleIcsSyncContext *ctx);
	int OnIcsFeedParsed(
		int status,
		const paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *events,
		IcsSyncFeedContext *ctx);
	CalendarScheduleVec CollectScheduleFamily(const CalendarSchedule *sched);
	int QueryScheduleFamilyByUid(const CalendarSchedule *sched,
				     CalendarScheduleVec *outSchedules);
	int SetInitFinishedFlag(bool val);
	int ReloadCollectionCache();
	int InitDefaultCollection();
	int InsertSchedulesLocal(CalendarScheduleVec *schedules, uint32_t *outInserted);
	int UpdateSchedulesLocal(CalendarScheduleVec *schedules);
	int ReplaceSchedulesLocal(CalendarScheduleVec *schedules);
	int SyncSingleScheduleRemote(CalendarSchedule *schedule, bool allowRetry);
	int SyncSchedulesRemote(CalendarScheduleVec *schedules,
				paf::vector<uint32_t> *outFailedIndices, bool allowRetry);
	int SyncReplacedSchedulesRemote(CalendarScheduleVec *schedules);
	int ApplySyncedEventsToLocal(
		const int32_t *providerType, const uint16_t *calendarId,
		const paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *events,
		bool fullSync);
	int DeleteSyncedSchedules(const int32_t *providerType, const uint16_t *calendarId,
				  paf::vector<CalDavResourceRef> *refs,
				  const int32_t *mode);
	int SyncNonRecurringEventsToLocal(
		uint16_t calendarId,
		const paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *events,
		CalendarScheduleUpdateParam *updateParam, bool fullSync);
	int SyncCollectionSchedulesInternal(CalendarCollection *col,
					    CalendarSyncParam *syncParam, bool allowRetry);
	bool NeedsSyncByDate(const CalendarCollection *col, const paf::rtc::DateTime *curDate);
	int SyncPendingOperations(const CalendarCollection *col);
	int SyncPendingReplaceOperations(const CalendarCollection *col);
	int SyncPendingInsert(const CalendarScheduleOperation *op);
	int SyncPendingUpdate(const CalendarCollection *col,
			      const CalendarScheduleOperation *op);
	int SyncPendingDelete(const CalendarCollection *col,
			      const CalendarScheduleOperation *op);
	int QueryPendingOpSchedules(const CalendarScheduleOperation *op,
				    CalendarScheduleVec *outSchedules);
	int SyncCalDavBatch(const CalendarAccount *account, const CalendarCollection *col,
			    const CalendarSyncParam *syncParam,
			    paf::vector<CalDavResourceRef> *refs);
	int SyncIcsFeedStream(const CalendarAccount *account, const CalendarCollection *col,
			      paf::common::SharedPtr<paf::HttpFile> httpFile);
	int SyncGoogleFeedStream(const CalendarAccount *account, const CalendarCollection *col,
				 paf::common::SharedPtr<paf::HttpFile> httpFile,
				 const paf::vector<GoogleCalendarEventItem> *googleItems);
	void BuildGoogleCancelRefs(paf::vector<GoogleCalendarEventItem> *items,
				   paf::vector<CalDavResourceRef> *outRefs);
	bool EndsWith(const paf::string &str, const paf::string &suffix);
	void ClassifyEventsByRange(
		const paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *events,
		const paf::vector<GoogleCalendarEventItem> *googleItems,
		const paf::rtc::Tick &startTick, const paf::rtc::Tick &endTick,
		paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *inRange,
		paf::vector<CalDavResourceRef> *outOfRangeRefs);
	bool MatchesGoogleUpdateItem(const IcsParsedEvent *ev,
				     const paf::vector<GoogleCalendarEventItem> *items);
	paf::string FormatEventRecurrenceId(const IcsParsedEvent *ev);
	int ResolveScheduleOwner(const CalendarSchedule *schedule, CalendarCollection *outCol,
				 CalendarAccount *outAccount);
	IScheduleDao *GetScheduleDaoForAccount(const CalendarAccount *account);
	int UpdateCollectionCache(uint16_t calendarId, const CalendarCollection *col,
				  int32_t updateKind);
	bool HasCollectionInCache(const CalendarCollection *col);
	bool HasCollectionIdInCache(uint16_t calendarId);
	int ApplyRecurringEventsToLocal(
		uint16_t calendarId,
		paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *events,
		CalendarScheduleUpdateParam *updateParam);
	int QueryRangeSchedules(const CalendarDateCalcItem *startItem,
				const CalendarDateCalcItem *endItem,
				CalendarScheduleVec *outSchedules,
				CalendarScheduleQuery *query, int32_t expandMode);
	int SplitFilterSchedules(CalendarScheduleVec *src,
				 CalendarScheduleVec *nonRecurring,
				 CalendarScheduleVec *recurring);
	int SplitEventsByRecurrence(
		paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *src,
		paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *nonRecurring,
		paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *recurring);
	int SyncRemoteCollections(bool syncAllAccounts, int64_t accountId,
				  CollectionSyncResult *syncResult, bool allowRetry);
	int ReconcileRemoteCollections(paf::vector<CalendarCollection> *remoteCols,
				       CollectionSyncResult *syncResult);
	int CollectRecommendedCollections(paf::vector<CalendarCollection> *outCols);
	int UpdateCollectionInternal(CalendarCollection *col, int32_t updateKind);
	int InsertCollectionInternal(CalendarCollection *col);
	int DeleteCollectionInternal(const paf::vector<CalendarCollection>::iterator &it);
	int FindCollectionMatch(paf::vector<CalendarCollection> *cols,
				const CalendarCollection *target, int64_t *outIndex);
	bool IsRecommendedCalendar(uint16_t calendarId);
	uint32_t GetMaxScheduleLimit(bool isRecommended);
	paf::vector<uint16_t> GetCalendarIdsByRecommended(bool isRecommended);
	CalendarSyncBatchLimit BuildSyncBatchLimit(bool isRecommended);

	void HandleAuthEvent(int32_t event, void *arg);
	bool BuildNotificationRecord(const CalendarSchedule *sched,
				     CalendarNotificationRecord *outRec, bool convertToLocal);
	int RegisterScheduleNotification(const CalendarNotificationRecord &rec);
	int DeleteScheduleNotification(const paf::string &uid, const paf::string &recurrenceId);
	int DeleteCalendarNotifications(uint16_t calendarId);
	int UpdateScheduleNotification(const CalendarNotificationRecord &rec);
	int SetNotificationCalendarAvailable(uint16_t calendarId, bool visible);
	void SyncScheduleNotification(const CalendarSchedule *sched, bool isUpdate);
	void GetSyncDateRange(CalendarSyncParam *syncParam);
	bool FilterBySwVersion(paf::vector<CalendarCollection> srcCols,
			       paf::vector<CalendarCollection> *supportedCols,
			       paf::vector<CalendarCollection> *unsupportedCols);
	bool CompareVersionStrings(const paf::string &verA, const paf::string &verB,
				   int32_t *outCmp);
	IScheduleDao *GetLocalScheduleDao();
	bool IsCalendarEmpty(const uint16_t *calendarId);

	CalendarStorageInitParam m_initParam;		/* +0x28 (224B) */
	ICalendarAccountAuth *m_accountAuth;		/* +0x108 (4B) */
	EventDispatcher *m_authObserver;		/* +0x10C (4B) */
	EventDispatcher *m_authDispatcher;		/* +0x110 (4B) */
	CalendarSchedule m_reservedSchedule;		/* +0x114 (272B) */
	CalendarScheduleVec *m_lastQueryOutput;		/* +0x224 (4B) */
	CalendarSyncPolicyHelper *m_syncPolicy;		/* +0x228 (4B) */
	INotificationService *m_notifService;		/* +0x22C (4B) */
	CalendarCollectionCacheManager m_collectionCache;/* +0x230 (56B) */
	paf::vector<CalDavResourceRef> m_syncedFeedRefs;/* +0x268 (16B) */
};

/* ============================================================================
 * CalendarCoreProxy (8 bytes, vtable 0x8112AA98) &
 * CalendarCoreImpl (48 bytes, vtable 0x8112ACD4)
 * ============================================================================ */

class CalendarCoreProxy : public CalendarCore {
public:
	CalendarCoreProxy();
	virtual ~CalendarCoreProxy();

	virtual int Initialize(const CalendarCoreInitParam &param);
	virtual int Terminate();
	virtual int ResetStorage();
	virtual int SyncAllAccounts(paf::vector<int64_t> *outFailedAccountIds,
				    CollectionSyncResult *syncResult);
	virtual int SyncAccountSchedules(int64_t accountId, CalendarSyncParam *param);
	virtual int SyncCollectionSchedules(uint16_t calendarId, CalendarSyncParam *param);
	virtual int AuthenticateAccount(ICalendarAccountInit *init, EventDispatcher *observer);
	virtual int GetAccountById(int64_t accountId, CalendarAccount *outAccount);
	virtual int GetAccountByCalendarId(uint16_t calendarId, CalendarAccount *outAccount);
	virtual int CopyAccounts(paf::vector<CalendarAccount> *outAccounts);
	virtual int GetAccountList(CalendarAccountList *outList);
	virtual int RefreshAccountById(int64_t accountId, const paf::string &password);
	virtual int DeleteAccount(int64_t accountId);
	virtual bool HasCollections();
	virtual int GetIsOperatingRecommended(bool *outVal);
	virtual int GetIsNotifiedRecommended(bool *outVal);
	virtual int SetIsNotifiedRecommended(bool val);
	virtual int GetExistUnseenRecommended(bool *outVal);
	virtual int SetExistUnseenRecommended(const bool *val);
	virtual int AddCollection(const CalendarCollectionInitParam *param);
	virtual int DeleteCollectionById(uint16_t calendarId);
	virtual int GetCollections(paf::vector<CalendarCollection> *outCols, int32_t mode,
				   CollectionSyncResult *syncResult);
	virtual int GetCollectionList(CalendarList *outList, int32_t mode,
				      CollectionSyncResult *syncResult);
	virtual int GetCollectionListByFilter(CalendarList *outList, CalendarFilter *filter);
	virtual int GetCollectionById(uint16_t calendarId, CalendarCollection *outCol);
	virtual int UpdateCollections(paf::vector<CalendarCollectionInitParam> *params,
				      int32_t updateKind);
	virtual int SyncAccountCollections(int64_t accountId);
	virtual int UpdateChangedCollections(paf::vector<CalendarCollection> *cols,
					     int32_t updateKind);
	virtual int UpdateRecommendedCollection(CalendarCollection *col);
	virtual int InsertSchedules(CalendarScheduleVec *schedules);
	virtual int UpdateSchedules(CalendarScheduleVec *schedules);
	virtual int ReplaceSchedules(CalendarScheduleVec *schedules);
	virtual int UpdateSingleSchedule(const CalendarSchedule &schedule);
	virtual int DeleteSchedule(CalendarSchedule *schedule);
	virtual int DeleteSchedulesByCalendar(uint16_t calendarId);
	virtual int PrepareScheduleQuery(CalendarScheduleQuery *query, void *outResult);
	virtual int QuerySchedules(const CalendarDateCalcItem *dateItem,
				   CalendarScheduleVec *outSchedules,
				   CalendarScheduleQuery *query);
	virtual int QuerySchedulesDefault(CalendarScheduleVec *outSchedules);
	virtual int QueryUpcomingSchedules(const paf::rtc::DateTime *baseDate,
					   int32_t accountFilter, void *outResult);
	virtual int QueryRecurringCount();
	virtual int GetCalendarIdList(void *filterSpec, void *querySpec);
	virtual int InsertIconImage(uint16_t calendarId, const void *data, SceSize size);
	virtual int FindIconImage(uint16_t calendarId, void **outData, SceSize *outSize);
	virtual int DeleteIconImage(uint16_t calendarId);
	virtual int GetCountByMode(int mode);
	virtual int GetIsInitFinished(bool *outVal);
	virtual int MarkInitFinished();
	virtual int InitDefaultAccountsAndCollections();
	virtual int ResetQueryState(const paf::string *cutoffCompact);
	virtual int GetFavoriteSchedules(void *queryParam, void *outSchedules,
					 CalendarScheduleQuery *query);
	virtual int GetNewSchedules(void *queryParam, void *outSchedules,
				    CalendarScheduleQuery *query);
	virtual int GetNextRecurrenceTime(const paf::string &scheduleUid,
					  const paf::string &recurrenceId,
					  paf::datetime::DateTime &outNextTime,
					  const paf::datetime::DateTime &baseTime);
	virtual int CheckAppAuthInfo();
	virtual void SendScheduleEventLog(const CalendarSchedule *schedule,
					  const paf::string &titleId);
	virtual bool FlushPendingLogs();
	virtual int VacuumSchedules();

	ICalendarCoreImpl *m_impl;	/* +0x04 (4B) */
};

class CalendarCoreObserver {
public:
	virtual ~CalendarCoreObserver() {}
};

class CalendarCoreImpl : public ICalendarCoreImpl {
public:
	CalendarCoreImpl();
	virtual ~CalendarCoreImpl();

	virtual int Initialize(const CalendarCoreInitParam &param);
	virtual int Terminate();
	virtual int ResetStorage();
	virtual int SyncAllAccounts(paf::vector<int64_t> *outFailedAccountIds,
				    CollectionSyncResult *syncResult);
	virtual int SyncAccountSchedules(int64_t accountId, CalendarSyncParam *param);
	virtual int SyncCollectionSchedules(uint16_t calendarId, CalendarSyncParam *param);
	virtual int AuthenticateAccount(ICalendarAccountInit *init, EventDispatcher *observer);
	virtual int GetAccountById(int64_t accountId, CalendarAccount *outAccount);
	virtual int GetAccountByCalendarId(uint16_t calendarId, CalendarAccount *outAccount);
	virtual int CopyAccounts(paf::vector<CalendarAccount> *outAccounts);
	virtual int GetAccountList(CalendarAccountList *outList);
	virtual bool HasCollections();
	virtual int GetIsOperatingRecommended(bool *outVal);
	virtual int GetIsNotifiedRecommended(bool *outVal);
	virtual int SetIsNotifiedRecommended(bool val);
	virtual int GetExistUnseenRecommended(bool *outVal);
	virtual int SetExistUnseenRecommended(const bool *val);
	virtual int SyncAccountCollections(int64_t accountId);
	virtual int GetCollections(paf::vector<CalendarCollection> *outCols, int32_t mode,
				   CollectionSyncResult *syncResult);
	virtual int GetCollectionList(CalendarList *outList, int32_t mode,
				      CollectionSyncResult *syncResult);
	virtual int GetCollectionListByFilter(CalendarList *outList, CalendarFilter *filter);
	virtual int GetCollectionById(uint16_t calendarId, CalendarCollection *outCol);
	virtual int UpdateCollections(paf::vector<CalendarCollectionInitParam> *params,
				      int32_t updateKind);
	virtual int UpdateChangedCollections(paf::vector<CalendarCollection> *cols,
					     int32_t updateKind);
	virtual int UpdateRecommendedCollection(CalendarCollection *col);
	virtual int RefreshAccountById(int64_t accountId, const paf::string &password);
	virtual int DeleteAccount(int64_t accountId);
	virtual int AddCollection(const CalendarCollectionInitParam *param);
	virtual int DeleteCollectionById(uint16_t calendarId);
	virtual int InsertSchedules(CalendarScheduleVec *schedules);
	virtual int UpdateSchedules(CalendarScheduleVec *schedules);
	virtual int ReplaceSchedules(CalendarScheduleVec *schedules);
	virtual int UpdateSingleSchedule(const CalendarSchedule &schedule);
	virtual int DeleteSchedule(CalendarSchedule *schedule);
	virtual int DeleteSchedulesByCalendar(uint16_t calendarId);
	virtual int PrepareScheduleQuery(CalendarScheduleQuery *query, void *outResult);
	virtual int QuerySchedules(const CalendarDateCalcItem *dateItem,
				   CalendarScheduleVec *outSchedules,
				   CalendarScheduleQuery *query);
	virtual int QuerySchedulesDefault(CalendarScheduleVec *outSchedules);
	virtual int QueryUpcomingSchedules(const paf::rtc::DateTime *baseDate,
					   int32_t accountFilter, void *outResult);
	virtual int QueryRecurringCount();
	virtual int GetCalendarIdList(void *filterSpec, void *querySpec);
	virtual int InsertIconImage(uint16_t calendarId, const void *data, SceSize size);
	virtual int FindIconImage(uint16_t calendarId, void **outData, SceSize *outSize);
	virtual int DeleteIconImage(uint16_t calendarId);
	virtual int GetCountByMode(int mode);
	virtual int GetIsInitFinished(bool *outVal);
	virtual int MarkInitFinished();
	virtual int InitDefaultAccountsAndCollections();
	virtual int ResetQueryState(const paf::string *cutoffCompact);
	virtual int GetFavoriteSchedules(void *queryParam, void *outSchedules,
					 CalendarScheduleQuery *query);
	virtual int GetNewSchedules(void *queryParam, void *outSchedules,
				    CalendarScheduleQuery *query);
	virtual int GetNextRecurrenceTime(const paf::string &scheduleUid,
					  const paf::string &recurrenceId,
					  paf::datetime::DateTime &outNextTime,
					  const paf::datetime::DateTime &baseTime);
	virtual int CheckAppAuthInfo();
	virtual void SendScheduleEventLog(const CalendarSchedule *schedule,
					  const paf::string &titleId);
	virtual bool FlushPendingLogs();
	virtual int VacuumSchedules();

private:
	void PopulateVisibleCalendarIds(CalendarScheduleQuery *query);
	bool ShouldExcludeCollection(const CalendarScheduleQuery *query,
				     const CalendarCollection *col);
	void SendCollectionVisibilityLog(const CalendarCollection *col);
	bool IsNetworkFatalError(int err);

	paf::vector<CalendarCoreObserver *> m_observers;	/* +0x04 (16B) */
	paf::vector<ScheduleSyncState> m_pendingSyncStates;	/* +0x14 (16B) */
	ICalendarStorage *m_storage;				/* +0x24 (4B) */
	int32_t m_reserved;					/* +0x28 (4B) */
	ICalendarAccountService *m_accountService;		/* +0x2C (4B) */
};

/* Layout verification checks against Sony's 3.650.011-CEX binary */
typedef char CalendarCollectionInitParamSizeCheck[sizeof(CalendarCollectionInitParam) == 56 ? 1 : -1];
typedef char CalendarStorageInitParamSizeCheck[sizeof(CalendarStorageInitParam) == 224 ? 1 : -1];
typedef char CollectionSyncEntrySizeCheck[sizeof(CollectionSyncEntry) == 12 ? 1 : -1];
typedef char CollectionSyncResultSizeCheck[sizeof(CollectionSyncResult) == 20 ? 1 : -1];
typedef char CalendarAuthForwardEventSizeCheck[sizeof(CalendarAuthForwardEvent) == 16 ? 1 : -1];
typedef char IcsSyncFeedContextSizeCheck[sizeof(IcsSyncFeedContext) == 8 ? 1 : -1];
typedef char GoogleIcsSyncContextSizeCheck[sizeof(GoogleIcsSyncContext) == 24 ? 1 : -1];
typedef char CalendarStorageProxySizeCheck[sizeof(CalendarStorageProxy) == 8 ? 1 : -1];
typedef char CalendarStorageImplSizeCheck[sizeof(CalendarStorageImpl) == 632 ? 1 : -1];
typedef char CalendarCoreProxySizeCheck[sizeof(CalendarCoreProxy) == 8 ? 1 : -1];
typedef char CalendarCoreImplSizeCheck[sizeof(CalendarCoreImpl) == 48 ? 1 : -1];

#endif /* CALENDAR_REVIEW_CALENDAR_STORAGE_TYPES_H */
