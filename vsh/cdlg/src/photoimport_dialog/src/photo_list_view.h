/*
 * ScePhotoImportDialogPlugin: PhotoListView (0x8100A7DC..0x8100B8A3) and subclasses
 * PhotoMonthView, PhotoPlaylistView, PhotoScreenshotView, PhotoTopView, PhotoYearView.
 */
#ifndef PHOTOIMPORT_PHOTO_LIST_VIEW_H
#define PHOTOIMPORT_PHOTO_LIST_VIEW_H

#include <scetypes.h>
#include <plugin.h>
#include <math/math.h>
#include <widget/core/widget.h>
#include <widget/w_file_list.h>
#include "photo_list_base.h"
#include "photo_cell_source.h"
#include "photo_visualizer.h"

struct PhotoListEvent {
	SceInt32 segmentIndex;
	SceInt32 cellIndex;
	photoimport::PhotoListVisualizer *visualizer;
	SceInt32 count;
	SceInt32 flags;
};

struct PhotoTopListEvent {
	SceInt32 segmentIndex;
	SceInt32 cellIndex;
	photoimport::PhotoListVisualizer *visualizer;
	SceInt32 count;
	SceInt32 flags;
	SceInt32 reserved;
};

/* Category/group list FileList view (0x8100A7DC..0x8100B8A3). */
class PhotoListView : public PhotoListBase {
public:
	static const char *TypeName();

	explicit PhotoListView(paf::Plugin *plugin);
	virtual ~PhotoListView();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void UpdateCheckBoxes(paf::ui::FileList *fileList);
	virtual paf::intrusive_ptr<paf::ui::filelist::SegmentSource> CreateSegmentSource(
		paf::ui::Widget *parent);

	virtual void OnVisualizerUpdated(filelist::DBVisualizer *visualizer);
	virtual void OnItemDecide(int32_t type, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnListVisualizerUpdated(photoimport::PhotoListVisualizer *visualizer);
	virtual void OnItemLongPress(int32_t type, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnCheckChanged(photoimport::PhotoListVisualizer *visualizer, bool checked);
	virtual void OnCountChanged(filelist::DBCellSource *source, SceInt32 count);

	void SetQueryType(SceInt32 queryType, SceInt32 sortOrder);
	void FocusCell(SceInt32 segmentIndex, SceInt32 cellIndex);

protected:
	void NotifyListEvent(int32_t event, void *arg);

	static void VisualizerUpdatedCB(filelist::DBVisualizer *visualizer, void *userdata);
	static void ItemDecideCB(int32_t type, paf::ui::Handler *handler, paf::ui::Event *event,
				 void *userdata);
	static void ListVisualizerUpdatedCB(photoimport::PhotoListVisualizer *visualizer, void *userdata);
	static void ItemLongPressCB(int32_t type, paf::ui::Handler *handler, paf::ui::Event *event,
				    void *userdata);
	static void CountChangedCB(filelist::DBCellSource *source, SceInt32 count, void *userdata);

	static const paf::math::v4 s_cellSize;

public:
	photoimport::PhotoCellSourceParam m_queryParam;
};

/* By-month list view (0x81007D8C..0x81007E3B). */
class PhotoMonthView : public PhotoListView {
public:
	static const char *TypeName();

	explicit PhotoMonthView(paf::Plugin *plugin);
	virtual ~PhotoMonthView();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void OnCountChanged(filelist::DBCellSource *source, SceInt32 count);
};

/* Albums/playlists list view (0x81008128..0x810081AB). */
class PhotoPlaylistView : public PhotoListView {
public:
	static const char *TypeName();

	explicit PhotoPlaylistView(paf::Plugin *plugin);
	virtual ~PhotoPlaylistView();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
};

/* Screenshots-by-app list view (0x810081AC..0x8100822F). */
class PhotoScreenshotView : public PhotoListView {
public:
	static const char *TypeName();

	explicit PhotoScreenshotView(paf::Plugin *plugin);
	virtual ~PhotoScreenshotView();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
};

/* Top-level category menu view (0x81008230..0x81008B9B). */
class PhotoTopView : public PhotoListView {
public:
	static const char *TypeName();

	explicit PhotoTopView(paf::Plugin *plugin);
	virtual ~PhotoTopView();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual paf::intrusive_ptr<paf::ui::filelist::SegmentSource> CreateSegmentSource(
		paf::ui::Widget *parent);
	virtual void OnCountChanged(filelist::DBCellSource *source, SceInt32 count);

	void EnableCategory(SceInt32 categoryIndex);

private:
	static const paf::math::v4 s_topCellSize;

	SceInt32 m_pendingSegments;
	SceInt32 m_totalCount;
	SceUInt32 m_categoryMask;
};

/* By-year list view (0x81008B9C..0x81008C4C). */
class PhotoYearView : public PhotoListView {
public:
	static const char *TypeName();

	explicit PhotoYearView(paf::Plugin *plugin);
	virtual ~PhotoYearView();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void OnCountChanged(filelist::DBCellSource *source, SceInt32 count);
};

#endif /* PHOTOIMPORT_PHOTO_LIST_VIEW_H */
