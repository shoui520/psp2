#include "vmc_item_visualizer.h"

#include <string.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <livespace_db/appinfo_sclient_g.h>

extern int32_t gamedataValidatePspFileName(const char *titleId);

static const char s_vmcCellSourceTypeName[] = "appdata_dirname_cell_source";

namespace {

class VmcDataQuery : public paf::common::SlotJobItem {
public:
	VmcDataQuery(const paf::string &dir, const paf::string &subDir)
		: paf::common::SlotJobItem("VmcDataQuery", NULL),
		  m_dir(dir),
		  m_subDir(subDir)
	{
	}

	virtual ~VmcDataQuery() {}

	virtual int32_t Run()
	{
		paf::string tmpStr;
		paf::LocalFileStat fileStat;
		paf::Dir dir;

		if (dir.Open(m_dir.c_str()) != 0) {
			return 0;
		}

		for (;;) {
			paf::DirEnt entry;
			if (dir.Read(&entry) != 0) {
				break;
			}
			if (entry.name == "." || entry.name == "..") {
				continue;
			}
			if (entry.type != paf::DirEnt::Type_Dir) {
				continue;
			}
			if (entry.name == "sce_sys" || entry.name == "sce_pfs") {
				continue;
			}
			if (gamedataValidatePspFileName(entry.name.c_str()) == 0) {
				continue;
			}

			paf::string vmc0Path = m_dir + '/' + entry.name + '/' + paf::string("SCEVMC0.VMP");
			if (paf::LocalFile::Getstat(vmc0Path.c_str(), &fileStat) == 0) {
				m_items.push_back(entry.name + '/' + paf::string("SCEVMC0.VMP"));
			}

			paf::string vmc1Path = m_dir + '/' + entry.name + '/' + paf::string("SCEVMC1.VMP");
			if (paf::LocalFile::Getstat(vmc1Path.c_str(), &fileStat) == 0) {
				m_items.push_back(entry.name + '/' + paf::string("SCEVMC1.VMP"));
			}
		}

		return 0;
	}

	paf::vector<paf::string> m_items;
	paf::string m_dir;
	paf::string m_subDir;
};

typedef char VmcDataQuerySize[sizeof(VmcDataQuery) == 0x48 ? 1 : -1];

} /* anonymous namespace */

bool VmcCellSource::IsInherit(const char *type) const
{
	if (type == s_vmcCellSourceTypeName) {
		return true;
	}
	return paf::ui::filelist::CellSource::IsInherit(type);
}

const char *VmcCellSource::GetTypeName() const
{
	return s_vmcCellSourceTypeName;
}

const char *VmcCellSource::TypeName()
{
	return s_vmcCellSourceTypeName;
}

void VmcCellSource::StartQuery(int32_t mode)
{
	(void)mode;
	paf::common::SharedPtr<paf::job::JobItem> job(new VmcDataQuery(m_dir, m_subDir));
	m_jobSlots.Enqueue(0, paf::ui::filelist::Manager::GetJobQueue(
		paf::ui::filelist::Manager::QUEUE_TYPE_FAST), job);
}

VmcCellSource::VmcCellSource(const paf::common::SharedPtr<VmcVisualizerFactoryBase> &factory,
			     const paf::string &dir, const paf::string &subDir)
	: m_factory(factory),
	  m_dir(dir),
	  m_subDir(subDir),
	  m_dirty(false),
	  m_items(),
	  m_pendingItems(),
	  m_jobSlots(),
	  m_callback(NULL),
	  m_callbackArg(NULL)
{
	m_jobSlots.SetRemovedFunction(OnQueryJobRemoved, this);
	StartQuery(0);
}

void VmcCellSource::SetCountCallback(CountCallback cb, void *userData)
{
	m_callback = cb;
	m_callbackArg = userData;
}

VmcCellSource::~VmcCellSource()
{
	m_jobSlots.CancelAll();
}

bool VmcCellSource::IsDirty()
{
	return m_dirty;
}

void VmcCellSource::Update(paf::ui::filelist::CellListAccessor &accessor)
{
	m_dirty = false;
	m_items.clear();
	m_items.swap(m_pendingItems);
	uint32_t oldNum = accessor.GetNum();
	accessor.Delete(0, oldNum);
	accessor.Insert(0, m_items.size());
}

int64_t VmcCellSource::GetID(int32_t index)
{
	return static_cast<int64_t>(index);
}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> VmcCellSource::GetVisualizer(
	paf::ui::filelist::VisualizerBindParam &param)
{
	if (m_factory.get() != NULL && param.m_index >= 0 &&
	    param.m_index < static_cast<int32_t>(m_items.size())) {
		return m_factory->Create(param.m_parent, m_dir, m_items[param.m_index]);
	}
	return paf::ui::filelist::CellSource::GetVisualizer(param);
}

paf::math::v4 VmcCellSource::GetVisualSize()
{
	if (m_factory.get() != NULL) {
		return m_factory->GetVisualSize();
	}
	return paf::ui::filelist::CellSource::GetVisualSize();
}

void VmcCellSource::OnQueryJobRemoved(uint32_t slotIndex,
				      paf::common::SharedPtr<paf::job::JobItem> job,
				      void *userData)
{
	paf::common::SharedPtr<paf::job::JobItem> jobRef(job);
	if (slotIndex == 0) {
		VmcCellSource *self = static_cast<VmcCellSource *>(userData);
		VmcDataQuery *query = static_cast<VmcDataQuery *>(jobRef.get());
		self->m_pendingItems.swap(query->m_items);
		self->m_dirty = true;
		if (self->m_callback != NULL) {
			self->m_callback(self->m_pendingItems.size(), self->m_callbackArg);
		}
	}
}
