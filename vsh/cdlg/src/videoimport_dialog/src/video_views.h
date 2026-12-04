/*
 * SceVideoImportDialogPlugin: VideoBrowseController, VideoContentInfoVisualizer,
 * VideoIconListVisualizer, VideoDetailItemVisualizer, VideoListBaseView
 * hierarchy (video_top_view, video_list_view, video_item_view, video_content_view),
 * PopupListView sort menu, FurlStack navigation, and SceCommonGuiDialog prompts.
 */
#ifndef VIDEOIMPORT_VIDEO_VIEWS_H
#define VIDEOIMPORT_VIDEO_VIEWS_H

#include <scetypes.h>
#include <common_dialog.h>
#include <videoimport_dialog.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <common/job_slots.h>
#include <widget/core/widget.h>
#include <widget/w_file_list.h>
#include <popup_list_view.h>
#include "../../companion_dialog/src/furl_stack.h"
#include "../../savedata_dialog/filelist_view.h"
#include "../../photoimport_dialog/src/db_filelist_query.h"
#include "video_db.h"
#include "video_index_cache.h"

class VideoListView;
class VideoContentInfoView;
class VideoFurlStackController;
class VideoThumbSurfaceCache;
class VideoSelectionSession;
class VideoListBaseView;
class VideoListVisualizer;
class VideoParentalGate;
class VideoIndexBarController;
class VideoMultistageQueryEngine;
class VideoThumbnailPipeline;
class VideoSortController;

typedef void (*VideoItemActionCallback)(SceInt64 itemId, SceUInt32 index,
					void *userData);

struct VideoTopRow {
	VideoCategoryKind categoryKind;
	SceInt64 listId;
	paf::string typeKey;
	paf::wstring title;
	paf::wstring countLabel;
	SceInt32 itemCount;
	SceInt64 previewMrid;
};

struct VideoNavEntry {
	SceInt32 viewKind;
	SceInt64 listId;
	SceInt64 contentMrid;
	paf::string filterKey;
	paf::wstring title;
	VideoSortOrder sortOrder;
};

class VideoMetadataFormatter {
public:
	static paf::wstring FormatDurationShort(SceUInt64 durationSec);
	static paf::wstring FormatFileSize(SceUInt64 sizeBytes);
	static paf::wstring FormatCountTitle(SceInt32 count, bool isAlbum);
	static paf::wstring FormatResolution(SceUInt32 width, SceUInt32 height);
	static paf::wstring FormatParentalLevel(SceInt32 level);
	static paf::wstring FormatExpireStatus(paf::Plugin *plugin,
					       SceInt64 expireTime,
					       SceInt64 nowTime,
					       bool &outExpired);
};

class VideoContentInfoVisualizer : public FileListVisualizer {
public:
	VideoContentInfoVisualizer(paf::Plugin *plugin, VideoDBManager *dbManager,
				   paf::common::JobSlots *thumbSlots);
	virtual ~VideoContentInfoVisualizer();

	virtual bool IsInherit(const char *typeName) const;
	virtual const char *GetTypeName(void) const;

	paf::ui::Widget *BuildInfoPanel(paf::ui::Widget *parent,
					const VideoRecordInfo &record);
	void AppendInfoRow(paf::ui::Widget *parent, const paf::wstring &label,
			   const paf::wstring &value);

	static const char *TypeName() { return "video_content_info_visualizer"; }

private:
	paf::Plugin *m_plugin;
	VideoDBManager *m_dbManager;
	paf::common::JobSlots *m_thumbSlots;
};

class VideoIconListVisualizer : public FileListVisualizer {
public:
	VideoIconListVisualizer(paf::Plugin *plugin, VideoDBManager *dbManager,
				paf::common::JobSlots *thumbSlots);
	virtual ~VideoIconListVisualizer();

	virtual bool IsInherit(const char *typeName) const;
	virtual const char *GetTypeName(void) const;

	paf::ui::ListItem *CreateAlbumCell(paf::ui::Widget *parent, SceUInt32 index);
	void BindTopRow(paf::ui::Widget *cell, const VideoTopRow &row, SceUInt32 index);
	void SetActionCallback(VideoItemActionCallback cb, void *userData);

	static const char *TypeName() { return "video_icon_list_visualizer"; }

private:
	static void OnAlbumButtonDecide(SceInt32 eventId, paf::ui::Handler *handler,
					paf::ui::Event *ev, void *userData);

	VideoDBManager *m_dbManager;
	paf::common::JobSlots *m_thumbSlots;
	VideoItemActionCallback m_actionCb;
	void *m_actionUserData;
};

class VideoDetailItemVisualizer : public DBVisualizer {
public:
	VideoDetailItemVisualizer(paf::Plugin *plugin, VideoDBManager *dbManager,
				  paf::common::JobSlots *thumbSlots,
				  DBResultIterator32 *iterator);
	virtual ~VideoDetailItemVisualizer();

	virtual bool IsInherit(const char *typeName) const;
	virtual const char *GetTypeName(void) const;

	paf::ui::ListItem *CreateVideoCell(paf::ui::Widget *parent, SceUInt32 index);
	void BindVideoRecord(paf::ui::Widget *cell, const VideoRecordInfo &rec,
			     SceUInt32 index, bool multiSelect, bool selected,
			     SceInt32 systemParentalLevel);
	void ApplyStatusTexture(paf::ui::Widget *iconWidget, SceInt32 status,
				bool locked);
	void SetActionCallback(VideoItemActionCallback cb, void *userData);
	void SetInfoCallback(VideoItemActionCallback cb, void *userData);

