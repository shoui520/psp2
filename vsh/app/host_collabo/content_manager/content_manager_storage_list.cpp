/*
 * content_manager_storage_list.cpp: Storage usage bar & category list view for
 * SceContentManager (vs0:app/NPXS10026/eboot.bin, 3.650.011-TOOL
 * 0x81004142, 0x8100535a..0x81006496, 0x8100696a..0x81006d40, 0x81099868..0x8109a524).
 */
#include "content_manager_storage_list.h"
#include "content_manager_ui.h"
#include "content_manager_shell_ui.h"
#include "content_manager_pages.h"

#include <framework.h>
#include <common/char_encoding.h>
#include <datetime/datetime.h>
#include <file/localfile.h>
#include <widget/w_file_list.h>
#include <widget/w_list_view.h>
#include <widget/w_list_item.h>
#include <widget/w_busyindicator.h>
#include <widget/w_state_button_base.h>
#include <widget/w_appicon_simple.h>
#include <widget/w_text.h>
#include <widget/core/show_held.h>
#include <graphics/surface/surface.h>
#include <job/job.h>
#include <std/vector>
#include <std/string>
#include <std/string.h>

#include "filelist/filelist_internal.h"
#include "plugins.h"

extern void shellSizeTextKb(paf::wstring *text, SceUInt32 sizeKb);
extern int sfoOpen(const void *sfo, SceSize size, SfoHandle **handle);
extern int sfoClose(SfoHandle *handle);
extern int sfoFindParam(SfoHandle *handle, const char *key, void **param);
extern int sfoGetParamInfo(SfoHandle *handle, void *param, const char **key,
			   SceSize *length, SceSize *maxLength);
extern int sfoGetParamValue(SfoHandle *handle, void *param, const void **value);
extern "C" {
int sceRegMgrGetKeyInt(const char *category, const char *key, int *outValue);
int sceAppMgrAppDataMountById(int id, const char *titleId, char *mountPoint);
int sceAppMgrUmount(const char *mountPoint);
}

#define CM_STORAGE_BAR_COUNT		9
#define CM_STORAGE_BASE_CAT_COUNT	17
#define CM_STORAGE_BAR_TOTAL_WIDTH	654.0f
#define CM_STORAGE_BAR_MIN_WIDTH	5.0f
#define CM_STORAGE_BAR_HEIGHT		22.0f
#define CM_STORAGE_BAR_GROUP_NONE	9

struct CmStorageBarDef {
	paf::IDParam bgId;
	paf::IDParam fgId;
};

struct CmStorageCategoryDef {
	int barGroup;
	paf::IDParam labelId;
};

struct CmStorageEntry {
	int barGroup;
	paf::IDParam labelId;
	SceUInt64 size;
	bool loading;
	CmStorageItemCallback cb;
};

PAF_VECTOR_NOINLINE_PUSH_BACK_GROWN(CmStorageEntry, paf::allocator<CmStorageEntry>)

static CmStorageBarDef s_storageBars[CM_STORAGE_BAR_COUNT] = {
	{ paf::IDParam(0x3414D31Du), paf::IDParam(0x3AE6535Cu) },
	{ paf::IDParam(0xF4724881u), paf::IDParam(0xCD2A27B9u) },
	{ paf::IDParam(0xF2F61A12u), paf::IDParam(0xB123641Bu) },
	{ paf::IDParam(0x5CE3E9D7u), paf::IDParam(0xBE0C0037u) },
	{ paf::IDParam(0x83EFC1F5u), paf::IDParam(0x205E7BEAu) },
	{ paf::IDParam(0x8D48663Fu), paf::IDParam(0xE1F20141u) },
	{ paf::IDParam(0xA4207716u), paf::IDParam(0xD3D6E79Eu) },
	{ paf::IDParam(0xB23F96ECu), paf::IDParam(0x3790B87Bu) },
	{ paf::IDParam(0xF09BF70Cu), paf::IDParam(0x3537826Cu) },
};

static CmStorageCategoryDef s_storageCategories[19] = {
	{ 0, paf::IDParam(0x7DE9F28Bu) },
	{ CM_STORAGE_BAR_GROUP_NONE, paf::IDParam(0x0F0773B2u) },
	{ CM_STORAGE_BAR_GROUP_NONE, paf::IDParam(0xA1ED4E68u) },
	{ CM_STORAGE_BAR_GROUP_NONE, paf::IDParam(0xCF99C5ACu) },
	{ CM_STORAGE_BAR_GROUP_NONE, paf::IDParam(0x7AB26F9Au) },
	{ 1, paf::IDParam(0xDEBE0CFEu) },
	{ CM_STORAGE_BAR_GROUP_NONE, paf::IDParam(0xA1ED4E68u) },
	{ CM_STORAGE_BAR_GROUP_NONE, paf::IDParam(0xCF99C5ACu) },
	{ 2, paf::IDParam(0x2BAA68BCu) },
	{ 3, paf::IDParam(0x0B40173Fu) },
	{ 4, paf::IDParam(0xB112FDEAu) },
	{ 5, paf::IDParam(0x72381BA8u) },
	{ 6, paf::IDParam(0x6C87629Eu) },
	{ 7, paf::IDParam(0xF274F688u) },
	{ CM_STORAGE_BAR_GROUP_NONE, paf::IDParam(0x75CA6EFCu) },
	{ CM_STORAGE_BAR_GROUP_NONE, paf::IDParam(0xE809CC07u) },
	{ CM_STORAGE_BAR_GROUP_NONE, paf::IDParam(0x00940C25u) },
	{ CM_STORAGE_BAR_GROUP_NONE, paf::IDParam(0x9789C77Du) },
	{ 8, paf::IDParam(0x30DB2375u) },
};

static paf::vector<CmStorageEntry> s_storageEntries((paf::allocator<CmStorageEntry>()));
static int s_extraRowCount = 0;
static bool s_storageBarsReady = false;
static SceUInt64 s_storageTotalSize = 0;
static paf::ui::FileList *s_storageFileList = NULL;
static CmStorageListContext *s_storageCtx = NULL;

/* 0x81099c34 */
static void cmOnStorageRowDecide(int32_t eventType, paf::ui::Handler *handler,
				 paf::ui::Event *event, void *userData)
{
	unsigned int index = static_cast<unsigned int>(reinterpret_cast<uintptr_t>(userData));
	if (s_storageEntries.at(index).cb != NULL)
		s_storageEntries.at(index).cb(eventType, handler, event, index);
}

