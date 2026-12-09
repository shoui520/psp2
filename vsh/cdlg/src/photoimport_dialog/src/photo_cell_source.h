/*
 * ScePhotoImportDialogPlugin: photo_cell_source.h
 * PhotoCellSource, PhotoCellSourceParam, PhotoQueryStageProvider, and
 * UTC-to-local DateTime conversion for photo database FileLists.
 */
#ifndef PHOTOIMPORT_PHOTO_CELL_SOURCE_H
#define PHOTOIMPORT_PHOTO_CELL_SOURCE_H

#include <scetypes.h>
#include <std/string>
#include <common/shared_ptr.h>
#include <datetime/datetime.h>
#include "filelist/db_filelist.h"

namespace photoimport {

enum PhotoQueryType {
	PHOTO_QUERY_ALL = 3,
	PHOTO_QUERY_CAMERA_ALL = 4,
	PHOTO_QUERY_SCREENSHOT_GROUPS = 5,
	PHOTO_QUERY_SCREENSHOT_ITEMS = 6,
	PHOTO_QUERY_ALBUMS = 8,
	PHOTO_QUERY_ALBUM_ITEMS = 9,
	PHOTO_QUERY_YEARS = 10,
	PHOTO_QUERY_YEAR_ITEMS = 11,
	PHOTO_QUERY_MONTHS = 12,
	PHOTO_QUERY_MONTH_ITEMS = 13,
	PHOTO_QUERY_CAMERA_ONLY = 14
};

enum PhotoSortOrder {
	PHOTO_SORT_NONE = 0,
	PHOTO_SORT_CREATED_TIME_ASC = 1,
	PHOTO_SORT_CREATED_TIME_DESC = 2,
	PHOTO_SORT_IMPORTED_TIME_ASC = 3,
	PHOTO_SORT_IMPORTED_TIME_DESC = 4,
	PHOTO_SORT_APPLI_TITLE_ASC = 5,
	PHOTO_SORT_APPLI_TITLE_DESC = 6,
	PHOTO_SORT_TITLE_ASC = 7,
	PHOTO_SORT_TITLE_DESC = 8,
	PHOTO_SORT_TITLE_SORT_ASC = 9,
	PHOTO_SORT_TITLE_SORT_DESC = 10,
	PHOTO_SORT_CREATED_IMPORTED_ASC = 11,
	PHOTO_SORT_CREATED_IMPORTED_DESC = 12,
	PHOTO_SORT_MONTH_ASC = 13,
	PHOTO_SORT_MONTH_DESC = 14
};

/* Parameters configuring a photo database SQL query (88 bytes). */
class PhotoCellSourceParam : public filelist::DBQueryStageProvider {
public:
	PhotoCellSourceParam(SceInt32 queryType, SceInt32 sortOrder);
	virtual ~PhotoCellSourceParam() {}

	SceInt32 m_queryType;
	SceInt32 m_sortOrder;
	paf::string m_extraColumn;
	paf::string m_groupBy;
	paf::string m_listId;
	paf::string m_extraWhere;
	paf::common::SharedPtr<filelist::OwnedValueList> m_bindValues;
	SceInt64 m_limit;
	SceInt64 m_offset;
};

/* Single-stage SQL query provider for PhotoCellSource (96 bytes). */
class PhotoQueryStageProvider : public filelist::DBQueryStageProvider {
public:
	explicit PhotoQueryStageProvider(const PhotoCellSourceParam &param);
	virtual ~PhotoQueryStageProvider() {}

	virtual SceInt32 BuildStageQuery(paf::string &outSql,
					 paf::intrusive_ptr<filelist::DBResultIterator> prevIterator,
					 SceInt32 stageIndex)
	{
		(void)outSql;
		(void)prevIterator;
		(void)stageIndex;
		return -1;
	}
	virtual SceInt32 BuildStageQuery(filelist::DBStageQueryParam &outParam);
	virtual SceInt32 BuildSql(filelist::DBStageQueryParam &outParam);

	static void SetFilterPhotoOnly(SceInt32 enabled);
	static SceInt32 GetFilterPhotoOnly();
	static void SetTzOffsetMinutes(SceInt32 minutes);
	static SceInt32 GetTzOffsetMinutes();
	static paf::string FormatTzOffsetMinutes();

	PhotoCellSourceParam m_param;
};

/* FileList DBCellSource specialized for Vita photo database queries. */
class PhotoCellSource : public filelist::DBCellSource {
public:
	static const char *TypeName();

	PhotoCellSource(paf::common::SharedPtr<filelist::DBVisualizerFactory> factory,
			CountCallback countCallback,
			UpdatedCallback updatedCallback,
			void *callbackArg);
	virtual ~PhotoCellSource() {}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;

	void SetPhotoQuery(const paf::intrusive_ptr<filelist::DBConnectionHolder> &connHolder,
			   const PhotoCellSourceParam &param);
	inline void SetMemoryConfig(void *heap, SceUInt32 reserveSize)
	{
		m_heap = heap;
		m_reserveSize = reserveSize;
	}

	void *m_heap;
	SceUInt32 m_reserveSize;
};

void ConvertToLocalDateTime(const paf::datetime::DateTime &utc, paf::datetime::DateTime &local);

} /* namespace photoimport */

#endif /* PHOTOIMPORT_PHOTO_CELL_SOURCE_H */
