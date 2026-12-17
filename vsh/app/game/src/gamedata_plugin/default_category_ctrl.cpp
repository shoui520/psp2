#include "default_category_ctrl.h"

#include <string.h>
#include <widget/w_button.h>
#include <widget/w_check_box.h>
#include <widget/w_file_list.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <savedata_dialog/savedata_filelist.h>
#include <livespace_db/lsdb_keys.h>
#include <popup_list.h>

extern void gamedataSlideHeaderTitle(const paf::wstring &title, bool forward);
extern void gamedataSetOptionButton(bool enable,
				    void (*cb)(int32_t, paf::ui::Handler *, paf::ui::Event *,
					       void *),
				    void *userData);
extern void gamedataShowBackButton(int32_t mode, bool show);
extern void gamedataSetFocusBackButton(void);
extern void gamedataSetBackButtonRightFocus(paf::ui::Widget *widget);
extern int32_t gamedataIsForegroundAppPspGame(void);
extern void gamedataPlayCommonSE(int32_t seId);
extern void gamedataNotifySystemSettings(bool flag);
extern paf::string gamedataFurlMakeListId(GameDataFurlManager *mgr);
extern int32_t gamedataAppInfoCheckUpdate(AppInfoSClientG *client, bool reset);

static const uint32_t kHashPageContainer     = 0xB590A21Fu;
static const uint32_t kHashTitleApp          = 0x69AA1E47u;
static const uint32_t kHashTitlePspSave      = 0x6E6F6984u;
static const uint32_t kHashTitleAddcont      = 0x10B4CDEEu;
static const uint32_t kHashTitlePspGame      = 0xB963894Fu;
static const uint32_t kHashHeaderBg          = 0xA5E6544Eu;
static const uint32_t kHashFooterBg          = 0xEE666AA0u;
static const uint32_t kHashEmptyPlane        = 0x4A04E3D6u;
static const uint32_t kHashTitleDefault      = 0xF9149E84u;
static const uint32_t kHashPopupDelete       = 0xF1811D32u;
static const uint32_t kHashEmptyTemplate     = 0x10E3A7EAu;
static const uint32_t kHashEmptyText         = 0x4C2F26ADu;
static const uint32_t kHashEmptyMsgOther     = 0x8E675B5Cu;
static const uint32_t kHashEmptyMsgSave      = 0x6C015092u;

static const paf::math::v4 s_listSizeNormal(960.0f, 448.0f, 0.0f, 0.0f);
static const paf::math::v4 s_listSizeSelect(960.0f, 384.0f, 0.0f, 0.0f);
static const paf::math::v4 s_scrollMarginNormal(6.0f, 6.0f, 9.0f, 0.0f);
static const paf::math::v4 s_scrollMarginSelect(6.0f, 6.0f, 9.0f, 0.0f);

DefaultCategoryController::DefaultCategoryController()
	: m_fileList(NULL),
	  m_listId(),
	  m_detailDialog(NULL),
	  m_subDetailDialog(NULL),
	  m_actionBar(NULL),
	  m_selectMode(false),
	  m_selectedIds(),
	  m_cellSource(NULL),
	  m_selectedVisualizer(NULL),
	  m_appInfoClient()
{
}

DefaultCategoryController::~DefaultCategoryController()
{
	if (m_cellSource != NULL) {
		m_cellSource->SetQueryCallback(NULL, NULL);
	}
	m_selectedVisualizer = NULL;
	if (m_detailDialog != NULL) {
		delete m_detailDialog;
		m_detailDialog = NULL;
	}
	if (m_subDetailDialog != NULL) {
		delete m_subDetailDialog;
		m_subDetailDialog = NULL;
	}
	if (m_actionBar != NULL) {
		delete m_actionBar;
	}
}

