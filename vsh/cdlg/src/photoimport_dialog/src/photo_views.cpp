/*
 * ScePhotoImportDialogPlugin: PhotoBrowseController implementing all 7 Sony
 * photo views, date/month localization, PopupListView sort menu, FurlStack
 * navigation, multi-select checkboxes, and template_empty_info handling.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include <versatileparam/idparam.h>
#include <widget/core/event.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_corner_button.h>
#include <widget/w_file_list.h>
#include <widget/w_list_view.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text.h>
#include "photo_list_view.h"
#include "photo_views.h"

using namespace paf;

static const char *const kMonthMsgIds[12] = {
	"msg_mmyyyy_jan_variable",
	"msg_mmyyyy_feb_variable",
	"msg_mmyyyy_mar_variable",
	"msg_mmyyyy_apr_variable",
	"msg_mmyyyy_may_variable",
	"msg_mmyyyy_jun_variable",
	"msg_mmyyyy_jul_variable",
	"msg_mmyyyy_aug_variable",
	"msg_mmyyyy_sep_variable",
	"msg_mmyyyy_oct_variable",
	"msg_mmyyyy_nov_variable",
	"msg_mmyyyy_dec_variable"
};

static wstring SubstituteFormatToken(const wchar_t *fmt, const wstring &arg)
{
	wstring out;
	if (fmt == NULL)
		return arg;
	size_t len = sce_paf_wcslen(fmt);
	for (size_t idx = 0; idx < len; ++idx) {
		if (fmt[idx] == L'%' && (idx + 1) < len && fmt[idx + 1] == L'1') {
			out.append(arg);
			++idx;
		} else {
			out.append(1, fmt[idx]);
		}
	}
	return out;
}

static wstring LoadResStringOrAscii(Plugin *plugin, const char *resId, const char *fallback)
{
	if (plugin != NULL && resId != NULL) {
		const wchar_t *s = plugin->GetString(IDParam(resId));
		if (s != NULL && s[0] != L'\0')
			return wstring(s, sce_paf_wcslen(s));
	}
	wstring out;
	if (fallback != NULL)
		common::Utf8ToUtf16(string(fallback), &out, 8);
	return out;
}

wstring PhotoBrowseController::FormatYearLabel(Plugin *plugin, const string &yearStr)
{
	wstring yearWide;
	common::Utf8ToUtf16(yearStr, &yearWide, 8);
	if (plugin != NULL) {
		const wchar_t *fmt = plugin->GetString(IDParam("msg_yyyy_variable"));
		if (fmt != NULL && fmt[0] != L'\0')
			return SubstituteFormatToken(fmt, yearWide);
	}
	return yearWide;
}

static SceInt64 ParseDecimalInt64(const char *str)
{
	if (str == NULL)
		return 0;
	bool neg = false;
	if (*str == '-') {
		neg = true;
		++str;
	}
	SceInt64 acc = 0;
	while (*str >= '0' && *str <= '9') {
		acc = (acc * 10) + (*str - '0');
		++str;
	}
	return neg ? -acc : acc;
}

wstring PhotoBrowseController::FormatYearMonthLabel(Plugin *plugin, const string &ymStr)
{
	/* Expected format: YYYYMM or YYYY-MM */
	SceInt32 yearNum = 0;
	SceInt32 monthNum = 0;
	if (ymStr.size() >= 6) {
		char yBuf[8];
		char mBuf[8];
		sce_paf_memset(yBuf, 0, sizeof(yBuf));
		sce_paf_memset(mBuf, 0, sizeof(mBuf));
		sce_paf_memcpy(yBuf, ymStr.c_str(), 4);
		if (ymStr[4] == '-' && ymStr.size() >= 7)
			sce_paf_memcpy(mBuf, ymStr.c_str() + 5, 2);
		else
			sce_paf_memcpy(mBuf, ymStr.c_str() + 4, 2);
		yearNum = (SceInt32)ParseDecimalInt64(yBuf);
		monthNum = (SceInt32)ParseDecimalInt64(mBuf);
	}
	if (monthNum >= 1 && monthNum <= 12 && yearNum > 0) {
		char yAscii[16];
		sce_paf_snprintf(yAscii, sizeof(yAscii), "%d", yearNum);
		wstring yWide;
		common::Utf8ToUtf16(string(yAscii), &yWide, 8);
		if (plugin != NULL) {
			const wchar_t *fmt = plugin->GetString(
				IDParam(kMonthMsgIds[monthNum - 1]));
			if (fmt != NULL && fmt[0] != L'\0')
				return SubstituteFormatToken(fmt, yWide);
		}
		char fb[32];
		sce_paf_snprintf(fb, sizeof(fb), "%04d/%02d", yearNum, monthNum);
		wstring fbWide;
		common::Utf8ToUtf16(string(fb), &fbWide, 8);
		return fbWide;
	}
	wstring rawWide;
	common::Utf8ToUtf16(ymStr, &rawWide, 8);
	return rawWide;
}

wstring PhotoBrowseController::FormatOtherAlbumLabel(Plugin *plugin)
{
	return LoadResStringOrAscii(plugin, "msg_other", "Other");
}

wstring PhotoBrowseController::FormatCountLabel(SceInt32 count)
{
	char buf[32];
	sce_paf_snprintf(buf, sizeof(buf), "%d", (int)(count >= 0 ? count : 0));
	wstring wide;
	common::Utf8ToUtf16(string(buf), &wide, 8);
	return wide;
}

PhotoBrowseController::PhotoBrowseController(Plugin *plugin, PhotoDBManager *dbManager,
					     PhotoListView *ownerView)
	: m_plugin(plugin)
	, m_dbManager(dbManager)
	, m_ownerView(ownerView)
	, m_sceneRoot(NULL)
	, m_fileListWidget(NULL)
	, m_emptyInfoWidget(NULL)
	, m_querySlots()
	, m_thumbSlots()
	, m_furlStack(true)
	, m_thumbCache(NULL)
	, m_furlController(NULL)
	, m_selectionSession()
	, m_dcnDelegator()
	, m_activeIterator()
	, m_gridVisualizer(NULL)
	, m_listVisualizer(NULL)
	, m_iconListVisualizer(NULL)
	, m_activeViewObj(NULL)
	, m_segmentSource()
	, m_navStack()
	, m_currentCategories()
	, m_currentPhotos()
	, m_selectedMrids()
	, m_currentSort(PHOTO_SORT_CREATED_TIME_DESC)
	, m_visibleCategoryMask(0x7u)
	, m_multiSelectMode(false)
	, m_attached(false)
{
	m_querySlots.Grow(2);
	m_thumbSlots.Grow(2);
	m_furlStack.SetNotifyCallback(OnFurlDismissStatic, this);
}

