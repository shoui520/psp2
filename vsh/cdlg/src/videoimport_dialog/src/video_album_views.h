/*
 * SceVideoImportDialogPlugin: Dedicated Sony video view hierarchy
 * (video_top_view, video_list_view, video_item_view, video_cell_source),
 * multi-titleId SQL builder (0x810155D4), batch category counter (0x8102BA2C),
 * and album cover thumbnail resolver (0x8101D7A8).
 */
#ifndef VIDEOIMPORT_VIDEO_ALBUM_VIEWS_H
#define VIDEOIMPORT_VIDEO_ALBUM_VIEWS_H

#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <math/ngp/v4.h>
#include <common/job_slots.h>
#include <graphics/surface/surface.h>
#include <widget/core/widget.h>
#include <widget/w_file_list.h>
#include "../../savedata_dialog/filelist_view.h"
#include "../../photoimport_dialog/src/db_filelist_query.h"
#include "video_db.h"
#include "video_index_cache.h"
#include "video_views.h"

struct VideoFilterCriteria {
	VideoFilterCriteria()
		: categoryKind(VIDEO_CATEGORY_ALL)
		, sortOrder(VIDEO_SORT_TITLE_ASC)
		, listId(0)
		, drmFreeOnly(true)
		, mgvOnly(false)
		, rentalOnly(false)
		, maxRows(0)
		, rowOffset(0)
	{
	}

	VideoCategoryKind categoryKind;
	VideoSortOrder sortOrder;
	SceInt64 listId;
	paf::string contentType;
	paf::string listType;
	paf::vector<paf::string> appliTitleIds;
	bool drmFreeOnly;
	bool mgvOnly;
	bool rentalOnly;
	SceInt32 maxRows;
	SceInt32 rowOffset;
};

struct VideoCategoryCountSummary {
	SceInt32 allVideosCount;
	SceInt32 drmFreeVideosCount;
	SceInt32 mgvVideosCount;
	SceInt32 rentalVideosCount;
	SceInt32 albumListsCount;
	SceInt32 playlistListsCount;
};

class VideoMultiFilterQueryBuilder {
public:
	static paf::string BuildFilteredSelectSql(const VideoFilterCriteria &criteria);
	static paf::string BuildFilteredCountSql(const VideoFilterCriteria &criteria);
	static paf::string BuildTitleIdOrClause(const paf::vector<paf::string> &titleIds);
	static SceInt32 ExecuteFilteredQuery(VideoDBManager *dbManager,
					     const VideoFilterCriteria &criteria,
					     paf::vector<VideoRecordInfo> &outRecords);
	static SceInt32 LoadRecordBatch(VideoDBManager *dbManager,
					const paf::vector<SceInt64> &mrids,
					SceInt32 titleMaxLen,
					paf::vector<VideoRecordInfo> &outRecords);
};

class VideoCategoryBatchCounter {
public:
	static SceInt32 ComputeSummary(VideoDBManager *dbManager,
				       const paf::vector<paf::string> &appliTitleIds,
				       VideoCategoryCountSummary &outSummary);
	static SceInt32 CountAlbumItems(VideoDBManager *dbManager, SceInt64 listId,
					bool drmFreeOnly, SceInt32 &outCount);
	static SceInt32 QueryCoverForAlbum(VideoDBManager *dbManager, SceInt64 listId,
					   SceInt32 systemParentalLevel,
					   VideoRecordInfo &outCoverRecord);
	static paf::intrusive_ptr<paf::graph::Surface> LoadAlbumCoverSurface(
		paf::Plugin *plugin, VideoDBManager *dbManager, SceInt64 listId,
		SceInt32 systemParentalLevel);
};

class VideoDBCellSource : public BasicCellSource {
public:
	VideoDBCellSource(paf::Plugin *plugin, VideoDBManager *dbManager,
			  paf::common::JobSlots *thumbSlots);
	virtual ~VideoDBCellSource();

	virtual bool IsInherit(const char *typeName) const;
	virtual const char *GetTypeName(void) const;
	virtual void Update(paf::ui::filelist::CellListAccessor &accessor);
	virtual int64_t GetID(int32_t index);
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> GetVisualizer(
		paf::ui::filelist::VisualizerBindParam &param);
	virtual paf::math::v4 GetVisualSize();
	virtual void OnUpdated(void);

	SceInt32 ExecuteFilter(const VideoFilterCriteria &criteria);
	void SetMultiSelect(bool multiSelect) { m_multiSelect = multiSelect; }
	void SetParentalLevel(SceInt32 level) { m_parentalLevel = level; }
	void SetActionCallbacks(VideoItemActionCallback selectCb,
				VideoItemActionCallback infoCb, void *userData);
	const VideoRecordInfo *GetCachedRecord(SceInt32 index) const;
	SceInt32 GetRecordCount() const { return (SceInt32)m_records.size(); }

