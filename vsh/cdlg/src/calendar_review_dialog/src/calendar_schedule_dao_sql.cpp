/*
 * Sony CalendarCore ScheduleDaoSql, CalendarRecurrenceExpander, and
 * CalendarPerfTimer implementation reconstructed from
 * vs0:sys/external/libcdlg_calendar_review.suprx (0x8107951a..0x810b3d86).
 */
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/algorithm>
#include <common/string_util.h>
#include <libical/ical.h>
#include <libical/icalset.h>

#include "calendar_schedule_dao.h"
#include "cal_ical_const.h"
#include "cal_core_const.h"
#include "cal_sql_const.h"

/* Sony's exact .rodata column-ID tables (0x811246a4..0x81124b6c) */
static const int32_t kTblSchedCreateCols[2] = { 0, 1 };
static const int32_t kTblSchedSelectCols[2] = { 0, 1 };
static const int32_t kTblSchedInsertCols[1] = { 1 };

static const int32_t kMonthlyFullCols[22] = {
	2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 14, 13, 15, 16, 17, 18, 19, 20, 21, 22, 24
};
static const int32_t kRecurrenceFullCols[25] = {
	2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 14, 13, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26
};
static const int32_t kMonthlySummaryCols[9] = {
	2, 3, 4, 10, 5, 6, 7, 8, 24
};
static const int32_t kRecurrenceSummaryCols[11] = {
	2, 3, 4, 10, 5, 6, 7, 8, 23, 24, 26
};
static const int32_t kMonthlyInsertCols[21] = {
	2, 4, 5, 6, 7, 8, 9, 10, 11, 12, 14, 13, 15, 16, 17, 18, 19, 20, 21, 22, 24
};
static const int32_t kRecurrenceInsertCols[24] = {
	2, 4, 5, 6, 7, 8, 9, 10, 11, 12, 14, 13, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26
};
static const int32_t kMonthlyUpdateFullCols[18] = {
	2, 4, 5, 6, 8, 9, 11, 12, 13, 15, 16, 17, 18, 19, 20, 21, 22, 24
};
static const int32_t kMonthlyUpdateMinCols[13] = {
	2, 4, 5, 6, 8, 9, 11, 13, 15, 16, 17, 18, 24
};
static const int32_t kMonthlyUpdateSyncCols[17] = {
	2, 4, 5, 6, 8, 9, 11, 12, 13, 15, 17, 18, 19, 20, 21, 22, 24
};
static const int32_t kScheduleUpdateWhereCols[2] = { 7, 24 };

static const int32_t kRecurrenceUpdateFullCols[21] = {
	2, 4, 5, 6, 8, 9, 11, 12, 13, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26
};
static const int32_t kRecurrenceUpdateMinCols[16] = {
	2, 4, 5, 6, 8, 9, 11, 13, 15, 16, 17, 18, 23, 24, 25, 26
};
static const int32_t kRecurrenceUpdateSyncCols[20] = {
	2, 4, 5, 6, 8, 9, 11, 12, 13, 15, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26
};
static const int32_t kScheduleIdCols[3] = { 3, 7, 24 };
static const int32_t kSearchTextCols[3] = { 4, 9, 11 };

static const int32_t kAlarmAllCols[8] = { 27, 28, 29, 30, 31, 32, 33, 34 };
static const int32_t kAlarmInsertCols[7] = { 28, 29, 30, 31, 32, 33, 34 };

static const int32_t kFriendLinkCreateCols[4] = { 35, 36, 37, 38 };
static const int32_t kFriendLinkSelectCols[2] = { 35, 38 };
static const int32_t kFriendLinkInsertCols[2] = { 36, 38 };

static const int32_t kFriendInfoCreateCols[2] = { 39, 40 };
static const int32_t kFriendInfoSelectCols[2] = { 39, 40 };
static const int32_t kFriendInfoInsertCols[1] = { 40 };

static const int32_t kFavSearchAllCols[4] = { 41, 42, 43, 44 };
static const int32_t kFavSearchInsertCols[3] = { 42, 43, 44 };
static const int32_t kFavSearchUpdateSet[1] = { 44 };
static const int32_t kFavSearchUpdateWhere[1] = { 42 };

static const int32_t kNewSearchInsertCols[4] = { 46, 47, 48, 49 };
static const int32_t kNewSearchUpdateSet[2] = { 46, 47 };
static const int32_t kNewSearchUpdateWhere[1] = { 48 };

static const int32_t kEventImageAllCols[5] = { 50, 51, 52, 53, 54 };
static const int32_t kEventImageInsertCols[4] = { 51, 52, 53, 54 };

static const int32_t kStrideAllCols[5] = { 55, 56, 57, 58, 59 };
static const int32_t kStrideInsertCols[4] = { 56, 57, 58, 59 };
static const int32_t kStrideUpdateSet[2] = { 58, 59 };
static const int32_t kStrideUpdateWhere[1] = { 56 };

static const int32_t kOpTmpAllCols[5] = { 60, 61, 62, 63, 64 };
static const int32_t kOpTmpInsertCols[4] = { 61, 62, 63, 64 };

static inline bool CalDateTimeEqual(const paf::datetime::DateTime &a,
				    const paf::datetime::DateTime &b)
{
	return a.m_year == b.m_year &&
	       a.m_month == b.m_month &&
	       a.m_day == b.m_day &&
	       a.m_hour == b.m_hour &&
	       a.m_minute == b.m_minute &&
	       a.m_second == b.m_second &&
	       a.m_microsecond == b.m_microsecond;
}

static inline bool CalRtcDateTimeLess(const paf::rtc::DateTime &a,
				      const paf::rtc::DateTime &b)
{
	if (a.year != b.year)
		return a.year < b.year;
	if (a.month != b.month)
		return a.month < b.month;
	if (a.day != b.day)
		return a.day < b.day;
	if (a.hour != b.hour)
		return a.hour < b.hour;
	if (a.minute != b.minute)
		return a.minute < b.minute;
	if (a.second != b.second)
		return a.second < b.second;
	return a.microsecond < b.microsecond;
}

static inline int CalWaitForWriteAccess(paf::common::SharedPtr<CalendarDbHandle> db)
{
	if (db.get() == NULL)
		return (int)0x80108601u;
	int elapsedMs = 0;
	while (db->HasLowerPriorityWaiting()) {
		paf::thread::Sleep(50);
		elapsedMs += 50;
		if (elapsedMs > 100000000)
			return (int)0x8010860Eu;
	}
	return 0;
}

static inline int CalBeginWriteTxWithTimeout(paf::common::SharedPtr<CalendarDbHandle> db,
					     int mode, int timeoutMs)
{
	if (db.get() == NULL)
		return (int)0x80108601u;
	paf::rtc::Tick startTick = 0;
	paf::rtc::GetCurrentTick(&startTick);
	int ret = 0;
	do {
		paf::rtc::Tick nowTick = 0;
		paf::rtc::GetCurrentTick(&nowTick);
		if ((int64_t)((nowTick - startTick) / 1000ULL) > (int64_t)timeoutMs)
			return (int)0x8010860Eu;
		ret = db->Begin(mode);
	} while (ret == (int)0x80103205u);
	return ret;
}

static inline paf::string CalFormatInt64(int64_t value)
{
	char buf[64];
	sce_paf_snprintf(buf, sizeof(buf), "%lld", (long long)value);
	return paf::string(buf);
}

/* ============================================================================
 * CalendarPerfTimer (0x81079ba2, 0x81079bfa)
 * ============================================================================ */

CalendarPerfTimer::~CalendarPerfTimer()
{
	paf::rtc::Tick nowTick = 0;
	paf::rtc::GetCurrentTick(&nowTick);
	paf::rtc::Tick diff = nowTick - m_startTick;
	paf::rtc::DateTime dt;
	paf::rtc::ConvertTickToDateTime(&diff, &dt, 0);
	sce_paf_printf_dummy();
}

/* ============================================================================
 * CalendarRecurrenceExpander (0x8107951a..0x8107a6b0, callback 0x810b28e0)
 * ============================================================================ */

void CalendarRecurrenceExpander::EmitToMap(paf::common::SharedPtr<CalendarSchedule> sched)
{
	if (sched.get() != NULL && m_outMap != NULL)
		m_outMap->AddSchedule(sched);
}

bool CalendarRecurrenceExpander::IsLeapDayYearlyRule(
	const paf::common::SharedPtr<CalendarSchedule> &sched)
{
	const char *rruleStr = sched->m_rrule.Get();
	paf::string rruleCheck(rruleStr != NULL ? rruleStr : "");
	if (rruleCheck.size() == 0)
		return false;

	const char *masterRRule = m_master->m_rrule.Get();
	paf::string masterRRuleStr(masterRRule != NULL ? masterRRule : "");
	struct icalrecurrencetype rrule = icalrecurrencetype_from_string(masterRRuleStr.c_str());

	paf::rtc::DateTime startDt;
	sched->GetStartDateTime(startDt);
	return (startDt.day == 29 && startDt.month == 2 && rrule.freq == ICAL_YEARLY_RECURRENCE);
}

void CalendarRecurrenceExpander::OnRecurrence(paf::rtc::DateTime &startDt,
					      paf::rtc::DateTime &endDt)
{
	if (m_maxInstances != 0 && m_emittedCount >= m_maxInstances)
		return;

	if (!m_master->m_allDay) {
		int32_t tzOffset = m_master->GetStartTzOffset();
		if (tzOffset == -1) {
			CalDateTimeShiftByTzBase(122, startDt, false, startDt);
			CalDateTimeShiftByTzBase(122, endDt, false, endDt);
		} else {
			CalDateTimeAddSeconds(startDt, false, tzOffset, startDt);
			CalDateTimeAddSeconds(endDt, false, tzOffset, endDt);
		}
	}

	paf::common::SharedPtr<CalendarSchedule> inst =
		ScheduleRowMapper::Instance()->CloneSchedulePtr(*m_master.get());
	bool isLeapYearly = IsLeapDayYearlyRule(inst);

	paf::string startStr = CalFormatRtcDateTime(startDt, m_master->m_allDay);
	paf::string endStr = CalFormatRtcDateTime(endDt, m_master->m_allDay);
	inst->SetStartDateTime(startStr, 122, -1, 0);
	inst->SetEndDateTime(endStr, 122, -1, 0);

	paf::rtc::DateTime instStart;
	inst->GetStartDateTime(instStart);
	paf::datetime::DateTime instDay(instStart.year, instStart.month, instStart.day,
					instStart.hour, 0, 0, 0);
	paf::datetime::DateTime rangeStart((uint16_t)m_startTime.year,
					   (uint16_t)m_startTime.month,
					   (uint16_t)m_startTime.day,
					   (uint16_t)m_startTime.hour, 0, 0, 0);

	bool isBeforeRange = false;
	if (instDay < rangeStart) {
		isBeforeRange = true;
		if (m_maxPreRange > 0 && m_preRangeCount >= m_maxPreRange) {
			inst.reset();
			return;
		}
	}

	if (m_exceptions != NULL) {
		unsigned int exCount = m_exceptions->GetTotalCount();
		for (unsigned int i = 0; i < exCount; ++i) {
			paf::common::SharedPtr<CalendarSchedule> ex = m_exceptions->GetAt(i);
			paf::string exRecId = ex->GetRecurrenceId()->m_str;
			if (sce_paf_strcmp(startStr.c_str(), exRecId.c_str()) == 0) {
				inst.reset();
				break;
			}
		}
	}

	if (inst.get() != NULL) {
		bool allow = true;
		if (isLeapYearly) {
			paf::rtc::DateTime curStart;
			inst->GetStartDateTime(curStart);
			if (curStart.day != 29 || curStart.month != 2)
				allow = false;
		}
		if (allow) {
			if (m_outputMode == 0) {
				EmitToMap(inst);
			} else if (m_outputMode == 1 && m_outVec != NULL) {
				m_outVec->push_back(*inst.get());
			}
			++m_emittedCount;
			if (isBeforeRange)
				++m_preRangeCount;
		}
	}
}

CalendarRecurrenceExpander::CalendarRecurrenceExpander(CalendarScheduleMap *outMap,
						       CalendarScheduleMap *exceptions,
						       int32_t maxInstances,
						       int32_t maxPreRange)
	: m_master(),
	  m_query(),
	  m_outputMode(0),
	  m_outMap(outMap),
	  m_exceptions(exceptions),
	  m_outVec(NULL),
	  m_maxInstances(maxInstances),
	  m_emittedCount(0),
	  m_maxPreRange(maxPreRange),
	  m_preRangeCount(0)
{
	sce_paf_memset(&m_startTime, 0, sizeof(m_startTime));
	sce_paf_memset(&m_endTime, 0, sizeof(m_endTime));
}

CalendarRecurrenceExpander::CalendarRecurrenceExpander(CalendarScheduleVec *outVec,
						       CalendarScheduleMap *exceptions,
						       int32_t maxInstances,
						       int32_t maxPreRange)
	: m_master(),
	  m_query(),
	  m_outputMode(1),
	  m_outMap(NULL),
	  m_exceptions(exceptions),
	  m_outVec(outVec),
	  m_maxInstances(maxInstances),
	  m_emittedCount(0),
	  m_maxPreRange(maxPreRange),
	  m_preRangeCount(0)
{
	sce_paf_memset(&m_startTime, 0, sizeof(m_startTime));
	sce_paf_memset(&m_endTime, 0, sizeof(m_endTime));
}

void CalendarRecurrenceExpander::LibicalRecurrenceCallback(icalcomponent * /*comp*/,
							   struct icaltime_span *span,
							   void *userData)
{
	CalendarRecurrenceExpander *expander =
		static_cast<CalendarRecurrenceExpander *>(userData);
	paf::rtc::Tick startTick = (paf::rtc::Tick)span->start * 1000000ULL;
	paf::rtc::Tick endTick = (paf::rtc::Tick)span->end * 1000000ULL;
	paf::rtc::DateTime startDt;
	paf::rtc::DateTime endDt;
	paf::rtc::ConvertTickToDateTime(&startTick, &startDt, 0);
	paf::rtc::ConvertTickToDateTime(&endTick, &endDt, 0);
	expander->OnRecurrence(startDt, endDt);
}

int CalendarRecurrenceExpander::Expand(int isStartOnly)
{
	struct icaltimetype startTime = m_startTime;
	struct icaltimetype endTime = m_endTime;

	const char *rruleStr = m_master->m_rrule.Get();
	paf::string rruleText(rruleStr != NULL ? rruleStr : "");
	struct icalrecurrencetype rrule = icalrecurrencetype_from_string(rruleText.c_str());
	(void)rrule;

	CalendarSchedule schedCopy(*m_master.get());
	paf::string icsText("");
	CalSerializeVCalendar(schedCopy, icsText, false);

	SceIcalMutexLock icalLock;
	icalset *set = icalset_new(ICAL_STRING_SET, icsText.c_str(), NULL);
	if (set == NULL) {
		sce_paf_printf_dummy();
		return (int)0x80108613u;
	}

	int32_t tzOffset = m_master->GetStartTzOffset();
	for (icalcomponent *comp = icalset_get_first_component(set);
	     comp != NULL;
	     comp = icalset_get_next_component(set)) {
		icalproperty *dtStartProp =
			icalcomponent_get_first_property(comp, ICAL_DTSTART_PROPERTY);
		if (dtStartProp == NULL)
			continue;

		struct icaltimetype dtStartVal = icalproperty_get_dtstart(dtStartProp);
		if (!dtStartVal.is_date) {
			paf::rtc::DateTime rangeStartDt;
			CalDateTimeInitZero(rangeStartDt);
			rangeStartDt.year = (uint16_t)startTime.year;
			rangeStartDt.month = (uint16_t)startTime.month;
			rangeStartDt.day = (uint16_t)startTime.day;
			rangeStartDt.hour = (uint16_t)startTime.hour;
			rangeStartDt.minute = (uint16_t)startTime.minute;
			rangeStartDt.second = (uint16_t)startTime.second;

			paf::rtc::DateTime shiftedStart;
			if (tzOffset == -1)
				CalDateTimeShiftByTzBase(122, rangeStartDt, true, shiftedStart);
			else
				CalDateTimeAddSeconds(rangeStartDt, true, tzOffset, shiftedStart);

			startTime.year = shiftedStart.year;
			startTime.month = shiftedStart.month;
			startTime.day = shiftedStart.day;
			startTime.hour = shiftedStart.hour;
			startTime.minute = shiftedStart.minute;
			startTime.second = shiftedStart.second;
			startTime.is_utc = 1;
			startTime.is_date = 0;
			startTime.is_daylight = 0;
			startTime.zone = NULL;

			paf::rtc::DateTime rangeEndDt;
			CalDateTimeInitZero(rangeEndDt);
			rangeEndDt.year = (uint16_t)endTime.year;
			rangeEndDt.month = (uint16_t)endTime.month;
			rangeEndDt.day = (uint16_t)endTime.day;
			rangeEndDt.hour = (uint16_t)endTime.hour;
			rangeEndDt.minute = (uint16_t)endTime.minute;
			rangeEndDt.second = (uint16_t)endTime.second;

			paf::rtc::DateTime shiftedEnd;
			if (tzOffset == -1)
				CalDateTimeShiftByTzBase(122, rangeEndDt, true, shiftedEnd);
			else
				CalDateTimeAddSeconds(rangeEndDt, true, tzOffset, shiftedEnd);

			endTime.year = shiftedEnd.year;
			endTime.month = shiftedEnd.month;
			endTime.day = shiftedEnd.day;
			endTime.hour = shiftedEnd.hour;
			endTime.minute = shiftedEnd.minute;
			endTime.second = shiftedEnd.second;
			endTime.is_utc = 1;
			endTime.is_date = 0;
			endTime.is_daylight = 0;
			endTime.zone = NULL;
		}

		if (icaltime_compare(startTime, endTime) < 0 || m_maxInstances > 0) {
			icalcomponent_foreach_recurrence(
				comp, startTime, endTime,
				&CalendarRecurrenceExpander::LibicalRecurrenceCallback,
				this, m_maxInstances, isStartOnly);
		}
	}

	icalset_free(set);
	icalmemory_free_ring();
	free_zone_directory();
	return 0;
}

/* ============================================================================
 * ScheduleDaoSql ctor / dtor / factory (0x8107a6b0..0x8107a796)
 * ============================================================================ */

ScheduleDaoSql::ScheduleDaoSql()
	: m_tablePrefix(),
	  m_tableNameCache(),
	  m_mutex("SceCalendarDAOSQL", 0)
{
}

ScheduleDaoSql::~ScheduleDaoSql()
{
}

/* ============================================================================
 * Section 1 helpers: Delete, Friend, Stride, Monthly table helpers
 * (0x8107a796..0x8107f914)
 * ============================================================================ */

int ScheduleDaoSql::AppendOrConditionList(const paf::string &colName,
					  const paf::string &opStr,
					  const paf::vector<paf::string> &values,
					  paf::string &outSql)
{
	paf::vector<CalendarSqlCondition> conds;
	for (unsigned int i = 0; i < values.size(); ++i)
		conds.push_back(CalendarSqlCondition(colName, opStr, values[i]));
	return CalSqlJoinOr(conds, outSql);
}

int ScheduleDaoSql::DeleteStrideBySchedule(paf::common::SharedPtr<CalendarDbHandle> db,
					   const CalendarSchedule &sched)
{
	if (!sched.IsMultiDay())
		return 0;

	paf::string tableName("tbl_stride_multi_days");
	int ret = CalSqlCreateTable(db, tableName, kStrideAllCols, 5);
	if (ret != 0)
		return ret;

	paf::string sql("");
	sql.append("DELETE FROM ");
	sql.append(tableName);

	paf::vector<paf::string> uidVals;
	const char *uidStr = sched.m_uid.Get();
	uidVals.push_back(paf::string(uidStr != NULL ? uidStr : ""));

	sql.append(kSqlWhere);
	ret = AppendOrConditionList(kSqlColUid, kSqlOpEq, uidVals, sql);
	if (ret == 0) {
		ret = db->Execute(sql, 0, NULL, NULL, NULL, NULL);
		if (ret == 0 && db->GetChanges() == 0)
			ret = (int)0x80108620u;
	}
	return ret;
}

int ScheduleDaoSql::DeleteAlarmBySchedule(paf::common::SharedPtr<CalendarDbHandle> db,
					  const CalendarSchedule &sched)
{
	paf::string tableName("tbl_calendar_alarm_trigger");
	paf::string sql("");
	sql.append("DELETE FROM ");
	sql.append(tableName);
	sql.append(kSqlWhere);
	sql.append("uid = ?");
	sql.append(kSqlAnd);
	sql.append("recurrence_id = ?");

	const char *uidStr = sched.m_uid.Get();
	paf::string uidVal(uidStr != NULL ? uidStr : "");
	paf::string recIdVal = sched.m_recurrenceId.m_str;

	dbutil::Value values[2];
	values[0].type = SQLITE_TEXT;
	values[0].size = (int)uidVal.size();
	values[0].data.text = uidVal.c_str();
	values[1].type = SQLITE_TEXT;
	values[1].size = (int)recIdVal.size();
	values[1].data.text = recIdVal.c_str();

	int ret = db->Execute(sql, 2, values, NULL, NULL, NULL);
	if (ret == 0 && db->GetChanges() == 0)
		ret = (int)0x80108620u;
	return ret;
}

int ScheduleDaoSql::DeleteNewSearchBySchedule(paf::common::SharedPtr<CalendarDbHandle> db,
					      const CalendarSchedule &sched)
{
	paf::string tableName("tbl_calendar_new_search");
	paf::string sql("");
	sql.append("DELETE FROM ");
	sql.append(tableName);

	paf::vector<paf::string> uidVals;
	const char *uidStr = sched.m_uid.Get();
	uidVals.push_back(paf::string(uidStr != NULL ? uidStr : ""));

	sql.append(kSqlWhere);
	int ret = AppendOrConditionList(kSqlColUid, kSqlOpEq, uidVals, sql);
	if (ret == 0)
		ret = db->Execute(sql, 0, NULL, NULL, NULL, NULL);
	return ret;
}

int ScheduleDaoSql::DeleteEventImageBySchedule(paf::common::SharedPtr<CalendarDbHandle> db,
					       const CalendarSchedule &sched)
{
	paf::string tableName("tbl_event_image");
	int ret = CalSqlCreateTable(db, tableName, kEventImageAllCols, 5);
	if (ret != 0)
		return ret;

	paf::string sql("");
	sql.append("DELETE FROM ");
	sql.append(tableName);

	paf::vector<paf::string> uidVals;
	const char *uidStr = sched.m_uid.Get();
	uidVals.push_back(paf::string(uidStr != NULL ? uidStr : ""));

	sql.append(kSqlWhere);
	ret = AppendOrConditionList(kSqlColUid, kSqlOpEq, uidVals, sql);
	if (ret == 0) {
		ret = db->Execute(sql, 0, NULL, NULL, NULL, NULL);
		if (ret == 0 && db->GetChanges() == 0)
			ret = (int)0x80108620u;
	}
	return ret;
}

int ScheduleDaoSql::BuildInsertFriendLinkSql(paf::string &sql, dbutil::Value *values,
					     paf::string *textBufs,
					     const paf::string &tableName,
					     const paf::string &uid,
					     const int64_t &friendId,
					     const int32_t *colIds, int colCount)
{
	sql.append("INSERT OR IGNORE INTO ");
	sql.append(tableName);
	sql.append(" (");
	for (int i = 0; i < colCount; ++i) {
		int colId = colIds[i];
		const CalendarColumnSchema &schema = kCalendarColumnSchema[colId];
		sql.append(schema.name);
		if (i != colCount - 1)
			sql.append(", ");
		if (colId == 36) {
			textBufs[i] = uid;
			values[i].type = SQLITE_TEXT;
			values[i].size = (int)textBufs[i].size();
			values[i].data.text = textBufs[i].c_str();
		} else if (colId == 38) {
			values[i].type = SQLITE_INTEGER;
			values[i].data.integer = friendId;
		}
	}
	sql.append(") values (");
	for (int i = 0; i < colCount; ++i) {
		sql.append("?");
		if (i != colCount - 1)
			sql.append(", ");
	}
	sql.append(" ) ");
	return 0;
}

int ScheduleDaoSql::InsertFriendLink(paf::common::SharedPtr<CalendarDbHandle> db,
				     const paf::string &uid, const int64_t &friendId)
{
	paf::string tableName("tbl_calendar_friend_link");
	int ret = CalSqlCreateTable(db, tableName, kFriendLinkCreateCols, 4);
	if (ret != 0)
		return ret;

	paf::string sql("");
	dbutil::Value values[2];
	paf::vector<paf::string> textBufs;
	textBufs.reserve(2);
	for (int tb = 0; tb < 2; ++tb)
		textBufs.push_back(paf::string(""));
	ret = BuildInsertFriendLinkSql(sql, values, &textBufs[0], tableName, uid, friendId,
				       kFriendLinkInsertCols, 2);
	if (ret == 0) {
		ret = db->Execute(sql, 2, values, NULL, NULL, NULL);
		if (ret == 0 && db->GetChanges() == 0)
			ret = (int)0x80108620u;
	}
	return ret;
}

int ScheduleDaoSql::BuildInsertFriendInfoSql(paf::string &sql, dbutil::Value *values,
					     void *encBuf, const paf::string &tableName,
					     const paf::string &onlineId,
					     const int32_t *colIds, int colCount)
{
	sql.append("INSERT OR IGNORE INTO ");
	sql.append(tableName);
	sql.append(" (");
	for (int i = 0; i < colCount; ++i) {
		int colId = colIds[i];
		const CalendarColumnSchema &schema = kCalendarColumnSchema[colId];
		sql.append(schema.name);
		if (i != colCount - 1)
			sql.append(", ");
		if (colId == 40) {
			SceSize encLen = 0;
			if (CalEncryptString(onlineId, 0x100, encBuf, &encLen, 0)) {
				values[i].type = SQLITE_BLOB;
				values[i].size = (int)encLen;
				values[i].data.blob = encBuf;
			}
		}
	}
	sql.append(") values (");
	for (int i = 0; i < colCount; ++i) {
		sql.append("?");
		if (i != colCount - 1)
			sql.append(", ");
	}
	sql.append(" ) ");
	return 0;
}

int ScheduleDaoSql::InsertFriendInfo(paf::common::SharedPtr<CalendarDbHandle> db,
				     const paf::string &onlineId, int64_t *outId)
{
	paf::string tableName("tbl_calendar_friend_info");
	int ret = CalSqlCreateTable(db, tableName, kFriendInfoCreateCols, 2);
	if (ret != 0)
		return ret;

	paf::string sql("");
	dbutil::Value values[1];
	uint8_t encBuf[256];
	sce_paf_memset(encBuf, 0, sizeof(encBuf));

	ret = BuildInsertFriendInfoSql(sql, values, encBuf, tableName, onlineId,
				       kFriendInfoInsertCols, 1);
	if (ret == 0) {
		ret = db->Execute(sql, 1, values, NULL, NULL, NULL);
		if (ret == 0) {
			if (db->GetChanges() == 0)
				ret = (int)0x80108620u;
			else if (outId != NULL)
				*outId = db->GetLastInsertRowid();
		}
	}
	return ret;
}

int ScheduleDaoSql::FindFriendInfoByOnlineId(paf::common::SharedPtr<CalendarDbHandle> db,
					     const paf::string &onlineId, int64_t *outId)
{
	paf::string tableName("tbl_calendar_friend_info");
	int ret = CalSqlCreateTable(db, tableName, kFriendInfoCreateCols, 2);
	if (ret != 0)
		return ret;

	paf::string sql("");
	ret = BuildSelectColumnsSql(sql, tableName, kFriendInfoSelectCols, 2);
	if (ret != 0)
		return ret;

	dbutil::RowidResult res;
	ret = db->Execute(sql, 0, NULL, &res, NULL, NULL);
	if (ret != 0)
		return ret;

	int rowCount = (int)res.m_rowids.size();
	for (int i = 0; i < rowCount; ++i) {
		SceInt64 rowid = res.GetRowid(i);
		dbutil::RefPtr<dbutil::Record> rec;
		if (res.OpenRecord(rowid, paf::string("id, online_id"), &rec) != 0)
			continue;
		dbutil::Value val;
		if (rec->GetValue(paf::string("online_id"), &val) != 0)
			continue;
		const void *blob = CalValidateBlobLen(val.data.blob, (uint32_t)val.size, 0x100);
		if (blob == NULL)
			continue;
		SceSize decLen = (SceSize)val.size;
		paf::string decrypted("");
		if (!CalDecryptString(blob, &decLen, decrypted, 0))
			continue;
		if (sce_paf_strcmp(decrypted.c_str(), onlineId.c_str()) == 0) {
			dbutil::Value idVal;
			if (rec->GetValue(paf::string("id"), &idVal) == 0 && outId != NULL)
				*outId = idVal.data.integer;
			return 0;
		}
	}
	return (int)0x80108620u;
}

int ScheduleDaoSql::BuildSelectColumnsSql(paf::string &sql, const paf::string &tableName,
					  const int32_t *colIds, int colCount)
{
	sql.append("SELECT rowid, ");
	for (int i = 0; i < colCount; ++i) {
		sql += kCalendarColumnSchema[colIds[i]].name;
		if (i != colCount - 1)
			sql.append(", ");
	}
	sql.append(kSqlFrom);
	sql.append(tableName);
	return 0;
}

int ScheduleDaoSql::QueryFriendsByIds(paf::common::SharedPtr<CalendarDbHandle> db,
				      const paf::vector<int64_t> &friendIds,
				      const CalendarScheduleQuery & /*query*/,
				      paf::vector<CalendarFriend> &outFriends)
{
	paf::string tableName("tbl_calendar_friend_info");
	int ret = CalSqlCreateTable(db, tableName, kFriendInfoCreateCols, 2);
	if (ret != 0)
		return ret;

	paf::string sql("");
	ret = BuildSelectColumnsSql(sql, tableName, kFriendInfoSelectCols, 2);
	if (ret != 0)
		return ret;

	paf::vector<CalendarSqlCondition> conds;
	for (unsigned int i = 0; i < friendIds.size(); ++i)
		conds.push_back(CalendarSqlCondition(paf::string("id"), kSqlOpEq,
						     CalFormatInt64(friendIds[i])));

	sql.append(kSqlWhere);
	ret = CalSqlJoinOr(conds, sql);
	if (ret != 0)
		return ret;

	dbutil::RowidResult res;
	ret = db->Execute(sql, 0, NULL, &res, NULL, NULL);
	if (ret != 0)
		return ret;

	int rowCount = (int)res.m_rowids.size();
	for (int i = 0; i < rowCount; ++i) {
		SceInt64 rowid = res.GetRowid(i);
		dbutil::RefPtr<dbutil::Record> rec;
		if (res.OpenRecord(rowid, paf::string("id, online_id"), &rec) != 0)
			continue;
		CalendarFriend fr;
		dbutil::Value idVal;
		if (rec->GetValue(paf::string("id"), &idVal) == 0)
			fr.m_friendId = (int16_t)idVal.data.integer;
		dbutil::Value blobVal;
		if (rec->GetValue(paf::string("online_id"), &blobVal) == 0) {
			const void *blob = CalValidateBlobLen(blobVal.data.blob,
							      (uint32_t)blobVal.size, 0x100);
			if (blob != NULL) {
				SceSize decLen = (SceSize)blobVal.size;
				paf::string onlineId("");
				if (CalDecryptString(blob, &decLen, onlineId, 0))
					fr.m_onlineId = onlineId;
			}
		}
		outFriends.push_back(fr);
	}
	return 0;
}

int ScheduleDaoSql::SyncScheduleFriends(paf::common::SharedPtr<CalendarDbHandle> db,
					const CalendarSchedule &sched,
					const paf::vector<int64_t> &existingFriendIds)
{
	if (sched.m_friends.size() == 0)
		return 0;

	CalendarScheduleQuery friendQuery;
	friendQuery.sortOrder = 1;
	paf::vector<CalendarFriend> existingFriends;
	if (existingFriendIds.size() > 0)
		QueryFriendsByIds(db, existingFriendIds, friendQuery, existingFriends);

	const char *uidStr = sched.m_uid.Get();
	paf::string uid(uidStr != NULL ? uidStr : "");

	paf::vector<CalendarFriendName> missingFriends;
	for (unsigned int i = 0; i < sched.m_friends.size(); ++i) {
		const paf::string &onlineId = sched.m_friends[i].m_onlineId;
		bool alreadyLinked = false;
		for (unsigned int j = 0; j < existingFriends.size(); ++j) {
			if (sce_paf_strcmp(existingFriends[j].m_onlineId.c_str(),
					   onlineId.c_str()) == 0) {
				alreadyLinked = true;
				break;
			}
		}
		if (!alreadyLinked) {
			CalendarFriendName entry;
			entry.onlineId = onlineId;
			missingFriends.push_back(entry);
		}
	}

	int ret = 0;
	for (unsigned int i = 0; i < missingFriends.size(); ++i) {
		const paf::string &onlineId = missingFriends[i].onlineId;
		int64_t friendId = 0;
		ret = FindFriendInfoByOnlineId(db, onlineId, &friendId);
		if (ret == (int)0x80108620u)
			ret = InsertFriendInfo(db, onlineId, &friendId);
		if (ret == 0)
			ret = InsertFriendLink(db, uid, friendId);
	}
	return ret;
}

int ScheduleDaoSql::DeleteFriendInfoByIds(paf::common::SharedPtr<CalendarDbHandle> db,
					  const paf::vector<int64_t> &friendIds)
{
	if (friendIds.size() == 0)
		return 0;
	paf::string sql("DELETE FROM tbl_calendar_friend_info");
	sql.append(kSqlWhere);
	for (unsigned int i = 0; i < friendIds.size(); ++i) {
		if (i > 0)
			sql.append(" OR ");
		sql.append("id = ");
		sql.append(CalFormatInt64(friendIds[i]));
	}
	return db->Execute(sql, 0, NULL, NULL, NULL, NULL);
}

int64_t ScheduleDaoSql::CountFriendLinkRefs(paf::common::SharedPtr<CalendarDbHandle> db,
					    const int64_t &friendId)
{
	paf::string sql("SELECT COUNT(id) FROM tbl_calendar_friend_link");
	sql.append(kSqlWhere);
	sql.append("friend_id = ");
	sql.append(CalFormatInt64(friendId));

	dbutil::RowidResult res;
	if (db->Execute(sql, 0, NULL, &res, NULL, NULL) != 0)
		return 0;
	return res.GetRowid(0);
}

int ScheduleDaoSql::DeleteFriendLinkByIds(paf::common::SharedPtr<CalendarDbHandle> db,
					  const paf::vector<int64_t> &linkIds)
{
	if (linkIds.size() == 0)
		return 0;
	paf::string sql("DELETE FROM tbl_calendar_friend_link");
	sql.append(kSqlWhere);
	for (unsigned int i = 0; i < linkIds.size(); ++i) {
		if (i > 0)
			sql.append(" OR ");
		sql.append("id = ");
		sql.append(CalFormatInt64(linkIds[i]));
	}
	int ret = db->Execute(sql, 0, NULL, NULL, NULL, NULL);
	if (ret == 0 && db->GetChanges() == 0)
		ret = (int)0x80108618u;
	return ret;
}

int ScheduleDaoSql::RemoveUnusedFriends(paf::common::SharedPtr<CalendarDbHandle> db,
					const CalendarSchedule &sched,
					const paf::vector<int64_t> &existingFriendIds)
{
	if (existingFriendIds.size() == 0)
		return 0;

	CalendarScheduleQuery friendQuery;
	friendQuery.sortOrder = 1;
	paf::vector<CalendarFriend> existingFriends;
	int ret = QueryFriendsByIds(db, existingFriendIds, friendQuery, existingFriends);
	if (ret != 0)
		return ret;

	paf::vector<int64_t> removedFriendIds;
	for (unsigned int i = 0; i < existingFriends.size(); ++i) {
		bool stillPresent = false;
		for (unsigned int j = 0; j < sched.m_friends.size(); ++j) {
			if (sce_paf_strcmp(existingFriends[i].m_onlineId.c_str(),
					   sched.m_friends[j].m_onlineId.c_str()) == 0) {
				stillPresent = true;
				break;
			}
		}
		if (!stillPresent)
			removedFriendIds.push_back((int64_t)existingFriends[i].m_friendId);
	}

	if (removedFriendIds.size() == 0)
		return 0;

	ret = DeleteFriendLinkByIds(db, removedFriendIds);

	paf::vector<int64_t> orphanFriendIds;
	for (unsigned int i = 0; i < removedFriendIds.size(); ++i) {
		if (CountFriendLinkRefs(db, removedFriendIds[i]) == 0)
			orphanFriendIds.push_back(removedFriendIds[i]);
	}
	if (orphanFriendIds.size() > 0)
		ret = DeleteFriendInfoByIds(db, orphanFriendIds);
	return ret;
}

int ScheduleDaoSql::QueryFriendLinksBySchedule(paf::common::SharedPtr<CalendarDbHandle> db,
					       const CalendarSchedule &sched,
					       const CalendarScheduleQuery & /*query*/,
					       paf::vector<CalendarFriendLink> &outLinks)
{
	paf::string tableName("tbl_calendar_friend_link");
	paf::string sql("");
	int ret = BuildSelectColumnsSql(sql, tableName, kFriendLinkSelectCols, 2);
	if (ret != 0)
		return ret;

	paf::vector<CalendarSqlCondition> conds;
	const char *uidStr = sched.m_uid.Get();
	conds.push_back(CalendarSqlCondition(kSqlColUid, kSqlOpEq,
					     paf::string(uidStr != NULL ? uidStr : "")));
	sql.append(kSqlWhere);
	ret = CalSqlJoinOr(conds, sql);
	if (ret != 0)
		return ret;

	dbutil::RowidResult res;
	ret = db->Execute(sql, 0, NULL, &res, NULL, NULL);
	if (ret != 0)
		return ret;

	int rowCount = (int)res.m_rowids.size();
	for (int i = 0; i < rowCount; ++i) {
		SceInt64 rowid = res.GetRowid(i);
		CalendarFriendLink link;
		link.linkId = 0;
		link.friendId = 0;
		dbutil::RefPtr<dbutil::Record> rec;
		if (res.OpenRecord(rowid, paf::string("friend_id"), &rec) == 0) {
			dbutil::Value val;
			if (rec->GetValue(paf::string("friend_id"), &val) == 0)
				link.friendId = val.data.integer;
		}
		dbutil::RefPtr<dbutil::Record> idRec;
		ret = res.OpenRecord(rowid, paf::string("id"), &idRec);
		if (ret == 0) {
			dbutil::Value idVal;
			ret = idRec->GetValue(paf::string("id"), &idVal);
			if (ret == 0)
				link.linkId = idVal.data.integer;
		}
		outLinks.push_back(link);
		if (ret != 0)
			break;
	}
	return ret;
}

