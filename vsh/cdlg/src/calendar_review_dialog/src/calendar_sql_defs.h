/*
 * Sony CalendarCore SQLite column schema table (97 columns, 0x81122F60)
 * and shared SQL builder / validation helpers.
 */
#ifndef CALENDAR_REVIEW_CALENDAR_SQL_DEFS_H
#define CALENDAR_REVIEW_CALENDAR_SQL_DEFS_H

#include <stddef.h>
#include <stdint.h>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>

class CalendarDbHandle;

enum CalendarSqlColumnType {
	kCalSqlTypeInteger = 1,
	kCalSqlTypeText    = 3,
	kCalSqlTypeBlob    = 4
};

struct CalendarColumnSchema {
	int32_t id;
	int32_t dbType;
	const char *name;
	uint8_t isPrimaryKey;
	uint8_t isUnique;
	uint8_t pad[2];
};

static const CalendarColumnSchema kCalendarColumnSchema[97] = {
	/* tbl_schedule_table (0..1) */
	{  0, 1, "id",                                1, 0, { 0, 0 } },
	{  1, 3, "table_name",                        0, 1, { 0, 0 } },
	/* tbl_calendar_recurrence_schedule (2..26) */
	{  2, 1, "day",                               0, 0, { 0, 0 } },
	{  3, 1, "schedule_id",                       1, 0, { 0, 0 } },
	{  4, 3, "summary",                           0, 0, { 0, 0 } },
	{  5, 3, "start_time",                        0, 0, { 0, 0 } },
	{  6, 3, "end_time",                          0, 0, { 0, 0 } },
	{  7, 3, "uid",                               0, 0, { 0, 0 } },
	{  8, 1, "tzid",                              0, 0, { 0, 0 } },
	{  9, 3, "description",                       0, 0, { 0, 0 } },
	{ 10, 1, "calendar_id",                       0, 0, { 0, 0 } },
	{ 11, 3, "location",                          0, 0, { 0, 0 } },
	{ 12, 3, "version",                           0, 0, { 0, 0 } },
	{ 13, 1, "sequence",                          0, 0, { 0, 0 } },
	{ 14, 3, "resource_name",                     0, 0, { 0, 0 } },
	{ 15, 3, "url",                               0, 0, { 0, 0 } },
	{ 16, 1, "favorite",                          0, 0, { 0, 0 } },
	{ 17, 3, "last_updated_date",                 0, 0, { 0, 0 } },
	{ 18, 1, "summer_time_offset",                0, 0, { 0, 0 } },
	{ 19, 3, "sce_product_id",                    0, 0, { 0, 0 } },
	{ 20, 3, "sce_category_id",                   0, 0, { 0, 0 } },
	{ 21, 3, "sce_content_id",                    0, 0, { 0, 0 } },
	{ 22, 3, "sce_title_id",                      0, 0, { 0, 0 } },
	{ 23, 3, "rrule",                             0, 0, { 0, 0 } },
	{ 24, 3, "recurrence_id",                     0, 0, { 0, 0 } },
	{ 25, 1, "recurrence_count",                  0, 0, { 0, 0 } },
	{ 26, 3, "exdate",                            0, 0, { 0, 0 } },
	/* tbl_calendar_alarm_trigger (27..34) */
	{ 27, 1, "id",                                1, 0, { 0, 0 } },
	{ 28, 3, "uid",                               0, 0, { 0, 0 } },
	{ 29, 3, "recurrence_id",                     0, 0, { 0, 0 } },
	{ 30, 3, "summary",                           0, 0, { 0, 0 } },
	{ 31, 3, "description",                       0, 0, { 0, 0 } },
	{ 32, 3, "attendee",                          0, 0, { 0, 0 } },
	{ 33, 3, "duration",                          0, 0, { 0, 0 } },
	{ 34, 1, "action",                            0, 0, { 0, 0 } },
	/* tbl_calendar_friend_link (35..38) */
	{ 35, 1, "id",                                1, 1, { 0, 0 } },
	{ 36, 3, "uid",                               0, 0, { 0, 0 } },
	{ 37, 3, "recurrence_id",                     0, 0, { 0, 0 } },
	{ 38, 1, "friend_id",                         0, 0, { 0, 0 } },
	/* tbl_calendar_friend (39..40) */
	{ 39, 1, "id",                                1, 0, { 0, 0 } },
	{ 40, 4, "online_id",                         0, 1, { 0, 0 } },
	/* tbl_calendar_favorite_search (41..44) */
	{ 41, 1, "id",                                1, 0, { 0, 0 } },
	{ 42, 3, "uid",                               0, 1, { 0, 0 } },
	{ 43, 3, "recurrence_id",                     0, 0, { 0, 0 } },
	{ 44, 3, "start_time",                        0, 0, { 0, 0 } },
	/* tbl_calendar_new_search (45..49) */
	{ 45, 1, "id",                                1, 0, { 0, 0 } },
	{ 46, 3, "last_updated_date",                 0, 0, { 0, 0 } },
	{ 47, 3, "start_time",                        0, 0, { 0, 0 } },
	{ 48, 3, "uid",                               0, 0, { 0, 0 } },
	{ 49, 3, "recurrence_id",                     0, 0, { 0, 0 } },
	/* tbl_event_image (50..54) */
	{ 50, 1, "id",                                1, 0, { 0, 0 } },
	{ 51, 1, "url_id",                            0, 0, { 0, 0 } },
	{ 52, 3, "uid",                               0, 0, { 0, 0 } },
	{ 53, 3, "recurrence_id",                     0, 0, { 0, 0 } },
	{ 54, 3, "url",                               0, 0, { 0, 0 } },
	/* tbl_stride_multi_days (55..59) */
	{ 55, 1, "id",                                1, 0, { 0, 0 } },
	{ 56, 3, "uid",                               0, 1, { 0, 0 } },
	{ 57, 3, "recurrence_id",                     0, 0, { 0, 0 } },
	{ 58, 3, "start_time",                        0, 0, { 0, 0 } },
	{ 59, 3, "end_time",                          0, 0, { 0, 0 } },
	/* tbl_schedule_operation_tmp (60..64) */
	{ 60, 1, "id",                                1, 0, { 0, 0 } },
	{ 61, 3, "uid",                               0, 1, { 0, 0 } },
	{ 62, 3, "recurrence_id",                     0, 0, { 0, 0 } },
	{ 63, 1, "calendar_id",                       0, 0, { 0, 0 } },
	{ 64, 1, "operation",                         0, 0, { 0, 0 } },
	/* tbl_calendar_calendar_collection (65..83) */
	{ 65, 1, "id",                                1, 0, { 0, 0 } },
	{ 66, 1, "visible",                           0, 0, { 0, 0 } },
	{ 67, 1, "is_sync",                           0, 0, { 0, 0 } },
	{ 68, 3, "service_defined_color",             0, 0, { 0, 0 } },
	{ 69, 1, "selected_color_index",              0, 0, { 0, 0 } },
	{ 70, 3, "ctag",                              0, 0, { 0, 0 } },
	{ 71, 3, "name",                              0, 0, { 0, 0 } },
	{ 72, 3, "primary_path",                      0, 0, { 0, 0 } },
	{ 73, 3, "seconday_path",                     0, 0, { 0, 0 } },
	{ 74, 1, "account_id",                        0, 0, { 0, 0 } },
	{ 75, 1, "editable",                          0, 0, { 0, 0 } },
	{ 76, 3, "mtrl_id",                           0, 0, { 0, 0 } },
	{ 77, 3, "available_from",                    0, 0, { 0, 0 } },
	{ 78, 3, "available_until",                   0, 0, { 0, 0 } },
	{ 79, 3, "description",                       0, 0, { 0, 0 } },
	{ 80, 3, "last_updated_date",                 0, 0, { 0, 0 } },
	{ 81, 3, "last_modified",                     0, 0, { 0, 0 } },
	{ 82, 1, "sort_order",                        0, 0, { 0, 0 } },
	{ 83, 3, "owner",                             0, 0, { 0, 0 } },
	/* tbl_application_state (84..88) */
	{ 84, 1, "id",                                1, 1, { 0, 0 } },
	{ 85, 1, "is_init_finished",                  0, 0, { 0, 0 } },
	{ 86, 1, "is_operating_recommended_calendar", 0, 0, { 0, 0 } },
	{ 87, 1, "is_notified_recommended_calendar",  0, 0, { 0, 0 } },
	{ 88, 1, "exist_unseen_recommended_calendar", 0, 0, { 0, 0 } },
	/* tbl_app_authentication_info (89..91) */
	{ 89, 1, "id",                                1, 0, { 0, 0 } },
	{ 90, 3, "open_psid",                         0, 0, { 0, 0 } },
	{ 91, 4, "np_account_id",                     0, 0, { 0, 0 } },
	/* tbl_log_tmp (92..96) */
	{ 92, 1, "id",                                1, 1, { 0, 0 } },
	{ 93, 1, "type",                              0, 0, { 0, 0 } },
	{ 94, 3, "destination",                       0, 0, { 0, 0 } },
	{ 95, 3, "time_stamp",                        0, 0, { 0, 0 } },
	{ 96, 3, "data",                              0, 0, { 0, 0 } },
};

