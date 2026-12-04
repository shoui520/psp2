/*
 * Shared DB-backed FileList query engine used by ScePhotoImportDialogPlugin and
 * SceVideoImportDialogPlugin: DBDisposer/DBDisposer32, SceDBDCNDelegator32,
 * DBResultIterator32, DBMultistageIteratorFactory32, ScePafFileListDBDataQuery,
 * UpdateAccessorJob, and DBVisualizer.
 */
#ifndef CDLG_DB_FILELIST_QUERY_H
#define CDLG_DB_FILELIST_QUERY_H

#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <thread/thread.h>
#include <job/job.h>
#include <common/job_slots.h>
#include <common/shared_ptr.h>
#include <plugin.h>
#include <widget/core/widget.h>
#include <widget/w_file_list.h>
#include <dbutil/connection.h>
#include <dbutil/statement.h>
#include <dbutil/record.h>
#include <dbutil/rowid_result.h>
#include <dbutil/row_cache.h>
#include <dbutil/value.h>
#include "../../savedata_dialog/filelist_view.h"

typedef void (*DBChangeNotifyCallback)(SceInt32 eventType, SceInt64 rowid, void *userData);
typedef void (*DBQueryCompleteCallback)(SceInt32 result, SceUInt32 rowCount, void *userData);

class DBDisposer : public paf::common::SlotJobItem {
public:
	explicit DBDisposer(dbutil::RowCache *cache);
	virtual ~DBDisposer();

	virtual SceInt32 Run();
	virtual void Finish(SceInt32 result);

private:
	dbutil::RowCache *m_cache;
};

class DBDisposer32 : public paf::common::SlotJobItem {
public:
	DBDisposer32(dbutil::RowCache *cache, dbutil::RowidResult *rowidResult);
	virtual ~DBDisposer32();

	virtual SceInt32 Run();
	virtual void Finish(SceInt32 result);

private:
	dbutil::RowCache *m_cache;
	dbutil::RowidResult *m_rowidResult;
};

class SceDBDCNDelegator32 : public dbutil::EventListener {
public:
	SceDBDCNDelegator32();
	virtual ~SceDBDCNDelegator32();

	void Attach(dbutil::Connection *connection);
	void Detach();
	void AddNotifyListener(DBChangeNotifyCallback cb, void *userData);
	void RemoveNotifyListener(DBChangeNotifyCallback cb, void *userData);
	virtual void OnEvent(dbutil::Event *event);
	SceUInt32 GetPendingChangeCount() const { return m_changeCount; }
	void ClearPendingChangeCount();

private:
	struct ListenerEntry {
		DBChangeNotifyCallback callback;
		void *userData;
	};

	dbutil::Connection *m_connection;
	paf::thread::RMutex m_mutex;
	paf::vector<ListenerEntry> m_listeners;
	SceUInt32 m_changeCount;
};

class DBResultIterator32 {
public:
	DBResultIterator32();
	~DBResultIterator32();

	SceInt32 Initialize(dbutil::Connection *connection, const paf::string &sql,
			    const paf::string &countSql, SceInt32 pageSize);
	void DisposeAsync();
	void DisposeImmediate();

	SceInt32 GetRowCount() const { return m_totalRows; }
	SceInt64 GetRowIdAt(SceInt32 index);
	bool ReadColumnInt64(SceInt32 rowIndex, const char *colName, SceInt64 &outVal);
	bool ReadColumnText(SceInt32 rowIndex, const char *colName, paf::string &outVal);
	bool ReadColumnBlob(SceInt32 rowIndex, const char *colName,
			    paf::vector<SceUInt8> &outBlob);
	SceInt32 OpenRowRecord(SceInt32 rowIndex, const paf::string &columns,
			       dbutil::RefPtr<dbutil::Record> *outRecord);

	static const char *TypeName() { return "db_result_iterator32"; }

private:
	dbutil::Connection *m_connection;
	dbutil::RowCache *m_rowCache;
	dbutil::RowidResult *m_rowidResult;
	paf::common::JobSlots m_disposeSlots;
	paf::string m_sql;
	paf::string m_countSql;
	SceInt32 m_pageSize;
	SceInt32 m_totalRows;
};

class DBMultistageIteratorFactory32 {
public:
	DBMultistageIteratorFactory32(dbutil::Connection *connection, SceInt32 initialPageSize,
				      SceInt32 fullPageSize);
	~DBMultistageIteratorFactory32();

	DBResultIterator32 *CreateStageIterator(const paf::string &baseSql,
						const paf::string &whereClause,
						const paf::string &orderClause,
						bool initialStage);
	SceInt32 ExecuteRowCount(const paf::string &tableName, const paf::string &whereClause);

	static const char *TypeName() { return "db_multistage_iterator_factory32"; }

private:
	dbutil::Connection *m_connection;
	SceInt32 m_initialPageSize;
	SceInt32 m_fullPageSize;
};

class ScePafFileListDBDataQuery : public paf::common::SlotJobItem {
public:
	ScePafFileListDBDataQuery(dbutil::Connection *connection,
				  const paf::string &querySql,
				  const paf::string &countSql,
				  SceInt32 pageSize,
				  DBResultIterator32 *targetIterator,
				  DBQueryCompleteCallback callback,
				  void *userData);
	virtual ~ScePafFileListDBDataQuery();

	virtual SceInt32 Run();
	virtual void Finish(SceInt32 result);

private:
	dbutil::Connection *m_connection;
	paf::string m_querySql;
	paf::string m_countSql;
	SceInt32 m_pageSize;
	DBResultIterator32 *m_targetIterator;
	DBQueryCompleteCallback m_callback;
	void *m_userData;
	SceUInt32 m_fetchedCount;
};

class UpdateAccessorJob : public paf::common::SlotJobItem {
public:
	UpdateAccessorJob(BasicCellSource *cellSource, DBResultIterator32 *iterator,
			  SceInt32 displayMode, DBQueryCompleteCallback callback,
			  void *userData);
	virtual ~UpdateAccessorJob();

	virtual SceInt32 Run();
	virtual void Finish(SceInt32 result);

private:
	BasicCellSource *m_cellSource;
	DBResultIterator32 *m_iterator;
	SceInt32 m_displayMode;
	DBQueryCompleteCallback m_callback;
	void *m_userData;
	SceUInt32 m_rowCount;
};

class DBVisualizer : public FileListVisualizer {
public:
	DBVisualizer(paf::Plugin *plugin, DBResultIterator32 *iterator);
	virtual ~DBVisualizer();

	virtual bool IsInherit(const char *typeName) const;
	virtual const char *GetTypeName(void) const;

	void SetIterator(DBResultIterator32 *iterator) { m_iterator = iterator; }
	DBResultIterator32 *GetIterator() const { return m_iterator; }

	bool BindTextColumn(SceInt32 rowIndex, const char *colName,
			    const paf::IDParam &widgetId, SceInt32 partIndex);
	void ApplySelectionVisuals(bool showShadow, bool multiSelect, bool checked,
				   paf::ui::Widget *hostWidget);

	static const char *TypeName() { return "db_visualizer"; }

protected:
	DBResultIterator32 *m_iterator;
};

#endif /* CDLG_DB_FILELIST_QUERY_H */
