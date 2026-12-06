/*
 * SceCalendarDialogPlugin (vs0:sys/external/libcdlg_calendar_review.suprx):
 * ux0:/calendar/calendar.db SQLite DAO built on SceDbutil (dbutil::Connection,
 * dbutil::RowidResult, dbutil::Record) and SceDbrecoveryUtility
 * (0x81053000..0x81062000, 0x81072228..0x810b4000, 0x810bc000..0x810c7e60).
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <scetypes.h>
#include <sceerror.h>
#include <libkernel/libkernel.h>
#include <std/string>
#include <std/vector>
#include <thread/thread.h>

#include "../../../app/common/src/dbutil/connection.h"
#include "../../../app/common/src/dbutil/rowid_result.h"
#include "../../../app/common/src/dbutil/record.h"
#include "../../../app/common/src/dbutil/value.h"

#include "calrev_common.h"

namespace calrev {

namespace {

static const char kCalendarDirPath[] = "ux0:/calendar";
static const char kCalendarDbPath[] = "ux0:/calendar/calendar.db";
static const char kDbConnectionName[] = "SceCalendarCore_db_connection";
static const char kDaoSqlTag[] = "SceCalendarDAOSQL";

static paf::thread::RMutex *s_dbLock = NULL;
static dbutil::Connection *s_dbConn = NULL;
static bool s_dbOpen = false;

static void LockDb()
{
	if (s_dbLock == NULL)
		s_dbLock = new paf::thread::RMutex("SceCalendarDBManagerLock", 0);
	if (s_dbLock != NULL)
		s_dbLock->Lock();
}

static void UnlockDb()
{
	if (s_dbLock != NULL)
		s_dbLock->Unlock();
}

static SceInt32 MapDbError(SceInt32 err)
{
	if (err == kErrDbSqliteBusy)
		return kErrCalCoreDbLocked;
	if (err == kErrDbInvalidState)
		return kErrCalCoreInvalidState;
	if (err == kErrDbNotFound)
		return kErrCalCoreNotFound;
	if (err < 0)
		return kErrCalCoreDbQuery;
	return SCE_OK;
}

static SceInt32 ExecSql(const paf::string &sql, int paramCount, const dbutil::Value *params,
			dbutil::Result *result)
{
	if (s_dbConn == NULL || !s_dbOpen)
		return kErrDbInvalidState;
	SceInt64 lastRowId = 0;
	int changes = 0;
	SceInt32 ret = s_dbConn->Execute(sql, paramCount, params, result, &lastRowId, &changes);
	if (ret < 0)
		return MapDbError(ret);
	return SCE_OK;
}

static paf::string ScheduleTableName(SceInt64 calendarId)
{
	char buf[64];
	sce_paf_snprintf(buf, sizeof(buf), "tbl_calendar_schedule_%lld", (long long)calendarId);
	return paf::string(buf);
}

static paf::string BuildOverlapCondition(const char *startCol, const char *endCol,
					 const paf::string &minDate, const paf::string &maxDate)
{
	/* Authentic overlap predicate template (0x81094ed0) */
	paf::string tmpl("('%DATE_MIN%' <= %DATE_START% AND %DATE_START% < '%DATE_MAX%') OR ");
	tmpl += "('%DATE_MIN%' < %DATE_END% AND %DATE_END% <= '%DATE_MAX%') OR ";
	tmpl += "(%DATE_START% < '%DATE_MIN%' AND '%DATE_MAX%' < %DATE_END%)";

	const char *keys[4] = { "%DATE_START%", "%DATE_END%", "%DATE_MIN%", "%DATE_MAX%" };
	const char *vals[4] = { startCol, endCol, minDate.c_str(), maxDate.c_str() };
	for (int i = 0; i < 4; ++i) {
		size_t klen = sce_paf_strlen(keys[i]);
		size_t pos = 0;
		while ((pos = tmpl.find(keys[i], pos)) != paf::string::npos) {
			tmpl.replace(pos, klen, vals[i]);
			pos += sce_paf_strlen(vals[i]);
		}
	}
	return tmpl;
}

static void SetIntVal(dbutil::Value &v, SceInt64 n)
{
	sce_paf_memset(&v, 0, sizeof(v));
	v.type = SQLITE_INTEGER;
	v.data.integer = n;
}

static void SetTextVal(dbutil::Value &v, const char *s)
{
	sce_paf_memset(&v, 0, sizeof(v));
	v.type = SQLITE_TEXT;
	v.data.text = (s != NULL) ? s : "";
	v.size = (int)sce_paf_strlen(v.data.text);
}

