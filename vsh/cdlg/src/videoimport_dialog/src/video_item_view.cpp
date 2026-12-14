/*
 * SceVideoImportDialogPlugin: VideoItemView implementation (0x81007848..0x810088BF).
 */
#include <stddef.h>
#include <scetypes.h>
#include <widget/w_button.h>
#include <widget/w_list_item.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "filelist/db_manager.h"
#include "video_item_view.h"

using namespace paf;
using namespace filelist;
using namespace videoimport;

static const char kVideoItemViewTypeName[] = "video_item_view";

static const int32_t kEventButtonDecide = 0x10000008;
static const int32_t kEventButtonLongPress = 0x10000007;
static const SceInt32 kParentalRestrictError = (-2146415343); /* 0x80104D11 */
static const uint32_t kParentalRestrictMsgHash = 0x0305CB59u;

SceInt32 VideoItemView::s_sortOrder = VIDEO_SORT_TITLE_ASC;
SceInt32 VideoItemView::s_parentalLevel = 0;

const char *VideoItemView::TypeName()
{
	return kVideoItemViewTypeName;
}

/* 0x81007848 */
bool VideoItemView::IsInherit(const char *type) const
{
	if (type == kVideoItemViewTypeName)
		return true;
	return VideoListBase::IsInherit(type);
}

/* 0x81007860 */
const char *VideoItemView::GetTypeName() const
{
	return kVideoItemViewTypeName;
}

/* 0x8100786C */
VideoItemView::VideoItemView(Plugin *plugin)
	: VideoListBase(plugin),
	  m_queryParam(),
	  m_cellSource(NULL)
{
	m_layout.generateMargin = math::v2(128.0f, 128.0f);
}

/* 0x810078B8 / 0x810078E4 */
VideoItemView::~VideoItemView()
{
}

/* 0x81007914 */
void VideoItemView::SetQueryParam(const VideoCellSourceParam &param)
{
	m_queryParam = param;
	m_queryParam.m_sortOrder = s_sortOrder;
}

/* 0x81007948 */
intrusive_ptr<ui::filelist::SegmentSource> VideoItemView::CreateSegmentSource(ui::Widget *parent)
{
	(void)parent;
	intrusive_ptr<DBConnectionHolder> connHolder(
		new DBConnectionHolder(DBManager::GetConnection(0)));
	intrusive_ptr<BasicSegmentSource> segSource(new BasicSegmentSource());

	VideoItemVisualizerFactoryParam visParam(
		m_plugin, m_queryParam.m_queryType, string(""),
		VisualizerUpdatedCB, this, true, true);

	common::SharedPtr<DBVisualizerFactory> factory(new VideoItemVisualizerFactory(visParam));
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

	cellSource->SetRefreshMode(0);
	cellSource->SetAutoRefreshDisabled(true);
	cellSource->SetCountCallback(CountChangedCB, this);
	cellSource->SetQuery(connHolder, m_queryParam);
	m_cellSource = cellSource.get();

	return intrusive_ptr<ui::filelist::SegmentSource>(segSource.get());
}

/* 0x81007C90 */
void VideoItemView::UpdateCheckBoxes(ui::FileList *fileList)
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

/* 0x81007E04 */
void VideoItemView::VisualizerUpdatedCB(DBVisualizer *visualizer, void *userdata)
{
	if (userdata != NULL)
		static_cast<VideoItemView *>(userdata)->OnVisualizerUpdated(visualizer, userdata);
}

/* 0x81007E18 */
void VideoItemView::ItemDecideCB(int32_t type, ui::Handler *handler,
				 ui::Event *event, void *userdata)
{
	if (userdata != NULL)
		static_cast<VideoItemView *>(userdata)->OnItemDecide(type, handler, event);
}

/* 0x81007E34 */
void VideoItemView::ItemLongPressCB(int32_t type, ui::Handler *handler,
				    ui::Event *event, void *userdata)
{
	if (userdata != NULL)
		static_cast<VideoItemView *>(userdata)->OnItemLongPress(type, handler, event);
}

/* 0x81007E50 */
void VideoItemView::CountChangedCB(DBCellSource *source, SceInt32 count, void *userdata)
{
	if (userdata != NULL)
		static_cast<VideoItemView *>(userdata)->OnCountChanged(source, count);
}

/* 0x81007E66 */
void VideoItemView::ContentInfoDecideCB(int32_t type, ui::Handler *handler,
					ui::Event *event, void *userdata)
{
	if (userdata != NULL)
		static_cast<VideoItemView *>(userdata)->OnContentInfoDecide(type, handler, event);
}

