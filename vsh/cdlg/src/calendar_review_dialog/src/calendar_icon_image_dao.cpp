/*
 * Sony CalendarCore calendar icon image SQLite DAO (tbl_calendar_icon_image)
 * (0x810740cc..0x8107557c, 0x810bc306..0x810bc344).
 */
#include <std/stdio.h>
#include <std/string.h>

#include "calendar_db_types.h"

static const char kIconImageTable[] = "tbl_calendar_icon_image";

IconImageDaoProxy::IconImageDaoProxy()
	: m_impl(NULL)
{
	m_impl = new IconImageDaoSql();
}

IconImageDaoProxy::~IconImageDaoProxy()
{
	if (m_impl != NULL) {
		delete m_impl;
		m_impl = NULL;
	}
}

int IconImageDaoProxy::InsertIcon(uint16_t calendarId, const void *data, SceSize size)
{
	if (m_impl != NULL)
		return m_impl->InsertIcon(calendarId, data, size);
	return (int)0x80108601;
}

int IconImageDaoProxy::FindIcon(uint16_t calendarId, void **outData, SceSize *outSize)
{
	if (m_impl != NULL)
		return m_impl->FindIcon(calendarId, outData, outSize);
	return 0;
}

int IconImageDaoProxy::DeleteIcon(uint16_t calendarId)
{
	if (m_impl != NULL)
		return m_impl->DeleteIcon(calendarId);
	return (int)0x80108601;
}

__attribute__((noinline)) IconImageDaoSql::IconImageDaoSql()
{
}

IconImageDaoSql::~IconImageDaoSql()
{
}

int IconImageDaoSql::EnsureTable(const paf::string &tableName)
{
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);

	paf::string sql("");
	sql += "CREATE TABLE IF NOT EXISTS ";
	sql.append(tableName);
	sql += " (";
	sql += "id";
	sql += " INTEGER PRIMARY KEY AUTOINCREMENT, ";
	sql += "calendar_id";
	sql += " INTEGER, ";
	sql += "size";
	sql += " INTEGER, ";
	sql += "data";
	sql += " BLOB) ";

	return handle->Execute(sql, 0, NULL, NULL, NULL, NULL);
}

int IconImageDaoSql::InsertIconImpl(uint16_t calendarId, const void *data, SceSize size)
{
	paf::string tableName(kIconImageTable);
	int ret = EnsureTable(tableName);
	if (ret != 0)
		return ret;

	paf::string sql("");
	sql += "INSERT INTO ";
	sql.append(tableName);
	sql += " (";
	sql += "calendar_id";
	sql += ", ";
	sql += "size";
	sql += ", ";
	sql += "data";
	sql += ") values (?,?,?)";

	dbutil::Value values[3];
	values[0].type = SQLITE_INTEGER;
	values[0].data.integer = (SceInt64)calendarId;
	values[1].type = SQLITE_INTEGER;
	values[1].data.integer = (SceInt64)size;
	values[2].type = SQLITE_BLOB;
	values[2].size = (int)size;
	values[2].data.blob = data;

	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);
	return handle->Execute(sql, 3, values, NULL, NULL, NULL);
}

int IconImageDaoSql::InsertIcon(uint16_t calendarId, const void *data, SceSize size)
{
	if (InsertIconImpl(calendarId, data, size) != 0)
		return (int)0x80108613;
	return 0;
}

int IconImageDaoSql::FindIconImpl(uint16_t calendarId, void **outData, SceSize *outSize)
{
	paf::string tableName(kIconImageTable);
	int ret = EnsureTable(tableName);
	if (ret != 0)
		return ret;

	paf::string sql("");
	sql += "SELECT * FROM ";
	sql.append(tableName);
	sql += " WHERE ";
	sql += "calendar_id";
	sql += " = ";

	char idBuf[64];
	sce_paf_snprintf(idBuf, sizeof(idBuf), "%lld", (long long)calendarId);
	sql.append(paf::string(idBuf));

	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(0);
	dbutil::RowidResult result;
	result.Prepare(sql, 0, NULL);
	ret = handle->Execute(sql, 0, NULL, &result, NULL, NULL);
	if (ret == 0 && (int)result.m_rowids.size() > 0) {
		paf::string cols("");
		cols += "size";
		cols += ", ";
		cols += "data";

		SceInt64 rowid = result.GetRowid(0);
		dbutil::RefPtr<dbutil::Record> rec;
		result.OpenRecord(rowid, cols, &rec);
		if (rec.Get() != NULL) {
			dbutil::Value val;
			rec->GetValue(paf::string("size"), &val);
			*outSize = (SceSize)val.data.integer;
			rec->GetValue(paf::string("data"), &val);
			*outData = new char[*outSize];
			sce_paf_memset(*outData, 0, *outSize);
			sce_paf_memcpy(*outData, val.data.blob, *outSize);
		}
	}
	return ret;
}

int IconImageDaoSql::FindIcon(uint16_t calendarId, void **outData, SceSize *outSize)
{
	if (FindIconImpl(calendarId, outData, outSize) != 0)
		return (int)0x80108613;
	return 0;
}

int IconImageDaoSql::DeleteIconImpl(uint16_t calendarId)
{
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);

	paf::string tableName(kIconImageTable);
	paf::string sql("");
	sql += "DELETE FROM ";
	sql.append(tableName);
	sql += " WHERE ";
	sql += "calendar_id";
	sql += " = ?";

	dbutil::Value val;
	val.type = SQLITE_INTEGER;
	val.data.integer = (SceInt64)calendarId;
	return handle->Execute(sql, 1, &val, NULL, NULL, NULL);
}

int IconImageDaoSql::DeleteIcon(uint16_t calendarId)
{
	if (DeleteIconImpl(calendarId) != 0)
		return (int)0x80108613;
	return 0;
}