/* 0x81004142 */
void cmComputeStorageBarWidths(SceUInt64 totalSize, const SceUInt64 sizes[9],
			       float outWidths[9], bool applyFreeFlag)
{
	if (totalSize == 0) {
		outWidths[8] = CM_STORAGE_BAR_TOTAL_WIDTH;
		return;
	}
	for (int i = 0; i < CM_STORAGE_BAR_COUNT; ++i) {
		SceUInt64 w = 0;
		if (sizes[i] != 0) {
			SceUInt64 raw = (sizes[i] * 654ULL) / totalSize;
			w = (raw >= 5ULL) ? raw : 5ULL;
		}
		outWidths[i] = static_cast<float>(w);
	}
	float remain = CM_STORAGE_BAR_TOTAL_WIDTH;
	int nonZeroCount = 0;
	for (int i = 0; i < CM_STORAGE_BAR_COUNT; ++i) {
		if (outWidths[i] > 0.0f)
			++nonZeroCount;
		if (i != 8) {
			if (remain > outWidths[i])
				remain -= outWidths[i];
			else
				remain = CM_STORAGE_BAR_MIN_WIDTH;
		}
	}
	outWidths[8] = (remain > CM_STORAGE_BAR_MIN_WIDTH) ? remain : CM_STORAGE_BAR_MIN_WIDTH;
	if (nonZeroCount > 0) {
		float maxSingle = static_cast<float>(659 - 5 * nonZeroCount);
		for (int i = 0; i < CM_STORAGE_BAR_COUNT; ++i) {
			if (outWidths[i] > maxSingle)
				outWidths[i] = maxSingle;
		}
	}
	if (applyFreeFlag && sizes[8] == 0)
		outWidths[8] = 0.0f;
}

class CmStorageSummaryFactory : public filelist::NullVisualizerFactory {
public:
	/* 0x81099868 */
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent, int index)
	{
		(void)index;
		paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis(
			new filelist::BasicVisualizer(parent, s_storageCtx->plugin,
						      paf::IDParam(0x4966024Fu),
						      paf::IDParam(0x3E7475F7u)));
		if (vis.get() == NULL)
			return vis;
		paf::ui::ListItem *item = vis->GetListItem();
		paf::ui::Widget *totalLabel = item->FindChild(paf::IDParam(0xCB7AB8DCu), 0);
		if (totalLabel != NULL) {
			paf::wstring text;
			if (s_storageTotalSize != 0)
				shellSizeTextKb(&text, static_cast<SceUInt32>(s_storageTotalSize >> 10));
			else
				text.assign(L"0 GB");
			totalLabel->SetString(text);
			totalLabel->Show(0xFF, NULL, NULL, 0.0f);
		}
		SceUInt64 groupSizes[CM_STORAGE_BAR_COUNT] = { 0 };
		int totalRows = s_extraRowCount + CM_STORAGE_BASE_CAT_COUNT;
		for (int i = 0; i < totalRows; ++i) {
			CmStorageEntry entry = s_storageEntries.at(i);
			if (entry.barGroup != CM_STORAGE_BAR_GROUP_NONE)
				groupSizes[entry.barGroup] = entry.size;
		}
		float widths[CM_STORAGE_BAR_COUNT];
		sce_paf_memset(widths, 0, sizeof(widths));
		cmComputeStorageBarWidths(s_storageTotalSize, groupSizes, widths, s_storageBarsReady);
		for (int i = 0; i < CM_STORAGE_BAR_COUNT; ++i) {
			paf::ui::Widget *bar = item->FindChild(s_storageBars[i].bgId, 0);
			if (bar != NULL) {
				paf::math::v4 size(widths[i], CM_STORAGE_BAR_HEIGHT, 0.0f, 0.0f);
				bar->SetSize(size, NULL, 65540, 0, 0.0f, NULL, NULL);
			}
		}
		return vis;
	}

	/* 0x81099c00 */
	virtual paf::math::v4 GetItemSize()
	{
		return paf::math::v4(160.0f, 160.0f, 160.0f, 160.0f);
	}
};

class CmStorageCategoryFactory : public filelist::NullVisualizerFactory {
public:
	/* 0x81099c78 */
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent, int index)
	{
		unsigned int idx = static_cast<unsigned int>(index);
		bool isSubRow = (idx == 1 || idx == 2 || idx == 3 || idx == 4 ||
				 idx == 6 || idx == 7 || idx == 8 || idx == 9 ||
				 idx == 10 || idx == 11 || idx == 12);
		paf::IDParam tmplId(isSubRow ? 0xA6D2D8E3u : 0x211D7A41u);
		paf::IDParam itemId(isSubRow ? 0x765D15E6u : 0x5F75E1F4u);
		paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis(
			new filelist::BasicVisualizer(parent, s_storageCtx->plugin, tmplId, itemId));
		if (vis.get() == NULL)
			return vis;
		CmStorageEntry entry = s_storageEntries.at(idx);
		paf::ui::ListItem *item = vis->GetListItem();
		if (item == NULL)
			return vis;

		if (entry.barGroup != CM_STORAGE_BAR_GROUP_NONE) {
			paf::intrusive_ptr<paf::graph::Surface> surf =
				s_storageCtx->plugin->GetTexture(s_storageBars[entry.barGroup].fgId);
			static_cast<filelist::BasicVisualizer *>(vis.get())->SetImageSurface(
				paf::IDParam(0xAB74DC79u), surf, -1);
		}

		paf::ui::Widget *label = item->FindChild(paf::IDParam(0x7BC210F3u), 0);
		if (label != NULL) {
			const wchar_t *str = s_storageCtx->plugin->GetString(entry.labelId);
			paf::wstring ws;
			if (str != NULL)
				ws.assign(str, sce_paf_wcslen(str));
			label->SetString(ws);
		}

		if (entry.barGroup != CM_STORAGE_BAR_GROUP_NONE) {
			paf::ui::Widget *sep = item->FindChild(paf::IDParam(0xD135EE78u), 0);
			if (sep != NULL) {
				sep->SetSize(paf::math::v4(840.0f, 5.0f, 0.0f, 0.0f),
					     NULL, 65540, 0, 0.0f, NULL, NULL);
				item->SetSize(paf::math::v4(840.0f, 85.0f, 0.0f, 0.0f),
					      NULL, 65540, 0, 0.0f, NULL, NULL);
				if (s_storageFileList != NULL) {
					s_storageFileList->SetSegmentLayoutType(
						1, paf::ui::ListView::LAYOUT_TYPE_LIST);
					s_storageFileList->SetCellSize(
						1, idx, paf::math::v4(840.0f, 85.0f, 0.0f, 0.0f));
				}
			}
		}

		paf::ui::Widget *btn = item->FindChild(paf::IDParam(0x4978DDFAu), 0);
		if (btn != NULL) {
			paf::math::v4 hitSize = btn->GetHitBoxSize(0);
			hitSize.set_x(960.0f);
			btn->SetHitBox(3, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), hitSize);
			btn->AddEventListener(0x10000008,
					      new paf::ui::EventCBListener(
						      cmOnStorageRowDecide,
						      reinterpret_cast<void *>(static_cast<uintptr_t>(idx))),
					      true);
			paf::ui::Widget *backBtn = g_cmHeaderScene->FindChild(paf::IDParam(0xA97AFCDAu), 0);
			if (backBtn != NULL)
				btn->SetFocusDirectionWidget(2, backBtn);
		}

		paf::ui::Widget *busy = item->FindChild(paf::IDParam(0x0C1E7E04u), 0);
		paf::ui::Widget *sizeText = item->FindChild(paf::IDParam(0x0DB7F752u), 0);
		if (busy != NULL && sizeText != NULL) {
			if (entry.loading) {
				busy->Show(0xFF, NULL, NULL, 0.0f);
				static_cast<paf::ui::BusyIndicator *>(busy)->Start();
				sizeText->Hide(0xFF, NULL, NULL, 0.0f);
			} else {
				static_cast<paf::ui::BusyIndicator *>(busy)->Stop();
				busy->Hide(0xFF, NULL, NULL, 0.0f);
				paf::wstring ws;
				if (entry.size != 0) {
					if (idx == static_cast<unsigned int>(s_extraRowCount + 16))
						shellSizeTextKb(&ws, static_cast<SceUInt32>(entry.size >> 10));
					else
						shellSizeText(&ws, entry.size);
				} else {
					ws.assign(L"-");
				}
				sizeText->SetString(ws);
				sizeText->Show(0xFF, NULL, NULL, 0.0f);
			}
		}
		return vis;
	}

	/* 0x8109a514 */
	virtual paf::math::v4 GetItemSize()
	{
		return paf::math::v4(80.0f, 80.0f, 80.0f, 80.0f);
	}
};

