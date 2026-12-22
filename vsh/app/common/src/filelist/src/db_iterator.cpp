/*
 * DBConnectionHolder, DBIterator, DBListControlIterator, DBResultIterator,
 * DBBasicResultIterator, DBIteratorFactory, DBBasicIteratorFactory, DBRecordAccessor.
 */
#include "../db_filelist.h"

#include <sce_atomic.h>
#include <sqlite3.h>
#include <std/stdlib.h>
#include <common/shared_string.h>

namespace filelist {

namespace {

struct DBDisposeTask {
	dbutil::Connection *connection;
	dbutil::Result *result;
};

void DBDisposerTaskFunc(void *userdata)
{
	DBDisposeTask *task = static_cast<DBDisposeTask *>(userdata);
	if (task->result != NULL)
		delete task->result;
	if (task->connection != NULL)
		delete task->connection;
	delete task;
}

struct DBBasicSyncContext {
	DBSyncController *controller;
	DBListControlIterator *iterator;
	dbutil::RowidResult::RowidList newRows;
	SceInt32 diffOp;
	SceInt64 diffRowid;
	SceInt32 diffIndex;
	SceInt32 diffSpanOrTarget;

	DBBasicSyncContext(DBSyncController *ctrl, DBListControlIterator *iter)
		: controller(ctrl),
		  iterator(iter),
		  newRows(),
		  diffOp(0),
		  diffRowid(0),
		  diffIndex(0),
		  diffSpanOrTarget(0)
	{
	}
};

static inline __attribute__((always_inline))
void NotifyVisibleVisualizers(paf::ui::filelist::CellListAccessor &accessor)
{
	paf::vector<paf::ui::filelist::IDPair> exists;
	accessor.GetExists(exists);
	for (paf::vector<paf::ui::filelist::IDPair>::iterator it = exists.begin();
	     it != exists.end(); ++it) {
		paf::ui::ListItem *item = accessor.ScePafWidget_95A143BF(it->m_index);
		if (item == NULL)
			continue;
		paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
			paf::ui::filelist::GetVisualizer(item);
		if (vis.get() != NULL && vis->IsInherit(DBVisualizer::TypeName())) {
			DBVisualizer *dbVis = static_cast<DBVisualizer *>(vis.get());
			paf::intrusive_ptr<DBRecordAccessor> rec = dbVis->m_recordAccessor;
			if (rec.get() != NULL && rec->m_locked)
				dbVis->RequestRefresh();
		}
	}
}

void ApplyBasicDiffCallback(paf::ui::filelist::CellListAccessor &accessor, void *userdata)
{
	DBBasicSyncContext *ctx = static_cast<DBBasicSyncContext *>(userdata);
	SceInt32 mode = ctx->controller->GetRefreshMode();

	if (mode == 1) {
		uint32_t curNum = accessor.GetNum();
		accessor.Delete(0, curNum);
		accessor.Insert(0, ctx->newRows.size());
		ctx->iterator->SwapRowids(ctx->newRows);
		ctx->newRows.clear();
		return;
	}

	if (mode == 2) {
		SceInt32 newCount = static_cast<SceInt32>(ctx->newRows.size());
		paf::vector<paf::ui::filelist::IDPair> exists;
		accessor.GetExists(exists);
		for (paf::vector<paf::ui::filelist::IDPair>::iterator it = exists.begin();
		     it != exists.end(); ++it) {
			SceInt32 idx = it->m_index;
			if (idx >= newCount || it->m_id != ctx->newRows[idx]) {
				accessor.Delete(idx, 1);
				paf::vector<paf::ui::filelist::IDPair>::iterator next = it;
				++next;
				for (; next != exists.end(); ++next)
					--next->m_index;
			}
		}
		uint32_t curNum = accessor.GetNum();
		if (curNum < static_cast<uint32_t>(newCount))
			accessor.Insert(curNum, static_cast<uint32_t>(newCount) - curNum);
		else if (curNum > static_cast<uint32_t>(newCount))
			accessor.Delete(newCount, curNum - static_cast<uint32_t>(newCount));

		ctx->iterator->SwapRowids(ctx->newRows);
		ctx->newRows.clear();
		NotifyVisibleVisualizers(accessor);
		return;
	}

	if (mode == 3) {
		ctx->iterator->GetRowids();
		switch (ctx->diffOp) {
		case 0:
			ctx->iterator->InsertRowid(ctx->diffIndex, ctx->diffRowid);
			accessor.Insert(ctx->diffIndex, 1);
			break;
		case 1:
			ctx->iterator->EraseRowids(ctx->diffIndex, 1);
			accessor.Delete(ctx->diffIndex, 1);
			ctx->iterator->InsertRowid(ctx->diffSpanOrTarget, ctx->diffRowid);
			accessor.Insert(ctx->diffSpanOrTarget, 1);
			break;
		case 2:
			ctx->iterator->EraseRowids(ctx->diffIndex, ctx->diffSpanOrTarget);
			accessor.Delete(ctx->diffIndex, ctx->diffSpanOrTarget);
			break;
		case 3:
			NotifyVisibleVisualizers(accessor);
			break;
		default:
			break;
		}
	}
}

static inline __attribute__((always_inline))
void AssignBindValuesToRowCacheParam(paf::common::SharedPtr<dbutil::RowCacheObject> &dst,
				     const paf::common::SharedPtr<OwnedValueList> &src)
{
	dst.reset();
	if (src.get() != NULL) {
		dst.m_ptr = reinterpret_cast<dbutil::RowCacheObject *>(src.m_ptr);
		dst.m_ref_counter =
			reinterpret_cast<paf::common::SharedPtr<dbutil::RowCacheObject>::RefCounter *>(
				src.m_ref_counter);
		dst.m_ref_counter->inc_counter();
	}
}

} /* anonymous namespace */

/* ---- DBConnectionHolder ---- */

DBConnectionHolder::DBConnectionHolder()
	: m_connection(new dbutil::Connection()),
	  m_owned(true)
{
}

DBConnectionHolder::DBConnectionHolder(dbutil::Connection *connection)
	: m_connection(connection),
	  m_owned(false)
{
}

DBConnectionHolder::~DBConnectionHolder()
{
	if (m_owned && m_connection != NULL) {
		DBDisposeTask *task = new DBDisposeTask();
		if (task != NULL) {
			task->connection = m_connection;
			task->result = NULL;
		}
		paf::ui::filelist::Manager::PostTask(
			paf::ui::filelist::Manager::QUEUE_TYPE_FAST,
			"DBDisposer", &DBDisposerTaskFunc, task);
	}
}

/* ---- DBIterator ---- */

const char *DBIterator::TypeName()
{
	return "db_iterator";
}

bool DBIterator::IsInherit(const char *type) const
{
	return type == DBIterator::TypeName();
}

const char *DBIterator::GetTypeName() const
{
	return DBIterator::TypeName();
}

SceInt32 DBIterator::FindIndex(SceInt64 rowid, SceInt32 hintIndex)
{
	SceInt32 count = static_cast<SceInt32>(m_rowids.size());
	if (count == 0)
		return -1;

	SceInt32 start = 0;
	if (hintIndex >= 0 && hintIndex < count) {
		if (m_rowids[hintIndex] == rowid)
			return hintIndex;
		if (hintIndex >= 64)
			start = hintIndex - 64;
	}

	for (SceInt32 i = start; i < count; ++i) {
		if (m_rowids[i] == rowid)
			return i;
	}
	for (SceInt32 i = 0; i < start; ++i) {
		if (m_rowids[i] == rowid)
			return i;
	}
	return -1;
}

SceInt64 DBIterator::GetRowidAt(SceInt32 index)
{
	if (index < 0 || index >= static_cast<SceInt32>(m_rowids.size()))
		return -1;
	return m_rowids[index];
}

bool DBIterator::IsChanged()
{
	return m_changed;
}

void DBIterator::ClearChanged()
{
	sceAtomicMemoryBarrier();
	m_changed = false;
	sceAtomicMemoryBarrier();
}

void DBIterator::OnCommit(dbutil::Event *event)
{
	(void)event;
	sceAtomicMemoryBarrier();
	m_changed = true;
	sceAtomicMemoryBarrier();
}

/* ---- DBListControlIterator ---- */

const char *DBListControlIterator::TypeName()
{
	return "db_list_control_iterator";
}

bool DBListControlIterator::IsInherit(const char *type) const
{
	return type == DBListControlIterator::TypeName() || DBIterator::IsInherit(type);
}

const char *DBListControlIterator::GetTypeName() const
{
	return DBListControlIterator::TypeName();
}

dbutil::RowidResult::RowidList *DBListControlIterator::GetRowids()
{
	return &m_rowids;
}

void DBListControlIterator::SwapRowids(RowidList &other)
{
	m_rowids.swap(other);
	m_rowCount = static_cast<int>(m_rowids.size());
}

void DBListControlIterator::InsertRowid(SceInt32 index, SceInt64 rowid)
{
	m_rowids.insert(m_rowids.begin() + index, rowid);
	m_rowCount = static_cast<int>(m_rowids.size());
}

void DBListControlIterator::EraseRowids(SceInt32 index, SceInt32 count)
{
	m_rowids.erase(m_rowids.begin() + index, m_rowids.begin() + index + count);
	m_rowCount = static_cast<int>(m_rowids.size());
}

void DBListControlIterator::MoveRowid(SceUInt32 from, SceUInt32 to)
{
	SceInt64 val = m_rowids[from];
	if (from < to) {
		for (SceUInt32 i = from; i < to; ++i)
			m_rowids[i] = m_rowids[i + 1];
	} else {
		for (SceUInt32 i = from; i > to; --i)
			m_rowids[i] = m_rowids[i - 1];
	}
	m_rowids[to] = val;
}

SceInt32 DBListControlIterator::ReloadRows(RowidList &outRows)
{
	int count = 0;
	int res = LoadRows(m_statement, m_column, &count, &outRows);
	m_statement->Reset();
	return res;
}

/* ---- DBResultIterator ---- */

const char *DBResultIterator::TypeName()
{
	return "db_result_iterator";
}

bool DBResultIterator::IsInherit(const char *type) const
{
	return type == DBResultIterator::TypeName();
}

/* ---- DBBasicResultIterator ---- */

const char *DBBasicResultIterator::TypeName()
{
	return "db_basic_result_iterator";
}

bool DBBasicResultIterator::IsInherit(const char *type) const
{
	return type == DBBasicResultIterator::TypeName() || DBResultIterator::IsInherit(type);
}

const char *DBBasicResultIterator::GetTypeName() const
{
	return DBBasicResultIterator::TypeName();
}

DBBasicResultIterator::DBBasicResultIterator(
	paf::intrusive_ptr<DBConnectionHolder> connHolder,
	const paf::string &sql,
	const OwnedValueList *bindValues,
	const dbutil::RowidResult::RowidAllocator &alloc,
	SceUInt32 reserveCount)
	: m_connHolder(connHolder),
	  m_iterator(new DBListControlIterator(alloc)),
	  m_lastIndex(-1)
{
	paf::vector<dbutil::Value> values;
	const dbutil::Value *valPtr = NULL;
	int valCount = 0;

	if (bindValues != NULL && !bindValues->empty()) {
		values.resize(bindValues->size());
		for (size_t i = 0; i < bindValues->size(); ++i)
			values[i] = (*bindValues)[i];
		valPtr = &values[0];
		valCount = static_cast<int>(values.size());
	}

	if (reserveCount != 0 && m_iterator != NULL &&
	    m_iterator->IsInherit(DBListControlIterator::TypeName())) {
		dbutil::RowidResult::RowidList *rowids = m_iterator->GetRowids();
		if (rowids->capacity() < reserveCount)
			rowids->reserve(reserveCount);
	}

	m_connHolder->GetConnection()->Execute(sql, valCount, valPtr, m_iterator, NULL, NULL);
}

#ifdef FILELIST_INLINE_BASIC_ITER_DTOR
inline
#endif
DBBasicResultIterator::~DBBasicResultIterator()
{
	if (m_iterator != NULL) {
		DBDisposeTask *task = new DBDisposeTask();
		if (task != NULL) {
			task->connection = NULL;
			task->result = m_iterator;
		}
		paf::ui::filelist::Manager::PostTask(
			paf::ui::filelist::Manager::QUEUE_TYPE_FAST,
			"DBDisposer", &DBDisposerTaskFunc, task);
	}
}

paf::intrusive_ptr<DBConnectionHolder> DBBasicResultIterator::GetConnectionHolder()
{
	return m_connHolder;
}

SceInt32 DBBasicResultIterator::GetCount()
{
	return m_iterator->m_rowCount;
}

SceInt64 DBBasicResultIterator::GetID(SceInt32 index)
{
	m_lastIndex = index;
	return m_iterator->GetRowidAt(index);
}

SceInt32 DBBasicResultIterator::FindIndex(SceInt64 id)
{
	return m_iterator->FindIndex(id, m_lastIndex);
}

paf::common::SharedPtr<dbutil::ColumnValueList> DBBasicResultIterator::OpenRecordById(
	SceInt64 id, const paf::string &columns, void *heap)
{
	if (columns.empty())
		return paf::common::SharedPtr<dbutil::ColumnValueList>();

	dbutil::ColumnValueList::ValueAllocator alloc(heap);
	paf::common::SharedPtr<dbutil::ColumnValueList> list(new dbutil::ColumnValueList(alloc));

	dbutil::RefPtr<dbutil::Record> record;
	m_iterator->OpenRecord(id, columns, &record);

	SceUInt32 colCount = (record.Get() != NULL) ? static_cast<SceUInt32>(record->m_columnCount) : 0;
	paf::common::SharedStringSet names;
	for (SceUInt32 i = 0; i < colCount; ++i) {
		dbutil::Value val;
		if (record->GetValue(static_cast<int>(i), &val) == 0) {
			dbutil::RefPtr<dbutil::ColumnValue> cv(
				new dbutil::ColumnValue(val, heap, &names, NULL, NULL));
			list->push_back(cv);
		}
	}
	return list;
}

paf::common::SharedPtr<dbutil::ColumnValueList> DBBasicResultIterator::OpenRecordByIndex(
	SceInt32 index, const paf::string &columns, void *heap)
{
	if (index < 0 || index >= GetCount())
		return paf::common::SharedPtr<dbutil::ColumnValueList>();
	return OpenRecordById(m_iterator->GetRowidAt(index), columns, heap);
}

bool DBBasicResultIterator::IsChanged()
{
	return m_iterator->IsChanged();
}

#ifndef FILELIST_RESULT_ITERATOR_BASE_DRAG
bool DBBasicResultIterator::IsDraggable()
{
	return m_iterator != NULL && m_iterator->IsInherit(DBListControlIterator::TypeName());
}

void DBBasicResultIterator::MoveItem(SceInt32 from, SceInt32 to)
{
	if (m_iterator != NULL && m_iterator->IsInherit(DBListControlIterator::TypeName()))
		m_iterator->MoveRowid(static_cast<SceUInt32>(from), static_cast<SceUInt32>(to));
}
#endif

void DBBasicResultIterator::Refresh(DBSyncController *controller)
{
	if (m_iterator == NULL || !m_iterator->IsInherit(DBListControlIterator::TypeName()))
		return;

	DBBasicSyncContext ctx(controller, m_iterator);
	SceInt32 mode = controller->GetRefreshMode();

	if (mode == 1 || mode == 2) {
		m_iterator->ClearChanged();
		if (m_iterator->ReloadRows(ctx.newRows) >= 0)
			controller->WaitForApply(&ApplyBasicDiffCallback, &ctx);
		return;
	}

	if (mode != 3)
		return;

	m_iterator->ClearChanged();
	dbutil::RowidResult::RowidList *curRows = m_iterator->GetRowids();
	dbutil::RowidResult::RowidList freshRows(curRows->alloc);
	if (m_iterator->ReloadRows(freshRows) < 0)
		return;

	size_t newCount = freshRows.size();
	for (size_t i = 0; i < newCount; ++i) {
		SceInt64 newId = freshRows[i];
		if (i >= curRows->size()) {
			ctx.diffOp = 0;
			ctx.diffRowid = newId;
			ctx.diffIndex = static_cast<SceInt32>(i);
			controller->WaitForApply(&ApplyBasicDiffCallback, &ctx);
			continue;
		}
		if ((*curRows)[i] == newId)
			continue;

		size_t foundPos = curRows->size();
		for (size_t j = i + 1; j < curRows->size(); ++j) {
			if ((*curRows)[j] == newId) {
				foundPos = j;
				break;
			}
		}

		if (foundPos != curRows->size()) {
			bool deleteRange = false;
			if (foundPos + 1 < curRows->size() && i + 1 < newCount &&
			    (*curRows)[foundPos + 1] == freshRows[i + 1]) {
				deleteRange = true;
			} else if (foundPos == curRows->size() - 1) {
				deleteRange = true;
			}

			if (deleteRange) {
				ctx.diffOp = 2;
				ctx.diffIndex = static_cast<SceInt32>(i);
				ctx.diffSpanOrTarget = static_cast<SceInt32>(foundPos - i);
			} else {
				ctx.diffOp = 1;
				ctx.diffRowid = newId;
				ctx.diffIndex = static_cast<SceInt32>(foundPos);
				ctx.diffSpanOrTarget = static_cast<SceInt32>(i);
			}
			controller->WaitForApply(&ApplyBasicDiffCallback, &ctx);
		} else {
			ctx.diffOp = 0;
			ctx.diffRowid = newId;
			ctx.diffIndex = static_cast<SceInt32>(i);
			controller->WaitForApply(&ApplyBasicDiffCallback, &ctx);
		}
	}

	if (newCount < curRows->size()) {
		ctx.diffOp = 2;
		ctx.diffIndex = static_cast<SceInt32>(newCount);
		ctx.diffSpanOrTarget = static_cast<SceInt32>(curRows->size() - newCount);
		controller->WaitForApply(&ApplyBasicDiffCallback, &ctx);
	}
	ctx.diffOp = 3;
	controller->WaitForApply(&ApplyBasicDiffCallback, &ctx);
}

/* ---- DBIteratorFactory & DBBasicIteratorFactory ---- */

const char *DBIteratorFactory::TypeName()
{
	return "db_iterator_factory";
}

bool DBIteratorFactory::IsInherit(const char *type) const
{
	return type == DBIteratorFactory::TypeName();
}

const char *DBBasicIteratorFactory::TypeName()
{
	return "db_basic_iterator_factory";
}

#ifndef FILELIST_DB_CELL_SOURCE_FACTORY_CTOR
DBBasicIteratorFactory::DBBasicIteratorFactory(
	paf::intrusive_ptr<DBConnectionHolder> connHolder,
	const paf::string &sql,
	const paf::common::SharedPtr<OwnedValueList> &bindValues,
	void *heap,
	SceUInt32 reserveCount)
	: m_connHolder(connHolder),
	  m_sql(sql),
	  m_dbPath(),
	  m_openFlags(0),
	  m_heap(heap),
	  m_reserveCount(reserveCount),
	  m_bindValues(bindValues)
{
}
#endif

bool DBBasicIteratorFactory::IsInherit(const char *type) const
{
	return type == DBBasicIteratorFactory::TypeName() || DBIteratorFactory::IsInherit(type);
}

const char *DBBasicIteratorFactory::GetTypeName() const
{
	return DBBasicIteratorFactory::TypeName();
}

paf::intrusive_ptr<DBResultIterator> DBBasicIteratorFactory::CreateIterator()
{
	if (m_connHolder.get() != NULL) {
		dbutil::RowidResult::RowidAllocator alloc(m_heap);
		return paf::intrusive_ptr<DBResultIterator>(
			new DBBasicResultIterator(m_connHolder, m_sql, m_bindValues.get(),
						  alloc, m_reserveCount));
	}

	paf::intrusive_ptr<DBConnectionHolder> holder(new DBConnectionHolder());
	if (holder.get() == NULL ||
	    holder->GetConnection()->Open(m_dbPath, m_openFlags) != 0) {
		return paf::intrusive_ptr<DBResultIterator>();
	}

	dbutil::RowidResult::RowidAllocator alloc(m_heap);
	return paf::intrusive_ptr<DBResultIterator>(
		new DBBasicResultIterator(holder, m_sql, m_bindValues.get(),
					  alloc, m_reserveCount));
}

/* ---- DBMultistageIteratorFactory ---- */

const char *DBMultistageIteratorFactory::TypeName()
{
	return "db_multistage_iterator_factory";
}

bool DBMultistageIteratorFactory::IsInherit(const char *type) const
{
	return type == DBMultistageIteratorFactory::TypeName() || DBIteratorFactory::IsInherit(type);
}

const char *DBMultistageIteratorFactory::GetTypeName() const
{
	return DBMultistageIteratorFactory::TypeName();
}

paf::intrusive_ptr<DBResultIterator> DBMultistageIteratorFactory::CreateIterator()
{
	paf::intrusive_ptr<DBConnectionHolder> holder = m_connHolder;
	if (holder.get() == NULL) {
		holder = paf::intrusive_ptr<DBConnectionHolder>(new DBConnectionHolder());
		if (holder.get() == NULL ||
		    holder->GetConnection()->Open(m_dbPath, m_openFlags) != 0) {
			return paf::intrusive_ptr<DBResultIterator>();
		}
	}

	paf::intrusive_ptr<DBResultIterator> current;
	for (SceInt32 stage = 0; ; ++stage) {
		DBStageQueryParam stageParam;
		stageParam.prevIterator = current;
		stageParam.stageIndex = stage;
		if (m_provider->BuildStageQuery(stageParam) != 0)
			break;
		if (stageParam.sql.empty())
			return current;

		dbutil::RowidResult::RowidAllocator alloc(m_heap);
		current = paf::intrusive_ptr<DBResultIterator>(
			new DBBasicResultIterator(holder, stageParam.sql,
						  stageParam.bindValues.get(),
						  alloc, m_reserveCount));
	}
	return paf::intrusive_ptr<DBResultIterator>();
}

/* ---- DBRecordAccessor ---- */

DBRecordAccessor::DBRecordAccessor(paf::intrusive_ptr<DBResultIterator> iterator, SceInt64 id)
	: m_iterator(iterator),
	  m_columns(),
	  m_properties(),
	  m_id(id),
	  m_locked(false)
{
}

void DBRecordAccessor::FetchColumns(const paf::string &columns, void *heap)
{
	m_columns = m_iterator->OpenRecordById(m_id, columns, heap);
}

paf::common::SharedPtr<dbutil::ColumnValueList> DBRecordAccessor::QuerySingleRow(
	const paf::intrusive_ptr<DBConnectionHolder> &connHolder,
	const paf::string &sql,
	const OwnedValueList *bindValues,
	void *heap)
{
	dbutil::RowCacheParam param;
	param.sql = sql;
	param.offset = 0;
	param.pageSize = 1;
	param.heap = heap;

	if (bindValues != NULL) {
		paf::common::SharedPtr<OwnedValueList> copy(new OwnedValueList(*bindValues));
		AssignBindValuesToRowCacheParam(param.owner, copy);
	}

	dbutil::RowCache cache(connHolder->GetConnection(), param);
	paf::common::SharedPtr<dbutil::CachedRow> row = cache.GetRow(0);
	if (row.get() != NULL)
		return row->values;
	return paf::common::SharedPtr<dbutil::ColumnValueList>();
}

void DBRecordAccessor::AppendQuery(
	const paf::intrusive_ptr<DBConnectionHolder> &connHolder,
	const paf::string &sql,
	const OwnedValueList *bindValues,
	void *heap)
{
	paf::common::SharedPtr<dbutil::ColumnValueList> extra =
		QuerySingleRow(connHolder, sql, bindValues, heap);
	if (extra.get() == NULL)
		return;

	if (m_columns.get() == NULL) {
		dbutil::ColumnValueList::ValueAllocator alloc(heap);
		m_columns = paf::common::SharedPtr<dbutil::ColumnValueList>(
			new dbutil::ColumnValueList(alloc));
	}

	for (dbutil::ColumnValueList::iterator it = extra->begin(); it != extra->end(); ++it)
		m_columns->push_back(*it);
}

void DBRecordAccessor::AppendQueryOnIterator(const paf::string &sql,
					     const OwnedValueList *bindValues,
					     void *heap)
{
	paf::intrusive_ptr<DBConnectionHolder> holder = m_iterator->GetConnectionHolder();
	AppendQuery(holder, sql, bindValues, heap);
}

SceInt64 DBRecordAccessor::GetInt64(const char *name, SceInt64 defaultVal)
{
	paf::string str(name != NULL ? name : "");
	dbutil::ColumnName colName(str);
	dbutil::RefPtr<dbutil::ColumnValue> val = FindColumnValue(colName);
	if (val.Get() != NULL && val->m_type == SQLITE_INTEGER)
		return val->m_data.integer;
	return defaultVal;
}

double DBRecordAccessor::GetDouble(const char *name, double defaultVal)
{
	paf::string str(name != NULL ? name : "");
	dbutil::ColumnName colName(str);
	dbutil::RefPtr<dbutil::ColumnValue> val = FindColumnValue(colName);
	if (val.Get() != NULL && val->m_type == SQLITE_FLOAT)
		return val->m_data.real;
	return defaultVal;
}

const char *DBRecordAccessor::GetString(const char *name, const char *defaultVal)
{
	paf::string str(name != NULL ? name : "");
	dbutil::ColumnName colName(str);
	dbutil::RefPtr<dbutil::ColumnValue> val = FindColumnValue(colName);
	if (val.Get() != NULL && val->m_type == SQLITE_TEXT)
		return val->m_data.text;
	return defaultVal;
}

const void *DBRecordAccessor::GetBlob(const char *name, const void *defaultVal)
{
	paf::string str(name != NULL ? name : "");
	dbutil::ColumnName colName(str);
	dbutil::RefPtr<dbutil::ColumnValue> val = FindColumnValue(colName);
	if (val.Get() != NULL && val->m_type == SQLITE_BLOB)
		return val->m_data.blob;
	return defaultVal;
}

SceInt32 DBRecordAccessor::GetSize(const char *name, SceInt32 defaultVal)
{
	paf::string str(name != NULL ? name : "");
	dbutil::ColumnName colName(str);
	dbutil::RefPtr<dbutil::ColumnValue> val = FindColumnValue(colName);
	if (val.Get() != NULL)
		return val->m_size;
	return defaultVal;
}

dbutil::RefPtr<dbutil::ColumnValue> DBRecordAccessor::GetColumnValue(const char *name)
{
	paf::string str(name != NULL ? name : "");
	dbutil::ColumnName colName(str);
	return FindColumnValue(colName);
}

dbutil::RefPtr<dbutil::ColumnValue> DBRecordAccessor::FindColumnValue(
	const dbutil::ColumnName &name)
{
	if (m_columns.get() != NULL)
		return m_columns->Find(name);
	return dbutil::RefPtr<dbutil::ColumnValue>();
}

bool DBRecordAccessor::Lock()
{
	if (!m_locked) {
		m_iterator->Lock(m_id);
		m_locked = true;
		return true;
	}
	return true;
}

bool DBRecordAccessor::Unlock()
{
	if (m_locked) {
		m_iterator->Unlock(m_id);
		m_locked = false;
		return false;
	}
	return false;
}

} /* namespace filelist */