	static const char *TypeName() { return "video_cell_source"; }

private:
	paf::Plugin *m_plugin;
	VideoDBManager *m_dbManager;
	paf::common::JobSlots *m_thumbSlots;
	DBResultIterator32 m_iterator;
	paf::vector<VideoRecordInfo> m_records;
	VideoItemActionCallback m_selectCb;
	VideoItemActionCallback m_infoCb;
	void *m_callbackUserData;
	paf::math::v4 m_cellVisualSize;
	SceInt32 m_parentalLevel;
	bool m_multiSelect;
};

class VideoDBSegmentSource : public BasicSegmentSource {
public:
	VideoDBSegmentSource(paf::Plugin *plugin);
	virtual ~VideoDBSegmentSource();

	virtual bool IsInherit(const char *typeName) const;
	virtual const char *GetTypeName(void) const;
	virtual paf::ui::Widget *ScePafWidget_BC736EE9(
		paf::ui::filelist::HeaderBindParam &param);
	virtual void ScePafWidget_6B4F7595(int32_t index, int64_t id,
					   paf::ui::Widget *widget);

	void AddNamedSegment(const paf::wstring &headerTitle,
			     const paf::intrusive_ptr<paf::ui::filelist::CellSource> &source);
	void ClearAllSegments();

	static const char *TypeName() { return "video_segment_source"; }

private:
	paf::Plugin *m_plugin;
	paf::vector<paf::wstring> m_headerTitles;
};

class VideoListBaseView {
public:
	VideoListBaseView(paf::Plugin *plugin, VideoDBManager *dbManager,
			  paf::common::JobSlots *thumbSlots);
	virtual ~VideoListBaseView();

	virtual const char *GetViewName() const = 0;
	virtual SceInt32 BuildView(paf::ui::Widget *hostListWidget,
				   VideoItemActionCallback selectCb,
				   VideoItemActionCallback infoCb,
				   void *userData) = 0;
	virtual void TeardownView();
	virtual void RefreshView();
	virtual bool SupportsSort() const { return false; }
	virtual void SetSortOrder(VideoSortOrder order) { m_sortOrder = order; }

	SceInt32 GetItemCount() const { return m_itemCount; }
	const paf::wstring &GetHeaderTitle() const { return m_headerTitle; }

protected:
	void AttachDBSource(paf::ui::Widget *hostListWidget, VideoDBCellSource *cellSource,
			    const paf::wstring &segmentHeader);

	paf::Plugin *m_plugin;
	VideoDBManager *m_dbManager;
	paf::common::JobSlots *m_thumbSlots;
	paf::ui::Widget *m_hostListWidget;
	paf::intrusive_ptr<VideoDBSegmentSource> m_segSource;
	paf::intrusive_ptr<VideoDBCellSource> m_cellSource;
	VideoSortOrder m_sortOrder;
	paf::wstring m_headerTitle;
	SceInt32 m_itemCount;
};

class VideoTopCategoryView : public VideoListBaseView {
public:
	VideoTopCategoryView(paf::Plugin *plugin, VideoDBManager *dbManager,
			     paf::common::JobSlots *thumbSlots,
			     SceUInt32 visibleCategoryMask);
	virtual ~VideoTopCategoryView();

	virtual const char *GetViewName() const { return "video_top_view"; }
	virtual SceInt32 BuildView(paf::ui::Widget *hostListWidget,
				   VideoItemActionCallback selectCb,
				   VideoItemActionCallback infoCb, void *userData);
	const paf::vector<VideoTopRow> &GetRows() const { return m_rows; }

private:
	SceUInt32 m_visibleCategoryMask;
	paf::vector<VideoTopRow> m_rows;
	VideoIconListVisualizer *m_visualizer;
};

class VideoAlbumCategoryView : public VideoListBaseView {
public:
	VideoAlbumCategoryView(paf::Plugin *plugin, VideoDBManager *dbManager,
			       paf::common::JobSlots *thumbSlots,
			       const paf::string &listType,
			       const paf::wstring &title);
	virtual ~VideoAlbumCategoryView();

	virtual const char *GetViewName() const { return "video_list_view"; }
	virtual SceInt32 BuildView(paf::ui::Widget *hostListWidget,
				   VideoItemActionCallback selectCb,
				   VideoItemActionCallback infoCb, void *userData);

private:
	paf::string m_listType;
	paf::vector<VideoTopRow> m_rows;
	VideoIconListVisualizer *m_visualizer;
};

class VideoItemListView : public VideoListBaseView {
public:
	VideoItemListView(paf::Plugin *plugin, VideoDBManager *dbManager,
			  paf::common::JobSlots *thumbSlots,
			  const VideoFilterCriteria &criteria,
			  const paf::wstring &title,
			  SceInt32 systemParentalLevel,
			  bool multiSelect);
	virtual ~VideoItemListView();

	virtual const char *GetViewName() const { return "video_item_view"; }
	virtual SceInt32 BuildView(paf::ui::Widget *hostListWidget,
				   VideoItemActionCallback selectCb,
				   VideoItemActionCallback infoCb, void *userData);
	virtual bool SupportsSort() const { return true; }
	virtual void SetSortOrder(VideoSortOrder order);

private:
	VideoFilterCriteria m_criteria;
	SceInt32 m_parentalLevel;
	bool m_multiSelect;
};

#endif
