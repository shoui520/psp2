/*
 * fake_package_installer (vs0:app/NPXS10031/eboot.bin): MTP host browser view,
 * root selector, cell source, visualizer factory, visualizer, and thumbnail job
 * (FPKG/MTPOBJ & FPKG/ROOTVW, 0x8100B248..0x8100E0CE, 0x8107A6B0..0x8107DFE4).
 */
#include <scetypes.h>
#include <common/char_encoding.h>
#include <common/job_slots.h>
#include <common/shared_ptr.h>
#include <file/localfile.h>
#include <framework.h>
#include <graphics/surface/surface.h>
#include <job/job.h>
#include <libkernel/libkernel.h>
#include <plugin.h>
#include <std/list>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <timer/timer.h>
#include <widget/w_button_base.h>
#include <widget/w_file_list.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <savedata_filelist.h>
#include "npdrm_package/npdrm_package_internal.h"
#include "fpkg_common.h"
#include "promote_job.h"
#include "root_view.h"

#define FPKG_TEX_DIR			0xA789B3A6U
#define FPKG_TEX_PSP			0x1952558EU
#define FPKG_TEX_VITA_APP		0xD97E7499U
#define FPKG_TEX_VITA_DLC_PATCH		0x520F23D0U
#define FPKG_TEX_DEFAULT		0x8396F6FCU
#define FPKG_TEX_TRANSPARENT		0xAFDEF9D0U

#define FPKG_WID_TEMPLATE_ROOT_ITEM	0x8026FECCU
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
#define RCO_STR_PC_DISCONNECTED		0x4CC21C81U
#define RCO_STR_CONNECT_PC_CMA_GUIDE	0xCE9909AEU
#define RCO_WID_GUIDE_INSTALL		0x9AB1DC25U
#define RCO_WID_BUTTON_GUIDE_OK		0xB0BB456BU

#define FPKG_EVENT_RENDER_READY		0x00100004
#define FPKG_EVENT_DECIDE		0x10000008
#define FPKG_TIMER_BATCH_NEXT		0x01000004
#define FPKG_TIMER_MTP_POLL_ID		0x01000005
#define FPKG_PKG_HDR_SIZE		0x8000

static const char s_mtpVisualizerTypeName[] = "my_fs_visualizer";
static const char s_mtpCellSourceTypeName[] = "mtp_host_cell_source";

static const char *s_rootLabels[2] = {
	"Content Manager Assistant",
	"host0:/package"
};

static paf::string s_mtpCurPath;
static paf::string s_mtpPrevPath("Install Game Package");
static int s_mtpCurDevType = 0;
static int s_mtpPrevDevType = 0;
static paf::vector<FpkgListEntry> *s_mtpActiveEntries = NULL;
static paf::list<FpkgMtpQueueEntry> s_mtpSelectedQueue;
static uint32_t s_mtpInstallOkCount = 0;
static uint32_t s_mtpInstallFailCount = 0;
static uint32_t s_mtpInstallTotalCount = 0;
static uint32_t s_activeMtpOhfi = 0;
static uint64_t s_activeMtpSize = 0;
static int s_activeMtpItemType = 0;
static int s_activeMtpDevType = 0;
static bool s_mtpConnected = false;

static void ExitMtpSelectMode(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data);
static void OnMtpToggleAllSelect(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data);
static void OnMtpSelectModeOk(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data);
static void OnMtpOptionButtonDecide(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data);
static void OnMtpItemDecide(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data);
static void OnMtpRenderStateReady(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data);

static void UpdateMtpTitleBarUtf8(const paf::string &path)
{
	if (g_fpkgTitleBar == NULL)
		return;
	paf::wstring wpath;
	paf::common::Utf8ToUtf16(path, &wpath, 0);
	g_fpkgTitleBar->SetString(wpath);
}

static uint32_t PickMtpPkgTextureId(uint32_t contentType)
{
	switch (contentType) {
	case 6:
	case 7:
	case 14:
	case 15:
	case 16:
	case 17:
		return FPKG_TEX_PSP;
	case 21:
		return FPKG_TEX_VITA_APP;
	case 22:
	case 23:
		return FPKG_TEX_VITA_DLC_PATCH;
	case 24:
	case 31:
	default:
		return FPKG_TEX_DEFAULT;
	}
}

static int MtpJobReadCallback(void *buf, uint32_t offsetLo, uint32_t offsetHi,
			      uint32_t size, uint64_t *outTotalSize)
{
	if (outTotalSize != NULL)
		*outTotalSize = s_activeMtpSize;
	uint64_t offset = (static_cast<uint64_t>(offsetHi) << 32) | offsetLo;
	uint8_t *dst = static_cast<uint8_t *>(buf);
	uint32_t remaining = size;
	int ret = 0;
	while (remaining != 0) {
		uint32_t chunk = (remaining > 0x10000U) ? 0x10000U : remaining;
		ret = FpkgMtpReadObjectPart(s_activeMtpOhfi, offset, chunk, dst);
		if (ret < 0)
			break;
		remaining -= chunk;
		offset += chunk;
		dst += chunk;
	}
	return ret;
}

static inline void SetMtpDirButtonAlpha(paf::ui::Widget *btn, bool enabled)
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
		label->SetMetaAlpha(enabled ? 1.0f : 0.5f, NULL, 0x10003, 0.0f, NULL);
}

