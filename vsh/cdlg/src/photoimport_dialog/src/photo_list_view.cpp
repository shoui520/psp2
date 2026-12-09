/*
 * ScePhotoImportDialogPlugin: PhotoListView (0x8100A7DC..0x8100B8A3) and subclasses
 * PhotoMonthView, PhotoPlaylistView, PhotoScreenshotView, PhotoTopView, PhotoYearView.
 */
#include <stddef.h>
#include <scetypes.h>
#include <widget/w_button.h>
#include <widget/w_list_item.h>
#include "filelist/db_manager.h"
#include "photo_icon_list_visualizer.h"
#include "photo_list_view.h"

using namespace paf;
using namespace filelist;
using namespace photoimport;

static const char kPhotoListViewTypeName[] = "photo_list_view";

static const int32_t kEventButtonDecide = 0x10000008;
static const int32_t kEventButtonLongPress = 0x10000007;

const math::v4 PhotoListView::s_cellSize(0.0f, 90.0f, 0.0f, 0.0f);
const math::v4 PhotoTopView::s_topCellSize(80.0f, 80.0f, 0.0f, 0.0f);

/* ===== PhotoListView ===== */

const char *PhotoListView::TypeName()
{
	return kPhotoListViewTypeName;
}

/* 0x8100A7DC */
bool PhotoListView::IsInherit(const char *type) const
{
	if (type == kPhotoListViewTypeName)
		return true;
	return PhotoListBase::IsInherit(type);
}

/* 0x8100A7F4 */
const char *PhotoListView::GetTypeName() const
{
	return kPhotoListViewTypeName;
}

/* 0x8100A800 */
__attribute__((noinline))
PhotoListView::PhotoListView(Plugin *plugin)
	: PhotoListBase(plugin),
	  m_queryParam(0, 0)
{
}

/* 0x8100A824 / 0x8100A92A / 0x8100A93A */
__attribute__((noinline))
PhotoListView::~PhotoListView()
{
}

/* 0x8100A942 */
__attribute__((noinline))
void PhotoListView::NotifyListEvent(int32_t event, void *arg)
{
	Notify(event, arg);
}

/* 0x8100A94A */
__attribute__((noinline))
void PhotoListView::SetQueryType(SceInt32 queryType, SceInt32 sortOrder)
{
	m_queryParam.m_queryType = queryType;
	m_queryParam.m_sortOrder = sortOrder;
}

/* 0x8100A954 */
void PhotoListView::FocusCell(SceInt32 segmentIndex, SceInt32 cellIndex)
{
	ui::FileList *fileList = GetFileList();
	if (fileList == NULL)
		return;

	fileList->SetFocus(segmentIndex, cellIndex, ui::ListView::FOCUS_ALIGN_TYPE_HEAD, NULL);
	ui::ListItem *item = fileList->GetListItem(segmentIndex, cellIndex);
	if (item == NULL)
		return;

	if (item->FindChild(IDParam("filelist_widget_photo_list_button"), 0) != NULL &&
	    item->FindChild(IDParam("filelist_widget_photo_list_button"), 0)
		    ->IsInherit(ui::Button::TypeName())) {
		ui::Widget *btn = item->FindChild(IDParam("filelist_widget_photo_list_button"), 0);
		if (btn != NULL)
			ScePafWidget_EC6175D6(btn, true);
	}
}

/* 0x8100AB46 */
intrusive_ptr<ui::filelist::SegmentSource> PhotoListView::CreateSegmentSource(ui::Widget *parent)
{
	(void)parent;
	intrusive_ptr<DBConnectionHolder> connHolder(
		new DBConnectionHolder(DBManager::GetConnection(0)));
	intrusive_ptr<BasicSegmentSource> segSource(new BasicSegmentSource());

	PhotoListVisualizerParam visParam(
		m_plugin, m_queryParam.m_queryType, string(""),
		VisualizerUpdatedCB, this, NULL, NULL);
	visParam.cellSize = s_cellSize;
	visParam.thumbCache = m_thumbCache;

	common::SharedPtr<DBVisualizerFactory> factory(new PhotoListVisualizerFactory(visParam));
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
	segSource->InsertSegment(0, intrusive_ptr<ui::filelist::CellSource>(cellSource.get()), opt);

	PhotoCellSourceParam queryCopy = m_queryParam;
	cellSource->SetPhotoQuery(connHolder, queryCopy);

	return intrusive_ptr<ui::filelist::SegmentSource>(segSource.get());
}

/* 0x8100AFE8 */
void PhotoListView::UpdateCheckBoxes(ui::FileList *fileList)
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

/* 0x8100B15C */
void PhotoListView::VisualizerUpdatedCB(DBVisualizer *visualizer, void *userdata)
{
	if (userdata != NULL)
		static_cast<PhotoListView *>(userdata)->OnVisualizerUpdated(visualizer);
}

/* 0x8100B170 */
void PhotoListView::ItemDecideCB(int32_t type, ui::Handler *handler, ui::Event *event, void *userdata)
{
	if (userdata != NULL)
		static_cast<PhotoListView *>(userdata)->OnItemDecide(type, handler, event);
}

/* 0x8100B18C */
void PhotoListView::ListVisualizerUpdatedCB(PhotoListVisualizer *visualizer, void *userdata)
{
	if (userdata != NULL)
		static_cast<PhotoListView *>(userdata)->OnListVisualizerUpdated(visualizer);
}

/* 0x8100B1A0 */
void PhotoListView::ItemLongPressCB(int32_t type, ui::Handler *handler, ui::Event *event, void *userdata)
{
	if (userdata != NULL)
		static_cast<PhotoListView *>(userdata)->OnItemLongPress(type, handler, event);
}