PhotoBrowseController::~PhotoBrowseController()
{
	DetachScene();
}

SceInt32 PhotoBrowseController::AttachScene(ui::Widget *sceneRoot,
					    ui::Widget *fileListWidget)
{
	DetachScene();
	m_sceneRoot = sceneRoot;
	m_fileListWidget = fileListWidget;

	m_gridVisualizer = new PhotoGridVisualizer(m_plugin, m_dbManager,
						   &m_thumbSlots, &m_activeIterator);
	if (m_gridVisualizer != NULL)
		m_gridVisualizer->SetActionCallback(OnPhotoClickStatic, this);

	m_listVisualizer = new PhotoListVisualizer(m_plugin, m_dbManager, &m_thumbSlots);
	if (m_listVisualizer != NULL)
		m_listVisualizer->SetActionCallback(OnCategoryClickStatic, this);

	m_iconListVisualizer = new PhotoIconListVisualizer(m_plugin, m_dbManager,
							   &m_thumbSlots);
	if (m_iconListVisualizer != NULL)
		m_iconListVisualizer->SetActionCallback(OnCategoryClickStatic, this);

	m_segmentSource = intrusive_ptr<BasicSegmentSource>(new BasicSegmentSource());
	m_thumbCache = new PhotoThumbCache(m_plugin, m_dbManager, &m_thumbSlots, 64);
	m_furlController = new PhotoFurlStackController(m_plugin, m_sceneRoot);
	m_selectionSession.Configure(m_multiSelectMode, 16, 0xFFFFFFFFu);

	if (m_sceneRoot != NULL) {
		ui::Widget *backBtn = m_sceneRoot->FindChild(IDParam("corner_button_back"), 0);
		if (backBtn != NULL && backBtn->IsInherit(ui::CornerButton::TypeName())) {
			backBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(OnBackButtonStatic, this), false);
		}
		ui::Widget *sortBtn = m_sceneRoot->FindChild(IDParam("button_sort"), 0);
		if (sortBtn != NULL) {
			sortBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(OnSortButtonStatic, this), false);
		}
		ui::Widget *okBtn = m_sceneRoot->FindChild(IDParam("button_ok"), 0);
		if (okBtn != NULL) {
			okBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(OnConfirmButtonStatic, this), false);
		}
		ui::Widget *cancelBtn = m_sceneRoot->FindChild(IDParam("button_cancel"), 0);
		if (cancelBtn != NULL) {
			cancelBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(OnCancelButtonStatic, this), false);
		}
		if (m_plugin != NULL) {
			Plugin::TemplateOpenParam tplParam;
			m_plugin->TemplateOpen(m_sceneRoot,
				IDParam("template_empty_info"), tplParam);
			m_emptyInfoWidget = m_sceneRoot->FindChild(
				IDParam("template_empty_info"), 0);
			if (m_emptyInfoWidget != NULL)
				m_emptyInfoWidget->SetMetaAlpha(0.0f);
		}
	}

	if (m_dbManager != NULL && m_dbManager->GetConnection() != NULL) {
		m_dcnDelegator.Attach(m_dbManager->GetConnection());
		m_dcnDelegator.AddNotifyListener(OnDBChangedStatic, this);
	}

	m_attached = true;
	return SCE_OK;
}

void PhotoBrowseController::DetachScene()
{
	if (!m_attached)
		return;
	PopupListViewPopTo(0);
	m_querySlots.Cancel(0);
	m_querySlots.Cancel(1);
	m_thumbSlots.Cancel(0);
	m_thumbSlots.Cancel(1);
	m_dcnDelegator.Detach();
	m_activeIterator.DisposeAsync();
	m_furlStack.Clear();
	m_navStack.clear();
	m_currentCategories.clear();
	m_currentPhotos.clear();
	m_selectedMrids.clear();

	delete m_activeViewObj;
	m_activeViewObj = NULL;
	delete m_furlController;
	m_furlController = NULL;
	delete m_thumbCache;
	m_thumbCache = NULL;
	m_selectionSession.ClearSelection();
	delete m_gridVisualizer;
	m_gridVisualizer = NULL;
	delete m_listVisualizer;
	m_listVisualizer = NULL;
	delete m_iconListVisualizer;
	m_iconListVisualizer = NULL;
	m_segmentSource = intrusive_ptr<BasicSegmentSource>();
	m_emptyInfoWidget = NULL;
	m_fileListWidget = NULL;
	m_sceneRoot = NULL;
	m_attached = false;
}

void PhotoBrowseController::AttachSegmentSourceToFileList(BasicCellSource *cellSource)
{
	if (m_fileListWidget == NULL || m_segmentSource.get() == NULL)
		return;
	if (!m_fileListWidget->IsInherit(ui::FileList::TypeName()))
		return;
	ui::FileList *fl = (ui::FileList *)m_fileListWidget;
	if (cellSource != NULL) {
		intrusive_ptr<ui::filelist::CellSource> srcPtr(cellSource);
		m_segmentSource->SetSegment(0, srcPtr);
	}
	intrusive_ptr<ui::filelist::SegmentSource> segPtr(m_segmentSource.get());
	fl->SetSegmentSource(segPtr);
	fl->SetSnapTime(200.0f);
	fl->EnableAnchor(true);
	fl->SetVerticalBarMargin(math::v4(0.0f, 8.0f, 0.0f, 8.0f));
}

