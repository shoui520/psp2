/*
 * SceVideoImportDialogPlugin: VideoTopView implementation (0x8100B808..0x8100BF4B).
 */
#include <stddef.h>
#include <scetypes.h>
#include "filelist/db_manager.h"
#include "video_icon_list_visualizer.h"
#include "video_top_view.h"

using namespace paf;
using namespace filelist;
using namespace videoimport;

static const char kVideoTopViewTypeName[] = "video_top_view";

const math::v4 VideoTopView::s_topCellSize(80.0f, 80.0f, 0.0f, 0.0f);

const char *VideoTopView::TypeName()
{
	return kVideoTopViewTypeName;
}

/* 0x8100B808 */
bool VideoTopView::IsInherit(const char *type) const
{
	if (type == kVideoTopViewTypeName)
		return true;
	return VideoListView::IsInherit(type);
}

/* 0x8100B820 */
const char *VideoTopView::GetTypeName() const
{
	return kVideoTopViewTypeName;
}

/* 0x8100B82C */
VideoTopView::VideoTopView(Plugin *plugin)
	: VideoListView(plugin),
	  m_pendingSegments(0),
	  m_totalCount(0),
	  m_categoryMask(0),
	  m_queryType(VIDEO_QUERY_NON_DRM_VIDEOS),
	  m_titleIdFilters(NULL)
{
}

/* 0x8100B85C / 0x8100B878 */
VideoTopView::~VideoTopView()
{
}

/* 0x8100B898 */
void VideoTopView::EnableCategory(SceInt32 categoryIndex)
{
	m_categoryMask |= (1u << categoryIndex);
}

/* 0x8100B8AC */
void VideoTopView::SetQueryConfig(SceInt32 queryType, vector<string> *titleIdFilters)
{
	m_queryType = queryType;
	m_titleIdFilters = titleIdFilters;
}

struct VideoTopCategoryDesc {
	SceInt32 categoryBit;
	IDParam titleId;
	SceInt32 sortOrder;
	SceInt32 reserved;
	IDParam iconId;
};

/* 0x8100B8B6 */
intrusive_ptr<ui::filelist::SegmentSource> VideoTopView::CreateSegmentSource(ui::Widget *parent)
{
	(void)parent;
	intrusive_ptr<DBConnectionHolder> connHolder(
		new DBConnectionHolder(DBManager::GetConnection(0)));
	intrusive_ptr<BasicSegmentSource> segSource(new BasicSegmentSource());

	VideoTopCategoryDesc categories[2] = {
		{ 0, IDParam((uint32_t)0x6D110058u), VIDEO_SORT_TITLE_ASC, 0,
		  IDParam((uint32_t)0xC4B3444Eu) },
		{ 1, IDParam((uint32_t)0xEC7F98D1u), VIDEO_SORT_TITLE_ASC, 0,
		  IDParam((uint32_t)0x4521E095u) }
	};

	for (SceUInt32 i = 0; i < 2; ++i) {
		if (((1u << categories[i].categoryBit) & m_categoryMask) != 0) {
			IDParam iconId = categories[i].iconId;
			VideoListVisualizerFactoryParam visParam(
				m_plugin, m_queryType, 999, string(""),
				VisualizerUpdatedCB, this, NULL, NULL);
			visParam.templateId = IDParam(string("filelist_template_video_list"));
			visParam.cellSize = s_topCellSize;

			common::SharedPtr<DBVisualizerFactory> factory(
				new VideoIconListVisualizerFactory(visParam, categories[i].titleId, iconId));
			intrusive_ptr<VideoCellSource> cellSource(new VideoCellSource(factory));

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

			VideoCellSourceParam qparam;
			qparam.m_queryType = m_queryType;
			qparam.m_sortOrder = categories[i].sortOrder;
			qparam.m_limit = 1;
			qparam.m_titleIdFilters = m_titleIdFilters;
			cellSource->SetCountCallback(CountChangedCB, this);
			cellSource->SetRefreshMode(3);
			cellSource->SetQuery(connHolder, qparam);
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

/* 0x8100BEDC */
void VideoTopView::OnCountChanged(DBCellSource *source, SceInt32 count)
{
	(void)source;
	--m_pendingSegments;
	m_totalCount += count;
	if (m_pendingSegments <= 0) {
		VideoTopListEvent ev;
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
