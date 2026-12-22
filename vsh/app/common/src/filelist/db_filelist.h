/*
 * Shared DB-backed PAF FileList framework (Sony's vsh/app/common/src/filelist/):
 * DBConnectionHolder, DBIterator, DBListControlIterator, DBResultIterator,
 * DBBasicResultIterator, DBResultIterator32, DBIteratorFactory,
 * DBBasicIteratorFactory, DBMultistageIteratorFactory32, DBRecordAccessor,
 * DBCellSource, DBVisualizer.
 */
#ifndef VSH_APP_COMMON_FILELIST_DB_FILELIST_H
#define VSH_APP_COMMON_FILELIST_DB_FILELIST_H

#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <std/map>
#include <std/memory>
#include <plugin.h>
#include <math/math.h>
#include <thread/thread.h>
#include <job/job.h>
#include <common/ref_obj.h>
#include <common/shared_ptr.h>
#include <common/job_slots.h>
#include <common/property_list.h>
#include <widget/w_file_list.h>
#ifndef DBUTIL_IMPORT_ADDREF
#define DBUTIL_IMPORT_ADDREF
#endif
#include "dbutil/connection.h"
#include "dbutil/statement.h"
#include "dbutil/value.h"
#include "dbutil/record.h"
#include "dbutil/rowid_result.h"
#include "dbutil/row_cache.h"
#include "../../../cdlg/src/savedata_dialog/savedata_filelist.h"

namespace filelist {

typedef paf::vector<dbutil::OwnedValue, dbutil::Allocator<dbutil::OwnedValue> > OwnedValueList;
typedef paf::vector<SceUInt32, dbutil::Allocator<SceUInt32> > Rowid32List;

class DBRecordAccessor;
class DBResultIterator;
class DBCellSource;
class DBVisualizer;

/* Reference-counted wrapper over dbutil::Connection; owned connections are disposed asynchronously. */
class DBConnectionHolder : public paf::common::RefObj {
public:
	DBConnectionHolder();
	explicit DBConnectionHolder(dbutil::Connection *connection);
	virtual ~DBConnectionHolder();

	dbutil::Connection *GetConnection() const
	{
		return m_connection;
	}

	dbutil::Connection *m_connection;
	bool m_owned;
};

/* Base RowidResult subclass exposing fast hint-based rowid search and change tracking. */
class DBIterator : public dbutil::RowidResult {
public:
	static const char *TypeName();

	explicit DBIterator(const RowidAllocator &alloc) : dbutil::RowidResult(alloc) {}
	virtual ~DBIterator() {}

	virtual void OnCommit(dbutil::Event *event);
	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual SceInt32 FindIndex(SceInt64 rowid, SceInt32 hintIndex);
	virtual SceInt64 GetRowidAt(SceInt32 index);
	virtual bool IsChanged();
	virtual void ClearChanged();
};

/* Mutable list-control RowidResult subclass supporting swap, insert, erase, move, and reload. */
class DBListControlIterator : public DBIterator {
public:
	static const char *TypeName();

	explicit DBListControlIterator(const RowidAllocator &alloc) : DBIterator(alloc) {}
	virtual ~DBListControlIterator() {}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual RowidList *GetRowids();
	virtual void SwapRowids(RowidList &other);
	virtual void InsertRowid(SceInt32 index, SceInt64 rowid);
	virtual void EraseRowids(SceInt32 index, SceInt32 count);
	virtual void MoveRowid(SceUInt32 from, SceUInt32 to);
	virtual SceInt32 ReloadRows(RowidList &outRows);
};

/* Synchronization interface between background DBDataQueryJob and UI-thread CellSource::Update. */
class DBSyncController {
public:
	typedef void (*ApplyFunc)(paf::ui::filelist::CellListAccessor &accessor, void *userdata);

	virtual ~DBSyncController() {}

	virtual bool IsCanceled() = 0;
	virtual bool WaitForApply(ApplyFunc func, void *userdata) = 0;
	virtual SceInt32 GetRefreshMode() = 0;
};

/* Abstract query result iterator consumed by DBCellSource and DBRecordAccessor. */
class DBResultIterator : public paf::common::RefObj {
public:
	static const char *TypeName();