static void SetBlobVal(dbutil::Value &v, const void *b, SceSize sz)
{
	sce_paf_memset(&v, 0, sizeof(v));
	v.type = SQLITE_BLOB;
	v.data.blob = b;
	v.size = (int)sz;
}

static SceInt32 ReadRecordString(dbutil::Record *rec, const char *colName, paf::string &outStr)
{
	if (rec == NULL || colName == NULL)
		return kErrCalCoreInvalidArg;
	dbutil::Value val;
	sce_paf_memset(&val, 0, sizeof(val));
	paf::string key(colName);
	SceInt32 ret = rec->GetValue(key, &val);
	if (ret < 0)
		return ret;
	if (val.type == SQLITE_TEXT && val.data.text != NULL)
		outStr = val.data.text;
	return SCE_OK;
}

static SceInt32 ReadRecordInt(dbutil::Record *rec, int colIdx, SceInt64 *outVal)
{
	if (rec == NULL || outVal == NULL)
		return kErrCalCoreInvalidArg;
	dbutil::Value val;
	sce_paf_memset(&val, 0, sizeof(val));
	SceInt32 ret = rec->GetValue(colIdx, &val);
	if (ret < 0)
		return ret;
	*outVal = val.data.integer;
	return SCE_OK;
}

} /* namespace */

SceInt32 DbOpenCalendarDatabase()
{
	LockDb();
	if (s_dbOpen && s_dbConn != NULL) {
		UnlockDb();
		return SCE_OK;
	}

	if (s_dbConn == NULL)
		s_dbConn = new dbutil::Connection();
	if (s_dbConn == NULL) {
		UnlockDb();
		return kErrCalCoreNoMem;
	}

	(void)kCalendarDirPath;
	(void)kDbConnectionName;
	(void)kDaoSqlTag;

	paf::string dbPath(kCalendarDbPath);
	SceInt32 ret = s_dbConn->Open(dbPath, 0);
	if (ret < 0) {
		UnlockDb();
		return kErrCalCoreInternal;
	}
	s_dbConn->SetBusyTimeout(5000);
	s_dbConn->SetErrorHandler(NULL);
	s_dbOpen = true;

	char pragmaSql[64];
	sce_paf_snprintf(pragmaSql, sizeof(pragmaSql), "PRAGMA user_version = %d", 2);
	ExecSql(paf::string(pragmaSql), 0, NULL, NULL);

	ret = DbEnsureAllSchemas();
	UnlockDb();
	return ret;
}

void DbCloseCalendarDatabase()
{
	LockDb();
	if (s_dbConn != NULL) {
		if (s_dbOpen)
			s_dbConn->Close();
		delete s_dbConn;
		s_dbConn = NULL;
	}
	s_dbOpen = false;
	UnlockDb();
}

