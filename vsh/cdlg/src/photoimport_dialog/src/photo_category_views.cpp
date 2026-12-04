/*
 * ScePhotoImportDialogPlugin: All 7 Sony photo view subclasses and
 * CommonGuiDialog error/empty/DB-recovery prompt helpers.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include <versatileparam/idparam.h>
#include <widget/w_file_list.h>
#include <widget/w_list_view.h>
#include <widget/w_scroll_view_base.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include "photo_views.h"
#include "photo_category_views.h"

using namespace paf;

static wstring LookupPhotoText(Plugin *plugin, const char *resId, const char *fallback)
{
	if (plugin != NULL && resId != NULL) {
		const wchar_t *str = plugin->GetString(IDParam(resId));
		if (str != NULL && str[0] != L'\0')
			return wstring(str, sce_paf_wcslen(str));
	}
	wstring out;
	if (fallback != NULL)
		common::Utf8ToUtf16(string(fallback), &out, 8);
	return out;
}

PhotoListBaseView::PhotoListBaseView(Plugin *plugin, PhotoDBManager *dbManager,
				     common::JobSlots *thumbSlots)
	: m_plugin(plugin)
	, m_dbManager(dbManager)
	, m_thumbSlots(thumbSlots)
	, m_hostListWidget(NULL)
	, m_segSource()
	, m_cellSource()
	, m_sortOrder(PHOTO_SORT_CREATED_TIME_DESC)
	, m_headerTitle()
	, m_itemCount(0)
{
}

PhotoListBaseView::~PhotoListBaseView()
{
	TeardownView();
}

void PhotoListBaseView::TeardownView()
{
	m_segSource = intrusive_ptr<PhotoDBSegmentSource>();
	m_cellSource = intrusive_ptr<PhotoDBCellSource>();
	m_hostListWidget = NULL;
	m_itemCount = 0;
}

void PhotoListBaseView::RefreshView()
{
	if (m_hostListWidget != NULL)
		BuildView(m_hostListWidget, NULL, NULL);
}

void PhotoListBaseView::AttachDBSource(ui::Widget *hostListWidget,
				       PhotoDBCellSource *cellSource,
				       const wstring &segmentHeader)
{
	m_hostListWidget = hostListWidget;
	m_cellSource = intrusive_ptr<PhotoDBCellSource>(cellSource);
	m_segSource = intrusive_ptr<PhotoDBSegmentSource>(
		new PhotoDBSegmentSource(m_plugin));
	if (m_segSource.get() != NULL && m_cellSource.get() != NULL) {
		intrusive_ptr<ui::filelist::CellSource> baseCell(m_cellSource.get());
		m_segSource->AddNamedSegment(segmentHeader, baseCell);
	}
	if (hostListWidget != NULL && hostListWidget->IsInherit(ui::FileList::TypeName()) &&
	    m_segSource.get() != NULL) {
		ui::FileList *fl = (ui::FileList *)hostListWidget;
		intrusive_ptr<ui::filelist::SegmentSource> baseSeg(m_segSource.get());
		fl->SetSegmentSource(baseSeg);
		fl->SetSnapTime(200.0f);
		fl->EnableAnchor(true);
		fl->SetVerticalBarMargin(math::v4(0.0f, 8.0f, 0.0f, 8.0f));
	}
}

PhotoTopView::PhotoTopView(Plugin *plugin, PhotoDBManager *dbManager,
			   common::JobSlots *thumbSlots, SceUInt32 visibleCategoryMask)
	: PhotoListBaseView(plugin, dbManager, thumbSlots)
	, m_visibleCategoryMask(visibleCategoryMask)
	, m_rows()
	, m_visualizer(NULL)
{
	m_headerTitle = LookupPhotoText(plugin, "msg_photo_top", "Photos");
}

PhotoTopView::~PhotoTopView()
{
	delete m_visualizer;
	m_visualizer = NULL;
}

SceInt32 PhotoTopView::BuildView(ui::Widget *hostListWidget,
				 PhotoItemActionCallback actionCb, void *userData)
{
	m_hostListWidget = hostListWidget;
	m_rows.clear();
	if (m_visualizer == NULL)
		m_visualizer = new PhotoListVisualizer(m_plugin, m_dbManager, m_thumbSlots);
	if (m_visualizer != NULL && actionCb != NULL)
		m_visualizer->SetActionCallback(actionCb, userData);

	DBMultistageIteratorFactory32 factory(
		m_dbManager != NULL ? m_dbManager->GetConnection() : NULL, 32, 128);
	SceInt32 allCount = factory.ExecuteRowCount(
		string("tbl_vpcontent"),
		string("content_type='image' AND supported_version < '1800'"));

	if ((m_visibleCategoryMask & 0x01u) != 0) {
		PhotoCategoryRow allRow;
		allRow.key = "all";
		allRow.title = LookupPhotoText(m_plugin, "msg_all", "All");
		allRow.itemCount = allCount;
		allRow.countLabel = PhotoBrowseController::FormatCountLabel(allCount);
		allRow.previewMrid = (m_dbManager != NULL)
			? m_dbManager->QueryLatestPhotoMrid(string()) : 0;
		allRow.targetView = 3;
		m_rows.push_back(allRow);

		PhotoCategoryRow byYearRow;
		byYearRow.key = "year";
		byYearRow.title = LookupPhotoText(m_plugin, "msg_by_year", "By Year");
		byYearRow.itemCount = allCount;
		byYearRow.countLabel = PhotoBrowseController::FormatCountLabel(allCount);
		byYearRow.previewMrid = allRow.previewMrid;
		byYearRow.targetView = 1;
		m_rows.push_back(byYearRow);

		PhotoCategoryRow byMonthRow;
		byMonthRow.key = "month";
		byMonthRow.title = LookupPhotoText(m_plugin, "msg_by_month", "By Month");
		byMonthRow.itemCount = allCount;
		byMonthRow.countLabel = PhotoBrowseController::FormatCountLabel(allCount);
		byMonthRow.previewMrid = allRow.previewMrid;
		byMonthRow.targetView = 2;
		m_rows.push_back(byMonthRow);
	}

	if ((m_visibleCategoryMask & 0x02u) != 0) {
		SceInt32 plCount = factory.ExecuteRowCount(string("tbl_avcontentlist"),
							   string());
		PhotoCategoryRow plRow;
		plRow.key = "playlists";
		plRow.title = LookupPhotoText(m_plugin, "msg_playlists", "Albums");
		plRow.itemCount = plCount;
		plRow.countLabel = PhotoBrowseController::FormatCountLabel(plCount);
		plRow.previewMrid = 0;
		plRow.targetView = 4;
		m_rows.push_back(plRow);
	}

	if ((m_visibleCategoryMask & 0x04u) != 0) {
		SceInt32 shotCount = factory.ExecuteRowCount(
			string("tbl_vpcontent"),
			string("content_type='image' AND genre_type='screenshot'"));
		PhotoCategoryRow shotRow;
		shotRow.key = "screenshots";
		shotRow.title = LookupPhotoText(m_plugin, "msg_screenshots", "Screenshots");
		shotRow.itemCount = shotCount;
		shotRow.countLabel = PhotoBrowseController::FormatCountLabel(shotCount);
		shotRow.previewMrid = (m_dbManager != NULL)
			? m_dbManager->QueryLatestPhotoMrid(string("genre_type='screenshot'"))
			: 0;
		shotRow.targetView = 6;
		m_rows.push_back(shotRow);
	}

	m_itemCount = (SceInt32)m_rows.size();
	if (hostListWidget != NULL && m_visualizer != NULL) {
		for (size_t idx = 0; idx < m_rows.size(); ++idx) {
			ui::ListItem *cell = m_visualizer->CreateListCell(
				hostListWidget, (SceUInt32)idx);
			if (cell != NULL)
				m_visualizer->BindCategoryRow(cell, m_rows[idx],
							      (SceUInt32)idx);
		}
	}
	return SCE_OK;
}

PhotoYearView::PhotoYearView(Plugin *plugin, PhotoDBManager *dbManager,
			     common::JobSlots *thumbSlots)
	: PhotoListBaseView(plugin, dbManager, thumbSlots)
	, m_rows()
	, m_visualizer(NULL)
{
	m_headerTitle = LookupPhotoText(plugin, "msg_by_year", "By Year");
}

PhotoYearView::~PhotoYearView()
{
	delete m_visualizer;
	m_visualizer = NULL;
}

SceInt32 PhotoYearView::BuildView(ui::Widget *hostListWidget,
				  PhotoItemActionCallback actionCb, void *userData)
{
	m_hostListWidget = hostListWidget;
	m_rows.clear();
	if (m_visualizer == NULL)
		m_visualizer = new PhotoListVisualizer(m_plugin, m_dbManager, m_thumbSlots);
	if (m_visualizer != NULL && actionCb != NULL)
		m_visualizer->SetActionCallback(actionCb, userData);

	PhotoQueryFilter filter;
	filter.mode = PHOTO_QUERY_BY_YEAR_GROUP;
	PhotoBuiltQuery built;
	PhotoQueryBuilder::BuildQuery(filter, built);

	vector<string> groups;
	vector<SceInt32> counts;
	if (m_dbManager != NULL) {
		m_dbManager->QueryGroupList(string("substr(created_local_time_month,1,4)"),
					    string("content_type='image' AND supported_version < '1800'"),
					    PHOTO_SORT_LOCAL_MONTH_DESC, groups, counts);
	}
	for (size_t idx = 0; idx < groups.size(); ++idx) {
		PhotoCategoryRow row;
		row.key = groups[idx];
		row.title = PhotoBrowseController::FormatYearLabel(m_plugin, groups[idx]);
		row.itemCount = (idx < counts.size()) ? counts[idx] : 0;
		row.countLabel = PhotoBrowseController::FormatCountLabel(row.itemCount);
		string whereYear = "created_local_time_month LIKE '";
		whereYear += groups[idx].c_str();
		whereYear += "%'";
		row.previewMrid = (m_dbManager != NULL)
			? m_dbManager->QueryLatestPhotoMrid(whereYear) : 0;
		row.targetView = 2;
		m_rows.push_back(row);
	}

	m_itemCount = (SceInt32)m_rows.size();
	if (hostListWidget != NULL && m_visualizer != NULL) {
		for (size_t idx = 0; idx < m_rows.size(); ++idx) {
			ui::ListItem *cell = m_visualizer->CreateListCell(
				hostListWidget, (SceUInt32)idx);
			if (cell != NULL)
				m_visualizer->BindCategoryRow(cell, m_rows[idx],
							      (SceUInt32)idx);
		}
	}
	return SCE_OK;
}

PhotoMonthView::PhotoMonthView(Plugin *plugin, PhotoDBManager *dbManager,
			       common::JobSlots *thumbSlots, SceInt32 filterYear)
	: PhotoListBaseView(plugin, dbManager, thumbSlots)
	, m_filterYear(filterYear)
	, m_rows()
	, m_visualizer(NULL)
{
	if (filterYear > 0) {
		char yBuf[16];
		sce_paf_snprintf(yBuf, sizeof(yBuf), "%04d", (int)filterYear);
		m_headerTitle = PhotoBrowseController::FormatYearLabel(plugin, string(yBuf));
	} else {
		m_headerTitle = LookupPhotoText(plugin, "msg_by_month", "By Month");
	}
}

PhotoMonthView::~PhotoMonthView()
{
	delete m_visualizer;
	m_visualizer = NULL;
}

SceInt32 PhotoMonthView::BuildView(ui::Widget *hostListWidget,
				   PhotoItemActionCallback actionCb, void *userData)
{
	m_hostListWidget = hostListWidget;
	m_rows.clear();
	if (m_visualizer == NULL)
		m_visualizer = new PhotoListVisualizer(m_plugin, m_dbManager, m_thumbSlots);
	if (m_visualizer != NULL && actionCb != NULL)
		m_visualizer->SetActionCallback(actionCb, userData);

	PhotoQueryFilter filter;
	filter.mode = PHOTO_QUERY_BY_MONTH_GROUP;
	filter.year = m_filterYear;
	PhotoBuiltQuery built;
	PhotoQueryBuilder::BuildQuery(filter, built);

	string whereClause = "content_type='image' AND supported_version < '1800'";
	if (m_filterYear > 0) {
		char yFilter[64];
		sce_paf_snprintf(yFilter, sizeof(yFilter),
				 " AND created_local_time_month LIKE '%04d%%'",
				 (int)m_filterYear);
		whereClause += yFilter;
	}

	vector<string> groups;
	vector<SceInt32> counts;
	if (m_dbManager != NULL) {
		m_dbManager->QueryGroupList(string("created_local_time_month"),
					    whereClause, PHOTO_SORT_LOCAL_MONTH_DESC,
					    groups, counts);
	}
	for (size_t idx = 0; idx < groups.size(); ++idx) {
		PhotoCategoryRow row;
		row.key = groups[idx];
		row.title = PhotoBrowseController::FormatYearMonthLabel(m_plugin,
									groups[idx]);
		row.itemCount = (idx < counts.size()) ? counts[idx] : 0;
		row.countLabel = PhotoBrowseController::FormatCountLabel(row.itemCount);
		string whereMonth = "created_local_time_month='";
		whereMonth += groups[idx].c_str();
		whereMonth += "'";
		row.previewMrid = (m_dbManager != NULL)
			? m_dbManager->QueryLatestPhotoMrid(whereMonth) : 0;
		row.targetView = 3;
		m_rows.push_back(row);
	}

	m_itemCount = (SceInt32)m_rows.size();
	if (hostListWidget != NULL && m_visualizer != NULL) {
		for (size_t idx = 0; idx < m_rows.size(); ++idx) {
			ui::ListItem *cell = m_visualizer->CreateListCell(
				hostListWidget, (SceUInt32)idx);
			if (cell != NULL)
				m_visualizer->BindCategoryRow(cell, m_rows[idx],
							      (SceUInt32)idx);
		}
	}
	return SCE_OK;
}

PhotoGridView::PhotoGridView(Plugin *plugin, PhotoDBManager *dbManager,
			     common::JobSlots *thumbSlots, const PhotoQueryFilter &filter,
			     const wstring &title, bool multiSelect)
	: PhotoListBaseView(plugin, dbManager, thumbSlots)
	, m_filter(filter)
	, m_multiSelect(multiSelect)
{
	m_headerTitle = title;
	m_sortOrder = filter.sortOrder;
}

PhotoGridView::~PhotoGridView()
{
}

void PhotoGridView::SetSortOrder(PhotoSortOrder order)
{
	m_sortOrder = order;
	m_filter.sortOrder = order;
}

SceInt32 PhotoGridView::BuildView(ui::Widget *hostListWidget,
				  PhotoItemActionCallback actionCb, void *userData)
{
	PhotoDBCellSource *src = new PhotoDBCellSource(m_plugin, m_dbManager, m_thumbSlots);
	if (src == NULL)
		return -1;
	src->SetMultiSelect(m_multiSelect);
	src->SetActionCallback(actionCb, userData);
	src->ExecuteFilter(m_filter);
	m_itemCount = src->GetRecordCount();
	AttachDBSource(hostListWidget, src, m_headerTitle);
	return SCE_OK;
}

PhotoPlaylistView::PhotoPlaylistView(Plugin *plugin, PhotoDBManager *dbManager,
				     common::JobSlots *thumbSlots)
	: PhotoListBaseView(plugin, dbManager, thumbSlots)
	, m_rows()
	, m_visualizer(NULL)
{
	m_headerTitle = LookupPhotoText(plugin, "msg_playlists", "Albums");
}

PhotoPlaylistView::~PhotoPlaylistView()
{
	delete m_visualizer;
	m_visualizer = NULL;
}

SceInt32 PhotoPlaylistView::BuildView(ui::Widget *hostListWidget,
				      PhotoItemActionCallback actionCb, void *userData)
{
	m_hostListWidget = hostListWidget;
	m_rows.clear();
	if (m_visualizer == NULL) {
		m_visualizer = new PhotoIconListVisualizer(m_plugin, m_dbManager,
							   m_thumbSlots);
	}
	if (m_visualizer != NULL && actionCb != NULL)
		m_visualizer->SetActionCallback(actionCb, userData);

	vector<PhotoPlaylistEntry> playlists;
	if (m_dbManager != NULL)
		m_dbManager->QueryPlaylists(playlists);

	for (size_t idx = 0; idx < playlists.size(); ++idx) {
		PhotoCategoryRow row;
		char idStr[32];
		sce_paf_snprintf(idStr, sizeof(idStr), "%lld",
				 (long long)playlists[idx].listId);
		row.key = idStr;
		common::Utf8ToUtf16(playlists[idx].title, &row.title, 8);
		row.itemCount = playlists[idx].itemCount;
		row.countLabel = PhotoBrowseController::FormatCountLabel(row.itemCount);
		row.previewMrid = playlists[idx].coverMrid;
		row.targetView = 5;
		vector<SceUInt8> coverBlob;
		float coverAspect = 1.0f;
		PhotoQueryBuilder::LoadPlaylistCoverThumb(m_dbManager, playlists[idx].listId,
							  2, coverBlob, coverAspect);
		m_rows.push_back(row);
	}

	m_itemCount = (SceInt32)m_rows.size();
	if (hostListWidget != NULL && m_visualizer != NULL) {
		for (size_t idx = 0; idx < m_rows.size(); ++idx) {
			ui::ListItem *cell = m_visualizer->CreateSmallListCell(
				hostListWidget, (SceUInt32)idx);
			if (cell != NULL)
				m_visualizer->BindSmallCategoryRow(cell, m_rows[idx],
								   (SceUInt32)idx);
		}
	}
	return SCE_OK;
}

PhotoPlaylistGridView::PhotoPlaylistGridView(Plugin *plugin, PhotoDBManager *dbManager,
					     common::JobSlots *thumbSlots, SceInt64 listId,
					     const wstring &title, bool multiSelect)
	: PhotoListBaseView(plugin, dbManager, thumbSlots)
	, m_listId(listId)
	, m_multiSelect(multiSelect)
{
	m_headerTitle = title;
}

PhotoPlaylistGridView::~PhotoPlaylistGridView()
{
}

SceInt32 PhotoPlaylistGridView::BuildView(ui::Widget *hostListWidget,
					  PhotoItemActionCallback actionCb, void *userData)
{
	PhotoQueryFilter filter;
	filter.mode = PHOTO_QUERY_PLAYLIST_ITEMS;
	filter.playlistId = m_listId;
	filter.sortOrder = m_sortOrder;

	PhotoDBCellSource *src = new PhotoDBCellSource(m_plugin, m_dbManager, m_thumbSlots);
	if (src == NULL)
		return -1;
	src->SetMultiSelect(m_multiSelect);
	src->SetActionCallback(actionCb, userData);
	src->ExecuteFilter(filter);
	m_itemCount = src->GetRecordCount();
	AttachDBSource(hostListWidget, src, m_headerTitle);
	return SCE_OK;
}

PhotoScreenshotView::PhotoScreenshotView(Plugin *plugin, PhotoDBManager *dbManager,
					 common::JobSlots *thumbSlots)
	: PhotoListBaseView(plugin, dbManager, thumbSlots)
	, m_rows()
	, m_visualizer(NULL)
{
	m_headerTitle = LookupPhotoText(plugin, "msg_screenshots", "Screenshots");
}

PhotoScreenshotView::~PhotoScreenshotView()
{
	delete m_visualizer;
	m_visualizer = NULL;
}

SceInt32 PhotoScreenshotView::BuildView(ui::Widget *hostListWidget,
					PhotoItemActionCallback actionCb, void *userData)
{
	m_hostListWidget = hostListWidget;
	m_rows.clear();
	if (m_visualizer == NULL) {
		m_visualizer = new PhotoIconListVisualizer(m_plugin, m_dbManager,
							   m_thumbSlots);
	}
	if (m_visualizer != NULL && actionCb != NULL)
		m_visualizer->SetActionCallback(actionCb, userData);

	PhotoQueryFilter filter;
	filter.mode = PHOTO_QUERY_SCREENSHOT_GROUPS;
	PhotoBuiltQuery built;
	PhotoQueryBuilder::BuildQuery(filter, built);

	vector<string> groups;
	vector<SceInt32> counts;
	if (m_dbManager != NULL) {
		m_dbManager->QueryGroupList(
			string("appli_title"),
			string("content_type='image' AND genre_type='screenshot'"),
			PHOTO_SORT_APPLI_TITLE_ASC, groups, counts);
	}
	for (size_t idx = 0; idx < groups.size(); ++idx) {
		PhotoCategoryRow row;
		row.key = groups[idx];
		if (groups[idx].empty())
			row.title = PhotoBrowseController::FormatOtherAlbumLabel(m_plugin);
		else
			common::Utf8ToUtf16(groups[idx], &row.title, 8);
		row.itemCount = (idx < counts.size()) ? counts[idx] : 0;
		row.countLabel = PhotoBrowseController::FormatCountLabel(row.itemCount);
		string whereApp;
		if (groups[idx].empty()) {
			whereApp = "genre_type='screenshot' AND appli_title ISNULL";
		} else {
			whereApp = "genre_type='screenshot' AND appli_title='";
			whereApp += groups[idx].c_str();
			whereApp += "'";
		}
		row.previewMrid = (m_dbManager != NULL)
			? m_dbManager->QueryLatestPhotoMrid(whereApp) : 0;
		row.targetView = 3;
		m_rows.push_back(row);
	}

	m_itemCount = (SceInt32)m_rows.size();
	if (hostListWidget != NULL && m_visualizer != NULL) {
		for (size_t idx = 0; idx < m_rows.size(); ++idx) {
			ui::ListItem *cell = m_visualizer->CreateSmallListCell(
				hostListWidget, (SceUInt32)idx);
			if (cell != NULL)
				m_visualizer->BindSmallCategoryRow(cell, m_rows[idx],
								   (SceUInt32)idx);
		}
	}
	return SCE_OK;
}

class PhotoGuiDialogHandler : public CommonGuiDialogHandler {
public:
	PhotoGuiDialogHandler(PhotoDialogClosedCallback cb, void *userData)
		: m_callback(cb)
		, m_userData(userData)
	{
	}

	virtual ~PhotoGuiDialogHandler() {}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		if (m_callback != NULL)
			m_callback(button, m_userData);
	}

private:
	PhotoDialogClosedCallback m_callback;
	void *m_userData;
};

SceInt32 PhotoImportShowErrorPrompt(Plugin *plugin, SceInt32 errorCode,
				    PhotoDialogClosedCallback cb, void *userData)
{
	CommonGuiMessageDialogParam dlgParam;
	dlgParam.type = errorCode;
	dlgParam.resourcePlugin = plugin;
	dlgParam.handler = new PhotoGuiDialogHandler(cb, userData);
	return SceCommonGuiDialog_20B141F1(&dlgParam);
}

SceInt32 PhotoImportShowEmptyStoragePrompt(Plugin *plugin,
					   PhotoDialogClosedCallback cb, void *userData)
{
	CommonGuiLayoutDialogParam dlgParam;
	dlgParam.text = LookupPhotoText(plugin, "msg_no_photo",
					"There are no photos.");
	dlgParam.layout = SceCommonGuiDialog_AF75CA6D;
	dlgParam.handler = new PhotoGuiDialogHandler(cb, userData);
	return SceCommonGuiDialog_CCFCD9A6(&dlgParam);
}

SceInt32 PhotoImportShowDBRecoveryPrompt(Plugin *plugin,
					 PhotoDialogClosedCallback cb, void *userData)
{
	CommonGuiLayoutDialogParam dlgParam;
	dlgParam.text = LookupPhotoText(plugin, "msg_db_corrupt",
					"The database is corrupted. Rebuild it?");
	dlgParam.layout = SceCommonGuiDialog_6CD802FC;
	dlgParam.handler = new PhotoGuiDialogHandler(cb, userData);
	return SceCommonGuiDialog_CCFCD9A6(&dlgParam);
}

void PhotoImportClosePrompt(SceInt32 dialogId)
{
	if (dialogId >= 0)
		SceCommonGuiDialog_BC311DC0(dialogId);
}