struct CalendarSqlCondition {
	CalendarSqlCondition() {}
	CalendarSqlCondition(const paf::string &col, const paf::string &oper, const paf::string &val)
		: column(col), op(oper), value(val)
	{
	}

	paf::string column;
	paf::string op;
	paf::string value;
};
PAF_VECTOR_NOINLINE_PUSH_BACK(CalendarSqlCondition, paf::allocator<CalendarSqlCondition>)

int CalSqlBuildCreateTable(paf::string &sql, const paf::string &tableName,
			   const int32_t *colIds, int count);
int CalSqlCreateTable(paf::common::SharedPtr<CalendarDbHandle> handle,
		      const paf::string &tableName, const int32_t *colIds, int count);
int CalSqlBuildDropTable(paf::string &sql, const paf::string &tableName);
int CalSqlDropTable(paf::common::SharedPtr<CalendarDbHandle> handle,
		    const paf::string &tableName);
int CalSqlJoinConditions(const paf::string &joinOp,
			 const paf::vector<CalendarSqlCondition> &conds,
			 paf::string &outSql);
int CalSqlJoinOr(const paf::vector<CalendarSqlCondition> &conds, paf::string &outSql);
int CalSqlJoinAnd(const paf::vector<CalendarSqlCondition> &conds, paf::string &outSql);
int CalSqlJoinIn(const paf::vector<CalendarSqlCondition> &conds, paf::string &outSql);

const char *CalValidateStrLen(const char *str, size_t maxLen);
const void *CalValidateBlobLen(const void *ptr, uint32_t len, uint32_t maxLen);

#endif /* CALENDAR_REVIEW_CALENDAR_SQL_DEFS_H */
