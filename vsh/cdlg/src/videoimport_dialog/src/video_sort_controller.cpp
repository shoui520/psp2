/*
 * SceVideoImportDialogPlugin: Query/sort descriptor table (0x8100D48E),
 * sort/filter preference controller, title-ID filter matcher, and
 * header/empty-state chrome updater.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include <versatileparam/idparam.h>
#include "video_list_view.h"
#include "video_sort_controller.h"

using namespace paf;

static const VideoSortOptionSpec kVideoSortSpecs[6] = {
	{
		VIDEO_SORT_TITLE_ASC,
		"msg_sort_title_asc",
		"Title (A-Z)",
		" ORDER BY title_for_sort ASC",
		true
	},
	{
		VIDEO_SORT_TITLE_DESC,
		"msg_sort_title_desc",
		"Title (Z-A)",
		" ORDER BY title_for_sort DESC",
		true
	},
	{
		VIDEO_SORT_CREATED_TIME_ASC,
		"msg_sort_date_oldest",
		"Date (Oldest)",
		" ORDER BY created_time_for_sort ASC",
		false
	},
	{
		VIDEO_SORT_CREATED_TIME_DESC,
		"msg_sort_date_newest",
		"Date (Newest)",
		" ORDER BY created_time_for_sort DESC",
		false
	},
	{
		VIDEO_SORT_SIZE_ASC,
		"msg_sort_size_smallest",
		"Size (Smallest)",
		" ORDER BY size ASC",
		false
	},
	{
		VIDEO_SORT_SIZE_DESC,
		"msg_sort_size_largest",
		"Size (Largest)",
		" ORDER BY size DESC",
		false
	}
};

static const VideoCategorySpec kVideoCategorySpecs[5] = {
	{
		VIDEO_CATEGORY_ALL,
		"2",
		"msg_all",
		"All",
		"filelist_texture_video_list_default",
		0x01u,
		false
	},
	{
		VIDEO_CATEGORY_ALBUM,
		"ALBUM",
		"msg_albums",
		"Albums",
		"videoplayer_texture_folders_albums",
		0x02u,
		true
	},
	{
		VIDEO_CATEGORY_PLAYLIST,
		"PLAYLIST",
		"msg_playlists",
		"Playlists",
		"videoplayer_texture_folders_albums",
		0x04u,
		true
	},
	{
		VIDEO_CATEGORY_RENTAL,
		"RENTAL",
		"msg_rentals",
		"Rentals",
		"videoplayer_texture_expire_valid",
		0x08u,
		false
	},
	{
		VIDEO_CATEGORY_MGV,
		"MGV",
		"msg_mgv_videos",
		"Protected Videos",
		"filelist_texture_video_item_default",
		0x10u,
		false
	}
};

VideoSortController::VideoSortController(Plugin *plugin)
	: m_plugin(plugin)
	, m_allowedTitleIds()
{
	m_sortPerView[0] = VIDEO_SORT_TITLE_ASC;
	m_sortPerView[1] = VIDEO_SORT_TITLE_ASC;
	m_sortPerView[2] = VIDEO_SORT_CREATED_TIME_DESC;
	m_sortPerView[3] = VIDEO_SORT_TITLE_ASC;
}

VideoSortController::~VideoSortController()
{
}

SceUInt32 VideoSortController::GetSortOptionTable(const VideoSortOptionSpec **outTable)
{
	if (outTable != NULL)
		*outTable = kVideoSortSpecs;
	return (SceUInt32)(sizeof(kVideoSortSpecs) / sizeof(kVideoSortSpecs[0]));
}

SceUInt32 VideoSortController::GetCategorySpecTable(const VideoCategorySpec **outTable)
{
	if (outTable != NULL)
		*outTable = kVideoCategorySpecs;
	return (SceUInt32)(sizeof(kVideoCategorySpecs) / sizeof(kVideoCategorySpecs[0]));
}

const VideoCategorySpec *VideoSortController::FindCategorySpec(VideoCategoryKind kind)
{
	SceUInt32 n = (SceUInt32)(sizeof(kVideoCategorySpecs) / sizeof(kVideoCategorySpecs[0]));
	for (SceUInt32 i = 0; i < n; ++i) {
		if (kVideoCategorySpecs[i].kind == kind)
			return &kVideoCategorySpecs[i];
	}
	return &kVideoCategorySpecs[0];
}

SceInt32 VideoSortController::BuildSortMenuForView(SceInt32 viewKind,
						   vector<VideoSortOrder> &outOrders,
						   vector<wstring> &outLabels) const
{
	outOrders.clear();
	outLabels.clear();
	SceUInt32 count = (viewKind == VIDEO_VIEW_LIST) ? 2u : 6u;
	for (SceUInt32 i = 0; i < count; ++i) {
		outOrders.push_back(kVideoSortSpecs[i].sortOrder);
		wstring label;
		if (m_plugin != NULL) {
			const wchar_t *res = m_plugin->GetString(
				IDParam(kVideoSortSpecs[i].resourceKey));
			if (res != NULL && res[0] != 0)
				label = wstring(res, sce_paf_wcslen(res));
		}
		if (label.empty()) {
			common::Utf8ToUtf16(string(kVideoSortSpecs[i].fallbackAscii),
					    &label, 8);
		}
		outLabels.push_back(label);
	}
	return SCE_OK;
}

void VideoSortController::SetActiveSort(SceInt32 viewKind, VideoSortOrder order)
{
	if (viewKind < 0 || viewKind >= 4)
		viewKind = 0;
	m_sortPerView[viewKind] = order;
}

VideoSortOrder VideoSortController::GetActiveSort(SceInt32 viewKind) const
{
	if (viewKind < 0 || viewKind >= 4)
		viewKind = 0;
	return m_sortPerView[viewKind];
}

bool VideoSortController::IsIndexBarSupportedForSort(VideoSortOrder order) const
{
	SceUInt32 n = (SceUInt32)(sizeof(kVideoSortSpecs) / sizeof(kVideoSortSpecs[0]));
	for (SceUInt32 i = 0; i < n; ++i) {
		if (kVideoSortSpecs[i].sortOrder == order)
			return kVideoSortSpecs[i].supportsIndexBar;
	}
	return false;
}

void VideoSortController::SetAllowedTitleIds(const vector<string> &titleIds)
{
	m_allowedTitleIds = titleIds;
}

bool VideoSortController::MatchesTitleIdFilter(const VideoRecordInfo &record) const
{
	if (m_allowedTitleIds.empty())
		return true;
	for (size_t i = 0; i < m_allowedTitleIds.size(); ++i) {
		if (sce_paf_strcmp(m_allowedTitleIds[i].c_str(),
				   record.appliTitleId.c_str()) == 0) {
			return true;
		}
	}
	return false;
}

void VideoSortController::FilterRecordsInPlace(vector<VideoRecordInfo> &records) const
{
	if (m_allowedTitleIds.empty())
		return;
	size_t i = 0;
	while (i < records.size()) {
		if (!MatchesTitleIdFilter(records[i]))
			records.erase(records.begin() + (ptrdiff_t)i);
		else
			++i;
	}
}

void VideoSortController::UpdateViewHeaderChrome(ui::Widget *sceneRoot,
						 const wstring &title,
						 SceInt32 itemCount,
						 bool canGoBack, bool canSort) const
{
	if (sceneRoot == NULL)
		return;
	ui::Widget *backBtn = sceneRoot->FindChild(IDParam("corner_button_back"), 0);
	if (backBtn != NULL)
		backBtn->SetMetaAlpha(canGoBack ? 1.0f : 0.0f);

	ui::Widget *sortBtn = sceneRoot->FindChild(IDParam("button_sort"), 0);
	if (sortBtn != NULL)
		sortBtn->SetMetaAlpha(canSort ? 1.0f : 0.0f);

	ui::Widget *titleW = sceneRoot->FindChild(
		IDParam("filelist_widget_video_item_title_label"), 0);
	if (titleW != NULL && !title.empty())
		titleW->SetString(title);

	ui::Widget *countW = sceneRoot->FindChild(
		IDParam("filelist_widget_video_list_number_label"), 0);
	if (countW != NULL && itemCount >= 0) {
		countW->SetString(VideoMetadataFormatter::FormatCountTitle(
			itemCount, false));
	}
}
