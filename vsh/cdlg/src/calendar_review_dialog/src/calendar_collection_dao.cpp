/*
 * Sony CalendarCore calendar collection, application state, and app auth
 * SQLite DAO (0x810bfd04..0x810c55a4, 0x810ca2ee..0x810ca35c).
 */
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>

#include "calendar_db_types.h"
#include "cal_core_const.h"
#include "cal_sql_const.h"

static const int32_t kColAll19[19] = {
	65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83
};
static const int32_t kColInsert18[18] = {
	66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83
};
static const int32_t kColUpdate3[3] = { 66, 67, 80 };
static const int32_t kColUpdate2[2] = { 70, 80 };
static const int32_t kColUpdate1[1] = { 66 };
static const int32_t kColUpdate11[11] = { 68, 71, 72, 73, 76, 77, 78, 79, 81, 82, 83 };

static const int32_t kAppStateCols5[5] = { 84, 85, 86, 87, 88 };
static const int32_t kAppStateIns5[5] = { 84, 85, 86, 87, 88 };
static const int32_t kAppAuthSel3[3] = { 89, 90, 91 };
static const int32_t kAppAuthIns2[2] = { 90, 91 };
static const int32_t kAppAuthUpd2[2] = { 90, 91 };

CalendarCollectionDaoImpl::CalendarCollectionDaoImpl()
	: m_name()
{
}

CalendarCollectionDaoImpl::~CalendarCollectionDaoImpl()
{
}

paf::string CalendarCollectionDaoImpl::FormatCollectionTextCol(int colId,
							       const CalendarCollection *col)
{
	paf::string out("");
	switch (colId) {
	case 68: {
		paf::string hex("");
		char buf[24];
		sce_paf_snprintf(buf, sizeof(buf), "%02x",
				 (int16_t)(int)(col->m_color.extract_x() * 255.0f));
		hex.append(paf::string(buf));
		sce_paf_snprintf(buf, sizeof(buf), "%02x",
				 (int16_t)(int)(col->m_color.extract_y() * 255.0f));
		hex.append(paf::string(buf));
		sce_paf_snprintf(buf, sizeof(buf), "%02x",
				 (int16_t)(int)(col->m_color.extract_z() * 255.0f));
		hex.append(paf::string(buf));
		sce_paf_snprintf(buf, sizeof(buf), "%02x",
				 (int16_t)(int)(col->m_color.extract_w() * 255.0f));
		hex.append(paf::string(buf));
		out = hex;
		break;
	}
	case 70:
		out = col->m_ctag;
		break;
	case 71:
		out = col->m_displayName;
		break;
	case 72:
		out = col->m_href;
		break;
	case 73:
		out = col->m_etag;
		break;
	case 76: {
		char buf[64];
		sce_paf_snprintf(buf, sizeof(buf), "%lld", (long long)col->m_accountId);
		out = paf::string(buf);
		break;
	}
	case 77:
		out = CalFormatCompactToSql(col->m_createdDate);
		break;
	case 78:
		out = CalFormatCompactToSql(col->m_modifiedDate);
		break;
	case 79:
		out = col->m_accountName;
		break;
	case 80:
		out = col->m_lastSyncTime;
		break;
	case 81:
		out = col->m_lastModifiedTime;
		break;
	case 83:
		out = col->m_syncToken;
		break;
	default:
		break;
	}
	return out;
}

int64_t CalendarCollectionDaoImpl::GetCollectionIntCol(int colId,
						       const CalendarCollection *col)
{
	switch (colId) {
	case 65:
		return col->m_calendarId;
	case 66:
		return col->m_visible ? 1 : 0;
	case 67:
		return col->m_readOnly ? 1 : 0;
	case 69:
		return col->m_colorId;
	case 74:
		return col->m_syncVersion;
	case 75:
		return col->m_isDefault ? 1 : 0;
	case 82:
		return col->m_providerType;
	default:
		return 0;
	}
}