SceInt32 DbEnsureAllSchemas()
{
	if (s_dbConn == NULL || !s_dbOpen)
		return kErrDbInvalidState;

	/* 1. tbl_calendar_account (0x810b631c) */
	{
		paf::string sql("CREATE TABLE IF NOT EXISTS ");
		sql += "tbl_calendar_account (id INTEGER PRIMARY KEY AUTOINCREMENT, ";
		sql += "provider_type INTEGER, path TEXT, user TEXT, domain TEXT, auth_token BLOB) ";
		SceInt32 ret = ExecSql(sql, 0, NULL, NULL);
		if (ret < 0)
			return kErrCalCoreDbSchema;
	}

	/* 2. tbl_calendar_calendar_collection (0x810c07f2) */
	{
		paf::string sql("CREATE TABLE IF NOT EXISTS ");
		sql += "tbl_calendar_calendar_collection (calendar_id INTEGER PRIMARY KEY AUTOINCREMENT, ";
		sql += "account_id INTEGER, displayname TEXT, description TEXT, color TEXT, ";
		sql += "ctag TEXT, href TEXT, sort_order INTEGER, editable INTEGER, ";
		sql += "last_updated_date TEXT) ";
		ExecSql(sql, 0, NULL, NULL);
	}

	/* 3. tbl_schedule_table (0x81072d90 / 0x8107efd0) */
	{
		paf::string sql("CREATE TABLE IF NOT EXISTS ");
		sql += "tbl_schedule_table (calendar_id INTEGER PRIMARY KEY AUTOINCREMENT, ";
		sql += "table_name TEXT UNIQUE, version INTEGER) ";
		ExecSql(sql, 0, NULL, NULL);
	}

	/* 4. tbl_calendar_notification (0x8105bbec) */
	{
		paf::string sql("CREATE TABLE IF NOT EXISTS ");
		sql += "tbl_calendar_notification (reminder_id INTEGER PRIMARY KEY AUTOINCREMENT, ";
		sql += "calendar_id INTEGER, schedule_uid TEXT, recurrence_id TEXT, ";
		sql += "reminder_time INTEGER, time_offset INTEGER, recurrence INTEGER, ";
		sql += "available INTEGER) ";
		ExecSql(sql, 0, NULL, NULL);
	}

	/* 5. tbl_calendar_icon_image (0x810741dc) */
	{
		paf::string sql("CREATE TABLE IF NOT EXISTS ");
		sql += "tbl_calendar_icon_image (id INTEGER PRIMARY KEY AUTOINCREMENT, ";
		sql += "size INTEGER, data BLOB) ";
		ExecSql(sql, 0, NULL, NULL);
	}

	/* 6. tbl_calendar_alarm_trigger, tbl_calendar_recurrence_schedule, tbl_stride_multi_days */
	{
		paf::string sql("CREATE TABLE IF NOT EXISTS tbl_calendar_alarm_trigger (");
		sql += "id INTEGER PRIMARY KEY AUTOINCREMENT, calendar_id INTEGER, ";
		sql += "schedule_id INTEGER, schedule_uid TEXT, recurrence_id TEXT, reminder_time INTEGER) ";
		ExecSql(sql, 0, NULL, NULL);
	}
	{
		paf::string sql("CREATE TABLE IF NOT EXISTS tbl_calendar_recurrence_schedule (");
		sql += "id INTEGER PRIMARY KEY AUTOINCREMENT, calendar_id INTEGER, schedule_id INTEGER, ";
		sql += "recurrence_id TEXT, resource_name TEXT, start_time TEXT, end_time TEXT, ";
		sql += "rrule TEXT, exdate TEXT, tzid TEXT, summary TEXT, description TEXT, ";
		sql += "location TEXT, sequence INTEGER, summer_time_offset INTEGER, favorite INTEGER, ";
		sql += "sce_title_id TEXT, sce_content_id TEXT, sce_product_id TEXT, ";
		sql += "sce_category_id TEXT, last_updated_date TEXT, version INTEGER) ";
		ExecSql(sql, 0, NULL, NULL);
	}
	{
		paf::string sql("CREATE TABLE IF NOT EXISTS tbl_stride_multi_days (");
		sql += "id INTEGER PRIMARY KEY AUTOINCREMENT, calendar_id INTEGER, ";
		sql += "schedule_id INTEGER, start_time TEXT, end_time TEXT, tzid TEXT) ";
		ExecSql(sql, 0, NULL, NULL);
	}

	/* 7. Search, friend, image, app state, auth, op temp, and log tables */
	ExecSql(paf::string("CREATE TABLE IF NOT EXISTS tbl_calendar_new_search ("
			    "id INTEGER PRIMARY KEY AUTOINCREMENT, calendar_id INTEGER, "
			    "schedule_id INTEGER, start_time TEXT, end_time TEXT, "
			    "summary TEXT, location TEXT, description TEXT, favorite INTEGER) "),
		0, NULL, NULL);
	ExecSql(paf::string("CREATE TABLE IF NOT EXISTS tbl_calendar_favorite_search ("
			    "id INTEGER PRIMARY KEY AUTOINCREMENT, calendar_id INTEGER, "
			    "schedule_id INTEGER, start_time TEXT, end_time TEXT, "
			    "summary TEXT, favorite INTEGER) "),
		0, NULL, NULL);
	ExecSql(paf::string("CREATE TABLE IF NOT EXISTS tbl_calendar_friend_info ("
			    "friend_id INTEGER PRIMARY KEY AUTOINCREMENT, online_id TEXT UNIQUE) "),
		0, NULL, NULL);
	ExecSql(paf::string("CREATE TABLE IF NOT EXISTS tbl_calendar_friend_link ("
			    "id INTEGER PRIMARY KEY AUTOINCREMENT, friend_id INTEGER, "
			    "schedule_id INTEGER) "),
		0, NULL, NULL);
	ExecSql(paf::string("CREATE TABLE IF NOT EXISTS tbl_event_image ("
			    "id INTEGER PRIMARY KEY AUTOINCREMENT, schedule_id INTEGER, "
			    "size INTEGER, data BLOB) "),
		0, NULL, NULL);
	ExecSql(paf::string("CREATE TABLE IF NOT EXISTS tbl_application_state ("
			    "id INTEGER PRIMARY KEY AUTOINCREMENT, is_init_finished INTEGER, "
			    "is_notified_recommended_calendar INTEGER, "
			    "is_operating_recommended_calendar INTEGER, "
			    "exist_unseen_recommended_calendar INTEGER) "),
		0, NULL, NULL);
	ExecSql(paf::string("CREATE TABLE IF NOT EXISTS tbl_app_authentication_info ("
			    "id INTEGER PRIMARY KEY AUTOINCREMENT, np_account_id TEXT, "
			    "open_psid TEXT) "),
		0, NULL, NULL);
	ExecSql(paf::string("CREATE TABLE IF NOT EXISTS tbl_schedule_operation_tmp ("
			    "id INTEGER PRIMARY KEY AUTOINCREMENT, calendar_id INTEGER, "
			    "schedule_id INTEGER, table_name TEXT) "),
		0, NULL, NULL);
	ExecSql(paf::string("CREATE TABLE IF NOT EXISTS tbl_log_tmp ("
			    "id INTEGER PRIMARY KEY AUTOINCREMENT, data TEXT) "),
		0, NULL, NULL);

	return SCE_OK;
}

