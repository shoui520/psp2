/*
 * SceVideoImportDialogPlugin: video_list_visualizer (0x81016DCA / 0x8101CEA0),
 * rental expiration banner controller (0x81017B2E), parental control gate,
 * and MGV embedded thumbnail parser (0x8101AB78).
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <file/localfile.h>
#include <common/char_encoding.h>
#include <versatileparam/idparam.h>
#include <graphics/surface/surface.h>
#include <widget/core/event.h>
#include <widget/w_button_base.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include "video_list_visualizer.h"
#include "video_album_views.h"

using namespace paf;

struct VideoListRowClick {
	SceInt64 itemId;
	SceUInt32 index;
	VideoItemActionCallback callback;
	void *userData;
};

static wstring LookupVideoMsg(Plugin *plugin, const char *key, const char *fallback)
{
	if (plugin != NULL && key != NULL) {
		const wchar_t *res = plugin->GetString(IDParam(key));
		if (res != NULL && res[0] != 0)
			return wstring(res, sce_paf_wcslen(res));
	}
	wstring out;
	if (fallback != NULL)
		common::Utf8ToUtf16(string(fallback), &out, 8);
	return out;
}

wstring VideoExpireBannerController::FormatRemainingDuration(SceInt64 remainingSeconds)
{
	if (remainingSeconds <= 0)
		return wstring(L"0m");
	SceUInt32 sec = (SceUInt32)remainingSeconds;
	SceUInt32 days = sec / 86400u;
	SceUInt32 hours = (sec % 86400u) / 3600u;
	SceUInt32 mins = (sec % 3600u) / 60u;
	char buf[48];
	if (days > 0) {
		sce_paf_snprintf(buf, sizeof(buf), "%ud %uh",
				 (unsigned int)days, (unsigned int)hours);
	} else if (hours > 0) {
		sce_paf_snprintf(buf, sizeof(buf), "%uh %um",
				 (unsigned int)hours, (unsigned int)mins);
	} else {
		sce_paf_snprintf(buf, sizeof(buf), "%um",
				 (unsigned int)(mins > 0 ? mins : 1u));
	}
	wstring out;
	common::Utf8ToUtf16(string(buf), &out, 8);
	return out;
}

void VideoExpireBannerController::EvaluateRentalStatus(
	Plugin *plugin, SceInt64 startTime, SceInt64 expireTime,
	SceInt64 nowTime, VideoExpireDisplayInfo &outInfo)
{
	outInfo.state = VIDEO_EXPIRE_NONE;
	outInfo.remainingSeconds = 0;
	outInfo.badgeTextureKey = NULL;
	outInfo.selectable = true;

	if (expireTime <= 0) {
		outInfo.labelText = LookupVideoMsg(plugin, "msg_no_time_limit",
						   "No time limit");
		return;
	}
	if (startTime > 0 && nowTime > 0 && nowTime < startTime) {
		outInfo.state = VIDEO_EXPIRE_NOT_STARTED;
		outInfo.remainingSeconds = startTime - nowTime;
		outInfo.labelText = LookupVideoMsg(plugin, "msg_expires", "Expires");
		outInfo.badgeTextureKey = "videoplayer_texture_expire_valid";
		outInfo.selectable = false;
		return;
	}
	if (nowTime > 0 && expireTime <= nowTime) {
		outInfo.state = VIDEO_EXPIRE_EXPIRED;
		outInfo.remainingSeconds = 0;
		outInfo.labelText = LookupVideoMsg(plugin, "msg_expired", "Expired");
		outInfo.badgeTextureKey = "videoplayer_texture_expired";
		outInfo.selectable = false;
		return;
	}

	outInfo.remainingSeconds = (nowTime > 0) ? (expireTime - nowTime) : expireTime;
	outInfo.state = (outInfo.remainingSeconds < 86400)
		? VIDEO_EXPIRE_EXPIRING_SOON : VIDEO_EXPIRE_VALID;
	outInfo.labelText = LookupVideoMsg(plugin, "msg_expires", "Expires");
	outInfo.labelText.append(L" ");
	outInfo.labelText.append(FormatRemainingDuration(outInfo.remainingSeconds));
	outInfo.badgeTextureKey = "videoplayer_texture_expire_valid";
	outInfo.selectable = true;
}

void VideoExpireBannerController::ApplyExpireVisuals(Plugin *plugin, ui::Widget *cell,
						     const VideoExpireDisplayInfo &info)
{
	if (cell == NULL)
		return;
	ui::Widget *expWidget = cell->FindChild(IDParam("filelist_expire_time"), 0);
	if (expWidget == NULL)
		return;
	if (info.state == VIDEO_EXPIRE_NONE) {
		expWidget->SetMetaAlpha(0.0f);
		return;
	}
	expWidget->SetMetaAlpha(1.0f);
	expWidget->SetString(info.labelText);
	if (plugin != NULL && info.badgeTextureKey != NULL) {
		intrusive_ptr<graph::Surface> badgeTex =
			plugin->GetTexture(IDParam(info.badgeTextureKey));
		if (badgeTex.get() != NULL)
			expWidget->SetTexture(badgeTex);
	}
}

class VideoParentalPromptHandler : public CommonGuiDialogHandler {
public:
	VideoParentalPromptHandler(void (*cb)(SceInt32, void *), void *userData)
		: m_cb(cb)
		, m_userData(userData)
	{
	}
	virtual ~VideoParentalPromptHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		if (m_cb != NULL)
			m_cb(button, m_userData);
	}

private:
	void (*m_cb)(SceInt32, void *);
	void *m_userData;
};

VideoParentalGate::VideoParentalGate()
	: m_systemLevel(0)
{
}

VideoParentalGate::~VideoParentalGate()
{
}

bool VideoParentalGate::IsContentLocked(SceInt32 contentParentalLevel) const
{
	return (m_systemLevel > 0 && contentParentalLevel > m_systemLevel);
}

bool VideoParentalGate::IsRecordPlayable(const VideoExtendedRecord &record,
					 SceInt64 nowTime,
					 SceInt32 &outDenyReason) const
{
	outDenyReason = 0;
	if (record.status != 0) {
		outDenyReason = 1;
		return false;
	}
	if (IsContentLocked(record.parentalLevel)) {
		outDenyReason = 2;
		return false;
	}
	if (record.expireTime > 0 && nowTime > 0 && record.expireTime <= nowTime) {
		outDenyReason = 3;
		return false;
	}
	if (!record.drmString.empty()) {
		outDenyReason = 4;
		return false;
	}
	return true;
}

void VideoParentalGate::ApplyLockOverlay(Plugin *plugin, ui::Widget *cell,
					 bool locked) const
{
	if (plugin == NULL || cell == NULL || !locked)
		return;
	ui::Widget *btn = cell->FindChild(IDParam("filelist_widget_video_item_button"), 0);
	if (btn == NULL)
		return;
	intrusive_ptr<graph::Surface> lockTex =
		plugin->GetTexture(IDParam("videoplayer_texture_video_item_lock"));
	if (lockTex.get() != NULL)
		btn->SetTexture(lockTex);
}

SceInt32 VideoParentalGate::ShowRestrictedPrompt(Plugin *plugin,
						 void (*onClosed)(SceInt32, void *),
						 void *userData) const
{
	CommonGuiLayoutDialogParam dlgParam;
	dlgParam.text = LookupVideoMsg(plugin, "msg_parental_locked",
				       "This video is restricted by Parental Controls.");
	dlgParam.layout = SceCommonGuiDialog_AF75CA6D;
	dlgParam.handler = new VideoParentalPromptHandler(onClosed, userData);
	return SceCommonGuiDialog_CCFCD9A6(&dlgParam);
}

bool VideoMgvHeaderParser::ParsePngDimensions(const SceUInt8 *bytes, SceUInt32 len,
					      SceUInt32 &outWidth, SceUInt32 &outHeight)
{
	outWidth = 0;
	outHeight = 0;
	if (bytes == NULL || len < 24)
		return false;
	if (bytes[0] != 0x89 || bytes[1] != 'P' || bytes[2] != 'N' || bytes[3] != 'G')
		return false;
	outWidth = ((SceUInt32)bytes[16] << 24) | ((SceUInt32)bytes[17] << 16) |
		   ((SceUInt32)bytes[18] << 8) | (SceUInt32)bytes[19];
	outHeight = ((SceUInt32)bytes[20] << 24) | ((SceUInt32)bytes[21] << 16) |
		    ((SceUInt32)bytes[22] << 8) | (SceUInt32)bytes[23];
	return (outWidth > 0 && outHeight > 0);
}

bool VideoMgvHeaderParser::ParseJpegDimensions(const SceUInt8 *bytes, SceUInt32 len,
					       SceUInt32 &outWidth, SceUInt32 &outHeight)
{
	outWidth = 0;
	outHeight = 0;
	if (bytes == NULL || len < 12 || bytes[0] != 0xFF || bytes[1] != 0xD8)
		return false;
	SceUInt32 pos = 2;
	while (pos + 9 < len) {
		if (bytes[pos] != 0xFF)
			break;
		SceUInt8 marker = bytes[pos + 1];
		pos += 2;
		if (marker == 0xD9 || marker == 0xDA)
			break;
		SceUInt32 segLen = ((SceUInt32)bytes[pos] << 8) | (SceUInt32)bytes[pos + 1];
		if (segLen < 2 || pos + segLen > len)
			break;
		if ((marker >= 0xC0 && marker <= 0xC3) ||
		    (marker >= 0xC5 && marker <= 0xC7)) {
			outHeight = ((SceUInt32)bytes[pos + 3] << 8) |
				    (SceUInt32)bytes[pos + 4];
			outWidth = ((SceUInt32)bytes[pos + 5] << 8) |
				   (SceUInt32)bytes[pos + 6];
			return (outWidth > 0 && outHeight > 0);
		}
		pos += segLen;
	}
	return false;
}

bool VideoMgvHeaderParser::ProbeThumbnailHeader(const string &filePath,
						SceInt32 hintOffset, SceInt32 hintSize,
						SceInt32 iconProtect,
						VideoMgvThumbHeader &outHeader)
{
	sce_paf_memset(&outHeader, 0, sizeof(outHeader));
	outHeader.isProtected = (iconProtect != 0);
	if (filePath.empty() || iconProtect != 0)
		return false;

	string resolved = VideoQueryBuilder::ResolveVideoMountPath(filePath, "video0:");
	SceInt32 err = 0;
	common::SharedPtr<File> fp = LocalFile::Open(resolved.c_str(), 1, 0, &err);
	if (fp.get() == NULL || err < 0)
		return false;

	SceUInt32 offset = (hintOffset > 0) ? (SceUInt32)hintOffset : 0u;
	if (offset > 0)
		fp->Seek((int64_t)offset, 0);

	SceUInt8 probeBuf[256];
	SceInt32 rd = fp->Read(probeBuf, sizeof(probeBuf));
	if (rd < 12)
		return false;

	outHeader.dataOffset = offset;
	outHeader.dataSize = (hintSize > 0) ? (SceUInt32)hintSize : (SceUInt32)rd;
	if (ParseJpegDimensions(probeBuf, (SceUInt32)rd,
				outHeader.thumbWidth, outHeader.thumbHeight)) {
		outHeader.isJpeg = true;
		outHeader.valid = true;
		return true;
	}
	if (ParsePngDimensions(probeBuf, (SceUInt32)rd,
			       outHeader.thumbWidth, outHeader.thumbHeight)) {
		outHeader.isPng = true;
		outHeader.valid = true;
		return true;
	}
	return false;
}

intrusive_ptr<graph::Surface> VideoMgvHeaderParser::DecodeEmbeddedThumb(
	const string &filePath, const VideoMgvThumbHeader &header)
{
	if (!header.valid || header.isProtected || header.dataSize == 0 ||
	    header.dataSize > 2 * 1024 * 1024) {
		return intrusive_ptr<graph::Surface>();
	}
	string resolved = VideoQueryBuilder::ResolveVideoMountPath(filePath, "video0:");
	SceInt32 err = 0;
	common::SharedPtr<File> fp = LocalFile::Open(resolved.c_str(), 1, 0, &err);
	if (fp.get() == NULL || err < 0)
		return intrusive_ptr<graph::Surface>();
	if (header.dataOffset > 0)
		fp->Seek((int64_t)header.dataOffset, 0);
	vector<SceUInt8> raw;
	raw.resize(header.dataSize);
	SceInt32 rd = fp->Read(&raw[0], header.dataSize);
	if (rd <= 0)
		return intrusive_ptr<graph::Surface>();
	graph::Surface::LoadOption opt;
	return graph::Surface::Load(NULL, &raw[0], (SceInt64)rd, &opt);
}

VideoListVisualizer::VideoListVisualizer(Plugin *plugin, VideoDBManager *dbManager,
					 common::JobSlots *thumbSlots)
	: FileListVisualizer()
	, m_dbManager(dbManager)
	, m_thumbSlots(thumbSlots)
	, m_actionCb(NULL)
	, m_actionUserData(NULL)
{
	m_plugin = plugin;
}

VideoListVisualizer::~VideoListVisualizer()
{
}

bool VideoListVisualizer::IsInherit(const char *typeName) const
{
	if (typeName != NULL && sce_paf_strcmp(typeName, TypeName()) == 0)
		return true;
	return FileListVisualizer::IsInherit(typeName);
}

const char *VideoListVisualizer::GetTypeName(void) const
{
	return TypeName();
}

void VideoListVisualizer::SetActionCallback(VideoItemActionCallback cb, void *userData)
{
	m_actionCb = cb;
	m_actionUserData = userData;
}

void VideoListVisualizer::OnListRowDecide(SceInt32 eventId, ui::Handler *handler,
					  ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	VideoListRowClick *click = (VideoListRowClick *)userData;
	if (click != NULL && click->callback != NULL)
		click->callback(click->itemId, click->index, click->userData);
}

ui::ListItem *VideoListVisualizer::CreateListItem(ui::Widget *parent, SceUInt32 index)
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

void VideoListVisualizer::BindAlbumEntry(ui::Widget *cell, const VideoAlbumEntry &album,
					 SceUInt32 index, SceInt32 systemParentalLevel)
{
	if (cell == NULL)
		return;
	SetRootWidget(cell);
	wstring titleWide;
	common::Utf8ToUtf16(album.title, &titleWide, 8);
	SetItemText(IDParam("filelist_widget_video_list_button"), titleWide, 0);
	wstring countWide = VideoMetadataFormatter::FormatCountTitle(album.itemCount, false);
	SetItemText(IDParam("filelist_widget_video_list_number_label"), countWide, 0);

	ui::Widget *btn = cell->FindChild(IDParam("filelist_widget_video_list_button"), 0);
	if (btn != NULL) {
		intrusive_ptr<graph::Surface> cover =
			VideoCategoryBatchCounter::LoadAlbumCoverSurface(
				m_plugin, m_dbManager, album.listId,
				systemParentalLevel);
		if (cover.get() != NULL)
			btn->SetTexture(cover);
		if (m_actionCb != NULL) {
			VideoListRowClick *click = new VideoListRowClick();
			if (click != NULL) {
				click->itemId = album.listId;
				click->index = index;
				click->callback = m_actionCb;
				click->userData = m_actionUserData;
				btn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
					new ui::EventCBListener(OnListRowDecide, click),
					false);
			}
		}
	}
}

void VideoListVisualizer::BindExtendedVideoRow(ui::Widget *cell,
					       const VideoExtendedRecord &record,
					       SceUInt32 index, SceInt64 nowTime,
					       const VideoParentalGate &gate)
{
	if (cell == NULL)
		return;
	SetRootWidget(cell);

	VideoExpireDisplayInfo expInfo;
	VideoExpireBannerController::EvaluateRentalStatus(
		m_plugin, record.startTime, record.expireTime, nowTime, expInfo);
	VideoExpireBannerController::ApplyExpireVisuals(m_plugin, cell, expInfo);

	SceInt32 denyReason = 0;
	bool playable = gate.IsRecordPlayable(record, nowTime, denyReason);
	gate.ApplyLockOverlay(m_plugin, cell, denyReason == 2);

	wstring titleWide;
	common::Utf8ToUtf16(record.title, &titleWide, 8);
	SetItemText(IDParam("filelist_widget_video_item_title_label"), titleWide, 0);
	wstring durWide = VideoContentDetailLoader::FormatCompactDuration(record.duration);
	SetItemText(IDParam("filelist_widget_video_item_date_label"), durWide, 0);

	if (playable && !record.iconPath.empty()) {
		VideoMgvThumbHeader hdr;
		if (VideoMgvHeaderParser::ProbeThumbnailHeader(
			    record.iconPath, record.iconOffset, record.iconSize,
			    record.iconProtect, hdr)) {
			intrusive_ptr<graph::Surface> surf =
				VideoMgvHeaderParser::DecodeEmbeddedThumb(
					record.iconPath, hdr);
			if (surf.get() != NULL) {
				ui::Widget *btn = cell->FindChild(
					IDParam("filelist_widget_video_item_button"), 0);
				if (btn != NULL)
					btn->SetTexture(surf);
			}
		}
	}

	ui::Widget *btn = cell->FindChild(IDParam("filelist_widget_video_item_button"), 0);
	if (btn != NULL && playable && expInfo.selectable && m_actionCb != NULL) {
		VideoListRowClick *click = new VideoListRowClick();
		if (click != NULL) {
			click->itemId = record.mrid;
			click->index = index;
			click->callback = m_actionCb;
			click->userData = m_actionUserData;
			btn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(OnListRowDecide, click), false);
		}
	}
}
