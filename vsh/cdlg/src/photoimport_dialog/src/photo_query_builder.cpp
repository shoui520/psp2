/*
 * ScePhotoImportDialogPlugin: Parameterized SQL query builder (0x81011D22,
 * 0x8100267C, 0x81002C78, 0x810031C6), DB-backed CellSource/SegmentSource,
 * Record metadata reader, and thumbnail/result validation helpers.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <file/file.h>
#include <file/localfile.h>
#include <common/char_encoding.h>
#include <versatileparam/idparam.h>
#include <graphics/surface/surface.h>
#include <widget/w_text.h>
#include "photo_query_builder.h"

using namespace paf;

static SceInt64 ReadRecInt64(dbutil::Record *rec, const char *colName)
{
	if (rec == NULL || colName == NULL)
		return 0;
	dbutil::Value val;
	string key(colName);
	if (rec->GetValue(key, &val) == 0 && val.type == SQLITE_INTEGER)
		return val.data.integer;
	return 0;
}

static string ReadRecText(dbutil::Record *rec, const char *colName)
{
	if (rec == NULL || colName == NULL)
		return string();
	dbutil::Value val;
	string key(colName);
	if (rec->GetValue(key, &val) == 0 && val.type == SQLITE_TEXT &&
	    val.data.text != NULL) {
		return string(val.data.text);
	}
	return string();
}

static void AppendBaseContentFilter(const PhotoQueryFilter &filter, string &whereClause)
{
	char verBuf[64];
	sce_paf_snprintf(verBuf, sizeof(verBuf), "supported_version < '%d'",
			 (int)filter.maxSupportedVersion);

	if (!filter.contentTypeFilter.empty()) {
		whereClause = "content_type='";
		whereClause += filter.contentTypeFilter.c_str();
		whereClause += "' AND ";
		whereClause += verBuf;
	} else if (filter.includeVideo) {
		whereClause = "(content_type='image' OR content_type='video') AND ";
		whereClause += verBuf;
	} else {
		whereClause = "content_type='image' AND ";
		whereClause += verBuf;
	}

	if (!filter.genreTypeFilter.empty()) {
		whereClause += " AND (genre_type='";
		whereClause += filter.genreTypeFilter.c_str();
		whereClause += "')";
	} else if (!filter.includePanorama) {
		whereClause += " AND (genre_type ISNULL OR genre_type != 'panorama')";
	}
}

/*
 * Builds complete SQL SELECT + COUNT queries and bind parameters across all 10
 * Sony query modes matching 0x81011D22.
 */
