/*
 * fake_package_installer (vs0:app/NPXS10031/eboot.bin): local filesystem
 * browser view, cell source, visualizer factory, visualizer, and thumbnail job
 * (FSVIEW, 0x810040A4..0x81006278, 0x810788B0..0x8107A6A2).
 */
#include <scetypes.h>
#include <common/char_encoding.h>
#include <common/job_slots.h>
#include <common/shared_ptr.h>
#include <dir/dir.h>
#include <thread/thread.h>
#include <framework.h>
#include <graphics/surface/surface.h>
#include <job/job.h>
#include <libkernel/libkernel.h>
#include <kernel/iofilemgr.h>
#include <plugin.h>
#include <std/list>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <widget/w_button_base.h>
#include <widget/w_file_list.h>
#include <widget/w_image_button.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_text.h>
#include <savedata_filelist.h>
#include "npdrm_package/npdrm_package_internal.h"
#include "fpkg_common.h"
#include "promote_job.h"

#define FPKG_TEX_DIR			0xA789B3A6U
#define FPKG_TEX_PSP			0x1952558EU
#define FPKG_TEX_VITA_APP		0xD97E7499U
#define FPKG_TEX_VITA_DLC_PATCH		0x520F23D0U
#define FPKG_TEX_DEFAULT		0x8396F6FCU
#define FPKG_TEX_TRANSPARENT		0xAFDEF9D0U

#define FPKG_WID_TEMPLATE_BASIC_ITEM	0x2C4A0F78U
#define FPKG_WID_BASIC_ITEM		0x73CFE0D0U
#define FPKG_WID_BASIC_ITEM_BTN		0x7C7AC910U
#define FPKG_WID_BASIC_ITEM_LABEL	0x3E395B79U
#define FPKG_WID_PROGRESS_COUNTER	0xE42D506FU
#define FPKG_WID_TEXT_STATE		0x161ED653U
#define FPKG_WID_RESULT_TITLE		0x3014F891U
#define FPKG_WID_DETAIL_1		0x152FD145U
#define FPKG_WID_DETAIL_2		0x43032685U
#define FPKG_WID_DETAIL_3		0x45F554B5U

#define FPKG_STR_CONF_INSTALL_PKG	0x613B4BE0U
#define FPKG_STR_CONF_INSTALL_SELECTED	0x246A0EB9U
#define FPKG_STR_NO_PKG_FILE		0xA8D92FC3U

#define FPKG_EVENT_RENDER_READY		0x00100004
#define FPKG_EVENT_DECIDE		0x10000008
#define FPKG_TIMER_BATCH_NEXT		0x01000004
#define FPKG_PKG_HDR_SIZE		0x8000

static const char s_fsVisualizerTypeName[] = "my_fs_visualizer";
static const char s_fsCellSourceTypeName[] = "host_cell_source";

struct FsQueueEntry {
	int isFile;
	paf::string name;
	uint64_t size;
};

static paf::thread::Mutex s_fsMutex("ScePackageInstallerMutex", 0);
static paf::string s_fsCurrentPath;
static paf::string s_fsPrevPath;
static paf::vector<FpkgListEntry> *s_fsActiveEntries = NULL;
static paf::list<FsQueueEntry> s_fsSelectedQueue;
static uint32_t s_fsInstallOkCount = 0;
static uint32_t s_fsInstallFailCount = 0;
static uint32_t s_fsInstallTotalCount = 0;

static void ExitFsSelectMode(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data);
static void OnFsToggleAllSelect(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data);
static void OnFsSelectModeOk(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data);
static void OnFsOptionButtonDecide(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data);
static void OnFsItemDecide(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data);
static void OnFsBatchInstallDone(int result, paf::ui::Widget *page,
				 void *userData, bool canceled);
static void OnFsBatchNextTimer(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data);
static void InstallNextSelectedPkg(paf::ui::Widget *page);

static uint32_t PickPkgTextureId(uint32_t contentType)
{
	if (contentType == 6 || contentType == 7 ||
	    (contentType >= 14 && contentType <= 17))
		return FPKG_TEX_PSP;
	if (contentType == 21)
		return FPKG_TEX_VITA_APP;
	if (contentType == 22 || contentType == 23)
		return FPKG_TEX_VITA_DLC_PATCH;
	return FPKG_TEX_DEFAULT;
}

class FsVisualizer : public filelist::BasicVisualizer {
public:
	FsVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
		     const paf::string &path, const paf::string &name,
		     bool isDir);

	virtual ~FsVisualizer()
	{
		if (m_label != NULL)
			m_label->DeleteEventCallback(FPKG_EVENT_RENDER_READY, NULL, NULL);
	}

	virtual bool IsInherit(const char *type) const
	{
		if (type == s_fsVisualizerTypeName)
			return true;
		return filelist::BasicVisualizer::IsInherit(type);
	}

	virtual const char *GetTypeName() const
	{
		return s_fsVisualizerTypeName;
	}

	virtual void OnCheckChanged(bool checked)
	{
		int idx = GetListItem()->GetCellIndex();
		sceClibPrintf("[%4s/%6s: %-26s] NDX:%d ON/OFF:%d\n",
			      "FPKG", "FSVIEW", "OnCheckBoxValueChanged", idx, checked);
		FpkgFooterSetEntrySelected(idx, checked);
		FpkgFooterUpdateSelectAllLabel();
	}

	virtual void LayoutCheckBox(paf::ui::Widget *checkBox)
	{
		if (checkBox != NULL)
			checkBox->EnableFocusEvent(false);
	}

	virtual void Stop();

	paf::string m_name;
	paf::string m_path;
	bool m_isDir;
	paf::ui::Widget *m_label;
	paf::common::SharedPtr<paf::job::JobItem> m_thumbJob;
};

