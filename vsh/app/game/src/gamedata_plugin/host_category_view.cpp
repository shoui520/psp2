#include "vmc_views.h"
#include "host_export_view.h"
#include "host_import_view.h"
#include "gamedata_plugin.h"

#include <string.h>
#include <std/vector>
#include <job/job.h>
#include <graphics/text/text_layout.h>
#include <graphics/drawobj/text_obj.h>
#include <graphics/text/text_style.h>
#include <widget/w_button.h>
#include <widget/w_list_view.h>
#include <widget/w_scroll_view_base.h>
#include <livespace_db/lsdb_keys.h>

void gamedataSetHostPageHeader(const paf::wstring &title);
void gamedataClearHostScanState(int32_t flags);
void gamedataPlayCommonSE(int32_t seId);
int32_t gamedataGetHostDirection(void);
bool gamedataIsHostTransferMode(void);
bool gamedataIsHostUsbMode(void);
paf::string gamedataFurlMakeListId(GameDataFurlManager *mgr);
void gamedataFurlSetTitleWidget(GameDataFurlManager *mgr, paf::ui::Widget *widget);

#include "gamedata_jobs.h"

extern paf::job::JobQueue *g_jobQueue;
void gamedataShowHostStatusBar(paf::ui::Widget *widget);

class PlusBackupView {
public:
	static PlusBackupView *GetInstance();
	void Open(int32_t mode);
	void Close();
};

extern PlusBackupView *g_plusBackupView;

static const uint32_t kHashPageContainer = 0xB590A21Fu;
static const uint32_t kHashBackButtonPage = 0x5FC861D1u;
static const uint32_t kHashBackButtonWidget = 0xA5E6544Eu;
static const uint32_t kHashTitleVitaSub = 0x727A2558u;
static const uint32_t kHashTitlePspSub = 0x104C1034u;
static const uint32_t kHashTitlePs1Sub = 0x91F7CB28u;
static const uint32_t kHashTitleHostTransfer = 0xD1B68A06u;
static const uint32_t kHashTitleHostUsb = 0x99118D6Fu;
static const uint32_t kHashTitleHostWifi = 0x3AB23104u;
static const uint32_t kHashTemplateSection = 0x6F903A97u;
static const uint32_t kHashTemplateItem = 0x8A41C571u;
static const uint32_t kHashListItemId = 0x73CFE0D0u;
static const uint32_t kHashBgTexture = 0xC0FBEEC9u;
static const uint32_t kHashSectionIcon = 0x523C60EFu;
static const uint32_t kHashSectionTexHost = 0x7B8567D9u;
static const uint32_t kHashSectionTexDevice = 0x2F54F9B9u;
static const uint32_t kHashSectionText = 0xE43249F9u;
static const uint32_t kHashItemButton = 0x7C7AC910u;

struct HostCategoryItem {
	typedef void (*ActionHandler)(int32_t actionId);

	paf::IDParam labelId;
	int32_t actionId;
	ActionHandler handler;
};
typedef char HostCategoryItemSize[sizeof(HostCategoryItem) == 0x18 ? 1 : -1];

PAF_VECTOR_NOINLINE_PUSH_BACK(HostCategoryItem, paf::allocator<HostCategoryItem>)
PAF_VECTOR_NOINLINE_ASSIGN(HostCategoryItem)

void gamedataOpenExportCategory(int32_t category);
void gamedataOpenImportCategory(int32_t category);

bool g_hostDeleteMode = false;

static HostCategoryItem s_exportCategories[8] = {
	{ paf::IDParam(0x7DE9F28Bu), 17, NULL },
	{ paf::IDParam(0x0F0773B2u), 4, gamedataOpenExportCategory },
	{ paf::IDParam(0xA1ED4E68u), 5, gamedataOpenExportCategory },
	{ paf::IDParam(0xCF99C5ACu), 7, gamedataOpenExportCategory },
	{ paf::IDParam(0x7AB26F9Au), 10, gamedataOpenExportCategory },
	{ paf::IDParam(0xDEBE0CFEu), 17, NULL },
	{ paf::IDParam(0xA1ED4E68u), 6, gamedataOpenExportCategory },
	{ paf::IDParam(0xCF99C5ACu), 9, gamedataOpenExportCategory },
};

