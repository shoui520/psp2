/*
 * SceVideoImportDialogPlugin: Full 19-column video content detail view
 * (video_content_view, 0x81006CFE), VideoContentInfoCellSource,
 * VideoContentInfoSegmentSource, locale date/rental formatters, and
 * parental-control verification.
 */
#ifndef VIDEOIMPORT_VIDEO_CONTENT_VIEW_H
#define VIDEOIMPORT_VIDEO_CONTENT_VIEW_H

#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <math/ngp/v4.h>
#include <common/job_slots.h>
#include <widget/core/widget.h>
#include <widget/w_file_list.h>
#include "../../savedata_dialog/filelist_view.h"
#include "video_db.h"
#include "video_index_cache.h"

struct VideoExtendedRecord {
	VideoExtendedRecord()
		: mrid(0)
		, width(0)
		, height(0)
		, fileSize(0)
		, duration(0)
		, releasedDate(0)
		, lastUpdatedTime(0)
		, startTime(0)
		, expireTime(0)
		, iconOffset(0)
		, iconSize(0)
		, iconWidth(0)
		, iconHeight(0)
		, iconProtect(0)
		, parentalLevel(0)
		, status(0)
	{
	}

	SceInt64 mrid;
	SceUInt32 width;
	SceUInt32 height;
	SceUInt64 fileSize;
	SceUInt32 duration;
	SceInt64 releasedDate;
	SceInt64 lastUpdatedTime;
	SceInt64 startTime;
	SceInt64 expireTime;
	SceInt32 iconOffset;
	SceInt32 iconSize;
	SceInt32 iconWidth;
	SceInt32 iconHeight;
	SceInt32 iconProtect;
	SceInt32 parentalLevel;
	SceInt32 status;
	paf::string contentPath;
	paf::string title;
	paf::string iconPath;
	paf::string description;
	paf::string copyright;
	paf::string drmString;
	paf::string appliTitleId;
};

struct VideoInfoFieldRow {
	SceInt32 fieldKind;
	paf::wstring headerLabel;
	paf::wstring valueText;
	bool isThumbnailRow;
	bool isExpireWarning;
};

class VideoContentDetailLoader {
public:
	static SceInt32 LoadFullRecord(VideoDBManager *dbManager, SceInt64 mrid,
				       VideoExtendedRecord &outRecord);
	static SceInt32 BuildDisplayRows(paf::Plugin *plugin,
					 const VideoExtendedRecord &record,
					 SceInt64 currentTimeSec,
					 SceInt32 systemParentalLevel,
					 paf::vector<VideoInfoFieldRow> &outRows);
	static paf::wstring FormatCalendarDate(SceInt64 unixSeconds, bool yearMonthOnly,
					       bool monthFirst);
	static paf::wstring FormatDateTimeStamp(SceInt64 unixSeconds);
	static paf::wstring FormatCompactDuration(SceUInt32 durationSec);
	static paf::wstring FormatRentalWindow(paf::Plugin *plugin,
					       SceInt64 startTime,
					       SceInt64 expireTime,
					       SceInt64 currentTime,
					       bool &outIsExpired);
	static bool IsParentalRestricted(const VideoExtendedRecord &record,
					 SceInt32 systemParentalLevel);
	static bool IsMgvProtected(const VideoExtendedRecord &record);
};

class VideoContentInfoCellSource : public BasicCellSource {
public:
	VideoContentInfoCellSource(paf::Plugin *plugin, VideoDBManager *dbManager,
				   paf::common::JobSlots *thumbSlots);
	virtual ~VideoContentInfoCellSource();

	virtual bool IsInherit(const char *typeName) const;
	virtual const char *GetTypeName(void) const;
	virtual void Update(paf::ui::filelist::CellListAccessor &accessor);
	virtual int64_t GetID(int32_t index);
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> GetVisualizer(
		paf::ui::filelist::VisualizerBindParam &param);
	virtual paf::math::v4 GetVisualSize();

	SceInt32 BindRecord(const VideoExtendedRecord &record, SceInt64 nowSec,
			    SceInt32 parentalLevel);
	const VideoInfoFieldRow *GetFieldRow(SceInt32 index) const;
	SceInt32 GetFieldRowCount() const { return (SceInt32)m_rows.size(); }

	static const char *TypeName() { return "video_content_info_cell_source"; }

private:
	paf::Plugin *m_plugin;
	VideoDBManager *m_dbManager;
	paf::common::JobSlots *m_thumbSlots;
	VideoExtendedRecord m_record;
	paf::vector<VideoInfoFieldRow> m_rows;
	paf::math::v4 m_visualSize;
};

class VideoContentInfoView {
public:
	VideoContentInfoView(paf::Plugin *plugin, VideoDBManager *dbManager,
			     paf::common::JobSlots *thumbSlots);
	~VideoContentInfoView();

	SceInt32 OpenForMrid(paf::ui::Widget *hostListWidget, SceInt64 mrid,
			     SceInt32 systemParentalLevel);
	void CloseView();
	const VideoExtendedRecord &GetRecord() const { return m_record; }
	bool IsLoaded() const { return m_loaded; }

private:
	static void OnCoverThumbReady(SceInt64 mrid,
				      paf::intrusive_ptr<paf::graph::Surface> surface,
				      SceInt32 status, void *userData);

	paf::Plugin *m_plugin;
	VideoDBManager *m_dbManager;
	paf::common::JobSlots *m_thumbSlots;
	paf::ui::Widget *m_hostWidget;
	paf::ui::Widget *m_thumbWidget;
	paf::intrusive_ptr<BasicSegmentSource> m_segSource;
	paf::intrusive_ptr<VideoContentInfoCellSource> m_cellSource;
	VideoExtendedRecord m_record;
	bool m_loaded;
};

#endif
