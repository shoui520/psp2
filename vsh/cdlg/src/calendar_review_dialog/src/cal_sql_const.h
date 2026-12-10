/*
 * Sony Calendar Core SQLite DAO keyword constants (matches 656B __sti block, e.g. 0x81053572).
 */
#ifndef CALENDAR_REVIEW_CAL_SQL_CONST_H
#define CALENDAR_REVIEW_CAL_SQL_CONST_H

#include <std/string>

static const paf::string kSqlFrom(" FROM ");
static const paf::string kSqlWhere(" WHERE ");
static const paf::string kSqlAnd(" AND ");
static const paf::string kSqlOr(" OR ");
static const paf::string kSqlAs(" AS ");
static const paf::string kSqlIn(" IN ");
static const paf::string kSqlGroupBy(" GROUP BY ");
static const paf::string kSqlBetween(" BETWEEN ");
static const paf::string kSqlColUid("uid");
static const paf::string kSqlColRecurrenceId("recurrence_id");
static const paf::string kSqlColCalendarId("calendar_id");
static const paf::string kSqlOpEq("=");
static const paf::string kSqlOpLe("<=");
static const paf::string kSqlOpLt("<");
static const paf::string kSqlOpGe(">=");
static const paf::string kSqlOpLike("LIKE");
static const paf::string kSqlFnLength("LENGTH");

#endif /* CALENDAR_REVIEW_CAL_SQL_CONST_H */
