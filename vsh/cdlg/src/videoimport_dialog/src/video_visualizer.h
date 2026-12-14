/*
 * SceVideoImportDialogPlugin: video_visualizer.h
 * VideoItemVisualizer, VideoListVisualizer, factories, and shared text/thumbnail
 * formatting helpers for video filelist views.
 */
#ifndef VIDEOIMPORT_VIDEO_VISUALIZER_H
#define VIDEOIMPORT_VIDEO_VISUALIZER_H

#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <common/job_slots.h>
#include <graphics/surface/surface.h>
#include <graphics/drawobj/plane_obj.h>
#include <math/using_vectormath/v2.h>
#include <math/using_vectormath/v4.h>
#include <plugin.h>
#include <datetime/datetime.h>
#include <widget/w_button.h>
#include "filelist/db_filelist.h"

namespace videoimport {

extern SceInt32 g_parentalLevel;
extern SceInt32 g_collatorLang;
extern SceInt32 g_dateFormat;
extern double g_thumbTimeout;
extern paf::wstring g_searchKeyword;

/* Status/parental/rental descriptor passed to ResolveVideoItemTextures. */
struct VideoItemStatusInfo {
	SceInt32 contentStatus; /* 0 = normal, 1 = unknown, 2 = broken */
	SceInt32 parentalLocked; /* 1 if parental_level > g_parentalLevel */
	SceInt32 expireState; /* 0 = none, 1 = no clock, 2 = before start, 3 = valid, 4 = expired */
};

/* Formatted text fields for a single video item row (96 bytes). */
struct VideoItemTextParam {
	VideoItemTextParam()
		: title(),
		  dateTick(0),
		  dateFormat(paf::rtc::DATE_HOUR_MINUTE_SECOND),
		  durationMs(0),
		  hasStartTime(false),
		  startTick(0),
		  hasExpireTime(false),
		  expireTick((SceUInt64)-1),
		  currentSecureTick(0),
		  sizeBytes(0)
	{
	}

	paf::string title;
	paf::rtc::Tick dateTick;
	paf::rtc::SQLiteDateTimeFormatType dateFormat;
	SceInt64 durationMs;
	bool hasStartTime;
	paf::rtc::Tick startTick;
	bool hasExpireTime;
	paf::rtc::Tick expireTick;
	paf::rtc::Tick currentSecureTick;
	SceUInt64 sizeBytes;
};

/* Parameters for CreateThumbnailJob. */
struct CreateThumbnailParam {
	SceInt64 mrid;
	paf::memory::HeapAllocator *decodeHeap;
	paf::graph::SurfacePool *surfacePool;
	double timeout;
};

/* Parameters for MgvThumbnailJob. */
struct MgvThumbnailParam {
	MgvThumbnailParam()
		: path(),
		  decodeHeap(NULL),
		  surfacePool(NULL),
		  defaultSurface(),
		  timeout(0.0),
		  width(0),
		  height(0)
	{
	}

	paf::wstring path;
	paf::memory::HeapAllocator *decodeHeap;
	paf::graph::SurfacePool *surfacePool;
	paf::intrusive_ptr<paf::graph::Surface> defaultSurface;
	double timeout;
	SceInt32 width;
	SceInt32 height;
};

void ResolveVideoItemTextures(paf::Plugin *plugin,
			      const VideoItemStatusInfo &info,
			      paf::intrusive_ptr<paf::graph::Surface> &outThumbSurface,
			      bool &outAllowIconLoad,
			      paf::intrusive_ptr<paf::graph::Surface> &outExpireSurface,
			      bool useDefaultIcon);

void SplitSearchKeywords(paf::vector<paf::wstring> &outTokens);

void SetVideoListItemText(paf::Plugin *plugin,
			  paf::ui::Button *button,
			  const paf::string &titleUtf8,
			  const paf::string &countUtf8);

paf::wstring FormatVideoDate(const paf::rtc::Tick &utcTick,
			     paf::rtc::SQLiteDateTimeFormatType fmt);

void SetVideoItemText(paf::Plugin *plugin,
		      paf::ui::Button *button,
		      const VideoItemTextParam &param);

float CalcExpireIconOffsetX(paf::graph::PlaneObj *plane, float defaultOffset);

paf::rtc::Tick ParseSqlDateTime(const char *str,
				paf::rtc::SQLiteDateTimeFormatType *outFmt,
				paf::rtc::Tick defaultTick);

/* Formats a byte count into KB / MB / GB string (defined in video_icon_list_visualizer.cpp). */
void FormatFileSize(paf::wstring &out, SceUInt64 bytes);

/* DBVisualizer displaying a single video item row (104 bytes). */
class VideoItemVisualizer : public filelist::DBVisualizer {
public:
	static const char *TypeName();

	VideoItemVisualizer(paf::ui::Widget *parent,
			    paf::Plugin *plugin,
			    const paf::IDParam &templateId,
			    const paf::IDParam &itemId,
			    paf::intrusive_ptr<filelist::DBRecordAccessor> accessor,
			    SceInt32 queryType);
	virtual ~VideoItemVisualizer() {}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void LayoutCheckBox(paf::ui::Widget *checkBox);
	virtual void SetIconTexture(paf::ui::Widget *widget,
				    const paf::intrusive_ptr<paf::graph::Surface> &surf,
				    int texIndex);
	virtual void RequestUpdateEx(const paf::string &columns,
				     const paf::common::SharedPtr<filelist::DBSubQueryProvider> &subQuery);
	virtual void OnAccessorUpdated();

