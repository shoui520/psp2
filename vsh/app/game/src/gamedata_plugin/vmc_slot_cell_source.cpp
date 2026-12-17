#include "vmc_views.h"

#include <std/stdlib.h>
#include <std/string.h>
#include <std/map>
#include <datetime/datetime.h>
#include <livespace_db/lsdb_keys.h>

extern int32_t gamedataVmcGetEntryCount(void *vmcHandle, uint32_t *outMax, uint32_t *outCount);
extern int32_t gamedataVmcGetEntries(void *vmcHandle, void *outEntries);

struct VmcRawSlotEntry {
	uint8_t headerData[0x303];
	uint8_t slotType;
	char title[0x40];
	uint8_t midData[0x3C];
	char dirName[0x20];
};
typedef char VmcRawSlotEntrySize[sizeof(VmcRawSlotEntry) == 0x3A0 ? 1 : -1];

static const char s_vmcSlotCellSourceTypeName[] = "appdata_dirname_cell_source";

namespace {

class Ps1SavedataDataQuery : public paf::common::SlotJobItem {
public:
	Ps1SavedataDataQuery(const paf::string &dir, const paf::string &subDir)
		: paf::common::SlotJobItem("Ps1SavedataDataQuery", NULL),
		  m_entries(),
		  m_dir(dir),
		  m_subDir(subDir)
	{
	}

	virtual ~Ps1SavedataDataQuery() {}

	virtual int32_t Run()
	{
		paf::map<paf::datetime::DateTime, paf::string> sortMap;
		paf::datetime::DateTime dt1(0, 0, 0, 0, 0, 0, 0);
		paf::datetime::DateTime dt2(0, 0, 0, 0, 0, 0, 0);
		paf::datetime::DateTime dt3(0, 0, 0, 0, 0, 0, 0);

		uint32_t maxCount = 0;
		uint32_t count = 0;
		if (gamedataVmcGetEntryCount(
			    const_cast<char *>(m_dir.c_str()), &maxCount, &count) != 0)
			return 0;

		if (count == 0)
			return 0;

		VmcRawSlotEntry *rawEntries =
			static_cast<VmcRawSlotEntry *>(sce_paf_malloc(sizeof(VmcRawSlotEntry) * 15));
		if (rawEntries != NULL) {
			if (gamedataVmcGetEntries(
				    const_cast<char *>(m_dir.c_str()), rawEntries) != 0) {
				sce_paf_free(rawEntries);
				return 0;
			}
		}

		for (uint32_t i = 0; i < count; ++i) {
			VmcSlotEntry *raw = new VmcSlotEntry();
			paf::common::SharedPtr<VmcSlotEntry> entry(raw);
			entry->slotType = rawEntries[i].slotType;
			sce_paf_memcpy(entry->title, rawEntries[i].title, sizeof(entry->title));
			sce_paf_memcpy(entry->dirName, rawEntries[i].dirName, sizeof(entry->dirName));
			m_entries.push_back(entry);
		}

		sce_paf_free(rawEntries);
		return 0;
	}

	paf::vector<paf::common::SharedPtr<VmcSlotEntry> > m_entries;
	paf::string m_dir;
	paf::string m_subDir;
};

typedef char Ps1SavedataDataQuerySize[sizeof(Ps1SavedataDataQuery) == 0x48 ? 1 : -1];

} /* anonymous namespace */

bool VmcSlotCellSource::IsInherit(const char *type) const
{
	if (type == s_vmcSlotCellSourceTypeName)
		return true;
	return paf::ui::filelist::CellSource::IsInherit(type);
}

const char *VmcSlotCellSource::GetTypeName() const
{
	return s_vmcSlotCellSourceTypeName;
}

const char *VmcSlotCellSource::TypeName()
{
	return s_vmcSlotCellSourceTypeName;
}

void VmcSlotCellSource::StartQuery(int32_t mode)
{
	(void)mode;
	paf::common::SharedPtr<paf::job::JobItem> job(
		new Ps1SavedataDataQuery(m_dir, m_subDir));
	m_slots.Enqueue(0,
			paf::ui::filelist::Manager::GetJobQueue(
				paf::ui::filelist::Manager::QUEUE_TYPE_FAST),
			job);
}

VmcSlotCellSource::VmcSlotCellSource(
	const paf::common::SharedPtr<VmcSlotVisualizerFactoryBase> &factory,
	const paf::string &dir, const paf::string &subDir)
	: m_factory(factory),
	  m_dir(dir),
	  m_subDir(subDir),
	  m_dirty(false),
	  m_entries(),
	  m_pendingEntries(),
	  m_slots(),
	  m_callback(NULL),
	  m_callbackArg(NULL)
{
	m_slots.SetRemovedFunction(OnQueryJobRemoved, this);
	StartQuery(0);
}

void VmcSlotCellSource::SetCountCallback(CountCallback cb, void *userData)
{
	m_callback = cb;
	m_callbackArg = userData;
}

VmcSlotCellSource::~VmcSlotCellSource()
{
	m_slots.CancelAll();
}

bool VmcSlotCellSource::IsDirty()
{
	return m_dirty;
}

void VmcSlotCellSource::Update(paf::ui::filelist::CellListAccessor &accessor)
{
	m_dirty = false;
	m_entries.clear();
	m_entries.swap(m_pendingEntries);

	uint32_t oldNum = accessor.GetNum();
	accessor.Delete(0, oldNum);
	accessor.Insert(0, m_entries.size());
}

int64_t VmcSlotCellSource::GetID(int32_t index)
{
	return static_cast<int64_t>(index);
}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> VmcSlotCellSource::GetVisualizer(
	paf::ui::filelist::VisualizerBindParam &param)
{
	if (m_factory.get() != NULL && param.m_index >= 0 &&
	    param.m_index < static_cast<int32_t>(m_entries.size())) {
		return m_factory->Create(param.m_parent, m_dir, *m_entries[param.m_index]);
	}
	return paf::ui::filelist::CellSource::GetVisualizer(param);
}

paf::math::v4 VmcSlotCellSource::GetVisualSize()
{
	if (m_factory.get() != NULL)
		return m_factory->GetVisualSize();
	return paf::ui::filelist::CellSource::GetVisualSize();
}

void VmcSlotCellSource::OnQueryJobRemoved(uint32_t slotIndex,
					  paf::common::SharedPtr<paf::job::JobItem> job,
					  void *userData)
{
	VmcSlotCellSource *self = static_cast<VmcSlotCellSource *>(userData);
	paf::common::SharedPtr<paf::job::JobItem> jobRef(job);
	if (slotIndex == 0) {
		Ps1SavedataDataQuery *queryJob =
			static_cast<Ps1SavedataDataQuery *>(jobRef.get());
		self->m_pendingEntries.swap(queryJob->m_entries);
		self->m_dirty = true;
		if (self->m_callback != NULL)
			self->m_callback(self->m_pendingEntries.size(), self->m_callbackArg);
	}
}
