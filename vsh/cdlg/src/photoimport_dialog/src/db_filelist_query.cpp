/*
 * Shared DB-backed FileList query engine: DBDisposer, DBDisposer32,
 * SceDBDCNDelegator32, DBResultIterator32, DBMultistageIteratorFactory32,
 * ScePafFileListDBDataQuery, UpdateAccessorJob, and DBVisualizer.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include <versatileparam/idparam.h>
#include "db_filelist_query.h"

using namespace paf;

DBDisposer::DBDisposer(dbutil::RowCache *cache)
	: common::SlotJobItem("DBDisposer", NULL)
	, m_cache(cache)
{
}

DBDisposer::~DBDisposer()
{
	if (m_cache != NULL) {
		delete m_cache;
		m_cache = NULL;
	}
}

SceInt32 DBDisposer::Run()
{
	if (m_cache != NULL) {
		delete m_cache;
		m_cache = NULL;
	}
	return SCE_OK;
}

void DBDisposer::Finish(SceInt32 result)
{
	(void)result;
}

DBDisposer32::DBDisposer32(dbutil::RowCache *cache, dbutil::RowidResult *rowidResult)
	: common::SlotJobItem("DBDisposer32", NULL)
	, m_cache(cache)
	, m_rowidResult(rowidResult)
{
}

DBDisposer32::~DBDisposer32()
{
	if (m_cache != NULL) {
		delete m_cache;
		m_cache = NULL;
	}
	if (m_rowidResult != NULL) {
		delete m_rowidResult;
		m_rowidResult = NULL;
	}
}

SceInt32 DBDisposer32::Run()
{
	if (m_cache != NULL) {
		delete m_cache;
		m_cache = NULL;
	}
	if (m_rowidResult != NULL) {
		delete m_rowidResult;
		m_rowidResult = NULL;
	}
	return SCE_OK;
}

void DBDisposer32::Finish(SceInt32 result)
{
	(void)result;
}

SceDBDCNDelegator32::SceDBDCNDelegator32()
	: m_connection(NULL)
	, m_mutex("SceDBDCNDelegator32Mutex", 0)
	, m_listeners()
	, m_changeCount(0)
{
}

SceDBDCNDelegator32::~SceDBDCNDelegator32()
{
	Detach();
}

void SceDBDCNDelegator32::Attach(dbutil::Connection *connection)
{
	m_mutex.Lock();
	if (m_connection != NULL)
		m_connection->RemoveListener(this);
	m_connection = connection;
	if (m_connection != NULL)
		m_connection->AddListener(this);
	m_mutex.Unlock();
}

void SceDBDCNDelegator32::Detach()
{
	m_mutex.Lock();
	if (m_connection != NULL) {
		m_connection->RemoveListener(this);
		m_connection = NULL;
	}
	m_listeners.clear();
	m_mutex.Unlock();
}

void SceDBDCNDelegator32::AddNotifyListener(DBChangeNotifyCallback cb, void *userData)
{
	if (cb == NULL)
		return;
	m_mutex.Lock();
	for (size_t idx = 0; idx < m_listeners.size(); ++idx) {
		if (m_listeners[idx].callback == cb && m_listeners[idx].userData == userData) {
			m_mutex.Unlock();
			return;
		}
	}
	ListenerEntry entry;
	entry.callback = cb;
	entry.userData = userData;
	m_listeners.push_back(entry);
	m_mutex.Unlock();
}

void SceDBDCNDelegator32::RemoveNotifyListener(DBChangeNotifyCallback cb, void *userData)
{
	m_mutex.Lock();
	for (size_t idx = 0; idx < m_listeners.size(); ++idx) {
		if (m_listeners[idx].callback == cb && m_listeners[idx].userData == userData) {
			m_listeners[idx] = m_listeners[m_listeners.size() - 1];
			m_listeners.pop_back();
			break;
		}
	}
	m_mutex.Unlock();
}

void SceDBDCNDelegator32::ClearPendingChangeCount()
{
	m_mutex.Lock();
	m_changeCount = 0;
	m_mutex.Unlock();
}

void SceDBDCNDelegator32::OnEvent(dbutil::Event *event)
{
	m_mutex.Lock();
	++m_changeCount;
	vector<ListenerEntry> snapshot = m_listeners;
	m_mutex.Unlock();

	SceInt32 eventType = (event != NULL) ? event->type : 0;
	SceInt64 rowid = (event != NULL) ? event->rowid : 0;
	for (size_t idx = 0; idx < snapshot.size(); ++idx) {
		if (snapshot[idx].callback != NULL)
			snapshot[idx].callback(eventType, rowid, snapshot[idx].userData);
	}
}

DBResultIterator32::DBResultIterator32()
	: m_connection(NULL)
	, m_rowCache(NULL)
	, m_rowidResult(NULL)
	, m_disposeSlots()
	, m_sql()
	, m_countSql()
	, m_pageSize(64)
	, m_totalRows(0)
{
	m_disposeSlots.Grow(1);
}

DBResultIterator32::~DBResultIterator32()
{
	m_disposeSlots.Cancel(0);
	DisposeImmediate();
}

void DBResultIterator32::DisposeImmediate()
{
	if (m_rowCache != NULL) {
		delete m_rowCache;
		m_rowCache = NULL;
	}
	if (m_rowidResult != NULL) {
		delete m_rowidResult;
		m_rowidResult = NULL;
	}
	m_totalRows = 0;
}

void DBResultIterator32::DisposeAsync()
{
	if (m_rowCache == NULL && m_rowidResult == NULL) {
		m_totalRows = 0;
		return;
	}
	if (job::JobQueue::default_queue != NULL) {
		if (m_rowidResult == NULL) {
			common::SharedPtr<job::JobItem> disp(new DBDisposer(m_rowCache));
			m_rowCache = NULL;
			m_disposeSlots.Enqueue(0, job::JobQueue::default_queue, disp);
		} else {
			common::SharedPtr<job::JobItem> disp(
				new DBDisposer32(m_rowCache, m_rowidResult));
			m_rowCache = NULL;
			m_rowidResult = NULL;
			m_disposeSlots.Enqueue(0, job::JobQueue::default_queue, disp);
		}
		m_totalRows = 0;
		return;
	}
	DisposeImmediate();
}

SceInt32 DBResultIterator32::Initialize(dbutil::Connection *connection,
					const string &sql,
					const string &countSql,
					SceInt32 pageSize)
{
	DisposeImmediate();
	m_connection = connection;
	m_sql = sql;
	m_countSql = countSql;
	m_pageSize = (pageSize > 0) ? pageSize : 64;
	if (m_connection == NULL || m_sql.empty())
		return -1;

	dbutil::RowCacheParam cacheParam;
	cacheParam.sql = m_sql;
	cacheParam.countSql = m_countSql;
	cacheParam.offset = 0;
	cacheParam.pageSize = m_pageSize;
	cacheParam.heap = NULL;
	m_rowCache = new dbutil::RowCache(m_connection, cacheParam);

	dbutil::RefPtr<dbutil::Statement> stmt;
	SceInt32 ret = m_connection->Prepare(m_sql, &stmt);
	if (ret >= 0 && stmt.operator->() != NULL) {
		m_rowidResult = new dbutil::RowidResult();
		if (m_rowidResult != NULL) {
			m_rowidResult->Load(m_connection, stmt);
			m_totalRows = (SceInt32)m_rowidResult->m_rowids.size();
		}
	}

	if (m_totalRows == 0 && !m_countSql.empty()) {
		dbutil::RefPtr<dbutil::Statement> countStmt;
		if (m_connection->Prepare(m_countSql, &countStmt) >= 0 &&
		    countStmt.operator->() != NULL) {
			if (countStmt->Step(1) == SQLITE_ROW) {
				dbutil::Value val;
				if (countStmt->GetValue(0, &val) == 0 &&
				    val.type == SQLITE_INTEGER) {
					m_totalRows = (SceInt32)val.data.integer;
				}
			}
		}
	}
	return SCE_OK;
}

SceInt64 DBResultIterator32::GetRowIdAt(SceInt32 index)
{
	if (m_rowidResult == NULL || index < 0 || index >= m_totalRows)
		return 0;
	return m_rowidResult->GetRowid(index);
}

bool DBResultIterator32::ReadColumnInt64(SceInt32 rowIndex, const char *colName,
					 SceInt64 &outVal)
{
	if (m_rowCache == NULL || colName == NULL || rowIndex < 0)
		return false;
	common::SharedPtr<dbutil::CachedRow> row = m_rowCache->GetRow(rowIndex);
	if (row.get() == NULL || row->values.get() == NULL)
		return false;

	string colKey(colName);
	dbutil::ColumnName targetCol(colKey);
	dbutil::RefPtr<dbutil::ColumnValue> colVal = row->values->Find(targetCol);
	if (colVal.operator->() == NULL)
		return false;
	colVal->AddRef();
	bool ok = false;
	if (colVal->m_type == SQLITE_INTEGER) {
		outVal = colVal->m_data.integer;
		ok = true;
	}
	colVal->Release();
	return ok;
}

bool DBResultIterator32::ReadColumnText(SceInt32 rowIndex, const char *colName,
					string &outVal)
{
	if (m_rowCache == NULL || colName == NULL || rowIndex < 0)
		return false;
	common::SharedPtr<dbutil::CachedRow> row = m_rowCache->GetRow(rowIndex);
	if (row.get() == NULL || row->values.get() == NULL)
		return false;

	string colKey(colName);
	dbutil::ColumnName targetCol(colKey);
	dbutil::RefPtr<dbutil::ColumnValue> colVal = row->values->Find(targetCol);
	if (colVal.operator->() == NULL)
		return false;
	colVal->AddRef();
	bool ok = false;
	if (colVal->m_type == SQLITE_TEXT && colVal->m_data.text != NULL) {
		outVal = colVal->m_data.text;
		ok = true;
	}
	colVal->Release();
	return ok;
}

bool DBResultIterator32::ReadColumnBlob(SceInt32 rowIndex, const char *colName,
					vector<SceUInt8> &outBlob)
{
	if (m_rowCache == NULL || colName == NULL || rowIndex < 0)
		return false;
	common::SharedPtr<dbutil::CachedRow> row = m_rowCache->GetRow(rowIndex);
	if (row.get() == NULL || row->values.get() == NULL)
		return false;

	string colKey(colName);
	dbutil::ColumnName targetCol(colKey);
	dbutil::RefPtr<dbutil::ColumnValue> colVal = row->values->Find(targetCol);
	if (colVal.operator->() == NULL)
		return false;
	colVal->AddRef();
	bool ok = false;
	if (colVal->m_type == SQLITE_BLOB && colVal->m_data.blob != NULL &&
	    colVal->m_size > 0) {
		outBlob.resize((size_t)colVal->m_size);
		sce_paf_memcpy(&outBlob[0], colVal->m_data.blob,
			       (size_t)colVal->m_size);
		ok = true;
	}
	colVal->Release();
	return ok;
}

SceInt32 DBResultIterator32::OpenRowRecord(SceInt32 rowIndex, const string &columns,
					   dbutil::RefPtr<dbutil::Record> *outRecord)
{
	if (m_rowidResult == NULL || outRecord == NULL || rowIndex < 0)
		return -1;
	SceInt64 rowid = m_rowidResult->GetRowid(rowIndex);
	if (rowid <= 0)
		return -1;
	return m_rowidResult->OpenRecord(rowid, columns, outRecord);
}

DBMultistageIteratorFactory32::DBMultistageIteratorFactory32(
	dbutil::Connection *connection, SceInt32 initialPageSize, SceInt32 fullPageSize)
	: m_connection(connection)
	, m_initialPageSize(initialPageSize > 0 ? initialPageSize : 32)
	, m_fullPageSize(fullPageSize > 0 ? fullPageSize : 128)
{
}

DBMultistageIteratorFactory32::~DBMultistageIteratorFactory32()
{
}

DBResultIterator32 *DBMultistageIteratorFactory32::CreateStageIterator(
	const string &baseSql, const string &whereClause, const string &orderClause,
	bool initialStage)
{
	if (m_connection == NULL || baseSql.empty())
		return NULL;

	string fullSql = baseSql;
	if (!whereClause.empty()) {
		fullSql += " WHERE ";
		fullSql += whereClause.c_str();
	}
	if (!orderClause.empty())
		fullSql += orderClause.c_str();

	string countSql = "SELECT COUNT(*) FROM (";
	countSql += fullSql.c_str();
	countSql += ")";

	DBResultIterator32 *iter = new DBResultIterator32();
	if (iter == NULL)
		return NULL;
	SceInt32 pageSz = initialStage ? m_initialPageSize : m_fullPageSize;
	if (iter->Initialize(m_connection, fullSql, countSql, pageSz) < 0) {
		delete iter;
		return NULL;
	}
	return iter;
}

SceInt32 DBMultistageIteratorFactory32::ExecuteRowCount(const string &tableName,
							const string &whereClause)
{
	if (m_connection == NULL || tableName.empty())
		return 0;
	string sql = "SELECT COUNT(*) FROM ";
	sql += tableName.c_str();
	if (!whereClause.empty()) {
		sql += " WHERE ";
		sql += whereClause.c_str();
	}
	dbutil::RefPtr<dbutil::Statement> stmt;
	if (m_connection->Prepare(sql, &stmt) < 0 || stmt.operator->() == NULL)
		return 0;
	if (stmt->Step(1) == SQLITE_ROW) {
		dbutil::Value val;
		if (stmt->GetValue(0, &val) == 0 && val.type == SQLITE_INTEGER)
			return (SceInt32)val.data.integer;
	}
	return 0;
}

ScePafFileListDBDataQuery::ScePafFileListDBDataQuery(
	dbutil::Connection *connection, const string &querySql, const string &countSql,
	SceInt32 pageSize, DBResultIterator32 *targetIterator,
	DBQueryCompleteCallback callback, void *userData)
	: common::SlotJobItem("ScePafFileListDBDataQuery", NULL)
	, m_connection(connection)
	, m_querySql(querySql)
	, m_countSql(countSql)
	, m_pageSize(pageSize)
	, m_targetIterator(targetIterator)
	, m_callback(callback)
	, m_userData(userData)
	, m_fetchedCount(0)
{
}

ScePafFileListDBDataQuery::~ScePafFileListDBDataQuery()
{
}

SceInt32 ScePafFileListDBDataQuery::Run()
{
	if (m_canceled || m_connection == NULL || m_targetIterator == NULL)
		return -1;
	SceInt32 ret = m_targetIterator->Initialize(m_connection, m_querySql,
						    m_countSql, m_pageSize);
	if (ret < 0)
		return ret;
	m_fetchedCount = (SceUInt32)m_targetIterator->GetRowCount();
	return SCE_OK;
}

void ScePafFileListDBDataQuery::Finish(SceInt32 result)
{
	if (m_canceled)
		return;
	if (m_callback != NULL)
		m_callback(result, m_fetchedCount, m_userData);
}

UpdateAccessorJob::UpdateAccessorJob(BasicCellSource *cellSource,
				     DBResultIterator32 *iterator,
				     SceInt32 displayMode,
				     DBQueryCompleteCallback callback,
				     void *userData)
	: common::SlotJobItem("UpdateAccessorJob", NULL)
	, m_cellSource(cellSource)
	, m_iterator(iterator)
	, m_displayMode(displayMode)
	, m_callback(callback)
	, m_userData(userData)
	, m_rowCount(0)
{
}

UpdateAccessorJob::~UpdateAccessorJob()
{
}

SceInt32 UpdateAccessorJob::Run()
{
	if (m_canceled || m_iterator == NULL)
		return -1;
	m_rowCount = (SceUInt32)m_iterator->GetRowCount();
	return SCE_OK;
}

void UpdateAccessorJob::Finish(SceInt32 result)
{
	if (m_canceled)
		return;
	if (result == SCE_OK && m_cellSource != NULL)
		m_cellSource->SetCellCount(m_rowCount, m_displayMode);
	if (m_callback != NULL)
		m_callback(result, m_rowCount, m_userData);
}

DBVisualizer::DBVisualizer(Plugin *plugin, DBResultIterator32 *iterator)
	: FileListVisualizer()
	, m_iterator(iterator)
{
	m_plugin = plugin;
}

DBVisualizer::~DBVisualizer()
{
}

bool DBVisualizer::IsInherit(const char *typeName) const
{
	if (typeName != NULL && sce_paf_strcmp(typeName, TypeName()) == 0)
		return true;
	return FileListVisualizer::IsInherit(typeName);
}

const char *DBVisualizer::GetTypeName(void) const
{
	return TypeName();
}

bool DBVisualizer::BindTextColumn(SceInt32 rowIndex, const char *colName,
				  const IDParam &widgetId, SceInt32 partIndex)
{
	if (m_iterator == NULL || colName == NULL)
		return false;
	string utf8Val;
	if (!m_iterator->ReadColumnText(rowIndex, colName, utf8Val))
		return false;
	wstring wideVal;
	common::Utf8ToUtf16(utf8Val, &wideVal, 8);
	SetItemText(widgetId, wideVal, partIndex);
	return true;
}

void DBVisualizer::ApplySelectionVisuals(bool showShadow, bool multiSelect, bool checked,
					 ui::Widget *hostWidget)
{
	SetCommonShadowVisible(showShadow);
	FileListCheckBoxOption cbOpt;
	cbOpt.templateId = IDParam("filelist_template_common_check_box");
	cbOpt.animate = false;
	cbOpt.parent = hostWidget;
	SceInt32 cbState = 0;
	if (multiSelect)
		cbState = checked ? 2 : 1;
	SetCheckBoxState(cbState, cbOpt);
}
