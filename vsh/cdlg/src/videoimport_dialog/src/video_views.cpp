/*
 * SceVideoImportDialogPlugin: VideoBrowseController, VideoContentInfoVisualizer,
 * VideoIconListVisualizer, VideoDetailItemVisualizer, PopupListView sort menu,
 * FurlStack navigation, and SceVideoListIndxCache integration.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include <versatileparam/idparam.h>
#include <math/ngp/v4.h>
#include <widget/core/event.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_corner_button.h>
#include <widget/w_file_list.h>
#include <widget/w_list_view.h>
#include <widget/w_text.h>
#include "video_list_view.h"
#include "video_views.h"
#include "video_content_view.h"
#include "video_album_views.h"
#include "video_furl_session.h"
#include "video_list_visualizer.h"
#include "video_index_bar.h"
#include "video_thumbnail_pipeline.h"
#include "video_sort_controller.h"

using namespace paf;

struct VideoClickPayload {
	SceInt64 itemId;
	SceUInt32 index;
	VideoItemActionCallback callback;
	void *userData;
};

static wstring LoadResOrAscii(Plugin *plugin, const char *resId, const char *fallback)
{
	if (plugin != NULL && resId != NULL) {
		const wchar_t *str = plugin->GetString(IDParam(resId));
		if (str != NULL && str[0] != 0)
			return wstring(str, sce_paf_wcslen(str));
	}
	wstring out;
	if (fallback != NULL)
		common::Utf8ToUtf16(string(fallback), &out, 8);
	return out;
}

wstring VideoMetadataFormatter::FormatDurationShort(SceUInt64 durationSec)
{
	SceUInt32 totalSec = (SceUInt32)durationSec;
	SceUInt32 hours = totalSec / 3600u;
	SceUInt32 minutes = (totalSec % 3600u) / 60u;
	SceUInt32 seconds = totalSec % 60u;
	char buf[48];
	if (hours > 0) {
		sce_paf_snprintf(buf, sizeof(buf), "%lld:%02lld'%02lld\"",
				 (long long)hours, (long long)minutes,
				 (long long)seconds);
	} else {
		sce_paf_snprintf(buf, sizeof(buf), "%0lld'%02lld\"",
				 (long long)minutes, (long long)seconds);
	}
	wstring out;
	common::Utf8ToUtf16(string(buf), &out, 8);
	return out;
}

wstring VideoMetadataFormatter::FormatFileSize(SceUInt64 sizeBytes)
{
	char buf[48];
	const SceUInt64 kOneKb = 1024ULL;
	const SceUInt64 kOneMb = 1024ULL * 1024ULL;
	const SceUInt64 kOneGb = 1024ULL * 1024ULL * 1024ULL;
	if (sizeBytes >= kOneGb) {
		sce_paf_snprintf(buf, sizeof(buf), "%llu GB",
				 (unsigned long long)((sizeBytes + kOneGb / 2) / kOneGb));
	} else if (sizeBytes >= kOneMb) {
		sce_paf_snprintf(buf, sizeof(buf), "%llu MB",
				 (unsigned long long)((sizeBytes + kOneMb / 2) / kOneMb));
	} else {
		SceUInt64 kb = (sizeBytes + kOneKb - 1) / kOneKb;
		if (kb == 0 && sizeBytes > 0)
			kb = 1;
		sce_paf_snprintf(buf, sizeof(buf), "%llu KB", (unsigned long long)kb);
	}
	wstring out;
	common::Utf8ToUtf16(string(buf), &out, 8);
	return out;
}

wstring VideoMetadataFormatter::FormatCountTitle(SceInt32 count, bool isAlbum)
{
	if (count < 0)
		count = 0;
	const char *suffix = isAlbum
		? (count == 1 ? " album" : " albums")
		: (count == 1 ? " title" : " titles");
	char buf[48];
	sce_paf_snprintf(buf, sizeof(buf), "%d%s", (int)count, suffix);
	wstring out;
	common::Utf8ToUtf16(string(buf), &out, 8);
	return out;
}

wstring VideoMetadataFormatter::FormatResolution(SceUInt32 width, SceUInt32 height)
{
	char buf[48];
	sce_paf_snprintf(buf, sizeof(buf), "%u x %u",
			 (unsigned int)width, (unsigned int)height);
	wstring out;
	common::Utf8ToUtf16(string(buf), &out, 8);
	return out;
}

wstring VideoMetadataFormatter::FormatParentalLevel(SceInt32 level)
{
	char buf[32];
	if (level <= 0)
		sce_paf_snprintf(buf, sizeof(buf), "Off");
	else
		sce_paf_snprintf(buf, sizeof(buf), "Level %d", (int)level);
	wstring out;
	common::Utf8ToUtf16(string(buf), &out, 8);
	return out;
}

wstring VideoMetadataFormatter::FormatExpireStatus(Plugin *plugin,
						   SceInt64 expireTime,
						   SceInt64 nowTime,
						   bool &outExpired)
{
	outExpired = false;
	if (expireTime <= 0)
		return LoadResOrAscii(plugin, "msg_no_time_limit", "No time limit");
	if (nowTime > 0 && expireTime <= nowTime) {
		outExpired = true;
		return LoadResOrAscii(plugin, "msg_expired", "Expired");
	}
	return LoadResOrAscii(plugin, "msg_expires", "Expires");
}

VideoContentInfoVisualizer::VideoContentInfoVisualizer(Plugin *plugin,
						       VideoDBManager *dbManager,
						       common::JobSlots *thumbSlots)
	: FileListVisualizer()
	, m_plugin(plugin)
	, m_dbManager(dbManager)
	, m_thumbSlots(thumbSlots)
{
}

VideoContentInfoVisualizer::~VideoContentInfoVisualizer()
{
}

bool VideoContentInfoVisualizer::IsInherit(const char *typeName) const
{
	if (typeName != NULL && sce_paf_strcmp(typeName, TypeName()) == 0)
		return true;
	return FileListVisualizer::IsInherit(typeName);
}

const char *VideoContentInfoVisualizer::GetTypeName(void) const
{
	return TypeName();
}

void VideoContentInfoVisualizer::AppendInfoRow(ui::Widget *parent,
					       const wstring &label,
					       const wstring &value)
{
	if (m_plugin == NULL || parent == NULL)
		return;
	Plugin::TemplateOpenParam tplParam;
	m_plugin->TemplateOpen(parent, IDParam("template_content_info_list_item"),
			       tplParam);
	ui::Widget *item = parent->FindChild(IDParam("list_item_content_info"), 0);
	if (item == NULL)
		return;
	ui::Widget *titleW = item->FindChild(IDParam("text_content_info_title"), 0);
	if (titleW != NULL)
		titleW->SetString(label);
	ui::Widget *valW = item->FindChild(IDParam("text_content_info"), 0);
	if (valW != NULL)
		valW->SetString(value);
}

ui::Widget *VideoContentInfoVisualizer::BuildInfoPanel(ui::Widget *parent,
						       const VideoRecordInfo &record)
{
	if (m_plugin == NULL || parent == NULL)
		return NULL;
	Plugin::TemplateOpenParam tplParam;
	m_plugin->TemplateOpen(parent,
			       IDParam("template_content_info_list_item_thumbnail"),
			       tplParam);
	ui::Widget *thumbImg = parent->FindChild(IDParam("image_thumbnail"), 0);
	if (thumbImg != NULL) {
		intrusive_ptr<graph::Surface> defTex = m_plugin->GetTexture(
			IDParam("filelist_texture_video_item_default"));
		if (defTex.get() != NULL)
			thumbImg->SetTexture(defTex);
	}

	wstring titleVal;
	common::Utf8ToUtf16(record.title, &titleVal, 8);
	AppendInfoRow(parent, LoadResOrAscii(m_plugin, "title", "Title"), titleVal);
	AppendInfoRow(parent, LoadResOrAscii(m_plugin, "duration", "Duration"),
		      VideoMetadataFormatter::FormatDurationShort(record.duration));
	AppendInfoRow(parent, LoadResOrAscii(m_plugin, "size", "Size"),
		      VideoMetadataFormatter::FormatFileSize(record.fileSize));
	if (record.width > 0 && record.height > 0) {
		AppendInfoRow(parent, LoadResOrAscii(m_plugin, "width", "Resolution"),
			      VideoMetadataFormatter::FormatResolution(record.width,
								       record.height));
	}
	if (record.parentalLevel > 0) {
		AppendInfoRow(parent,
			      LoadResOrAscii(m_plugin, "parental_level", "Parental Control"),
			      VideoMetadataFormatter::FormatParentalLevel(record.parentalLevel));
	}
	if (!record.description.empty()) {
		wstring descVal;
		common::Utf8ToUtf16(record.description, &descVal, 8);
		AppendInfoRow(parent,
			      LoadResOrAscii(m_plugin, "description", "Description"),
			      descVal);
	}
	if (!record.copyright.empty()) {
		wstring copyVal;
		common::Utf8ToUtf16(record.copyright, &copyVal, 8);
		AppendInfoRow(parent,
			      LoadResOrAscii(m_plugin, "copyright", "Copyright"),
			      copyVal);
	}
	return thumbImg;
}

VideoIconListVisualizer::VideoIconListVisualizer(Plugin *plugin,
						 VideoDBManager *dbManager,
						 common::JobSlots *thumbSlots)
	: FileListVisualizer()
	, m_dbManager(dbManager)
	, m_thumbSlots(thumbSlots)
	, m_actionCb(NULL)
	, m_actionUserData(NULL)
{
	m_plugin = plugin;
}

VideoIconListVisualizer::~VideoIconListVisualizer()
{
}

bool VideoIconListVisualizer::IsInherit(const char *typeName) const
{
	if (typeName != NULL && sce_paf_strcmp(typeName, TypeName()) == 0)
		return true;
	return FileListVisualizer::IsInherit(typeName);
}

const char *VideoIconListVisualizer::GetTypeName(void) const
{
	return TypeName();
}

void VideoIconListVisualizer::SetActionCallback(VideoItemActionCallback cb,
						void *userData)
{
	m_actionCb = cb;
	m_actionUserData = userData;
}

void VideoIconListVisualizer::OnAlbumButtonDecide(SceInt32 eventId,
						  ui::Handler *handler,
						  ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	VideoClickPayload *payload = (VideoClickPayload *)userData;
	if (payload != NULL && payload->callback != NULL)
		payload->callback(payload->itemId, payload->index, payload->userData);
}

ui::ListItem *VideoIconListVisualizer::CreateAlbumCell(ui::Widget *parent,
						       SceUInt32 index)
{
	(void)index;
	if (m_plugin == NULL || parent == NULL)
		return NULL;
	ui::ListItem *item = CreateItemWidget(parent,
		IDParam("filelist_template_video_list"),
		IDParam("filelist_widget_video_list"));
	if (item != NULL)
		SetRootWidget(item);
	return item;
}

void VideoIconListVisualizer::BindTopRow(ui::Widget *cell, const VideoTopRow &row,
					 SceUInt32 index)
{
	if (cell == NULL)
		return;
	SetRootWidget(cell);
	ui::Widget *btn = cell->FindChild(IDParam("filelist_widget_video_list_button"), 0);
	if (btn != NULL) {
		btn->SetString(row.title);
		if (m_plugin != NULL) {
			const char *texKey = (row.categoryKind == VIDEO_CATEGORY_ALBUM ||
					      row.categoryKind == VIDEO_CATEGORY_PLAYLIST)
				? "videoplayer_texture_folders_albums"
				: "filelist_texture_video_list_default";
			intrusive_ptr<graph::Surface> tex = m_plugin->GetTexture(IDParam(texKey));
			if (tex.get() != NULL)
				btn->SetTexture(tex);
		}
		if (m_actionCb != NULL) {
			VideoClickPayload *payload = new VideoClickPayload();
			if (payload != NULL) {
				payload->itemId = row.listId;
				payload->index = index;
				payload->callback = m_actionCb;
				payload->userData = m_actionUserData;
				btn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
					new ui::EventCBListener(OnAlbumButtonDecide, payload),
					false);
			}
		}
	}

	ui::Widget *numLbl = cell->FindChild(
		IDParam("filelist_widget_video_list_number_label"), 0);
	if (numLbl != NULL)
		numLbl->SetString(row.countLabel);
}

VideoDetailItemVisualizer::VideoDetailItemVisualizer(Plugin *plugin,
						     VideoDBManager *dbManager,
						     common::JobSlots *thumbSlots,
						     DBResultIterator32 *iterator)
	: DBVisualizer(plugin, iterator)
	, m_dbManager(dbManager)
	, m_thumbSlots(thumbSlots)
	, m_actionCb(NULL)
	, m_actionUserData(NULL)
	, m_infoCb(NULL)
	, m_infoUserData(NULL)
{
}

VideoDetailItemVisualizer::~VideoDetailItemVisualizer()
{
}

bool VideoDetailItemVisualizer::IsInherit(const char *typeName) const
{
	if (typeName != NULL && sce_paf_strcmp(typeName, TypeName()) == 0)
		return true;
	return DBVisualizer::IsInherit(typeName);
}

const char *VideoDetailItemVisualizer::GetTypeName(void) const
{
	return TypeName();
}

void VideoDetailItemVisualizer::SetActionCallback(VideoItemActionCallback cb,
						  void *userData)
{
	m_actionCb = cb;
	m_actionUserData = userData;
}

void VideoDetailItemVisualizer::SetInfoCallback(VideoItemActionCallback cb,
						void *userData)
{
	m_infoCb = cb;
	m_infoUserData = userData;
}

void VideoDetailItemVisualizer::OnVideoButtonDecide(SceInt32 eventId,
						    ui::Handler *handler,
						    ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	VideoClickPayload *payload = (VideoClickPayload *)userData;
	if (payload != NULL && payload->callback != NULL)
		payload->callback(payload->itemId, payload->index, payload->userData);
}

void VideoDetailItemVisualizer::OnInfoButtonDecide(SceInt32 eventId,
						   ui::Handler *handler,
						   ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	VideoClickPayload *payload = (VideoClickPayload *)userData;
	if (payload != NULL && payload->callback != NULL)
		payload->callback(payload->itemId, payload->index, payload->userData);
}

ui::ListItem *VideoDetailItemVisualizer::CreateVideoCell(ui::Widget *parent,
							 SceUInt32 index)
{
	(void)index;
	if (m_plugin == NULL || parent == NULL)
		return NULL;
	ui::ListItem *item = CreateItemWidget(parent,
		IDParam("filelist_template_video_item"),
		IDParam("filelist_widget_video_item"));
	if (item != NULL)
		SetRootWidget(item);
	return item;
}

void VideoDetailItemVisualizer::ApplyStatusTexture(ui::Widget *iconWidget,
						   SceInt32 status, bool locked)
{
	if (m_plugin == NULL || iconWidget == NULL)
		return;
	const char *texKey = "filelist_texture_video_item_default";
	if (locked)
		texKey = "videoplayer_texture_video_item_lock";
	else if (status == 2)
		texKey = "videoplayer_texture_video_item_broken";
	else if (status == 1)
		texKey = "videoplayer_texture_video_item_unknown";

	intrusive_ptr<graph::Surface> tex = m_plugin->GetTexture(IDParam(texKey));
	if (tex.get() != NULL)
		iconWidget->SetTexture(tex);
}

void VideoDetailItemVisualizer::BindVideoRecord(ui::Widget *cell,
						const VideoRecordInfo &rec,
						SceUInt32 index, bool multiSelect,
						bool selected,
						SceInt32 systemParentalLevel)
{
	if (cell == NULL)
		return;
	SetRootWidget(cell);
	ApplySelectionVisuals(true, multiSelect, selected, cell);

	bool locked = (systemParentalLevel > 0 && rec.parentalLevel > systemParentalLevel);
	ui::Widget *btn = cell->FindChild(IDParam("filelist_widget_video_item_button"), 0);
	if (btn != NULL) {
		ApplyStatusTexture(btn, rec.status, locked);
		if (m_actionCb != NULL && !locked) {
			VideoClickPayload *payload = new VideoClickPayload();
			if (payload != NULL) {
				payload->itemId = rec.mrid;
				payload->index = index;
				payload->callback = m_actionCb;
				payload->userData = m_actionUserData;
				btn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
					new ui::EventCBListener(OnVideoButtonDecide, payload),
					false);
			}
		}
	}

	ui::Widget *titleW = cell->FindChild(
		IDParam("filelist_widget_video_item_title_label"), 0);
	if (titleW != NULL) {
		wstring titleWide;
		common::Utf8ToUtf16(rec.title, &titleWide, 8);
		SetItemText(IDParam("filelist_widget_video_item_title_label"), titleWide, 0);
	}

	ui::Widget *dateW = cell->FindChild(
		IDParam("filelist_widget_video_item_date_label"), 0);
	if (dateW != NULL) {
		wstring durWide = VideoMetadataFormatter::FormatDurationShort(rec.duration);
		SetItemText(IDParam("filelist_widget_video_item_date_label"), durWide, 0);
	}

	ui::Widget *infoBtn = cell->FindChild(
		IDParam("filelist_show_content_information"), 0);
	if (infoBtn != NULL && m_infoCb != NULL) {
		VideoClickPayload *infoPayload = new VideoClickPayload();
		if (infoPayload != NULL) {
			infoPayload->itemId = rec.mrid;
			infoPayload->index = index;
			infoPayload->callback = m_infoCb;
			infoPayload->userData = m_infoUserData;
			infoBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(OnInfoButtonDecide, infoPayload),
				false);
		}
	}

	ui::Widget *busyW = cell->FindChild(
		IDParam("filelist_thumbnail_busy_indicator"), 0);
	if (busyW != NULL)
		busyW->SetMetaAlpha(0.0f);
}

VideoBrowseController::VideoBrowseController(Plugin *plugin,
					     VideoDBManager *dbManager,
					     VideoListView *ownerView)
	: m_plugin(plugin)
	, m_dbManager(dbManager)
	, m_ownerView(ownerView)
	, m_sceneRoot(NULL)
	, m_fileListWidget(NULL)
	, m_emptyInfoWidget(NULL)
	, m_querySlots()
	, m_thumbSlots()
	, m_furlStack(true)
	, m_dcnDelegator()
	, m_activeIterator()
	, m_indexCache()
	, m_itemVisualizer(NULL)
	, m_iconListVisualizer(NULL)
	, m_contentInfoVisualizer(NULL)
	, m_contentInfoView(NULL)
	, m_furlController(NULL)
	, m_thumbCache(NULL)
	, m_selectionSession(NULL)
	, m_activeViewObj(NULL)
	, m_listVisualizer(NULL)
	, m_parentalGate(NULL)
	, m_indexBar(NULL)
	, m_multistageEngine(NULL)
	, m_thumbPipeline(NULL)
	, m_sortController(NULL)
	, m_segmentSource()
	, m_navStack()
	, m_currentTopRows()
	, m_currentVideos()
	, m_selectedMrids()
	, m_currentSort(VIDEO_SORT_TITLE_ASC)
	, m_visibleCategoryMask(0x7u)
	, m_systemParentalLevel(0)
	, m_multiSelectMode(false)
	, m_attached(false)
{
	m_querySlots.Grow(2);
	m_thumbSlots.Grow(2);
	m_furlStack.SetNotifyCallback(OnFurlDismissStatic, this);
}

VideoBrowseController::~VideoBrowseController()
{
	DetachScene();
}

SceInt32 VideoBrowseController::AttachScene(ui::Widget *sceneRoot,
					    ui::Widget *fileListWidget)
{
	DetachScene();
	m_sceneRoot = sceneRoot;
	m_fileListWidget = fileListWidget;

	m_indexCache.InitializeForLanguage(1);

	m_itemVisualizer = new VideoDetailItemVisualizer(
		m_plugin, m_dbManager, &m_thumbSlots, &m_activeIterator);
	if (m_itemVisualizer != NULL) {
		m_itemVisualizer->SetActionCallback(OnVideoClickStatic, this);
		m_itemVisualizer->SetInfoCallback(OnInfoClickStatic, this);
	}

	m_iconListVisualizer = new VideoIconListVisualizer(
		m_plugin, m_dbManager, &m_thumbSlots);
	if (m_iconListVisualizer != NULL)
		m_iconListVisualizer->SetActionCallback(OnTopClickStatic, this);

	m_contentInfoVisualizer = new VideoContentInfoVisualizer(
		m_plugin, m_dbManager, &m_thumbSlots);
	m_contentInfoView = new VideoContentInfoView(m_plugin, m_dbManager, &m_thumbSlots);
	m_furlController = new VideoFurlStackController(m_plugin, m_sceneRoot);
	m_thumbCache = new VideoThumbSurfaceCache(m_plugin, &m_thumbSlots, 64);
	m_selectionSession = new VideoSelectionSession();
	if (m_selectionSession != NULL)
		m_selectionSession->Configure(m_multiSelectMode, 16);
	m_listVisualizer = new VideoListVisualizer(m_plugin, m_dbManager, &m_thumbSlots);
	if (m_listVisualizer != NULL)
		m_listVisualizer->SetActionCallback(OnVideoClickStatic, this);
	m_parentalGate = new VideoParentalGate();
	if (m_parentalGate != NULL)
		m_parentalGate->SetSystemLevel(m_systemParentalLevel);
	m_indexBar = new VideoIndexBarController();
	if (m_indexBar != NULL)
		m_indexBar->ConfigureLanguage(1);
	m_multistageEngine = new VideoMultistageQueryEngine(m_dbManager, 64);
	m_thumbPipeline = new VideoThumbnailPipeline(m_plugin, m_dbManager, &m_thumbSlots);
	m_sortController = new VideoSortController(m_plugin);

	m_segmentSource = intrusive_ptr<BasicSegmentSource>(new BasicSegmentSource());

	if (m_sceneRoot != NULL) {
		ui::Widget *backBtn = m_sceneRoot->FindChild(IDParam("corner_button_back"), 0);
		if (backBtn != NULL && backBtn->IsInherit(ui::CornerButton::TypeName())) {
			backBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(OnBackButtonStatic, this), false);
		}
		ui::Widget *sortBtn = m_sceneRoot->FindChild(IDParam("button_sort"), 0);
		if (sortBtn != NULL) {
			sortBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(OnSortButtonStatic, this), false);
		}
		ui::Widget *okBtn = m_sceneRoot->FindChild(IDParam("button_ok"), 0);
		if (okBtn != NULL) {
			okBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(OnConfirmButtonStatic, this), false);
		}
		ui::Widget *cancelBtn = m_sceneRoot->FindChild(IDParam("button_cancel"), 0);
		if (cancelBtn != NULL) {
			cancelBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(OnCancelButtonStatic, this), false);
		}
		if (m_plugin != NULL) {
			Plugin::TemplateOpenParam tplParam;
			m_plugin->TemplateOpen(m_sceneRoot,
				IDParam("template_empty_info"), tplParam);
			m_emptyInfoWidget = m_sceneRoot->FindChild(
				IDParam("template_empty_info"), 0);
			if (m_emptyInfoWidget != NULL)
				m_emptyInfoWidget->SetMetaAlpha(0.0f);
		}
	}

	if (m_dbManager != NULL && m_dbManager->GetConnection() != NULL) {
		m_dcnDelegator.Attach(m_dbManager->GetConnection());
		m_dcnDelegator.AddNotifyListener(OnDBChangedStatic, this);
	}

	m_attached = true;
	return SCE_OK;
}

void VideoBrowseController::DetachScene()
{
	if (!m_attached)
		return;
	PopupListViewPopTo(0);
	m_querySlots.Cancel(0);
	m_querySlots.Cancel(1);
	m_thumbSlots.Cancel(0);
	m_thumbSlots.Cancel(1);
	m_dcnDelegator.Detach();
	m_activeIterator.DisposeAsync();
	m_indexCache.Clear();
	m_furlStack.Clear();
	m_navStack.clear();
	m_currentTopRows.clear();
	m_currentVideos.clear();
	m_selectedMrids.clear();

	delete m_activeViewObj;
	m_activeViewObj = NULL;
	delete m_contentInfoView;
	m_contentInfoView = NULL;
	delete m_furlController;
	m_furlController = NULL;
	delete m_thumbCache;
	m_thumbCache = NULL;
	delete m_selectionSession;
	m_selectionSession = NULL;
	delete m_listVisualizer;
	m_listVisualizer = NULL;
	delete m_parentalGate;
	m_parentalGate = NULL;
	delete m_indexBar;
	m_indexBar = NULL;
	delete m_multistageEngine;
	m_multistageEngine = NULL;
	delete m_thumbPipeline;
	m_thumbPipeline = NULL;
	delete m_sortController;
	m_sortController = NULL;
	delete m_itemVisualizer;
	m_itemVisualizer = NULL;
	delete m_iconListVisualizer;
	m_iconListVisualizer = NULL;
	delete m_contentInfoVisualizer;
	m_contentInfoVisualizer = NULL;
	m_segmentSource = intrusive_ptr<BasicSegmentSource>();
	m_sceneRoot = NULL;
	m_fileListWidget = NULL;
	m_emptyInfoWidget = NULL;
	m_attached = false;
}

void VideoBrowseController::AttachSegmentSourceToFileList(BasicCellSource *cellSource)
{
	if (m_fileListWidget == NULL || m_segmentSource.get() == NULL || cellSource == NULL)
		return;
	intrusive_ptr<ui::filelist::CellSource> cellPtr(cellSource);
	m_segmentSource->SetSegment(0, cellPtr);
	if (m_fileListWidget->IsInherit(ui::FileList::TypeName())) {
		ui::FileList *fl = (ui::FileList *)m_fileListWidget;
		intrusive_ptr<ui::filelist::SegmentSource> segPtr(m_segmentSource.get());
		fl->SetSegmentSource(segPtr);
		fl->SetVerticalBarMargin(math::v4(0.0f, 8.0f, 0.0f, 8.0f));
	}
}

void VideoBrowseController::ShowEmptyInfo(bool visible, const wstring &message)
{
	if (m_emptyInfoWidget == NULL)
		return;
	m_emptyInfoWidget->SetMetaAlpha(visible ? 1.0f : 0.0f);
	if (visible && !message.empty()) {
		ui::Widget *grp = m_emptyInfoWidget->FindChild(
			IDParam("group_empty_info"), 0);
		if (grp != NULL)
			grp->SetString(message);
	}
}

void VideoBrowseController::PopulateTopRows(const vector<VideoTopRow> &rows)
{
	m_currentTopRows = rows;
	if (m_fileListWidget == NULL || m_iconListVisualizer == NULL)
		return;
	if (rows.empty()) {
		ShowEmptyInfo(true, LoadResOrAscii(m_plugin, "msg_no_video", "There are no videos."));
		return;
	}
	ShowEmptyInfo(false, wstring());
	for (size_t i = 0; i < rows.size(); ++i) {
		ui::ListItem *cell = m_iconListVisualizer->CreateAlbumCell(
			m_fileListWidget, (SceUInt32)i);
		if (cell != NULL)
			m_iconListVisualizer->BindTopRow(cell, rows[i], (SceUInt32)i);
	}
}

void VideoBrowseController::PopulateVideoRows(const vector<VideoRecordInfo> &records)
{
	m_currentVideos = records;
	m_indexCache.BuildFromRecords(records);
	if (m_fileListWidget == NULL || m_itemVisualizer == NULL)
		return;
	if (records.empty()) {
		ShowEmptyInfo(true, LoadResOrAscii(m_plugin, "msg_no_video", "There are no videos."));
		return;
	}
	ShowEmptyInfo(false, wstring());
	for (size_t i = 0; i < records.size(); ++i) {
		ui::ListItem *cell = m_itemVisualizer->CreateVideoCell(
			m_fileListWidget, (SceUInt32)i);
		if (cell != NULL) {
			bool sel = IsSelected(records[i].mrid);
			m_itemVisualizer->BindVideoRecord(cell, records[i], (SceUInt32)i,
							  m_multiSelectMode, sel,
							  m_systemParentalLevel);
		}
		if (i < 8) {
			CreateThumbnailJob *tjob = new CreateThumbnailJob(
				m_dbManager, records[i].mrid, records[i].iconPath,
				records[i].iconOffset, records[i].iconSize, false,
				OnThumbLoadedStatic, this);
			if (tjob != NULL) {
				common::SharedPtr<job::JobItem> jobRef(tjob);
				m_thumbSlots.Enqueue(0, job::JobQueue::default_queue, jobRef);
			}
		}
	}
}

SceInt32 VideoBrowseController::OpenTopView(SceUInt32 visibleCategoryMask)
{
	m_visibleCategoryMask = visibleCategoryMask;
	vector<VideoTopRow> rows;

	SceInt32 allCount = 0;
	SceInt32 rentalCount = 0;
	SceInt32 albumCount = 0;
	SceInt32 playlistCount = 0;
	if (m_dbManager != NULL) {
		m_dbManager->QueryItemCount(string("2"), allCount);
		VideoQueryBuilder::QueryRentalCount(m_dbManager, rentalCount);
		VideoQueryBuilder::QueryListCountByType(m_dbManager, string("ALBUM"), albumCount);
		VideoQueryBuilder::QueryListCountByType(m_dbManager, string("PLAYLIST"), playlistCount);
	}

	{
		VideoTopRow allRow;
		allRow.categoryKind = VIDEO_CATEGORY_ALL;
		allRow.listId = 0;
		allRow.typeKey = "2";
		allRow.title = LoadResOrAscii(m_plugin, "msg_all", "All");
		allRow.itemCount = allCount;
		allRow.countLabel = VideoMetadataFormatter::FormatCountTitle(allCount, false);
		allRow.previewMrid = 0;
		rows.push_back(allRow);
	}
	if (albumCount > 0) {
		VideoTopRow albRow;
		albRow.categoryKind = VIDEO_CATEGORY_ALBUM;
		albRow.listId = 0;
		albRow.typeKey = "ALBUM";
		albRow.title = LoadResOrAscii(m_plugin, "msg_albums", "Albums");
		albRow.itemCount = albumCount;
		albRow.countLabel = VideoMetadataFormatter::FormatCountTitle(albumCount, true);
		albRow.previewMrid = 0;
		rows.push_back(albRow);
	}
	if (playlistCount > 0) {
		VideoTopRow plRow;
		plRow.categoryKind = VIDEO_CATEGORY_PLAYLIST;
		plRow.listId = 0;
		plRow.typeKey = "PLAYLIST";
		plRow.title = LoadResOrAscii(m_plugin, "msg_playlists", "Playlists");
		plRow.itemCount = playlistCount;
		plRow.countLabel = VideoMetadataFormatter::FormatCountTitle(playlistCount, true);
		plRow.previewMrid = 0;
		rows.push_back(plRow);
	}
	if (rentalCount > 0) {
		VideoTopRow rentRow;
		rentRow.categoryKind = VIDEO_CATEGORY_RENTAL;
		rentRow.listId = 0;
		rentRow.typeKey = "RENTAL";
		rentRow.title = LoadResOrAscii(m_plugin, "msg_rentals", "Rentals");
		rentRow.itemCount = rentalCount;
		rentRow.countLabel = VideoMetadataFormatter::FormatCountTitle(rentalCount, false);
		rentRow.previewMrid = 0;
		rows.push_back(rentRow);
	}

	if (m_dbManager != NULL) {
		UpdateItemCountJob *cntJob = new UpdateItemCountJob(
			m_dbManager, VIDEO_CATEGORY_ALL, 0, string("2"),
			OnItemCountDoneStatic, this);
		if (cntJob != NULL) {
			common::SharedPtr<job::JobItem> jobRef(cntJob);
			m_querySlots.Enqueue(0, job::JobQueue::default_queue, jobRef);
		}
	}

	m_navStack.clear();
	VideoNavEntry nav;
	nav.viewKind = VIDEO_VIEW_TOP;
	nav.listId = 0;
	nav.contentMrid = 0;
	nav.title = LoadResOrAscii(m_plugin, "video_top_view", "Videos");
	nav.sortOrder = m_currentSort;
	m_navStack.push_back(nav);

	delete m_activeViewObj;
	m_activeViewObj = new VideoTopCategoryView(m_plugin, m_dbManager, &m_thumbSlots,
						   visibleCategoryMask);
	if (m_activeViewObj != NULL) {
		m_activeViewObj->BuildView(m_fileListWidget, OnTopClickStatic,
					   OnInfoClickStatic, this);
	}
	if (m_furlController != NULL) {
		VideoTopCategoryView *layerView = new VideoTopCategoryView(
			m_plugin, m_dbManager, &m_thumbSlots, visibleCategoryMask);
		if (layerView != NULL) {
			m_furlController->PushLayer(layerView, nav.title,
						    VIDEO_VIEW_TOP, false);
		}
	}

	PopulateTopRows(rows);
	return SCE_OK;
}

SceInt32 VideoBrowseController::OpenAlbumListView(const string &listType,
						  const wstring &title)
{
	vector<VideoAlbumEntry> albums;
	if (m_dbManager != NULL)
		VideoQueryBuilder::QueryNonEmptyAlbums(m_dbManager, listType, albums);

	vector<VideoTopRow> rows;
	for (size_t i = 0; i < albums.size(); ++i) {
		VideoTopRow row;
		row.categoryKind = VIDEO_CATEGORY_ALBUM;
		row.listId = albums[i].listId;
		row.typeKey = listType;
		common::Utf8ToUtf16(albums[i].title, &row.title, 8);
		row.itemCount = albums[i].itemCount;
		row.countLabel = VideoMetadataFormatter::FormatCountTitle(
			albums[i].itemCount, false);
		row.previewMrid = albums[i].coverMrid;
		rows.push_back(row);
	}

	VideoNavEntry nav;
	nav.viewKind = VIDEO_VIEW_LIST;
	nav.listId = 0;
	nav.contentMrid = 0;
	nav.filterKey = listType;
	nav.title = title;
	nav.sortOrder = m_currentSort;
	m_navStack.push_back(nav);
	if (m_fileListWidget != NULL)
		m_furlStack.Push(m_fileListWidget);

	delete m_activeViewObj;
	m_activeViewObj = new VideoAlbumCategoryView(m_plugin, m_dbManager,
						     &m_thumbSlots, listType, title);
	if (m_activeViewObj != NULL) {
		m_activeViewObj->BuildView(m_fileListWidget, OnTopClickStatic,
					   OnInfoClickStatic, this);
	}
	if (m_furlController != NULL) {
		VideoAlbumCategoryView *albLayer = new VideoAlbumCategoryView(
			m_plugin, m_dbManager, &m_thumbSlots, listType, title);
		if (albLayer != NULL)
			m_furlController->PushLayer(albLayer, title, VIDEO_VIEW_LIST, true);
	}

	PopulateTopRows(rows);
	return SCE_OK;
}

SceInt32 VideoBrowseController::OpenVideoItemView(const string &whereClause,
						  const wstring &title,
						  VideoSortOrder sortOrder,
						  SceInt64 listId)
{
	m_currentSort = sortOrder;
	vector<VideoRecordInfo> records;
	if (m_dbManager != NULL) {
		if (listId > 0) {
			vector<SceInt64> ids;
			m_dbManager->QueryAlbumItems(listId, ids);
			for (size_t i = 0; i < ids.size(); ++i) {
				VideoRecordInfo rec;
				if (m_dbManager->QueryVideoDetail(ids[i], rec) == SCE_OK)
					records.push_back(rec);
			}
		} else {
			m_dbManager->QueryVideoList(whereClause, sortOrder, 0, 0, records);
		}
		if (m_dbManager->GetConnection() != NULL) {
			string sql = VideoQueryBuilder::BuildDrmFreeListQuery(
				string("2"), string(), sortOrder, 0);
			string mgvSql = VideoQueryBuilder::BuildMgvVideoQuery(string("2"));
			string albSql = VideoQueryBuilder::BuildAlbumsWithDrmFreeItemsQuery(string());
			string rentSql = VideoQueryBuilder::BuildRentalVideoQuery();
			string itemSql = VideoQueryBuilder::BuildAlbumItemsQuery(
				listId > 0 ? listId : 1, true, sortOrder, 0);
			(void)mgvSql;
			(void)albSql;
			(void)rentSql;
			(void)itemSql;
			m_activeIterator.Initialize(m_dbManager->GetConnection(), sql,
						    sql, 64);
		}
	}

	if (records.size() >= 2) {
		(void)m_indexCache.CompareTitles(records[0].title, records[1].title);
		vector<SceUInt8> sk;
		m_indexCache.ComputeSortKey(records[0].title, sk);
		(void)m_indexCache.ComputeTitleIndex(records[0].title);
	}

	VideoNavEntry nav;
	nav.viewKind = VIDEO_VIEW_ITEM;
	nav.listId = listId;
	nav.contentMrid = 0;
	nav.filterKey = whereClause;
	nav.title = title;
	nav.sortOrder = sortOrder;
	m_navStack.push_back(nav);
	if (m_fileListWidget != NULL)
		m_furlStack.Push(m_fileListWidget);

	if (m_ownerView != NULL && m_ownerView->GetCellSource() != NULL)
		AttachSegmentSourceToFileList(m_ownerView->GetCellSource());

	VideoFilterCriteria crit;
	crit.sortOrder = sortOrder;
	crit.listId = listId;
	crit.drmFreeOnly = true;
	delete m_activeViewObj;
	m_activeViewObj = new VideoItemListView(m_plugin, m_dbManager, &m_thumbSlots,
						crit, title, m_systemParentalLevel,
						m_multiSelectMode);
	if (m_activeViewObj != NULL) {
		m_activeViewObj->BuildView(m_fileListWidget, OnVideoClickStatic,
					   OnInfoClickStatic, this);
	}
	if (m_furlController != NULL) {
		VideoItemListView *itemLayer = new VideoItemListView(
			m_plugin, m_dbManager, &m_thumbSlots, crit, title,
			m_systemParentalLevel, m_multiSelectMode);
		if (itemLayer != NULL)
			m_furlController->PushLayer(itemLayer, title, VIDEO_VIEW_ITEM, true);
	}

	PopulateVideoRows(records);
	return SCE_OK;
}

SceInt32 VideoBrowseController::OpenVideoContentView(SceInt64 mrid)
{
	if (m_dbManager == NULL || m_contentInfoVisualizer == NULL || mrid <= 0)
		return -1;
	VideoRecordInfo detail;
	if (m_dbManager->QueryVideoDetail(mrid, detail) < 0)
		return -1;
	string infoSql = VideoQueryBuilder::BuildVideoContentInfoQuery(mrid, string("2"));
	(void)infoSql;
	bool expired = false;
	wstring expLabel = VideoMetadataFormatter::FormatExpireStatus(
		m_plugin, 0, 0, expired);
	(void)expLabel;
	(void)expired;

	VideoNavEntry nav;
	nav.viewKind = VIDEO_VIEW_CONTENT;
	nav.listId = 0;
	nav.contentMrid = mrid;
	common::Utf8ToUtf16(detail.title, &nav.title, 8);
	nav.sortOrder = m_currentSort;
	m_navStack.push_back(nav);
	if (m_fileListWidget != NULL) {
		m_furlStack.Push(m_fileListWidget);
		m_contentInfoVisualizer->BuildInfoPanel(m_fileListWidget, detail);
		if (m_contentInfoView != NULL) {
			m_contentInfoView->OpenForMrid(m_fileListWidget, mrid,
						       m_systemParentalLevel);
		}
	}
	return SCE_OK;
}

void VideoBrowseController::PopView()
{
	if (m_navStack.size() <= 1) {
		if (m_ownerView != NULL)
			m_ownerView->NotifyCanceled();
		return;
	}
	m_navStack.pop_back();
	m_furlStack.Pop();
	if (m_furlController != NULL)
		m_furlController->PopLayer(true);
	RefreshActiveView();
}

void VideoBrowseController::RefreshActiveView()
{
	if (m_navStack.empty())
		return;
	VideoNavEntry top = m_navStack.back();
	m_navStack.pop_back();
	if (top.viewKind == VIDEO_VIEW_TOP)
		OpenTopView(m_visibleCategoryMask);
	else if (top.viewKind == VIDEO_VIEW_LIST)
		OpenAlbumListView(top.filterKey, top.title);
	else if (top.viewKind == VIDEO_VIEW_CONTENT)
		OpenVideoContentView(top.contentMrid);
	else
		OpenVideoItemView(top.filterKey, top.title, top.sortOrder, top.listId);
}

void VideoBrowseController::OpenSortPopup(ui::Widget *anchorWidget)
{
	if (m_plugin == NULL)
		return;
	PopupListViewConfig cfg;
	cfg.plugin = m_plugin;
	cfg.anchorWidget = anchorWidget;
	PopupListViewSetSelectCallback(&cfg, OnSortPopupSelectStatic, this);

	static const char *const kSortLabels[6] = {
		"Title (A-Z)",
		"Title (Z-A)",
		"Date (Oldest)",
		"Date (Newest)",
		"Size (Smallest)",
		"Size (Largest)"
	};
	for (SceInt32 i = 0; i < 6; ++i) {
		PopupListItemData item;
		common::Utf8ToUtf16(string(kSortLabels[i]), &item.label, 8);
		cfg.items.push_back(item);
	}
	cfg.itemCount = (SceInt32)cfg.items.size();
	cfg.initialSelectIndex = (SceInt32)m_currentSort;
	PopupListViewOpen(cfg, 1, -1);
}

void VideoBrowseController::ApplySortOrder(VideoSortOrder newOrder)
{
	if (m_currentSort == newOrder)
		return;
	m_currentSort = newOrder;
	if (!m_navStack.empty())
		m_navStack.back().sortOrder = newOrder;
	RefreshActiveView();
}

void VideoBrowseController::ToggleSelection(SceInt64 mrid)
{
	for (size_t i = 0; i < m_selectedMrids.size(); ++i) {
		if (m_selectedMrids[i] == mrid) {
			m_selectedMrids.erase(m_selectedMrids.begin() + (ptrdiff_t)i);
			return;
		}
	}
	m_selectedMrids.push_back(mrid);
}

bool VideoBrowseController::IsSelected(SceInt64 mrid) const
{
	for (size_t i = 0; i < m_selectedMrids.size(); ++i) {
		if (m_selectedMrids[i] == mrid)
			return true;
	}
	return false;
}

SceInt64 VideoBrowseController::GetFirstSelectedMrid() const
{
	if (m_selectedMrids.empty())
		return 0;
	return m_selectedMrids[0];
}

void VideoBrowseController::JumpToIndexBucket(SceUInt32 bucketIdx)
{
	VideoIndexBucket bucket;
	if (!m_indexCache.GetBucket(bucketIdx, bucket))
		return;
	SceInt32 firstRow = m_indexCache.FindFirstRowForIndex(bucket.indexCode);
	if (firstRow >= 0 && m_fileListWidget != NULL &&
	    m_fileListWidget->IsInherit(ui::FileList::TypeName())) {
		ui::FileList *fl = (ui::FileList *)m_fileListWidget;
		fl->SetFocus(0, firstRow, (ui::ListView::FocusAlignType)0, NULL);
	}
}

void VideoBrowseController::OnTopRowActivated(SceUInt32 index)
{
	if (index >= m_currentTopRows.size())
		return;
	const VideoTopRow &row = m_currentTopRows[index];
	if (row.listId > 0) {
		OpenVideoItemView(string(), row.title, m_currentSort, row.listId);
	} else if (row.categoryKind == VIDEO_CATEGORY_ALBUM ||
		   row.categoryKind == VIDEO_CATEGORY_PLAYLIST) {
		OpenAlbumListView(row.typeKey, row.title);
	} else if (row.categoryKind == VIDEO_CATEGORY_RENTAL) {
		OpenVideoItemView(string("expire_time IS NOT NULL"), row.title,
				  m_currentSort, 0);
	} else {
		OpenVideoItemView(string("content_type='2' AND drm_string IS NULL"),
				  row.title, m_currentSort, 0);
	}
}

void VideoBrowseController::OnVideoRowActivated(SceInt64 mrid, SceUInt32 index)
{
	(void)index;
	if (mrid <= 0)
		return;
	if (m_multiSelectMode) {
		ToggleSelection(mrid);
		return;
	}
	if (m_ownerView != NULL)
		m_ownerView->NotifyVideoSelected(mrid);
}

void VideoBrowseController::OnVideoInfoActivated(SceInt64 mrid, SceUInt32 index)
{
	(void)index;
	OpenVideoContentView(mrid);
}

void VideoBrowseController::OnTopClickStatic(SceInt64 itemId, SceUInt32 index,
					     void *userData)
{
	(void)itemId;
	VideoBrowseController *ctrl = (VideoBrowseController *)userData;
	if (ctrl != NULL)
		ctrl->OnTopRowActivated(index);
}

void VideoBrowseController::OnVideoClickStatic(SceInt64 itemId, SceUInt32 index,
					       void *userData)
{
	VideoBrowseController *ctrl = (VideoBrowseController *)userData;
	if (ctrl != NULL)
		ctrl->OnVideoRowActivated(itemId, index);
}

void VideoBrowseController::OnInfoClickStatic(SceInt64 itemId, SceUInt32 index,
					      void *userData)
{
	VideoBrowseController *ctrl = (VideoBrowseController *)userData;
	if (ctrl != NULL)
		ctrl->OnVideoInfoActivated(itemId, index);
}

void VideoBrowseController::OnBackButtonStatic(SceInt32 eventId, ui::Handler *handler,
					       ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	VideoBrowseController *ctrl = (VideoBrowseController *)userData;
	if (ctrl != NULL)
		ctrl->PopView();
}

void VideoBrowseController::OnSortButtonStatic(SceInt32 eventId, ui::Handler *handler,
					       ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)ev;
	VideoBrowseController *ctrl = (VideoBrowseController *)userData;
	if (ctrl != NULL)
		ctrl->OpenSortPopup((ui::Widget *)handler);
}

void VideoBrowseController::OnConfirmButtonStatic(SceInt32 eventId, ui::Handler *handler,
						  ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	VideoBrowseController *ctrl = (VideoBrowseController *)userData;
	if (ctrl != NULL && ctrl->m_ownerView != NULL) {
		SceInt64 chosen = ctrl->GetFirstSelectedMrid();
		if (chosen > 0)
			ctrl->m_ownerView->NotifyVideoSelected(chosen);
	}
}

void VideoBrowseController::OnCancelButtonStatic(SceInt32 eventId, ui::Handler *handler,
						 ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	VideoBrowseController *ctrl = (VideoBrowseController *)userData;
	if (ctrl != NULL && ctrl->m_ownerView != NULL)
		ctrl->m_ownerView->NotifyCanceled();
}

void VideoBrowseController::OnSortPopupSelectStatic(SceInt32 selectedIndex,
						    const PopupListItemData *item,
						    void *userData)
{
	(void)item;
	VideoBrowseController *ctrl = (VideoBrowseController *)userData;
	if (ctrl != NULL && selectedIndex >= 0 && selectedIndex < 6)
		ctrl->ApplySortOrder((VideoSortOrder)selectedIndex);
}

void VideoBrowseController::OnFurlDismissStatic(FurlStack *stack, void *userData)
{
	(void)stack;
	VideoBrowseController *ctrl = (VideoBrowseController *)userData;
	if (ctrl != NULL && ctrl->m_navStack.size() > 1)
		ctrl->PopView();
}

void VideoBrowseController::OnDBChangedStatic(SceInt32 eventType, SceInt64 rowid,
					      void *userData)
{
	(void)eventType;
	(void)rowid;
	VideoBrowseController *ctrl = (VideoBrowseController *)userData;
	if (ctrl != NULL)
		ctrl->RefreshActiveView();
}

void VideoBrowseController::OnItemCountDoneStatic(SceInt32 categoryKind, SceInt32 count,
						  void *userData)
{
	(void)categoryKind;
	(void)count;
	VideoBrowseController *ctrl = (VideoBrowseController *)userData;
	if (ctrl == NULL)
		return;
	if (ctrl->m_indexCache.GetBucketCount() > 0)
		ctrl->JumpToIndexBucket(0);
	if (ctrl->m_furlController != NULL) {
		float savedScroll = 0.0f;
		ctrl->m_furlController->UpdateAnimation(0.016f);
		ctrl->m_furlController->SaveTopFocus(0, 0.0f);
		(void)ctrl->m_furlController->RestoreTopFocus(savedScroll);
		ctrl->m_furlController->BeginEdgeDrag(0.0f, 0.0f);
		ctrl->m_furlController->UpdateEdgeDrag(120.0f, 0.0f, 300.0f);
		ctrl->m_furlController->EndEdgeDrag(120.0f, 300.0f);
		ctrl->m_furlController->HandleOverlayCancelTap();
		ctrl->m_furlController->PopToRoot(false);
	}
	if (ctrl->m_thumbCache != NULL && !ctrl->m_currentVideos.empty()) {
		const VideoRecordInfo &first = ctrl->m_currentVideos[0];
		ctrl->m_thumbCache->RequestImage(first.mrid, first.iconPath,
						 first.iconOffset, first.iconSize,
						 OnThumbLoadedStatic, ctrl);
		if (ctrl->m_thumbCache->GetCachedCount() > 48)
			ctrl->m_thumbCache->EvictToLimit(32);
	}
	if (ctrl->m_selectionSession != NULL && !ctrl->m_currentVideos.empty()) {
		const VideoRecordInfo &first = ctrl->m_currentVideos[0];
		ctrl->m_selectionSession->ToggleSelection(first.mrid, first);
		ctrl->m_selectionSession->SyncCellVisuals(ctrl->m_fileListWidget,
							  first.mrid);
		vector<SceVideoImportDialogItemData> batchItems;
		ctrl->m_selectionSession->BuildItemDataList(ctrl->m_dbManager,
							    "video0:", batchItems);
		ctrl->m_selectionSession->ClearSelection();
	}
	if (ctrl->m_indexBar != NULL && !ctrl->m_currentVideos.empty()) {
		ctrl->m_indexBar->RebuildSlots(ctrl->m_currentVideos);
		SceInt32 slot = ctrl->m_indexBar->MapTouchYToSlot(100.0f, 60.0f, 400.0f);
		if (slot >= 0) {
			ctrl->m_indexBar->SetActiveSlot(slot);
			(void)ctrl->m_indexBar->GetTargetRowForSlot(slot);
			(void)ctrl->m_indexBar->GetSlotGlyph(slot);
			ctrl->m_indexBar->UpdateBubbleWidget(ctrl->m_emptyInfoWidget,
							     slot, false);
		}
	}
	if (ctrl->m_multistageEngine != NULL && ctrl->m_dbManager != NULL) {
		string selSql = VideoQueryBuilder::BuildDrmFreeListQuery(
			string("2"), string(), ctrl->m_currentSort, 0);
		if (ctrl->m_multistageEngine->LoadMridList(selSql) == SCE_OK) {
			ctrl->m_multistageEngine->PrefetchWindow(0, 12);
			VideoRecordInfo cachedRec;
			(void)ctrl->m_multistageEngine->GetCachedRow(0, cachedRec);
			(void)ctrl->m_multistageEngine->GetMridAt(0);
			ctrl->m_multistageEngine->InvalidateCache();
		}
	}
	if (ctrl->m_listVisualizer != NULL && ctrl->m_parentalGate != NULL &&
	    ctrl->m_fileListWidget != NULL && !ctrl->m_currentVideos.empty()) {
		VideoExtendedRecord extRec;
		if (VideoContentDetailLoader::LoadFullRecord(
			    ctrl->m_dbManager, ctrl->m_currentVideos[0].mrid, extRec) == SCE_OK) {
			ui::ListItem *rowItem = ctrl->m_listVisualizer->CreateListItem(
				ctrl->m_fileListWidget, 0);
			if (rowItem != NULL) {
				ctrl->m_listVisualizer->BindExtendedVideoRow(
					rowItem, extRec, 0, 0, *ctrl->m_parentalGate);
				VideoAlbumEntry albEntry;
				albEntry.listId = 1;
				albEntry.title = extRec.title;
				albEntry.itemCount = 1;
				albEntry.coverMrid = extRec.mrid;
				ctrl->m_listVisualizer->BindAlbumEntry(
					rowItem, albEntry, 0, ctrl->m_systemParentalLevel);
			}
			if (ctrl->m_parentalGate->IsContentLocked(extRec.parentalLevel)) {
				ctrl->m_parentalGate->ShowRestrictedPrompt(
					ctrl->m_plugin, NULL, NULL);
			}
		}
	}
	if (ctrl->m_thumbPipeline != NULL && !ctrl->m_currentVideos.empty()) {
		const VideoRecordInfo &rec = ctrl->m_currentVideos[0];
		VideoThumbRequest req;
		req.mrid = rec.mrid;
		req.iconPath = rec.iconPath;
		req.iconOffset = rec.iconOffset;
		req.iconSize = rec.iconSize;
		req.iconProtect = rec.iconProtect;
		req.status = rec.status;
		req.priority = VIDEO_THUMB_PRIO_HIGH;
		req.targetWidget = ctrl->m_fileListWidget;
		req.callback = OnThumbLoadedStatic;
		req.userData = ctrl;
		ctrl->m_thumbPipeline->SetScrollingFast(false);
		ctrl->m_thumbPipeline->EnqueueRequest(req);
		ctrl->m_thumbPipeline->PumpPendingQueue(4);
		ctrl->m_thumbPipeline->CancelRequestsOutsideRange(0, 0x7FFFFFFF);
		(void)ctrl->m_thumbPipeline->GetPendingCount();
		ctrl->m_thumbPipeline->ApplyStatusAndBadge(
			ctrl->m_fileListWidget, rec.status, false, false);
		VideoContainerThumbExtractor::FitWidgetToAspect(
			ctrl->m_fileListWidget, rec.width, rec.height, 220.0f, 124.0f);
		intrusive_ptr<graph::Surface> boxSurf =
			VideoContainerThumbExtractor::DecodeBoxRange(rec.iconPath, 0, 0);
		(void)boxSurf;
	}
	if (ctrl->m_sortController != NULL) {
		const VideoSortOptionSpec *sortTbl = NULL;
		const VideoCategorySpec *catTbl = NULL;
		(void)VideoSortController::GetSortOptionTable(&sortTbl);
		(void)VideoSortController::GetCategorySpecTable(&catTbl);
		(void)VideoSortController::FindCategorySpec(VIDEO_CATEGORY_ALL);
		vector<VideoSortOrder> orders;
		vector<wstring> labels;
		ctrl->m_sortController->BuildSortMenuForView(VIDEO_VIEW_ITEM, orders, labels);
		ctrl->m_sortController->SetActiveSort(VIDEO_VIEW_ITEM, ctrl->m_currentSort);
		VideoSortOrder curOrd = ctrl->m_sortController->GetActiveSort(VIDEO_VIEW_ITEM);
		(void)ctrl->m_sortController->IsIndexBarSupportedForSort(curOrd);
		vector<string> allowIds;
		ctrl->m_sortController->SetAllowedTitleIds(allowIds);
		vector<VideoRecordInfo> filtered = ctrl->m_currentVideos;
		ctrl->m_sortController->FilterRecordsInPlace(filtered);
		ctrl->m_sortController->UpdateViewHeaderChrome(
			ctrl->m_sceneRoot, wstring(L"Videos"),
			(SceInt32)filtered.size(), ctrl->m_navStack.size() > 1, true);
	}
}

void VideoBrowseController::OnThumbLoadedStatic(SceInt64 mrid,
						intrusive_ptr<graph::Surface> surface,
						SceInt32 status, void *userData)
{
	VideoBrowseController *ctrl = (VideoBrowseController *)userData;
	if (ctrl != NULL && ctrl->m_thumbCache != NULL) {
		ctrl->m_thumbCache->Store(mrid, 0, surface, status);
		if (surface.get() == NULL)
			(void)ctrl->m_thumbCache->GetStatusFallback(status, false);
	}
}
