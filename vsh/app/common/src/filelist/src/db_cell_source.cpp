/*
 * DBCellSource and DBDataQueryJob ("ScePafFileListDBDataQuery").
 */
#include "../db_filelist.h"

namespace filelist {

namespace {

void EmptyApplyCallback(paf::ui::filelist::CellListAccessor &accessor, void *userdata)
{
	(void)accessor;
	(void)userdata;
}

class DBDataQueryJob : public paf::common::SlotJobItem, public DBSyncController {
public:
	explicit DBDataQueryJob(paf::intrusive_ptr<DBIteratorFactory> factory)
		: paf::common::SlotJobItem("ScePafFileListDBDataQuery", NULL),
		  m_mutex("ScePafFileListDBDataQuery", 0),
		  m_cond(m_mutex, "ScePafFileListDBDataQuery", 0),
		  m_applyFunc(NULL),
		  m_applyUserdata(NULL),
		  m_factory(factory),
		  m_iterator(),
		  m_refreshMode(0)
	{
	}

	DBDataQueryJob(paf::intrusive_ptr<DBResultIterator> iterator, SceInt32 refreshMode)
		: paf::common::SlotJobItem("ScePafFileListDBDataQuery", NULL),
		  m_mutex("ScePafFileListDBDataQuery", 0),
		  m_cond(m_mutex, "ScePafFileListDBDataQuery", 0),
		  m_applyFunc(NULL),
		  m_applyUserdata(NULL),
		  m_factory(),
		  m_iterator(iterator),
		  m_refreshMode(refreshMode)
	{
	}

	virtual ~DBDataQueryJob() {}

	virtual void Cancel()
	{
		m_mutex.Lock();
		m_applyFunc = NULL;
		m_cond.Notify();
		paf::job::JobItem::Cancel();
		m_mutex.Unlock();
	}

	virtual int Run()
	{
		if (m_refreshMode != 0) {
			m_iterator->Refresh(this);
		} else {
			m_iterator = m_factory->CreateIterator();
			if (m_iterator.get() != NULL)
				WaitForApply(&EmptyApplyCallback, NULL);
		}
		return 0;
	}

	virtual bool IsCanceled()
	{
		return paf::job::JobItem::IsCanceled();
	}

	virtual bool WaitForApply(ApplyFunc func, void *userdata)
	{
		m_mutex.Lock();
		if (paf::job::JobItem::IsCanceled()) {
			m_mutex.Unlock();
			return false;
		}
		m_applyFunc = func;
		m_applyUserdata = userdata;
		m_cond.Wait(0);
		bool ok = !paf::job::JobItem::IsCanceled();
		m_mutex.Unlock();
		return ok;
	}

	virtual SceInt32 GetRefreshMode()
	{
		return m_refreshMode;
	}