/* 0x8100535a */
void cmCreateStorageList(CmStorageListContext *ctx)
{
	s_storageCtx = ctx;
	s_storageBarsReady = false;
	s_extraRowCount = 0;
	s_storageTotalSize = 0;
	s_storageEntries.clear();

	for (int i = 0; i < 19; ++i) {
		if (i == 16 || i == 17)
			continue;
		CmStorageEntry entry;
		entry.barGroup = s_storageCategories[i].barGroup;
		entry.labelId = s_storageCategories[i].labelId;
		entry.size = 0;
		entry.loading = true;
		entry.cb = NULL;
		s_storageEntries.push_back(entry);
	}

	paf::intrusive_ptr<filelist::BasicSegmentSource> segSource(new filelist::BasicSegmentSource());
	paf::common::SharedPtr<filelist::NullVisualizerFactory> sumFactory(new CmStorageSummaryFactory());
	paf::intrusive_ptr<paf::ui::filelist::CellSource> sumCells(
		new filelist::NullCellSource(sumFactory, 1));
	paf::ui::filelist::SegmentListAccessor::OptionParam opt(
		static_cast<paf::ui::ListView::LayoutType>(0), NULL, true, false);
	segSource->InsertSegment(0, sumCells, opt);

	paf::common::SharedPtr<filelist::NullVisualizerFactory> catFactory(new CmStorageCategoryFactory());
	paf::intrusive_ptr<paf::ui::filelist::CellSource> catCells(
		new filelist::NullCellSource(catFactory, CM_STORAGE_BASE_CAT_COUNT));
	segSource->InsertSegment(1, catCells, opt);

	paf::IDParam listId;
	paf::ui::FileList *list = static_cast<paf::ui::FileList *>(
		ctx->plugin->CreateWidget(ctx->parent, "file_list", listId, paf::IDParam()));
	if (list != NULL) {
		list->SetPos(paf::math::v4(0.0f, -47.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
		list->SetSize(paf::math::v4(960.0f, 448.0f, 0.0f, 0.0f), NULL, 65540, 0, 0.0f, NULL, NULL);
		list->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f), NULL, 65537, 0, 0.0f, NULL, NULL);
		paf::intrusive_ptr<paf::ui::filelist::SegmentSource> baseSrc(segSource.get());
		list->SetSegmentSource(baseSrc);
		s_storageFileList = list;
	}
}

/* 0x81005a0c / 0x8100696a */
void cmDestroyStorageList(void)
{
	if (s_storageFileList != NULL) {
		s_storageFileList->DestroyWidget();
		s_storageFileList = NULL;
	}
}

/* 0x81005a2e */
void cmUpdateStorageBars(void)
{
	SceUInt64 groupSizes[CM_STORAGE_BAR_COUNT] = { 0 };
	int totalRows = s_extraRowCount + CM_STORAGE_BASE_CAT_COUNT;
	for (int i = 0; i < totalRows; ++i) {
		CmStorageEntry entry = s_storageEntries.at(i);
		if (entry.barGroup != CM_STORAGE_BAR_GROUP_NONE)
			groupSizes[entry.barGroup] = entry.size;
	}
	float widths[CM_STORAGE_BAR_COUNT];
	sce_paf_memset(widths, 0, sizeof(widths));
	cmComputeStorageBarWidths(s_storageTotalSize, groupSizes, widths, s_storageBarsReady);
	if (s_storageFileList == NULL)
		return;
	paf::ui::ListItem *item = s_storageFileList->GetListItem(0, 0);
	if (item == NULL)
		return;
	for (int i = 0; i < CM_STORAGE_BAR_COUNT; ++i) {
		paf::ui::Widget *bar = item->FindChild(s_storageBars[i].bgId, 0);
		if (bar != NULL) {
			paf::math::v4 size(widths[i], CM_STORAGE_BAR_HEIGHT, 0.0f, 0.0f);
			bar->SetSize(size, NULL, 65540, 0, 0.0f, NULL, NULL);
		}
	}
}

/* 0x81005bb8 */
void cmSetStorageTotalSize(SceUInt64 totalSize)
{
	s_storageTotalSize = totalSize;
	if (s_storageFileList == NULL)
		return;
	paf::ui::ListItem *item = s_storageFileList->GetListItem(0, 0);
	if (item == NULL)
		return;
	paf::ui::Widget *totalLabel = item->FindChild(paf::IDParam(0xCB7AB8DCu), 0);
	if (totalLabel != NULL) {
		paf::wstring ws;
		if (totalSize != 0)
			shellSizeTextKb(&ws, static_cast<SceUInt32>(totalSize >> 10));
		else
			ws.assign(L"0 GB");
		totalLabel->SetString(ws);
		ScePafWidget_44B22ACA(totalLabel, (paf::common::transition::Type)0, 200.0f, NULL, NULL);
	}
}

/* 0x81005cee */
void cmSetStorageCategorySize(unsigned int category, SceUInt64 size)
{
	unsigned int idx = category;
	if (category == 18)
		idx = static_cast<unsigned int>(s_extraRowCount + 16);
	s_storageEntries.at(idx).loading = false;
	s_storageEntries.at(idx).size = size;
	if (s_storageFileList == NULL)
		return;
	paf::ui::ListItem *item = s_storageFileList->GetListItem(1, idx);
	if (item == NULL)
		return;
	paf::ui::Widget *label = item->FindChild(paf::IDParam(0x7BC210F3u), 0);
	paf::ui::Widget *busy = item->FindChild(paf::IDParam(0x0C1E7E04u), 0);
	paf::ui::Widget *sizeText = item->FindChild(paf::IDParam(0x0DB7F752u), 0);
	if (label != NULL && busy != NULL && sizeText != NULL) {
		const wchar_t *str = s_storageCtx->plugin->GetString(s_storageEntries.at(idx).labelId);
		paf::wstring title;
		if (str != NULL)
			title.assign(str, sce_paf_wcslen(str));
		label->SetString(title);

		paf::wstring sizeWs;
		if (size != 0) {
			if (category == 18)
				shellSizeTextKb(&sizeWs, static_cast<SceUInt32>(size >> 10));
			else
				shellSizeText(&sizeWs, size);
		} else {
			sizeWs.assign(L"-");
		}
		static_cast<paf::ui::BusyIndicator *>(busy)->Stop();
		busy->Hide(0xFF, NULL, NULL, 0.0f);
		sizeText->SetString(sizeWs);
		ScePafWidget_44B22ACA(sizeText, (paf::common::transition::Type)0, 200.0f, NULL, NULL);
	}
}