	virtual ~DBResultIterator() {}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const = 0;
	virtual paf::intrusive_ptr<DBConnectionHolder> GetConnectionHolder() = 0;
	virtual SceInt32 GetCount() = 0;
	virtual SceInt64 GetID(SceInt32 index) = 0;
	virtual SceInt32 FindIndex(SceInt64 id) = 0;
	virtual paf::common::SharedPtr<dbutil::ColumnValueList> OpenRecordById(
		SceInt64 id, const paf::string &columns, void *heap) = 0;
	virtual paf::common::SharedPtr<dbutil::ColumnValueList> OpenRecordByIndex(
		SceInt32 index, const paf::string &columns, void *heap) = 0;
	virtual bool IsChanged() = 0;
#ifdef FILELIST_RESULT_ITERATOR_BASE_DRAG
	virtual bool IsDraggable() { return false; }
	virtual void MoveItem(SceInt32 from, SceInt32 to) { (void)from; (void)to; }
#else
	virtual bool IsDraggable() = 0;
	virtual void MoveItem(SceInt32 from, SceInt32 to) = 0;
#endif
	virtual void Refresh(DBSyncController *controller) = 0;
	virtual void Lock(SceInt64 id) { (void)id; }
	virtual void Unlock(SceInt64 id) { (void)id; }
};

/* Standard 64-bit rowid DBResultIterator backed by DBListControlIterator. */
class DBBasicResultIterator : public DBResultIterator {
public:
	static const char *TypeName();

	DBBasicResultIterator(paf::intrusive_ptr<DBConnectionHolder> connHolder,
			      const paf::string &sql,
			      const OwnedValueList *bindValues,
			      const dbutil::RowidResult::RowidAllocator &alloc,
			      SceUInt32 reserveCount);
	virtual ~DBBasicResultIterator();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual paf::intrusive_ptr<DBConnectionHolder> GetConnectionHolder();
	virtual SceInt32 GetCount();
	virtual SceInt64 GetID(SceInt32 index);
	virtual SceInt32 FindIndex(SceInt64 id);
	virtual paf::common::SharedPtr<dbutil::ColumnValueList> OpenRecordById(
		SceInt64 id, const paf::string &columns, void *heap);
	virtual paf::common::SharedPtr<dbutil::ColumnValueList> OpenRecordByIndex(
		SceInt32 index, const paf::string &columns, void *heap);
	virtual bool IsChanged();
#ifndef FILELIST_RESULT_ITERATOR_BASE_DRAG
	virtual bool IsDraggable();
	virtual void MoveItem(SceInt32 from, SceInt32 to);
#endif
	virtual void Refresh(DBSyncController *controller);

	paf::intrusive_ptr<DBConnectionHolder> m_connHolder;
	DBListControlIterator *m_iterator;
	SceInt32 m_lastIndex;
};

/* Abstract factory creating a DBResultIterator on the background query thread. */
class DBIteratorFactory : public paf::common::RefObj {
public:
	static const char *TypeName();

	virtual ~DBIteratorFactory() {}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const = 0;
	virtual paf::intrusive_ptr<DBResultIterator> CreateIterator() = 0;
};

/* Single-SQL iterator factory producing DBBasicResultIterator. */
class DBBasicIteratorFactory : public DBIteratorFactory {
public:
	static const char *TypeName();

