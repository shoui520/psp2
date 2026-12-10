/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * DBRowCacheIterator, DBRowCacheIteratorFactory & RowCacheSyncRunner
 * (0x81039bf6, 0x810429a4..0x8104353e, 0x8104dc40..0x8104fd9c).
 */
#include "fl_icon_job.h"

namespace fl_dlg {

namespace {

/* Async disposer matching Sony's DBRCDisposer (0x81042b64 / 0x8104fd80) */
struct RowCacheDisposeArg {
	dbutil::RowCache *cache;
};

static void DisposeResultRowCache(void *userdata)
{
	RowCacheDisposeArg *arg = static_cast<RowCacheDisposeArg *>(userdata);
	if (arg != NULL) {
		if (arg->cache != NULL)
			delete arg->cache;
		delete arg;
	}
}

} /* namespace */

/* --- DBRowCacheIterator (80B, 0x810429c8..0x81043412, vtable 0x81067850) --- */

/* 0x810429c8 */
DBRowCacheIterator::DBRowCacheIterator(paf::intrusive_ptr<filelist::DBConnectionHolder> connHolder,
				       const dbutil::RowCacheParam &param,
				       const paf::string &keyColumns)
	: m_connHolder(connHolder),
	  m_rowCache(NULL),
	  m_keyColumns(),
	  m_lock("ScePafFileListDBRCResultIterator", 0),
	  m_rowMap()
{
	m_rowCache = new dbutil::RowCache(m_connHolder->GetConnection(), param);
	m_connHolder->GetConnection()->SetBusyTimeout(3000000);
	if (!keyColumns.empty()) {
		paf::list<paf::string> tokens;
		paf::common::string_util::tokenize(tokens, keyColumns, 0, ',');
		for (paf::list<paf::string>::iterator it = tokens.begin();
		     it != tokens.end(); ++it) {
			dbutil::ColumnName colName(*it);
			m_keyColumns.push_back(colName);
		}
	}
	m_rowCache->GetRowCount();
}

/* 0x81042b64 */
DBRowCacheIterator::~DBRowCacheIterator()
{
	RowCacheDisposeArg *arg = new RowCacheDisposeArg();
	if (arg != NULL)
		arg->cache = m_rowCache;
	paf::ui::filelist::Manager::PostTask(
		paf::ui::filelist::Manager::QUEUE_TYPE_FAST,
		"DBRCDisposer", DisposeResultRowCache, arg);
	m_rowCache = NULL;
}

bool DBRowCacheIterator::IsInherit(const char *type) const
{
	if (type == TypeName())
		return true;
	return filelist::DBResultIterator::IsInherit(type);
}

const char *DBRowCacheIterator::GetTypeName() const { return TypeName(); }

/* 0x81042bf6 */
paf::intrusive_ptr<filelist::DBConnectionHolder> DBRowCacheIterator::GetConnectionHolder()
{
	return m_connHolder;
}

/* 0x81042c06 */
bool DBRowCacheIterator::IsChanged()
{
	return m_rowCache->IsChanged();
}

/* 0x81042c10 */
SceInt32 DBRowCacheIterator::GetCount()
{
	return m_rowCache->GetRowCount();
}

namespace {

/* 0x81042c1a */
__attribute__((noinline)) paf::map<SceInt64, RowCacheEntry>::iterator FindSnapshotByIndex(
	paf::map<SceInt64, RowCacheEntry> &rowMap, SceInt32 index)
{
	for (paf::map<SceInt64, RowCacheEntry>::iterator it = rowMap.begin();
	     it != rowMap.end(); ++it) {
		if (it->second.rowIndex == index)
			return it;
	}
	return rowMap.end();
}

struct RowCacheEntryIndexLess {
	bool operator()(const RowCacheEntry &a, const RowCacheEntry &b) const
	{
		return a.rowIndex < b.rowIndex;
	}
};

struct RowCacheRefreshState {
	DBRowCacheIterator *iterator;
	paf::vector<dbutil::ColumnName> *keyColumns;
	paf::thread::Mutex *lock;
	paf::map<SceInt64, RowCacheEntry> *rowMap;
};

struct RowCacheSyncRunner {
	filelist::DBSyncController *controller;
	RowCacheRefreshState *state;
	paf::vector<SceInt32> removedIndices;
	SceInt32 stepMode;
	SceInt32 stepArg;