SceInt32 PhotoQueryBuilder::BuildQuery(const PhotoQueryFilter &filter,
				       PhotoBuiltQuery &outQuery)
{
	outQuery.selectSql.clear();
	outQuery.countSql.clear();
	outQuery.columnsSpec.clear();
	outQuery.bindStrings.clear();
	outQuery.bindIntegers.clear();
	outQuery.hasNullAppliFilter = false;

	string baseWhere;
	AppendBaseContentFilter(filter, baseWhere);

	switch (filter.mode) {
	case PHOTO_QUERY_ALL_PHOTOS:
		outQuery.columnsSpec = "content_type,genre_type,duration";
		outQuery.selectSql = "SELECT mrid FROM tbl_vpcontent WHERE ";
		outQuery.selectSql += baseWhere.c_str();
		outQuery.selectSql += PhotoDBManager::SortOrderClause(filter.sortOrder);
		outQuery.countSql = "SELECT count(*) FROM tbl_vpcontent WHERE ";
		outQuery.countSql += baseWhere.c_str();
		break;

	case PHOTO_QUERY_BY_YEAR_GROUP:
		outQuery.columnsSpec = "created_time,created_local_time_month";
		outQuery.selectSql =
			"SELECT substr(created_local_time_month,1,4),count(*) "
			"FROM tbl_vpcontent WHERE ";
		outQuery.selectSql += baseWhere.c_str();
		outQuery.selectSql += " GROUP BY substr(created_local_time_month,1,4)";
		outQuery.selectSql += PhotoDBManager::SortOrderClause(
			PHOTO_SORT_LOCAL_MONTH_DESC);
		outQuery.countSql =
			"SELECT count(DISTINCT substr(created_local_time_month,1,4)) "
			"FROM tbl_vpcontent WHERE ";
		outQuery.countSql += baseWhere.c_str();
		break;

	case PHOTO_QUERY_BY_MONTH_GROUP:
		outQuery.columnsSpec = "created_time,created_local_time_month";
		outQuery.selectSql =
			"SELECT created_local_time_month,count(*) FROM tbl_vpcontent WHERE ";
		outQuery.selectSql += baseWhere.c_str();
		if (filter.year > 0) {
			char pat[32];
			sce_paf_snprintf(pat, sizeof(pat), "%04d-__-__", (int)filter.year);
			outQuery.selectSql += " AND date(created_time) LIKE ?";
			outQuery.bindStrings.push_back(string(pat));
		}
		outQuery.selectSql += " GROUP BY created_local_time_month";
		outQuery.selectSql += PhotoDBManager::SortOrderClause(
			PHOTO_SORT_LOCAL_MONTH_DESC);
		outQuery.countSql =
			"SELECT count(DISTINCT created_local_time_month) "
			"FROM tbl_vpcontent WHERE ";
		outQuery.countSql += baseWhere.c_str();
		break;

	case PHOTO_QUERY_IN_YEAR:
		return BuildYearFilter(filter.year, filter.sortOrder, outQuery);

	case PHOTO_QUERY_IN_MONTH:
		return BuildMonthFilter(filter.year, filter.month, filter.sortOrder, outQuery);

	case PHOTO_QUERY_PLAYLISTS:
		outQuery.columnsSpec = "title,type";
		outQuery.selectSql = "SELECT id,title,type FROM tbl_avcontentlist";
		outQuery.selectSql += PhotoDBManager::SortOrderClause(PHOTO_SORT_TITLE_ASC);
		outQuery.countSql = "SELECT count(*) FROM tbl_avcontentlist";
		break;

	case PHOTO_QUERY_PLAYLIST_ITEMS: {
		char idBuf[64];
		sce_paf_snprintf(idBuf, sizeof(idBuf), "%lld", (long long)filter.playlistId);
		outQuery.columnsSpec = "content_type,genre_type,duration";
		outQuery.selectSql = "SELECT item_id FROM tbl_avcontentitem WHERE list_id=";
		outQuery.selectSql += idBuf;
		outQuery.selectSql += " ORDER BY created_time DESC";
		outQuery.countSql = "SELECT count(*) FROM tbl_avcontentitem WHERE list_id=";
		outQuery.countSql += idBuf;
		break;
	}

	case PHOTO_QUERY_SCREENSHOT_GROUPS:
		outQuery.columnsSpec = "appli_title,appli_title_for_sort";
		outQuery.selectSql =
			"SELECT appli_title,count(*) FROM tbl_vpcontent WHERE ";
		outQuery.selectSql += baseWhere.c_str();
		outQuery.selectSql += " AND (genre_type='screenshot') GROUP BY appli_title";
		outQuery.selectSql += PhotoDBManager::SortOrderClause(
			PHOTO_SORT_APPLI_TITLE_ASC);
		outQuery.countSql =
			"SELECT count(DISTINCT appli_title) FROM tbl_vpcontent WHERE ";
		outQuery.countSql += baseWhere.c_str();
		outQuery.countSql += " AND (genre_type='screenshot')";
		break;

	case PHOTO_QUERY_SCREENSHOT_APP:
		return BuildScreenshotFilter(filter.appliTitle, false, filter.sortOrder,
					     outQuery);

	case PHOTO_QUERY_SCREENSHOT_OTHER:
		return BuildScreenshotFilter(string(), true, filter.sortOrder, outQuery);

	default:
		return -1;
	}

	return SCE_OK;
}

/* Matches Sony 0x8100267C: appli_title=? / appli_title ISNULL */
SceInt32 PhotoQueryBuilder::BuildScreenshotFilter(const string &appliTitle, bool isNullApp,
						  PhotoSortOrder sortOrder,
						  PhotoBuiltQuery &outQuery)
{
	outQuery.columnsSpec = "appli_title,appli_title_for_sort";
	outQuery.bindStrings.clear();
	outQuery.bindIntegers.clear();
	outQuery.hasNullAppliFilter = isNullApp;

	string base = " FROM tbl_vpcontent WHERE content_type='image' "
		      "AND supported_version < '1800' AND genre_type='screenshot'";
	if (isNullApp) {
		base += " AND appli_title ISNULL";
	} else {
		base += " AND appli_title=?";
		outQuery.bindStrings.push_back(appliTitle);
	}

	outQuery.selectSql = "SELECT mrid";
	outQuery.selectSql += base.c_str();
	outQuery.selectSql += PhotoDBManager::SortOrderClause(sortOrder);
	outQuery.countSql = "SELECT count(*)";
	outQuery.countSql += base.c_str();
	return SCE_OK;
}