	paf::thread::Mutex m_mutex;
	paf::thread::Cond m_cond;
	ApplyFunc m_applyFunc;
	void *m_applyUserdata;
	paf::intrusive_ptr<DBIteratorFactory> m_factory;
	paf::intrusive_ptr<DBResultIterator> m_iterator;
	SceInt32 m_refreshMode;
};

} /* anonymous namespace */

const char *DBCellSource::TypeName()
{
	return "db_cell_source";
}

bool DBCellSource::IsInherit(const char *type) const
{
	if (type == DBCellSource::TypeName())
		return true;
	return paf::ui::filelist::CellSource::IsInherit(type);
}

const char *DBCellSource::GetTypeName() const
{
	return DBCellSource::TypeName();
}

void DBCellSource::Init(paf::common::SharedPtr<DBVisualizerFactory> visualizerFactory)
{
	m_visualizerFactory = visualizerFactory;
	m_refreshMode = 1;
	m_autoRefreshLockCount = 0;
	m_suspendCount = 0;
	m_pendingRefreshMode = -1;
	m_jobSlots.SetRemovedFunction(&DBCellSource::OnQueryJobRemoved, this);
	m_countCallback = NULL;
	m_countCallbackArg = NULL;
	m_updatedCallback = NULL;
	m_updatedCallbackArg = NULL;
}

DBCellSource::DBCellSource(paf::common::SharedPtr<DBVisualizerFactory> visualizerFactory,
			   const paf::string &sql,
			   const paf::string &dbPath,
			   SceInt32 openFlags)
	: m_visualizerFactory(),
	  m_iterator(),
	  m_jobSlots(),
	  m_iteratorFactory()
{
	Init(visualizerFactory);
	SetQuery(sql, dbPath, openFlags);
}

#ifdef FILELIST_DB_CELL_SOURCE_FACTORY_CTOR
DBCellSource::DBCellSource(paf::common::SharedPtr<DBVisualizerFactory> visualizerFactory,
			   paf::intrusive_ptr<DBIteratorFactory> iteratorFactory)
	: m_visualizerFactory(),
	  m_iterator(),
	  m_jobSlots(),
	  m_iteratorFactory()
{
	Init(visualizerFactory);
	SetIteratorFactory(iteratorFactory);
}
#endif

DBCellSource::~DBCellSource()
{
	m_jobSlots.CancelAll();
}

void DBCellSource::SetIteratorFactory(const paf::intrusive_ptr<DBIteratorFactory> &factory)
{
	m_iteratorFactory = factory;
	if (m_suspendCount != 0) {
		m_pendingRefreshMode = 0;
		return;
	}

	paf::common::SharedPtr<paf::job::JobItem> job(new DBDataQueryJob(m_iteratorFactory));
	m_jobSlots.Enqueue(0,
			   paf::ui::filelist::Manager::GetJobQueue(
				   paf::ui::filelist::Manager::QUEUE_TYPE_FAST),
			   job);
}

__attribute__((noinline))
void DBCellSource::SetQuery(const paf::string &sql, const paf::string &dbPath, SceInt32 openFlags)
{
	if (sql.empty() || dbPath.empty())
		return;

	paf::intrusive_ptr<DBIteratorFactory> factory(
		new DBBasicIteratorFactory(sql, dbPath, openFlags));
	SetIteratorFactory(factory);
}

void DBCellSource::RequestRefresh(SceInt32 refreshMode)
{
	if (m_suspendCount != 0) {
		if (m_pendingRefreshMode != 0)
			m_pendingRefreshMode = refreshMode;
		return;
	}

	if (refreshMode == 0) {
		paf::common::SharedPtr<paf::job::JobItem> job(
			new DBDataQueryJob(m_iteratorFactory));
		m_jobSlots.Enqueue(0,
				   paf::ui::filelist::Manager::GetJobQueue(
					   paf::ui::filelist::Manager::QUEUE_TYPE_FAST),
				   job);
	} else if (m_iterator.get() != NULL) {
		paf::common::SharedPtr<paf::job::JobItem> job(
			new DBDataQueryJob(m_iterator, refreshMode));
		m_jobSlots.Enqueue(0,
				   paf::ui::filelist::Manager::GetJobQueue(
					   paf::ui::filelist::Manager::QUEUE_TYPE_FAST),
				   job);
	}
}

void DBCellSource::SetRefreshMode(SceInt32 refreshMode)
{
	m_refreshMode = refreshMode;
}

void DBCellSource::SetAutoRefreshDisabled(bool disabled)
{
	if (disabled)
		++m_autoRefreshLockCount;
	else
		--m_autoRefreshLockCount;
}

void DBCellSource::SetSuspended(bool suspended)
{
	if (suspended) {
		++m_suspendCount;
		if (m_suspendCount == 1 && m_jobSlots.Contains(0)) {
			paf::common::SharedPtr<paf::job::JobItem> item = m_jobSlots.Get(0);
			DBDataQueryJob *job = static_cast<DBDataQueryJob *>(item.get());
			if (job->m_refreshMode != 0 || job->m_factory.get() != NULL)
				m_pendingRefreshMode = job->m_refreshMode;
			m_jobSlots.Cancel(0);
		}
	} else {
		--m_suspendCount;
		if (m_suspendCount == 0 && m_pendingRefreshMode != -1) {
			RequestRefresh(m_pendingRefreshMode);
			m_pendingRefreshMode = -1;
		}
	}
}

void DBCellSource::SetUpdatedCallback(UpdatedCallback callback, void *userdata)
{
	m_updatedCallback = callback;
	m_updatedCallbackArg = userdata;
}

void DBCellSource::SetCountCallback(CountCallback callback, void *userdata)
{
	m_countCallback = callback;
	m_countCallbackArg = userdata;
}

void DBCellSource::OnCountChanged()
{
	if (m_countCallback != NULL) {
		SceInt32 count = (m_iterator.get() != NULL) ? m_iterator->GetCount() : 0;
		m_countCallback(this, count, m_countCallbackArg);
	}
}

bool DBCellSource::IsDirty()
{
	if (m_suspendCount != 0)
		return false;

	if (!m_jobSlots.Contains(0)) {
		if (m_autoRefreshLockCount == 0 &&
		    m_iterator.get() != NULL && m_iterator->IsChanged()) {
			RequestRefresh(m_refreshMode);
		}
		return false;
	}

	paf::common::SharedPtr<paf::job::JobItem> item = m_jobSlots.Get(0);
	DBDataQueryJob *job = static_cast<DBDataQueryJob *>(item.get());
	job->m_mutex.Lock();
	bool dirty = (job->m_applyFunc != NULL);
	job->m_mutex.Unlock();
	return dirty;
}

void DBCellSource::Update(paf::ui::filelist::CellListAccessor &accessor)
{
	if (!m_jobSlots.Contains(0))
		return;

	paf::common::SharedPtr<paf::job::JobItem> item = m_jobSlots.Get(0);
	DBDataQueryJob *job = static_cast<DBDataQueryJob *>(item.get());
	job->m_mutex.Lock();
	if (job->m_refreshMode == 0) {
		uint32_t curNum = accessor.GetNum();
		accessor.Delete(0, curNum);
		accessor.Insert(0, static_cast<uint32_t>(job->m_iterator->GetCount()));

		paf::intrusive_ptr<DBResultIterator> prev = m_iterator;
		m_iterator = job->m_iterator;
		job->m_iterator = prev;
		job->m_iterator = NULL;
		job->m_factory = NULL;
	} else {
		job->m_applyFunc(accessor, job->m_applyUserdata);
	}
	job->m_applyFunc = NULL;
	job->m_cond.Notify();
	job->m_mutex.Unlock();
}

int64_t DBCellSource::GetID(int32_t index)
{
	if (m_iterator.get() != NULL)
		return m_iterator->GetID(index);
	return paf::ui::filelist::CellSource::GetID(index);
}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> DBCellSource::GetVisualizer(
	paf::ui::filelist::VisualizerBindParam &param)
{
	if (m_visualizerFactory.get() != NULL) {
		paf::intrusive_ptr<DBRecordAccessor> accessor(
			new DBRecordAccessor(m_iterator, param.m_id));
		return m_visualizerFactory->CreateVisualizer(param.m_parent, accessor);
	}
	return paf::ui::filelist::CellSource::GetVisualizer(param);
}

paf::math::v4 DBCellSource::GetVisualSize()
{
	if (m_visualizerFactory.get() != NULL)
		return m_visualizerFactory->GetVisualSize();
	return paf::ui::filelist::CellSource::GetVisualSize();
}

bool DBCellSource::IsDraggable()
{
	if (m_iterator.get() != NULL)
		return m_iterator->IsDraggable();
	return paf::ui::filelist::CellSource::IsDraggable();
}

void DBCellSource::OnMoved(int32_t from, int32_t to)
{
	if (m_iterator.get() != NULL)
		m_iterator->MoveItem(from, to);
	paf::ui::filelist::CellSource::OnMoved(from, to);
}

void DBCellSource::OnDragStart(int32_t index)
{
	SetSuspended(true);
	paf::ui::filelist::CellSource::OnDragStart(index);
}

void DBCellSource::OnDragStop(int32_t index)
{
	SetSuspended(false);
	paf::ui::filelist::CellSource::OnDragStop(index);
}

void DBCellSource::OnUpdated()
{
	paf::ui::filelist::CellSource::OnUpdated();
	if (m_updatedCallback != NULL)
		m_updatedCallback(this, m_updatedCallbackArg);
}

void DBCellSource::OnQueryJobRemoved(uint32_t slotIndex,
				     paf::common::SharedPtr<paf::job::JobItem> job,
				     void *userdata)
{
	paf::common::SharedPtr<paf::job::JobItem> heldJob(job);
	(void)heldJob;
	DBCellSource *self = static_cast<DBCellSource *>(userdata);
	if (slotIndex == 0)
		self->OnCountChanged();
}

} /* namespace filelist */
