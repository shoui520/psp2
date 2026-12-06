/*
 * SceCalendarDialogPlugin (vs0:sys/external/libcdlg_calendar_review.suprx):
 * shared data structures, error codes, RCO resource hashes, and external
 * library declarations across the calendar review dialog, iCalendar bridge,
 * CalDAV/Google/NSX sync engine, calendar.db SQLite DAO, and NP utility layer.
 */
#ifndef CALREV_COMMON_H
#define CALREV_COMMON_H

#include <stddef.h>
#include <stdint.h>
#include <std/stdio.h>
#include <scetypes.h>
#include <sceerror.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <rtc.h>
#include <np/np_lookup.h>

extern "C" {

/* libicalss (vs0:vsh/common/libicalss.suprx) */
void *icalset_new(int kind, const char *dsn, void *options);
void *icalset_get_first_component(void *set);
void *icalset_get_next_component(void *set);
void icalset_free(void *set);

/* SceDbrecoveryUtility */
SceInt32 SceDbrecoveryUtility_4AB1DAA9(const void *param);

/* SceAppUtilWebBrowserCBLimited & SceAppUtil */
SceInt32 SceAppUtilWebBrowserCBLimited_3ED8F841(const void *param);
SceInt32 sceAppUtilAppEventParseWebBrowser(const void *eventParam, void *outParam);

/* SceNpManager hashed internal calls */
SceInt32 sceNpInit(const void *param);
SceInt32 sceNpTerm(void);
SceInt32 sceNpManagerGetCachedParam(SceInt32 paramId, void *buf, SceSize size);
SceInt32 SceNpManager_27112D01(void *arg);
SceInt32 SceNpManager_96534006(void *arg);
SceInt32 SceNpManager_CFAEB050(void *arg, SceSize size);
SceInt32 SceNpManager_D1D191FB(void *arg);
SceInt32 SceNpManager_E41932D4(void *arg);
SceInt32 SceNpManager_FAEA7A73(void *arg);

/* SceRegMgr / SceRegMgrForGame / SceRegMgrService */
SceInt32 sceRegMgrSystemParamGetInt(SceInt32 id, SceInt32 *outVal);
SceInt32 sceRegMgrGetKeyInt(const char *category, const char *name, SceInt32 *outVal);
SceInt32 sceRegMgrSetKeyInt(const char *category, const char *name, SceInt32 val);
SceInt32 sceRegMgrGetKeyStr(const char *category, const char *name, char *buf, SceSize size);
SceInt32 sceRegMgrRegisterCallback(SceInt32 num, void *cb, void *arg);
SceInt32 sceRegMgrAddRegistryCallback(const char *category, SceInt32 flags);
SceInt32 sceRegMgrStartCallback(void);
SceInt32 sceRegMgrSrvGetRegion(SceInt32 *outRegion);

/* SceVshBridge */
SceInt32 _vshSblSsGenerateAppKey(void *keyBuf, SceSize keySize, SceInt32 type);
SceInt32 _vshAppMgrSystemParamDateTimeSetConf(SceInt32 param, SceInt32 val);
SceInt32 _vshRtcSetCurrentTick(const SceRtcTick *tick);
SceInt32 vshRtcSetConf(SceInt32 conf, SceInt32 val);

} /* extern "C" */

namespace calrev {

/* Authentic Calendar Core / Dialog / DB / Sync / NP error codes */
enum CalendarErrorCode {
	kErrDbInvalidState        = (int)0x80103103u,
	kErrDbNotFound            = (int)0x80103104u,
	kErrDbSqliteBusy          = (int)0x80103205u,
	kErrTriggerNotRegistered  = (int)0x80103620u,