class MtpVisualizer : public filelist::BasicVisualizer {
public:
	MtpVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
		      const FpkgListEntry &entry, const paf::string &parentPath,
		      int devType);
	virtual ~MtpVisualizer()
	{
		if (m_label != NULL)
			m_label->DeleteEventCallback(FPKG_EVENT_RENDER_READY, NULL, NULL);
	}

	virtual bool IsInherit(const char *type) const
	{
		if (type == s_mtpVisualizerTypeName)
			return true;
		return filelist::BasicVisualizer::IsInherit(type);
	}

	virtual const char *GetTypeName() const
	{
		return s_mtpVisualizerTypeName;
	}

	virtual void OnCheckChanged(bool checked)
	{
		int idx = GetListItem()->GetCellIndex();
		sceClibPrintf("[%4s/%6s: %-26s] NDX:%d ON/OFF:%d\n",
			      "FPKG", "MTPOBJ", "OnCheckBoxValueChanged", idx, checked);
		FpkgFooterSetEntrySelected(idx, checked);
		FpkgFooterUpdateSelectAllLabel();
	}

	virtual void LayoutCheckBox(paf::ui::Widget *checkBox)
	{
		if (checkBox != NULL)
			checkBox->EnableFocusEvent(false);
	}

	virtual void Stop();

	bool m_isDir;
	paf::string m_name;
	paf::string m_parentPath;
	paf::string m_fullPath;
	int m_itemType;
	uint32_t m_ohfi;
	int m_devType;
	int64_t m_size;
	paf::ui::Widget *m_label;
	paf::common::SharedPtr<paf::job::JobItem> m_thumbJob;
};

class MtpThumbnailJob : public paf::job::JobItem {
public:
	MtpThumbnailJob(MtpVisualizer *vis, paf::ui::Widget *item,
			uint32_t ohfi, int itemType)
		: paf::job::JobItem("ImportThumbnailJob", NULL),
		  m_vis(vis),
		  m_item(item),
		  m_ohfi(ohfi),
		  m_itemType(itemType),
		  m_buf(NULL),
		  m_bufSize(0)
	{
	}

	virtual ~MtpThumbnailJob()
	{
		if (m_buf != NULL)
			delete[] m_buf;
	}

	virtual int32_t Run()
	{
		if (m_itemType == 1)
			return 0;

		m_buf = new uint8_t[FPKG_PKG_HDR_SIZE];
		if (m_buf == NULL) {
			sce_paf_printf_dummy();
			return -1;
		}
		m_bufSize = FPKG_PKG_HDR_SIZE;
		int ret = FpkgMtpReadObjectPart(m_ohfi, 0, m_bufSize, m_buf);
		if (ret != 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) %x\n",
				      "FPKG", "MTPOBJ", "Run", 142, ret);
		}
		return 0;
	}

	virtual void Finish(int32_t result)
	{
		if (IsCanceled())
			return;

		if (m_itemType == 1) {
			paf::ui::Widget *btn = (m_item != NULL)
				? m_item->FindChild(paf::IDParam(FPKG_WID_BASIC_ITEM_BTN), 0)
				: NULL;
			if (btn != NULL) {
				paf::intrusive_ptr<paf::graph::Surface> surf =
					g_fpkgPlugin->GetTexture(paf::IDParam(FPKG_TEX_DIR));
				m_vis->SetIconTexture(btn, surf, -1);
			} else {
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) \n",
					      "FPKG", "MTPOBJ", "Finish", 158);
			}
			return;
		}

		if (result != 0 || m_buf == NULL)
			return;

		SceNpDrmPkgInfo info;
		sce_paf_memset(&info, 0, sizeof(info));
		if (sceNpDrmInstallGetPkgInfo(&info, m_buf, m_bufSize) >= 0) {
			paf::ui::Widget *btn = (m_item != NULL)
				? m_item->FindChild(paf::IDParam(FPKG_WID_BASIC_ITEM_BTN), 0)
				: NULL;
			if (btn != NULL) {
				uint32_t texId = PickMtpPkgTextureId(info.contentType);
				paf::intrusive_ptr<paf::graph::Surface> surf =
					g_fpkgPlugin->GetTexture(paf::IDParam(texId));
				m_vis->SetIconTexture(btn, surf, -1);
			}
		}
	}

private:
	MtpVisualizer *m_vis;
	paf::ui::Widget *m_item;
	uint32_t m_ohfi;
	int m_itemType;
	uint8_t *m_buf;
	uint32_t m_bufSize;
};

static void OnMtpRenderStateReady(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data)
{
	(void)type;
	(void)ev;

	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
	MtpVisualizer *vis = static_cast<MtpVisualizer *>(data);
	paf::ui::Widget *item = NULL;
	if (w != NULL) {
		item = w;
		FpkgAdjustLabelFontSize(item);
	} else {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) invalid widget.\n",
			      "FPKG", "MTPOBJ", "OnRenderStateReady", 331);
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

