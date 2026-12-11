/*
 * SceAvContentHandler: the file list classes an application shows the host's content with.
 *
 * Only the cell source's type name "host_avch_cell_source" is Sony's; the classes follow the
 * shape of the shared DB file list (vsh/app/common/src/filelist: DBRecordAccessor,
 * DBVisualizerFactory, DBVisualizer), and their names are ours (PLACEHOLDER).
 */
#pragma once

#include <stddef.h>
#include <scetypes.h>
#include <common/ref_obj.h>
#include <common/shared_ptr.h>
#include <common/job_slots.h>
#include <widget/w_file_list.h>
#include <filelist/filelist_internal.h>
#include "avch_internal.h"

/* one cell's object in the content cache: the folder it is listed under and its index there */
class HostAvchRecordAccessor : public paf::common::RefObj {
public:
	__attribute__((noinline)) HostAvchRecordAccessor(SceUInt64 parentOhfi, int index);

	virtual ~HostAvchRecordAccessor()
	{
	}

	/* the object as the content cache has it, an empty one before it is read */
	HostAvchObjectInfo GetObjectInfo() const;
	__attribute__((noinline)) int Update();

	SceUInt64 m_parentOhfi;
	int m_index;
};

class HostAvchVisualizerFactory;

typedef paf::vector<paf::common::SharedPtr<HostAvchObjectInfo> > HostAvchObjectList;

PAF_VECTOR_NOINLINE_PUSH_BACK(paf::common::SharedPtr<HostAvchObjectInfo>,
			      paf::allocator<paf::common::SharedPtr<HostAvchObjectInfo> >)

/*
 * Lists or counts the objects of one host folder for a cell source ("SceMtpHostDataQuery",
 * vtable 0x8103E9F0). The content cache derives its own job from it. The method and member
 * names are ours except CbIsCanceled and CbNortification (the asserts name them).
 */
class HostAvchQueryJob : public paf::common::SlotJobItem {
public:
	/* what the cell source asks for once the job has its result (the job only waits for it) */
	typedef void (*ApplyFunc)(paf::ui::filelist::CellListAccessor &accessor, void *userdata);

	/* the cells the job's result goes to, and the cell source's object list */
	class UpdateParam {
	public:
		paf::ui::filelist::CellListAccessor *m_accessor;
		HostAvchObjectList *m_objects;
	};

	__attribute__((noinline)) explicit HostAvchQueryJob(const HostAvchQueryParam &query);

	virtual ~HostAvchQueryJob()
	{
	}

	virtual void Cancel();
	virtual int Run();
	virtual void Finish(int result);
	virtual int RunCount();
	virtual int RunQuery();
	/* the host listed object */
	virtual void OnObject(const HostAvchObjectInfo &object);

	void Apply(const UpdateParam &param);

	bool WaitForApply(ApplyFunc func, void *userdata)
	{
		bool applied = false;

		m_mutex.Lock();
		if (!paf::job::JobItem::IsCanceled()) {
			m_applyFunc = func;
			m_applyArg = userdata;
			m_cond.Wait(0);
			applied = !paf::job::JobItem::IsCanceled();
		}
		m_mutex.Unlock();
		return applied;
	}

	static bool CbIsCanceled(void *userData);
	static void CbNortification(const HostAvchObjectInfo &object, void *userData);

	paf::thread::Mutex m_mutex;
	paf::thread::Cond m_cond;
	HostAvchQueryParam m_query;
	ApplyFunc m_applyFunc;		/* set while the result waits for the cell source */
	void *m_applyArg;
	HostAvchObjectList m_objects;
	int m_runResult;		/* what Run returned */
	int m_count;			/* the objects found */
	int m_waitTimeout;		/* ms to wait while the host is busy */
	SceUInt32 m_retryCount;		/* busy answers before the job gives up */

protected:
	int getChildFolderCount();
	int count();
	int query();
};