static HostCategoryItem s_importCategories[8] = {
	{ paf::IDParam(0x7DE9F28Bu), 17, NULL },
	{ paf::IDParam(0x0F0773B2u), 0, gamedataOpenImportCategory },
	{ paf::IDParam(0xA1ED4E68u), 1, gamedataOpenImportCategory },
	{ paf::IDParam(0xCF99C5ACu), 2, gamedataOpenImportCategory },
	{ paf::IDParam(0x7AB26F9Au), 10, gamedataOpenImportCategory },
	{ paf::IDParam(0xDEBE0CFEu), 17, NULL },
	{ paf::IDParam(0xA1ED4E68u), 6, gamedataOpenImportCategory },
	{ paf::IDParam(0xCF99C5ACu), 9, gamedataOpenImportCategory },
};

static HostCategoryItem s_importVitaSub[2] = {
	{ paf::IDParam(0x45FC6EF9u), 13, gamedataOpenImportCategory },
	{ paf::IDParam(0xA67B438Cu), 4, gamedataOpenImportCategory },
};

static HostCategoryItem s_importPspSub[2] = {
	{ paf::IDParam(0x45FC6EF9u), 14, gamedataOpenImportCategory },
	{ paf::IDParam(0xA67B438Cu), 5, gamedataOpenImportCategory },
};

static HostCategoryItem s_importPs1Sub[2] = {
	{ paf::IDParam(0x45FC6EF9u), 15, gamedataOpenImportCategory },
	{ paf::IDParam(0xA67B438Cu), 7, gamedataOpenImportCategory },
};

