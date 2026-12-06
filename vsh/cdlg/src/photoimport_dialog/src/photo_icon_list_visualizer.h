/*
 * ScePhotoImportDialogPlugin: photo_icon_list_visualizer.h
 * PhotoIconListVisualizer and PhotoIconListVisualizerFactory: PhotoListVisualizer
 * subclass that displays a fixed static texture icon instead of loading a DB thumbnail.
 */
#ifndef PHOTOIMPORT_PHOTO_ICON_LIST_VISUALIZER_H
#define PHOTOIMPORT_PHOTO_ICON_LIST_VISUALIZER_H

#include "photo_visualizer.h"

namespace photoimport {

class PhotoIconListVisualizer : public PhotoListVisualizer {
public:
	static const char *TypeName();

	PhotoIconListVisualizer(paf::ui::Widget *parent,
				paf::Plugin *plugin,
				const paf::IDParam &templateId,
				const paf::IDParam &itemId,
				paf::intrusive_ptr<filelist::DBRecordAccessor> accessor,
				SceInt32 queryType,
				PhotoThumbCache *thumbCache,
				const paf::IDParam &fallbackMsgId,
				const paf::IDParam &iconTextureId);
	virtual ~PhotoIconListVisualizer() {}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void StartThumbJob();

	paf::IDParam m_iconTextureId;
};

class PhotoIconListVisualizerFactory : public PhotoListVisualizerFactory {
public:
	PhotoIconListVisualizerFactory(const PhotoListVisualizerParam &param,
				       const paf::IDParam &iconTextureId);
	virtual ~PhotoIconListVisualizerFactory() {}

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent,
		paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);

	paf::IDParam m_iconTextureId;
};

} /* namespace photoimport */

#endif /* PHOTOIMPORT_PHOTO_ICON_LIST_VISUALIZER_H */