/* 0x8100603e */
void cmInsertExtraStorageRows(SceUInt64 tvRecSize, SceUInt64 ebookSize)
{
	int inserted = 0;
	if (tvRecSize != 0) {
		s_extraRowCount = 1;
		inserted = 1;
		CmStorageEntry entry;
		entry.barGroup = s_storageCategories[16].barGroup;
		entry.labelId = s_storageCategories[16].labelId;
		entry.size = tvRecSize;
		entry.loading = false;
		entry.cb = NULL;
		s_storageEntries.insert(s_storageEntries.begin() + 16, entry);
		if (s_storageFileList != NULL)
			s_storageFileList->InsertCell(1, 15, 1);
		cmSetStorageCategorySize(16, tvRecSize);
	}
	if (ebookSize != 0) {
		++s_extraRowCount;
		CmStorageEntry entry;
		entry.barGroup = s_storageCategories[17].barGroup;
		entry.labelId = s_storageCategories[17].labelId;
		entry.size = ebookSize;
		entry.loading = true;
		entry.cb = NULL;
		if (inserted != 0) {
			s_storageEntries.insert(s_storageEntries.begin() + 17, entry);
			if (s_storageFileList != NULL)
				s_storageFileList->InsertCell(1, 16, 1);
			cmSetStorageCategorySize(17, ebookSize);
		} else {
			s_storageEntries.insert(s_storageEntries.begin() + 16, entry);
			if (s_storageFileList != NULL)
				s_storageFileList->InsertCell(1, 15, 1);
			cmSetStorageCategorySize(16, ebookSize);
		}
	}
}

/* 0x81006284 */
void cmSetStorageCategoryCallback(CmStorageItemCallback cb, unsigned int index)
{
	s_storageEntries.at(index).cb = cb;
}

/* 0x810062b2 */
void cmMarkStorageBarsReady(void)
{
	s_storageBarsReady = true;
}

/* 0x810062c0 */
float cmGetStorageListScrollY(void)
{
	if (s_storageFileList == NULL)
		return 0.0f;
	return s_storageFileList->GetViewFocusTarget().extract_y();
}

/* 0x81006302 */
void cmRestoreStorageListFocus(int cellIndex, float scrollY)
{
	if (s_storageFileList == NULL)
		return;
	s_storageFileList->Hide(0xFF, NULL, NULL, 0.0f);
	s_storageFileList->SetViewFocus(paf::math::v2(0.0f, scrollY), NULL, true, false);
	int count = s_storageFileList->GetGeneratedNum();
	for (int i = 0; i < count; ++i) {
		paf::ui::listview::ListPos pos = s_storageFileList->GetGeneratedPos(i);
		paf::ui::ListItem *item = s_storageFileList->GetListItem(pos.m_segment, pos.m_cell);
		if (item->GetCellIndex() == cellIndex) {
			paf::ui::Widget *btn = item->FindChild(paf::IDParam(0x4978DDFAu), 0);
			if (btn != NULL)
				btn->SetFocus(0);
			break;
		}
	}
	s_storageFileList->Show(0xFF, NULL, NULL, 0.0f);
}

/* ---- Backup / restore / delete list helpers (0x810040f8..0x8100535a, 0x8100696a) ---- */

#define CM_MAX_BACKUP_SLOTS	16

struct CmBackupSlot {
	SceUInt8 selected;
	char displayDate[0x80];
	char path[0xC0];
	SceUInt8 alignMeta[3];
	SceDateTime updated;
};

static CmBackupSlot s_backupSlots[CM_MAX_BACKUP_SLOTS];
static int s_backupSlotCount = 0;
static CmRestoreSelectionChangedCB s_restoreSelectionCB = NULL;
static CmDeleteSelectionChangedCB s_deleteSelectionCB = NULL;

/* 0x810040f8 */
int cmGetSelectedBackupFlags(SceUInt8 *outFlags, int count)
{
	if (count == 0)
		count = s_backupSlotCount;
	if (count <= 0)
		return 0;
	int selectedCount = 0;
	for (int i = 0; i < count; ++i) {
		SceUInt8 flag = s_backupSlots[i].selected;
		if (flag != 0)
			++selectedCount;
		if (outFlags != NULL)
			outFlags[i] = flag;
	}
	return selectedCount;
}

/* 0x810042f6 */
void cmReplaceNewlinesWithSpace(paf::string *str)
{
	if (str == NULL)
		return;
	size_t pos = str->find_first_of("\n", 0);
	while (pos != paf::string::npos) {
		(*str)[pos] = ' ';
		pos = str->find("\n", pos);
	}
}

/* 0x810043d2 */
const char *cmGetTitleKeyName(const int *index, const char **outName)
{
	const char *name;
	switch (*index) {
	case 0:  name = "TITLE_00"; break;
	case 1:  name = "TITLE_01"; break;
	case 2:  name = "TITLE_02"; break;
	case 3:  name = "TITLE_03"; break;
	case 4:  name = "TITLE_04"; break;
	case 5:  name = "TITLE_05"; break;
	case 6:  name = "TITLE_06"; break;
	case 7:  name = "TITLE_07"; break;
	case 8:  name = "TITLE_08"; break;
	case 9:  name = "TITLE_09"; break;
	case 10: name = "TITLE_10"; break;
	case 11: name = "TITLE_11"; break;
	case 12: name = "TITLE_12"; break;
	case 13: name = "TITLE_13"; break;
	case 14: name = "TITLE_14"; break;
	case 15: name = "TITLE_15"; break;
	case 16: name = "TITLE_16"; break;
	case 17: name = "TITLE_17"; break;
	case 18: name = "TITLE_18"; break;
	case 19: name = "TITLE_19"; break;
	default: name = "TITLE";    break;
	}
	if (outName != NULL)
		*outName = name;
	return name;
}

/* 0x810044da */
int cmLoadSfoFile(const char *path, CmSfoFile *outSfo)
{
	paf::LocalFileStat st;
	int err = paf::LocalFile::Getstat(path, &st);
	if (err < 0)
		return err;
	paf::common::SharedPtr<paf::File> file =
		paf::LocalFile::Open(path, SCE_O_RDONLY, 0, &err);
	if (err < 0)
		return err;
	outSfo->buffer = sce_paf_malloc(static_cast<size_t>(st.st_size));
	if (outSfo->buffer == NULL)
		return -1;
	outSfo->size = static_cast<SceUInt32>(st.st_size);
	err = file->Read(outSfo->buffer, outSfo->size);
	file->Close();
	if (err < 0)
		return err;
	err = sfoOpen(outSfo->buffer, outSfo->size, &outSfo->handle);
	if (err < 0)
		return err;
	return 0;
}