/* Matches Sony 0x81002C78: date(created_time) LIKE '%04d-%02d-__' */
SceInt32 PhotoQueryBuilder::BuildMonthFilter(SceInt32 year, SceInt32 month,
					     PhotoSortOrder sortOrder,
					     PhotoBuiltQuery &outQuery)
{
	outQuery.columnsSpec = "created_time,created_local_time_month";
	outQuery.bindStrings.clear();
	outQuery.bindIntegers.clear();
	outQuery.hasNullAppliFilter = false;

	char pat[32];
	sce_paf_snprintf(pat, sizeof(pat), "%04d-%02d-__", (int)year, (int)month);
	outQuery.bindStrings.push_back(string(pat));

	string base = " FROM tbl_vpcontent WHERE content_type='image' "
		      "AND supported_version < '1800' AND date(created_time) LIKE ?";
	outQuery.selectSql = "SELECT mrid";
	outQuery.selectSql += base.c_str();
	outQuery.selectSql += PhotoDBManager::SortOrderClause(sortOrder);
	outQuery.countSql = "SELECT count(*)";
	outQuery.countSql += base.c_str();
	return SCE_OK;
}

/* Matches Sony 0x810031C6: date(created_time) LIKE '%04d-__-__' */
SceInt32 PhotoQueryBuilder::BuildYearFilter(SceInt32 year, PhotoSortOrder sortOrder,
					    PhotoBuiltQuery &outQuery)
{
	outQuery.columnsSpec = "created_time,created_local_time_month";
	outQuery.bindStrings.clear();
	outQuery.bindIntegers.clear();
	outQuery.hasNullAppliFilter = false;

	char pat[32];
	sce_paf_snprintf(pat, sizeof(pat), "%04d-__-__", (int)year);
	outQuery.bindStrings.push_back(string(pat));

	string base = " FROM tbl_vpcontent WHERE content_type='image' "
		      "AND supported_version < '1800' AND date(created_time) LIKE ?";
	outQuery.selectSql = "SELECT mrid";
	outQuery.selectSql += base.c_str();
	outQuery.selectSql += PhotoDBManager::SortOrderClause(sortOrder);
	outQuery.countSql = "SELECT count(*)";
	outQuery.countSql += base.c_str();
	return SCE_OK;
}

SceInt32 PhotoQueryBuilder::PrepareBoundStatement(dbutil::Connection *connection,
						  const PhotoBuiltQuery &built,
						  dbutil::RefPtr<dbutil::Statement> *outStmt)
{
	if (connection == NULL || outStmt == NULL || built.selectSql.empty())
		return -1;
	SceInt32 ret = connection->Prepare(built.selectSql, outStmt);
	if (ret < 0 || outStmt->operator->() == NULL)
		return ret < 0 ? ret : -1;

	size_t totalBinds = built.bindStrings.size() + built.bindIntegers.size();
	if (totalBinds > 0) {
		vector<dbutil::Value> vals;
		vals.reserve(totalBinds);
		for (size_t idx = 0; idx < built.bindStrings.size(); ++idx) {
			dbutil::Value v;
			v.type = SQLITE_TEXT;
			v.size = (int)built.bindStrings[idx].size();
			v.data.text = (char *)built.bindStrings[idx].c_str();
			vals.push_back(v);
		}
		for (size_t idx = 0; idx < built.bindIntegers.size(); ++idx) {
			dbutil::Value v;
			v.type = SQLITE_INTEGER;
			v.size = sizeof(SceInt64);
			v.data.integer = built.bindIntegers[idx];
			vals.push_back(v);
		}
		(*outStmt)->BindAll(&vals[0], (int)vals.size());
	}
	return SCE_OK;
}