int ScheduleDaoSql::DeleteFriendsBySchedule(paf::common::SharedPtr<CalendarDbHandle> db,
					    const CalendarSchedule &sched)
{
	CalendarScheduleQuery friendQuery;
	friendQuery.sortOrder = 1;
	paf::vector<CalendarFriendLink> existingLinks;
	int ret = QueryFriendLinksBySchedule(db, sched, friendQuery, existingLinks);
	if (ret != 0)
		return ret;

	paf::vector<int64_t> existingIds;
	for (unsigned int i = 0; i < existingLinks.size(); ++i)
		existingIds.push_back(existingLinks[i].friendId);

	if (existingIds.size() > 0)
		ret = RemoveUnusedFriends(db, sched, existingIds);
	if (ret == 0 && sched.m_friends.size() > 0)
		ret = SyncScheduleFriends(db, sched, existingIds);
	return ret;
}

int ScheduleDaoSql::DeleteFavoriteSearchBySchedule(paf::common::SharedPtr<CalendarDbHandle> db,
						   const CalendarSchedule &sched)
{
	paf::string tableName("tbl_calendar_favorite_search");
	paf::string sql("");
	sql.append("DELETE FROM ");
	sql.append(tableName);

	paf::vector<paf::string> uidVals;
	const char *uidStr = sched.m_uid.Get();
	uidVals.push_back(paf::string(uidStr != NULL ? uidStr : ""));

	sql.append(kSqlWhere);
	int ret = AppendOrConditionList(kSqlColUid, kSqlOpEq, uidVals, sql);
	if (ret == 0)
		ret = db->Execute(sql, 0, NULL, NULL, NULL, NULL);
	return ret;
}

int ScheduleDaoSql::CheckTableExists(paf::common::SharedPtr<CalendarDbHandle> db,
				     const paf::string &tableName, bool *outExists)
{
	paf::string sql("");
	paf::string regTable("tbl_schedule_table");
	int ret = BuildSelectColumnsSql(sql, regTable, kTblSchedSelectCols, 2);
	if (ret != 0)
		return ret;

	paf::vector<paf::string> names;
	names.push_back(tableName);
	sql.append(kSqlWhere);
	ret = AppendOrConditionList(paf::string("table_name"), kSqlOpEq, names, sql);
	if (ret != 0)
		return ret;

	dbutil::RowidResult res;
	ret = db->Execute(sql, 0, NULL, &res, NULL, NULL);
	if (ret == 0 && outExists != NULL)
		*outExists = (res.m_rowids.size() > 0);
	return ret;
}

int ScheduleDaoSql::BuildDeleteByUidRecIdSql(paf::string &sql, dbutil::Value *values,
					     const paf::string &tableName,
					     const paf::string &uid,
					     const paf::string &recurrenceId)
{
	sql.append("DELETE FROM ");
	sql.append(tableName);
	sql.append(" WHERE ");
	sql.append("uid = ?");
	sql.append(kSqlAnd);
	sql.append("recurrence_id = ?");

	values[0].type = SQLITE_TEXT;
	values[0].size = (int)uid.size();
	values[0].data.text = uid.c_str();
	values[1].type = SQLITE_TEXT;
	values[1].size = (int)recurrenceId.size();
	values[1].data.text = recurrenceId.c_str();
	return 0;
}

int ScheduleDaoSql::FormatMonthlyTableName(int year, int month, paf::string &outTableName)
{
	char yearBuf[16];
	sce_paf_snprintf(yearBuf, sizeof(yearBuf), "%04d", year);
	paf::string monthStr = CalFormatTwoDigits((uint16_t)month);
	outTableName = paf::string("tbl_calendar_schedule_");
	outTableName.append(paf::string(yearBuf));
	outTableName.append(monthStr);
	return 0;
}

int ScheduleDaoSql::DeleteMonthlyScheduleRow(paf::common::SharedPtr<CalendarDbHandle> db,
					     const CalendarSchedule &sched)
{
	paf::rtc::DateTime startDt;
	sched.GetStartDateTime(startDt);

	paf::string tableName("");
	int ret = FormatMonthlyTableName(startDt.year, startDt.month, tableName);
	if (ret != 0)
		return ret;

	bool exists = false;
	ret = CheckTableExists(db, tableName, &exists);
	if (ret != 0 || !exists)
		return (ret == 0) ? (int)0x80108620u : ret;

	const char *uidStr = sched.m_uid.Get();
	paf::string uid(uidStr != NULL ? uidStr : "");
	paf::string recId = sched.m_recurrenceId.m_str;

	paf::string sql("");
	dbutil::Value values[2];
	ret = BuildDeleteByUidRecIdSql(sql, values, tableName, uid, recId);
	if (ret == 0) {
		ret = db->Execute(sql, 2, values, NULL, NULL, NULL);
		if (ret == 0 && db->GetChanges() == 0)
			ret = (int)0x80108620u;
	}
	return ret;
}

/* ============================================================================
 * Section 2 helpers: Row reading, WHERE clauses, table listing, SyncSchedules
 * (0x8107f914..0x810859fa)
 * ============================================================================ */

int ScheduleDaoSql::SplitExdatesString(const paf::string &exdateStr,
				       CalendarStringList &outList)
{
	if (exdateStr.size() == 0)
		return 0;
	paf::list<paf::string> tokens;
	paf::common::string_util::tokenize(tokens, exdateStr, 0, '/');
	for (paf::list<paf::string>::iterator it = tokens.begin(); it != tokens.end(); ++it)
		outList.Add(*it);
	return 0;
}

int ScheduleDaoSql::ReadScheduleColumnValue(const dbutil::Value &val, int colId,
					    CalendarSchedule &outSched)
{
	switch (colId) {
	case 3:
		outSched.m_eventId = (int32_t)val.data.integer;
		break;
	case 4: {
		const char *s = CalValidateStrLen(val.data.text, 0xC00);
		outSched.m_summary.Set(s != NULL ? s : "");
		break;
	}
	case 5: {
		const char *s = CalValidateStrLen(val.data.text, 0x40);
		paf::string sqlDt(s != NULL ? s : "");
		paf::string compact = CalParseSqlToCompact(sqlDt);
		outSched.SetStartDateTime(compact, outSched.m_dtStart.m_tzIndex,
					  outSched.m_dtStart.m_tzOffset,
					  outSched.m_dtStart.m_summerOffset);
		break;
	}
	case 6: {
		const char *s = CalValidateStrLen(val.data.text, 0x40);
		paf::string sqlDt(s != NULL ? s : "");
		paf::string compact = CalParseSqlToCompact(sqlDt);
		outSched.SetEndDateTime(compact, outSched.m_dtEnd.m_tzIndex,
					outSched.m_dtEnd.m_tzOffset,
					outSched.m_dtEnd.m_summerOffset);
		break;
	}
	case 7: {
		const char *s = CalValidateStrLen(val.data.text, 0x400);
		outSched.m_uid.Set(s != NULL ? s : "");
		break;
	}
	case 8: {
		int16_t tz = (int16_t)val.data.integer;
		outSched.m_dtStart.m_tzIndex = tz;
		outSched.m_dtEnd.m_tzIndex = tz;
		break;
	}
	case 9: {
		const char *s = CalValidateStrLen(val.data.text, 0x6006);
		outSched.m_description.Set(s != NULL ? s : "");
		break;
	}
	case 10:
		outSched.m_calendarId = (uint16_t)val.data.integer;
		break;
	case 11: {
		const char *s = CalValidateStrLen(val.data.text, 0xC00);
		outSched.m_location.Set(s != NULL ? s : "");
		break;
	}
	case 12: {
		const char *s = CalValidateStrLen(val.data.text, 0x400);
		outSched.m_etag.Set(s != NULL ? s : "");
		break;
	}
	case 13:
		outSched.m_sequence = (uint16_t)val.data.integer;
		break;
	case 14: {
		const char *s = CalValidateStrLen(val.data.text, 0x400);
		outSched.m_resourceName.Set(s != NULL ? s : "");
		break;
	}
	case 15: {
		const char *s = CalValidateStrLen(val.data.text, 0x400);
		outSched.m_url.Set(s != NULL ? s : "");
		break;
	}
	case 16:
		outSched.m_favorite = (val.data.integer != 0);
		break;
	case 17: {
		const char *s = CalValidateStrLen(val.data.text, 0x40);
		paf::string sqlDt(s != NULL ? s : "");
		outSched.m_dtStamp = CalParseSqlToCompact(sqlDt);
		break;
	}
	case 18: {
		int32_t offset = (int32_t)val.data.integer;
		outSched.SetStartTzOffset(offset);
		outSched.SetEndTzOffset(offset);
		break;
	}
	case 19: {
		const char *s = CalValidateStrLen(val.data.text, 0x40);
		outSched.m_productId.Set(s != NULL ? s : "");
		break;
	}
	case 20: {
		const char *s = CalValidateStrLen(val.data.text, 0x40);
		outSched.m_categoryId.Set(s != NULL ? s : "");
		break;
	}
	case 21: {
		const char *s = CalValidateStrLen(val.data.text, 0x40);
		outSched.m_contentId.Set(s != NULL ? s : "");
		break;
	}
	case 22: {
		const char *s = CalValidateStrLen(val.data.text, 0x40);
		outSched.m_titleId.Set(s != NULL ? s : "");
		break;
	}
	case 23: {
		const char *s = CalValidateStrLen(val.data.text, 0x400);
		outSched.m_rrule.Set(s != NULL ? s : "");
		break;
	}
	case 24: {
		const char *s = CalValidateStrLen(val.data.text, 0x40);
		paf::string sqlDt(s != NULL ? s : "");
		outSched.SetRecurrenceId(CalParseSqlToCompact(sqlDt), 123, 0, 0);
		break;
	}
	case 26: {
		const char *s = CalValidateStrLen(val.data.text, 0x6006);
		paf::string exStr(s != NULL ? s : "");
		CalendarStringList list;
		SplitExdatesString(exStr, list);
		outSched.m_exdates.m_list = list.m_list;
		break;
	}
	default:
		break;
	}
	return 0;
}

int ScheduleDaoSql::ReadScheduleRecord(dbutil::RefPtr<dbutil::Record> &rec,
				       const int32_t *colIds, unsigned int colCount,
				       CalendarSchedule &outSched)
{
	int ret = 0;
	for (unsigned int i = 0; i < colCount; ++i) {
		const char *colName = kCalendarColumnSchema[colIds[i]].name;
		dbutil::Value val;
		ret = rec->GetValue(paf::string(colName), &val);
		if (ret != 0)
			break;
		ret = ReadScheduleColumnValue(val, colIds[i], outSched);
		if (ret != 0)
			break;
	}
	return ret;
}

int ScheduleDaoSql::ReadScheduleRow(dbutil::RowidResult &result, const int32_t *colIds,
				    unsigned int colCount, int rowIndex,
				    CalendarSchedule &outSched)
{
	paf::string colList("");
	for (unsigned int i = 0; i < colCount; ++i) {
		colList += kCalendarColumnSchema[colIds[i]].name;
		if (i != colCount - 1)
			colList.append(", ");
	}
	SceInt64 rowid = result.GetRowid(rowIndex);
	dbutil::RefPtr<dbutil::Record> rec;
	int ret = result.OpenRecord(rowid, colList, &rec);
	if (ret == 0)
		ret = ReadScheduleRecord(rec, colIds, colCount, outSched);
	return ret;
}

int ScheduleDaoSql::BuildUidInClause(const CalendarScheduleVec &schedules, paf::string &outSql)
{
	paf::vector<CalendarSqlCondition> conds;
	for (unsigned int i = 0; i < schedules.size(); ++i) {
		const char *uidStr = schedules[i].m_uid.Get();
		conds.push_back(CalendarSqlCondition(kSqlColUid, kSqlOpEq,
						     paf::string(uidStr != NULL ? uidStr : "")));
	}
	return CalSqlJoinIn(conds, outSql);
}

int ScheduleDaoSql::BuildCalendarIdInClause(const paf::vector<uint16_t> &calendarIds,
					    paf::string &outSql)
{
	paf::vector<CalendarSqlCondition> conds;
	for (unsigned int i = 0; i < calendarIds.size(); ++i) {
		conds.push_back(CalendarSqlCondition(kSqlColCalendarId, kSqlOpEq,
						     CalFormatInt64((int64_t)calendarIds[i])));
	}
	return CalSqlJoinIn(conds, outSql);
}

int ScheduleDaoSql::BuildKeywordLikeClause(const paf::string &keyword, paf::string &outSql)
{
	paf::string pattern("%");
	pattern.append(keyword);
	pattern.append("%");

	paf::vector<CalendarSqlCondition> conds;
	for (int i = 0; i < 3; ++i) {
		const char *colName = kCalendarColumnSchema[kSearchTextCols[i]].name;
		conds.push_back(CalendarSqlCondition(paf::string(colName), kSqlOpLike, pattern));
	}
	return CalSqlJoinOr(conds, outSql);
}

paf::vector<paf::string> ScheduleDaoSql::TokenizeSearchKeyword(const paf::string &keyword)
{
	paf::vector<paf::string> out;
	paf::list<paf::string> tokens;
	paf::common::string_util::tokenize(tokens, keyword, 0, ' ');
	for (paf::list<paf::string>::iterator it = tokens.begin(); it != tokens.end(); ++it)
		out.push_back(*it);
	return out;
}

int ScheduleDaoSql::BuildRecurrenceIdInClause(const CalendarScheduleVec &schedules,
					      paf::string &outSql)
{
	paf::vector<CalendarSqlCondition> conds;
	for (unsigned int i = 0; i < schedules.size(); ++i) {
		conds.push_back(CalendarSqlCondition(kSqlColRecurrenceId, kSqlOpEq,
						     schedules[i].m_recurrenceId.m_str));
	}
	return CalSqlJoinIn(conds, outSql);
}

paf::string ScheduleDaoSql::BuildAllDayFilterClause(bool isAllDay)
{
	paf::string clause("( LENGTH(start_time) ");
	if (isAllDay)
		clause.append("<= 10 )");
	else
		clause.append("> 10 )");
	return clause;
}

int ScheduleDaoSql::BuildMonthlySelectSql(const CalendarScheduleQuery &query,
					  const paf::string &tableName, paf::string &outSql)
{
	int ret = 0;
	if (query.sortOrder == 0) {
		ret = BuildSelectColumnsSql(outSql, tableName, kMonthlySummaryCols, 9);
		if (ret != 0)
			return ret;

		if (query.onlyVisibleCalendars) {
			paf::string calClause("");
			BuildCalendarIdInClause(query.calendarIds, calClause);
			if (calClause.size() != 0) {
				outSql.append(kSqlWhere);
				outSql.append(calClause);
			}
		}

		paf::string uidClause("");
		if (query.queryMode == 2) {
			ret = BuildUidInClause(query.filterSchedules, uidClause);
			if (uidClause.size() != 0) {
				if (query.onlyVisibleCalendars)
					outSql.append(kSqlAnd);
				else
					outSql.append(kSqlWhere);
				outSql.append(uidClause);
			}
		} else {
			paf::string startSql("");
			if (query.subQueryStage == 1) {
				paf::string c = CalFormatRtcDateTime(query.startDateTime, true);
				startSql = CalFormatCompactToSql(c);
			} else {
				paf::string c = CalFormatRtcDateTime(query.startDateTime, false);
				startSql = CalFormatCompactToSql(c);
			}
			paf::string endSql = CalFormatCompactToSql(
				CalFormatRtcDateTime(query.endDateTime, false));

			paf::vector<paf::string> startVals;
			startVals.push_back(startSql);
			paf::string rangeClause("");
			paf::string colStart("start_time");
			ret = AppendOrConditionList(colStart, kSqlOpGe, startVals, rangeClause);
			if (rangeClause.size() != 0) {
				rangeClause.append(kSqlAnd);
				paf::vector<paf::string> endVals;
				endVals.push_back(endSql);
				paf::string colStart2("start_time");
				ret = AppendOrConditionList(colStart2, kSqlOpLt, endVals,
							    rangeClause);
				if (query.onlyVisibleCalendars && uidClause.size() == 0)
					outSql.append(kSqlAnd);
				else
					outSql.append(kSqlWhere);
				outSql.append(rangeClause);
			}

			if (query.subQueryStage == 1) {
				outSql.append(kSqlAnd);
				outSql.append(BuildAllDayFilterClause(true));
			} else if (query.subQueryStage == 4) {
				outSql.append(kSqlAnd);
				outSql.append(BuildAllDayFilterClause(false));
			}
		}
	} else if (query.sortOrder == 1) {
		ret = BuildSelectColumnsSql(outSql, tableName, kMonthlyFullCols, 22);
		if (ret != 0)
			return ret;

		switch (query.queryMode) {
		case 0:
			if (query.onlyVisibleCalendars) {
				paf::string calClause("");
				ret = BuildCalendarIdInClause(query.calendarIds, calClause);
				if (calClause.size() != 0) {
					outSql.append(kSqlWhere);
					outSql.append(calClause);
				}
			}
			break;
		case 1: {
			CalendarScheduleQuery localQuery = query;
			localQuery.ConvertRangeToLocal();
			paf::rtc::DateTime delta;
			CalDateTimeInitZero(delta);
			delta.hour = 24;
			paf::rtc::DateTime endDt;
			CalDateTimeAddDuration(localQuery.startDateTime, false, delta, endDt);

			paf::string startSql = CalFormatCompactToSql(
				CalFormatRtcDateTime(localQuery.startDateTime, false));
			paf::string endSql = CalFormatCompactToSql(
				CalFormatRtcDateTime(endDt, false));

			paf::string rangeClause("");
			paf::vector<paf::string> startVals;
			startVals.push_back(startSql);
			AppendOrConditionList(paf::string("start_time"), kSqlOpGe, startVals,
					      rangeClause);

			paf::vector<paf::string> endVals;
			endVals.push_back(endSql);
			ret = AppendOrConditionList(paf::string("start_time"), kSqlOpLt, endVals,
						    rangeClause);
			if (rangeClause.size() != 0) {
				outSql.append(kSqlWhere);
				outSql.append(rangeClause);
			}
			if (query.onlyVisibleCalendars) {
				paf::string calClause("");
				ret = BuildCalendarIdInClause(query.calendarIds, calClause);
				if (calClause.size() != 0) {
					outSql.append(kSqlAnd);
					outSql.append(calClause);
				}
			}
			break;
		}
		case 2:
		case 4:
		case 5: {
			paf::string uidClause("");
			ret = BuildUidInClause(query.filterSchedules, uidClause);
			if (uidClause.size() != 0) {
				outSql.append(kSqlWhere);
				outSql.append(uidClause);
			}
			if (query.onlyVisibleCalendars) {
				paf::string calClause("");
				ret = BuildCalendarIdInClause(query.calendarIds, calClause);
				if (calClause.size() != 0) {
					outSql.append(kSqlAnd);
					outSql.append(calClause);
				}
			}
			break;
		}
		case 3: {
			paf::string uidClause("");
			BuildUidInClause(query.filterSchedules, uidClause);
			if (uidClause.size() != 0) {
				outSql.append(kSqlWhere);
				outSql.append(uidClause);
			}
			paf::string recClause("");
			ret = BuildRecurrenceIdInClause(query.filterSchedules, recClause);
			if (recClause.size() != 0) {
				outSql.append(kSqlAnd);
				outSql.append(recClause);
			}
			if (query.onlyVisibleCalendars) {
				paf::string calClause("");
				ret = BuildCalendarIdInClause(query.calendarIds, calClause);
				if (calClause.size() != 0) {
					outSql.append(kSqlAnd);
					outSql.append(calClause);
				}
			}
			break;
		}
		case 6: {
			paf::string likeClause("");
			paf::vector<paf::string> words = TokenizeSearchKeyword(query.searchKeyword);
			for (unsigned int i = 0; i < words.size(); ++i) {
				paf::string tokClause("");
				ret = BuildKeywordLikeClause(words[i], tokClause);
				if (tokClause.size() != 0) {
					if (likeClause.size() != 0)
						likeClause.append(kSqlAnd);
					likeClause.append(tokClause);
				}
			}
			if (likeClause.size() != 0) {
				outSql.append(kSqlWhere);
				outSql.append(likeClause);
			}
			if (query.onlyVisibleCalendars) {
				paf::string calClause("");
				ret = BuildCalendarIdInClause(query.calendarIds, calClause);
				if (calClause.size() != 0) {
					outSql.append(kSqlAnd);
					outSql.append(calClause);
				}
			}
			break;
		}
		default:
			break;
		}
	} else if (query.sortOrder == 2) {
		ret = BuildSelectColumnsSql(outSql, tableName, kMonthlyFullCols, 22);
		if (ret != 0)
			return ret;

		if (query.queryMode == 2) {
			if (query.onlyVisibleCalendars) {
				paf::string calClause("");
				ret = BuildCalendarIdInClause(query.calendarIds, calClause);
				if (calClause.size() != 0) {
					outSql.append(kSqlWhere);
					outSql.append(calClause);
				}
			}
			paf::string uidClause("");
			ret = BuildUidInClause(query.filterSchedules, uidClause);
			if (uidClause.size() != 0) {
				if (query.onlyVisibleCalendars)
					outSql.append(kSqlAnd);
				else
					outSql.append(kSqlWhere);
				outSql.append(uidClause);
			}
		}
	}
	return ret;
}

int ScheduleDaoSql::GetAllMonthlyTableNames(paf::common::SharedPtr<CalendarDbHandle> db,
					    paf::vector<paf::string> &outTables,
					    bool /*includeInvalid*/)
{
	paf::string sql("");
	paf::string regTable("tbl_schedule_table");
	int ret = BuildSelectColumnsSql(sql, regTable, kTblSchedSelectCols, 2);
	if (ret != 0)
		return ret;

	dbutil::RowidResult res;
	ret = db->Execute(sql, 0, NULL, &res, NULL, NULL);
	if (ret != 0)
		return ret;

	int rowCount = (int)res.m_rowids.size();
	for (int i = 0; i < rowCount; ++i) {
		SceInt64 rowid = res.GetRowid(i);
		dbutil::RefPtr<dbutil::Record> rec;
		if (res.OpenRecord(rowid, paf::string("id, table_name"), &rec) != 0)
			continue;
		dbutil::Value val;
		if (rec->GetValue(paf::string("table_name"), &val) == 0) {
			const char *s = CalValidateStrLen(val.data.text, 0x40);
			if (s != NULL)
				outTables.push_back(paf::string(s));
		}
	}
	if (outTables.size() > 1)
		paf::sort(outTables.begin(), outTables.end());
	return 0;
}

int ScheduleDaoSql::DeleteExceptionsByMasterUid(paf::common::SharedPtr<CalendarDbHandle> db,
						const CalendarSchedule &sched)
{
	paf::vector<paf::string> tables;
	int ret = GetAllMonthlyTableNames(db, tables, false);
	if (ret != 0)
		return ret;

	CalendarScheduleQuery query;
	query.queryMode = 2;
	query.sortOrder = 1;
	query.filterSchedules.push_back(sched);

	for (unsigned int t = 0; t < tables.size(); ++t) {
		paf::string sql("");
		if (BuildMonthlySelectSql(query, tables[t], sql) != 0)
			continue;
		dbutil::RowidResult res;
		if (db->Execute(sql, 0, NULL, &res, NULL, NULL) != 0)
			continue;
		int rowCount = (int)res.m_rowids.size();
		for (int i = 0; i < rowCount; ++i) {
			CalendarSchedule found;
			if (ReadScheduleRow(res, kMonthlyFullCols, 22, i, found) == 0) {
				DeleteMonthlyScheduleRow(db, found);
				DeleteAlarmBySchedule(db, found);
			}
		}
	}
	return 0;
}

int ScheduleDaoSql::DeleteRecurrenceByScheduleUid(paf::common::SharedPtr<CalendarDbHandle> db,
						  const CalendarSchedule &sched)
{
	paf::string tableName("tbl_calendar_recurrence_schedule");
	paf::string sql("DELETE FROM ");
	sql.append(tableName);
	sql.append(kSqlWhere);
	sql.append("uid = ?");

	const char *uidStr = sched.m_uid.Get();
	paf::string uid(uidStr != NULL ? uidStr : "");

	dbutil::Value values[1];
	values[0].type = SQLITE_TEXT;
	values[0].size = (int)uid.size();
	values[0].data.text = uid.c_str();

	int ret = db->Execute(sql, 1, values, NULL, NULL, NULL);
	if (ret == 0 && db->GetChanges() == 0)
		ret = (int)0x80108620u;
	return ret;
}

int ScheduleDaoSql::BuildDeleteByUidRecIdCalIdSql(paf::string &sql, dbutil::Value *values,
						  const paf::string &tableName,
						  const paf::string &uid,
						  const paf::string &recurrenceId,
						  uint16_t calendarId)
{
	sql.append("DELETE FROM ");
	sql.append(tableName);
	sql.append(" WHERE ");
	sql.append("uid = ?");
	sql.append(kSqlAnd);
	sql.append("recurrence_id = ?");
	sql.append(kSqlAnd);
	sql.append("calendar_id = ?");

	values[0].type = SQLITE_TEXT;
	values[0].size = (int)uid.size();
	values[0].data.text = uid.c_str();
	values[1].type = SQLITE_TEXT;
	values[1].size = (int)recurrenceId.size();
	values[1].data.text = recurrenceId.c_str();
	values[2].type = SQLITE_INTEGER;
	values[2].data.integer = calendarId;
	return 0;
}

int ScheduleDaoSql::DeleteMonthlyScheduleRowByCalId(paf::common::SharedPtr<CalendarDbHandle> db,
						    const CalendarSchedule &sched)
{
	paf::rtc::DateTime startDt;
	sched.GetStartDateTime(startDt);

	paf::string tableName("");
	int ret = FormatMonthlyTableName(startDt.year, startDt.month, tableName);
	if (ret != 0)
		return ret;

	bool exists = false;
	ret = CheckTableExists(db, tableName, &exists);
	if (ret != 0 || !exists)
		return (ret == 0) ? (int)0x80108620u : ret;

	const char *uidStr = sched.m_uid.Get();
	paf::string uid(uidStr != NULL ? uidStr : "");
	paf::string recId = sched.m_recurrenceId.m_str;

	paf::string sql("");
	dbutil::Value values[3];
	ret = BuildDeleteByUidRecIdCalIdSql(sql, values, tableName, uid, recId,
					    sched.m_calendarId);
	if (ret == 0) {
		ret = db->Execute(sql, 3, values, NULL, NULL, NULL);
		if (ret == 0 && db->GetChanges() == 0)
			ret = (int)0x80108620u;
	}
	return ret;
}

int ScheduleDaoSql::DeleteExceptionsByMasterUidAndCalId(
	paf::common::SharedPtr<CalendarDbHandle> db,
	const CalendarSchedule &sched, uint16_t calendarId)
{
	paf::vector<paf::string> tables;
	int ret = GetAllMonthlyTableNames(db, tables, false);
	if (ret != 0)
		return ret;

	CalendarScheduleQuery query;
	query.queryMode = 2;
	query.sortOrder = 1;
	query.filterSchedules.push_back(sched);
	query.calendarIds.push_back(calendarId);

	for (unsigned int t = 0; t < tables.size(); ++t) {
		paf::string sql("");
		if (BuildMonthlySelectSql(query, tables[t], sql) != 0)
			continue;
		dbutil::RowidResult res;
		if (db->Execute(sql, 0, NULL, &res, NULL, NULL) != 0)
			continue;
		int rowCount = (int)res.m_rowids.size();
		for (int i = 0; i < rowCount; ++i) {
			CalendarSchedule found;
			if (ReadScheduleRow(res, kMonthlyFullCols, 22, i, found) == 0) {
				DeleteMonthlyScheduleRowByCalId(db, found);
				DeleteAlarmBySchedule(db, found);
			}
		}
	}
	return 0;
}

int ScheduleDaoSql::BeginWriteTransaction(paf::common::SharedPtr<CalendarDbHandle> db,
					  int mode, int timeoutUs)
{
	return CalBeginWriteTxWithTimeout(db, mode, timeoutUs);
}

/* Slot 4 (+0x10): 0x810843be */
int ScheduleDaoSql::SyncSchedules(uint16_t calendarId, void *outResult)
{
	const paf::vector<CalDavResourceRef> *serverRefs =
		static_cast<const paf::vector<CalDavResourceRef> *>(outResult);
	paf::common::SharedPtr<CalendarDbHandle> db =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);

	int ret = CalWaitForWriteAccess(db);
	if (ret != 0)
		return ret;

	ret = BeginWriteTransaction(db, 1, 100000000);
	if (ret != 0)
		return ret;

	paf::vector<paf::string> tables;
	ret = GetAllMonthlyTableNames(db, tables, false);
	if (ret != 0)
		return ret;

	tables.push_back(paf::string("tbl_calendar_recurrence_schedule"));

	int finalRet = 0;
	for (unsigned int t = 0; t < tables.size(); ++t) {
		const paf::string &tableName = tables[t];
		paf::string sql("SELECT schedule_id, uid, recurrence_id, resource_name FROM ");
		sql.append(tableName);
		sql.append(kSqlWhere);
		sql.append("calendar_id = ");
		sql.append(CalFormatInt64((int64_t)calendarId));

		paf::vector<paf::string> resNames;
		paf::vector<paf::string> uids;
		paf::vector<paf::string> recIds;
		paf::vector<int64_t> calIds;

		dbutil::RowidResult res;
		int qRet = db->Execute(sql, 0, NULL, &res, NULL, NULL);
		if (qRet == 0) {
			int rowCount = (int)res.m_rowids.size();
			for (int i = 0; i < rowCount; ++i) {
				SceInt64 rowid = res.GetRowid(i);
				dbutil::RefPtr<dbutil::Record> rec;
				qRet = res.OpenRecord(
					rowid,
					paf::string("resource_name, uid, recurrence_id, calendar_id"),
					&rec);
				if (qRet != 0)
					continue;
				dbutil::Value v;
				rec->GetValue(paf::string("resource_name"), &v);
				const char *rn = CalValidateStrLen(v.data.text, 0x400);
				resNames.push_back(paf::string(rn != NULL ? rn : ""));

				rec->GetValue(paf::string("uid"), &v);
				const char *u = CalValidateStrLen(v.data.text, 0x400);
				uids.push_back(paf::string(u != NULL ? u : ""));

				rec->GetValue(paf::string("recurrence_id"), &v);
				const char *r = CalValidateStrLen(v.data.text, 0x400);
				recIds.push_back(paf::string(r != NULL ? r : ""));

				qRet = rec->GetValue(paf::string("calendar_id"), &v);
				calIds.push_back(v.data.integer);
			}
		}
		finalRet = qRet;

		CalendarSchedule workSched;
		int delRet = 0;
		for (unsigned int i = 0; i < resNames.size(); ++i) {
			const paf::string &localRes = resNames[i];
			bool existsOnServer = false;
			if (serverRefs != NULL) {
				for (unsigned int j = 0; j < serverRefs->size(); ++j) {
					const paf::string &href = (*serverRefs)[j].href;
					if (href.size() > localRes.size()) {
						paf::string tail = href.substr(
							href.size() - localRes.size(),
							localRes.size());
						if (sce_paf_strcmp(tail.c_str(),
								   localRes.c_str()) == 0) {
							existsOnServer = true;
							break;
						}
					}
				}
			}
			if (existsOnServer)
				continue;

			const paf::string &uid = uids[i];
			const paf::string &recId = recIds[i];
			uint16_t calId = (uint16_t)calIds[i];
			workSched.m_uid.Set(uid.c_str());

			paf::string delSql("");
			dbutil::Value values[3];
			delRet = BuildDeleteByUidRecIdCalIdSql(delSql, values, tableName,
							       uid, recId, calId);
			if (delRet == 0)
				delRet = db->Execute(delSql, 3, values, NULL, NULL, NULL);

			if (delRet == 0 &&
			    sce_paf_strcmp(tableName.c_str(),
					   "tbl_calendar_recurrence_schedule") == 0) {
				workSched.m_calendarId = calId;
				DeleteExceptionsByMasterUidAndCalId(db, workSched, calId);
			}
		}

		if (delRet == (int)0x80108618u || delRet == (int)0x80108631u) {
			delRet = DeleteRecurrenceByScheduleUid(db, workSched);
			if (finalRet == 0)
				DeleteExceptionsByMasterUid(db, workSched);
		}
		if (delRet == 0) {
			if (!workSched.HasRecurrenceId()) {
				DeleteFavoriteSearchBySchedule(db, workSched);
				DeleteFriendsBySchedule(db, workSched);
				DeleteEventImageBySchedule(db, workSched);
			}
			DeleteNewSearchBySchedule(db, workSched);
			DeleteAlarmBySchedule(db, workSched);
			DeleteStrideBySchedule(db, workSched);
		}
	}

	if (db.get() != NULL)
		db->Commit();
	return finalRet;
}


/* ============================================================================
 * Part 2: Insert / Update / Delete / Query helpers and Slots 5..9
 * (0x810859fa..0x81092efe)
 * ============================================================================ */

int ScheduleDaoSql::BindAlarmColumnValue(dbutil::Value &val, paf::string &textBuf,
					 const CalendarAlarm &alarm,
					 const paf::string &uid,
					 const paf::string &recurrenceId, int colId)
{
	switch (colId) {
	case 28:
		textBuf = uid;
		val.type = SQLITE_TEXT;
		val.size = (int)textBuf.size();
		val.data.text = textBuf.c_str();
		break;
	case 29:
		textBuf = recurrenceId;
		val.type = SQLITE_TEXT;
		val.size = (int)textBuf.size();
		val.data.text = textBuf.c_str();
		break;
	case 30:
		textBuf = alarm.m_summary;
		val.type = SQLITE_TEXT;
		val.size = (int)textBuf.size();
		val.data.text = textBuf.c_str();
		break;
	case 31:
		textBuf = alarm.m_description;
		val.type = SQLITE_TEXT;
		val.size = (int)textBuf.size();
		val.data.text = textBuf.c_str();
		break;
	case 32:
		textBuf = alarm.m_attendee;
		val.type = SQLITE_TEXT;
		val.size = (int)textBuf.size();
		val.data.text = textBuf.c_str();
		break;
	case 33: {
		const char *durStr = icaldurationtype_as_ical_string(alarm.m_trigger.duration);
		textBuf = paf::string(durStr != NULL ? durStr : "");
		val.type = SQLITE_TEXT;
		val.size = (int)textBuf.size();
		val.data.text = textBuf.c_str();
		break;
	}
	case 34:
		val.type = SQLITE_INTEGER;
		val.data.integer = (SceInt64)alarm.m_action;
		break;
	default:
		break;
	}
	return 0;
}

int ScheduleDaoSql::BuildInsertAlarmSql(paf::string &sql, dbutil::Value *values,
					paf::string *textBufs,
					const paf::string &tableName,
					const CalendarAlarm &alarm,
					const paf::string &uid,
					const paf::string &recurrenceId,
					const int32_t *colIds, int colCount)
{
	sql.append("INSERT OR IGNORE INTO ");
	sql.append(tableName);
	sql.append(" (");
	for (int i = 0; i < colCount; ++i) {
		sql += kCalendarColumnSchema[colIds[i]].name;
		if (i != colCount - 1)
			sql.append(", ");
		BindAlarmColumnValue(values[i], textBufs[i], alarm, uid, recurrenceId, colIds[i]);
	}
	sql.append(") values (");
	for (int i = 0; i < colCount; ++i) {
		sql.append("?");
		if (i != colCount - 1)
			sql.append(", ");
	}
	sql.append(" ) ");
	return 0;
}

int ScheduleDaoSql::InsertScheduleAlarms(paf::common::SharedPtr<CalendarDbHandle> db,
					 CalendarSchedule &sched)
{
	paf::string tableName("tbl_calendar_alarm_trigger");
	const char *uidStr = sched.m_uid.Get();
	paf::string uid(uidStr != NULL ? uidStr : "");
	paf::string recId = sched.m_recurrenceId.m_str;

	CalendarAlarmList alarms;
	alarms.m_list = sched.m_alarms.m_list;

	int ret = 0;
	for (unsigned int i = 0; i < alarms.m_list.size(); ++i) {
		paf::vector<paf::string> textBufs;
		textBufs.reserve(7);
		for (int tb = 0; tb < 7; ++tb)
			textBufs.push_back(paf::string(""));
		dbutil::Value values[7];
		paf::string sql("");
		BuildInsertAlarmSql(sql, values, &textBufs[0], tableName,
				    alarms.m_list[i], uid, recId, kAlarmInsertCols, 7);
		ret = db->Execute(sql, 7, values, NULL, NULL, NULL);
		if (db->GetChanges() == 0)
			ret = (int)0x80108618u;
	}
	return ret;
}

int ScheduleDaoSql::JoinExdatesString(const CalendarStringList &exdates, paf::string &outStr)
{
	for (unsigned int i = 0; i < exdates.m_list.size(); ++i) {
		outStr.append(exdates.m_list[i]);
		outStr.append("/");
	}
	return 0;
}