class FsImportThumbnailJob : public paf::job::JobItem {
public:
	FsImportThumbnailJob(FsVisualizer *vis, paf::ui::Widget *item,
			     const paf::string &path, bool isDir)
		: paf::job::JobItem("ImportThumbnailJob", NULL),
		  m_vis(vis),
		  m_path(path),
		  m_item(item),
		  m_isDir(isDir),
		  m_buf(NULL),
		  m_bufSize(0)
	{
	}

	virtual ~FsImportThumbnailJob()
	{
		if (m_buf != NULL)
			delete[] m_buf;
	}

	virtual int32_t Run()
	{
		if (m_isDir)
			return 0;
		m_buf = new uint8_t[FPKG_PKG_HDR_SIZE];
		if (m_buf == NULL) {
			sce_paf_printf_dummy();
			return -1;
		}
		m_bufSize = FPKG_PKG_HDR_SIZE;
		sce_paf_memset(m_buf, 0, m_bufSize);

		SceUID fd = sceIoOpen(m_path.c_str(), SCE_O_RDONLY, 0);
		if (fd < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) ****** sceIoOpen \"%s\" 0x%x\n",
				      "FPKG", "FSVIEW", "Run", 96, m_path.c_str(), fd);
			return -1;
		}
		int n = sceIoRead(fd, m_buf, m_bufSize);
		sceIoClose(fd);
		if (n < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceIoRead\n",
				      "FPKG", "FSVIEW", "Run", 103);
			return -1;
		}
		return 0;
	}

	virtual void Finish(int32_t result)
	{
		if (IsCanceled())
			return;

		if (m_isDir) {
			paf::ui::Widget *btn = m_item->FindChild(
				paf::IDParam(FPKG_WID_BASIC_ITEM_BTN), 0);
			if (btn != NULL) {
				paf::intrusive_ptr<paf::graph::Surface> surf =
					g_fpkgPlugin->GetTexture(paf::IDParam(FPKG_TEX_DIR));
				btn->SetTexture(surf);
			} else {
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) \n",
					      "FPKG", "FSVIEW", "Finish", 121);
			}
		} else if (result == 0) {
			SceNpDrmPkgInfo info;
			sce_paf_memset(&info, 0, sizeof(info));
			int ret = sceNpDrmInstallGetPkgInfo(&info, m_buf, m_bufSize);
			if (ret >= 0) {
				paf::ui::Widget *btn = m_item->FindChild(
					paf::IDParam(FPKG_WID_BASIC_ITEM_BTN), 0);
				if (btn != NULL) {
					switch (info.contentType) {
					case 6:
					case 7:
					case 14:
					case 15:
					case 16:
					case 17: {
						paf::intrusive_ptr<paf::graph::Surface> surf =
							g_fpkgPlugin->GetTexture(paf::IDParam(FPKG_TEX_PSP));
						btn->SetTexture(surf);
						break;
					}
					case 21: {
						paf::intrusive_ptr<paf::graph::Surface> surf =
							g_fpkgPlugin->GetTexture(paf::IDParam(FPKG_TEX_VITA_APP));
						btn->SetTexture(surf);
						break;
					}
					case 22:
					case 23: {
						paf::intrusive_ptr<paf::graph::Surface> surf =
							g_fpkgPlugin->GetTexture(paf::IDParam(FPKG_TEX_VITA_DLC_PATCH));
						btn->SetTexture(surf);
						break;
					}
					case 24:
					case 31: {
						paf::intrusive_ptr<paf::graph::Surface> surf =
							g_fpkgPlugin->GetTexture(paf::IDParam(FPKG_TEX_DEFAULT));
						btn->SetTexture(surf);
						break;
					}
					default: {
						paf::intrusive_ptr<paf::graph::Surface> surf =
							g_fpkgPlugin->GetTexture(paf::IDParam(FPKG_TEX_DEFAULT));
						btn->SetTexture(surf);
						break;
					}
					}
				}
			} else {
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceNpDrmGetPackageInfo failed: 0x%x\n",
					      "FPKG", "FSVIEW", "Finish", 131, ret);
			}
		}
	}

private:
	FsVisualizer *m_vis;
	paf::string m_path;
	bool m_isDir;
	uint8_t *m_buf;
	uint32_t m_bufSize;
	paf::ui::Widget *m_item;
};