class HostCategoryVisualizerFactory : public filelist::NullVisualizerFactory {
public:
	explicit HostCategoryVisualizerFactory(paf::vector<HostCategoryItem> items)
	{
		m_items = items;
	}

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent, SceInt32 index)
	{
		uint32_t tmplHash = kHashTemplateItem;
		if (m_items[index].actionId == 17)
			tmplHash = kHashTemplateSection;
		paf::IDParam tmplId(tmplHash);

		paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis(
			new filelist::BasicVisualizer(parent, g_furlMgr->plugin, tmplId,
						      paf::IDParam(kHashListItemId)));
		if (vis.get() == NULL)
			return vis;

		paf::ui::ListItem *root = vis->GetListItem();
		if (root == NULL)
			return vis;

		paf::intrusive_ptr<paf::graph::Surface> bgTex =
			g_furlMgr->plugin->GetTexture(paf::IDParam(kHashBgTexture));
		root->SetTexture(bgTex, 0, 0);

		if (m_items[index].actionId == 17) {
			paf::ui::Widget *iconWidget =
				root->FindChild(paf::IDParam(kHashSectionIcon), 0);
			if (iconWidget != NULL) {
				if (gamedataIsHostTransferMode() &&
				    gamedataGetHostDirection() == 0) {
					paf::intrusive_ptr<paf::graph::Surface> tex =
						g_plugin->GetTexture(
							paf::IDParam(kHashSectionTexHost));
					iconWidget->SetTexture(tex);
				} else {
					paf::intrusive_ptr<paf::graph::Surface> tex =
						g_plugin->GetTexture(
							paf::IDParam(kHashSectionTexDevice));
					iconWidget->SetTexture(tex);
				}

				paf::ui::Widget *textWidget =
					root->FindChild(paf::IDParam(kHashSectionText), 0);
				if (textWidget != NULL) {
					paf::wstring label(
						g_plugin->GetString(m_items[index].labelId));
					textWidget->SetString(label);
				}
			}
		} else {
			filelist::BasicVisualizer *basicVis =
				static_cast<filelist::BasicVisualizer *>(vis.get());
			paf::wstring label(g_furlMgr->plugin->GetString(m_items[index].labelId));
			basicVis->SetText(paf::IDParam(kHashItemButton), label, -1);
			basicVis->AddChildEventCallback(
				paf::IDParam(kHashItemButton), 0x10000008, OnItemButtonDecide,
				&m_items[index]);

			paf::intrusive_ptr<paf::graph::Surface> itemBg =
				g_furlMgr->plugin->GetTexture(paf::IDParam(kHashBgTexture));
			root->SetTexture(itemBg, 0, 0);

			paf::ui::Widget *btn = NULL;
			if (root->FindChild(paf::IDParam(kHashItemButton), 0) != NULL) {
				paf::ui::Widget *chk =
					root->FindChild(paf::IDParam(kHashItemButton), 0);
				if (chk->IsInherit(paf::ui::Button::TypeName()))
					btn = root->FindChild(paf::IDParam(kHashItemButton), 0);
			}
			if (btn != NULL) {
				btn->SetHitBox(1, paf::math::v4(300.0f, 0.0f, 0.0f, 0.0f),
					       paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));

				paf::graph::TextStyle style;
				paf::graph::TextObj *textObj = NULL;
				if (btn->GetDrawObj(1) != NULL) {
					paf::graph::DrawObj *drawObj = btn->GetDrawObj(1);
					if (drawObj->IsInherit(paf::graph::TextObj::DrawObjType())) {
						textObj = static_cast<paf::graph::TextObj *>(
							btn->GetDrawObj(1));
						if (textObj != NULL)
							textObj->GetStyle(0, style);
					}
				}

				float btnWidth = btn->GetSize(0)->extract_x();
				float fontSize = 28.0f;
				float textWidth = 0.0f;
				paf::graph::TextLayout *layout =
					new paf::graph::TextLayout(NULL, NULL);
				if (layout != NULL) {
					layout->SetStyle(0, 0, style);
					layout->SetStyleAttribute(
						static_cast<paf::graph::TextStyleAttribute>(1), 0,
						0, 28.0f);
					layout->SetString(paf::wstring(
						g_plugin->GetString(m_items[index].labelId)));
					layout->Update(NULL, NULL, NULL);
					paf::math::v2 bounds;
					layout->GetBounds(bounds);
					textWidth = bounds.extract_x();
					delete layout;
				}
				if (btnWidth < textWidth)
					fontSize = 24.0f;
				if (textObj != NULL) {
					textObj->SetStyleAttribute(
						static_cast<paf::graph::TextStyleAttribute>(1), 0,
						0, fontSize);
				}
			}
		}

		return vis;
	}

	virtual paf::math::v4 GetCellSize(void)
	{
		return paf::math::v4(70.0f, 70.0f, 70.0f, 70.0f);
	}

	virtual ~HostCategoryVisualizerFactory() {}

	static void OnItemButtonDecide(int32_t type, paf::ui::Handler *handler,
				       paf::ui::Event *event, void *userData)
	{
		(void)type;
		(void)handler;
		(void)event;
		const HostCategoryItem *item = static_cast<const HostCategoryItem *>(userData);
		item->handler(item->actionId);
		gamedataPlayCommonSE(0);
	}

	paf::vector<HostCategoryItem> m_items;
};

static void OnHostCategoryPageActive(int32_t type, paf::ui::Handler *handler,
				     paf::ui::Event *event, void *userData);

void gamedataStartHostScanJob(int32_t direction, int32_t category, bool isDeleteMode)
{
	gamedataShowHostStatusBar(NULL);
	if (g_jobQueue != NULL && g_plugin != NULL) {
		int32_t target = gamedataGetFreeSpaceTarget(direction, category, isDeleteMode);
		paf::common::SharedPtr<paf::job::JobItem> job(
			new ShowFreeSpaceJob(g_plugin, target));
		g_jobQueue->Enqueue(job);
	}
}

