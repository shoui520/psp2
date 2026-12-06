/*
 * SceVideoImportDialogPlugin: VideoListView implementation (0x810095F4..0x8100A357).
 */
#include <stddef.h>
#include <scetypes.h>
#include <widget/w_button.h>
#include <widget/w_list_item.h>
#include "filelist/db_manager.h"
#include "video_list_view.h"

using namespace paf;
using namespace filelist;
using namespace videoimport;

static const char kVideoListViewTypeName[] = "video_list_view";

static const int32_t kEventButtonDecide = 0x10000008;
static const int32_t kEventButtonLongPress = 0x10000007;

const char *VideoListView::TypeName()
{
	return kVideoListViewTypeName;
}

/* 0x810095F4 */
bool VideoListView::IsInherit(const char *type) const
{
	if (type == kVideoListViewTypeName)
		return true;
	return VideoListBase::IsInherit(type);
}

/* 0x8100960C */
const char *VideoListView::GetTypeName() const
{
	return kVideoListViewTypeName;
}

/* 0x81009618 / 0x81009658 */
__attribute__((noinline))
VideoListView::VideoListView(Plugin *plugin)
	: VideoListBase(plugin),
	  m_queryParam()
{
}

/* 0x81009698 / 0x810096C4 / 0x810096F4 */
__attribute__((noinline))
VideoListView::~VideoListView()
{
}

/* 0x81009720 */
void VideoListView::NotifyListEvent(int32_t event, void *arg)
{
	Notify(event, arg);
}

/* 0x8100972A */
void VideoListView::SetQueryParam(const VideoCellSourceParam &param)
{
	m_queryParam = param;
}

/* 0x81009750 */
intrusive_ptr<ui::filelist::SegmentSource> VideoListView::CreateSegmentSource(ui::Widget *parent)
{
	(void)parent;
	intrusive_ptr<DBConnectionHolder> connHolder(
		new DBConnectionHolder(DBManager::GetConnection(0)));
	intrusive_ptr<BasicSegmentSource> segSource(new BasicSegmentSource());

	VideoListVisualizerFactoryParam visParam(
		m_plugin, m_queryParam.m_queryType, 999, string(""),
		VisualizerUpdatedCB, this, CountUpdatedCB, this);

	common::SharedPtr<DBVisualizerFactory> factory(new VideoListVisualizerFactory(visParam));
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
	segSource->InsertSegment(0, intrusive_ptr<ui::filelist::CellSource>(cellSource.get()), opt);

	cellSource->SetCountCallback(CountChangedCB, this);
	cellSource->SetQuery(connHolder, m_queryParam);

	return intrusive_ptr<ui::filelist::SegmentSource>(segSource.get());
}

/* 0x81009AB2 */
void VideoListView::UpdateCheckBoxes(ui::FileList *fileList)
{
	intrusive_ptr<BasicSelectionManager> sel = m_selection;
	bool selecting = (sel.get() != NULL && sel->IsSelecting());
	SceInt32 num = fileList->GetGeneratedNum();

	for (SceInt32 i = 0; i < num; ++i) {
		ui::listview::ListPos pos = fileList->GetGeneratedPos(i);
		ui::ListItem *item = fileList->GetListItem(pos.m_segment, pos.m_cell);
		intrusive_ptr<ui::filelist::Visualizer> baseVis = ui::filelist::GetVisualizer(item);
		DBVisualizer *vis = NULL;
		if (baseVis.get() != NULL && baseVis->IsInherit(DBVisualizer::TypeName()))
			vis = static_cast<DBVisualizer *>(baseVis.get());

		SceInt32 state = -1;
		intrusive_ptr<DBRecordAccessor> acc = (vis != NULL) ? vis->m_recordAccessor : intrusive_ptr<DBRecordAccessor>();
		if (acc.get() != NULL && selecting)
			state = sel->GetSelectState(acc->m_id);

		if (vis != NULL) {
			CheckBoxStateParam cbParam;
			vis->SetCheckBoxState(state, cbParam);
		}
	}
}

/* 0x81009C26 */
void VideoListView::VisualizerUpdatedCB(DBVisualizer *visualizer, void *userdata)
{
	if (userdata != NULL)
		static_cast<VideoListView *>(userdata)->OnVisualizerUpdated(visualizer, userdata);
}

/* 0x81009C3A */
void VideoListView::ItemDecideCB(int32_t type, ui::Handler *handler,
				 ui::Event *event, void *userdata)
{
	if (userdata != NULL)
		static_cast<VideoListView *>(userdata)->OnItemDecide(type, handler, event);
}

/* 0x81009C56 */
void VideoListView::CountUpdatedCB(VideoListVisualizer *visualizer, void *userdata)
{
	if (userdata != NULL)
		static_cast<VideoListView *>(userdata)->OnCountUpdated(visualizer);
}

/* 0x81009C6A */
void VideoListView::ItemLongPressCB(int32_t type, ui::Handler *handler,
				    ui::Event *event, void *userdata)
{
	if (userdata != NULL)
		static_cast<VideoListView *>(userdata)->OnItemLongPress(type, handler, event);
}