	kErrCalCoreInternal       = (int)0x80108601u,
	kErrCalCoreCanceled       = (int)0x80108602u,
	kErrCalCoreNoMem          = (int)0x80108604u,
	kErrCalCoreInvalidState   = (int)0x80108607u,
	kErrCalCoreUnsupported    = (int)0x80108608u,
	kErrCalCoreAccountDup     = (int)0x8010860Bu,
	kErrCalCoreAccountLimit   = (int)0x8010860Cu,
	kErrCalCoreAccountMissing = (int)0x8010860Du,
	kErrCalCoreDbLocked       = (int)0x8010860Eu,
	kErrCalCoreInvalidArg     = (int)0x80108613u,
	kErrCalCoreAuthRequired   = (int)0x80108617u,
	kErrCalCoreDbQuery        = (int)0x80108618u,
	kErrCalCoreAuthExpired    = (int)0x80108619u,
	kErrCalCoreHttpFailed     = (int)0x8010861Au,
	kErrCalCoreNoCalendar     = (int)0x8010861Bu,
	kErrCalCoreTriggerFailed  = (int)0x8010861Du,
	kErrCalCoreNotFound       = (int)0x80108620u,
	kErrCalCoreAlreadyExists  = (int)0x80108621u,
	kErrCalCoreDbSchema       = (int)0x80108630u,
	kErrCalCoreDbCorrupt      = (int)0x80108631u,
	kErrCalCoreIcalFormat     = (int)0x80108640u,
	kErrCalCoreLogOverflow    = (int)0x80108650u,
	kErrCalCoreNsxParse       = (int)0x80108651u,
	kErrCalCoreScheduleLimit  = (int)0x80108660u,
	kErrCalCoreSyncBusy       = (int)0x80108661u,
	kErrCalCoreSyncConflict   = (int)0x80108662u,
	kErrCalCoreHttpTimeout    = (int)0x80108665u,
	kErrCalCoreOAuthDenied    = (int)0x80108670u,
	kErrCalCoreNetwork        = (int)0x80108671u,
	kErrCalCoreOAuthToken     = (int)0x80108672u,
	kErrCalCoreOAuthRefresh   = (int)0x80108673u,
	kErrCalCoreOAuthUserInfo  = (int)0x80108674u,
	kErrCalCoreOAuthCallback  = (int)0x80108675u,
	kErrCalCoreSyncAborted    = (int)0x80108680u,
	kErrCalCoreIcsInvalid     = (int)0x80108681u,
	kErrCalCoreIcsNoVEvent    = (int)0x80108682u,
	kErrCalCoreRecurrenceFull = (int)0x80108685u,
	kErrCalCoreIcsTooLarge    = (int)0x80108686u,
	kErrCalCoreAccountInvalid = (int)0x80108690u,
	kErrCalCoreDateRange      = (int)0x801086A0u,
	kErrCalCoreReadOnly       = (int)0x801086A1u,
	kErrCalCoreAccountSyncErr = (int)0x801086B0u,

	kErrCalDlgInvalidParam    = (int)0x80108903u,
	kErrCalDlgNoCalendar      = (int)0x80108904u,
	kErrCalDlgFull            = (int)0x80108905u,
	kErrCalDlgParseFailed     = (int)0x80108906u,
	kErrCalDlgRegisterFailed  = (int)0x80108907u,
	kErrCalDlgNoWorkMem       = (int)0x801089A0u,
	kErrCalDlgApiName         = (int)0x801089A1u,

	kErrHttpConnClosed        = (int)0x80431067u,
	kErrHttpSslVerify         = (int)0x80431068u,
	kErrHttpNoMem             = (int)0x80436003u,
	kErrSha1Invalid           = (int)0x80480301u,
	kErrVshBridgeInvalid      = (int)0x80488101u,
	kErrVshBridgeFailed       = (int)0x80488102u,

