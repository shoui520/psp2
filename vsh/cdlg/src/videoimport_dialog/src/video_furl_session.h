/*
 * SceVideoImportDialogPlugin: FurlStack animated navigation controller
 * (0x810210BA / 0x81022EE6), BasicImageJob / LRU thumbnail surface cache
 * (0x81028E08), multi-select session, SceCommonGuiDialog prompts, and
 * VideoImportDialogSession lifecycle (0x8100000A..0x81003500 / 0x810265EC).
 */
#ifndef VIDEOIMPORT_VIDEO_FURL_SESSION_H
#define VIDEOIMPORT_VIDEO_FURL_SESSION_H

#include <scetypes.h>
#include <common_dialog.h>
#include <videoimport_dialog.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <thread/thread.h>
#include <common/job_slots.h>
#include <graphics/surface/surface.h>
#include <widget/core/widget.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include "video_db.h"
#include "video_album_views.h"

enum VideoFurlTransitionState {
	VIDEO_FURL_IDLE = 0,
	VIDEO_FURL_PUSHING,
	VIDEO_FURL_POPPING,
	VIDEO_FURL_DRAGGING,
	VIDEO_FURL_SNAPPING_BACK,
	VIDEO_FURL_SNAPPING_POP
};

struct VideoFurlLayer {
	VideoFurlLayer()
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
	VideoListBaseView *viewObject;
	SceInt32 focusedIndex;
	float scrollPositionY;
	float offsetX;
	float targetOffsetX;
	float alpha;
	float scale;
	SceInt32 viewKind;
	SceUInt32 depthIndex;
};

struct VideoFurlPendingCmd {
	bool isPush;
	VideoListBaseView *viewObject;
	paf::wstring title;
	SceInt32 viewKind;
};

class VideoFurlStackController {
public:
	VideoFurlStackController(paf::Plugin *plugin, paf::ui::Widget *rootPlane);
	~VideoFurlStackController();

	SceInt32 PushLayer(VideoListBaseView *viewObject, const paf::wstring &title,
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
	VideoFurlLayer *GetTopLayer();
	const VideoFurlLayer *GetTopLayer() const;
	void ClearAllLayers();

private:
	void ApplyLayerLayout();
	void CompleteTransition();
	void DrainPendingCommands();
	paf::string MakeUniqueViewName(const void *ownerPtr, SceUInt32 serial) const;

	paf::Plugin *m_plugin;
	paf::ui::Widget *m_rootPlane;
	paf::ui::Widget *m_overlayButton;
	paf::vector<VideoFurlLayer> m_layers;
	paf::vector<VideoFurlPendingCmd> m_pendingCommands;
	VideoFurlTransitionState m_state;
	float m_screenWidth;
	float m_screenHeight;
	float m_animElapsed;
	float m_animDuration;
	float m_dragStartX;
	float m_dragCurrentX;
	float m_dragVelocityX;
	SceUInt32 m_viewSerial;
};

struct VideoThumbCacheEntry {
	SceInt64 mrid;
	SceInt32 iconOffset;
	SceInt32 status;
	SceUInt32 lastAccessTick;
	paf::intrusive_ptr<paf::graph::Surface> surface;
};

class VideoImageLoadJob : public paf::common::SlotJobItem {
public:
	VideoImageLoadJob(const paf::string &path, SceInt32 offset, SceInt32 size,
			  SceInt64 mrid, VideoThumbLoadedCallback callback, void *userData);
	virtual ~VideoImageLoadJob();

	virtual SceInt32 Run();
	virtual void Finish(SceInt32 result);

	void CancelJob() { m_canceled = true; }

private:
	paf::string m_path;
	SceInt32 m_offset;
	SceInt32 m_size;
	SceInt64 m_mrid;
	bool m_canceled;
	SceInt32 m_status;
	paf::intrusive_ptr<paf::graph::Surface> m_surface;
	VideoThumbLoadedCallback m_callback;
	void *m_userData;
};

class VideoThumbSurfaceCache {
public:
	VideoThumbSurfaceCache(paf::Plugin *plugin, paf::common::JobSlots *jobSlots,
			       SceUInt32 maxEntries);
	~VideoThumbSurfaceCache();

	bool Lookup(SceInt64 mrid, SceInt32 iconOffset,
		    paf::intrusive_ptr<paf::graph::Surface> &outSurface,
		    SceInt32 &outStatus);
	void Store(SceInt64 mrid, SceInt32 iconOffset,
		   const paf::intrusive_ptr<paf::graph::Surface> &surface,
		   SceInt32 status);
	SceInt32 RequestImage(SceInt64 mrid, const paf::string &iconPath,
			      SceInt32 iconOffset, SceInt32 iconSize,
			      VideoThumbLoadedCallback callback, void *userData);
	void CancelPendingJobs();
	void EvictAll();
	void EvictToLimit(SceUInt32 limit);
	SceUInt32 GetCachedCount();
	paf::intrusive_ptr<paf::graph::Surface> GetStatusFallback(SceInt32 status,
								  bool locked);

private:
	void EvictOldestLocked();