void PhotoBrowseController::ShowEmptyInfo(bool visible, const wstring &message)
{
	if (m_emptyInfoWidget == NULL)
		return;
	m_emptyInfoWidget->SetMetaAlpha(visible ? 1.0f : 0.0f);
	if (visible && message.size() != 0) {
		ui::Widget *txt = m_emptyInfoWidget->FindChild(IDParam("text_empty_info"), 0);
		if (txt != NULL && txt->IsInherit(ui::Text::TypeName()))
			txt->SetString(message);
	}
}

void PhotoBrowseController::UpdateHeaderChrome(const wstring &title, bool canGoBack,
					       bool canSort)
{
	if (m_sceneRoot == NULL)
		return;
	ui::Widget *titleW = m_sceneRoot->FindChild(IDParam("text_header_title"), 0);
	if (titleW != NULL && titleW->IsInherit(ui::Text::TypeName()))
		titleW->SetString(title);

	ui::Widget *backBtn = m_sceneRoot->FindChild(IDParam("corner_button_back"), 0);
	if (backBtn != NULL)
		backBtn->SetMetaAlpha(canGoBack ? 1.0f : 0.0f);

	ui::Widget *sortBtn = m_sceneRoot->FindChild(IDParam("button_sort"), 0);
	if (sortBtn != NULL)
		sortBtn->SetMetaAlpha(canSort ? 1.0f : 0.0f);
}

void PhotoBrowseController::UpdateSelectionFooter()
{
	if (m_sceneRoot == NULL)
		return;
	ui::Widget *okBtn = m_sceneRoot->FindChild(IDParam("button_ok"), 0);
	if (okBtn != NULL)
		okBtn->SetMetaAlpha((m_selectedMrids.size() > 0) ? 1.0f : 0.4f);

	ui::Widget *countText = m_sceneRoot->FindChild(IDParam("text_selected_count"), 0);
	if (countText != NULL && countText->IsInherit(ui::Text::TypeName()))
		countText->SetString(FormatCountLabel((SceInt32)m_selectedMrids.size()));
}

void PhotoBrowseController::PushNavEntry(SceInt32 viewKind, const string &filterKey,
					 const wstring &title, PhotoSortOrder sortOrder,
					 SceInt64 playlistId)
{
	PhotoNavEntry entry;
	entry.viewKind = viewKind;
	entry.filterKey = filterKey;
	entry.headerTitle = title;
	entry.sortOrder = sortOrder;
	entry.playlistId = playlistId;
	entry.pageWidget = m_fileListWidget;
	m_navStack.push_back(entry);
	if (m_fileListWidget != NULL)
		m_furlStack.Push(m_fileListWidget);
}

void PhotoBrowseController::PopulateCategoryWidgets(const vector<PhotoCategoryRow> &rows,
						    bool smallIcon)
{
	m_currentCategories = rows;
	ShowEmptyInfo(rows.size() == 0, LoadResStringOrAscii(m_plugin, "msg_no_photo",
							     "No photos."));
	if (m_fileListWidget == NULL)
		return;

	if (m_fileListWidget->IsInherit(ui::FileList::TypeName())) {
		ui::ListView *lv = (ui::ListView *)m_fileListWidget;
		SceInt32 existing = lv->GetCellNum(0);
		if (existing > 0)
			lv->DeleteCell(0, 0, (uint32_t)existing);
		lv->SetCellSizeDefault(0, math::v4(960.0f, smallIcon ? 78.0f : 108.0f,
						   0.0f, 0.0f));
		if (rows.size() > 0)
			lv->InsertCell(0, 0, (uint32_t)rows.size());
	}

	for (size_t idx = 0; idx < rows.size(); ++idx) {
		ui::ListItem *cell = NULL;
		if (smallIcon && m_iconListVisualizer != NULL) {
			cell = m_iconListVisualizer->CreateSmallListCell(
				m_fileListWidget, (SceUInt32)idx);
			if (cell != NULL)
				m_iconListVisualizer->BindSmallCategoryRow(
					cell, rows[idx], (SceUInt32)idx);
		} else if (m_listVisualizer != NULL) {
			cell = m_listVisualizer->CreateListCell(
				m_fileListWidget, (SceUInt32)idx);
			if (cell != NULL)
				m_listVisualizer->BindCategoryRow(
					cell, rows[idx], (SceUInt32)idx);
		}
	}
}

void PhotoBrowseController::PopulatePhotoGridWidgets(const vector<PhotoRecordInfo> &records,
						     bool multiSelect)
{
	m_currentPhotos = records;
	ShowEmptyInfo(records.size() == 0, LoadResStringOrAscii(m_plugin, "msg_no_photo",
								"No photos."));
	if (m_fileListWidget == NULL || m_gridVisualizer == NULL)
		return;

	if (m_fileListWidget->IsInherit(ui::FileList::TypeName())) {
		ui::ListView *lv = (ui::ListView *)m_fileListWidget;
		SceInt32 existing = lv->GetCellNum(0);
		if (existing > 0)
			lv->DeleteCell(0, 0, (uint32_t)existing);
		lv->SetCellSizeDefault(0, math::v4(220.0f, 165.0f, 0.0f, 0.0f));
		if (records.size() > 0)
			lv->InsertCell(0, 0, (uint32_t)records.size());
	}

	for (size_t idx = 0; idx < records.size(); ++idx) {
		ui::ListItem *cell = m_gridVisualizer->CreatePhotoCell(
			m_fileListWidget, (SceUInt32)idx);
		if (cell != NULL) {
			bool isSel = IsSelected(records[idx].mrid);
			m_gridVisualizer->BindPhotoRecord(cell, records[idx], (SceUInt32)idx,
							  multiSelect, isSel);
		}
	}
}

