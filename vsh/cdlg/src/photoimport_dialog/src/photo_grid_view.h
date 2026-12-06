/*
 * ScePhotoImportDialogPlugin: PhotoGridView (0x81005EF4..0x81007067) and
 * PhotoPlaylistGridView (0x81007E3C..0x81008127).
 */
#ifndef PHOTOIMPORT_PHOTO_GRID_VIEW_H
#define PHOTOIMPORT_PHOTO_GRID_VIEW_H

#include <scetypes.h>
#include <plugin.h>
#include <math/math.h>
#include <widget/core/widget.h>
#include <widget/w_file_list.h>
#include "photo_list_base.h"
#include "photo_cell_source.h"
#include "photo_visualizer.h"

struct PhotoGridEvent {
	photoimport::PhotoItemVisualizer *visualizer;
	SceInt32 count;
};

/* Thumbnail grid FileList view (0x81005EF4..0x81007067). */
class PhotoGridView : public PhotoListBase {
public:
	static const char *TypeName();

	explicit PhotoGridView(paf::Plugin *plugin);
	virtual ~PhotoGridView();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void UpdateCheckBoxes(paf::ui::FileList *fileList);
	virtual paf::intrusive_ptr<paf::ui::filelist::SegmentSource> CreateSegmentSource(
		paf::ui::Widget *parent);

	virtual void OnVisualizerUpdated(filelist::DBVisualizer *visualizer);
	virtual void OnItemDecide(int32_t type, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnItemLongPress(int32_t type, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnCheckChanged(photoimport::PhotoItemVisualizer *visualizer, bool checked);
	virtual void OnCountChanged(filelist::DBCellSource *source, SceInt32 count);
	virtual void OnCellSourceUpdated(filelist::DBCellSource *source);
	virtual void SetSortOrder(SceInt32 sortOrder);

	void SetQueryParam(const photoimport::PhotoCellSourceParam &param);
	void FocusCell(SceInt32 segmentIndex, SceInt32 cellIndex);

private:
	static void VisualizerUpdatedCB(filelist::DBVisualizer *visualizer, void *userdata);
	static void ItemDecideCB(int32_t type, paf::ui::Handler *handler, paf::ui::Event *event,
				 void *userdata);
	static void ItemLongPressCB(int32_t type, paf::ui::Handler *handler, paf::ui::Event *event,
				    void *userdata);
	static void CheckChangedCB(photoimport::PhotoItemVisualizer *visualizer, bool checked,
				   void *userdata);
	static void CountChangedCB(filelist::DBCellSource *source, SceInt32 count, void *userdata);
	static void CellSourceUpdatedCB(filelist::DBCellSource *source, void *userdata);

	static const paf::math::v4 s_cellSize;

public:
	photoimport::PhotoCellSourceParam m_queryParam;
	photoimport::PhotoCellSource *m_cellSource;
};

/* Album/playlist item grid view (0x81007E3C..0x81008127). */
class PhotoPlaylistGridView : public PhotoGridView {
public:
	static const char *TypeName();

	explicit PhotoPlaylistGridView(paf::Plugin *plugin);
	virtual ~PhotoPlaylistGridView();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;

	void SetListId(SceInt64 listId);

	SceInt64 m_listId;
};

#endif /* PHOTOIMPORT_PHOTO_GRID_VIEW_H */