	paf::Plugin *m_plugin;
	paf::common::JobSlots *m_jobSlots;
	paf::thread::RMutex m_mutex;
	paf::vector<VideoThumbCacheEntry> m_entries;
	paf::vector<VideoImageLoadJob *> m_pendingJobs;
	SceUInt32 m_maxEntries;
	SceUInt32 m_accessCounter;
};

class VideoSelectionSession {
public:
	VideoSelectionSession();
	~VideoSelectionSession();

	void Configure(bool multiSelect, SceUInt32 maxSelectionCount);
	bool ToggleSelection(SceInt64 mrid, const VideoRecordInfo &info);
	bool AddSelection(SceInt64 mrid, const VideoRecordInfo &info);
	bool RemoveSelection(SceInt64 mrid);
	bool IsSelected(SceInt64 mrid) const;
	void ClearSelection();
	SceUInt32 GetSelectedCount() const { return (SceUInt32)m_selectedMrids.size(); }
	SceInt64 GetSelectedMrid(SceUInt32 index) const;
	void SyncCellVisuals(paf::ui::Widget *cellWidget, SceInt64 mrid) const;
	SceInt32 BuildItemDataList(VideoDBManager *dbManager, const char *mountPoint,
				   paf::vector<SceVideoImportDialogItemData> &outItems) const;

private:
	bool m_multiSelect;
	SceUInt32 m_maxSelectionCount;
	paf::vector<SceInt64> m_selectedMrids;
	paf::vector<VideoRecordInfo> m_selectedRecords;
};

enum VideoDialogSessionState {
	VIDEO_SESSION_UNINITIALIZED = 0,
	VIDEO_SESSION_MOUNTING,
	VIDEO_SESSION_OPENING_DB,
	VIDEO_SESSION_RECOVERING_DB,
	VIDEO_SESSION_BROWSING,
	VIDEO_SESSION_RESOLVING_RESULT,
	VIDEO_SESSION_SHOWING_ERROR,
	VIDEO_SESSION_COMPLETED,
	VIDEO_SESSION_CANCELED
};

class VideoImportDialogSession {
public:
	VideoImportDialogSession(paf::Plugin *plugin);
	~VideoImportDialogSession();

	SceInt32 ConfigureFromParam(const SceVideoImportDialogParam *param,
				    SceInt32 drawPriority,
				    const SceCommonDialogColor *bgColor);
	SceInt32 MountVideoStorage();
	void UnmountVideoStorage();
	SceInt32 OpenAndVerifyDatabase(VideoDBManager *dbManager);
	SceInt32 HandleDatabaseError(VideoDBManager *dbManager, SceInt32 dbError);
	SceInt32 CommitSelection(VideoDBManager *dbManager, SceInt64 mrid,
				 SceVideoImportDialogResult &outResult,
				 SceVideoImportDialogItemData &outItemData);
	void CancelSession();
	void OnFrameUpdate(float deltaSeconds);
	SceInt32 ShowErrorPrompt(SceInt32 errorCode,
				 void (*onClosed)(SceInt32, void *), void *userData);
	SceInt32 ShowDBRecoveryPrompt(void (*onClosed)(SceInt32, void *),
				      void *userData);
	void CloseActivePrompt();

	VideoDialogSessionState GetState() const { return m_state; }
	SceInt32 GetSystemLanguage() const { return m_systemLanguage; }
	SceInt32 GetSystemParentalLevel() const { return m_systemParentalLevel; }
	bool IsFinished() const;

	static SceInt32 ValidateImportParam(const SceVideoImportDialogParam *param);
	static void FillItemDataFromRecord(const VideoRecordInfo &record,
					   const char *mountPoint,
					   SceVideoImportDialogItemData &outItemData);

private:
	void QuerySystemRegistrySettings();
	bool ProbeDatabaseReadable(const char *path) const;

	paf::Plugin *m_plugin;
	VideoDialogSessionState m_state;
	paf::string m_activeMountPoint;
	paf::string m_dbPath;
	SceInt32 m_drawPriority;
	SceCommonDialogColor m_bgColor;
	SceInt32 m_systemLanguage;
	SceInt32 m_systemParentalLevel;
	SceInt32 m_activeDialogId;
	SceInt32 m_lastError;
	SceInt32 m_recoveryAttempts;
	SceUInt32 m_frameCounter;
	float m_elapsedSeconds;
	bool m_storageMounted;
};

#endif
