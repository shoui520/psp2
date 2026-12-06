/*
 * ScePhotoImportDialogPlugin: PhotoGridView (0x81005EF4..0x81007067) and
 * PhotoPlaylistGridView (0x81007E3C..0x81008127).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <widget/w_button.h>
#include <widget/w_list_item.h>
#include "filelist/db_manager.h"
#include "photo_app_quirk.h"
#include "photo_grid_view.h"

using namespace paf;
using namespace filelist;
using namespace photoimport;

static const char kPhotoGridViewTypeName[] = "photo_grid_view";
static const char kPhotoPlaylistGridViewTypeName[] = "photo_playlist_grid_view";
static const int32_t kEventButtonDecide = 0x10000008;
static const int32_t kEventButtonLongPress = 0x10000007;

const math::v4 PhotoGridView::s_cellSize(122.0f, 122.0f, 0.0f, 0.0f);

const char *PhotoGridView::TypeName()
{
	return kPhotoGridViewTypeName;
}

/* 0x81005EF4 */
bool PhotoGridView::IsInherit(const char *type) const
{
	if (type == kPhotoGridViewTypeName)
		return true;
	return PhotoListBase::IsInherit(type);
}

/* 0x81005F0C */
const char *PhotoGridView::GetTypeName() const
{
	return kPhotoGridViewTypeName;
}

/* 0x81005F18 / 0x81005F4A */
__attribute__((noinline))
PhotoGridView::PhotoGridView(Plugin *plugin)
	: PhotoListBase(plugin),
	  m_queryParam(0, 0),
	  m_cellSource(NULL)
{
	m_layout.generateMargin = math::v2(128.0f, 128.0f);
}

/* 0x81005F7C / 0x81006082 / 0x81006092 */
__attribute__((noinline))
PhotoGridView::~PhotoGridView()
{
}

/* 0x8100609C */
void PhotoGridView::SetQueryParam(const PhotoCellSourceParam &param)
{
	m_queryParam = param;
}

/* 0x81006184 */
void PhotoGridView::FocusCell(SceInt32 segmentIndex, SceInt32 cellIndex)
{
	ui::FileList *fileList = GetFileList();
	if (fileList == NULL)
		return;

	fileList->SetFocus(segmentIndex, cellIndex, ui::ListView::FOCUS_ALIGN_TYPE_HEAD, NULL);
	ui::ListItem *item = fileList->GetListItem(segmentIndex, cellIndex);
	if (item == NULL)
		return;

	IDParam btnId(string("filelist_widget_photo_item_button"));
	ui::Widget *btn = item->FindChild(btnId, 0);
	if (btn != NULL && btn->IsInherit(ui::Button::TypeName()))
		ScePafWidget_EC6175D6(btn, true);
}

/* 0x81006376 */
intrusive_ptr<ui::filelist::SegmentSource> PhotoGridView::CreateSegmentSource(ui::Widget *parent)
{
	(void)parent;
	intrusive_ptr<DBConnectionHolder> connHolder(
		new DBConnectionHolder(DBManager::GetConnection(0)));
	intrusive_ptr<BasicSegmentSource> segSource(new BasicSegmentSource());

	PhotoItemVisualizerParam visParam(
		m_plugin, m_queryParam.m_queryType, 1, string(""),
		VisualizerUpdatedCB, this, CheckChangedCB, this);
	visParam.cellSize = s_cellSize;
	visParam.thumbCache = m_thumbCache;

	common::SharedPtr<DBVisualizerFactory> factory(new PhotoItemVisualizerFactory(visParam));
	intrusive_ptr<PhotoCellSource> cellSource(
		new PhotoCellSource(factory, CountChangedCB, CellSourceUpdatedCB, this));
	cellSource->SetMemoryConfig(m_heap, 10000);

	ui::filelist::SegmentListAccessor::OptionParam opt;
	opt.m_layout_type = ui::ListView::LAYOUT_TYPE_GRID;
	opt.m_header = NULL;
	opt.m_header_size = math::v4(0.0f, 0.0f, 0.0f, 0.0f);
	opt.m_header_floating = false;
	opt.m_header_disappearance = true;
	opt.m_column_num = 6;
	opt.m_min_size = math::v2(0.0f, 0.0f);
	opt.m_joined = false;
	segSource->InsertSegment(0, intrusive_ptr<ui::filelist::CellSource>(cellSource.get()), opt);

	if (m_queryParam.m_queryType == PHOTO_QUERY_ALL) {
		const PhotoAppQuirk *quirk = GetPhotoAppQuirk();
		if (quirk != NULL)
			m_queryParam.m_extraWhere = quirk->sqlFilter;
	}

	cellSource->SetRefreshMode(0);
	cellSource->SetAutoRefreshDisabled(true);
	cellSource->SetPhotoQuery(connHolder, m_queryParam);
	m_cellSource = cellSource.get();

	return intrusive_ptr<ui::filelist::SegmentSource>(segSource.get());
}

/* 0x8100672A */
void PhotoGridView::UpdateCheckBoxes(ui::FileList *fileList)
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

/* 0x8100689E */
void PhotoGridView::VisualizerUpdatedCB(DBVisualizer *visualizer, void *userdata)
{
	if (userdata != NULL)
		static_cast<PhotoGridView *>(userdata)->OnVisualizerUpdated(visualizer);
}

/* 0x810068B2 */
void PhotoGridView::ItemDecideCB(int32_t type, ui::Handler *handler, ui::Event *event, void *userdata)
{
	if (userdata != NULL)
		static_cast<PhotoGridView *>(userdata)->OnItemDecide(type, handler, event);
}

