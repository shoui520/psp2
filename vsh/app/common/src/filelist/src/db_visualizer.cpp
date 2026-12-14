/*
 * DBVisualizer and UpdateAccessorJob ("UpdateAccessorJob").
 */
#include "../db_filelist.h"

namespace filelist {

namespace {

class UpdateAccessorJob : public paf::common::SlotJobItem {
public:
	UpdateAccessorJob(paf::intrusive_ptr<DBRecordAccessor> srcAccessor,
			  const paf::string &columns,
			  void *heap,
			  paf::common::SharedPtr<DBSubQueryProvider> subQuery)
		: paf::common::SlotJobItem("UpdateAccessorJob", NULL),
		  m_accessor(new DBRecordAccessor(srcAccessor->m_iterator, srcAccessor->m_id)),
		  m_columns(columns),
		  m_heap(heap),
		  m_subQuery(subQuery)
	{
	}

	virtual ~UpdateAccessorJob() {}

	virtual int Run()
	{
		m_accessor->FetchColumns(m_columns, m_heap);
		if (m_subQuery.get() != NULL) {
			for (;;) {
				DBSubQueryParam param;
				param.accessor = m_accessor;
				m_subQuery->BuildSubQuery(param);
				if (param.sql.empty())
					break;
				m_accessor->AppendQueryOnIterator(
					param.sql, param.bindValues.get(), m_heap);
			}
		}
		return 0;
	}

	paf::intrusive_ptr<DBRecordAccessor> m_accessor;
	paf::string m_columns;
	void *m_heap;
	paf::common::SharedPtr<DBSubQueryProvider> m_subQuery;
};

} /* anonymous namespace */

const char *DBVisualizer::TypeName()
{
	return "db_visualizer";
}

bool DBVisualizer::IsInherit(const char *type) const
{
	if (type == DBVisualizer::TypeName())
		return true;
	return BasicVisualizer::IsInherit(type);
}

const char *DBVisualizer::GetTypeName() const
{
	return DBVisualizer::TypeName();
}

DBVisualizer::DBVisualizer(paf::ui::Widget *parent,
			   paf::Plugin *plugin,
			   const paf::IDParam &templateId,
			   const paf::IDParam &itemId,
			   paf::intrusive_ptr<DBRecordAccessor> accessor)
	: BasicVisualizer(parent, plugin, templateId, itemId),
	  m_accessorJobSlots(),
	  m_recordAccessor(accessor),
	  m_heap(plugin->m_private_heap),
	  m_updatedCallback(NULL),
	  m_updatedCallbackArg(NULL)
{
	m_accessorJobSlots.SetRemovedFunction(&DBVisualizer::AccessorJobRemovedCallback, this);
}

void DBVisualizer::SetUpdatedCallback(UpdatedCallback callback, void *userdata)
{
	m_updatedCallback = callback;
	m_updatedCallbackArg = userdata;
}

void DBVisualizer::RequestUpdate(const paf::string &columns)
{
	paf::common::SharedPtr<DBSubQueryProvider> empty;
	RequestUpdateEx(columns, empty);
}

void DBVisualizer::RequestUpdateEx(const paf::string &columns,
				   const paf::common::SharedPtr<DBSubQueryProvider> &subQuery)
{
	paf::common::SharedPtr<paf::job::JobItem> job(
		new UpdateAccessorJob(m_recordAccessor, columns, m_heap, subQuery));
	m_accessorJobSlots.Enqueue(
		0,
		paf::ui::filelist::Manager::GetJobQueue(
			paf::ui::filelist::Manager::QUEUE_TYPE_FAST),
		job);
}

void DBVisualizer::OnAccessorUpdated()
{
	if (m_updatedCallback != NULL)
		m_updatedCallback(this, m_updatedCallbackArg);
}

void DBVisualizer::RequestRefresh()
{
}

void DBVisualizer::Stop()
{
	m_accessorJobSlots.CancelAll();
	m_recordAccessor->Unlock();
	BasicVisualizer::Stop();
}

void DBVisualizer::AccessorJobRemovedCallback(uint32_t slotIndex,
					      paf::common::SharedPtr<paf::job::JobItem> job,
					      void *userdata)
{
	DBVisualizer *self = static_cast<DBVisualizer *>(userdata);
	self->OnAccessorJobRemoved(slotIndex, job);
}

void DBVisualizer::OnAccessorJobRemoved(uint32_t slotIndex,
					paf::common::SharedPtr<paf::job::JobItem> job)
{
	if (slotIndex == 0) {
		UpdateAccessorJob *uJob = static_cast<UpdateAccessorJob *>(job.get());
		m_recordAccessor = uJob->m_accessor;
		m_recordAccessor->Lock();
		OnAccessorUpdated();
	}
}

} /* namespace filelist */