static void OnFsRenderStateReady(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data)
{
	(void)type;
	(void)ev;

	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
	FsVisualizer *vis = static_cast<FsVisualizer *>(data);
	paf::ui::Widget *item = NULL;
	if (w != NULL) {
		item = w;
		FpkgAdjustLabelFontSize(item);
	} else {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) invalid widget.\n",
			      "FPKG", "FSVIEW", "OnRenderStateReady", 297);
	}

	if (FpkgFooterIsSelectMode() && vis != NULL) {
		paf::ui::ListItem *li = static_cast<paf::ui::ListItem *>(vis->GetListItem());
		int idx = (li != NULL) ? li->GetCellIndex() : -1;
		if (vis->m_isDir) {
			if (item != NULL)
				item->SetMetaAlpha(0.5f, NULL, 0x10003, 0.0f, NULL);
		} else {
			bool sel = FpkgFooterIsEntrySelected(idx);
			filelist::CheckBoxStateParam cbParam;
			cbParam.templateId = paf::IDParam("");
			vis->SetCheckBoxState(sel ? 1 : 0, cbParam);
		}
	}
}

inline FsVisualizer::FsVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
				  const paf::string &path, const paf::string &name,
				  bool isDir)
	: filelist::BasicVisualizer(parent, plugin, paf::IDParam(""),
				    paf::IDParam("")),
	  m_name(name),
	  m_path(path + "/" + name),
	  m_isDir(isDir),
	  m_label(NULL)
{
	CreateOrPopCacheItem(static_cast<SceUInt32>(reinterpret_cast<uintptr_t>("my_fs_visualizer")),
			     parent, paf::IDParam(FPKG_WID_TEMPLATE_BASIC_ITEM),
			     paf::IDParam(FPKG_WID_BASIC_ITEM));
	if (m_listItem != NULL)
		FpkgListItemSetup(m_listItem);

	paf::intrusive_ptr<paf::graph::Surface> defSurf =
		plugin->GetTexture(paf::IDParam(FPKG_TEX_DEFAULT));

	if (!FpkgFooterIsSelectMode()) {
		filelist::CheckBoxStateParam cbParam;
		cbParam.templateId = paf::IDParam("");
		SetCheckBoxState(-1, cbParam);
	}

	char labelBuf[128];
	if (m_isDir)
		sce_paf_snprintf(labelBuf, sizeof(labelBuf), "<%s>", m_name.c_str());
	else
		sce_paf_snprintf(labelBuf, sizeof(labelBuf), "%s", m_name.c_str());

	paf::ui::Widget *btn = (m_listItem != NULL)
		? m_listItem->FindChild(paf::IDParam(FPKG_WID_BASIC_ITEM_BTN), 0)
		: NULL;
	if (btn != NULL) {
		SetIconTexture(btn, defSurf, -1);
		if (btn->IsInherit(paf::ui::ButtonBase::TypeName())) {
			paf::ui::ButtonBase *bb = static_cast<paf::ui::ButtonBase *>(btn);
			if (FpkgFooterIsSelectMode() && m_isDir)
				bb->Disable(false);
			else
				bb->Enable(false);
		}
		btn->AddEventCallback(FPKG_EVENT_DECIDE, OnFsItemDecide, NULL);
	}

	m_label = (btn != NULL)
		? btn->FindChild(paf::IDParam(FPKG_WID_BASIC_ITEM_LABEL), 0)
		: NULL;
	if (m_label != NULL) {
		paf::string ls(labelBuf);
		paf::wstring wls;
		paf::common::Utf8ToUtf16(ls, &wls, 0);
		m_label->SetString(wls);
		m_label->AddEventListener(
			FPKG_EVENT_RENDER_READY,
			new paf::ui::EventCBListener(OnFsRenderStateReady, this),
			true);
	}

	m_thumbJob = paf::common::SharedPtr<paf::job::JobItem>(
		new FsImportThumbnailJob(this, m_listItem, m_path, m_isDir));
	paf::job::JobQueue *q =
		paf::ui::filelist::Manager::GetJobQueue(
			paf::ui::filelist::Manager::QUEUE_TYPE_FAST);
	if (q != NULL)
		q->Enqueue(m_thumbJob);
}

static void UpdateTitleBarUtf8(const paf::string &path)
{
	if (g_fpkgTitleBar == NULL)
		return;
	paf::wstring wpath;
	paf::common::Utf8ToUtf16(path, &wpath, 0);
	g_fpkgTitleBar->SetString(wpath);
}

class FsVisualizerFactoryBase {
public:
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> Create(
		paf::ui::Widget *parent, int64_t id, int32_t index) = 0;
	virtual paf::math::v4 GetCellSize(void) = 0;
	virtual void SetEntries(paf::vector<paf::common::SharedPtr<paf::DirEnt> > entries) = 0;
	virtual ~FsVisualizerFactoryBase() {}
};