static void OnMtpItemDecide(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data)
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
	MtpVisualizer *vis = static_cast<MtpVisualizer *>(visPtr.get());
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
		FpkgOpenMtpSubdirView(&vis->m_name, &vis->m_fullPath,
				      vis->m_ohfi, vis->m_itemType);
		return;
	}

	const wchar_t *fmt = g_fpkgPlugin->GetString(
		paf::IDParam(FPKG_STR_CONF_INSTALL_PKG));
	paf::wstring msg(fmt != NULL ? fmt : L"");
	paf::wstring wname;
	paf::common::Utf8ToUtf16(vis->m_name, &wname, 0);
	msg.append(L"\n\n", 2);
	msg.append(wname.c_str(), wname.size());

	paf::ui::Widget *top = FpkgViewStackTop(g_fpkgViewStack);
	if (top != NULL && top->IsInherit(paf::ui::FileList::TypeName()))
		ScePafWidget_A96A0B4A(top, 1);

	if (FpkgShowYesNoDialog(msg) == 2) {
		FpkgFooterClose(0.0f);
		FpkgFooterDisableButton(1);
		FpkgFooterDisableButton(2);
		FpkgProgressReset();
		uint32_t sizeLo = static_cast<uint32_t>(vis->m_size & 0xFFFFFFFFULL);
		uint32_t sizeHi = static_cast<uint32_t>(
			(static_cast<uint64_t>(vis->m_size) >> 32) & 0xFFFFFFFFULL);
		FpkgMtpQueuePromote(vis->m_ohfi, vis->m_itemType,
				    &vis->m_name, &vis->m_fullPath,
				    sizeLo, sizeHi, 0);
	} else if (top != NULL) {
		ScePafWidget_A96A0B4A(top, -1);
	}
}

inline MtpVisualizer::MtpVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
			     const FpkgListEntry &entry, const paf::string &parentPath,
			     int devType)
	: filelist::BasicVisualizer(parent, plugin, paf::IDParam(""),
				    paf::IDParam("")),
	  m_isDir(entry.isDir),
	  m_name(entry.name),
	  m_parentPath(parentPath),
	  m_itemType(entry.itemType),
	  m_ohfi(entry.objectHandle),
	  m_devType(devType),
	  m_size(entry.size),
	  m_label(NULL)
{
	CreateOrPopCacheItem(static_cast<SceUInt32>(reinterpret_cast<uintptr_t>("my_fs_visualizer")),
			     parent, paf::IDParam(FPKG_WID_TEMPLATE_BASIC_ITEM),
			     paf::IDParam(FPKG_WID_BASIC_ITEM));
	m_fullPath = parentPath;
	m_fullPath.append("/", 1);
	m_fullPath.append(entry.name.c_str(), entry.name.size());

	if (m_listItem != NULL)
		FpkgListItemSetup(m_listItem);

	paf::intrusive_ptr<paf::graph::Surface> defSurf =
		plugin->GetTexture(paf::IDParam(FPKG_TEX_DEFAULT));

	paf::ui::Widget *btn = (m_listItem != NULL)
		? m_listItem->FindChild(paf::IDParam(FPKG_WID_BASIC_ITEM_BTN), 0)
		: NULL;
	if (btn != NULL) {
		SetIconTexture(btn, defSurf, -1);
		if (FpkgFooterIsSelectMode() && m_isDir)
			static_cast<paf::ui::ButtonBase *>(btn)->Disable(false);
		else
			static_cast<paf::ui::ButtonBase *>(btn)->Enable(false);
		btn->AddEventCallback(FPKG_EVENT_DECIDE, OnMtpItemDecide, NULL);
	}

	char labelBuf[128];
	if (m_isDir)
		sce_paf_snprintf(labelBuf, sizeof(labelBuf), "<%s>", m_name.c_str());
	else
		sce_paf_snprintf(labelBuf, sizeof(labelBuf), "%s", m_name.c_str());

	m_label = (btn != NULL)
		? btn->FindChild(paf::IDParam(FPKG_WID_BASIC_ITEM_LABEL), 0)
		: NULL;
	if (m_label != NULL) {
		m_label->SetMetaAlpha(0.0f, NULL, 0x10003, 0.0f, NULL);
		paf::string ls(labelBuf);
		paf::wstring wls;
		paf::common::Utf8ToUtf16(ls, &wls, 0);
		m_label->SetString(wls);
		m_label->AddEventListener(
			FPKG_EVENT_RENDER_READY,
			new paf::ui::EventCBListener(OnMtpRenderStateReady, this),
			true);
	}

	m_thumbJob = paf::common::SharedPtr<paf::job::JobItem>(
		new MtpThumbnailJob(this, m_listItem, m_ohfi, m_itemType));
	paf::job::JobQueue *q =
		paf::ui::filelist::Manager::GetJobQueue(
			paf::ui::filelist::Manager::QUEUE_TYPE_FAST);
	if (q != NULL)
		q->Enqueue(m_thumbJob);
}

void MtpVisualizer::Stop()
{
	if (m_thumbJob)
		m_thumbJob->Cancel();
	paf::intrusive_ptr<paf::graph::Surface> transparent =
		paf::Framework::Instance()->GetCommonTexture(paf::IDParam(FPKG_TEX_TRANSPARENT));
	SetImageSurface(paf::IDParam(FPKG_WID_BASIC_ITEM_BTN), transparent, 3);
	PushCacheItem(static_cast<SceUInt32>(reinterpret_cast<uintptr_t>("my_fs_visualizer")));
	filelist::BasicVisualizer::Stop();
}

class MtpVisualizerFactoryBase {
public:
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> Create(
		paf::ui::Widget *parent, const paf::common::SharedPtr<MtpObjectEntry> &obj,
		int devType, const paf::string &parentPath) = 0;
	virtual paf::math::v4 GetCellSize(void) = 0;
	virtual void SetEntries(const paf::vector<paf::common::SharedPtr<MtpObjectEntry> > &objs) = 0;
	virtual ~MtpVisualizerFactoryBase() {}
};