void DefaultCategoryController::OpenCategory(int32_t mode)
{
	GameDataFurlManager *furl = g_furlMgr;
	m_selectedIds.clear();
	m_mode = mode;

	m_actionBar = new DeleteActionBar(OnActionBarEvent, this);
	if (g_mode == GAMEDATA_MODE_DEFAULT) {
		gamedataNotifySystemSettings(false);
	}
	m_appInfoClient.Initialize();

	paf::intrusive_ptr<filelist::BasicSegmentSource> segSource(
		new filelist::BasicSegmentSource());

	AppDataVisualizerParam visParam(furl->plugin, mode, OnVisualizerCreated, this,
					OnVisualizerLoaded, this);
	paf::common::SharedPtr<AppDataVisualizerFactory> factory(
		new AppDataItemVisualizerFactory(visParam));

	switch (mode) {
	case 0: {
		m_deleteCategory = 3;
		paf::wstring title(furl->plugin->GetString(paf::IDParam(kHashTitleApp)));
		gamedataSlideHeaderTitle(title, true);

		paf::intrusive_ptr<AppDataCellSource> cellSource(
			new AppDataCellSource(factory, mode, paf::string("ux0:addcont"),
					      paf::string(), true));

		paf::ui::filelist::SegmentListAccessor::OptionParam optParam;
		optParam.m_layout_type = static_cast<paf::ui::ListView::LayoutType>(0);
		optParam.m_header = NULL;
		optParam.m_header_size = paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f);
		optParam.m_header_floating = false;
		optParam.m_header_disappearance = true;
		optParam.m_column_num = 0;
		optParam.m_min_size = paf::math::v2(0.0f, 0.0f);
		optParam.m_joined = false;

		paf::intrusive_ptr<paf::ui::filelist::CellSource> baseCell(cellSource.get());
		segSource->InsertSegment(0, baseCell, optParam);
		m_cellSource = cellSource.get();
		cellSource->SetQueryCallback(OnQueryComplete, this);
		break;
	}
	case 1: {
		m_deleteCategory = 0;
		paf::wstring title(furl->plugin->GetString(paf::IDParam(kHashTitlePspSave)));
		gamedataSlideHeaderTitle(title, true);

		paf::intrusive_ptr<AppDataCellSource> cellSource(
			new AppDataCellSource(factory, mode,
					      paf::string("ux0:pspemu/PSP/SAVEDATA"),
					      paf::string(), true));

		paf::ui::filelist::SegmentListAccessor::OptionParam optParam;
		optParam.m_layout_type = static_cast<paf::ui::ListView::LayoutType>(0);
		optParam.m_header = NULL;
		optParam.m_header_size = paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f);
		optParam.m_header_floating = false;
		optParam.m_header_disappearance = true;
		optParam.m_column_num = 0;
		optParam.m_min_size = paf::math::v2(0.0f, 0.0f);
		optParam.m_joined = false;

		paf::intrusive_ptr<paf::ui::filelist::CellSource> baseCell(cellSource.get());
		segSource->InsertSegment(0, baseCell, optParam);
		m_cellSource = cellSource.get();
		cellSource->SetQueryCallback(OnQueryComplete, this);
		break;
	}
	case 3: {
		m_deleteCategory = 2;
		if (g_mode != GAMEDATA_MODE_ADDCONT) {
			paf::wstring title(
				furl->plugin->GetString(paf::IDParam(kHashTitleAddcont)));
			gamedataSlideHeaderTitle(title, true);
		}

		paf::intrusive_ptr<AppDataCellSource> cellSource(
			new AppDataCellSource(factory, mode, paf::string("ux0:addcont"),
					      paf::string(), true));

		paf::ui::filelist::SegmentListAccessor::OptionParam optParam;
		optParam.m_layout_type = static_cast<paf::ui::ListView::LayoutType>(0);
		optParam.m_header = NULL;
		optParam.m_header_size = paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f);
		optParam.m_header_floating = false;
		optParam.m_header_disappearance = true;
		optParam.m_column_num = 0;
		optParam.m_min_size = paf::math::v2(0.0f, 0.0f);
		optParam.m_joined = false;

		paf::intrusive_ptr<paf::ui::filelist::CellSource> baseCell(cellSource.get());
		segSource->InsertSegment(0, baseCell, optParam);
		m_cellSource = cellSource.get();
		cellSource->SetQueryCallback(OnQueryComplete, this);
		break;
	}
	case 6: {
		m_deleteCategory = 1;
		paf::wstring title(furl->plugin->GetString(paf::IDParam(kHashTitlePspGame)));
		gamedataSlideHeaderTitle(title, true);

		paf::intrusive_ptr<AppDataCellSource> cellSource(
			new AppDataCellSource(factory, mode, paf::string("ux0:pspemu/PSP/GAME"),
					      paf::string(), true));

		paf::ui::filelist::SegmentListAccessor::OptionParam optParam;
		optParam.m_layout_type = static_cast<paf::ui::ListView::LayoutType>(0);
		optParam.m_header = NULL;
		optParam.m_header_size = paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f);
		optParam.m_header_floating = false;
		optParam.m_header_disappearance = true;
		optParam.m_column_num = 0;
		optParam.m_min_size = paf::math::v2(0.0f, 0.0f);
		optParam.m_joined = false;

		paf::intrusive_ptr<paf::ui::filelist::CellSource> baseCell(cellSource.get());
		segSource->InsertSegment(0, baseCell, optParam);
		m_cellSource = cellSource.get();
		cellSource->SetQueryCallback(OnQueryComplete, this);
		break;
	}
	default:
		break;
	}

	paf::ui::Widget *container = furl->page->FindChild(paf::IDParam(kHashPageContainer), 0);
	paf::string listIdStr = gamedataFurlMakeListId(furl);
	paf::IDParam listId(listIdStr);
	paf::IDParam styleId;
	m_fileList = static_cast<paf::ui::FileList *>(
		furl->plugin->CreateWidget(container, "file_list", listId, styleId));

	m_fileList->SetAlign(0, 2, 0, NULL);
	m_fileList->SetAnchor(0, 2, 0, NULL);
	m_fileList->SetSize(s_listSizeNormal, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	m_fileList->SetPos(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL,
			   NULL);
	m_fileList->SetGenerateMargin(paf::math::v2(150.0f, 150.0f));
	m_fileList->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 0.0f), NULL, 0x10001, 0, 0.0f, NULL,
			     NULL);
	m_fileList->SetVerticalBarMargin(s_scrollMarginNormal);

	m_fileList->AddEventListener(0x00100002, new paf::ui::EventCBListener(OnListDestroy, this),
				     false);
	m_fileList->SetTimerListener(0x02000001, 1000.0f,
				     new paf::ui::EventCBListener(OnAppInfoTimer, this));
	m_fileList->EnableAnchor(true);
	m_fileList->m_clip_mode = 0;
	m_fileList->m_user_data[0] = reinterpret_cast<void *>(OnTitleSlideBack);

	paf::intrusive_ptr<paf::ui::filelist::SegmentSource> baseSeg(segSource.get());
	m_fileList->SetSegmentSource(baseSeg);
	gamedataFurlSetTitleWidget(furl, m_fileList);

	paf::ui::Widget *headerBg = furl->page->FindChild(paf::IDParam(kHashHeaderBg), 0);
	if (headerBg != NULL) {
		headerBg->SetParent(headerBg->m_parent, NULL, 6);
	}
	paf::ui::Widget *footerBg = furl->page->FindChild(paf::IDParam(kHashFooterBg), 0);
	if (footerBg != NULL) {
		footerBg->SetParent(footerBg->m_parent, NULL, 6);
	}
	gamedataSetBackButtonRightFocus(m_fileList);
}