/* 0x8109870c */
static void cmRestoreItemSelectedCB(int32_t eventType, paf::ui::Handler *handler,
				    paf::ui::Event *event, void *userData)
{
	(void)eventType;
	(void)event;
	paf::ui::Widget *btn = static_cast<paf::ui::Widget *>(handler);
	int selectedIdx = static_cast<int>(reinterpret_cast<intptr_t>(userData));
	paf::ui::ListItem *srcItem = paf::ui::ListItem::GetListItem(btn);
	if (srcItem != NULL)
		srcItem->GetCellIndex();
	if (s_storageFileList != NULL) {
		int genNum = s_storageFileList->GetGeneratedNum();
		for (int i = 0; i < genNum; ++i) {
			paf::ui::listview::ListPos pos = s_storageFileList->GetGeneratedPos(i);
			paf::ui::ListItem *item =
				s_storageFileList->GetListItem(pos.m_segment, pos.m_cell);
			if (item == NULL)
				continue;
			paf::ui::Widget *rowBtn =
				item->FindChild(paf::IDParam(0x97F4FBD8u), 0);
			if (rowBtn == NULL)
				continue;
			if (rowBtn == btn) {
				paf::intrusive_ptr<paf::graph::Surface> check =
					s_storageCtx->plugin->GetTexture(
						paf::IDParam(0x7897906Du));
				rowBtn->SetTexture(check);
			} else {
				paf::intrusive_ptr<paf::graph::Surface> empty;
				rowBtn->SetTexture(empty);
			}
		}
	}
	for (int i = 0; i < CM_MAX_BACKUP_SLOTS; ++i)
		s_backupSlots[i].selected = (i == selectedIdx) ? 1 : 0;
	if (s_restoreSelectionCB != NULL)
		s_restoreSelectionCB(selectedIdx, 0);
}

class CmRestoreItemFactory : public filelist::NullVisualizerFactory {
public:
	/* 0x81098904 */
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent, int index)
	{
		paf::intrusive_ptr<filelist::BasicVisualizer> vis(
			new filelist::BasicVisualizer(parent, s_storageCtx->plugin,
						      paf::IDParam(0x7C53E9D9u),
						      paf::IDParam(0x63678FEEu)));
		if (vis.get() == NULL)
			return vis;
		CmBackupSlot *slot = &s_backupSlots[index];
		paf::string utf8(slot->displayDate);
		paf::wstring label;
		paf::common::Utf8ToUtf16(utf8, &label, 0);
		vis->SetText(paf::IDParam(0x2C2C001Fu), label, -1);

		paf::datetime::DateTime dt(slot->updated.year, slot->updated.month,
					   slot->updated.day, slot->updated.hour,
					   slot->updated.minute, slot->updated.second,
					   slot->updated.microsecond);
		wchar_t dateBuf[256];
		dt.Format(dateBuf, 256, L"%x", false);
		paf::wstring dateStr(dateBuf);
		vis->SetText(paf::IDParam(0xCFE7D89Bu), dateStr, -1);

		dt.Format(dateBuf, 256, L"%X", false);
		paf::wstring timeStr(dateBuf);
		vis->SetText(paf::IDParam(0x8C17F0DCu), timeStr, -1);

		paf::ui::ListItem *item = vis->GetListItem();
		if (item != NULL) {
			paf::ui::Widget *btn =
				item->FindChild(paf::IDParam(0x97F4FBD8u), 0);
			if (btn != NULL) {
				paf::math::v4 hitSize = btn->GetHitBoxSize(0);
				hitSize.set_x(960.0f);
				btn->SetHitBox(3, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), hitSize);
				btn->AddEventListener(
					0x10000008,
					new paf::ui::EventCBListener(
						cmRestoreItemSelectedCB,
						reinterpret_cast<void *>(static_cast<intptr_t>(index))),
					true);
			}
			item->SetTextAutoScrollTarget(paf::IDParam(0x97F4FBD8u));
			item->FindChild(paf::IDParam(0x2C2C001Fu), 0);
			if (slot->selected != 0 && btn != NULL) {
				paf::intrusive_ptr<paf::graph::Surface> check =
					s_storageCtx->plugin->GetTexture(
						paf::IDParam(0x7897906Du));
				btn->SetTexture(check);
			}
		}
		return vis;
	}

	/* 0x81098fa0 */
	virtual paf::math::v4 GetItemSize()
	{
		return paf::math::v4(70.0f, 70.0f, 70.0f, 70.0f);
	}
};

/* 0x810047bc */
void cmCreateRestoreFileList(CmRestoreSelectionChangedCB cb)
{
	s_restoreSelectionCB = cb;
	CmStorageListContext *ctx = s_storageCtx;
	paf::intrusive_ptr<filelist::BasicSegmentSource> segSource(
		new filelist::BasicSegmentSource());
	paf::common::SharedPtr<filelist::NullVisualizerFactory> factory(
		new CmRestoreItemFactory());
	paf::intrusive_ptr<paf::ui::filelist::CellSource> cells(
		new filelist::NullCellSource(factory, s_backupSlotCount));
	paf::ui::filelist::SegmentListAccessor::OptionParam opt(
		static_cast<paf::ui::ListView::LayoutType>(0), NULL, true, false);
	segSource->InsertSegment(0, cells, opt);

	paf::string idStr = cmFurlMakeListId(ctx);
	paf::ui::FileList *list = static_cast<paf::ui::FileList *>(
		ctx->plugin->CreateWidget(ctx->parent, "file_list",
					  paf::IDParam(idStr), paf::IDParam()));
	if (list != NULL) {
		list->SetAlign(list->m_align_x, 1, list->m_align_z, NULL);
		list->SetPos(paf::math::v4(0.0f, 64.0f, 0.0f, 0.0f), NULL,
			     0x10000, 0, 0.0f, NULL, NULL);
		paf::math::v4 size(960.0f, 320.0f, 0.0f, 0.0f);
		float textH = 0.0f;
		cmMeasureWrappedTextHeight(ctx->plugin, ctx->parent,
					   0xDAEA8DC8u, 0x659237E2u, &textH);
		if (textH > 0.0f)
			size.set_y(544.0f - (textH + 204.0f));
		list->SetSize(size, NULL, 65540, 0, 0.0f, NULL, NULL);
		list->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL,
			       65537, 0, 0.0f, NULL, NULL);
		list->SetSegmentLayoutType(0, static_cast<paf::ui::ListView::LayoutType>(1));
		paf::intrusive_ptr<paf::ui::filelist::SegmentSource> baseSrc(segSource.get());
		list->SetSegmentSource(baseSrc);
		s_storageFileList = list;
		cmFurlPush(ctx, list);
	}
}

/* 0x81004c80 */
void cmDestroyRestoreFileList(void)
{
	if (s_storageFileList != NULL) {
		s_storageFileList->DestroyWidget();
		s_storageFileList = NULL;
	}
}

