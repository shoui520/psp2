#include "host_import_view.h"

#include <common/job_slots.h>
#include <widget/w_file_list.h>

extern bool gamedataIsHostTransferMode(void);
extern int32_t gamedataValidatePspFileName(const char *contentId);
struct EmuListEntry {
	char titleId[10];
};
extern bool gamedataIsAllowLoadPspEmuWhiteList(void);
extern bool gamedataEmuListIsEnabled(void);
extern int32_t gamedataUpdatePspEmuList(void);
extern int32_t gamedataEmuListLoad(paf::vector<EmuListEntry> *outList, uint32_t *outMode);
extern int32_t gamedataEmuListRemoveFiles(void);
extern bool gamedataEmuListContains(const char *titleId, const paf::vector<EmuListEntry> *list,
				    int32_t mode);
extern int32_t gamedataMtpCancelActiveTx(void);

struct HostMtpEnumItem {
	uint32_t storageId;
	uint32_t parentHandle;
	uint32_t itemId;
	uint32_t objectFormat;
	uint64_t size;
	paf::string title;
	paf::string subtitle;
	paf::string description;
	paf::string contentType;
	paf::string parentId;
	paf::string createDate;
	paf::string modifyDate;
	uint32_t objectHandle;
	uint32_t flags;
	uint32_t transferSize;
	uint8_t color[4];
};

typedef char HostMtpEnumItemSize[sizeof(HostMtpEnumItem) == 0x80 ? 1 : -1];

typedef void (*MtpXmlEntryCallback)(const void *entry, void *userData);
extern int32_t gamedataMtpListObjects(uint32_t category, uint32_t parentHandle,
				      MtpXmlEntryCallback cb, void *userData);

static const char s_mtpHostCellSourceTypeName[] = "mtp_host_cell_source";

PAF_VECTOR_NOINLINE_PUSH_BACK(paf::common::SharedPtr<HostImportItemEntry>, paf::allocator<paf::common::SharedPtr<HostImportItemEntry> >)

namespace {

class MtpHostDataQuery : public paf::common::SlotJobItem {
public:
	MtpHostDataQuery(int32_t hostCategory, uint32_t parentHandle, int32_t category)
		: paf::common::SlotJobItem("MtpHostDataQuery", NULL),
		  m_hostCategory(hostCategory),
		  m_parentHandle(parentHandle),
		  m_category(category),
		  m_enumCategory(hostCategory),
		  m_errorCode(0)
	{
	}

	virtual ~MtpHostDataQuery() {}

	virtual void Cancel()
	{
		gamedataMtpCancelActiveTx();
		paf::job::JobItem::Cancel();
	}