class MtpVisualizerFactory : public MtpVisualizerFactoryBase {
public:
	MtpVisualizerFactory(const paf::string &curPath, const paf::string &prevPath,
			     int prevDevType)
		: m_curPath(curPath),
		  m_prevPath(prevPath),
		  m_prevDevType(prevDevType),
		  m_killPollTimer(0),
		  m_entries(),
		  m_prevEntries(s_mtpActiveEntries)
	{
		s_mtpCurPath = curPath;
		s_mtpPrevPath = prevPath;
		UpdateMtpTitleBarUtf8(curPath);
	}

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> Create(
		paf::ui::Widget *parent, const paf::common::SharedPtr<MtpObjectEntry> &obj,
		int devType, const paf::string &parentPath)
	{
		if (!obj)
			return paf::intrusive_ptr<paf::ui::filelist::Visualizer>();
		FpkgListEntry entry;
		entry.isDir = (obj->type == 1);
		entry.selected = 0;
		entry.pad[0] = 0;
		entry.pad[1] = 0;
		entry.name = obj->name;
		entry.size = static_cast<int64_t>(obj->size);
		entry.objectHandle = obj->ohfi;
		entry.itemType = obj->type;

		MtpVisualizer *vis = new MtpVisualizer(
			parent, g_fpkgPlugin, entry, parentPath, devType);
		return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(vis);
	}

	virtual paf::math::v4 GetCellSize(void)
	{
		return paf::math::v4(64.0f, 64.0f, 64.0f, 64.0f);
	}

	virtual void SetEntries(const paf::vector<paf::common::SharedPtr<MtpObjectEntry> > &objs)
	{
		for (size_t i = 0; i < objs.size(); i++) {
			const MtpObjectEntry *obj = objs[i].get();
			if (obj == NULL)
				continue;
			FpkgListEntry entry;
			entry.isDir = (obj->type == 1);
			entry.selected = 0;
			entry.pad[0] = 0;
			entry.pad[1] = 0;
			entry.name = obj->name;
			entry.size = static_cast<int64_t>(obj->size);
			entry.objectHandle = obj->ohfi;
			entry.itemType = obj->type;
			m_entries.push_back(entry);
		}
		if (m_prevEntries == NULL)
			m_prevEntries = s_mtpActiveEntries;
		s_mtpActiveEntries = &m_entries;
	}

	virtual ~MtpVisualizerFactory()
	{
		s_mtpCurPath = m_prevPath;
		s_mtpCurDevType = m_prevDevType;
		s_mtpActiveEntries = m_prevEntries;
		if (m_killPollTimer == 1 && g_fpkgPageMain != NULL)
			g_fpkgPageMain->KillTimer(FPKG_TIMER_MTP_POLL_ID);
		if (g_fpkgTitleBar != NULL)
			UpdateMtpTitleBarUtf8(m_prevPath);
	}

	paf::string m_curPath;
	paf::string m_prevPath;
	int m_prevDevType;
	int m_killPollTimer;
	paf::vector<FpkgListEntry> m_entries;
	paf::vector<FpkgListEntry> *m_prevEntries;
};

class MtpHostDataQuery : public paf::common::SlotJobItem {
public:
	MtpHostDataQuery(const paf::string &name, int devType, uint32_t ohfi)
		: paf::common::SlotJobItem("MtpHostDataQuery", NULL),
		  m_entries(),
		  m_name(name),
		  m_devType(devType),
		  m_ohfi(ohfi)
	{
	}

	virtual ~MtpHostDataQuery()
	{
	}

	static void OnObjectDiscovered(const MtpObjectInfo *entry, void *userData)
	{
		MtpHostDataQuery *self = static_cast<MtpHostDataQuery *>(userData);
		if (entry == NULL || self == NULL)
			return;
		paf::common::SharedPtr<MtpObjectEntry> item(new MtpObjectEntry());
		item->type = static_cast<int>(entry->type);
		item->ohfi = entry->ohfi;
		item->size = entry->size;
		const char *path = (entry->filePath != NULL && entry->filePath[0] != '\0')
			? entry->filePath
			: ((entry->dirPath != NULL && entry->dirPath[0] != '\0')
			   ? entry->dirPath : entry->title);
		item->name = (path != NULL) ? path : "";
		item->title = (entry->title != NULL) ? entry->title : "";
		self->m_entries.push_back(item);
	}

	virtual int32_t Run()
	{
		FpkgMtpStartBrowse(static_cast<uint32_t>(m_devType), m_ohfi,
				   reinterpret_cast<void *>(OnObjectDiscovered), this);
		return 0;
	}

	paf::vector<paf::common::SharedPtr<MtpObjectEntry> > m_entries;
	paf::string m_name;
	int m_devType;
	uint32_t m_ohfi;
};

class MtpCellSource : public paf::ui::filelist::CellSource {
public:
	MtpCellSource(const paf::common::SharedPtr<MtpVisualizerFactory> &factory,
		      const paf::string &name, const paf::string &path,
		      int devType, uint32_t ohfi);

	virtual ~MtpCellSource()
	{
		m_jobSlots.CancelAll();
	}

	virtual bool IsInherit(const char *type) const
	{
		if (type == s_mtpCellSourceTypeName)
			return true;
		return paf::ui::filelist::CellSource::IsInherit(type);
	}

	virtual const char *GetTypeName() const
	{
		return s_mtpCellSourceTypeName;
	}

	virtual bool IsDirty()
	{
		return m_pendingEntries.size() != 0;
	}