	DBBasicIteratorFactory(const paf::string &sql, const paf::string &dbPath, SceInt32 openFlags)
		: m_connHolder(),
		  m_sql(sql),
		  m_dbPath(dbPath),
		  m_openFlags(openFlags),
		  m_heap(NULL),
		  m_reserveCount(0),
		  m_bindValues()
	{
	}
#ifdef FILELIST_DB_CELL_SOURCE_FACTORY_CTOR
	DBBasicIteratorFactory(paf::intrusive_ptr<DBConnectionHolder> connHolder,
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
#else
	DBBasicIteratorFactory(paf::intrusive_ptr<DBConnectionHolder> connHolder,
			       const paf::string &sql,
			       const paf::common::SharedPtr<OwnedValueList> &bindValues,
			       void *heap,
			       SceUInt32 reserveCount);
#endif
	virtual ~DBBasicIteratorFactory() {}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual paf::intrusive_ptr<DBResultIterator> CreateIterator();

	paf::intrusive_ptr<DBConnectionHolder> m_connHolder;
	paf::string m_sql;
	paf::string m_dbPath;
	SceInt32 m_openFlags;
	void *m_heap;
	SceUInt32 m_reserveCount;
	paf::common::SharedPtr<OwnedValueList> m_bindValues;
};

/* Stage parameters passed to DBQueryStageProvider::BuildStageQuery. */
struct DBStageQueryParam {
	paf::string sql;
	paf::common::SharedPtr<OwnedValueList> bindValues;
	paf::intrusive_ptr<DBResultIterator> prevIterator;
	SceInt32 stageIndex;
};

/* Multi-stage SQL query provider for DBMultistageIteratorFactory / 32. */
class DBQueryStageProvider {
public:
	virtual ~DBQueryStageProvider() {}
	virtual SceInt32 BuildStageQuery(paf::string &outSql,
					 paf::intrusive_ptr<DBResultIterator> prevIterator,
					 SceInt32 stageIndex)
	{
		(void)outSql;
		(void)prevIterator;
		(void)stageIndex;
		return -1;
	}
	virtual SceInt32 BuildStageQuery(DBStageQueryParam &param)
	{
		return BuildStageQuery(param.sql, param.prevIterator, param.stageIndex);
	}
};

/* Multi-stage SQL iterator factory producing 64-bit DBBasicResultIterator. */
class DBMultistageIteratorFactory : public DBIteratorFactory {
public:
	static const char *TypeName();

	DBMultistageIteratorFactory(
		paf::intrusive_ptr<DBConnectionHolder> connHolder,
		const paf::common::SharedPtr<DBQueryStageProvider> &provider,
		void *heap,
		SceUInt32 reserveCount)
		: m_connHolder(connHolder),
		  m_provider(provider),
		  m_dbPath(),
		  m_openFlags(0),
		  m_heap(heap),
		  m_reserveCount(reserveCount)
	{
	}
	DBMultistageIteratorFactory(
		const paf::string &dbPath,
		SceInt32 openFlags,
		const paf::common::SharedPtr<DBQueryStageProvider> &provider,
		void *heap,
		SceUInt32 reserveCount)
		: m_connHolder(),
		  m_provider(provider),
		  m_dbPath(dbPath),
		  m_openFlags(openFlags),
		  m_heap(heap),
		  m_reserveCount(reserveCount)
	{
	}
	virtual ~DBMultistageIteratorFactory() {}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual paf::intrusive_ptr<DBResultIterator> CreateIterator();

	paf::intrusive_ptr<DBConnectionHolder> m_connHolder;
	paf::common::SharedPtr<DBQueryStageProvider> m_provider;
	paf::string m_dbPath;
	SceInt32 m_openFlags;
	void *m_heap;
	SceUInt32 m_reserveCount;
};

/* Row data accessor bound to one rowid in a DBResultIterator, with typed column getters. */
class DBRecordAccessor : public paf::common::RefObj {
public:
	DBRecordAccessor(paf::intrusive_ptr<DBResultIterator> iterator, SceInt64 id);
	virtual ~DBRecordAccessor() {}

	virtual dbutil::RefPtr<dbutil::ColumnValue> GetColumnValue(const char *name);
	virtual dbutil::RefPtr<dbutil::ColumnValue> FindColumnValue(const dbutil::ColumnName &name);

	void FetchColumns(const paf::string &columns, void *heap);
	paf::common::SharedPtr<dbutil::ColumnValueList> QuerySingleRow(
		const paf::intrusive_ptr<DBConnectionHolder> &connHolder,
		const paf::string &sql,
		const OwnedValueList *bindValues,
		void *heap);
	void AppendQuery(const paf::intrusive_ptr<DBConnectionHolder> &connHolder,
			 const paf::string &sql,
			 const OwnedValueList *bindValues,
			 void *heap);
	void AppendQueryOnIterator(const paf::string &sql,
				   const OwnedValueList *bindValues,
				   void *heap);