	/* 0x8104f284 */
	__attribute__((noinline)) RowCacheSyncRunner(filelist::DBSyncController *ctrl,
						     RowCacheRefreshState *st);
	/* 0x8104fd9c */
	__attribute__((noinline)) static void ApplyDiffCallback(
		paf::ui::filelist::CellListAccessor &accessor, void *userdata);
};

static inline bool ColumnsEqual(dbutil::ColumnValueList &a, dbutil::ColumnValueList &b)
{
	if (a.size() != b.size())
		return false;
	for (size_t i = 0; i < a.size(); ++i) {
		dbutil::ColumnValue *va = a[i].m_ptr;
		dbutil::ColumnValue *vb = b[i].m_ptr;
		if (va != NULL && vb != NULL) {
			if (!(*va == *vb))
				return false;
		} else if (va != vb) {
			return false;
		}
	}
	return true;
}

static inline void RefreshVisibleVisualizers(paf::ui::filelist::CellListAccessor &accessor)
{
	paf::vector<paf::ui::filelist::IDPair> visible;
	accessor.GetExists(visible);
	for (size_t i = 0; i < visible.size(); ++i) {
		paf::ui::ListItem *item = accessor.ScePafWidget_95A143BF(visible[i].m_index);
		if (item != NULL) {
			paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
				paf::ui::filelist::GetVisualizer(item);
			if (vis.get() != NULL &&
			    vis->IsInherit(filelist::DBVisualizer::TypeName())) {
				filelist::DBVisualizer *dbVis =
					static_cast<filelist::DBVisualizer *>(vis.get());
				paf::intrusive_ptr<filelist::DBRecordAccessor> acc =
					dbVis->m_recordAccessor;
				if (acc.get() != NULL && acc->m_locked)
					dbVis->RequestRefresh();
			}
		}
	}
}

/* 0x8104fd9c */
void RowCacheSyncRunner::ApplyDiffCallback(paf::ui::filelist::CellListAccessor &accessor,
					   void *userdata)
{
	RowCacheSyncRunner *runner = static_cast<RowCacheSyncRunner *>(userdata);
	SceInt32 mode = runner->controller->GetRefreshMode();
	if (mode == 1) {
		dbutil::RowCache *cache = runner->state->iterator->m_rowCache;
		accessor.Delete(0, accessor.GetNum());
		accessor.Insert(0, static_cast<uint32_t>(cache->GetRowCount()));
	} else if (mode == 2) {
		for (size_t i = 0; i < runner->removedIndices.size(); ++i) {
			SceInt32 idx = runner->removedIndices[i];
			paf::map<SceInt64, RowCacheEntry>::iterator it =
				FindSnapshotByIndex(*runner->state->rowMap, idx);
			bool removed = false;
			if (it != runner->state->rowMap->end() && it->second.values) {
				accessor.Delete(idx, 1);
				for (paf::map<SceInt64, RowCacheEntry>::iterator mit =
					     runner->state->rowMap->begin();
				     mit != runner->state->rowMap->end(); ++mit) {
					if (mit->second.rowIndex > idx)
						--mit->second.rowIndex;
				}
				removed = true;
			}
			if (removed) {
				for (size_t j = i + 1; j < runner->removedIndices.size(); ++j)
					--runner->removedIndices[j];
			}
		}
		uint32_t targetCount = static_cast<uint32_t>(
			runner->state->iterator->m_rowCache->GetRowCount());
		uint32_t curCount = accessor.GetNum();
		if (curCount < targetCount)
			accessor.Insert(static_cast<int32_t>(curCount), targetCount - curCount);
		else if (curCount > targetCount)
			accessor.Delete(static_cast<int32_t>(targetCount), curCount - targetCount);
		RefreshVisibleVisualizers(accessor);
	} else if (mode == 3) {
		SceInt32 arg = runner->stepArg;
		if (runner->stepMode != 0) {
			paf::map<SceInt64, RowCacheEntry>::iterator it =
				FindSnapshotByIndex(*runner->state->rowMap, arg);
			if (it != runner->state->rowMap->end() && it->second.values) {
				accessor.Delete(arg, 1);
				for (paf::map<SceInt64, RowCacheEntry>::iterator mit =
					     runner->state->rowMap->begin();
				     mit != runner->state->rowMap->end(); ++mit) {
					if (mit->second.rowIndex > arg)
						--mit->second.rowIndex;
				}
			}
		} else {
			uint32_t targetCount = static_cast<uint32_t>(arg);
			uint32_t curCount = accessor.GetNum();
			if (curCount < targetCount)
				accessor.Insert(static_cast<int32_t>(curCount),
						targetCount - curCount);
			else if (curCount > targetCount)
				accessor.Delete(static_cast<int32_t>(targetCount),
						curCount - targetCount);
			RefreshVisibleVisualizers(accessor);
		}
	}
}

/* 0x8104f284 */
RowCacheSyncRunner::RowCacheSyncRunner(filelist::DBSyncController *ctrl,
				       RowCacheRefreshState *st)
	: controller(ctrl),
	  state(st),
	  removedIndices(),
	  stepMode(0),
	  stepArg(0)
{
	SceInt32 mode = controller->GetRefreshMode();
	if (mode == 1) {
		dbutil::RowCache *cache = state->iterator->m_rowCache;
		cache->ClearChanged();
		cache->Reset();
		cache->GetRowCount();
		controller->WaitForApply(ApplyDiffCallback, this);
	} else if (mode == 2) {
		dbutil::RowCache *cache = state->iterator->m_rowCache;
		cache->ClearChanged();
		cache->Reset();
		cache->GetRowCount();

		paf::vector<RowCacheEntry> entries;
		{
			paf::map<SceInt64, RowCacheEntry> mapCopy;
			state->lock->Lock();
			paf::map<SceInt64, RowCacheEntry> tmp(*state->rowMap);
			mapCopy.swap(tmp);
			state->lock->Unlock();

			entries.clear();
			if (entries.capacity() < state->rowMap->size())
				entries.reserve(state->rowMap->size());
			for (paf::map<SceInt64, RowCacheEntry>::iterator it = mapCopy.begin();
			     it != mapCopy.end(); ++it) {
				if (it->second.values)
					entries.push_back(it->second);
			}
			paf::sort(entries.begin(), entries.end(), RowCacheEntryIndexLess());
		}

		for (paf::vector<RowCacheEntry>::iterator it = entries.begin();
		     it != entries.end(); ++it) {
			SceInt32 origIdx = it->rowIndex;
			paf::common::SharedPtr<dbutil::CachedRow> row =
				cache->GetRow(origIdx - static_cast<SceInt32>(removedIndices.size()));
			bool same = false;
			if (row && row->values) {
				dbutil::ColumnValueList::ValueAllocator alloc(
					GetGlobalHeapAllocator());
				dbutil::ColumnValueList curCols(alloc);
				DBRowCacheIterator::CopyColumns(&curCols, row->values,
								*state->keyColumns);
				if (ColumnsEqual(*it->values, curCols))
					same = true;
			}
			if (!same)
				removedIndices.push_back(origIdx);
		}
		controller->WaitForApply(ApplyDiffCallback, this);
	} else if (mode == 3) {
		dbutil::RowCache *cache = state->iterator->m_rowCache;
		cache->ClearChanged();
		cache->Reset();
		SceInt32 rowCount = cache->GetRowCount();

		paf::vector<RowCacheEntry> entries;
		{
			paf::map<SceInt64, RowCacheEntry> mapCopy;
			state->lock->Lock();
			paf::map<SceInt64, RowCacheEntry> tmp(*state->rowMap);
			mapCopy.swap(tmp);
			state->lock->Unlock();

			entries.clear();
			if (entries.capacity() < state->rowMap->size())
				entries.reserve(state->rowMap->size());
			for (paf::map<SceInt64, RowCacheEntry>::iterator it = mapCopy.begin();
			     it != mapCopy.end(); ++it) {
				if (it->second.values)
					entries.push_back(it->second);
			}
			paf::sort(entries.begin(), entries.end(), RowCacheEntryIndexLess());
		}

		paf::vector<RowCacheEntry>::iterator it = entries.begin();
		while (it != entries.end()) {
			paf::common::SharedPtr<dbutil::CachedRow> row =
				cache->GetRow(it->rowIndex);
			bool same = false;
			if (row && row->values) {
				dbutil::ColumnValueList::ValueAllocator alloc(
					GetGlobalHeapAllocator());
				dbutil::ColumnValueList curCols(alloc);
				DBRowCacheIterator::CopyColumns(&curCols, row->values,
								*state->keyColumns);
				if (ColumnsEqual(*it->values, curCols))
					same = true;
			}
			if (same) {
				++it;
			} else {
				stepMode = 1;
				stepArg = it->rowIndex;
				controller->WaitForApply(ApplyDiffCallback, this);

				paf::map<SceInt64, RowCacheEntry> mapCopy;
				state->lock->Lock();
				paf::map<SceInt64, RowCacheEntry> tmp(*state->rowMap);
				mapCopy.swap(tmp);
				state->lock->Unlock();

				entries.clear();
				if (entries.capacity() < state->rowMap->size())
					entries.reserve(state->rowMap->size());
				for (paf::map<SceInt64, RowCacheEntry>::iterator mit =
					     mapCopy.begin();
				     mit != mapCopy.end(); ++mit) {
					if (mit->second.values)
						entries.push_back(mit->second);
				}
				paf::sort(entries.begin(), entries.end(),
					  RowCacheEntryIndexLess());
				it = entries.begin();
			}
		}

		stepMode = 0;
		stepArg = rowCount;
		controller->WaitForApply(ApplyDiffCallback, this);
	}
}

} /* anonymous namespace */

/* 0x81042c84 */
SceInt64 DBRowCacheIterator::GetID(SceInt32 index)
{
	m_lock.Lock();
	paf::map<SceInt64, RowCacheEntry>::iterator it = FindSnapshotByIndex(m_rowMap, index);
	if (it != m_rowMap.end()) {
		SceInt64 id = it->first;
		m_lock.Unlock();
		return id;
	}
	SceInt64 newId = ScePafCommon_AC2F3710();
	RowCacheEntry entry;
	entry.rowIndex = index;
	m_rowMap.insert(paf::pair<SceInt64, RowCacheEntry>(newId, entry));
	m_lock.Unlock();
	return newId;
}

/* 0x81042d62 */
SceInt32 DBRowCacheIterator::FindIndex(SceInt64 id)
{
	m_lock.Lock();
	paf::map<SceInt64, RowCacheEntry>::iterator it = m_rowMap.find(id);
	if (it == m_rowMap.end()) {
		m_lock.Unlock();
		return -1;
	}
	SceInt32 idx = it->second.rowIndex;
	m_lock.Unlock();
	return idx;
}

/* 0x81042dde */
paf::common::SharedPtr<dbutil::ColumnValueList> DBRowCacheIterator::OpenRecordById(
	SceInt64 id, const paf::string &columns, void *heap)
{
	(void)columns;
	(void)heap;
	m_lock.Lock();
	paf::map<SceInt64, RowCacheEntry>::iterator it = m_rowMap.find(id);
	if (it == m_rowMap.end()) {
		m_lock.Unlock();
		return paf::common::SharedPtr<dbutil::ColumnValueList>();
	}
	SceInt32 idx = it->second.rowIndex;
	m_lock.Unlock();
	paf::common::SharedPtr<dbutil::CachedRow> row = m_rowCache->GetRow(idx);
	if (row)
		return row->values;
	return paf::common::SharedPtr<dbutil::ColumnValueList>();
}

/* 0x81042f0a */
paf::common::SharedPtr<dbutil::ColumnValueList> DBRowCacheIterator::OpenRecordByIndex(
	SceInt32 index, const paf::string &columns, void *heap)
{
	(void)columns;
	(void)heap;
	paf::common::SharedPtr<dbutil::CachedRow> row = m_rowCache->GetRow(index);
	if (row)
		return row->values;
	return paf::common::SharedPtr<dbutil::ColumnValueList>();
}

/* 0x81042fb4 */
void DBRowCacheIterator::CopyColumns(
	dbutil::ColumnValueList *dst,
	const paf::common::SharedPtr<dbutil::ColumnValueList> &src,
	const paf::vector<dbutil::ColumnName> &keyCols)
{
	if (!src || dst == NULL)
		return;
	if (!keyCols.empty()) {
		if (dst->capacity() < keyCols.size())
			dst->reserve(keyCols.size());
		for (size_t i = 0; i < keyCols.size(); ++i) {
			dbutil::RefPtr<dbutil::ColumnValue> val = src->Find(keyCols[i]);
			dst->push_back(val);
		}
	} else {
		if (dst->capacity() < src->size())
			dst->reserve(src->size());
		for (size_t i = 0; i < src->size(); ++i)
			dst->push_back((*src)[i]);
	}
}

/* 0x810430ea */
void DBRowCacheIterator::Refresh(filelist::DBSyncController *controller)
{
	RowCacheRefreshState st;
	st.iterator = this;
	st.keyColumns = &m_keyColumns;
	st.lock = &m_lock;
	st.rowMap = &m_rowMap;
	RowCacheSyncRunner runner(controller, &st);
}

/* 0x81043130 */
void DBRowCacheIterator::SnapshotRow(SceInt64 id)
{
	m_lock.Lock();
	paf::map<SceInt64, RowCacheEntry>::iterator it = m_rowMap.find(id);
	if (it == m_rowMap.end() || it->second.values) {
		m_lock.Unlock();
		return;
	}
	paf::common::SharedPtr<dbutil::CachedRow> row =
		m_rowCache->GetRow(it->second.rowIndex);
	if (!row) {
		m_lock.Unlock();
		return;
	}
	dbutil::ColumnValueList::ValueAllocator alloc(m_rowCache->m_param.heap);
	paf::common::SharedPtr<dbutil::ColumnValueList> copy(
		new dbutil::ColumnValueList(alloc));
	it->second.values = copy;
	CopyColumns(it->second.values.get(), row->values, m_keyColumns);
	m_lock.Unlock();
}

/* 0x8104336e */
void DBRowCacheIterator::ReleaseRow(SceInt64 id)
{
	m_lock.Lock();
	m_rowMap.erase(id);
	m_lock.Unlock();
}

/* --- DBRowCacheIteratorFactory (92B, vtable 0x81067898) --- */

DBRowCacheIteratorFactory::~DBRowCacheIteratorFactory() {}

bool DBRowCacheIteratorFactory::IsInherit(const char *type) const
{
	if (type == TypeName())
		return true;
	return filelist::DBIteratorFactory::IsInherit(type);
}

const char *DBRowCacheIteratorFactory::GetTypeName() const { return TypeName(); }

/* 0x81043436 */
paf::intrusive_ptr<filelist::DBResultIterator> DBRowCacheIteratorFactory::CreateIterator()
{
	if (m_connHolder.get() != NULL) {
		return paf::intrusive_ptr<filelist::DBResultIterator>(
			new DBRowCacheIterator(m_connHolder, m_param, m_keyColumn));
	}
	paf::intrusive_ptr<filelist::DBConnectionHolder> holder(
		new filelist::DBConnectionHolder());
	if (holder.get() != NULL &&
	    holder->GetConnection()->Open(m_dbPath, m_openFlags) == 0) {
		return paf::intrusive_ptr<filelist::DBResultIterator>(
			new DBRowCacheIterator(holder, m_param, m_keyColumn));
	}
	return paf::intrusive_ptr<filelist::DBResultIterator>();
}

} /* namespace fl_dlg */

/* Explicit template instantiations kept out-of-line in Sony's binary */
template int paf::vector<dbutil::ColumnName>::push_back(const dbutil::ColumnName &);
template void paf::vector<fl_dlg::RowCacheEntry>::clear();
template int paf::vector<fl_dlg::RowCacheEntry>::push_back(const fl_dlg::RowCacheEntry &);
