/*
 * ScePhotoImportDialogPlugin: PhotoMonthView, PhotoPlaylistGridView,
 * PhotoPlaylistView, PhotoScreenshotView, PhotoTopView, and PhotoYearView
 * (0x81007D8C..0x81008C4C).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include "filelist/db_manager.h"
#include "photo_icon_list_visualizer.h"
#include "photo_grid_view.h"
#include "photo_list_view.h"

using namespace paf;
using namespace filelist;
using namespace photoimport;

static const char kPhotoMonthViewTypeName[] = "photo_month_view";
static const char kPhotoPlaylistGridViewTypeName[] = "photo_playlist_grid_view";
static const char kPhotoPlaylistViewTypeName[] = "photo_playlist_view";
static const char kPhotoScreenshotViewTypeName[] = "photo_screenshot_view";
static const char kPhotoTopViewTypeName[] = "photo_top_view";
static const char kPhotoYearViewTypeName[] = "photo_year_view";

/* ===== PhotoMonthView ===== */

const char *PhotoMonthView::TypeName()
{
	return kPhotoMonthViewTypeName;
}

/* 0x81007D8C */
bool PhotoMonthView::IsInherit(const char *type) const
{
	if (type == kPhotoMonthViewTypeName)
		return true;
	return PhotoListView::IsInherit(type);
}

/* 0x81007DA4 */
const char *PhotoMonthView::GetTypeName() const
{
	return kPhotoMonthViewTypeName;
}

/* 0x81007DB0 */
PhotoMonthView::PhotoMonthView(Plugin *plugin)
	: PhotoListView(plugin)
{
	SetQueryType(PHOTO_QUERY_MONTHS, PHOTO_SORT_CREATED_TIME_ASC);
}

/* 0x81007DD4 / 0x81007DF0 */
PhotoMonthView::~PhotoMonthView()
{
}

/* 0x81007E10 */
void PhotoMonthView::OnCountChanged(DBCellSource *source, SceInt32 count)
{
	if (count > 0)
		FocusCell(0, count - 1);
	PhotoListView::OnCountChanged(source, count);
}

/* ===== PhotoPlaylistGridView ===== */

const char *PhotoPlaylistGridView::TypeName()
{
	return kPhotoPlaylistGridViewTypeName;
}

/* 0x81007E3C */
bool PhotoPlaylistGridView::IsInherit(const char *type) const
{
	if (type == kPhotoPlaylistGridViewTypeName)
		return true;
	return PhotoGridView::IsInherit(type);
}

/* 0x81007E54 */
const char *PhotoPlaylistGridView::GetTypeName() const
{
	return kPhotoPlaylistGridViewTypeName;
}

/* 0x81007E60 */
PhotoPlaylistGridView::PhotoPlaylistGridView(Plugin *plugin)
	: PhotoGridView(plugin),
	  m_listId(-1)
{
}

/* 0x81007E88 / 0x81007EA4 */
PhotoPlaylistGridView::~PhotoPlaylistGridView()
{
}

/* 0x81007EC4 */
void PhotoPlaylistGridView::SetListId(SceInt64 listId)
{
	m_listId = listId;
	string listIdStr;
	if (listId == -1) {
		listIdStr = "";
	} else {
		char buf[64];
		sce_paf_snprintf(buf, sizeof(buf), "%lld", listId);
		listIdStr = buf;
	}

	PhotoCellSourceParam param(PHOTO_QUERY_ALBUM_ITEMS, PHOTO_SORT_TITLE_ASC);
	m_queryParam = param;
	m_queryParam.m_listId = listIdStr;
}

/* ===== PhotoPlaylistView ===== */

const char *PhotoPlaylistView::TypeName()
{
	return kPhotoPlaylistViewTypeName;
}

/* 0x81008128 */
bool PhotoPlaylistView::IsInherit(const char *type) const
{
	if (type == kPhotoPlaylistViewTypeName)
		return true;
	return PhotoListView::IsInherit(type);
}

/* 0x81008140 */
const char *PhotoPlaylistView::GetTypeName() const
{
	return kPhotoPlaylistViewTypeName;
}