	static const char *TypeName() { return "video_item_visualizer"; }

private:
	static void OnVideoButtonDecide(SceInt32 eventId, paf::ui::Handler *handler,
					paf::ui::Event *ev, void *userData);
	static void OnInfoButtonDecide(SceInt32 eventId, paf::ui::Handler *handler,
				       paf::ui::Event *ev, void *userData);

	VideoDBManager *m_dbManager;
	paf::common::JobSlots *m_thumbSlots;
	VideoItemActionCallback m_actionCb;
	void *m_actionUserData;
	VideoItemActionCallback m_infoCb;
	void *m_infoUserData;
};

class VideoBrowseController {
public:
	VideoBrowseController(paf::Plugin *plugin, VideoDBManager *dbManager,
			      VideoListView *ownerView);
	~VideoBrowseController();

	SceInt32 AttachScene(paf::ui::Widget *sceneRoot, paf::ui::Widget *fileListWidget);
	void DetachScene();

	SceInt32 OpenTopView(SceUInt32 visibleCategoryMask);
	SceInt32 OpenAlbumListView(const paf::string &listType,
				   const paf::wstring &title);
	SceInt32 OpenVideoItemView(const paf::string &whereClause,
				   const paf::wstring &title,
				   VideoSortOrder sortOrder,
				   SceInt64 listId);
	SceInt32 OpenVideoContentView(SceInt64 mrid);
	void PopView();
	void RefreshActiveView();
	void OpenSortPopup(paf::ui::Widget *anchorWidget);
	void ApplySortOrder(VideoSortOrder newOrder);
	void SetMultiSelect(bool enabled) { m_multiSelectMode = enabled; }
	void ToggleSelection(SceInt64 mrid);
	bool IsSelected(SceInt64 mrid) const;
	SceInt64 GetFirstSelectedMrid() const;
	void ShowEmptyInfo(bool visible, const paf::wstring &message);
	void JumpToIndexBucket(SceUInt32 bucketIdx);

private:
	void AttachSegmentSourceToFileList(BasicCellSource *cellSource);
	void PopulateTopRows(const paf::vector<VideoTopRow> &rows);
	void PopulateVideoRows(const paf::vector<VideoRecordInfo> &records);
	void OnTopRowActivated(SceUInt32 index);
	void OnVideoRowActivated(SceInt64 mrid, SceUInt32 index);
	void OnVideoInfoActivated(SceInt64 mrid, SceUInt32 index);

	static void OnTopClickStatic(SceInt64 itemId, SceUInt32 index, void *userData);
	static void OnVideoClickStatic(SceInt64 itemId, SceUInt32 index, void *userData);
	static void OnInfoClickStatic(SceInt64 itemId, SceUInt32 index, void *userData);
	static void OnBackButtonStatic(SceInt32 eventId, paf::ui::Handler *handler,
				       paf::ui::Event *ev, void *userData);
	static void OnSortButtonStatic(SceInt32 eventId, paf::ui::Handler *handler,
				       paf::ui::Event *ev, void *userData);
	static void OnConfirmButtonStatic(SceInt32 eventId, paf::ui::Handler *handler,
					  paf::ui::Event *ev, void *userData);
	static void OnCancelButtonStatic(SceInt32 eventId, paf::ui::Handler *handler,
					 paf::ui::Event *ev, void *userData);
	static void OnSortPopupSelectStatic(SceInt32 selectedIndex,
					    const PopupListItemData *item,
					    void *userData);
	static void OnFurlDismissStatic(FurlStack *stack, void *userData);
	static void OnDBChangedStatic(SceInt32 eventType, SceInt64 rowid, void *userData);
	static void OnItemCountDoneStatic(SceInt32 categoryKind, SceInt32 count,
					  void *userData);
	static void OnThumbLoadedStatic(SceInt64 mrid,
					paf::intrusive_ptr<paf::graph::Surface> surface,
					SceInt32 status, void *userData);

	paf::Plugin *m_plugin;
	VideoDBManager *m_dbManager;
	VideoListView *m_ownerView;
	paf::ui::Widget *m_sceneRoot;
	paf::ui::Widget *m_fileListWidget;
	paf::ui::Widget *m_emptyInfoWidget;
	paf::common::JobSlots m_querySlots;
	paf::common::JobSlots m_thumbSlots;
	FurlStack m_furlStack;
	SceDBDCNDelegator32 m_dcnDelegator;
	DBResultIterator32 m_activeIterator;
	SceVideoListIndxCache m_indexCache;
	VideoDetailItemVisualizer *m_itemVisualizer;
	VideoIconListVisualizer *m_iconListVisualizer;
	VideoContentInfoVisualizer *m_contentInfoVisualizer;
	VideoContentInfoView *m_contentInfoView;
	VideoFurlStackController *m_furlController;
	VideoThumbSurfaceCache *m_thumbCache;
	VideoSelectionSession *m_selectionSession;
	VideoListBaseView *m_activeViewObj;
	VideoListVisualizer *m_listVisualizer;
	VideoParentalGate *m_parentalGate;
	VideoIndexBarController *m_indexBar;
	VideoMultistageQueryEngine *m_multistageEngine;
	VideoThumbnailPipeline *m_thumbPipeline;
	VideoSortController *m_sortController;
	paf::intrusive_ptr<BasicSegmentSource> m_segmentSource;
	paf::vector<VideoNavEntry> m_navStack;
	paf::vector<VideoTopRow> m_currentTopRows;
	paf::vector<VideoRecordInfo> m_currentVideos;
	paf::vector<SceInt64> m_selectedMrids;
	VideoSortOrder m_currentSort;
	SceUInt32 m_visibleCategoryMask;
	SceInt32 m_systemParentalLevel;
	bool m_multiSelectMode;
	bool m_attached;
};

#endif
