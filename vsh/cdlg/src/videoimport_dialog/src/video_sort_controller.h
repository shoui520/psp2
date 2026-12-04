/*
 * SceVideoImportDialogPlugin: Query/sort descriptor table (0x8100D48E),
 * sort/filter preference controller, title-ID filter matcher, and
 * header/empty-state chrome updater.
 */
#ifndef VIDEOIMPORT_VIDEO_SORT_CONTROLLER_H
#define VIDEOIMPORT_VIDEO_SORT_CONTROLLER_H

#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <widget/core/widget.h>
#include "video_db.h"
#include "video_album_views.h"

struct VideoSortOptionSpec {
	VideoSortOrder sortOrder;
	const char *resourceKey;
	const char *fallbackAscii;
	const char *sqlOrderClause;
	bool supportsIndexBar;
};

struct VideoCategorySpec {
	VideoCategoryKind kind;
	const char *listTypeKey;
	const char *titleMsgKey;
	const char *fallbackTitle;
	const char *iconTextureKey;
	SceUInt32 visibilityBit;
	bool isAlbumGroup;
};

class VideoSortController {
public:
	VideoSortController(paf::Plugin *plugin);
	~VideoSortController();

	SceInt32 BuildSortMenuForView(SceInt32 viewKind,
				      paf::vector<VideoSortOrder> &outOrders,
				      paf::vector<paf::wstring> &outLabels) const;
	void SetActiveSort(SceInt32 viewKind, VideoSortOrder order);
	VideoSortOrder GetActiveSort(SceInt32 viewKind) const;
	bool IsIndexBarSupportedForSort(VideoSortOrder order) const;
	void SetAllowedTitleIds(const paf::vector<paf::string> &titleIds);
	bool MatchesTitleIdFilter(const VideoRecordInfo &record) const;
	void FilterRecordsInPlace(paf::vector<VideoRecordInfo> &records) const;
	void UpdateViewHeaderChrome(paf::ui::Widget *sceneRoot,
				    const paf::wstring &title,
				    SceInt32 itemCount,
				    bool canGoBack, bool canSort) const;

	static SceUInt32 GetSortOptionTable(const VideoSortOptionSpec **outTable);
	static SceUInt32 GetCategorySpecTable(const VideoCategorySpec **outTable);
	static const VideoCategorySpec *FindCategorySpec(VideoCategoryKind kind);

private:
	paf::Plugin *m_plugin;
	VideoSortOrder m_sortPerView[4];
	paf::vector<paf::string> m_allowedTitleIds;
};

#endif