	SceInt64 GetInt64(const char *name, SceInt64 defaultVal);
	double GetDouble(const char *name, double defaultVal);
	const char *GetString(const char *name, const char *defaultVal);
	const void *GetBlob(const char *name, const void *defaultVal);
	SceInt32 GetSize(const char *name, SceInt32 defaultVal);

	bool Lock();
	bool Unlock();

	paf::intrusive_ptr<DBResultIterator> m_iterator;
	paf::common::SharedPtr<dbutil::ColumnValueList> m_columns;
	paf::common::property_list::PropertyList m_properties;
	SceInt64 m_id;
	bool m_locked;
};

/* Factory interface for creating cell visualizers from a DBRecordAccessor. */
class DBVisualizerFactory {
public:
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent,
		paf::intrusive_ptr<DBRecordAccessor> accessor) = 0;
	virtual paf::math::v4 GetVisualSize() = 0;
	virtual ~DBVisualizerFactory() {}
};

/* FileList CellSource backed by a DBIteratorFactory and background DBDataQueryJob. */
class DBCellSource : public paf::ui::filelist::CellSource {
public:
	typedef void (*CountCallback)(DBCellSource *source, SceInt32 count, void *userdata);
	typedef void (*UpdatedCallback)(DBCellSource *source, void *userdata);

	static const char *TypeName();

	DBCellSource(paf::common::SharedPtr<DBVisualizerFactory> visualizerFactory,
		     const paf::string &sql,
		     const paf::string &dbPath,
		     SceInt32 openFlags);
#ifdef FILELIST_DB_CELL_SOURCE_FACTORY_CTOR
	DBCellSource(paf::common::SharedPtr<DBVisualizerFactory> visualizerFactory,
		     paf::intrusive_ptr<DBIteratorFactory> iteratorFactory);
#endif
	virtual ~DBCellSource();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual bool IsDirty();
	virtual void Update(paf::ui::filelist::CellListAccessor &accessor);
	virtual int64_t GetID(int32_t index);
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> GetVisualizer(
		paf::ui::filelist::VisualizerBindParam &param);
	virtual paf::math::v4 GetVisualSize();
	virtual bool IsDraggable();
	virtual void OnMoved(int32_t from, int32_t to);
	virtual void OnDragStart(int32_t index);
	virtual void OnDragStop(int32_t index);
	virtual void OnUpdated();
	virtual void OnCountChanged();

	void SetIteratorFactory(const paf::intrusive_ptr<DBIteratorFactory> &factory);
	void SetQuery(const paf::string &sql, const paf::string &dbPath, SceInt32 openFlags);
	void RequestRefresh(SceInt32 refreshMode);
	void SetRefreshMode(SceInt32 refreshMode);
	void SetAutoRefreshDisabled(bool disabled);
	void SetSuspended(bool suspended);
	void SetUpdatedCallback(UpdatedCallback callback, void *userdata);
	void SetCountCallback(CountCallback callback, void *userdata);

protected:
	void Init(paf::common::SharedPtr<DBVisualizerFactory> visualizerFactory);

private:
	static void OnQueryJobRemoved(uint32_t slotIndex,
				      paf::common::SharedPtr<paf::job::JobItem> job,
				      void *userdata);

public:
	paf::common::SharedPtr<DBVisualizerFactory> m_visualizerFactory;
	paf::intrusive_ptr<DBResultIterator> m_iterator;
	paf::common::JobSlots m_jobSlots;
	SceInt32 m_refreshMode;
	SceInt32 m_autoRefreshLockCount;
	SceInt32 m_suspendCount;
	SceInt32 m_pendingRefreshMode;
	paf::intrusive_ptr<DBIteratorFactory> m_iteratorFactory;
	CountCallback m_countCallback;
	void *m_countCallbackArg;
	UpdatedCallback m_updatedCallback;
	void *m_updatedCallbackArg;
};

class DBResultIterator32;

/* Connection event listener forwarding commit/overflow notifications to DBResultIterator32. */
class DBDCNDelegator32 : public dbutil::EventListener {
public:
	explicit DBDCNDelegator32(DBResultIterator32 *owner) : m_owner(owner) {}
	virtual ~DBDCNDelegator32() {}