void DefaultCategoryController::UpdateLockedItem(AppDataItemVisualizer *vis,
						 DefaultCategoryController *self)
{
	if (self != NULL && self->m_mode == 0 && self->m_cellSource != NULL &&
	    self->m_cellSource->IsItemLocked(vis->m_contentId.c_str())) {
		vis->SetEnabled(false);
		filelist::CheckBoxStateParam cbParam(paf::IDParam(0u));
		vis->SetCheckBoxState(0, cbParam);
	}
}

void DefaultCategoryController::SetSelectMode(bool selectMode, paf::ui::FileList *fileList)
{
	m_selectMode = selectMode;
	uint32_t cellNum = fileList->GetCellNum(0);
	for (uint32_t i = 0; i < cellNum; ++i) {
		paf::ui::ListItem *listItem = fileList->GetListItem(0, i);
		if (listItem == NULL) {
			continue;
		}
		paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
			paf::ui::filelist::GetVisualizer(listItem);
		AppDataItemVisualizer *appVis = NULL;
		if (vis.get() != NULL && vis->IsInherit(AppDataItemVisualizer::TypeName())) {
			appVis = static_cast<AppDataItemVisualizer *>(vis.get());
		}

		if (selectMode) {
			filelist::CheckBoxStateParam cbParam(paf::IDParam(0u));
			appVis->SetCheckBoxState(0, cbParam);
			appVis->AddChildEventCallback(
				paf::IDParam("filelist_widget_common_check_box_body"), 0x10000008,
				OnCheckBoxDecide, this);
			paf::ui::Widget *cb = listItem->FindChild(
				paf::IDParam("filelist_widget_common_check_box_body"), 0);
			if (cb != NULL) {
				cb->EnableFocusEvent(false);
			}
			UpdateLockedItem(appVis, this);
		} else {
			filelist::CheckBoxStateParam cbParam(paf::IDParam(0u));
			appVis->SetCheckBoxState(-1, cbParam);
		}

		paf::ui::CheckBox *cbWidget = static_cast<paf::ui::CheckBox *>(
			listItem->FindChild(paf::IDParam("filelist_widget_common_check_box_body"),
					    0));
		if (cbWidget != NULL) {
			cbWidget->EnableLongPressTextAutoScroll(500);
		}
	}

	AppDataCellSource *cellSrc = NULL;
	if (fileList->GetCellSource(0).get() != NULL &&
	    fileList->GetCellSource(0)->IsInherit(AppDataCellSource::TypeName())) {
		cellSrc = static_cast<AppDataCellSource *>(fileList->GetCellSource(0).get());
	}
	if (cellSrc != NULL) {
		paf::common::SharedPtr<AppDataVisualizerFactory> factory = cellSrc->GetFactory();
		if (factory.get() != NULL) {
			AppDataItemVisualizerFactory *itemFactory =
				static_cast<AppDataItemVisualizerFactory *>(factory.get());
			if (selectMode) {
				itemFactory->SetCheckBoxEnabled(1);
			} else {
				itemFactory->SetCheckBoxEnabled(0);
			}
		}
	}

	if (!selectMode) {
		m_selectedIds.clear();
	}
}