int CalendarCollectionDaoImpl::BuildInsertCollectionSql(paf::string &sql,
							dbutil::Value *values,
							paf::string *textBufs,
							const paf::string &tableName,
							const CalendarCollection *col,
							const int32_t *colIds, int colCount)
{
	sql += "INSERT OR IGNORE INTO ";
	sql.append(tableName);
	sql += " (";
	for (int i = 0; i < colCount; ++i) {
		int colId = colIds[i];
		const CalendarColumnSchema &schema = kCalendarColumnSchema[colId];
		sql += schema.name;
		if (i != colCount - 1)
			sql += ", ";
		if (schema.dbType == kCalSqlTypeInteger) {
			values[i].type = SQLITE_INTEGER;
			values[i].data.integer = GetCollectionIntCol(colId, col);
		} else if (schema.dbType == kCalSqlTypeText) {
			textBufs[i] = FormatCollectionTextCol(colId, col);
			values[i].type = SQLITE_TEXT;
			values[i].size = (int)textBufs[i].size();
			values[i].data.text = textBufs[i].c_str();
		}
	}
	sql += ") values (";
	for (int i = 0; i < colCount; ++i) {
		sql += "?";
		if (i != colCount - 1)
			sql += ", ";
	}
	sql += " ) ";
	return 0;
}

int CalendarCollectionDaoImpl::InsertCollectionImpl(CalendarCollection *col)
{
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);

	paf::string tableName("tbl_calendar_calendar_collection");
	paf::string sql("");
	dbutil::Value values[18];
	paf::vector<paf::string> textBufs;
	textBufs.reserve(18);
	for (int tb = 0; tb < 18; ++tb)
		textBufs.push_back(paf::string(""));

	int ret = BuildInsertCollectionSql(sql, values, &textBufs[0], tableName, col,
					   kColInsert18, 18);
	if (ret == 0) {
		ret = handle->Execute(sql, 18, values, NULL, NULL, NULL);
		if (ret == 0) {
			if (handle->GetChanges() != 0)
				col->m_calendarId = (uint16_t)handle->GetLastInsertRowid();
			else
				ret = (int)0x80108618;
		}
	}
	return ret;
}

int CalendarCollectionDaoImpl::InsertCollection(CalendarCollection *col)
{
	if (InsertCollectionImpl(col) != 0)
		return (int)0x80108613;
	return 0;
}

int CalendarCollectionDaoImpl::SetCollectionField(const dbutil::Value *val, int colId,
						  CalendarCollection *col)
{
	switch (colId) {
	case 65:
		col->m_calendarId = (uint16_t)val->data.integer;
		break;
	case 66:
		col->m_visible = (val->data.integer != 0);
		break;
	case 67:
		col->m_readOnly = (val->data.integer != 0);
		break;
	case 68: {
		paf::string hex(val->data.text != NULL ? val->data.text : "");
		if (hex.size() >= 8) {
			float r = (float)sce_paf_strtol(hex.substr(0, 2).c_str(), NULL, 16) / 255.0f;
			float g = (float)sce_paf_strtol(hex.substr(2, 2).c_str(), NULL, 16) / 255.0f;
			float b = (float)sce_paf_strtol(hex.substr(4, 2).c_str(), NULL, 16) / 255.0f;
			float a = (float)sce_paf_strtol(hex.substr(6, 2).c_str(), NULL, 16) / 255.0f;
			col->m_color = paf::math::v4(r, g, b, a);
		}
		break;
	}
	case 69:
		col->m_colorId = val->data.integer;
		break;
	case 70: {
		const char *s = CalValidateStrLen(val->data.text, 256);
		col->m_ctag = paf::string(s != NULL ? s : "");
		break;
	}
	case 71: {
		const char *s = CalValidateStrLen(val->data.text, 256);
		col->m_displayName = paf::string(s != NULL ? s : "");
		break;
	}
	case 72: {
		const char *s = CalValidateStrLen(val->data.text, 1024);
		col->m_href = paf::string(s != NULL ? s : "");
		break;
	}
	case 73: {
		const char *s = CalValidateStrLen(val->data.text, 4096);
		col->m_etag = paf::string(s != NULL ? s : "");
		break;
	}
	case 74:
		col->m_syncVersion = val->data.integer;
		break;
	case 75:
		col->m_isDefault = (val->data.integer != 0);
		break;
	case 76: {
		const char *s = CalValidateStrLen(val->data.text, 32);
		paf::string tmp(s != NULL ? s : "");
		col->m_accountId = sce_paf_atoi(tmp.c_str());
		break;
	}
	case 77: {
		paf::string sqlDate(val->data.text != NULL ? val->data.text : "");
		col->m_createdDate = CalParseSqlToCompact(sqlDate);
		break;
	}
	case 78: {
		paf::string sqlDate(val->data.text != NULL ? val->data.text : "");
		col->m_modifiedDate = CalParseSqlToCompact(sqlDate);
		break;
	}
	case 79: {
		const char *s = CalValidateStrLen(val->data.text, 4096);
		col->m_accountName = paf::string(s != NULL ? s : "");
		break;
	}
	case 80: {
		const char *s = CalValidateStrLen(val->data.text, 64);
		col->m_lastSyncTime = paf::string(s != NULL ? s : "");
		break;
	}
	case 81: {
		const char *s = CalValidateStrLen(val->data.text, 64);
		col->m_lastModifiedTime = paf::string(s != NULL ? s : "");
		break;
	}
	case 82:
		col->m_providerType = val->data.integer;
		break;
	case 83: {
		const char *s = CalValidateStrLen(val->data.text, 120);
		col->m_syncToken = paf::string(s != NULL ? s : "");
		break;
	}
	default:
		break;
	}
	return 0;
}

