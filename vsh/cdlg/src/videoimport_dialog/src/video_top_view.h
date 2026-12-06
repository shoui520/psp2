/*
 * SceVideoImportDialogPlugin: VideoTopView (0x8100B808..0x8100BF4B).
 */
#ifndef VIDEOIMPORT_VIDEO_TOP_VIEW_H
#define VIDEOIMPORT_VIDEO_TOP_VIEW_H

#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <math/math.h>
#include "video_list_view.h"

/* Top-level category list view (All Videos / Folders) backed by VideoIconListVisualizerFactory. */
class VideoTopView : public VideoListView {
public:
	static const char *TypeName();

	explicit VideoTopView(paf::Plugin *plugin);
	virtual ~VideoTopView();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual paf::intrusive_ptr<paf::ui::filelist::SegmentSource> CreateSegmentSource(
		paf::ui::Widget *parent);
	virtual void OnCountChanged(filelist::DBCellSource *source, SceInt32 count);

	void EnableCategory(SceInt32 categoryIndex);
	void SetQueryConfig(SceInt32 queryType, paf::vector<paf::string> *titleIdFilters);

private:
	static const paf::math::v4 s_topCellSize;

	SceInt32 m_pendingSegments;
	SceInt32 m_totalCount;
	SceUInt32 m_categoryMask;
	SceInt32 m_queryType;
	paf::vector<paf::string> *m_titleIdFilters;
};

#endif /* VIDEOIMPORT_VIDEO_TOP_VIEW_H */