/* Reads content_type, genre_type, duration, title, created_time via dbutil::Record */
SceInt32 PhotoQueryBuilder::LoadRecordMetadata(dbutil::Connection *connection, SceInt64 mrid,
					       PhotoRecordInfo &outInfo)
{
	if (connection == NULL || mrid <= 0)
		return -1;

	dbutil::RefPtr<dbutil::Record> rec;
	SceInt32 ret = connection->OpenRecord(
		string("main"), string("tbl_vpcontent"), mrid,
		string("content_type,genre_type,duration,title,created_time,"
		       "created_local_time_month,appli_title,width,height,orientation_type"),
		&rec);
	if (ret < 0 || rec.operator->() == NULL)
		return ret < 0 ? ret : -1;

	outInfo.mrid = mrid;
	outInfo.contentType = (SceInt32)ReadRecInt64(rec.operator->(), "content_type");
	outInfo.genreType = (SceInt32)ReadRecInt64(rec.operator->(), "genre_type");
	outInfo.duration = (SceInt32)ReadRecInt64(rec.operator->(), "duration");
	outInfo.width = (SceInt32)ReadRecInt64(rec.operator->(), "width");
	outInfo.height = (SceInt32)ReadRecInt64(rec.operator->(), "height");
	outInfo.orientationType = (SceInt32)ReadRecInt64(rec.operator->(), "orientation_type");
	outInfo.title = ReadRecText(rec.operator->(), "title");
	outInfo.createdTime = ReadRecText(rec.operator->(), "created_time");
	outInfo.createdLocalMonth = ReadRecText(rec.operator->(), "created_local_time_month");
	outInfo.appliTitle = ReadRecText(rec.operator->(), "appli_title");
	return SCE_OK;
}

/* Matches Sony 0x81022E58: playlist cover icon lookup via tbl_avcontentitem -> tbl_icon */
SceInt32 PhotoQueryBuilder::LoadPlaylistCoverThumb(PhotoDBManager *dbManager, SceInt64 listId,
						   SceInt32 codecType,
						   vector<SceUInt8> &outBlob,
						   float &outAspectRatio)
{
	if (dbManager == NULL || listId <= 0)
		return -1;
	vector<SceInt64> itemIds;
	if (dbManager->QueryPlaylistItems(listId, 0, itemIds) < 0 || itemIds.size() == 0)
		return -1;

	for (size_t idx = 0; idx < itemIds.size(); ++idx) {
		SceInt32 status = 0;
		if (dbManager->QueryPhotoStatus(itemIds[idx], status) == SCE_OK &&
		    status == 0) {
			if (dbManager->QueryThumbnail(itemIds[idx], codecType,
						      outBlob, outAspectRatio) == SCE_OK) {
				return SCE_OK;
			}
		}
	}
	return -1;
}

/* Matches Sony 0x81022694: status check + tbl_icon blob/path decode via Surface::Load */
intrusive_ptr<graph::Surface> PhotoQueryBuilder::DecodeThumbnailSurface(
	PhotoDBManager *dbManager, graph::SurfacePool *pool,
	SceInt64 contentId, SceInt32 codecType, bool checkStatus, SceInt32 &outStatus)
{
	outStatus = 0;
	if (dbManager == NULL || contentId <= 0)
		return intrusive_ptr<graph::Surface>();

	if (checkStatus) {
		if (dbManager->QueryPhotoStatus(contentId, outStatus) < 0)
			outStatus = 1;
		if (outStatus != 0)
			return intrusive_ptr<graph::Surface>();
	}

	vector<SceUInt8> blob;
	float aspect = 1.0f;
	if (dbManager->QueryThumbnail(contentId, codecType, blob, aspect) == SCE_OK &&
	    blob.size() > 0) {
		graph::Surface::LoadOption loadOpt;
		return graph::Surface::Load(pool, &blob[0], (SceInt64)blob.size(), &loadOpt);
	}

	string thumbPath;
	if (dbManager->QueryThumbnailPath(contentId, codecType, thumbPath, blob) == SCE_OK) {
		if (blob.size() > 0) {
			graph::Surface::LoadOption loadOpt;
			return graph::Surface::Load(pool, &blob[0], (SceInt64)blob.size(),
						    &loadOpt);
		}
		if (!thumbPath.empty()) {
			SceInt32 openErr = 0;
			common::SharedPtr<File> file =
				LocalFile::Open(thumbPath.c_str(), 1, 0, &openErr);
			if (file.get() != NULL && openErr >= 0) {
				graph::Surface::LoadOption loadOpt;
				return graph::Surface::Load(pool, file, &loadOpt);
			}
		}
	}
	return intrusive_ptr<graph::Surface>();
}

