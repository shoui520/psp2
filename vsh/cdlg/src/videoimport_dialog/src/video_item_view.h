/*
 * SceVideoImportDialogPlugin: VideoItemView (0x81007848..0x810088BF).
 */
#ifndef VIDEOIMPORT_VIDEO_ITEM_VIEW_H
#define VIDEOIMPORT_VIDEO_ITEM_VIEW_H

#include <scetypes.h>
#include <plugin.h>
#include <widget/core/event.h>
#include <widget/w_file_list.h>
#include "video_list_base.h"
#include "video_cell_source.h"
#include "video_visualizer.h"

struct VideoItemEvent {
	videoimport::VideoItemVisualizer *visualizer;
	SceInt32 flags;
};

struct VideoItemCountEvent {
	SceInt32 segmentIndex;
	SceInt32 cellIndex;
	videoimport::VideoItemVisualizer *visualizer;
	SceInt32 count;
	SceUInt32 flags;
};

/* Video items list view with parental control check, sort order persistence, and info button. */
class VideoItemView : public VideoListBase {
public:
	static const char *TypeName();
	static SceInt32 GetSortOrder() { return s_sortOrder; }
	static void SetParentalLevel(SceInt32 level) { s_parentalLevel = level; }
	static void SortOrderCB(SceInt32 sortOrder, void *userdata);

	explicit VideoItemView(paf::Plugin *plugin);
	virtual ~VideoItemView();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void UpdateCheckBoxes(paf::ui::FileList *fileList);
	virtual paf::intrusive_ptr<paf::ui::filelist::SegmentSource> CreateSegmentSource(
		paf::ui::Widget *parent);

	virtual void OnVisualizerUpdated(filelist::DBVisualizer *visualizer, void *userdata);
	virtual void OnItemDecide(int32_t type, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnItemLongPress(int32_t type, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnCheckChanged(filelist::DBVisualizer *visualizer, bool checked);
	virtual void OnCountChanged(filelist::DBCellSource *source, SceInt32 count);
	virtual void OnSubQueryFinished();
	virtual void OnContentInfoDecide(int32_t type, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void SetSortOrder(SceInt32 sortOrder);

	void SetQueryParam(const videoimport::VideoCellSourceParam &param);

private:
	static void VisualizerUpdatedCB(filelist::DBVisualizer *visualizer, void *userdata);
	static void ItemDecideCB(int32_t type, paf::ui::Handler *handler,
				 paf::ui::Event *event, void *userdata);
	static void ItemLongPressCB(int32_t type, paf::ui::Handler *handler,
				    paf::ui::Event *event, void *userdata);
	static void CountChangedCB(filelist::DBCellSource *source, SceInt32 count, void *userdata);
	static void ContentInfoDecideCB(int32_t type, paf::ui::Handler *handler,
					paf::ui::Event *event, void *userdata);

	static SceInt32 s_sortOrder;
	static SceInt32 s_parentalLevel;

	videoimport::VideoCellSourceParam m_queryParam;
	videoimport::VideoCellSource *m_cellSource;
};

#endif /* VIDEOIMPORT_VIDEO_ITEM_VIEW_H */