/* 0x81007E82 */
void VideoItemView::OnVisualizerUpdated(DBVisualizer *visualizer, void *userdata)
{
	IDParam itemBtnId(string("filelist_widget_video_item_button"));
	visualizer->AddChildEventCallback(itemBtnId, kEventButtonDecide, ItemDecideCB, userdata);

	IDParam infoBtnId(string("filelist_show_content_information"));
	visualizer->AddChildEventCallback(infoBtnId, kEventButtonDecide, ContentInfoDecideCB, userdata);

	ui::ListItem *item = visualizer->GetListItem();
	ui::Widget *btnWidget = item->FindChild(itemBtnId, 0);
	if (btnWidget != NULL && btnWidget->IsInherit(ui::Button::TypeName())) {
		ui::Button *btn = static_cast<ui::Button *>(btnWidget);
		btn->ui::ButtonBase::EnableLongPressTextAutoScroll(5000);
	}

	visualizer->AddChildEventCallback(itemBtnId, kEventButtonLongPress, ItemLongPressCB, userdata);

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

/* 0x810082DC */
void VideoItemView::OnItemDecide(int32_t type, ui::Handler *handler, ui::Event *event)
{
	(void)type;
	(void)event;
	ui::ListItem *item = ui::ListItem::GetListItem(static_cast<ui::Widget *>(handler));
	intrusive_ptr<ui::filelist::Visualizer> baseVis = ui::filelist::GetVisualizer(item);
	VideoItemVisualizer *vis = NULL;
	if (baseVis.get() != NULL && baseVis->IsInherit(VideoItemVisualizer::TypeName()))
		vis = static_cast<VideoItemVisualizer *>(baseVis.get());

	intrusive_ptr<DBRecordAccessor> acc = vis->m_recordAccessor;
	intrusive_ptr<DBResultIterator> iter = acc->m_iterator;
	(void)ui::filelist::GetCellID(item);
	(void)item->GetSegmentIndex();
	(void)item->GetCellIndex();
	PlaySelectSE();

	intrusive_ptr<BasicSelectionManager> sel = m_selection;
	if (IsMultiSelect()) {
		if (sel.get() != NULL && sel->IsSelecting() && acc.get() != NULL) {
			SceInt32 nextState = (sel->GetSelectState(acc->m_id) == 0) ? 1 : 0;
			CheckBoxStateParam cbParam;
			vis->SetCheckBoxState(nextState, cbParam);
		}
		return;
	}

	SceInt32 itemParentalLevel = static_cast<SceInt32>(acc->GetInt64("parental_level", 0));
	if (itemParentalLevel != 0 && s_parentalLevel != 0 && itemParentalLevel > s_parentalLevel) {
		const wchar_t *msg = m_plugin->GetString(IDParam(kParentalRestrictMsgHash));
		wstring msgText(msg != NULL ? msg : L"");

		CommonGuiMessageDialogParam dlgParam;
		dlgParam.title.format = msgText;
		dlgParam.defaultButton = 0;
		dlgParam.cancelButton = 1;
		dlgParam.messageId = kParentalRestrictMsgHash;
		dlgParam.type = kParentalRestrictError;
		SceCommonGuiDialog_20B141F1(&dlgParam);
		return;
	}

	if (sel.get() != NULL && acc.get() != NULL) {
		sel->BeginSelect();
		sel->Select(acc->m_id);
	}

	VideoItemEvent ev;
	ev.visualizer = vis;
	ev.flags = 0;
	Notify(0, &ev);
}

/* 0x81008690 */
void VideoItemView::OnItemLongPress(int32_t type, ui::Handler *handler, ui::Event *event)
{
	(void)type;
	(void)event;
	ui::ListItem *item = ui::ListItem::GetListItem(static_cast<ui::Widget *>(handler));
	(void)ui::filelist::GetCellID(item);
	(void)item->GetSegmentIndex();
	(void)item->GetCellIndex();
	Notify(2, NULL);
}

/* 0x810086B8 */
void VideoItemView::OnCheckChanged(DBVisualizer *visualizer, bool checked)
{
	VideoItemVisualizer *vis = NULL;
	if (visualizer != NULL && visualizer->IsInherit(VideoItemVisualizer::TypeName()))
		vis = static_cast<VideoItemVisualizer *>(visualizer);

	intrusive_ptr<DBRecordAccessor> acc = visualizer->m_recordAccessor;
	if (acc.get() == NULL)
		return;

	intrusive_ptr<BasicSelectionManager> sel = m_selection;
	if (checked)
		sel->Select(acc->m_id);
	else
		sel->Deselect(acc->m_id);

	VideoItemEvent ev;
	ev.visualizer = vis;
	ev.flags = 0;
	Notify(1, &ev);
}

/* 0x8100875E */
void VideoItemView::OnCountChanged(DBCellSource *source, SceInt32 count)
{
	(void)source;
	if (count != 0)
		HideEmptyInfo();
	else
		ShowEmptyInfo();

	VideoItemCountEvent ev;
	ev.segmentIndex = -1;
	ev.cellIndex = -1;
	ev.visualizer = NULL;
	ev.count = count;
	ev.flags = 0;
	Notify(3, &ev);
}

/* 0x810087A4 */
void VideoItemView::OnSubQueryFinished()
{
}

/* 0x810087A6 */
void VideoItemView::OnContentInfoDecide(int32_t type, ui::Handler *handler, ui::Event *event)
{
	(void)type;
	(void)event;
	ui::ListItem *item = ui::ListItem::GetListItem(static_cast<ui::Widget *>(handler));
	intrusive_ptr<ui::filelist::Visualizer> baseVis = ui::filelist::GetVisualizer(item);
	VideoItemVisualizer *vis = NULL;
	if (baseVis.get() != NULL && baseVis->IsInherit(VideoItemVisualizer::TypeName()))
		vis = static_cast<VideoItemVisualizer *>(baseVis.get());

	PlaySelectSE();

	VideoItemEvent ev;
	ev.visualizer = vis;
	ev.flags = 0;
	Notify(4, &ev);
}

/* 0x81008818 */
void VideoItemView::SortOrderCB(SceInt32 sortOrder, void *userdata)
{
	if (userdata != NULL)
		static_cast<VideoItemView *>(userdata)->SetSortOrder(sortOrder);
}

/* 0x8100882C */
void VideoItemView::SetSortOrder(SceInt32 sortOrder)
{
	if (m_cellSource == NULL)
		return;

	s_sortOrder = sortOrder;
	m_queryParam.m_sortOrder = sortOrder;
	intrusive_ptr<DBConnectionHolder> connHolder(
		new DBConnectionHolder(DBManager::GetConnection(0)));
	m_cellSource->SetQuery(connHolder, m_queryParam);
}