paf::string ScheduleDaoSql::FormatScheduleTextColumn(const CalendarSchedule &sched, int colId)
{
	paf::string out("");
	switch (colId) {
	case 4: {
		const char *s = sched.m_summary.Get();
		out = paf::string(s != NULL ? s : "");
		break;
	}
	case 5:
	case 44:
	case 47:
	case 58:
		out = CalFormatCompactToSql(sched.m_dtStart.m_str);
		break;
	case 6:
	case 59:
		out = CalFormatCompactToSql(sched.m_dtEnd.m_str);
		break;
	case 7:
	case 42:
	case 48:
	case 56: {
		const char *s = sched.m_uid.Get();
		out = paf::string(s != NULL ? s : "");
		break;
	}
	case 9: {
		const char *s = sched.m_description.Get();
		out = paf::string(s != NULL ? s : "");
		break;
	}
	case 11: {
		const char *s = sched.m_location.Get();
		out = paf::string(s != NULL ? s : "");
		break;
	}
	case 12: {
		const char *s = sched.m_etag.Get();
		out = paf::string(s != NULL ? s : "");
		break;
	}
	case 14: {
		const char *s = sched.m_resourceName.Get();
		out = paf::string(s != NULL ? s : "");
		break;
	}
	case 15: {
		const char *s = sched.m_url.Get();
		out = paf::string(s != NULL ? s : "");
		break;
	}
	case 17:
	case 46:
		out = CalFormatCompactToSql(sched.m_dtStamp);
		break;
	case 19: {
		const char *s = sched.m_productId.Get();
		out = paf::string(s != NULL ? s : "");
		break;
	}
	case 20: {
		const char *s = sched.m_categoryId.Get();
		out = paf::string(s != NULL ? s : "");
		break;
	}
	case 21: {
		const char *s = sched.m_contentId.Get();
		out = paf::string(s != NULL ? s : "");
		break;
	}
	case 22: {
		const char *s = sched.m_titleId.Get();
		out = paf::string(s != NULL ? s : "");
		break;
	}
	case 23: {
		const char *s = sched.m_rrule.Get();
		out = paf::string(s != NULL ? s : "");
		break;
	}
	case 24:
	case 43:
	case 49:
	case 57:
		out = sched.m_recurrenceId.m_str;
		break;
	case 26: {
		CalendarStringList copyList;
		copyList.m_list = sched.m_exdates.m_list;
		JoinExdatesString(copyList, out);
		break;
	}
	default:
		break;
	}
	return out;
}

int ScheduleDaoSql::GetScheduleIntColumn(const CalendarSchedule &sched, int colId)
{
	int val = 0;
	switch (colId) {
	case 2: {
		paf::rtc::DateTime startDt;
		paf::rtc::DateTime localDt;
		sched.GetStartDateTime(startDt);
		CalDateTimeConvertTz(startDt, -1, 122, localDt, -1);
		val = (int)localDt.day;
		break;
	}
	case 10:
		val = (int)sched.m_calendarId;
		break;
	case 13:
		val = (int)sched.m_sequence;
		break;
	case 16:
		val = sched.m_favorite ? 1 : 0;
		break;
	case 18:
		val = sched.GetStartTzOffset();
		break;
	case 25:
		val = -1;
		break;
	default:
		break;
	}
	return val;
}

int ScheduleDaoSql::BuildInsertScheduleSql(paf::string &sql, dbutil::Value *values,
					   paf::string *textBufs,
					   const paf::string &tableName,
					   const CalendarSchedule &sched,
					   const int32_t *colIds, int colCount)
{
	sql.append("INSERT OR IGNORE INTO ");
	sql.append(tableName);
	sql.append(" (");
	for (int i = 0; i < colCount; ++i) {
		int colId = colIds[i];
		sql.append(kCalendarColumnSchema[colId].name);
		if (i != colCount - 1)
			sql.append(", ");
		int dbType = kCalendarColumnSchema[colId].dbType;
		if (dbType == kCalSqlTypeInteger) {
			values[i].type = SQLITE_INTEGER;
			values[i].data.integer = (SceInt64)GetScheduleIntColumn(sched, colId);
		} else if (dbType == kCalSqlTypeText) {
			textBufs[i] = FormatScheduleTextColumn(sched, colId);
			values[i].type = SQLITE_TEXT;
			values[i].size = (int)textBufs[i].size();
			values[i].data.text = textBufs[i].c_str();
		}
	}
	sql.append(") values (");
	for (int i = 0; i < colCount; ++i) {
		sql.append("?");
		if (i != colCount - 1)
			sql.append(", ");
	}
	sql.append(" ) ");
	return 0;
}

int ScheduleDaoSql::InsertNewSearchRow(paf::common::SharedPtr<CalendarDbHandle> db,
				       const CalendarSchedule &sched)
{
	paf::string tableName("tbl_calendar_new_search");
	paf::vector<paf::string> textBufs;
	textBufs.reserve(4);
	for (int tb = 0; tb < 4; ++tb)
		textBufs.push_back(paf::string(""));
	dbutil::Value values[4];
	paf::string sql("");
	int ret = BuildInsertScheduleSql(sql, values, &textBufs[0], tableName, sched,
					 kNewSearchInsertCols, 4);
	if (ret == 0) {
		ret = db->Execute(sql, 4, values, NULL, NULL, NULL);
		if (db->GetChanges() == 0)
			ret = (int)0x80108618u;
	}
	return ret;
}

int ScheduleDaoSql::BindEventImageColumnValue(dbutil::Value &val, paf::string &textBuf,
					      const CalendarEventImage &img,
					      const paf::string &uid, int colId)
{
	if (colId == 51) {
		val.type = SQLITE_INTEGER;
		val.data.integer = img.imageId;
	} else if (colId == 52) {
		textBuf = uid;
		val.type = SQLITE_TEXT;
		val.size = (int)textBuf.size();
		val.data.text = textBuf.c_str();
	} else if (colId == 54) {
		textBuf = img.url;
		val.type = SQLITE_TEXT;
		val.size = (int)textBuf.size();
		val.data.text = textBuf.c_str();
	}
	return 0;
}

int ScheduleDaoSql::BuildInsertEventImageSql(paf::string &sql, dbutil::Value *values,
					     paf::string *textBufs,
					     const paf::string &tableName,
					     const CalendarEventImage &img,
					     const paf::string &uid,
					     const int32_t *colIds, int colCount)
{
	sql.append("INSERT OR IGNORE INTO ");
	sql.append(tableName);
	sql.append(" (");
	for (int i = 0; i < colCount; ++i) {
		sql += kCalendarColumnSchema[colIds[i]].name;
		if (i != colCount - 1)
			sql.append(", ");
		BindEventImageColumnValue(values[i], textBufs[i], img, uid, colIds[i]);
	}
	sql.append(") values (");
	for (int i = 0; i < colCount; ++i) {
		sql.append("?");
		if (i != colCount - 1)
			sql.append(", ");
	}
	sql.append(" ) ");
	return 0;
}

int ScheduleDaoSql::InsertScheduleEventImages(paf::common::SharedPtr<CalendarDbHandle> db,
					      const CalendarSchedule &sched)
{
	paf::string tableName("tbl_event_image");
	paf::vector<paf::string> textBufs;
	textBufs.reserve(4);
	for (int tb = 0; tb < 4; ++tb)
		textBufs.push_back(paf::string(""));
	dbutil::Value values[4];
	paf::vector<CalendarEventImage> images(sched.m_images);

	int ret = 0;
	for (unsigned int i = 0; i < images.size(); ++i) {
		paf::string sql("");
		const char *uidStr = sched.m_uid.Get();
		paf::string uid(uidStr != NULL ? uidStr : "");
		ret = BuildInsertEventImageSql(sql, values, &textBufs[0], tableName,
					       images[i], uid, kEventImageInsertCols, 4);
		if (ret == 0)
			ret = db->Execute(sql, 4, values, NULL, NULL, NULL);
	}
	return ret;
}

int ScheduleDaoSql::InsertFavoriteSearchRow(paf::common::SharedPtr<CalendarDbHandle> db,
					    const CalendarSchedule &sched)
{
	paf::string tableName("tbl_calendar_favorite_search");
	paf::vector<paf::string> textBufs;
	textBufs.reserve(3);
	for (int tb = 0; tb < 3; ++tb)
		textBufs.push_back(paf::string(""));
	dbutil::Value values[3];
	paf::string sql("");
	int ret = BuildInsertScheduleSql(sql, values, &textBufs[0], tableName, sched,
					 kFavSearchInsertCols, 3);
	if (ret == 0) {
		ret = db->Execute(sql, 3, values, NULL, NULL, NULL);
		if (ret == 0 && db->GetChanges() == 0)
			ret = (int)0x80108620u;
	}
	return ret;
}

int ScheduleDaoSql::InsertStrideRow(paf::common::SharedPtr<CalendarDbHandle> db,
				    const CalendarSchedule &sched)
{
	paf::string tableName("tbl_stride_multi_days");
	paf::vector<paf::string> textBufs;
	textBufs.reserve(4);
	for (int tb = 0; tb < 4; ++tb)
		textBufs.push_back(paf::string(""));
	dbutil::Value values[4];
	paf::string sql("");
	int ret = BuildInsertScheduleSql(sql, values, &textBufs[0], tableName, sched,
					 kStrideInsertCols, 4);
	if (ret == 0)
		ret = db->Execute(sql, 4, values, NULL, NULL, NULL);
	return ret;
}

int ScheduleDaoSql::BuildInsertTableRegistrySql(paf::string &sql, dbutil::Value *values,
						const paf::string &registryTable,
						const paf::string &tableName,
						const int32_t *colIds, int colCount)
{
	sql.append("INSERT OR IGNORE INTO ");
	sql.append(registryTable);
	sql.append(" (");
	for (int i = 0; i < colCount; ++i) {
		sql += kCalendarColumnSchema[colIds[i]].name;
		if (i != colCount - 1)
			sql.append(", ");
		values[i].type = SQLITE_TEXT;
		values[i].size = (int)tableName.size();
		values[i].data.text = tableName.c_str();
	}
	sql.append(") values (");
	for (int i = 0; i < colCount; ++i) {
		sql.append("?");
		if (i != colCount - 1)
			sql.append(", ");
	}
	sql.append(" ) ");
	return 0;
}

int ScheduleDaoSql::RegisterMonthlyTable(paf::common::SharedPtr<CalendarDbHandle> db,
					 const paf::string &tableName)
{
	paf::string regTable("tbl_schedule_table");
	int ret = CalSqlCreateTable(db, regTable, kTblSchedCreateCols, 2);
	if (ret != 0)
		return ret;

	paf::string sql("");
	dbutil::Value val;
	BuildInsertTableRegistrySql(sql, &val, regTable, tableName, kTblSchedInsertCols, 1);
	return db->Execute(sql, 1, &val, NULL, NULL, NULL);
}

int ScheduleDaoSql::EnsureMonthlyTable(paf::common::SharedPtr<CalendarDbHandle> db,
				       const paf::string &tableName,
				       const int32_t *colIds, int colCount)
{
	int ret = CalSqlCreateTable(db, tableName, colIds, colCount);
	if (ret == 0)
		ret = RegisterMonthlyTable(db, tableName);
	return ret;
}

int ScheduleDaoSql::GenerateScheduleUid(paf::string &outUid)
{
	SceDateTime now;
	sceRtcGetCurrentClockLocalTime(&now);
	paf::string uid = CalFormatInt64((int64_t)now.year);
	uid.append(CalFormatTwoDigits(now.month));
	uid.append(CalFormatTwoDigits(now.day));
	uid.append(CalFormatTwoDigits(now.hour));
	uid.append(CalFormatTwoDigits(now.minute));
	uid.append(CalFormatTwoDigits(now.second));
	uid.append(CalFormatTwoDigits((uint16_t)(now.microsecond / 10000)));
	outUid = uid;
	return 0;
}

int ScheduleDaoSql::InsertMonthlyScheduleRow(paf::common::SharedPtr<CalendarDbHandle> db,
					     CalendarSchedule &sched)
{
	paf::string uid("");
	const char *curUid = sched.m_uid.Get();
	if (curUid == NULL || curUid[0] == '\0') {
		GenerateScheduleUid(uid);
		sched.m_uid.Set(uid.c_str());
	} else {
		uid = paf::string(curUid);
	}

	const char *curRes = sched.m_resourceName.Get();
	if (curRes == NULL || curRes[0] == '\0') {
		paf::string icsName = CalMakeScheduleIcsFilename(sched);
		sched.m_resourceName.Set(icsName.c_str());
	}

	paf::rtc::DateTime startDt;
	sched.GetStartDateTime(startDt);
	paf::string tableName("");
	FormatMonthlyTableName(startDt.year, startDt.month, tableName);

	paf::vector<paf::string> textBufs;
	textBufs.reserve(21);
	for (int tb = 0; tb < 21; ++tb)
		textBufs.push_back(paf::string(""));
	dbutil::Value values[21];
	paf::string sql("");
	BuildInsertScheduleSql(sql, values, &textBufs[0], tableName, sched, kMonthlyInsertCols, 21);

	int ret = db->Execute(sql, 21, values, NULL, NULL, NULL);
	if (ret != 0) {
		int createRet = EnsureMonthlyTable(db, tableName, kMonthlyFullCols, 22);
		if (createRet != 0)
			return createRet;
		ret = db->Execute(sql, 21, values, NULL, NULL, NULL);
	}
	if (ret == 0) {
		if (db->GetChanges() != 0)
			sched.m_uid.Set(uid.c_str());
		else
			ret = (int)0x80108621u;
	}
	return ret;
}

int ScheduleDaoSql::InsertRecurrenceScheduleRow(paf::common::SharedPtr<CalendarDbHandle> db,
						CalendarSchedule &sched)
{
	paf::string uid("");
	const char *curUid = sched.m_uid.Get();
	if (curUid == NULL || curUid[0] == '\0') {
		GenerateScheduleUid(uid);
		sched.m_uid.Set(uid.c_str());
	} else {
		uid = paf::string(curUid);
	}

	const char *curRes = sched.m_resourceName.Get();
	if (curRes == NULL || curRes[0] == '\0') {
		paf::string icsName = CalMakeScheduleIcsFilename(sched);
		sched.m_resourceName.Set(icsName.c_str());
	}

	paf::string tableName("tbl_calendar_recurrence_schedule");
	int ret = CalSqlCreateTable(db, tableName, kRecurrenceFullCols, 25);
	if (ret != 0)
		return ret;

	paf::vector<paf::string> textBufs;
	textBufs.reserve(24);
	for (int tb = 0; tb < 24; ++tb)
		textBufs.push_back(paf::string(""));
	dbutil::Value values[24];
	paf::string sql("");
	BuildInsertScheduleSql(sql, values, &textBufs[0], tableName, sched,
			       kRecurrenceInsertCols, 24);
	ret = db->Execute(sql, 24, values, NULL, NULL, NULL);
	if (db->GetChanges() != 0) {
		sched.m_uid.Set(uid.c_str());
	} else {
		ret = (int)0x80108621u;
		sched.m_uid.Set("");
	}
	return ret;
}

void ScheduleDaoSql::AppendWhereOrAndClause(paf::string &sql, const paf::string &clause)
{
	if (sql.find(kSqlWhere) == paf::string::npos)
		sql.append(" WHERE ");
	else
		sql.append(" AND ");
	sql.append(clause);
}

paf::string ScheduleDaoSql::BuildRecurrenceStartBeforeClause(const paf::rtc::DateTime &endDt)
{
	bool dateOnly = (endDt.hour == 0 && endDt.minute == 0 && endDt.second == 0);
	paf::string compact = CalFormatRtcDateTime(endDt, dateOnly);
	paf::string sqlTime = CalFormatCompactToSql(compact);

	paf::string clause("( start_time ");
	clause.append(kSqlOpLt);
	clause.append(" '");
	clause.append(sqlTime);
	clause.append("' )");
	return clause;
}

int ScheduleDaoSql::BuildRecurrenceSelectSql(const CalendarScheduleQuery &query,
					     const paf::string &tableName,
					     paf::string &outSql)
{
	int ret = 0;
	if (query.sortOrder == 0) {
		ret = BuildSelectColumnsSql(outSql, tableName, kRecurrenceSummaryCols, 11);
		if (ret != 0)
			return ret;
		bool hasWhere = false;
		if (query.onlyVisibleCalendars) {
			paf::string calClause("");
			ret = BuildCalendarIdInClause(query.calendarIds, calClause);
			if (calClause.size() > 0) {
				outSql.append(kSqlWhere);
				outSql.append(calClause);
				hasWhere = true;
			}
		}
		if (query.queryMode == 2) {
			paf::string uidClause("");
			ret = BuildUidInClause(query.filterSchedules, uidClause);
			if (uidClause.size() > 0) {
				outSql.append(hasWhere ? kSqlAnd : kSqlWhere);
				outSql.append(uidClause);
			}
		}
		return ret;
	}

	if (query.sortOrder == 1) {
		BuildSelectColumnsSql(outSql, tableName, kRecurrenceFullCols, 25);
		switch (query.queryMode) {
		case 0:
		case 7:
			if (query.onlyVisibleCalendars) {
				paf::string calClause("");
				ret = BuildCalendarIdInClause(query.calendarIds, calClause);
				if (calClause.size() > 0) {
					outSql.append(kSqlWhere);
					outSql.append(calClause);
				}
			}
			break;
		case 1: {
			paf::string beforeClause =
				BuildRecurrenceStartBeforeClause(query.startDateTime);
			AppendWhereOrAndClause(outSql, beforeClause);
			if (query.onlyVisibleCalendars) {
				paf::string calClause("");
				ret = BuildCalendarIdInClause(query.calendarIds, calClause);
				if (calClause.size() > 0)
					AppendWhereOrAndClause(outSql, calClause);
			}
			break;
		}
		case 2:
		case 3:
		case 4:
		case 5: {
			paf::string uidClause("");
			ret = BuildUidInClause(query.filterSchedules, uidClause);
			if (uidClause.size() > 0) {
				outSql.append(kSqlWhere);
				outSql.append(uidClause);
			}
			if (query.onlyVisibleCalendars) {
				paf::string calClause("");
				ret = BuildCalendarIdInClause(query.calendarIds, calClause);
				if (calClause.size() > 0) {
					outSql.append(uidClause.size() > 0 ? kSqlAnd : kSqlWhere);
					outSql.append(calClause);
				}
			}
			break;
		}
		case 6: {
			paf::string kwClause("");
			ret = BuildKeywordLikeClause(query.searchKeyword, kwClause);
			if (kwClause.size() > 0) {
				outSql.append(kSqlWhere);
				outSql.append(kwClause);
			}
			if (query.onlyVisibleCalendars) {
				paf::string calClause("");
				ret = BuildCalendarIdInClause(query.calendarIds, calClause);
				if (calClause.size() > 0) {
					outSql.append(kwClause.size() > 0 ? kSqlAnd : kSqlWhere);
					outSql.append(calClause);
				}
			}
			break;
		}
		default:
			break;
		}
		return ret;
	}

	if (query.sortOrder == 2) {
		BuildSelectColumnsSql(outSql, tableName, kRecurrenceFullCols, 25);
		if (query.queryMode == 2) {
			bool hasCal = false;
			if (query.onlyVisibleCalendars) {
				paf::string calClause("");
				ret = BuildCalendarIdInClause(query.calendarIds, calClause);
				if (calClause.size() > 0) {
					outSql.append(kSqlWhere);
					outSql.append(calClause);
					hasCal = true;
				}
			}
			paf::string uidClause("");
			ret = BuildUidInClause(query.filterSchedules, uidClause);
			if (uidClause.size() > 0) {
				outSql.append(hasCal ? kSqlAnd : kSqlWhere);
				outSql.append(uidClause);
			}
		}
	}
	return ret;
}

int ScheduleDaoSql::QueryRecurrenceSchedulesVec(paf::common::SharedPtr<CalendarDbHandle> db,
						CalendarScheduleVec &outSchedules,
						const CalendarScheduleQuery &query)
{
	paf::string tableName("tbl_calendar_recurrence_schedule");
	paf::string sql("");
	int ret = BuildRecurrenceSelectSql(query, tableName, sql);
	if (ret != 0)
		return ret;

	dbutil::RowidResult res;
	ret = db->Execute(sql, 0, NULL, &res, NULL, NULL);
	if (ret == 0) {
		int rowCount = (int)res.m_rowids.size();
		for (int i = 0; i < rowCount; ++i) {
			CalendarSchedule sched;
			ret = ReadScheduleRow(res, kRecurrenceFullCols, 25, i, sched);
			if (ret == 0) {
				sched.NormalizeTimeZone(122);
				outSchedules.push_back(sched);
			}
		}
	}
	return ret;
}

int ScheduleDaoSql::InsertScheduleInTx(paf::common::SharedPtr<CalendarDbHandle> db,
				       CalendarSchedule &sched)
{
	CalendarSchedule workSched(sched);
	bool isMultiDay = workSched.IsMultiDay();
	workSched.NormalizeTimeZone(-1);

	if (workSched.HasRecurrenceId()) {
		CalendarScheduleVec masters;
		CalendarScheduleQuery masterQuery;
		masterQuery.queryMode = 2;
		masterQuery.sortOrder = 1;
		int32_t mode = 2;
		masterQuery.AddFilterSchedule(mode, sched);
		QueryRecurrenceSchedulesVec(db, masters, masterQuery);
		if (masters.size() > 0)
			workSched.m_favorite = masters[0].m_favorite;
	}

	int ret = 0;
	if (workSched.HasRecurrence()) {
		ret = InsertRecurrenceScheduleRow(db, workSched);
	} else {
		ret = InsertMonthlyScheduleRow(db, workSched);
		if (ret == 0 && isMultiDay)
			ret = InsertStrideRow(db, workSched);
	}

	if (ret == 0) {
		const char *newUid = workSched.m_uid.Get();
		sched.m_uid.Set(newUid != NULL ? newUid : "");

		if (workSched.m_favorite)
			ret = InsertFavoriteSearchRow(db, workSched);

		if (!workSched.HasRecurrenceId()) {
			if (workSched.m_friends.size() > 0)
				DeleteFriendsBySchedule(db, workSched);
			InsertScheduleEventImages(db, workSched);
		}
		if (workSched.IsWithinTenDays())
			InsertNewSearchRow(db, workSched);
		InsertScheduleAlarms(db, workSched);
	}
	return ret;
}

/* Slot 5 (+0x14): 0x8108b00a */
int ScheduleDaoSql::InsertSchedule(CalendarSchedule *schedule)
{
	paf::common::SharedPtr<CalendarDbHandle> db =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);
	int ret = CalWaitForWriteAccess(db);
	if (ret != 0)
		return ret;
	ret = CalBeginWriteTxWithTimeout(db, 1, 100000000);
	if (ret != 0)
		return ret;

	ret = InsertScheduleInTx(db, *schedule);
	if (db.get() != NULL)
		db->Commit();
	return ret;
}

int ScheduleDaoSql::UpdateScheduleAlarms(paf::common::SharedPtr<CalendarDbHandle> db,
					 CalendarSchedule &sched)
{
	int ret = DeleteAlarmBySchedule(db, sched);
	if (ret == 0 || ret == (int)0x80108620u)
		ret = InsertScheduleAlarms(db, sched);
	return ret;
}

int ScheduleDaoSql::BuildUpdateScheduleSql(paf::string &sql, dbutil::Value *values,
					   paf::string *textBufs,
					   const paf::string &tableName,
					   const CalendarSchedule &sched,
					   const int32_t *setCols, int setCount,
					   const int32_t *whereCols, int whereCount)
{
	sql.append("UPDATE ");
	sql.append(tableName);
	sql.append(" SET ");
	for (int i = 0; i < setCount; ++i) {
		int colId = setCols[i];
		sql.append(kCalendarColumnSchema[colId].name);
		sql.append(" = ?");
		if (i != setCount - 1)
			sql.append(", ");
		int dbType = kCalendarColumnSchema[colId].dbType;
		if (dbType == kCalSqlTypeInteger) {
			values[i].type = SQLITE_INTEGER;
			values[i].data.integer = (SceInt64)GetScheduleIntColumn(sched, colId);
		} else if (dbType == kCalSqlTypeText) {
			textBufs[i] = FormatScheduleTextColumn(sched, colId);
			values[i].type = SQLITE_TEXT;
			values[i].size = (int)textBufs[i].size();
			values[i].data.text = textBufs[i].c_str();
		}
	}
	sql.append(" WHERE ");
	for (int i = 0; i < whereCount; ++i) {
		int colId = whereCols[i];
		int idx = setCount + i;
		sql.append(kCalendarColumnSchema[colId].name);
		sql.append(" = ? ");
		if (i != whereCount - 1)
			sql.append("AND ");
		int dbType = kCalendarColumnSchema[colId].dbType;
		if (dbType == kCalSqlTypeInteger) {
			values[idx].type = SQLITE_INTEGER;
			values[idx].data.integer = (SceInt64)GetScheduleIntColumn(sched, colId);
		} else if (dbType == kCalSqlTypeText) {
			textBufs[idx] = FormatScheduleTextColumn(sched, colId);
			values[idx].type = SQLITE_TEXT;
			values[idx].size = (int)textBufs[idx].size();
			values[idx].data.text = textBufs[idx].c_str();
		}
	}
	return 0;
}

int ScheduleDaoSql::UpdateNewSearchRow(paf::common::SharedPtr<CalendarDbHandle> db,
				       const CalendarSchedule &sched)
{
	paf::string tableName("tbl_calendar_new_search");
	paf::vector<paf::string> textBufs;
	textBufs.reserve(3);
	for (int tb = 0; tb < 3; ++tb)
		textBufs.push_back(paf::string(""));
	dbutil::Value values[3];
	paf::string sql("");
	int ret = BuildUpdateScheduleSql(sql, values, &textBufs[0], tableName, sched,
					 kNewSearchUpdateSet, 2,
					 kNewSearchUpdateWhere, 1);
	if (ret == 0) {
		ret = db->Execute(sql, 3, values, NULL, NULL, NULL);
		if (ret == 0 && db->GetChanges() == 0)
			ret = (int)0x80108620u;
	}
	return ret;
}

int ScheduleDaoSql::UpdateScheduleEventImages(paf::common::SharedPtr<CalendarDbHandle> db,
					      const CalendarSchedule &sched)
{
	int ret = DeleteEventImageBySchedule(db, sched);
	if (ret == 0)
		ret = InsertScheduleEventImages(db, sched);
	return ret;
}

int ScheduleDaoSql::UpdateFavoriteSearchRow(paf::common::SharedPtr<CalendarDbHandle> db,
					    const CalendarSchedule &sched)
{
	paf::string tableName("tbl_calendar_favorite_search");
	paf::vector<paf::string> textBufs;
	textBufs.reserve(2);
	for (int tb = 0; tb < 2; ++tb)
		textBufs.push_back(paf::string(""));
	dbutil::Value values[2];
	paf::string sql("");
	int ret = BuildUpdateScheduleSql(sql, values, &textBufs[0], tableName, sched,
					 kFavSearchUpdateSet, 1,
					 kFavSearchUpdateWhere, 1);
	if (ret == 0) {
		ret = db->Execute(sql, 2, values, NULL, NULL, NULL);
		if (ret == 0 && db->GetChanges() == 0)
			ret = (int)0x80108620u;
	}
	return ret;
}

int ScheduleDaoSql::SyncScheduleFavoriteRow(paf::common::SharedPtr<CalendarDbHandle> db,
					    const CalendarSchedule &sched)
{
	if (sched.m_favorite) {
		int ret = InsertFavoriteSearchRow(db, sched);
		if (ret == (int)0x80108620u)
			ret = UpdateFavoriteSearchRow(db, sched);
		return ret;
	}
	return DeleteFavoriteSearchBySchedule(db, sched);
}

int ScheduleDaoSql::UpdateStrideRow(paf::common::SharedPtr<CalendarDbHandle> db,
				    const CalendarSchedule &sched)
{
	if (!sched.IsMultiDay())
		return 0;

	paf::string tableName("tbl_stride_multi_days");
	paf::vector<paf::string> textBufs;
	textBufs.reserve(3);
	for (int tb = 0; tb < 3; ++tb)
		textBufs.push_back(paf::string(""));
	dbutil::Value values[3];
	paf::string sql("");
	int ret = BuildUpdateScheduleSql(sql, values, &textBufs[0], tableName, sched,
					 kStrideUpdateSet, 2,
					 kStrideUpdateWhere, 1);
	if (ret == 0) {
		ret = db->Execute(sql, 3, values, NULL, NULL, NULL);
		if (db->GetChanges() == 0)
			ret = (int)0x80108618u;
	}
	return ret;
}

int ScheduleDaoSql::SyncScheduleStrideRow(paf::common::SharedPtr<CalendarDbHandle> db,
					  const CalendarSchedule &newSched,
					  const CalendarSchedule &oldSched)
{
	bool oldIsStride = oldSched.IsMultiDay() && !oldSched.HasRecurrence();
	bool newIsStride = newSched.IsMultiDay() && !newSched.HasRecurrence();

	if (oldIsStride && newIsStride)
		return UpdateStrideRow(db, newSched);
	if (newIsStride)
		return InsertStrideRow(db, newSched);
	if (oldIsStride)
		return DeleteStrideBySchedule(db, oldSched);
	return 0;
}

int ScheduleDaoSql::MoveScheduleBetweenTables(paf::common::SharedPtr<CalendarDbHandle> db,
					      CalendarSchedule &oldSched,
					      CalendarSchedule &newSched,
					      bool toRecurrence)
{
	int ret = 0;
	if (toRecurrence) {
		ret = DeleteMonthlyScheduleRow(db, oldSched);
		if (ret == 0)
			ret = InsertRecurrenceScheduleRow(db, newSched);
	} else {
		ret = DeleteRecurrenceByScheduleUid(db, oldSched);
		if (ret == 0)
			ret = InsertMonthlyScheduleRow(db, newSched);
	}
	return ret;
}

int ScheduleDaoSql::DeleteMonthlyScheduleRowSimple(paf::common::SharedPtr<CalendarDbHandle> db,
						   const CalendarSchedule &sched)
{
	paf::rtc::DateTime startDt;
	sched.GetStartDateTime(startDt);
	paf::string tableName("");
	FormatMonthlyTableName(startDt.year, startDt.month, tableName);

	const char *uidStr = sched.m_uid.Get();
	paf::string uid(uidStr != NULL ? uidStr : "");
	paf::string recId = sched.m_recurrenceId.m_str;

	paf::string sql("");
	dbutil::Value values[2];
	int ret = BuildDeleteByUidRecIdSql(sql, values, tableName, uid, recId);
	if (ret == 0) {
		ret = db->Execute(sql, 2, values, NULL, NULL, NULL);
		if (ret != 0) {
			bool exists = false;
			CheckTableExists(db, tableName, &exists);
			if (!exists)
				ret = (int)0x80108631u;
		} else if (db->GetChanges() == 0) {
			ret = (int)0x80108618u;
		}
	}
	return ret;
}

int ScheduleDaoSql::RelocateMonthlySchedule(paf::common::SharedPtr<CalendarDbHandle> db,
					    CalendarSchedule &oldSched,
					    CalendarSchedule &newSched)
{
	int ret = DeleteMonthlyScheduleRowSimple(db, oldSched);
	if (ret == 0)
		ret = InsertMonthlyScheduleRow(db, newSched);
	return ret;
}

int ScheduleDaoSql::QueryMonthlySchedulesInTables(paf::common::SharedPtr<CalendarDbHandle> db,
						  const CalendarScheduleQuery &query,
						  CalendarScheduleVec &outSchedules,
						  const paf::vector<paf::string> &tables)
{
	int ret = 0;
	for (unsigned int t = 0; t < tables.size(); ++t) {
		paf::string sql("");
		ret = BuildMonthlySelectSql(query, tables[t], sql);
		if (ret == 0) {
			dbutil::RowidResult res;
			ret = db->Execute(sql, 0, NULL, &res, NULL, NULL);
			if (ret == 0) {
				int rowCount = (int)res.m_rowids.size();
				for (int i = 0; i < rowCount; ++i) {
					if (query.queryMode == 7 &&
					    outSchedules.size() >= (unsigned int)query.accountFilter)
						break;
					CalendarSchedule sched;
					ret = ReadScheduleRow(res, kMonthlyFullCols, 22, i, sched);
					if (ret == 0)
						outSchedules.push_back(sched);
				}
			}
		}
		if (query.queryMode == 7 &&
		    outSchedules.size() >= (unsigned int)query.accountFilter)
			break;
	}
	return ret;
}

int ScheduleDaoSql::QueryAllMonthlySchedules(paf::common::SharedPtr<CalendarDbHandle> db,
					     const CalendarScheduleQuery &query,
					     CalendarScheduleVec &outSchedules)
{
	paf::vector<paf::string> tables;
	int ret = GetAllMonthlyTableNames(db, tables);
	if (ret != 0)
		return ret;
	return QueryMonthlySchedulesInTables(db, query, outSchedules, tables);
}

int ScheduleDaoSql::SyncScheduleStrideRowSimple(paf::common::SharedPtr<CalendarDbHandle> db,
						const CalendarSchedule &sched)
{
	int ret = 0;
	if (sched.IsMultiDay()) {
		ret = UpdateStrideRow(db, sched);
		if (ret == (int)0x80108618u)
			ret = InsertStrideRow(db, sched);
	} else {
		DeleteStrideBySchedule(db, sched);
	}
	return ret;
}

int ScheduleDaoSql::UpdateMonthlyScheduleRow(paf::common::SharedPtr<CalendarDbHandle> db,
					     const CalendarSchedule &sched,
					     const CalendarScheduleUpdateParam &param)
{
	paf::rtc::DateTime startDt;
	sched.GetStartDateTime(startDt);
	paf::string tableName("");
	FormatMonthlyTableName(startDt.year, startDt.month, tableName);

	EnsureMonthlyTable(db, tableName, kMonthlyFullCols, 22);

	const int32_t *setCols = kMonthlyUpdateFullCols;
	int setCount = 18;
	if ((param.flags & 2) != 0) {
		if ((param.flags & 4) != 0) {
			setCols = kMonthlyUpdateMinCols;
			setCount = 13;
		} else {
			setCols = kMonthlyUpdateSyncCols;
			setCount = 17;
		}
	}

	int totalParams = setCount + 2;
	paf::vector<paf::string> textBufs;
	textBufs.reserve(20);
	for (int tb = 0; tb < 20; ++tb)
		textBufs.push_back(paf::string(""));
	dbutil::Value values[20];
	paf::string sql("");
	BuildUpdateScheduleSql(sql, values, &textBufs[0], tableName, sched,
			       setCols, setCount, kScheduleUpdateWhereCols, 2);

	int ret = db->Execute(sql, totalParams, values, NULL, NULL, NULL);
	if (ret == 0 && db->GetChanges() == 0)
		ret = (int)0x80108618u;
	return ret;
}

int ScheduleDaoSql::QueryMonthlySchedulesToMap(paf::common::SharedPtr<CalendarDbHandle> db,
					       const CalendarScheduleQuery &query,
					       CalendarScheduleMap &outMap)
{
	paf::vector<paf::string> tables;
	if (GetAllMonthlyTableNames(db, tables) != 0)
		return 1;

	for (unsigned int t = 0; t < tables.size(); ++t) {
		paf::string sql("");
		if (BuildMonthlySelectSql(query, tables[t], sql) != 0)
			return 0;

		dbutil::RowidResult res;
		if (db->Execute(sql, 0, NULL, &res, NULL, NULL) != 0)
			return 0;

		int rowCount = (int)res.m_rowids.size();
		for (int i = 0; i < rowCount; ++i) {
			CalendarSchedule sched;
			if (ReadScheduleRow(res, kMonthlyFullCols, 22, i, sched) == 0) {
				paf::rtc::DateTime startDt;
				sched.GetStartDateTime(startDt);
				CalendarSchedulePtr ptr =
					ScheduleRowMapper::Instance()->CloneSchedulePtr(sched);
				ptr->NormalizeTimeZone(122);
				outMap.AddSchedule(ptr);
			}
		}
	}
	return 1;
}

int ScheduleDaoSql::UpdateRecurrenceScheduleRow(paf::common::SharedPtr<CalendarDbHandle> db,
						const CalendarSchedule &sched,
						const CalendarScheduleUpdateParam &param)
{
	paf::string tableName("tbl_calendar_recurrence_schedule");

	const int32_t *setCols = kRecurrenceUpdateFullCols;
	int setCount = 21;
	if ((param.flags & 2) != 0) {
		if ((param.flags & 4) != 0) {
			setCols = kRecurrenceUpdateMinCols;
			setCount = 16;
		} else {
			setCols = kRecurrenceUpdateSyncCols;
			setCount = 20;
		}
	}

	int totalParams = setCount + 2;
	paf::vector<paf::string> textBufs;
	textBufs.reserve(23);
	for (int tb = 0; tb < 23; ++tb)
		textBufs.push_back(paf::string(""));
	dbutil::Value values[23];
	paf::string sql("");
	BuildUpdateScheduleSql(sql, values, &textBufs[0], tableName, sched,
			       setCols, setCount, kScheduleUpdateWhereCols, 2);

	int ret = db->Execute(sql, totalParams, values, NULL, NULL, NULL);
	if (db->GetChanges() == 0)
		ret = (int)0x80108618u;
	return ret;
}

int ScheduleDaoSql::DeleteExceptionsForRecurrence(paf::common::SharedPtr<CalendarDbHandle> db,
						  const CalendarSchedule &sched)
{
	CalendarScheduleMap exMap;
	CalendarScheduleQuery exQuery;
	exQuery.queryMode = 2;
	exQuery.sortOrder = 1;
	exQuery.filterSchedules.push_back(sched);

	QueryMonthlySchedulesToMap(db, exQuery, exMap);
	unsigned int total = exMap.GetTotalCount();
	for (unsigned int i = 0; i < total; ++i) {
		CalendarSchedulePtr ptr = exMap.GetAt(i);
		CalendarSchedule exSched(*ptr.get());
		exSched.NormalizeTimeZone(-1);
		DeleteMonthlyScheduleRow(db, exSched);
	}
	return 0;
}