	virtual int32_t Run()
	{
		bool allowWhitelist = gamedataIsAllowLoadPspEmuWhiteList();
		bool needsFilter = allowWhitelist && gamedataEmuListIsEnabled();
		paf::vector<EmuListEntry> entitlementList;
		uint32_t entitlementMode = 0;

		if (IsCanceled())
			return 0;

		if ((m_category == 14 || m_category == 15) && needsFilter) {
			m_errorCode = gamedataUpdatePspEmuList();
			if (m_errorCode < 0)
				return m_errorCode;

			m_errorCode = gamedataEmuListLoad(&entitlementList,
							  &entitlementMode);
			if (m_errorCode < 0) {
				gamedataEmuListRemoveFiles();
				return m_errorCode;
			}
		}

		if (IsCanceled())
			return 0;

		int32_t enumRet = 0;
		do {
			enumRet = gamedataMtpListObjects(
				m_hostCategory, m_parentHandle,
				reinterpret_cast<MtpXmlEntryCallback>(OnObjectFound), this);
			if (IsCanceled())
				return 0;
		} while (enumRet == (int32_t)0x80540103);

		if (IsCanceled())
			return 0;

		if (m_category == 13 || m_category == 14 || m_category == 15) {
			paf::vector<paf::common::SharedPtr<HostImportItemEntry> >::iterator it =
				m_items.begin();
			while (it != m_items.end()) {
				if (IsCanceled())
					return 0;

				uint32_t handle = (*it)->objectHandle;
				bool keep = false;
				if (m_category == 13) {
					keep = (handle == 21 || handle == 22);
				} else if (m_category == 15) {
					keep = (handle == 6);
				} else {
					keep = (handle == 7 || handle == 15 ||
						handle == 16 || handle == 14);
				}

				if (!keep) {
					it = m_items.erase(it);
					continue;
				}

				if ((m_category == 14 || m_category == 15) && needsFilter &&
				    !gamedataEmuListContains((*it)->contentType.c_str(),
							     &entitlementList,
							     static_cast<int32_t>(entitlementMode))) {
					it = m_items.erase(it);
					continue;
				}
				++it;
			}
		} else if (m_category == 9 || m_category == 6) {
			paf::vector<paf::common::SharedPtr<HostImportItemEntry> >::iterator it =
				m_items.begin();
			while (it != m_items.end()) {
				if (IsCanceled())
					return 0;

				if (m_category == 9 && !gamedataIsHostTransferMode()) {
					if (gamedataValidatePspFileName((*it)->contentId.c_str()) == 0) {
						it = m_items.erase(it);
						continue;
					}
				} else if (m_category == 6) {
					if (gamedataValidatePspFileName((*it)->contentId.c_str()) == 1) {
						it = m_items.erase(it);
						continue;
					}
				}
				++it;
			}
		}

		return 0;
	}

	static void OnObjectFound(const HostMtpEnumItem *item, void *userData)
	{
		MtpHostDataQuery *self = static_cast<MtpHostDataQuery *>(userData);
		paf::common::SharedPtr<HostImportItemEntry> entry(new HostImportItemEntry());
		entry->itemId = item->itemId;
		entry->title = item->title;
		entry->subtitle = item->subtitle;
		entry->description = item->description;
		entry->contentType = item->contentType;
		entry->parentId = item->parentId;
		if (item->modifyDate.size() != 0)
			entry->dateStr = item->modifyDate;
		else
			entry->dateStr = item->createDate;

		entry->objectHandle = item->objectHandle;
		entry->size = item->size;
		entry->flags = item->flags;
		entry->color[0] = item->color[0];
		entry->color[1] = item->color[1];
		entry->color[2] = item->color[2];
		entry->color[3] = item->color[3];

		if (item->objectHandle == 2)
			return;

		if (self->m_enumCategory == 14 || self->m_enumCategory == 12)
			entry->contentId = item->parentId;
		else
			entry->contentId = item->title;

		if (self->m_enumCategory == 17 && gamedataIsHostTransferMode())
			entry->size = item->transferSize;

		switch (self->m_enumCategory) {
		case 9:
			entry->itemType = (self->m_category != 13) ? 1 : 0;
			break;
		case 10:
			entry->itemType = 4;
			break;
		case 12:
			entry->itemType = 3;
			break;
		case 13:
			entry->itemType = 5;
			break;
		case 14:
			entry->itemType = 6;
			break;
		case 16:
			entry->itemType = 7;
			break;
		case 17:
			entry->itemType = 10;
			break;
		case 18:
			entry->itemType = 9;
			break;
		default:
			entry->itemType = 8;
			break;
		}

		self->m_items.push_back(entry);
	}

	paf::vector<paf::common::SharedPtr<HostImportItemEntry> > m_items;
	int32_t m_hostCategory;
	uint32_t m_parentHandle;
	int32_t m_category;
	int32_t m_enumCategory;
	int32_t m_errorCode;
};

typedef char MtpHostDataQuerySize[sizeof(MtpHostDataQuery) == 0x44 ? 1 : -1];

} /* namespace */