/* 0x81004ca2 */
int cmGetFirstSelectedBackup(char *outName, int bufSize)
{
	for (int i = 0; i < CM_MAX_BACKUP_SLOTS; ++i) {
		if (s_backupSlots[i].selected != 0) {
			if (outName != NULL)
				sce_paf_snprintf(outName, bufSize - 1, "%s",
						 s_backupSlots[i].displayDate);
			return i;
		}
	}
	return -1;
}

/* 0x81004ce8 */
void cmSetBackupSlot(int index, const char *path, SceDateTime updated, int count)
{
	sce_paf_memset(&s_backupSlots[index], 0, sizeof(CmBackupSlot));
	sce_paf_strncpy(s_backupSlots[index].path, path, sizeof(s_backupSlots[index].path));
	s_backupSlots[index].updated = updated;
	s_backupSlotCount = count;
}

/* 0x810052f4 */
void cmSetDeleteBackupSlot(int index, const char *path, SceDateTime updated, int count)
{
	sce_paf_memset(&s_backupSlots[index], 0, sizeof(CmBackupSlot));
	sce_paf_strncpy(s_backupSlots[index].path, path, sizeof(s_backupSlots[index].path));
	s_backupSlots[index].updated = updated;
	s_backupSlotCount = count;
}

static void cmUpdateDeleteSelectionCount(void)
{
	int count = 0;
	for (int i = 0; i < s_backupSlotCount; ++i) {
		if (s_backupSlots[i].selected != 0)
			++count;
	}
	if (s_deleteSelectionCB != NULL)
		s_deleteSelectionCB(count);
}

/* 0x81098fd4 */
static void cmDeleteItemCheckCB(int32_t eventType, paf::ui::Handler *handler,
				paf::ui::Event *event, void *userData)
{
	(void)eventType;
	(void)event;
	(void)userData;
	paf::ui::StateButtonBase *cb = static_cast<paf::ui::StateButtonBase *>(handler);
	bool checked = cb->IsChecked();
	paf::ui::ListItem *item = paf::ui::ListItem::GetListItem(cb);
	if (s_storageFileList != NULL && item != NULL) {
		s_storageFileList->GetGeneratedNum();
		int idx = item->GetCellIndex();
		s_backupSlots[idx].selected = checked ? 1 : 0;
		cmUpdateDeleteSelectionCount();
	}
}

/* 0x81099050 */
static void cmDeleteItemBtnCB(int32_t eventType, paf::ui::Handler *handler,
			      paf::ui::Event *event, void *userData)
{
	(void)eventType;
	(void)event;
	(void)userData;
	paf::ui::Widget *row = static_cast<paf::ui::Widget *>(handler);
	if (row == NULL)
		return;
	paf::ui::Widget *cbWidget = row->FindChild(paf::IDParam(0x8E0644A8u), 0);
	if (cbWidget == NULL)
		return;
	paf::ui::StateButtonBase *cb = static_cast<paf::ui::StateButtonBase *>(cbWidget);
	bool wasChecked = cb->IsChecked();
	paf::Framework *fw = paf::Framework::Instance();
	if (fw != NULL)
		fw->PlayCommonSE(wasChecked ? 2 : 1, 1.0f, false);
	cb->SetCheck(!wasChecked, -0.1f, false);
	bool checked = cb->IsChecked();
	paf::ui::ListItem *item = paf::ui::ListItem::GetListItem(cb);
	if (s_storageFileList != NULL && item != NULL) {
		s_storageFileList->GetGeneratedNum();
		int idx = item->GetCellIndex();
		s_backupSlots[idx].selected = checked ? 1 : 0;
		cmUpdateDeleteSelectionCount();
	}
}

class CmDeleteItemFactory : public filelist::NullVisualizerFactory {
public:
	/* 0x81099198 */
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent, int index)
	{
		paf::intrusive_ptr<filelist::BasicVisualizer> vis(
			new filelist::BasicVisualizer(parent, s_storageCtx->plugin,
						      paf::IDParam(0xAF5404F1u),
						      paf::IDParam(0x63678FEEu)));
		if (vis.get() == NULL)
			return vis;
		CmBackupSlot *slot = &s_backupSlots[index];
		paf::string utf8(slot->displayDate);
		paf::wstring label;
		paf::common::Utf8ToUtf16(utf8, &label, 0);
		vis->SetText(paf::IDParam(0xB8CD386Eu), label, -1);

		paf::datetime::DateTime dt(slot->updated.year, slot->updated.month,
					   slot->updated.day, slot->updated.hour,
					   slot->updated.minute, slot->updated.second,
					   slot->updated.microsecond);
		wchar_t dateBuf[256];
		dt.Format(dateBuf, 256, L"%x", false);
		paf::wstring dateStr(dateBuf);
		vis->SetText(paf::IDParam(0x42290D72u), dateStr, -1);

		dt.Format(dateBuf, 256, L"%X", false);
		paf::wstring timeStr(dateBuf);
		vis->SetText(paf::IDParam(0x3666913Bu), timeStr, -1);

		paf::ui::ListItem *item = vis->GetListItem();
		if (item != NULL) {
			paf::ui::Widget *btn =
				item->FindChild(paf::IDParam(0x4C40FD2Eu), 0);
			if (btn != NULL) {
				paf::math::v4 hitSize = btn->GetHitBoxSize(0);
				hitSize.set_x(960.0f);
				btn->SetHitBox(3, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), hitSize);
				btn->AddEventListener(
					0x10000008,
					new paf::ui::EventCBListener(
						cmDeleteItemBtnCB,
						reinterpret_cast<void *>(static_cast<intptr_t>(index))),
					true);
			}
			item->SetTextAutoScrollTarget(paf::IDParam(0x4C40FD2Eu));
			paf::ui::Widget *cbWidget =
				item->FindChild(paf::IDParam(0x8E0644A8u), 0);
			if (cbWidget != NULL &&
			    cbWidget->IsInherit(paf::ui::StateButtonBase::TypeName())) {
				paf::ui::StateButtonBase *cb =
					static_cast<paf::ui::StateButtonBase *>(cbWidget);
				cb->AddEventListener(
					0x10000008,
					new paf::ui::EventCBListener(
						cmDeleteItemCheckCB,
						reinterpret_cast<void *>(static_cast<intptr_t>(index))),
					true);
				cb->SetCheck(false, -0.1f, false);
				if (slot->selected != 0)
					cb->SetCheck(true, -0.1f, false);
			}
		}
		return vis;
	}

	/* 0x81099834 */
	virtual paf::math::v4 GetItemSize()
	{
		return paf::math::v4(70.0f, 70.0f, 70.0f, 70.0f);
	}
};