int CalendarCollectionDaoImpl::ReadCollectionRecord(dbutil::RefPtr<dbutil::Record> &rec,
						    const int32_t *colIds,
						    unsigned int colCount,
						    CalendarCollection *col)
{
	int ret = 0;
	for (unsigned int i = 0; i < colCount; ++i) {
		const char *colName = kCalendarColumnSchema[colIds[i]].name;
		dbutil::Value val;
		ret = rec->GetValue(paf::string(colName), &val);
		if (ret != 0)
			break;
		ret = SetCollectionField(&val, colIds[i], col);
		if (ret != 0)
			break;
	}
	return ret;
}

int CalendarCollectionDaoImpl::ReadCollectionResults(dbutil::RowidResult &result,
						     const int32_t *colIds,
						     unsigned int colCount,
						     paf::vector<CalendarCollection> *outCols)
{
	int ret = 0;
	int rowCount = (int)result.m_rowids.size();
	for (int row = 0; row < rowCount; ++row) {
		paf::string cols("");
		for (unsigned int i = 0; i < colCount; ++i) {
			cols += kCalendarColumnSchema[colIds[i]].name;
			if (i != colCount - 1)
				cols += ", ";
		}
		SceInt64 rowid = result.GetRowid(row);
		dbutil::RefPtr<dbutil::Record> rec;
		ret = result.OpenRecord(rowid, cols, &rec);
		if (ret != 0)
			break;
		CalendarCollection col;
		dbutil::RefPtr<dbutil::Record> recCopy(rec);
		ret = ReadCollectionRecord(recCopy, colIds, colCount, &col);
		if (ret == 0)
			outCols->push_back(col);
	}
	return ret;
}

int CalendarCollectionDaoImpl::AppendOrderByAsc(const paf::string &colName, paf::string &sql)
{
	sql += " ORDER BY ";
	sql.append(colName);
	sql += " ASC";
	return 0;
}

int CalendarCollectionDaoImpl::AppendAccountIdWhere(const paf::vector<int64_t> &accountIds,
						    paf::string &sql)
{
	paf::vector<CalendarSqlCondition> conds;
	for (size_t i = 0; i < accountIds.size(); ++i) {
		char buf[64];
		sce_paf_snprintf(buf, sizeof(buf), "%lld", (long long)accountIds[i]);
		CalendarSqlCondition cond(paf::string("account_id"), kSqlOpEq, paf::string(buf));
		conds.push_back(cond);
	}
	if (!conds.empty()) {
		paf::string whereClause = kSqlWhere;
		if (CalSqlJoinOr(conds, whereClause) == 0)
			sql.append(whereClause);
	}
	return 0;
}

int CalendarCollectionDaoImpl::BuildSelectSql(paf::string &sql, const paf::string &tableName,
					      const int32_t *colIds, int colCount)
{
	sql += "SELECT ";
	for (int i = 0; i < colCount; ++i) {
		sql += kCalendarColumnSchema[colIds[i]].name;
		if (i != colCount - 1)
			sql += ", ";
	}
	sql += " FROM ";
	sql.append(tableName);
	return 0;
}

