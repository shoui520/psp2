/*
 * ScePhotoImportDialogPlugin: Dedicated Sony view hierarchy inheriting from
 * PhotoListBaseView (photo_top_view, photo_year_view, photo_month_view,
 * photo_grid_view, photo_playlist_view, photo_playlist_grid_view,
 * photo_screenshot_view), plus CommonGuiDialog recovery/error prompts.
 */
#ifndef PHOTOIMPORT_PHOTO_CATEGORY_VIEWS_H
#define PHOTOIMPORT_PHOTO_CATEGORY_VIEWS_H

#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <common/job_slots.h>
#include <widget/core/widget.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include "photo_db.h"
#include "photo_visualizers.h"
#include "photo_query_builder.h"

class PhotoListBaseView {
public:
	PhotoListBaseView(paf::Plugin *plugin, PhotoDBManager *dbManager,
			  paf::common::JobSlots *thumbSlots);
	virtual ~PhotoListBaseView();

	virtual const char *GetViewName() const = 0;
	virtual SceInt32 BuildView(paf::ui::Widget *hostListWidget,
				   PhotoItemActionCallback actionCb, void *userData) = 0;
	virtual void TeardownView();
	virtual void RefreshView();
	virtual bool SupportsSort() const { return false; }
	virtual void SetSortOrder(PhotoSortOrder order) { m_sortOrder = order; }
	virtual PhotoSortOrder GetSortOrder() const { return m_sortOrder; }

	SceInt32 GetItemCount() const { return m_itemCount; }
	const paf::wstring &GetHeaderTitle() const { return m_headerTitle; }

protected:
	void AttachDBSource(paf::ui::Widget *hostListWidget, PhotoDBCellSource *cellSource,
			    const paf::wstring &segmentHeader);

	paf::Plugin *m_plugin;
	PhotoDBManager *m_dbManager;
	paf::common::JobSlots *m_thumbSlots;
	paf::ui::Widget *m_hostListWidget;
	paf::intrusive_ptr<PhotoDBSegmentSource> m_segSource;
	paf::intrusive_ptr<PhotoDBCellSource> m_cellSource;
	PhotoSortOrder m_sortOrder;
	paf::wstring m_headerTitle;
	SceInt32 m_itemCount;
};

class PhotoTopView : public PhotoListBaseView {
public:
	PhotoTopView(paf::Plugin *plugin, PhotoDBManager *dbManager,
		     paf::common::JobSlots *thumbSlots, SceUInt32 visibleCategoryMask);
	virtual ~PhotoTopView();

	virtual const char *GetViewName() const { return "photo_top_view"; }
	virtual SceInt32 BuildView(paf::ui::Widget *hostListWidget,
				   PhotoItemActionCallback actionCb, void *userData);
	const paf::vector<PhotoCategoryRow> &GetRows() const { return m_rows; }

private:
	SceUInt32 m_visibleCategoryMask;
	paf::vector<PhotoCategoryRow> m_rows;
	PhotoListVisualizer *m_visualizer;
};

class PhotoYearView : public PhotoListBaseView {
public:
	PhotoYearView(paf::Plugin *plugin, PhotoDBManager *dbManager,
		      paf::common::JobSlots *thumbSlots);
	virtual ~PhotoYearView();

	virtual const char *GetViewName() const { return "photo_year_view"; }
	virtual SceInt32 BuildView(paf::ui::Widget *hostListWidget,
				   PhotoItemActionCallback actionCb, void *userData);
	const paf::vector<PhotoCategoryRow> &GetRows() const { return m_rows; }

private:
	paf::vector<PhotoCategoryRow> m_rows;
	PhotoListVisualizer *m_visualizer;
};

class PhotoMonthView : public PhotoListBaseView {
public:
	PhotoMonthView(paf::Plugin *plugin, PhotoDBManager *dbManager,
		       paf::common::JobSlots *thumbSlots, SceInt32 filterYear);
	virtual ~PhotoMonthView();