/* 0x8100814C */
PhotoPlaylistView::PhotoPlaylistView(Plugin *plugin)
	: PhotoListView(plugin)
{
	SetQueryType(PHOTO_QUERY_ALBUMS, PHOTO_SORT_TITLE_ASC);
}

/* 0x81008170 / 0x8100818C */
PhotoPlaylistView::~PhotoPlaylistView()
{
}

/* ===== PhotoScreenshotView ===== */

const char *PhotoScreenshotView::TypeName()
{
	return kPhotoScreenshotViewTypeName;
}

/* 0x810081AC */
bool PhotoScreenshotView::IsInherit(const char *type) const
{
	if (type == kPhotoScreenshotViewTypeName)
		return true;
	return PhotoListView::IsInherit(type);
}

/* 0x810081C4 */
const char *PhotoScreenshotView::GetTypeName() const
{
	return kPhotoScreenshotViewTypeName;
}

/* 0x810081D0 */
PhotoScreenshotView::PhotoScreenshotView(Plugin *plugin)
	: PhotoListView(plugin)
{
	SetQueryType(PHOTO_QUERY_SCREENSHOT_GROUPS, PHOTO_SORT_APPLI_TITLE_ASC);
}

/* 0x810081F4 / 0x81008210 */
PhotoScreenshotView::~PhotoScreenshotView()
{
}

/* ===== PhotoTopView ===== */

const char *PhotoTopView::TypeName()
{
	return kPhotoTopViewTypeName;
}

/* 0x81008230 */
bool PhotoTopView::IsInherit(const char *type) const
{
	if (type == kPhotoTopViewTypeName)
		return true;
	return PhotoListView::IsInherit(type);
}

/* 0x81008248 */
const char *PhotoTopView::GetTypeName() const
{
	return kPhotoTopViewTypeName;
}

/* 0x81008254 */
PhotoTopView::PhotoTopView(Plugin *plugin)
	: PhotoListView(plugin),
	  m_pendingSegments(0),
	  m_totalCount(0),
	  m_categoryMask(0)
{
}

/* 0x8100827C / 0x81008298 */
PhotoTopView::~PhotoTopView()
{
}

/* 0x810082B8 */
void PhotoTopView::EnableCategory(SceInt32 categoryIndex)
{
	m_categoryMask |= (1u << categoryIndex);
}

struct TopCategoryDesc {
	SceInt32 categoryBit;
	SceInt32 queryType;
	IDParam msgId;
	SceInt32 sortOrder;
	IDParam iconId;
};