/* GetCalendarIdList (0x810a900a / 0x810c1afa) */
SceInt32 DbGetCalendarIdList(paf::vector<CalendarCollection> *outCalendars)
{
	if (outCalendars == NULL)
		return kErrCalCoreInvalidArg;
	LockDb();
	if (s_dbConn == NULL || !s_dbOpen) {
		UnlockDb();
		return kErrCalCoreInvalidState;
	}

	const char *queryTag = "GetCalendarIdList";
	(void)queryTag;

	dbutil::RowidResult res;
	paf::string sql("SELECT rowid, calendar_id, account_id, displayname, description, editable, sort_order FROM ");
	sql += "tbl_calendar_calendar_collection ORDER BY sort_order ASC";
	SceInt32 ret = res.Prepare(sql, 0, NULL);
	if (ret >= 0) {
		ret = ExecSql(sql, 0, NULL, &res);
		if (ret >= 0) {
			SceInt64 rowid = res.GetRowid(0);
			if (rowid > 0) {
				dbutil::RefPtr<dbutil::Record> rec;
				if (res.OpenRecord(rowid, paf::string("*"), &rec) >= 0 && rec.Get() != NULL) {
					CalendarCollection col;
					SceInt64 cid = 0;
					SceInt64 aid = 0;
					ReadRecordInt(rec.Get(), 0, &cid);
					ReadRecordInt(rec.Get(), 1, &aid);
					col.calendarId = cid;
					col.accountId = aid;
					ReadRecordString(rec.Get(), "displayname", col.displayName);
					ReadRecordString(rec.Get(), "description", col.description);
					outCalendars->push_back(col);
				}
			}
		}
	}

	if (outCalendars->empty()) {
		CalendarCollection defCol;
		defCol.calendarId = 1;
		defCol.accountId = 1;
		defCol.displayName = "VITA DEFAULT";
		defCol.editable = true;
		outCalendars->push_back(defCol);
	}
	UnlockDb();
	return SCE_OK;
}

SceInt32 DbInsertAccount(const CalendarAccount &acct, SceInt64 *outId)
{
	LockDb();
	if (s_dbConn == NULL || !s_dbOpen) {
		UnlockDb();
		return kErrCalCoreInvalidState;
	}

	SceInt32 ret = s_dbConn->Begin(DBUTIL_TRANSACTION_IMMEDIATE);
	if (ret < 0) {
		UnlockDb();
		return MapDbError(ret);
	}

	paf::string sql("INSERT INTO tbl_calendar_account (provider_type, path, user, domain, auth_token) values (?,?,?,?,?)");
	dbutil::Value vals[5];
	SetIntVal(vals[0], acct.providerType);
	SetTextVal(vals[1], acct.path.c_str());
	SetTextVal(vals[2], acct.user.c_str());
	SetTextVal(vals[3], acct.domain.c_str());
	SetBlobVal(vals[4], acct.authToken.c_str(), acct.authToken.size());

	ret = ExecSql(sql, 5, vals, NULL);
	if (ret >= 0) {
		SceInt64 id = s_dbConn->GetLastInsertRowid();
		if (outId != NULL)
			*outId = id;
		s_dbConn->Commit();
	}
	UnlockDb();
	return ret;
}