	virtual const char *GetViewName() const { return "photo_month_view"; }
	virtual SceInt32 BuildView(paf::ui::Widget *hostListWidget,
				   PhotoItemActionCallback actionCb, void *userData);
	const paf::vector<PhotoCategoryRow> &GetRows() const { return m_rows; }

private:
	SceInt32 m_filterYear;
	paf::vector<PhotoCategoryRow> m_rows;
	PhotoListVisualizer *m_visualizer;
};

class PhotoGridView : public PhotoListBaseView {
public:
	PhotoGridView(paf::Plugin *plugin, PhotoDBManager *dbManager,
		      paf::common::JobSlots *thumbSlots, const PhotoQueryFilter &filter,
		      const paf::wstring &title, bool multiSelect);
	virtual ~PhotoGridView();

	virtual const char *GetViewName() const { return "photo_grid_view"; }
	virtual SceInt32 BuildView(paf::ui::Widget *hostListWidget,
				   PhotoItemActionCallback actionCb, void *userData);
	virtual bool SupportsSort() const { return true; }
	virtual void SetSortOrder(PhotoSortOrder order);

private:
	PhotoQueryFilter m_filter;
	bool m_multiSelect;
};

class PhotoPlaylistView : public PhotoListBaseView {
public:
	PhotoPlaylistView(paf::Plugin *plugin, PhotoDBManager *dbManager,
			  paf::common::JobSlots *thumbSlots);
	virtual ~PhotoPlaylistView();

	virtual const char *GetViewName() const { return "photo_playlist_view"; }
	virtual SceInt32 BuildView(paf::ui::Widget *hostListWidget,
				   PhotoItemActionCallback actionCb, void *userData);
	const paf::vector<PhotoCategoryRow> &GetRows() const { return m_rows; }

private:
	paf::vector<PhotoCategoryRow> m_rows;
	PhotoIconListVisualizer *m_visualizer;
};

class PhotoPlaylistGridView : public PhotoListBaseView {
public:
	PhotoPlaylistGridView(paf::Plugin *plugin, PhotoDBManager *dbManager,
			      paf::common::JobSlots *thumbSlots, SceInt64 listId,
			      const paf::wstring &title, bool multiSelect);
	virtual ~PhotoPlaylistGridView();

	virtual const char *GetViewName() const { return "photo_playlist_grid_view"; }
	virtual SceInt32 BuildView(paf::ui::Widget *hostListWidget,
				   PhotoItemActionCallback actionCb, void *userData);
	virtual bool SupportsSort() const { return true; }

private:
	SceInt64 m_listId;
	bool m_multiSelect;
};

class PhotoScreenshotView : public PhotoListBaseView {
public:
	PhotoScreenshotView(paf::Plugin *plugin, PhotoDBManager *dbManager,
			    paf::common::JobSlots *thumbSlots);
	virtual ~PhotoScreenshotView();

	virtual const char *GetViewName() const { return "photo_screenshot_view"; }
	virtual SceInt32 BuildView(paf::ui::Widget *hostListWidget,
				   PhotoItemActionCallback actionCb, void *userData);
	const paf::vector<PhotoCategoryRow> &GetRows() const { return m_rows; }

private:
	paf::vector<PhotoCategoryRow> m_rows;
	PhotoIconListVisualizer *m_visualizer;
};

/* CommonGuiDialog helpers for DB errors, empty photo storage, and recovery prompts */
typedef void (*PhotoDialogClosedCallback)(SceInt32 dialogResult, void *userData);

SceInt32 PhotoImportShowErrorPrompt(paf::Plugin *plugin, SceInt32 errorCode,
				    PhotoDialogClosedCallback cb, void *userData);
SceInt32 PhotoImportShowEmptyStoragePrompt(paf::Plugin *plugin,
					   PhotoDialogClosedCallback cb, void *userData);
SceInt32 PhotoImportShowDBRecoveryPrompt(paf::Plugin *plugin,
					 PhotoDialogClosedCallback cb, void *userData);
void PhotoImportClosePrompt(SceInt32 dialogId);

#endif /* PHOTOIMPORT_PHOTO_CATEGORY_VIEWS_H */
