/*
 * ScePhotoImportDialogPlugin: photo_item_visualizer, photo_list_visualizer,
 * and photo_icon_list_visualizer for Sony's photo grid, album list, and
 * playlist/category list templates.
 */
#ifndef PHOTOIMPORT_PHOTO_VISUALIZERS_H
#define PHOTOIMPORT_PHOTO_VISUALIZERS_H

#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <common/job_slots.h>
#include <widget/core/widget.h>
#include <widget/w_list_item.h>
#include "../../savedata_dialog/filelist_view.h"
#include "db_filelist_query.h"
#include "photo_db.h"

typedef void (*PhotoItemActionCallback)(SceInt64 itemId, SceUInt32 index, void *userData);

struct PhotoCategoryRow {
	paf::string key;
	paf::wstring title;
	paf::wstring countLabel;
	SceInt64 previewMrid;
	SceInt32 itemCount;
	SceInt32 targetView;
};

class PhotoGridVisualizer : public DBVisualizer {
public:
	PhotoGridVisualizer(paf::Plugin *plugin, PhotoDBManager *dbManager,
			    paf::common::JobSlots *thumbSlots, DBResultIterator32 *iterator);
	virtual ~PhotoGridVisualizer();

	virtual bool IsInherit(const char *typeName) const;
	virtual const char *GetTypeName(void) const;

	paf::ui::ListItem *CreatePhotoCell(paf::ui::Widget *parent, SceUInt32 index);
	void BindPhotoRecord(paf::ui::Widget *cell, const PhotoRecordInfo &rec,
			     SceUInt32 index, bool multiSelect, bool selected);
	void SetActionCallback(PhotoItemActionCallback cb, void *userData);
	void ApplyStatusTexture(paf::ui::Widget *iconWidget, SceInt32 status,
				SceInt32 contentType);
	void UpdatePanoramaBadge(paf::ui::Widget *cell, SceInt32 genreType,
				 SceInt32 width, SceInt32 height);
	void UpdateDurationBadge(paf::ui::Widget *cell, SceInt32 contentType,
				 SceInt32 durationSec);

	static const char *TypeName() { return "photo_item_visualizer"; }

private:
	static void OnPhotoButtonDecide(SceInt32 eventId, paf::ui::Handler *handler,
					paf::ui::Event *ev, void *userData);

	PhotoDBManager *m_dbManager;
	paf::common::JobSlots *m_thumbSlots;
	PhotoItemActionCallback m_actionCb;
	void *m_actionUserData;
};

class PhotoListVisualizer : public FileListVisualizer {
public:
	PhotoListVisualizer(paf::Plugin *plugin, PhotoDBManager *dbManager,
			    paf::common::JobSlots *thumbSlots);
	virtual ~PhotoListVisualizer();

	virtual bool IsInherit(const char *typeName) const;
	virtual const char *GetTypeName(void) const;

	paf::ui::ListItem *CreateListCell(paf::ui::Widget *parent, SceUInt32 index);
	void BindCategoryRow(paf::ui::Widget *cell, const PhotoCategoryRow &row,
			     SceUInt32 index);
	void SetActionCallback(PhotoItemActionCallback cb, void *userData);

	static const char *TypeName() { return "photo_list_visualizer"; }

private:
	static void OnListButtonDecide(SceInt32 eventId, paf::ui::Handler *handler,
				       paf::ui::Event *ev, void *userData);

	PhotoDBManager *m_dbManager;
	paf::common::JobSlots *m_thumbSlots;
	PhotoItemActionCallback m_actionCb;
	void *m_actionUserData;
};

class PhotoIconListVisualizer : public FileListVisualizer {
public:
	PhotoIconListVisualizer(paf::Plugin *plugin, PhotoDBManager *dbManager,
				paf::common::JobSlots *thumbSlots);
	virtual ~PhotoIconListVisualizer();

	virtual bool IsInherit(const char *typeName) const;
	virtual const char *GetTypeName(void) const;

	paf::ui::ListItem *CreateSmallListCell(paf::ui::Widget *parent, SceUInt32 index);
	void BindSmallCategoryRow(paf::ui::Widget *cell, const PhotoCategoryRow &row,
				  SceUInt32 index);
	void SetActionCallback(PhotoItemActionCallback cb, void *userData);

	static const char *TypeName() { return "photo_icon_list_visualizer"; }

private:
	static void OnSmallListButtonDecide(SceInt32 eventId, paf::ui::Handler *handler,
					    paf::ui::Event *ev, void *userData);

	PhotoDBManager *m_dbManager;
	paf::common::JobSlots *m_thumbSlots;
	PhotoItemActionCallback m_actionCb;
	void *m_actionUserData;
};

#endif /* PHOTOIMPORT_PHOTO_VISUALIZERS_H */