void DefaultCategoryController::ReloadList()
{
	g_runningMutex.Lock();
	if (!g_isRunning) {
		g_runningMutex.Unlock();
		return;
	}
	g_runningMutex.Unlock();

	if (m_fileList == NULL || g_furlMgr->page == NULL) {
		return;
	}

	paf::ui::Widget *listWidget =
		g_furlMgr->page->FindChild(paf::IDParam(m_listId.c_str()), 0);
	if (listWidget == NULL) {
		return;
	}

	gamedataSetOptionButton(false, NULL, NULL);

	AppDataCellSource *cellSrc = NULL;
	if (m_fileList->GetCellSource(0).get() != NULL &&
	    m_fileList->GetCellSource(0)->IsInherit(AppDataCellSource::TypeName())) {
		cellSrc = static_cast<AppDataCellSource *>(m_fileList->GetCellSource(0).get());
	}
	if (cellSrc != NULL) {
		cellSrc->Query(false);
	}

	paf::ui::Widget *emptyPlane = m_fileList->FindChild(paf::IDParam(kHashEmptyPlane), 0);
	if (emptyPlane != NULL) {
		emptyPlane->DestroyWidget();
	}

	if (m_subDetailDialog != NULL) {
		gamedataFurlPop(g_furlMgr);
	}
	gamedataCloseAddcontSubList();
	SetSelectMode(false, m_fileList);

	if (m_actionBar != NULL) {
		m_actionBar->CloseImmediate();
		m_fileList->SetVerticalBarMargin(s_scrollMarginNormal);
		paf::Timer *timer = new paf::Timer(200.0f, 0, false);
		m_fileList->SetSize(s_listSizeNormal, timer, 0x10004, 0, 0.0f, NULL, NULL);
		gamedataShowBackButton(g_mode, true);
	}

	if (m_detailDialog != NULL) {
		gamedataFurlPop(g_furlMgr);
	}
	shellPopupListClose(0);
}