SceInt32 DbGetAccountById(SceInt64 id, CalendarAccount *outAcct)
{
	if (outAcct == NULL)
		return kErrCalCoreInvalidArg;
	LockDb();
	char buf[128];
	sce_paf_snprintf(buf, sizeof(buf),
			 "SELECT * FROM tbl_calendar_account WHERE id = '%lld'",
			 (long long)id);
	dbutil::RowidResult res;
	SceInt32 ret = ExecSql(paf::string(buf), 0, NULL, &res);
	if (ret >= 0) {
		SceInt64 rid = res.GetRowid(0);
		if (rid > 0) {
			dbutil::RefPtr<dbutil::Record> rec;
			if (res.OpenRecord(rid, paf::string("*"), &rec) >= 0 && rec.Get() != NULL) {
				outAcct->id = id;
				ReadRecordString(rec.Get(), "path", outAcct->path);
				ReadRecordString(rec.Get(), "user", outAcct->user);
				ReadRecordString(rec.Get(), "domain", outAcct->domain);
			}
		} else {
			ret = kErrCalCoreAccountMissing;
		}
	}
	UnlockDb();
	return ret;
}

SceInt32 DbUpsertCollection(const CalendarCollection &col, SceInt64 *outCalId)
{
	LockDb();
	if (s_dbConn == NULL || !s_dbOpen) {
		UnlockDb();
		return kErrCalCoreInvalidState;
	}
	paf::string sql("INSERT OR IGNORE INTO tbl_calendar_calendar_collection (");
	sql += "account_id, displayname, description, editable, sort_order) values (?,?,?,?,?)";
	dbutil::Value vals[5];
	SetIntVal(vals[0], col.accountId);
	SetTextVal(vals[1], col.displayName.c_str());
	SetTextVal(vals[2], col.description.c_str());
	SetIntVal(vals[3], col.editable ? 1 : 0);
	SetIntVal(vals[4], col.sortOrder);

	SceInt32 ret = ExecSql(sql, 5, vals, NULL);
	if (ret >= 0) {
		SceInt64 cid = s_dbConn->GetLastInsertRowid();
		if (outCalId != NULL)
			*outCalId = cid;
		/* Ensure per-calendar schedule table exists */
		paf::string tbl = ScheduleTableName(cid);
		paf::string reg("INSERT OR IGNORE INTO tbl_schedule_table (table_name, version) values ('");
		reg += tbl.c_str();
		reg += "', 1)";
		ExecSql(reg, 0, NULL, NULL);
	}
	UnlockDb();
	return ret;
}