/*
 * The cell source an application lists one host folder with (type name
 * "host_avch_cell_source", vtable 0x8103E9A0). Each query runs as a HostAvchQueryJob; the
 * jobs' results go to the cells in Update.
 */
class HostAvchCellSource : public paf::ui::filelist::CellSource {
public:
	/* the number of objects, once a query finished */
	typedef void (*UpdatedCallback)(HostAvchCellSource *source, int count, void *userdata);
	/* ... and the query's result */
	typedef void (*FinishedCallback)(HostAvchCellSource *source, int count, void *userdata,
					 int result);

	explicit HostAvchCellSource(paf::common::SharedPtr<HostAvchVisualizerFactory> factory);
	/* nothing reads mode (name ours) */
	HostAvchCellSource(paf::common::SharedPtr<HostAvchVisualizerFactory> factory, int mode,
			   SceUInt64 parentOhfi);
	HostAvchCellSource(paf::common::SharedPtr<HostAvchVisualizerFactory> factory,
			   const HostAvchQueryParam &query);
	virtual ~HostAvchCellSource();

	static const char *TypeName();
	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual bool IsDirty();
	virtual void Update(paf::ui::filelist::CellListAccessor &accessor);
	virtual int64_t GetID(int32_t index);
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> GetVisualizer(
		paf::ui::filelist::VisualizerBindParam &param);
	virtual paf::math::v4 GetVisualSize();
	/* lists parentOhfi again */
	virtual void Query(SceUInt64 parentOhfi);
	virtual void OnJobRemoved(uint32_t slotIndex, paf::common::SharedPtr<paf::job::JobItem> job);
	virtual void NotifyUpdated();
	virtual void NotifyFinished(int result);

	void Query(const HostAvchQueryParam &query);
	void SetUpdatedCallback(UpdatedCallback func, void *userdata);
	void SetFinishedCallback(FinishedCallback func, void *userdata);

	static void CBJobFinished(uint32_t slotIndex, paf::common::SharedPtr<paf::job::JobItem> job,
				  void *userdata);

	paf::common::SharedPtr<HostAvchVisualizerFactory> m_factory;
	HostAvchObjectList m_objects;
	paf::common::JobSlots m_jobSlots;
	UpdatedCallback m_updatedCb;
	void *m_updatedArg;
	FinishedCallback m_finishedCb;
	void *m_finishedArg;
	bool m_countOnly;		/* the cells read their objects from the content cache */
	SceUInt64 m_parentOhfi;
	int m_count;
};

/*
 * What the application makes the cell visualizers with (vtable exported as 398B9CD9). The cell
 * source asks for one per object it listed, or, while it reads from the content cache, per
 * cache record; neither is made unless the application overrides it.
 */
class HostAvchVisualizerFactory {
public:
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent, const HostAvchObjectInfo &object);
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent, paf::intrusive_ptr<HostAvchRecordAccessor> accessor);
	virtual paf::math::v4 GetVisualSize() = 0;

	virtual ~HostAvchVisualizerFactory()
	{
	}
};

/* a visualizer that shows one content cache record (vtable exported as DBE86B15) */
class HostAvchVisualizer : public filelist::BasicVisualizer {
public:
	HostAvchVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
			   paf::intrusive_ptr<HostAvchRecordAccessor> accessor,
			   const paf::IDParam &templateId, const paf::IDParam &itemId);

	virtual ~HostAvchVisualizer()
	{
	}

	virtual void RequestRefresh();
	virtual void RequestUpdate();
	virtual void OnAccessorUpdated();
	virtual void OnAccessorJobRemoved(uint32_t slotIndex,
					  paf::common::SharedPtr<paf::job::JobItem> job);

	static void AccessorJobRemovedCallback(uint32_t slotIndex,
					       paf::common::SharedPtr<paf::job::JobItem> job,
					       void *userdata);

	paf::common::JobSlots m_accessorJobSlots;
	paf::intrusive_ptr<HostAvchRecordAccessor> m_recordAccessor;
	void *m_heap;		/* handed to the update job; NULL here */
};
