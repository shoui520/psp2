/*
 * ScePhotoImportDialogPlugin: PhotoListBase and all 7 Sony photo browse views
 * (photo_top_view, photo_year_view, photo_month_view, photo_grid_view,
 *  photo_playlist_view, photo_playlist_grid_view, photo_screenshot_view),
 * localization formatters, sort popup menu, and multi-select state.
 */
#ifndef PHOTOIMPORT_PHOTO_VIEWS_H
#define PHOTOIMPORT_PHOTO_VIEWS_H

#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <common/job_slots.h>
#include <widget/core/widget.h>
#include <widget/w_file_list.h>
#include <popup_list_view.h>
#include "../../companion_dialog/src/furl_stack.h"
#include "../../savedata_dialog/filelist_view.h"
#include "db_filelist_query.h"
#include "photo_db.h"
#include "photo_visualizers.h"
#include "photo_category_views.h"
#include "photo_thumb_cache.h"
#include "photo_furl_controller.h"

class PhotoListView;

struct PhotoNavEntry {
	SceInt32 viewKind;
	paf::string filterKey;
	paf::wstring headerTitle;
	PhotoSortOrder sortOrder;
	SceInt64 playlistId;
	paf::ui::Widget *pageWidget;
};

class PhotoBrowseController {
public:
	PhotoBrowseController(paf::Plugin *plugin, PhotoDBManager *dbManager,
			      PhotoListView *ownerView);
	~PhotoBrowseController();

	SceInt32 AttachScene(paf::ui::Widget *sceneRoot, paf::ui::Widget *fileListWidget);
	void DetachScene();

	SceInt32 OpenTopView(SceUInt32 visibleCategoryMask);
	SceInt32 OpenYearView();
	SceInt32 OpenMonthView(const paf::string &yearKey);
	SceInt32 OpenGridView(const paf::string &whereClause, const paf::wstring &title,
			      PhotoSortOrder sortOrder);
	SceInt32 OpenPlaylistView();
	SceInt32 OpenPlaylistGridView(SceInt64 listId, const paf::wstring &playlistTitle);
	SceInt32 OpenScreenshotView();
	SceInt32 OpenScreenshotAlbumGrid(const paf::string &appliTitle);

	void PopView();
	void RefreshActiveView();
	void OpenSortPopup(paf::ui::Widget *anchorWidget);
	void ApplySortOrder(PhotoSortOrder newOrder);
	void ToggleSelection(SceInt64 mrid);
	bool IsSelected(SceInt64 mrid) const;
	void ClearSelections();
	SceUInt32 GetSelectedCount() const { return (SceUInt32)m_selectedMrids.size(); }
	SceInt64 GetFirstSelectedMrid() const;

	void ShowEmptyInfo(bool visible, const paf::wstring &message);
	void UpdateHeaderChrome(const paf::wstring &title, bool canGoBack, bool canSort);
	void UpdateSelectionFooter();

	static paf::wstring FormatYearLabel(paf::Plugin *plugin, const paf::string &yearStr);
	static paf::wstring FormatYearMonthLabel(paf::Plugin *plugin,
						 const paf::string &ymStr);
	static paf::wstring FormatOtherAlbumLabel(paf::Plugin *plugin);
	static paf::wstring FormatCountLabel(SceInt32 count);

private:
	void AttachSegmentSourceToFileList(BasicCellSource *cellSource);
	void PopulateCategoryWidgets(const paf::vector<PhotoCategoryRow> &rows, bool smallIcon);
	void PopulatePhotoGridWidgets(const paf::vector<PhotoRecordInfo> &records,
				      bool multiSelect);
	void PushNavEntry(SceInt32 viewKind, const paf::string &filterKey,
			  const paf::wstring &title, PhotoSortOrder sortOrder,
			  SceInt64 playlistId);
	void OnCategoryRowActivated(SceUInt32 index);
	void OnPhotoItemActivated(SceInt64 mrid, SceUInt32 index);

	static void OnCategoryClickStatic(SceInt64 itemId, SceUInt32 index, void *userData);
	static void OnPhotoClickStatic(SceInt64 itemId, SceUInt32 index, void *userData);
	static void OnBackButtonStatic(SceInt32 eventId, paf::ui::Handler *handler,
				       paf::ui::Event *ev, void *userData);
	static void OnSortButtonStatic(SceInt32 eventId, paf::ui::Handler *handler,
				       paf::ui::Event *ev, void *userData);
	static void OnConfirmButtonStatic(SceInt32 eventId, paf::ui::Handler *handler,
					  paf::ui::Event *ev, void *userData);
	static void OnCancelButtonStatic(SceInt32 eventId, paf::ui::Handler *handler,
					 paf::ui::Event *ev, void *userData);
	static void OnSortPopupSelectStatic(SceInt32 selectedIndex,
					    const PopupListItemData *item, void *userData);
	static void OnFurlDismissStatic(FurlStack *stack, void *userData);
	static void OnDBChangedStatic(SceInt32 eventType, SceInt64 rowid, void *userData);
	static void OnAsyncQueryDoneStatic(SceInt32 result, SceUInt32 rowCount,
					   void *userData);
	static void OnThumbReadyStatic(SceInt64 mrid, SceInt32 codecType,
				       paf::intrusive_ptr<paf::graph::Surface> surface,
				       float aspectRatio, SceInt32 status, void *userData);
	static void OnImportResultReadyStatic(SceInt32 errorCode,
					      const ScePhotoImportDialogResult &result,
					      const PhotoRecordInfo &record,
					      void *userData);

	paf::Plugin *m_plugin;
	PhotoDBManager *m_dbManager;
	PhotoListView *m_ownerView;
	paf::ui::Widget *m_sceneRoot;
	paf::ui::Widget *m_fileListWidget;
	paf::ui::Widget *m_emptyInfoWidget;
	paf::common::JobSlots m_querySlots;
	paf::common::JobSlots m_thumbSlots;
	FurlStack m_furlStack;
	PhotoThumbCache *m_thumbCache;
	PhotoFurlStackController *m_furlController;
	PhotoSelectionSession m_selectionSession;
	SceDBDCNDelegator32 m_dcnDelegator;
	DBResultIterator32 m_activeIterator;
	PhotoGridVisualizer *m_gridVisualizer;
	PhotoListVisualizer *m_listVisualizer;
	PhotoIconListVisualizer *m_iconListVisualizer;
	PhotoListBaseView *m_activeViewObj;
	paf::intrusive_ptr<BasicSegmentSource> m_segmentSource;
	paf::vector<PhotoNavEntry> m_navStack;
	paf::vector<PhotoCategoryRow> m_currentCategories;
	paf::vector<PhotoRecordInfo> m_currentPhotos;
	paf::vector<SceInt64> m_selectedMrids;
	PhotoSortOrder m_currentSort;
	SceUInt32 m_visibleCategoryMask;
	bool m_multiSelectMode;
	bool m_attached;
};

#endif /* PHOTOIMPORT_PHOTO_VIEWS_H */
