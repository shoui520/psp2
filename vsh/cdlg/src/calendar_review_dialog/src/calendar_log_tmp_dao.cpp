/*
 * Sony CalendarCore temporary log SQLite DAO (tbl_log_tmp)
 * (0x810c58d0..0x810c764c, 0x810caa46..0x810caa84).
 */
#include <std/stdio.h>
#include <std/string.h>

#include "calendar_db_types.h"
#include "cal_sql_const.h"

static const int32_t kLogAllCols5[5] = { 92, 93, 94, 95, 96 };
static const int32_t kLogInsCols4[4] = { 93, 94, 95, 96 };

LogTmpDaoImpl::LogTmpDaoImpl()
{
}

LogTmpDaoImpl::~LogTmpDaoImpl()
{
}

paf::string LogTmpDaoImpl::FormatLogField(int colId, const CalendarLogInsertRow &row)
{
	paf::string out("");
	if (colId == 93) {
		char buf[64];
		sce_paf_snprintf(buf, sizeof(buf), "%lld", (long long)row.type);
		out = paf::string(buf);
	} else if (colId == 94) {
		out = row.dest;
	} else if (colId == 95) {
		out = row.timestamp;
	} else if (colId == 96) {
		out = row.data;
	}
	return out;
}

void LogTmpDaoImpl::BuildInsertLogSql(const paf::string &tableName, const int32_t *colIds,
				      int colCount, const CalendarLogInsertRow &row,
				      paf::string &outSql)
{
	outSql += "INSERT OR IGNORE INTO ";
	outSql.append(tableName);
	outSql += " (";
	for (int i = 0; i < colCount; ++i) {
		outSql += kCalendarColumnSchema[colIds[i]].name;
		if (i != colCount - 1)
			outSql += ", ";
	}
	outSql += ") values (";
	for (int i = 0; i < colCount; ++i) {
		outSql += "'";
		outSql.append(FormatLogField(colIds[i], row));
		outSql += "'";
		if (i != colCount - 1)
			outSql += ", ";
	}
	outSql += ")";
}

int LogTmpDaoImpl::InsertLogRecord(paf::common::SharedPtr<CalendarLogPayload> payload,
				   paf::common::SharedPtr<CalendarLogDest> dest,
				   const paf::string &sqlTimestamp)
{
	int ret = (int)0x80108630;
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);
	if (handle.get() != NULL && payload.get() != NULL && dest.get() != NULL) {
		CalendarLogInsertRow row;
		row.type = dest->GetType();
		row.dest = dest->GetDest();
		row.timestamp = sqlTimestamp;
		row.data = payload->GetPayload();

		paf::string sql("");
		paf::string tableName("tbl_log_tmp");
		BuildInsertLogSql(tableName, kLogInsCols4, 4, row, sql);

		ret = handle->Execute(sql, 0, NULL, NULL, NULL, NULL);
		if (ret != 0) {
			if (CalSqlCreateTable(handle, paf::string("tbl_log_tmp"),
					      kLogAllCols5, 5) == 0)
				ret = handle->Execute(sql, 0, NULL, NULL, NULL, NULL);
		}
	}
	return ret;
}

int LogTmpDaoImpl::SaveLog(paf::common::SharedPtr<CalendarLogPayload> payload,
			   paf::common::SharedPtr<CalendarLogDest> dest)
{
	paf::string utcStr("");
	CalGetCurrentUtcString(utcStr);
	paf::string sqlTime = CalFormatCompactToSql(utcStr);
	return InsertLogRecord(payload, dest, sqlTime);
}

int LogTmpDaoImpl::SetEntryField(const dbutil::Value *val, int colId,
				 CalendarLogTmpEntry *entry)
{
	switch (colId) {
	case 92:
		entry->id = val->data.integer;
		break;
	case 93:
		if (entry->dest.get() != NULL) {
			int32_t type = (int32_t)val->data.integer;
			entry->dest->SetType(type);
		}
		break;
	case 94: {
		paf::string destStr(val->data.text != NULL ? val->data.text : "");
		if (entry->dest.get() != NULL)
			entry->dest->SetDest(destStr);
		break;
	}
	case 95: {
		paf::string sqlTime(val->data.text != NULL ? val->data.text : "");
		entry->timestamp = CalParseSqlToCompact(sqlTime);
		break;
	}
	case 96: {
		paf::string dataStr(val->data.text != NULL ? val->data.text : "");
		if (entry->payload.get() != NULL)
			entry->payload->SetPayload(dataStr);
		break;
	}
	default:
		break;
	}
	return 0;
}