SceInt32 PhotoBrowseController::OpenTopView(SceUInt32 visibleCategoryMask)
{
	m_visibleCategoryMask = visibleCategoryMask;
	m_navStack.clear();
	m_furlStack.Clear();

	vector<PhotoCategoryRow> rows;

	if ((visibleCategoryMask & 0x01u) != 0) {
		PhotoCategoryRow allRow;
		allRow.key = "all";
		allRow.title = LoadResStringOrAscii(m_plugin, "msg_all", "All");
		allRow.itemCount = (m_dbManager != NULL)
			? m_dbManager->CountPhotos(string()) : 0;
		allRow.countLabel = FormatCountLabel(allRow.itemCount);
		allRow.previewMrid = (m_dbManager != NULL)
			? m_dbManager->QueryLatestPhotoMrid(string()) : 0;
		allRow.targetView = PHOTO_VIEW_GRID;
		rows.push_back(allRow);

		PhotoCategoryRow yearRow;
		yearRow.key = "year";
		yearRow.title = LoadResStringOrAscii(m_plugin, "msg_by_year", "By Year");
		yearRow.itemCount = allRow.itemCount;
		yearRow.countLabel = FormatCountLabel(yearRow.itemCount);
		yearRow.previewMrid = allRow.previewMrid;
		yearRow.targetView = PHOTO_VIEW_YEAR;
		rows.push_back(yearRow);

		PhotoCategoryRow monthRow;
		monthRow.key = "month";
		monthRow.title = LoadResStringOrAscii(m_plugin, "msg_by_month", "By Month");
		monthRow.itemCount = allRow.itemCount;
		monthRow.countLabel = FormatCountLabel(monthRow.itemCount);
		monthRow.previewMrid = allRow.previewMrid;
		monthRow.targetView = PHOTO_VIEW_MONTH;
		rows.push_back(monthRow);
	}

	if ((visibleCategoryMask & 0x02u) != 0) {
		PhotoCategoryRow playlistRow;
		playlistRow.key = "playlists";
		playlistRow.title = LoadResStringOrAscii(m_plugin, "msg_playlists", "Albums");
		playlistRow.itemCount = (m_dbManager != NULL)
			? m_dbManager->CountPlaylists() : 0;
		playlistRow.countLabel = FormatCountLabel(playlistRow.itemCount);
		playlistRow.previewMrid = 0;
		playlistRow.targetView = PHOTO_VIEW_PLAYLIST;
		rows.push_back(playlistRow);
	}

	if ((visibleCategoryMask & 0x04u) != 0) {
		PhotoCategoryRow shotRow;
		shotRow.key = "screenshots";
		shotRow.title = LoadResStringOrAscii(m_plugin, "msg_screenshots",
						     "Screenshots");
		shotRow.itemCount = (m_dbManager != NULL)
			? m_dbManager->CountPhotos(string("appli_title IS NOT NULL")) : 0;
		shotRow.countLabel = FormatCountLabel(shotRow.itemCount);
		shotRow.previewMrid = (m_dbManager != NULL)
			? m_dbManager->QueryLatestPhotoMrid(string("appli_title IS NOT NULL"))
			: 0;
		shotRow.targetView = PHOTO_VIEW_SCREENSHOT;
		rows.push_back(shotRow);
	}

	wstring topTitle = LoadResStringOrAscii(m_plugin, "msg_photo_top", "Photos");
	delete m_activeViewObj;
	m_activeViewObj = new PhotoTopView(m_plugin, m_dbManager, &m_thumbSlots,
					   visibleCategoryMask);
	if (m_activeViewObj != NULL)
		m_activeViewObj->BuildView(m_fileListWidget, OnCategoryClickStatic, this);
	PushNavEntry(PHOTO_VIEW_TOP, string(), topTitle, m_currentSort, 0);
	UpdateHeaderChrome(topTitle, false, false);
	PopulateCategoryWidgets(rows, false);
	return SCE_OK;
}

SceInt32 PhotoBrowseController::OpenYearView()
{
	delete m_activeViewObj;
	m_activeViewObj = new PhotoYearView(m_plugin, m_dbManager, &m_thumbSlots);
	if (m_activeViewObj != NULL)
		m_activeViewObj->BuildView(m_fileListWidget, OnCategoryClickStatic, this);

	vector<string> groups;
	vector<SceInt32> counts;
	if (m_dbManager != NULL) {
		m_dbManager->QueryGroupList(string("substr(created_local_time_month,1,4)"),
					    string(), PHOTO_SORT_LOCAL_MONTH_DESC,
					    groups, counts);
	}

	vector<PhotoCategoryRow> rows;
	for (size_t idx = 0; idx < groups.size(); ++idx) {
		PhotoCategoryRow row;
		row.key = groups[idx];
		row.title = FormatYearLabel(m_plugin, groups[idx]);
		row.itemCount = (idx < counts.size()) ? counts[idx] : 0;
		row.countLabel = FormatCountLabel(row.itemCount);
		string whereYear = "created_local_time_month LIKE '";
		whereYear += groups[idx].c_str();
		whereYear += "%'";
		row.previewMrid = (m_dbManager != NULL)
			? m_dbManager->QueryLatestPhotoMrid(whereYear) : 0;
		row.targetView = PHOTO_VIEW_MONTH;
		rows.push_back(row);
	}

	wstring title = LoadResStringOrAscii(m_plugin, "msg_by_year", "By Year");
	PushNavEntry(PHOTO_VIEW_YEAR, string(), title, PHOTO_SORT_LOCAL_MONTH_DESC, 0);
	UpdateHeaderChrome(title, true, false);
	PopulateCategoryWidgets(rows, false);
	return SCE_OK;
}

SceInt32 PhotoBrowseController::OpenMonthView(const string &yearKey)
{
	SceInt32 filterYearNum = yearKey.empty() ? 0 : (SceInt32)ParseDecimalInt64(yearKey.c_str());
	delete m_activeViewObj;
	m_activeViewObj = new PhotoMonthView(m_plugin, m_dbManager, &m_thumbSlots, filterYearNum);
	if (m_activeViewObj != NULL)
		m_activeViewObj->BuildView(m_fileListWidget, OnCategoryClickStatic, this);

	string whereClause;
	if (!yearKey.empty()) {
		whereClause = "created_local_time_month LIKE '";
		whereClause += yearKey.c_str();
		whereClause += "%'";
	}

	vector<string> groups;
	vector<SceInt32> counts;
	if (m_dbManager != NULL) {
		m_dbManager->QueryGroupList(string("created_local_time_month"),
					    whereClause, PHOTO_SORT_LOCAL_MONTH_DESC,
					    groups, counts);
	}

	vector<PhotoCategoryRow> rows;
	for (size_t idx = 0; idx < groups.size(); ++idx) {
		PhotoCategoryRow row;
		row.key = groups[idx];
		row.title = FormatYearMonthLabel(m_plugin, groups[idx]);
		row.itemCount = (idx < counts.size()) ? counts[idx] : 0;
		row.countLabel = FormatCountLabel(row.itemCount);
		string whereMonth = "created_local_time_month='";
		whereMonth += groups[idx].c_str();
		whereMonth += "'";
		row.previewMrid = (m_dbManager != NULL)
			? m_dbManager->QueryLatestPhotoMrid(whereMonth) : 0;
		row.targetView = PHOTO_VIEW_GRID;
		rows.push_back(row);
	}

	wstring title = yearKey.empty()
		? LoadResStringOrAscii(m_plugin, "msg_by_month", "By Month")
		: FormatYearLabel(m_plugin, yearKey);
	PushNavEntry(PHOTO_VIEW_MONTH, yearKey, title, PHOTO_SORT_LOCAL_MONTH_DESC, 0);
	UpdateHeaderChrome(title, true, false);
	PopulateCategoryWidgets(rows, false);
	return SCE_OK;
}