class FsVisualizerFactory : public FsVisualizerFactoryBase {
public:
	FsVisualizerFactory(const paf::string &curPath, const paf::string &prevPath)
		: m_curPath(curPath),
		  m_prevPath(prevPath),
		  m_entries(),
		  m_prevEntries(s_fsActiveEntries)
	{
		s_fsCurrentPath = curPath;
		s_fsPrevPath = prevPath;
		UpdateTitleBarUtf8(curPath);
	}

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> Create(
		paf::ui::Widget *parent, int64_t id, int32_t index)
	{
		(void)id;
		if (index < 0 || static_cast<size_t>(index) >= m_entries.size())
			return paf::intrusive_ptr<paf::ui::filelist::Visualizer>();

		const FpkgListEntry &e = m_entries[index];
		FsVisualizer *vis = new FsVisualizer(
			parent, g_fpkgPlugin, m_curPath, e.name, e.isDir);
		return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(vis);
	}

	virtual paf::math::v4 GetCellSize(void)
	{
		return paf::math::v4(64.0f, 64.0f, 64.0f, 64.0f);
	}

	virtual void SetEntries(paf::vector<paf::common::SharedPtr<paf::DirEnt> > entries)
	{
		int count = static_cast<int>(entries.size());
		for (int i = 0; i < count; ++i) {
			FpkgListEntry entry;
			entry.isDir = entries[i]->type == paf::DirEnt::Type_Dir;
			entry.selected = 0;
			entry.name = entries[i]->name;
			entry.objectHandle = 0;
			entry.size = 0;
			entry.itemType = 0;
			m_entries.push_back(entry);
		}
		if (m_prevEntries == NULL)
			m_prevEntries = s_fsActiveEntries;
		s_fsActiveEntries = &m_entries;
	}

	virtual ~FsVisualizerFactory()
	{
		s_fsCurrentPath = m_prevPath;
		s_fsActiveEntries = m_prevEntries;
		UpdateTitleBarUtf8(m_prevPath);
	}

	paf::string m_curPath;
	paf::string m_prevPath;
	paf::vector<FpkgListEntry> m_entries;
	paf::vector<FpkgListEntry> *m_prevEntries;
};

class HostDataQuery : public paf::common::SlotJobItem {
public:
	HostDataQuery(const paf::string &path)
		: paf::common::SlotJobItem("HostDataQuery", NULL),
		  m_entries(),
		  m_path(path)
	{
	}

	virtual ~HostDataQuery()
	{
	}

	virtual int32_t Run()
	{
		static const char *const s_filters[2] = { "....", "PKG" };

		for (int pass = 0; pass < 2; pass++) {
			paf::Dir dir;
			paf::string filter(s_filters[pass]);
			if (dir.Open(m_path.c_str()) == 0) {
				for (;;) {
					paf::common::SharedPtr<paf::DirEnt> entry(new paf::DirEnt);
					if (dir.Read(entry.get()) != 0)
						break;
					if (entry->name == "." || entry->name == "..")
						continue;
					if (filter.size() != 0) {
						if (sce_paf_strncmp(filter.c_str(), "....", filter.size()) == 0) {
							if (entry->type != paf::DirEnt::Type_Dir)
								continue;
						} else {
							if (entry->type == paf::DirEnt::Type_Dir)
								continue;
							if (entry->name.size() < filter.size())
								continue;
							const char *dot = sce_paf_strrchr(entry->name.c_str(), '.');
							if (dot == NULL)
								continue;
							if (sce_paf_strcasecmp(dot + 1, filter.c_str()) != 0)
								continue;
						}
					}
					m_entries.push_back(entry);
				}
			}
		}
		return 0;
	}

	paf::vector<paf::common::SharedPtr<paf::DirEnt> > m_entries;
	paf::string m_path;
};

class FsCellSource : public paf::ui::filelist::CellSource {
public:
	FsCellSource(const paf::common::SharedPtr<FsVisualizerFactory> &factory,
		     const paf::string &path);

	virtual ~FsCellSource();

	virtual bool IsInherit(const char *type) const
	{
		if (type == s_fsCellSourceTypeName)
			return true;
		return paf::ui::filelist::CellSource::IsInherit(type);
	}

	virtual const char *GetTypeName() const
	{
		return s_fsCellSourceTypeName;
	}

	virtual bool IsDirty()
	{
		return m_dirty;
	}

	virtual void Update(paf::ui::filelist::CellListAccessor &accessor)
	{
		m_dirty = false;
		m_entries.clear();
		m_entries.swap(m_pendingEntries);
		uint32_t oldNum = accessor.GetNum();
		accessor.Delete(0, oldNum);
		accessor.Insert(0, static_cast<uint32_t>(m_entries.size()));
	}

	virtual int64_t GetID(int32_t index)
	{
		return index;
	}

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> GetVisualizer(
		paf::ui::filelist::VisualizerBindParam &param)
	{
		if (m_factory && param.m_index >= 0 &&
		    static_cast<size_t>(param.m_index) < m_entries.size()) {
			return m_factory->Create(param.m_parent, param.m_id, param.m_index);
		}
		return paf::ui::filelist::CellSource::GetVisualizer(param);
	}

	virtual paf::math::v4 GetVisualSize()
	{
		if (m_factory)
			return m_factory->GetCellSize();
		return paf::ui::filelist::CellSource::GetVisualSize();
	}

private:
	void StartQuery();