/* Matches Sony 0x8101CFFC: full selected photo lookup, status & codec validation, path mapping */
SceInt32 PhotoQueryBuilder::ValidateAndFillImportResult(
	PhotoDBManager *dbManager, const char *mountPoint, SceInt64 selectedMrid,
	SceUInt32 allowedCodecMask, ScePhotoImportDialogResult &outResult,
	PhotoRecordInfo &outRecord)
{
	sce_paf_memset(&outResult, 0, sizeof(outResult));
	outResult.result = SCE_COMMON_DIALOG_RESULT_USER_CANCELED;
	if (dbManager == NULL || selectedMrid <= 0)
		return -1;

	SceInt32 status = 0;
	if (dbManager->QueryPhotoStatus(selectedMrid, status) < 0 || status != 0)
		return -1;

	SceInt32 contentType = 0;
	SceInt32 duration = 0;
	dbManager->QueryPhotoContentMeta(selectedMrid, contentType, duration);

	if (dbManager->QueryPhotoDetail(selectedMrid, outRecord) < 0)
		return -1;
	outRecord.contentType = contentType;
	outRecord.duration = duration;

	if (allowedCodecMask != 0 && outRecord.codecType > 0) {
		SceUInt32 bit = 1u << (SceUInt32)(outRecord.codecType & 31);
		if ((allowedCodecMask & bit) == 0 && allowedCodecMask != 0xFFFFFFFFu)
			return -2;
	}

	string resolved = PhotoDBManager::ResolvePhotoMountPath(outRecord.contentPath,
								mountPoint);
	outRecord.contentPath = resolved;
	outResult.result = SCE_COMMON_DIALOG_RESULT_OK;
	return SCE_OK;
}

PhotoDBCellSource::PhotoDBCellSource(Plugin *plugin, PhotoDBManager *dbManager,
				     common::JobSlots *thumbSlots)
	: BasicCellSource()
	, m_plugin(plugin)
	, m_dbManager(dbManager)
	, m_thumbSlots(thumbSlots)
	, m_iterator()
	, m_records()
	, m_actionCb(NULL)
	, m_actionUserData(NULL)
	, m_cellVisualSize(220.0f, 165.0f, 0.0f, 0.0f)
	, m_multiSelect(false)
{
}

PhotoDBCellSource::~PhotoDBCellSource()
{
	m_iterator.DisposeImmediate();
}

bool PhotoDBCellSource::IsInherit(const char *typeName) const
{
	if (typeName != NULL && sce_paf_strcmp(typeName, TypeName()) == 0)
		return true;
	return BasicCellSource::IsInherit(typeName);
}

const char *PhotoDBCellSource::GetTypeName(void) const
{
	return TypeName();
}

void PhotoDBCellSource::SetActionCallback(PhotoItemActionCallback cb, void *userData)
{
	m_actionCb = cb;
	m_actionUserData = userData;
}

SceInt32 PhotoDBCellSource::ExecuteFilter(const PhotoQueryFilter &filter)
{
	m_records.clear();
	if (m_dbManager == NULL || m_dbManager->GetConnection() == NULL)
		return -1;

	PhotoBuiltQuery built;
	if (PhotoQueryBuilder::BuildQuery(filter, built) < 0)
		return -1;

	dbutil::RefPtr<dbutil::Statement> stmt;
	if (PhotoQueryBuilder::PrepareBoundStatement(m_dbManager->GetConnection(),
						     built, &stmt) < 0) {
		return -1;
	}

	dbutil::RowidResult rowids;
	rowids.Load(m_dbManager->GetConnection(), stmt);
	SceInt32 count = (SceInt32)rowids.m_rowids.size();
	m_records.reserve((size_t)count);
	for (SceInt32 idx = 0; idx < count; ++idx) {
		SceInt64 mrid = rowids.GetRowid(idx);
		PhotoRecordInfo rec;
		rec.mrid = mrid;
		rec.contentType = 0;
		rec.genreType = 0;
		rec.duration = 0;
		rec.width = 0;
		rec.height = 0;
		rec.orientationType = 0;
		rec.codecType = 0;
		PhotoQueryBuilder::LoadRecordMetadata(m_dbManager->GetConnection(),
						      mrid, rec);
		m_records.push_back(rec);
	}

	m_iterator.Initialize(m_dbManager->GetConnection(), built.selectSql,
			      built.countSql, 64);
	SetCellCount((SceUInt32)m_records.size(), 0);
	return SCE_OK;
}