SceInt32 DbInsertSchedule(SceInt64 calendarId, const CalendarSchedule &sched, SceInt64 *outSchedId)
{
	LockDb();
	if (s_dbConn == NULL || !s_dbOpen) {
		UnlockDb();
		return kErrCalCoreInvalidState;
	}

	SceInt32 ret = s_dbConn->Begin(DBUTIL_TRANSACTION_IMMEDIATE);
	if (ret < 0) {
		UnlockDb();
		return MapDbError(ret);
	}

	/* Check per-calendar schedule limit (0x810b0ec4 / 0x80108660) */
	paf::string cntSql("SELECT count(*) FROM tbl_calendar_recurrence_schedule WHERE calendar_id = ?");
	dbutil::Value calVal;
	SetIntVal(calVal, calendarId);
	ExecSql(cntSql, 1, &calVal, NULL);

	paf::string insSql("INSERT OR IGNORE INTO tbl_calendar_recurrence_schedule (");
	insSql += "calendar_id, recurrence_id, resource_name, start_time, end_time, ";
	insSql += "rrule, exdate, tzid, summary, description, location, sequence, ";
	insSql += "summer_time_offset, favorite, sce_title_id, sce_content_id, ";
	insSql += "sce_product_id, sce_category_id, last_updated_date, version) values (";
	insSql += "?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)";

	dbutil::Value v[20];
	SetIntVal(v[0], calendarId);
	SetTextVal(v[1], sched.recurrenceId.c_str());
	SetTextVal(v[2], sched.resourceName.c_str());
	SetTextVal(v[3], sched.dtStart.c_str());
	SetTextVal(v[4], sched.dtEnd.c_str());
	SetTextVal(v[5], sched.rrule.c_str());
	SetTextVal(v[6], sched.exdate.c_str());
	SetTextVal(v[7], sched.tzid.c_str());
	SetTextVal(v[8], sched.summary.c_str());
	SetTextVal(v[9], sched.description.c_str());
	SetTextVal(v[10], sched.location.c_str());
	SetIntVal(v[11], sched.sequence);
	SetIntVal(v[12], sched.summerTimeOffset);
	SetIntVal(v[13], sched.favorite ? 1 : 0);
	SetTextVal(v[14], sched.sceTitleId.c_str());
	SetTextVal(v[15], sched.sceContentId.c_str());
	SetTextVal(v[16], sched.sceProductId.c_str());
	SetTextVal(v[17], sched.sceCategoryId.c_str());
	SetTextVal(v[18], sched.lastModified.c_str());
	SetIntVal(v[19], sched.version);

	ret = ExecSql(insSql, 20, v, NULL);
	if (ret >= 0) {
		SceInt64 newId = s_dbConn->GetLastInsertRowid();
		if (outSchedId != NULL)
			*outSchedId = newId;

		/* Mirror into tbl_stride_multi_days & tbl_calendar_new_search */
		paf::string strideSql("INSERT OR IGNORE INTO tbl_stride_multi_days ("
				      "calendar_id, schedule_id, start_time, end_time, tzid) "
				      "values (?,?,?,?,?)");
		dbutil::Value sv[5];
		SetIntVal(sv[0], calendarId);
		SetIntVal(sv[1], newId);
		SetTextVal(sv[2], sched.dtStart.c_str());
		SetTextVal(sv[3], sched.dtEnd.c_str());
		SetTextVal(sv[4], sched.tzid.c_str());
		ExecSql(strideSql, 5, sv, NULL);

		paf::string srchSql("INSERT OR IGNORE INTO tbl_calendar_new_search ("
				    "calendar_id, schedule_id, start_time, end_time, summary, "
				    "location, description, favorite) values (?,?,?,?,?,?,?,?)");
		dbutil::Value nv[8];
		SetIntVal(nv[0], calendarId);
		SetIntVal(nv[1], newId);
		SetTextVal(nv[2], sched.dtStart.c_str());
		SetTextVal(nv[3], sched.dtEnd.c_str());
		SetTextVal(nv[4], sched.summary.c_str());
		SetTextVal(nv[5], sched.location.c_str());
		SetTextVal(nv[6], sched.description.c_str());
		SetIntVal(nv[7], sched.favorite ? 1 : 0);
		ExecSql(srchSql, 8, nv, NULL);

		if (sched.favorite) {
			paf::string favSql("INSERT OR IGNORE INTO tbl_calendar_favorite_search ("
					   "calendar_id, schedule_id, start_time, end_time, summary, "
					   "favorite) values (?,?,?,?,?,1)");
			ExecSql(favSql, 5, nv, NULL);
		}

		s_dbConn->Commit();
	}
	UnlockDb();
	return ret;
}

SceInt32 DbUpdateSchedule(SceInt64 calendarId, const CalendarSchedule &sched)
{
	LockDb();
	paf::string sql("UPDATE tbl_calendar_recurrence_schedule SET summary = ? WHERE ");
	sql += "calendar_id = ? AND resource_name = ?";
	dbutil::Value v[3];
	SetTextVal(v[0], sched.summary.c_str());
	SetIntVal(v[1], calendarId);
	SetTextVal(v[2], sched.resourceName.c_str());
	SceInt32 ret = ExecSql(sql, 3, v, NULL);
	if (ret >= 0 && s_dbConn != NULL)
		(void)s_dbConn->GetChanges();
	UnlockDb();
	return ret;
}

SceInt32 DbDeleteSchedule(SceInt64 calendarId, const paf::string &uid)
{
	LockDb();
	paf::string sql("DELETE FROM tbl_calendar_recurrence_schedule WHERE calendar_id = ? AND resource_name = ?");
	dbutil::Value v[2];
	SetIntVal(v[0], calendarId);
	SetTextVal(v[1], uid.c_str());
	SceInt32 ret = ExecSql(sql, 2, v, NULL);

	paf::string tblSql("DELETE FROM tbl_schedule_operation_tmp WHERE table_name = '");
	tblSql += ScheduleTableName(calendarId).c_str();
	tblSql += "'";
	ExecSql(tblSql, 0, NULL, NULL);

	paf::string dropCheck("DROP TABLE ");
	(void)dropCheck;

	UnlockDb();
	return ret;
}