	static void OnQueryRemoved(uint32_t index,
				   paf::common::SharedPtr<paf::job::JobItem> item,
				   void *userdata)
	{
		paf::common::SharedPtr<HostDataQuery> query =
			paf::common::static_pointer_cast<HostDataQuery>(item);
		if (index == 0) {
			FsCellSource *self = static_cast<FsCellSource *>(userdata);
			self->m_pendingEntries.swap(query->m_entries);
			self->m_dirty = true;
			self->m_factory->SetEntries(self->m_pendingEntries);
		}
	}

	paf::common::SharedPtr<FsVisualizerFactory> m_factory;
	paf::string m_path;
	paf::string m_title;
	bool m_dirty;
	paf::vector<paf::common::SharedPtr<paf::DirEnt> > m_entries;
	paf::vector<paf::common::SharedPtr<paf::DirEnt> > m_pendingEntries;
	paf::common::JobSlots m_jobSlots;
};

FsCellSource::FsCellSource(const paf::common::SharedPtr<FsVisualizerFactory> &factory,
			   const paf::string &path)
	: m_factory(factory),
	  m_path(path),
	  m_title(),
	  m_dirty(false),
	  m_entries(),
	  m_pendingEntries(),
	  m_jobSlots()
{
	m_jobSlots.SetRemovedFunction(OnQueryRemoved, this);
	StartQuery();
}

void FsCellSource::StartQuery()
{
	paf::common::SharedPtr<paf::job::JobItem> job(new HostDataQuery(m_path));
	paf::job::JobQueue *q =
		paf::ui::filelist::Manager::GetJobQueue(
			paf::ui::filelist::Manager::QUEUE_TYPE_FAST);
	m_jobSlots.Enqueue(0, q, job);
}

FsCellSource::~FsCellSource()
{
	m_jobSlots.CancelAll();
}

static void ClearSelectedQueue(void)
{
	FpkgFooterClearAllSelected();
	s_fsSelectedQueue.clear();
}

static inline void SetDirButtonAlpha(paf::ui::Widget *btn, bool enabled)
{
	if (btn == NULL)
		return;
	if (enabled)
		static_cast<paf::ui::ButtonBase *>(btn)->Enable(false);
	else
		static_cast<paf::ui::ButtonBase *>(btn)->Disable(false);

	paf::ui::Widget *label = btn->FindChild(
		paf::IDParam(FPKG_WID_BASIC_ITEM_LABEL), 0);
	if (label != NULL)
		label->SetMetaAlpha(enabled ? 1.0f : 0.4f, NULL, 0x10003, 0.0f, NULL);
}

static void ExitFsSelectMode(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data)
{
	(void)type;
	(void)self;
	(void)ev;
	(void)data;

	FpkgFooterExitSelectMode();
	paf::ui::Widget *top = FpkgViewStackTop(g_fpkgViewStack);
	if (top == NULL)
		return;
	paf::ui::ListView *lv = static_cast<paf::ui::ListView *>(top);
	int32_t count = lv->GetGeneratedNum();
	for (int32_t i = 0; i < count; i++) {
		paf::ui::listview::ListPos pos = lv->GetGeneratedPos(i);
		paf::ui::ListItem *item = lv->GetListItem(pos.m_segment, pos.m_cell);
		if (item == NULL)
			continue;
		paf::intrusive_ptr<paf::ui::filelist::Visualizer> visPtr =
			paf::ui::filelist::GetVisualizer(item);
		FsVisualizer *vis = static_cast<FsVisualizer *>(visPtr.get());
		if (vis == NULL)
			continue;
		if (vis->m_isDir) {
			paf::ui::Widget *btn = item->FindChild(
				paf::IDParam(FPKG_WID_BASIC_ITEM_BTN), 0);
			SetDirButtonAlpha(btn, true);
		} else {
			filelist::CheckBoxStateParam cbParam;
			cbParam.templateId = paf::IDParam("");
			vis->SetCheckBoxState(-1, cbParam);
		}
	}
}

static void OnFsToggleAllSelect(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data)
{
	(void)type;
	(void)self;
	(void)ev;
	(void)data;

	bool selectAll = FpkgFooterIsAllSelected();
	FpkgFooterSetAllSelected(selectAll);
	paf::ui::Widget *top = FpkgViewStackTop(g_fpkgViewStack);
	if (top == NULL)
		return;
	paf::ui::ListView *lv = static_cast<paf::ui::ListView *>(top);
	int32_t count = lv->GetGeneratedNum();
	for (int32_t i = 0; i < count; i++) {
		paf::ui::listview::ListPos pos = lv->GetGeneratedPos(i);
		paf::ui::ListItem *item = lv->GetListItem(pos.m_segment, pos.m_cell);
		if (item == NULL)
			continue;
		paf::intrusive_ptr<paf::ui::filelist::Visualizer> visPtr =
			paf::ui::filelist::GetVisualizer(item);
		FsVisualizer *vis = static_cast<FsVisualizer *>(visPtr.get());
		if (vis != NULL && !vis->m_isDir) {
			filelist::CheckBoxStateParam cbParam;
			cbParam.templateId = paf::IDParam("");
			vis->SetCheckBoxState(selectAll ? 1 : 0, cbParam);
		}
	}
}