/* 0x8100B1BC */
void PhotoListView::CountChangedCB(DBCellSource *source, SceInt32 count, void *userdata)
{
	if (userdata != NULL)
		static_cast<PhotoListView *>(userdata)->OnCountChanged(source, count);
}

/* 0x8100B1D2 */
void PhotoListView::OnVisualizerUpdated(DBVisualizer *visualizer)
{
	PhotoListVisualizer *listVis = NULL;
	if (visualizer != NULL && visualizer->IsInherit(PhotoListVisualizer::TypeName()))
		listVis = static_cast<PhotoListVisualizer *>(visualizer);

	if (listVis != NULL)
		listVis->SetUpdateCallback(ListVisualizerUpdatedCB, this);

	visualizer->AddChildEventCallback(
		IDParam("filelist_widget_photo_list_button"), kEventButtonDecide, ItemDecideCB, this);

	ui::ListItem *listItem = visualizer->GetListItem();
	if (listItem != NULL &&
	    listItem->FindChild(IDParam("filelist_widget_photo_list_button"), 0) != NULL &&
	    listItem->FindChild(IDParam("filelist_widget_photo_list_button"), 0)
		    ->IsInherit(ui::Button::TypeName())) {
		ui::Widget *btn =
			listItem->FindChild(IDParam("filelist_widget_photo_list_button"), 0);
		if (btn != NULL) {
			ui::ButtonBase *btnBase = static_cast<ui::ButtonBase *>(btn);
			btnBase->m_enable_long_press = true;
			btnBase->m_long_press_flag = true;
			btnBase->m_long_press_msec = 5000;
			btnBase->SetGestureMask(btnBase->m_touch_gesture_mask | 4u, false);
		}
	}

	visualizer->AddChildEventCallback(
		IDParam("filelist_widget_photo_list_button"), kEventButtonLongPress, ItemLongPressCB, this);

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

/* 0x8100B5C4 */
void PhotoListView::OnItemDecide(int32_t type, ui::Handler *handler, ui::Event *event)
{
	(void)type;
	(void)event;
	ui::ListItem *item = ui::ListItem::GetListItem(static_cast<ui::Widget *>(handler));
	intrusive_ptr<ui::filelist::Visualizer> baseVis = ui::filelist::GetVisualizer(item);
	PhotoListVisualizer *vis = NULL;
	if (baseVis.get() != NULL && baseVis->IsInherit(PhotoListVisualizer::TypeName()))
		vis = static_cast<PhotoListVisualizer *>(baseVis.get());

	intrusive_ptr<DBRecordAccessor> acc = (vis != NULL) ? vis->m_recordAccessor : intrusive_ptr<DBRecordAccessor>();
	ui::filelist::GetCellID(item);
	SceInt32 segIndex = item->GetSegmentIndex();
	SceInt32 cellIndex = item->GetCellIndex();

	intrusive_ptr<BasicSelectionManager> sel = m_selection;
	if (!IsMultiSelect()) {
		PhotoListEvent ev;
		ev.segmentIndex = segIndex;
		ev.cellIndex = cellIndex;
		ev.visualizer = vis;
		ev.count = 0;
		ev.flags = 0;
		Notify(0, &ev);
	} else if (sel.get() != NULL && sel->IsSelecting() && acc.get() != NULL) {
		SceInt32 newState = (sel->GetSelectState(acc->m_id) == 0) ? 1 : 0;
		CheckBoxStateParam cbParam;
		vis->SetCheckBoxState(newState, cbParam);
	}
}

/* 0x8100B75C */
void PhotoListView::OnListVisualizerUpdated(PhotoListVisualizer *visualizer)
{
	(void)visualizer;
}

/* 0x8100B75E */
void PhotoListView::OnItemLongPress(int32_t type, ui::Handler *handler, ui::Event *event)
{
	(void)type;
	(void)event;
	ui::ListItem *item = ui::ListItem::GetListItem(static_cast<ui::Widget *>(handler));
	ui::filelist::GetCellID(item);
	item->GetSegmentIndex();
	item->GetCellIndex();
	Notify(2, NULL);
}

/* 0x8100B786 */
void PhotoListView::OnCheckChanged(PhotoListVisualizer *visualizer, bool checked)
{
	PhotoListVisualizer *vis = NULL;
	if (visualizer != NULL && visualizer->IsInherit(PhotoListVisualizer::TypeName()))
		vis = visualizer;

	intrusive_ptr<DBRecordAccessor> acc = (visualizer != NULL) ? visualizer->m_recordAccessor : intrusive_ptr<DBRecordAccessor>();
	if (acc.get() != NULL) {
		intrusive_ptr<BasicSelectionManager> sel = m_selection;
		if (sel.get() != NULL) {
			if (checked)
				sel->Select(acc->m_id);
			else
				sel->Deselect(acc->m_id);
		}
		PhotoListEvent ev;
		ev.segmentIndex = -1;
		ev.cellIndex = -1;
		ev.visualizer = vis;
		ev.count = 0;
		ev.flags = 0;
		Notify(1, &ev);
	}
}

/* 0x8100B836 */
void PhotoListView::OnCountChanged(DBCellSource *source, SceInt32 count)
{
	(void)source;
	if (count != 0)
		HideEmptyInfo();
	else
		ShowEmptyInfo();

	PhotoListEvent ev;
	ev.segmentIndex = -1;
	ev.cellIndex = -1;
	ev.visualizer = NULL;
	ev.count = count;
	ev.flags = 0;
	Notify(3, &ev);
}