void gamedataOpenExportCategory(int32_t category)
{
	switch (category) {
	case 4:
	case 5:
	case 6:
	case 7:
	case 10: {
		int32_t dir = gamedataGetHostDirection();
		gamedataStartHostScanJob(dir, category, g_hostDeleteMode);
		HostExportView *view = HostExportView::GetInstance();
		view->m_isSingleMode = g_hostDeleteMode;
		view->m_hasFreeSpace = true;
		view->SetupList(category);
		break;
	}
	case 9:
		if (g_hostDeleteMode) {
			int32_t dir = gamedataGetHostDirection();
			gamedataStartHostScanJob(dir, category, g_hostDeleteMode);
			HostExportView *view = HostExportView::GetInstance();
			view->m_isSingleMode = g_hostDeleteMode;
			view->m_hasFreeSpace = true;
			view->SetupList(category);
		} else if (gamedataIsHostTransferMode()) {
			int32_t dir = gamedataGetHostDirection();
			gamedataStartHostScanJob(dir, 8, false);
			VmcListView *vmcView = VmcListView::GetInstance();
			vmcView->m_hasBackHandler = true;
			vmcView->Open(false, NULL, NULL);
		} else {
			int32_t dir = gamedataGetHostDirection();
			gamedataStartHostScanJob(dir, 9, false);
			HostExportView *view = HostExportView::GetInstance();
			view->m_hasFreeSpace = true;
			view->SetupList(9);
		}
		break;
	case 11:
	case 12: {
		gamedataShowHostStatusBar(NULL);
		HostExportView *view = HostExportView::GetInstance();
		if (view != NULL) {
			view->m_hasFreeSpace = true;
			view->StartCategory(category, true);
		}
		break;
	}
	default:
		break;
	}
}

void gamedataOpenHostCategoryMenu(int32_t menuType)
{
	paf::vector<HostCategoryItem> items;

	switch (menuType) {
	case 0:
		for (int32_t i = 0; i < 8; ++i)
			items.push_back(s_exportCategories[i]);
		break;
	case 1:
		for (int32_t i = 0; i < 8; ++i)
			items.push_back(s_importCategories[i]);
		break;
	case 2: {
		paf::wstring title(g_plugin->GetString(paf::IDParam(kHashTitleVitaSub)));
		gamedataSetHostPageHeader(title);
		items.push_back(s_importVitaSub[0]);
		items.push_back(s_importVitaSub[1]);
		break;
	}
	case 3: {
		paf::wstring title(g_plugin->GetString(paf::IDParam(kHashTitlePspSub)));
		gamedataSetHostPageHeader(title);
		items.push_back(s_importPspSub[0]);
		items.push_back(s_importPspSub[1]);
		break;
	}
	case 4: {
		paf::wstring title(g_plugin->GetString(paf::IDParam(kHashTitlePs1Sub)));
		gamedataSetHostPageHeader(title);
		items.push_back(s_importPs1Sub[0]);
		items.push_back(s_importPs1Sub[1]);
		break;
	}
	case 5:
		gamedataOpenImportCategory(3);
		break;
	case 6:
		gamedataOpenExportCategory(11);
		break;
	case 7: {
		PlusBackupView *plusView = PlusBackupView::GetInstance();
		if (plusView != NULL)
			plusView->Open(16);
		break;
	}
	case 8:
		gamedataOpenExportCategory(12);
		break;
	default:
		break;
	}

	if (menuType == 5 || menuType == 6 || menuType == 7 || menuType == 8)
		return;

	GameDataFurlManager *furl = g_furlMgr;
	paf::intrusive_ptr<filelist::BasicSegmentSource> segSrc(
		new filelist::BasicSegmentSource());
	paf::common::SharedPtr<filelist::NullVisualizerFactory> factory(
		new HostCategoryVisualizerFactory(items));
	paf::intrusive_ptr<paf::ui::filelist::CellSource> cellSrc(
		new filelist::NullCellSource(factory, static_cast<int32_t>(items.size())));

	paf::ui::filelist::SegmentListAccessor::OptionParam opt;
	memset(&opt, 0, sizeof(opt));
	opt.m_column_num = 1;
	segSrc->InsertSegment(0, cellSrc, opt);

	paf::ui::Widget *container =
		furl->page->FindChild(paf::IDParam(kHashPageContainer), 0);
	paf::string listName = gamedataFurlMakeListId(furl);
	paf::ui::FileList *fileList = static_cast<paf::ui::FileList *>(
		furl->plugin->CreateWidget(container, "file_list", paf::IDParam(listName),
					   paf::IDParam(0u)));

	fileList->SetAlign(0, 2, 0, NULL);
	fileList->SetAnchor(0, 2, 0, NULL);
	fileList->SetSize(paf::math::v4(960.0f, 448.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f,
			  NULL, NULL);
	fileList->SetPos(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL,
			 NULL);
	fileList->SetGenerateMargin(paf::math::v2(150.0f, 150.0f));
	fileList->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f), NULL, 0x10001, 0, 0.0f, NULL,
			   NULL);
	fileList->AddEventListener(
		0x00100002, new paf::ui::EventCBListener(OnHostCategoryPageActive, NULL), false);
	fileList->SetVerticalBarMargin(paf::math::v4(9.0f, 9.0f, 9.0f, 9.0f));
	fileList->SetScrollType(static_cast<paf::ui::ListView::ScrollType>(0));
	fileList->SetSegmentSource(
		paf::intrusive_ptr<paf::ui::filelist::SegmentSource>(segSrc.get()));

	paf::ui::Widget *backPage = furl->plugin->PageRoot(paf::IDParam(kHashBackButtonPage));
	if (backPage != NULL) {
		paf::ui::Widget *backBtn =
			backPage->FindChild(paf::IDParam(kHashBackButtonWidget), 0);
		if (backBtn != NULL) {
			fileList->SetFocusDirectionWidget(2, backBtn);
			backBtn->SetFocusDirectionWidget(3, fileList);
		}
	}

	gamedataFurlSetTitleWidget(furl, fileList);
}

