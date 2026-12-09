/*
 * SceVideoImportDialogPlugin: video_cell_source.cpp
 * VideoCellSource and VideoQueryStageProvider implementation for AVContent.db.
 */
#define DBUTIL_IMPORT_ADDREF
#include "video_cell_source.h"
#include <std/stdio.h>
#include <std/string.h>

namespace videoimport {

static paf::string s_extraQueryFilter;

static inline __attribute__((always_inline)) paf::string FormatInt64(SceInt64 value)
{
	char buf[64];
	sce_paf_snprintf(buf, sizeof(buf), "%lld", value);
	return paf::string(buf);
}

static inline __attribute__((always_inline)) paf::string FormatInt32(SceInt32 value)
{
	char buf[64];
	sce_paf_snprintf(buf, sizeof(buf), "%i", value);
	return paf::string(buf);
}

/* ---- VideoQueryStageProvider ---- */

SceInt32 VideoQueryStageProvider::BuildImportListItemsSql(
	paf::string &outSql,
	const paf::string &appFilter,
	paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
	SceInt32 stageIndex)
{
	(void)prevIterator;
	if (stageIndex == 0) {
		paf::string base;
		outSql = base
			+ "SELECT mrid FROM tbl_vpcontent WHERE mrid IN ( SELECT item_id FROM tbl_avcontentitem WHERE list_id="
			+ FormatInt64(m_param.m_listId)
			+ ") AND drm_string IS NULL "
			+ appFilter
			+ " ORDER BY title_for_sort ASC LIMIT "
			+ FormatInt32(m_param.m_limit);
	}
	return 0;
}

SceInt32 VideoQueryStageProvider::BuildImportFoldersSql(
	paf::string &outSql,
	const paf::string &sortAndLimit,
	const paf::string &appFilter,
	paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
	SceInt32 stageIndex)
{
	(void)sortAndLimit;
	(void)prevIterator;
	if (stageIndex == 0) {
		paf::string base;
		outSql = base
			+ "SELECT mrid FROM tbl_AVContentList WHERE mrid IN (SELECT DISTINCT(list_id) FROM tbl_AVContentItem WHERE item_id IN (SELECT mrid FROM tbl_vpContent WHERE drm_string IS NULL "
			+ appFilter
			+ ")) ORDER BY title_for_sort ASC";
	}
	return 0;
}

SceInt32 VideoQueryStageProvider::BuildImportVideosSql(
	paf::string &outSql,
	const paf::string &sortAndLimit,
	const paf::string &appFilter,
	paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
	SceInt32 stageIndex)
{
	(void)prevIterator;
	if (stageIndex == 0) {
		paf::string base;
		outSql = base
			+ "SELECT mrid FROM tbl_vpcontent WHERE content_type='"
			+ FormatInt64(5)
			+ "' AND drm_string IS NULL "
			+ appFilter
			+ sortAndLimit;
	}
	return 0;
}

SceInt32 VideoQueryStageProvider::BuildSingleVideoSql(
	paf::string &outSql,
	paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
	SceInt32 stageIndex)
{
	(void)prevIterator;
	if (stageIndex == 0) {
		paf::string base;
		outSql = base
			+ "SELECT mrid FROM tbl_vpcontent WHERE mrid ="
			+ FormatInt64(m_param.m_listId);
	}
	return 0;
}

SceInt32 VideoQueryStageProvider::BuildNonDrmListItemsSql(
	paf::string &outSql,
	paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
	SceInt32 stageIndex)
{
	(void)prevIterator;
	if (stageIndex == 0) {
		paf::string base;
		outSql = base
			+ "SELECT mrid FROM tbl_vpcontent WHERE mrid IN ( SELECT item_id FROM tbl_avcontentitem WHERE list_id="
			+ FormatInt64(m_param.m_listId)
			+ ") AND drm_string IS NULL ORDER BY title_for_sort ASC";
	}
	return 0;
}

SceInt32 VideoQueryStageProvider::BuildNonDrmFoldersSql(
	paf::string &outSql,
	const paf::string &sortAndLimit,
	paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
	SceInt32 stageIndex)
{
	(void)sortAndLimit;
	(void)prevIterator;
	if (stageIndex == 0) {
		paf::string base;
		outSql = base
			+ "SELECT mrid FROM tbl_AVContentList WHERE mrid IN (SELECT DISTINCT(list_id) FROM tbl_AVContentItem WHERE item_id IN (SELECT mrid FROM tbl_vpContent WHERE drm_string IS NULL)) ORDER BY title_for_sort ASC";
	}
	return 0;
}

SceInt32 VideoQueryStageProvider::BuildNonDrmVideosSql(
	paf::string &outSql,
	const paf::string &sortAndLimit,
	paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
	SceInt32 stageIndex)
{
	(void)prevIterator;
	if (stageIndex == 0) {
		paf::string base;
		outSql = base
			+ "SELECT mrid FROM tbl_vpcontent WHERE content_type='"
			+ FormatInt64(5)
			+ "' AND drm_string IS NULL"
			+ sortAndLimit;
	}
	return 0;
}

SceInt32 VideoQueryStageProvider::BuildListItemsSql(
	paf::string &outSql,
	paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
	SceInt32 stageIndex)
{
	(void)prevIterator;
	if (stageIndex == 0) {
		paf::string base;
		outSql = base
			+ "SELECT mrid FROM tbl_vpcontent WHERE mrid IN ( SELECT item_id FROM tbl_avcontentitem WHERE list_id="
			+ FormatInt64(m_param.m_listId)
			+ ") ORDER BY title_for_sort ASC";
	}
	return 0;
}

SceInt32 VideoQueryStageProvider::BuildFoldersSql(
	paf::string &outSql,
	const paf::string &sortAndLimit,
	paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
	SceInt32 stageIndex)
{
	(void)prevIterator;
	if (stageIndex == 0) {
		paf::string base;
		outSql = base
			+ "SELECT mrid FROM tbl_avcontentlist WHERE type='"
			+ FormatInt64(4)
			+ "'"
			+ sortAndLimit;
	}
	return 0;
}

SceInt32 VideoQueryStageProvider::BuildMgvVideosSql(
	paf::string &outSql,
	const paf::string &sortAndLimit,
	paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
	SceInt32 stageIndex)
{
	(void)prevIterator;
	if (stageIndex == 0) {
		paf::string base;
		outSql = base
			+ "SELECT mrid FROM tbl_vpcontent WHERE content_type='"
			+ FormatInt64(5)
			+ "' AND UPPER(content_path_ext)=UPPER('mgv')"
			+ sortAndLimit;
	}
	return 0;
}

SceInt32 VideoQueryStageProvider::BuildListItemIdsSql(
	paf::string &outSql,
	paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
	SceInt32 stageIndex)
{
	(void)prevIterator;
	if (stageIndex == 0) {
		paf::string base;
		outSql = base
			+ "SELECT id FROM tbl_avcontentitem WHERE list_id="
			+ FormatInt64(m_param.m_listId)
			+ " ORDER BY order_of_item ASC";
	}
	return 0;
}

SceInt32 VideoQueryStageProvider::BuildFoldersByTypeSql(
	paf::string &outSql,
	const paf::string &sortAndLimit,
	paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
	SceInt32 stageIndex)
{
	(void)prevIterator;
	if (stageIndex == 0) {
		paf::string base;
		outSql = base
			+ "SELECT mrid FROM tbl_avcontentlist WHERE type='"
			+ FormatInt64(4)
			+ "'"
			+ sortAndLimit;
	}
	return 0;
}

SceInt32 VideoQueryStageProvider::BuildRentalVideosSql(
	paf::string &outSql,
	const paf::string &sortAndLimit,
	paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
	SceInt32 stageIndex)
{
	(void)prevIterator;
	if (stageIndex == 0) {
		paf::string base;
		outSql = base
			+ "SELECT mrid FROM tbl_vpcontent WHERE expire_time IS NOT NULL"
			+ sortAndLimit;
	}
	return 0;
}

SceInt32 VideoQueryStageProvider::BuildAllVideosSql(
	paf::string &outSql,
	const paf::string &sortAndLimit,
	paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
	SceInt32 stageIndex)
{
	(void)prevIterator;
	if (stageIndex == 0) {
		paf::string base;
		outSql = base
			+ "SELECT mrid FROM tbl_vpcontent WHERE content_type='"
			+ FormatInt64(5)
			+ "'"
			+ sortAndLimit;
	}
	return 0;
}

SceInt32 VideoQueryStageProvider::BuildListItemsJoinSql(
	paf::string &outSql,
	const paf::string &sortAndLimit,
	paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
	SceInt32 stageIndex)
{
	(void)prevIterator;
	if (stageIndex == 0) {
		paf::string base;
		outSql = base
			+ "SELECT mrid FROM tbl_avcontentitem, tbl_vpcontent WHERE list_id="
			+ FormatInt64(m_param.m_listId)
			+ "AND item_id=mrid"
			+ sortAndLimit;
	}
	return 0;
}

SceInt32 VideoQueryStageProvider::BuildStageQuery(
	paf::string &outSql,
	paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
	SceInt32 stageIndex)
{
	paf::string sortAndLimit;
	paf::string appFilter;

	if (m_param.m_titleIdFilters != NULL && !m_param.m_titleIdFilters->empty()) {
		appFilter = " AND (";
		for (SceSize i = 0; i < m_param.m_titleIdFilters->size(); ++i) {
			appFilter = appFilter + (paf::string("appli_title_id ='") + (*m_param.m_titleIdFilters)[i] + "'");
			if (i + 1 < m_param.m_titleIdFilters->size())
				appFilter = appFilter + " OR ";
		}
		appFilter = appFilter + ") ";
	}

	switch (m_param.m_sortOrder) {
	case VIDEO_SORT_TITLE_ASC:
		sortAndLimit = " ORDER BY title_for_sort ASC";
		break;
	case VIDEO_SORT_TITLE_DESC:
		sortAndLimit = " ORDER BY title_for_sort DESC";
		break;
	case VIDEO_SORT_CREATED_TIME_ASC:
		sortAndLimit = " ORDER BY created_time_for_sort ASC";
		break;
	case VIDEO_SORT_CREATED_TIME_DESC:
		sortAndLimit = " ORDER BY created_time_for_sort DESC";
		break;
	case VIDEO_SORT_SIZE_ASC:
		sortAndLimit = " ORDER BY size ASC";
		break;
	case VIDEO_SORT_SIZE_DESC:
		sortAndLimit = " ORDER BY size DESC";
		break;
	default:
		break;
	}

	sortAndLimit = sortAndLimit + (paf::string(" LIMIT ") + FormatInt32(m_param.m_limit));

	switch (m_param.m_queryType) {
	case VIDEO_QUERY_LIST_ITEMS_JOIN:
		return BuildListItemsJoinSql(outSql, sortAndLimit, prevIterator, stageIndex);
	case VIDEO_QUERY_ALL_VIDEOS:
		return BuildAllVideosSql(outSql, sortAndLimit, prevIterator, stageIndex);
	case VIDEO_QUERY_RENTAL_VIDEOS:
		return BuildRentalVideosSql(outSql, sortAndLimit, prevIterator, stageIndex);
	case VIDEO_QUERY_FOLDERS_BY_TYPE:
		return BuildFoldersByTypeSql(outSql, sortAndLimit, prevIterator, stageIndex);
	case VIDEO_QUERY_LIST_ITEM_IDS:
		return BuildListItemIdsSql(outSql, prevIterator, stageIndex);
	case VIDEO_QUERY_MGV_VIDEOS:
		return BuildMgvVideosSql(outSql, sortAndLimit, prevIterator, stageIndex);
	case VIDEO_QUERY_FOLDERS:
		return BuildFoldersSql(outSql, sortAndLimit, prevIterator, stageIndex);
	case VIDEO_QUERY_LIST_ITEMS:
		return BuildListItemsSql(outSql, prevIterator, stageIndex);
	case VIDEO_QUERY_NON_DRM_VIDEOS:
		return BuildNonDrmVideosSql(outSql, sortAndLimit, prevIterator, stageIndex);
	case VIDEO_QUERY_NON_DRM_FOLDERS:
		return BuildNonDrmFoldersSql(outSql, sortAndLimit, prevIterator, stageIndex);
	case VIDEO_QUERY_NON_DRM_LIST_ITEMS:
		return BuildNonDrmListItemsSql(outSql, prevIterator, stageIndex);
	case VIDEO_QUERY_SINGLE_VIDEO:
		return BuildSingleVideoSql(outSql, prevIterator, stageIndex);
	case VIDEO_QUERY_IMPORT_VIDEOS:
		return BuildImportVideosSql(outSql, sortAndLimit, appFilter, prevIterator, stageIndex);
	case VIDEO_QUERY_IMPORT_FOLDERS:
		return BuildImportFoldersSql(outSql, sortAndLimit, appFilter, prevIterator, stageIndex);
	case VIDEO_QUERY_IMPORT_LIST_ITEMS:
		return BuildImportListItemsSql(outSql, appFilter, prevIterator, stageIndex);
	default:
		return 0;
	}
}

/* ---- VideoCellSource ---- */

const char *VideoCellSource::TypeName()
{
	return "video_cell_source";
}

bool VideoCellSource::IsInherit(const char *type) const
{
	if (type == VideoCellSource::TypeName())
		return true;
	return filelist::DBCellSource::IsInherit(type);
}

const char *VideoCellSource::GetTypeName() const
{
	return VideoCellSource::TypeName();
}

VideoCellSource::VideoCellSource(
	const paf::common::SharedPtr<filelist::DBVisualizerFactory> &factory)
	: filelist::DBCellSource(factory, "", "", 1),
	  m_indexCacheJobSlots(),
	  m_indexCache(),
	  m_indexCacheMutex("SceVideoListIndxCache", 0)
{
	SetRefreshMode(3);
}

VideoCellSource::~VideoCellSource()
{
	paf::common::SharedPtr<paf::job::JobItem> job = m_indexCacheJobSlots.Get(0);
	if (job.get() != NULL) {
		static_cast<VideoIndexCacheJob *>(job.get())->m_owner = NULL;
	}
	m_indexCacheJobSlots.CancelAll();
}

void VideoCellSource::SetQuery(paf::intrusive_ptr<filelist::DBConnectionHolder> connHolder,
			       const VideoCellSourceParam &param)
{
	paf::common::SharedPtr<filelist::DBQueryStageProvider> provider(
		new VideoQueryStageProvider(param));
	paf::intrusive_ptr<filelist::DBIteratorFactory> factory(
		new filelist::DBMultistageIteratorFactory(connHolder, provider, NULL, 0));
	SetIteratorFactory(factory);
}

paf::common::SharedPtr<filelist::DBVisualizerFactory> VideoCellSource::GetVisualizerFactory()
{
	return m_visualizerFactory;
}

} /* namespace videoimport */