static void OnFsBatchNextTimer(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data)
{
	(void)type;
	(void)self;
	(void)ev;
	InstallNextSelectedPkg(static_cast<paf::ui::Widget *>(data));
}

struct FsBatchDoneWidget {
	uint32_t widgetId;
	bool show;
};

static const FsBatchDoneWidget s_fsBatchDoneWidgets[4] = {
	{ FPKG_WID_PROGRESS_COUNTER, false },
	{ FPKG_WID_TEXT_STATE, false },
	{ FPKG_WID_RESULT_TITLE, true },
	{ FPKG_WID_DETAIL_2, true }
};

static void OnFsBatchInstallDone(int result, paf::ui::Widget *page,
				 void *userData, bool canceled)
{
	(void)userData;
	if (result == 0)
		s_fsInstallOkCount++;
	else if (result != -2)
		s_fsInstallFailCount++;

	if (canceled)
		ClearSelectedQueue();

	if (page != NULL) {
		page->SetTimerListener(
			FPKG_TIMER_BATCH_NEXT,
			1000.0f,
			new paf::ui::EventCBListener(OnFsBatchNextTimer, page));
	}
}

static void InstallNextSelectedPkg(paf::ui::Widget *page)
{
	if (s_fsSelectedQueue.size() == 0) {
		if (page != NULL) {
			FpkgFooterEnableButton(1);
			FpkgFooterDisableButton(2);
			for (size_t i = 0; i < 4; i++) {
				paf::ui::Widget *w = page->FindChild(
					paf::IDParam(s_fsBatchDoneWidgets[i].widgetId), 0);
				if (w != NULL) {
					if (s_fsBatchDoneWidgets[i].show)
						w->Show(350.0f, 0.0f);
					else
						w->Hide(350.0f, 0.0f);
				}
			}
			paf::ui::Widget *okW = page->FindChild(
				paf::IDParam(FPKG_WID_DETAIL_1), 0);
			if (okW != NULL) {
				wchar_t buf[32];
				sce_paf_memset(buf, 0, sizeof(buf));
				sce_paf_swprintf(buf, 31, L"%d", s_fsInstallOkCount);
				paf::wstring wbuf(buf);
				okW->SetString(wbuf);
				okW->Show(350.0f, 0.0f);
			}
			paf::ui::Widget *failW = page->FindChild(
				paf::IDParam(FPKG_WID_DETAIL_3), 0);
			if (failW != NULL) {
				wchar_t buf[32];
				sce_paf_memset(buf, 0, sizeof(buf));
				sce_paf_swprintf(buf, 31, L"%d", s_fsInstallFailCount);
				paf::wstring wbuf(buf);
				failW->SetString(wbuf);
				failW->Show(350.0f, 0.0f);
			}
		}
		ClearSelectedQueue();
		FpkgFooterSetFocusLink();
		return;
	}

	uint32_t doneIndex = s_fsInstallTotalCount - static_cast<uint32_t>(s_fsSelectedQueue.size()) + 1;
	if (page != NULL) {
		paf::ui::Widget *counter = page->FindChild(
			paf::IDParam(FPKG_WID_PROGRESS_COUNTER), 0);
		if (counter != NULL) {
			wchar_t buf[64];
			sce_paf_swprintf(buf, 63, L"(%d/%d)", doneIndex, s_fsInstallTotalCount);
			paf::wstring wbuf(buf);
			counter->SetString(wbuf);
			if (doneIndex == 1)
				counter->Show(350.0f, 0.0f);
		}
	}

	FsQueueEntry frontEntry = s_fsSelectedQueue.front();
	s_fsSelectedQueue.pop_front();
	paf::string name = frontEntry.name;
	paf::string fullPath = s_fsCurrentPath;
	fullPath.append("/", 1);
	fullPath.append(name.c_str(), name.size());

	paf::common::SharedPtr<paf::job::JobItem> job(
		static_cast<paf::job::JobItem *>(
			new PromotePkg(name, fullPath, true, OnFsBatchInstallDone, NULL)));
	paf::job::JobQueue *q = paf::ui::filelist::Manager::GetJobQueue(
		paf::ui::filelist::Manager::QUEUE_TYPE_FAST);
	if (q != NULL)
		q->Enqueue(job);
}