	virtual void Update(paf::ui::filelist::CellListAccessor &accessor)
	{
		m_entries.clear();
		m_entries.swap(m_pendingEntries);
		uint32_t oldSize = accessor.GetNum();
		accessor.Delete(0, oldSize);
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
			return m_factory->Create(param.m_parent, m_entries[param.m_index],
						 static_cast<int>(m_ohfi), m_path);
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
	static void OnQueryRemoved(uint32_t index,
				   paf::common::SharedPtr<paf::job::JobItem> item,
				   void *userdata)
	{
		if (index != 0 || userdata == NULL || !item)
			return;
		MtpCellSource *self = static_cast<MtpCellSource *>(userdata);
		MtpHostDataQuery *query = static_cast<MtpHostDataQuery *>(item.get());
		self->m_name.swap(query->m_name);
		self->m_pendingEntries.swap(query->m_entries);
		if (self->m_factory) {
			paf::vector<paf::common::SharedPtr<MtpObjectEntry> > copy =
				self->m_pendingEntries;
			self->m_factory->SetEntries(copy);
		}
	}

	paf::common::SharedPtr<MtpVisualizerFactory> m_factory;
	paf::string m_name;
	paf::string m_path;
	uint32_t m_ohfi;
	paf::vector<paf::common::SharedPtr<MtpObjectEntry> > m_entries;
	paf::vector<paf::common::SharedPtr<MtpObjectEntry> > m_pendingEntries;
	paf::common::JobSlots m_jobSlots;
};

MtpCellSource::MtpCellSource(const paf::common::SharedPtr<MtpVisualizerFactory> &factory,
			     const paf::string &name, const paf::string &path,
			     int devType, uint32_t ohfi)
	: m_factory(factory),
	  m_name(name),
	  m_path(path),
	  m_ohfi(ohfi),
	  m_entries(),
	  m_pendingEntries(),
	  m_jobSlots()
{
	m_jobSlots.SetRemovedFunction(OnQueryRemoved, this);
	paf::common::SharedPtr<paf::job::JobItem> job(
		new MtpHostDataQuery(name, devType, ohfi));
	paf::job::JobQueue *q =
		paf::ui::filelist::Manager::GetJobQueue(
			paf::ui::filelist::Manager::QUEUE_TYPE_FAST);
	if (q != NULL)
		m_jobSlots.Enqueue(0, q, job);
}

static void ExitMtpSelectMode(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data)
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
		MtpVisualizer *vis = static_cast<MtpVisualizer *>(visPtr.get());
		if (vis == NULL)
			continue;
		if (vis->m_isDir) {
			paf::ui::Widget *btn = item->FindChild(
				paf::IDParam(FPKG_WID_BASIC_ITEM_BTN), 0);
			SetMtpDirButtonAlpha(btn, true);
		} else {
			filelist::CheckBoxStateParam cbParam;
			cbParam.templateId = paf::IDParam("");
			vis->SetCheckBoxState(-1, cbParam);
		}
	}
}

static void OnMtpToggleAllSelect(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data)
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
		MtpVisualizer *vis = static_cast<MtpVisualizer *>(visPtr.get());
		if (vis != NULL && !vis->m_isDir) {
			filelist::CheckBoxStateParam cbParam;
			cbParam.templateId = paf::IDParam("");
			vis->SetCheckBoxState(selectAll ? 1 : 0, cbParam);
		}
	}
	FpkgFooterUpdateSelectAllLabel();
}

struct MtpBatchDoneWidget {
	uint32_t widgetId;
	bool show;
};

static const MtpBatchDoneWidget s_mtpBatchDoneWidgets[4] = {
	{ FPKG_WID_PROGRESS_COUNTER, false },
	{ FPKG_WID_TEXT_STATE, false },
	{ FPKG_WID_RESULT_TITLE, true },
	{ FPKG_WID_DETAIL_2, true }
};

static void OnMtpBatchInstallDone(paf::list<FpkgMtpQueueEntry> *queue,
				  paf::ui::Widget *page);

static void OnMtpBatchTimer(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data)
{
	(void)type;
	(void)ev;
	(void)data;
	OnMtpBatchInstallDone(&s_mtpSelectedQueue, static_cast<paf::ui::Widget *>(self));
}

static void OnMtpBatchInstallDoneCb(int result, paf::ui::Widget *page,
				    void *userData, bool canceled)
{
	(void)userData;
	if (result == 0)
		s_mtpInstallOkCount++;
	else if (result != -2)
		s_mtpInstallFailCount++;

	if (canceled)
		s_mtpSelectedQueue.clear();

	if (page != NULL) {
		page->SetTimerListener(
			FPKG_TIMER_BATCH_NEXT,
			1000.0f,
			new paf::ui::EventCBListener(
				OnMtpBatchTimer,
				reinterpret_cast<void *>(canceled ? 1 : 0)));
	}
}