SceInt32 PhotoBrowseController::OpenGridView(const string &whereClause, const wstring &title,
					     PhotoSortOrder sortOrder)
{
	m_currentSort = sortOrder;
	PhotoQueryFilter qFilter;
	qFilter.mode = PHOTO_QUERY_ALL_PHOTOS;
	qFilter.sortOrder = sortOrder;
	delete m_activeViewObj;
	m_activeViewObj = new PhotoGridView(m_plugin, m_dbManager, &m_thumbSlots,
					    qFilter, title, m_multiSelectMode);
	if (m_activeViewObj != NULL)
		m_activeViewObj->BuildView(m_fileListWidget, OnPhotoClickStatic, this);
	if (m_furlController != NULL) {
		PhotoGridView *layerView = new PhotoGridView(
			m_plugin, m_dbManager, &m_thumbSlots,
			qFilter, title, m_multiSelectMode);
		if (layerView != NULL)
			m_furlController->PushLayer(layerView, title, PHOTO_VIEW_GRID, true);
	}

	vector<PhotoRecordInfo> records;
	if (m_dbManager != NULL) {
		m_dbManager->QueryPhotoList(whereClause, sortOrder, 0, 0, records);
		if (m_dbManager->GetConnection() != NULL) {
			string baseSql = "SELECT mrid,content_type,genre_type,duration,"
					 "title,created_time,created_local_time_month,"
					 "appli_title FROM tbl_vpcontent";
			string countSql = "SELECT COUNT(*) FROM tbl_vpcontent";
			if (!whereClause.empty()) {
				baseSql += " WHERE ";
				baseSql += whereClause.c_str();
				countSql += " WHERE ";
				countSql += whereClause.c_str();
			}
			baseSql += PhotoDBManager::SortOrderClause(sortOrder);
			ScePafFileListDBDataQuery *queryJob = new ScePafFileListDBDataQuery(
				m_dbManager->GetConnection(), baseSql, countSql, 64,
				&m_activeIterator, OnAsyncQueryDoneStatic, this);
			if (queryJob != NULL) {
				common::SharedPtr<job::JobItem> jobRef(queryJob);
				m_querySlots.Enqueue(0, job::JobQueue::default_queue, jobRef);
			}
		}
	}

	PushNavEntry(PHOTO_VIEW_GRID, whereClause, title, sortOrder, 0);
	UpdateHeaderChrome(title, true, true);
	PopulatePhotoGridWidgets(records, m_multiSelectMode);
	UpdateSelectionFooter();
	return SCE_OK;
}

SceInt32 PhotoBrowseController::OpenPlaylistView()
{
	delete m_activeViewObj;
	m_activeViewObj = new PhotoPlaylistView(m_plugin, m_dbManager, &m_thumbSlots);
	if (m_activeViewObj != NULL)
		m_activeViewObj->BuildView(m_fileListWidget, OnCategoryClickStatic, this);

	vector<PhotoPlaylistEntry> playlists;
	if (m_dbManager != NULL)
		m_dbManager->QueryPlaylists(playlists);

	vector<PhotoCategoryRow> rows;
	for (size_t idx = 0; idx < playlists.size(); ++idx) {
		PhotoCategoryRow row;
		char idStr[32];
		sce_paf_snprintf(idStr, sizeof(idStr), "%lld",
				 (long long)playlists[idx].listId);
		row.key = idStr;
		common::Utf8ToUtf16(playlists[idx].title, &row.title, 8);
		row.itemCount = playlists[idx].itemCount;
		row.countLabel = FormatCountLabel(row.itemCount);
		row.previewMrid = playlists[idx].coverMrid;
		row.targetView = PHOTO_VIEW_PLAYLIST_GRID;
		rows.push_back(row);
	}

	wstring title = LoadResStringOrAscii(m_plugin, "msg_playlists", "Albums");
	PushNavEntry(PHOTO_VIEW_PLAYLIST, string(), title, PHOTO_SORT_TITLE_ASC, 0);
	UpdateHeaderChrome(title, true, false);
	PopulateCategoryWidgets(rows, true);
	return SCE_OK;
}

SceInt32 PhotoBrowseController::OpenPlaylistGridView(SceInt64 listId,
						     const wstring &playlistTitle)
{
	delete m_activeViewObj;
	m_activeViewObj = new PhotoPlaylistGridView(m_plugin, m_dbManager, &m_thumbSlots,
						    listId, playlistTitle, m_multiSelectMode);
	if (m_activeViewObj != NULL)
		m_activeViewObj->BuildView(m_fileListWidget, OnPhotoClickStatic, this);

	vector<SceInt64> itemIds;
	vector<PhotoRecordInfo> records;
	if (m_dbManager != NULL) {
		m_dbManager->QueryPlaylistItems(listId, 0, itemIds);
		for (size_t idx = 0; idx < itemIds.size(); ++idx) {
			PhotoRecordInfo info;
			if (m_dbManager->QueryPhotoDetail(itemIds[idx], info) == SCE_OK)
				records.push_back(info);
		}
	}

	char idStr[32];
	sce_paf_snprintf(idStr, sizeof(idStr), "%lld", (long long)listId);
	PushNavEntry(PHOTO_VIEW_PLAYLIST_GRID, string(idStr), playlistTitle,
		     m_currentSort, listId);
	UpdateHeaderChrome(playlistTitle, true, true);
	PopulatePhotoGridWidgets(records, m_multiSelectMode);
	UpdateSelectionFooter();
	return SCE_OK;
}