static void OnFsSelectModeOk(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data)
{
	(void)type;
	(void)self;
	(void)ev;

	const wchar_t *fmt = g_fpkgPlugin->GetString(
		paf::IDParam(FPKG_STR_CONF_INSTALL_SELECTED));
	paf::wstring msg(fmt != NULL ? fmt : L"");

	paf::ui::Widget *top = FpkgViewStackTop(g_fpkgViewStack);
	if (top != NULL && top->IsInherit(paf::ui::FileList::TypeName()))
		ScePafWidget_A96A0B4A(top, 1);

	if (FpkgShowYesNoDialog(msg) != 2)
		return;

	ExitFsSelectMode(0, NULL, NULL, NULL);
	s_fsInstallOkCount = 0;
	s_fsInstallFailCount = 0;
	ClearSelectedQueue();

	if (s_fsActiveEntries != NULL) {
		for (size_t i = 0; i < s_fsActiveEntries->size(); i++) {
			const FpkgListEntry &src = (*s_fsActiveEntries)[i];
			if (!src.isDir && src.selected != 0) {
				FsQueueEntry qe;
				qe.isFile = 1;
				qe.name = src.name;
				qe.size = static_cast<uint64_t>(src.size);
				s_fsSelectedQueue.push_back(qe);
			}
		}
	}
	s_fsInstallTotalCount = static_cast<uint32_t>(s_fsSelectedQueue.size());
	if (s_fsInstallTotalCount == 0) {
		const wchar_t *noPkg = g_fpkgPlugin->GetString(
			paf::IDParam(FPKG_STR_NO_PKG_FILE));
		paf::wstring wno(noPkg != NULL ? noPkg : L"");
		FpkgShowOkDialog(wno);
		return;
	}

	FpkgProgressReset();
	FpkgFooterDisableButton(1);
	FpkgFooterDisableButton(2);
	InstallNextSelectedPkg(static_cast<paf::ui::Widget *>(data));
}

static void OnFsOptionButtonDecide(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data)
{
	(void)type;
	(void)self;
	(void)ev;

	FpkgFooterSetupSelectMode(s_fsActiveEntries, OnFsSelectModeOk, ExitFsSelectMode,
				  OnFsToggleAllSelect, data);
	FpkgFooterSetFocusLink();
	FpkgFooterUpdateSelectAllLabel();

	paf::ui::Widget *top = FpkgViewStackTop(g_fpkgViewStack);
	if (top == NULL)
		return;
	paf::ui::ListView *lv = static_cast<paf::ui::ListView *>(top);
	int32_t count = lv->GetGeneratedNum();
	for (int32_t i = 0; i < count; i++) {
		paf::ui::listview::ListPos pos = lv->GetGeneratedPos(i);
		paf::ui::ListItem *item = lv->GetListItem(pos.m_segment, pos.m_cell);
		if (item == NULL)
			continue;
		paf::intrusive_ptr<paf::ui::filelist::Visualizer> visPtr =
			paf::ui::filelist::GetVisualizer(item);
		FsVisualizer *vis = static_cast<FsVisualizer *>(visPtr.get());
		if (vis == NULL)
			continue;
		if (vis->m_isDir) {
			paf::ui::Widget *btn = item->FindChild(
				paf::IDParam(FPKG_WID_BASIC_ITEM_BTN), 0);
			SetDirButtonAlpha(btn, false);
		} else {
			int idx = item->GetCellIndex();
			bool sel = FpkgFooterIsEntrySelected(idx);
			filelist::CheckBoxStateParam cbParam;
			cbParam.templateId = paf::IDParam("");
			vis->SetCheckBoxState(sel ? 1 : 0, cbParam);
		}
	}
	(void)data;
}

static void OnFsItemDecide(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data)
{
	(void)type;
	(void)ev;
	(void)data;

	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
	paf::ui::ListItem *item = paf::ui::ListItem::GetListItem(w);
	if (item == NULL)
		return;

	paf::intrusive_ptr<paf::ui::filelist::Visualizer> visPtr =
		paf::ui::filelist::GetVisualizer(item);
	FsVisualizer *vis = static_cast<FsVisualizer *>(visPtr.get());
	if (vis == NULL)
		return;

	if (FpkgFooterIsSelectMode()) {
		int idx = item->GetCellIndex();
		bool sel = FpkgFooterIsEntrySelected(idx);
		FpkgPlayCommonSE(!sel);
		filelist::CheckBoxStateParam cbParam;
		cbParam.templateId = paf::IDParam("");
		vis->SetCheckBoxState(sel ? 0 : 1, cbParam);
		FpkgFooterSetEntrySelected(idx, !sel);
		return;
	}

	FpkgPlayCommonSE(true);
	if (vis->m_isDir) {
		FpkgOpenFsSubdirView(&vis->m_path);
		return;
	}

	const char *ext = sce_paf_strrchr(vis->m_name.c_str(), '.');
	if (ext != NULL && sce_paf_strcasecmp(ext, ".pkg") == 0) {
		const wchar_t *fmt = g_fpkgPlugin->GetString(
			paf::IDParam(FPKG_STR_CONF_INSTALL_PKG));
		paf::wstring msg(fmt != NULL ? fmt : L"");
		paf::wstring wname;
		paf::common::Utf8ToUtf16(vis->m_name, &wname, 0);
		msg.append(L"\n\n", 2);
		msg.append(wname.c_str(), wname.size());

		if (FpkgShowYesNoDialog(msg) == 2) {
			FpkgProgressReset();
			FpkgFooterDisableButton(1);
			FpkgFooterDisableButton(2);
			FpkgFooterSetFocusLink();

			paf::common::SharedPtr<paf::job::JobItem> job(
				static_cast<paf::job::JobItem *>(
					new PromotePkg(vis->m_name, vis->m_path, true, NULL, NULL)));
			paf::job::JobQueue *q =
				paf::ui::filelist::Manager::GetJobQueue(
					paf::ui::filelist::Manager::QUEUE_TYPE_FAST);
			if (q != NULL)
				q->Enqueue(job);
		}
	}
}