void gamedataRefreshAllHostViews(void)
{
	if (g_hostExportView != NULL)
		g_hostExportView->RefreshAfterReturn();
	if (g_vmcSlotView != NULL)
		g_vmcSlotView->RefreshIfIdle();
	if (g_hostImportView != NULL)
		g_hostImportView->OnDummyCallback();
	if (g_hostImportGroupView != NULL)
		g_hostImportGroupView->NotifyHostCategory();
	if (g_vmcListView != NULL)
		g_vmcListView->ReloadAndNotify();
}

void gamedataCloseActiveExportViews(void)
{
	if (g_hostExportView != NULL)
		HostExportView::DestroyInstance();
	if (g_plusBackupView != NULL)
		g_plusBackupView->Close();
}

void gamedataOpenDeleteCategory(int32_t deleteIdx)
{
	g_hostDeleteMode = true;
	int32_t cat = 4;
	switch (deleteIdx) {
	case 0:
		break;
	case 1:
		cat = 5;
		break;
	case 2:
		cat = 7;
		break;
	case 3:
		cat = 10;
		break;
	case 4:
		cat = 6;
		break;
	case 5:
		cat = 9;
		break;
	default:
		break;
	}
	gamedataOpenExportCategory(cat);
}

void gamedataOpenImportCategory(int32_t category)
{
	HostImportView *importView = NULL;
	if (category != 3 && !(category == 9 && gamedataIsHostTransferMode())) {
		importView = HostImportView::GetInstance();
		if (importView == NULL)
			return;
	}

	switch (category) {
	case 0:
		if (gamedataIsHostTransferMode()) {
			gamedataOpenHostCategoryMenu(2);
		} else {
			gamedataStartHostScanJob(gamedataGetHostDirection(), 4, false);
			importView->m_hasFreeSpace = true;
			importView->SetupList(4, 10, 0, NULL);
		}
		break;
	case 1:
		if (gamedataIsHostTransferMode()) {
			gamedataOpenHostCategoryMenu(3);
		} else {
			gamedataStartHostScanJob(gamedataGetHostDirection(), 5, false);
			importView->m_hasFreeSpace = true;
			importView->SetupList(5, 13, 0, NULL);
		}
		break;
	case 2:
		if (gamedataIsHostTransferMode()) {
			gamedataOpenHostCategoryMenu(4);
		} else {
			gamedataStartHostScanJob(gamedataGetHostDirection(), 7, false);
			importView->m_hasFreeSpace = true;
			importView->SetupList(7, 16, 0, NULL);
		}
		break;
	case 3: {
		gamedataShowHostStatusBar(NULL);
		HostExportView *exportView = HostExportView::GetInstance();
		if (exportView != NULL) {
			exportView->m_hasFreeSpace = true;
			exportView->StartCategory(3, true);
		}
		break;
	}
	case 4:
		gamedataStartHostScanJob(gamedataGetHostDirection(), 4, false);
		importView->m_hasFreeSpace = true;
		importView->SetupList(4, 10, 0, NULL);
		break;
	case 5:
		gamedataStartHostScanJob(gamedataGetHostDirection(), 5, false);
		importView->m_hasFreeSpace = true;
		importView->SetupList(5, 13, 0, NULL);
		break;
	case 6:
		gamedataStartHostScanJob(gamedataGetHostDirection(), 6, false);
		importView->m_hasFreeSpace = true;
		importView->SetupList(6, 14, 0, NULL);
		break;
	case 7:
		gamedataStartHostScanJob(gamedataGetHostDirection(), 7, false);
		importView->m_hasFreeSpace = true;
		importView->SetupList(7, 16, 0, NULL);
		break;
	case 9:
		if (gamedataIsHostTransferMode()) {
			gamedataStartHostScanJob(gamedataGetHostDirection(), 8, false);
			HostImportGroupView *groupView = HostImportGroupView::GetInstance();
			groupView->m_hasBackHandler = true;
			groupView->Open(false, NULL, NULL);
		} else {
			gamedataStartHostScanJob(gamedataGetHostDirection(), 9, false);
			importView->m_hasFreeSpace = true;
			importView->SetupList(9, 14, 0, NULL);
		}
		break;
	case 10:
		gamedataStartHostScanJob(gamedataGetHostDirection(), 10, false);
		importView->m_hasFreeSpace = true;
		importView->SetupList(10, 18, 0, NULL);
		break;
	case 13:
		gamedataStartHostScanJob(gamedataGetHostDirection(), 13, false);
		importView->m_hasFreeSpace = true;
		importView->SetupList(13, 9, 0, NULL);
		break;
	case 14:
		gamedataStartHostScanJob(gamedataGetHostDirection(), 14, false);
		importView->m_hasFreeSpace = true;
		importView->SetupList(14, 9, 0, NULL);
		break;
	case 15:
		gamedataStartHostScanJob(gamedataGetHostDirection(), 15, false);
		importView->m_hasFreeSpace = true;
		importView->SetupList(15, 9, 0, NULL);
		break;
	default:
		break;
	}
}

static void OnHostCategoryPageActive(int32_t type, paf::ui::Handler *handler,
				     paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)handler;
	(void)event;
	(void)userData;
	if (gamedataIsHostTransferMode()) {
		paf::wstring title(g_plugin->GetString(paf::IDParam(kHashTitleHostTransfer)));
		gamedataSetHostPageHeader(title);
	} else if (gamedataIsHostUsbMode()) {
		paf::wstring title(g_plugin->GetString(paf::IDParam(kHashTitleHostUsb)));
		gamedataSetHostPageHeader(title);
	} else {
		paf::wstring title(g_plugin->GetString(paf::IDParam(kHashTitleHostWifi)));
		gamedataSetHostPageHeader(title);
	}
}