bool ScheduleDaoSql::HasRecurrenceStartOrEndChanged(paf::common::SharedPtr<CalendarDbHandle> db,
						    const CalendarSchedule &sched)
{
	CalendarScheduleVec existing;
	CalendarScheduleQuery q;
	q.queryMode = 2;
	q.sortOrder = 1;
	q.filterSchedules.push_back(sched);

	QueryRecurrenceSchedulesVec(db, existing, q);
	if (existing.size() == 0)
		return false;

	CalendarSchedule prev(existing[0]);
	prev.NormalizeTimeZone(-1);
	if (sce_paf_strcmp(sched.m_dtStart.m_str.c_str(), prev.m_dtStart.m_str.c_str()) != 0 ||
	    sce_paf_strcmp(sched.m_dtEnd.m_str.c_str(), prev.m_dtEnd.m_str.c_str()) != 0)
		return true;
	return false;
}

int ScheduleDaoSql::UpdateScheduleInTx(paf::common::SharedPtr<CalendarDbHandle> db,
				       CalendarSchedule &sched,
				       const CalendarScheduleUpdateParam &param)
{
	CalendarSchedule workSched(sched);
	workSched.NormalizeTimeZone(-1);

	int ret = 0;
	if (workSched.HasRecurrence()) {
		if ((param.flags & 2) == 0) {
			if (HasRecurrenceStartOrEndChanged(db, workSched)) {
				DeleteExceptionsForRecurrence(db, workSched);
				CalendarStringList emptyList;
				emptyList.Clear();
				workSched.m_exdates.m_list = emptyList.m_list;
			}
		}

		ret = UpdateRecurrenceScheduleRow(db, workSched, param);
		if (ret == 0) {
			CalendarScheduleMap exMap;
			CalendarScheduleQuery exQuery;
			exQuery.queryMode = 2;
			exQuery.sortOrder = 1;
			int32_t mode = 2;
			exQuery.AddFilterSchedule(mode, workSched);
			QueryMonthlySchedulesToMap(db, exQuery, exMap);

			unsigned int total = exMap.GetTotalCount();
			if ((param.flags & 2) != 0) {
				for (unsigned int i = 0; i < total; ++i) {
					CalendarSchedulePtr ptr = exMap.GetAt(i);
					CalendarSchedule exSched(*ptr.get());
					exSched.NormalizeTimeZone(-1);
					DeleteMonthlyScheduleRow(db, exSched);
				}
			} else {
				for (unsigned int i = 0; i < total; ++i) {
					CalendarSchedulePtr ptr = exMap.GetAt(i);
					CalendarSchedule exSched(*ptr.get());
					exSched.m_favorite = workSched.m_favorite;
					CalendarScheduleUpdateParam subParam(1);
					ret = UpdateScheduleInTx(db, exSched, subParam);
				}
			}
		} else if (ret == (int)0x80108618u) {
			CalendarScheduleVec existing;
			CalendarScheduleQuery findQuery;
			findQuery.queryMode = 3;
			findQuery.sortOrder = 1;
			int32_t mode = 3;
			findQuery.AddFilterSchedule(mode, workSched);

			if (QueryAllMonthlySchedules(db, findQuery, existing) == 0 &&
			    existing.size() > 0) {
				CalendarSchedule oldSched(existing[0]);
				oldSched.NormalizeTimeZone(123);
				workSched.m_favorite = oldSched.m_favorite;
				ret = MoveScheduleBetweenTables(db, oldSched, workSched, true);
				if (ret == 0 && oldSched.IsMultiDay())
					ret = DeleteStrideBySchedule(db, oldSched);
			}
		}
	} else {
		ret = UpdateMonthlyScheduleRow(db, workSched, param);
		if (ret == 0) {
			ret = SyncScheduleStrideRowSimple(db, workSched);
		} else if (ret == (int)0x80108618u) {
			CalendarScheduleVec existing;
			CalendarScheduleQuery findQuery;
			findQuery.queryMode = 3;
			findQuery.sortOrder = 1;
			int32_t mode = 3;
			findQuery.AddFilterSchedule(mode, workSched);

			if (QueryAllMonthlySchedules(db, findQuery, existing) == 0 &&
			    existing.size() > 0) {
				CalendarSchedule oldSched(existing[0]);
				oldSched.NormalizeTimeZone(123);
				workSched.m_favorite = oldSched.m_favorite;
				ret = RelocateMonthlySchedule(db, oldSched, workSched);
				if (ret == 0)
					ret = SyncScheduleStrideRow(db, workSched, oldSched);
			} else if (QueryRecurrenceSchedulesVec(db, existing, findQuery) == 0 &&
				   existing.size() > 0) {
				CalendarSchedule oldSched(existing[0]);
				oldSched.NormalizeTimeZone(123);
				workSched.m_favorite = oldSched.m_favorite;
				ret = MoveScheduleBetweenTables(db, oldSched, workSched, false);
				if (ret == 0)
					ret = SyncScheduleStrideRow(db, workSched, oldSched);
			}
		}
	}

	if (ret == 0) {
		const char *newUid = workSched.m_uid.Get();
		sched.m_uid.Set(newUid != NULL ? newUid : "");

		if (!workSched.HasRecurrenceId()) {
			if ((param.flags & 2) == 0)
				SyncScheduleFavoriteRow(db, workSched);
			DeleteFriendsBySchedule(db, workSched);
			UpdateScheduleEventImages(db, workSched);
		}
		if (workSched.IsWithinTenDays()) {
			if (UpdateNewSearchRow(db, workSched) == (int)0x80108620u)
				InsertNewSearchRow(db, workSched);
		}
		UpdateScheduleAlarms(db, workSched);
	}
	return ret;
}

/* Slot 6 (+0x18): 0x8108fc40 */
int ScheduleDaoSql::UpdateSchedule(CalendarSchedule *schedule, void *param)
{
	paf::common::SharedPtr<CalendarDbHandle> db =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);
	int ret = CalWaitForWriteAccess(db);
	if (ret != 0)
		return ret;
	ret = CalBeginWriteTxWithTimeout(db, 1, 100000000);
	if (ret != 0)
		return ret;

	const CalendarScheduleUpdateParam *updateParam =
		static_cast<const CalendarScheduleUpdateParam *>(param);
	CalendarScheduleUpdateParam defaultParam(1);
	ret = UpdateScheduleInTx(db, *schedule,
				 updateParam != NULL ? *updateParam : defaultParam);
	if (db.get() != NULL)
		db->Commit();
	return ret;
}

/* Slot 7 (+0x1C): 0x81090024 */
int ScheduleDaoSql::DeleteSchedule(CalendarSchedule schedule)
{
	schedule.NormalizeTimeZone(-1);
	paf::common::SharedPtr<CalendarDbHandle> db =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);
	int ret = CalWaitForWriteAccess(db);
	if (ret != 0)
		return ret;
	ret = CalBeginWriteTxWithTimeout(db, 1, 100000000);
	if (ret != 0)
		return ret;

	if (schedule.HasRecurrence()) {
		ret = DeleteRecurrenceByScheduleUid(db, schedule);
		if (ret == 0)
			DeleteExceptionsByMasterUid(db, schedule);
	} else {
		ret = DeleteMonthlyScheduleRow(db, schedule);
	}

	if (ret == 0) {
		if (!schedule.HasRecurrenceId()) {
			DeleteFavoriteSearchBySchedule(db, schedule);
			DeleteFriendsBySchedule(db, schedule);
			DeleteEventImageBySchedule(db, schedule);
		}
		DeleteNewSearchBySchedule(db, schedule);
		DeleteAlarmBySchedule(db, schedule);
		DeleteStrideBySchedule(db, schedule);
	}

	if (db.get() != NULL)
		db->Commit();
	return ret;
}

int ScheduleDaoSql::DeleteRecurrenceByCalendarId(paf::common::SharedPtr<CalendarDbHandle> db,
						 uint16_t calendarId)
{
	paf::string tableName("tbl_calendar_recurrence_schedule");
	paf::string sql("DELETE FROM ");
	sql.append(tableName);
	sql.append(kSqlWhere);
	sql.append("calendar_id = ?");

	dbutil::Value val;
	val.type = SQLITE_INTEGER;
	val.data.integer = (SceInt64)calendarId;

	int ret = db->Execute(sql, 1, &val, NULL, NULL, NULL);
	if (ret == 0 && db->GetChanges() == 0)
		ret = (int)0x80108618u;
	return ret;
}

int ScheduleDaoSql::DeleteMonthlyByCalendarId(paf::common::SharedPtr<CalendarDbHandle> db,
					      uint16_t calendarId)
{
	paf::vector<paf::string> tables;
	int ret = GetAllMonthlyTableNames(db, tables);
	if (ret != 0)
		return ret;

	for (unsigned int i = 0; i < tables.size(); ++i) {
		paf::string sql("DELETE FROM ");
		sql.append(tables[i]);
		sql.append(kSqlWhere);
		sql.append("calendar_id = ?");

		dbutil::Value val;
		val.type = SQLITE_INTEGER;
		val.data.integer = (SceInt64)calendarId;
		ret = db->Execute(sql, 1, &val, NULL, NULL, NULL);
	}
	return ret;
}

int ScheduleDaoSql::QueryRecurrenceByCalendarId(paf::common::SharedPtr<CalendarDbHandle> db,
						uint16_t calendarId,
						CalendarScheduleVec &outSchedules)
{
	paf::string sql("");
	paf::string tableName("tbl_calendar_recurrence_schedule");
	BuildSelectColumnsSql(sql, tableName, kScheduleIdCols, 3);

	paf::string whereSql(kSqlWhere);
	paf::vector<CalendarSqlCondition> conds;
	conds.push_back(CalendarSqlCondition(paf::string("calendar_id"), kSqlOpEq,
					     CalFormatInt64((int64_t)calendarId)));
	if (CalSqlJoinOr(conds, whereSql) == 0)
		sql.append(whereSql);

	dbutil::RowidResult res;
	int ret = db->Execute(sql, 0, NULL, &res, NULL, NULL);
	if (ret == 0) {
		int rowCount = (int)res.m_rowids.size();
		for (int i = 0; i < rowCount; ++i) {
			CalendarSchedule sched;
			if (ReadScheduleRow(res, kScheduleIdCols, 3, i, sched) == 0)
				outSchedules.push_back(sched);
		}
	}
	return ret;
}

int ScheduleDaoSql::QueryMonthlyByCalendarId(paf::common::SharedPtr<CalendarDbHandle> db,
					     uint16_t calendarId,
					     CalendarScheduleVec &outSchedules)
{
	paf::vector<paf::string> tables;
	int ret = GetAllMonthlyTableNames(db, tables);
	if (ret != 0)
		return ret;

	for (unsigned int t = 0; t < tables.size(); ++t) {
		paf::string sql("");
		BuildSelectColumnsSql(sql, tables[t], kScheduleIdCols, 3);

		paf::string whereSql(kSqlWhere);
		paf::vector<CalendarSqlCondition> conds;
		conds.push_back(CalendarSqlCondition(paf::string("calendar_id"), kSqlOpEq,
						     CalFormatInt64((int64_t)calendarId)));
		if (CalSqlJoinOr(conds, whereSql) == 0)
			sql.append(whereSql);

		dbutil::RowidResult res;
		ret = db->Execute(sql, 0, NULL, &res, NULL, NULL);
		if (ret == 0) {
			int rowCount = (int)res.m_rowids.size();
			for (int i = 0; i < rowCount; ++i) {
				CalendarSchedule sched;
				if (ReadScheduleRow(res, kScheduleIdCols, 3, i, sched) == 0)
					outSchedules.push_back(sched);
			}
		}
	}
	return ret;
}

/* Slot 8 (+0x20): 0x8109175a */
int ScheduleDaoSql::DeleteByCalendarId(uint16_t calendarId)
{
	CalendarScheduleVec schedules;
	paf::common::SharedPtr<CalendarDbHandle> db =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);
	int ret = CalWaitForWriteAccess(db);
	if (ret != 0)
		return ret;
	ret = CalBeginWriteTxWithTimeout(db, 1, 100000000);
	if (ret != 0)
		return ret;

	ret = QueryMonthlyByCalendarId(db, calendarId, schedules);
	if (ret == 0) {
		ret = QueryRecurrenceByCalendarId(db, calendarId, schedules);
		if (ret == 0 && schedules.size() > 0) {
			ret = DeleteMonthlyByCalendarId(db, calendarId);
			if (ret == 0) {
				for (unsigned int i = 0; i < schedules.size(); ++i) {
					if (!schedules[i].HasRecurrenceId()) {
						DeleteFavoriteSearchBySchedule(db, schedules[i]);
						DeleteFriendsBySchedule(db, schedules[i]);
						DeleteEventImageBySchedule(db, schedules[i]);
					}
					DeleteNewSearchBySchedule(db, schedules[i]);
					DeleteAlarmBySchedule(db, schedules[i]);
					DeleteStrideBySchedule(db, schedules[i]);
				}
			}
		}
	}

	DeleteRecurrenceByCalendarId(db, calendarId);
	if (db.get() != NULL)
		db->Commit();
	return ret;
}

int ScheduleDaoSql::DeleteRecurrenceByUidStr(paf::common::SharedPtr<CalendarDbHandle> db,
					     const paf::string &uid)
{
	paf::string tableName("tbl_calendar_recurrence_schedule");
	paf::string sql("DELETE FROM ");
	sql.append(tableName);
	sql.append(kSqlWhere);
	sql.append("uid = ?");

	dbutil::Value val;
	val.type = SQLITE_TEXT;
	val.size = (int)uid.size();
	val.data.text = uid.c_str();

	int ret = db->Execute(sql, 1, &val, NULL, NULL, NULL);
	if (ret == 0 && db->GetChanges() == 0)
		ret = (int)0x80108620u;
	return ret;
}

/* Slot 9 (+0x24): 0x810922d6 */
int ScheduleDaoSql::DeleteByUidList(uint16_t calendarId, void *uidList, void *param)
{
	const paf::string *uidPtr = static_cast<const paf::string *>(uidList);
	const paf::string *recIdPtr = static_cast<const paf::string *>(param);
	paf::string uid(uidPtr != NULL ? *uidPtr : paf::string(""));
	paf::string recId(recIdPtr != NULL ? *recIdPtr : paf::string(""));

	paf::common::SharedPtr<CalendarDbHandle> db =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);
	int ret = CalWaitForWriteAccess(db);
	if (ret != 0)
		return ret;
	ret = CalBeginWriteTxWithTimeout(db, 1, 100000000);
	if (ret != 0)
		return ret;

	if (recId.size() != 0) {
		paf::vector<paf::string> tables;
		ret = GetAllMonthlyTableNames(db, tables);
		if (ret != 0)
			return ret;
		for (unsigned int i = 0; i < tables.size(); ++i) {
			paf::string sql("");
			dbutil::Value values[2];
			if (BuildDeleteByUidRecIdSql(sql, values, tables[i], uid, recId) == 0)
				db->Execute(sql, 2, values, NULL, NULL, NULL);
		}
	} else {
		ret = DeleteRecurrenceByUidStr(db, uid);
		if (ret == 0) {
			CalendarSchedule sched;
			sched.m_calendarId = calendarId;
			sched.m_uid.Set(uid.c_str());
			DeleteExceptionsByMasterUid(db, sched);
		} else if (ret == (int)0x80108620u) {
			paf::vector<paf::string> tables;
			ret = GetAllMonthlyTableNames(db, tables);
			if (ret != 0)
				return ret;
			for (unsigned int i = 0; i < tables.size(); ++i) {
				paf::string sql("");
				dbutil::Value values[2];
				if (BuildDeleteByUidRecIdSql(sql, values, tables[i],
							     uid, recId) == 0)
					db->Execute(sql, 2, values, NULL, NULL, NULL);
			}
		}
	}

	if (db.get() != NULL)
		db->Commit();
	return ret;
}

bool ScheduleDaoSql::ClearTableNameCache()
{
	m_mutex.Lock();
	m_tableNameCache.clear();
	m_mutex.Unlock();
	return true;
}

int ScheduleDaoSql::ReadEventImageRecord(dbutil::RefPtr<dbutil::Record> &rec,
					 const int32_t *colIds, unsigned int colCount,
					 CalendarEventImage &outImg)
{
	int ret = 0;
	for (unsigned int i = 0; i < colCount; ++i) {
		paf::string colName(kCalendarColumnSchema[colIds[i]].name);
		dbutil::Value val;
		ret = rec->GetValue(colName, &val);
		if (ret != 0)
			break;
		if (colIds[i] == 51) {
			outImg.imageId = val.data.integer;
		} else if (colIds[i] == 54) {
			const char *urlStr = CalValidateStrLen(val.data.text, 0x400);
			outImg.url = paf::string(urlStr != NULL ? urlStr : "");
		}
		ret = 0;
	}
	return ret;
}


/* ============================================================================
 * Part 3: Secondary loaders, query engine, recurrence expansion, search index,
 * and Slot 10 PrepareQuery (0x81092efe..0x810a2532)
 * ============================================================================ */

int ScheduleDaoSql::ReadEventImageRow(dbutil::RowidResult &result,
				      const int32_t *colIds, unsigned int colCount,
				      int rowIndex, CalendarEventImage &outImg)
{
	paf::string cols("");
	for (unsigned int i = 0; i < colCount; ++i) {
		cols += kCalendarColumnSchema[colIds[i]].name;
		if (i != colCount - 1)
			cols.append(", ");
	}
	SceInt64 rowid = result.GetRowid(rowIndex);
	dbutil::RefPtr<dbutil::Record> rec;
	int ret = result.OpenRecord(rowid, cols, &rec);
	if (ret == 0)
		ret = ReadEventImageRecord(rec, colIds, colCount, outImg);
	return ret;
}

int ScheduleDaoSql::QueryEventImagesByUid(const paf::string &tableName,
					  const paf::string &uid,
					  paf::vector<CalendarEventImage> &outImages)
{
	paf::string sql("");
	int ret = BuildSelectColumnsSql(sql, tableName, kEventImageAllCols, 5);
	if (ret == 0) {
		paf::vector<paf::string> uids;
		uids.push_back(uid);
		sql.append(kSqlWhere);
		AppendOrConditionList(kSqlColUid, kSqlOpEq, uids, sql);
	}
	if (sql.size() == 0)
		return ret;

	paf::common::SharedPtr<CalendarDbHandle> db =
		CalendarDbConnectionPool::Instance()->AcquireHandle(0);
	dbutil::RowidResult res;
	ret = db->Execute(sql, 0, NULL, &res, NULL, NULL);
	if (ret == 0) {
		int rowCount = (int)res.m_rowids.size();
		for (int i = 0; i < rowCount; ++i) {
			CalendarEventImage img;
			img.imageId = 0;
			img.index = 0;
			if (ReadEventImageRow(res, kEventImageAllCols, 5, i, img) == 0)
				outImages.push_back(img);
		}
	}
	return ret;
}

int ScheduleDaoSql::PopulateScheduleEventImages(CalendarScheduleMap &schedMap,
						const CalendarScheduleQuery &query)
{
	paf::string tableName("tbl_event_image");
	if (query.sortOrder == 1) {
		unsigned int total = schedMap.GetTotalCount();
		for (unsigned int i = 0; i < total; ++i) {
			paf::vector<CalendarEventImage> images;
			CalendarSchedulePtr ptr = schedMap.GetAt(i);
			const char *uidStr = ptr->m_uid.Get();
			paf::string uid(uidStr != NULL ? uidStr : "");
			if (QueryEventImagesByUid(tableName, uid, images) == 0 &&
			    images.size() > 0) {
				for (unsigned int j = 0; j < images.size(); ++j) {
					CalendarSchedulePtr dst = schedMap.GetAt(i);
					dst->m_images.push_back(images[j]);
				}
			}
		}
	}
	return 0;
}

int ScheduleDaoSql::PopulateScheduleFriends(CalendarScheduleMap &schedMap,
					    const CalendarScheduleQuery &query)
{
	int ret = 0;
	paf::common::SharedPtr<CalendarDbHandle> db =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);
	if (query.sortOrder == 1) {
		unsigned int total = schedMap.GetTotalCount();
		for (unsigned int i = 0; i < total; ++i) {
			CalendarScheduleQuery friendQuery;
			friendQuery.sortOrder = 1;
			paf::vector<CalendarFriendLink> friendLinks;
			CalendarSchedulePtr ptr = schedMap.GetAt(i);
			ret = QueryFriendLinksBySchedule(db, *ptr.get(), friendQuery, friendLinks);
			if (ret == 0 && friendLinks.size() > 0) {
				paf::vector<int64_t> friendIds;
				for (unsigned int k = 0; k < friendLinks.size(); ++k)
					friendIds.push_back(friendLinks[k].friendId);
				paf::vector<CalendarFriend> friends;
				ret = QueryFriendsByIds(db, friendIds, friendQuery, friends);
				if (ret == 0) {
					for (unsigned int j = 0; j < friends.size(); ++j) {
						CalendarSchedulePtr dst = schedMap.GetAt(i);
						dst->m_friends.push_back(friends[j]);
					}
				}
			}
		}
	}
	return ret;
}

int ScheduleDaoSql::ReadAlarmColumnValue(const dbutil::Value &val, int colId,
					 CalendarAlarm &outAlarm)
{
	switch (colId) {
	case 30: {
		const char *s = CalValidateStrLen(val.data.text, 0xC00);
		outAlarm.m_summary = paf::string(s != NULL ? s : "");
		break;
	}
	case 31: {
		const char *s = CalValidateStrLen(val.data.text, 0x6006);
		outAlarm.m_description = paf::string(s != NULL ? s : "");
		break;
	}
	case 32: {
		const char *s = CalValidateStrLen(val.data.text, 0x400);
		outAlarm.m_attendee = paf::string(s != NULL ? s : "");
		break;
	}
	case 33: {
		const char *s = CalValidateStrLen(val.data.text, 0x40);
		paf::string durStr(s != NULL ? s : "");
		struct icaldurationtype dur = icaldurationtype_from_string(durStr.c_str());
		sce_paf_memset(&outAlarm.m_trigger.time, 0, sizeof(outAlarm.m_trigger.time));
		outAlarm.m_trigger.duration = dur;
		break;
	}
	case 34:
		outAlarm.m_action = (int32_t)val.data.integer;
		break;
	default:
		break;
	}
	return 0;
}

int ScheduleDaoSql::ReadAlarmRecord(dbutil::RefPtr<dbutil::Record> &rec,
				    const int32_t *colIds, unsigned int colCount,
				    CalendarAlarm &outAlarm)
{
	int ret = 0;
	for (unsigned int i = 0; i < colCount; ++i) {
		paf::string colName(kCalendarColumnSchema[colIds[i]].name);
		dbutil::Value val;
		ret = rec->GetValue(colName, &val);
		if (ret != 0)
			break;
		ret = ReadAlarmColumnValue(val, colIds[i], outAlarm);
		if (ret != 0)
			break;
	}
	return ret;
}

int ScheduleDaoSql::ReadAlarmRow(dbutil::RowidResult &result,
				 const int32_t *colIds, unsigned int colCount,
				 int rowIndex, CalendarAlarm &outAlarm)
{
	paf::string cols("");
	for (unsigned int i = 0; i < colCount; ++i) {
		cols += kCalendarColumnSchema[colIds[i]].name;
		if (i != colCount - 1)
			cols.append(", ");
	}
	SceInt64 rowid = result.GetRowid(rowIndex);
	dbutil::RefPtr<dbutil::Record> rec;
	int ret = result.OpenRecord(rowid, cols, &rec);
	if (ret == 0)
		ReadAlarmRecord(rec, colIds, colCount, outAlarm);
	return ret;
}

int ScheduleDaoSql::QueryAlarmsBySchedule(paf::common::SharedPtr<CalendarDbHandle> db,
					  const paf::string &tableName,
					  const paf::string &uid,
					  const paf::string &recurrenceId,
					  paf::vector<CalendarAlarm> &outAlarms)
{
	paf::string sql("");
	BuildSelectColumnsSql(sql, tableName, kAlarmAllCols, 8);

	paf::string whereSql(kSqlWhere);
	paf::vector<CalendarSqlCondition> conds;
	conds.push_back(CalendarSqlCondition(paf::string("uid"), kSqlOpEq, uid));
	conds.push_back(CalendarSqlCondition(paf::string("recurrence_id"),
					     kSqlOpEq, recurrenceId));
	if (CalSqlJoinAnd(conds, whereSql) == 0)
		sql.append(whereSql);

	dbutil::RowidResult res;
	int ret = db->Execute(sql, 0, NULL, &res, NULL, NULL);
	if (ret == 0) {
		int rowCount = (int)res.m_rowids.size();
		for (int i = 0; i < rowCount; ++i) {
			CalendarAlarm alarm;
			ret = ReadAlarmRow(res, kAlarmAllCols, 8, i, alarm);
			if (ret == 0)
				outAlarms.push_back(alarm);
		}
	}
	return ret;
}

int ScheduleDaoSql::PopulateScheduleAlarmsInDb(paf::common::SharedPtr<CalendarDbHandle> db,
					       CalendarScheduleMap &schedMap,
					       const CalendarScheduleQuery &query)
{
	int ret = 0;
	paf::string tableName("tbl_calendar_alarm_trigger");
	if (query.sortOrder == 1) {
		unsigned int total = schedMap.GetTotalCount();
		for (unsigned int i = 0; i < total; ++i) {
			paf::vector<CalendarAlarm> alarms;
			CalendarSchedulePtr uidPtr = schedMap.GetAt(i);
			const char *uidStr = uidPtr->m_uid.Get();
			paf::string uid(uidStr != NULL ? uidStr : "");
			CalendarSchedulePtr recPtr = schedMap.GetAt(i);
			paf::string recId = recPtr->m_recurrenceId.m_str;

			ret = QueryAlarmsBySchedule(db, tableName, uid, recId, alarms);
			if (ret != 0)
				break;
			for (unsigned int j = 0; j < alarms.size(); ++j) {
				CalendarSchedulePtr dst = schedMap.GetAt(i);
				dst->m_alarms.Add(alarms[j]);
			}
		}
	}
	return ret;
}

int ScheduleDaoSql::PopulateScheduleAlarms(CalendarScheduleMap &schedMap,
					   const CalendarScheduleQuery &query)
{
	paf::common::SharedPtr<CalendarDbHandle> db =
		CalendarDbConnectionPool::Instance()->AcquireHandle(0);
	return PopulateScheduleAlarmsInDb(db, schedMap, query);
}

bool ScheduleDaoSql::MatchesSubQueryStage(const CalendarScheduleQuery &query,
					  paf::common::SharedPtr<CalendarSchedule> sched)
{
	if (sched.get() == NULL)
		return false;

	switch (query.subQueryStage) {
	case 1:
		return sched->m_allDay || sched->m_hourSpan >= 24;
	case 2: {
		uint16_t startDay = (m_queryStart.day == 0) ? 1 : m_queryStart.day;
		paf::datetime::DateTime rangeStart(m_queryStart.year, m_queryStart.month,
						   startDay, 0, 0, 0, 0);
		paf::datetime::DateTime rangeEnd(m_queryEnd.year, m_queryEnd.month,
						 m_queryEnd.day, 0, 0, 0, 0);
		paf::rtc::DateTime evStartRtc;
		sched->GetStartDateTime(evStartRtc);
		paf::datetime::DateTime evStart(evStartRtc.year, evStartRtc.month,
						evStartRtc.day, 0, 0, 0, 0);
		return (CalDateTimeEqual(rangeStart, evStart) || rangeStart < evStart) &&
		       evStart < rangeEnd;
	}
	case 3: {
		if (sched->m_allDay)
			return false;
		paf::datetime::DateTime rangeStart(m_queryStart.year, m_queryStart.month,
						   m_queryStart.day, m_queryStart.hour,
						   0, 0, 0);
		paf::datetime::DateTime rangeEnd(m_queryEnd.year, m_queryEnd.month,
						 m_queryEnd.day, m_queryEnd.hour,
						 0, 0, 0);
		paf::rtc::DateTime evStartRtc;
		paf::rtc::DateTime evEndRtc;
		sched->GetStartDateTime(evStartRtc);
		sched->GetEndDateTime(evEndRtc);
		paf::datetime::DateTime evStart(evStartRtc.year, evStartRtc.month,
						evStartRtc.day, evStartRtc.hour,
						evStartRtc.minute, 0, 0);
		paf::datetime::DateTime evEnd(evEndRtc.year, evEndRtc.month,
					      evEndRtc.day, evEndRtc.hour,
					      evEndRtc.minute, 0, 0);
		return ((CalDateTimeEqual(rangeStart, evStart) || rangeStart < evStart) &&
			evStart < rangeEnd) ||
		       (rangeStart < evEnd &&
			(CalDateTimeEqual(rangeEnd, evEnd) || evEnd < rangeEnd)) ||
		       (evStart < rangeStart && rangeEnd < evEnd);
	}
	case 4:
		return !sched->m_allDay && sched->m_hourSpan < 24;
	default:
		return false;
	}
}

int ScheduleDaoSql::AppendOrderByAscClause(const char *colName, paf::string &outSql)
{
	outSql.append(" ORDER BY ");
	outSql.append(colName);
	outSql.append(" ASC");
	return 0;
}

paf::string ScheduleDaoSql::BuildCalendarIdInSql(const CalendarScheduleQuery &query)
{
	paf::string out("( calendar_id IN (");
	for (unsigned int i = 0; i < query.calendarIds.size(); ++i) {
		if (i > 0)
			out.append(", ");
		out.append("'");
		out.append(CalFormatInt64((int64_t)query.calendarIds[i]));
		out.append("'");
	}
	out.append(")) ");
	return out;
}

bool ScheduleDaoSql::ReplaceTemplateTokens(
	paf::string &text,
	const paf::vector<paf::pair<paf::string, paf::string> > &repls)
{
	bool replaced = false;
	for (unsigned int i = 0; i < repls.size(); ++i) {
		const paf::string &needle = repls[i].first;
		const paf::string &value = repls[i].second;
		size_t pos = text.find(needle);
		while (pos != paf::string::npos) {
			paf::string head = text.substr(0, pos);
			head.append(value);
			paf::string tail = text.substr(pos + needle.size(),
						       text.size() - (pos + needle.size()));
			head.append(tail);
			text = head;
			replaced = true;
			pos = text.find(needle);
		}
	}
	return replaced;
}

paf::string ScheduleDaoSql::BuildDateRangeOverlapClause(const paf::rtc::DateTime &startDt,
							const paf::rtc::DateTime &endDt,
							bool isAllDay)
{
	paf::string minCompact = CalFormatRtcDateTime(startDt, isAllDay);
	paf::string minSql = CalFormatCompactToSql(minCompact);
	paf::string maxCompact = CalFormatRtcDateTime(endDt, isAllDay);
	paf::string maxSql = CalFormatCompactToSql(maxCompact);

	paf::string clause("");
	clause.append("(");
	clause.append("('%DATE_MIN%' <= %DATE_START% AND %DATE_START% < '%DATE_MAX%') OR ");
	clause.append("('%DATE_MIN%' < %DATE_END% AND %DATE_END% <= '%DATE_MAX%') OR ");
	clause.append("(%DATE_START% < '%DATE_MIN%' AND '%DATE_MAX%' < %DATE_END%)");
	clause.append(") ");

	paf::vector<paf::pair<paf::string, paf::string> > repls;
	repls.push_back(paf::pair<paf::string, paf::string>(paf::string("%DATE_MIN%"), minSql));
	repls.push_back(paf::pair<paf::string, paf::string>(paf::string("%DATE_MAX%"), maxSql));
	repls.push_back(paf::pair<paf::string, paf::string>(paf::string("%DATE_START%"),
							    paf::string("start_time")));
	repls.push_back(paf::pair<paf::string, paf::string>(paf::string("%DATE_END%"),
							    paf::string("end_time")));
	ReplaceTemplateTokens(clause, repls);
	return clause;
}

paf::string ScheduleDaoSql::FindCachedMonthlyTable(paf::common::SharedPtr<CalendarDbHandle> db,
						   const paf::datetime::DateTime &monthDt)
{
	m_mutex.Lock();
	if (m_tableNameCache.size() == 0) {
		if (GetAllMonthlyTableNames(db, m_tableNameCache, false) != 0) {
			m_mutex.Unlock();
			return paf::string("");
		}
	}

	for (unsigned int i = 0; i < m_tableNameCache.size(); ++i) {
		const paf::string &name = m_tableNameCache[i];
		size_t pos = name.rfind('_');
		if (pos == paf::string::npos)
			break;
		paf::string yearStr = name.substr(pos + 1, 4);
		int y = sce_paf_atoi(yearStr.c_str());
		paf::string monthStr = name.substr(pos + 5, 2);
		int m = sce_paf_atoi(monthStr.c_str());
		if (y == (int)monthDt.m_year && m == (int)monthDt.m_month) {
			paf::string found(name);
			m_mutex.Unlock();
			return found;
		}
	}

	m_mutex.Unlock();
	return paf::string("");
}

int ScheduleDaoSql::QueryMonthlyRangeLimited(paf::common::SharedPtr<CalendarDbHandle> db,
					     const paf::rtc::DateTime &startDt,
					     const paf::rtc::DateTime &endDt,
					     const CalendarScheduleQuery &query,
					     CalendarScheduleMap &outMap,
					     bool isAllDay)
{
	if (startDt.day == 0)
		return 0;

	paf::datetime::DateTime monthKey(startDt.year, startDt.month, 0, 0, 0, 0, 0);
	paf::string tableName = FindCachedMonthlyTable(db, monthKey);
	if (tableName.size() == 0)
		return 0;

	paf::string sql("SELECT rowid, uid, day");
	sql.append(kSqlFrom);
	sql.append(tableName);

	paf::string clause = BuildDateRangeOverlapClause(startDt, endDt, isAllDay);
	AppendWhereOrAndClause(sql, clause);
	clause = BuildCalendarIdInSql(query);
	AppendWhereOrAndClause(sql, clause);
	clause = BuildAllDayFilterClause(isAllDay);
	AppendWhereOrAndClause(sql, clause);
	if (query.sortOrder == 0 && query.filterMode == 2 && !isAllDay)
		AppendOrderByAscClause("start_time", sql);

	dbutil::RowidResult idRes;
	if (db->Execute(sql, 0, NULL, &idRes, NULL, NULL) != 0)
		return 0;

	int rowCount = (int)idRes.m_rowids.size();
	if (rowCount <= 0)
		return 0;

	paf::vector<paf::string> selectedUids;
	paf::map<SceInt64, int32_t> dayCounts;
	for (int i = 0; i < rowCount; ++i) {
		SceInt64 rowid = idRes.GetRowid(i);
		dbutil::RefPtr<dbutil::Record> rec;
		if (idRes.OpenRecord(rowid, paf::string("uid, day"), &rec) != 0)
			continue;
		dbutil::Value uidVal;
		if (rec->GetValue(paf::string("uid"), &uidVal) != 0)
			continue;
		const char *u = CalValidateStrLen(uidVal.data.text, 0x400);
		paf::string uidStr(u != NULL ? u : "");

		dbutil::Value dayVal;
		if (rec->GetValue(paf::string("day"), &dayVal) != 0)
			continue;

		int32_t dayLimit = query.filterMode;
		if (dayLimit != 0) {
			int32_t &curCount = dayCounts[dayVal.data.integer];
			if (curCount < dayLimit) {
				curCount += 1;
				selectedUids.push_back(uidStr);
			}
		} else {
			selectedUids.push_back(uidStr);
		}
	}

	if (selectedUids.size() == 0)
		return 0;

	paf::string fetchSql("SELECT ");
	int mapMode = 0;
	if (query.sortOrder == 0) {
		mapMode = 2;
		fetchSql.append("rowid ,");
	}
	paf::string colList("");
	ScheduleRowMapper::Instance()->BuildSelectColumnList(mapMode, colList);
	fetchSql.append(colList);
	fetchSql.append(kSqlFrom);
	fetchSql.append(tableName);
	fetchSql.append(kSqlWhere);
	fetchSql.append("uid");
	fetchSql.append(kSqlIn);
	fetchSql.append("( '");
	for (unsigned int i = 0; i < selectedUids.size(); ++i) {
		fetchSql.append(selectedUids[i]);
		if (i + 1 >= selectedUids.size())
			fetchSql.append("' )");
		else
			fetchSql.append("', '");
	}

	dbutil::RowidResult fetchRes;
	if (db->Execute(fetchSql, 0, NULL, &fetchRes, NULL, NULL) != 0)
		return 0;
	if (fetchRes.m_rowids.size() == 0)
		return 0;

	ScheduleRowMapper::Instance()->MapResultRows(mapMode, fetchRes, outMap, 0, 0);
	return (int)outMap.GetTotalCount();
}

int ScheduleDaoSql::QueryMonthlyRangeFull(paf::common::SharedPtr<CalendarDbHandle> db,
					  const paf::rtc::DateTime &startDt,
					  const paf::rtc::DateTime &endDt,
					  const CalendarScheduleQuery &query,
					  CalendarScheduleMap &outMap)
{
	paf::datetime::DateTime monthKey(startDt.year, startDt.month, 0, 0, 0, 0, 0);
	paf::string tableName = FindCachedMonthlyTable(db, monthKey);
	if (tableName.size() == 0)
		return 0;

	paf::string sql("SELECT ");
	int mapMode = 0;
	if (query.sortOrder == 0) {
		mapMode = 2;
		sql.append("rowid ,");
	}
	paf::string colList("");
	ScheduleRowMapper::Instance()->BuildSelectColumnList(mapMode, colList);
	sql.append(colList);
	sql.append(kSqlFrom);
	sql.append(tableName);

	paf::string clause = BuildDateRangeOverlapClause(startDt, endDt, false);
	if (clause.size() > 0)
		AppendWhereOrAndClause(sql, clause);
	clause = BuildCalendarIdInSql(query);
	if (clause.size() > 0)
		AppendWhereOrAndClause(sql, clause);
	clause = BuildAllDayFilterClause(false);
	if (clause.size() > 0)
		AppendWhereOrAndClause(sql, clause);

	dbutil::RowidResult res;
	if (db->Execute(sql, 0, NULL, &res, NULL, NULL) != 0)
		return 0;
	if (res.m_rowids.size() == 0)
		return 0;

	ScheduleRowMapper::Instance()->MapResultRows(mapMode, res, outMap, 0,
						     (unsigned int)query.maxInstancesPerRule);
	return (int)outMap.GetTotalCount();
}

