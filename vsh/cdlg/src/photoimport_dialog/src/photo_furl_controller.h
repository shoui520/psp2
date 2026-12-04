/*
 * ScePhotoImportDialogPlugin: FurlStack animated navigation controller
 * (0x81018CB2 / 0x8101AADE), multi-selection session state (0x8100513E /
 * 0x8100692C), and Sony top-category metadata builder (0x810082CC / 0x8100BA6A).
 */
#ifndef PHOTOIMPORT_PHOTO_FURL_CONTROLLER_H
#define PHOTOIMPORT_PHOTO_FURL_CONTROLLER_H

#include <scetypes.h>
#include <common_dialog.h>
#include <photoimport_dialog.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <math/ngp/v2.h>
#include <widget/core/widget.h>
#include "photo_db.h"
#include "photo_query_builder.h"
#include "photo_category_views.h"

enum PhotoFurlTransitionState {
	PHOTO_FURL_IDLE = 0,
	PHOTO_FURL_PUSHING,
	PHOTO_FURL_POPPING,
	PHOTO_FURL_DRAGGING,
	PHOTO_FURL_SNAPPING_BACK,
	PHOTO_FURL_SNAPPING_POP
};

struct PhotoFurlLayer {
	PhotoFurlLayer()
		: containerWidget(NULL)
		, viewObject(NULL)
		, focusedIndex(0)
		, scrollPositionY(0.0f)
		, offsetX(0.0f)
		, targetOffsetX(0.0f)
		, alpha(1.0f)
		, scale(1.0f)
		, viewKind(0)
		, depthIndex(0)
	{
	}

	paf::string widgetId;
	paf::wstring headerTitle;
	paf::ui::Widget *containerWidget;
	PhotoListBaseView *viewObject;
	SceInt32 focusedIndex;
	float scrollPositionY;
	float offsetX;
	float targetOffsetX;
	float alpha;
	float scale;
	SceInt32 viewKind;
	SceUInt32 depthIndex;
};

struct PhotoFurlPendingCommand {
	bool isPush;
	PhotoListBaseView *viewObject;
	paf::wstring title;
	SceInt32 viewKind;
};

class PhotoFurlStackController {
public:
	PhotoFurlStackController(paf::Plugin *plugin, paf::ui::Widget *rootPlane);
	~PhotoFurlStackController();

	SceInt32 PushLayer(PhotoListBaseView *viewObject, const paf::wstring &title,
			   SceInt32 viewKind, bool animate);
	SceInt32 PopLayer(bool animate);
	SceInt32 PopToRoot(bool animate);
	void UpdateAnimation(float deltaSeconds);
	void BeginEdgeDrag(float pointerX, float pointerY);
	void UpdateEdgeDrag(float pointerX, float pointerY, float velocityX);
	void EndEdgeDrag(float pointerX, float velocityX);
	void SaveTopFocus(SceInt32 focusedIndex, float scrollY);
	SceInt32 RestoreTopFocus(float &outScrollY) const;
	void SetOverlayVisible(bool visible, float dimAlpha);
	void HandleOverlayCancelTap();
	SceInt32 GetDepth() const { return (SceInt32)m_layers.size(); }
	PhotoFurlLayer *GetTopLayer();
	const PhotoFurlLayer *GetTopLayer() const;
	PhotoFurlTransitionState GetTransitionState() const { return m_state; }
	void ClearAllLayers();

private:
	void ApplyLayerLayout();
	void CompleteTransition();
	void DrainPendingCommands();
	paf::string MakeUniqueViewName(const void *ownerPtr, SceUInt32 serial) const;

	paf::Plugin *m_plugin;
	paf::ui::Widget *m_rootPlane;
	paf::ui::Widget *m_overlayButton;
	paf::vector<PhotoFurlLayer> m_layers;
	paf::vector<PhotoFurlPendingCommand> m_pendingCommands;
	PhotoFurlTransitionState m_state;
	float m_screenWidth;
	float m_screenHeight;
	float m_animElapsed;
	float m_animDuration;
	float m_dragStartX;
	float m_dragCurrentX;
	float m_dragVelocityX;
	SceUInt32 m_viewSerial;
};

class PhotoSelectionSession {
public:
	PhotoSelectionSession();
	~PhotoSelectionSession();

	void Configure(bool multiSelect, SceUInt32 maxSelectionCount,
		       SceUInt32 allowedCodecMask);
	bool ToggleSelection(SceInt64 mrid, const PhotoRecordInfo &info);
	bool AddSelection(SceInt64 mrid, const PhotoRecordInfo &info);
	bool RemoveSelection(SceInt64 mrid);
	bool IsSelected(SceInt64 mrid) const;
	SceInt32 GetSelectionOrder(SceInt64 mrid) const;
	void ClearSelection();
	SceUInt32 GetSelectedCount() const { return (SceUInt32)m_selectedMrids.size(); }
	SceUInt32 GetMaxSelectionCount() const { return m_maxSelectionCount; }
	bool IsMultiSelect() const { return m_multiSelect; }
	bool CanSelectMore() const;
	SceInt64 GetSelectedMrid(SceUInt32 index) const;
	void SyncCellSelectionVisual(paf::ui::Widget *cellWidget, SceInt64 mrid) const;
	void UpdateSelectionCountWidget(paf::ui::Widget *statusWidget) const;
	SceInt32 BuildBatchImportResults(PhotoDBManager *dbManager,
					 const char *mountPoint,
					 paf::vector<ScePhotoImportDialogResult> &outResults,
					 paf::vector<PhotoRecordInfo> &outRecords) const;

private:
	bool m_multiSelect;
	SceUInt32 m_maxSelectionCount;
	SceUInt32 m_allowedCodecMask;
	paf::vector<SceInt64> m_selectedMrids;
	paf::vector<PhotoRecordInfo> m_selectedRecords;
};

enum PhotoTopCategoryId {
	PHOTO_CATEGORY_ALL = 0,
	PHOTO_CATEGORY_CAMERA,
	PHOTO_CATEGORY_SCREENSHOT,
	PHOTO_CATEGORY_BY_YEAR,
	PHOTO_CATEGORY_BY_MONTH,
	PHOTO_CATEGORY_PLAYLIST
};

struct PhotoTopCategorySpec {
	SceInt32 categoryId;
	const char *resourceMsgKey;
	const char *defaultTextureKey;
	const char *templateKey;
	PhotoQueryMode targetMode;
	SceUInt32 visibilityBit;
	bool requiresScreenshots;
	bool requiresPlaylists;
};

class PhotoTopCategoryBuilder {
public:
	static SceUInt32 GetDefaultCategorySpecs(const PhotoTopCategorySpec **outTable);
	static SceInt32 PopulateCategoryRows(paf::Plugin *plugin,
					     PhotoDBManager *dbManager,
					     SceUInt32 visibleMask,
					     SceInt32 dialogMode,
					     paf::vector<PhotoCategoryRow> &outRows);
	static SceInt32 ResolveCategoryQueryFilter(SceInt32 categoryId,
						   PhotoSortOrder sortOrder,
						   PhotoQueryFilter &outFilter);
	static paf::intrusive_ptr<paf::graph::Surface> LoadCategoryCoverSurface(
		paf::Plugin *plugin, PhotoDBManager *dbManager,
		paf::graph::SurfacePool *pool, SceInt32 categoryId);
};

#endif
