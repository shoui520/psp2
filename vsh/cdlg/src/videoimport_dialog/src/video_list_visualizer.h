/*
 * SceVideoImportDialogPlugin: video_list_visualizer (0x81016DCA / 0x8101CEA0),
 * rental expiration banner controller (0x81017B2E), parental control gate,
 * and MGV embedded thumbnail parser (0x8101AB78).
 */
#ifndef VIDEOIMPORT_VIDEO_LIST_VISUALIZER_H
#define VIDEOIMPORT_VIDEO_LIST_VISUALIZER_H

#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <common/job_slots.h>
#include <graphics/surface/surface.h>
#include <widget/core/widget.h>
#include <widget/w_list_item.h>
#include "../../savedata_dialog/filelist_view.h"
#include "video_db.h"
#include "video_content_view.h"
#include "video_views.h"

enum VideoExpireState {
	VIDEO_EXPIRE_NONE = 0,
	VIDEO_EXPIRE_NOT_STARTED,
	VIDEO_EXPIRE_VALID,
	VIDEO_EXPIRE_EXPIRING_SOON,
	VIDEO_EXPIRE_EXPIRED
};

struct VideoExpireDisplayInfo {
	VideoExpireState state;
	SceInt64 remainingSeconds;
	paf::wstring labelText;
	const char *badgeTextureKey;
	bool selectable;
};

struct VideoMgvThumbHeader {
	bool valid;
	bool isJpeg;
	bool isPng;
	bool isProtected;
	SceUInt32 dataOffset;
	SceUInt32 dataSize;
	SceUInt32 thumbWidth;
	SceUInt32 thumbHeight;
};

class VideoExpireBannerController {
public:
	static void EvaluateRentalStatus(paf::Plugin *plugin, SceInt64 startTime,
					 SceInt64 expireTime, SceInt64 nowTime,
					 VideoExpireDisplayInfo &outInfo);
	static void ApplyExpireVisuals(paf::Plugin *plugin, paf::ui::Widget *cell,
				       const VideoExpireDisplayInfo &info);
	static paf::wstring FormatRemainingDuration(SceInt64 remainingSeconds);
};

class VideoParentalGate {
public:
	VideoParentalGate();
	~VideoParentalGate();

	void SetSystemLevel(SceInt32 level) { m_systemLevel = level; }
	SceInt32 GetSystemLevel() const { return m_systemLevel; }
	bool IsContentLocked(SceInt32 contentParentalLevel) const;
	bool IsRecordPlayable(const VideoExtendedRecord &record, SceInt64 nowTime,
			      SceInt32 &outDenyReason) const;
	void ApplyLockOverlay(paf::Plugin *plugin, paf::ui::Widget *cell,
			      bool locked) const;
	SceInt32 ShowRestrictedPrompt(paf::Plugin *plugin,
				      void (*onClosed)(SceInt32, void *),
				      void *userData) const;

private:
	SceInt32 m_systemLevel;
};

class VideoMgvHeaderParser {
public:
	static bool ProbeThumbnailHeader(const paf::string &filePath,
					 SceInt32 hintOffset, SceInt32 hintSize,
					 SceInt32 iconProtect,
					 VideoMgvThumbHeader &outHeader);
	static bool ParseJpegDimensions(const SceUInt8 *bytes, SceUInt32 len,
					SceUInt32 &outWidth, SceUInt32 &outHeight);
	static bool ParsePngDimensions(const SceUInt8 *bytes, SceUInt32 len,
				       SceUInt32 &outWidth, SceUInt32 &outHeight);
	static paf::intrusive_ptr<paf::graph::Surface> DecodeEmbeddedThumb(
		const paf::string &filePath, const VideoMgvThumbHeader &header);
};

class VideoListVisualizer : public FileListVisualizer {
public:
	VideoListVisualizer(paf::Plugin *plugin, VideoDBManager *dbManager,
			    paf::common::JobSlots *thumbSlots);
	virtual ~VideoListVisualizer();

	virtual bool IsInherit(const char *typeName) const;
	virtual const char *GetTypeName(void) const;

	paf::ui::ListItem *CreateListItem(paf::ui::Widget *parent, SceUInt32 index);
	void BindAlbumEntry(paf::ui::Widget *cell, const VideoAlbumEntry &album,
			    SceUInt32 index, SceInt32 systemParentalLevel);
	void BindExtendedVideoRow(paf::ui::Widget *cell,
				  const VideoExtendedRecord &record,
				  SceUInt32 index, SceInt64 nowTime,
				  const VideoParentalGate &gate);
	void SetActionCallback(VideoItemActionCallback cb, void *userData);

	static const char *TypeName() { return "video_list_visualizer"; }

private:
	static void OnListRowDecide(SceInt32 eventId, paf::ui::Handler *handler,
				    paf::ui::Event *ev, void *userData);

	VideoDBManager *m_dbManager;
	paf::common::JobSlots *m_thumbSlots;
	VideoItemActionCallback m_actionCb;
	void *m_actionUserData;
};

#endif