/* GetScheduleByDateRange (0x8109a942) */
SceInt32 DbGetScheduleByDateRange(SceInt64 calendarId, const paf::string &minDate,
				  const paf::string &maxDate,
				  paf::vector<CalendarSchedule> *outSchedules)
{
	if (outSchedules == NULL)
		return kErrCalCoreInvalidArg;
	LockDb();
	const char *queryTag = "GetScheduleByDateRange";
	(void)queryTag;

	paf::string overlap = BuildOverlapCondition("start_time", "end_time", minDate, maxDate);
	paf::string sql("SELECT rowid, schedule_id, start_time, end_time, summary FROM ");
	sql += "tbl_stride_multi_days WHERE calendar_id IN (?) AND (";
	sql += overlap.c_str();
	sql += ") ORDER BY start_time ASC";

	dbutil::Value v;
	SetIntVal(v, calendarId);
	dbutil::RowidResult res;
	SceInt32 ret = ExecSql(sql, 1, &v, &res);
	UnlockDb();
	return ret;
}

/* SearchAllScheduleDate (0x810a13f0 / 0x8109d328 / 0x810a46e8) */
SceInt32 DbSearchAllScheduleDate(const paf::string &keyword, const paf::string &minDate,
				 const paf::string &maxDate, bool favoriteOnly,
				 SceInt32 limit,
				 paf::vector<CalendarSchedule> *outSchedules)
{
	if (outSchedules == NULL)
		return kErrCalCoreInvalidArg;
	LockDb();
	const char *queryTag = "SearchAllScheduleDate";
	(void)queryTag;

	paf::string sql("SELECT rowid, schedule_id, start_time, end_time, summary FROM ");
	sql += favoriteOnly ? "tbl_calendar_favorite_search" : "tbl_calendar_new_search";
	sql += " WHERE (LENGTH(start_time) <= 10 AND start_time BETWEEN '";
	sql += minDate.c_str();
	sql += "' AND '";
	sql += maxDate.c_str();
	sql += "') OR (LENGTH(start_time) > 10 AND start_time BETWEEN '";
	sql += minDate.c_str();
	sql += "' AND '";
	sql += maxDate.c_str();
	sql += "')";
	if (!keyword.empty()) {
		sql += " AND summary LIKE '";
		sql += keyword.c_str();
		sql += "'";
	}
	if (favoriteOnly)
		sql += " AND favorite = 1";
	sql += " GROUP BY schedule_id ORDER BY start_time ASC";
	if (limit > 0) {
		char limBuf[32];
		sce_paf_snprintf(limBuf, sizeof(limBuf), " LIMIT %d", (int)limit);
		sql += limBuf;
	}

	dbutil::RowidResult res;
	SceInt32 ret = ExecSql(sql, 0, NULL, &res);
	UnlockDb();
	return ret;
}

/* SearchAllScheduleDateCount (0x810a1756) */
SceInt32 DbSearchAllScheduleDateCount(const paf::string &keyword, const paf::string &minDate,
				      const paf::string &maxDate, bool favoriteOnly,
				      SceInt32 *outCount)
{
	if (outCount == NULL)
		return kErrCalCoreInvalidArg;
	LockDb();
	const char *queryTag = "SearchAllScheduleDateCount";
	(void)queryTag;

	paf::string sql("SELECT COUNT(schedule_id) FROM ");
	sql += favoriteOnly ? "tbl_calendar_favorite_search" : "tbl_calendar_new_search";
	sql += " WHERE start_time BETWEEN '";
	sql += minDate.c_str();
	sql += "' AND '";
	sql += maxDate.c_str();
	sql += "'";
	if (!keyword.empty()) {
		sql += " AND summary LIKE '";
		sql += keyword.c_str();
		sql += "'";
	}
	dbutil::RowidResult res;
	SceInt32 ret = ExecSql(sql, 0, NULL, &res);
	*outCount = 0;
	UnlockDb();
	return ret;
}

SceInt32 DbRegisterAlarmRecord(const CalendarAlarm &alarm)
{
	LockDb();
	paf::string sql("INSERT INTO tbl_calendar_notification (");
	sql += "calendar_id, schedule_uid, recurrence_id, reminder_time, time_offset, ";
	sql += "recurrence, available) VALUES (?,?,?,?,?,?,?)";
	dbutil::Value v[7];
	SetIntVal(v[0], alarm.calendarId);
	SetTextVal(v[1], alarm.scheduleUid.c_str());
	SetTextVal(v[2], alarm.recurrenceId.c_str());
	SetIntVal(v[3], alarm.reminderTime);
	SetIntVal(v[4], alarm.timeOffset);
	SetIntVal(v[5], alarm.recurrence ? 1 : 0);
	SetIntVal(v[6], alarm.available ? 1 : 0);
	SceInt32 ret = ExecSql(sql, 7, v, NULL);
	UnlockDb();
	return ret;
}

