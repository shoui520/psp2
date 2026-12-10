/*
 * Sony CalendarCore ScheduleRowMapper (0x810bc346..0x810bf130).
 */
#include "calendar_schedule_dao.h"
#include "cal_tz_const.h"
#include "cal_ical_const.h"
#include <common/string_util.h>

ScheduleRowMapper *ScheduleRowMapper::s_instance = NULL;

/* 0x810bc346 */
ScheduleRowMapper *ScheduleRowMapper::Instance()
{
	if (s_instance == NULL)
		s_instance = new ScheduleRowMapper();
	return s_instance;
}

/* 0x810bc37e / 0x810bc38e */
ScheduleRowMapper::~ScheduleRowMapper()
{
}

/* 0x810bc3a2 */
int ScheduleRowMapper::TokenizeSlashString(const paf::string &src,
					   CalendarStringList &outList)
{
	paf::list<paf::string> tokens;
	paf::common::string_util::tokenize(tokens, src, 0, '/');
	for (paf::list<paf::string>::iterator it = tokens.begin();
	     it != tokens.end(); ++it) {
		outList.Add(*it);
	}
	return 0;
}

/* 0x810bc44c */
int ScheduleRowMapper::BuildSelectColumnList(int mode, paf::string &outCols)
{
	if (mode == 1) {
		outCols = "start_time";
		outCols += ", ";
		outCols += "end_time";
		outCols += ", ";
		outCols += "last_updated_date";
		outCols += ", ";
		outCols += "uid";
		outCols += ", ";
		outCols += "recurrence_id";
		outCols += ", ";
		outCols += "calendar_id";
		return 1;
	}
	if (mode == 2) {
		outCols = "summary";
		outCols += ", ";
		outCols += "uid";
		outCols += ", ";
		outCols += "tzid";
		outCols += ", ";
		outCols += "calendar_id";
		outCols += ", ";
		outCols += "location";
		outCols += ", ";
		outCols += "description";
		outCols += ", ";
		outCols += "start_time";
		outCols += ", ";
		outCols += "end_time";
		outCols += ", ";
		outCols += "recurrence_id";
		return 1;
	}
	outCols = "*";
	return 1;
}