	kErrNpLookupAlreadyInit   = (int)0x80550701u,
	kErrNpLookupNotInit       = (int)0x80550702u,
	kErrNpLookupNoMem         = (int)0x80550703u,
	kErrNpLookupInvalidArg    = (int)0x80550704u,
	kErrNpLookupNotFound      = (int)0x80550707u,
	kErrNpLookupAborted       = (int)0x8055070Cu,
	kErrNpLookupTimeout       = (int)0x80550711u,
	kErrNpLookupBusy          = (int)0x80550715u,

	kErrPafInvalidArg         = (int)0x80AF4101u,
	kErrPafHttpCanceled       = (int)0x80AF50B1u,
	kErrPafHttpTimeout        = (int)0x80AF50B4u
};

/* Calendar provider types (tbl_calendar_account.provider_type) */
enum CalendarProviderType {
	kProviderLocalVita = 0,
	kProviderGoogle    = 1,
	kProviderNsxFeed   = 2,
	kProviderCalDav    = 3
};

struct CalendarAccount {
	SceInt64 id;
	SceInt32 providerType;
	paf::string path;
	paf::string user;
	paf::string domain;
	paf::string authToken;
	paf::string refreshToken;

	CalendarAccount() : id(0), providerType(kProviderLocalVita) {}
};

struct CalendarCollection {
	SceInt64 calendarId;
	SceInt64 accountId;
	paf::string displayName;
	paf::string description;
	paf::string colorHex;
	paf::string ctag;
	paf::string href;
	SceInt32 sortOrder;
	bool editable;
	bool visible;

	CalendarCollection()
		: calendarId(0), accountId(0), colorHex("#FFFFFFFF"),
		  sortOrder(0), editable(true), visible(true) {}
};

struct CalendarAlarm {
	SceInt64 reminderId;
	SceInt64 calendarId;
	paf::string scheduleUid;
	paf::string recurrenceId;
	paf::string action;
	paf::string description;
	paf::string summary;
	paf::string trigger;
	SceInt64 reminderTime;
	SceInt32 timeOffset;
	bool recurrence;
	bool available;

	CalendarAlarm()
		: reminderId(0), calendarId(0), action("DISPLAY"),
		  reminderTime(0), timeOffset(0), recurrence(false), available(true) {}
};

struct CalendarFriendInfo {
	SceInt64 friendId;
	paf::string onlineId;
	paf::string avatarUrl;

	CalendarFriendInfo() : friendId(0) {}
};

struct CalendarSchedule {
	SceInt64 scheduleId;
	SceInt64 calendarId;
	paf::string uid;
	paf::string recurrenceId;
	paf::string resourceName;
	paf::string etag;
	paf::string summary;
	paf::string description;
	paf::string location;
	paf::string dtStamp;
	paf::string dtStart;
	paf::string dtEnd;
	paf::string tzid;
	paf::string rrule;
	paf::string exdate;
	paf::string status;
	paf::string organizer;
	paf::string transp;
	paf::string lastModified;
	paf::string created;
	paf::string resources;
	paf::string sceTitleId;
	paf::string sceContentId;
	paf::string sceProductId;
	paf::string sceCategoryId;
	paf::string sceImageUrl;
	paf::string sceImageUrl1;
	paf::string sceImageUrl2;
	paf::string sceImageUrl3;
	paf::string xId;
	paf::string xOnlineId;
	paf::vector<paf::string> attendees;
	paf::vector<CalendarAlarm> alarms;
	SceInt32 sequence;
	SceInt32 summerTimeOffset;
	SceInt32 version;
	bool favorite;
	bool allDay;

	CalendarSchedule()
		: scheduleId(0), calendarId(0), dtStart("19700101T000000"),
		  dtEnd("19700101T000000"), sequence(0), summerTimeOffset(0),
		  version(1), favorite(false), allDay(false) {}
};

struct CalendarNsxEntry {
	paf::string materialId;
	paf::string name;
	paf::string desc;
	paf::string owner;
	paf::string url;
	paf::string country;
	paf::string lang;
	paf::string target;
	paf::string lastModified;
	paf::string untilDate;
	SceInt32 ageLimit;
	SceInt32 unratedAgeLimit;

