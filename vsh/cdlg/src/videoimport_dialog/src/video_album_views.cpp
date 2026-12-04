/*
 * SceVideoImportDialogPlugin: Dedicated Sony video view hierarchy
 * (video_top_view, video_list_view, video_item_view, video_cell_source),
 * multi-titleId SQL builder (0x810155D4), batch category counter (0x8102BA2C),
 * and album cover thumbnail resolver (0x8101D7A8).
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <file/localfile.h>
#include <common/char_encoding.h>
#include <versatileparam/idparam.h>
#include <widget/w_file_list.h>
#include <widget/w_list_view.h>
#include <dbutil/connection.h>
#include <dbutil/statement.h>
#include <dbutil/rowid_result.h>
#include <dbutil/value.h>
#include "video_album_views.h"

using namespace paf;

static SceInt64 ReadAlbumColInt(const dbutil::Value &v)
{
	if (v.type == SQLITE_INTEGER)
		return v.data.integer;
	return 0;
}

static wstring LoadAlbumText(Plugin *plugin, const char *key, const char *fallback)
{
	if (plugin != NULL && key != NULL) {
		const wchar_t *res = plugin->GetString(IDParam(key));
		if (res != NULL && res[0] != 0)
			return wstring(res, sce_paf_wcslen(res));
	}
	wstring out;
	if (fallback != NULL)
		common::Utf8ToUtf16(string(fallback), &out, 8);
	return out;
}

string VideoMultiFilterQueryBuilder::BuildTitleIdOrClause(
	const vector<string> &titleIds)
{
	if (titleIds.empty())
		return string();
	string clause = " AND (";
	for (size_t i = 0; i < titleIds.size(); ++i) {
		if (i > 0)
			clause += " OR ";
		clause += "appli_title_id ='";
		clause += titleIds[i].c_str();
		clause += "'";
	}
	clause += ")";
	return clause;
}

string VideoMultiFilterQueryBuilder::BuildFilteredSelectSql(
	const VideoFilterCriteria &criteria)
{
	string sql;
	if (criteria.listId > 0) {
		char idBuf[32];
		sce_paf_snprintf(idBuf, sizeof(idBuf), "%lld", (long long)criteria.listId);
		sql = "SELECT mrid FROM tbl_vpcontent WHERE mrid IN "
		      "( SELECT item_id FROM tbl_avcontentitem WHERE list_id=";
		sql += idBuf;
		sql += ")";
		if (criteria.drmFreeOnly)
			sql += " AND drm_string IS NULL ";
	} else if (criteria.rentalOnly) {
		sql = "SELECT mrid FROM tbl_vpcontent WHERE expire_time IS NOT NULL";
	} else {
		sql = "SELECT mrid FROM tbl_vpcontent WHERE content_type='";
		sql += criteria.contentType.empty() ? "2" : criteria.contentType.c_str();
		sql += "'";
		if (criteria.drmFreeOnly)
			sql += " AND drm_string IS NULL ";
		if (criteria.mgvOnly)
			sql += " AND UPPER(content_path_ext)=UPPER('mgv')";
	}

	sql += BuildTitleIdOrClause(criteria.appliTitleIds).c_str();
	sql += VideoDBManager::SortOrderClause(criteria.sortOrder);

	if (criteria.maxRows > 0) {
		char limBuf[48];
		sce_paf_snprintf(limBuf, sizeof(limBuf), " LIMIT %d OFFSET %d",
				 (int)criteria.maxRows,
				 (int)(criteria.rowOffset > 0 ? criteria.rowOffset : 0));
		sql += limBuf;
	}
	return sql;
}

string VideoMultiFilterQueryBuilder::BuildFilteredCountSql(
	const VideoFilterCriteria &criteria)
{
	string sql;
	if (criteria.listId > 0) {
		char idBuf[32];
		sce_paf_snprintf(idBuf, sizeof(idBuf), "%lld", (long long)criteria.listId);
		sql = "SELECT count(mrid) FROM tbl_vpcontent WHERE mrid IN "
		      "( SELECT item_id FROM tbl_avcontentitem WHERE list_id=";
		sql += idBuf;
		sql += ")";
		if (criteria.drmFreeOnly)
			sql += " AND drm_string IS NULL";
	} else if (criteria.rentalOnly) {
		sql = "SELECT count(mrid) FROM tbl_vpcontent WHERE expire_time IS NOT NULL";
	} else {
		sql = "SELECT count(mrid) FROM tbl_vpcontent WHERE content_type='";
		sql += criteria.contentType.empty() ? "2" : criteria.contentType.c_str();
		sql += "'";
		if (criteria.drmFreeOnly)
			sql += " AND drm_string IS NULL";
		if (criteria.mgvOnly)
			sql += " AND UPPER(content_path_ext)=UPPER('mgv')";
	}
	sql += BuildTitleIdOrClause(criteria.appliTitleIds).c_str();
	return sql;
}

SceInt32 VideoMultiFilterQueryBuilder::LoadRecordBatch(
	VideoDBManager *dbManager, const vector<SceInt64> &mrids,
	SceInt32 titleMaxLen, vector<VideoRecordInfo> &outRecords)
{
	(void)titleMaxLen;
	outRecords.clear();
	if (dbManager == NULL)
		return -1;
	outRecords.reserve(mrids.size());
	for (size_t i = 0; i < mrids.size(); ++i) {
		VideoRecordInfo rec;
		if (VideoQueryBuilder::QueryVideoSummaryRow(dbManager, mrids[i], rec) == SCE_OK) {
			outRecords.push_back(rec);
		}
	}
	return SCE_OK;
}

SceInt32 VideoMultiFilterQueryBuilder::ExecuteFilteredQuery(
	VideoDBManager *dbManager, const VideoFilterCriteria &criteria,
	vector<VideoRecordInfo> &outRecords)
{
	outRecords.clear();
	if (dbManager == NULL || dbManager->GetConnection() == NULL)
		return -1;

	string sql = BuildFilteredSelectSql(criteria);
	dbutil::RefPtr<dbutil::Statement> stmt;
	if (dbManager->GetConnection()->Prepare(sql.c_str(), &stmt) != 0 ||
	    stmt.m_ptr == NULL) {
		return -1;
	}

	dbutil::RowidResult rids;
	rids.Load(dbManager->GetConnection(), stmt);
	vector<SceInt64> mridList;
	mridList.reserve(rids.m_rowids.size());
	for (size_t i = 0; i < rids.m_rowids.size(); ++i)
		mridList.push_back(rids.GetRowid((SceInt32)i));

	return LoadRecordBatch(dbManager, mridList, 128, outRecords);
}

static SceInt32 RunScalarCount(dbutil::Connection *conn, const char *sql)
{
	if (conn == NULL || sql == NULL)
		return 0;
	dbutil::RefPtr<dbutil::Statement> stmt;
	if (conn->Prepare(sql, &stmt) != 0 || stmt.m_ptr == NULL)
		return 0;
	if (stmt->Step(1) == SQLITE_ROW) {
		dbutil::Value val;
		if (stmt->GetValue(0, &val) == 0)
			return (SceInt32)ReadAlbumColInt(val);
	}
	return 0;
}

SceInt32 VideoCategoryBatchCounter::ComputeSummary(
	VideoDBManager *dbManager, const vector<string> &appliTitleIds,
	VideoCategoryCountSummary &outSummary)
{
	sce_paf_memset(&outSummary, 0, sizeof(outSummary));
	if (dbManager == NULL || dbManager->GetConnection() == NULL)
		return -1;
	dbutil::Connection *conn = dbManager->GetConnection();
	string appClause = VideoMultiFilterQueryBuilder::BuildTitleIdOrClause(appliTitleIds);

	string allSql = "SELECT count(mrid) FROM tbl_vpcontent WHERE content_type='2'";
	allSql += appClause.c_str();
	outSummary.allVideosCount = RunScalarCount(conn, allSql.c_str());

	string drmFreeSql =
		"SELECT count(mrid) FROM tbl_vpcontent WHERE content_type='2' AND drm_string IS NULL";
	drmFreeSql += appClause.c_str();
	outSummary.drmFreeVideosCount = RunScalarCount(conn, drmFreeSql.c_str());

	string mgvSql =
		"SELECT count(mrid) FROM tbl_vpcontent WHERE content_type='2' "
		"AND UPPER(content_path_ext)=UPPER('mgv')";
	mgvSql += appClause.c_str();
	outSummary.mgvVideosCount = RunScalarCount(conn, mgvSql.c_str());

	outSummary.rentalVideosCount = RunScalarCount(
		conn, "SELECT count(mrid) FROM tbl_vpcontent WHERE expire_time IS NOT NULL");
	outSummary.albumListsCount = RunScalarCount(
		conn, "SELECT count(mrid) FROM tbl_avcontentlist WHERE type='ALBUM'");
	outSummary.playlistListsCount = RunScalarCount(
		conn, "SELECT count(mrid) FROM tbl_avcontentlist WHERE type='PLAYLIST'");
	return SCE_OK;
}

SceInt32 VideoCategoryBatchCounter::CountAlbumItems(VideoDBManager *dbManager,
						    SceInt64 listId,
						    bool drmFreeOnly,
						    SceInt32 &outCount)
{
	outCount = 0;
	if (dbManager == NULL || dbManager->GetConnection() == NULL || listId <= 0)
		return -1;
	VideoFilterCriteria crit;
	crit.listId = listId;
	crit.drmFreeOnly = drmFreeOnly;
	string sql = VideoMultiFilterQueryBuilder::BuildFilteredCountSql(crit);
	outCount = RunScalarCount(dbManager->GetConnection(), sql.c_str());
	return SCE_OK;
}

SceInt32 VideoCategoryBatchCounter::QueryCoverForAlbum(VideoDBManager *dbManager,
						       SceInt64 listId,
						       SceInt32 systemParentalLevel,
						       VideoRecordInfo &outCoverRecord)
{
	if (dbManager == NULL || listId <= 0)
		return -1;
	vector<SceInt64> ids;
	if (dbManager->QueryAlbumItems(listId, ids) < 0 || ids.empty())
		return -1;
	for (size_t i = 0; i < ids.size(); ++i) {
		VideoRecordInfo rec;
		if (VideoQueryBuilder::QueryVideoSummaryRow(dbManager, ids[i], rec) == SCE_OK) {
			if (rec.status == 0 &&
			    (systemParentalLevel <= 0 ||
			     rec.parentalLevel <= systemParentalLevel)) {
				outCoverRecord = rec;
				return SCE_OK;
			}
		}
	}
	return -1;
}

intrusive_ptr<graph::Surface> VideoCategoryBatchCounter::LoadAlbumCoverSurface(
	Plugin *plugin, VideoDBManager *dbManager, SceInt64 listId,
	SceInt32 systemParentalLevel)
{
	VideoRecordInfo coverRec;
	if (QueryCoverForAlbum(dbManager, listId, systemParentalLevel, coverRec) == SCE_OK &&
	    !coverRec.iconPath.empty()) {
		string path = VideoQueryBuilder::ResolveVideoMountPath(
			coverRec.iconPath, "video0:");
		SceInt32 err = 0;
		common::SharedPtr<File> fp = LocalFile::Open(path.c_str(), 1, 0, &err);
		if (fp.get() != NULL && err >= 0) {
			graph::Surface::LoadOption opt;
			intrusive_ptr<graph::Surface> surf =
				graph::Surface::Load(NULL, fp, &opt);
			if (surf.get() != NULL)
				return surf;
		}
	}
	if (plugin != NULL)
		return plugin->GetTexture(IDParam("videoplayer_texture_folders_albums"));
	return intrusive_ptr<graph::Surface>();
}

VideoDBCellSource::VideoDBCellSource(Plugin *plugin, VideoDBManager *dbManager,
				     common::JobSlots *thumbSlots)
	: BasicCellSource()
	, m_plugin(plugin)
	, m_dbManager(dbManager)
	, m_thumbSlots(thumbSlots)
	, m_iterator()
	, m_records()
	, m_selectCb(NULL)
	, m_infoCb(NULL)
	, m_callbackUserData(NULL)
	, m_cellVisualSize(960.0f, 112.0f, 0.0f, 0.0f)
	, m_parentalLevel(0)
	, m_multiSelect(false)
{
}

VideoDBCellSource::~VideoDBCellSource()
{
	m_iterator.DisposeImmediate();
}

bool VideoDBCellSource::IsInherit(const char *typeName) const
{
	if (typeName != NULL && sce_paf_strcmp(typeName, TypeName()) == 0)
		return true;
	return BasicCellSource::IsInherit(typeName);
}

const char *VideoDBCellSource::GetTypeName(void) const
{
	return TypeName();
}

void VideoDBCellSource::SetActionCallbacks(VideoItemActionCallback selectCb,
					   VideoItemActionCallback infoCb,
					   void *userData)
{
	m_selectCb = selectCb;
	m_infoCb = infoCb;
	m_callbackUserData = userData;
}

SceInt32 VideoDBCellSource::ExecuteFilter(const VideoFilterCriteria &criteria)
{
	m_records.clear();
	if (m_dbManager == NULL || m_dbManager->GetConnection() == NULL)
		return -1;
	SceInt32 err = VideoMultiFilterQueryBuilder::ExecuteFilteredQuery(
		m_dbManager, criteria, m_records);
	string selSql = VideoMultiFilterQueryBuilder::BuildFilteredSelectSql(criteria);
	string cntSql = VideoMultiFilterQueryBuilder::BuildFilteredCountSql(criteria);
	m_iterator.Initialize(m_dbManager->GetConnection(), selSql, cntSql, 64);
	SetCellCount((SceUInt32)m_records.size(), 0);
	return err;
}

const VideoRecordInfo *VideoDBCellSource::GetCachedRecord(SceInt32 index) const
{
	if (index < 0 || (size_t)index >= m_records.size())
		return NULL;
	return &m_records[index];
}

void VideoDBCellSource::Update(ui::filelist::CellListAccessor &accessor)
{
	BasicCellSource::Update(accessor);
}

int64_t VideoDBCellSource::GetID(int32_t index)
{
	if (index >= 0 && (size_t)index < m_records.size())
		return m_records[index].mrid;
	return BasicCellSource::GetID(index);
}

intrusive_ptr<ui::filelist::Visualizer> VideoDBCellSource::GetVisualizer(
	ui::filelist::VisualizerBindParam &param)
{
	VideoDetailItemVisualizer *vis = new VideoDetailItemVisualizer(
		m_plugin, m_dbManager, m_thumbSlots, &m_iterator);
	if (vis != NULL) {
		vis->SetActionCallback(m_selectCb, m_callbackUserData);
		vis->SetInfoCallback(m_infoCb, m_callbackUserData);
		ui::ListItem *cell = vis->CreateVideoCell(param.m_parent,
							  (SceUInt32)param.m_index);
		const VideoRecordInfo *rec = GetCachedRecord(param.m_index);
		if (cell != NULL && rec != NULL) {
			vis->BindVideoRecord(cell, *rec, (SceUInt32)param.m_index,
					     m_multiSelect, false, m_parentalLevel);
		}
	}
	return intrusive_ptr<ui::filelist::Visualizer>(vis);
}

math::v4 VideoDBCellSource::GetVisualSize()
{
	return m_cellVisualSize;
}

void VideoDBCellSource::OnUpdated(void)
{
	BasicCellSource::OnUpdated();
}

VideoDBSegmentSource::VideoDBSegmentSource(Plugin *plugin)
	: BasicSegmentSource()
	, m_plugin(plugin)
	, m_headerTitles()
{
}

VideoDBSegmentSource::~VideoDBSegmentSource()
{
	ClearAllSegments();
}

bool VideoDBSegmentSource::IsInherit(const char *typeName) const
{
	if (typeName != NULL && sce_paf_strcmp(typeName, TypeName()) == 0)
		return true;
	return BasicSegmentSource::IsInherit(typeName);
}

const char *VideoDBSegmentSource::GetTypeName(void) const
{
	return TypeName();
}

void VideoDBSegmentSource::AddNamedSegment(
	const wstring &headerTitle,
	const intrusive_ptr<ui::filelist::CellSource> &source)
{
	SceInt32 segIndex = (SceInt32)m_headerTitles.size();
	m_headerTitles.push_back(headerTitle);
	SetSegment(segIndex, source);
}

void VideoDBSegmentSource::ClearAllSegments()
{
	m_headerTitles.clear();
	m_segments.clear();
	m_dirty = true;
}

ui::Widget *VideoDBSegmentSource::ScePafWidget_BC736EE9(
	ui::filelist::HeaderBindParam &param)
{
	if (m_plugin == NULL || param.m_parent == NULL)
		return NULL;
	Plugin::TemplateOpenParam tplParam;
	m_plugin->TemplateOpen(param.m_parent, IDParam("filelist_template_video_list"),
			       tplParam);
	ui::Widget *hdr = param.m_parent->FindChild(IDParam("filelist_widget_video_list"), 0);
	if (hdr != NULL && param.m_index >= 0 &&
	    (size_t)param.m_index < m_headerTitles.size()) {
		ui::Widget *btn = hdr->FindChild(
			IDParam("filelist_widget_video_list_button"), 0);
		if (btn != NULL)
			btn->SetString(m_headerTitles[param.m_index]);
	}
	return hdr;
}

void VideoDBSegmentSource::ScePafWidget_6B4F7595(int32_t index, int64_t id,
						 ui::Widget *widget)
{
	(void)index;
	(void)id;
	if (widget != NULL)
		widget->SetMetaAlpha(0.0f);
}

VideoListBaseView::VideoListBaseView(Plugin *plugin, VideoDBManager *dbManager,
				     common::JobSlots *thumbSlots)
	: m_plugin(plugin)
	, m_dbManager(dbManager)
	, m_thumbSlots(thumbSlots)
	, m_hostListWidget(NULL)
	, m_segSource()
	, m_cellSource()
	, m_sortOrder(VIDEO_SORT_TITLE_ASC)
	, m_headerTitle()
	, m_itemCount(0)
{
}

VideoListBaseView::~VideoListBaseView()
{
	TeardownView();
}

void VideoListBaseView::TeardownView()
{
	m_segSource = intrusive_ptr<VideoDBSegmentSource>();
	m_cellSource = intrusive_ptr<VideoDBCellSource>();
	m_hostListWidget = NULL;
	m_itemCount = 0;
}

void VideoListBaseView::RefreshView()
{
	if (m_hostListWidget != NULL)
		BuildView(m_hostListWidget, NULL, NULL, NULL);
}

void VideoListBaseView::AttachDBSource(ui::Widget *hostListWidget,
				       VideoDBCellSource *cellSource,
				       const wstring &segmentHeader)
{
	if (hostListWidget == NULL || cellSource == NULL)
		return;
	m_cellSource = intrusive_ptr<VideoDBCellSource>(cellSource);
	m_segSource = intrusive_ptr<VideoDBSegmentSource>(
		new VideoDBSegmentSource(m_plugin));
	if (m_segSource.get() != NULL) {
		intrusive_ptr<ui::filelist::CellSource> cptr(m_cellSource.get());
		m_segSource->AddNamedSegment(segmentHeader, cptr);
		if (hostListWidget->IsInherit(ui::FileList::TypeName())) {
			ui::FileList *fl = (ui::FileList *)hostListWidget;
			intrusive_ptr<ui::filelist::SegmentSource> sptr(m_segSource.get());
			fl->SetSegmentSource(sptr);
			fl->SetVerticalBarMargin(math::v4(0.0f, 8.0f, 0.0f, 8.0f));
		}
	}
}

VideoTopCategoryView::VideoTopCategoryView(Plugin *plugin, VideoDBManager *dbManager,
					   common::JobSlots *thumbSlots,
					   SceUInt32 visibleCategoryMask)
	: VideoListBaseView(plugin, dbManager, thumbSlots)
	, m_visibleCategoryMask(visibleCategoryMask)
	, m_rows()
	, m_visualizer(NULL)
{
}

VideoTopCategoryView::~VideoTopCategoryView()
{
	delete m_visualizer;
	m_visualizer = NULL;
}

SceInt32 VideoTopCategoryView::BuildView(ui::Widget *hostListWidget,
					 VideoItemActionCallback selectCb,
					 VideoItemActionCallback infoCb,
					 void *userData)
{
	(void)infoCb;
	m_hostListWidget = hostListWidget;
	m_rows.clear();
	m_headerTitle = LoadAlbumText(m_plugin, "video_top_view", "Videos");

	VideoCategoryCountSummary summary;
	vector<string> emptyFilter;
	VideoCategoryBatchCounter::ComputeSummary(m_dbManager, emptyFilter, summary);

	VideoTopRow allRow;
	allRow.categoryKind = VIDEO_CATEGORY_ALL;
	allRow.listId = 0;
	allRow.typeKey = "2";
	allRow.title = LoadAlbumText(m_plugin, "msg_all", "All");
	allRow.itemCount = summary.drmFreeVideosCount;
	allRow.countLabel = VideoMetadataFormatter::FormatCountTitle(
		summary.drmFreeVideosCount, false);
	allRow.previewMrid = 0;
	m_rows.push_back(allRow);

	if (summary.albumListsCount > 0 && (m_visibleCategoryMask & 0x2u) != 0) {
		VideoTopRow albRow;
		albRow.categoryKind = VIDEO_CATEGORY_ALBUM;
		albRow.listId = 0;
		albRow.typeKey = "ALBUM";
		albRow.title = LoadAlbumText(m_plugin, "msg_albums", "Albums");
		albRow.itemCount = summary.albumListsCount;
		albRow.countLabel = VideoMetadataFormatter::FormatCountTitle(
			summary.albumListsCount, true);
		albRow.previewMrid = 0;
		m_rows.push_back(albRow);
	}

	if (summary.playlistListsCount > 0 && (m_visibleCategoryMask & 0x4u) != 0) {
		VideoTopRow plRow;
		plRow.categoryKind = VIDEO_CATEGORY_PLAYLIST;
		plRow.listId = 0;
		plRow.typeKey = "PLAYLIST";
		plRow.title = LoadAlbumText(m_plugin, "msg_playlists", "Playlists");
		plRow.itemCount = summary.playlistListsCount;
		plRow.countLabel = VideoMetadataFormatter::FormatCountTitle(
			summary.playlistListsCount, true);
		plRow.previewMrid = 0;
		m_rows.push_back(plRow);
	}

	if (summary.rentalVideosCount > 0) {
		VideoTopRow rentRow;
		rentRow.categoryKind = VIDEO_CATEGORY_RENTAL;
		rentRow.listId = 0;
		rentRow.typeKey = "RENTAL";
		rentRow.title = LoadAlbumText(m_plugin, "msg_rentals", "Rentals");
		rentRow.itemCount = summary.rentalVideosCount;
		rentRow.countLabel = VideoMetadataFormatter::FormatCountTitle(
			summary.rentalVideosCount, false);
		rentRow.previewMrid = 0;
		m_rows.push_back(rentRow);
	}

	delete m_visualizer;
	m_visualizer = new VideoIconListVisualizer(m_plugin, m_dbManager, m_thumbSlots);
	if (m_visualizer != NULL && hostListWidget != NULL) {
		m_visualizer->SetActionCallback(selectCb, userData);
		for (size_t i = 0; i < m_rows.size(); ++i) {
			ui::ListItem *cell = m_visualizer->CreateAlbumCell(
				hostListWidget, (SceUInt32)i);
			if (cell != NULL)
				m_visualizer->BindTopRow(cell, m_rows[i], (SceUInt32)i);
		}
	}
	m_itemCount = (SceInt32)m_rows.size();
	return SCE_OK;
}

VideoAlbumCategoryView::VideoAlbumCategoryView(Plugin *plugin,
					       VideoDBManager *dbManager,
					       common::JobSlots *thumbSlots,
					       const string &listType,
					       const wstring &title)
	: VideoListBaseView(plugin, dbManager, thumbSlots)
	, m_listType(listType)
	, m_rows()
	, m_visualizer(NULL)
{
	m_headerTitle = title;
}

VideoAlbumCategoryView::~VideoAlbumCategoryView()
{
	delete m_visualizer;
	m_visualizer = NULL;
}

SceInt32 VideoAlbumCategoryView::BuildView(ui::Widget *hostListWidget,
					   VideoItemActionCallback selectCb,
					   VideoItemActionCallback infoCb,
					   void *userData)
{
	(void)infoCb;
	m_hostListWidget = hostListWidget;
	m_rows.clear();

	vector<VideoAlbumEntry> albums;
	if (m_dbManager != NULL)
		VideoQueryBuilder::QueryNonEmptyAlbums(m_dbManager, m_listType, albums);

	for (size_t i = 0; i < albums.size(); ++i) {
		SceInt32 drmFreeCount = albums[i].itemCount;
		VideoCategoryBatchCounter::CountAlbumItems(
			m_dbManager, albums[i].listId, true, drmFreeCount);
		intrusive_ptr<graph::Surface> cover =
			VideoCategoryBatchCounter::LoadAlbumCoverSurface(
				m_plugin, m_dbManager, albums[i].listId, 0);
		(void)cover;

		VideoTopRow row;
		row.categoryKind = VIDEO_CATEGORY_ALBUM;
		row.listId = albums[i].listId;
		row.typeKey = m_listType;
		common::Utf8ToUtf16(albums[i].title, &row.title, 8);
		row.itemCount = drmFreeCount;
		row.countLabel = VideoMetadataFormatter::FormatCountTitle(
			drmFreeCount, false);
		row.previewMrid = albums[i].coverMrid;
		m_rows.push_back(row);
	}

	delete m_visualizer;
	m_visualizer = new VideoIconListVisualizer(m_plugin, m_dbManager, m_thumbSlots);
	if (m_visualizer != NULL && hostListWidget != NULL) {
		m_visualizer->SetActionCallback(selectCb, userData);
		for (size_t i = 0; i < m_rows.size(); ++i) {
			ui::ListItem *cell = m_visualizer->CreateAlbumCell(
				hostListWidget, (SceUInt32)i);
			if (cell != NULL)
				m_visualizer->BindTopRow(cell, m_rows[i], (SceUInt32)i);
		}
	}
	m_itemCount = (SceInt32)m_rows.size();
	return SCE_OK;
}

VideoItemListView::VideoItemListView(Plugin *plugin, VideoDBManager *dbManager,
				     common::JobSlots *thumbSlots,
				     const VideoFilterCriteria &criteria,
				     const wstring &title,
				     SceInt32 systemParentalLevel,
				     bool multiSelect)
	: VideoListBaseView(plugin, dbManager, thumbSlots)
	, m_criteria(criteria)
	, m_parentalLevel(systemParentalLevel)
	, m_multiSelect(multiSelect)
{
	m_headerTitle = title;
	m_sortOrder = criteria.sortOrder;
}

VideoItemListView::~VideoItemListView()
{
}

SceInt32 VideoItemListView::BuildView(ui::Widget *hostListWidget,
				      VideoItemActionCallback selectCb,
				      VideoItemActionCallback infoCb,
				      void *userData)
{
	m_hostListWidget = hostListWidget;
	VideoDBCellSource *src = new VideoDBCellSource(m_plugin, m_dbManager,
						       m_thumbSlots);
	if (src == NULL)
		return -1;
	src->SetMultiSelect(m_multiSelect);
	src->SetParentalLevel(m_parentalLevel);
	src->SetActionCallbacks(selectCb, infoCb, userData);
	src->ExecuteFilter(m_criteria);
	m_itemCount = src->GetRecordCount();
	AttachDBSource(hostListWidget, src, m_headerTitle);
	return SCE_OK;
}

void VideoItemListView::SetSortOrder(VideoSortOrder order)
{
	m_sortOrder = order;
	m_criteria.sortOrder = order;
}