	virtual void UpdateText();
	virtual void UpdateThumbnail();

	void ShowContentInfoButton();
	void HideContentInfoButton();
	void ShowExpireIcon(float offsetX);
	void HideExpireIcon();
	bool NeedsThumbnailGeneration();

	static SceInt32 OnCreateThumbnailFinished(paf::intrusive_ptr<paf::graph::Surface> surf,
						  paf::string iconPath,
						  SceInt32 iconSize,
						  SceInt32 result,
						  void *userdata);
	static SceInt32 OnMgvThumbnailFinished(paf::intrusive_ptr<paf::graph::Surface> surf,
					       void *userdata,
					       SceInt32 result);

	SceInt32 m_queryType;
	paf::math::v2 m_thumbSize;
	bool m_hasExpireIcon;
	bool m_useVideo0Mount;
};

/* Parameters for VideoItemVisualizerFactory (88 bytes). */
struct VideoItemVisualizerFactoryParam {
	VideoItemVisualizerFactoryParam(paf::Plugin *plugin,
					SceInt32 queryType,
					const paf::string &extraColumns,
					filelist::DBVisualizer::UpdatedCallback updatedCb,
					void *updatedCbArg,
					bool showContentInfo,
					bool useVideo0Mount);

	paf::Plugin *plugin;
	paf::IDParam templateId;
	paf::IDParam itemId;
	paf::math::v4 cellSize;
	SceInt32 selectMode;
	SceInt32 queryType;
	paf::string extraColumns;
	filelist::DBVisualizer::UpdatedCallback updatedCb;
	void *updatedCbArg;
	bool showContentInfo;
	bool useVideo0Mount;
};

/* Factory producing VideoItemVisualizer instances. */
class VideoItemVisualizerFactory : public filelist::DBVisualizerFactory {
public:
	explicit VideoItemVisualizerFactory(const VideoItemVisualizerFactoryParam &param);
	virtual ~VideoItemVisualizerFactory() {}

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent,
		paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);
	virtual paf::math::v4 GetVisualSize();

	VideoItemVisualizerFactoryParam m_param;
};

/* DBVisualizer displaying a video folder/category list row (128 bytes). */
class VideoListVisualizer : public filelist::DBVisualizer {
public:
	typedef void (*CountUpdatedCallback)(VideoListVisualizer *visualizer, void *userdata);

	static const char *TypeName();

	VideoListVisualizer(paf::ui::Widget *parent,
			    paf::Plugin *plugin,
			    const paf::IDParam &templateId,
			    const paf::IDParam &itemId,
			    paf::intrusive_ptr<filelist::DBRecordAccessor> accessor,
			    SceInt32 queryType,
			    SceInt32 limit);
	virtual ~VideoListVisualizer() {}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void LayoutCheckBox(paf::ui::Widget *checkBox);
	virtual void RequestUpdateEx(const paf::string &columns,
				     const paf::common::SharedPtr<filelist::DBSubQueryProvider> &subQuery);
	virtual void OnAccessorUpdated();
	virtual void OnAccessorJobRemoved(uint32_t slotIndex,
					  paf::common::SharedPtr<paf::job::JobItem> job);

	virtual void RequestItemCount();
	virtual void OnItemCountUpdated();
	virtual void UpdateText();
	virtual void UpdateThumbnail();

	void SetCountUpdatedCallback(CountUpdatedCallback cb, void *userdata);
	SceInt32 GetCountQueryKind();

	SceInt32 m_queryType;
	paf::math::v2 m_thumbSize;
	CountUpdatedCallback m_countUpdatedCb;
	void *m_countUpdatedArg;
	SceInt64 m_itemCount;
	SceInt64 m_albumCount;
	SceInt32 m_limit;
};

/* Parameters for VideoListVisualizerFactory (96 bytes). */
struct VideoListVisualizerFactoryParam {
	VideoListVisualizerFactoryParam(paf::Plugin *plugin,
					SceInt32 queryType,
					SceInt32 limit,
					const paf::string &extraColumns,
					filelist::DBVisualizer::UpdatedCallback updatedCb,
					void *updatedCbArg,
					VideoListVisualizer::CountUpdatedCallback countCb,
					void *countCbArg);

	paf::Plugin *plugin;
	paf::IDParam templateId;
	paf::IDParam itemId;
	paf::math::v4 cellSize;
	SceInt32 queryType;
	SceInt32 selectMode;
	paf::string extraColumns;
	filelist::DBVisualizer::UpdatedCallback updatedCb;
	void *updatedCbArg;
	VideoListVisualizer::CountUpdatedCallback countCb;
	void *countCbArg;
	SceInt32 limit;
};

/* Factory producing VideoListVisualizer instances. */
class VideoListVisualizerFactory : public filelist::DBVisualizerFactory {
public:
	explicit VideoListVisualizerFactory(const VideoListVisualizerFactoryParam &param);
	virtual ~VideoListVisualizerFactory() {}

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent,
		paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);
	virtual paf::math::v4 GetVisualSize();

	VideoListVisualizerFactoryParam m_param;
};

} /* namespace videoimport */

#endif /* VIDEOIMPORT_VIDEO_VISUALIZER_H */