int CalendarCollectionDaoImpl::GetCollectionsByAccountIdImpl(
	int64_t accountId, paf::vector<CalendarCollection> *outCols)
{
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);

	paf::string tableName("tbl_calendar_calendar_collection");
	paf::string sql("");
	int ret = BuildSelectSql(sql, tableName, kColAll19, 19);
	if (ret == 0) {
		paf::vector<int64_t> ids;
		ids.push_back(accountId);
		AppendAccountIdWhere(ids, sql);
		AppendOrderByAsc(paf::string("sort_order"), sql);

		dbutil::RowidResult result;
		ret = handle->Execute(sql, 0, NULL, &result, NULL, NULL);
		if (ret == 0)
			ret = ReadCollectionResults(result, kColAll19, 19, outCols);
	}
	return ret;
}

int CalendarCollectionDaoImpl::GetCollectionsByAccountId(
	int64_t accountId, paf::vector<CalendarCollection> *outCols)
{
	if (GetCollectionsByAccountIdImpl(accountId, outCols) != 0)
		return (int)0x80108613;
	return 0;
}

int CalendarCollectionDaoImpl::AppendFilterWhere(CalendarFilter *filter, paf::string &sql)
{
	paf::vector<CalendarSqlCondition> conds;
	if (filter->m_mode == 1) {
		char buf[64];
		sce_paf_snprintf(buf, sizeof(buf), "%lld", 1LL);
		CalendarSqlCondition cond(paf::string("editable"), kSqlOpEq, paf::string(buf));
		conds.push_back(cond);
	} else if (filter->m_mode == 2) {
		char buf[64];
		sce_paf_snprintf(buf, sizeof(buf), "%lld", 0LL);
		CalendarSqlCondition cond(paf::string("editable"), kSqlOpEq, paf::string(buf));
		conds.push_back(cond);
	}
	if (!conds.empty()) {
		paf::string whereClause = kSqlWhere;
		if (CalSqlJoinOr(conds, whereClause) == 0)
			sql.append(whereClause);
	}
	return 0;
}

int CalendarCollectionDaoImpl::GetCollectionsByFilterImpl(
	CalendarFilter *filter, paf::vector<CalendarCollection> *outCols)
{
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);

	paf::string tableName("tbl_calendar_calendar_collection");
	paf::string sql("");
	int colCount = filter->GetColumnCount();
	int ret = 0;
	if (colCount > 0) {
		CalendarColumnDef *defs = new CalendarColumnDef[colCount];
		int32_t *colIds = new int32_t[colCount];
		if (filter->CopySelectedColumns(defs) != 0) {
			int n = 0;
			for (int i = 0; i < colCount; ++i) {
				if (defs[i].tableId == 2)
					colIds[n++] = (int32_t)defs[i].aliasCode;
			}
			ret = BuildSelectSql(sql, tableName, colIds, n);
			if (ret == 0) {
				AppendFilterWhere(filter, sql);
				AppendOrderByAsc(paf::string("sort_order"), sql);

				dbutil::RowidResult result;
				ret = handle->Execute(sql, 0, NULL, &result, NULL, NULL);
				if (ret == 0)
					ret = ReadCollectionResults(result, colIds,
								    (unsigned int)n, outCols);
			}
		}
		delete[] colIds;
		delete[] defs;
	}
	return ret;
}

int CalendarCollectionDaoImpl::GetCollectionsByFilter(CalendarFilter *filter,
						      paf::vector<CalendarCollection> *outCols)
{
	if (GetCollectionsByFilterImpl(filter, outCols) != 0)
		return (int)0x80108613;
	return 0;
}

int CalendarCollectionDaoImpl::AppendCalendarIdWhere(const uint16_t &calendarId,
						     paf::string &sql)
{
	char buf[64];
	sce_paf_snprintf(buf, sizeof(buf), "%lld", (long long)calendarId);
	CalendarSqlCondition cond(paf::string("id"), kSqlOpEq, paf::string(buf));
	paf::vector<CalendarSqlCondition> conds;
	conds.push_back(cond);

	paf::string whereClause = kSqlWhere;
	if (CalSqlJoinOr(conds, whereClause) == 0)
		sql.append(whereClause);
	return 0;
}