int ScheduleDaoSql::QueryTimedSchedulesInRange(paf::common::SharedPtr<CalendarDbHandle> db,
					       const CalendarScheduleQuery &query,
					       CalendarScheduleMap &outMap)
{
	CalendarScheduleMap tempMap;
	CalendarScheduleQuery workQuery(query);

	paf::datetime::DateTime rangeStart(query.startDateTime.year, query.startDateTime.month,
					   query.startDateTime.day, query.startDateTime.hour,
					   0, 0, 0);
	paf::datetime::DateTime rangeEnd(query.endDateTime.year, query.endDateTime.month,
					 query.endDateTime.day, query.endDateTime.hour,
					 0, 0, 0);
	rangeEnd = rangeEnd + paf::datetime::DateTime(0, 0, 1, 0, 0, 0, 0);

	paf::datetime::DateTime curMonth(rangeStart.m_year, rangeStart.m_month, 1, 0, 0, 0, 0);
	paf::datetime::DateTime endMonth(rangeEnd.m_year, rangeEnd.m_month, 1, 0, 0, 0, 0);
	endMonth = endMonth + paf::datetime::DateTime(0, 1, 0, 0, 0, 0, 0);

	while (curMonth < endMonth) {
		paf::datetime::DateTime sliceStart(0, 0, 0, 0, 0, 0, 0);
		paf::datetime::DateTime sliceEnd(0, 0, 0, 0, 0, 0, 0);
		if (curMonth.m_year == rangeStart.m_year &&
		    curMonth.m_month == rangeStart.m_month)
			sliceStart = rangeStart;
		else
			sliceStart = curMonth;

		if (curMonth.m_year == rangeEnd.m_year &&
		    curMonth.m_month == rangeEnd.m_month)
			sliceEnd = rangeEnd;
		else
			sliceEnd = curMonth + paf::datetime::DateTime(0, 1, 0, 0, 0, 0, 0);

		paf::rtc::DateTime sRtc;
		paf::rtc::DateTime eRtc;
		sRtc.year = sliceStart.m_year;
		sRtc.month = sliceStart.m_month;
		sRtc.day = sliceStart.m_day;
		sRtc.hour = sliceStart.m_hour;
		sRtc.minute = sliceStart.m_minute;
		sRtc.second = sliceStart.m_second;
		sRtc.microsecond = sliceStart.m_microsecond;

		eRtc.year = sliceEnd.m_year;
		eRtc.month = sliceEnd.m_month;
		eRtc.day = sliceEnd.m_day;
		eRtc.hour = sliceEnd.m_hour;
		eRtc.minute = sliceEnd.m_minute;
		eRtc.second = sliceEnd.m_second;
		eRtc.microsecond = sliceEnd.m_microsecond;

		if (query.maxInstancesPerRule != 0 && query.maxInstancesPerRule <= 2) {
			workQuery.filterMode = query.maxInstancesPerRule;
			QueryMonthlyRangeLimited(db, sRtc, eRtc, workQuery, tempMap, false);
		} else {
			QueryMonthlyRangeFull(db, sRtc, eRtc, query, tempMap);
		}

		curMonth = curMonth + paf::datetime::DateTime(0, 1, 0, 0, 0, 0, 0);
	}

	outMap.CopyRange(tempMap, 0, 0);
	return (int)outMap.GetTotalCount();
}

bool ScheduleDaoSql::QueryMonthlyTableIntoMap(paf::common::SharedPtr<CalendarDbHandle> db,
					      const CalendarScheduleQuery &query,
					      CalendarScheduleMap &outMap)
{
	paf::datetime::DateTime monthKey(query.startDateTime.year, query.startDateTime.month,
					 0, 0, 0, 0, 0);
	paf::string tableName = FindCachedMonthlyTable(db, monthKey);
	if (tableName.size() == 0)
		return true;

	paf::string sql("");
	if (BuildMonthlySelectSql(query, tableName, sql) != 0)
		return false;

	dbutil::RowidResult res;
	if (db->Execute(sql, 0, NULL, &res, NULL, NULL) != 0)
		return false;

	int rowCount = (int)res.m_rowids.size();
	for (int i = 0; i < rowCount; ++i) {
		if (query.queryMode == 7 &&
		    outMap.GetTotalCount() >= (unsigned int)query.accountFilter)
			break;
		CalendarSchedule sched;
		if (ReadScheduleRow(res, kMonthlyFullCols, 22, i, sched) == 0) {
			paf::rtc::DateTime startDt;
			sched.GetStartDateTime(startDt);
			CalendarSchedulePtr ptr =
				ScheduleRowMapper::Instance()->CloneSchedulePtr(sched);
			ptr->NormalizeTimeZone(122);
			outMap.AddSchedule(ptr);
		}
	}
	return true;
}

bool ScheduleDaoSql::QueryExceptionsAcrossMonths(paf::common::SharedPtr<CalendarDbHandle> db,
						 const paf::rtc::DateTime &startDt,
						 const paf::rtc::DateTime &endDt,
						 CalendarScheduleQuery &query,
						 CalendarScheduleMap &outMap)
{
	paf::datetime::DateTime curMonth(startDt.year, startDt.month, 1, 0, 0, 0, 0);
	paf::datetime::DateTime endMonth(endDt.year, endDt.month, 1, 0, 0, 0, 0);
	endMonth = endMonth + paf::datetime::DateTime(0, 1, 0, 0, 0, 0, 0);

	while (curMonth < endMonth) {
		query.startDateTime.year = curMonth.m_year;
		query.startDateTime.month = curMonth.m_month;
		query.startDateTime.day = 0;
		query.startDateTime.hour = 0;
		query.startDateTime.minute = 0;
		query.startDateTime.second = 0;
		query.startDateTime.microsecond = 0;
		if (!QueryMonthlyTableIntoMap(db, query, outMap))
			return false;
		curMonth = curMonth + paf::datetime::DateTime(0, 1, 0, 0, 0, 0, 0);
	}
	return true;
}

int ScheduleDaoSql::ExpandRecurrenceInRange(paf::common::SharedPtr<CalendarDbHandle> db,
					    const paf::rtc::DateTime &startDt,
					    const paf::rtc::DateTime &endDt,
					    const CalendarScheduleQuery &query,
					    CalendarScheduleMap &outMap,
					    CalendarScheduleMap &masters,
					    bool isAllDay, int maxInstances)
{
	paf::rtc::DateTime localStart;
	paf::rtc::DateTime localEnd;
	if (CalDateTimeConvertTz(startDt, -1, 122, localStart, -1) != 0 ||
	    CalDateTimeConvertTz(endDt, -1, 122, localEnd, -1) != 0)
		return 0;

	int32_t maxPreRange = 0;
	if (!query.includeRecurrenceMaster) {
		paf::rtc::DateTime startDay = localStart;
		paf::rtc::DateTime endDay = localEnd;
		startDay.hour = 0;
		startDay.minute = 0;
		startDay.second = 0;
		startDay.microsecond = 0;
		endDay.hour = 0;
		endDay.minute = 0;
		endDay.second = 0;
		endDay.microsecond = 0;
		paf::rtc::Tick startTick = 0;
		paf::rtc::Tick endTick = 0;
		paf::rtc::ConvertDateTimeToTick(&startDay, &startTick);
		paf::rtc::ConvertDateTimeToTick(&endDay, &endTick);
		uint64_t diffSec = (endTick - startTick) / 1000000ULL;
		int32_t days = (int32_t)(diffSec / 86400ULL);
		if (localEnd.hour != 0 || localEnd.minute != 0)
			days += 1;
		maxPreRange = days;
	}

	paf::rtc::DateTime exStart = isAllDay ? localStart : startDt;
	paf::rtc::DateTime exEnd = isAllDay ? localEnd : endDt;

	for (CalendarScheduleMap::Iterator it = masters.Begin();
	     it != masters.End(); ++it) {
		CalendarSchedulePtr master = *it;
		if (master->m_allDay != isAllDay)
			continue;

		CalendarScheduleMap exceptions;
		CalendarScheduleQuery exQuery(query);
		exQuery.queryMode = 2;
		exQuery.sortOrder = 1;
		exQuery.filterSchedules.push_back(*master.get());
		exQuery.startDateTime = exStart;
		QueryExceptionsAcrossMonths(db, exStart, exEnd, exQuery, exceptions);

		CalendarScheduleMap expanded;
		CalendarRecurrenceExpander expander(&expanded, &exceptions,
						    maxInstances, maxPreRange);
		expander.m_master = master;

		paf::rtc::DateTime sConv = startDt;
		CalDateTimeConvertTz(startDt, -1, 122, sConv, -1);
		expander.m_startTime = icaltime_null_time();
		expander.m_startTime.year = sConv.year;
		expander.m_startTime.month = sConv.month;
		expander.m_startTime.day = sConv.day;
		expander.m_startTime.hour = sConv.hour;
		expander.m_startTime.minute = sConv.minute;
		expander.m_startTime.second = sConv.second;

		paf::rtc::DateTime eConv = endDt;
		CalDateTimeConvertTz(endDt, -1, 122, eConv, -1);
		expander.m_endTime = icaltime_null_time();
		expander.m_endTime.year = eConv.year;
		expander.m_endTime.month = eConv.month;
		expander.m_endTime.day = eConv.day;
		expander.m_endTime.hour = eConv.hour;
		expander.m_endTime.minute = eConv.minute;
		expander.m_endTime.second = eConv.second;

		expander.m_query = query;
		expander.Expand(0);

		if (query.includeExdates != 0 && isAllDay) {
			for (CalendarScheduleMap::Iterator eit = expanded.Begin();
			     eit != expanded.End(); ++eit) {
				CalendarSchedulePtr inst = *eit;
				paf::rtc::DateTime instStart;
				inst->GetStartDateTime(instStart);
				paf::datetime::DateTime dayKey(instStart.year, instStart.month,
							       instStart.day, 0, 0, 0, 0);
				if (outMap.GetCountForDate(dayKey) <
				    (unsigned int)query.includeExdates)
					outMap.AddSchedule(inst);
			}
		} else {
			outMap.CopyRange(expanded, 0, 0);
		}
	}
	return (int)outMap.GetTotalCount();
}

int ScheduleDaoSql::QueryAllDaySchedulesInRange(paf::common::SharedPtr<CalendarDbHandle> db,
						const CalendarScheduleQuery &query,
						CalendarScheduleMap &outMap)
{
	CalendarScheduleMap tempMap;
	CalendarScheduleQuery workQuery(query);
	workQuery.filterMode = query.includeExdates;

	paf::rtc::DateTime localStart;
	paf::rtc::DateTime localEnd;
	CalDateTimeConvertTz(query.startDateTime, -1, 122, localStart, -1);
	CalDateTimeConvertTz(query.endDateTime, -1, 122, localEnd, -1);

	paf::datetime::DateTime startDay(localStart.year, localStart.month, localStart.day,
					 0, 0, 0, 0);
	paf::datetime::DateTime endDay(localEnd.year, localEnd.month, localEnd.day,
				       0, 0, 0, 0);

	paf::datetime::DateTime curMonth(startDay.m_year, startDay.m_month, 1, 0, 0, 0, 0);
	paf::datetime::DateTime endMonth(endDay.m_year, endDay.m_month, 1, 0, 0, 0, 0);
	endMonth = endMonth + paf::datetime::DateTime(0, 1, 0, 0, 0, 0, 0);

	while (curMonth < endMonth) {
		paf::datetime::DateTime sliceStart(0, 0, 0, 0, 0, 0, 0);
		paf::datetime::DateTime sliceEnd(0, 0, 0, 0, 0, 0, 0);
		if (curMonth.m_year == startDay.m_year &&
		    curMonth.m_month == startDay.m_month)
			sliceStart = startDay;
		else
			sliceStart = curMonth;

		if (curMonth.m_year == endDay.m_year &&
		    curMonth.m_month == endDay.m_month)
			sliceEnd = endDay + paf::datetime::DateTime(0, 0, 1, 0, 0, 0, 0);
		else
			sliceEnd = curMonth + paf::datetime::DateTime(0, 1, 0, 0, 0, 0, 0);

		paf::rtc::DateTime sRtc;
		paf::rtc::DateTime eRtc;
		sRtc.year = sliceStart.m_year;
		sRtc.month = sliceStart.m_month;
		sRtc.day = sliceStart.m_day;
		sRtc.hour = sliceStart.m_hour;
		sRtc.minute = sliceStart.m_minute;
		sRtc.second = sliceStart.m_second;
		sRtc.microsecond = sliceStart.m_microsecond;

		eRtc.year = sliceEnd.m_year;
		eRtc.month = sliceEnd.m_month;
		eRtc.day = sliceEnd.m_day;
		eRtc.hour = sliceEnd.m_hour;
		eRtc.minute = sliceEnd.m_minute;
		eRtc.second = sliceEnd.m_second;
		eRtc.microsecond = sliceEnd.m_microsecond;

		QueryMonthlyRangeLimited(db, sRtc, eRtc, workQuery, tempMap, true);
		curMonth = curMonth + paf::datetime::DateTime(0, 1, 0, 0, 0, 0, 0);
	}

	if (query.includeExdates != 0) {
		for (CalendarScheduleMap::Iterator it = tempMap.Begin();
		     it != tempMap.End(); ++it) {
			CalendarSchedulePtr sched = *it;
			paf::rtc::DateTime sDt;
			sched->GetStartDateTime(sDt);
			paf::datetime::DateTime dayKey(sDt.year, sDt.month, sDt.day,
						       0, 0, 0, 0);
			if (outMap.GetCountForDate(dayKey) <
			    (unsigned int)query.includeExdates)
				outMap.AddSchedule(sched);
		}
	} else {
		outMap.CopyRange(tempMap, 0, 0);
	}
	return (int)outMap.GetTotalCount();
}

bool ScheduleDaoSql::QueryRecurrenceMastersToMap(paf::common::SharedPtr<CalendarDbHandle> db,
						 const CalendarScheduleQuery &query,
						 CalendarScheduleMap &outMap)
{
	paf::string sql("");
	paf::string tableName("tbl_calendar_recurrence_schedule");
	if (BuildRecurrenceSelectSql(query, tableName, sql) != 0)
		return false;

	dbutil::RowidResult res;
	if (db->Execute(sql, 0, NULL, &res, NULL, NULL) != 0)
		return false;

	int rowCount = (int)res.m_rowids.size();
	for (int i = 0; i < rowCount; ++i) {
		CalendarSchedule sched;
		if (ReadScheduleRow(res, kRecurrenceFullCols, 25, i, sched) == 0) {
			paf::rtc::DateTime startDt;
			sched.GetStartDateTime(startDt);
			CalendarSchedulePtr ptr =
				ScheduleRowMapper::Instance()->CloneSchedulePtr(sched);
			ptr->NormalizeTimeZone(122);
			outMap.AddSchedule(ptr);
		}
	}
	return true;
}

int ScheduleDaoSql::QueryRecurrenceMastersBefore(paf::common::SharedPtr<CalendarDbHandle> db,
						 const paf::rtc::DateTime &endDt,
						 const CalendarScheduleQuery &query,
						 CalendarScheduleMap &outMap)
{
	CalendarScheduleQuery workQuery(query);
	workQuery.sortOrder = 1;
	workQuery.recurrenceMode = 1;
	workQuery.startDateTime = endDt;
	if (QueryRecurrenceMastersToMap(db, workQuery, outMap))
		return 0;
	return (int)0x80108601u;
}

int ScheduleDaoSql::QueryStrideTableSchedules(paf::common::SharedPtr<CalendarDbHandle> db,
					      CalendarScheduleQuery &query)
{
	paf::string sql("");
	paf::string tableName("tbl_stride_multi_days");
	int ret = BuildSelectColumnsSql(sql, tableName, kStrideAllCols, 5);
	if (ret == 0) {
		if (query.sortOrder == 1 || query.sortOrder == 4) {
			paf::rtc::DateTime utcStart;
			CalDateTimeConvertTz(query.startDateTime, 122, -1, utcStart, -1);
			paf::string compact = CalFormatRtcDateTime(utcStart, false);
			paf::string sqlTime = CalFormatCompactToSql(compact);

			paf::string whereSql("");
			whereSql.append(kSqlWhere);
			whereSql.append("start_time ");
			whereSql.append(kSqlOpLt);
			whereSql.append(" '");
			whereSql.append(sqlTime);
			whereSql.append("'");
			whereSql.append(kSqlAnd);
			whereSql.append("'");
			whereSql.append(sqlTime);
			whereSql.append("' ");
			whereSql.append(kSqlOpLt);
			whereSql.append(" end_time");
			sql.append(whereSql);
		} else if (query.sortOrder == 0) {
			paf::rtc::DateTime monthStart = query.startDateTime;
			monthStart.day = 1;
			paf::rtc::DateTime utcStart;
			CalDateTimeConvertTz(monthStart, 122, -1, utcStart, -1);
			paf::string compact = CalFormatRtcDateTime(utcStart, false);
			paf::string sqlTime = CalFormatCompactToSql(compact);

			paf::string whereSql("");
			whereSql.append(kSqlWhere);
			whereSql.append("start_time ");
			whereSql.append(kSqlOpLt);
			whereSql.append(" '");
			whereSql.append(sqlTime);
			whereSql.append("'");
			whereSql.append(kSqlAnd);
			whereSql.append("'");
			whereSql.append(sqlTime);
			whereSql.append("' ");
			whereSql.append(kSqlOpLe);
			whereSql.append(" end_time");
			sql.append(whereSql);
		}
	}

	if (sql.size() > 0) {
		dbutil::RowidResult res;
		ret = db->Execute(sql, 0, NULL, &res, NULL, NULL);
		if (ret == 0) {
			int rowCount = (int)res.m_rowids.size();
			for (int i = 0; i < rowCount; ++i) {
				CalendarSchedule sched;
				if (ReadScheduleRow(res, kStrideAllCols, 5, i, sched) == 0)
					query.filterSchedules.push_back(sched);
			}
		}
	}
	return ret;
}

int ScheduleDaoSql::QueryStrideSchedules(paf::common::SharedPtr<CalendarDbHandle> db,
					 const CalendarScheduleQuery &query,
					 CalendarScheduleVec &outSchedules)
{
	CalendarScheduleQuery workQuery(query);
	int ret = QueryStrideTableSchedules(db, workQuery);
	if (ret == 0 && workQuery.filterSchedules.size() > 0) {
		workQuery.queryMode = 2;
		ret = QueryAllMonthlySchedules(db, workQuery, outSchedules);
	}
	return ret;
}

void ScheduleDaoSql::QueryStrideSchedulesToMapForRange(
	paf::common::SharedPtr<CalendarDbHandle> db,
	const CalendarScheduleQuery &query,
	CalendarScheduleMap &outMap)
{
	CalendarScheduleQuery workQuery(query);
	workQuery.queryMode = 1;
	workQuery.sortOrder = 1;

	paf::rtc::DateTime localStart;
	paf::rtc::DateTime localEnd;
	CalDateTimeConvertTz(workQuery.startDateTime, -1, 122, localStart, -1);
	CalDateTimeConvertTz(workQuery.endDateTime, -1, 122, localEnd, -1);

	workQuery.startDateTime = localStart;
	paf::datetime::DateTime endPlusOne(localEnd.year, localEnd.month, localEnd.day,
					   localEnd.hour, 0, 0, 0);
	endPlusOne = endPlusOne + paf::datetime::DateTime(0, 0, 1, 0, 0, 0, 0);
	workQuery.endDateTime.year = endPlusOne.m_year;
	workQuery.endDateTime.month = endPlusOne.m_month;
	workQuery.endDateTime.day = endPlusOne.m_day;
	workQuery.endDateTime.hour = endPlusOne.m_hour;
	workQuery.endDateTime.minute = endPlusOne.m_minute;
	workQuery.endDateTime.second = endPlusOne.m_second;
	workQuery.endDateTime.microsecond = endPlusOne.m_microsecond;

	CalendarScheduleVec strides;
	QueryStrideSchedules(db, workQuery, strides);
	for (unsigned int i = 0; i < strides.size(); ++i) {
		CalendarSchedulePtr ptr =
			ScheduleRowMapper::Instance()->CloneSchedulePtr(strides[i]);
		ptr->NormalizeTimeZone(122);
		if (ptr->m_allDay) {
			paf::datetime::DateTime targetStart(localStart.year, localStart.month,
							    localStart.day, localStart.hour,
							    0, 0, 0);
			paf::rtc::DateTime sRtc;
			paf::rtc::DateTime eRtc;
			ptr->GetStartDateTime(sRtc);
			ptr->GetEndDateTime(eRtc);
			paf::datetime::DateTime evStart(sRtc.year, sRtc.month, sRtc.day,
							sRtc.hour, 0, 0, 0);
			paf::datetime::DateTime evEnd(eRtc.year, eRtc.month, eRtc.day,
						      eRtc.hour, 0, 0, 0);
			if (!(evStart < targetStart && targetStart < evEnd))
				continue;
		}
		outMap.AddSchedule(ptr);
	}
}

bool ScheduleDaoSql::GetScheduleByDateRange(const CalendarScheduleQuery &query,
					    CalendarScheduleMap &outMap)
{
	CalendarPerfTimer timer("GetScheduleByDateRange");
	paf::common::SharedPtr<CalendarDbHandle> db =
		CalendarDbConnectionPool::Instance()->AcquireHandle(0);
	if (db.get() == NULL)
		return false;

	CalendarScheduleMap collected;
	QueryStrideSchedulesToMapForRange(db, query, collected);

	CalendarScheduleMap masters;
	paf::datetime::DateTime endPlusOne(query.endDateTime.year, query.endDateTime.month,
					   query.endDateTime.day, query.endDateTime.hour,
					   query.endDateTime.minute, query.endDateTime.second,
					   query.endDateTime.microsecond);
	endPlusOne = endPlusOne + paf::datetime::DateTime(0, 0, 1, 0, 0, 0, 0);
	paf::rtc::DateTime endRtc;
	endRtc.year = endPlusOne.m_year;
	endRtc.month = endPlusOne.m_month;
	endRtc.day = endPlusOne.m_day;
	endRtc.hour = endPlusOne.m_hour;
	endRtc.minute = endPlusOne.m_minute;
	endRtc.second = endPlusOne.m_second;
	endRtc.microsecond = endPlusOne.m_microsecond;

	QueryRecurrenceMastersBefore(db, endRtc, query, masters);

	int maxInst = (query.queryMode == 7) ? query.accountFilter : 1008;
	if (query.subQueryStage != 4) {
		CalendarScheduleMap allDayMap;
		ExpandRecurrenceInRange(db, query.startDateTime, endRtc, query,
					allDayMap, masters, true, maxInst);
		QueryAllDaySchedulesInRange(db, query, allDayMap);
		collected.CopyRange(allDayMap, 0, 0);
	}
	if (query.subQueryStage != 1) {
		ExpandRecurrenceInRange(db, query.startDateTime, endRtc, query,
					collected, masters, false, maxInst);
		QueryTimedSchedulesInRange(db, query, collected);
	}

	if (query.subQueryStage != 0) {
		CalendarScheduleMap filtered;
		for (CalendarScheduleMap::Iterator it = collected.Begin();
		     it != collected.End(); ++it) {
			CalendarSchedulePtr sched = *it;
			if (MatchesSubQueryStage(query, sched))
				filtered.AddSchedule(sched);
		}
		outMap.AssignFrom(filtered.LimitPerDay((unsigned int)query.searchFieldMask,
						       (unsigned int)query.maxInstancesPerRule));
	} else {
		outMap.AssignFrom(collected.LimitPerDay((unsigned int)query.searchFieldMask,
							(unsigned int)query.maxInstancesPerRule));
	}
	outMap.m_flags = (uint32_t)query.searchFieldMask;
	return true;
}

bool ScheduleDaoSql::GetSchedulesLimited(const CalendarScheduleQuery &query,
					 CalendarScheduleMap &outMap)
{
	CalendarScheduleMap tempMap;
	GetScheduleByDateRange(query, tempMap);
	unsigned int limit = (unsigned int)query.accountFilter;
	for (CalendarScheduleMap::Iterator it = tempMap.Begin();
	     it != tempMap.End() && outMap.GetTotalCount() < limit; it.Advance()) {
		outMap.AddSchedule(*it);
	}
	return true;
}

bool ScheduleDaoSql::GetRecurrenceMasterByUid(const CalendarScheduleQuery &query,
					      CalendarScheduleMap &outMap)
{
	paf::common::SharedPtr<CalendarDbHandle> db =
		CalendarDbConnectionPool::Instance()->AcquireHandle(0);
	if (db.get() == NULL)
		return false;
	if (query.filterSchedules.size() == 0)
		return false;

	CalendarScheduleQuery workQuery(query);
	CalendarSchedule filterSched;
	const char *uidStr = query.filterSchedules[0].m_uid.Get();
	filterSched.m_uid.Set(uidStr != NULL ? uidStr : "");
	workQuery.filterSchedules.push_back(filterSched);
	workQuery.queryMode = 2;
	workQuery.sortOrder = 1;
	workQuery.recurrenceMode = 1;
	return QueryRecurrenceMastersToMap(db, workQuery, outMap);
}

bool ScheduleDaoSql::MatchesKeywordTokens(const paf::string &keyword,
					  paf::common::SharedPtr<CalendarSchedule> sched)
{
	if (sched.get() == NULL)
		return false;

	paf::list<paf::string> tokens;
	paf::common::string_util::tokenize(tokens, keyword, 0, ' ');

	paf::vector<paf::string> fields;
	const char *desc = sched->m_description.Get();
	fields.push_back(paf::string(desc != NULL ? desc : ""));
	const char *sum = sched->m_summary.Get();
	fields.push_back(paf::string(sum != NULL ? sum : ""));
	const char *loc = sched->m_location.Get();
	fields.push_back(paf::string(loc != NULL ? loc : ""));

	for (unsigned int i = 0; i < fields.size(); ++i) {
		bool allMatch = true;
		for (paf::list<paf::string>::iterator it = tokens.begin();
		     it != tokens.end(); ++it) {
			if (it->size() != 0 && fields[i].find(*it) == paf::string::npos) {
				allMatch = false;
				break;
			}
		}
		if (allMatch)
			return true;
	}
	return false;
}

int ScheduleDaoSql::FilterMapByKeyword(const CalendarScheduleQuery &query,
				       CalendarScheduleMap &inOutMap)
{
	CalendarScheduleMap filtered;
	for (CalendarScheduleMap::Iterator it = inOutMap.Begin();
	     it != inOutMap.End(); ++it) {
		CalendarSchedulePtr sched = *it;
		if (query.searchKeyword.size() == 0 ||
		    MatchesKeywordTokens(query.searchKeyword, sched))
			filtered.AddSchedule(sched);
	}
	inOutMap.AssignFrom(filtered);
	return (int)inOutMap.GetTotalCount();
}

bool ScheduleDaoSql::QueryScheduleByMonthAndUid(paf::common::SharedPtr<CalendarDbHandle> db,
						const paf::datetime::DateTime &monthDt,
						const paf::string &uid,
						const CalendarScheduleQuery &query,
						CalendarScheduleMap &outMap)
{
	paf::string tableName = FindCachedMonthlyTable(db, monthDt);
	if (tableName.size() == 0)
		return false;

	paf::string sql("SELECT * FROM ");
	sql.append(tableName);
	sql.append(" WHERE (uid = '");
	sql.append(uid);
	sql.append("')");

	paf::string calClause = BuildCalendarIdInSql(query);
	if (calClause.size() > 0)
		AppendWhereOrAndClause(sql, calClause);

	dbutil::RowidResult res;
	if (db->Execute(sql, 0, NULL, &res, NULL, NULL) != 0)
		return false;

	int rowCount = (int)res.m_rowids.size();
	if (rowCount < 0)
		return false;
	if (rowCount > 0) {
		int mapMode = (query.sortOrder == 3 || query.sortOrder == 4) ? 1 : 0;
		ScheduleRowMapper::Instance()->MapResultRows(mapMode, res, outMap, 0, 0);
	}
	return true;
}

bool ScheduleDaoSql::QuerySchedulesByDateUidPairs(
	paf::common::SharedPtr<CalendarDbHandle> db,
	const paf::vector<paf::pair<paf::datetime::DateTime, paf::string> > &pairs,
	const CalendarScheduleQuery &query,
	CalendarScheduleMap &outMap)
{
	if (db.get() == NULL)
		return false;
	for (unsigned int i = 0; i < pairs.size(); ++i)
		QueryScheduleByMonthAndUid(db, pairs[i].first, pairs[i].second, query, outMap);
	return true;
}

bool ScheduleDaoSql::CheckDateRangesOverlap(const paf::datetime::DateTime &rangeStart,
					    const paf::datetime::DateTime &rangeEnd,
					    const paf::datetime::DateTime &evStart,
					    const paf::datetime::DateTime &evEnd)
{
	if (CalDateTimeEqual(rangeStart, evStart) ||
	    (rangeStart < evStart && evStart < rangeEnd))
		return true;
	return evStart < rangeStart && rangeStart < evEnd;
}

int ScheduleDaoSql::ExpandRecurrenceAllTypes(paf::common::SharedPtr<CalendarDbHandle> db,
					     const paf::rtc::DateTime &startDt,
					     const paf::rtc::DateTime &endDt,
					     const CalendarScheduleQuery &query,
					     CalendarScheduleMap &outMap,
					     CalendarScheduleMap &masters,
					     int maxInstances)
{
	paf::rtc::DateTime localStart;
	paf::rtc::DateTime localEnd;
	if (CalDateTimeConvertTz(startDt, -1, 122, localStart, -1) != 0 ||
	    CalDateTimeConvertTz(endDt, -1, 122, localEnd, -1) != 0)
		return 0;

	int32_t maxPreRange = 0;
	if (!query.includeRecurrenceMaster) {
		paf::rtc::DateTime startDay = localStart;
		paf::rtc::DateTime endDay = localEnd;
		startDay.hour = 0;
		startDay.minute = 0;
		startDay.second = 0;
		startDay.microsecond = 0;
		endDay.hour = 0;
		endDay.minute = 0;
		endDay.second = 0;
		endDay.microsecond = 0;
		paf::rtc::Tick startTick = 0;
		paf::rtc::Tick endTick = 0;
		paf::rtc::ConvertDateTimeToTick(&startDay, &startTick);
		paf::rtc::ConvertDateTimeToTick(&endDay, &endTick);
		uint64_t diffSec = (endTick - startTick) / 1000000ULL;
		int32_t days = (int32_t)(diffSec / 86400ULL);
		if (localEnd.hour != 0 || localEnd.minute != 0)
			days += 1;
		maxPreRange = days;
	}

	paf::datetime::DateTime rangeStartDt(localStart.year, localStart.month,
					     localStart.day, 0, 0, 0, 0);
	paf::datetime::DateTime rangeEndDt(localEnd.year, localEnd.month,
					   localEnd.day, 0, 0, 0, 0);

	for (CalendarScheduleMap::Iterator it = masters.Begin();
	     it != masters.End(); ++it) {
		CalendarSchedulePtr master = *it;

		CalendarScheduleMap exceptions;
		CalendarScheduleQuery exQuery(query);
		exQuery.queryMode = 2;
		exQuery.sortOrder = 1;
		exQuery.filterSchedules.push_back(*master.get());
		exQuery.startDateTime = startDt;
		QueryExceptionsAcrossMonths(db, startDt, endDt, exQuery, exceptions);

		CalendarScheduleMap expanded;
		CalendarRecurrenceExpander expander(&expanded, &exceptions,
						    maxInstances, maxPreRange);
		expander.m_master = master;

		paf::rtc::DateTime sConv = startDt;
		CalDateTimeConvertTz(startDt, -1, 122, sConv, -1);
		expander.m_startTime = icaltime_null_time();
		expander.m_startTime.year = sConv.year;
		expander.m_startTime.month = sConv.month;
		expander.m_startTime.day = sConv.day;
		expander.m_startTime.hour = sConv.hour;
		expander.m_startTime.minute = sConv.minute;
		expander.m_startTime.second = sConv.second;

		paf::rtc::DateTime eConv = endDt;
		CalDateTimeConvertTz(endDt, -1, 122, eConv, -1);
		expander.m_endTime = icaltime_null_time();
		expander.m_endTime.year = eConv.year;
		expander.m_endTime.month = eConv.month;
		expander.m_endTime.day = eConv.day;
		expander.m_endTime.hour = eConv.hour;
		expander.m_endTime.minute = eConv.minute;
		expander.m_endTime.second = eConv.second;

		expander.m_query = query;
		expander.Expand(0);

		if (!master->m_allDay) {
			outMap.CopyRange(expanded, 0, 0);
		} else {
			for (CalendarScheduleMap::Iterator eit = expanded.Begin();
			     eit != expanded.End(); ++eit) {
				CalendarSchedulePtr inst = *eit;
				paf::rtc::DateTime sRtc;
				paf::rtc::DateTime eRtc;
				inst->GetStartDateTime(sRtc);
				inst->GetEndDateTime(eRtc);
				paf::datetime::DateTime evStart(sRtc.year, sRtc.month,
								sRtc.day, 0, 0, 0, 0);
				paf::datetime::DateTime evEnd(eRtc.year, eRtc.month,
							      eRtc.day, 0, 0, 0, 0);
				if (CheckDateRangesOverlap(rangeStartDt, rangeEndDt,
							   evStart, evEnd))
					outMap.AddSchedule(inst);
			}
		}
	}
	return (int)outMap.GetTotalCount();
}

int ScheduleDaoSql::ExpandRecurrenceForMonthOrDay(paf::common::SharedPtr<CalendarDbHandle> db,
						  const paf::datetime::DateTime &targetDt,
						  const CalendarScheduleQuery &query,
						  CalendarScheduleMap &outMap)
{
	paf::rtc::DateTime startRtc;
	paf::rtc::DateTime endRtc;
	startRtc.year = targetDt.m_year;
	startRtc.month = targetDt.m_month;
	startRtc.day = targetDt.m_day;
	startRtc.hour = targetDt.m_hour;
	startRtc.minute = targetDt.m_minute;
	startRtc.second = 0;
	startRtc.microsecond = targetDt.m_microsecond;

	endRtc = startRtc;
	if (targetDt.m_day != 0) {
		paf::datetime::DateTime nextDay =
			paf::datetime::DateTime(targetDt.m_year, targetDt.m_month,
						targetDt.m_day, 0, 0, 0, 0) +
			paf::datetime::DateTime(0, 0, 1, 0, 0, 0, 0);
		endRtc.year = nextDay.m_year;
		endRtc.month = nextDay.m_month;
		endRtc.day = nextDay.m_day;
	} else {
		startRtc.day = 1;
		paf::datetime::DateTime nextMonth(targetDt.m_year, targetDt.m_month, 1,
						  targetDt.m_hour, targetDt.m_minute,
						  targetDt.m_second, targetDt.m_microsecond);
		nextMonth = nextMonth + paf::datetime::DateTime(0, 1, 0, 0, 0, 0, 0);
		endRtc.year = nextMonth.m_year;
		endRtc.month = nextMonth.m_month;
		endRtc.day = nextMonth.m_day;
		endRtc.hour = 0;
		endRtc.minute = 0;
		endRtc.second = 0;
		endRtc.microsecond = 0;
		CalDateTimeConvertTz(startRtc, 122, -1, startRtc, -1);
		CalDateTimeConvertTz(endRtc, 122, -1, endRtc, -1);
	}

	CalendarScheduleMap masters;
	QueryRecurrenceMastersBefore(db, endRtc, query, masters);
	ExpandRecurrenceAllTypes(db, startRtc, endRtc, query, outMap, masters, 1008);
	return (int)outMap.GetTotalCount();
}

bool ScheduleDaoSql::ExpandRecurrenceForSearchHits(
	paf::common::SharedPtr<CalendarDbHandle> db,
	const paf::vector<paf::pair<paf::string, paf::string> > &hits,
	const paf::datetime::DateTime &targetDt,
	const CalendarScheduleQuery &query,
	CalendarScheduleMap &outMap)
{
	if (db.get() == NULL || hits.size() == 0)
		return false;

	CalendarScheduleQuery workQuery(query);
	for (unsigned int i = 0; i < hits.size(); ++i) {
		if (targetDt.m_year == 0)
			workQuery.filterSchedules.clear();

		CalendarSchedule filterSched;
		filterSched.m_uid.Set(hits[i].second.c_str());
		workQuery.filterSchedules.push_back(filterSched);

		if (targetDt.m_year == 0) {
			paf::rtc::DateTime hitRtc;
			CalParseCompactDateTime(hits[i].first, hitRtc);
			paf::datetime::DateTime hitDt(hitRtc.year, hitRtc.month, hitRtc.day,
						      hitRtc.hour, hitRtc.minute, hitRtc.second,
						      0);
			ExpandRecurrenceForMonthOrDay(db, hitDt, workQuery, outMap);
		}
	}

	if (targetDt.m_year != 0)
		ExpandRecurrenceForMonthOrDay(db, targetDt, workQuery, outMap);
	return true;
}

paf::string ScheduleDaoSql::GetSearchIndexTableName(const CalendarScheduleQuery &query)
{
	if (query.queryMode == 4)
		return paf::string("tbl_calendar_favorite_search");
	if (query.queryMode == 5)
		return paf::string("tbl_calendar_new_search");
	return paf::string("");
}

