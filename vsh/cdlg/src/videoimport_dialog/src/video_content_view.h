/*
 * SceVideoImportDialogPlugin: VideoContentInfoVisualizer, VideoContentInfoVisualizerFactory,
 * and VideoContentView (0x81004DD0..0x81007847).
 */
#ifndef VIDEOIMPORT_VIDEO_CONTENT_VIEW_H
#define VIDEOIMPORT_VIDEO_CONTENT_VIEW_H

#include <scetypes.h>
#include <std/string>
#include <plugin.h>
#include <math/math.h>
#include <allocator/heap_allocator.h>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include <widget/core/event.h>
#include <widget/w_file_list.h>
#include "video_list_view.h"
#include "video_visualizer.h"

/* Converts "ux0:/video/..." to "video0:/..." in place (defined in videoimport_dialog_plugin.cpp). */
SceInt32 ConvertVideoPathToMount(char *path, SceSize size);

/* Content info metadata snapshot queried from tbl_vpcontent (96 bytes). */
struct VideoContentMetadata {
	paf::string title;
	paf::string lastUpdatedTime;
	paf::string description;
	SceInt64 parentalLevel;
	SceInt64 size;
	SceInt64 duration;
	SceInt64 width;
	SceInt64 height;
	paf::string copyright;
};

/* Visualizer rendering a single content-information row (thumbnail or metadata field). */
class VideoContentInfoVisualizer : public videoimport::VideoListVisualizer {
public:
	typedef void (*InfoReadyCallback)(VideoContentInfoVisualizer *visualizer, void *userdata);

	static const char *TypeName();
	static void SetParentalLevel(SceInt32 level) { s_parentalLevel = level; }

	VideoContentInfoVisualizer(paf::ui::Widget *parent,
				   paf::Plugin *plugin,
				   const paf::IDParam &templateId,
				   const paf::IDParam &itemId,
				   paf::intrusive_ptr<filelist::DBRecordAccessor> accessor,
				   SceInt32 infoType,
				   SceInt32 queryType);
	virtual ~VideoContentInfoVisualizer() {}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void RequestUpdateEx(const paf::string &columns,
				     const paf::common::SharedPtr<filelist::DBSubQueryProvider> &subQuery);
	virtual void RequestItemCount() {}
	virtual void OnItemCountUpdated() {}
	virtual void UpdateText();
	virtual void UpdateThumbnail() {}

	void ResizeAndReveal();

	static void LayoutUpdatedCB(int32_t type, paf::ui::Handler *handler,
				    paf::ui::Event *event, void *userdata);
	static void RevealTimerCB(int32_t type, paf::ui::Handler *handler,
				  paf::ui::Event *event, void *userdata);

	static SceInt32 s_parentalLevel;

	SceInt32 m_infoType;
	paf::IDParam m_unusedId1;
	paf::IDParam m_unusedId2;
	paf::ui::Widget *m_parentWidget;
	InfoReadyCallback m_readyCb;
	void *m_readyCbArg;
	paf::memory::HeapAllocator *m_decodeHeap;
	paf::ui::FileList *m_fileList;
	SceUInt32 m_timerSeq;
};

/* Factory producing VideoContentInfoVisualizer instances (128 bytes). */
class VideoContentInfoVisualizerFactory : public videoimport::VideoListVisualizerFactory {
public:
	VideoContentInfoVisualizerFactory(const videoimport::VideoListVisualizerFactoryParam &param,
					  SceInt32 infoType,
					  VideoContentInfoVisualizer::InfoReadyCallback readyCb,
					  void *readyCbArg,
					  paf::memory::HeapAllocator *decodeHeap);
	virtual ~VideoContentInfoVisualizerFactory() {}

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent,
		paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);

	SceInt32 m_infoType;
	VideoContentInfoVisualizer::InfoReadyCallback m_readyCb;
	void *m_readyCbArg;
	paf::memory::HeapAllocator *m_decodeHeap;
	paf::ui::FileList *m_fileList;
};

/* Detail view displaying up to 8 content-information rows for a selected video. */
class VideoContentView : public VideoListView {
public:
	static const char *TypeName();

	explicit VideoContentView(paf::Plugin *plugin);
	virtual ~VideoContentView();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual paf::intrusive_ptr<paf::ui::filelist::SegmentSource> CreateSegmentSource(
		paf::ui::Widget *parent);
	virtual void OnCreated();
	virtual void OnVisualizerUpdated(filelist::DBVisualizer *visualizer, void *userdata);
	virtual void OnCountUpdated(videoimport::VideoListVisualizer *visualizer);
	virtual void OnCountChanged(filelist::DBCellSource *source, SceInt32 count);
	virtual void OnInfoReady(VideoContentInfoVisualizer *visualizer);

	void SetTargetMrid(SceInt64 mrid) { m_targetMrid = mrid; }

private:
	bool HasRowData(SceInt32 infoType, const VideoContentMetadata &meta) const;
	SceInt32 LoadContentMetadata(SceInt64 mrid, VideoContentMetadata &outMeta);

	static void InfoReadyCB(VideoContentInfoVisualizer *visualizer, void *userdata);

	static const paf::math::v4 s_defaultRowSize;

	SceInt32 m_pendingSegments;
	SceInt32 m_totalCount;
	SceInt64 m_targetMrid;
	SceInt32 m_segmentCount;
};

#endif /* VIDEOIMPORT_VIDEO_CONTENT_VIEW_H */