int CalendarCollectionDaoImpl::BuildUpdateCollectionSql(paf::string &sql,
							dbutil::Value *values,
							paf::string *textBufs,
							const paf::string &tableName,
							const CalendarCollection *col,
							const int32_t *colIds, int colCount)
{
	sql += "UPDATE ";
	sql.append(tableName);
	sql += " SET ";
	for (int i = 0; i < colCount; ++i) {
		int colId = colIds[i];
		const CalendarColumnSchema &schema = kCalendarColumnSchema[colId];
		sql += schema.name;
		sql += " = ?";
		if (i != colCount - 1)
			sql += ", ";
		if (schema.dbType == kCalSqlTypeInteger) {
			values[i].type = SQLITE_INTEGER;
			values[i].data.integer = GetCollectionIntCol(colId, col);
		} else if (schema.dbType == kCalSqlTypeText) {
			textBufs[i] = FormatCollectionTextCol(colId, col);
			values[i].type = SQLITE_TEXT;
			values[i].size = (int)textBufs[i].size();
			values[i].data.text = textBufs[i].c_str();
		}
	}
	return 0;
}

int CalendarCollectionDaoImpl::UpdateCollectionImpl(uint16_t calendarId,
						    const CalendarCollection *col,
						    int updateKind)
{
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);

	paf::string tableName("tbl_calendar_calendar_collection");
	paf::string sql("");
	int ret = 0;

	switch (updateKind) {
	case 0: {
		dbutil::Value values[19];
		paf::vector<paf::string> textBufs;
		textBufs.reserve(19);
		for (int tb = 0; tb < 19; ++tb)
			textBufs.push_back(paf::string(""));
		ret = BuildUpdateCollectionSql(sql, values, &textBufs[0], tableName, col,
					       kColAll19, 19);
		if (ret == 0) {
			AppendCalendarIdWhere(calendarId, sql);
			ret = handle->Execute(sql, 19, values, NULL, NULL, NULL);
		}
		break;
	}
	case 1: {
		dbutil::Value values[3];
		paf::vector<paf::string> textBufs;
		textBufs.reserve(3);
		for (int tb = 0; tb < 3; ++tb)
			textBufs.push_back(paf::string(""));
		ret = BuildUpdateCollectionSql(sql, values, &textBufs[0], tableName, col,
					       kColUpdate3, 3);
		if (ret == 0) {
			AppendCalendarIdWhere(calendarId, sql);
			ret = handle->Execute(sql, 3, values, NULL, NULL, NULL);
		}
		break;
	}
	case 2: {
		dbutil::Value values[2];
		paf::vector<paf::string> textBufs;
		textBufs.reserve(2);
		for (int tb = 0; tb < 2; ++tb)
			textBufs.push_back(paf::string(""));
		ret = BuildUpdateCollectionSql(sql, values, &textBufs[0], tableName, col,
					       kColUpdate2, 2);
		if (ret == 0) {
			AppendCalendarIdWhere(calendarId, sql);
			ret = handle->Execute(sql, 2, values, NULL, NULL, NULL);
		}
		break;
	}
	case 3: {
		dbutil::Value values[1];
		paf::vector<paf::string> textBufs;
		textBufs.reserve(1);
		for (int tb = 0; tb < 1; ++tb)
			textBufs.push_back(paf::string(""));
		ret = BuildUpdateCollectionSql(sql, values, &textBufs[0], tableName, col,
					       kColUpdate1, 1);
		if (ret == 0) {
			AppendCalendarIdWhere(calendarId, sql);
			ret = handle->Execute(sql, 1, values, NULL, NULL, NULL);
		}
		break;
	}
	case 4: {
		dbutil::Value values[11];
		paf::vector<paf::string> textBufs;
		textBufs.reserve(11);
		for (int tb = 0; tb < 11; ++tb)
			textBufs.push_back(paf::string(""));
		ret = BuildUpdateCollectionSql(sql, values, &textBufs[0], tableName, col,
					       kColUpdate11, 11);
		if (ret == 0) {
			AppendCalendarIdWhere(calendarId, sql);
			ret = handle->Execute(sql, 11, values, NULL, NULL, NULL);
		}
		break;
	}
	default:
		break;
	}
	return ret;
}