void DefaultCategoryController::OnAddcontItemDetail(int32_t unused, const char *contentId,
						    const AddcontSubItemInfo *item, void *userData)
{
	(void)unused;
	DefaultCategoryController *self = static_cast<DefaultCategoryController *>(userData);
	if (self == NULL) {
		return;
	}

	ContentDetailInfo info;
	sce_paf_memset(&info, 0, sizeof(info));
	sce_paf_strncpy(info.title, item->title, 0x80);
	info.detailTextPrimary = item->detailTextPrimary;
	info.size = item->size;
	info.detailTextSecondary = item->detailTextSecondary;
	info.detailTextTertiary = item->detailTextTertiary;
	info.detailTextQuaternary = item->detailTextQuaternary;

	self->m_subDetailDialog =
		new ContentDetailDialog(g_plugin, 5, OnSubDetailDialogClose, self);
	self->m_subDetailDialog->SetBasicInfo(contentId, info);
	self->m_subDetailDialog->Open();
	gamedataSetFocusBackButton();
}

void DefaultCategoryController::OnCheckBoxDecide(int32_t type, paf::ui::Handler *handler,
						 paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)event;
	DefaultCategoryController *self = static_cast<DefaultCategoryController *>(userData);
	paf::ui::ListItem *listItem =
		paf::ui::ListItem::GetListItem(static_cast<paf::ui::Widget *>(handler));
	paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
		paf::ui::filelist::GetVisualizer(listItem);
	AppDataItemVisualizer *appVis = NULL;
	if (vis.get() != NULL && vis->IsInherit(AppDataItemVisualizer::TypeName())) {
		appVis = static_cast<AppDataItemVisualizer *>(vis.get());
	}

	const char *contentId = appVis->m_contentId.c_str();
	if (self->m_mode == 0 && self->m_cellSource != NULL &&
	    self->m_cellSource->IsItemLocked(contentId)) {
		return;
	}

	paf::vector<paf::string>::iterator it = self->m_selectedIds.begin();
	while (it != self->m_selectedIds.end()) {
		if (*it == contentId) {
			break;
		}
		++it;
	}

	if (it == self->m_selectedIds.end()) {
		self->m_selectedIds.push_back(paf::string(contentId));
		filelist::CheckBoxStateParam cbParam(paf::IDParam(0u));
		appVis->SetCheckBoxState(1, cbParam);
	} else {
		paf::vector<paf::string>::iterator next = it;
		++next;
		self->m_selectedIds.erase(it, next);
		filelist::CheckBoxStateParam cbParam(paf::IDParam(0u));
		appVis->SetCheckBoxState(0, cbParam);
	}

	if (self->m_selectedIds.size() != 0) {
		self->m_actionBar->SetDeleteButtonEnabled(true);
	} else {
		self->m_actionBar->SetDeleteButtonEnabled(false);
	}
}