	CalendarNsxEntry() : ageLimit(0), unratedAgeLimit(0) {}
};

/* Cross-TU interfaces */

/* calrev_ui_pages.cpp */
SceInt32 UiInitializePages(paf::Plugin *plugin);
void UiTerminatePages();
SceInt32 UiShowReviewForSchedule(paf::Plugin *plugin, const CalendarSchedule &schedule,
				 const paf::vector<CalendarCollection> &calendars,
				 SceInt64 *outSelectedCalId);
SceInt32 UiShowScheduleList(paf::Plugin *plugin,
			    const paf::vector<CalendarSchedule> &schedules);
SceInt32 UiShowErrorDialog(paf::Plugin *plugin, SceInt32 errCode);
SceInt32 UiEnqueueIcsParserJob(const char *icsData, SceSize icsSize,
			       CalendarSchedule *outSchedule);
SceInt32 UiEnqueueReadCalendarListJob(paf::vector<CalendarCollection> *outCalendars);
SceInt32 UiEnqueueRegisterScheduleJob(SceInt64 calendarId, const CalendarSchedule &schedule);

/* calrev_ical_bridge.cpp */
SceInt32 LoadLibicalModules();
void UnloadLibicalModules();
SceInt32 ReadDateRegistrySettings(SceInt32 *outDateFmt, SceInt32 *outTimeFmt,
				  SceInt32 *outTzOffset, SceInt32 *outSummerTime,
				  SceInt32 *outAutoSummer);
SceInt32 ReadNpCountryAndLang(paf::string &outCountry, paf::string &outLang);
SceInt32 ParseIcsBuffer(const char *icsData, SceSize icsSize,
			paf::vector<CalendarSchedule> *outSchedules);
SceInt32 ParseIcsFileViaLibicalss(const char *icsPath,
				  paf::vector<CalendarSchedule> *outSchedules);
SceInt32 SerializeScheduleToIcs(const CalendarSchedule &sched, bool includeVCalendar,
				paf::string &outIcs);
SceInt32 FormatDateTimeString(const SceDateTime *dt, bool dateOnly, paf::string &outStr);
SceInt32 ValidateScheduleDateRange(const CalendarSchedule &sched);
SceInt32 NormalizeTimeZoneId(const paf::string &inTzid, paf::string &outTzid);

/* calrev_database.cpp */
SceInt32 DbOpenCalendarDatabase();
void DbCloseCalendarDatabase();
SceInt32 DbEnsureAllSchemas();
SceInt32 DbGetCalendarIdList(paf::vector<CalendarCollection> *outCalendars);
SceInt32 DbInsertAccount(const CalendarAccount &acct, SceInt64 *outId);
SceInt32 DbGetAccountById(SceInt64 id, CalendarAccount *outAcct);
SceInt32 DbUpsertCollection(const CalendarCollection &col, SceInt64 *outCalId);
SceInt32 DbInsertSchedule(SceInt64 calendarId, const CalendarSchedule &sched,
			  SceInt64 *outSchedId);
SceInt32 DbUpdateSchedule(SceInt64 calendarId, const CalendarSchedule &sched);
SceInt32 DbDeleteSchedule(SceInt64 calendarId, const paf::string &uid);
SceInt32 DbGetScheduleByDateRange(SceInt64 calendarId, const paf::string &minDate,
				  const paf::string &maxDate,
				  paf::vector<CalendarSchedule> *outSchedules);
SceInt32 DbSearchAllScheduleDate(const paf::string &keyword, const paf::string &minDate,
				 const paf::string &maxDate, bool favoriteOnly,
				 SceInt32 limit,
				 paf::vector<CalendarSchedule> *outSchedules);
SceInt32 DbSearchAllScheduleDateCount(const paf::string &keyword, const paf::string &minDate,
				      const paf::string &maxDate, bool favoriteOnly,
				      SceInt32 *outCount);
SceInt32 DbRegisterAlarmRecord(const CalendarAlarm &alarm);
SceInt32 DbDeleteAlarmRecord(const paf::string &scheduleUid);
SceInt32 DbUpsertFriendInfo(const CalendarFriendInfo &info, SceInt64 *outFriendId);
SceInt32 DbLinkFriendToSchedule(SceInt64 friendId, SceInt64 scheduleId);
SceInt32 DbSaveIconImage(SceInt64 id, const void *blob, SceSize size);
SceInt32 DbLoadIconImage(SceInt64 id, paf::string &outBlob);
SceInt32 DbGetAppStateFlag(const char *key, SceInt32 *outVal);
SceInt32 DbSetAppStateFlag(const char *key, SceInt32 val);
SceInt32 DbVerifyOrRecoverDatabase();

/* calrev_sync_caldav.cpp */
SceInt32 SyncInitialize();
void SyncTerminate();
SceInt32 SyncBuildOAuthAuthUrl(const char *regionCode, paf::string &outUrl);
SceInt32 SyncExchangeOAuthCode(const char *regionCode, const char *authCode,
			       paf::string &outAccessToken, paf::string &outRefreshToken);
SceInt32 SyncRefreshOAuthToken(const char *regionCode, const char *refreshToken,
			       paf::string &outAccessToken);
SceInt32 SyncFetchOAuthUserEmail(const char *accessToken, paf::string &outEmail);
SceInt32 SyncLaunchOAuthWebBrowser(const char *authUrl);
SceInt32 SyncCalDavPropfindCtag(const char *calDavUrl, const char *bearerToken,
				bool useBasicAuth, paf::string &outCtag);
SceInt32 SyncCalDavReportRange(const char *calDavUrl, const char *bearerToken,
			       const char *startIso, const char *endIso,
			       paf::vector<paf::string> *outHrefs);
SceInt32 SyncCalDavMultiget(const char *calDavUrl, const char *bearerToken,
			    const paf::vector<paf::string> &hrefs,
			    paf::vector<CalendarSchedule> *outSchedules);
SceInt32 SyncGoogleV3ListEvents(const char *calendarPath, const char *regionCode,
				const char *bearerToken, const char *updatedMin,
				SceInt32 maxResults,
				paf::vector<CalendarSchedule> *outSchedules);
SceInt32 SyncFetchNsxRecommendedCalendars(const char *envPrefix, const char *country,
					  const char *lang,
					  paf::vector<CalendarNsxEntry> *outEntries);
SceInt32 SyncRegisterAlarmTrigger(const CalendarAlarm &alarm, const SceRtcTick *fireTick);
SceInt32 SyncUnregisterAlarmTrigger(const char *triggerName);
SceInt32 SyncNotifyBackgroundCalendarApp(SceInt32 eventType);
SceInt32 SyncFetchContentImage(const char *imageUrl, paf::string &outBytes);

/* calrev_np_util.cpp */
SceInt32 NpLookupInitWrapper(SceUInt32 mode, SceInt32 optA, SceInt32 optB,
			     SceInt32 optC, SceInt32 optD);
SceInt32 NpLookupTermWrapper();
SceInt32 NpLookupQueryUserProfile(const char *onlineId, paf::string &outAvatarUrl);
SceInt32 Base64Encode(const SceUInt8 *src, SceSize srcLen, paf::string &outStr);
SceInt32 Base64Decode(const char *src, SceSize srcLen, paf::string &outBytes);
SceInt32 ComputeSha1Hex(const void *data, SceSize len, paf::string &outHex);
SceInt32 CheckAutoSummerTimeSetting(bool *outEnabled);
SceInt32 GenerateCalendarAppKey(SceUInt8 *outKey, SceSize keySize);

} /* namespace calrev */

#endif /* CALREV_COMMON_H */