/* 0x81004d4e */
void cmCreateDeleteFileList(CmDeleteSelectionChangedCB cb)
{
	s_deleteSelectionCB = cb;
	CmStorageListContext *ctx = s_storageCtx;
	paf::intrusive_ptr<filelist::BasicSegmentSource> segSource(
		new filelist::BasicSegmentSource());
	paf::common::SharedPtr<filelist::NullVisualizerFactory> factory(
		new CmDeleteItemFactory());
	paf::intrusive_ptr<paf::ui::filelist::CellSource> cells(
		new filelist::NullCellSource(factory, s_backupSlotCount));
	paf::ui::filelist::SegmentListAccessor::OptionParam opt(
		static_cast<paf::ui::ListView::LayoutType>(0), NULL, true, false);
	segSource->InsertSegment(0, cells, opt);

	paf::string idStr = cmFurlMakeListId(ctx);
	paf::ui::FileList *list = static_cast<paf::ui::FileList *>(
		ctx->plugin->CreateWidget(ctx->parent, "file_list",
					  paf::IDParam(idStr), paf::IDParam()));
	if (list != NULL) {
		list->SetPos(paf::math::v4(0.0f, -16.0f, 0.0f, 0.0f), NULL,
			     0x10000, 0, 0.0f, NULL, NULL);
		list->SetSize(paf::math::v4(960.0f, 384.0f, 0.0f, 0.0f), NULL,
			      65540, 0, 0.0f, NULL, NULL);
		list->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL,
			       65537, 0, 0.0f, NULL, NULL);
		paf::intrusive_ptr<paf::ui::filelist::SegmentSource> baseSrc(segSource.get());
		list->SetSegmentSource(baseSrc);
		s_storageFileList = list;
		cmFurlPush(ctx, list);
	}
}

/* 0x8100516c */
void cmDestroyDeleteFileList(void)
{
	if (s_storageFileList != NULL) {
		s_storageFileList->DestroyWidget();
		s_storageFileList = NULL;
	}
}

/* 0x8100518e */
int cmSetAllDeleteChecked(bool checked)
{
	for (int i = 0; i < s_backupSlotCount; ++i)
		s_backupSlots[i].selected = checked ? 1 : 0;
	if (s_storageFileList != NULL) {
		int genNum = s_storageFileList->GetGeneratedNum();
		for (int i = 0; i < genNum; ++i) {
			paf::ui::listview::ListPos pos = s_storageFileList->GetGeneratedPos(i);
			paf::ui::ListItem *item = s_storageFileList->GetListItem(pos.m_segment, pos.m_cell);
			paf::ui::Widget *cbWidget = item->FindChild(paf::IDParam(0x8E0644A8u), 0);
			if (cbWidget != NULL && cbWidget->IsInherit(paf::ui::StateButtonBase::TypeName())) {
				paf::ui::StateButtonBase *cb =
					static_cast<paf::ui::StateButtonBase *>(cbWidget);
				cb->SetCheck(checked, -0.1f, false);
			}
		}
	}
	if (s_deleteSelectionCB != NULL)
		s_deleteSelectionCB(checked ? s_backupSlotCount : 0);
	return s_backupSlotCount;
}

class CmIconDecodeJob;

class CmRestoreErrorVisualizer : public filelist::BasicVisualizer {
public:
	CmRestoreErrorVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
				 const paf::IDParam &templateId, const paf::IDParam &itemId,
				 const paf::string &titleId, int language)
		: filelist::BasicVisualizer(parent, plugin, templateId, itemId),
		  m_titleId(titleId),
		  m_language(language)
	{
	}

	/* 0x8109ad20 / 0x8109adcc */
	virtual ~CmRestoreErrorVisualizer()
	{
		if (m_iconJob.get() != NULL)
			m_iconJob->Cancel();
	}

	paf::string m_titleId;
	int m_language;
	paf::common::SharedPtr<paf::job::JobItem> m_iconJob;
};

class CmIconDecodeJob : public paf::job::JobItem {
public:
	typedef void (*DoneCallback)(int result, CmIconDecodeJob *job,
				     CmRestoreErrorVisualizer *vis);

	CmIconDecodeJob(const paf::string &titleId, int language, paf::Plugin *plugin,
			DoneCallback cb, CmRestoreErrorVisualizer *vis)
		: paf::job::JobItem("Job_IconDecode", NULL),
		  m_titleId(titleId),
		  m_language(language),
		  m_plugin(plugin),
		  m_onDone(cb),
		  m_vis(vis),
		  m_title(titleId)
	{
		paf::intrusive_ptr<paf::graph::Surface> defTex =
			m_plugin->GetTexture(paf::IDParam(0x0F4F8E7Au));
		m_icon = defTex;
	}

	/* 0x8109a524 / 0x8109a57c */
	virtual ~CmIconDecodeJob()
	{
	}

	/* 0x8109a5d8 */
	virtual int Run()
	{
		if (IsCanceled())
			return -1;

		char mountPoint[16];
		sceClibMemset(mountPoint, 0, sizeof(mountPoint));
		if (!IsCanceled() &&
		    sceAppMgrAppDataMountById(110, m_titleId.c_str(), mountPoint) < 0)
			return 0;

		if (!IsCanceled() && !IsCanceled()) {
			paf::string sfoPath = paf::string(mountPoint) + "param.sfo";
			CmSfoFile sfo;
			sceClibMemset(&sfo, 0, sizeof(sfo));
			if (cmLoadSfoFile(sfoPath.c_str(), &sfo) >= 0) {
				if (!IsCanceled()) {
					const char *key = NULL;
					cmGetTitleKeyName(&m_language, &key);
					const char *value = NULL;
					void *param = NULL;
					SceSize len = 0;
					SceSize maxLen = 0;
					const char *foundKey = NULL;
					if (sfoFindParam(sfo.handle, key, &param) < 0 ||
					    sfoGetParamInfo(sfo.handle, param, &foundKey,
							    &len, &maxLen) < 0 ||
					    maxLen < len ||
					    sfoGetParamValue(sfo.handle, param,
							     reinterpret_cast<const void **>(&value)) < 0) {
						if (m_language != -1) {
							int defaultLang = -1;
							cmGetTitleKeyName(&defaultLang, &key);
							if (sfoFindParam(sfo.handle, key, &param) >= 0 &&
							    sfoGetParamInfo(sfo.handle, param, &foundKey,
									    &len, &maxLen) >= 0 &&
							    maxLen >= len) {
								sfoGetParamValue(
									sfo.handle, param,
									reinterpret_cast<const void **>(&value));
							}
						}
					}
					if (value != NULL)
						m_title.assign(value, sce_paf_strlen(value));
				}
				sfoClose(sfo.handle);
				sce_paf_free(sfo.buffer);
				sfo.buffer = NULL;
				sfo.size = 0;
			} else if (sfo.buffer != NULL) {
				sce_paf_free(sfo.buffer);
			}
			if (m_title.size() != 0)
				cmReplaceNewlinesWithSpace(&m_title);
		}

		if (!IsCanceled() && !IsCanceled() && mountPoint[0] != '\0') {
			paf::string iconPath = paf::string(mountPoint) + "icon0.png";
			int err = 0;
			paf::common::SharedPtr<paf::File> file =
				paf::LocalFile::Open(iconPath.c_str(), SCE_O_RDONLY, 0, &err);
			if (err >= 0) {
				if (!IsCanceled()) {
					paf::graph::Surface::LoadOption opt;
					paf::intrusive_ptr<paf::graph::Surface> surf =
						paf::graph::Surface::Load(
							m_vis->m_surfacePool, file, &opt);
					m_icon = surf;
				}
				file->Close();
			}
		}

		if (mountPoint[0] != '\0')
			sceAppMgrUmount(mountPoint);
		return 0;
	}