/* 0x810082CC */
intrusive_ptr<ui::filelist::SegmentSource> PhotoTopView::CreateSegmentSource(ui::Widget *parent)
{
	(void)parent;
	intrusive_ptr<DBConnectionHolder> connHolder(
		new DBConnectionHolder(DBManager::GetConnection(0)));
	intrusive_ptr<BasicSegmentSource> segSource(new BasicSegmentSource());

	TopCategoryDesc categories[6] = {
		{ 0, PHOTO_QUERY_ALL, IDParam((uint32_t)0x30272B9Du), PHOTO_SORT_CREATED_TIME_DESC,
		  IDParam((uint32_t)0x28E537A8u) },
		{ 1, PHOTO_QUERY_ALL, IDParam(string("msg_by_year")), PHOTO_SORT_CREATED_TIME_DESC,
		  IDParam(string("filelist_texture_photo_default")) },
		{ 2, PHOTO_QUERY_ALL, IDParam((uint32_t)0x6D110058u), PHOTO_SORT_CREATED_TIME_DESC,
		  IDParam((uint32_t)0xBC199D73u) },
		{ 3, PHOTO_QUERY_CAMERA_ALL, IDParam((uint32_t)0x98955B30u), PHOTO_SORT_CREATED_TIME_DESC,
		  IDParam((uint32_t)0x6456611Eu) },
		{ 4, PHOTO_QUERY_SCREENSHOT_ITEMS, IDParam((uint32_t)0x7189B694u), PHOTO_SORT_CREATED_TIME_DESC,
		  IDParam((uint32_t)0x6FE4D2C4u) },
		{ 5, PHOTO_QUERY_ALBUMS, IDParam((uint32_t)0x63E80E43u), PHOTO_SORT_NONE,
		  IDParam((uint32_t)0x4521E095u) }
	};

	for (SceUInt32 i = 0; i < 6; ++i) {
		if (((1u << categories[i].categoryBit) & m_categoryMask) != 0) {
			IDParam iconId = categories[i].iconId;
			PhotoListVisualizerParam visParam(
				m_plugin, categories[i].queryType, string(""),
				VisualizerUpdatedCB, this, NULL, NULL);
			visParam.fallbackMsgId = categories[i].msgId;
			visParam.templateId = IDParam(string("filelist_template_photo_list_small"));
			visParam.cellSize = s_topCellSize;

			common::SharedPtr<DBVisualizerFactory> factory(
				new PhotoIconListVisualizerFactory(visParam, iconId));
			intrusive_ptr<PhotoCellSource> cellSource(
				new PhotoCellSource(factory, CountChangedCB, NULL, this));

			ui::filelist::SegmentListAccessor::OptionParam opt;
			opt.m_layout_type = ui::ListView::LAYOUT_TYPE_LIST;
			opt.m_header = NULL;
			opt.m_header_size = math::v4(0.0f, 0.0f, 0.0f, 0.0f);
			opt.m_header_floating = false;
			opt.m_header_disappearance = true;
			opt.m_column_num = 0;
			opt.m_min_size = math::v2(0.0f, 0.0f);
			opt.m_joined = false;
			segSource->InsertSegment(i, intrusive_ptr<ui::filelist::CellSource>(cellSource.get()), opt);

			PhotoCellSourceParam qparam(categories[i].queryType, categories[i].sortOrder);
			qparam.m_limit = 1;
			qparam.m_offset = 0;
			cellSource->SetRefreshMode(3);
			cellSource->SetPhotoQuery(connHolder, qparam);
			++m_pendingSegments;
		} else {
			intrusive_ptr<ui::filelist::CellSource> emptySource(new ui::filelist::CellSource());
			ui::filelist::SegmentListAccessor::OptionParam opt;
			opt.m_layout_type = ui::ListView::LAYOUT_TYPE_LIST;
			opt.m_header = NULL;
			opt.m_header_size = math::v4(0.0f, 0.0f, 0.0f, 0.0f);
			opt.m_header_floating = false;
			opt.m_header_disappearance = true;
			opt.m_column_num = 0;
			opt.m_min_size = math::v2(0.0f, 0.0f);
			opt.m_joined = false;
			segSource->InsertSegment(i, emptySource, opt);
		}
	}

	return intrusive_ptr<ui::filelist::SegmentSource>(segSource.get());
}

/* 0x81008B2E */
void PhotoTopView::OnCountChanged(DBCellSource *source, SceInt32 count)
{
	(void)source;
	--m_pendingSegments;
	m_totalCount += count;
	if (m_pendingSegments <= 0) {
		PhotoTopListEvent ev;
		ev.segmentIndex = -1;
		ev.cellIndex = -1;
		ev.visualizer = NULL;
		ev.count = m_totalCount;
		ev.flags = 0;
		ev.reserved = -1;
		NotifyListEvent(3, &ev);

		if (m_totalCount != 0)
			HideEmptyInfo();
		else
			ShowEmptyInfo();
	}
}

/* ===== PhotoYearView ===== */

const char *PhotoYearView::TypeName()
{
	return kPhotoYearViewTypeName;
}

/* 0x81008B9C */
bool PhotoYearView::IsInherit(const char *type) const
{
	if (type == kPhotoYearViewTypeName)
		return true;
	return PhotoListView::IsInherit(type);
}

/* 0x81008BB4 */
const char *PhotoYearView::GetTypeName() const
{
	return kPhotoYearViewTypeName;
}

/* 0x81008BC0 */
PhotoYearView::PhotoYearView(Plugin *plugin)
	: PhotoListView(plugin)
{
	SetQueryType(PHOTO_QUERY_YEARS, PHOTO_SORT_CREATED_TIME_ASC);
}

/* 0x81008BE4 / 0x81008C00 */
PhotoYearView::~PhotoYearView()
{
}

/* 0x81008C20 */
void PhotoYearView::OnCountChanged(DBCellSource *source, SceInt32 count)
{
	if (count > 0)
		FocusCell(0, count - 1);
	PhotoListView::OnCountChanged(source, count);
}