void FsVisualizer::Stop()
{
	if (m_thumbJob)
		m_thumbJob->Cancel();
	paf::intrusive_ptr<paf::graph::Surface> transparent =
		paf::Framework::Instance()->GetCommonTexture(paf::IDParam(FPKG_TEX_TRANSPARENT));
	SetImageSurface(paf::IDParam(FPKG_WID_BASIC_ITEM_BTN), transparent, 3);
	PushCacheItem(static_cast<SceUInt32>(reinterpret_cast<uintptr_t>("my_fs_visualizer")));
	filelist::BasicVisualizer::Stop();
}

void FpkgListItemSetup(paf::ui::Widget *item)
{
	if (item == NULL)
		return;

	paf::ui::ImageButton *btn = NULL;
	if (item->FindChild(paf::IDParam(FPKG_WID_BASIC_ITEM_BTN), 0) != NULL &&
	    item->FindChild(paf::IDParam(FPKG_WID_BASIC_ITEM_BTN), 0)->IsInherit(
		    paf::ui::ImageButton::TypeName())) {
		btn = static_cast<paf::ui::ImageButton *>(
			item->FindChild(paf::IDParam(FPKG_WID_BASIC_ITEM_BTN), 0));
	}
	if (btn == NULL)
		return;

	btn->EnableLongPressTextAutoScroll(500);
	static_cast<paf::ui::ListItem *>(item)->SetTextAutoScrollTarget(
		paf::IDParam(FPKG_WID_BASIC_ITEM_BTN));
	btn->m_text_auto_scroll_locked = true;
}

void FpkgAdjustLabelFontSize(paf::ui::Widget *label)
{
	if (label == NULL || !label->IsInherit(paf::ui::Text::TypeName()))
		return;
	paf::ui::Text *text = static_cast<paf::ui::Text *>(label);
	uint32_t lineCount = 0;
	text->GetLineCount(lineCount);
	if (lineCount > 1) {
		float fontSize = 0.0f;
		text->GetStyleAttribute(static_cast<paf::graph::TextStyleAttribute>(1),
					0, fontSize);
		if (fontSize > 20.0f) {
			scePafWidgetSetFontSize(
				label, 20.0f,
				static_cast<paf::graph::TextStyleAttribute>(1), 0, 0);
		}
	}
	label->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
}

static inline void OpenFsViewInternal(const paf::string &targetPath, const paf::string &prevPath)
{
	FpkgViewStack *viewStack = g_fpkgViewStack;
	if (viewStack == NULL)
		return;

	filelist::BasicSegmentSource *segSource = new filelist::BasicSegmentSource();
	paf::common::SharedPtr<FsVisualizerFactory> factory(
		new FsVisualizerFactory(targetPath, prevPath));
	paf::intrusive_ptr<paf::ui::filelist::CellSource> cellSource(
		new FsCellSource(factory, targetPath));

	paf::ui::filelist::SegmentListAccessor::OptionParam segOpt(
		paf::ui::ListView::LAYOUT_TYPE_LIST, NULL, false, false);
	segSource->InsertSegment(0, cellSource, segOpt);

	paf::string listId = FpkgViewStackMakeListId(viewStack);
	paf::ui::Widget *listWidget = viewStack->plugin->CreateWidget(
		viewStack->rootBg, "file_list", paf::IDParam(listId), paf::IDParam(""));
	paf::ui::FileList *fileList = static_cast<paf::ui::FileList *>(listWidget);
	fileList->SetPos(paf::math::v4(-32.0f, -32.0f, 0.0f, 0.0f), NULL, 0x10000, 0.0f);
	fileList->SetVerticalBarMargin(paf::math::v4(6.0f, 84.0f, 9.0f, 9.0f));
	fileList->SetSize(paf::math::v4(960.0f, 480.0f, 0.0f, 0.0f), NULL, 0x10004, 0.0f);
	fileList->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10001, 0.0f);
	fileList->SetSegmentSource(segSource);

	if (g_fpkgOptionButton != NULL) {
		g_fpkgOptionButton->DeleteEventCallback(FPKG_EVENT_DECIDE, NULL, NULL);
		g_fpkgOptionButton->AddEventListener(
			FPKG_EVENT_DECIDE,
			new paf::ui::EventCBListener(OnFsOptionButtonDecide, NULL),
			false);
	}
	FpkgViewStackPush(viewStack, fileList);
}

void FpkgOpenFsRootView(const char *rootPath)
{
	paf::string path = (rootPath != NULL) ? rootPath : "ux0:";
	OpenFsViewInternal(path, path);
}

void FpkgOpenFsSubdirView(const paf::string *path)
{
	if (path == NULL)
		return;
	paf::string prev = s_fsCurrentPath;
	OpenFsViewInternal(*path, prev);
}