int CalendarCollectionDaoImpl::UpdateCollection(uint16_t calendarId,
						const CalendarCollection *col, int updateKind)
{
	if (UpdateCollectionImpl(calendarId, col, updateKind) != 0)
		return (int)0x80108613;
	return 0;
}

int CalendarCollectionDaoImpl::DeleteCollectionImpl(uint16_t calendarId)
{
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);

	paf::string tableName("tbl_calendar_calendar_collection");
	paf::string sql("");
	sql += "DELETE FROM ";
	sql.append(tableName);
	sql += " WHERE ";
	sql += "id";
	sql += " = ?";

	dbutil::Value val;
	val.type = SQLITE_INTEGER;
	val.data.integer = (SceInt64)calendarId;
	return handle->Execute(sql, 1, &val, NULL, NULL, NULL);
}

int CalendarCollectionDaoImpl::DeleteCollection(uint16_t calendarId)
{
	if (DeleteCollectionImpl(calendarId) != 0)
		return (int)0x80108613;
	return 0;
}

int CalendarCollectionDaoImpl::GetAppStateImpl(CalendarAppState *outState)
{
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);

	paf::string tableName("tbl_application_state");
	paf::string sql("");
	int ret = BuildSelectSql(sql, tableName, kAppStateCols5, 5);
	if (ret == 0) {
		dbutil::RowidResult result;
		ret = handle->Execute(sql, 0, NULL, &result, NULL, NULL);
		if (ret == 0) {
			if ((int)result.m_rowids.size() <= 0) {
				ret = (int)0x80108607;
			} else {
				SceInt64 rowid = result.GetRowid(0);
				dbutil::RefPtr<dbutil::Record> rec;
				ret = result.OpenRecord(rowid, paf::string("*"), &rec);
				if (ret == 0 && rec.Get() != NULL) {
					dbutil::Value val;
					if (rec->GetValue(paf::string("is_init_finished"), &val) == 0)
						outState->isInitFinished = (val.data.integer != 0);
					if (rec->GetValue(
						paf::string("is_operating_recommended_calendar"),
						&val) == 0)
						outState->isOperatingRecommended =
							(val.data.integer != 0);
					if (rec->GetValue(
						paf::string("is_notified_recommended_calendar"),
						&val) == 0)
						outState->isNotifiedRecommended =
							(val.data.integer != 0);
					ret = rec->GetValue(
						paf::string("exist_unseen_recommended_calendar"),
						&val);
					if (ret == 0)
						outState->existUnseenRecommended =
							(val.data.integer != 0);
				}
			}
		}
	}
	return ret;
}

int CalendarCollectionDaoImpl::GetAppState(CalendarAppState *outState)
{
	return GetAppStateImpl(outState);
}

int CalendarCollectionDaoImpl::BindAppStateValue(dbutil::Value *val,
						 const CalendarAppState *state, int colId)
{
	switch (colId) {
	case 84:
		val->type = SQLITE_INTEGER;
		val->data.integer = state->id;
		break;
	case 85:
		val->type = SQLITE_INTEGER;
		val->data.integer = state->isInitFinished ? 1 : 0;
		break;
	case 86:
		val->type = SQLITE_INTEGER;
		val->data.integer = state->isOperatingRecommended ? 1 : 0;
		break;
	case 87:
		val->type = SQLITE_INTEGER;
		val->data.integer = state->isNotifiedRecommended ? 1 : 0;
		break;
	case 88:
		val->type = SQLITE_INTEGER;
		val->data.integer = state->existUnseenRecommended ? 1 : 0;
		break;
	default:
		break;
	}
	return 0;
}

int CalendarCollectionDaoImpl::BuildInsertAppStateSql(paf::string &sql,
						      dbutil::Value *values,
						      const paf::string &tableName,
						      const CalendarAppState *state,
						      const int32_t *colIds, int colCount)
{
	sql += "INSERT OR IGNORE INTO ";
	sql.append(tableName);
	sql += " (";
	for (int i = 0; i < colCount; ++i) {
		sql += kCalendarColumnSchema[colIds[i]].name;
		if (i != colCount - 1)
			sql += ", ";
		BindAppStateValue(&values[i], state, colIds[i]);
	}
	sql += ") values (";
	for (int i = 0; i < colCount; ++i) {
		sql += "?";
		if (i != colCount - 1)
			sql += ", ";
	}
	sql += " ) ";
	return 0;
}