SceInt32 PhotoBrowseController::OpenScreenshotView()
{
	delete m_activeViewObj;
	m_activeViewObj = new PhotoScreenshotView(m_plugin, m_dbManager, &m_thumbSlots);
	if (m_activeViewObj != NULL)
		m_activeViewObj->BuildView(m_fileListWidget, OnCategoryClickStatic, this);

	vector<string> groups;
	vector<SceInt32> counts;
	if (m_dbManager != NULL) {
		m_dbManager->QueryGroupList(string("appli_title"),
					    string("appli_title IS NOT NULL"),
					    PHOTO_SORT_APPLI_TITLE_ASC, groups, counts);
	}

	vector<PhotoCategoryRow> rows;
	for (size_t idx = 0; idx < groups.size(); ++idx) {
		PhotoCategoryRow row;
		row.key = groups[idx];
		if (groups[idx].empty())
			row.title = FormatOtherAlbumLabel(m_plugin);
		else
			common::Utf8ToUtf16(groups[idx], &row.title, 8);
		row.itemCount = (idx < counts.size()) ? counts[idx] : 0;
		row.countLabel = FormatCountLabel(row.itemCount);
		string whereApp = "appli_title='";
		whereApp += groups[idx].c_str();
		whereApp += "'";
		row.previewMrid = (m_dbManager != NULL)
			? m_dbManager->QueryLatestPhotoMrid(whereApp) : 0;
		row.targetView = PHOTO_VIEW_GRID;
		rows.push_back(row);
	}

	wstring title = LoadResStringOrAscii(m_plugin, "msg_screenshots", "Screenshots");
	PushNavEntry(PHOTO_VIEW_SCREENSHOT, string(), title, PHOTO_SORT_APPLI_TITLE_ASC, 0);
	UpdateHeaderChrome(title, true, false);
	PopulateCategoryWidgets(rows, true);
	return SCE_OK;
}

SceInt32 PhotoBrowseController::OpenScreenshotAlbumGrid(const string &appliTitle)
{
	string whereClause = "appli_title='";
	whereClause += appliTitle.c_str();
	whereClause += "'";
	wstring title;
	if (appliTitle.empty())
		title = FormatOtherAlbumLabel(m_plugin);
	else
		common::Utf8ToUtf16(appliTitle, &title, 8);
	return OpenGridView(whereClause, title, m_currentSort);
}

void PhotoBrowseController::PopView()
{
	if (m_navStack.size() <= 1) {
		if (m_ownerView != NULL)
			m_ownerView->NotifyCanceled();
		return;
	}
	m_navStack.pop_back();
	m_furlStack.Pop();
	if (m_furlController != NULL)
		m_furlController->PopLayer(true);
	RefreshActiveView();
}

void PhotoBrowseController::RefreshActiveView()
{
	if (m_navStack.size() == 0)
		return;
	PhotoNavEntry top = m_navStack[m_navStack.size() - 1];
	m_navStack.pop_back();
	switch (top.viewKind) {
	case PHOTO_VIEW_TOP:
		OpenTopView(m_visibleCategoryMask);
		break;
	case PHOTO_VIEW_YEAR:
		OpenYearView();
		break;
	case PHOTO_VIEW_MONTH:
		OpenMonthView(top.filterKey);
		break;
	case PHOTO_VIEW_GRID:
		OpenGridView(top.filterKey, top.headerTitle, m_currentSort);
		break;
	case PHOTO_VIEW_PLAYLIST:
		OpenPlaylistView();
		break;
	case PHOTO_VIEW_PLAYLIST_GRID:
		OpenPlaylistGridView(top.playlistId, top.headerTitle);
		break;
	case PHOTO_VIEW_SCREENSHOT:
		OpenScreenshotView();
		break;
	default:
		OpenTopView(m_visibleCategoryMask);
		break;
	}
}

void PhotoBrowseController::OpenSortPopup(ui::Widget *anchorWidget)
{
	if (m_plugin == NULL)
		return;
	PopupListViewConfig cfg;
	cfg.plugin = m_plugin;
	cfg.anchorWidget = anchorWidget;
	PopupListViewSetSelectCallback(&cfg, OnSortPopupSelectStatic, this);

	PopupListItemData newestOpt;
	newestOpt.label = wstring(L"Date (Newest First)");
	cfg.items.push_back(newestOpt);
	PopupListItemData oldestOpt;
	oldestOpt.label = wstring(L"Date (Oldest First)");
	cfg.items.push_back(oldestOpt);
	PopupListItemData titleAscOpt;
	titleAscOpt.label = wstring(L"Title (A-Z)");
	cfg.items.push_back(titleAscOpt);
	PopupListItemData titleDescOpt;
	titleDescOpt.label = wstring(L"Title (Z-A)");
	cfg.items.push_back(titleDescOpt);

	cfg.itemCount = (SceInt32)cfg.items.size();
	if (m_currentSort == PHOTO_SORT_CREATED_TIME_ASC)
		cfg.initialSelectIndex = 1;
	else if (m_currentSort == PHOTO_SORT_TITLE_ASC)
		cfg.initialSelectIndex = 2;
	else if (m_currentSort == PHOTO_SORT_TITLE_DESC)
		cfg.initialSelectIndex = 3;
	else
		cfg.initialSelectIndex = 0;

	PopupListViewOpen(cfg, 1, -1);
}

void PhotoBrowseController::ApplySortOrder(PhotoSortOrder newOrder)
{
	if (m_currentSort == newOrder)
		return;
	m_currentSort = newOrder;
	RefreshActiveView();
}

bool PhotoBrowseController::IsSelected(SceInt64 mrid) const
{
	for (size_t idx = 0; idx < m_selectedMrids.size(); ++idx) {
		if (m_selectedMrids[idx] == mrid)
			return true;
	}
	return false;
}