	/* 0x8109ad00 */
	virtual void Finish(int result)
	{
		if (!IsCanceled() && m_onDone != NULL)
			m_onDone(result, this, m_vis);
	}

	paf::string m_titleId;
	int m_language;
	paf::Plugin *m_plugin;
	DoneCallback m_onDone;
	CmRestoreErrorVisualizer *m_vis;
	paf::string m_title;
	paf::intrusive_ptr<paf::graph::Surface> m_icon;
};

/* 0x8109ae7c */
static void cmOnIconDecodeDone(int result, CmIconDecodeJob *job,
			       CmRestoreErrorVisualizer *vis)
{
	if (result < 0 || vis == NULL || job == NULL)
		return;

	paf::string title(job->m_title);
	paf::intrusive_ptr<paf::graph::Surface> icon(job->m_icon);

	paf::ui::ListItem *item = vis->GetListItem();
	if (item == NULL)
		return;

	paf::ui::Widget *iconWidget = item->FindChild(paf::IDParam(0x86D9B2B3u), 0);
	if (iconWidget != NULL &&
	    iconWidget->IsInherit(paf::ui::AppIconSimple::TypeName())) {
		paf::ui::AppIconSimple *appIcon =
			static_cast<paf::ui::AppIconSimple *>(iconWidget);
		appIcon->SetTexture(icon, 0, 0);
		ScePafWidget_44B22ACA(appIcon, static_cast<paf::common::transition::Type>(0),
				      350.0f, NULL, NULL);
	}

	paf::ui::Widget *textWidget = item->FindChild(paf::IDParam(0x76691C6Au), 0);
	if (textWidget != NULL && textWidget->IsInherit(paf::ui::Text::TypeName())) {
		paf::ui::Text *text = static_cast<paf::ui::Text *>(textWidget);
		paf::wstring wideTitle;
		paf::common::Utf8ToUtf16(title, &wideTitle, 8);
		text->SetString(wideTitle);
		text->Show(0xFF, NULL, NULL, 0.0f);
	}
}

class CmRestoreErrorItemFactory : public filelist::NullVisualizerFactory {
public:
	CmRestoreErrorItemFactory(int language, const paf::vector<paf::string> &titleIds)
		: m_language(language),
		  m_titleIds(titleIds)
	{
	}

	/* 0x8109b260 / 0x8109b2d8 */
	virtual ~CmRestoreErrorItemFactory()
	{
	}

	/* 0x8109b354 */
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent, int index)
	{
		paf::intrusive_ptr<CmRestoreErrorVisualizer> vis(
			new CmRestoreErrorVisualizer(parent, s_storageCtx->plugin,
						     paf::IDParam(0xF3415F76u),
						     paf::IDParam(0x83459E96u),
						     m_titleIds.at(index), m_language));
		if (vis.get() == NULL)
			return paf::intrusive_ptr<paf::ui::filelist::Visualizer>();

		paf::ui::ListItem *item = vis->GetListItem();
		if (item != NULL) {
			paf::ui::Widget *iconWidget =
				item->FindChild(paf::IDParam(0x86D9B2B3u), 0);
			if (iconWidget != NULL)
				iconWidget->Hide(0xFF, NULL, NULL, 0.0f);
			paf::ui::Widget *textWidget =
				item->FindChild(paf::IDParam(0x76691C6Au), 0);
			if (textWidget != NULL)
				textWidget->Hide(0xFF, NULL, NULL, 0.0f);
		}

		if (paf::job::JobQueue::default_queue != NULL) {
			paf::common::SharedPtr<paf::job::JobItem> job(
				new CmIconDecodeJob(vis->m_titleId, vis->m_language,
						    vis->m_plugin, cmOnIconDecodeDone,
						    vis.get()));
			vis->m_iconJob = job;
			paf::job::JobQueue::default_queue->Enqueue(vis->m_iconJob);
		}
		return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(vis.get());
	}

	/* 0x8109b84c */
	virtual paf::math::v4 GetItemSize()
	{
		return paf::math::v4(74.0f, 74.0f, 74.0f, 74.0f);
	}

	int m_language;
	paf::vector<paf::string> m_titleIds;
};

/* 0x81006496 */
void cmCreateRestoreErrorFileList(const paf::vector<paf::string> *titleIds)
{
	int language = 0;
	if (sceRegMgrGetKeyInt("/CONFIG/SYSTEM", "language", &language) < 0)
		language = -1;

	CmStorageListContext *ctx = s_storageCtx;
	paf::intrusive_ptr<filelist::BasicSegmentSource> segSource(
		new filelist::BasicSegmentSource());
	paf::common::SharedPtr<filelist::NullVisualizerFactory> factory(
		new CmRestoreErrorItemFactory(language, *titleIds));
	paf::intrusive_ptr<paf::ui::filelist::CellSource> cells(
		new filelist::NullCellSource(factory, titleIds->size()));
	paf::ui::filelist::SegmentListAccessor::OptionParam opt(
		static_cast<paf::ui::ListView::LayoutType>(0), NULL, true, false);
	segSource->InsertSegment(0, cells, opt);

	paf::string idStr = cmFurlMakeListId(ctx);
	paf::ui::FileList *list = static_cast<paf::ui::FileList *>(
		ctx->plugin->CreateWidget(ctx->parent, "file_list",
					  paf::IDParam(idStr), paf::IDParam()));
	if (list != NULL) {
		s_storageFileList = list;
		list->SetAlign(list->m_align_x, 1, list->m_align_z, NULL);
		paf::math::v4 size(780.0f, 240.0f, 0.0f, 0.0f);
		float textH = 0.0f;
		cmMeasureWrappedTextHeight(ctx->plugin, ctx->parent,
					   0xDAEA8DC8u, 0xE1B8E5D3u, &textH);
		if (textH > 0.0f)
			size.set_y(544.0f - (textH + 204.0f));
		list->SetSize(size, NULL, 65540, 0, 0.0f, NULL, NULL);
		list->SetPos(paf::math::v4(0.0f, 64.0f, 0.0f, 0.0f), NULL,
			     0x10000, 0, 0.0f, NULL, NULL);
		list->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL,
			       65537, 0, 0.0f, NULL, NULL);
		list->SetGenerateMargin(paf::math::v2(74.0f, 74.0f));
		list->SetSegmentLayoutType(0, static_cast<paf::ui::ListView::LayoutType>(1));
		paf::intrusive_ptr<paf::ui::filelist::SegmentSource> baseSrc(segSource.get());
		list->SetSegmentSource(baseSrc);
		cmFurlPush(ctx, list);
	}
}

/* 0x8100696a */
void cmDestroyBackupFileList(void)
{
	if (s_storageFileList != NULL) {
		s_storageFileList->DestroyWidget();
		s_storageFileList = NULL;
	}
}
