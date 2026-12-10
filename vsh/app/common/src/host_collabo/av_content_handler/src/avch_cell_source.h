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
	virtual ~HostAvchRecordAccessor()
	{
	}

	__attribute__((noinline)) int Update();

	SceUInt64 m_parentOhfi;
	int m_index;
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
