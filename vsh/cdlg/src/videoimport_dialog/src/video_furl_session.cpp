/*
 * SceVideoImportDialogPlugin: FurlStack animated navigation controller
 * (0x810210BA / 0x81022EE6), BasicImageJob / LRU thumbnail surface cache
 * (0x81028E08), multi-select session, SceCommonGuiDialog prompts, and
 * VideoImportDialogSession lifecycle (0x8100000A..0x81003500 / 0x810265EC).
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <file/localfile.h>
#include <common/char_encoding.h>
#include <versatileparam/idparam.h>
#include <math/ngp/v4.h>
#include "video_furl_session.h"
#include "video_registry_prefs.h"

extern "C" {
int sceAppMgrMmsMount(int id, char *mountPoint);
int sceAppMgrUmount(const char *mountPoint);
}

using namespace paf;

static float ClampUnitF(float value)
{
	if (value < 0.0f)
		return 0.0f;
	if (value > 1.0f)
		return 1.0f;
	return value;
}

static float EaseOutCubicF(float progress)
{
	float inv = 1.0f - ClampUnitF(progress);
	return 1.0f - (inv * inv * inv);
}

static const char *const kDefaultVideoDbPath = "ux0:/mms/video/AVContent.db";
static const char *const kDefaultVideoMount = "video0:";
static const char *const kFallbackVideoRoot = "ux0:/video";

VideoFurlStackController::VideoFurlStackController(Plugin *plugin,
						   ui::Widget *rootPlane)
	: m_plugin(plugin)
	, m_rootPlane(rootPlane)
	, m_overlayButton(NULL)
	, m_layers()
	, m_pendingCommands()
	, m_state(VIDEO_FURL_IDLE)
	, m_screenWidth(960.0f)
	, m_screenHeight(544.0f)
	, m_animElapsed(0.0f)
	, m_animDuration(0.24f)
	, m_dragStartX(0.0f)
	, m_dragCurrentX(0.0f)
	, m_dragVelocityX(0.0f)
	, m_viewSerial(0)
{
	if (m_rootPlane != NULL) {
		m_overlayButton = m_rootPlane->FindChild(
			IDParam("furl_stack_overlay_button"), 0);
	}
}

VideoFurlStackController::~VideoFurlStackController()
{
	ClearAllLayers();
}

string VideoFurlStackController::MakeUniqueViewName(const void *ownerPtr,
						    SceUInt32 serial) const
{
	char buf[96];
	sce_paf_snprintf(buf, sizeof(buf), "view_%p_%p_%p_%u",
			 (const void *)this, (const void *)m_rootPlane,
			 ownerPtr, (unsigned int)serial);
	return string(buf);
}

SceInt32 VideoFurlStackController::PushLayer(VideoListBaseView *viewObject,
					     const wstring &title,
					     SceInt32 viewKind, bool animate)
{
	if (viewObject == NULL)
		return -1;
	if (m_state != VIDEO_FURL_IDLE) {
		VideoFurlPendingCmd cmd;
		cmd.isPush = true;
		cmd.viewObject = viewObject;
		cmd.title = title;
		cmd.viewKind = viewKind;
		m_pendingCommands.push_back(cmd);
		return SCE_OK;
	}

	VideoFurlLayer layer;
	layer.widgetId = MakeUniqueViewName(viewObject, ++m_viewSerial);
	layer.headerTitle = title;
	layer.viewObject = viewObject;
	layer.viewKind = viewKind;
	layer.depthIndex = (SceUInt32)m_layers.size();
	layer.offsetX = (animate && !m_layers.empty()) ? m_screenWidth : 0.0f;
	layer.targetOffsetX = 0.0f;
	layer.alpha = (animate && !m_layers.empty()) ? 0.0f : 1.0f;
	layer.scale = 1.0f;
	if (m_rootPlane != NULL)
		layer.containerWidget = m_rootPlane->FindChild(IDParam("plane"), 0);

	m_layers.push_back(layer);
	if (animate && m_layers.size() > 1) {
		m_state = VIDEO_FURL_PUSHING;
		m_animElapsed = 0.0f;
		SetOverlayVisible(true, 0.35f);
	} else {
		m_state = VIDEO_FURL_IDLE;
		SetOverlayVisible(m_layers.size() > 1, m_layers.size() > 1 ? 0.35f : 0.0f);
	}
	ApplyLayerLayout();
	return SCE_OK;
}

SceInt32 VideoFurlStackController::PopLayer(bool animate)
{
	if (m_layers.size() <= 1)
		return -1;
	if (m_state != VIDEO_FURL_IDLE) {
		VideoFurlPendingCmd cmd;
		cmd.isPush = false;
		cmd.viewObject = NULL;
		cmd.viewKind = 0;
		m_pendingCommands.push_back(cmd);
		return SCE_OK;
	}
	if (animate) {
		m_state = VIDEO_FURL_POPPING;
		m_animElapsed = 0.0f;
		m_layers.back().targetOffsetX = m_screenWidth;
		ApplyLayerLayout();
		return SCE_OK;
	}
	VideoFurlLayer &top = m_layers.back();
	if (top.viewObject != NULL) {
		top.viewObject->TeardownView();
		delete top.viewObject;
		top.viewObject = NULL;
	}
	m_layers.pop_back();
	SetOverlayVisible(m_layers.size() > 1, m_layers.size() > 1 ? 0.35f : 0.0f);
	ApplyLayerLayout();
	return SCE_OK;
}

SceInt32 VideoFurlStackController::PopToRoot(bool animate)
{
	if (m_layers.size() <= 1)
		return SCE_OK;
	while (m_layers.size() > 2) {
		VideoFurlLayer &layer = m_layers[m_layers.size() - 2];
		if (layer.viewObject != NULL) {
			layer.viewObject->TeardownView();
			delete layer.viewObject;
			layer.viewObject = NULL;
		}
		m_layers.erase(m_layers.begin() + (ptrdiff_t)(m_layers.size() - 2));
	}
	return PopLayer(animate);
}

void VideoFurlStackController::UpdateAnimation(float deltaSeconds)
{
	if (m_state == VIDEO_FURL_IDLE || m_state == VIDEO_FURL_DRAGGING)
		return;
	if (deltaSeconds <= 0.0f)
		deltaSeconds = 0.016f;
	m_animElapsed += deltaSeconds;
	float progress = EaseOutCubicF(m_animElapsed / m_animDuration);

	if (m_layers.size() >= 2) {
		VideoFurlLayer &top = m_layers[m_layers.size() - 1];
		VideoFurlLayer &under = m_layers[m_layers.size() - 2];
		if (m_state == VIDEO_FURL_PUSHING) {
			top.offsetX = m_screenWidth * (1.0f - progress);
			top.alpha = 0.25f + 0.75f * progress;
			under.offsetX = -96.0f * progress;
			under.scale = 1.0f - 0.04f * progress;
			under.alpha = 1.0f - 0.35f * progress;
		} else if (m_state == VIDEO_FURL_POPPING ||
			   m_state == VIDEO_FURL_SNAPPING_POP) {
			float startX = (m_state == VIDEO_FURL_SNAPPING_POP)
				? m_dragCurrentX : 0.0f;
			top.offsetX = startX + (m_screenWidth - startX) * progress;
			top.alpha = 1.0f - 0.85f * progress;
			under.offsetX = -96.0f * (1.0f - progress);
			under.scale = 0.96f + 0.04f * progress;
			under.alpha = 0.65f + 0.35f * progress;
		} else if (m_state == VIDEO_FURL_SNAPPING_BACK) {
			top.offsetX = m_dragCurrentX * (1.0f - progress);
			top.alpha = 1.0f;
			under.offsetX = -96.0f;
			under.scale = 0.96f;
			under.alpha = 0.65f;
		}
	}
	ApplyLayerLayout();
	if (m_animElapsed >= m_animDuration)
		CompleteTransition();
}

void VideoFurlStackController::BeginEdgeDrag(float pointerX, float pointerY)
{
	(void)pointerY;
	if (m_layers.size() <= 1 || m_state != VIDEO_FURL_IDLE)
		return;
	m_state = VIDEO_FURL_DRAGGING;
	m_dragStartX = pointerX;
	m_dragCurrentX = 0.0f;
	m_dragVelocityX = 0.0f;
}

void VideoFurlStackController::UpdateEdgeDrag(float pointerX, float pointerY,
					      float velocityX)
{
	(void)pointerY;
	if (m_state != VIDEO_FURL_DRAGGING || m_layers.size() < 2)
		return;
	float deltaX = pointerX - m_dragStartX;
	if (deltaX < 0.0f)
		deltaX = 0.0f;
	if (deltaX > m_screenWidth)
		deltaX = m_screenWidth;
	m_dragCurrentX = deltaX;
	m_dragVelocityX = velocityX;
	float ratio = deltaX / m_screenWidth;

	VideoFurlLayer &top = m_layers[m_layers.size() - 1];
	VideoFurlLayer &under = m_layers[m_layers.size() - 2];
	top.offsetX = deltaX;
	top.alpha = 1.0f - 0.30f * ratio;
	under.offsetX = -96.0f * (1.0f - ratio);
	under.scale = 0.96f + 0.04f * ratio;
	under.alpha = 0.65f + 0.35f * ratio;
	SetOverlayVisible(true, 0.35f * (1.0f - ratio));
	ApplyLayerLayout();
}

void VideoFurlStackController::EndEdgeDrag(float pointerX, float velocityX)
{
	if (m_state != VIDEO_FURL_DRAGGING)
		return;
	float deltaX = pointerX - m_dragStartX;
	if (deltaX < 0.0f)
		deltaX = 0.0f;
	m_dragCurrentX = deltaX;
	m_dragVelocityX = velocityX;
	m_animElapsed = 0.0f;
	if (deltaX >= m_screenWidth * 0.33f || velocityX >= 480.0f)
		m_state = VIDEO_FURL_SNAPPING_POP;
	else
		m_state = VIDEO_FURL_SNAPPING_BACK;
}

void VideoFurlStackController::SaveTopFocus(SceInt32 focusedIndex, float scrollY)
{
	VideoFurlLayer *top = GetTopLayer();
	if (top != NULL) {
		top->focusedIndex = focusedIndex;
		top->scrollPositionY = scrollY;
	}
}

SceInt32 VideoFurlStackController::RestoreTopFocus(float &outScrollY) const
{
	const VideoFurlLayer *top = GetTopLayer();
	if (top == NULL) {
		outScrollY = 0.0f;
		return 0;
	}
	outScrollY = top->scrollPositionY;
	return top->focusedIndex;
}

void VideoFurlStackController::SetOverlayVisible(bool visible, float dimAlpha)
{
	if (m_overlayButton != NULL)
		m_overlayButton->SetMetaAlpha(visible ? ClampUnitF(dimAlpha) : 0.0f);
}

void VideoFurlStackController::HandleOverlayCancelTap()
{
	if (m_layers.size() > 1 && m_state == VIDEO_FURL_IDLE)
		PopLayer(true);
}

VideoFurlLayer *VideoFurlStackController::GetTopLayer()
{
	if (m_layers.empty())
		return NULL;
	return &m_layers.back();
}

const VideoFurlLayer *VideoFurlStackController::GetTopLayer() const
{
	if (m_layers.empty())
		return NULL;
	return &m_layers[m_layers.size() - 1];
}

void VideoFurlStackController::ClearAllLayers()
{
	for (size_t i = 0; i < m_layers.size(); ++i) {
		if (m_layers[i].viewObject != NULL) {
			m_layers[i].viewObject->TeardownView();
			delete m_layers[i].viewObject;
			m_layers[i].viewObject = NULL;
		}
	}
	m_layers.clear();
	for (size_t i = 0; i < m_pendingCommands.size(); ++i) {
		if (m_pendingCommands[i].viewObject != NULL)
			delete m_pendingCommands[i].viewObject;
	}
	m_pendingCommands.clear();
	m_state = VIDEO_FURL_IDLE;
}

void VideoFurlStackController::ApplyLayerLayout()
{
	for (size_t i = 0; i < m_layers.size(); ++i) {
		ui::Widget *w = m_layers[i].containerWidget;
		if (w == NULL)
			continue;
		w->SetPos(math::v4(m_layers[i].offsetX, 0.0f, 0.0f, 0.0f));
		w->SetMetaAlpha(ClampUnitF(m_layers[i].alpha));
		w->SetSize(math::v4(m_screenWidth * m_layers[i].scale,
				    m_screenHeight * m_layers[i].scale, 0.0f, 0.0f));
	}
}

void VideoFurlStackController::CompleteTransition()
{
	bool wasPop = (m_state == VIDEO_FURL_POPPING ||
		       m_state == VIDEO_FURL_SNAPPING_POP);
	m_state = VIDEO_FURL_IDLE;
	m_animElapsed = 0.0f;
	if (wasPop && m_layers.size() > 1) {
		VideoFurlLayer &top = m_layers.back();
		if (top.viewObject != NULL) {
			top.viewObject->TeardownView();
			delete top.viewObject;
			top.viewObject = NULL;
		}
		m_layers.pop_back();
	}
	if (!m_layers.empty()) {
		VideoFurlLayer &active = m_layers.back();
		active.offsetX = 0.0f;
		active.alpha = 1.0f;
		active.scale = 1.0f;
	}
	SetOverlayVisible(m_layers.size() > 1, m_layers.size() > 1 ? 0.35f : 0.0f);
	ApplyLayerLayout();
	DrainPendingCommands();
}

void VideoFurlStackController::DrainPendingCommands()
{
	if (m_pendingCommands.empty() || m_state != VIDEO_FURL_IDLE)
		return;
	VideoFurlPendingCmd cmd = m_pendingCommands[0];
	m_pendingCommands.erase(m_pendingCommands.begin());
	if (cmd.isPush)
		PushLayer(cmd.viewObject, cmd.title, cmd.viewKind, true);
	else
		PopLayer(true);
}

VideoImageLoadJob::VideoImageLoadJob(const string &path, SceInt32 offset, SceInt32 size,
				     SceInt64 mrid, VideoThumbLoadedCallback callback,
				     void *userData)
	: common::SlotJobItem("BasicImageJob", NULL)
	, m_path(path)
	, m_offset(offset)
	, m_size(size)
	, m_mrid(mrid)
	, m_canceled(false)
	, m_status(0)
	, m_surface()
	, m_callback(callback)
	, m_userData(userData)
{
}

VideoImageLoadJob::~VideoImageLoadJob()
{
}

SceInt32 VideoImageLoadJob::Run()
{
	if (m_canceled || m_path.empty()) {
		m_status = 1;
		return SCE_OK;
	}
	SceInt32 err = 0;
	common::SharedPtr<File> fp = LocalFile::Open(m_path.c_str(), 1, 0, &err);
	if (fp.get() == NULL || err < 0) {
		m_status = 2;
		return SCE_OK;
	}
	if (m_size > 0 && m_size <= 2 * 1024 * 1024) {
		if (m_offset > 0)
			fp->Seek((int64_t)m_offset, 0);
		vector<SceUInt8> buf;
		buf.resize((size_t)m_size);
		SceInt32 rd = fp->Read(&buf[0], (size_t)m_size);
		if (rd > 0) {
			graph::Surface::LoadOption opt;
			m_surface = graph::Surface::Load(NULL, &buf[0], (SceInt64)rd, &opt);
			if (m_surface.get() == NULL)
				m_status = 2;
		} else {
			m_status = 2;
		}
	} else {
		graph::Surface::LoadOption opt;
		m_surface = graph::Surface::Load(NULL, fp, &opt);
		if (m_surface.get() == NULL)
			m_status = 2;
	}
	return SCE_OK;
}

void VideoImageLoadJob::Finish(SceInt32 result)
{
	(void)result;
	if (!m_canceled && m_callback != NULL)
		m_callback(m_mrid, m_surface, m_status, m_userData);
}

VideoThumbSurfaceCache::VideoThumbSurfaceCache(Plugin *plugin,
					       common::JobSlots *jobSlots,
					       SceUInt32 maxEntries)
	: m_plugin(plugin)
	, m_jobSlots(jobSlots)
	, m_mutex("SceVideoThumbCacheMutex", 0)
	, m_entries()
	, m_pendingJobs()
	, m_maxEntries(maxEntries > 8 ? maxEntries : 48)
	, m_accessCounter(0)
{
}

VideoThumbSurfaceCache::~VideoThumbSurfaceCache()
{
	CancelPendingJobs();
	EvictAll();
}

bool VideoThumbSurfaceCache::Lookup(SceInt64 mrid, SceInt32 iconOffset,
				    intrusive_ptr<graph::Surface> &outSurface,
				    SceInt32 &outStatus)
{
	m_mutex.Lock();
	for (size_t i = 0; i < m_entries.size(); ++i) {
		if (m_entries[i].mrid == mrid && m_entries[i].iconOffset == iconOffset) {
			m_entries[i].lastAccessTick = ++m_accessCounter;
			outSurface = m_entries[i].surface;
			outStatus = m_entries[i].status;
			m_mutex.Unlock();
			return true;
		}
	}
	m_mutex.Unlock();
	return false;
}

void VideoThumbSurfaceCache::Store(SceInt64 mrid, SceInt32 iconOffset,
				   const intrusive_ptr<graph::Surface> &surface,
				   SceInt32 status)
{
	m_mutex.Lock();
	for (size_t i = 0; i < m_entries.size(); ++i) {
		if (m_entries[i].mrid == mrid && m_entries[i].iconOffset == iconOffset) {
			m_entries[i].surface = surface;
			m_entries[i].status = status;
			m_entries[i].lastAccessTick = ++m_accessCounter;
			m_mutex.Unlock();
			return;
		}
	}
	while (m_entries.size() >= m_maxEntries)
		EvictOldestLocked();
	VideoThumbCacheEntry entry;
	entry.mrid = mrid;
	entry.iconOffset = iconOffset;
	entry.status = status;
	entry.lastAccessTick = ++m_accessCounter;
	entry.surface = surface;
	m_entries.push_back(entry);
	m_mutex.Unlock();
}

void VideoThumbSurfaceCache::EvictOldestLocked()
{
	if (m_entries.empty())
		return;
	size_t oldestIdx = 0;
	SceUInt32 oldestTick = m_entries[0].lastAccessTick;
	for (size_t i = 1; i < m_entries.size(); ++i) {
		if (m_entries[i].lastAccessTick < oldestTick) {
			oldestTick = m_entries[i].lastAccessTick;
			oldestIdx = i;
		}
	}
	m_entries.erase(m_entries.begin() + (ptrdiff_t)oldestIdx);
}

SceInt32 VideoThumbSurfaceCache::RequestImage(SceInt64 mrid, const string &iconPath,
					      SceInt32 iconOffset, SceInt32 iconSize,
					      VideoThumbLoadedCallback callback,
					      void *userData)
{
	intrusive_ptr<graph::Surface> cached;
	SceInt32 status = 0;
	if (Lookup(mrid, iconOffset, cached, status)) {
		if (callback != NULL)
			callback(mrid, cached, status, userData);
		return SCE_OK;
	}
	if (m_jobSlots == NULL)
		return -1;
	string resolved = VideoQueryBuilder::ResolveVideoMountPath(iconPath, "video0:");
	VideoImageLoadJob *job = new VideoImageLoadJob(resolved, iconOffset, iconSize,
						       mrid, callback, userData);
	if (job == NULL)
		return -1;
	m_mutex.Lock();
	m_pendingJobs.push_back(job);
	m_mutex.Unlock();
	common::SharedPtr<job::JobItem> ref(job);
	return m_jobSlots->Enqueue(0, job::JobQueue::default_queue, ref);
}

void VideoThumbSurfaceCache::CancelPendingJobs()
{
	m_mutex.Lock();
	for (size_t i = 0; i < m_pendingJobs.size(); ++i) {
		if (m_pendingJobs[i] != NULL)
			m_pendingJobs[i]->CancelJob();
	}
	m_pendingJobs.clear();
	m_mutex.Unlock();
}

void VideoThumbSurfaceCache::EvictAll()
{
	m_mutex.Lock();
	m_entries.clear();
	m_mutex.Unlock();
}

void VideoThumbSurfaceCache::EvictToLimit(SceUInt32 limit)
{
	m_mutex.Lock();
	while (m_entries.size() > limit)
		EvictOldestLocked();
	m_mutex.Unlock();
}

SceUInt32 VideoThumbSurfaceCache::GetCachedCount()
{
	m_mutex.Lock();
	SceUInt32 n = (SceUInt32)m_entries.size();
	m_mutex.Unlock();
	return n;
}

intrusive_ptr<graph::Surface> VideoThumbSurfaceCache::GetStatusFallback(
	SceInt32 status, bool locked)
{
	if (m_plugin == NULL)
		return intrusive_ptr<graph::Surface>();
	const char *texKey = "filelist_texture_video_item_default";
	if (locked)
		texKey = "videoplayer_texture_video_item_lock";
	else if (status == 2)
		texKey = "videoplayer_texture_video_item_broken";
	else if (status == 1)
		texKey = "videoplayer_texture_video_item_unknown";
	return m_plugin->GetTexture(IDParam(texKey));
}

VideoSelectionSession::VideoSelectionSession()
	: m_multiSelect(false)
	, m_maxSelectionCount(1)
	, m_selectedMrids()
	, m_selectedRecords()
{
}

VideoSelectionSession::~VideoSelectionSession()
{
	ClearSelection();
}

void VideoSelectionSession::Configure(bool multiSelect, SceUInt32 maxSelectionCount)
{
	m_multiSelect = multiSelect;
	m_maxSelectionCount = maxSelectionCount > 0 ? maxSelectionCount : 1;
	ClearSelection();
}

bool VideoSelectionSession::ToggleSelection(SceInt64 mrid, const VideoRecordInfo &info)
{
	if (IsSelected(mrid)) {
		RemoveSelection(mrid);
		return false;
	}
	return AddSelection(mrid, info);
}

bool VideoSelectionSession::AddSelection(SceInt64 mrid, const VideoRecordInfo &info)
{
	if (mrid <= 0 || IsSelected(mrid))
		return false;
	if (!m_multiSelect)
		ClearSelection();
	if (m_selectedMrids.size() >= m_maxSelectionCount)
		return false;
	m_selectedMrids.push_back(mrid);
	m_selectedRecords.push_back(info);
	return true;
}

bool VideoSelectionSession::RemoveSelection(SceInt64 mrid)
{
	for (size_t i = 0; i < m_selectedMrids.size(); ++i) {
		if (m_selectedMrids[i] == mrid) {
			m_selectedMrids.erase(m_selectedMrids.begin() + (ptrdiff_t)i);
			if (i < m_selectedRecords.size())
				m_selectedRecords.erase(m_selectedRecords.begin() + (ptrdiff_t)i);
			return true;
		}
	}
	return false;
}

bool VideoSelectionSession::IsSelected(SceInt64 mrid) const
{
	for (size_t i = 0; i < m_selectedMrids.size(); ++i) {
		if (m_selectedMrids[i] == mrid)
			return true;
	}
	return false;
}

void VideoSelectionSession::ClearSelection()
{
	m_selectedMrids.clear();
	m_selectedRecords.clear();
}

SceInt64 VideoSelectionSession::GetSelectedMrid(SceUInt32 index) const
{
	if (index >= m_selectedMrids.size())
		return 0;
	return m_selectedMrids[index];
}

void VideoSelectionSession::SyncCellVisuals(ui::Widget *cellWidget, SceInt64 mrid) const
{
	if (cellWidget == NULL)
		return;
	bool sel = IsSelected(mrid);
	ui::Widget *chk = cellWidget->FindChild(
		IDParam("filelist_widget_common_check_box"), 0);
	if (chk != NULL)
		chk->SetMetaAlpha(m_multiSelect ? 1.0f : 0.0f);
	ui::Widget *chkBody = cellWidget->FindChild(
		IDParam("filelist_widget_common_check_box_body"), 0);
	if (chkBody != NULL)
		chkBody->SetMetaAlpha((m_multiSelect && sel) ? 1.0f : 0.0f);
	ui::Widget *shdBody = cellWidget->FindChild(
		IDParam("filelist_widget_common_shadow_body"), 0);
	if (shdBody != NULL)
		shdBody->SetMetaAlpha(sel ? 0.5f : 0.0f);
}

SceInt32 VideoSelectionSession::BuildItemDataList(
	VideoDBManager *dbManager, const char *mountPoint,
	vector<SceVideoImportDialogItemData> &outItems) const
{
	outItems.clear();
	if (dbManager == NULL)
		return -1;
	for (size_t i = 0; i < m_selectedMrids.size(); ++i) {
		VideoRecordInfo rec;
		if (dbManager->QueryVideoDetail(m_selectedMrids[i], rec) == SCE_OK) {
			SceVideoImportDialogItemData item;
			VideoImportDialogSession::FillItemDataFromRecord(rec, mountPoint, item);
			outItems.push_back(item);
		}
	}
	return outItems.empty() ? -1 : SCE_OK;
}

VideoImportDialogSession::VideoImportDialogSession(Plugin *plugin)
	: m_plugin(plugin)
	, m_state(VIDEO_SESSION_UNINITIALIZED)
	, m_activeMountPoint()
	, m_dbPath(kDefaultVideoDbPath)
	, m_drawPriority(0)
	, m_bgColor()
	, m_systemLanguage(1)
	, m_systemParentalLevel(0)
	, m_activeDialogId(-1)
	, m_lastError(SCE_OK)
	, m_recoveryAttempts(0)
	, m_frameCounter(0)
	, m_elapsedSeconds(0.0f)
	, m_storageMounted(false)
{
	m_bgColor.r = 38;
	m_bgColor.g = 40;
	m_bgColor.b = 40;
	m_bgColor.a = 255;
}

VideoImportDialogSession::~VideoImportDialogSession()
{
	CloseActivePrompt();
	UnmountVideoStorage();
}

void VideoImportDialogSession::QuerySystemRegistrySettings()
{
	VideoSystemLocalePrefs prefs;
	VideoSystemParamReader::ReadAllSystemPrefs(prefs);
	m_systemLanguage = prefs.systemLanguage;
	m_systemParentalLevel = prefs.parentalLevel;
	(void)VideoSystemParamReader::IsCircleEnterButton();
}

SceInt32 VideoImportDialogSession::ValidateImportParam(
	const SceVideoImportDialogParam *param)
{
	if (param == NULL)
		return -1;
	if (param->itemCount == 0 || param->itemCount > 64)
		return -1;
	return SCE_OK;
}

void VideoImportDialogSession::FillItemDataFromRecord(
	const VideoRecordInfo &record, const char *mountPoint,
	SceVideoImportDialogItemData &outItemData)
{
	sce_paf_memset(&outItemData, 0, sizeof(outItemData));
	string mapped = VideoQueryBuilder::ResolveVideoMountPath(
		record.contentPath, mountPoint);
	sce_paf_strncpy((char *)outItemData.fileName, mapped.c_str(),
			SCE_VIDEOIMPORT_DIALOG_MAX_FS_PATH - 1);
	sce_paf_strncpy((char *)outItemData.videoTitle, record.title.c_str(),
			SCE_VIDEOIMPORT_DIALOG_MAX_VIDEO_TITLE_SIZE - 1);
	outItemData.width = record.width;
	outItemData.height = record.height;
	outItemData.fileSize = (SceUInt32)record.fileSize;
	outItemData.duration = record.duration;
	outItemData.updated = record.lastUpdatedTime;
	sce_paf_strncpy((char *)outItemData.titleId, record.appliTitleId.c_str(),
			SCE_VIDEOIMPORT_DIALOG_TITLE_ID_DATA_SIZE - 1);
}

SceInt32 VideoImportDialogSession::ConfigureFromParam(
	const SceVideoImportDialogParam *param, SceInt32 drawPriority,
	const SceCommonDialogColor *bgColor)
{
	QuerySystemRegistrySettings();
	m_drawPriority = drawPriority;
	if (bgColor != NULL)
		m_bgColor = *bgColor;
	m_dbPath = kDefaultVideoDbPath;
	if (param != NULL) {
		SceInt32 vErr = ValidateImportParam(param);
		if (vErr < 0) {
			m_lastError = vErr;
			m_state = VIDEO_SESSION_SHOWING_ERROR;
			return vErr;
		}
	}
	m_state = VIDEO_SESSION_MOUNTING;
	return SCE_OK;
}

SceInt32 VideoImportDialogSession::MountVideoStorage()
{
	if (m_storageMounted)
		return SCE_OK;
	m_state = VIDEO_SESSION_MOUNTING;
	char mountBuf[32];
	sce_paf_memset(mountBuf, 0, sizeof(mountBuf));
	SceInt32 err = sceAppMgrMmsMount(0x101, mountBuf);
	if (err == SCE_OK && mountBuf[0] != '\0') {
		m_activeMountPoint = mountBuf;
		m_storageMounted = true;
		m_state = VIDEO_SESSION_OPENING_DB;
		return SCE_OK;
	}
	m_activeMountPoint = kFallbackVideoRoot;
	m_storageMounted = false;
	m_state = VIDEO_SESSION_OPENING_DB;
	return err;
}

void VideoImportDialogSession::UnmountVideoStorage()
{
	if (!m_storageMounted)
		return;
	if (!m_activeMountPoint.empty())
		sceAppMgrUmount(m_activeMountPoint.c_str());
	m_storageMounted = false;
	m_activeMountPoint.clear();
}

bool VideoImportDialogSession::ProbeDatabaseReadable(const char *path) const
{
	if (path == NULL || path[0] == '\0')
		return false;
	VideoDbHeaderInfo hdrInfo;
	if (VideoDatabaseIntegrityProbe::VerifyMountAndDatabase(
		    m_activeMountPoint.c_str(), path, hdrInfo)) {
		return true;
	}
	SceInt32 err = 0;
	common::SharedPtr<File> fp = LocalFile::Open(path, 1, 0, &err);
	return (fp.get() != NULL && err >= 0);
}

SceInt32 VideoImportDialogSession::OpenAndVerifyDatabase(VideoDBManager *dbManager)
{
	if (dbManager == NULL) {
		m_lastError = -1;
		m_state = VIDEO_SESSION_SHOWING_ERROR;
		return -1;
	}
	m_state = VIDEO_SESSION_OPENING_DB;
	if (!ProbeDatabaseReadable(m_dbPath.c_str()))
		return HandleDatabaseError(dbManager, -2);
	string mountDb = m_activeMountPoint;
	if (!mountDb.empty())
		mountDb += "/AVContent.db";
	else
		mountDb = m_dbPath;
	SceInt32 err = dbManager->Open(mountDb, m_dbPath, 30000);
	if (err < 0)
		return HandleDatabaseError(dbManager, err);
	m_state = VIDEO_SESSION_BROWSING;
	return SCE_OK;
}

SceInt32 VideoImportDialogSession::HandleDatabaseError(VideoDBManager *dbManager,
						       SceInt32 dbError)
{
	m_lastError = dbError;
	if (dbManager != NULL && m_recoveryAttempts < 2) {
		++m_recoveryAttempts;
		m_state = VIDEO_SESSION_RECOVERING_DB;
		dbManager->RequestRecovery(0);
		SceInt32 retry = dbManager->Open(m_dbPath, m_dbPath, 30000);
		if (retry == SCE_OK) {
			m_lastError = SCE_OK;
			m_state = VIDEO_SESSION_BROWSING;
			return SCE_OK;
		}
		m_lastError = retry;
	}
	m_state = VIDEO_SESSION_SHOWING_ERROR;
	return m_lastError;
}

SceInt32 VideoImportDialogSession::CommitSelection(
	VideoDBManager *dbManager, SceInt64 mrid,
	SceVideoImportDialogResult &outResult,
	SceVideoImportDialogItemData &outItemData)
{
	m_state = VIDEO_SESSION_RESOLVING_RESULT;
	sce_paf_memset(&outResult, 0, sizeof(outResult));
	outResult.result = SCE_COMMON_DIALOG_RESULT_USER_CANCELED;
	if (dbManager == NULL || mrid <= 0) {
		m_state = VIDEO_SESSION_SHOWING_ERROR;
		return -1;
	}
	VideoRecordInfo rec;
	SceInt32 err = dbManager->QueryVideoDetail(mrid, rec);
	if (err < 0) {
		m_lastError = err;
		m_state = VIDEO_SESSION_SHOWING_ERROR;
		return err;
	}
	VideoExtendedRecord extRec;
	if (VideoContentDetailLoader::LoadFullRecord(dbManager, mrid, extRec) == SCE_OK) {
		VideoSystemLocalePrefs prefs;
		VideoLocaleDateFormatter::LoadDefaultsForLanguage(m_systemLanguage, prefs);
		wstring ym = VideoLocaleDateFormatter::FormatYearMonth(
			extRec.releasedDate, prefs);
		wstring fullDt = VideoLocaleDateFormatter::FormatFullDateTime(
			extRec.lastUpdatedTime, prefs);
		wstring profLine = VideoCodecProfileClassifier::FormatProfileSummaryLine(extRec);
		wstring banner = VideoSystemParamReader::FormatSelectionBanner(
			m_plugin, extRec, prefs);
		(void)ym;
		(void)fullDt;
		(void)profLine;
		(void)banner;
		VideoImportConstraints constraints;
		VideoValidationIssue issue = VideoImportValidator::ValidateExtendedRecord(
			extRec, constraints, m_systemParentalLevel, 0);
		if (issue != VIDEO_VALID_OK) {
			wstring msg = VideoImportValidator::DescribeValidationIssue(
				m_plugin, issue);
			(void)msg;
			SceInt32 mappedErr = VideoImportValidator::MapIssueToErrorCode(issue);
			m_lastError = mappedErr;
		}
	}
	const char *mount = m_activeMountPoint.empty()
		? kDefaultVideoMount : m_activeMountPoint.c_str();
	FillItemDataFromRecord(rec, mount, outItemData);
	outResult.result = SCE_COMMON_DIALOG_RESULT_OK;
	outResult.importedItemNum = 1;
	m_lastError = SCE_OK;
	m_state = VIDEO_SESSION_COMPLETED;
	return SCE_OK;
}

void VideoImportDialogSession::CancelSession()
{
	m_state = VIDEO_SESSION_CANCELED;
}

void VideoImportDialogSession::OnFrameUpdate(float deltaSeconds)
{
	++m_frameCounter;
	m_elapsedSeconds += (deltaSeconds > 0.0f) ? deltaSeconds : 0.016f;
}

bool VideoImportDialogSession::IsFinished() const
{
	return (m_state == VIDEO_SESSION_COMPLETED ||
		m_state == VIDEO_SESSION_CANCELED);
}

class VideoGuiDialogHandler : public CommonGuiDialogHandler {
public:
	VideoGuiDialogHandler(void (*cb)(SceInt32, void *), void *userData)
		: m_callback(cb)
		, m_userData(userData)
	{
	}

	virtual ~VideoGuiDialogHandler() {}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		if (m_callback != NULL)
			m_callback(button, m_userData);
	}

private:
	void (*m_callback)(SceInt32, void *);
	void *m_userData;
};

SceInt32 VideoImportDialogSession::ShowErrorPrompt(SceInt32 errorCode,
						   void (*onClosed)(SceInt32, void *),
						   void *userData)
{
	CloseActivePrompt();
	wstring errMsg = VideoDialogErrorCatalog::ResolveErrorMessage(m_plugin, errorCode);
	(void)errMsg;
	if (VideoDialogErrorCatalog::RequiresDatabaseRecovery(errorCode))
		return ShowDBRecoveryPrompt(onClosed, userData);
	(void)VideoDialogErrorCatalog::IsFatalDialogError(errorCode);
	CommonGuiMessageDialogParam dlgParam;
	dlgParam.type = errorCode;
	dlgParam.resourcePlugin = m_plugin;
	dlgParam.handler = new VideoGuiDialogHandler(onClosed, userData);
	m_activeDialogId = SceCommonGuiDialog_20B141F1(&dlgParam);
	return m_activeDialogId;
}

SceInt32 VideoImportDialogSession::ShowDBRecoveryPrompt(
	void (*onClosed)(SceInt32, void *), void *userData)
{
	CloseActivePrompt();
	CommonGuiLayoutDialogParam dlgParam;
	dlgParam.text = wstring(L"The database is corrupted. Rebuild it?");
	dlgParam.layout = SceCommonGuiDialog_6CD802FC;
	dlgParam.handler = new VideoGuiDialogHandler(onClosed, userData);
	m_activeDialogId = SceCommonGuiDialog_CCFCD9A6(&dlgParam);
	return m_activeDialogId;
}

void VideoImportDialogSession::CloseActivePrompt()
{
	if (m_activeDialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(m_activeDialogId);
		m_activeDialogId = -1;
	}
}