int LogTmpDaoImpl::ReadLogRecord(dbutil::RefPtr<dbutil::Record> &rec, const int32_t *colIds,
				 unsigned int colCount, CalendarLogTmpEntry *entry)
{
	int ret = 0;
	for (unsigned int i = 0; i < colCount; ++i) {
		const char *colName = kCalendarColumnSchema[colIds[i]].name;
		dbutil::Value val;
		ret = rec->GetValue(paf::string(colName), &val);
		if (ret != 0)
			break;
		ret = SetEntryField(&val, colIds[i], entry);
		if (ret != 0)
			break;
	}
	return ret;
}

int LogTmpDaoImpl::ReadLogRow(dbutil::RowidResult &result, const int32_t *colIds, int colCount,
			      int rowIndex, CalendarLogTmpEntry *entry)
{
	paf::string cols("");
	for (int i = 0; i < colCount; ++i) {
		cols += kCalendarColumnSchema[colIds[i]].name;
		if (i != colCount - 1)
			cols += ", ";
	}
	SceInt64 rowid = result.GetRowid(rowIndex);
	dbutil::RefPtr<dbutil::Record> rec;
	int ret = result.OpenRecord(rowid, cols, &rec);
	if (ret == 0 && rec.Get() != NULL) {
		dbutil::RefPtr<dbutil::Record> recCopy(rec);
		ret = ReadLogRecord(recCopy, colIds, (unsigned int)colCount, entry);
	}
	return ret;
}

void LogTmpDaoImpl::BuildSelectLogSql(const paf::string &tableName, const int32_t *colIds,
				      int colCount, paf::string &outSql)
{
	outSql += "SELECT ";
	for (int i = 0; i < colCount; ++i) {
		outSql += kCalendarColumnSchema[colIds[i]].name;
		if (i != colCount - 1)
			outSql += ", ";
	}
	outSql += " FROM ";
	outSql.append(tableName);
}

int LogTmpDaoImpl::GetAllLogsImpl(paf::vector<CalendarLogTmpEntry> *outEntries)
{
	int ret = (int)0x80108630;
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);
	if (handle.get() != NULL) {
		paf::string sql("");
		paf::string tableName("tbl_log_tmp");
		BuildSelectLogSql(tableName, kLogAllCols5, 5, sql);

		dbutil::RowidResult result;
		ret = handle->Execute(sql, 0, NULL, &result, NULL, NULL);
		if (ret == 0) {
			int count = (int)result.m_rowids.size();
			for (int i = 0; i < count; ++i) {
				CalendarLogTmpEntry entry;
				entry.payload = paf::common::SharedPtr<CalendarLogPayload>(
					new CalendarLogPayload());
				entry.dest = paf::common::SharedPtr<CalendarLogDest>(
					new CalendarLogDest());
				if (ReadLogRow(result, kLogAllCols5, 5, i, &entry) == 0)
					outEntries->push_back(entry);
			}
		}
	}
	return ret;
}

int LogTmpDaoImpl::GetAllLogs(paf::vector<CalendarLogTmpEntry> *outEntries)
{
	return GetAllLogsImpl(outEntries);
}

void LogTmpDaoImpl::BuildDeleteLogSql(const paf::string &tableName, const int64_t &id,
				      paf::string &outSql)
{
	outSql += "DELETE FROM ";
	outSql.append(tableName);
	outSql += " WHERE id = '";
	char buf[64];
	sce_paf_snprintf(buf, sizeof(buf), "%lld", (long long)id);
	outSql.append(paf::string(buf));
	outSql += "'";
}

int LogTmpDaoImpl::DeleteLogByIdImpl(const int64_t &id)
{
	int ret = (int)0x80108630;
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);
	if (handle.get() != NULL) {
		paf::string sql("");
		paf::string tableName("tbl_log_tmp");
		BuildDeleteLogSql(tableName, id, sql);
		ret = handle->Execute(sql, 0, NULL, NULL, NULL, NULL);
	}
	return ret;
}

int LogTmpDaoImpl::DeleteLogById(const int64_t &id)
{
	return DeleteLogByIdImpl(id);
}