void DefaultCategoryController::OnItemButtonDecide(int32_t type, paf::ui::Handler *handler,
						   paf::ui::Event *event, void *userData)
{
	DefaultCategoryController *self = static_cast<DefaultCategoryController *>(userData);
	paf::ui::ListItem *listItem =
		paf::ui::ListItem::GetListItem(static_cast<paf::ui::Widget *>(handler));
	paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
		paf::ui::filelist::GetVisualizer(listItem);
	AppDataItemVisualizer *appVis = NULL;
	if (vis.get() != NULL && vis->IsInherit(AppDataItemVisualizer::TypeName())) {
		appVis = static_cast<AppDataItemVisualizer *>(vis.get());
	}

	self->m_selectedVisualizer = appVis;
	const char *contentId = appVis->m_contentId.c_str();

	if (self->m_selectMode) {
		gamedataPlayCommonSE(0);
		OnCheckBoxDecide(type, handler, event, userData);
	} else if (self->m_mode == 3) {
		gamedataPlayCommonSE(0);
		if (g_mode == GAMEDATA_MODE_ADDCONT) {
			gamedataNotifySystemSettings(false);
		}
		gamedataOpenAddcontSubList(&appVis->m_addcontPaths, contentId, appVis->m_info.title,
					   appVis->m_allJobsDone, self);
	} else {
		gamedataPlayCommonSE(0);
		gamedataSetOptionButton(false, NULL, NULL);

		paf::intrusive_ptr<paf::graph::Surface> icon;
		appVis->GetIcon(&icon);

		ContentDetailInfo info;
		sce_paf_memset(&info, 0, sizeof(info));
		sce_paf_strncpy(info.title, appVis->m_info.title, sizeof(info.title));
		sce_paf_strncpy(info.subtitle, appVis->m_info.subtitle, sizeof(info.subtitle));
		sce_paf_strncpy(info.description, appVis->m_info.description,
				sizeof(info.description));
		info.dateStr = appVis->m_info.dateStr;
		info.size = appVis->m_info.size;
		info.isProtected = appVis->m_info.isProtected;
		info.isAddcont = appVis->m_info.isAddcont;
		info.dirPath = paf::string(appVis->m_dirPath);
		info.subDirPath = paf::string(appVis->m_subDir);

		self->m_detailDialog = new ContentDetailDialog(
			g_plugin, self->m_deleteCategory, OnDetailDialogClose, self);
		self->m_detailDialog->SetBasicInfo(contentId, info);
		self->m_detailDialog->SetIcon(icon);
		self->m_detailDialog->Open();
	}
}

void DefaultCategoryController::OnVisualizerLoaded(AppDataItemVisualizer *vis, void *userData)
{
	DefaultCategoryController *self = static_cast<DefaultCategoryController *>(userData);
	if (vis != self->m_selectedVisualizer) {
		return;
	}

	self->m_selectedVisualizer = NULL;
	if (self->m_mode == 3) {
		gamedataRefreshAddcontSubList(&vis->m_addcontPaths, vis->m_contentId.c_str(),
					      vis->m_info.title, self);
	} else if (self->m_detailDialog != NULL) {
		const char *contentId = vis->m_contentId.c_str();
		paf::intrusive_ptr<paf::graph::Surface> icon;
		vis->GetIcon(&icon);

		ContentDetailInfo info;
		sce_paf_memset(&info, 0, sizeof(info));
		sce_paf_strncpy(info.title, vis->m_info.title, sizeof(info.title));
		sce_paf_strncpy(info.subtitle, vis->m_info.subtitle, sizeof(info.subtitle));
		sce_paf_strncpy(info.description, vis->m_info.description,
				sizeof(info.description));
		info.dateStr = vis->m_info.dateStr;
		info.size = vis->m_info.size;
		info.isProtected = vis->m_info.isProtected;
		info.isAddcont = vis->m_info.isAddcont;
		info.dirPath = paf::string(vis->m_dirPath);
		info.subDirPath = paf::string(vis->m_subDir);

		self->m_detailDialog->SetBasicInfo(contentId, info);
		self->m_detailDialog->SetIcon(icon);
		self->m_detailDialog->Refresh();
	}
}