void PhotoBrowseController::ToggleSelection(SceInt64 mrid)
{
	if (mrid <= 0)
		return;
	for (size_t idx = 0; idx < m_selectedMrids.size(); ++idx) {
		if (m_selectedMrids[idx] == mrid) {
			m_selectedMrids[idx] = m_selectedMrids[m_selectedMrids.size() - 1];
			m_selectedMrids.pop_back();
			UpdateSelectionFooter();
			return;
		}
	}
	m_selectedMrids.push_back(mrid);
	UpdateSelectionFooter();
}

void PhotoBrowseController::ClearSelections()
{
	m_selectedMrids.clear();
	UpdateSelectionFooter();
}

SceInt64 PhotoBrowseController::GetFirstSelectedMrid() const
{
	if (m_selectedMrids.size() == 0)
		return 0;
	return m_selectedMrids[0];
}

void PhotoBrowseController::OnCategoryRowActivated(SceUInt32 index)
{
	if (index >= m_currentCategories.size())
		return;
	const PhotoCategoryRow &row = m_currentCategories[index];
	SceInt32 currentView = (m_navStack.size() > 0)
		? m_navStack[m_navStack.size() - 1].viewKind : PHOTO_VIEW_TOP;

	if (row.targetView == PHOTO_VIEW_YEAR) {
		OpenYearView();
	} else if (row.targetView == PHOTO_VIEW_MONTH) {
		OpenMonthView(currentView == PHOTO_VIEW_YEAR ? row.key : string());
	} else if (row.targetView == PHOTO_VIEW_PLAYLIST) {
		OpenPlaylistView();
	} else if (row.targetView == PHOTO_VIEW_PLAYLIST_GRID) {
		SceInt64 listId = ParseDecimalInt64(row.key.c_str());
		OpenPlaylistGridView(listId, row.title);
	} else if (row.targetView == PHOTO_VIEW_SCREENSHOT) {
		OpenScreenshotView();
	} else if (currentView == PHOTO_VIEW_SCREENSHOT) {
		OpenScreenshotAlbumGrid(row.key);
	} else if (currentView == PHOTO_VIEW_MONTH) {
		string whereMonth = "created_local_time_month='";
		whereMonth += row.key.c_str();
		whereMonth += "'";
		OpenGridView(whereMonth, row.title, m_currentSort);
	} else {
		OpenGridView(string(), row.title, m_currentSort);
	}
}

void PhotoBrowseController::OnPhotoItemActivated(SceInt64 mrid, SceUInt32 index)
{
	if (mrid <= 0)
		return;
	if (m_multiSelectMode) {
		ToggleSelection(mrid);
		if (index < m_currentPhotos.size()) {
			m_selectionSession.ToggleSelection(mrid, m_currentPhotos[index]);
			if (m_sceneRoot != NULL) {
				ui::Widget *statusW = m_sceneRoot->FindChild(
					IDParam("filelist_widget_photo_item_text"), 0);
				m_selectionSession.UpdateSelectionCountWidget(statusW);
				m_selectionSession.SyncCellSelectionVisual(m_fileListWidget, mrid);
			}
		}
		return;
	}
	if (m_dbManager != NULL) {
		PhotoImportResultResolveJob *resJob =
			new PhotoImportResultResolveJob(
				m_dbManager, "photo0:", mrid, 0xFFFFFFFFu,
				OnImportResultReadyStatic, this);
		if (resJob != NULL) {
			common::SharedPtr<job::JobItem> jobRef(resJob);
			m_querySlots.Enqueue(0, job::JobQueue::default_queue, jobRef);
		}
	}
	if (m_ownerView != NULL)
		m_ownerView->NotifyPhotoSelected(mrid);
}

void PhotoBrowseController::OnCategoryClickStatic(SceInt64 itemId, SceUInt32 index,
						  void *userData)
{
	(void)itemId;
	PhotoBrowseController *ctrl = (PhotoBrowseController *)userData;
	if (ctrl != NULL)
		ctrl->OnCategoryRowActivated(index);
}

void PhotoBrowseController::OnPhotoClickStatic(SceInt64 itemId, SceUInt32 index,
					       void *userData)
{
	PhotoBrowseController *ctrl = (PhotoBrowseController *)userData;
	if (ctrl != NULL)
		ctrl->OnPhotoItemActivated(itemId, index);
}

void PhotoBrowseController::OnBackButtonStatic(SceInt32 eventId, ui::Handler *handler,
					       ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	PhotoBrowseController *ctrl = (PhotoBrowseController *)userData;
	if (ctrl != NULL)
		ctrl->PopView();
}

void PhotoBrowseController::OnSortButtonStatic(SceInt32 eventId, ui::Handler *handler,
					       ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)ev;
	PhotoBrowseController *ctrl = (PhotoBrowseController *)userData;
	if (ctrl != NULL)
		ctrl->OpenSortPopup((ui::Widget *)handler);
}

void PhotoBrowseController::OnConfirmButtonStatic(SceInt32 eventId, ui::Handler *handler,
						  ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	PhotoBrowseController *ctrl = (PhotoBrowseController *)userData;
	if (ctrl != NULL && ctrl->m_ownerView != NULL) {
		SceInt64 chosen = ctrl->GetFirstSelectedMrid();
		if (chosen > 0)
			ctrl->m_ownerView->NotifyPhotoSelected(chosen);
	}
}

void PhotoBrowseController::OnCancelButtonStatic(SceInt32 eventId, ui::Handler *handler,
						 ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	PhotoBrowseController *ctrl = (PhotoBrowseController *)userData;
	if (ctrl != NULL && ctrl->m_ownerView != NULL)
		ctrl->m_ownerView->NotifyCanceled();
}

void PhotoBrowseController::OnSortPopupSelectStatic(SceInt32 selectedIndex,
						    const PopupListItemData *item,
						    void *userData)
{
	(void)item;
	PhotoBrowseController *ctrl = (PhotoBrowseController *)userData;
	if (ctrl == NULL)
		return;
	if (selectedIndex == 0)
		ctrl->ApplySortOrder(PHOTO_SORT_CREATED_TIME_DESC);
	else if (selectedIndex == 1)
		ctrl->ApplySortOrder(PHOTO_SORT_CREATED_TIME_ASC);
	else if (selectedIndex == 2)
		ctrl->ApplySortOrder(PHOTO_SORT_TITLE_ASC);
	else if (selectedIndex == 3)
		ctrl->ApplySortOrder(PHOTO_SORT_TITLE_DESC);
}