int ScheduleDaoSql::QuerySearchIndexBefore(
	paf::common::SharedPtr<CalendarDbHandle> db,
	const paf::datetime::DateTime &limitDt,
	const CalendarScheduleQuery &query,
	paf::vector<paf::pair<paf::string, paf::string> > &outHits)
{
	paf::string tableName = GetSearchIndexTableName(query);
	if (tableName.size() == 0)
		return 0;

	paf::rtc::DateTime allDayLimit;
	allDayLimit.year = limitDt.m_year;
	allDayLimit.month = limitDt.m_month;
	allDayLimit.day = limitDt.m_day;
	allDayLimit.hour = limitDt.m_hour;
	allDayLimit.minute = 0;
	allDayLimit.second = 0;
	allDayLimit.microsecond = 0;
	paf::string allDaySql = CalFormatCompactToSql(CalFormatRtcDateTime(allDayLimit, true));

	paf::rtc::DateTime timedLimit;
	timedLimit.year = limitDt.m_year;
	timedLimit.month = limitDt.m_month;
	timedLimit.day = limitDt.m_day;
	timedLimit.hour = limitDt.m_hour;
	timedLimit.minute = limitDt.m_minute;
	timedLimit.second = limitDt.m_second;
	timedLimit.microsecond = 0;
	CalDateTimeConvertTz(timedLimit, 122, -1, timedLimit, -1);
	paf::string timedSql = CalFormatCompactToSql(CalFormatRtcDateTime(timedLimit, false));

	paf::string sql("SELECT * FROM ");
	sql.append(tableName);
	sql.append(" WHERE (LENGTH(start_time) <= 10 AND start_time < '");
	sql.append(allDaySql);
	sql.append("') OR (LENGTH(start_time) > 10 AND start_time < '");
	sql.append(timedSql);
	sql.append("')  ORDER BY start_time ASC");

	dbutil::RowidResult res;
	if (db->Execute(sql, 0, NULL, &res, NULL, NULL) != 0)
		return 0;

	int rowCount = (int)res.m_rowids.size();
	if (rowCount < 0)
		return 0;

	for (int i = 0; i < rowCount; ++i) {
		SceInt64 rowid = res.GetRowid(i);
		dbutil::RefPtr<dbutil::Record> rec;
		if (res.OpenRecord(rowid, paf::string("uid, start_time"), &rec) != 0)
			continue;
		dbutil::Value uidVal;
		if (rec->GetValue(paf::string("uid"), &uidVal) != 0)
			continue;
		const char *u = CalValidateStrLen(uidVal.data.text, 0x400);
		paf::string uidStr(u != NULL ? u : "");

		dbutil::Value stVal;
		if (rec->GetValue(paf::string("start_time"), &stVal) != 0)
			continue;
		const char *st = CalValidateStrLen(stVal.data.text, 0x40);
		paf::string compactSt = CalParseSqlToCompact(paf::string(st != NULL ? st : ""));
		outHits.push_back(paf::pair<paf::string, paf::string>(compactSt, uidStr));
	}
	return (int)outHits.size();
}

bool ScheduleDaoSql::QuerySearchIndexSchedules(paf::common::SharedPtr<CalendarDbHandle> db,
					       const paf::datetime::DateTime &targetDt,
					       const CalendarScheduleQuery &query,
					       CalendarScheduleMap &outMap)
{
	paf::datetime::DateTime upperDt(targetDt.m_year, targetDt.m_month, targetDt.m_day,
					targetDt.m_hour, 0, 0, 0);
	if (upperDt.m_day != 0) {
		upperDt = upperDt + paf::datetime::DateTime(0, 0, 1, 0, 0, 0, 0);
	} else {
		upperDt.m_day = 1;
		upperDt = upperDt + paf::datetime::DateTime(0, 1, 0, 0, 0, 0, 0);
	}

	paf::vector<paf::pair<paf::string, paf::string> > hits;
	QuerySearchIndexBefore(db, upperDt, query, hits);

	CalendarScheduleMap collected;
	ExpandRecurrenceForSearchHits(db, hits, targetDt, query, collected);

	paf::datetime::DateTime allDayFloor(targetDt.m_year, targetDt.m_month,
					    targetDt.m_day == 0 ? 1 : targetDt.m_day,
					    0, 0, 0, 0);
	paf::rtc::DateTime utcFloorRtc;
	utcFloorRtc.year = targetDt.m_year;
	utcFloorRtc.month = targetDt.m_month;
	utcFloorRtc.day = (targetDt.m_day == 0) ? 1 : targetDt.m_day;
	utcFloorRtc.hour = targetDt.m_hour;
	utcFloorRtc.minute = targetDt.m_minute;
	utcFloorRtc.second = targetDt.m_second;
	utcFloorRtc.microsecond = 0;
	CalDateTimeConvertTz(utcFloorRtc, 122, -1, utcFloorRtc, -1);
	paf::datetime::DateTime timedFloor(utcFloorRtc.year, utcFloorRtc.month,
					   utcFloorRtc.day, utcFloorRtc.hour,
					   utcFloorRtc.minute, utcFloorRtc.second, 0);

	paf::vector<paf::pair<paf::datetime::DateTime, paf::string> > dateUidPairs;
	for (unsigned int i = 0; i < hits.size(); ++i) {
		paf::rtc::DateTime hitRtc;
		CalParseCompactDateTime(hits[i].first, hitRtc);
		paf::datetime::DateTime hitDt(hitRtc.year, hitRtc.month, hitRtc.day,
					      hitRtc.hour, hitRtc.minute, hitRtc.second, 0);
		bool include = false;
		if (hits[i].first.size() > 10)
			include = !(hitDt < timedFloor);
		else
			include = !(hitDt < allDayFloor);
		if (include)
			dateUidPairs.push_back(
				paf::pair<paf::datetime::DateTime, paf::string>(
					hitDt, hits[i].second));
	}

	CalendarScheduleQuery subQuery(query);
	subQuery.searchFieldMask = 0;
	subQuery.filterMode = 0;
	QuerySchedulesByDateUidPairs(db, dateUidPairs, subQuery, collected);

	outMap.CopyRange(collected, (unsigned int)query.searchFieldMask,
			 (unsigned int)query.filterMode);
	return true;
}

bool ScheduleDaoSql::QuerySearchIndexByQuery(const CalendarScheduleQuery &query,
					     CalendarScheduleMap &outMap)
{
	paf::common::SharedPtr<CalendarDbHandle> db =
		CalendarDbConnectionPool::Instance()->AcquireHandle(0);
	if (db.get() == NULL)
		return false;

	paf::datetime::DateTime targetDt(query.startDateTime.year, query.startDateTime.month,
					 query.startDateTime.day, query.startDateTime.hour,
					 0, 0, 0);
	return QuerySearchIndexSchedules(db, targetDt, query, outMap);
}

bool ScheduleDaoSql::CollectScheduleDates(CalendarScheduleMap &schedMap,
					  CalendarDateTimeList &outDates)
{
	for (CalendarScheduleMap::Iterator it = schedMap.Begin();
	     it != schedMap.End(); ++it) {
		CalendarSchedulePtr sched = *it;
		paf::rtc::DateTime sRtc;
		sched->GetStartDateTime(sRtc);
		paf::datetime::DateTime dayKey(sRtc.year, sRtc.month, sRtc.day, 0, 0, 0, 0);
		outDates.AddOrIncrement(dayKey, 1);
	}
	return true;
}

paf::string ScheduleDaoSql::BuildFavoriteFilterClause(const CalendarScheduleQuery &query)
{
	paf::string clause;
	if (query.queryMode == 4) {
		clause.append(" (");
		clause.append("favorite");
		clause.append(" <> ");
		clause.append(" '0') ");
	}
	return clause;
}

int ScheduleDaoSql::AppendLimitClause(int limit, paf::string &outSql)
{
	outSql.append(" LIMIT ");
	outSql.append(CalFormatInt64((int64_t)limit));
	return 0;
}

int ScheduleDaoSql::QueryDayTimedSchedules(paf::common::SharedPtr<CalendarDbHandle> db,
					   const paf::rtc::DateTime &startDt,
					   const paf::rtc::DateTime &endDt,
					   const CalendarScheduleQuery &query,
					   CalendarScheduleMap &outMap, int maxPerDay)
{
	paf::datetime::DateTime monthKey(startDt.year, startDt.month, 0, 0, 0, 0, 0);
	paf::string tableName = FindCachedMonthlyTable(db, monthKey);
	if (tableName.size() == 0)
		return 0;

	paf::string sql("SELECT * FROM ");
	sql.append(tableName);

	paf::string clause = BuildDateRangeOverlapClause(startDt, endDt, false);
	if (clause.size() > 0)
		AppendWhereOrAndClause(sql, clause);
	clause = BuildCalendarIdInSql(query);
	if (clause.size() > 0)
		AppendWhereOrAndClause(sql, clause);
	clause = BuildAllDayFilterClause(false);
	if (clause.size() > 0)
		AppendWhereOrAndClause(sql, clause);

	if (query.sortOrder == 0) {
		if (query.filterMode == 2)
			AppendOrderByAscClause("start_time", sql);
		AppendLimitClause(query.filterMode, sql);
	}

	dbutil::RowidResult res;
	if (db->Execute(sql, 0, NULL, &res, NULL, NULL) != 0)
		return 0;
	if (res.m_rowids.size() == 0)
		return 0;

	int mapMode = (query.sortOrder == 3 || query.sortOrder == 4) ? 1 : 0;
	ScheduleRowMapper::Instance()->MapResultRows(mapMode, res, outMap,
						     (unsigned int)query.filterMode,
						     (unsigned int)maxPerDay);
	return (int)outMap.GetTotalCount();
}

void ScheduleDaoSql::QueryStrideSchedulesToMapForDay(
	paf::common::SharedPtr<CalendarDbHandle> db,
	const paf::datetime::DateTime &dayDt,
	const CalendarScheduleQuery &query,
	CalendarScheduleMap &outMap)
{
	CalendarScheduleQuery workQuery(query);
	workQuery.queryMode = 1;
	workQuery.sortOrder = 1;
	if (dayDt.m_day == 0)
		return;

	paf::datetime::DateTime startDt(m_queryStart.year, m_queryStart.month,
					m_queryStart.day, m_queryStart.hour, 0, 0, 0);
	workQuery.startDateTime.year = startDt.m_year;
	workQuery.startDateTime.month = startDt.m_month;
	workQuery.startDateTime.day = startDt.m_day;
	workQuery.startDateTime.hour = startDt.m_hour;
	workQuery.startDateTime.minute = 0;
	workQuery.startDateTime.second = 0;
	workQuery.startDateTime.microsecond = 0;

	paf::datetime::DateTime endDt = startDt + paf::datetime::DateTime(0, 0, 1, 0, 0, 0, 0);
	workQuery.endDateTime.year = endDt.m_year;
	workQuery.endDateTime.month = endDt.m_month;
	workQuery.endDateTime.day = endDt.m_day;
	workQuery.endDateTime.hour = endDt.m_hour;
	workQuery.endDateTime.minute = 0;
	workQuery.endDateTime.second = 0;
	workQuery.endDateTime.microsecond = 0;

	CalendarScheduleVec strides;
	QueryStrideSchedules(db, workQuery, strides);
	for (unsigned int i = 0; i < strides.size(); ++i) {
		CalendarSchedulePtr ptr =
			ScheduleRowMapper::Instance()->CloneSchedulePtr(strides[i]);
		ptr->NormalizeTimeZone(122);
		if (ptr->m_allDay) {
			paf::datetime::DateTime targetStart(m_queryStart.year, m_queryStart.month,
							    m_queryStart.day, m_queryStart.hour,
							    0, 0, 0);
			paf::rtc::DateTime sRtc;
			paf::rtc::DateTime eRtc;
			ptr->GetStartDateTime(sRtc);
			ptr->GetEndDateTime(eRtc);
			paf::datetime::DateTime evStart(sRtc.year, sRtc.month, sRtc.day,
							sRtc.hour, 0, 0, 0);
			paf::datetime::DateTime evEnd(eRtc.year, eRtc.month, eRtc.day,
						      eRtc.hour, 0, 0, 0);
			if (!(evStart < targetStart && targetStart < evEnd))
				continue;
		}
		outMap.AddSchedule(ptr);
	}
}

paf::string ScheduleDaoSql::BuildAllDayOverlapDayClause(const paf::datetime::DateTime &dayDt)
{
	paf::rtc::DateTime dayRtc;
	dayRtc.year = dayDt.m_year;
	dayRtc.month = dayDt.m_month;
	dayRtc.day = dayDt.m_day;
	dayRtc.hour = 0;
	dayRtc.minute = 0;
	dayRtc.second = 0;
	dayRtc.microsecond = 0;

	paf::string sqlDate = CalFormatCompactToSql(CalFormatRtcDateTime(dayRtc, true));
	paf::string clause("( start_time <= '");
	clause.append(sqlDate);
	clause.append("' AND '");
	clause.append(sqlDate);
	clause.append("' < end_time) ");
	return clause;
}

int ScheduleDaoSql::QueryDayAllDaySchedules(paf::common::SharedPtr<CalendarDbHandle> db,
					    const paf::datetime::DateTime &dayDt,
					    const CalendarScheduleQuery &query,
					    CalendarScheduleMap &outMap)
{
	if (dayDt.m_day == 0)
		return 0;

	paf::string tableName = FindCachedMonthlyTable(db, dayDt);
	if (tableName.size() == 0)
		return 0;

	paf::string sql("SELECT * FROM ");
	sql.append(tableName);

	paf::string clause = BuildAllDayOverlapDayClause(dayDt);
	if (clause.size() > 0)
		AppendWhereOrAndClause(sql, clause);
	clause = BuildCalendarIdInSql(query);
	if (clause.size() > 0)
		AppendWhereOrAndClause(sql, clause);
	clause = BuildAllDayFilterClause(true);
	AppendWhereOrAndClause(sql, clause);
	if (query.sortOrder == 0)
		AppendLimitClause(2, sql);

	dbutil::RowidResult res;
	if (db->Execute(sql, 0, NULL, &res, NULL, NULL) != 0)
		return 0;
	if (res.m_rowids.size() == 0)
		return 0;

	int mapMode = (query.sortOrder == 3 || query.sortOrder == 4) ? 1 : 0;
	ScheduleRowMapper::Instance()->MapResultRows(mapMode, res, outMap,
						     (unsigned int)query.filterMode, 0);
	return (int)outMap.GetTotalCount();
}

int ScheduleDaoSql::QuerySchedulesForMonthOrDay(paf::common::SharedPtr<CalendarDbHandle> db,
						const paf::datetime::DateTime &targetDt,
						const CalendarScheduleQuery &query,
						CalendarScheduleMap &outMap)
{
	CalendarScheduleMap tempMap;
	paf::rtc::DateTime targetRtc;
	targetRtc.year = targetDt.m_year;
	targetRtc.month = targetDt.m_month;
	targetRtc.day = targetDt.m_day;
	targetRtc.hour = targetDt.m_hour;
	targetRtc.minute = targetDt.m_minute;
	targetRtc.second = targetDt.m_second;
	targetRtc.microsecond = 0;

	paf::rtc::DateTime localRtc;
	CalDateTimeConvertTz(targetRtc, -1, 122, localRtc, -1);
	paf::datetime::DateTime localDay(localRtc.year, localRtc.month, localRtc.day,
					 0, 0, 0, 0);

	paf::string tableName = FindCachedMonthlyTable(db, targetDt);
	if (targetDt.m_day == 0) {
		paf::string sql("SELECT * FROM ");
		sql.append(tableName);

		paf::string clause = BuildFavoriteFilterClause(query);
		if (clause.size() > 0)
			AppendWhereOrAndClause(sql, clause);
		clause = BuildCalendarIdInSql(query);
		if (clause.size() > 0)
			AppendWhereOrAndClause(sql, clause);
		if (query.subQueryStage == 1) {
			clause = BuildAllDayFilterClause(true);
			if (clause.size() > 0)
				AppendWhereOrAndClause(sql, clause);
		}

		dbutil::RowidResult res;
		if (db->Execute(sql, 0, NULL, &res, NULL, NULL) != 0)
			return 0;
		int rowCount = (int)res.m_rowids.size();
		if (rowCount < 0)
			return 0;
		if (query.sortOrder == 5)
			return rowCount;
		if (rowCount > 0) {
			int mapMode = (query.sortOrder == 3 || query.sortOrder == 4) ? 1 : 0;
			unsigned int maxRows =
				(mapMode == 1) ? 0 : (unsigned int)query.filterMode;
			ScheduleRowMapper::Instance()->MapResultRows(mapMode, res, tempMap,
								     maxRows, 0);
		}
		outMap.CopyRange(tempMap, 0, 0);
		return (int)outMap.GetTotalCount();
	}

	QueryDayAllDaySchedules(db, localDay, query, tempMap);
	int allDayCount = (int)tempMap.GetTotalCount();
	QueryStrideSchedulesToMapForDay(db, targetDt, query, tempMap);
	int afterStrideCount = (int)tempMap.GetTotalCount();

	bool needTimed = true;
	if (query.sortOrder == 0 && query.filterMode == 2) {
		if (afterStrideCount - allDayCount > 0 && allDayCount > 0)
			needTimed = false;
		else if (afterStrideCount - allDayCount <= 0 && allDayCount >= 2)
			needTimed = false;
	}

	if (needTimed) {
		paf::rtc::DateTime sRtc;
		sRtc.year = targetDt.m_year;
		sRtc.month = targetDt.m_month;
		sRtc.day = targetDt.m_day;
		sRtc.hour = targetDt.m_hour;
		sRtc.minute = 0;
		sRtc.second = 0;
		sRtc.microsecond = 0;

		paf::datetime::DateTime nextDay =
			paf::datetime::DateTime(targetDt.m_year, targetDt.m_month,
						targetDt.m_day, targetDt.m_hour, 0, 0, 0) +
			paf::datetime::DateTime(0, 0, 1, 0, 0, 0, 0);
		paf::rtc::DateTime eRtc;
		eRtc.year = nextDay.m_year;
		eRtc.month = nextDay.m_month;
		eRtc.day = nextDay.m_day;
		eRtc.hour = nextDay.m_hour;
		eRtc.minute = 0;
		eRtc.second = 0;
		eRtc.microsecond = 0;

		if (sRtc.month == eRtc.month) {
			if (tableName.size() > 0)
				QueryDayTimedSchedules(db, sRtc, eRtc, query, tempMap, 0);
		} else {
			paf::rtc::DateTime splitRtc = eRtc;
			splitRtc.day = 1;
			splitRtc.hour = 0;
			splitRtc.minute = 0;
			splitRtc.second = 0;
			splitRtc.microsecond = 0;
			if (tableName.size() > 0)
				QueryDayTimedSchedules(db, sRtc, splitRtc, query, tempMap, 0);
			QueryDayTimedSchedules(db, splitRtc, eRtc, query, tempMap, 0);
		}
	}

	outMap.CopyRange(tempMap, 0, 0);
	return (int)outMap.GetTotalCount();
}

bool ScheduleDaoSql::CollectMonthScheduleDatesSlice(
	paf::common::SharedPtr<CalendarDbHandle> db,
	const paf::datetime::DateTime &monthDt,
	int offset, int count,
	const CalendarScheduleQuery &query,
	CalendarDateTimeList &outDates)
{
	paf::datetime::DateTime keyDt(monthDt.m_year, monthDt.m_month, 0, 0, 0, 0, 0);
	CalendarScheduleMap tempMap;
	ExpandRecurrenceForMonthOrDay(db, keyDt, query, tempMap);

	paf::string tableName = FindCachedMonthlyTable(db, keyDt);
	if (tableName.size() > 0)
		QuerySchedulesForMonthOrDay(db, keyDt, query, tempMap);

	FilterMapByKeyword(query, tempMap);
	CalendarDateTimeList allDates;
	CollectScheduleDates(tempMap, allDates);
	outDates.MergeFrom(allDates, (unsigned int)offset, (unsigned int)count);
	return true;
}

bool ScheduleDaoSql::FilterAllDayBoundary(CalendarScheduleMap &inOutMap,
					  const paf::datetime::DateTime &targetDt,
					  bool includeSpanning)
{
	CalendarScheduleMap filtered;
	paf::datetime::DateTime rangeStart(0, 0, 0, 0, 0, 0, 0);
	paf::datetime::DateTime rangeEnd(0, 0, 0, 0, 0, 0, 0);

	if (targetDt.m_day != 0) {
		rangeStart = paf::datetime::DateTime(m_queryStart.year, m_queryStart.month,
						     m_queryStart.day, 0, 0, 0, 0);
		rangeEnd = rangeStart + paf::datetime::DateTime(0, 0, 1, 0, 0, 0, 0);
	} else {
		rangeStart = paf::datetime::DateTime(targetDt.m_year, targetDt.m_month, 1,
						     0, 0, 0, 0);
		rangeEnd = rangeStart + paf::datetime::DateTime(0, 1, 0, 0, 0, 0, 0);
	}

	for (CalendarScheduleMap::Iterator it = inOutMap.Begin();
	     it != inOutMap.End(); ++it) {
		CalendarSchedulePtr sched = *it;
		if (sched->m_allDay) {
			paf::rtc::DateTime sRtc;
			paf::rtc::DateTime eRtc;
			sched->GetStartDateTime(sRtc);
			sched->GetEndDateTime(eRtc);
			paf::datetime::DateTime evStart(sRtc.year, sRtc.month, sRtc.day,
							0, 0, 0, 0);
			paf::datetime::DateTime evEnd(eRtc.year, eRtc.month, eRtc.day,
						      0, 0, 0, 0);
			if (targetDt.m_day != 0) {
				if (includeSpanning) {
					if (rangeStart < evStart || evEnd < rangeEnd)
						continue;
				} else if (rangeStart.m_day != evStart.m_day) {
					continue;
				}
			} else if (evStart < rangeStart) {
				continue;
			}
		}
		filtered.AddSchedule(sched);
	}

	inOutMap.AssignFrom(filtered);
	return true;
}

unsigned int ScheduleDaoSql::CountMonthOrDaySchedules(
	paf::common::SharedPtr<CalendarDbHandle> db,
	const paf::datetime::DateTime &targetDt,
	const CalendarScheduleQuery &query)
{
	CalendarScheduleMap tempMap;
	ExpandRecurrenceForMonthOrDay(db, targetDt, query, tempMap);

	paf::string tableName = FindCachedMonthlyTable(db, targetDt);
	if (tableName.size() > 0) {
		QuerySchedulesForMonthOrDay(db, targetDt, query, tempMap);
	} else {
		QueryStrideSchedulesToMapForDay(db, targetDt, query, tempMap);
		if (targetDt.m_day != 0) {
			paf::datetime::DateTime localDay(m_queryStart.year, m_queryStart.month,
							 m_queryStart.day, 0, 0, 0, 0);
			QueryDayAllDaySchedules(db, localDay, query, tempMap);
		}
	}

	FilterAllDayBoundary(tempMap, targetDt, true);
	FilterMapByKeyword(query, tempMap);
	CalendarDateTimeList dates;
	CollectScheduleDates(tempMap, dates);
	return dates.GetCount();
}

bool ScheduleDaoSql::SearchAllScheduleDatesStandard(CalendarScheduleQuery &query)
{
	query.dateTimes.Clear();
	paf::common::SharedPtr<CalendarDbHandle> db =
		CalendarDbConnectionPool::Instance()->AcquireHandle(0);
	if (db.get() == NULL)
		return false;

	int offset = query.searchFieldMask;
	int remaining = query.filterMode;
	if (remaining == 0)
		return false;

	CalendarDateCalc *calc = CalendarUtilityFactory::Instance()->GetDateCalc();
	paf::datetime::DateTime startBound(calc->m_startDate.m_dt.year,
					   calc->m_startDate.m_dt.month,
					   calc->m_startDate.m_dt.day, 0, 0, 0, 0);
	paf::datetime::DateTime endBound(calc->m_endDate.m_dt.year,
					 calc->m_endDate.m_dt.month,
					 calc->m_endDate.m_dt.day, 0, 0, 0, 0);
	paf::datetime::DateTime oneMonth(0, 1, 0, 0, 0, 0, 0);

	paf::datetime::DateTime cur = startBound;
	int seen = 0;
	while (cur.m_year <= endBound.m_year) {
		paf::datetime::DateTime monthKey(cur.m_year, cur.m_month, 0, 0, 0, 0, 0);
		int monthCount = (int)CountMonthOrDaySchedules(db, monthKey, query);
		if (monthCount != 0) {
			int nextSeen = seen + monthCount;
			if (offset >= seen && offset < nextSeen) {
				CalendarDateTimeList slice;
				int take = (remaining < monthCount) ? remaining : monthCount;
				CollectMonthScheduleDatesSlice(db, monthKey, offset - seen,
							       take, query, slice);
				query.dateTimes.MergeFrom(slice, 0, 0);
				int added = (int)slice.GetCount();
				offset += added;
				remaining -= added;
				if (remaining == 0)
					break;
			}
			seen = nextSeen;
		}
		cur = cur + oneMonth;
	}
	return true;
}

bool ScheduleDaoSql::SearchAllScheduleDatesIndex(CalendarScheduleQuery &query)
{
	query.dateTimes.Clear();
	paf::common::SharedPtr<CalendarDbHandle> db =
		CalendarDbConnectionPool::Instance()->AcquireHandle(0);
	if (db.get() == NULL)
		return false;

	CalendarScheduleMap tempMap;
	paf::datetime::DateTime monthKey(query.startDateTime.year, query.startDateTime.month,
					 0, 0, 0, 0, 0);
	if (query.startDateTime.day != 0) {
		paf::rtc::DateTime localRtc;
		CalDateTimeConvertTz(query.startDateTime, -1, 122, localRtc, -1);
		monthKey.m_year = localRtc.year;
		monthKey.m_month = localRtc.month;
	}
	if (monthKey.m_year == 0) {
		paf::datetime::DateTime now = paf::datetime::DateTime::Now();
		monthKey = paf::datetime::DateTime(now.m_year, now.m_month, 0, 0, 0, 0, 0);
	}

	CalendarScheduleQuery workQuery(query);
	workQuery.searchFieldMask = 0;
	workQuery.filterMode = 0;
	if (!QuerySearchIndexSchedules(db, monthKey, workQuery, tempMap))
		return false;
	CollectScheduleDates(tempMap, query.dateTimes);
	return true;
}

bool ScheduleDaoSql::SearchAllScheduleDate(CalendarScheduleQuery &query)
{
	CalendarPerfTimer timer("SearchAllScheduleDate");
	if (query.calendarIds.size() == 0)
		return true;
	if (query.queryMode == 4 || query.queryMode == 5)
		return SearchAllScheduleDatesIndex(query);
	return SearchAllScheduleDatesStandard(query);
}

bool ScheduleDaoSql::SearchAllScheduleDateCountStandard(CalendarScheduleQuery &query)
{
	query.favoriteFilter = 0;
	if (query.calendarIds.size() == 0)
		return true;

	paf::common::SharedPtr<CalendarDbHandle> db =
		CalendarDbConnectionPool::Instance()->AcquireHandle(0);
	if (db.get() == NULL)
		return false;

	CalendarDateCalc *calc = CalendarUtilityFactory::Instance()->GetDateCalc();
	paf::datetime::DateTime startBound(calc->m_startDate.m_dt.year,
					   calc->m_startDate.m_dt.month,
					   calc->m_startDate.m_dt.day, 0, 0, 0, 0);
	paf::datetime::DateTime endBound(calc->m_endDate.m_dt.year,
					 calc->m_endDate.m_dt.month,
					 calc->m_endDate.m_dt.day, 0, 0, 0, 0);
	paf::datetime::DateTime oneMonth(0, 1, 0, 0, 0, 0, 0);

	paf::datetime::DateTime cur = startBound;
	unsigned int total = 0;
	while (cur.m_year <= endBound.m_year) {
		paf::datetime::DateTime monthKey(cur.m_year, cur.m_month, 0, 0, 0, 0, 0);
		total += CountMonthOrDaySchedules(db, monthKey, query);
		cur = cur + oneMonth;
	}
	query.favoriteFilter = (int32_t)total;
	return true;
}

bool ScheduleDaoSql::SearchAllScheduleDateCount(CalendarScheduleQuery &query)
{
	CalendarPerfTimer timer("SearchAllScheduleDateCount");
	query.favoriteFilter = 0;
	if (query.calendarIds.size() == 0)
		return true;
	if (query.queryMode == 4 || query.queryMode == 5) {
		query.searchFieldMask = 0;
		query.filterMode = 0;
		query.favoriteFilter = 0;
		bool ok = SearchAllScheduleDatesIndex(query);
		query.favoriteFilter = (int32_t)query.dateTimes.GetCount();
		return ok;
	}
	return SearchAllScheduleDateCountStandard(query);
}

bool ScheduleDaoSql::QueryDayOrMonthSchedules(const CalendarScheduleQuery &query,
					      CalendarScheduleMap &outMap)
{
	paf::common::SharedPtr<CalendarDbHandle> db =
		CalendarDbConnectionPool::Instance()->AcquireHandle(0);
	if (db.get() == NULL)
		return false;

	paf::datetime::DateTime targetDt(query.startDateTime.year, query.startDateTime.month,
					 query.startDateTime.day, query.startDateTime.hour,
					 query.startDateTime.minute, 0, 0);

	CalendarScheduleQuery workQuery(query);
	workQuery.searchFieldMask = 0;
	workQuery.filterMode = 0;

	CalendarScheduleMap collected;
	ExpandRecurrenceForMonthOrDay(db, targetDt, workQuery, collected);
	QuerySchedulesForMonthOrDay(db, targetDt, workQuery, collected);
	FilterAllDayBoundary(collected, targetDt, query.filterStrideAllDay);

	if (query.subQueryStage != 0) {
		CalendarScheduleMap filtered;
		for (CalendarScheduleMap::Iterator it = collected.Begin();
		     it != collected.End(); ++it) {
			CalendarSchedulePtr sched = *it;
			if (MatchesSubQueryStage(query, sched))
				filtered.AddSchedule(sched);
		}
		outMap.CopyRange(filtered, (unsigned int)query.searchFieldMask,
				 (unsigned int)query.filterMode);
	} else {
		outMap.CopyRange(collected, (unsigned int)query.searchFieldMask,
				 (unsigned int)query.filterMode);
	}
	outMap.m_flags = (uint32_t)query.searchFieldMask;
	return true;
}

bool ScheduleDaoSql::QueryDayOrMonthDateCounts(CalendarScheduleQuery &query)
{
	query.dateTimes.Clear();
	if (query.calendarIds.size() == 0)
		return true;

	paf::common::SharedPtr<CalendarDbHandle> db =
		CalendarDbConnectionPool::Instance()->AcquireHandle(0);
	if (db.get() == NULL)
		return false;

	paf::datetime::DateTime targetDt(query.startDateTime.year, query.startDateTime.month,
					 query.startDateTime.day, query.startDateTime.hour,
					 query.startDateTime.minute, 0, 0);
	CalendarScheduleMap collected;
	ExpandRecurrenceForMonthOrDay(db, targetDt, query, collected);
	int directCount = QuerySchedulesForMonthOrDay(db, targetDt, query, collected);

	if (query.sortOrder == 5) {
		query.favoriteFilter = directCount + (int)collected.GetTotalCount();
		return true;
	}

	if (collected.GetTotalCount() != 0) {
		FilterAllDayBoundary(collected, targetDt, true);
		paf::datetime::DateTime keyDt(0, 0, 0, 0, 0, 0, 0);
		if (targetDt.m_day != 0) {
			keyDt = paf::datetime::DateTime(m_queryStart.year, m_queryStart.month,
							m_queryStart.day, 0, 0, 0, 0);
		} else {
			keyDt = paf::datetime::DateTime(targetDt.m_year, targetDt.m_month,
							0, 0, 0, 0, 0);
		}

		if (query.subQueryStage != 0) {
			int matched = 0;
			for (CalendarScheduleMap::Iterator it = collected.Begin();
			     it != collected.End(); ++it) {
				if (MatchesSubQueryStage(query, *it))
					++matched;
			}
			if (matched != 0)
				query.dateTimes.AddOrIncrement(keyDt, matched);
		} else {
			query.dateTimes.AddOrIncrement(keyDt, (int)collected.GetTotalCount());
		}
	}
	return true;
}

bool ScheduleDaoSql::QueryDayOrMonthHasAny(CalendarScheduleQuery &query)
{
	if (query.calendarIds.size() == 0) {
		query.favoriteFilter = 0;
		return true;
	}

	paf::common::SharedPtr<CalendarDbHandle> db =
		CalendarDbConnectionPool::Instance()->AcquireHandle(0);
	if (db.get() == NULL)
		return false;

	paf::datetime::DateTime targetDt(query.startDateTime.year, query.startDateTime.month,
					 query.startDateTime.day, query.startDateTime.hour,
					 query.startDateTime.minute, 0, 0);
	unsigned int cnt = CountMonthOrDaySchedules(db, targetDt, query);
	query.favoriteFilter = (cnt != 0) ? 1 : 0;
	return true;
}

bool ScheduleDaoSql::DispatchPreparedQuery(CalendarScheduleQuery &query,
					   CalendarScheduleMap &outMap)
{
	bool fetched = false;
	switch (query.queryMode) {
	case 0:
		if (query.recurrenceMode != 0)
			return true;
		if (query.sortOrder == 3)
			return SearchAllScheduleDateCount(query);
		if (query.sortOrder == 4)
			return SearchAllScheduleDate(query);
		return false;
	case 1:
		if (query.sortOrder == 3)
			return QueryDayOrMonthHasAny(query);
		if (query.sortOrder == 4 || query.sortOrder == 5)
			return QueryDayOrMonthDateCounts(query);
		if (query.sortOrder == 0)
			fetched = GetScheduleByDateRange(query, outMap);
		else
			fetched = QueryDayOrMonthSchedules(query, outMap);
		break;
	case 4:
	case 5:
		switch (query.sortOrder) {
		case 1:
		case 2:
			fetched = QuerySearchIndexByQuery(query, outMap);
			FilterMapByKeyword(query, outMap);
			break;
		case 3:
			return SearchAllScheduleDateCount(query);
		case 4:
			return SearchAllScheduleDate(query);
		default:
			return true;
		}
		break;
	case 7:
		fetched = GetSchedulesLimited(query, outMap);
		break;
	case 8:
		fetched = GetRecurrenceMasterByUid(query, outMap);
		break;
	default:
		return true;
	}

	if (fetched) {
		PopulateScheduleAlarms(outMap, query);
		PopulateScheduleFriends(outMap, query);
		PopulateScheduleEventImages(outMap, query);
	}
	return true;
}

bool ScheduleDaoSql::PrepareQueryContext(const CalendarScheduleQuery &query)
{
	m_queryStart = query.startDateTime;
	m_queryEnd = query.endDateTime;
	m_mutex.Lock();
	m_tableNameCache.clear();
	m_mutex.Unlock();
	return true;
}

/* Slot 10 (+0x28): 0x810a24d0 */
int ScheduleDaoSql::PrepareQuery(CalendarScheduleQuery *query, void *outResult)
{
	if (!PrepareQueryContext(*query))
		return (int)0x80108601u;

	if (query->startDateTime.day != 0 &&
	    query->startDateTime.month != 0 &&
	    query->startDateTime.year != 0)
		query->ConvertRangeToLocal();

	if (query->startDateTime.day == 0) {
		query->startDateTime.hour = 0;
		query->startDateTime.minute = 0;
		query->startDateTime.second = 0;
		query->startDateTime.microsecond = 0;
	}

	CalendarScheduleMap *outMap = static_cast<CalendarScheduleMap *>(outResult);
	if (!DispatchPreparedQuery(*query, *outMap))
		return (int)0x80108601u;
	ClearTableNameCache();
	return 0;
}

/* [176] 0x810a2532 */
int ScheduleDaoSql::QueryRecurrenceSchedulesVecDirect(CalendarScheduleVec &outSchedules,
						      const CalendarScheduleQuery &query)
{
	paf::common::SharedPtr<CalendarDbHandle> db = CalendarDbConnectionPool::Instance()->AcquireHandle(0);
	return QueryRecurrenceSchedulesVec(db, outSchedules, query);
}

/* [177] 0x810a263c */
int ScheduleDaoSql::QueryAllMonthlySchedulesDirect(const CalendarScheduleQuery &query,
						   CalendarScheduleVec &outSchedules)
{
	paf::common::SharedPtr<CalendarDbHandle> db = CalendarDbConnectionPool::Instance()->AcquireHandle(0);
	return QueryAllMonthlySchedules(db, query, outSchedules);
}

