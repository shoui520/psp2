/*
 * Sony CalendarCore SQL query builder and DB string/blob length validation
 * helpers (0x81072d90..0x810740cc, 0x810bb7ac..0x810bb7da).
 */
#include <std/string.h>

#include "calendar_db_types.h"
#include "cal_sql_const.h"

int CalSqlBuildCreateTable(paf::string &sql, const paf::string &tableName,
			   const int32_t *colIds, int count)
{
	sql += "CREATE TABLE IF NOT EXISTS ";
	sql.append(tableName);
	sql += " (";
	for (int i = 0; i < count; ++i) {
		const CalendarColumnSchema &col = kCalendarColumnSchema[colIds[i]];
		sql += col.name;
		if (col.dbType == kCalSqlTypeInteger)
			sql += " INTEGER";
		else if (col.dbType == kCalSqlTypeText)
			sql += " TEXT";
		if (col.isPrimaryKey == 1)
			sql += " PRIMARY KEY AUTOINCREMENT";
		if (col.isUnique == 1)
			sql += " UNIQUE";
		if (i != count - 1)
			sql += ", ";
	}
	sql += " ) ";
	return 0;
}

int CalSqlCreateTable(paf::common::SharedPtr<CalendarDbHandle> handle,
		      const paf::string &tableName, const int32_t *colIds, int count)
{
	paf::string sql("");
	CalSqlBuildCreateTable(sql, tableName, colIds, count);
	return handle->Execute(sql, 0, NULL, NULL, NULL, NULL);
}

int CalSqlBuildDropTable(paf::string &sql, const paf::string &tableName)
{
	sql = paf::string("DROP TABLE ") + tableName;
	return 0;
}

int CalSqlDropTable(paf::common::SharedPtr<CalendarDbHandle> handle,
		    const paf::string &tableName)
{
	paf::string sql("");
	CalSqlBuildDropTable(sql, tableName);
	return handle->Execute(sql, 0, NULL, NULL, NULL, NULL);
}

int CalSqlJoinConditions(const paf::string &joinOp,
			 const paf::vector<CalendarSqlCondition> &conds,
			 paf::string &outSql)
{
	size_t count = conds.size();
	for (size_t i = 0; i < count; ++i) {
		if (i == 0)
			outSql += "( ";
		else
			outSql.append(joinOp);

		outSql += "( ";
		outSql.append(conds[i].column);
		outSql += " ";
		outSql.append(conds[i].op);
		outSql += " '";
		outSql.append(conds[i].value);
		outSql += "'";
		outSql += " )";

		if (i == count - 1)
			outSql += " )";
	}
	return 0;
}

int CalSqlJoinOr(const paf::vector<CalendarSqlCondition> &conds, paf::string &outSql)
{
	return CalSqlJoinConditions(kSqlOr, conds, outSql);
}

int CalSqlJoinAnd(const paf::vector<CalendarSqlCondition> &conds, paf::string &outSql)
{
	return CalSqlJoinConditions(kSqlAnd, conds, outSql);
}

int CalSqlJoinIn(const paf::vector<CalendarSqlCondition> &conds, paf::string &outSql)
{
	size_t count = conds.size();
	for (size_t i = 0; i < count; ++i) {
		if (i == 0)
			outSql.append(paf::string("( ") + conds[i].column + kSqlIn + "( ");
		else
			outSql += ", ";

		outSql += "'";
		outSql.append(conds[i].value);
		outSql += "'";

		if (i == count - 1)
			outSql += " ) )";
	}
	return 0;
}
