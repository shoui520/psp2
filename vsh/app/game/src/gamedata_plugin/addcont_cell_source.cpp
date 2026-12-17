#include "addcont_sublist.h"

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/map>
#include <std/string.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <datetime/datetime.h>
#include <livespace_db/lsdb_keys.h>

extern void gamedataLockShellAndPower();
extern void gamedataUnlockShellAndPower();

static const char s_addcontCellSourceTypeName[] = "psp2_addcont_cell_source";

namespace {

class Psp2AddcontDataQuery : public paf::common::SlotJobItem {
public:
	Psp2AddcontDataQuery(const paf::vector<paf::string> &dirs,
			     const paf::string &dirPrefix,
			     const paf::string &contentId,
			     int32_t category)
		: paf::common::SlotJobItem("Psp2AddcontDataQuery", NULL),
		  m_items(),
		  m_dirs(dirs),
		  m_dirPrefix(dirPrefix),
		  m_contentId(contentId),
		  m_category(category)
	{
	}

	virtual ~Psp2AddcontDataQuery() {}

	virtual int32_t Run()
	{
		paf::map<paf::datetime::DateTime, paf::string> sortedItems;
		paf::string fullPath;
		paf::LocalFileStat st;

		gamedataLockShellAndPower();
		for (paf::vector<paf::string>::iterator it = m_dirs.begin(); it != m_dirs.end(); ++it) {
			paf::Dir dir;
			if (dir.Open(it->c_str()) != 0)
				continue;

			for (;;) {
				paf::DirEnt ent;
				if (dir.Read(&ent) != 0)
					break;
				if (ent.name == "." || ent.name == "..")
					continue;
				if (ent.type != paf::DirEnt::Type_Dir)
					continue;
				if (ent.name == "sce_sys" || ent.name == "sce_pfs")
					continue;

				fullPath = (*it) + '/' + ent.name;
				paf::LocalFile::Getstat(fullPath.c_str(), &st);
				while (sortedItems.find(st.st_ctime) != sortedItems.end()) {
					++st.st_ctime.m_microsecond;
				}
				sortedItems[st.st_ctime] = fullPath;
			}
			dir.Close();
		}
		gamedataUnlockShellAndPower();

		if (sortedItems.size() != 0) {
			paf::map<paf::datetime::DateTime, paf::string>::iterator it = sortedItems.end();
			--it;
			while (it != sortedItems.begin()) {
				m_items.push_back(it->second);
				--it;
			}
			m_items.push_back(it->second);
		}
		return 0;
	}

	paf::vector<paf::string> m_items;
	paf::vector<paf::string> m_dirs;
	paf::string m_dirPrefix;
	paf::string m_contentId;
	int32_t m_category;
};
typedef char Psp2AddcontDataQuerySize[sizeof(Psp2AddcontDataQuery) == 0x5C ? 1 : -1];

} /* anonymous namespace */

bool AddcontCellSource::IsInherit(const char *type) const
{
	if (type == s_addcontCellSourceTypeName)
		return true;
	return paf::ui::filelist::CellSource::IsInherit(type);
}

const char *AddcontCellSource::GetTypeName() const
{
	return s_addcontCellSourceTypeName;
}

void AddcontCellSource::StartQuery(int32_t flags)
{
	(void)flags;
	paf::common::SharedPtr<paf::job::JobItem> job(
		new Psp2AddcontDataQuery(m_dirs, m_dirPrefix, m_contentId, m_category));
	m_jobSlots.Enqueue(0, paf::ui::filelist::Manager::GetJobQueue(paf::ui::filelist::Manager::QUEUE_TYPE_FAST), job);
}

AddcontCellSource::AddcontCellSource(paf::common::SharedPtr<AddcontVisualizerFactory> factory,
				     int32_t category, const paf::string &contentId,
				     const paf::vector<paf::string> &dirs,
				     const paf::string &dirPrefix)
	: m_factory(factory),
	  m_dirs(dirs),
	  m_dirPrefix(dirPrefix),
	  m_contentId(contentId),
	  m_dirty(false),
	  m_items(),
	  m_pendingItems(),
	  m_jobSlots(),
	  m_category(category),
	  m_onQueryDone(NULL),
	  m_onQueryDoneArg(NULL)
{
	m_jobSlots.SetRemovedFunction(OnQueryRemoved, this);
	StartQuery(0);
}

void AddcontCellSource::SetQueryDoneCallback(QueryDoneCallback cb, void *userData)
{
	m_onQueryDone = cb;
	m_onQueryDoneArg = userData;
}

AddcontCellSource::~AddcontCellSource()
{
	m_jobSlots.CancelAll();
}

bool AddcontCellSource::IsDirty()
{
	return m_dirty;
}

void AddcontCellSource::Update(paf::ui::filelist::CellListAccessor &accessor)
{
	m_dirty = false;
	m_items.clear();
	m_items.swap(m_pendingItems);
	uint32_t oldCount = accessor.GetNum();
	accessor.Delete(0, oldCount);
	accessor.Insert(0, m_items.size());
}

int64_t AddcontCellSource::GetID(int32_t index)
{
	return static_cast<int64_t>(index);
}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> AddcontCellSource::GetVisualizer(
	paf::ui::filelist::VisualizerBindParam &param)
{
	if (m_factory.get() != NULL && param.m_index >= 0 && param.m_index < (int32_t)m_items.size())
		return m_factory->Create(param.m_parent, m_items[param.m_index]);
	return paf::ui::filelist::CellSource::GetVisualizer(param);
}

paf::math::v4 AddcontCellSource::GetVisualSize()
{
	if (m_factory.get() != NULL)
		return m_factory->GetVisualSize();
	return paf::ui::filelist::CellSource::GetVisualSize();
}

void AddcontCellSource::OnQueryRemoved(uint32_t slotIndex,
				       paf::common::SharedPtr<paf::job::JobItem> job,
				       void *userData)
{
	paf::common::SharedPtr<paf::job::JobItem> jobRef(job);
	if (slotIndex == 0) {
		AddcontCellSource *self = static_cast<AddcontCellSource *>(userData);
		Psp2AddcontDataQuery *query = static_cast<Psp2AddcontDataQuery *>(jobRef.get());
		self->m_pendingItems.swap(query->m_items);
		self->m_dirty = true;
		if (self->m_onQueryDone != NULL)
			self->m_onQueryDone(self->m_pendingItems.size(), self->m_onQueryDoneArg);
	}
}