void DefaultCategoryController::OnVisualizerCreated(AppDataItemVisualizer *vis, void *userData)
{
	DefaultCategoryController *self = static_cast<DefaultCategoryController *>(userData);
	paf::ui::Widget *root = vis->GetListItem();
	paf::ui::Widget *itemBtn =
		root->FindChild(paf::IDParam("filelist_widget_appdata_item_button"), 0);
	if (itemBtn != NULL && itemBtn->IsInherit(paf::ui::Button::TypeName())) {
		itemBtn->AddEventListener(0x10000008,
					  new paf::ui::EventCBListener(OnItemButtonDecide, self),
					  true);
		itemBtn->SetHitBox(true, paf::math::v4(300.0f, 0.0f, 0.0f, 0.0f),
				   paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	}

	vis->AddChildEventCallback(paf::IDParam("filelist_widget_common_check_box_body"),
				   0x10000008, OnCheckBoxDecide, self);

	paf::ui::CheckBox *cbWidget = static_cast<paf::ui::CheckBox *>(
		root->FindChild(paf::IDParam("filelist_widget_common_check_box_body"), 0));
	if (cbWidget != NULL) {
		cbWidget->EnableLongPressTextAutoScroll(500);
	}

	if (vis->IsCheckBoxVisible()) {
		for (paf::vector<paf::string>::iterator it = self->m_selectedIds.begin();
		     it != self->m_selectedIds.end(); ++it) {
			if (*it == vis->m_contentId.c_str()) {
				filelist::CheckBoxStateParam cbParam(paf::IDParam(0u));
				vis->SetCheckBoxState(1, cbParam);
				break;
			}
		}

		paf::ui::Widget *cb =
			root->FindChild(paf::IDParam("filelist_widget_common_check_box_body"), 0);
		if (cb != NULL) {
			cb->EnableFocusEvent(false);
			cb->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
			paf::Timer *timer = new paf::Timer(200.0f, 0, false);
			cb->SetMetaAlpha(1.0f, timer, 0x10003, 0, 0.0f, NULL, NULL);
		}
		UpdateLockedItem(vis, self);
	}
}

void DefaultCategoryController::OnDetailDialogClose(int32_t result, int32_t button, void *userData)
{
	(void)button;
	DefaultCategoryController *self = static_cast<DefaultCategoryController *>(userData);
	if (result == 0) {
		if (self->m_detailDialog != NULL) {
			self->m_detailDialog->Close();
			delete self->m_detailDialog;
			self->m_detailDialog = NULL;
		}
		gamedataSetOptionButton(true, OnOptionButtonDecide, self);
	}
}

void DefaultCategoryController::OnSubDetailDialogClose(int32_t result, int32_t button,
						       void *userData)
{
	(void)button;
	DefaultCategoryController *self = static_cast<DefaultCategoryController *>(userData);
	if (result == 0) {
		self->m_subDetailDialog->Close();
		delete self->m_subDetailDialog;
		self->m_subDetailDialog = NULL;
	}
}

void DefaultCategoryController::OnActionBarEvent(int32_t eventId, void *userData)
{
	DefaultCategoryController *self = static_cast<DefaultCategoryController *>(userData);
	switch (eventId) {
	case 0: {
		self->m_actionBar->Close();
		self->SetSelectMode(false, self->m_fileList);
		self->m_fileList->SetVerticalBarMargin(s_scrollMarginNormal);
		paf::Timer *timer = new paf::Timer(200.0f, 0, false);
		self->m_fileList->SetSize(s_listSizeNormal, timer, 0x10004, 0, 0.0f, NULL, NULL);
		gamedataSetOptionButton(true, OnOptionButtonDecide, self);
		gamedataShowBackButton(g_mode, true);
		break;
	}
	case 1: {
		paf::vector<paf::string> ids(self->m_selectedIds);
		self->m_actionBar->StartDelete(ids, self->m_deleteCategory);
		break;
	}
	case 2: {
		self->m_actionBar->Close();
		self->SetSelectMode(false, self->m_fileList);
		self->m_fileList->SetVerticalBarMargin(s_scrollMarginNormal);
		paf::Timer *timer = new paf::Timer(200.0f, 0, false);
		self->m_fileList->SetSize(s_listSizeNormal, timer, 0x10004, 0, 0.0f, NULL, NULL);
		gamedataShowBackButton(g_mode, true);
		self->ReloadList();
		break;
	}
	default:
		break;
	}
}

void DefaultCategoryController::OnListDestroy(int32_t type, paf::ui::Handler *handler,
					      paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)handler;
	(void)event;
	(void)userData;
	if (g_controller != NULL) {
		delete g_controller;
		g_controller = NULL;
	}
}

void DefaultCategoryController::OnTitleSlideBack()
{
	gamedataSlideHeaderTitle(paf::wstring(g_plugin->GetString(paf::IDParam(kHashTitleDefault))),
				 false);
}