static void OnMtpBatchInstallDone(paf::list<FpkgMtpQueueEntry> *queue,
				  paf::ui::Widget *page)
{
	if (queue->size() == 0) {
		if (page != NULL) {
			FpkgFooterEnableButton(1);
			FpkgFooterDisableButton(2);
			for (size_t i = 0; i < 4; i++) {
				paf::ui::Widget *w = page->FindChild(
					paf::IDParam(s_mtpBatchDoneWidgets[i].widgetId), 0);
				if (w != NULL) {
					if (s_mtpBatchDoneWidgets[i].show)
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
				sce_paf_swprintf(buf, 31, L"%d", s_mtpInstallOkCount);
				paf::wstring wbuf(buf);
				okW->SetString(wbuf);
				okW->Show(350.0f, 0.0f);
			}
			paf::ui::Widget *failW = page->FindChild(
				paf::IDParam(FPKG_WID_DETAIL_3), 0);
			if (failW != NULL) {
				wchar_t buf[32];
				sce_paf_memset(buf, 0, sizeof(buf));
				sce_paf_swprintf(buf, 31, L"%d", s_mtpInstallFailCount);
				paf::wstring wbuf(buf);
				failW->SetString(wbuf);
				failW->Show(350.0f, 0.0f);
			}
		}
		queue->clear();
		FpkgFooterSetFocusLink();
		return;
	}

	uint32_t current = s_mtpInstallTotalCount - static_cast<uint32_t>(queue->size()) + 1;
	if (page != NULL) {
		paf::ui::Widget *counter = page->FindChild(
			paf::IDParam(FPKG_WID_PROGRESS_COUNTER), 0);
		if (counter != NULL) {
			wchar_t buf[64];
			sce_paf_swprintf(buf, 63, L"(%d/%d)", current, s_mtpInstallTotalCount);
			paf::wstring wbuf(buf);
			counter->SetString(wbuf);
			if (current == 1)
				counter->Show(350.0f, 0.0f);
		}
	}

	FpkgMtpQueueEntry next = queue->front();
	uint32_t sizeLo = static_cast<uint32_t>(next.size & 0xFFFFFFFFULL);
	uint32_t sizeHi = static_cast<uint32_t>(
		(static_cast<uint64_t>(next.size) >> 32) & 0xFFFFFFFFULL);
	paf::string fullPath = s_mtpCurPath + "/" + next.name;
	FpkgMtpQueuePromote(next.objectHandle, next.itemType,
			    &next.name, &fullPath, sizeLo, sizeHi,
			    OnMtpBatchInstallDoneCb);
	queue->pop_front();
}

static void OnMtpSelectModeOk(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data)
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

	if (FpkgShowYesNoDialog(msg) != 2) {
		if (top != NULL)
			ScePafWidget_A96A0B4A(top, -1);
		return;
	}

	ExitMtpSelectMode(0, NULL, NULL, NULL);
	s_mtpInstallOkCount = 0;
	s_mtpInstallFailCount = 0;
	s_mtpSelectedQueue.clear();

	if (s_mtpActiveEntries != NULL) {
		for (size_t i = 0; i < s_mtpActiveEntries->size(); i++) {
			const FpkgListEntry &src = (*s_mtpActiveEntries)[i];
			if (!src.isDir && src.selected != 0) {
				FpkgMtpQueueEntry qe;
				qe.objectHandle = src.objectHandle;
				qe.itemType = 1;
				qe.size = static_cast<uint64_t>(src.size);
				qe.name = src.name;
				s_mtpSelectedQueue.push_back(qe);
			}
		}
	}
	s_mtpInstallTotalCount = static_cast<uint32_t>(s_mtpSelectedQueue.size());
	if (s_mtpInstallTotalCount == 0) {
		const wchar_t *noPkg = g_fpkgPlugin->GetString(
			paf::IDParam(FPKG_STR_NO_PKG_FILE));
		FpkgShowOkDialog(paf::wstring(noPkg != NULL ? noPkg : L""));
		return;
	}

	FpkgFooterClose(0.0f);
	FpkgFooterDisableButton(1);
	FpkgFooterEnableButton(2);
	FpkgFooterSetFocusLink();
	OnMtpBatchInstallDone(&s_mtpSelectedQueue, g_fpkgPageProgress);
}

static void OnMtpOptionButtonDecide(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data)
{
	(void)type;
	(void)self;
	(void)ev;
	(void)data;

	FpkgFooterSetupSelectMode(s_mtpActiveEntries, OnMtpSelectModeOk, ExitMtpSelectMode,
				  OnMtpToggleAllSelect, data);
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
		MtpVisualizer *vis = static_cast<MtpVisualizer *>(visPtr.get());
		if (vis == NULL)
			continue;
		if (vis->m_isDir) {
			paf::ui::Widget *btn = item->FindChild(
				paf::IDParam(FPKG_WID_BASIC_ITEM_BTN), 0);
			SetMtpDirButtonAlpha(btn, false);
		} else {
			int idx = item->GetCellIndex();
			bool sel = FpkgFooterIsEntrySelected(idx);
			filelist::CheckBoxStateParam cbParam;
			cbParam.templateId = paf::IDParam("");
			vis->SetCheckBoxState(sel ? 1 : 0, cbParam);
		}
	}
}

static void OnRootItemDecide(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data)
{
	(void)type;
	(void)ev;
	(void)data;

	paf::ui::ListItem *item = paf::ui::ListItem::GetListItem(
		static_cast<paf::ui::Widget *>(self));
	int idx = item->GetCellIndex();
	if (idx == 0)
		FpkgOpenMtpRootView();
	else if (idx == 1)
		FpkgOpenFsRootView("host0:/package");
	FpkgPlayCommonSE(true);
}

