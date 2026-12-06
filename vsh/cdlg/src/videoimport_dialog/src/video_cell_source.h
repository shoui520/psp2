/*
 * SceVideoImportDialogPlugin: video_cell_source.h
 * VideoCellSource, VideoCellSourceParam, and VideoQueryStageProvider for
 * AVContent.db video queries.
 */
#ifndef VIDEOIMPORT_VIDEO_CELL_SOURCE_H
#define VIDEOIMPORT_VIDEO_CELL_SOURCE_H

#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <std/map>
#include <common/shared_ptr.h>
#include <common/job_slots.h>
#include <thread/thread.h>
#include "filelist/db_filelist.h"

namespace videoimport {

enum VideoQueryType {
	VIDEO_QUERY_LIST_ITEMS_JOIN = 3,
	VIDEO_QUERY_ALL_VIDEOS = 4,
	VIDEO_QUERY_RENTAL_VIDEOS = 5,
	VIDEO_QUERY_FOLDERS_BY_TYPE = 6,
	VIDEO_QUERY_LIST_ITEM_IDS = 7,
	VIDEO_QUERY_MGV_VIDEOS = 8,
	VIDEO_QUERY_FOLDERS = 9,
	VIDEO_QUERY_LIST_ITEMS = 10,
	VIDEO_QUERY_NON_DRM_VIDEOS = 11,
	VIDEO_QUERY_NON_DRM_FOLDERS = 12,
	VIDEO_QUERY_NON_DRM_LIST_ITEMS = 13,
	VIDEO_QUERY_SINGLE_VIDEO = 14,
	VIDEO_QUERY_IMPORT_VIDEOS = 15,
	VIDEO_QUERY_IMPORT_FOLDERS = 16,
	VIDEO_QUERY_IMPORT_LIST_ITEMS = 17
};

enum VideoSortOrder {
	VIDEO_SORT_NONE = 0,
	VIDEO_SORT_TITLE_ASC = 1,
	VIDEO_SORT_TITLE_DESC = 2,
	VIDEO_SORT_CREATED_TIME_ASC = 3,
	VIDEO_SORT_CREATED_TIME_DESC = 4,
	VIDEO_SORT_SIZE_ASC = 5,
	VIDEO_SORT_SIZE_DESC = 6
};

/* Parameters configuring a video database SQL query (32 bytes, 8-byte aligned). */
class VideoCellSourceParam : public filelist::DBQueryStageProvider {
public:
	VideoCellSourceParam()
		: m_queryType(0),
		  m_sortOrder(0),
		  m_listId(0),
		  m_limit(-1),
		  m_titleIdFilters(NULL)
	{
	}
	virtual ~VideoCellSourceParam() {}

	SceInt32 m_queryType;
	SceInt32 m_sortOrder;
	SceInt64 m_listId;
	SceInt32 m_limit;
	paf::vector<paf::string> *m_titleIdFilters;
};

/* Single-stage SQL query provider for VideoCellSource (40 bytes). */
class VideoQueryStageProvider : public filelist::DBQueryStageProvider {
public:
	explicit VideoQueryStageProvider(const VideoCellSourceParam &param)
		: m_param(param)
	{
	}
	virtual ~VideoQueryStageProvider() {}

	virtual SceInt32 BuildStageQuery(paf::string &outSql,
					 paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
					 SceInt32 stageIndex);

private:
	SceInt32 BuildListItemsJoinSql(paf::string &outSql,
				       const paf::string &sortAndLimit,
				       paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
				       SceInt32 stageIndex);
	SceInt32 BuildAllVideosSql(paf::string &outSql,
				   const paf::string &sortAndLimit,
				   paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
				   SceInt32 stageIndex);
	SceInt32 BuildRentalVideosSql(paf::string &outSql,
				      const paf::string &sortAndLimit,
				      paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
				      SceInt32 stageIndex);
	SceInt32 BuildFoldersByTypeSql(paf::string &outSql,
				       const paf::string &sortAndLimit,
				       paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
				       SceInt32 stageIndex);
	SceInt32 BuildListItemIdsSql(paf::string &outSql,
				     paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
				     SceInt32 stageIndex);
	SceInt32 BuildMgvVideosSql(paf::string &outSql,
				   const paf::string &sortAndLimit,
				   paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
				   SceInt32 stageIndex);
	SceInt32 BuildFoldersSql(paf::string &outSql,
				 const paf::string &sortAndLimit,
				 paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
				 SceInt32 stageIndex);
	SceInt32 BuildListItemsSql(paf::string &outSql,
				   paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
				   SceInt32 stageIndex);
	SceInt32 BuildNonDrmVideosSql(paf::string &outSql,
				      const paf::string &sortAndLimit,
				      paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
				      SceInt32 stageIndex);
	SceInt32 BuildNonDrmFoldersSql(paf::string &outSql,
				       const paf::string &sortAndLimit,
				       paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
				       SceInt32 stageIndex);
	SceInt32 BuildNonDrmListItemsSql(paf::string &outSql,
					 paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
					 SceInt32 stageIndex);
	SceInt32 BuildSingleVideoSql(paf::string &outSql,
				     paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
				     SceInt32 stageIndex);
	SceInt32 BuildImportVideosSql(paf::string &outSql,
				      const paf::string &sortAndLimit,
				      const paf::string &appFilter,
				      paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
				      SceInt32 stageIndex);
	SceInt32 BuildImportFoldersSql(paf::string &outSql,
				       const paf::string &sortAndLimit,
				       const paf::string &appFilter,
				       paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
				       SceInt32 stageIndex);
	SceInt32 BuildImportListItemsSql(paf::string &outSql,
					 const paf::string &appFilter,
					 paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
					 SceInt32 stageIndex);

public:
	VideoCellSourceParam m_param;
};

class VideoCellSource;

/* Slot job type stored in VideoCellSource's index cache job slots. */
class VideoIndexCacheJob : public paf::common::SlotJobItem {
public:
	VideoCellSource *m_owner;
};

/* FileList DBCellSource specialized for Vita video database queries. */
class VideoCellSource : public filelist::DBCellSource {
public:
	static const char *TypeName();

	explicit VideoCellSource(const paf::common::SharedPtr<filelist::DBVisualizerFactory> &factory);
	virtual ~VideoCellSource();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;

	void SetQuery(paf::intrusive_ptr<filelist::DBConnectionHolder> connHolder,
		      const VideoCellSourceParam &param);
	paf::common::SharedPtr<filelist::DBVisualizerFactory> GetVisualizerFactory();

	paf::common::JobSlots m_indexCacheJobSlots;
	paf::map<SceInt32, SceInt32> m_indexCache;
	paf::thread::RMutex m_indexCacheMutex;
};

} /* namespace videoimport */

#endif /* VIDEOIMPORT_VIDEO_CELL_SOURCE_H */