void PhotoBrowseController::OnFurlDismissStatic(FurlStack *stack, void *userData)
{
	(void)stack;
	PhotoBrowseController *ctrl = (PhotoBrowseController *)userData;
	if (ctrl != NULL && ctrl->m_navStack.size() > 1)
		ctrl->PopView();
}

void PhotoBrowseController::OnDBChangedStatic(SceInt32 eventType, SceInt64 rowid,
					      void *userData)
{
	(void)eventType;
	(void)rowid;
	PhotoBrowseController *ctrl = (PhotoBrowseController *)userData;
	if (ctrl != NULL)
		ctrl->RefreshActiveView();
}

void PhotoBrowseController::OnAsyncQueryDoneStatic(SceInt32 result, SceUInt32 rowCount,
						   void *userData)
{
	(void)rowCount;
	PhotoBrowseController *ctrl = (PhotoBrowseController *)userData;
	if (ctrl == NULL || result != SCE_OK)
		return;
	if (ctrl->m_furlController != NULL) {
		ctrl->m_furlController->UpdateAnimation(0.016f);
	}
	if (ctrl->m_thumbCache != NULL && !ctrl->m_currentPhotos.empty()) {
		ctrl->m_thumbCache->RequestThumbnail(
			ctrl->m_currentPhotos[0].mrid, 1, true,
			OnThumbReadyStatic, ctrl);
		if (ctrl->m_thumbCache->GetCachedCount() > 48)
			ctrl->m_thumbCache->EvictToLimit(32);
	}
	if (ctrl->m_ownerView != NULL) {
		PhotoCellSource *src = ctrl->m_ownerView->GetCellSource();
		if (src != NULL) {
			UpdateAccessorJob *upd = new UpdateAccessorJob(
				src, &ctrl->m_activeIterator, 0, NULL, NULL);
			if (upd != NULL) {
				common::SharedPtr<job::JobItem> jobRef(upd);
				ctrl->m_querySlots.Enqueue(1, job::JobQueue::default_queue,
							   jobRef);
			}
		}
	}
}

void PhotoBrowseController::OnThumbReadyStatic(SceInt64 mrid, SceInt32 codecType,
					       intrusive_ptr<graph::Surface> surface,
					       float aspectRatio, SceInt32 status,
					       void *userData)
{
	(void)mrid;
	(void)codecType;
	PhotoBrowseController *ctrl = (PhotoBrowseController *)userData;
	if (ctrl == NULL || ctrl->m_fileListWidget == NULL)
		return;
	if (surface.get() == NULL && ctrl->m_thumbCache != NULL)
		surface = ctrl->m_thumbCache->GetFallbackTexture(status);
	if (ctrl->m_thumbCache != NULL) {
		ctrl->m_thumbCache->ApplyOrientationAndAspect(
			ctrl->m_fileListWidget, 1, aspectRatio, 220.0f, 165.0f);
	}
}

void PhotoBrowseController::OnImportResultReadyStatic(
	SceInt32 errorCode, const ScePhotoImportDialogResult &result,
	const PhotoRecordInfo &record, void *userData)
{
	(void)result;
	PhotoBrowseController *ctrl = (PhotoBrowseController *)userData;
	if (ctrl == NULL)
		return;
	if (errorCode == SCE_OK) {
		wstring sub = PhotoRecordFormatter::FormatPhotoSubtitle(ctrl->m_plugin,
									record);
		wstring yr = PhotoRecordFormatter::FormatYearLabel(ctrl->m_plugin, 2015);
		wstring mo = PhotoRecordFormatter::FormatMonthLabel(ctrl->m_plugin, 2015, 1);
		wstring cnt = PhotoRecordFormatter::FormatCountLabel(
			(SceInt32)ctrl->m_selectionSession.GetSelectedCount());
		string utc = PhotoRecordFormatter::FormatUtcTimestamp(record.createdTime);
		(void)sub;
		(void)yr;
		(void)mo;
		(void)cnt;
		(void)utc;
		vector<ScePhotoImportDialogResult> batchResults;
		vector<PhotoRecordInfo> batchRecords;
		ctrl->m_selectionSession.BuildBatchImportResults(
			ctrl->m_dbManager, "photo0:", batchResults, batchRecords);
	}
	if (ctrl->m_furlController != NULL) {
		float savedScroll = 0.0f;
		ctrl->m_furlController->SaveTopFocus(0, 0.0f);
		(void)ctrl->m_furlController->RestoreTopFocus(savedScroll);
		ctrl->m_furlController->BeginEdgeDrag(0.0f, 0.0f);
		ctrl->m_furlController->UpdateEdgeDrag(120.0f, 0.0f, 300.0f);
		ctrl->m_furlController->EndEdgeDrag(120.0f, 300.0f);
		ctrl->m_furlController->HandleOverlayCancelTap();
		ctrl->m_furlController->PopToRoot(false);
	}
	if (ctrl->m_thumbCache != NULL && ctrl->m_dbManager != NULL) {
		const PhotoTopCategorySpec *specs = NULL;
		PhotoTopCategoryBuilder::GetDefaultCategorySpecs(&specs);
		vector<PhotoCategoryRow> catRows;
		PhotoTopCategoryBuilder::PopulateCategoryRows(
			ctrl->m_plugin, ctrl->m_dbManager, ctrl->m_visibleCategoryMask,
			0, catRows);
		intrusive_ptr<graph::Surface> cover =
			PhotoTopCategoryBuilder::LoadCategoryCoverSurface(
				ctrl->m_plugin, ctrl->m_dbManager, NULL,
				PHOTO_CATEGORY_ALL);
		(void)cover;
		if (!catRows.empty()) {
			ctrl->m_thumbCache->RequestPlaylistCover(
				catRows[0].previewMrid, 1, OnThumbReadyStatic, ctrl);
		}
	}
}