void CbPollRootAvailability(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data)
{
	(void)type;
	(void)ev;
	(void)data;

	paf::ui::Widget *host = static_cast<paf::ui::Widget *>(self);
	if (g_fpkgViewStack->stack.GetCount() == 1) {
		paf::ui::Widget *listW = FpkgViewStackTop(g_fpkgViewStack);
		if (listW != NULL) {
			paf::ui::ListView *lv = static_cast<paf::ui::ListView *>(listW);
			int num = lv->GetGeneratedNum();
			for (int i = 0; i < num; i++) {
				paf::ui::listview::ListPos pos = lv->GetGeneratedPos(i);
				paf::ui::ListItem *li = lv->GetListItem(pos.m_segment, pos.m_cell);
				if (li == NULL)
					continue;
				paf::ui::Widget *btn = li->FindChild(
					paf::IDParam(FPKG_WID_BASIC_ITEM_BTN), 0);
				paf::ui::Widget *lbl = (btn != NULL)
					? btn->FindChild(paf::IDParam(FPKG_WID_BASIC_ITEM_LABEL), 0)
					: NULL;
				if (lbl == NULL)
					continue;

				if (i == 0) {
					bool connected = false;
					int status = 0, devType = 0, param = 0;
					float alpha = 0.5f;
					if (FpkgMtpGetConnectionState(&connected, &status,
								      &devType, &param) == 0 &&
					    connected && devType == 2)
						alpha = 1.0f;
					lbl->SetMetaAlpha(alpha, NULL, 0x10003, 0, 0.0f, NULL);
				} else if (i == 1) {
					float alpha = (g_fpkgDipsw159 != 0 &&
						       paf::LocalFile::Exists("host0:/"))
						? 1.0f : 0.5f;
					lbl->SetMetaAlpha(alpha, NULL, 0x10003, 0, 0.0f, NULL);
				}
			}
		}
	}

	if (host != NULL) {
		host->SetTimerListener(FPKG_TIMER_ROOT_POLL_ID, 1000.0f,
				       new paf::ui::EventCBListener(CbPollRootAvailability, NULL));
	}
}

RootVisualizerFactory::~RootVisualizerFactory()
{
	g_fpkgViewStack->rootBg->KillTimer(FPKG_TIMER_ROOT_POLL_ID);
}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> RootVisualizerFactory::CreateVisualizer(
	paf::ui::Widget *parent, SceInt32 index)
{
	FpkgViewStack *stack = g_fpkgViewStack;
	paf::intrusive_ptr<paf::ui::filelist::Visualizer> result(new filelist::BasicVisualizer(
		parent, stack->plugin, paf::IDParam(FPKG_WID_TEMPLATE_ROOT_ITEM),
		paf::IDParam(FPKG_WID_BASIC_ITEM)));
	filelist::BasicVisualizer *vis = static_cast<filelist::BasicVisualizer *>(result.get());
	if (vis != NULL) {
		vis->SetText(paf::IDParam(FPKG_WID_BASIC_ITEM_LABEL), paf::string(s_rootLabels[index]), -1);
		vis->SetImageSurface(paf::IDParam(FPKG_WID_BASIC_ITEM_BTN),
				     stack->plugin->GetTexture(paf::IDParam(FPKG_TEX_DEFAULT)), -1);
		vis->AddChildEventCallback(paf::IDParam(FPKG_WID_BASIC_ITEM_BTN),
					   FPKG_EVENT_DECIDE, OnRootItemDecide, this);
	}
	return result;
}

paf::math::v4 RootVisualizerFactory::GetCellSize(void)
{
	return paf::math::v4(80.0f, 80.0f, 80.0f, 80.0f);
}

static void OnGuideOk(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data)
{
	(void)type;
	(void)self;
	(void)ev;
	(void)data;

	if (g_fpkgPageBg != NULL)
		g_fpkgPageBg->Show(0xff, new paf::Timer(350.0f),
				   static_cast<paf::ui::AnimCB>(NULL), 0.0f);
	if (g_fpkgPageGuide != NULL)
		g_fpkgPageGuide->Hide(0xff, new paf::Timer(350.0f),
				      static_cast<paf::ui::AnimCB>(NULL), 0.0f);
	ScePafMisc_CAABF0B0(0x7F, 350.0f);
}

static void PollConnect(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data)
{
	(void)type;
	(void)ev;
	(void)data;

	paf::ui::Widget *host = static_cast<paf::ui::Widget *>(self);
	bool connected = false;
	int status = 0;
	int devType = 0;
	int param = 0;

	if (FpkgMtpGetConnectionState(&connected, &status, &devType, &param) != 0)
		return;

	if (connected && devType == 2) {
		if (!s_mtpConnected)
			s_mtpConnected = true;
		host->SetTimerListener(FPKG_TIMER_MTP_POLL_ID, 1000.0f,
				       new paf::ui::EventCBListener(PollConnect, NULL));
	} else if (s_mtpConnected) {
		s_mtpConnected = false;
		FpkgCloseActiveDialog();
		const wchar_t *msgStr = g_fpkgPlugin->GetString(
			paf::IDParam(RCO_STR_PC_DISCONNECTED));
		paf::wstring msg(msgStr != NULL ? msgStr : L"");
		FpkgShowErrorDialog(msg);
		FpkgFooterExitSelectMode();
		FpkgViewStackPopToRoot(g_fpkgViewStack);
	} else {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) programming error",
			      "FPKG", "MTPOBJ", "PollConnect", 586);
	}
}

