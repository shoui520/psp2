/*
 * DBResultIterator32, DBDCNDelegator32, and DBMultistageIteratorFactory32.
 */
#include "../db_filelist.h"

#include <sce_atomic.h>
#include <common/shared_string.h>

namespace filelist {

paf::thread::RMutex DBResultIterator32::s_dcnMutex("SceDBDCNDelegator32Mutex", 0);

namespace {

struct DBDisposeTask32 {
	paf::intrusive_ptr<DBConnectionHolder> connHolder;
	DBDCNDelegator32 *delegator;

	DBDisposeTask32(paf::intrusive_ptr<DBConnectionHolder> holder, DBDCNDelegator32 *del)
		: connHolder(holder), delegator(del)
	{
	}
};

void DBDisposer32TaskFunc(void *userdata)
{
	DBDisposeTask32 *task = static_cast<DBDisposeTask32 *>(userdata);
	if (task->delegator != NULL) {
		if (task->connHolder.get() != NULL && task->connHolder->GetConnection() != NULL)
			task->connHolder->GetConnection()->RemoveListener(task->delegator);
		delete task->delegator;
	}
	delete task;
}

struct DB32SyncContext {
	DBSyncController *controller;
	DBResultIterator32 *iterator;
	Rowid32List newRows;
	SceInt32 diffOp;
	SceUInt32 diffRowid;
	SceInt32 diffIndex;
	SceInt32 diffSpanOrTarget;