/* 0x81009C86 */
void VideoListView::CountChangedCB(DBCellSource *source, SceInt32 count, void *userdata)
{
	if (userdata != NULL)
		static_cast<VideoListView *>(userdata)->OnCountChanged(source, count);
}

/* 0x81009C9C */
void VideoListView::OnVisualizerUpdated(DBVisualizer *visualizer, void *userdata)
{
	VideoListVisualizer *listVis = NULL;
	if (visualizer != NULL && visualizer->IsInherit(VideoListVisualizer::TypeName()))
		listVis = static_cast<VideoListVisualizer *>(visualizer);
	listVis->SetCountUpdatedCallback(CountUpdatedCB, userdata);

	IDParam btnId(string("filelist_widget_video_list_button"));
	visualizer->AddChildEventCallback(btnId, kEventButtonDecide, ItemDecideCB, userdata);

	ui::ListItem *item = visualizer->GetListItem();
	ui::Widget *btnWidget = item->FindChild(btnId, 0);
	if (btnWidget != NULL && btnWidget->IsInherit(ui::Button::TypeName())) {
		ui::Button *btn = static_cast<ui::Button *>(btnWidget);
		btn->ui::ButtonBase::EnableLongPressTextAutoScroll(5000);
	}

	visualizer->AddChildEventCallback(btnId, kEventButtonLongPress, ItemLongPressCB, userdata);

	intrusive_ptr<BasicSelectionManager> sel = m_selection;
	if (sel.get() != NULL && sel->IsSelecting()) {
		intrusive_ptr<DBRecordAccessor> acc = visualizer->m_recordAccessor;
		if (acc.get() != NULL) {
			SceInt32 state = sel->GetSelectState(acc->m_id);
			CheckBoxStateParam cbParam;
			visualizer->SetCheckBoxState(state, cbParam);
		}
	}
}

/* 0x8100A08E */
void VideoListView::OnItemDecide(int32_t type, ui::Handler *handler, ui::Event *event)
{
	(void)type;
	(void)event;
	PlaySelectSE();

	ui::ListItem *item = ui::ListItem::GetListItem(static_cast<ui::Widget *>(handler));
	intrusive_ptr<ui::filelist::Visualizer> baseVis = ui::filelist::GetVisualizer(item);
	VideoListVisualizer *vis = NULL;
	if (baseVis.get() != NULL && baseVis->IsInherit(VideoListVisualizer::TypeName()))
		vis = static_cast<VideoListVisualizer *>(baseVis.get());

	intrusive_ptr<DBRecordAccessor> acc = vis->m_recordAccessor;
	(void)ui::filelist::GetCellID(item);
	SceInt32 segIdx = item->GetSegmentIndex();
	SceInt32 cellIdx = item->GetCellIndex();
	intrusive_ptr<BasicSelectionManager> sel = m_selection;

	if (!IsMultiSelect()) {
		VideoListEvent ev;
		ev.segmentIndex = segIdx;
		ev.cellIndex = cellIdx;
		ev.visualizer = vis;
		ev.count = 0;
		ev.flags = 0;
		Notify(0, &ev);
		return;
	}

	if (sel.get() != NULL && sel->IsSelecting() && acc.get() != NULL) {
		SceInt32 nextState = (sel->GetSelectState(acc->m_id) == 0) ? 1 : 0;
		CheckBoxStateParam cbParam;
		vis->SetCheckBoxState(nextState, cbParam);
	}
}

/* 0x8100A22C */
void VideoListView::OnCountUpdated(VideoListVisualizer *visualizer)
{
	(void)visualizer;
}

/* 0x8100A22E */
void VideoListView::OnItemLongPress(int32_t type, ui::Handler *handler, ui::Event *event)
{
	(void)type;
	(void)event;
	ui::ListItem *item = ui::ListItem::GetListItem(static_cast<ui::Widget *>(handler));
	(void)ui::filelist::GetCellID(item);
	(void)item->GetSegmentIndex();
	(void)item->GetCellIndex();
	Notify(2, NULL);
}

/* 0x8100A256 */
void VideoListView::OnCheckChanged(DBVisualizer *visualizer, bool checked)
{
	VideoListVisualizer *vis = NULL;
	if (visualizer != NULL && visualizer->IsInherit(VideoListVisualizer::TypeName()))
		vis = static_cast<VideoListVisualizer *>(visualizer);

	intrusive_ptr<DBRecordAccessor> acc = visualizer->m_recordAccessor;
	if (acc.get() == NULL)
		return;

	intrusive_ptr<BasicSelectionManager> sel = m_selection;
	if (checked)
		sel->Select(acc->m_id);
	else
		sel->Deselect(acc->m_id);

	VideoListEvent ev;
	ev.segmentIndex = -1;
	ev.cellIndex = -1;
	ev.visualizer = vis;
	ev.count = 0;
	ev.flags = 0;
	Notify(1, &ev);
}

/* 0x8100A306 */
void VideoListView::OnCountChanged(DBCellSource *source, SceInt32 count)
{
	(void)source;
	if (count != 0)
		HideEmptyInfo();
	else
		ShowEmptyInfo();

	VideoListEvent ev;
	ev.segmentIndex = -1;
	ev.cellIndex = -1;
	ev.visualizer = NULL;
	ev.count = count;
	ev.flags = 0;
	Notify(3, &ev);
}