/* 0x810bce96 */
int ScheduleRowMapper::MapResultRows(int mode, dbutil::RowidResult &result,
				     CalendarScheduleMap &outMap,
				     unsigned int maxRows, unsigned int maxPerDay)
{
	unsigned int rowCount = static_cast<unsigned int>(result.m_rowids.size());
	if (rowCount == 0)
		return 0;

	if (mode != 1 && maxRows != 0 && maxRows < rowCount)
		rowCount = maxRows;

	paf::string selectCols;
	BuildSelectColumnList(mode, selectCols);

	dbutil::RefPtr<dbutil::Record> rec;
	for (unsigned int i = 0; i < rowCount; ++i) {
		SceInt64 rowid = result.GetRowid(static_cast<int>(i));
		result.OpenRecord(rowid, selectCols, &rec);
		if (rec.Get() == NULL || !rec->m_valid)
			continue;

		paf::common::SharedPtr<CalendarSchedule> sched(new CalendarSchedule(NULL));
		dbutil::Value val;

		if (mode == 1) {
			if (rec->GetValue(paf::string("start_time"), &val) == 0) {
				paf::string raw(val.data.text ? val.data.text : "");
				paf::string compact = CalParseSqlToCompact(raw);
				sched->SetStartDateTime(compact, -1, -1, 0);
			}
			if (rec->GetValue(paf::string("end_time"), &val) == 0) {
				paf::string raw(val.data.text ? val.data.text : "");
				paf::string compact = CalParseSqlToCompact(raw);
				sched->SetEndDateTime(compact, -1, -1, 0);
			}
			if (rec->GetValue(paf::string("last_updated_date"), &val) == 0) {
				paf::string raw(val.data.text ? val.data.text : "");
				sched->m_dtStamp = CalParseSqlToCompact(raw);
			}
			sched->NormalizeTimeZone(122);
			if (rec->GetValue(paf::string("uid"), &val) == 0) {
				paf::string s(val.data.text ? val.data.text : "");
				sched->m_uid.Set(s.c_str());
			}
			if (rec->GetValue(paf::string("recurrence_id"), &val) == 0) {
				paf::string s(val.data.text ? val.data.text : "");
				sched->SetRecurrenceId(s, -1, -1, 0);
			}
			if (rec->GetValue(paf::string("calendar_id"), &val) == 0)
				sched->m_calendarId = static_cast<uint16_t>(val.data.integer);
		} else if (mode == 2) {
			if (rec->GetValue(0, &val) == 0) {
				paf::string s(val.data.text ? val.data.text : "");
				sched->m_summary.Set(s.c_str());
			}
			if (rec->GetValue(1, &val) == 0) {
				paf::string s(val.data.text ? val.data.text : "");
				sched->m_uid.Set(s.c_str());
			}
			if (rec->GetValue(3, &val) == 0)
				sched->m_calendarId = static_cast<uint16_t>(val.data.integer);
			if (rec->GetValue(4, &val) == 0) {
				paf::string s(val.data.text ? val.data.text : "");
				sched->m_location.Set(s.c_str());
			}
			if (rec->GetValue(5, &val) == 0) {
				paf::string s(val.data.text ? val.data.text : "");
				sched->m_description.Set(s.c_str());
			}
			if (rec->GetValue(6, &val) == 0) {
				paf::string raw(val.data.text ? val.data.text : "");
				paf::string compact = CalParseSqlToCompact(raw);
				sched->SetStartDateTime(compact, -1, -1, 0);
			}
			if (rec->GetValue(7, &val) == 0) {
				paf::string raw(val.data.text ? val.data.text : "");
				paf::string compact = CalParseSqlToCompact(raw);
				sched->SetEndDateTime(compact, -1, -1, 0);
			}
			if (rec->GetValue(8, &val) == 0) {
				paf::string s(val.data.text ? val.data.text : "");
				sched->SetRecurrenceId(s, -1, -1, 0);
			}
			sched->NormalizeTimeZone(122);
		} else if (mode == 3) {
			if (rec->GetValue(paf::string("start_time"), &val) == 0) {
				paf::string raw(val.data.text ? val.data.text : "");
				paf::string compact = CalParseSqlToCompact(raw);
				sched->SetStartDateTime(compact, -1, -1, 0);
			}
			if (rec->GetValue(paf::string("end_time"), &val) == 0) {
				paf::string raw(val.data.text ? val.data.text : "");
				paf::string compact = CalParseSqlToCompact(raw);
				sched->SetEndDateTime(compact, -1, -1, 0);
			}
			if (rec->GetValue(paf::string("uid"), &val) == 0) {
				paf::string s(val.data.text ? val.data.text : "");
				sched->m_uid.Set(s.c_str());
			}
			if (rec->GetValue(paf::string("rrule"), &val) == 0) {
				paf::string s(val.data.text ? val.data.text : "");
				sched->m_rrule.Set(s.c_str());
			}
			if (rec->GetValue(paf::string("summer_time_offset"), &val) == 0) {
				int32_t offset = static_cast<int32_t>(val.data.integer);
				sched->SetStartTzOffset(offset);
			}
			if (rec->GetValue(paf::string("summer_time_offset"), &val) == 0) {
				int32_t offset = static_cast<int32_t>(val.data.integer);
				sched->SetEndTzOffset(offset);
			}
			if (rec->GetValue(paf::string("exdate"), &val) == 0) {
				CalendarStringList exdates;
				paf::string s(val.data.text ? val.data.text : "");
				if (TokenizeSlashString(s, exdates) == 0)
					sched->m_exdates.m_list = exdates.m_list;
			}
			sched->NormalizeTimeZone(122);
		} else {
			if (rec->GetValue(paf::string("summary"), &val) == 0) {
				paf::string s(val.data.text ? val.data.text : "");
				sched->m_summary.Set(s.c_str());
			}
			if (rec->GetValue(paf::string("uid"), &val) == 0) {
				paf::string s(val.data.text ? val.data.text : "");
				sched->m_uid.Set(s.c_str());
			}
			if (rec->GetValue(paf::string("description"), &val) == 0) {
				paf::string s(val.data.text ? val.data.text : "");
				sched->m_description.Set(s.c_str());
			}
			if (rec->GetValue(paf::string("calendar_id"), &val) == 0)
				sched->m_calendarId = static_cast<uint16_t>(val.data.integer);
			if (rec->GetValue(paf::string("location"), &val) == 0) {
				paf::string s(val.data.text ? val.data.text : "");
				sched->m_location.Set(s.c_str());
			}
			if (rec->GetValue(paf::string("version"), &val) == 0) {
				paf::string s(val.data.text ? val.data.text : "");
				sched->m_resourceName.Set(s.c_str());
			}
			if (rec->GetValue(paf::string("sequence"), &val) == 0)
				sched->m_sequence = static_cast<uint16_t>(val.data.integer);
			if (rec->GetValue(paf::string("resource_name"), &val) == 0) {
				paf::string s(val.data.text ? val.data.text : "");
				sched->m_etag.Set(s.c_str());
			}
			if (rec->GetValue(paf::string("url"), &val) == 0) {
				paf::string s(val.data.text ? val.data.text : "");
				sched->m_url.Set(s.c_str());
			}
			if (rec->GetValue(paf::string("favorite"), &val) == 0)
				sched->m_favorite = (val.data.integer != 0);
			if (rec->GetValue(paf::string("sce_product_id"), &val) == 0) {
				paf::string s(val.data.text ? val.data.text : "");
				sched->m_productId.Set(s.c_str());
			}
			if (rec->GetValue(paf::string("sce_category_id"), &val) == 0) {
				paf::string s(val.data.text ? val.data.text : "");
				sched->m_categoryId.Set(s.c_str());
			}
			if (rec->GetValue(paf::string("sce_content_id"), &val) == 0) {
				paf::string s(val.data.text ? val.data.text : "");
				sched->m_contentId.Set(s.c_str());
			}
			if (rec->GetValue(paf::string("sce_title_id"), &val) == 0) {
				paf::string s(val.data.text ? val.data.text : "");
				sched->m_titleId.Set(s.c_str());
			}
			if (rec->GetValue(paf::string("start_time"), &val) == 0) {
				paf::string raw(val.data.text ? val.data.text : "");
				paf::string compact = CalParseSqlToCompact(raw);
				sched->SetStartDateTime(compact, -1, -1, 0);
			}
			if (rec->GetValue(paf::string("end_time"), &val) == 0) {
				paf::string raw(val.data.text ? val.data.text : "");
				paf::string compact = CalParseSqlToCompact(raw);
				sched->SetEndDateTime(compact, -1, -1, 0);
			}
			if (rec->GetValue(paf::string("last_updated_date"), &val) == 0) {
				paf::string raw(val.data.text ? val.data.text : "");
				sched->m_dtStamp = CalParseSqlToCompact(raw);
			}
			if (rec->GetValue(paf::string("rrule"), &val) == 0) {
				paf::string s(val.data.text ? val.data.text : "");
				sched->m_rrule.Set(s.c_str());
			}
			if (rec->GetValue(paf::string("recurrence_id"), &val) == 0) {
				paf::string s(val.data.text ? val.data.text : "");
				sched->SetRecurrenceId(s, -1, -1, 0);
			}
			if (rec->GetValue(paf::string("exdate"), &val) == 0) {
				CalendarStringList exdates;
				paf::string s(val.data.text ? val.data.text : "");
				if (TokenizeSlashString(s, exdates) == 0)
					sched->m_exdates.m_list = exdates.m_list;
			}
			sched->NormalizeTimeZone(122);
		}

		if (sched.get() != NULL) {
			if (maxPerDay != 0) {
				paf::rtc::DateTime startDt;
				sched->GetStartDateTime(startDt);
				paf::datetime::DateTime dayKey(startDt.year, startDt.month,
							       startDt.day, 0, 0, 0, 0);
				if (maxPerDay > outMap.GetCountForDate(dayKey))
					outMap.AddSchedule(sched);
			} else {
				outMap.AddSchedule(sched);
			}
		}
	}

	return static_cast<int>(outMap.GetTotalCount());
}

/* 0x810be4b8 */
paf::common::SharedPtr<CalendarSchedule> ScheduleRowMapper::CloneSchedulePtr(
	const CalendarSchedule &src)
{
	paf::common::SharedPtr<CalendarSchedule> dst(new CalendarSchedule(NULL));
	*dst = src;
	return dst;
}
