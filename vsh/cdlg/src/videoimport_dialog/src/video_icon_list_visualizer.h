/*
 * SceVideoImportDialogPlugin: video_icon_list_visualizer.h
 * VideoIconListVisualizer and VideoIconListVisualizerFactory for top-level
 * category rows with fixed icon and title resource IDs.
 */
#ifndef VIDEOIMPORT_VIDEO_ICON_LIST_VISUALIZER_H
#define VIDEOIMPORT_VIDEO_ICON_LIST_VISUALIZER_H

#include "video_visualizer.h"

namespace videoimport {

/* VideoListVisualizer subclass displaying a fixed icon & localized title ID (160 bytes). */
class VideoIconListVisualizer : public VideoListVisualizer {
public:
	static const char *TypeName();

	VideoIconListVisualizer(paf::ui::Widget *parent,
				paf::Plugin *plugin,
				const paf::IDParam &templateId,
				const paf::IDParam &itemId,
				paf::intrusive_ptr<filelist::DBRecordAccessor> accessor,
				SceInt32 queryType,
				SceInt32 limit,
				const paf::IDParam &titleId,
				const paf::IDParam &iconId);
	virtual ~VideoIconListVisualizer() {}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void UpdateText();
	virtual void UpdateThumbnail();

	paf::IDParam m_titleId;
	paf::IDParam m_iconId;
};

/* Factory producing VideoIconListVisualizer instances (136 bytes). */
class VideoIconListVisualizerFactory : public VideoListVisualizerFactory {
public:
	VideoIconListVisualizerFactory(const VideoListVisualizerFactoryParam &param,
				       const paf::IDParam &titleId,
				       const paf::IDParam &iconId);
	virtual ~VideoIconListVisualizerFactory() {}

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent,
		paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);
	virtual void SetIconId(const paf::IDParam &iconId)
	{
		m_iconId = iconId;
	}

	paf::IDParam m_titleId;
	paf::IDParam m_iconId;
};

} /* namespace videoimport */

#endif /* VIDEOIMPORT_VIDEO_ICON_LIST_VISUALIZER_H */
