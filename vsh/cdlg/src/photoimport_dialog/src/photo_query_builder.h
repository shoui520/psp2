/*
 * ScePhotoImportDialogPlugin: Parameterized SQL query builder (0x81011D22,
 * 0x8100267C, 0x81002C78, 0x810031C6), DB-backed FileList CellSource and
 * SegmentSource, Record metadata loader, and thumbnail/result resolvers.
 */
#ifndef PHOTOIMPORT_PHOTO_QUERY_BUILDER_H
#define PHOTOIMPORT_PHOTO_QUERY_BUILDER_H

#include <scetypes.h>
#include <common_dialog.h>
#include <photoimport_dialog.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <graphics/surface/surface.h>
#include <widget/core/widget.h>
#include <widget/w_file_list.h>
#include <dbutil/connection.h>
#include <dbutil/statement.h>
#include <dbutil/record.h>
#include <dbutil/rowid_result.h>
#include <dbutil/value.h>
#include "../../savedata_dialog/filelist_view.h"
#include "db_filelist_query.h"
#include "photo_db.h"
#include "photo_visualizers.h"

enum PhotoQueryMode {
	PHOTO_QUERY_ALL_PHOTOS = 0,
	PHOTO_QUERY_BY_YEAR_GROUP,
	PHOTO_QUERY_BY_MONTH_GROUP,
	PHOTO_QUERY_IN_YEAR,
	PHOTO_QUERY_IN_MONTH,
	PHOTO_QUERY_PLAYLISTS,
	PHOTO_QUERY_PLAYLIST_ITEMS,
	PHOTO_QUERY_SCREENSHOT_GROUPS,
	PHOTO_QUERY_SCREENSHOT_APP,
	PHOTO_QUERY_SCREENSHOT_OTHER
};

struct PhotoQueryFilter {
	PhotoQueryFilter()
		: mode(PHOTO_QUERY_ALL_PHOTOS)
		, sortOrder(PHOTO_SORT_CREATED_TIME_DESC)
		, year(0)
		, month(0)
		, playlistId(0)
		, visibleCategoryMask(0x7u)
		, includeVideo(false)
		, includePanorama(true)
		, maxSupportedVersion(1800)
	{
	}

	PhotoQueryMode mode;
	PhotoSortOrder sortOrder;
	SceInt32 year;
	SceInt32 month;
	SceInt64 playlistId;
	paf::string appliTitle;
	paf::string contentTypeFilter;
	paf::string genreTypeFilter;
	SceUInt32 visibleCategoryMask;
	bool includeVideo;
	bool includePanorama;
	SceInt32 maxSupportedVersion;
};

struct PhotoBuiltQuery {
	paf::string selectSql;
	paf::string countSql;
	paf::string columnsSpec;
	paf::vector<paf::string> bindStrings;
	paf::vector<SceInt64> bindIntegers;
	bool hasNullAppliFilter;
};

class PhotoQueryBuilder {
public:
	static SceInt32 BuildQuery(const PhotoQueryFilter &filter, PhotoBuiltQuery &outQuery);
	static SceInt32 BuildScreenshotFilter(const paf::string &appliTitle, bool isNullApp,
					      PhotoSortOrder sortOrder,
					      PhotoBuiltQuery &outQuery);
	static SceInt32 BuildMonthFilter(SceInt32 year, SceInt32 month,
					 PhotoSortOrder sortOrder,
					 PhotoBuiltQuery &outQuery);
	static SceInt32 BuildYearFilter(SceInt32 year, PhotoSortOrder sortOrder,
					PhotoBuiltQuery &outQuery);
	static SceInt32 PrepareBoundStatement(dbutil::Connection *connection,
					      const PhotoBuiltQuery &built,
					      dbutil::RefPtr<dbutil::Statement> *outStmt);
	static SceInt32 LoadRecordMetadata(dbutil::Connection *connection, SceInt64 mrid,
					   PhotoRecordInfo &outInfo);
	static SceInt32 LoadPlaylistCoverThumb(PhotoDBManager *dbManager, SceInt64 listId,
					       SceInt32 codecType,
					       paf::vector<SceUInt8> &outBlob,
					       float &outAspectRatio);
	static paf::intrusive_ptr<paf::graph::Surface> DecodeThumbnailSurface(
		PhotoDBManager *dbManager, paf::graph::SurfacePool *pool,
		SceInt64 contentId, SceInt32 codecType, bool checkStatus,
		SceInt32 &outStatus);
	static SceInt32 ValidateAndFillImportResult(PhotoDBManager *dbManager,
						    const char *mountPoint,
						    SceInt64 selectedMrid,
						    SceUInt32 allowedCodecMask,
						    ScePhotoImportDialogResult &outResult,
						    PhotoRecordInfo &outRecord);
};

class PhotoDBCellSource : public BasicCellSource {
public:
	PhotoDBCellSource(paf::Plugin *plugin, PhotoDBManager *dbManager,
			  paf::common::JobSlots *thumbSlots);
	virtual ~PhotoDBCellSource();

	virtual bool IsInherit(const char *typeName) const;
	virtual const char *GetTypeName(void) const;
	virtual void Update(paf::ui::filelist::CellListAccessor &accessor);
	virtual int64_t GetID(int32_t index);
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> GetVisualizer(
		paf::ui::filelist::VisualizerBindParam &param);
	virtual paf::math::v4 GetVisualSize();
	virtual void OnUpdated(void);

	SceInt32 ExecuteFilter(const PhotoQueryFilter &filter);
	void SetMultiSelect(bool multiSelect) { m_multiSelect = multiSelect; }
	void SetActionCallback(PhotoItemActionCallback cb, void *userData);
	const PhotoRecordInfo *GetCachedRecord(SceInt32 index) const;
	SceInt32 GetRecordCount() const { return (SceInt32)m_records.size(); }

	static const char *TypeName() { return "photo_cell_source"; }

private:
	paf::Plugin *m_plugin;
	PhotoDBManager *m_dbManager;
	paf::common::JobSlots *m_thumbSlots;
	DBResultIterator32 m_iterator;
	paf::vector<PhotoRecordInfo> m_records;
	PhotoItemActionCallback m_actionCb;
	void *m_actionUserData;
	paf::math::v4 m_cellVisualSize;
	bool m_multiSelect;
};

class PhotoDBSegmentSource : public BasicSegmentSource {
public:
	PhotoDBSegmentSource(paf::Plugin *plugin);
	virtual ~PhotoDBSegmentSource();

	virtual bool IsInherit(const char *typeName) const;
	virtual const char *GetTypeName(void) const;
	virtual void Update(paf::ui::filelist::SegmentListAccessor &accessor);
	virtual int64_t GetID(int32_t index);
	virtual paf::intrusive_ptr<paf::ui::filelist::CellSource> GetCellSource(
		int32_t index, int64_t id);
	virtual paf::ui::Widget *ScePafWidget_BC736EE9(
		paf::ui::filelist::HeaderBindParam &param);
	virtual void ScePafWidget_6B4F7595(int32_t index, int64_t id,
					   paf::ui::Widget *widget);

	void AddNamedSegment(const paf::wstring &headerTitle,
			     const paf::intrusive_ptr<paf::ui::filelist::CellSource> &source);
	void ClearAllSegments();

	static const char *TypeName() { return "photo_segment_source"; }

private:
	paf::Plugin *m_plugin;
	paf::vector<paf::wstring> m_headerTitles;
};

#endif /* PHOTOIMPORT_PHOTO_QUERY_BUILDER_H */