/* 0x810313F8 */
bool HostImportCellSource::IsInherit(const char *type) const
{
	if (s_mtpHostCellSourceTypeName == type)
		return true;
	return paf::ui::filelist::CellSource::IsInherit(type);
}

/* 0x81031410 */
const char *HostImportCellSource::GetTypeName() const
{
	return s_mtpHostCellSourceTypeName;
}

/* 0x8103141A */
const char *HostImportCellSource::TypeName()
{
	return s_mtpHostCellSourceTypeName;
}

/* 0x81031424 */
void HostImportCellSource::Query(bool force)
{
	(void)force;
	paf::common::SharedPtr<paf::job::JobItem> job(
		new MtpHostDataQuery(m_hostCategory, m_parentHandle, m_category));
	paf::job::JobQueue *queue =
		paf::ui::filelist::Manager::GetJobQueue(paf::ui::filelist::Manager::QUEUE_TYPE_FAST);
	m_slots.Enqueue(0, queue, job);
}

/* 0x81031534 */
HostImportCellSource::HostImportCellSource(
	paf::common::SharedPtr<HostImportVisualizerFactoryBase> factory,
	int32_t category, const paf::string &dir,
	int32_t hostCategory, uint32_t parentHandle)
	: m_factory(factory),
	  m_dir(dir),
	  m_parentHandle(parentHandle),
	  m_category(category),
	  m_dirty(false),
	  m_hostCategory(hostCategory),
	  m_callback(NULL),
	  m_callbackArg(NULL)
{
	m_slots.SetRemovedFunction(OnJobRemoved, this);
	Query(false);
}

/* 0x810315EC */
void HostImportCellSource::SetQueryCallback(QueryCallback callback, void *userData)
{
	m_callback = callback;
	m_callbackArg = userData;
}

/* 0x810315F2 / 0x8103169E */
HostImportCellSource::~HostImportCellSource()
{
	m_slots.CancelAll();
}

/* 0x810316AE */
bool HostImportCellSource::IsDirty()
{
	return m_dirty;
}

/* 0x810316B4 */
void HostImportCellSource::Update(paf::ui::filelist::CellListAccessor &accessor)
{
	m_dirty = false;
	m_items.clear();
	m_items.swap(m_pendingItems);
	uint32_t oldNum = accessor.GetNum();
	accessor.Delete(0, oldNum);
	accessor.Insert(0, m_items.size());
}

/* 0x81031702 */
int64_t HostImportCellSource::GetID(int32_t index)
{
	return index;
}

/* 0x8103170C */
paf::intrusive_ptr<paf::ui::filelist::Visualizer> HostImportCellSource::GetVisualizer(
	paf::ui::filelist::VisualizerBindParam &param)
{
	if (m_factory.get() != NULL && param.m_index >= 0 &&
	    param.m_index < (int32_t)m_items.size()) {
		return m_factory->Create(param.m_parent, *m_items[param.m_index].get(),
					 m_parentHandle, m_dir);
	}
	return paf::ui::filelist::CellSource::GetVisualizer(param);
}

/* 0x81031752 */
paf::math::v4 HostImportCellSource::GetVisualSize()
{
	if (m_factory.get() != NULL)
		return m_factory->GetVisualSize();
	return paf::ui::filelist::CellSource::GetVisualSize();
}

/* 0x8103176A */
void HostImportCellSource::OnJobRemoved(uint32_t slotIndex,
					paf::common::SharedPtr<paf::job::JobItem> job,
					void *userData)
{
	paf::common::SharedPtr<paf::job::JobItem> jobRef(job);
	HostImportCellSource *self = static_cast<HostImportCellSource *>(userData);
	if (slotIndex == 0) {
		MtpHostDataQuery *query = static_cast<MtpHostDataQuery *>(jobRef.get());
		self->m_pendingItems.swap(query->m_items);
		self->m_dirty = true;
		if (self->m_callback != NULL)
			self->m_callback(query->m_errorCode, self->m_pendingItems.size(),
					 self->m_callbackArg);
	}
}