	virtual void OnCommit(dbutil::Event *event);
	virtual void OnOverflow(dbutil::Event *event);

	DBResultIterator32 *m_owner;
};

/* Compact 32-bit rowid DBResultIterator with DCN change tracking and diff refresh. */
class DBResultIterator32 : public DBResultIterator {
public:
	static const char *TypeName();

	DBResultIterator32(paf::intrusive_ptr<DBConnectionHolder> connHolder,
			   const paf::string &sql,
			   const paf::common::SharedPtr<OwnedValueList> &bindValues,
			   const dbutil::Allocator<SceUInt32> &alloc,
			   SceUInt32 reserveSize);
	virtual ~DBResultIterator32();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual paf::intrusive_ptr<DBConnectionHolder> GetConnectionHolder();
	virtual SceInt32 GetCount();
	virtual SceInt64 GetID(SceInt32 index);
	virtual SceInt32 FindIndex(SceInt64 id);
	virtual paf::common::SharedPtr<dbutil::ColumnValueList> OpenRecordById(
		SceInt64 id, const paf::string &columns, void *heap);
	virtual paf::common::SharedPtr<dbutil::ColumnValueList> OpenRecordByIndex(
		SceInt32 index, const paf::string &columns, void *heap);
	virtual bool IsChanged();
	virtual bool IsDraggable();
	virtual void MoveItem(SceInt32 from, SceInt32 to);
	virtual void Refresh(DBSyncController *controller);

	SceInt32 LoadRows(Rowid32List &outRows);
	void MoveRowid(SceUInt32 from, SceUInt32 to);

	static paf::thread::RMutex s_dcnMutex;

	paf::intrusive_ptr<DBConnectionHolder> m_connHolder;
	paf::string m_sql;
	paf::common::SharedPtr<OwnedValueList> m_bindValues;
	Rowid32List m_rowids;
	SceUInt32 m_reserveSize;
	DBDCNDelegator32 *m_dcnDelegator;
	SceInt32 m_lastIndex;
	volatile SceInt32 m_changed;
	SceInt32 m_rowidColumn;
	paf::string m_database;
	paf::string m_table;
	SceInt32 m_rowidHigh;
};

/* Multi-stage factory producing DBResultIterator32 by iterating DBQueryStageProvider stages. */
class DBMultistageIteratorFactory32 : public DBIteratorFactory {
public:
	static const char *TypeName();

	DBMultistageIteratorFactory32(paf::intrusive_ptr<DBConnectionHolder> connHolder,
				      const paf::common::SharedPtr<DBQueryStageProvider> &provider,
				      void *heap,
				      SceUInt32 reserveSize)
#ifdef FILELIST_INLINE_MULTISTAGE32_CTOR
		: m_connHolder(connHolder),
		  m_provider(provider),
		  m_dbPath(),
		  m_openFlags(0),
		  m_heap(heap),
		  m_reserveSize(reserveSize)
	{
	}
#else
		;
#endif
	DBMultistageIteratorFactory32(const paf::string &dbPath,
				      SceInt32 openFlags,
				      const paf::common::SharedPtr<DBQueryStageProvider> &provider,
				      void *heap,
				      SceUInt32 reserveSize);
	virtual ~DBMultistageIteratorFactory32() {}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual paf::intrusive_ptr<DBResultIterator> CreateIterator();

	paf::intrusive_ptr<DBConnectionHolder> m_connHolder;
	paf::common::SharedPtr<DBQueryStageProvider> m_provider;
	paf::string m_dbPath;
	SceInt32 m_openFlags;
	void *m_heap;
	SceUInt32 m_reserveSize;
};

/* Additional sub-query provider executed during DBVisualizer's UpdateAccessorJob. */
struct DBSubQueryParam {
	paf::string sql;
	paf::common::SharedPtr<OwnedValueList> bindValues;
	paf::intrusive_ptr<DBRecordAccessor> accessor;
};

class DBSubQueryProvider {
public:
	DBSubQueryProvider() {}
	virtual ~DBSubQueryProvider() {}