/* 0x810068CE */
void PhotoGridView::ItemLongPressCB(int32_t type, ui::Handler *handler, ui::Event *event, void *userdata)
{
	if (userdata != NULL)
		static_cast<PhotoGridView *>(userdata)->OnItemLongPress(type, handler, event);
}

/* 0x810068EA */
void PhotoGridView::CheckChangedCB(PhotoItemVisualizer *visualizer, bool checked, void *userdata)
{
	if (userdata != NULL)
		static_cast<PhotoGridView *>(userdata)->OnCheckChanged(visualizer, checked);
}

/* 0x81006902 */
void PhotoGridView::CountChangedCB(DBCellSource *source, SceInt32 count, void *userdata)
{
	if (userdata != NULL)
		static_cast<PhotoGridView *>(userdata)->OnCountChanged(source, count);
}

/* 0x81006918 */
void PhotoGridView::CellSourceUpdatedCB(DBCellSource *source, void *userdata)
{
	if (userdata != NULL)
		static_cast<PhotoGridView *>(userdata)->OnCellSourceUpdated(source);
}

/* 0x8100692C */
void PhotoGridView::OnVisualizerUpdated(DBVisualizer *visualizer)
{
	IDParam btnId(string("filelist_widget_photo_item_button"));
	visualizer->AddChildEventCallback(btnId, kEventButtonDecide, ItemDecideCB, this);

	ui::ListItem *listItem = visualizer->GetListItem();
	if (listItem != NULL) {
		ui::Widget *btn = listItem->FindChild(btnId, 0);
		if (btn != NULL && btn->IsInherit(ui::Button::TypeName())) {
			ui::ButtonBase *btnBase = static_cast<ui::ButtonBase *>(btn);
			btnBase->m_enable_long_press = true;
			btnBase->m_long_press_flag = true;
			btnBase->m_long_press_msec = 5000;
			btnBase->SetGestureMask(btnBase->m_touch_gesture_mask | 4u, false);
		}
	}

	visualizer->AddChildEventCallback(btnId, kEventButtonLongPress, ItemLongPressCB, this);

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

/* 0x81006D04 */
void PhotoGridView::OnItemDecide(int32_t type, ui::Handler *handler, ui::Event *event)
{
	(void)type;
	(void)event;
	ui::ListItem *item = ui::ListItem::GetListItem(static_cast<ui::Widget *>(handler));
	intrusive_ptr<ui::filelist::Visualizer> baseVis = ui::filelist::GetVisualizer(item);
	PhotoItemVisualizer *vis = NULL;
	if (baseVis.get() != NULL && baseVis->IsInherit(PhotoItemVisualizer::TypeName()))
		vis = static_cast<PhotoItemVisualizer *>(baseVis.get());

	intrusive_ptr<DBRecordAccessor> acc = (vis != NULL) ? vis->m_recordAccessor : intrusive_ptr<DBRecordAccessor>();
	intrusive_ptr<DBResultIterator> iter = (acc.get() != NULL) ? acc->m_iterator : intrusive_ptr<DBResultIterator>();

	ui::filelist::GetCellID(item);
	item->GetSegmentIndex();
	item->GetCellIndex();

	intrusive_ptr<BasicSelectionManager> sel = m_selection;
	if (IsMultiSelect()) {
		if (sel.get() != NULL && sel->IsSelecting() && acc.get() != NULL) {
			SceInt32 newState = (sel->GetSelectState(acc->m_id) == 0) ? 1 : 0;
			CheckBoxStateParam cbParam;
			vis->SetCheckBoxState(newState, cbParam);
		}
	} else {
		if (sel.get() != NULL && acc.get() != NULL) {
			sel->BeginSelect();
			sel->Select(acc->m_id);
		}
		PhotoGridEvent ev;
		ev.visualizer = vis;
		ev.count = 0;
		Notify(0, &ev);
	}
}

/* 0x81006EA0 */
void PhotoGridView::OnItemLongPress(int32_t type, ui::Handler *handler, ui::Event *event)
{
	(void)type;
	(void)event;
	ui::ListItem *item = ui::ListItem::GetListItem(static_cast<ui::Widget *>(handler));
	ui::filelist::GetCellID(item);
	item->GetSegmentIndex();
	item->GetCellIndex();
	Notify(2, NULL);
}

/* 0x81006EC8 */
void PhotoGridView::OnCheckChanged(PhotoItemVisualizer *visualizer, bool checked)
{
	PhotoItemVisualizer *vis = NULL;
	if (visualizer != NULL && visualizer->IsInherit(PhotoItemVisualizer::TypeName()))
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
		PhotoGridEvent ev;
		ev.visualizer = vis;
		ev.count = 0;
		Notify(1, &ev);
	}
}

/* 0x81006F6E */
void PhotoGridView::OnCountChanged(DBCellSource *source, SceInt32 count)
{
	(void)source;
	if (count != 0)
		HideEmptyInfo();
	else
		ShowEmptyInfo();

	FocusCell(0, count - 1);

	PhotoGridEvent ev;
	ev.visualizer = NULL;
	ev.count = count;
	Notify(3, &ev);
}

/* 0x81006FBE */
void PhotoGridView::OnCellSourceUpdated(DBCellSource *source)
{
	(void)source;
}

/* 0x81006FC0 */
void PhotoGridView::SetSortOrder(SceInt32 sortOrder)
{
	if (m_queryParam.m_sortOrder == sortOrder)
		return;

	intrusive_ptr<DBConnectionHolder> connHolder(
		new DBConnectionHolder(DBManager::GetConnection(0)));
	m_queryParam.m_sortOrder = sortOrder;
	if (m_cellSource != NULL)
		m_cellSource->SetPhotoQuery(connHolder, m_queryParam);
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