int CalendarCollectionDaoImpl::InsertAppStateImpl(const CalendarAppState *state)
{
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);

	paf::string tableName("tbl_application_state");
	paf::string sql("");
	dbutil::Value values[5];
	int ret = BuildInsertAppStateSql(sql, values, tableName, state, kAppStateIns5, 5);
	if (ret == 0)
		ret = handle->Execute(sql, 5, values, NULL, NULL, NULL);
	return ret;
}

int CalendarCollectionDaoImpl::InsertAppState(const CalendarAppState *state)
{
	return InsertAppStateImpl(state);
}

int CalendarCollectionDaoImpl::BuildUpdateAppStateSql(paf::string &sql, dbutil::Value *val,
						      const paf::string &tableName,
						      const CalendarAppState *state, int colId)
{
	sql += "UPDATE ";
	sql.append(tableName);
	sql += " SET ";
	sql += kCalendarColumnSchema[colId].name;
	sql += " = ?";
	BindAppStateValue(val, state, colId);
	return 0;
}

int CalendarCollectionDaoImpl::UpdateAppStateFlagImpl(const CalendarAppState *state,
						      int flagIndex)
{
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);

	paf::string tableName("tbl_application_state");
	paf::string sql("");
	dbutil::Value val;
	int ret = 0;

	if (flagIndex == 0)
		ret = BuildUpdateAppStateSql(sql, &val, tableName, state, 85);
	else if (flagIndex == 1)
		ret = BuildUpdateAppStateSql(sql, &val, tableName, state, 86);
	else if (flagIndex == 2)
		ret = BuildUpdateAppStateSql(sql, &val, tableName, state, 87);
	else if (flagIndex == 3)
		ret = BuildUpdateAppStateSql(sql, &val, tableName, state, 88);

	if (ret == 0)
		ret = handle->Execute(sql, 1, &val, NULL, NULL, NULL);
	return ret;
}

int CalendarCollectionDaoImpl::UpdateAppStateFlag(const CalendarAppState *state, int flagIndex)
{
	return UpdateAppStateFlagImpl(state, flagIndex);
}

int CalendarCollectionDaoImpl::GetAppAuthInfoImpl(CalendarAppAuthInfo *outInfo)
{
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(0);

	paf::string tableName("tbl_app_authentication_info");
	paf::string sql("");
	int ret = BuildSelectSql(sql, tableName, kAppAuthSel3, 3);
	if (ret == 0) {
		dbutil::RowidResult result;
		ret = handle->Execute(sql, 0, NULL, &result, NULL, NULL);
		if (ret == 0) {
			if ((int)result.m_rowids.size() <= 0) {
				ret = (int)0x80108620;
			} else {
				SceInt64 rowid = result.GetRowid(0);
				dbutil::RefPtr<dbutil::Record> rec;
				ret = result.OpenRecord(rowid, paf::string("*"), &rec);
				if (ret == 0 && rec.Get() != NULL) {
					dbutil::Value val;
					if (rec->GetValue(paf::string("open_psid"), &val) == 0) {
						const char *psid =
							CalValidateStrLen(val.data.text, 64);
						outInfo->openPsid =
							paf::string(psid != NULL ? psid : "");
					}
					ret = rec->GetValue(paf::string("np_account_id"), &val);
					if (ret == 0) {
						paf::string dec("");
						const void *blobPtr =
							CalValidateBlobLen(val.data.blob,
									   val.size, 16);
						if (blobPtr != NULL) {
							char buf[17];
							sce_paf_memset(buf, 0, sizeof(buf));
							sce_paf_memcpy(buf, blobPtr, val.size);
							SceSize encLen = (SceSize)val.size;
							if (CalDecryptString(buf, &encLen, dec, 1))
								outInfo->npAccountId = dec;
						}
					}
				}
			}
		}
	}
	return ret;
}

int CalendarCollectionDaoImpl::GetAppAuthInfo(CalendarAppAuthInfo *outInfo)
{
	return GetAppAuthInfoImpl(outInfo);
}