void DefaultCategoryController::OnOptionButtonDecide(int32_t type, paf::ui::Handler *handler,
						     paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)event;
	paf::ui::Widget *btn = static_cast<paf::ui::Widget *>(handler);
	if (btn == NULL) {
		return;
	}

	ShellPopupListParam param(3, g_plugin);
	param.SetCloseCallback(OnOptionPopupClose, userData);

	ShellPopupListItem item;
	item.text = g_plugin->GetString(paf::IDParam(kHashPopupDelete));
	param.items.resize(1, item);

	param.padding[0] = 20.0f;
	param.padding[1] = 20.0f;
	param.minSize[0] = 200.0f;
	param.minSize[1] = 0.0f;
	param.minSize[2] = 0.0f;
	param.minSize[3] = 0.0f;

	paf::math::v4 btnSize = *btn->GetSize(0);
	param.anchor = btn;
	param.anchorOffset[0] = 100.0f - btnSize.extract_x() * 0.5f;
	param.anchorOffset[1] = 0.0f;
	shellPopupListOpen(&param, 0, 0);
}

void DefaultCategoryController::OnOptionPopupClose(int32_t result, void *userData)
{
	DefaultCategoryController *self = static_cast<DefaultCategoryController *>(userData);
	if (result < 0) {
		return;
	}

	if ((self->m_mode == 1 || self->m_mode == 6) && gamedataIsForegroundAppPspGame() != 0) {
		self->m_actionBar->ShowPspGameRunningError();
	} else {
		paf::math::v4 margin = s_scrollMarginSelect;
		self->m_fileList->SetVerticalBarMargin(margin);
		paf::Timer *timer = new paf::Timer(385.0f, 0, false);
		self->m_fileList->SetSize(s_listSizeSelect, timer, 0x10004, 0, 0.0f, NULL, NULL);
		self->SetSelectMode(true, self->m_fileList);
		self->m_actionBar->Open();
		self->m_actionBar->AttachFileList(self->m_fileList);
		gamedataSetOptionButton(false, NULL, NULL);
		gamedataShowBackButton(g_mode, false);
	}
}

void DefaultCategoryController::OnAppInfoTimer(int32_t type, paf::ui::Handler *handler,
					       paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)handler;
	(void)event;
	DefaultCategoryController *self = static_cast<DefaultCategoryController *>(userData);
	if (self != NULL && self->m_appInfoClient.CheckUpdate(true)) {
		self->ReloadList();
	}
}

void DefaultCategoryController::OnQueryComplete(int32_t result, uint32_t count, void *userData)
{
	(void)result;
	g_runningMutex.Lock();
	if (!g_isRunning) {
		g_runningMutex.Unlock();
		return;
	}
	g_runningMutex.Unlock();

	DefaultCategoryController *self = static_cast<DefaultCategoryController *>(userData);
	if (self == NULL) {
		return;
	}

	paf::ui::Widget *page = g_furlMgr->page;
	if (page == NULL) {
		return;
	}

	paf::ui::Widget *listWidget = page->FindChild(paf::IDParam(self->m_listId.c_str()), 0);
	if (listWidget == NULL) {
		return;
	}

	if (count != 0) {
		if (self->m_mode != 3) {
			gamedataSetOptionButton(true, OnOptionButtonDecide, self);
		}
		if (self->m_fileList != NULL) {
			static_cast<paf::ui::Widget *>(self->m_fileList)->SetFocus(NULL);
		}
	} else {
		if (g_plugin != NULL && self->m_fileList != NULL) {
			paf::Plugin::TemplateOpenParam openParam;
			if (g_plugin->TemplateOpen(self->m_fileList,
						   paf::IDParam(kHashEmptyTemplate),
						   openParam) >= 0) {
				paf::ui::Widget *emptyText = self->m_fileList->FindChild(
					paf::IDParam(kHashEmptyText), 0);
				if (emptyText != NULL) {
					paf::IDParam msgId(kHashEmptyMsgOther);
					if (self->m_mode == 0 || self->m_mode == 1) {
						msgId.SetIDHash(kHashEmptyMsgSave);
					}
					paf::wstring msg(g_plugin->GetString(msgId));
					emptyText->SetString(msg);
				}
			}
		}
		if (g_mode == GAMEDATA_MODE_DEFAULT || g_mode == GAMEDATA_MODE_ADDCONT) {
			gamedataSetFocusBackButton();
		}
	}
}
