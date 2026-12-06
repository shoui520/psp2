/*
 * SceVideoImportDialogPlugin: VideoListView (0x810095F4..0x8100A357).
 */
#ifndef VIDEOIMPORT_VIDEO_LIST_VIEW_H
#define VIDEOIMPORT_VIDEO_LIST_VIEW_H

#include <scetypes.h>
#include <plugin.h>
#include <math/math.h>
#include <widget/core/event.h>
#include <widget/w_file_list.h>
#include "video_list_base.h"
#include "video_cell_source.h"
#include "video_visualizer.h"

struct VideoListEvent {
	SceInt32 segmentIndex;
	SceInt32 cellIndex;
	videoimport::VideoListVisualizer *visualizer;
	SceInt32 count;
	SceUInt32 flags;
};

struct VideoTopListEvent {
	SceInt32 segmentIndex;
	SceInt32 cellIndex;
	videoimport::VideoListVisualizer *visualizer;
	SceInt32 count;
	SceUInt32 flags;
	SceInt32 reserved;
};

/* Standard folder/category list view backed by VideoListVisualizerFactory. */
class VideoListView : public VideoListBase {
public:
	static const char *TypeName();

	explicit VideoListView(paf::Plugin *plugin);
	virtual ~VideoListView();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void UpdateCheckBoxes(paf::ui::FileList *fileList);
	virtual paf::intrusive_ptr<paf::ui::filelist::SegmentSource> CreateSegmentSource(
		paf::ui::Widget *parent);

	virtual void OnVisualizerUpdated(filelist::DBVisualizer *visualizer, void *userdata);
	virtual void OnItemDecide(int32_t type, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnCountUpdated(videoimport::VideoListVisualizer *visualizer);
	virtual void OnItemLongPress(int32_t type, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnCheckChanged(filelist::DBVisualizer *visualizer, bool checked);
	virtual void OnCountChanged(filelist::DBCellSource *source, SceInt32 count);

	void NotifyListEvent(int32_t event, void *arg);
	void SetQueryParam(const videoimport::VideoCellSourceParam &param);

protected:
	static void VisualizerUpdatedCB(filelist::DBVisualizer *visualizer, void *userdata);
	static void ItemDecideCB(int32_t type, paf::ui::Handler *handler,
				 paf::ui::Event *event, void *userdata);
	static void CountUpdatedCB(videoimport::VideoListVisualizer *visualizer, void *userdata);
	static void ItemLongPressCB(int32_t type, paf::ui::Handler *handler,
				    paf::ui::Event *event, void *userdata);
	static void CountChangedCB(filelist::DBCellSource *source, SceInt32 count, void *userdata);

	videoimport::VideoCellSourceParam m_queryParam;
};

#endif /* VIDEOIMPORT_VIDEO_LIST_VIEW_H */