	DB32SyncContext(DBSyncController *ctrl, DBResultIterator32 *iter)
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
void NotifyVisibleVisualizers32(paf::ui::filelist::CellListAccessor &accessor)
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

void Apply32DiffCallback(paf::ui::filelist::CellListAccessor &accessor, void *userdata)
{
	DB32SyncContext *ctx = static_cast<DB32SyncContext *>(userdata);
	SceInt32 mode = ctx->controller->GetRefreshMode();

	if (mode == 1) {
		uint32_t curNum = accessor.GetNum();
		accessor.Delete(0, curNum);
		accessor.Insert(0, ctx->newRows.size());
		ctx->iterator->m_rowids.swap(ctx->newRows);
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
			if (idx >= newCount || it->m_id != static_cast<SceInt64>(ctx->newRows[idx])) {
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

		ctx->iterator->m_rowids.swap(ctx->newRows);
		ctx->newRows.clear();
		NotifyVisibleVisualizers32(accessor);
		return;
	}

	if (mode == 3) {
		Rowid32List &rows = ctx->iterator->m_rowids;
		switch (ctx->diffOp) {
		case 0:
			rows.insert(rows.begin() + ctx->diffIndex, ctx->diffRowid);
			accessor.Insert(ctx->diffIndex, 1);
			break;
		case 1:
			rows.erase(rows.begin() + ctx->diffIndex, rows.begin() + ctx->diffIndex + 1);
			accessor.Delete(ctx->diffIndex, 1);
			rows.insert(rows.begin() + ctx->diffSpanOrTarget, ctx->diffRowid);
			accessor.Insert(ctx->diffSpanOrTarget, 1);
			break;
		case 2:
			rows.erase(rows.begin() + ctx->diffIndex,
				   rows.begin() + ctx->diffIndex + ctx->diffSpanOrTarget);
			accessor.Delete(ctx->diffIndex, ctx->diffSpanOrTarget);
			break;
		case 3:
			NotifyVisibleVisualizers32(accessor);
			break;
		default:
			break;
		}
	}
}

} /* anonymous namespace */

/* ---- DBDCNDelegator32 ---- */

void DBDCNDelegator32::OnCommit(dbutil::Event *event)
{
	(void)event;
	DBResultIterator32::s_dcnMutex.Lock();
	if (m_owner != NULL)
		sceAtomicStore32(&m_owner->m_changed, 1);
	DBResultIterator32::s_dcnMutex.Unlock();
}

void DBDCNDelegator32::OnOverflow(dbutil::Event *event)
{
	(void)event;
	DBResultIterator32::s_dcnMutex.Lock();
	if (m_owner != NULL)
		sceAtomicStore32(&m_owner->m_changed, 1);
	DBResultIterator32::s_dcnMutex.Unlock();
}

/* ---- DBResultIterator32 ---- */

const char *DBResultIterator32::TypeName()
{
	return "db_result_iterator32";
}

bool DBResultIterator32::IsInherit(const char *type) const
{
	if (type == DBResultIterator32::TypeName())
		return true;
	return DBResultIterator::IsInherit(type);
}

const char *DBResultIterator32::GetTypeName() const
{
	return DBResultIterator32::TypeName();
}

SceInt32 DBResultIterator32::LoadRows(Rowid32List &outRows)
{
	dbutil::RefPtr<dbutil::Statement> stmt;
	int res = m_connHolder->GetConnection()->Prepare(m_sql, &stmt);
	if (res < 0)
		return res;

	paf::vector<dbutil::Value> values;
	if (m_bindValues.get() != NULL && !m_bindValues->empty()) {
		values.resize(m_bindValues->size());
		for (size_t i = 0; i < m_bindValues->size(); ++i)
			values[i] = (*m_bindValues)[i];
		res = stmt->BindAll(&values[0], static_cast<int>(values.size()));
		if (res < 0)
			return res;
	}

	if (m_rowidColumn < 0) {
		m_rowidColumn = stmt->FindRowidColumn();
		const char *dbName = stmt->GetColumnDatabaseName(m_rowidColumn);
		m_database = (dbName != NULL) ? dbName : "";
		const char *tblName = stmt->GetColumnTableName(m_rowidColumn);
		m_table = (tblName != NULL) ? tblName : "";
	}

	if (outRows.capacity() < m_reserveSize)
		outRows.reserve(m_reserveSize);

	for (;;) {
		res = stmt->Step(1);
		if (res == 1)
			break;
		if (res < 0)
			return res;

		dbutil::Value val;
		res = stmt->GetValue(m_rowidColumn, &val);
		if (res < 0)
			return res;

		SceUInt64 rawId = static_cast<SceUInt64>(val.data.integer);
		m_rowidHigh = static_cast<SceInt32>(rawId >> 32);
		outRows.push_back(static_cast<SceUInt32>(rawId & 0xFFFFFFFFu));
	}

	return 0;
}

DBResultIterator32::DBResultIterator32(
	paf::intrusive_ptr<DBConnectionHolder> connHolder,
	const paf::string &sql,
	const paf::common::SharedPtr<OwnedValueList> &bindValues,
	const dbutil::Allocator<SceUInt32> &alloc,
	SceUInt32 reserveSize)
	: m_connHolder(connHolder),
	  m_sql(sql),
	  m_bindValues(bindValues),
	  m_rowids(alloc),
	  m_reserveSize(reserveSize),
	  m_dcnDelegator(NULL),
	  m_lastIndex(-1),
	  m_changed(0),
	  m_rowidColumn(-1),
	  m_database(),
	  m_table(),
	  m_rowidHigh(0)
{
	if (m_connHolder.get() != NULL) {
		m_dcnDelegator = new DBDCNDelegator32(this);
		if (m_dcnDelegator != NULL)
			m_connHolder->GetConnection()->AddListener(m_dcnDelegator);
	}
	LoadRows(m_rowids);
}

DBResultIterator32::~DBResultIterator32()
{
	if (m_dcnDelegator != NULL) {
		s_dcnMutex.Lock();
		m_dcnDelegator->m_owner = NULL;
		s_dcnMutex.Unlock();

		DBDisposeTask32 *task = new DBDisposeTask32(m_connHolder, m_dcnDelegator);
		paf::ui::filelist::Manager::PostTask(
			paf::ui::filelist::Manager::QUEUE_TYPE_FAST,
			"DBDisposer32", &DBDisposer32TaskFunc, task);
	}
}

#ifdef FILELIST_NOINLINE_MOVE_ROWID
__attribute__((noinline))
#endif
void DBResultIterator32::MoveRowid(SceUInt32 from, SceUInt32 to)
{
	SceUInt32 val = m_rowids[from];
	if (from < to) {
		for (SceUInt32 i = from; i < to; ++i)
			m_rowids[i] = m_rowids[i + 1];
	} else {
		for (SceUInt32 i = from; i > to; --i)
			m_rowids[i] = m_rowids[i - 1];
	}
	m_rowids[to] = val;
}

paf::intrusive_ptr<DBConnectionHolder> DBResultIterator32::GetConnectionHolder()
{
	return m_connHolder;
}

bool DBResultIterator32::IsChanged()
{
	return m_changed != 0;
}

SceInt32 DBResultIterator32::GetCount()
{
	return static_cast<SceInt32>(m_rowids.size());
}

SceInt64 DBResultIterator32::GetID(SceInt32 index)
{
	m_lastIndex = index;
	if (index < 0 || index >= static_cast<SceInt32>(m_rowids.size()))
		return -1;
	return static_cast<SceInt64>(static_cast<SceUInt64>(m_rowids[index]) |
				     (static_cast<SceUInt64>(static_cast<SceUInt32>(m_rowidHigh)) << 32));
}

SceInt32 DBResultIterator32::FindIndex(SceInt64 id)
{
	SceInt32 count = static_cast<SceInt32>(m_rowids.size());
	if (count == 0)
		return -1;

	SceInt32 start = 0;
	if (m_lastIndex >= 0 && m_lastIndex < count) {
		if (static_cast<SceInt64>(m_rowids[m_lastIndex]) == id)
			return m_lastIndex;
		if (m_lastIndex >= 64)
			start = m_lastIndex - 64;
	}

	for (SceInt32 i = start; i < count; ++i) {
		if (static_cast<SceInt64>(m_rowids[i]) == id)
			return i;
	}
	for (SceInt32 i = 0; i < start; ++i) {
		if (static_cast<SceInt64>(m_rowids[i]) == id)
			return i;
	}
	return -1;
}

paf::common::SharedPtr<dbutil::ColumnValueList> DBResultIterator32::OpenRecordById(
	SceInt64 id, const paf::string &columns, void *heap)
{
	if (columns.empty())
		return paf::common::SharedPtr<dbutil::ColumnValueList>();

	dbutil::ColumnValueList::ValueAllocator alloc(heap);
	paf::common::SharedPtr<dbutil::ColumnValueList> list(new dbutil::ColumnValueList(alloc));

	dbutil::RefPtr<dbutil::Record> record;
	m_connHolder->GetConnection()->OpenRecord(m_database, m_table, id, columns, &record);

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

paf::common::SharedPtr<dbutil::ColumnValueList> DBResultIterator32::OpenRecordByIndex(
	SceInt32 index, const paf::string &columns, void *heap)
{
	if (index < 0 || index >= GetCount())
		return paf::common::SharedPtr<dbutil::ColumnValueList>();
	return OpenRecordById(GetID(index), columns, heap);
}

bool DBResultIterator32::IsDraggable()
{
	return true;
}

void DBResultIterator32::MoveItem(SceInt32 from, SceInt32 to)
{
	MoveRowid(static_cast<SceUInt32>(from), static_cast<SceUInt32>(to));
}

void DBResultIterator32::Refresh(DBSyncController *controller)
{
	DB32SyncContext ctx(controller, this);
	SceInt32 mode = controller->GetRefreshMode();

	if (mode == 1 || mode == 2) {
		sceAtomicStore32(&m_changed, 0);
		if (LoadRows(ctx.newRows) >= 0)
			controller->WaitForApply(&Apply32DiffCallback, &ctx);
		return;
	}

	if (mode != 3)
		return;

	sceAtomicStore32(&m_changed, 0);
	Rowid32List freshRows(m_rowids.alloc);
	if (LoadRows(freshRows) < 0)
		return;

	size_t newCount = freshRows.size();
	for (size_t i = 0; i < newCount; ++i) {
		SceUInt32 newId = freshRows[i];
		if (i >= m_rowids.size()) {
			ctx.diffOp = 0;
			ctx.diffRowid = newId;
			ctx.diffIndex = static_cast<SceInt32>(i);
			controller->WaitForApply(&Apply32DiffCallback, &ctx);
			continue;
		}
		if (m_rowids[i] == newId)
			continue;

		size_t foundPos = m_rowids.size();
		for (size_t j = i + 1; j < m_rowids.size(); ++j) {
			if (m_rowids[j] == newId) {
				foundPos = j;
				break;
			}
		}

		if (foundPos != m_rowids.size()) {
			bool deleteRange = false;
			if (foundPos + 1 < m_rowids.size() && i + 1 < newCount &&
			    m_rowids[foundPos + 1] == freshRows[i + 1]) {
				deleteRange = true;
			} else if (foundPos == m_rowids.size() - 1) {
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
			controller->WaitForApply(&Apply32DiffCallback, &ctx);
		} else {
			ctx.diffOp = 0;
			ctx.diffRowid = newId;
			ctx.diffIndex = static_cast<SceInt32>(i);
			controller->WaitForApply(&Apply32DiffCallback, &ctx);
		}
	}

	if (newCount < m_rowids.size()) {
		ctx.diffOp = 2;
		ctx.diffIndex = static_cast<SceInt32>(newCount);
		ctx.diffSpanOrTarget = static_cast<SceInt32>(m_rowids.size() - newCount);
		controller->WaitForApply(&Apply32DiffCallback, &ctx);
	}
	ctx.diffOp = 3;
	controller->WaitForApply(&Apply32DiffCallback, &ctx);
}

/* ---- DBMultistageIteratorFactory32 ---- */

const char *DBMultistageIteratorFactory32::TypeName()
{
	return "db_multistage_iterator_factory32";
}

#ifndef FILELIST_INLINE_MULTISTAGE32_CTOR
DBMultistageIteratorFactory32::DBMultistageIteratorFactory32(
	paf::intrusive_ptr<DBConnectionHolder> connHolder,
	const paf::common::SharedPtr<DBQueryStageProvider> &provider,
	void *heap,
	SceUInt32 reserveSize)
	: m_connHolder(connHolder),
	  m_provider(provider),
	  m_dbPath(),
	  m_openFlags(0),
	  m_heap(heap),
	  m_reserveSize(reserveSize)
{
}
#endif

DBMultistageIteratorFactory32::DBMultistageIteratorFactory32(
	const paf::string &dbPath,
	SceInt32 openFlags,
	const paf::common::SharedPtr<DBQueryStageProvider> &provider,
	void *heap,
	SceUInt32 reserveSize)
	: m_connHolder(),
	  m_provider(provider),
	  m_dbPath(dbPath),
	  m_openFlags(openFlags),
	  m_heap(heap),
	  m_reserveSize(reserveSize)
{
}

bool DBMultistageIteratorFactory32::IsInherit(const char *type) const
{
	if (type == DBMultistageIteratorFactory32::TypeName())
		return true;
	return DBIteratorFactory::IsInherit(type);
}

const char *DBMultistageIteratorFactory32::GetTypeName() const
{
	return DBMultistageIteratorFactory32::TypeName();
}

paf::intrusive_ptr<DBResultIterator> DBMultistageIteratorFactory32::CreateIterator()
{
	paf::intrusive_ptr<DBConnectionHolder> holder = m_connHolder;
	if (holder.get() == NULL) {
		holder = paf::intrusive_ptr<DBConnectionHolder>(new DBConnectionHolder());
		if (holder.get() == NULL ||
		    holder->GetConnection()->Open(m_dbPath, m_openFlags) != 0) {
			return paf::intrusive_ptr<DBResultIterator>();
		}
	}

	paf::intrusive_ptr<DBResultIterator> curIter;
	for (SceInt32 stage = 0;; ++stage) {
		DBStageQueryParam param;
		param.prevIterator = curIter;
		param.stageIndex = stage;

		if (m_provider->BuildStageQuery(param) != 0)
			return paf::intrusive_ptr<DBResultIterator>();

		if (param.sql.empty())
			return curIter;

		dbutil::Allocator<SceUInt32> alloc(m_heap);
		curIter = paf::intrusive_ptr<DBResultIterator>(
			new DBResultIterator32(holder, param.sql, param.bindValues,
					       alloc, m_reserveSize));
	}
}

} /* namespace filelist */
