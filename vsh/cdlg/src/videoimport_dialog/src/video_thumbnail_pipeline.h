/*
 * SceVideoImportDialogPlugin: Multi-priority thumbnail pipeline, MP4/MGV box
 * cover-art scanner, aspect-preserving surface fitting, and scroll-velocity
 * aware job scheduling (0x81028E08 / 0x8101AB78).
 */
#ifndef VIDEOIMPORT_VIDEO_THUMBNAIL_PIPELINE_H
#define VIDEOIMPORT_VIDEO_THUMBNAIL_PIPELINE_H

#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <thread/thread.h>
#include <common/job_slots.h>
#include <graphics/surface/surface.h>
#include <widget/core/widget.h>
#include "video_db.h"
#include "video_index_cache.h"

enum VideoThumbPriority {
	VIDEO_THUMB_PRIO_HIGH = 0,
	VIDEO_THUMB_PRIO_NORMAL,
	VIDEO_THUMB_PRIO_PREFETCH
};

struct VideoThumbRequest {
	SceInt64 mrid;
	paf::string iconPath;
	SceInt32 iconOffset;
	SceInt32 iconSize;
	SceInt32 iconProtect;
	SceInt32 status;
	VideoThumbPriority priority;
	paf::ui::Widget *targetWidget;
	VideoThumbLoadedCallback callback;
	void *userData;
};

struct VideoBoxSpan {
	SceUInt32 fourcc;
	SceUInt32 offset;
	SceUInt32 size;
};

class VideoContainerThumbExtractor {
public:
	static SceUInt32 ReadBigEndian32(const SceUInt8 *bytes);
	static bool LocateCoverArtBox(const paf::string &videoFilePath,
				      SceUInt32 &outOffset, SceUInt32 &outSize);
	static bool ScanTopLevelBoxes(const paf::string &videoFilePath,
				      paf::vector<VideoBoxSpan> &outBoxes);
	static paf::intrusive_ptr<paf::graph::Surface> DecodeBoxRange(
		const paf::string &videoFilePath, SceUInt32 offset, SceUInt32 size);
	static void FitWidgetToAspect(paf::ui::Widget *widget,
				      SceUInt32 thumbWidth, SceUInt32 thumbHeight,
				      float maxWidth, float maxHeight);
};

class VideoThumbnailPipeline {
public:
	VideoThumbnailPipeline(paf::Plugin *plugin, VideoDBManager *dbManager,
			       paf::common::JobSlots *jobSlots);
	~VideoThumbnailPipeline();

	SceInt32 EnqueueRequest(const VideoThumbRequest &request);
	void CancelRequestsOutsideRange(SceInt64 minMrid, SceInt64 maxMrid);
	void CancelAllRequests();
	void SetScrollingFast(bool scrollingFast);
	void PumpPendingQueue(SceUInt32 maxDispatch);
	SceUInt32 GetPendingCount();
	SceUInt32 GetDispatchedCount() const { return m_dispatchedCount; }
	void ApplyStatusAndBadge(paf::ui::Widget *cellWidget, SceInt32 status,
				 bool isLocked, bool isExpired);

private:
	SceInt32 DispatchOneLocked();

	paf::Plugin *m_plugin;
	VideoDBManager *m_dbManager;
	paf::common::JobSlots *m_jobSlots;
	paf::thread::RMutex m_mutex;
	paf::vector<VideoThumbRequest> m_queue;
	SceUInt32 m_dispatchedCount;
	bool m_scrollingFast;
};

#endif