const PhotoRecordInfo *PhotoDBCellSource::GetCachedRecord(SceInt32 index) const
{
	if (index < 0 || (size_t)index >= m_records.size())
		return NULL;
	return &m_records[index];
}

void PhotoDBCellSource::Update(ui::filelist::CellListAccessor &accessor)
{
	BasicCellSource::Update(accessor);
}

int64_t PhotoDBCellSource::GetID(int32_t index)
{
	if (index >= 0 && (size_t)index < m_records.size())
		return m_records[index].mrid;
	return BasicCellSource::GetID(index);
}

intrusive_ptr<ui::filelist::Visualizer> PhotoDBCellSource::GetVisualizer(
	ui::filelist::VisualizerBindParam &param)
{
	PhotoGridVisualizer *vis = new PhotoGridVisualizer(
		m_plugin, m_dbManager, m_thumbSlots, &m_iterator);
	if (vis != NULL) {
		vis->SetActionCallback(m_actionCb, m_actionUserData);
		ui::ListItem *cell = vis->CreatePhotoCell(param.m_parent,
							  (SceUInt32)param.m_index);
		const PhotoRecordInfo *rec = GetCachedRecord(param.m_index);
		if (cell != NULL && rec != NULL) {
			vis->BindPhotoRecord(cell, *rec, (SceUInt32)param.m_index,
					     m_multiSelect, false);
		}
	}
	return intrusive_ptr<ui::filelist::Visualizer>(vis);
}

math::v4 PhotoDBCellSource::GetVisualSize()
{
	return m_cellVisualSize;
}

void PhotoDBCellSource::OnUpdated(void)
{
	BasicCellSource::OnUpdated();
}

PhotoDBSegmentSource::PhotoDBSegmentSource(Plugin *plugin)
	: BasicSegmentSource()
	, m_plugin(plugin)
	, m_headerTitles()
{
}

PhotoDBSegmentSource::~PhotoDBSegmentSource()
{
	ClearAllSegments();
}

bool PhotoDBSegmentSource::IsInherit(const char *typeName) const
{
	if (typeName != NULL && sce_paf_strcmp(typeName, TypeName()) == 0)
		return true;
	return BasicSegmentSource::IsInherit(typeName);
}

const char *PhotoDBSegmentSource::GetTypeName(void) const
{
	return TypeName();
}

void PhotoDBSegmentSource::AddNamedSegment(
	const wstring &headerTitle,
	const intrusive_ptr<ui::filelist::CellSource> &source)
{
	SceInt32 segIndex = (SceInt32)m_headerTitles.size();
	m_headerTitles.push_back(headerTitle);
	SetSegment(segIndex, source);
}

void PhotoDBSegmentSource::ClearAllSegments()
{
	m_headerTitles.clear();
	m_segments.clear();
	m_dirty = true;
}

void PhotoDBSegmentSource::Update(ui::filelist::SegmentListAccessor &accessor)
{
	BasicSegmentSource::Update(accessor);
}

int64_t PhotoDBSegmentSource::GetID(int32_t index)
{
	return BasicSegmentSource::GetID(index);
}

intrusive_ptr<ui::filelist::CellSource> PhotoDBSegmentSource::GetCellSource(
	int32_t index, int64_t id)
{
	return BasicSegmentSource::GetCellSource(index, id);
}

ui::Widget *PhotoDBSegmentSource::ScePafWidget_BC736EE9(
	ui::filelist::HeaderBindParam &param)
{
	if (m_plugin == NULL || param.m_parent == NULL)
		return NULL;
	Plugin::TemplateOpenParam tplParam;
	m_plugin->TemplateOpen(param.m_parent, IDParam("filelist_template_photo_list"),
			       tplParam);
	ui::Widget *hdr = param.m_parent->FindChild(IDParam("filelist_widget_photo_list"), 0);
	if (hdr != NULL && param.m_index >= 0 &&
	    (size_t)param.m_index < m_headerTitles.size()) {
		ui::Widget *btn = hdr->FindChild(
			IDParam("filelist_widget_photo_list_button"), 0);
		if (btn != NULL)
			btn->SetString(m_headerTitles[param.m_index]);
	}
	return hdr;
}

void PhotoDBSegmentSource::ScePafWidget_6B4F7595(int32_t index, int64_t id,
						 ui::Widget *widget)
{
	(void)index;
	(void)id;
	if (widget != NULL)
		widget->SetMetaAlpha(0.0f);
}