	virtual paf::string NextSql(const paf::intrusive_ptr<DBRecordAccessor> &accessor)
	{
		(void)accessor;
		return paf::string();
	}

	virtual void BuildSubQuery(DBSubQueryParam &param)
	{
		param.sql = NextSql(param.accessor);
	}
};

class DBChainedSubQueryProvider : public DBSubQueryProvider {
public:
	DBChainedSubQueryProvider() : m_next() {}
	explicit DBChainedSubQueryProvider(const paf::common::SharedPtr<DBSubQueryProvider> &next)
		: m_next(next)
	{
	}
	virtual ~DBChainedSubQueryProvider() {}

	virtual paf::string NextSql(const paf::intrusive_ptr<DBRecordAccessor> &accessor)
	{
		if (m_next.get() != NULL)
			return m_next->NextSql(accessor);
		return DBSubQueryProvider::NextSql(accessor);
	}

	virtual void BuildSubQuery(DBSubQueryParam &param)
	{
		if (m_next.get() != NULL)
			m_next->BuildSubQuery(param);
		else
			DBSubQueryProvider::BuildSubQuery(param);
	}

	paf::common::SharedPtr<DBSubQueryProvider> m_next;
};

/* BasicVisualizer subclass that asynchronously loads DBRecordAccessor columns via UpdateAccessorJob. */
class DBVisualizer : public BasicVisualizer {
public:
	typedef void (*UpdatedCallback)(DBVisualizer *visualizer, void *userdata);

	static const char *TypeName();

	DBVisualizer(paf::ui::Widget *parent,
		     paf::Plugin *plugin,
		     const paf::IDParam &templateId,
		     const paf::IDParam &itemId,
		     paf::intrusive_ptr<DBRecordAccessor> accessor);
	virtual ~DBVisualizer() {}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void Stop();

	virtual void RequestUpdate(const paf::string &columns);
	virtual void RequestUpdateEx(const paf::string &columns,
				     const paf::common::SharedPtr<DBSubQueryProvider> &subQuery);
	virtual void OnAccessorUpdated();
	virtual void RequestRefresh();
	virtual void OnAccessorJobRemoved(uint32_t slotIndex,
					  paf::common::SharedPtr<paf::job::JobItem> job);

	void SetUpdatedCallback(UpdatedCallback callback, void *userdata);

private:
	static void AccessorJobRemovedCallback(uint32_t slotIndex,
					       paf::common::SharedPtr<paf::job::JobItem> job,
					       void *userdata);

public:
	paf::common::JobSlots m_accessorJobSlots;
	paf::intrusive_ptr<DBRecordAccessor> m_recordAccessor;
	void *m_heap;
	UpdatedCallback m_updatedCallback;
	void *m_updatedCallbackArg;
};

typedef paf::map<SceInt64, SceInt32, paf::less<SceInt64>,
		 dbutil::Allocator<paf::pair<const SceInt64, SceInt32> > > SelectionMap;

/* Selection state tracker storing selected rowids in a map. */
class BasicSelectionManager : public paf::common::RefObj {
public:
	explicit BasicSelectionManager(const dbutil::Allocator<paf::pair<const SceInt64, SceInt32> > &alloc);
	virtual ~BasicSelectionManager();

	virtual void BeginSelect();
	virtual void EndSelect();
	virtual bool IsSelecting();
	virtual void Select(SceInt64 id);
	virtual void Deselect(SceInt64 id);
	virtual SceInt32 GetSelectState(SceInt64 id);
	virtual SceSize GetSelectedCount();
	virtual void Clear();

	bool m_enabled;
	SelectionMap m_selected;
};

} /* namespace filelist */

#endif /* VSH_APP_COMMON_FILELIST_DB_FILELIST_H */