/* [178] 0x810a2746 */
int ScheduleDaoSql::ExpandRecurrenceToVecInDb(paf::common::SharedPtr<CalendarDbHandle> db,
					      CalendarScheduleVec &outSchedules,
					      const CalendarScheduleQuery &query)
{
	CalendarScheduleVec masters;
	paf::string tableName("tbl_calendar_recurrence_schedule");
	paf::string sql("");
	int ret = BuildRecurrenceSelectSql(query, tableName, sql);
	if (ret == 0) {
		dbutil::RowidResult res;
		ret = db->Execute(sql, 0, NULL, &res, 0, 0);
		if (ret == 0) {
			int rowCount = static_cast<int>(res.m_rowids.size());
			for (int i = 0; i < rowCount; ++i) {
				CalendarSchedule sched(false);
				ret = ReadScheduleRow(res, kRecurrenceFullCols, 25, i, sched);
				if (ret == 0) {
					sched.NormalizeTimeZone(122);
					masters.push_back(sched);
				}
			}
		}
	}

	int32_t maxPreRange = 0;
	if (!query.includeRecurrenceMaster) {
		paf::rtc::DateTime localStart;
		paf::rtc::DateTime localEnd;
		if (CalDateTimeConvertTz(query.startDateTime, -1, 122, localStart, -1) != 0)
			return (int)0x80108601u;
		ret = CalDateTimeConvertTz(query.endDateTime, -1, 122, localEnd, -1);
		if (ret != 0)
			return (int)0x80108601u;

		paf::rtc::DateTime startDay = localStart;
		startDay.hour = 0;
		startDay.minute = 0;
		startDay.second = 0;
		startDay.microsecond = 0;

		paf::rtc::DateTime endDay = localEnd;
		endDay.hour = 0;
		endDay.minute = 0;
		endDay.second = 0;
		endDay.microsecond = 0;

		paf::rtc::Tick startTick = 0;
		paf::rtc::Tick endTick = 0;
		paf::rtc::ConvertDateTimeToTick(&startDay, &startTick);
		paf::rtc::ConvertDateTimeToTick(&endDay, &endTick);
		uint64_t diffSec = (endTick - startTick) / 1000000ULL;
		int32_t days = static_cast<int32_t>(diffSec / 86400ULL);
		if (localEnd.hour != 0 || localEnd.minute != 0)
			++days;
		maxPreRange = days;
	}

	for (CalendarScheduleVec::iterator it = masters.begin(); it != masters.end(); ++it) {
		CalendarScheduleMap exceptions;
		CalendarScheduleQuery exQuery = query;
		exQuery.queryMode = 2;
		exQuery.sortOrder = 1;
		exQuery.filterSchedules.push_back(*it);

		paf::rtc::DateTime prevMonth = query.startDateTime;
		if (prevMonth.month == 1) {
			prevMonth.month = 12;
			--prevMonth.year;
		} else {
			--prevMonth.month;
		}

		paf::rtc::DateTime nextMonth = query.startDateTime;
		if (nextMonth.month == 12) {
			nextMonth.month = 1;
			++nextMonth.year;
		} else {
			++nextMonth.month;
		}

		QueryExceptionsAcrossMonths(db, prevMonth, nextMonth, exQuery, exceptions);

		CalendarRecurrenceExpander expander(&outSchedules, &exceptions,
						    query.recurrenceExpandMode, maxPreRange);
		CalendarSchedule expandedSched(false);
		(void)expandedSched;
		expander.m_master = ScheduleRowMapper::Instance()->CloneSchedulePtr(*it);

		expander.m_startTime.year = query.startDateTime.year;
		expander.m_startTime.month = query.startDateTime.month;
		expander.m_startTime.day = query.startDateTime.day;
		expander.m_startTime.hour = query.startDateTime.hour;
		expander.m_startTime.minute = query.startDateTime.minute;
		expander.m_startTime.second = query.startDateTime.second;
		expander.m_startTime.is_date = 0;
		expander.m_startTime.is_utc = 1;
		expander.m_startTime.is_daylight = 0;
		expander.m_startTime.zone = NULL;

		expander.m_endTime.year = query.endDateTime.year;
		expander.m_endTime.month = query.endDateTime.month;
		expander.m_endTime.day = query.endDateTime.day;
		expander.m_endTime.hour = 0;
		expander.m_endTime.minute = 0;
		expander.m_endTime.second = 0;
		expander.m_endTime.is_date = 0;
		expander.m_endTime.is_utc = 1;
		expander.m_endTime.is_daylight = 0;
		expander.m_endTime.zone = NULL;

		expander.m_query = query;
		expander.Expand(0);
	}
	return ret;
}

/* [179] 0x810a334e */
int ScheduleDaoSql::ExpandRecurrenceToVec(CalendarScheduleVec &outSchedules,
					  const CalendarScheduleQuery &query)
{
	paf::common::SharedPtr<CalendarDbHandle> db = CalendarDbConnectionPool::Instance()->AcquireHandle(0);
	return ExpandRecurrenceToVecInDb(db, outSchedules, query);
}

/* [180] 0x810a3458 */
int ScheduleDaoSql::QueryMonthlyRangeToVecInDb(paf::common::SharedPtr<CalendarDbHandle> db,
					       CalendarScheduleVec &outSchedules,
					       const CalendarScheduleQuery &query)
{
	int ret = 0;
	if (query.endDateTime.month == 0)
		return 0;

	for (uint16_t year = query.startDateTime.year; year <= query.endDateTime.year; ++year) {
		uint16_t startMonth = (year == query.startDateTime.year) ? query.startDateTime.month : 1;
		uint16_t endMonth = (year == query.endDateTime.year) ? query.endDateTime.month : 12;
		for (uint16_t month = startMonth; month <= endMonth; ++month) {
			paf::string tableName("");
			ret = FormatMonthlyTableName(year, month, tableName);
			bool exists = false;
			int chk = CheckTableExists(db, tableName, &exists);
			if (chk == 0 && exists) {
				paf::string sql("");
				ret = BuildMonthlySelectSql(query, tableName, sql);
				if (ret == 0) {
					dbutil::RowidResult res;
					ret = db->Execute(sql, 0, NULL, &res, 0, 0);
					if (ret == 0) {
						int rowCount = static_cast<int>(res.m_rowids.size());
						for (int i = 0; i < rowCount; ++i) {
							CalendarSchedule sched(false);
							ret = ReadScheduleRow(res, kMonthlyFullCols, 22, i, sched);
							if (ret == 0)
								outSchedules.push_back(sched);
						}
					}
				}
			}
		}
	}
	return ret;
}

/* [181] 0x810a37f2 */
int ScheduleDaoSql::QueryMonthlyRangeToVec(CalendarScheduleVec &outSchedules,
					   const CalendarScheduleQuery &query)
{
	paf::common::SharedPtr<CalendarDbHandle> db = CalendarDbConnectionPool::Instance()->AcquireHandle(0);
	return QueryMonthlyRangeToVecInDb(db, outSchedules, query);
}

/* [182] 0x810a38fc */
int ScheduleDaoSql::QueryStrideSchedulesDirect(const CalendarScheduleQuery &query,
					       CalendarScheduleVec &outSchedules)
{
	paf::common::SharedPtr<CalendarDbHandle> db = CalendarDbConnectionPool::Instance()->AcquireHandle(0);
	return QueryStrideSchedules(db, query, outSchedules);
}

/* [183] 0x810a3a06 - Slot 11 */
int ScheduleDaoSql::QueryByDate(const CalendarDateCalcItem *dateItem,
				CalendarScheduleVec *outSchedules,
				CalendarScheduleQuery *query)
{
	query->startDateTime = dateItem->m_dt;
	int ret = 0;

	if (query->queryMode == 1) {
		if (query->recurrenceMode == 0) {
			QueryStrideSchedulesDirect(*query, *outSchedules);
			query->endDateTime = query->startDateTime;
			++query->endDateTime.month;
			if (query->endDateTime.month > 12) {
				query->endDateTime.month = 1;
				++query->endDateTime.year;
			}
			paf::rtc::DateTime oneDay;
			CalDateTimeInitZero(oneDay);
			oneDay.day = 1;
			paf::rtc::DateTime adjEnd;
			if (CalDateTimeAddDuration(query->endDateTime, true, oneDay, adjEnd) == 0)
				query->endDateTime = adjEnd;

			query->subQueryStage = 1;
			QueryMonthlyRangeToVec(*outSchedules, *query);

			paf::rtc::DateTime oneDay2;
			CalDateTimeInitZero(oneDay2);
			oneDay2.day = 1;
			paf::rtc::DateTime adjEnd2;
			if (CalDateTimeAddDuration(query->endDateTime, true, oneDay2, adjEnd2) == 0)
				query->endDateTime = adjEnd2;

			query->ConvertRangeToLocal();
			query->subQueryStage = 4;
			ret = QueryMonthlyRangeToVec(*outSchedules, *query);
			for (unsigned int i = 0; i < outSchedules->size(); ++i)
				(*outSchedules)[i].NormalizeTimeZone(122);
		} else if (query->recurrenceMode == 1) {
			ret = ExpandRecurrenceToVec(*outSchedules, *query);
		}
	} else if (query->queryMode == 2 || query->queryMode == 3) {
		if (query->recurrenceMode == 0) {
			ret = QueryAllMonthlySchedulesDirect(*query, *outSchedules);
			for (unsigned int i = 0; i < outSchedules->size(); ++i)
				(*outSchedules)[i].NormalizeTimeZone(122);
		} else if (query->recurrenceMode == 1) {
			ret = ExpandRecurrenceToVec(*outSchedules, *query);
		} else if (query->recurrenceMode == 2) {
			ret = QueryAllMonthlySchedulesDirect(*query, *outSchedules);
			for (unsigned int i = 0; i < outSchedules->size(); ++i)
				(*outSchedules)[i].NormalizeTimeZone(122);
			if (ret == 0)
				ret = QueryRecurrenceSchedulesVecDirect(*outSchedules, *query);
		}
	}
	return ret;
}

/* [184] 0x810a3c2c */
int ScheduleDaoSql::CleanupExpiredNewSearch(const paf::string &cutoffCompact)
{
	paf::string tableName("tbl_calendar_new_search");
	paf::common::SharedPtr<CalendarDbHandle> db = CalendarDbConnectionPool::Instance()->AcquireHandle(1);
	int ret = CalWaitForWriteAccess(db);
	if (ret != 0)
		return ret;
	ret = CalBeginWriteTxWithTimeout(db, 1, 100000000);
	if (ret != 0)
		return ret;

	paf::string sqlCutoff = CalFormatCompactToSql(cutoffCompact);
	paf::string sql("");
	sql.append("DELETE FROM ");
	sql.append(tableName);

	paf::vector<paf::string> vals;
	vals.push_back(sqlCutoff);

	sql.append(kSqlWhere);
	paf::string colName("last_updated_date");
	paf::string opStr("<");
	ret = AppendOrConditionList(colName, opStr, vals, sql);
	if (ret == 0)
		ret = db->Execute(sql, 0, NULL, NULL, 0, 0);
	if (db.get() != NULL)
		db->Commit();
	return ret;
}

/* [185] 0x810a4200 - Slot 17 */
int ScheduleDaoSql::ResetQueryState(const paf::string *cutoffCompact)
{
	return CleanupExpiredNewSearch(*cutoffCompact);
}

/* [186] 0x810a4208 */
void ScheduleDaoSql::ParseSqlDateTimeToLocal(const paf::string &sqlStr,
					     paf::datetime::DateTime &outDt)
{
	paf::rtc::DateTime rtcDt;
	if (sqlStr.size() > 10) {
		paf::string compact = CalParseSqlToCompact(sqlStr);
		paf::rtc::DateTime utcDt;
		CalParseCompactDateTime(compact, utcDt);
		CalDateTimeConvertTz(utcDt, -1, 122, rtcDt, -1);
	} else {
		paf::string compact = CalParseSqlToCompact(sqlStr);
		CalParseCompactDateTime(compact, rtcDt);
	}
	outDt.m_year = rtcDt.year;
	outDt.m_month = rtcDt.month;
	outDt.m_day = rtcDt.day;
	outDt.m_hour = rtcDt.hour;
	outDt.m_minute = rtcDt.minute;
	outDt.m_second = rtcDt.second;
	outDt.m_microsecond = rtcDt.microsecond;
}

/* [187] 0x810a42fe */
void ScheduleDaoSql::CollectDayColorsFromResult(dbutil::RowidResult &result,
						const CalendarDayQueryParam &param,
						CalendarDayColorMap &outColorMap)
{
	int rowCount = static_cast<int>(result.m_rowids.size());
	CalendarDayPrioritySet unusedSet;
	for (int i = 0; i < rowCount; ++i) {
		int64_t rowid = result.GetRowid(i);
		paf::string colList;
		colList.append("start_time");
		colList.append(", ");
		colList.append("tzid");
		colList.append(", ");
		colList.append("calendar_id");
		dbutil::RefPtr<dbutil::Record> rec;
		if (result.OpenRecord(rowid, colList, &rec) != 0)
			break;

		dbutil::Value val;
		rec->GetValue(paf::string("start_time"), &val);
		const char *startRaw = CalValidateStrLen(val.data.text, 0x40u);
		paf::string startStr(startRaw != NULL ? startRaw : "");

		int calRet = rec->GetValue(paf::string("calendar_id"), &val);
		if (calRet != 0)
			break;
		int64_t calId = val.data.integer;

		paf::datetime::DateTime evDt(0, 0, 0, 0, 0, 0, 0);
		ParseSqlDateTimeToLocal(startStr, evDt);
		paf::datetime::DateTime paramStart(param.m_startDate.year,
						   param.m_startDate.month,
						   param.m_startDate.day, 0, 0, 0, 0);
		if (!(evDt < paramStart))
			outColorMap.AddDayCalendar(evDt, calId);
	}
}

/* [188] 0x810a46e8 */
bool ScheduleDaoSql::QueryMonthlyDayColors(paf::common::SharedPtr<CalendarDbHandle> db,
					   const CalendarDayQueryParam &param,
					   dbutil::RowidResult &outResult, bool isAllDay)
{
	if (param.GetCalendarCount() == 0)
		return false;

	paf::datetime::DateTime monthDt(param.m_startDate.year, param.m_startDate.month,
					param.m_startDate.day, 0, 0, 0, 0);
	paf::string tableName = FindCachedMonthlyTable(db, monthDt);
	if (tableName.size() == 0)
		return false;

	paf::string startSql = CalFormatCompactToSql(CalFormatRtcDateTime(param.m_startDate, isAllDay));
	paf::string endSql = CalFormatCompactToSql(CalFormatRtcDateTime(param.m_endDate, isAllDay));

	paf::string sql("SELECT rowid, ");
	sql.append("schedule_id");
	sql.append(", ");
	sql.append("start_time");
	sql.append(", ");
	sql.append("tzid");
	sql.append(", ");
	sql.append("calendar_id");
	sql.append(kSqlFrom);
	sql.append(tableName);
	sql.append(kSqlWhere);
	sql.append("( LENGTH ( ");
	sql.append("start_time");
	sql.append(" ) ");
	if (isAllDay)
		sql.append("<= 10 )");
	else
		sql.append("> 10 )");
	sql.append(kSqlAnd);
	sql.append("( ");
	sql.append("start_time");
	sql.append(kSqlBetween);
	sql.append("'");
	sql.append(startSql);
	sql.append("'");
	sql.append(kSqlAnd);
	sql.append("'");
	sql.append(endSql);
	sql.append("'");
	sql.append(" )");
	sql.append(kSqlAnd);

	paf::vector<uint16_t> calIds;
	param.GetSortedCalendarIds(calIds);
	paf::string calClause;
	BuildCalendarIdInClause(calIds, calClause);
	sql.append(calClause);

	sql.append(kSqlGroupBy);
	sql.append("start_time");
	sql.append(", ");
	sql.append("calendar_id");
	AppendOrderByAscClause("start_time", sql);

	return db->Execute(sql, 0, NULL, &outResult, 0, 0) == 0;
}

/* [189] 0x810a561a */
bool ScheduleDaoSql::CollectMonthlyDayColors(paf::common::SharedPtr<CalendarDbHandle> db,
					     const CalendarDayQueryParam &param,
					     CalendarDayColorMap &outColorMap, bool isAllDay)
{
	paf::rtc::DateTime rangeStart;
	paf::rtc::DateTime rangeEnd;
	if (isAllDay) {
		rangeStart = param.m_startDate;
		rangeEnd = param.m_endDate;
	} else {
		CalDateTimeConvertTz(param.m_startDate, 122, -1, rangeStart, -1);
		CalDateTimeConvertTz(param.m_endDate, 122, -1, rangeEnd, -1);
	}

	paf::datetime::DateTime curMonth(rangeStart.year, rangeStart.month, 1, 0, 0, 0, 0);
	paf::datetime::DateTime endMonth(rangeEnd.year, rangeEnd.month, 1, 0, 0, 0, 0);
	paf::datetime::DateTime oneMonth(0, 1, 0, 0, 0, 0, 0);
	endMonth = endMonth + oneMonth;

	CalendarDayQueryParam monthParam = param;
	while (curMonth < endMonth) {
		if (curMonth.m_year == rangeStart.year && curMonth.m_month == rangeStart.month) {
			monthParam.m_startDate = rangeStart;
		} else {
			monthParam.m_startDate.year = curMonth.m_year;
			monthParam.m_startDate.month = curMonth.m_month;
			monthParam.m_startDate.day = 1;
			monthParam.m_startDate.hour = 0;
			monthParam.m_startDate.minute = 0;
			monthParam.m_startDate.second = 0;
			monthParam.m_startDate.microsecond = 0;
		}

		if (curMonth.m_year == rangeEnd.year && curMonth.m_month == rangeEnd.month) {
			monthParam.m_endDate = rangeEnd;
		} else {
			monthParam.m_endDate.year = curMonth.m_year;
			monthParam.m_endDate.month = curMonth.m_month;
			monthParam.m_endDate.day = static_cast<uint16_t>(
				paf::rtc::GetDaysInMonth(curMonth.m_year, curMonth.m_month));
			monthParam.m_endDate.hour = 23;
			monthParam.m_endDate.minute = 59;
			monthParam.m_endDate.second = 59;
			monthParam.m_endDate.microsecond = 59;
		}

		dbutil::RowidResult res;
		QueryMonthlyDayColors(db, monthParam, res, isAllDay);
		CollectDayColorsFromResult(res, param, outColorMap);

		paf::datetime::DateTime step(0, 1, 0, 0, 0, 0, 0);
		curMonth = curMonth + step;
	}
	return true;
}

/* [190] 0x810a590a */
void ScheduleDaoSql::CollectStrideDayColorsFromResult(dbutil::RowidResult &result,
						      const CalendarDayQueryParam &param,
						      CalendarDayColorMap &outColorMap)
{
	int rowCount = static_cast<int>(result.m_rowids.size());
	for (int i = 0; i < rowCount; ++i) {
		int64_t rowid = result.GetRowid(i);
		paf::string colList;
		colList.append("start_time");
		colList.append(", ");
		colList.append("end_time");
		colList.append(", ");
		colList.append("tzid");
		colList.append(", ");
		colList.append("calendar_id");
		dbutil::RefPtr<dbutil::Record> rec;
		if (result.OpenRecord(rowid, colList, &rec) != 0)
			break;

		dbutil::Value val;
		rec->GetValue(paf::string("start_time"), &val);
		const char *startRaw = CalValidateStrLen(val.data.text, 0x40u);
		paf::string startStr(startRaw != NULL ? startRaw : "");

		rec->GetValue(paf::string("end_time"), &val);
		const char *endRaw = CalValidateStrLen(val.data.text, 0x40u);
		paf::string endStr(endRaw != NULL ? endRaw : "");

		if (rec->GetValue(paf::string("calendar_id"), &val) != 0)
			break;
		int64_t calId = val.data.integer;

		paf::datetime::DateTime evStart(0, 0, 0, 0, 0, 0, 0);
		ParseSqlDateTimeToLocal(startStr, evStart);
		paf::datetime::DateTime evEnd(0, 0, 0, 0, 0, 0, 0);
		ParseSqlDateTimeToLocal(endStr, evEnd);

		paf::datetime::DateTime rangeStart(param.m_startDate.year,
						   param.m_startDate.month,
						   param.m_startDate.day, 0, 0, 0, 0);
		paf::datetime::DateTime rangeEnd(param.m_endDate.year,
						 param.m_endDate.month,
						 param.m_endDate.day,
						 param.m_endDate.hour,
						 param.m_endDate.minute,
						 param.m_endDate.second, 0);

		if (!(evEnd < rangeStart) && !(rangeEnd < evStart)) {
			if (evStart < rangeStart)
				evStart = rangeStart;
			if (rangeEnd < evEnd)
				evEnd = rangeEnd;
			outColorMap.AddDateRangeCalendar(evStart, evEnd, calId);
		}
	}
}

/* [191] 0x810a5eca */
bool ScheduleDaoSql::QueryStrideDetailsByUids(paf::common::SharedPtr<CalendarDbHandle> db,
					      const CalendarDayQueryParam &param,
					      const paf::string &tableName,
					      const paf::vector<paf::string> &uids,
					      dbutil::RowidResult &outResult)
{
	if (uids.size() == 0 || tableName.size() == 0)
		return false;

	paf::string sql("SELECT rowid, ");
	sql.append("schedule_id");
	sql.append(", ");
	sql.append("start_time");
	sql.append(", ");
	sql.append("end_time");
	sql.append(", ");
	sql.append("tzid");
	sql.append(", ");
	sql.append("calendar_id");
	sql.append(", ");
	sql.append("uid");
	sql.append(kSqlFrom);
	sql.append(tableName);
	sql.append(kSqlWhere);
	sql.append("( ");

	for (unsigned int i = 0; i < uids.size(); ++i) {
		if (i > 0)
			sql.append(kSqlOr);
		sql.append("uid");
		sql.append(" = '");
		sql.append(uids[i]);
		sql.append("'");
	}
	sql.append(" )");
	sql.append(kSqlAnd);

	paf::vector<uint16_t> calIds;
	param.GetSortedCalendarIds(calIds);
	paf::string calClause;
	BuildCalendarIdInClause(calIds, calClause);
	sql.append(calClause);

	AppendOrderByAscClause("start_time", sql);
	return db->Execute(sql, 0, NULL, &outResult, 0, 0) == 0;
}

/* [192] 0x810a67fa */
bool ScheduleDaoSql::CollectStrideDetailsForTable(paf::common::SharedPtr<CalendarDbHandle> db,
						  const CalendarDayQueryParam &param,
						  const paf::string &tableName,
						  const paf::vector<paf::string> &uids,
						  CalendarDayColorMap &outColorMap)
{
	dbutil::RowidResult res;
	QueryStrideDetailsByUids(db, param, tableName, uids, res);
	CollectStrideDayColorsFromResult(res, param, outColorMap);
	return true;
}

/* [193] 0x810a68de */
void ScheduleDaoSql::CollectStrideDateUidPairs(
	dbutil::RowidResult &result,
	paf::vector<paf::pair<paf::datetime::DateTime, paf::string> > &outPairs)
{
	int rowCount = static_cast<int>(result.m_rowids.size());
	for (int i = 0; i < rowCount; ++i) {
		int64_t rowid = result.GetRowid(i);
		paf::string colList;
		colList.append("uid");
		colList.append(", ");
		colList.append("start_time");
		dbutil::RefPtr<dbutil::Record> rec;
		if (result.OpenRecord(rowid, colList, &rec) != 0)
			break;

		dbutil::Value val;
		rec->GetValue(paf::string("uid"), &val);
		const char *uidRaw = CalValidateStrLen(val.data.text, 0x400u);
		paf::string uidStr(uidRaw != NULL ? uidRaw : "");

		int stRet = rec->GetValue(paf::string("start_time"), &val);
		const char *stRaw = CalValidateStrLen(val.data.text, 0x40u);
		paf::string stStr(stRaw != NULL ? stRaw : "");
		if (stRet != 0)
			break;

		paf::datetime::DateTime dt(0, 0, 0, 0, 0, 0, 0);
		paf::string compact = CalParseSqlToCompact(stStr);
		paf::rtc::DateTime rtcDt;
		CalParseCompactDateTime(compact, rtcDt);
		dt.m_year = rtcDt.year;
		dt.m_month = rtcDt.month;
		dt.m_day = rtcDt.day;

		outPairs.push_back(paf::pair<paf::datetime::DateTime, paf::string>(dt, uidStr));
	}
}

/* [194] 0x810a6cce */
bool ScheduleDaoSql::QueryStrideDateRangeResult(paf::common::SharedPtr<CalendarDbHandle> db,
						const paf::rtc::DateTime &startDt,
						const paf::rtc::DateTime &endDt,
						dbutil::RowidResult &outResult)
{
	paf::rtc::DateTime utcStart;
	paf::rtc::DateTime utcEnd;
	CalDateTimeConvertTz(startDt, 122, -1, utcStart, -1);
	CalDateTimeConvertTz(endDt, 122, -1, utcEnd, -1);

	paf::string startSql;
	if (CalRtcDateTimeLess(startDt, utcStart))
		startSql = CalFormatCompactToSql(CalFormatRtcDateTime(startDt, false));
	else
		startSql = CalFormatCompactToSql(CalFormatRtcDateTime(utcStart, false));

	paf::string endSql;
	if (CalRtcDateTimeLess(endDt, utcEnd))
		endSql = CalFormatCompactToSql(CalFormatRtcDateTime(utcEnd, false));
	else
		endSql = CalFormatCompactToSql(CalFormatRtcDateTime(endDt, false));

	paf::string sql("SELECT rowid, ");
	sql.append("id");
	sql.append(",");
	sql.append("uid");
	sql.append(",");
	sql.append("start_time");
	sql.append(kSqlFrom);
	sql.append("tbl_stride_multi_days");
	sql.append(kSqlWhere);
	sql.append("( 10 ");
	sql.append(kSqlOpLt);
	sql.append(" ");
	sql.append(kSqlFnLength);
	sql.append("(");
	sql.append("start_time");
	sql.append(") ");
	sql.append(kSqlAnd);
	sql.append("( ");
	sql.append("( '");
	sql.append(startSql);
	sql.append("' <= ");
	sql.append("start_time");
	sql.append(kSqlAnd);
	sql.append("start_time");
	sql.append(" <= '");
	sql.append(endSql);
	sql.append("' )");
	sql.append(kSqlOr);
	sql.append("( '");
	sql.append(startSql);
	sql.append("' <= ");
	sql.append("end_time");
	sql.append(kSqlAnd);
	sql.append("end_time");
	sql.append(" <= '");
	sql.append(endSql);
	sql.append("' )");
	sql.append(kSqlOr);
	sql.append("( ");
	sql.append("start_time");
	sql.append(" <= '");
	sql.append(startSql);
	sql.append("'");
	sql.append(kSqlAnd);
	sql.append("'");
	sql.append(endSql);
	sql.append("' <= ");
	sql.append("end_time");
	sql.append(" )");
	sql.append(" )");
	sql.append(") ");
	sql.append(kSqlOr);
	sql.append("( ");
	sql.append(kSqlFnLength);
	sql.append("(");
	sql.append("start_time");
	sql.append(") ");
	sql.append(kSqlOpLe);
	sql.append(" 10");
	sql.append(kSqlAnd);

	paf::string dayStartSql = CalFormatCompactToSql(CalFormatRtcDateTime(startDt, true));
	paf::string dayEndSql = CalFormatCompactToSql(CalFormatRtcDateTime(endDt, true));
	paf::rtc::DateTime nextStart;
	paf::rtc::DateTime nextEnd;
	CalDateTimeAddDays(startDt, 1, nextStart);
	CalDateTimeAddDays(endDt, 1, nextEnd);
	paf::string nextStartSql = CalFormatCompactToSql(CalFormatRtcDateTime(nextStart, true));
	paf::string nextEndSql = CalFormatCompactToSql(CalFormatRtcDateTime(nextEnd, true));

	sql.append("( ");
	sql.append("( '");
	sql.append(dayStartSql);
	sql.append("' <= ");
	sql.append("start_time");
	sql.append(kSqlAnd);
	sql.append("start_time");
	sql.append(" <= '");
	sql.append(dayEndSql);
	sql.append("' )");
	sql.append(kSqlOr);
	sql.append("( '");
	sql.append(nextStartSql);
	sql.append("' <= ");
	sql.append("end_time");
	sql.append(kSqlAnd);
	sql.append("end_time");
	sql.append(" <= '");
	sql.append(nextEndSql);
	sql.append("' )");
	sql.append(kSqlOr);
	sql.append("( ");
	sql.append("start_time");
	sql.append(" < '");
	sql.append(dayStartSql);
	sql.append("'");
	sql.append(kSqlAnd);
	sql.append("'");
	sql.append(nextEndSql);
	sql.append("' < ");
	sql.append("end_time");
	sql.append(" )");
	sql.append(" )");
	sql.append(") ");

	AppendOrderByAscClause("start_time", sql);
	return db->Execute(sql, 0, NULL, &outResult, 0, 0) == 0;
}

/* [195] 0x810a860a */
bool ScheduleDaoSql::CollectStrideDayColors(paf::common::SharedPtr<CalendarDbHandle> db,
					    const CalendarDayQueryParam &param,
					    CalendarDayColorMap &outColorMap)
{
	dbutil::RowidResult res;
	QueryStrideDateRangeResult(db, param.m_startDate, param.m_endDate, res);

	paf::vector<paf::pair<paf::datetime::DateTime, paf::string> > pairs;
	CollectStrideDateUidPairs(res, pairs);
	if (pairs.size() == 0)
		return false;

	paf::vector<paf::string> batchUids;
	paf::string curTable = FindCachedMonthlyTable(db, pairs[0].first);
	for (unsigned int i = 0; i < pairs.size(); ++i) {
		paf::string tbl = FindCachedMonthlyTable(db, pairs[i].first);
		paf::string uid = pairs[i].second;
		if (curTable != tbl) {
			CollectStrideDetailsForTable(db, param, curTable, batchUids, outColorMap);
			curTable = tbl;
			batchUids.clear();
		}
		batchUids.push_back(uid);
	}
	if (batchUids.size() != 0)
		CollectStrideDetailsForTable(db, param, curTable, batchUids, outColorMap);
	return true;
}

/* [196] 0x810a8b20 */
bool ScheduleDaoSql::CollectRecurrenceDayColors(paf::common::SharedPtr<CalendarDbHandle> db,
						const CalendarDayQueryParam &param,
						CalendarDayColorMap &outColorMap)
{
	paf::rtc::DateTime localStart = param.m_startDate;
	paf::rtc::DateTime localEnd = param.m_endDate;
	paf::rtc::DateTime utcStart;
	paf::rtc::DateTime utcEnd;
	CalDateTimeConvertTz(localStart, 122, -1, utcStart, -1);
	CalDateTimeConvertTz(localEnd, 122, -1, utcEnd, -1);

	CalendarScheduleQuery query;
	paf::vector<uint16_t> calIds;
	param.GetSortedCalendarIds(calIds);
	query.queryMode = 0;
	query.sortOrder = 1;
	query.recurrenceMode = 0;
	query.subQueryStage = 0;
	query.startDateTime = utcStart;
	query.endDateTime = utcEnd;
	query.filterStrideAllDay = true;
	query.onlyVisibleCalendars = true;
	query.calendarIds = calIds;

	paf::datetime::DateTime nextDayDt(localEnd.year, localEnd.month, localEnd.day, 0, 0, 0, 0);
	paf::datetime::DateTime oneDay(0, 0, 1, 0, 0, 0, 0);
	nextDayDt = nextDayDt + oneDay;
	localEnd.year = nextDayDt.m_year;
	localEnd.month = nextDayDt.m_month;
	localEnd.day = nextDayDt.m_day;
	localEnd.hour = nextDayDt.m_hour;
	localEnd.minute = nextDayDt.m_minute;
	localEnd.second = nextDayDt.m_second;
	localEnd.microsecond = nextDayDt.m_microsecond;
	CalDateTimeConvertTz(localEnd, 122, -1, utcEnd, -1);

	CalendarScheduleMap masters;
	QueryRecurrenceMastersBefore(db, utcEnd, query, masters);

	CalendarScheduleMap expanded;
	ExpandRecurrenceAllTypes(db, utcStart, utcEnd, query, expanded, masters, 1008);

	for (CalendarScheduleMap::Iterator it = expanded.Begin(); it != expanded.End(); ++it) {
		uint16_t calId = (*it)->m_calendarId;
		paf::rtc::DateTime startDt;
		(*it)->GetStartDateTime(startDt);
		paf::datetime::DateTime dayDt(startDt.year, startDt.month, startDt.day, 0, 0, 0, 0);
		outColorMap.AddDayCalendar(dayDt, static_cast<int64_t>(calId));
	}
	return true;
}

/* [197] 0x810a900a - Slot 29 */
int ScheduleDaoSql::GetCalendarIdList(void *filterSpec, void *querySpec)
{
	CalendarPerfTimer timer("GetCalendarIdList");
	paf::common::SharedPtr<CalendarDbHandle> db = CalendarDbConnectionPool::Instance()->AcquireHandle(0);
	if (db.get() == NULL)
		return (int)0x80108601u;

	const CalendarDayQueryParam *srcParam =
		static_cast<const CalendarDayQueryParam *>(filterSpec);
	CalendarDayColorMap *outColorMap =
		static_cast<CalendarDayColorMap *>(querySpec);

	CalendarDayQueryParam param = *srcParam;
	if ((param.m_endDate.hour | param.m_endDate.minute | param.m_endDate.second) == 0) {
		param.m_endDate.hour = 23;
		param.m_endDate.minute = 59;
		param.m_endDate.second = 59;
		param.m_endDate.microsecond = 59;
	}

	paf::vector<CalendarColorPriority> priorities;
	param.CopyPriorities(priorities);
	outColorMap->m_priorities = priorities;

	if (param.GetCalendarCount() != 0) {
		CollectRecurrenceDayColors(db, param, *outColorMap);
		CollectStrideDayColors(db, param, *outColorMap);
		CollectMonthlyDayColors(db, param, *outColorMap, true);
		CollectMonthlyDayColors(db, param, *outColorMap, false);
	}
	return 0;
}

/* [198] 0x810a946c */
int ScheduleDaoSql::BindOperationColumnValue(dbutil::Value &val, paf::string &textBuf,
					     const CalendarScheduleOperation &op, int colId)
{
	if (colId == 61) {
		textBuf = op.uid;
		val.type = SQLITE_TEXT;
		val.data.text = textBuf.c_str();
		val.size = static_cast<int32_t>(textBuf.size());
	} else if (colId == 63) {
		val.type = SQLITE_INTEGER;
		val.data.integer = op.calendarId;
	} else if (colId == 64) {
		val.type = SQLITE_INTEGER;
		val.data.integer = op.operation;
	}
	return 0;
}

/* [199] 0x810a94ba */
int ScheduleDaoSql::BuildInsertOperationSql(paf::string &sql, dbutil::Value *values,
					    paf::string *textBufs,
					    const paf::string &tableName,
					    const CalendarScheduleOperation &op,
					    const int32_t *colIds, int colCount)
{
	sql.append("INSERT OR IGNORE INTO ");
	sql.append(tableName);
	sql.append(" (");
	for (int i = 0; i < colCount; ++i) {
		sql += kCalendarColumnSchema[colIds[i]].name;
		if (i != colCount - 1)
			sql.append(", ");
		BindOperationColumnValue(values[i], textBufs[i], op, colIds[i]);
	}
	sql.append(") values (");
	for (int i = 0; i < colCount; ++i) {
		sql.append("?");
		if (i != colCount - 1)
			sql.append(", ");
	}
	sql.append(" ) ");
	return 0;
}

/* [200] 0x810a9958 */
int ScheduleDaoSql::InsertOperationRow(paf::common::SharedPtr<CalendarDbHandle> db,
				       const CalendarScheduleOperation &op)
{
	paf::string tableName("tbl_schedule_operation_tmp");
	paf::vector<paf::string> textBufs;
	textBufs.reserve(4);
	for (int tb = 0; tb < 4; ++tb)
		textBufs.push_back(paf::string(""));
	dbutil::Value values[4];
	paf::string sql("");
	int ret = BuildInsertOperationSql(sql, values, &textBufs[0], tableName, op,
					  kOpTmpInsertCols, 4);
	if (ret == 0)
		ret = db->Execute(sql, 4, values, NULL, 0, 0);
	return ret;
}

/* [201] 0x810a9a5e */
int ScheduleDaoSql::DeleteOperationRow(paf::common::SharedPtr<CalendarDbHandle> db,
				       const CalendarScheduleOperation &op)
{
	paf::string tableName("tbl_schedule_operation_tmp");
	paf::string sql("");
	sql.append("DELETE FROM ");
	sql.append(tableName);
	sql.append(kSqlWhere);
	sql.append("uid");
	sql.append(" = '");
	sql.append(op.uid);
	sql.append("'");
	if (op.recurrenceId.size() != 0) {
		sql.append(kSqlAnd);
		sql.append("recurrence_id");
		sql.append(" = '");
		sql.append(op.recurrenceId);
		sql.append("'");
	}
	return db->Execute(sql, 0, NULL, NULL, 0, 0);
}

/* [202] 0x810a9fac */
int ScheduleDaoSql::ReadOperationColumnValue(const dbutil::Value &val, int colId,
					     CalendarScheduleOperation &outOp)
{
	if (colId == 61) {
		const char *raw = CalValidateStrLen(val.data.text, 0x400u);
		outOp.uid = paf::string(raw != NULL ? raw : "");
	} else if (colId == 63) {
		outOp.calendarId = static_cast<uint16_t>(val.data.integer);
	} else if (colId == 64) {
		outOp.operation = static_cast<int32_t>(val.data.integer);
	}
	return 0;
}

/* [203] 0x810aa048 */
int ScheduleDaoSql::ReadOperationRecord(dbutil::RefPtr<dbutil::Record> &rec,
					const int32_t *colIds, unsigned int colCount,
					CalendarScheduleOperation &outOp)
{
	int ret = 0;
	for (unsigned int i = 0; i < colCount; ++i) {
		const char *colName = kCalendarColumnSchema[colIds[i]].name;
		dbutil::Value val;
		ret = rec->GetValue(paf::string(colName != NULL ? colName : ""), &val);
		if (ret != 0)
			break;
		ret = ReadOperationColumnValue(val, colIds[i], outOp);
		if (ret != 0)
			break;
	}
	return ret;
}

/* [204] 0x810aa10a */
int ScheduleDaoSql::ReadOperationRow(dbutil::RowidResult &result, const int32_t *colIds,
				     unsigned int colCount, int rowIndex,
				     CalendarScheduleOperation &outOp)
{
	paf::string colList("");
	for (unsigned int i = 0; i < colCount; ++i) {
		colList += kCalendarColumnSchema[colIds[i]].name;
		if (i != colCount - 1)
			colList.append(", ");
	}
	SceInt64 rowid = result.GetRowid(rowIndex);
	dbutil::RefPtr<dbutil::Record> rec;
	int ret = result.OpenRecord(rowid, colList, &rec);
	if (ret == 0)
		ret = ReadOperationRecord(rec, colIds, colCount, outOp);
	return ret;
}

