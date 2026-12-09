/*
 * SceGameCardInstallerPlugin: appdata_dirname_cell_source, the cells of the card's applications
 * (0x81005FAC..0x8100651E).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/new>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <common/job_slots.h>
#include <widget/w_file_list.h>
#include "../../shell/src/livespace_db/lsdb_keys.h"
#include "appdata_dirname.h"

using namespace paf;

static const char s_typeName[] = "appdata_dirname_cell_source";

/* lists the applications: the card's, as the installer read them */
class AppdataDirnameDataQuery : public common::SlotJobItem {
public:
	AppdataDirnameDataQuery(const vector<GameCardAppEntry> &apps)
		: common::SlotJobItem("AppdataDirnameDataQuery", NULL), m_apps(apps), m_result(0)
	{
	}

	virtual ~AppdataDirnameDataQuery()
	{
	}

	virtual int Run()
	{
		m_entries = m_apps;
		return 0;
	}

	vector<GameCardAppEntry> m_entries;	/* +0x20 */
	vector<GameCardAppEntry> m_apps;	/* +0x30 */
	SceInt32 m_result;			/* +0x40 */
};

bool AppdataDirnameCellSource::IsInherit(const char *type) const
{
	if (type == s_typeName)
		return true;
	return ui::filelist::CellSource::IsInherit(type);
}

const char *AppdataDirnameCellSource::GetTypeName() const
{
	return s_typeName;
}

const char *AppdataDirnameCellSource::TypeName()
{
	return s_typeName;
}

void AppdataDirnameCellSource::Query()
{
	common::SharedPtr<job::JobItem> item(new AppdataDirnameDataQuery(m_apps));

	m_slots.Enqueue(0, ui::filelist::Manager::GetJobQueue(ui::filelist::Manager::QUEUE_TYPE_FAST),
			item);
}

AppdataDirnameCellSource::AppdataDirnameCellSource(
	common::SharedPtr<AppdataDirnameVisualizerFactory> factory, const string &dir,
	const vector<GameCardAppEntry> &apps)
	: m_factory(factory), m_dir(dir), m_dirty(false), m_callback(NULL), m_callbackArg(NULL),
	  m_apps(apps)
{
	m_slots.SetRemovedFunction(OnQueryRemoved, this);
	Query();
}

AppdataDirnameCellSource::~AppdataDirnameCellSource()
{
	m_slots.CancelAll();
}

bool AppdataDirnameCellSource::IsDirty()
{
	return m_dirty;
}

void AppdataDirnameCellSource::Stop()
{
	m_slots.CancelAll();
}

void AppdataDirnameCellSource::Update(ui::filelist::CellListAccessor &accessor)
{
	m_dirty = false;
	m_entries.clear();
	m_entries.swap(m_pending);
	accessor.Delete(0, accessor.GetNum());
	accessor.Insert(0, m_entries.size());
}

int64_t AppdataDirnameCellSource::GetID(int32_t index)
{
	return index;
}

intrusive_ptr<ui::filelist::Visualizer> AppdataDirnameCellSource::GetVisualizer(
	ui::filelist::VisualizerBindParam &param)
{
	if (m_factory.get() != NULL && param.m_index >= 0 &&
	    param.m_index < (int32_t)m_entries.size())
		return m_factory->Create(param.m_parent, m_dir, m_entries[param.m_index].titleId,
					 m_entries[param.m_index].size);
	return ui::filelist::CellSource::GetVisualizer(param);
}

math::v4 AppdataDirnameCellSource::GetVisualSize()
{
	if (m_factory.get() != NULL)
		return m_factory->GetVisualSize();
	return ui::filelist::CellSource::GetVisualSize();
}

void AppdataDirnameCellSource::OnQueryRemoved(uint32_t index, common::SharedPtr<job::JobItem> item,
					      void *userdata)
{
	AppdataDirnameCellSource *self = static_cast<AppdataDirnameCellSource *>(userdata);
	common::SharedPtr<job::JobItem> held(item);
	AppdataDirnameDataQuery *query = static_cast<AppdataDirnameDataQuery *>(held.get());

	if (index == 0) {
		self->m_pending.swap(query->m_entries);
		self->m_dirty = true;
		if (self->m_callback != NULL)
			self->m_callback(query->m_result, self->m_pending.size(), self->m_callbackArg);
	}
}