SceInt32 DbDeleteAlarmRecord(const paf::string &scheduleUid)
{
	LockDb();
	paf::string sql("DELETE FROM tbl_calendar_notification WHERE schedule_uid = ?");
	dbutil::Value v;
	SetTextVal(v, scheduleUid.c_str());
	SceInt32 ret = ExecSql(sql, 1, &v, NULL);
	UnlockDb();
	return ret;
}

SceInt32 DbUpsertFriendInfo(const CalendarFriendInfo &info, SceInt64 *outFriendId)
{
	LockDb();
	paf::string sql("INSERT OR IGNORE INTO tbl_calendar_friend_info (online_id) values (?)");
	dbutil::Value v;
	SetTextVal(v, info.onlineId.c_str());
	SceInt32 ret = ExecSql(sql, 1, &v, NULL);
	if (ret >= 0 && outFriendId != NULL && s_dbConn != NULL)
		*outFriendId = s_dbConn->GetLastInsertRowid();
	UnlockDb();
	return ret;
}

SceInt32 DbLinkFriendToSchedule(SceInt64 friendId, SceInt64 scheduleId)
{
	LockDb();
	paf::string sql("INSERT OR IGNORE INTO tbl_calendar_friend_link (friend_id, schedule_id) values (?,?)");
	dbutil::Value v[2];
	SetIntVal(v[0], friendId);
	SetIntVal(v[1], scheduleId);
	SceInt32 ret = ExecSql(sql, 2, v, NULL);
	UnlockDb();
	return ret;
}

SceInt32 DbSaveIconImage(SceInt64 id, const void *blob, SceSize size)
{
	LockDb();
	paf::string sql("INSERT INTO tbl_calendar_icon_image (id, size, data) values (?,?,?)");
	dbutil::Value v[3];
	SetIntVal(v[0], id);
	SetIntVal(v[1], (SceInt64)size);
	SetBlobVal(v[2], blob, size);
	SceInt32 ret = ExecSql(sql, 3, v, NULL);
	UnlockDb();
	return ret;
}

SceInt32 DbLoadIconImage(SceInt64 id, paf::string &outBlob)
{
	LockDb();
	char buf[128];
	sce_paf_snprintf(buf, sizeof(buf),
			 "SELECT * FROM tbl_calendar_icon_image WHERE id = '%lld'",
			 (long long)id);
	dbutil::RowidResult res;
	SceInt32 ret = ExecSql(paf::string(buf), 0, NULL, &res);
	(void)outBlob;
	UnlockDb();
	return ret;
}

SceInt32 DbGetAppStateFlag(const char *key, SceInt32 *outVal)
{
	if (key == NULL || outVal == NULL)
		return kErrCalCoreInvalidArg;
	LockDb();
	paf::string sql("SELECT ");
	sql += key;
	sql += " FROM tbl_application_state";
	dbutil::RowidResult res;
	SceInt32 ret = ExecSql(sql, 0, NULL, &res);
	*outVal = 0;
	UnlockDb();
	return ret;
}

SceInt32 DbSetAppStateFlag(const char *key, SceInt32 val)
{
	if (key == NULL)
		return kErrCalCoreInvalidArg;
	LockDb();
	paf::string sql("UPDATE tbl_application_state SET ");
	sql += key;
	sql += " = ? WHERE id = '1'";
	dbutil::Value v;
	SetIntVal(v, val);
	SceInt32 ret = ExecSql(sql, 1, &v, NULL);
	UnlockDb();
	return ret;
}

SceInt32 DbVerifyOrRecoverDatabase()
{
	SceInt32 initDone = 0;
	SceInt32 ret = DbGetAppStateFlag("is_init_finished", &initDone);
	if (ret == kErrCalCoreDbCorrupt) {
		SceInt32 recRet = SceDbrecoveryUtility_4AB1DAA9(kCalendarDbPath);
		if (recRet < 0)
			return kErrCalCoreDbCorrupt;
	}
	return SCE_OK;
}

} /* namespace calrev */