int CalendarCollectionDaoImpl::BindAppAuthValue(dbutil::Value *val, paf::string *textBuf,
						void *encBuf, const CalendarAppAuthInfo *info,
						int colId)
{
	if (colId == 90) {
		*textBuf = info->openPsid;
		val->type = SQLITE_TEXT;
		val->size = (int)textBuf->size();
		val->data.text = textBuf->c_str();
	} else if (colId == 91) {
		SceSize encLen = 0;
		paf::string npId = info->npAccountId;
		if (CalEncryptString(npId, 16, encBuf, &encLen, 1)) {
			val->type = SQLITE_BLOB;
			val->size = (int)encLen;
			val->data.blob = encBuf;
		}
	}
	return 0;
}

int CalendarCollectionDaoImpl::BuildInsertAppAuthSql(paf::string &sql, dbutil::Value *values,
						     paf::string *textBufs, void *encBuf,
						     const paf::string &tableName,
						     const CalendarAppAuthInfo *info,
						     const int32_t *colIds, int colCount)
{
	sql += "INSERT OR IGNORE INTO ";
	sql.append(tableName);
	sql += " (";
	for (int i = 0; i < colCount; ++i) {
		sql += kCalendarColumnSchema[colIds[i]].name;
		if (i != colCount - 1)
			sql += ", ";
		BindAppAuthValue(&values[i], &textBufs[i], encBuf, info, colIds[i]);
	}
	sql += ") values (";
	for (int i = 0; i < colCount; ++i) {
		sql += "?";
		if (i != colCount - 1)
			sql += ", ";
	}
	sql += " ) ";
	return 0;
}

int CalendarCollectionDaoImpl::InsertAppAuthInfoImpl(const CalendarAppAuthInfo *info)
{
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);

	paf::string tableName("tbl_app_authentication_info");
	paf::string sql("");
	char *encBuf = new char[17];
	sce_paf_memset(encBuf, 0, 17);
	dbutil::Value values[2];
	paf::vector<paf::string> textBufs;
	textBufs.reserve(2);
	for (int tb = 0; tb < 2; ++tb)
		textBufs.push_back(paf::string(""));

	int ret = BuildInsertAppAuthSql(sql, values, &textBufs[0], encBuf, tableName, info,
					kAppAuthIns2, 2);
	if (ret == 0)
		ret = handle->Execute(sql, 2, values, NULL, NULL, NULL);
	delete[] encBuf;
	return ret;
}

int CalendarCollectionDaoImpl::InsertAppAuthInfo(const CalendarAppAuthInfo *info)
{
	return InsertAppAuthInfoImpl(info);
}

int CalendarCollectionDaoImpl::BuildUpdateAppAuthSql(paf::string &sql, dbutil::Value *values,
						     paf::string *textBufs, void *encBuf,
						     const paf::string &tableName,
						     const CalendarAppAuthInfo *info,
						     const int32_t *colIds, int colCount)
{
	sql += "UPDATE ";
	sql.append(tableName);
	sql += " SET ";
	for (int i = 0; i < colCount; ++i) {
		sql += kCalendarColumnSchema[colIds[i]].name;
		sql += " = ?";
		if (i != colCount - 1)
			sql += ", ";
		BindAppAuthValue(&values[i], &textBufs[i], encBuf, info, colIds[i]);
	}
	return 0;
}

int CalendarCollectionDaoImpl::UpdateAppAuthInfoImpl(const CalendarAppAuthInfo *info)
{
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);

	paf::string tableName("tbl_app_authentication_info");
	paf::string sql("");
	char *encBuf = new char[17];
	sce_paf_memset(encBuf, 0, 17);
	dbutil::Value values[2];
	paf::vector<paf::string> textBufs;
	textBufs.reserve(2);
	for (int tb = 0; tb < 2; ++tb)
		textBufs.push_back(paf::string(""));

	int ret = BuildUpdateAppAuthSql(sql, values, &textBufs[0], encBuf, tableName, info,
					kAppAuthUpd2, 2);
	if (ret == 0)
		ret = handle->Execute(sql, 2, values, NULL, NULL, NULL);
	delete[] encBuf;
	return ret;
}

int CalendarCollectionDaoImpl::UpdateAppAuthInfo(const CalendarAppAuthInfo *info)
{
	return UpdateAppAuthInfoImpl(info);
}