static void OpenMtpRootViewInternal(int devType, uint32_t ohfi, const paf::string &path)
{
	bool connected = false;
	int status = 0;
	int curDevType = 0;
	int param = 0;

	if (FpkgMtpGetConnectionState(&connected, &status, &curDevType, &param) == 0) {
		if (connected && curDevType == 2) {
			s_mtpConnected = true;
			g_fpkgPageGuide->SetTimerListener(
				FPKG_TIMER_MTP_POLL_ID, 200.0f,
				new paf::ui::EventCBListener(PollConnect, NULL));
		} else {
			paf::ui::Widget *guideText = g_fpkgPageGuide->FindChild(
				paf::IDParam(RCO_WID_GUIDE_INSTALL), 0);
			if (guideText != NULL) {
				const wchar_t *s = g_fpkgPlugin->GetString(
					paf::IDParam(RCO_STR_CONNECT_PC_CMA_GUIDE));
				paf::wstring text(s != NULL ? s : L"");
				text.append(L"\n", 1);
				text.append(L"http://cma.dl.playstation.net/cma/", 34);
				guideText->SetString(text);
			}
			paf::ui::Widget *okBtn = g_fpkgPageGuide->FindChild(
				paf::IDParam(RCO_WID_BUTTON_GUIDE_OK), 0);
			if (okBtn != NULL) {
				okBtn->AddEventListener(
					FPKG_EVENT_DECIDE,
					new paf::ui::EventCBListener(OnGuideOk, NULL),
					false);
				okBtn->SetFocus(NULL);
			}
			if (g_fpkgPageBg != NULL)
				g_fpkgPageBg->Hide(350.0f, 0.0f);
			g_fpkgPageGuide->Show(350.0f, 0.0f);
			ScePafMisc_CAABF0B0(0x7F, 350.0f);
			return;
		}
	}

	FpkgViewStack *viewStack = g_fpkgViewStack;
	if (viewStack == NULL)
		return;

	s_mtpCurDevType = static_cast<int>(ohfi);
	s_mtpCurPath = path;
	s_mtpPrevPath = path;

	filelist::BasicSegmentSource *segSource = new filelist::BasicSegmentSource();
	paf::common::SharedPtr<MtpVisualizerFactory> factory(
		new MtpVisualizerFactory(path, s_mtpPrevPath, s_mtpPrevDevType));
	paf::string labelName("User Home");
	paf::intrusive_ptr<paf::ui::filelist::CellSource> cellSource(
		new MtpCellSource(factory, labelName, path, static_cast<int>(ohfi),
				  static_cast<uint32_t>(devType)));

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
			new paf::ui::EventCBListener(OnMtpOptionButtonDecide, NULL),
			false);
	}
	FpkgViewStackPush(viewStack, fileList);
}

void FpkgOpenMtpRootView(void)
{
	paf::string pkgPath("/package");
	OpenMtpRootViewInternal(0x40001, 5, pkgPath);
}

void FpkgOpenMtpSubdirView(const paf::string *name, const paf::string *path,
			   uint32_t ohfi, int itemType)
{
	FpkgViewStack *viewStack = g_fpkgViewStack;
	if (viewStack == NULL || path == NULL)
		return;

	paf::string prevPath = s_mtpCurPath;
	s_mtpPrevDevType = s_mtpCurDevType;
	s_mtpCurDevType = static_cast<int>(ohfi);

	filelist::BasicSegmentSource *segSource = new filelist::BasicSegmentSource();
	paf::common::SharedPtr<MtpVisualizerFactory> factory(
		new MtpVisualizerFactory(*path, prevPath, s_mtpPrevDevType));
	paf::string labelName = (name != NULL) ? *name : paf::string("User Home");
	paf::intrusive_ptr<paf::ui::filelist::CellSource> cellSource(
		new MtpCellSource(factory, labelName, *path, static_cast<int>(ohfi),
				  static_cast<uint32_t>(itemType)));

	paf::ui::filelist::SegmentListAccessor::OptionParam segOpt(
		paf::ui::ListView::LAYOUT_TYPE_LIST, NULL, false, false);
	segSource->InsertSegment(0, cellSource, segOpt);

	paf::string listId = FpkgViewStackMakeListId(viewStack);
	paf::ui::Widget *listWidget = viewStack->plugin->CreateWidget(
		viewStack->rootBg, "file_list", paf::IDParam(listId), paf::IDParam(""));
	paf::ui::FileList *fileList = static_cast<paf::ui::FileList *>(listWidget);
	fileList->SetPos(paf::math::v4(-32.0f, -32.0f, 0.0f, 0.0f), NULL, 0x10000, 0.0f);
	fileList->SetSize(paf::math::v4(960.0f, 480.0f, 0.0f, 0.0f), NULL, 0x10004, 0.0f);
	fileList->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10001, 0.0f);
	fileList->SetSegmentSource(segSource);

	if (g_fpkgOptionButton != NULL) {
		g_fpkgOptionButton->DeleteEventCallback(FPKG_EVENT_DECIDE, NULL, NULL);
		g_fpkgOptionButton->AddEventListener(
			FPKG_EVENT_DECIDE,
			new paf::ui::EventCBListener(OnMtpOptionButtonDecide, NULL),
			false);
	}
	FpkgViewStackPush(viewStack, fileList);
}

void FpkgMtpQueuePromote(uint32_t ohfi, int itemType, const paf::string *name,
			 const paf::string *path, uint32_t sizeLo, uint32_t sizeHi,
			 FpkgPromoteCallback callback)
{
	(void)path;
	s_activeMtpOhfi = ohfi;
	s_activeMtpItemType = itemType;
	s_activeMtpDevType = s_mtpCurDevType;
	uint64_t size = (static_cast<uint64_t>(sizeHi) << 32) | sizeLo;
	s_activeMtpSize = size;

	paf::string n = (name != NULL) ? *name : paf::string("");
	paf::string tempPath = paf::string("ux0:/temp/fakepkg/pkg/") + n;

	paf::common::SharedPtr<paf::job::JobItem> job(
		static_cast<paf::job::JobItem *>(
			new PromotePkg(n, tempPath, true, callback, MtpJobReadCallback)));
	paf::job::JobQueue *q =
		paf::ui::filelist::Manager::GetJobQueue(
			paf::ui::filelist::Manager::QUEUE_TYPE_FAST);
	if (q != NULL)
		q->Enqueue(job);
}