/* [205] 0x810aa2be */
int ScheduleDaoSql::QueryOperationRows(paf::common::SharedPtr<CalendarDbHandle> db,
				       const CalendarOperationQuery &query,
				       CalendarOperationList &outList)
{
	paf::string tableName("tbl_schedule_operation_tmp");
	paf::string sql("");
	int ret = BuildSelectColumnsSql(sql, tableName, kOpTmpAllCols, 5);
	if (ret != 0)
		return ret;

	sql.append(kSqlWhere);
	if (query.mode == 0) {
		sql.append("calendar_id");
		sql.append(" ");
		sql.append(kSqlOpEq);
		sql.append(" '");
		sql.append(CalFormatInt64(query.calendarId));
		sql.append("'");
	} else if (query.mode == 1) {
		sql.append("uid");
		sql.append(" ");
		sql.append(kSqlOpEq);
		sql.append(" '");
		sql.append(query.uid);
		sql.append("'");
	}

	dbutil::RowidResult res;
	ret = db->Execute(sql, 0, NULL, &res, 0, 0);
	if (ret == 0) {
		int rowCount = static_cast<int>(res.m_rowids.size());
		if (rowCount == 0)
			ret = (int)0x80108620u;
		for (int i = 0; i < rowCount; ++i) {
			CalendarScheduleOperation op;
			ret = ReadOperationRow(res, kOpTmpAllCols, 5, i, op);
			if (ret == 0)
				outList.Add(op);
		}
	}
	return ret;
}

/* [206] 0x810aa94c - Slot 18 */
int ScheduleDaoSql::InsertRecurrenceException(CalendarSchedule *schedule, void *param, bool flag)
{
	paf::common::SharedPtr<CalendarDbHandle> db = CalendarDbConnectionPool::Instance()->AcquireHandle(1);
	int ret = CalWaitForWriteAccess(db);
	if (ret != 0)
		return ret;
	ret = CalBeginWriteTxWithTimeout(db, 1, 100000000);
	if (ret != 0)
		return ret;

	const char *uidRaw = schedule->m_uid.Get();
	CalendarScheduleOperation op;
	op.uid = paf::string(uidRaw != NULL ? uidRaw : "");
	op.recurrenceId = schedule->GetRecurrenceId()->m_str;
	op.calendarId = schedule->m_calendarId;
	op.operation = *static_cast<const int32_t *>(param);

	CalendarOperationQuery query;
	query.mode = 1;
	query.calendarId = 0;
	query.uid = paf::string(uidRaw != NULL ? uidRaw : "");

	CalendarOperationList existing;
	ret = QueryOperationRows(db, query, existing);
	if (ret != 0) {
		if (ret == (int)0x80108620u) {
			if (flag)
				ret = 0;
			else
				ret = InsertOperationRow(db, op);
		}
	} else if (flag) {
		ret = DeleteOperationRow(db, op);
	}

	if (db.get() != NULL)
		db->Commit();
	return ret;
}

/* [207] 0x810aaf98 - Slot 19 */
int ScheduleDaoSql::DeleteRecurrenceByCalendar(uint16_t calendarId, void *param)
{
	paf::common::SharedPtr<CalendarDbHandle> db = CalendarDbConnectionPool::Instance()->AcquireHandle(0);
	CalendarOperationQuery query;
	query.mode = 0;
	query.calendarId = calendarId;
	CalendarOperationList *outList = static_cast<CalendarOperationList *>(param);
	return QueryOperationRows(db, query, *outList);
}

/* [208] 0x810ab0d8 - Slot 20 */
int ScheduleDaoSql::DeleteRecurrenceByUid(const paf::string *uid)
{
	paf::common::SharedPtr<CalendarDbHandle> db = CalendarDbConnectionPool::Instance()->AcquireHandle(1);
	int ret = CalWaitForWriteAccess(db);
	if (ret != 0)
		return ret;
	ret = CalBeginWriteTxWithTimeout(db, 1, 100000000);
	if (ret != 0)
		return ret;

	const CalendarScheduleOperation *op =
		reinterpret_cast<const CalendarScheduleOperation *>(uid);
	ret = DeleteOperationRow(db, *op);
	if (db.get() != NULL)
		db->Commit();
	return ret;
}

/* [209] 0x810ab4a0 */
int ScheduleDaoSql::CountTableRowsByCalendarIds(paf::common::SharedPtr<CalendarDbHandle> db,
						const paf::string &tableName,
						const paf::vector<uint16_t> &calendarIds)
{
	paf::string sql("SELECT COUNT(");
	sql.append("schedule_id");
	sql.append(") FROM ");
	sql.append(tableName);
	sql.append(kSqlWhere);
	BuildCalendarIdInClause(calendarIds, sql);

	dbutil::RowidResult res;
	if (db->Execute(sql, 0, NULL, &res, 0, 0) != 0)
		return 0;
	return static_cast<int>(res.GetRowid(0));
}

/* [210] 0x810ab6ea */
bool ScheduleDaoSql::CheckCalendarsEmptyInDb(paf::common::SharedPtr<CalendarDbHandle> db,
					     const paf::vector<uint16_t> &calendarIds)
{
	paf::vector<paf::string> tables;
	if (GetAllMonthlyTableNames(db, tables, false) != 0)
		return false;

	int count = 0;
	for (unsigned int i = 0; i < tables.size(); ++i) {
		count = CountTableRowsByCalendarIds(db, tables[i], calendarIds);
		if (count != 0)
			break;
	}
	if (count == 0) {
		paf::string recTable("tbl_calendar_recurrence_schedule");
		count = CountTableRowsByCalendarIds(db, recTable, calendarIds);
	}
	return count == 0;
}

/* [211] 0x810ab9d4 - Slot 13 */
bool ScheduleDaoSql::QueryHasSchedule(void *param)
{
	paf::common::SharedPtr<CalendarDbHandle> db = CalendarDbConnectionPool::Instance()->AcquireHandle(0);
	if (db.get() == NULL)
		return false;
	const paf::vector<uint16_t> *calIds =
		static_cast<const paf::vector<uint16_t> *>(param);
	return CheckCalendarsEmptyInDb(db, *calIds);
}

/* [212] 0x810abade */
int ScheduleDaoSql::CountTableScheduleRows(paf::common::SharedPtr<CalendarDbHandle> db,
					   const paf::string &tableName)
{
	paf::string sql("SELECT rowid, ");
	sql.append("schedule_id");
	sql.append(" FROM ");
	sql.append(tableName);

	dbutil::RowidResult res;
	if (db->Execute(sql, 0, NULL, &res, 0, 0) != 0)
		return 0;
	return static_cast<int>(res.m_rowids.size());
}

/* [213] 0x810abcaa - Slot 14 */
int ScheduleDaoSql::QueryRecurringCount()
{
	paf::vector<paf::string> tables;
	paf::common::SharedPtr<CalendarDbHandle> db = CalendarDbConnectionPool::Instance()->AcquireHandle(0);
	if (db.get() == NULL)
		return 0;
	if (GetAllMonthlyTableNames(db, tables, false) != 0)
		return 0;

	int total = 0;
	for (unsigned int i = 0; i < tables.size(); ++i)
		total += CountTableScheduleRows(db, tables[i]);
	return total;
}

/* [214] 0x810abfaa - Slot 15 */
int ScheduleDaoSql::QueryCount(void *param)
{
	paf::common::SharedPtr<CalendarDbHandle> db = CalendarDbConnectionPool::Instance()->AcquireHandle(0);
	if (db.get() == NULL)
		return 0;
	const paf::vector<uint16_t> *calIds =
		static_cast<const paf::vector<uint16_t> *>(param);
	return CountSchedulesByCalendarIds(db, *calIds);
}

/* [215] 0x810ac0b8 - Slot 16 */
int ScheduleDaoSql::QueryTotalCount(bool flag)
{
	paf::common::SharedPtr<CalendarDbHandle> db;
	if (flag)
		db = CalendarDbConnectionPool::Instance()->AcquireHandle(1);
	else
		db = CalendarDbConnectionPool::Instance()->AcquireHandle(0);
	if (db.get() == NULL)
		return 0;

	paf::string sql("SELECT COUNT(");
	sql.append("schedule_id");
	sql.append(") FROM ");
	sql.append("tbl_calendar_recurrence_schedule");

	dbutil::RowidResult res;
	if (db->Execute(sql, 0, NULL, &res, 0, 0) != 0)
		return 0;
	return static_cast<int>(res.GetRowid(0));
}

/* [216] 0x810ac46c - Slot 26 */
int ScheduleDaoSql::GetCountByMode(int mode)
{
	if (mode >= 0 && mode <= 2)
		return QueryRecurringCount();
	if (mode == 3)
		return CountFavoriteSchedules();
	return 0;
}

/* [217] 0x810ac4b2 */
int ScheduleDaoSql::QueryFavoriteSearchSchedules(CalendarScheduleVec &outSchedules)
{
	paf::string tableName("tbl_calendar_favorite_search");
	paf::string sql("");
	int ret = BuildSelectColumnsSql(sql, tableName, kFavSearchAllCols, 4);
	if (ret == 0 && sql.size() != 0) {
		paf::common::SharedPtr<CalendarDbHandle> db =
			CalendarDbConnectionPool::Instance()->AcquireHandle(0);
		dbutil::RowidResult res;
		ret = db->Execute(sql, 0, NULL, &res, 0, 0);
		if (ret == 0) {
			int rowCount = static_cast<int>(res.m_rowids.size());
			for (int i = 0; i < rowCount; ++i) {
				CalendarSchedule sched(false);
				ret = ReadScheduleRow(res, kFavSearchAllCols, 4, i, sched);
				if (ret == 0) {
					paf::rtc::DateTime unusedDt;
					sched.GetStartDateTime(unusedDt);
					outSchedules.push_back(sched);
				}
			}
		}
	}
	return ret;
}

/* [218] 0x810ac762 - Slot 33 */
int ScheduleDaoSql::CountFavoriteSchedules()
{
	CalendarScheduleVec schedules;
	QueryFavoriteSearchSchedules(schedules);
	return static_cast<int>(schedules.size());
}

/* [219] 0x810ac7a8 */
bool ScheduleDaoSql::QueryNextRecurrenceExceptions(paf::common::SharedPtr<CalendarDbHandle> db,
						   paf::common::SharedPtr<CalendarSchedule> master,
						   const paf::rtc::DateTime &startDt,
						   const paf::rtc::DateTime &endDt,
						   CalendarScheduleMap &outExceptions)
{
	paf::datetime::DateTime curDt(startDt.year, startDt.month, startDt.day, 0, 0, 0, 0);
	paf::datetime::DateTime limitDt(endDt.year, endDt.month, endDt.day, 0, 0, 0, 0);
	while (curDt < limitDt) {
		CalendarScheduleQuery query;
		query.queryMode = 2;
		query.sortOrder = 1;
		query.filterSchedules.push_back(*master);
		query.startDateTime.year = curDt.m_year;
		query.startDateTime.month = curDt.m_month;
		query.startDateTime.day = 0;
		query.startDateTime.hour = 0;
		QueryMonthlyTableIntoMap(db, query, outExceptions);

		paf::datetime::DateTime oneMonth(0, 1, 0, 0, 0, 0, 0);
		curDt = curDt + oneMonth;
	}
	return true;
}

/* [220] 0x810aca02 */
bool ScheduleDaoSql::FindNextAlarmTriggerTime(paf::common::SharedPtr<CalendarDbHandle> db,
					      paf::common::SharedPtr<CalendarSchedule> master,
					      const paf::string &triggerStr,
					      paf::datetime::DateTime &outNextTime,
					      const paf::datetime::DateTime &baseTime,
					      int isStartOnly)
{
	paf::rtc::DateTime startRtc;
	if (baseTime.m_year != 0) {
		startRtc.year = baseTime.m_year;
		startRtc.month = baseTime.m_month;
		startRtc.day = baseTime.m_day;
		startRtc.hour = baseTime.m_hour;
		startRtc.minute = baseTime.m_minute;
		startRtc.second = baseTime.m_second;
		startRtc.microsecond = baseTime.m_microsecond;
	} else {
		paf::rtc::Tick tick = 0;
		paf::rtc::GetCurrentTick(&tick);
		paf::rtc::TickAddDays(&tick, &tick, 1);
		paf::rtc::ConvertTickToDateTime(&tick, &startRtc, 0);
		startRtc.hour = 0;
		startRtc.minute = 0;
		startRtc.second = 0;
		startRtc.microsecond = 0;
	}

	paf::datetime::DateTime endLimit(0, 0, 0, 0, 0, 0, 0);
	CalendarDateCalc *dateCalc = CalendarUtilityFactory::Instance()->GetDateCalc();
	CalendarDateCalcItem endItem = dateCalc->m_endDate;
	endLimit.m_year = endItem.m_dt.year;
	endLimit.m_month = endItem.m_dt.month;
	endLimit.m_day = endItem.m_dt.day;
	endLimit.m_hour = endItem.m_dt.hour;

	paf::rtc::DateTime endRtc;
	endRtc.year = endLimit.m_year;
	endRtc.month = endLimit.m_month;
	endRtc.day = endLimit.m_day;
	endRtc.hour = endLimit.m_hour;
	endRtc.minute = endLimit.m_minute;
	endRtc.second = endLimit.m_second;
	endRtc.microsecond = 0;

	CalendarScheduleMap exceptions;
	QueryNextRecurrenceExceptions(db, master, startRtc, endRtc, exceptions);

	CalendarScheduleMap expanded;
	CalendarRecurrenceExpander expander(&expanded, &exceptions, 1, 0);
	expander.m_master = master;

	paf::rtc::DateTime localStart = startRtc;
	CalDateTimeConvertTz(startRtc, -1, 122, localStart, -1);
	expander.m_startTime.year = localStart.year;
	expander.m_startTime.month = localStart.month;
	expander.m_startTime.day = localStart.day;
	expander.m_startTime.hour = localStart.hour;
	expander.m_startTime.minute = localStart.minute;
	expander.m_startTime.second = localStart.second;
	expander.m_startTime.is_date = 0;
	expander.m_startTime.is_utc = 0;
	expander.m_startTime.is_daylight = 0;
	expander.m_startTime.zone = NULL;

	paf::rtc::DateTime localEnd = endRtc;
	CalDateTimeConvertTz(endRtc, -1, 122, localEnd, -1);
	expander.m_endTime.year = localEnd.year;
	expander.m_endTime.month = localEnd.month;
	expander.m_endTime.day = localEnd.day;
	expander.m_endTime.hour = localEnd.hour;
	expander.m_endTime.minute = localEnd.minute;
	expander.m_endTime.second = localEnd.second;
	expander.m_endTime.is_date = 0;
	expander.m_endTime.is_utc = 0;
	expander.m_endTime.is_daylight = 0;
	expander.m_endTime.zone = NULL;

	expander.m_query.queryMode = 1;
	expander.m_query.sortOrder = 1;
	expander.m_query.recurrenceMode = 1;
	expander.m_query.startDateTime = endRtc;

	if (expander.Expand(isStartOnly) != 0)
		return false;

	if (PopulateScheduleAlarmsInDb(db, expanded, expander.m_query) != 0)
		return false;

	if (expanded.GetTotalCount() == 0)
		return false;

	CalendarSchedulePtr firstSched = expanded.GetAt(0);
	if (master.get() == NULL)
		return false;

	paf::rtc::DateTime schedStart;
	firstSched->GetStartDateTime(schedStart);

	CalendarAlarmList alarms;
	alarms.m_list = firstSched->m_alarms.m_list;
	int alarmIdx = alarms.FindByTrigger(triggerStr);
	if (alarmIdx < 0)
		return false;

	CalendarAlarm alarm;
	alarms.GetAt(alarmIdx, alarm);
	alarm.CalcTriggerDateTime(schedStart, true);
	outNextTime = paf::datetime::DateTime(schedStart.year, schedStart.month, schedStart.day,
					      schedStart.hour, schedStart.minute,
					      schedStart.second, 0);
	return true;
}

/* [221] 0x810ad45e */
void ScheduleDaoSql::AdvanceBaseTimeByRRule(paf::common::SharedPtr<CalendarSchedule> master,
					    paf::datetime::DateTime &inOutTime)
{
	const char *rruleRaw = master->m_rrule.Get();
	paf::string rruleCheck(rruleRaw != NULL ? rruleRaw : "");
	if (rruleCheck.size() == 0)
		return;

	paf::string rruleStr(rruleRaw != NULL ? rruleRaw : "");
	struct icalrecurrencetype rrule = icalrecurrencetype_from_string(rruleStr.c_str());

	if (CalendarSchedule::IsSupportedRRuleType(rrule)) {
		paf::datetime::DateTime oneDay(0, 0, 1, 0, 0, 0, 0);
		inOutTime = inOutTime + oneDay;
	} else if (rrule.freq == ICAL_HOURLY_RECURRENCE) {
		paf::datetime::DateTime oneHour(0, 0, 0, 1, 0, 0, 0);
		inOutTime = inOutTime + oneHour;
	} else if (rrule.freq > ICAL_MINUTELY_RECURRENCE) {
		if (rrule.by_hour[0] == ICAL_RECURRENCE_ARRAY_MAX &&
		    rrule.by_minute[0] == ICAL_RECURRENCE_ARRAY_MAX &&
		    rrule.by_second[0] == ICAL_RECURRENCE_ARRAY_MAX) {
			paf::datetime::DateTime oneDay(0, 0, 1, 0, 0, 0, 0);
			inOutTime = inOutTime + oneDay;
		} else {
			paf::datetime::DateTime oneHour(0, 0, 0, 1, 0, 0, 0);
			inOutTime = inOutTime + oneHour;
		}
	} else {
		paf::datetime::DateTime oneHour(0, 0, 0, 1, 0, 0, 0);
		inOutTime = inOutTime + oneHour;
	}
}

/* [222] 0x810ad750 - Slot 21 */
int ScheduleDaoSql::GetNextRecurrenceTime(const paf::string *uid,
					  const paf::string *recurrenceId,
					  paf::datetime::DateTime *outNextTime,
					  const paf::datetime::DateTime *baseTime,
					  void *extra)
{
	paf::common::SharedPtr<CalendarDbHandle> db = CalendarDbConnectionPool::Instance()->AcquireHandle(0);
	paf::string sql("SELECT * FROM ");
	sql.append("tbl_calendar_recurrence_schedule");
	sql.append(" WHERE ");
	sql.append("(");
	sql.append("uid");
	sql.append(" = '");
	sql.append(*uid);
	sql.append("') ");

	dbutil::RowidResult res;
	if (db->Execute(sql, 0, NULL, &res, 0, 0) != 0)
		return 0;
	if (res.m_rowids.size() == 0)
		return 0;

	CalendarScheduleMap masterMap;
	ScheduleRowMapper::Instance()->MapResultRows(3, res, masterMap, 0, 0);
	CalendarSchedulePtr master = masterMap.GetAt(0);

	int isStartOnly = static_cast<int>(reinterpret_cast<intptr_t>(extra));
	if (!FindNextAlarmTriggerTime(db, master, *recurrenceId, *outNextTime,
				      *baseTime, isStartOnly))
		return 0;

	if (baseTime->m_year != 0) {
		paf::datetime::DateTime curBase = *baseTime;
		while (*outNextTime < *baseTime) {
			AdvanceBaseTimeByRRule(master, curBase);
			if (!FindNextAlarmTriggerTime(db, master, *recurrenceId,
						      *outNextTime, curBase, 0))
				return 0;
		}
	}
	return 1;
}

/* [223] 0x810ae0f2 */
int ScheduleDaoSql::CountTableAllRows(paf::common::SharedPtr<CalendarDbHandle> db,
				      const paf::string &tableName)
{
	paf::string sql("SELECT count(*)");
	sql.append(" FROM ");
	sql.append(tableName);

	dbutil::RowidResult res;
	if (db->Execute(sql, 0, NULL, &res, 0, 0) != 0)
		return 0;
	return static_cast<int>(res.GetRowid(0));
}

/* [224] 0x810ae260 - Slot 27 (actually finds previous month with schedules) */
int ScheduleDaoSql::GetFavoriteSchedules(void *queryParam, void *outSchedules, void *outInfo)
{
	paf::common::SharedPtr<CalendarDbHandle> db = CalendarDbConnectionPool::Instance()->AcquireHandle(0);
	if (db.get() == NULL)
		return (int)0x80108601u;

	const paf::datetime::DateTime *curDate =
		static_cast<const paf::datetime::DateTime *>(queryParam);
	paf::datetime::DateTime *outPrevMonth =
		static_cast<paf::datetime::DateTime *>(outSchedules);
	CalendarScheduleQuery *query =
		static_cast<CalendarScheduleQuery *>(outInfo);

	if (query->queryMode == 4) {
		paf::string favTable("tbl_calendar_favorite_search");
		if (CountTableAllRows(db, favTable) == 0)
			return 0;
	} else if (query->queryMode == 5) {
		paf::string newTable("tbl_calendar_new_search");
		if (CountTableAllRows(db, newTable) == 0)
			return 0;
	}

	paf::datetime::DateTime oneMonth(0, 1, 0, 0, 0, 0, 0);
	paf::datetime::DateTime minDate(0, 0, 0, 0, 0, 0, 0);
	CalendarDateCalcItem startItem = CalendarUtilityFactory::Instance()->GetDateCalc()->m_startDate;
	minDate.m_year = startItem.m_dt.year;
	minDate.m_month = startItem.m_dt.month;
	minDate.m_day = startItem.m_dt.day;
	minDate.m_hour = startItem.m_dt.hour;

	paf::datetime::DateTime curMonth = *curDate;
	if (curMonth.m_month == 1) {
		curMonth.m_month = 12;
		--curMonth.m_year;
	} else {
		--curMonth.m_month;
	}

	paf::datetime::DateTime iterMonth = curMonth;
	while (minDate.m_year <= iterMonth.m_year) {
		paf::datetime::DateTime targetMonth(iterMonth.m_year, iterMonth.m_month,
						    0, 0, 0, 0, 0);
		paf::string tbl = FindCachedMonthlyTable(db, targetMonth);
		if (tbl.size() != 0) {
			*outPrevMonth = targetMonth;
			break;
		}

		CalendarScheduleMap monthMap;
		ExpandRecurrenceForMonthOrDay(db, targetMonth, *query, monthMap);
		if (query->queryMode == 4) {
			for (CalendarScheduleMap::Iterator it = monthMap.Begin();
			     it != monthMap.End(); ++it) {
				if ((*it)->m_favorite) {
					*outPrevMonth = targetMonth;
					break;
				}
			}
		} else if (query->queryMode == 5) {
			for (CalendarScheduleMap::Iterator it = monthMap.Begin();
			     it != monthMap.End(); ++it) {
				if ((*it)->IsWithinTenDays()) {
					*outPrevMonth = targetMonth;
					break;
				}
			}
		}

		if (monthMap.GetTotalCount() != 0) {
			*outPrevMonth = targetMonth;
			break;
		}

		if (iterMonth.m_month == 1) {
			iterMonth.m_month = 12;
			--iterMonth.m_year;
		} else {
			--iterMonth.m_month;
		}
	}
	return 0;
}

/* [225] 0x810aea1e - Slot 28 (actually finds next month with schedules) */
int ScheduleDaoSql::GetNewSchedules(void *queryParam, void *outSchedules, void *outInfo)
{
	paf::common::SharedPtr<CalendarDbHandle> db = CalendarDbConnectionPool::Instance()->AcquireHandle(0);
	if (db.get() == NULL)
		return (int)0x80108601u;

	const paf::datetime::DateTime *curDate =
		static_cast<const paf::datetime::DateTime *>(queryParam);
	paf::datetime::DateTime *outNextMonth =
		static_cast<paf::datetime::DateTime *>(outSchedules);
	CalendarScheduleQuery *query =
		static_cast<CalendarScheduleQuery *>(outInfo);

	if (query->queryMode == 4) {
		paf::string favTable("tbl_calendar_favorite_search");
		if (CountTableAllRows(db, favTable) == 0)
			return 0;
	} else if (query->queryMode == 5) {
		paf::string newTable("tbl_calendar_new_search");
		if (CountTableAllRows(db, newTable) == 0)
			return 0;
	}

	paf::datetime::DateTime oneMonth(0, 1, 0, 0, 0, 0, 0);
	paf::datetime::DateTime nextMonth = *curDate + oneMonth;
	paf::datetime::DateTime maxDate(0, 0, 0, 0, 0, 0, 0);
	CalendarDateCalcItem endItem = CalendarUtilityFactory::Instance()->GetDateCalc()->m_endDate;
	maxDate.m_year = endItem.m_dt.year;
	maxDate.m_month = endItem.m_dt.month;
	maxDate.m_day = endItem.m_dt.day;
	maxDate.m_hour = endItem.m_dt.hour;

	paf::datetime::DateTime iterMonth = nextMonth;
	while (iterMonth.m_year <= maxDate.m_year) {
		paf::datetime::DateTime targetMonth(iterMonth.m_year, iterMonth.m_month,
						    0, 0, 0, 0, 0);
		paf::string tbl = FindCachedMonthlyTable(db, targetMonth);
		if (tbl.size() != 0) {
			*outNextMonth = targetMonth;
			break;
		}

		CalendarScheduleMap monthMap;
		ExpandRecurrenceForMonthOrDay(db, targetMonth, *query, monthMap);
		if (query->queryMode == 4) {
			for (CalendarScheduleMap::Iterator it = monthMap.Begin();
			     it != monthMap.End(); ++it) {
				if ((*it)->m_favorite) {
					*outNextMonth = targetMonth;
					break;
				}
			}
		} else if (query->queryMode == 5) {
			for (CalendarScheduleMap::Iterator it = monthMap.Begin();
			     it != monthMap.End(); ++it) {
				if ((*it)->IsWithinTenDays()) {
					*outNextMonth = targetMonth;
					break;
				}
			}
		}

		if (monthMap.GetTotalCount() != 0) {
			*outNextMonth = targetMonth;
			break;
		}

		iterMonth = iterMonth + oneMonth;
	}
	return 0;
}

/* [226] 0x810af1b8 */
bool ScheduleDaoSql::CheckScheduleExistsInTables(paf::common::SharedPtr<CalendarDbHandle> db,
						 const CalendarSchedule &sched,
						 const paf::vector<paf::string> &tables)
{
	CalendarScheduleQuery query;
	query.queryMode = 3;
	query.sortOrder = 1;
	query.filterSchedules.push_back(sched);

	CalendarScheduleVec found;
	int ret = QueryMonthlySchedulesInTables(db, query, found, tables);
	if ((ret != 0 || found.size() == 0) && !sched.HasRecurrenceId())
		QueryRecurrenceSchedulesVec(db, found, query);
	return found.size() != 0;
}

/* [227] 0x810af404 - Slot 22 */
int ScheduleDaoSql::SyncCalendarBatch(uint16_t calendarId, void *insertList, void *updateList,
				      void *deleteList, void *syncResult, bool fullSync)
{
	typedef paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > IcsEventVec;
	typedef paf::vector<CalendarSyncedScheduleEntry> SyncedEntryVec;

	const IcsEventVec *parsedEvents = static_cast<const IcsEventVec *>(insertList);
	SyncedEntryVec *outEntries = static_cast<SyncedEntryVec *>(updateList);
	const CalendarScheduleUpdateParam *updateParam =
		static_cast<const CalendarScheduleUpdateParam *>(deleteList);
	const CalendarSyncBatchLimit *batchLimit =
		static_cast<const CalendarSyncBatchLimit *>(syncResult);

	paf::common::SharedPtr<CalendarDbHandle> db = CalendarDbConnectionPool::Instance()->AcquireHandle(1);
	uint32_t currentCount = static_cast<uint32_t>(
		CountSchedulesByCalendarIds(db, batchLimit->calendarIds));

	paf::vector<paf::string> monthlyTables;
	GetAllMonthlyTableNames(db, monthlyTables, false);

	if (parsedEvents->size() == 0)
		return 0;

	int ret = 0;
	int batchCount = 0;
	unsigned int idx = 0;
	while (idx < parsedEvents->size()) {
		if (batchCount == 0) {
			ret = CalWaitForWriteAccess(db);
			if (ret != 0)
				return ret;
			ret = CalBeginWriteTxWithTimeout(db, 1, 100000000);
			if (ret != 0)
				return ret;
		}

		++batchCount;
		CalendarSchedule sched(false);
		CalConvertIcsEventToSchedule((*parsedEvents)[idx], sched, &calendarId, 123);

		bool exists = false;
		if (!fullSync)
			exists = CheckScheduleExistsInTables(db, sched, monthlyTables);

		if (!exists) {
			if (currentCount >= batchLimit->maxScheduleCount) {
				if (db.get() != NULL)
					db->Commit();
				return (int)0x80108685u;
			}
			ret = InsertScheduleInTx(db, sched);
			if (ret == 0) {
				++currentCount;
				CalendarSyncedScheduleEntry entry;
				entry.schedule = sched;
				entry.syncAction = 0;
				outEntries->push_back(entry);
			}
		} else {
			ret = UpdateScheduleInTx(db, sched, *updateParam);
			if (ret == 0) {
				CalendarSyncedScheduleEntry entry;
				entry.schedule = sched;
				entry.syncAction = 1;
				outEntries->push_back(entry);

				CalendarScheduleOperation op;
				const char *uidRaw = sched.m_uid.Get();
				op.uid = paf::string(uidRaw != NULL ? uidRaw : "");
				DeleteOperationRow(db, op);
			}
		}

		if (batchCount == 50 || idx + 1 == parsedEvents->size()) {
			if (db.get() != NULL)
				db->Commit();
			batchCount = 0;
		}
		++idx;
	}
	return ret;
}

/* [228] 0x810b0548 - Slot 23 */
int ScheduleDaoSql::UpdateScheduleBatch(void *schedules)
{
	paf::common::SharedPtr<CalendarDbHandle> db = CalendarDbConnectionPool::Instance()->AcquireHandle(1);
	int ret = CalWaitForWriteAccess(db);
	if (ret != 0)
		return ret;
	ret = CalBeginWriteTxWithTimeout(db, 1, 100000000);
	if (ret != 0)
		return ret;

	CalendarScheduleUpdateParam param(1);
	CalendarScheduleVec *schedVec = static_cast<CalendarScheduleVec *>(schedules);
	for (unsigned int i = 0; i < schedVec->size(); ++i) {
		ret = UpdateScheduleInTx(db, (*schedVec)[i], param);
		if (ret != 0)
			break;
	}
	if (db.get() != NULL)
		db->Commit();
	return ret;
}

/* [229] 0x810b0944 - Slot 24 */
int ScheduleDaoSql::SyncScheduleChanges(void *schedules, void *outCount)
{
	paf::common::SharedPtr<CalendarDbHandle> db = CalendarDbConnectionPool::Instance()->AcquireHandle(1);
	int ret = CalWaitForWriteAccess(db);
	if (ret != 0)
		return ret;
	ret = CalBeginWriteTxWithTimeout(db, 1, 100000000);
	if (ret != 0)
		return ret;

	CalendarScheduleVec *schedVec = static_cast<CalendarScheduleVec *>(schedules);
	const CalendarSyncBatchLimit *limit =
		static_cast<const CalendarSyncBatchLimit *>(outCount);

	uint32_t currentCount = static_cast<uint32_t>(
		CountSchedulesByCalendarIds(db, limit->calendarIds));
	CalendarScheduleUpdateParam param(1);

	for (unsigned int i = 0; i < schedVec->size(); ++i) {
		ret = UpdateScheduleInTx(db, (*schedVec)[i], param);
		if (ret != 0) {
			if (currentCount >= limit->maxScheduleCount)
				break;
			ret = InsertScheduleInTx(db, (*schedVec)[i]);
			if (ret != 0)
				break;
			++currentCount;
		}
	}
	if (db.get() != NULL)
		db->Commit();
	return ret;
}

/* [230] 0x810b0ec4 - Slot 25 */
int ScheduleDaoSql::MergeScheduleBatch(void *schedules, void *outProcessed, void *outFailed)
{
	paf::common::SharedPtr<CalendarDbHandle> db = CalendarDbConnectionPool::Instance()->AcquireHandle(1);
	int ret = CalWaitForWriteAccess(db);
	if (ret != 0)
		return ret;
	ret = CalBeginWriteTxWithTimeout(db, 1, 100000000);
	if (ret != 0)
		return ret;

	CalendarScheduleVec *schedVec = static_cast<CalendarScheduleVec *>(schedules);
	int *insertedCount = static_cast<int *>(outProcessed);
	const CalendarSyncBatchLimit *limit =
		static_cast<const CalendarSyncBatchLimit *>(outFailed);

	uint32_t currentCount = static_cast<uint32_t>(
		CountSchedulesByCalendarIds(db, limit->calendarIds));
	*insertedCount = 0;

	for (unsigned int i = 0; i < schedVec->size(); ++i) {
		if (currentCount + static_cast<uint32_t>(*insertedCount) >= limit->maxScheduleCount) {
			ret = (int)0x80108660u;
			break;
		}
		ret = InsertScheduleInTx(db, (*schedVec)[i]);
		if (ret != 0)
			break;
		++(*insertedCount);
	}
	if (db.get() != NULL)
		db->Commit();
	return ret;
}

/* [231] 0x810b13e2 */
bool ScheduleDaoSql::CheckScheduleExistsInDb(paf::common::SharedPtr<CalendarDbHandle> db,
					     const CalendarSchedule &sched)
{
	CalendarScheduleQuery query;
	query.queryMode = 3;
	query.sortOrder = 1;
	query.filterSchedules.push_back(sched);

	CalendarScheduleVec found;
	if (sched.HasRecurrence())
		QueryRecurrenceSchedulesVec(db, found, query);
	else
		QueryAllMonthlySchedules(db, query, found);
	return found.size() != 0;
}

/* [232] 0x810b1616 - Slot 30 */
bool ScheduleDaoSql::CheckScheduleExists(void *param)
{
	paf::common::SharedPtr<CalendarDbHandle> db = CalendarDbConnectionPool::Instance()->AcquireHandle(1);
	const CalendarSchedule *sched = static_cast<const CalendarSchedule *>(param);
	return CheckScheduleExistsInDb(db, *sched);
}

/* [233] 0x810b171c - Slot 31 */
int ScheduleDaoSql::UpdateScheduleFavorite(void *param)
{
	paf::common::SharedPtr<CalendarDbHandle> db = CalendarDbConnectionPool::Instance()->AcquireHandle(0);
	const CalendarSchedule *sched = static_cast<const CalendarSchedule *>(param);
	return HasRecurrenceStartOrEndChanged(db, *sched) ? 1 : 0;
}

/* [234] 0x810b1822 */
int ScheduleDaoSql::BuildDeleteTableRegistrySql(const paf::string &registryTable,
						const paf::string &tableName,
						paf::string &outSql)
{
	if (registryTable.size() == 0 || tableName.size() == 0)
		return (int)0x80108630u;

	paf::string sql("DELETE FROM ");
	sql.append(registryTable);
	sql.append(" WHERE table_name = '");
	sql.append(tableName);
	sql.append("'");
	outSql = sql;
	return 0;
}

/* [235] 0x810b1b76 */
int ScheduleDaoSql::DeleteFromTableRegistry(paf::common::SharedPtr<CalendarDbHandle> db,
					    const paf::string &tableName)
{
	paf::string sql("");
	paf::string regTable("tbl_schedule_table");
	int ret = BuildDeleteTableRegistrySql(regTable, tableName, sql);
	if (ret == 0)
		ret = db->Execute(sql, 0, NULL, NULL, 0, 0);
	return ret;
}

/* [236] 0x810b1c44 */
int ScheduleDaoSql::DropEmptyMonthlyTable(paf::common::SharedPtr<CalendarDbHandle> db,
					  const paf::string &tableName)
{
	int ret = CalSqlDropTable(db, tableName);
	if (ret == 0)
		ret = DeleteFromTableRegistry(db, tableName);
	return ret;
}

/* [237] 0x810b1d7c */
int ScheduleDaoSql::VacuumEmptyMonthlyTables()
{
	paf::common::SharedPtr<CalendarDbHandle> db = CalendarDbConnectionPool::Instance()->AcquireHandle(1);
	int ret = CalWaitForWriteAccess(db);
	if (ret != 0)
		return ret;
	ret = CalBeginWriteTxWithTimeout(db, 1, 100000000);
	if (ret != 0)
		return ret;

	paf::vector<paf::string> tables;
	if (GetAllMonthlyTableNames(db, tables, false) == 0) {
		for (unsigned int i = 0; i < tables.size(); ++i) {
			if (CountTableAllRows(db, tables[i]) == 0)
				DropEmptyMonthlyTable(db, tables[i]);
		}
	}
	if (db.get() != NULL)
		db->Commit();
	return 0;
}

/* [238] 0x810b22d0 - Slot 32 */
int ScheduleDaoSql::VacuumSchedules()
{
	int ret = VacuumEmptyMonthlyTables();
	if (ret != 0)
		return ret;
	return 0;
}

/* [239] 0x810b22e2 - Slot 34 */
int ScheduleDaoSql::CountAllSchedules(paf::common::SharedPtr<CalendarDbHandle> db)
{
	paf::vector<paf::string> tables;
	if (GetAllMonthlyTableNames(db, tables, false) != 0)
		return 0;

	int total = 0;
	for (unsigned int i = 0; i < tables.size(); ++i)
		total += CountTableScheduleRows(db, tables[i]);

	paf::string recTable("tbl_calendar_recurrence_schedule");
	total += CountTableScheduleRows(db, recTable);
	return total;
}

/* [240] 0x810b25d8 - Slot 35 */
int ScheduleDaoSql::CountSchedulesByCalendarIds(paf::common::SharedPtr<CalendarDbHandle> db,
						const paf::vector<uint16_t> &calendarIds)
{
	paf::vector<paf::string> tables;
	if (GetAllMonthlyTableNames(db, tables, false) != 0)
		return 0;

	int total = 0;
	for (unsigned int i = 0; i < tables.size(); ++i)
		total += CountTableRowsByCalendarIds(db, tables[i], calendarIds);

	paf::string recTable("tbl_calendar_recurrence_schedule");
	total += CountTableRowsByCalendarIds(db, recTable, calendarIds);
	return total;
}
